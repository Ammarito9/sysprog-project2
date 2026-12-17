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

echo "----"
echo "$PASSED passed, $FAILED failed"
[ "$FAILED" -eq 0 ]
