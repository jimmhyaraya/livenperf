/* SPDX-License-Identifier: GPL-3.0-only
 * LIVEnPERF on VIBE: freestanding stand-ins for the host harness's libc headers (no libc on VIBE). */
#pragma once
#include <stddef.h>
#include <stdarg.h>
typedef struct lnp_file FILE;
#define stdout ((FILE *)0)
#define stderr ((FILE *)0)
#define EOF (-1)
int printf(const char *f, ...);
int fprintf(FILE *s, const char *f, ...);
int snprintf(char *b, size_t n, const char *f, ...);
int vsnprintf(char *b, size_t n, const char *f, va_list a);
int sprintf(char *b, const char *f, ...);
int puts(const char *s);
int putchar(int c);
int fflush(FILE *s);
FILE *fopen(const char *p, const char *m);
int fclose(FILE *s);
size_t fread(void *p, size_t s, size_t n, FILE *f);
size_t fwrite(const void *p, size_t s, size_t n, FILE *f);
int fseek(FILE *f, long o, int w);
long ftell(FILE *f);
#define SEEK_SET 0
#define SEEK_END 2
int sscanf(const char *s, const char *f, ...);
int remove(const char *p);
char *fgets(char *b, int n, FILE *f);
