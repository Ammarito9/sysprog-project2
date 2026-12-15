#ifndef SHELL_H
#define SHELL_H

/* Student 1: mini-shell core */

/* Interactive read-parse-execute loop. Returns the shell's exit status. */
int shell_loop(void);

/* Splits one command line into argv (whitespace, '...' and "..." quotes)
 * and redirection tokens. Returns 0 on success, -1 on a syntax error. */
struct command;
int parse_line(const char *line, struct command *cmd);

#endif
