#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "dir_manager.h"

struct ls_entry {
    char       *name;
    const char *suffix;
};

static char *join_path(const char *dir, const char *name)
{
    size_t dlen = strlen(dir);
    size_t nlen = strlen(name);
    size_t slash = (dlen > 0 && dir[dlen - 1] != '/') ? 1 : 0;
    char *path = malloc(dlen + slash + nlen + 1);

    if (path == NULL)
        return NULL;
    memcpy(path, dir, dlen);
    if (slash)
        path[dlen] = '/';
    memcpy(path + dlen + slash, name, nlen + 1);
    return path;
}

static const char *type_suffix(mode_t mode)
{
    if (S_ISDIR(mode))
        return "/";
    if (S_ISLNK(mode))
        return "@";
    if (S_ISFIFO(mode))
        return "|";
    if (S_ISSOCK(mode))
        return "=";
    if (S_ISREG(mode) && (mode & (S_IXUSR | S_IXGRP | S_IXOTH)))
        return "*";
    return "";
}

static int compare_entries(const void *a, const void *b)
{
    const struct ls_entry *x = a;
    const struct ls_entry *y = b;

    return strcmp(x->name, y->name);
}

static void free_entries(struct ls_entry *entries, size_t count)
{
    size_t i;

    for (i = 0; i < count; i++)
        free(entries[i].name);
    free(entries);
}

static int myls_usage(const char *prog)
{
    fprintf(stderr, "usage: %s [-F] [directory]\n", prog);
    return 2;
}

int cmd_myls(int argc, char *argv[])
{
    const char *dir = ".";
    int have_dir = 0;
    int classify = 0;
    int status = 0;
    struct ls_entry *entries = NULL;
    size_t count = 0;
    size_t cap = 0;
    size_t j;
    DIR *dp;
    int i;

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-F") == 0) {
            classify = 1;
        } else if (argv[i][0] == '-' && argv[i][1] != '\0') {
            fprintf(stderr, "%s: invalid option '%s'\n", argv[0], argv[i]);
            return myls_usage(argv[0]);
        } else if (have_dir) {
            fprintf(stderr, "%s: too many arguments\n", argv[0]);
            return myls_usage(argv[0]);
        } else {
            dir = argv[i];
            have_dir = 1;
        }
    }

    dp = opendir(dir);
    if (dp == NULL) {
        fprintf(stderr, "%s: cannot open '%s': %s\n", argv[0], dir, strerror(errno));
        return 1;
    }

    for (;;) {
        struct dirent *de;
        struct stat st;
        char *path;

        errno = 0;
        de = readdir(dp);
        if (de == NULL) {
            if (errno != 0) {
                fprintf(stderr, "%s: cannot read '%s': %s\n", argv[0], dir, strerror(errno));
                status = 1;
            }
            break;
        }
        if (de->d_name[0] == '.')
            continue;

        if (count == cap) {
            size_t new_cap = cap ? cap * 2 : 32;
            struct ls_entry *grown = realloc(entries, new_cap * sizeof *grown);

            if (grown == NULL) {
                fprintf(stderr, "%s: out of memory\n", argv[0]);
                status = 1;
                break;
            }
            entries = grown;
            cap = new_cap;
        }

        entries[count].name = strdup(de->d_name);
        if (entries[count].name == NULL) {
            fprintf(stderr, "%s: out of memory\n", argv[0]);
            status = 1;
            break;
        }
        entries[count].suffix = "";

        if (classify) {
            path = join_path(dir, de->d_name);
            if (path == NULL) {
                fprintf(stderr, "%s: out of memory\n", argv[0]);
                status = 1;
            } else {
                if (lstat(path, &st) == 0) {
                    entries[count].suffix = type_suffix(st.st_mode);
                } else {
                    fprintf(stderr, "%s: cannot stat '%s': %s\n", argv[0], path, strerror(errno));
                    status = 1;
                }
                free(path);
            }
        }
        count++;
    }

    if (closedir(dp) != 0) {
        fprintf(stderr, "%s: cannot close '%s': %s\n", argv[0], dir, strerror(errno));
        status = 1;
    }

    if (count > 1)
        qsort(entries, count, sizeof *entries, compare_entries);

    for (j = 0; j < count; j++)
        printf("%s%s\n", entries[j].name, entries[j].suffix);
    fflush(stdout);

    free_entries(entries, count);
    return status;
}

int cmd_mydu(int argc, char *argv[])
{
    (void)argc;
    fprintf(stderr, "%s: not implemented yet\n", argv[0]);
    return 1;
}
