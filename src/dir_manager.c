#include <dirent.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include "dir_manager.h"

/*
 * Student 2: directory listing (myls) and recursive size analysis (mydu).
 * Both use lstat(), so a symbolic link is always seen as the link itself
 * and is never followed.
 */

/* One line of myls output: a copy of the name and its -F suffix. */
struct ls_entry {
    char       *name;
    const char *suffix;
};

/* Returns a malloc'ed "dir/name" (no double slash); the caller frees it. */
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

/*
 * Suffix used by -F. The mode must come from lstat(), otherwise a link to a
 * directory would get '/' instead of '@'. '|' and '=' follow ls -F.
 */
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

/* Byte order (strcmp), so the output does not depend on the locale. */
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

/*
 * myls [-F] [directory]: lists the entries sorted by name. Entries starting
 * with '.' are hidden, like ls without -a.
 */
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

        /* readdir() returns NULL both at the end and on error; errno tells them apart. */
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

        /* d_name may be overwritten by the next readdir(), so keep a copy. */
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

    /* The stream is already closed: sorting and printing work on the copies. */
    for (j = 0; j < count; j++)
        printf("%s%s\n", entries[j].name, entries[j].suffix);
    /* Built-ins run inside the shell process; flush before it restores stdout. */
    fflush(stdout);

    free_entries(entries, count);
    return status;
}

/*
 * A file or directory is identified by (st_dev, st_ino): inode numbers are
 * only unique within one file system, so the device is part of the key.
 */
struct inode_key {
    dev_t dev;
    ino_t ino;
};

/* Open-addressing hash set of inode keys; cap is always a power of two. */
struct inode_set {
    struct inode_key *keys;
    unsigned char    *used;
    size_t            cap;
    size_t            count;
};

/*
 * Directories waiting to be scanned. Storing paths instead of recursing with
 * an open DIR* per level keeps only one directory stream open at a time.
 */
struct path_stack {
    char  **items;
    size_t  count;
    size_t  cap;
};

struct du_state {
    const char        *prog;
    int                track_links;
    unsigned long long bytes;
    unsigned long      dirs;
    unsigned long      files;
    unsigned long      skipped;
    unsigned long      errors;
    struct inode_set   files_seen;
    struct inode_set   dirs_seen;
    struct path_stack  pending;
};

/* Mixes inode and device into a slot index (Fibonacci hashing). */
static size_t inode_slot(const struct inode_set *set, dev_t dev, ino_t ino)
{
    uint64_t h = (uint64_t)ino * 0x9E3779B97F4A7C15ULL;

    h ^= (uint64_t)dev + 0x632BE59BD9B4E019ULL + (h << 6) + (h >> 2);
    return (size_t)(h & (set->cap - 1));
}

/* Inserts without growing; linear probing. Returns 1 if new, 0 if present. */
static int inode_set_put(struct inode_set *set, dev_t dev, ino_t ino)
{
    size_t i = inode_slot(set, dev, ino);

    while (set->used[i]) {
        if (set->keys[i].dev == dev && set->keys[i].ino == ino)
            return 0;
        i = (i + 1) & (set->cap - 1);
    }
    set->used[i] = 1;
    set->keys[i].dev = dev;
    set->keys[i].ino = ino;
    set->count++;
    return 1;
}

static int inode_set_grow(struct inode_set *set)
{
    struct inode_set grown;
    size_t i;

    grown.cap = set->cap ? set->cap * 2 : 1024;
    grown.count = 0;
    grown.keys = malloc(grown.cap * sizeof *grown.keys);
    grown.used = calloc(grown.cap, 1);
    if (grown.keys == NULL || grown.used == NULL) {
        free(grown.keys);
        free(grown.used);
        return -1;
    }
    for (i = 0; i < set->cap; i++)
        if (set->used[i])
            inode_set_put(&grown, set->keys[i].dev, set->keys[i].ino);
    free(set->keys);
    free(set->used);
    *set = grown;
    return 0;
}

/*
 * Keeps the table at most half full so probes stay short.
 * Returns 1 if the key was new, 0 if it was already there, -1 on no memory.
 */
static int inode_set_add(struct inode_set *set, dev_t dev, ino_t ino)
{
    if ((set->count + 1) * 2 > set->cap && inode_set_grow(set) != 0)
        return -1;
    return inode_set_put(set, dev, ino);
}

static void inode_set_free(struct inode_set *set)
{
    free(set->keys);
    free(set->used);
}

static int path_stack_push(struct path_stack *stack, char *path)
{
    if (stack->count == stack->cap) {
        size_t new_cap = stack->cap ? stack->cap * 2 : 64;
        char **grown = realloc(stack->items, new_cap * sizeof *grown);

        if (grown == NULL)
            return -1;
        stack->items = grown;
        stack->cap = new_cap;
    }
    stack->items[stack->count++] = path;
    return 0;
}

static void path_stack_free(struct path_stack *stack)
{
    while (stack->count > 0)
        free(stack->items[--stack->count]);
    free(stack->items);
}

/*
 * Handles one entry found by lstat(). Takes ownership of path: it is either
 * pushed onto the pending stack or freed here. Symbolic links and other
 * types fall through and are ignored. Returns -1 only when out of memory.
 */
