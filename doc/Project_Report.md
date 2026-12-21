---
title: "Custom Mini-Shell and File System Analysis Tool"
subtitle: "System Programming 2026-2027, Term Project 2 - Sakarya University, Software Engineering"
---

<div class="team">

| Member | Student number | Module |
|---|---|---|
| Student 1: Ziyad Alboghdady | B231202560 | Mini-shell and redirection |
| Student 2: Alper Yıldırım | B231202001 | Directory and inode analysis |
| Student 3: Ammar Al Baghajati | B231202553 | File operations and I/O benchmark |

</div>

## 1. Problem definition and objective

The project is a C program for Linux, `minishell`, that runs external commands
with redirected standard streams and also contains its own file system tools.
It brings several system programming problems into one program: creating and
waiting for processes, changing file descriptors without disturbing the
parent, walking a directory tree without counting any file twice, working with
links and permissions, and choosing an I/O strategy. Each problem is examined
with a measurable research question (RQ1-RQ4) and a hypothesis (H1-H4) that is
tested in an experiment (E1-E4), not assumed to be true.

## 2. Technical background

* **Processes.** `fork()` duplicates the calling process. `execvp()` replaces
  the child's program and searches `PATH`. `waitpid()` blocks the parent until
  the child ends and returns its status.
* **File descriptors.** A descriptor is an index into the process's descriptor
  table. Each entry points to an *open file description* that holds the offset
  and flags. `dup2(old, new)` makes `new` point to the same description as
  `old` *at the moment of the call*. Descriptors survive `execvp()`, which is
  how redirection reaches the new program.
* **Metadata.** `stat()` follows symbolic links and `lstat()` does not. A file
  is identified by `(st_dev, st_ino)`, because inode numbers are only unique
  within one file system. `st_size` is the logical size and `st_nlink` is the
  number of directory entries (hard links).
* **Links.** `link()` adds a directory entry for an existing inode.
  `symlink()` creates a new inode that stores a path. `unlink()` removes one
  name, and the inode is freed when no names and no open descriptors remain.
* **Buffering.** Every `read()`/`write()` is a system call with a fixed cost.
  The stdio functions (`fgetc`, `fread`, ...) collect data in a user-space
  buffer and make system calls only when that buffer is empty or full.

## 3. System architecture

```
main.c        no arguments -> shell_loop();  "minishell <builtin> args" -> run that built-in
shell.c       getline -> parse_line -> execute_command -> free_command          (S1)
redirection.c apply_redirections(): open + dup2 + close, left to right           (S1)
builtins.c    table: name -> int cmd_xxx(int argc, char *argv[])                 (shared)
dir_manager.c myls, mydu                                                         (S2)
file_ops.c    mylink, mysymlink, myreadlink, mychmod, myumask, myunlink, demo    (S3)
benchmark.c   mycat_bench A | B size | C | D size                                (S3)
```

Figure 1: Modules and data flow.

The shared contract (`include/builtins.h`) gave every built-in the same
signature. The shell finds a built-in by name, so each student could build
and test their own module from the first day without waiting for the others.
`./minishell myls -F dir` runs a built-in directly, without the interactive
loop.

: Table 1: Task allocation.

| Member | Implementation | Experiment |
|---|---|---|
| S1 | parsing, `fork`/`execvp`/`waitpid`, `>`, `>>`, `<`, `2>`, `2>&1`, `N>` | E1 (RQ1, H4) |
| S2 | `myls -F`, `mydu`, inode tracking | E2, E3 (RQ2, RQ3, H3) |
| S3 | link/symlink/readlink/chmod/umask/unlink, `mycat_bench` | E4 (RQ4, H1, H2) |
| All | integration, Makefile, README, `tests/test_suite.sh`, report | consistency checks |

## 4. Design decisions

**Parsing.** The line is scanned once. `'...'` is copied literally and `"..."`
accepts only `\"` and `\\` as escapes. Adjacent pieces join into one word.
Redirection operators are recognised only outside quotes. A number belongs to
an operator only when it is directly followed by `<` or `>`, so `echo 12`
keeps `12` as an argument. Redirections are stored in the order they are
typed. A missing file name, an unclosed quote and the unsupported `|`, `&`,
`;` print a syntax error, and the shell continues.

**Process model.** `exit` and `cd` run in the shell process. Module built-ins
also run in the shell process when there is no redirection, so `myumask`
changes the shell's own mask, which later commands inherit. With a
redirection, they run in a child, because the shell's descriptors must never
change. External commands always run in a child: the child resets
`SIGINT`/`SIGQUIT`, applies the redirections and calls `execvp()`, and the
parent calls `waitpid()`. A failed `execvp()` exits with 127 (`ENOENT`) or 126
(any other error, such as permission denied), like `sh`. `fflush(NULL)` before
every `fork()` stops buffered output from being printed twice.

