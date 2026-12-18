#include <string.h>
#include "builtins.h"
#include "dir_manager.h"
#include "file_ops.h"
#include "benchmark.h"

struct builtin {
    const char *name;
    builtin_fn  fn;
};

static const struct builtin table[] = {
    { "myls",           cmd_myls        },
    { "mydu",           cmd_mydu        },
    { "mylink",         cmd_mylink      },
    { "mysymlink",      cmd_mysymlink   },
    { "myreadlink",     cmd_myreadlink  },
    { "mychmod",        cmd_mychmod     },
    { "myumask",        cmd_myumask     },
    { "myunlink",       cmd_myunlink    },
    { "mycat_bench",    cmd_mycat_bench },
    { "myunlink_demo",  cmd_myunlink_demo}
};

builtin_fn find_builtin(const char *name)
{
    size_t i;
    for (i = 0; i < sizeof(table) / sizeof(table[0]); i++)
        if (strcmp(table[i].name, name) == 0)
            return table[i].fn;
    return NULL;
}
