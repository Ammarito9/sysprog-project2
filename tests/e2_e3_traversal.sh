#!/bin/sh
# Experiments E2 (RQ2: traversal vs number of files and depth) and
# E3 (RQ3/H3: total size with hard-link tracking on and off).
# Usage: make && sh tests/e2_e3_traversal.sh
# Runs in a temporary directory, needs no root, writes the CSVs into doc/.

ROOT=$(cd "$(dirname "$0")/.." && pwd)
SHELL_BIN="$ROOT/minishell"
E2_RAW="$ROOT/doc/e2_results.csv"
E2_MEAN="$ROOT/doc/e2_results_mean.csv"
E3_OUT="$ROOT/doc/e3_results.csv"

if [ ! -x "$SHELL_BIN" ]; then
    echo "minishell not found, run make first" >&2
    exit 1
fi

WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
cd "$WORK" || exit 1

# make_tree root files depth size: 10 chains of nested directories, each
# "depth" levels deep, with the same number of sparse files in every level.
# Chains are built from the inside out (wrap the chain in a new top level),
# so no command ever needs a long path and trees deeper than PATH_MAX work.
make_tree() {
    root=$1
    files=$2
    depth=$3
    size=$4
    per=$((files / (10 * depth)))
    mkdir "$root" || return 1
    for b in 0 1 2 3 4 5 6 7 8 9; do
        (
            cd "$root" || exit 1
            mkdir c
            seq -f "c/f%.0f" 1 "$per" | xargs truncate -s "$size"
            level=1
            while [ "$level" -lt "$depth" ]; do
                mkdir n
                seq -f "n/f%.0f" 1 "$per" | xargs truncate -s "$size"
                mv c n/d && mv n c || exit 1
                level=$((level + 1))
            done
            mv c "b$b"
        )
    done
}

# field "Name" file: the first word after "Name: " in mydu's output.
field() {
    grep "^$1:" "$2" | sed 's/^[^:]*: //; s/ .*//'
}

# Reference value computed without mydu: one size per distinct inode.
expected_bytes() {
    find "$1" -type f -printf '%i %s\n' | sort -u -k1,1 | awk '{ s += $2 } END { printf "%d\n", s }'
}

printf "series,files,depth,run,time_s,dirs,files_counted,errors,find_dirs,find_files\n" > "$E2_RAW"

# run_e2 series files depth: build one tree, count it with find as the
# reference, then run mydu 3 times and record its time and counts.
run_e2() {
    series=$1
    files=$2
    depth=$3
    tree="t_${series}_${files}_${depth}"
    make_tree "$tree" "$files" "$depth" 1024
    find_dirs=$(find "$tree" -type d | wc -l)
    find_files=$(find "$tree" -type f | wc -l)
    for run in 1 2 3; do
        "$SHELL_BIN" mydu "$tree" > out.txt 2> err.txt
        printf "%s,%s,%s,%s,%s,%s,%s,%s,%s,%s\n" "$series" "$files" "$depth" "$run" \
            "$(field Time out.txt)" "$(field Directories out.txt)" \
            "$(field 'Regular files' out.txt)" "$(field Errors out.txt)" \
            "$find_dirs" "$find_files" >> "$E2_RAW"
    done
    echo "E2 $series files=$files depth=$depth done, errors=$(field Errors out.txt)"
    if [ -s err.txt ]; then
        echo "  first error: $(head -c 160 err.txt | head -1)"
    fi
    rm -rf "$tree"
}

# E2a: vary the number of files at a fixed depth of 5 (51 directories).
for files in 1000 10000 50000 100000; do
    run_e2 files "$files" 5
done

# E2b: vary the depth with 25 000 files. At depth 2500 the paths are longer
# than PATH_MAX (4096 bytes), which shows how mydu reports such errors.
for depth in 1 10 100 500 2500; do
    run_e2 depth 25000 "$depth"
done

