# Student 1: Mini-Shell and Redirection (RQ1, H4)

Author: ziyad (`ziyad-alboghdady`). Files: `include/shell.h`, `src/shell.c`,
`include/redirection.h`, `src/redirection.c`, scenarios 1-5 in
`tests/test_suite.sh`, experiment script `tests/e1_redirection.sh`.

*This section is written to be merged into the shared report (sections 3, 4,
5, 6 and 7 of the required structure). Tables and figures are numbered with an
`S1-` prefix; renumber them when the report is assembled.*

## 1. Design of the parser

`parse_line()` turns one input line into a `struct command`:

```c
struct redirection { enum redir_type type; int fd; int src_fd; char *path; };
struct command     { char **argv; int argc;
                     struct redirection *redirs; int nredirs; };
```

* **Words.** The line is scanned once, left to right. Unquoted whitespace ends
  a word. Text in `'...'` is copied literally; text in `"..."` is copied with
  only `\"` and `\\` treated as escapes. Pieces next to each other join into
  one word, so `a"b c"d` becomes the single argument `ab cd`, and `""` is an
  empty argument. `argv` is NULL-terminated so it can go straight to
  `execvp()`.
* **Redirection tokens** are recognised only outside quotes: `>`, `>>`, `<`,
  `N>`, `N>>`, `N<` and `N>&M` (which covers `2>&1`). A leading number belongs
  to the operator only if the whole token is digits directly followed by `<`
  or `>`, so `echo 12` keeps `12` as an argument and `2>` redirects fd 2.
  Redirections are stored in a separate array **in the order typed**, which is
  what makes left-to-right application possible later.
* **Errors.** A missing file name (`ls >`), an unclosed quote, `>&` without a
  number, redirections with no command, and the out-of-scope operators `|`,
  `&`, `;` print `minishell: syntax error: ...`. The status becomes 2 and the
  loop reads the next line.
* **Memory.** Every word and path is `malloc`ed; `free_command()` releases them
  all, and `parse_line()` calls it itself on every error path, so the caller
  frees only after success. `valgrind --leak-check=full` reports 0 bytes in use
  at exit for the shell process.

## 2. Process model

```
shell_loop:  getline -> parse_line -> execute_command -> free_command
                                         |
        exit / cd ----------------------+--> run in the shell process
        myls, mydu, ... (find_builtin)  +--> no redirections: in the shell
                                         |    with redirections: fork, redirect, run, exit
        anything else -------------------+--> fork
                                              child:  reset SIGINT/SIGQUIT,
                                                      apply_redirections(), execvp()
                                              parent: waitpid() (retry on EINTR)
```

Figure S1-1: control flow of one command.

* `exit [n]` and `cd` must run in the shell process, otherwise they would only
  change the child. Module built-ins run in the shell when there is nothing to
  redirect (so `myumask` keeps its effect), and in a child when there is,
  because the spec forbids changing the shell's own descriptors.
* `fflush(NULL)` before every `fork()` prevents buffered output from being
  copied into the child and printed twice.
* If `execvp()` returns, the child prints the reason with `perror()` and exits
  with **127** for `ENOENT` (command not found) and **126** otherwise (for
  example permission denied), the same codes `sh` uses. A child killed by a
  signal is reported and gives status 128 + signal number.
* In interactive mode the shell ignores `SIGINT`/`SIGQUIT`, so Ctrl+C stops the
  running command rather than the shell; children restore the default action
  before `execvp()`. The prompt is printed only when stdin is a terminal, so
  scripted tests see clean output.

## 3. Applying redirections

`apply_redirections()` is called in the child after `fork()` and before
`execvp()`. For each redirection, in order:

| Operator | System calls |
|---|---|
| `N> f` | `fd = open(f, O_WRONLY\|O_CREAT\|O_TRUNC, 0644)`; `dup2(fd, N)`; `close(fd)` |
| `N>> f` | same with `O_APPEND` instead of `O_TRUNC` |
| `N< f` | `open(f, O_RDONLY)`; `dup2(fd, N)`; `close(fd)` |
| `N>&M` | check `M` is open (`fcntl(M, F_GETFD)`); `dup2(M, N)` |

Table S1-1: system calls used for each operator (`N` defaults to 1 for `>`,
`>>` and to 0 for `<`).

The temporary descriptor is always closed after `dup2()`, so only the target
descriptor stays open (checked with `valgrind --track-fds=yes`). If `open()`
returns the target number itself (possible with `3>` when 3 is free), the
`dup2()`/`close()` step is skipped so the file is not closed by mistake. If
`open()` or `dup2()` fails, the error is printed with the path and the child
exits with status 1 without running the command; the shell is not affected.

## 4. Experiment E1: redirection order

**Research question (RQ1).** How does the order of redirection operators
change where standard output and standard error end up?

**Hypothesis (H4).** `command > file 2>&1` and `command 2>&1 > file` send the
output to different targets, because redirections are applied left to right.

