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

# ---- Student 3: file/link operations and benchmark (scenarios 8-10) ----

echo "----"
echo "$PASSED passed, $FAILED failed"
[ "$FAILED" -eq 0 ]
