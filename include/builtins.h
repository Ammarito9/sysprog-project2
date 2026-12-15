#ifndef BUILTINS_H
#define BUILTINS_H

/* Shared contract between the shell and the modules.
 * Every built-in command has this signature: argv[0] is the command name.
 * It returns 0 on success and non-zero on failure. */
typedef int (*builtin_fn)(int argc, char *argv[]);

/* Returns the function for a built-in name, or NULL if it is not built in. */
builtin_fn find_builtin(const char *name);

#endif
