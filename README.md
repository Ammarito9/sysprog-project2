# SysProg Project 2: Mini-Shell and File System Analysis Tool

Sakarya University, System Programming 2026-2027, Term Project 2.
**Submission deadline: 22.12.2026 (SABİS).**

## Team

| Member | Module | Research questions |
|---|---|---|
| S1 @ziyad-alboghdady | Mini-shell and redirection (`shell.c`, `redirection.c`) | RQ1, H4 |
| S2 @AlperYildrm | Directory and inode analysis (`dir_manager.c`) | RQ2, RQ3, H3 |
| S3 @Ammarito9 | File operations and benchmark (`file_ops.c`, `benchmark.c`) | RQ4, H1, H2 |

## Build and run

```sh
make            # builds ./minishell with -Wall -Wextra -Wpedantic
./minishell     # interactive shell
make test       # runs tests/test_suite.sh
make clean
```

## Mini-shell (S1)

`./minishell` reads one command per line (prompt `minishell$ ` on a terminal),
runs it and waits for it. It also reads commands from a pipe or file:
`printf 'echo hi > out.txt\n' | ./minishell`.

Supported syntax:

* Words split on whitespace; `'single'` and `"double"` quotes make one
  argument (`echo "a  b" 'c d'`). Inside `"..."`, `\"` and `\\` are escapes.
* Shell built-ins: `exit [n]` (default: status of the last command), `cd [dir]`.
* Module built-ins: `myls`, `mydu`, `mylink`, `mysymlink`, `myreadlink`,
  `mychmod`, `myumask`, `myunlink`, `myunlink_demo`, `mycat_bench`.
* Anything else is run with `fork()` + `execvp()` + `waitpid()`.
  Not found gives status 127, permission denied 126.
* Empty lines and lines starting with `#` are ignored.

Redirections are applied left to right in the child, before `execvp()`:

| Operator | Meaning | Example |
|---|---|---|
| `>` | stdout to file (create/truncate) | `echo test > out.txt` |
| `>>` | stdout appended to file | `echo more >> out.txt` |
| `<` | stdin from file | `cat < input.txt` |
| `2>` | stderr to file | `ls missing 2> err.txt` |
| `2>&1` | stderr to where stdout points now | `ls . missing > all.txt 2>&1` |
| `N>` | fd N to file (also `N>>`, `N<`) | `sh -c 'echo x >&3' 3> fd3.txt` |

Order matters: `cmd > f 2>&1` puts both streams in `f`, while
`cmd 2>&1 > f` puts only stdout in `f` and stderr on the terminal.
Run `sh tests/e1_redirection.sh` to see the E1 table.

Built-ins can be redirected too: `myls -F > list.txt`.

Known limitations: no pipes (`|`), `&`, `;`, variables or globbing (these
print a syntax error or are passed through literally). A built-in without
redirections runs inside the shell process (so `myumask` keeps its effect).

## Working without blocking each other

* Every built-in has the same signature, defined in `include/builtins.h`:
  `int cmd_xxx(int argc, char *argv[])`, returning 0 on success.
* The table in `src/builtins.c` already connects each name to its function, so
  nobody needs to edit another person's file.
* Until the shell loop works, run a built-in directly:
  `./minishell myls -F somedir`, `./minishell mydu -n somedir`,
  `./minishell mycat_bench src.bin dst.bin`.
* Work on a branch per issue and open a pull request into `main`.
  Keep the build warning-free before merging.

## Layout

```
include/   headers (one per module + builtins.h contract)
src/       sources
tests/     test_suite.sh, testdata/, expected/
doc/       Project_Report.pdf
```
