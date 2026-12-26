#pragma once
typedef long time_t;
typedef long clock_t;
struct timespec { time_t tv_sec; long tv_nsec; };
#define CLOCK_MONOTONIC 1
/* (no clock here: the second core's double is not run, tests/cpu1_host.c; nothing to link) */
static inline int clock_gettime(int c, struct timespec *t) { (void)c; t->tv_sec = 0; t->tv_nsec = 0; return 0; }
time_t time(time_t *t);
clock_t clock(void);
#define CLOCKS_PER_SEC 1000000
