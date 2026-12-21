# Student 2: Directory and Inode Analysis (RQ2, RQ3, H3)

Author: Alper (`AlperYildrm`). Files: `include/dir_manager.h`,
`src/dir_manager.c`, scenarios 6-7 in `tests/test_suite.sh`, experiment
script `tests/e2_e3_traversal.sh`, chart script `tests/e2_e3_plot.py`,
results in `doc/e2_results.csv`, `doc/e2_results_mean.csv` and
`doc/e3_results.csv`.

*This section is written to be merged into the shared report. Tables and
figures are numbered with an `S2-` prefix; renumber them when the report is
assembled.*

## 1. myls -F

`myls [-F] [directory]` lists one directory (default `.`).

1. `opendir()` opens the stream; on failure the path and `strerror(errno)` are
   printed and the command returns 1.
2. `readdir()` is called in a loop. It returns `NULL` both at the end of the
   directory and on an error, so `errno` is set to 0 before each call and
   checked after a `NULL`.
3. Each name is copied with `strdup()`. The `struct dirent` returned by
   `readdir()` belongs to the stream and may be overwritten by the next call
   or freed by `closedir()`, so `d_name` cannot be kept.
4. With `-F`, `lstat()` is called on `dir/name` and the type decides the
   suffix: `/` directory, `@` symbolic link, `*` regular file with any execute
   bit, plus `|` (FIFO) and `=` (socket) as in `ls -F`.
5. `closedir()` is called **before** sorting and printing; the stream is not
   needed once the names are copied.
6. The names are sorted with `qsort()` and `strcmp()` (byte order, so the
   result does not depend on the locale), printed, and every copy and the
   array are freed.

**Why `lstat()` and not `stat()`.** `stat()` follows a symbolic link and
returns the metadata of its target. A link to a directory would then be shown
as `name/`, and a dangling link would fail with `ENOENT`. `lstat()` returns
the metadata of the link itself, so `S_ISLNK()` is true and the suffix is `@`.
Test scenario 6 checks this with a link next to a directory, an executable
and a plain file. Names that start with `.` are hidden, like `ls` without
`-a`.

## 2. mydu: design

`mydu [-n] [directory]` computes the total **logical** size (`st_size`) of the
regular files in a tree. Logical size is the length of the file in bytes, not
the disk space allocated to it (`st_blocks`). The two differ for sparse files
and because of block rounding; the experiment trees below use sparse files, so
`mydu` reports their full length while almost no blocks are allocated.

**Traversal with a bounded number of `DIR*`.** A recursive walk that keeps the
parent's stream open while it descends holds one `DIR*` (and one file
descriptor) per level, so a deep tree can exhaust the descriptor limit
(`EMFILE`). `mydu` instead keeps a stack of directory **paths**:

```
push(root)
while stack not empty:
    dir = pop()
    opendir(dir)
    for each entry except . and ..:
        lstat(dir/name)
        directory      -> if (st_dev, st_ino) not visited: mark, push path
        regular file   -> count it (see hard links below)
        anything else  -> ignore (symbolic links are never followed)
    closedir(dir)
    free(dir)
```

At most one directory stream is open at any time, whatever the depth. This was
checked by running `mydu` on a 400-level tree with `ulimit -n 12`.

**Hard links.** A hard link is a second directory entry for the same inode, so
every name of the file has the same `(st_dev, st_ino)` pair and the same
`st_size`. Inode numbers are only unique within one file system, which is why
the device number is part of the key. `mydu` stores the pairs in a hash set
(open addressing, kept at most half full) and adds a file's size only the
first time its pair is seen. Only files with `st_nlink > 1` are stored: a file
with one name cannot be met twice, so the set stays small in normal trees.
`mydu -n` turns this tracking off and adds `st_size` for every name; it exists
for experiment E3.

**Directories and cycles.** Because `lstat()` is used, a symbolic link to a
directory (for example a link to `..`) is never entered, so symbolic links
cannot create a cycle. Directories are still tracked by `(st_dev, st_ino)`;
this protects against cases where the same directory is reachable by two
paths without a symbolic link, such as a bind mount.

**Errors.** A directory that cannot be opened or read, or an entry whose
`lstat()` fails, is reported with its path and `strerror(errno)`, counted, and
skipped; the walk continues with the next entry. The totals are still printed
and the exit status is 1. Running out of memory is the only error that stops
the walk.

