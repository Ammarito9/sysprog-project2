#!/bin/sh
# Automated tests. Runs in a temporary directory, needs no root,
# and prints PASS/FAIL for every scenario.
# Each student adds the scenarios for their own module in their section.

ROOT=$(cd "$(dirname "$0")/.." && pwd)
SHELL_BIN="$ROOT/minishell"
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
cd "$WORK" || exit 1

PASSED=0
FAILED=0
pass() { echo "PASS: $1"; PASSED=$((PASSED + 1)); }
fail() { echo "FAIL: $1"; FAILED=$((FAILED + 1)); }
# check "name" command...   -> PASS if the command exits with 0
check() { name=$1; shift; if "$@"; then pass "$name"; else fail "$name"; fi; }

# ---- Student 1: mini-shell and redirection (scenarios 1-5) ----

# msh "commands..." : feeds the lines to the interactive shell on stdin
msh() { printf '%s\n' "$@" | "$SHELL_BIN"; }

# Scenario 1: external commands, waiting for the child, errors and exit codes
msh "sh -c 'sleep 1; echo done > s1.txt'" "cat s1.txt" > s1.out 2>&1
check "1: external command runs and the shell waits for it" grep -qx "done" s1.out
msh "echo 'one arg'   \"two  words\"" > s1q.out 2>&1
check "1: quoted text stays one argument" grep -qx "one arg two  words" s1q.out
msh "" "   " "echo after-empty" > s1e.out 2>&1
check "1: empty lines are ignored" grep -qx "after-empty" s1e.out
msh "sh -c 'exit 5'" "exit" > /dev/null 2>&1
check "1: exit returns the last command's status" [ $? -eq 5 ]
msh "no_such_cmd_xyz" > s1nf.out 2>&1
st=$?
check "1: command not found gives 127" [ $st -eq 127 ]
check "1: command not found is reported" grep -q "no_such_cmd_xyz" s1nf.out
printf 'data\n' > s1noexec
msh "./s1noexec" > /dev/null 2>&1
check "1: permission denied gives 126" [ $? -eq 126 ]
msh "echo bad >" "echo 'unclosed" "echo still-running" > s1syn.out 2>&1
check "1: syntax errors are reported" [ "$(grep -c 'syntax error' s1syn.out)" -eq 2 ]
check "1: shell keeps running after a syntax error" grep -qx "still-running" s1syn.out

# Scenario 2: > creates/truncates, >> appends
echo old-content > out.txt
msh "echo test > out.txt" > /dev/null 2>&1
check "2: > truncates and writes" [ "$(cat out.txt)" = "test" ]
msh "echo more >> out.txt" > /dev/null 2>&1
printf 'test\nmore\n' > s2.expected
check "2: >> appends" cmp -s s2.expected out.txt
msh "echo new > s2new.txt" > /dev/null 2>&1
check "2: > creates a missing file" [ "$(cat s2new.txt)" = "new" ]
msh "echo x > s2missing/dir/out.txt" "echo after" > s2err.out 2>&1
check "2: open failure is reported" grep -q "s2missing/dir/out.txt" s2err.out
check "2: shell keeps running after open failure" grep -qx "after" s2err.out

# Scenario 3: < takes stdin from a file
printf 'line one\nline two\n' > input.txt
msh "cat < input.txt" > s3.out 2>&1
check "3: cat < input.txt reads the file" cmp -s input.txt s3.out
msh "wc -l < input.txt" > s3wc.out 2>&1
check "3: < works for other commands" grep -qx "2" s3wc.out
msh "cat < s3_missing.txt" > s3m.out 2>&1
check "3: missing input file is reported" grep -q "s3_missing.txt" s3m.out

# Scenario 4: redirection order (RQ1 / H4)
BOTH="sh -c 'echo to-stdout; echo to-stderr >&2'"
msh "$BOTH > s4a.txt 2>&1" > s4a.term 2>&1
check "4: > file 2>&1 puts stdout in the file" grep -qx "to-stdout" s4a.txt
check "4: > file 2>&1 puts stderr in the file" grep -qx "to-stderr" s4a.txt
check "4: > file 2>&1 leaves the terminal empty" [ ! -s s4a.term ]
msh "$BOTH 2>&1 > s4b.txt" > s4b.term 2> s4b.err
check "4: 2>&1 > file puts stdout in the file" grep -qx "to-stdout" s4b.txt
check "4: 2>&1 > file keeps stderr out of the file" [ "$(grep -c to-stderr s4b.txt)" -eq 0 ]
check "4: 2>&1 > file sends stderr to the old stdout" grep -qx "to-stderr" s4b.term
msh "$BOTH 2> s4c.err" > s4c.term 2>&1
check "4: 2> sends only stderr to the file" [ "$(cat s4c.err)" = "to-stderr" ]
check "4: 2> leaves stdout on the terminal" [ "$(cat s4c.term)" = "to-stdout" ]
msh "echo after" > s4d.out 2>&1
check "4: shell's own stdout is unchanged afterwards" grep -qx "after" s4d.out

