#!/bin/sh
# Experiment 4 What performance difference exists between system-call-based and standard-C-library-based copying methods?
# Usage: sh tests/e4_copy_bench.sh

ROOT=$(cd "$(dirname "$0")/.." && pwd)
SHELL_BIN="$ROOT/minishell"
WORK=$(mktemp -d)
RESULTS="$ROOT/doc/results.csv"
RESULTS_MEAN="$ROOT/doc/results_mean.csv"
trap 'rm -rf "$WORK"' EXIT
cd "$WORK" || exit 1

head -c 104857600 /dev/urandom > src.bin

printf "method,buffer,run,real,user,sys\n" > $RESULTS

for method in A C; do
    for run in 1 2 3; do    
        /usr/bin/time -f "%e %U %S" -o t.txt $SHELL_BIN mycat_bench $method src.bin out
        if ! cmp -s src.bin out; then
            echo "The cmp failed at $run $method no buffering"
        fi
        read real usr sys < t.txt
        printf "${method},1,${run},%s,%s,%s\n" "$real" "$usr" "$sys" >> $RESULTS
    done
done

for method in B D; do
    for buff_size in 128 1024 8192 65536; do
        for run in 1 2 3; do
            /usr/bin/time -f "%e %U %S" -o t.txt $SHELL_BIN mycat_bench $method $buff_size src.bin out
            if ! cmp -s src.bin out; then
                echo "The cmp failed at $run $method buffer size: $buff_size"
            fi
            read real usr sys < t.txt
            printf "${method},${buff_size},${run},%s,%s,%s\n" "$real" "$usr" "$sys" >> $RESULTS
        done
    done
done

printf "method,buffer,real,user,sys\n" > $RESULTS_MEAN
awk -F, 'NR > 1 { real[$1 "," $2] += $4; user[$1 "," $2] += $5; sys[$1 "," $2] += $6; line_count[$1 "," $2] += 1; } END { for (k in real) printf "%s,%.3f,%.3f,%.3f\n", k, real[k] / line_count[k], user[k] / line_count[k], sys[k] / line_count[k] }' $RESULTS | sort -t, -k1,1 -k2,2n >> $RESULTS_MEAN