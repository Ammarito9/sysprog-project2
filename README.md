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

## Directory and inode analysis (S2)

`myls [-F] [directory]` lists a directory (default `.`), sorted by name
(byte order, `strcmp`). Names starting with `.` are hidden, like `ls`.
With `-F`, a suffix shows the type, taken from `lstat()` so a symbolic link
is shown as a link:

| Suffix | Type |
|---|---|
| `/` | directory |
| `@` | symbolic link (also a link to a directory) |
| `*` | executable regular file |
| `\|` / `=` | FIFO / socket |

```sh
minishell$ myls -F s6
file
link@
run.sh*
sub/
```

`mydu [-n] [directory]` adds up the logical size (`st_size`) of every regular
file in the tree. Symbolic links are not followed, `.` and `..` are skipped,
and hard-linked files and visited directories are tracked by
`(st_dev, st_ino)`, so a file with several names is counted once.
`-n` turns hard-link tracking off (used in experiment E3):

```sh
minishell$ mydu s7
Total: 3500 bytes (3.42 KiB, 0.00 MiB)
Directories: 4
Regular files: 3
Hard links skipped: 2
Hard-link tracking: on
Errors: 0
Time: 0.000045 s
minishell$ mydu -n s7
Total: 5500 bytes (5.37 KiB, 0.01 MiB)
...
```

Errors (unreadable directory, failed `lstat()`) are printed with the path and
the walk continues; the exit status is then 1. Only one `DIR*` is open at a
time: subdirectory paths are stored and visited after `closedir()`.

Experiments: `sh tests/e2_e3_traversal.sh` (after `make`) writes
`doc/e2_results.csv`, `doc/e2_results_mean.csv` and `doc/e3_results.csv`;
`python tests/e2_e3_plot.py` draws `doc/e2_traversal.png` and
`doc/e3_hardlinks.png` (needs matplotlib). Write-up: `doc/report_S2.md`.

Known limitations: `mydu` builds full paths, so entries whose path is longer
than `PATH_MAX` (4096 bytes on Linux) fail with `File name too long` and are
reported as errors. Only regular files are counted (no directory sizes, no
allocated blocks).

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