**Redirection order.** `apply_redirections()` runs in the child after
`fork()`, before `execvp()`. For `N> f` it calls `open()`, then `dup2(fd, N)`,
then `close(fd)` (with `O_APPEND` for `>>` and `O_RDONLY` for `<`). For `N>&M`
it checks that `M` is open and calls `dup2(M, N)`. The temporary descriptor
is always closed. If `open()` or `dup2()` fails, the child prints the error
and exits with status 1.

**Directory listing.** `myls` copies each `d_name` with `strdup()`, because
the `dirent` may be overwritten by the next `readdir()`. It closes the stream,
sorts the copies with `qsort`/`strcmp` (byte order) and prints them. The
suffix comes from `lstat()`: `/` directory, `@` symbolic link, `*` executable
regular file. With `stat()`, a link to a directory would wrongly get `/`.

**Inode tracking and bounded `DIR*`.** `mydu` keeps a stack of directory
*paths*. It pops a path, reads the whole directory, pushes the
subdirectories, and closes the stream before it opens the next one. So only
one `DIR*` is open, however deep the tree is (checked with `ulimit -n 12` on a
400-level tree). Regular files with `st_nlink > 1` and all directories go into
hash sets keyed by `(st_dev, st_ino)`. A file whose key is already in the set
is not counted again. Symbolic links are never followed. Errors are printed
with the path and counted, and the walk continues. `-n` turns hard-link
tracking off for E3.

**File operations.** Modes and masks are parsed with `strtol(s, &end, 8)`.
The input is rejected unless digits were read, the whole string was used,
and the value is at most `0777`. `myreadlink` adds the missing `'\0'` itself
and doubles its buffer while the result fills it. `myunlink_demo` opens the
file, unlinks it, and shows four things: `stat()` on the name fails,
`fstat()` on the descriptor reports `st_nlink = 0`, `read()` still returns
the data, and `close()` releases the inode.

**Resource management.** Every allocation is freed on every path, including
the parser's error paths. Descriptors and `DIR*` streams are closed after
use. The build has no warnings with `-Wall -Wextra -Wpedantic`. The whole test
suite runs without errors under `-fsanitize=address,undefined`. A shell
session that uses every command shows no leaks under
`valgrind --leak-check=full --track-fds=yes`.

## 5. Experimental method

: Table 2: Experiments.

| | Question / hypothesis | Independent variable | Recorded outcome | Held constant |
|---|---|---|---|---|
| E1 | RQ1, H4 | order of redirection operators | stdout and stderr targets, file and terminal contents, comparison with bash | command `sh -c 'echo OUT; echo ERR >&2'`, new empty directory |
| E2 | RQ2 | number of files (1 000 to 100 000 at depth 5); depth (1 to 2 500 with 25 000 files) | traversal time (`CLOCK_MONOTONIC` inside `mydu`), counts compared with `find`, errors | 1 KiB sparse files, 10 directory chains |
| E3 | RQ3, H3 | hard-link tracking on/off | `mydu` and `mydu -n` totals against the expected value from `find` (one line per inode) | 1 000 files of 4 096 B |
| E4 | RQ4, H1, H2 | method (A-D) and buffer (128 B to 64 KiB) | real/user/sys time from `/usr/bin/time -f "%e %U %S"`, `cmp` of every copy | 100 MiB random source |

Every timed case was run 3 times and the mean is reported. E1 is
deterministic and gave the same result on every run. Each experiment was run
on one machine:

* E1: Ubuntu 24.04.5 LTS, Linux 6.18, x86_64, ext4.
* E2 and E3: Ubuntu 24.04.5 under WSL 2 (Linux 6.6), Intel i9-14900HX, ext4
  virtual disk.
* E4: Ubuntu 24.04.5, Linux 7.0, Intel i7-12700H, ext4 on SSD.

All builds used gcc 13.3.0. Times are compared only within one experiment.

The test trees and the E4 source were created just before measuring, so
they were in the page cache. Dropping the cache needs root, which the test
rules do not allow. So E2 and E4 measure system-call and copying cost, not
disk speed. The E4 time covers the whole process, including the final flush
done by `fclose()`, but not writing the data to disk (no `fsync()`). E4 uses
100 MiB instead of the minimum 20 MiB: at 20 MiB the buffered runs took about
0.02 s, which is close to the 0.01 s resolution of `/usr/bin/time`.

## 6. Results

