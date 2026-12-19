# Student 3: File and Link Operations and I/O Buffering Benchmark (RQ4, H1, H2)

Author: Ammar (`Ammarito9`). Files: `include/file_ops.h`, `src/file_ops.c`,
`include/benchmark.h`, `src/benchmark.c`, scenarios 8-10 in
`tests/test_suite.sh`, experiment script `tests/e4_copy_bench.sh`, results in
`doc/results.csv` and `doc/results_mean.csv`.

*This section is written to be merged into the shared report. Tables and
figures are numbered with an `S3-` prefix; renumber them when the report is
assembled.*

## 1. File and link operations

All commands follow the built-in contract `int cmd_xxx(int argc, char *argv[])`
and return 0 on success and 1 on any error. Every failed system call is
reported with `perror()` or a message that names the path.

| Command | System call | Notes |
|---|---|---|
| `mylink source target` | `link()` | Creates a second directory entry for the same inode; the link count goes from 1 to 2. |
| `mysymlink target link_name` | `symlink()` | The target text is stored as is. A relative target is resolved from the directory that contains the link, not from the current directory. |
| `myreadlink link_name` | `readlink()` | `readlink()` does not add `'\0'`, so the program terminates the buffer itself. The buffer starts at 256 bytes and is doubled while the result fills it, so long targets are never truncated. |
| `mychmod mode file` | `chmod()` | The mode is parsed with `strtol(..., 8)`. Input is rejected unless at least one digit was read (`end != str`), the whole string was used (`*end == '\0'`), and the value is between 0 and 0777. So `64x`, `999` and the empty string fail instead of silently becoming another mode. |
| `myumask [mask]` | `umask()` | See below. |
| `myunlink file` | `unlink()` | Removes one name; the data stays as long as another name or an open descriptor refers to the inode. |

**`myumask` and why it must be a built-in.** The file creation mask is a
property of a process and is inherited by its children. If `myumask` ran as a
child process, the new mask would disappear when that child exits and the
shell would never see it. Running it as a built-in inside the shell process
makes the change persist for every later command. For example, `myumask 027`
followed by `myumask` prints `27` inside `minishell`.

`umask()` always sets a new mask and returns the old one. Without an argument,
the command calls `umask(0)` to read the current mask and immediately restores
it. With an argument (octal, parsed like `mychmod`), it sets the mask and then
demonstrates the effect: it creates `./test.txt` with mode `0666` using
`O_CREAT | O_EXCL`, reads the resulting permissions with `stat()`, prints the
old mask, the new mask, the requested mode and the actual mode, and removes the
file. `O_EXCL` makes `open()` fail if `test.txt` already exists, so a user's
file is never truncated or deleted, and the printed mode is always that of a
newly created file. Example for mask `027`: requested `0666`, actual
`0640 = 0666 & ~0027`.

### 1.1 unlink() while a descriptor is open

`myunlink_demo file` shows that removing a name does not remove an open file:

1. `stat(file)` records the inode and the link count before removal.
2. `open(file, O_RDONLY)`.
3. `unlink(file)`.
4. `stat(file)` is called again and must fail (`ENOENT`): the name is gone
   from the directory.
5. `fstat(fd)` on the still-open descriptor reports link count 0 and the same
   inode number as in step 1.
6. `read(fd, ...)` still returns the original data.
7. `close(fd)`; at this point the kernel frees the inode and its data blocks,
   because there is no name and no open descriptor left.

Example output:

```
Number of links before unlink: 1
Name is gone
Number of links after unlink: 0
inode (file)=712739, inode (name)=712739
the content of the file:
  hello data
the file released!
```

Step 4 proves the name is absent; steps 5 and 6 prove continued access through
the descriptor. This is the distinction required by the specification.

## 2. Design of mycat_bench

```
mycat_bench A source target
mycat_bench C source target
mycat_bench B <buffer_size> source target
mycat_bench D <buffer_size> source target
```

One invocation measures exactly one method and one buffer size, so it can be
timed from outside with `/usr/bin/time`. The buffer size is parsed with
`strtol()` and must be a positive integer. Wrong argument counts, unknown
methods and invalid sizes print a usage message and return 1.

| Method | Implementation |
|---|---|
| A: byte-level system calls | `read(fd, &c, 1)` / `write(fd, &c, 1)` |
| B: buffered system calls | `read()` / `write()` with a `malloc`ed buffer of 128 B, 1 KiB, 8 KiB or 64 KiB |
| C: character-level stdio | `fgetc()` / `fputc()`; the variable is an `int`, so byte `0xFF` (255) is not confused with `EOF` (-1) |
| D: buffered stdio | `fread()` / `fwrite()` with the same four buffer sizes |

**Targets are recreated** on every run: system-call methods open the target
with `O_WRONLY | O_CREAT | O_TRUNC, 0666`, stdio methods with `fopen(target, "w+")`.