# Mean time of the 3 runs per tree; the counts are the same in every run.
printf "series,files,depth,time_s,dirs,files_counted,errors,find_dirs,find_files\n" > "$E2_MEAN"
awk -F, 'NR > 1 {
    k = $1 "," $2 "," $3
    t[k] += $5; n[k]++
    rest[k] = $6 "," $7 "," $8 "," $9 "," $10
} END {
    for (k in t) printf "%s,%.6f,%s\n", k, t[k] / n[k], rest[k]
}' "$E2_RAW" | sort -t, -k1,1 -k2,2n -k3,3n >> "$E2_MEAN"

printf "case,names,inodes,expected_bytes,mydu_bytes,mydu_n_bytes,deviation_bytes,deviation_pct,skipped,time_on_s,time_off_s\n" > "$E3_OUT"

# run_e3 name tree: compare mydu and mydu -n with the expected value.
# deviation = (mydu -n) - expected, the error caused by not tracking inodes.
run_e3() {
    name=$1
    tree=$2
    names=$(find "$tree" -type f | wc -l)
    inodes=$(find "$tree" -type f -printf '%i\n' | sort -u | wc -l)
    expected=$(expected_bytes "$tree")
    t_on=0
    t_off=0
    for run in 1 2 3; do
        "$SHELL_BIN" mydu "$tree" > on.txt 2>&1
        "$SHELL_BIN" mydu -n "$tree" > off.txt 2>&1
        t_on=$(awk -v a="$t_on" -v b="$(field Time on.txt)" 'BEGIN { print a + b }')
        t_off=$(awk -v a="$t_off" -v b="$(field Time off.txt)" 'BEGIN { print a + b }')
    done
    on=$(field Total on.txt)
    off=$(field Total off.txt)
    skipped=$(field 'Hard links skipped' on.txt)
    awk -v c="$name" -v nm="$names" -v ino="$inodes" -v e="$expected" -v on="$on" -v off="$off" \
        -v s="$skipped" -v ton="$t_on" -v toff="$t_off" 'BEGIN {
        printf "%s,%d,%d,%d,%d,%d,%d,%.1f,%d,%.6f,%.6f\n", c, nm, ino, e, on, off,
            off - e, (off - e) * 100.0 / e, s, ton / 3, toff / 3
    }' >> "$E3_OUT"
    echo "E3 $name: expected=$expected mydu=$on mydu-n=$off"
}

# link_all tree copies every: gives every "every"-th file "copies" extra hard
# links, each set in its own directory (links1, links2, ...).
link_all() {
    tree=$1
    copies=$2
    every=$3
    j=1
    while [ "$j" -le "$copies" ]; do
        mkdir "$tree/links$j"
        find "$tree" -path "$tree/links*" -prune -o -type f -print | awk -v e="$every" 'NR % e == 0' > list.txt
        i=0
        while read -r f; do
            i=$((i + 1))
            ln "$f" "$tree/links$j/h$i"
        done < list.txt
        j=$((j + 1))
    done
}

# E3 cases: the same 1000 files of 4 KiB with a different number of names.
make_tree e3_none 1000 2 4096
run_e3 "no hard links" e3_none

make_tree e3_sym 1000 2 4096
mkdir e3_sym/syms
i=0
find "$WORK/e3_sym" -path "$WORK/e3_sym/syms" -prune -o -type f -print | while read -r f; do
    i=$((i + 1))
    ln -s "$f" "e3_sym/syms/s$i"
done
run_e3 "1000 symlinks (no hard links)" e3_sym

make_tree e3_20 1000 2 4096
link_all e3_20 1 5
run_e3 "20% of files with 1 extra link" e3_20

make_tree e3_1 1000 2 4096
link_all e3_1 1 1
run_e3 "every file with 1 extra link" e3_1

make_tree e3_3 1000 2 4096
link_all e3_3 3 1
run_e3 "every file with 3 extra links" e3_3

echo "----"
echo "E2 raw:  $E2_RAW"
echo "E2 mean: $E2_MEAN"
echo "E3:      $E3_OUT"
