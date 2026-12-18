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

# ---- Student 3: file/link operations and benchmark (scenarios 8-10) ----

# senario 8:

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
check "8: (symlink) is the name sybolic link"                   [ -L "$slink" ] 
check "8: (symlink) is the sybolic link exists"                 [ -e "$slink" ]
check "8: (symlink) after symlink link count didn't change"     [ "$(stat -c %h "$target")" = "1" ]
check "8: (symlink) both names has different inode"             [ "$(stat -c %i "$target")" != "$(stat -c %i "$slink")" ]
check "8: (symlink) is readlink give the correct path"          [ "$("$SHELL_BIN" myreadlink "$slink")" = "file" ]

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

# senario 9:
D=s9/unlink_while_open
mkdir -p "$D"
file="$D/file"
echo "Hello World!" > "$file"
check "9: the demo works" $("$SHELL_BIN" myunlink_demo "$file" > "$D/out")
check "9: the name doesn't exists" [ ! -e "$file" ]
check "9: the link count of the name is 0" grep -q "Number of links after unlink: 0" "$D/out"
check "9: the read after unlink content are writen" grep -q "Hello World!" "$D/out"


echo "----"
echo "$PASSED passed, $FAILED failed"
[ "$FAILED" -eq 0 ]