**Resources.** Every path is either on the stack or freed at once; names,
the stack and both hash sets are freed on every exit path. With
`-fsanitize=address,undefined`, runs on trees with 20 000 files, a 400-level
tree, a 2 100-level tree with an unreadable directory, and invalid arguments
reported no leaks and no memory errors.

**Output.** The total is printed in bytes, KiB and MiB, followed by the
number of directories, counted files, skipped hard links, errors, and the
traversal time measured inside the program with
`clock_gettime(CLOCK_MONOTONIC)` (from the first `lstat()` to the end of the
walk, excluding process start-up and printing).

## 3. Experiments E2 and E3: method

**Environment.**

| Item | Value |
|---|---|
| Operating system | Ubuntu 24.04.5 LTS on WSL 2 (Windows 11) |
| Kernel | 6.6.114.1-microsoft-standard-WSL2 |
| CPU | Intel Core i9-14900HX (32 logical CPUs) |
| File system | ext4 (WSL virtual disk), test trees under `/tmp` |
| Compiler | gcc 13.3.0, flags `-Wall -Wextra -Wpedantic -std=c11 -g` |

**Test data** (`tests/e2_e3_traversal.sh`, in a temporary directory). Every
tree has 10 chains of nested directories under the root; each chain is
*depth* levels deep and every directory in it holds the same number of files.
Files are created with `truncate`, so they have the requested length but are
sparse. Chains are built from the inside out (`mkdir n; mv c n/d; mv n c`), so
the generator never needs a path longer than a few characters and can create
trees deeper than `PATH_MAX`.

**E2: independent variables.** Number of files (1 000, 10 000, 50 000,
100 000 at depth 5, i.e. 51 directories), and depth (1, 10, 100, 500, 2 500
levels with 25 000 files). File size (1 KiB) and the machine are held
constant. **Recorded:** traversal time printed by `mydu`, directories, files
and errors counted by `mydu`, and, as the reference, the numbers of
directories and files reported by `find`. Each tree is measured 3 times and
the mean time is reported.

**E3: independent variable.** Hard-link tracking on (`mydu`) or off
(`mydu -n`). Base tree: 1 000 files of 4 KiB (depth 2). Cases: no hard links;
1 000 symbolic links to the files; one extra hard link for 20% of the files;
one extra link for every file; three extra links for every file. All extra
names are placed in separate directories. **Recorded:** both totals and the
expected correct value, computed independently with
`find -type f -printf '%i %s'`, keeping one line per inode.

**What is not controlled.** The trees are created just before they are
measured, so all metadata is in the page cache and no run reads from the disk.
Dropping the cache needs root, which the test rules do not allow. E2 therefore
measures the cost of the system calls and path lookups, not disk access.

## 4. Results

### 4.1 E2: number of files

Table S2-1: traversal time (ms) at depth 5 (51 directories), 1 KiB files.
`mydu` and `find` counted the same number of directories and files in every
case, and no errors were reported.

| Files | Run 1 | Run 2 | Run 3 | Mean | Per file (µs) | Dirs | Files counted | Errors |
|---|---|---|---|---|---|---|---|---|
| 1 000 | 1.00 | 0.97 | 0.92 | 0.97 | 0.96 | 51 | 1 000 | 0 |
| 10 000 | 8.58 | 7.37 | 7.64 | 7.86 | 0.79 | 51 | 10 000 | 0 |
| 50 000 | 37.10 | 36.74 | 38.62 | 37.49 | 0.75 | 51 | 50 000 | 0 |
| 100 000 | 73.26 | 69.83 | 70.47 | 71.19 | 0.71 | 51 | 100 000 | 0 |

### 4.2 E2: directory depth

Table S2-2: traversal time (ms) with 25 000 files of 1 KiB in 10 chains.
"find" is the reference count of the tree.

