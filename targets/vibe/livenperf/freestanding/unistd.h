#pragma once
#include <stddef.h>
typedef int pid_t;
typedef long ssize_t;
int usleep(unsigned u);
pid_t fork(void);
int getpid(void);
int pipe(int f[2]);
ssize_t write(int f, const void *b, size_t n);
ssize_t read(int f, void *b, size_t n);
int close(int f);
void _exit(int c);