# Scenario 5: N> redirects another descriptor
msh "sh -c 'echo via-fd3 >&3' 3> fd3.txt" > /dev/null 2>&1
check "5: 3> sends fd 3 to the file" [ "$(cat fd3.txt)" = "via-fd3" ]
msh "sh -c 'echo via-fd9 >&9' 9> fd9.txt" > /dev/null 2>&1
check "5: 9> sends fd 9 to the file" [ "$(cat fd9.txt)" = "via-fd9" ]
msh "sh -c 'echo x >&7'" > s5.out 2>&1
check "5: without 7> fd 7 is not open in the child" grep -qi "bad file descriptor" s5.out
mkdir -p s5dir && : > s5dir/file
msh "myls -F s5dir > s5ls.txt" > /dev/null 2>&1
check "5: built-ins can be redirected too" grep -qx "file" s5ls.txt

# ---- Student 2: myls and mydu (scenarios 6-7) ----

mkdir -p s6/sub
: > s6/file
: > s6/.hidden
printf '#!/bin/sh\n' > s6/run.sh
chmod +x s6/run.sh
ln -s file s6/link
printf 'file\nlink@\nrun.sh*\nsub/\n' > s6.expected

"$SHELL_BIN" myls -F s6 > s6.out 2>&1
check "6: myls -F lists entries with type suffixes" cmp -s s6.expected s6.out

(cd s6 && "$SHELL_BIN" myls -F) > s6dot.out 2>&1
check "6: myls -F defaults to the current directory" cmp -s s6.expected s6dot.out

if "$SHELL_BIN" myls -F s6/missing > /dev/null 2> s6.err; then
    fail "6: myls -F reports a missing directory"
elif grep -q "s6/missing" s6.err; then
    pass "6: myls -F reports a missing directory"
else
    fail "6: myls -F reports a missing directory"
fi

mkdir -p s7/a/b s7/c
head -c 1000 /dev/zero > s7/f1
head -c 2000 /dev/zero > s7/a/b/f2
head -c 500 /dev/zero > s7/c/f3
ln s7/f1 s7/a/hl1
ln s7/f1 s7/c/hl2
ln -s f1 s7/sym
ln -s .. s7/a/up

"$SHELL_BIN" mydu s7 > s7.out 2>&1
check "7: mydu counts hard links once" grep -q "^Total: 3500 bytes" s7.out
check "7: mydu visits every directory once" grep -qx "Directories: 4" s7.out
check "7: mydu reports skipped hard links" grep -qx "Hard links skipped: 2" s7.out

"$SHELL_BIN" mydu -n s7 > s7n.out 2>&1
check "7: mydu -n counts every hard link" grep -q "^Total: 5500 bytes" s7n.out
check "7: mydu -n counts every name as a file" grep -qx "Regular files: 5" s7n.out

if "$SHELL_BIN" mydu s7/missing > /dev/null 2> s7.err; then
    fail "7: mydu reports a missing directory"
elif grep -q "s7/missing" s7.err; then
    pass "7: mydu reports a missing directory"
else
    fail "7: mydu reports a missing directory"
fi

if [ "$(id -u)" -ne 0 ]; then
    mkdir -p s7e/ok s7e/locked
    head -c 100 /dev/zero > s7e/ok/f
    chmod 000 s7e/locked
    if "$SHELL_BIN" mydu s7e > s7e.out 2> s7e.err; then
        fail "7: mydu exits non-zero after an error"
    else
        pass "7: mydu exits non-zero after an error"
    fi
    check "7: mydu names the unreadable directory" grep -q "s7e/locked" s7e.err
    check "7: mydu keeps going after an error" grep -q "^Total: 100 bytes" s7e.out
    chmod 755 s7e/locked
fi

# ---- Student 3: file/link operations and benchmark (scenarios 8-10) ----

# Scenario 8:

### link
D=s8/link
mkdir -p "$D"
: > "$D"/file
check "8: (link) before mylink link count of the file"           [ "$(stat -c %h "$D"/file)" = "1" ]
check "8: (link) mylink creates the second name"   "$SHELL_BIN" mylink "$D"/file "$D"/hlink
check "8: (link) the second name exists"           [ -e "$D"/hlink ]
check "8: (link) both names have the same inode"   [ "$(stat -c %i "$D"/file)" = "$(stat -c %i "$D"/hlink)" ]
check "8: (link) after mylink link count of the file"           [ "$(stat -c %h "$D"/file)" = "2" ]