static int du_entry(struct du_state *du, char *path, const struct stat *sb)
{
    int added;

    if (S_ISDIR(sb->st_mode)) {
        /* A directory already visited (e.g. through a bind mount) is skipped. */
        added = inode_set_add(&du->dirs_seen, sb->st_dev, sb->st_ino);
        if (added <= 0) {
            free(path);
            return added;
        }
        if (path_stack_push(&du->pending, path) != 0) {
            free(path);
            return -1;
        }
        du->dirs++;
        return 0;
    }

    if (S_ISREG(sb->st_mode)) {
        /*
         * A file with one name cannot be seen twice, so only files with
         * st_nlink > 1 go into the set. mydu -n turns this check off (E3).
         */
        if (du->track_links && sb->st_nlink > 1) {
            added = inode_set_add(&du->files_seen, sb->st_dev, sb->st_ino);
            if (added < 0) {
                free(path);
                return -1;
            }
            if (added == 0) {
                du->skipped++;
                free(path);
                return 0;
            }
        }
        /* Logical size (st_size), not the blocks allocated on disk. */
        du->files++;
        du->bytes += (unsigned long long)sb->st_size;
    }

    free(path);
    return 0;
}

/*
 * Reads one directory. Subdirectories are only pushed onto the stack, so the
 * stream is closed before any of them is opened. Errors are counted and the
 * scan goes on; only running out of memory stops it (returns -1).
 */
static int du_scan(struct du_state *du, const char *dir)
{
    DIR *dp;
    int fatal = 0;

    dp = opendir(dir);
    if (dp == NULL) {
        fprintf(stderr, "%s: cannot open '%s': %s\n", du->prog, dir, strerror(errno));
        du->errors++;
        return 0;
    }

    for (;;) {
        struct dirent *de;
        struct stat sb;
        char *path;

        errno = 0;
        de = readdir(dp);
        if (de == NULL) {
            if (errno != 0) {
                fprintf(stderr, "%s: cannot read '%s': %s\n", du->prog, dir, strerror(errno));
                du->errors++;
            }
            break;
        }
        if (strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0)
            continue;

        path = join_path(dir, de->d_name);
        if (path == NULL) {
            fatal = 1;
            break;
        }
        /* lstat, not stat: symbolic links are never followed. */
        if (lstat(path, &sb) != 0) {
            fprintf(stderr, "%s: cannot stat '%s': %s\n", du->prog, path, strerror(errno));
            du->errors++;
            free(path);
            continue;
        }
        if (du_entry(du, path, &sb) != 0) {
            fatal = 1;
            break;
        }
    }

    if (closedir(dp) != 0) {
        fprintf(stderr, "%s: cannot close '%s': %s\n", du->prog, dir, strerror(errno));
        du->errors++;
    }
    return fatal ? -1 : 0;
}

static int mydu_usage(const char *prog)
{
    fprintf(stderr, "usage: %s [-n] [directory]\n", prog);
    return 2;
}

/*
 * mydu [-n] [directory]: total logical size of the regular files in a tree.
 * Prints counts and the traversal time used by experiments E2 and E3.
 * Exits 1 if any error was reported, but still prints the partial totals.
 */
int cmd_mydu(int argc, char *argv[])
{
    struct du_state du = {0};
    struct timespec start, end;
    const char *dir = ".";
    int have_dir = 0;
    int fatal = 0;
    struct stat sb;
    char *root;
    double elapsed;
    int i;

    du.prog = argv[0];
    du.track_links = 1;

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-n") == 0) {
            du.track_links = 0;
        } else if (argv[i][0] == '-' && argv[i][1] != '\0') {
            fprintf(stderr, "%s: invalid option '%s'\n", argv[0], argv[i]);
            return mydu_usage(argv[0]);
        } else if (have_dir) {
            fprintf(stderr, "%s: too many arguments\n", argv[0]);
            return mydu_usage(argv[0]);
        } else {
            dir = argv[i];
            have_dir = 1;
        }
    }

    clock_gettime(CLOCK_MONOTONIC, &start);

    if (lstat(dir, &sb) != 0) {
        fprintf(stderr, "%s: cannot stat '%s': %s\n", argv[0], dir, strerror(errno));
        return 1;
    }
    if (!S_ISDIR(sb.st_mode)) {
        fprintf(stderr, "%s: '%s' is not a directory\n", argv[0], dir);
        return 1;
    }

    root = strdup(dir);
    if (root == NULL || du_entry(&du, root, &sb) != 0)
        fatal = 1;

    /* Depth-first: pop a path, scan it, and free it once its stream is closed. */
    while (!fatal && du.pending.count > 0) {
        char *path = du.pending.items[--du.pending.count];

        if (du_scan(&du, path) != 0)
            fatal = 1;
        free(path);
    }

    clock_gettime(CLOCK_MONOTONIC, &end);
    elapsed = (double)(end.tv_sec - start.tv_sec) + (double)(end.tv_nsec - start.tv_nsec) / 1e9;

    if (fatal)
        fprintf(stderr, "%s: out of memory, results are incomplete\n", argv[0]);

    printf("Total: %llu bytes (%.2f KiB, %.2f MiB)\n",
           du.bytes, (double)du.bytes / 1024.0, (double)du.bytes / (1024.0 * 1024.0));
    printf("Directories: %lu\n", du.dirs);
    printf("Regular files: %lu\n", du.files);
    printf("Hard links skipped: %lu\n", du.skipped);
    printf("Hard-link tracking: %s\n", du.track_links ? "on" : "off");
    printf("Errors: %lu\n", du.errors);
    printf("Time: %.6f s\n", elapsed);
    fflush(stdout);

    path_stack_free(&du.pending);
    inode_set_free(&du.files_seen);
    inode_set_free(&du.dirs_seen);
    return (fatal || du.errors > 0) ? 1 : 0;
}
