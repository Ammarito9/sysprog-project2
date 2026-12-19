/*
 * shell.c - Student 1: mini-shell core.
 *
 * Read a line -> parse it into argv + redirections -> run it.
 *
 *   parse_line()       splits the line into words (whitespace, '...', "...")
 *                      and redirection operators (>, >>, <, 2>, 2>&1, N>, ...),
 *                      keeping the redirections in the order they were typed.
 *   execute_command()  shell built-ins (exit, cd) run in the shell itself;
 *                      module built-ins (myls, mydu, ...) are looked up with
 *                      find_builtin(); everything else is an external command
 *                      run with fork() + execvp() + waitpid().
 *
 * Redirections are only ever applied in a child process (see redirection.c),
 * so the shell's own stdin/stdout/stderr never change.
 */
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include "shell.h"
#include "redirection.h"
#include "builtins.h"

#define PROMPT "minishell$ "

/* ------------------------------------------------------------------ */
/* Small growable string used while a word is being built.            */
/* ------------------------------------------------------------------ */

struct strbuf {
    char  *data;
    size_t len;
    size_t cap;
};

static int sb_putc(struct strbuf *sb, char c)
{
    if (sb->len + 1 >= sb->cap) {
        size_t ncap = sb->cap ? sb->cap * 2 : 32;
        char *p = realloc(sb->data, ncap);
        if (p == NULL)
            return -1;
        sb->data = p;
        sb->cap = ncap;
    }
    sb->data[sb->len++] = c;
    sb->data[sb->len] = '\0';
    return 0;
}

/* ------------------------------------------------------------------ */
/* Parsing                                                             */
/* ------------------------------------------------------------------ */

static void syntax_error(const char *msg, const char *near)
{
    if (near != NULL)
        fprintf(stderr, "minishell: syntax error: %s '%s'\n", msg, near);
    else
        fprintf(stderr, "minishell: syntax error: %s\n", msg);
}

/* Characters that end an unquoted word. */
static int is_word_end(char c)
{
    return c == '\0' || isspace((unsigned char)c) || c == '<' || c == '>';
}

/* Characters we refuse because pipes, lists and background jobs are
 * outside the scope of this shell (spec section 3). */
static int is_unsupported(char c)
{
    return c == '|' || c == '&' || c == ';';
}

/*
 * Reads one word starting at *pp. Handles '...' (everything literal),
 * "..." (backslash escapes only \" and \\) and backslash outside quotes.
 * Adjacent pieces join into one word: a"b c"d -> "ab cd".
 * Returns a malloc'ed string, or NULL with *err set on error.
 * Returns NULL with *err == 0 if there is no word at *pp.
 */
static char *read_word(const char **pp, int *err)
{
    const char *p = *pp;
    struct strbuf sb = { NULL, 0, 0 };
    int have_word = 0;   /* "" is a real (empty) word */

    *err = 0;
    while (!is_word_end(*p)) {
        if (*p == '\'' || *p == '"') {
            char q = *p++;
            have_word = 1;
            while (*p != q) {
                if (*p == '\0') {
                    fprintf(stderr, "minishell: syntax error: missing closing %c\n", q);
                    goto fail;
                }
                if (q == '"' && *p == '\\' && (p[1] == '"' || p[1] == '\\'))
                    p++;
                if (sb_putc(&sb, *p++) < 0)
                    goto nomem;
            }
            p++;                        /* closing quote */
        } else if (*p == '\\' && p[1] != '\0') {
            have_word = 1;
            if (sb_putc(&sb, p[1]) < 0)
                goto nomem;
            p += 2;
        } else if (is_unsupported(*p)) {
            char op[2] = { *p, '\0' };
            syntax_error("operator not supported:", op);
            goto fail;
        } else {
            have_word = 1;
            if (sb_putc(&sb, *p++) < 0)
                goto nomem;
        }
    }
    *pp = p;
    if (!have_word)
        return NULL;
    if (sb.data == NULL)                /* empty quoted word */
        return strdup("");
    return sb.data;

nomem:
    perror("minishell");
fail:
    free(sb.data);
    *err = 1;
    return NULL;
}

static int add_arg(struct command *cmd, char *word)
{
    char **p = realloc(cmd->argv, (size_t)(cmd->argc + 2) * sizeof(*p));
    if (p == NULL) {
        perror("minishell");
        return -1;
    }
    cmd->argv = p;
    cmd->argv[cmd->argc++] = word;
    cmd->argv[cmd->argc] = NULL;
    return 0;
}

static int add_redir(struct command *cmd, const struct redirection *r)
{
    struct redirection *p =
        realloc(cmd->redirs, (size_t)(cmd->nredirs + 1) * sizeof(*p));
    if (p == NULL) {
        perror("minishell");
        return -1;
    }
    cmd->redirs = p;
    cmd->redirs[cmd->nredirs++] = *r;
    return 0;
}

/* Parses a non-negative fd number of at most 4 digits. */
static int parse_fd(const char **pp)
{
    const char *p = *pp;
    int n = 0, digits = 0;
    while (isdigit((unsigned char)*p)) {
        if (++digits > 4)
            return -1;
        n = n * 10 + (*p++ - '0');
    }
    if (digits == 0)
        return -1;
    *pp = p;
    return n;
}