**Short reads and writes (A, B).** `read()` returns the number of bytes read,
0 at end of file and -1 on error; the three cases are handled separately. A
successful `write()` may write fewer bytes than requested. Method B therefore
keeps a running total and calls `write(fd, buf + total, n - total)` until all
`n` bytes read in this iteration have been written. Any -1 from `read()` or
`write()` is reported and the copy stops with status 1, after the buffer is
freed and both descriptors are closed.

**Errors in stdio (C, D).** In C, every `fputc()` result is checked for
`EOF`. In D, `ferror()` is checked on the source after each `fread()` and on
the target after each `fwrite()`. Write errors are therefore detected
**before** `fclose()`. The return value of
`fclose()` is also checked, because buffered data is only written during the
final flush and an error can appear there.

## 3. Experiment E4: method

**Environment.** *(fill in from the commands in brackets)*

| Item | Value |
|---|---|
| Operating system | Ubuntu 24.04.5 LTS |
| Kernel | 7.0.0-44-generic |
| CPU | 12th Gen Intel(R) Core(TM) i7-12700H |
| File system | ext4 |
| Disk | SSD |
| Compiler | gcc (Ubuntu 13.3.0-6ubuntu2~24.04.2) 13.3.0, flags `-Wall -Wextra -Wpedantic -std=c11 -g` |

**Procedure** (`tests/e4_copy_bench.sh`):

* Source: 104 857 600 bytes (100 MiB) from `/dev/urandom`, created in a
  temporary directory. The specification asks for at least 20 MiB; 100 MiB was
  chosen because at 20 MiB most buffered runs took 0.02 s, too close to the
  0.01 s resolution of `/usr/bin/time` to compare the buffer sizes.
* Cases: A, C, B and D with 128 B, 1 KiB, 8 KiB and 64 KiB (10 cases).
* Each case runs 3 times. Command:
  `/usr/bin/time -f "%e %U %S" -o t.txt ./minishell mycat_bench <method> [size] src.bin out`
  where `%e`, `%U` and `%S` are real, user and system time in seconds.
* After every run, `cmp -s src.bin out` verifies that the copy has the same
  size and content as the source. No run reported a mismatch.
* Raw values go to `doc/results.csv`; means per case are computed with `awk`
  into `doc/results_mean.csv`.

**What the measurement covers.** The time is for the whole `minishell`
process: start-up, `open()`/`fopen()`, the copy loop, and `close()`/`fclose()`.
For the stdio methods it **includes** the final buffer flush done by
`fclose()`. It does **not** include writing the data to the physical disk:
no `fsync()` is called, so the written data may still be in the kernel page
cache when the process exits. The source file was just created, so it is also
read from the page cache in every run. E4 therefore measures the cost of the
system calls and the copying, not disk speed.

## 4. Results

Table S3-1: real time (s) for every run, 100 MiB source.

| Method / Buffer | Run 1 | Run 2 | Run 3 | Mean |
|---|---|---|---|---|
| read/write - 1 B (A) | 45.39 | 48.66 | 46.51 | 46.853 |
| fgetc/fputc (C) | 0.39 | 0.43 | 0.39 | 0.403 |
| read/write - 128 B | 0.47 | 0.44 | 0.46 | 0.457 |
| read/write - 1 KiB | 0.15 | 0.18 | 0.15 | 0.160 |
| read/write - 8 KiB | 0.11 | 0.10 | 0.10 | 0.103 |
| read/write - 64 KiB | 0.12 | 0.09 | 0.10 | 0.103 |
| fread/fwrite - 128 B | 0.12 | 0.12 | 0.13 | 0.123 |
| fread/fwrite - 1 KiB | 0.15 | 0.11 | 0.12 | 0.127 |
| fread/fwrite - 8 KiB | 0.11 | 0.11 | 0.12 | 0.113 |
| fread/fwrite - 64 KiB | 0.11 | 0.09 | 0.10 | 0.100 |

Table S3-2: mean real, user and system time (s).

| Method / Buffer | real | user | sys |
|---|---|---|---|
| read/write - 1 B (A) | 46.853 | 7.420 | 38.063 |
| fgetc/fputc (C) | 0.403 | 0.273 | 0.063 |
| read/write - 128 B | 0.457 | 0.053 | 0.353 |
| read/write - 1 KiB | 0.160 | 0.003 | 0.100 |
| read/write - 8 KiB | 0.103 | 0.000 | 0.050 |
| read/write - 64 KiB | 0.103 | 0.000 | 0.040 |
| fread/fwrite - 128 B | 0.123 | 0.017 | 0.063 |
| fread/fwrite - 1 KiB | 0.127 | 0.003 | 0.063 |
| fread/fwrite - 8 KiB | 0.113 | 0.000 | 0.060 |
| fread/fwrite - 64 KiB | 0.100 | 0.000 | 0.050 |