| Depth | Run 1 | Run 2 | Run 3 | Mean | Per file (µs) | Dirs (mydu / find) | Files (mydu / find) | Errors |
|---|---|---|---|---|---|---|---|---|
| 1 | 16.90 | 16.59 | 16.95 | 16.81 | 0.67 | 11 / 11 | 25 000 / 25 000 | 0 |
| 10 | 18.65 | 19.34 | 19.26 | 19.08 | 0.76 | 101 / 101 | 25 000 / 25 000 | 0 |
| 100 | 48.08 | 47.62 | 49.30 | 48.33 | 1.93 | 1 001 / 1 001 | 25 000 / 25 000 | 0 |
| 500 | 234.96 | 229.84 | 231.83 | 232.21 | 9.29 | 5 001 / 5 001 | 25 000 / 25 000 | 0 |
| 2 500 | 1957.08 | 1940.39 | 1946.38 | 1947.95 | 95.68 | 20 381 / 25 001 | 20 360 / 25 000 | 30 |

Figure S2-1: mean traversal time against the number of files (a, linear axes)
and against depth (b, logarithmic axes) (`doc/e2_traversal.png`).

![Figure S2-1](e2_traversal.png)

### 4.3 E3: hard-link tracking

Table S2-3: total size computed by `mydu` (tracking on) and `mydu -n`
(tracking off) for 1 000 files of 4 096 bytes. "Expected" is the sum of
`st_size` over distinct inodes, computed with `find`. Deviation is
`mydu -n` minus expected.

| Case | Names | Inodes | Expected (B) | mydu (B) | mydu -n (B) | Deviation (B) | Deviation | Links skipped |
|---|---|---|---|---|---|---|---|---|
| No hard links | 1 000 | 1 000 | 4 096 000 | 4 096 000 | 4 096 000 | 0 | 0% | 0 |
| 1 000 symbolic links, no hard links | 1 000 | 1 000 | 4 096 000 | 4 096 000 | 4 096 000 | 0 | 0% | 0 |
| 20% of files with 1 extra link | 1 200 | 1 000 | 4 096 000 | 4 096 000 | 4 915 200 | 819 200 | +20% | 200 |
| Every file with 1 extra link | 2 000 | 1 000 | 4 096 000 | 4 096 000 | 8 192 000 | 4 096 000 | +100% | 1 000 |
| Every file with 3 extra links | 4 000 | 1 000 | 4 096 000 | 4 096 000 | 16 384 000 | 12 288 000 | +300% | 3 000 |

Figure S2-2: expected value, `mydu` and `mydu -n` for each case
(`doc/e3_hardlinks.png`).

![Figure S2-2](e3_hardlinks.png)

The mean traversal times of the E3 trees were 0.63-2.42 ms with tracking on
and off; the largest difference between the two was 0.29 ms (every file with
3 extra links: 2.42 ms on, 2.13 ms off). This is the same size as the run-to-run
variation of E2, so the cost of the hash set is not measurable at this size.

## 5. Discussion

**Number of files (RQ2).** At a fixed depth the time grows linearly with the
number of files: 100 times more files took 73 times longer (0.97 → 71.19 ms),
and the cost per file stayed between 0.71 and 0.96 µs (Figure S2-1a). Each
file costs one `readdir()` entry, one `malloc`ed path and one `lstat()`; the
per-directory work (`opendir()`, `closedir()`) is the same in every row
because the number of directories is fixed at 51. The slightly higher cost per
file for 1 000 files comes from that fixed per-directory work being shared by
fewer files.

**Depth (RQ2).** With the same 25 000 files, going from depth 1 to 500 made
the traversal 14 times slower (16.81 → 232.21 ms), and the cost per file rose
from 0.67 to 9.29 µs. The cause is path resolution. `mydu` passes a full path
to every `lstat()` and `opendir()`, and the kernel resolves a path one
component at a time. A file at level *k* has a path of about *k* components,
and the files are spread evenly over the levels, so the average lookup walks
about *depth / 2* components. Subtracting the cost at depth 1 (0.67 µs) and
dividing by the average level of a file gives an extra 0.025 µs per level at
depth 100, 0.034 µs at depth 500 and 0.093 µs at depth 2 500 (average level
about 1 018 for the files that were counted). So the time grows faster than
linearly with depth: deeper files have more components to resolve, and each
component also costs more in deeper trees. Depth also increases the number of
directories (11 → 5 001 up to depth 500), each with its own
`opendir()`/`closedir()`. Possible causes of the rising cost per component
are the length of the strings (paths of up to 4 KiB are built by
`join_path()` and copied into the kernel by every system call) and the long
chain of dentries walked per lookup no longer fitting in the CPU caches; these
were not measured separately.