: Table 3: E1, targets of stdout and stderr (`cmd` writes `OUT` to stdout and `ERR` to stderr).

| # | Command line | stdout | stderr | out.txt | Terminal | Same as bash |
|---|---|---|---|---|---|---|
| 1 | `cmd > out.txt` | out.txt | terminal | OUT | ERR | yes |
| 2 | `cmd > out.txt 2>&1` | out.txt | out.txt | OUT / ERR | (empty) | yes |
| 3 | `cmd 2>&1 > out.txt` | out.txt | terminal | OUT | ERR | yes |
| 4 | `cmd 2> out.txt` | terminal | out.txt | ERR | OUT | yes |
| 5 | `cmd > out.txt 2> out.txt` | overwritten | out.txt | ERR | (empty) | yes |
| 6 | `cmd 2>&1` | terminal | terminal | (empty) | OUT / ERR | yes |

: Table 4: E2, mean traversal time. `mydu` counted the same directories and files as `find` in every row except depth 2 500.

| Files | Depth | Mean (ms) | µs per file | Dirs (mydu / find) | Files counted | Errors |
|---|---|---|---|---|---|---|
| 1 000 | 5 | 0.97 | 0.96 | 51 / 51 | 1 000 | 0 |
| 10 000 | 5 | 7.86 | 0.79 | 51 / 51 | 10 000 | 0 |
| 50 000 | 5 | 37.49 | 0.75 | 51 / 51 | 50 000 | 0 |
| 100 000 | 5 | 71.19 | 0.71 | 51 / 51 | 100 000 | 0 |
| 25 000 | 1 | 16.81 | 0.67 | 11 / 11 | 25 000 | 0 |
| 25 000 | 10 | 19.08 | 0.76 | 101 / 101 | 25 000 | 0 |
| 25 000 | 100 | 48.33 | 1.93 | 1 001 / 1 001 | 25 000 | 0 |
| 25 000 | 500 | 232.21 | 9.29 | 5 001 / 5 001 | 25 000 | 0 |
| 25 000 | 2 500 | 1 947.95 | 95.68 | 20 381 / 25 001 | 20 360 | 30 |

![Figure 2: E2, mean traversal time against the number of files (a) and against depth (b, log axes).](e2_traversal.png){width=95%}

: Table 5: E3, total size of 1 000 files of 4 096 B (expected 4 096 000 B in every case).

| Case | Names | mydu (B) | mydu -n (B) | Deviation of -n | Links skipped |
|---|---|---|---|---|---|
| No hard links | 1 000 | 4 096 000 | 4 096 000 | 0% | 0 |
| 1 000 symbolic links | 1 000 | 4 096 000 | 4 096 000 | 0% | 0 |
| 20% of files with 1 extra link | 1 200 | 4 096 000 | 4 915 200 | +20% | 200 |
| Every file with 1 extra link | 2 000 | 4 096 000 | 8 192 000 | +100% | 1 000 |
| Every file with 3 extra links | 4 000 | 4 096 000 | 16 384 000 | +300% | 3 000 |

![Figure 3: E3, expected total, mydu and mydu -n per case.](e3_hardlinks.png){width=80%}

: Table 6: E4, real time (s) per run and mean real/user/sys time (s), 100 MiB. `cmp` found no difference in any of the 30 copies.

| Method / buffer | Run 1 | Run 2 | Run 3 | Mean real | Mean user | Mean sys |
|---|---|---|---|---|---|---|
| A read/write, 1 B | 45.39 | 48.66 | 46.51 | 46.853 | 7.420 | 38.063 |
| C fgetc/fputc | 0.39 | 0.43 | 0.39 | 0.403 | 0.273 | 0.063 |
| B read/write, 128 B | 0.47 | 0.44 | 0.46 | 0.457 | 0.053 | 0.353 |
| B read/write, 1 KiB | 0.15 | 0.18 | 0.15 | 0.160 | 0.003 | 0.100 |
| B read/write, 8 KiB | 0.11 | 0.10 | 0.10 | 0.103 | 0.000 | 0.050 |
| B read/write, 64 KiB | 0.12 | 0.09 | 0.10 | 0.103 | 0.000 | 0.040 |
| D fread/fwrite, 128 B | 0.12 | 0.12 | 0.13 | 0.123 | 0.017 | 0.063 |
| D fread/fwrite, 1 KiB | 0.15 | 0.11 | 0.12 | 0.127 | 0.003 | 0.063 |
| D fread/fwrite, 8 KiB | 0.11 | 0.11 | 0.12 | 0.113 | 0.000 | 0.060 |
| D fread/fwrite, 64 KiB | 0.11 | 0.09 | 0.10 | 0.100 | 0.000 | 0.050 |

