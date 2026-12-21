#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "benchmark.h"
#include <fcntl.h>
#include <string.h>

static int test_mycat_a(char source[], char target[]) {
    char c;

    int fd_source, fd_target;
    ssize_t sz_write, sz_read;
    fd_source = open(source, O_RDONLY);

    if(fd_source < 0) {
        perror("test_mycat_a");
        return 1;
    }
    fd_target = open(target, O_WRONLY | O_TRUNC | O_CREAT, 0666);

    if(fd_target < 0) {
        fprintf(stderr, "Failed to write to %s\n", target);
        close(fd_source);
        return 1;
    }

    while((sz_read = read(fd_source, &c, 1))) {
        if (sz_read == -1) {
            fprintf(stderr, "Failed to read to the source!\n");
            close(fd_source);
            close(fd_target);
            return 1;
        }

        sz_write = write(fd_target, &c, 1);

        if (sz_write == -1) {
            fprintf(stderr, "Failed to write to the target!\n");
            close(fd_source);
            close(fd_target);
            return 1;
        }
    }
    
    close(fd_source);
    close(fd_target);
    
    return 0;
}

static int test_mycat_b(int buff_size, char source[], char target[]) {
    char *c;
    ssize_t sz_read = 1, sz_write;

    c = malloc(buff_size * sizeof *c);

    if (c == NULL) {
        fprintf(stderr, "Failed allocating memory\n");
        free(c);
        return 1;
    }

    int fd_source, fd_target;
    fd_source = open(source, O_RDONLY);

    if(fd_source < 0) {
        fprintf(stderr, "Failed to read from %s\n", source);
        free(c);
        return 1;
    }

    fd_target = open(target, O_WRONLY | O_TRUNC | O_CREAT, 0666);
    if(fd_target < 0) {
        fprintf(stderr, "Failed to write to %s\n", target);
        free(c);
        close(fd_source);
        return 1;
    }

    while (sz_read > 0) {
        sz_read = read(fd_source, c, buff_size);
        if (sz_read == -1) {
            fprintf(stderr, "Error while reading the input!\n");
            free(c);
            close(fd_source);
            close(fd_target);
            return 1;
        }

        sz_write = write(fd_target, c, sz_read);
        
        if (sz_write == -1) {
            fprintf(stderr, "Failed to write to the target!\n");
            free(c);
            close(fd_source);
            close(fd_target);
            return 1;
        }

        ssize_t total_sz_write = sz_write;
        while (total_sz_write < sz_read) {
            sz_write = write(fd_target, c + total_sz_write, sz_read - total_sz_write);

            if (sz_write == -1) {
                fprintf(stderr, "Failed to write to the target!\n");
                free(c);
                close(fd_source);
                close(fd_target);
                return 1;
            }

            total_sz_write += sz_write;
        }
    }

    free(c);
    close(fd_source);
    close(fd_target);

    return 0;
}

static int test_mycat_c(char source[], char target[]) {
    int c;

    FILE *fsource, *ftarget;
    fsource = fopen(source, "r");

    if(fsource == NULL) {
        perror("test_mycat_c");
        return 1;
    }

    ftarget = fopen(target, "w+");

    if(ftarget == NULL) {
        perror("test_mycat_c");

        if (fclose(fsource) == EOF) {
            fprintf(stderr, "Failed to close the stream %s!\n", source);
            return 1;
        }
        return 1;
    }

    c = fgetc(fsource);
    while(c != EOF) {
        if (fputc(c, ftarget) == EOF) {
            fprintf(stderr, "Error while writing to target!\n");

            if (fclose(fsource) == EOF) {
                fprintf(stderr, "Failed to close the stream %s!\n", source);
                return 1;
            }

            if (fclose(ftarget) == EOF) {
                fprintf(stderr, "Failed to close the stream %s!\n", target);
                return 1;
            }

            return 1;
        }

        c = fgetc(fsource);
    }

    if (fclose(fsource) == EOF) {
        fprintf(stderr, "Failed to close the stream %s!\n", source);
        return 1;
    }

    if (fclose(ftarget) == EOF) {
        fprintf(stderr, "Failed to close the stream %s!\n", target);
        return 1;
    }

    return 0;
}

