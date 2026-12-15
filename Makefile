CC      = gcc
CFLAGS  = -Wall -Wextra -Wpedantic -std=c11 -D_DEFAULT_SOURCE -D_POSIX_C_SOURCE=200809L -Iinclude -g
TARGET  = minishell

SRCS = src/main.c src/shell.c src/redirection.c src/builtins.c \
       src/dir_manager.c src/file_ops.c src/benchmark.c
OBJS = $(SRCS:.c=.o)

.PHONY: all clean test

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^

src/%.o: src/%.c
	$(CC) $(CFLAGS) -c -o $@ $<

test: $(TARGET)
	sh tests/test_suite.sh

clean:
	rm -f $(OBJS) $(TARGET)
	rm -rf tests/tmp bench_out_*