<div class="figrow">

![Figure 4: E4, real time against buffer size (log x axis).](e4_buffer_size.png)

![Figure 5: E4, real time per method (log y axis).](e4_methods.png)

</div>

## 7. Discussion

**H4 is supported (E1).** Cases 2 and 3 (Table 3) use the same two operators
in a different order, and stderr ends up in a different place. With
`> out.txt 2>&1`, fd 1 points to `out.txt` first, and then `dup2(1, 2)`
copies that. With `2>&1 > out.txt`, `dup2(1, 2)` copies the terminal, and
changing fd 1 afterwards does not affect fd 2. `2>&1` copies where stdout
points *now*. It does not link the two streams for the future. Case 5 shows
the role of the open file description. Opening `out.txt` twice gives two
offsets that both start at 0, so `ERR` overwrites `OUT`. In case 2 both
descriptors share one description and one offset, so the lines follow each
other. All six cases matched bash.

**RQ2 (E2).** At a fixed depth, time grows linearly with the number of files,
at about 0.7-1.0 µs per file (Figure 2a). Each file costs one `readdir()`
entry, one path allocation and one `lstat()`. With the number of files fixed,
time grows faster than linearly with depth (Figure 2b). From depth 1 to 500,
the cost per file rose 14 times, because every `lstat()` and `opendir()` gets
a full path that the kernel resolves one component at a time. Errors stay at
zero until a path reaches `PATH_MAX` (4 096 B). At depth 2 500, `lstat()`
failed with `ENAMETOOLONG` 30 times. `mydu` reported each error and continued,
but 18.6% of the files below those points were missing from the total. `find`
avoids this by using relative names. Calling `fstatat()` on `dirfd()` would
remove both the depth cost and the limit.

**H3 is supported (E3).** Without tracking, the deviation was exactly
(names − inodes) × 4 096 B: +20%, +100% and +300% (Table 5). With tracking,
`mydu` matched the expected value in every case, at no measurable extra time
(at most 0.29 ms, within run-to-run variation). Symbolic links did not inflate
either total, because `lstat()` reports them as links and they are not
followed. The directory `(st_dev, st_ino)` check was not exercised by a real
cycle. Linux does not allow hard links to directories, and a bind mount needs
root.

**H1 is supported (E4).** One byte per call took 46.85 s, against 0.457 s
with 128 B and 0.103 s with 8 KiB (Table 6). Method A makes about 210 million
system calls for 100 MiB, against about 26 000 with 8 KiB, and 81% of its
time is system time.

**H2 is supported (E4).** With `read()`/`write()`, going from 128 B to 1 KiB
saved 65% of the time, 1 KiB to 8 KiB saved 36%, and 8 KiB to 64 KiB saved
nothing (Figure 4). Once there are few system calls, the remaining cost is
copying the bytes, and that depends on the file size, not the buffer size.
`fread()`/`fwrite()` is almost flat from 128 B upwards, because the library's
own buffer (about 4 KiB) decides how many system calls are made. For the same
reason, `fgetc`/`fputc` is about 116 times faster than method A, although both
move one byte at a time.

**RQ4.** The difference between the two families comes from the number of
system calls, not from which API is used. At 8 KiB and above, both perform
the same (about 0.10 s). Below that, stdio is faster because of its internal
buffer.

**Variation and limitations.** Runs differed by about 1-5% in E2, and by up
to 15% for runs shorter than 10 ms. Method A varied by up to 7% (3.3 s). The
buffered E4 runs varied by at most 0.04 s, which is only a few times the timer
resolution. Likely causes are other processes, CPU frequency changes and
kernel write-back from the previous run. All data was in the page cache. E2
and E3 ran under WSL 2. Only 3 runs were made per case. The experiments used
three different machines. So the absolute numbers apply only to these
environments.

## 8. Conclusion and future work

The shell applies redirections left to right in the child and never changes
its own descriptors. Its behaviour matched bash in every E1 case. `mydu`
counts every inode once with only one `DIR*` open. Copying speed is set by the
number of system calls, and buffering beyond about 8 KiB brings no further
gain. All 94 automated checks (the ten required scenarios) pass. The main
lessons were that `dup2()` copies a target instead of linking two
descriptors, that `lstat()` and `(st_dev, st_ino)` are both needed for a
correct size total, and that measurements are useful only together with their
environment and resolution. Possible extensions are pipes and background
jobs, `fstatat()`/`openat()` in `mydu` to remove the `PATH_MAX` limit,
cold-cache measurements with `fsync()`, and more runs per case.