### unlink
D=s8/unlink
mkdir -p "$D"
: > "$D"/file
check "8: (unlink) mylink creates the second name"   "$SHELL_BIN" mylink "$D"/file "$D"/hlink
check "8: (unlink) second name exists"               [ -e "$D"/hlink ]
check "8: (unlink) link count increased by 1"        [ "$(stat -c %h "$D"/file)" = 2 ]
check "8: (unlink) myunlink runs"                    "$SHELL_BIN" myunlink "$D"/hlink
check "8: (unlink) name is gone after myunlink"      [ ! -e "$D"/hlink ]
check "8: (unlink) original name still exists"       [ -e "$D"/file ]
check "8: (unlink) link count back to 1"             [ "$(stat -c %h "$D"/file)" = 1 ]

### readlink and symbolic link
D=s8/symlink
target="$D/file"
slink="$D/slink"
mkdir -p "$D"
: > "$D/file"
check "8: (symlink) before symlink link count is 1"             [ "$(stat -c %h "$target")" = "1" ]
check "8: (symlink) symlink creates symbolic link"              "$SHELL_BIN" mysymlink file "$slink"
check "8: (symlink) the name is a symbolic link"                   [ -L "$slink" ] 
check "8: (symlink) the symbolic link resolves"                 [ -e "$slink" ]
check "8: (symlink) after symlink link count didn't change"     [ "$(stat -c %h "$target")" = "1" ]
check "8: (symlink) link and target have different inodes"             [ "$(stat -c %i "$target")" != "$(stat -c %i "$slink")" ]
check "8: (symlink) myreadlink prints the stored target"          [ "$("$SHELL_BIN" myreadlink "$slink")" = "file" ]

### chmod
D=s8/chmod
file="$D/file"
mkdir -p "$D"
: > "$file"
check "8: (chmod) change mode to (544)" "$SHELL_BIN" mychmod 544 "$file"
check "8: (chmod) current mode equals (544)" [ "$(stat -c %a "$file")" = "544" ]

if "$SHELL_BIN" mychmod "54x" "$file" 2> /dev/null; then
    fail "8: (chmod) rejects invalid mode (54x)"
else
    pass "8: (chmod) rejects invalid mode (54x)"
fi
check "8: (chmod) mode didn't change after (54x)" [ "$(stat -c %a "$file")" = "544" ]

if "$SHELL_BIN" mychmod "" "$file" 2> /dev/null; then
    fail "8: (chmod) rejects empty mode"
else
    pass "8: (chmod) rejects empty mode"
fi
check "8: (chmod) mode didn't change after empty mode" [ "$(stat -c %a "$file")" = "544" ]

if "$SHELL_BIN" mychmod 644 "$D/missing" 2> /dev/null; then
    fail "8: (chmod) fails on a missing file"
else
    pass "8: (chmod) fails on a missing file"
fi

### umask
D=s8/umask
mkdir -p "$D"
(cd "$D" && "$SHELL_BIN" myumask 027) > "$D/out" 2>&1
check "8: (umask) new file gets 0666 & ~027 = 0640" grep -q "Actual mode: 0640" "$D/out"
check "8: (umask) demo file is removed afterwards" [ ! -e "$D/test.txt" ]

if "$SHELL_BIN" myumask 8 2> /dev/null; then
    fail "8: (umask) rejects invalid mask (8)"
else
    pass "8: (umask) rejects invalid mask (8)"
fi

echo keep > "$D/test.txt"
(cd "$D" && "$SHELL_BIN" myumask 077) > /dev/null 2>&1
check "8: (umask) existing test.txt is not touched" [ "$(cat "$D/test.txt")" = "keep" ]

# Scenario 9:
D=s9/unlink_while_open
mkdir -p "$D"
file="$D/file"
echo "Hello World!" > "$file"
check "9: the demo works" "$SHELL_BIN" myunlink_demo "$file" > "$D/out"
check "9: the name no longer exists" [ ! -e "$file" ]
check "9: the link count of the name is 0" grep -q "Number of links after unlink: 0" "$D/out"
check "9: content is still readable after unlink" grep -q "Hello World!" "$D/out"

# Scenario 10:
D=s10/cat_tests
mkdir -p "$D"
file_size=65536
head -c $file_size /dev/urandom > "$D/src"
for method in A C; do
    check "10: $method run" "$SHELL_BIN" mycat_bench "$method" "$D/src" "$D/out_$method"
    check "10: method $method output identical to source ($file_size bytes)" cmp -s "$D/src" "$D/out_$method" 
done

for method in B D; do
    for buff_size in 128 1024 8192 65536; do
        check "10: $method buffer $buff_size runs" "$SHELL_BIN" mycat_bench "$method" "$buff_size" "$D/src" "$D/out_${method}_${buff_size}"
        check "10: method $method buffer $buff_size output identical to source" cmp -s "$D/src" "$D/out_${method}_${buff_size}"
    done
done

if "$SHELL_BIN" mycat_bench B 0 "$D/src" "$D/out_fail" 2> /dev/null; then
    fail "10: method B buffer size 0 should fail"
else 
    pass "10: method B buffer size 0 should fail"
fi


echo "----"
echo "$PASSED passed, $FAILED failed"
[ "$FAILED" -eq 0 ]