/*
 * If a redirection operator starts at *pp, parses it (including its file
 * name) into r and returns 1. Returns 0 if there is no operator here and
 * -1 on a syntax error. A leading number belongs to the operator only when
 * the whole token is digits followed by '<' or '>' (e.g. "2>", "9>"), so
 * "echo 12" stays an argument.
 */
static int read_redirection(const char **pp, struct redirection *r)
{
    const char *p = *pp;
    const char *start = p;
    int err;

    memset(r, 0, sizeof(*r));
    r->fd = -1;

    if (isdigit((unsigned char)*p)) {
        const char *q = p;
        while (isdigit((unsigned char)*q))
            q++;
        if (*q != '<' && *q != '>')
            return 0;                   /* just a word starting with digits */
        r->fd = parse_fd(&p);
        if (r->fd < 0) {
            syntax_error("bad file descriptor number near", "...");
            return -1;
        }
    }
    if (*p != '<' && *p != '>')
        return 0;

    if (*p == '<') {
        r->type = REDIR_IN;
        if (r->fd < 0)
            r->fd = 0;
        p++;
    } else {
        if (r->fd < 0)
            r->fd = 1;
        p++;
        if (*p == '>') {
            r->type = REDIR_APPEND;
            p++;
        } else if (*p == '&') {
            /* N>&M: duplicate an existing descriptor, e.g. 2>&1 */
            p++;
            r->type = REDIR_DUP;
            r->src_fd = parse_fd(&p);
            if (r->src_fd < 0 || !is_word_end(*p)) {
                syntax_error("expected a file descriptor number after", ">&");
                return -1;
            }
            *pp = p;
            return 1;
        } else {
            r->type = REDIR_OUT;
        }
    }

    /* The operator must be followed by a file name. */
    while (isspace((unsigned char)*p))
        p++;
    r->path = read_word(&p, &err);
    if (err)
        return -1;
    if (r->path == NULL) {
        char op[8];
        size_t n = (size_t)(p - start);
        while (n > 0 && isspace((unsigned char)start[n - 1]))
            n--;
        if (n >= sizeof(op))
            n = sizeof(op) - 1;
        memcpy(op, start, n);
        op[n] = '\0';
        syntax_error("missing file name after", op);
        return -1;
    }
    *pp = p;
    return 1;
}

void free_command(struct command *cmd)
{
    int i;
    for (i = 0; i < cmd->argc; i++)
        free(cmd->argv[i]);
    free(cmd->argv);
    for (i = 0; i < cmd->nredirs; i++)
        free(cmd->redirs[i].path);
    free(cmd->redirs);
    memset(cmd, 0, sizeof(*cmd));
}

int parse_line(const char *line, struct command *cmd)
{
    const char *p = line;

    memset(cmd, 0, sizeof(*cmd));
    for (;;) {
        struct redirection r;
        int rc, err;
        char *word;

        while (isspace((unsigned char)*p))
            p++;
        if (*p == '\0')
            break;
        if (*p == '#' && cmd->argc == 0 && cmd->nredirs == 0)
            break;                      /* comment line */

        rc = read_redirection(&p, &r);
        if (rc < 0)
            goto fail;
        if (rc > 0) {
            if (add_redir(cmd, &r) < 0) {
                free(r.path);
                goto fail;
            }
            continue;
        }

        word = read_word(&p, &err);
        if (err)
            goto fail;
        if (word == NULL) {             /* cannot happen, but never loop forever */
            syntax_error("unexpected character near", p);
            goto fail;
        }
        if (add_arg(cmd, word) < 0) {
            free(word);
            goto fail;
        }
    }

    if (cmd->argc == 0 && cmd->nredirs > 0) {
        syntax_error("missing command before redirection", NULL);
        goto fail;
    }
    return 0;

fail:
    free_command(cmd);
    return -1;
}

/* ------------------------------------------------------------------ */
/* Execution                                                           */
/* ------------------------------------------------------------------ */

static int last_status = 0;

/* Converts a waitpid() status into a shell exit status (128+sig if killed). */
static int decode_status(int wstatus)
{
    if (WIFEXITED(wstatus))
        return WEXITSTATUS(wstatus);
    if (WIFSIGNALED(wstatus)) {
        int sig = WTERMSIG(wstatus);
        fprintf(stderr, "minishell: child terminated by signal %d (%s)\n",
                sig, strsignal(sig));
        return 128 + sig;
    }
    return 1;
}

/* Prints "minishell: <what>: <strerror(errno)>" with perror(). */
static void report_error(const char *what)
{
    char prefix[300];
    snprintf(prefix, sizeof(prefix), "minishell: %s", what);
    perror(prefix);
}

/* Runs in the child after fork(): undo the shell's signal setup. */
static void child_reset_signals(void)
{
    signal(SIGINT, SIG_DFL);
    signal(SIGQUIT, SIG_DFL);
}