**Method.** `tests/e1_redirection.sh` runs six command lines through
`./minishell` in a fresh temporary directory. The command is
`sh -c 'echo OUT; echo ERR >&2'`, which writes exactly one line to each
stream. The shell's own stdout and stderr are both connected to one file that
stands in for the terminal. For every case the script records where `OUT` and
`ERR` ended up, the contents of `out.txt` and of the "terminal", and whether
`bash` produces exactly the same files for the same line.

* Independent variable: the order (and set) of redirection operators.
* Measured outcome: stdout target, stderr target, file contents, terminal
  output.
* Held constant: the command, the working directory (new and empty each run),
  the shell binary, Ubuntu 24.04.5 LTS on Linux 6.18 x86_64, ext4.

The output is deterministic (no timing involved), so one run per case is
enough; the script was run several times with identical results.

**Results.**

| # | Command line | stdout target | stderr target | out.txt contents | Terminal output | Same as bash |
|---|---|---|---|---|---|---|
| 1 | `cmd > out.txt` | out.txt | terminal | OUT | ERR | yes |
| 2 | `cmd > out.txt 2>&1` | out.txt | out.txt | OUT / ERR | (empty) | yes |
| 3 | `cmd 2>&1 > out.txt` | out.txt | terminal | OUT | ERR | yes |
| 4 | `cmd 2> out.txt` | terminal | out.txt | ERR | OUT | yes |
| 5 | `cmd > out.txt 2> out.txt` | lost (overwritten) | out.txt | ERR | (empty) | yes |
| 6 | `cmd 2>&1` | terminal | terminal | (empty) | OUT / ERR | yes |

Table S1-2: E1 results (`cmd = sh -c 'echo OUT; echo ERR >&2'`).

**Explanation with the fd table.** Cases 2 and 3 contain the same two
operators and differ only in order, yet stderr ends up in different places.

```
Case 2: cmd > out.txt 2>&1
  start              fd1 -> tty        fd2 -> tty
  > out.txt          fd1 -> out.txt    fd2 -> tty       dup2(open(out.txt), 1)
  2>&1               fd1 -> out.txt    fd2 -> out.txt   dup2(1, 2)

Case 3: cmd 2>&1 > out.txt
  start              fd1 -> tty        fd2 -> tty
  2>&1               fd1 -> tty        fd2 -> tty       dup2(1, 2): copies tty
  > out.txt          fd1 -> out.txt    fd2 -> tty       dup2(open(out.txt), 1)
```

Figure S1-2: descriptor table after each step.

`2>&1` does not mean "stderr follows stdout from now on". `dup2(1, 2)` makes
fd 2 point to the open file that fd 1 points to **at that moment**. In case 2
that is already `out.txt`; in case 3 it is still the terminal, and changing
fd 1 afterwards does not affect fd 2.

Case 5 shows a related effect. `> out.txt 2> out.txt` opens the file twice,
creating two independent open file descriptions, each with its own offset at
0. `OUT` is written at offset 0, then `ERR` is written at offset 0 as well and
overwrites it, so `OUT` is lost. In case 2 the two descriptors share **one**
open file description (and one offset) through `dup2()`, so the lines follow
each other.

**Verdict.** H4 is **supported**. The two orders send stderr to different
targets (file in case 2, terminal in case 3), stdout goes to the file in both,
and the cause is the left-to-right sequence of `dup2()` calls shown in Figure
S1-2. All six cases match bash, which suggests the implementation follows the
usual shell semantics.

## 5. Tests (scenarios 1-5)

| Scenario | What is checked |
|---|---|
| 1 | external command runs and the shell waits for it; quoting; empty lines; `exit` status; 127 for not found; 126 for permission denied; syntax errors reported and the shell continues |
| 2 | `echo test > out.txt` truncates, `echo more >> out.txt` appends, `>` creates, failed `open()` is reported |
| 3 | `cat < input.txt`, `wc -l < input.txt`, missing input file reported |
| 4 | targets in `> f 2>&1`, `2>&1 > f` and `2> f`; the shell's own stdout is unchanged afterwards |
| 5 | `3>` and `9>` with `sh -c 'echo x >&3'`; fd 7 is not open without `7>`; built-in output can be redirected |

Table S1-3: shell and redirection tests in `tests/test_suite.sh`.

No test uses the same file as source and target. All 30 checks pass, both as
root and as an unprivileged user.

## 6. Limitations

* Pipes, `&`, `;`, variable expansion, globbing and job control are out of
  scope and are rejected or passed through unchanged (`*` reaches the command
  literally).
* Only `\"` and `\\` are escapes inside double quotes.
* A module built-in without redirections runs inside the shell process, so a
  crash in it would end the shell; with redirections it is isolated in a
  child.
* The E1 terminal is simulated by a file; on a real terminal the order in
  which `OUT` and `ERR` appear is the same because `echo` in `sh` writes
  without buffering.
