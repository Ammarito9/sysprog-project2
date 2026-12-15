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
