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

## File operations and benchmark (S3)

| Command | System call | Example |
|---|---|---|
| `mylink source target` | `link()` | `mylink a.txt hard.txt` |
| `mysymlink target link_name` | `symlink()` | `mysymlink a.txt soft.txt` |
| `myreadlink link_name` | `readlink()` | `myreadlink soft.txt` prints `a.txt` |
| `mychmod mode file` | `chmod()` | `mychmod 644 a.txt` (octal, 0-0777) |
| `myumask [mask]` | `umask()` | `myumask 027` sets the mask and shows its effect on a new file; `myumask` prints the current mask |
| `myunlink file` | `unlink()` | `myunlink hard.txt` |
| `myunlink_demo file` | `open()` + `unlink()` + `read()` + `close()` | shows that an unlinked file stays readable through an open descriptor |

`myumask` runs inside the shell process, so the new mask applies to every
later command. Its demo creates `./test.txt` with `O_EXCL` and removes it, so
an existing `test.txt` is never touched.

`mycat_bench` copies a file with one method per run, so each run can be timed
with `/usr/bin/time`:

```sh
minishell$ mycat_bench A src.bin out_a          # read/write, 1 byte
minishell$ mycat_bench B 8192 src.bin out_b     # read/write, buffer in bytes
minishell$ mycat_bench C src.bin out_c          # fgetc/fputc
minishell$ mycat_bench D 8192 src.bin out_d     # fread/fwrite, buffer in bytes
```

The target is created or truncated on every run. Experiment E4:
`sh tests/e4_copy_bench.sh` (after `make`) copies a 100 MiB random file with
all ten method/buffer cases, three runs each, checks every copy with `cmp`,
and writes `doc/results.csv` and `doc/results_mean.csv`. Write-up:
`doc/report_S3.md`.

## Tests

```sh
make test        # or: sh tests/test_suite.sh
```

The suite runs in a temporary directory created with `mktemp -d`, needs no
root, never touches files outside that directory, and prints `PASS:` or
`FAIL:` for every check followed by a summary. It covers the ten minimum
scenarios of the specification (section 7.1): 1-5 shell and redirection,
6-7 `myls`/`mydu`, 8-10 file operations and the benchmark. Test data is
generated by the script itself, so `tests/testdata/` and `tests/expected/`
are empty. The unreadable-directory checks of scenario 7 are skipped when
run as root.

Experiment scripts: `tests/e1_redirection.sh` (E1), `tests/e2_e3_traversal.sh`
and `tests/e2_e3_plot.py` (E2, E3), `tests/e4_copy_bench.sh` (E4).

## Known limitations

* No pipes, `&`, `;`, variable expansion, globbing or job control.
* A module built-in without redirections runs in the shell process.
* `mydu` uses full paths, so entries deeper than `PATH_MAX` are reported as
  errors and skipped.
* `mycat_bench` measures one method per run; timing is done outside the
  program with `/usr/bin/time` and does not include `fsync()` to disk.
* The experiments were run on different machines (see each section of the
  report), so absolute times are only compared within one experiment.

## Layout

```
Makefile
README.md
include/   shell.h, redirection.h, builtins.h, dir_manager.h, file_ops.h, benchmark.h
src/       main.c, shell.c, redirection.c, builtins.c, dir_manager.c, file_ops.c, benchmark.c
tests/     test_suite.sh, experiment scripts, testdata/, expected/
doc/       Project_Report.pdf, per-student sections, results (CSV) and charts
```

Built-ins can also be run without the interactive loop:
`./minishell myls -F dir`, `./minishell mydu -n dir`.