/* Waits for one child, retrying if waitpid() is interrupted. */
static int wait_child(pid_t pid)
{
    int wstatus;
    while (waitpid(pid, &wstatus, 0) < 0) {
        if (errno != EINTR) {
            report_error("waitpid");
            return 1;
        }
    }
    return decode_status(wstatus);
}

/* exit [n] */
static int builtin_exit(const struct command *cmd, int *should_exit)
{
    if (cmd->argc > 2) {
        fprintf(stderr, "minishell: exit: too many arguments\n");
        return 1;
    }
    if (cmd->argc == 2) {
        char *end;
        long n;
        errno = 0;
        n = strtol(cmd->argv[1], &end, 10);
        if (errno != 0 || end == cmd->argv[1] || *end != '\0') {
            fprintf(stderr, "minishell: exit: %s: numeric argument required\n",
                    cmd->argv[1]);
            return 2;
        }
        *should_exit = 1;
        return (int)(n & 0xff);
    }
    *should_exit = 1;
    return last_status;
}

/* cd [dir]  (must run in the shell process, otherwise it has no effect) */
static int builtin_cd(const struct command *cmd)
{
    const char *dir = cmd->argc > 1 ? cmd->argv[1] : getenv("HOME");
    if (cmd->argc > 2) {
        fprintf(stderr, "minishell: cd: too many arguments\n");
        return 1;
    }
    if (dir == NULL) {
        fprintf(stderr, "minishell: cd: HOME not set\n");
        return 1;
    }
    if (chdir(dir) < 0) {
        char what[300];
        snprintf(what, sizeof(what), "cd: %s", dir);
        report_error(what);
        return 1;
    }
    return 0;
}

/*
 * Module built-in (myls, mydu, ...). Without redirections it runs in the
 * shell process, so state changes such as myumask stay in effect. With
 * redirections it runs in a child, so dup2() never touches the shell's fds.
 */
static int run_module_builtin(builtin_fn fn, const struct command *cmd)
{
    pid_t pid;

    fflush(NULL);
    if (cmd->nredirs == 0) {
        int rc = fn(cmd->argc, cmd->argv);
        fflush(NULL);
        return rc;
    }

    pid = fork();
    if (pid < 0) {
        report_error("fork");
        return 1;
    }
    if (pid == 0) {
        int rc;
        child_reset_signals();
        if (apply_redirections(cmd) < 0)
            _exit(1);
        rc = fn(cmd->argc, cmd->argv);
        exit(rc & 0xff);                /* exit() flushes stdio buffers */
    }
    return wait_child(pid);
}

/* External command: fork(), redirect + execvp() in the child, waitpid(). */
static int run_external(const struct command *cmd)
{
    pid_t pid;

    fflush(NULL);                       /* nothing buffered is copied into the child */
    pid = fork();
    if (pid < 0) {
        report_error("fork");
        return 1;
    }
    if (pid == 0) {
        int saved;
        child_reset_signals();
        if (apply_redirections(cmd) < 0)
            _exit(1);
        execvp(cmd->argv[0], cmd->argv);
        saved = errno;                  /* execvp only returns on failure */
        report_error(cmd->argv[0]);
        _exit(saved == ENOENT ? 127 : 126);
    }
    return wait_child(pid);
}

int execute_command(const struct command *cmd, int *should_exit)
{
    builtin_fn fn;

    *should_exit = 0;
    if (cmd->argc == 0)
        return 0;
    if (strcmp(cmd->argv[0], "exit") == 0)
        return builtin_exit(cmd, should_exit);
    if (strcmp(cmd->argv[0], "cd") == 0)
        return builtin_cd(cmd);

    fn = find_builtin(cmd->argv[0]);
    if (fn != NULL)
        return run_module_builtin(fn, cmd);
    return run_external(cmd);
}

/* ------------------------------------------------------------------ */
/* Read-parse-execute loop                                             */
/* ------------------------------------------------------------------ */

int shell_loop(void)
{
    char  *line = NULL;
    size_t cap = 0;
    int    interactive = isatty(STDIN_FILENO);
    int    should_exit = 0;

    /* Ctrl+C / Ctrl+\ should stop the running command, not the shell.
     * Children put the default action back before execvp(). */
    if (interactive) {
        signal(SIGINT, SIG_IGN);
        signal(SIGQUIT, SIG_IGN);
    }

    while (!should_exit) {
        struct command cmd;
        ssize_t n;

        if (interactive) {
            fputs(PROMPT, stdout);
            fflush(stdout);
        }
        errno = 0;
        n = getline(&line, &cap, stdin);
        if (n < 0) {
            if (errno != 0)
                report_error("read");
            if (interactive)
                putchar('\n');
            break;                      /* end of input (Ctrl+D) */
        }
        if (n > 0 && line[n - 1] == '\n')
            line[n - 1] = '\0';

        if (parse_line(line, &cmd) < 0) {
            last_status = 2;            /* syntax error: report and keep going */
            continue;
        }
        if (cmd.argc == 0) {            /* empty line: wait for the next one */
            free_command(&cmd);
            continue;
        }
        last_status = execute_command(&cmd, &should_exit);
        free_command(&cmd);
    }

    free(line);
    return last_status;
}