**Errors (RQ2).** No errors occurred up to depth 500. At depth 2 500 every
chain crosses `PATH_MAX` (4 096 bytes, including the final `'\0'`) at about
level 2 038, because every level adds 2 bytes (`/d`). There `lstat()` failed
with `ENAMETOOLONG` ("File name too long"), 3 times per chain and 30 times in
total. `mydu` reported every failure with its path, skipped the entry and
continued with the other chains, as the specification requires, but
everything below the failing level was not visited: 4 620 directories and
4 640 files (18.6% of the files) are missing from the total. `find` counted the
whole tree because it moves into each directory and uses short relative
names. The number of errors therefore does not grow gradually with depth: it
is zero until the path length crosses `PATH_MAX`, and then every deeper entry
is lost.

**H3 is supported.** With tracking off, the total was inflated in every case
that contained hard links, and the deviation was exactly
*(number of names − number of inodes) × 4 096 bytes*: +20% when 20% of the
files had a second name, +100% with one extra name per file and +300% with
three (Table S2-3). With tracking on, `mydu` matched the expected value in all
five cases, and the number of skipped names equals the number of extra links.
The deviation appears only when the same inode has more than one directory
entry **inside the measured tree**: without hard links both modes give the
same result, and symbolic links did not inflate either total, because
`lstat()` reports them as links and they are not followed. This matches the
wording of H3 ("may be inflated").

**Variation between runs.** The spread (largest minus smallest run, divided by
the mean) was 0.9-5.0% for most trees and 8.4% and 15.4% for the two
shortest runs (1 000 and 10 000 files, under 10 ms). Short runs are affected
most by scheduling of other processes on the host and in the WSL 2 virtual
machine, by CPU frequency changes, and by the state of the CPU caches. The
trend in both series is much larger than this variation.

**Limitations.** All metadata was in the page cache, so the times show the
cost of system calls and path lookups, not of disk access; a cold cache would
add disk reads, but dropping the cache needs root. The system ran under WSL 2,
so the results should not be generalised to a native Linux machine without
measuring there. Only 3 runs were made per tree. Directory hard links cannot
be created on Linux and a bind-mount cycle needs root, so the directory
`(st_dev, st_ino)` check was not exercised by an actual cycle; the symbolic
link to `..` in test scenario 7 only shows that links are not followed.

## 6. Answers to RQ2 and RQ3

**RQ2.** Traversal time grows linearly with the number of files
(about 0.7-1.0 µs per file at depth 5 on this machine). With the number of
files fixed, it grows faster than linearly with depth, because every
path-based system call resolves the whole path; from depth 1 to 500 the cost
per file rose 14 times, and to depth 2 500 about 140 times.
The counts of directories and files were always equal to those of `find`, and
no errors occurred until paths reached `PATH_MAX`. Beyond that, `mydu`
reported `ENAMETOOLONG` for each chain and continued, but the deeper part of
the tree was missing from the result.

**RQ3.** Without hard-link tracking, every additional name of a file adds its
size again. The deviation is exactly the sum of `st_size × (names − 1)` over
the files that have several names in the tree: 0% without hard links,
+20%, +100% and +300% in the tested trees. Tracking by `(st_dev, st_ino)`
removed the deviation completely, at no measurable cost.

**Possible improvement.** Calling `fstatat(dirfd(dp), name, &sb,
AT_SYMLINK_NOFOLLOW)` instead of `lstat(dir/name)` would make the cost of each
file independent of its depth and avoid `PATH_MAX` for files, while still
keeping only one `DIR*` open. Directories would still be opened by full path,
so the limit would remain for them unless the walk also used `openat()`.

## 7. Tests (scenarios 6-7)

| Scenario | What is checked |
|---|---|
| 6 | `myls -F` on a directory with a subdirectory, a symbolic link, an executable script, a plain file and a hidden file: exact output `file`, `link@`, `run.sh*`, `sub/` (hidden file not listed). Without an argument it lists `.`. A missing directory gives a non-zero status and an error that names the path. |
| 7 | Tree with nested directories, two hard links to one 1 000-byte file, a symbolic link and a symbolic link to `..`: `mydu` = 3 500 bytes, 4 directories, 2 hard links skipped; `mydu -n` = 5 500 bytes, 5 files. A missing directory is reported. An unreadable directory gives a non-zero status, is named in the error, and the rest of the tree is still counted (skipped when run as root). |

All tests run in a temporary directory and need no root privileges.