static int test_mycat_d(int buff_size, char source[], char target[]) {
    char *c;
    size_t sz = 1;

    c = malloc(buff_size * sizeof *c);
    
    if (c == NULL) {
        fprintf(stderr, "Failed allocating memory\n");
        free(c);
        return 1;
    }

    FILE *fsource, *ftarget;
    fsource = fopen(source, "r");

    if(fsource == NULL) {
        perror("test_mycat_d");
        free(c);
        return 1;
    }

    ftarget = fopen(target, "w+");

    if(ftarget == NULL) {
        perror("test_mycat_d");
        free(c);
        
        if (fclose(fsource) == EOF) {
            fprintf(stderr, "Failed to close the stream %s!\n", source);
            return 1;
        }
        return 1;
    }

    while(sz > 0) {
        sz = fread(c, 1, buff_size, fsource);
        
        if (ferror(fsource) != 0) {
            fprintf(stderr, "Error while reading from source!\n");
            free(c);
    
            if (fclose(fsource) == EOF) {
                fprintf(stderr, "Failed to close the stream %s!\n", source);
                return 1;
            }
            
            if (fclose(ftarget) == EOF) {
                fprintf(stderr, "Failed to close the stream %s!\n", target);
                return 1;
            }
    
            return 1;
        }
        
        fwrite(c, 1, sz, ftarget);

        if (ferror(ftarget) != 0) {
            fprintf(stderr, "Error while writing to target!\n");
            free(c);
    
            if (fclose(fsource) == EOF) {
                fprintf(stderr, "Failed to close the stream %s!\n", source);
                return 1;
            }
            
            if (fclose(ftarget) == EOF) {
                fprintf(stderr, "Failed to close the stream %s!\n", target);
                return 1;
            }
    
            return 1;
        }
    }

    free(c);

    if (fclose(fsource) == EOF) {
        fprintf(stderr, "Failed to close the stream %s!\n", source);
        return 1;
    }
    
    if (fclose(ftarget) == EOF) {
        fprintf(stderr, "Failed to close the stream %s!\n", target);
        return 1;
    }

    return 0;
}

int cmd_mycat_bench(int argc, char *argv[])
{
    if (argc > 5 || argc == 1) {
        fprintf(stderr, "Usage: %s method {buff_size} source target ...\n", argv[0]);
        return 1;
    }

    if(strcmp(argv[1],"A") == 0 && argc == 4) {
        return test_mycat_a(argv[2], argv[3]);
    }

    if(strcmp(argv[1],"C") == 0 && argc == 4) {
        return test_mycat_c(argv[2], argv[3]);
    }

    int buff_size;
    if(strcmp(argv[1],"B") == 0 && argc == 5) {
        char *end;
        buff_size = strtol(argv[2], &end, 10);

        if(*end != '\0' || end == argv[2]) {
            fprintf(stderr, "Usage: %s method {buff_size} (buffer size must be int in bytes!) source target ...\n", argv[0]);
            return 1;  
        }

        if(buff_size < 1) {
            fprintf(stderr, "The buffer size must be larger then 0\n");
            return 1;
        }

        return test_mycat_b(buff_size, argv[3], argv[4]);
    }
    if(strcmp(argv[1],"D") == 0 && argc == 5) {
        char *end;
        buff_size = strtol(argv[2], &end, 10);

        if(*end != '\0' || end == argv[2]) {
            fprintf(stderr, "Usage: %s method {buff_size} (buffer size must be int in bytes!) source target ...\n", argv[0]);
            return 1;  
        }

        if(buff_size < 1) {
            fprintf(stderr, "The buffer size must be larger then 0\n");
            return 1;
        }

        return test_mycat_d(buff_size, argv[3], argv[4]);
    }

    fprintf(stderr, "Usage: %s method {buff_size} source target ...\n", argv[0]);
    return 1;
}