Figure S3-1: real time against buffer size for read/write and fread/fwrite
(`doc/e4_buffer_size.png`, logarithmic x axis).

![Figure S3-1](e4_buffer_size.png)

Figure S3-2: real time of the four methods (`doc/e4_methods.png`,
logarithmic y axis).

![Figure S3-2](e4_methods.png)

## 5. Discussion

**H1 is supported.** Copying one byte per `read()`/`write()` took 46.85 s on
average, against 0.457 s with a 128-byte buffer (about 103 times slower) and
0.103 s with 8 KiB (about 455 times slower). The cause is the number of system
calls. For 100 MiB, method A makes about 210 million calls (one `read()` and
one `write()` per byte); with 128 B it makes about 1.6 million, and with 8 KiB
about 26 000. Each system call has a fixed cost: the switch from user mode to
kernel mode and back, argument checking, and locating the file. With one byte
per call this fixed cost is paid for every byte. This is visible in Table S3-2:
38.06 s of A's 46.85 s (81%) is system time.

**H2 is supported.** With `read()`/`write()`, going from 128 B to 1 KiB cut the
time by 65% (0.457 → 0.160 s), from 1 KiB to 8 KiB by 36% (0.160 → 0.103 s),
and from 8 KiB to 64 KiB not at all (0.103 → 0.103 s). Every 8x increase in
buffer size divides the number of system calls by 8. But once the calls are
few, their fixed cost is a small part of the total. The remaining time is
spent copying the bytes between the kernel and the user buffer, and that cost
depends on the file size, not on the buffer size. So the improvement stops
after about 8 KiB. At that point the measured differences are also close to the
0.01 s resolution of `/usr/bin/time`.

**Why fread/fwrite is almost flat.** Method D takes 0.10-0.13 s even with a
128-byte buffer, while B with 128 B takes 0.457 s. The C library keeps its own
internal buffer for each `FILE *`, usually the file system block size (4 KiB on
typical Linux systems). `fread(buf, 1, 128, f)` usually copies 128 bytes from
that internal buffer without any system call. A real `read()` is made only
when the internal buffer is empty. So the number of system calls in D is
decided by the library's buffer, not by the size the program passes.

**Why fgetc/fputc is about 116 times faster than method A.** Both move one byte
at a time, but `fgetc()`/`fputc()` are ordinary function calls that work on the
stdio buffer in user space. They need a system call only about once per 4 KiB.
Method A makes two system calls for every byte. C's remaining cost is mostly
user time (0.273 s), from about 200 million library calls, while A's cost is
mostly system time.

**Variation between runs.** For method A the runs differ by up to 3.3 s
(45.39-48.66 s, about 7%). For the buffered methods they differ by at most
0.04 s, which is only a few times the measurement resolution. Possible causes:
other processes and background services competing for the CPU, the CPU
changing its clock frequency, and the state of the page cache and the kernel's
write-back of dirty pages from the previous run. Over a 47-second run these
effects add up, which explains why A varies the most in absolute terms.

## 6. Answer to RQ4

The difference between system-call-based and standard-library-based copying
is decided by **how many system calls are made**, not by which API is used.
Unbuffered system calls (1 byte) are by far the slowest: 46.9 s for 100 MiB,
over 80% of it in the kernel. Character-level stdio (`fgetc`/`fputc`) moves
the same single bytes in 0.40 s, because the library buffers them. With a
buffer of 8 KiB or more, `read()`/`write()` and `fread()`/`fwrite()` perform
the same (about 0.10 s), because both then make few system calls. In this
range, the extra copy through the stdio buffer has no measurable cost. With
small buffers (128 B), stdio is faster than direct system calls, because its
internal buffer reduces the number of calls. In all 30 runs, `cmp` reported no
difference between the copy and the source.

## 7. Tests (scenarios 8-10)

| Scenario | What is checked |
|---|---|
| 8 | `mylink`: same inode, link count 1 → 2. `myunlink`: name removed, original name kept, link count back to 1. `mysymlink`/`myreadlink`: `-L` is true, the link resolves (`-e`), the link count of the target is unchanged, different inode, `myreadlink` prints the stored target. `mychmod`: mode 544 is applied; `54x`, the empty string and a missing file fail and leave the mode unchanged. `myumask 027`: new file gets 0640, demo file removed, mask `8` rejected, an existing `test.txt` is not modified. |
| 9 | `myunlink_demo` exits 0, the name no longer exists, link count after unlink is 0, and the original content is read through the open descriptor. |
| 10 | Every method and buffer size runs successfully and its output is identical to a 64 KiB random source (`cmp -s`); buffer size 0 is rejected. |

All tests run in a temporary directory and need no root privileges.
