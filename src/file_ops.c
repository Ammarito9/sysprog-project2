#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <fcntl.h>

#include "file_ops.h"

int cmd_mylink(int argc, char *argv[])
{
    if (argc != 3) {
        fprintf(stderr, "Usage: %s target name(file) ...\n", argv[0]);
        return 1;
    }

    int returned_value;

    returned_value = link(argv[1], argv[2]);

    if (returned_value != 0) {
        perror(argv[0]);
        return 1;
    }

    return 0;
}

int cmd_mysymlink(int argc, char *argv[])
{
    if (argc != 3) {
        fprintf(stderr, "Usage: %s target name ...\n", argv[0]);
        return 1;
    }

    int returned_value;

    returned_value = symlink(argv[1], argv[2]);

    if (returned_value != 0) {
        perror(argv[0]);
        return 1;
    }
    
    return 0;
}

int cmd_myreadlink(int argc, char *argv[])
{
    if (argc != 2) {
        fprintf(stderr, "Usage: %s name ...\n", argv[0]);
        return 1;
    }
    
    int buff_size = 256;
    ssize_t sz;
    char *buff = malloc(buff_size * sizeof *buff);

    if (buff == NULL) {
        fprintf(stderr, "Allocating memory failed!\n");
        return 1;
    }

    sz = readlink(argv[1], buff, buff_size - 1);

    if (sz == -1) {
        free(buff);
        perror(argv[0]);
        return 1;
    }

    while(sz == buff_size - 1) {
        free(buff);
        buff_size*=2;
        buff = malloc(buff_size * sizeof *buff);

        if (buff == NULL) {
            fprintf(stderr, "Allocating memory failed!\n");
            return 1;
        }

        sz = readlink(argv[1], buff, buff_size - 1);

        if (sz == -1) {
            free(buff);
            perror(argv[0]);
            return 1;
        }
    }

    buff[sz] = '\0';

    printf("%s\n", buff);

    free(buff);

    return 0;
}

int cmd_mychmod(int argc, char *argv[])
{
    if (argc != 3) {
        fprintf(stderr, "Usage: %s mode path...\n", argv[0]);
        return 1;
    }

    int returned_value;
    long mode;

    char *end;
    mode = strtol(argv[1], &end, 8);

    if(*end != '\0' || end == argv[1]) {
        fprintf(stderr, "Invalid mode (%s)!\n", argv[1]);
        return 1;
    }

    if (mode < 0000 || mode > 0777) {
        fprintf(stderr, "Invalid mode\n");
        return 1;
    }

    returned_value = chmod(argv[2], mode);

    if (returned_value != 0) {
        perror(argv[0]);
        return 1;
    }

    return 0;
}

static void test_myumask(long old_mask,long new_mask) {
    int mode = 0666;
    struct stat buff;
    char file[] = "./test.txt";
    int fd;

    fd = open(file, O_RDONLY | O_EXCL | O_CREAT, 0666);

    if (fd == -1) {
        fprintf(stderr, "Error while opennig the file (%s)\n", file);
        perror("open");
        return;
    }

    if (stat(file, &buff) == -1) {
        close(fd);
        perror("stat");
        return;
    }

    printf("Old mask:%04lo - New mask:%04lo\n", (unsigned long)old_mask, (unsigned long)new_mask);
    printf("Requested mode: %04o\n", (unsigned)mode);
    printf("Actual mode: %04o. (RULE: actual mode = mode & ~mask)\n", (unsigned)(buff.st_mode & 0777));

    close(fd);
    remove(file);
}

int cmd_myumask(int argc, char *argv[])
{
    if (argc > 2) {
        fprintf(stderr, "Usage: %s {mode} ...\n", argv[0]);
        return 1;
    }
    
    long old_mask, new_mask;
    
    if (argv[1] == NULL) {
        old_mask = umask(0);
        printf("%lo\n", (unsigned long)old_mask);
        umask(old_mask);
        return 0;
    }

    char *end;
    new_mask = strtol(argv[1], &end, 8);

    if(*end != '\0' || end == argv[1]) {
        fprintf(stderr, "Invalid mode (%s)!\n", argv[1]);
        return 1;
    }

    if (new_mask < 0 || new_mask > 0777) {
        fprintf(stderr, "Invalid mode\n");
        return 1;
    }

    old_mask = umask(new_mask);

    test_myumask(old_mask,new_mask);

    return 0;
}

int cmd_myunlink_demo(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s file ...\n", argv[0]);
        return 1;
    }

    struct stat st_name, st_file;

    if(stat(argv[1], &st_name) != 0) {
        perror(argv[0]);
        return 1;
    }

    printf("Number of links before unlink: %lu\n", (unsigned long)st_name.st_nlink);

    int fd;
    fd = open(argv[1], O_RDONLY);

    if (fd < 0) {
        perror(argv[1]);
        return 1;
    }

    if(unlink(argv[1]) != 0) {
        perror(argv[0]);
        close(fd);
        return 1;
    }
    
    if(stat(argv[1], &st_name) == 0) {
        fprintf(stderr,"The name still exists!\n");
        close(fd);
        return 1;
    }
    printf("Name is gone\n");


    if(fstat(fd,&st_file) != 0) {
        fprintf(stderr, "fstat failed!\n");
        close(fd);
        return 1;
    }
    
    printf("Number of links after unlink: %lu\n", (unsigned long)st_file.st_nlink);
    printf("inode (file)=%lu, inode (name)=%lu\n", (unsigned long)st_file.st_ino, (unsigned long)st_name.st_ino);

    char read_buff[20];
    ssize_t sz;

    sz = read(fd, read_buff, 19);
    if(sz < 0) {
        perror(argv[0]);
        close(fd);
        return 1;
    }

    read_buff[sz] = '\0';

    printf("the content of the file:\n  %s\n", read_buff);

    if(close(fd) == 0) {
        printf("the file released!\n");
    } else {
        perror(argv[0]);
        printf("the file didn't released!\n");
        return 1;
    }
    return 0;
}

int cmd_myunlink(int argc, char *argv[])
{
    int returned_value;

    if (argc != 2) {
        fprintf(stderr, "Usage: %s name ...\n", argv[0]);
        return 1;
    }

    returned_value = unlink(argv[1]);

    if (returned_value != 0) {
        perror(argv[0]);
        return 1;
    }

    return 0;
}
