#include <stdio.h>
#include "shell.h"
#include "builtins.h"

/*
 * ./minishell                 -> interactive shell
 * ./minishell myls -F dir     -> runs one built-in directly (for module tests)
 */
int main(int argc, char *argv[])
{
    if (argc > 1) {
        builtin_fn fn = find_builtin(argv[1]);
        if (fn == NULL) {
            fprintf(stderr, "minishell: %s: not a built-in command\n", argv[1]);
            return 127;
        }
        return fn(argc - 1, argv + 1);
    }
    return shell_loop();
}
