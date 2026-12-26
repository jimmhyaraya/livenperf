/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stddef.h>
void abort(void);
void exit(int c);
int abs(int x);
long labs(long x);
int atoi(const char *s);
long strtol(const char *s, char **e, int b);
unsigned long strtoul(const char *s, char **e, int b);
void *malloc(size_t n);
void *calloc(size_t n, size_t s);
void free(void *p);
char *getenv(const char *n);
int rand(void);
void srand(unsigned s);
void qsort(void *b, size_t n, size_t s, int (*c)(const void *, const void *));
#define RAND_MAX 0x7fffffff
