/*
 * redirection.c - Student 1: redirection operators >, >>, <, 2>, 2>&1, N>.
 *
 * apply_redirections() runs in the child process after fork() and before
 * execvp(). The redirections are applied strictly from left to right, so
 *
 *     cmd > out.txt 2>&1     fd1 -> out.txt, then fd2 -> copy of fd1 (out.txt)
 *     cmd 2>&1 > out.txt     fd2 -> copy of fd1 (terminal), then fd1 -> out.txt
 *
 * end up with different targets for stderr (RQ1 / H4).
 */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>

#include "shell.h"
#include "redirection.h"

static void redir_error(const char *what)
{
    char prefix[300];
    snprintf(prefix, sizeof(prefix), "minishell: %s", what);
    perror(prefix);
}

/* Opens path and makes target_fd refer to it. Returns 0 or -1. */
static int redirect_to_file(const char *path, int flags, int target_fd)
{
    int fd = open(path, flags, 0644);   /* the umask still applies */
    if (fd < 0) {
        redir_error(path);
        return -1;
    }
    if (fd != target_fd) {
        if (dup2(fd, target_fd) < 0) {
            redir_error("dup2");
            close(fd);
            return -1;
        }
        close(fd);                      /* only target_fd stays open */
    }
    return 0;
}

int apply_redirections(const struct command *cmd)
{
    int i;

    for (i = 0; i < cmd->nredirs; i++) {
        const struct redirection *r = &cmd->redirs[i];
        int rc = 0;

        switch (r->type) {
        case REDIR_OUT:
            rc = redirect_to_file(r->path, O_WRONLY | O_CREAT | O_TRUNC, r->fd);
            break;
        case REDIR_APPEND:
            rc = redirect_to_file(r->path, O_WRONLY | O_CREAT | O_APPEND, r->fd);
            break;
        case REDIR_IN:
            rc = redirect_to_file(r->path, O_RDONLY, r->fd);
            break;
        case REDIR_DUP:
            /* fd becomes a copy of whatever src_fd points to *right now* */
            if (fcntl(r->src_fd, F_GETFD) < 0) {
                fprintf(stderr, "minishell: %d: bad file descriptor\n", r->src_fd);
                rc = -1;
            } else if (r->src_fd != r->fd && dup2(r->src_fd, r->fd) < 0) {
                redir_error("dup2");
                rc = -1;
            }
            break;
        }
        if (rc < 0)
            return -1;
    }
    return 0;
}
