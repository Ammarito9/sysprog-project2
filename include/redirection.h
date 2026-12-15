#ifndef REDIRECTION_H
#define REDIRECTION_H

/* Student 1: redirection operators >, >>, <, 2>, 2>&1, N> */

/* Applies the command's redirections from left to right.
 * Called in the child process before execvp().
 * Returns 0 on success, -1 on failure (the child then exits). */
struct command;
int apply_redirections(const struct command *cmd);

#endif
