#!/bin/sh
# Experiment E1 (RQ1, H4): does the order of redirection operators change
# where stdout and stderr go? Runs each case in ./minishell inside a
# temporary directory and prints a Markdown table of the results.
# Usage: sh tests/e1_redirection.sh

ROOT=$(cd "$(dirname "$0")/.." && pwd)
SHELL_BIN="$ROOT/minishell"
[ -x "$SHELL_BIN" ] || { echo "build first: make" >&2; exit 1; }
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
cd "$WORK" || exit 1

# A command that writes one line to each stream.
CMD="sh -c 'echo OUT; echo ERR >&2'"

# where LINE TERMFILE FILE -> "file", "terminal", "both" or "nowhere"
where() {
    in_file=0; in_term=0
    grep -qx "$1" "$3" 2>/dev/null && in_file=1
    grep -qx "$1" "$2" 2>/dev/null && in_term=1
    if [ $in_file = 1 ] && [ $in_term = 1 ]; then echo "both"
    elif [ $in_file = 1 ]; then echo "out.txt"
    elif [ $in_term = 1 ]; then echo "terminal"
    else echo "lost (overwritten)"; fi
}

# show FILE -> file contents on one line, lines separated by " / "
show() { if [ -s "$1" ]; then tr '\n' '/' < "$1" | sed 's#/$##; s#/# / #g'; else echo "(empty)"; fi; }

echo "| # | Command line | stdout target | stderr target | out.txt contents | Terminal output | Same as bash |"
echo "|---|---|---|---|---|---|---|"
i=0
for redir in "> out.txt" "> out.txt 2>&1" "2>&1 > out.txt" "2> out.txt" "> out.txt 2> out.txt" "2>&1"; do
    i=$((i + 1))
    rm -f out.txt
    # The terminal is simulated by one file that receives both of the
    # shell's own streams, as a real terminal would.
    printf '%s\n' "$CMD $redir" | "$SHELL_BIN" > term.txt 2>&1
    mv out.txt mini_out.txt 2>/dev/null || : > mini_out.txt
    # Reference: the same line in bash (if installed).
    same="n/a"
    if command -v bash > /dev/null; then
        rm -f out.txt
        bash -c "$CMD $redir" > bterm.txt 2>&1
        [ -f out.txt ] || : > out.txt
        if cmp -s out.txt mini_out.txt && cmp -s bterm.txt term.txt; then same="yes"; else same="NO"; fi
    fi
    printf '| %d | `cmd %s` | %s | %s | %s | %s | %s |\n' "$i" "$redir" \
        "$(where OUT term.txt mini_out.txt)" "$(where ERR term.txt mini_out.txt)" \
        "$(show mini_out.txt)" "$(show term.txt)" "$same"
done
echo
echo "cmd = $CMD"
echo "Environment: $(uname -srm)"
