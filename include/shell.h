#ifndef SHELL_H
#define SHELL_H

/* Student 1: mini-shell core */

/* Kinds of redirection, kept in the order they appear on the line. */
enum redir_type {
    REDIR_OUT,      /* N>  file  (N defaults to 1): create/truncate */
    REDIR_APPEND,   /* N>> file  (N defaults to 1): create/append   */
    REDIR_IN,       /* N<  file  (N defaults to 0): read            */
    REDIR_DUP       /* N>&M      e.g. 2>&1: fd N becomes a copy of M */
};

struct redirection {
    enum redir_type type;
    int   fd;       /* the fd being redirected (left side)            */
    int   src_fd;   /* REDIR_DUP only: the fd that is copied (M)      */
    char *path;     /* file name; NULL for REDIR_DUP                  */
};

struct command {
    char  **argv;    /* NULL-terminated, ready for execvp()            */
    int     argc;
    struct redirection *redirs;
    int     nredirs;
};

/* Interactive read-parse-execute loop. Returns the shell's exit status. */
int shell_loop(void);

/* Splits one command line into argv (whitespace, '...' and "..." quotes)
 * and redirection tokens. Returns 0 on success, -1 on a syntax error
 * (an error message has been printed and nothing needs to be freed).
 * On success the caller must call free_command(). */
int parse_line(const char *line, struct command *cmd);

/* Frees everything parse_line() allocated and resets cmd to empty. */
void free_command(struct command *cmd);

/* Runs one parsed command (built-in or external) and returns its status.
 * Sets *should_exit when the command was the "exit" built-in. */
int execute_command(const struct command *cmd, int *should_exit);

#endif
