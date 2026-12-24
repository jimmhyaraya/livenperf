/* SPDX-License-Identifier: GPL-3.0-only
 * lnp-host: LIVEnPERF's own Linux host (an Orange Pi Zero 2W, a Linux PC). Copyright (C) 2026 jimmhy araya.
 *
 * Runs a firmware written with the VIBE FM SDK (Apache-2.0, targets/vibe/third-party) as a native program, without
 * Sven's host: the firmware's C (targets/vibe/livenperf/livenperf.c, unchanged) and the SDK's own glue
 * (sdk/src/vibe_sdk.c, vibe_font.c) are linked in, and this file is the rest. "Built with the VIBE FM SDK".
 *
 * What the SDK asks of a native host (vibe_sdk.c: "native builds (device runtime, tests) provide these"):
 *   vibe_host_log, vibe_host_request, vibe_host_store (ops 0-18: files, media, device, scale)
 * and what a host does with the firmware (the vibe_wasm_* functions, the same ones a .wasm exports):
 *   vibe_wasm_init once; vibe_wasm_audio from the audio flow; vibe_wasm_event / vibe_wasm_sysex_in / vibe_wasm_draw
 *   from the firmware's other flow (VIBE_PARALLEL_AUDIO: two flows); the MIDI out queue drained by the host.
 *
 * Threads: audio (SCHED_FIFO if allowed) = vibe_wasm_audio only; control (main) = MIDI in, touch, keys, drawing,
 * MIDI out, media events. Backends chosen when compiling: LNP_ALSA (audio + MIDI by the ALSA sequencer), LNP_SDL
 * (a window on a PC: picture, mouse = touch, keyboard = the VIBE's controls); always present: the Linux framebuffer
 * (/dev/fbN, RGB565: the SPI display through the kernel's panel-mipi-dbi), evdev touch, and a null audio device
 * (real-time pacing or as fast as possible, to a WAV file) for tests without hardware. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <dirent.h>
#include <signal.h>
#include <time.h>
#include <math.h>
#include <poll.h>
#include <pthread.h>
#include <sched.h>
#include <limits.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <linux/fb.h>
#include <linux/input.h>
#include <linux/gpio.h>
#include "vibe.h"
#include "lnp_ctlr.h"                               /* a controller of another make, spoken to as the SMK-37 */
#if LNP_WASM
#include <sys/statvfs.h>
#include "lnp_wasm.h"                               /* fw-host: another firmware's .wasm in place of LIVEnPERF's C */
#endif
#include "lnp_route.h"                              /* the controller's and the editor's SysEx: back to their port */
#if LNP_ALSA
#include <alsa/asoundlib.h>
#endif
#if LNP_SDL
#include <SDL2/SDL.h>
#endif

/* ---- the SDK's host functions (vibe_sdk.c section 4) ---- */
int vibe_sdk_version(void);
void vibe_wasm_init(float sr);
int vibe_wasm_flows(void);
void vibe_wasm_event(int type, int id, int down, float value, int midi);
float *vibe_wasm_io(void);
void vibe_wasm_audio(int frames, int has_input);
uint16_t *vibe_wasm_draw(void);
void *vibe_wasm_midi_out(void);
void *vibe_wasm_time(void);
uint8_t *vibe_wasm_sysex_buf(void);
void vibe_wasm_sysex_in(int n);
typedef struct { uint16_t frame; uint8_t st, d1, d2, len; } h_midi_msg;      /* (vibe_sdk.c: the MIDI out queue) */
typedef struct { volatile uint32_t w, r, dropped, sysex_len; h_midi_msg q[256]; uint8_t sysex[256]; } h_mout;
typedef struct { uint32_t heard_lo, heard_hi, latency_out, latency_in, flags, pad[3]; } h_time;

/* ---- options ---- */
static struct {
    const char *data, *id, *audio_dev, *fb_dev, *touch_dev, *wav, *shot, *script, *map, *key_dev, *midi_log, *thru_gpio, *ctlr, *ctlr_log, *latency_out, *web;
    int rate, period, periods, seconds, fast, window, rt, verbose, touch_swap, touch_inv_x, touch_inv_y, cpu, no_input, ctlr_opt, ctlr_light, load, card_test;
#if LNP_WASM
    const char *fw;
    int jobs;
#endif
} opt = { .data = "./lnp-data", .id = "livenperf", .audio_dev = "default", .rate = 48000, .period = 128, .periods = 2,
        .rt = 1, .cpu = -1,
#if LNP_WASM
        .jobs = 2,
#endif
};

static int thru_mode, din_c = -1, din_p = -1, thru_fd = -1;   /* DIN MIDI THRU (its section, below MIDI) */
static void thru_set(int m);
static void pedal_set(int m);
static void web_ask(int on);                          /* the editor on the box (its section, below MIDI) */
static int web_state(char *o, int n);
static volatile sig_atomic_t quit;
static int exit_code;
#define QUIT() __atomic_load_n(&quit, __ATOMIC_ACQUIRE)          /* control and signals write, audio reads */
#define SET_QUIT() __atomic_store_n(&quit, 1, __ATOMIC_RELEASE)
static void on_sig(int s) { (void)s; SET_QUIT(); }
static double now_s(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec + (double)t.tv_nsec * 1e-9; }
static void hlog(const char *f, ...) __attribute__((format(printf, 1, 2)));
static void hlog(const char *f, ...)
{
    va_list a;
    va_start(a, f);
    fputs("lnp-host: ", stderr);
    vfprintf(stderr, f, a);
    fputc('\n', stderr);
    va_end(a);
}

/* ================================================================ files: vibe_host_store ========================= */
static char store_dir[1024];
static int mkdirs(const char *path, int last_too)        /* every folder of path (not its last part unless last_too) */
{
    char b[1200];
    size_t i, n = strlen(path);
    if (n >= sizeof b)
        return -1;
    memcpy(b, path, n + 1);
    for (i = 1; i <= n; i++)
        if (b[i] == '/' || (i == n && last_too)) {
            char c = b[i];
            b[i] = 0;
            if (mkdir(b, 0755) && errno != EEXIST)
                return -1;
            b[i] = c;
        }
    return 0;
}
/* a write that a power cut cannot half-do: a temporary file, fsync, rename over the old one, fsync the folder */
static int write_atomic(const char *path, const void *d, int n)
{
    char tmp[1200], dir[1200];
    int fd, ok;
    char *sl;
    if (snprintf(tmp, sizeof tmp, "%s.tmp~", path) >= (int)sizeof tmp)
        return -1;
    fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if (fd < 0)
        return -1;
    ok = n == 0 || write(fd, d, (size_t)n) == n;
    ok = ok && fsync(fd) == 0;
    close(fd);
    if (!ok || rename(tmp, path)) {
        unlink(tmp);
        return -1;
    }
    snprintf(dir, sizeof dir, "%s", path);
    sl = strrchr(dir, '/');
    if (sl) {
        *sl = 0;
        fd = open(dir, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
        if (fd >= 0)
            fsync(fd), close(fd);
    }
    return 0;
}
/* The store's writes go to a thread of their own (Auditor: an SD card's fsync held the control flow, a note came late):
 * in the order asked, a file asked again before its turn written once, as it is last. Who reads one that waits, waits for
 * it. One that fails: flash.bin's is told to the firmware (VIBE_EV_MEDIA 101), that gives it again */
typedef struct wjob { struct wjob *next; int n; char path[1200]; uint8_t d[]; } wjob;
static wjob *w_q, *w_now;                                /* waiting; being written (w_mu's, both) */
static int w_on;
static volatile int w_fail;
static pthread_mutex_t w_mu = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t w_cv = PTHREAD_COND_INITIALIZER;
static void store_done(const char *path, int rc)
{
    size_t l = strlen(path);
    if (!rc)
        return;
    hlog("cannot write %s", path);
    if (l >= 10 && !strcmp(path + l - 10, "/flash.bin"))
        __atomic_store_n(&w_fail, 1, __ATOMIC_RELEASE);
}
static void *store_run(void *x)
{
    cpu_set_t c;
    int i;
    (void)x;
    CPU_ZERO(&c);
    for (i = 0; i < CPU_SETSIZE; i++)
        CPU_SET(i, &c);
    pthread_setaffinity_np(pthread_self(), sizeof c, &c);   /* (--cpu's core is the sound's) */
    pthread_mutex_lock(&w_mu);
    for (;;) {
        int rc;
        while (!w_q)
            pthread_cond_wait(&w_cv, &w_mu);
        w_now = w_q, w_q = w_q->next;
        pthread_mutex_unlock(&w_mu);
        rc = write_atomic(w_now->path, w_now->d, w_now->n);
        store_done(w_now->path, rc);
        pthread_mutex_lock(&w_mu);
        free(w_now), w_now = 0;
        pthread_cond_broadcast(&w_cv);
    }
    return 0;
}
static void store_wait(const char *path)                 /* till path is written; 0: till all are */
{
    pthread_mutex_lock(&w_mu);
    for (;;) {
        wjob *j = w_q;
        int on = w_now && (!path || !strcmp(w_now->path, path));
        for (; j && !on; j = j->next)
            on = !path || !strcmp(j->path, path);
        if (!on)
            break;
        pthread_cond_wait(&w_cv, &w_mu);
    }
    pthread_mutex_unlock(&w_mu);
}
static int store_end(void)                               /* the last wait, with an end: a card that hangs and gives no error */
{                                                        /* does not keep the box on. 0 all written */
    const char *e = getenv("LNP_TEST_STUCK");            /* (tests: seconds) */
    double till = now_s() + (e ? atof(e) : 60.0);
    int left;
    for (;;) {
        pthread_mutex_lock(&w_mu);
        left = w_q || w_now;
        pthread_mutex_unlock(&w_mu);
        if (!left || now_s() >= till)
            return left;
        usleep(5000);
    }
}
static int store_put(const char *path, const void *d, int n)   /* 0 taken */
{
    wjob *j = malloc(sizeof *j + (size_t)n), **p;
    if (!j)
        return -1;
    j->next = 0, j->n = n;
    snprintf(j->path, sizeof j->path, "%s", path);
    if (n)
        memcpy(j->d, d, (size_t)n);
    pthread_mutex_lock(&w_mu);
    if (!w_on) {
        pthread_attr_t at;
        pthread_t th;
        struct sched_param sp = {0};
        pthread_attr_init(&at);
        pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
        pthread_attr_setinheritsched(&at, PTHREAD_EXPLICIT_SCHED);
        pthread_attr_setschedpolicy(&at, SCHED_OTHER);
        pthread_attr_setschedparam(&at, &sp);
        w_on = !pthread_create(&th, &at, store_run, 0);
        pthread_attr_destroy(&at);
    }
    if (!w_on) {                                         /* (no thread: here and now) */
        int rc;
        pthread_mutex_unlock(&w_mu);
        rc = write_atomic(path, d, n);
        free(j);
        return rc;
    }
    for (p = &w_q; *p && strcmp((*p)->path, path); p = &(*p)->next) {}
    if (*p) {
        wjob *o = *p;
        j->next = o->next;
        free(o);
    }
    *p = j;
    pthread_cond_broadcast(&w_cv);
    pthread_mutex_unlock(&w_mu);
    return 0;
}
static int store_path(char *out, size_t max, const char *name, int len)
{
    int i;
    if (len < 1 || len > 127)
        return -1;
    for (i = 0; i < len; i++)                     /* (vibe_sdk.c checked it; checked again: never leave the folder) */
        if (!((name[i] >= 'a' && name[i] <= 'z') || (name[i] >= '0' && name[i] <= '9') || name[i] == '.' || name[i] == '_' ||
              name[i] == '-' || name[i] == '/') || (name[i] == '.' && (i == 0 || name[i - 1] == '/')))
            return -1;
    return snprintf(out, max, "%s/%.*s", store_dir, len, name) < (int)max ? 0 : -1;
}
static long file_size(const char *p)
{
    struct stat st;
    return stat(p, &st) == 0 && S_ISREG(st.st_mode) ? (long)st.st_size : -1;
}
static int read_at(const char *p, long off, void *d, int n)
{
    int fd = open(p, O_RDONLY | O_CLOEXEC), r;
    if (fd < 0)
        return -1;
    r = (int)pread(fd, d, (size_t)n, off);
    close(fd);
    return r < 0 ? -1 : r;
}
static int list_rec(const char *base, const char *rel, char *out, int max, int *at)
{
    char p[1200];
    DIR *d;
    struct dirent *e;
    snprintf(p, sizeof p, "%s%s%s", base, *rel ? "/" : "", rel);
    d = opendir(p);
    if (!d)
        return 0;
    while ((e = readdir(d))) {
        char r[400], f[1600];
        struct stat st;
        if (e->d_name[0] == '.')
            continue;
        snprintf(r, sizeof r, "%s%s%s", rel, *rel ? "/" : "", e->d_name);
        snprintf(f, sizeof f, "%s/%s", base, r);
        if (lstat(f, &st))
            continue;
        if (S_ISDIR(st.st_mode))
            list_rec(base, r, out, max, at);
        else if (S_ISREG(st.st_mode) && !strstr(e->d_name, ".tmp~")) {
            int l = (int)strlen(r);
            if (*at + l + 1 > max)
                continue;                          /* (whole names only) */
            memcpy(out + *at, r, (size_t)l);
            out[*at + l] = '\n';
            *at += l + 1;
        }
    }
    closedir(d);
    return 0;
}

/* ---- media (ops 6-12): sources = the data folder's "media" (writes go there) and USB sticks mounted under /media ---- */
#define MSRC_MAX 8
typedef struct { char key[48], label[64], root[512]; char flags[4]; } msrc;
static msrc msrcs[MSRC_MAX];
static int nmsrc, media_asked;
static uint32_t media_sig;
static uint32_t scan_sources(msrc *s, int *n)
{
    const char *roots[] = { getenv("LNP_TEST_MEDIA") ? getenv("LNP_TEST_MEDIA") : "/media", "/run/media" };   /* (tests) */
    uint32_t sig = 2166136261u;
    unsigned i;
    *n = 0;
    snprintf(s[0].key, sizeof s[0].key, "card");
    snprintf(s[0].label, sizeof s[0].label, "CARD");
    snprintf(s[0].root, sizeof s[0].root, "%s/media", opt.data);
    snprintf(s[0].flags, sizeof s[0].flags, "w");
    *n = 1;
    for (i = 0; i < 2; i++) {
        DIR *d = opendir(roots[i]);
        struct dirent *e;
        if (!d)
            continue;
        while ((e = readdir(d)) && *n < MSRC_MAX) {
            char p[600];
            struct stat st, up;
            const char *c;
            int ok = 1;
            if (e->d_name[0] == '.')
                continue;
            snprintf(p, sizeof p, "%s/%s", roots[i], e->d_name);
            if (stat(p, &st) || !S_ISDIR(st.st_mode) || stat(roots[i], &up) || st.st_dev == up.st_dev)
                continue;                          /* (a mount point only: a stick, not an empty folder) */
            for (c = e->d_name; *c; c++)
                if (!((*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9') || *c == '_' || *c == '-'))
                    ok = 0;
            if (!ok || strlen(e->d_name) > 40)
                continue;
            snprintf(s[*n].key, sizeof s[*n].key, "usb-%s", e->d_name);
            snprintf(s[*n].label, sizeof s[*n].label, "%s", e->d_name);
            snprintf(s[*n].root, sizeof s[*n].root, "%s", p);
            snprintf(s[*n].flags, sizeof s[*n].flags, "u");
            (*n)++;
        }
        closedir(d);
    }
    for (i = 0; i < (unsigned)*n; i++) {
        const char *k = s[i].key;
        while (*k)
            sig = (sig ^ (uint8_t)*k++) * 16777619u;
    }
    return sig;
}
static int media_resolve(const char *path, int len, char *out, size_t max)   /* "<key>/<parts>" -> a real path */
{
    int i, k;
    char p[1100];
    if (len < 1 || len > 1023 || memchr(path, 0, (size_t)len))
        return -1;                                 /* (a NUL inside: the checks below would see less than the path) */
    memcpy(p, path, (size_t)len);
    p[len] = 0;
    for (i = 0; p[i] && p[i] != '/'; i++) {}
    for (k = 0; k < nmsrc; k++)
        if ((int)strlen(msrcs[k].key) == i && !strncmp(p, msrcs[k].key, (size_t)i))
            break;
    if (k == nmsrc)
        return -1;
    if (strstr(p, "/../") || strstr(p, "/./") || strstr(p, "\\") || (i < len && (!strcmp(p + len - 3, "/..") || !strcmp(p + len - 2, "/."))))
        return -1;
    if (snprintf(out, max, "%s%s", msrcs[k].root, p + i) >= (int)max)
        return -1;
#if LNP_WASM
    {                                              /* (a link on a stick may lead anywhere: only what is really in the source) */
        char real[PATH_MAX], root[PATH_MAX];
        size_t l;
        if (!realpath(out, real) || !realpath(msrcs[k].root, root))
            return -1;
        l = strlen(root);
        if (strncmp(real, root, l) || (real[l] && real[l] != '/'))
            return -1;
    }
#endif
    return 0;
}
static int cmp_ent(const void *a, const void *b)
{
    const char *x = *(const char *const *)a, *y = *(const char *const *)b;
    if (x[0] != y[0])
        return x[0] == 'd' ? -1 : 1;              /* (folders first) */
    return strcmp(x + 1, y + 1);
}
static int media_list(const char *dir, int skip, char *out, int max)
{
    DIR *d = opendir(dir);
    struct dirent *e;
    char **v = 0;
    int n = 0, cap = 0, i, at = 0;
    if (!d)
        return -1;
    while ((e = readdir(d))) {
        char f[2048];
        struct stat st;
        if (e->d_name[0] == '.')
            continue;
        snprintf(f, sizeof f, "%s/%s", dir, e->d_name);
        if (lstat(f, &st) || !(S_ISDIR(st.st_mode) || S_ISREG(st.st_mode)) || strstr(e->d_name, ".part~"))
            continue;                              /* (links and half-written files are left out) */
        if (n == cap) {
            char **nv = realloc(v, sizeof *v * (size_t)(cap = cap ? cap * 2 : 64));
            if (!nv)
                break;
            v = nv;
        }
        v[n] = malloc(strlen(e->d_name) + 32);
        if (!v[n])
            break;
        if (S_ISDIR(st.st_mode))
            sprintf(v[n], "d%s\t", e->d_name);
        else
            sprintf(v[n], "f%s\t%lld", e->d_name, (long long)st.st_size);
        n++;
    }
    closedir(d);
    qsort(v, (size_t)n, sizeof *v, cmp_ent);
    for (i = skip < 0 ? 0 : skip; i < n; i++) {
        char line[600], *tab = strchr(v[i] + 1, '\t');
        int l;
        *tab = 0;
        l = snprintf(line, sizeof line, "%c\t%s\t%s\n", v[i][0], tab + 1, v[i] + 1);
        if (l >= (int)sizeof line || at + l > max)
            break;
        memcpy(out + at, line, (size_t)l);
        at += l;
    }
    for (i = 0; i < n; i++)
        free(v[i]);
    free(v);
    return at;
}
#define MH_MAX 8
static struct { int fd, closing; char tmp[1200], fin[1200]; } mh[MH_MAX + 1];   /* closing: its fd is mh_run's; free after */
/* What is saved goes to the card; with a USB stick in, a copy goes there too, "VIBE FM/<id>/<name>" (the box's card is the
 * system's and stays inside). By itself, beside the sound: a slow stick holds nothing up. Never over a file there */
static int stick_said, stick_busy;                       /* to tell the firmware: 1 copied, -1 not; copies under way */
typedef struct { char from[1200], dir[1200], name[300]; } stick_job;
static void *stick_run(void *u)
{
    stick_job *j = u;
    char fin[1600], tmp[1700], b[16384];
    const char *dot = strrchr(j->name, '.');
    int in = open(j->from, O_RDONLY | O_CLOEXEC), out = -1, k, n = 0, ok = 0;
    if (in >= 0 && !mkdirs(j->dir, 1)) {
        for (k = 1; k < 1000; k++) {
            if (k == 1)
                snprintf(fin, sizeof fin, "%s/%s", j->dir, j->name);
            else
                snprintf(fin, sizeof fin, "%s/%.*s (%d)%s", j->dir, dot ? (int)(dot - j->name) : (int)strlen(j->name), j->name,
                         k, dot ? dot : "");
            if (access(fin, F_OK))
                break;
        }
        snprintf(tmp, sizeof tmp, "%s.part~", fin);
        out = open(tmp, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
        while (out >= 0 && (n = (int)read(in, b, sizeof b)) > 0)
            if (write(out, b, (size_t)n) != n) {
                n = -1;
                break;
            }
        if (out >= 0) {
            ok = n == 0 && fsync(out) == 0;
            ok = close(out) == 0 && ok;
            if (!ok || rename(tmp, fin))
                unlink(tmp), ok = 0;
            else if ((out = open(j->dir, O_RDONLY | O_DIRECTORY | O_CLOEXEC)) >= 0)
                ok = fsync(out) == 0 && syncfs(out) == 0, close(out);   /* (all of it on the stick before it is said) */
        }
    }
    if (in >= 0)
        close(in);
    hlog("USB stick: %s %s", ok ? "copied" : "NOT copied:", ok ? fin : j->name);
    free(j);
    __atomic_store_n(&stick_said, ok ? 1 : -1, __ATOMIC_RELEASE);
    __atomic_sub_fetch(&stick_busy, 1, __ATOMIC_RELEASE);
    return 0;
}
static void stick_copy(const char *fin)
{
    int k;
    for (k = 1; k < nmsrc; k++)
        if (msrcs[k].flags[0] == 'u') {
            stick_job *j = calloc(1, sizeof *j);
            const char *sl = strrchr(fin, '/');
            pthread_attr_t at;
            pthread_t th;
            if (!j)
                return;
            snprintf(j->from, sizeof j->from, "%s", fin);
            snprintf(j->dir, sizeof j->dir, "%s/VIBE FM/%s", msrcs[k].root, opt.id);
            snprintf(j->name, sizeof j->name, "%s", sl ? sl + 1 : fin);
            pthread_attr_init(&at);
            pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
            __atomic_add_fetch(&stick_busy, 1, __ATOMIC_RELAXED);
            if (pthread_create(&th, &at, stick_run, j)) {
                free(j);
                __atomic_sub_fetch(&stick_busy, 1, __ATOMIC_RELAXED);
                __atomic_store_n(&stick_said, -1, __ATOMIC_RELEASE);
            }
            pthread_attr_destroy(&at);
            return;                                /* (the first stick only) */
        }
}
static int media_written[MH_MAX + 1];                    /* 1 kept, -1 failed: VIBE_EV_MEDIA from the control flow */
/* A saved file is closed by a thread of its own: the card's fsync takes what it takes (hundreds of ms on some), and the
 * control flow also takes the MIDI in: a note would wait for it */
static void *mh_run(void *u)
{
    int h = (int)(intptr_t)u, ok = fsync(mh[h].fd) == 0;
    ok = close(mh[h].fd) == 0 && ok;
    ok = ok && !rename(mh[h].tmp, mh[h].fin);
    if (ok) {
        char dir[1200], *sl;
        int d;
        snprintf(dir, sizeof dir, "%s", mh[h].fin);
        if ((sl = strrchr(dir, '/')))
            *sl = 0;
        if ((d = open(dir, O_RDONLY | O_DIRECTORY | O_CLOEXEC)) >= 0)
            fsync(d), close(d);
    } else
        unlink(mh[h].tmp);
    __atomic_store_n(&media_written[h], ok ? 1 : -1, __ATOMIC_RELEASE);
    __atomic_store_n(&mh[h].closing, 0, __ATOMIC_RELEASE);
    return 0;
}
static void mh_told(int say)                              /* the control flow: the files kept since, and their copies */
{
    int h, w;
    for (h = 1; h <= MH_MAX; h++) {
        if (mh[h].fd <= 0 || __atomic_load_n(&mh[h].closing, __ATOMIC_ACQUIRE) || !(w = __atomic_exchange_n(&media_written[h], 0, __ATOMIC_ACQUIRE)))
            continue;
        mh[h].fd = 0;                                     /* (free again) */
        if (w > 0)
            stick_copy(mh[h].fin);
        if (say)
            vibe_wasm_event(VIBE_EV_MEDIA, VIBE_MEDIA_EV_WRITTEN, w > 0, (float)h, 0);
    }
}
static void media_end(void)                               /* switching off: what is under way is ended, not cut */
{
    int h, k, open_ = 0;
    for (h = 1; h <= MH_MAX; h++)
        for (k = 0; k < 3000 && __atomic_load_n(&mh[h].closing, __ATOMIC_ACQUIRE); k++)
            usleep(10000);
    mh_told(0);
    for (h = 1; h <= MH_MAX; h++)
        if (mh[h].fd > 0 && !__atomic_load_n(&mh[h].closing, __ATOMIC_ACQUIRE))
            close(mh[h].fd), unlink(mh[h].tmp), mh[h].fd = 0, open_++;   /* (half a file is no file) */
    if (open_)
        hlog("media: %d file(s) not finished: left out", open_);
    for (k = 0; k < 6000 && __atomic_load_n(&stick_busy, __ATOMIC_ACQUIRE) > 0; k++)
        usleep(10000);
    if (k == 6000)
        hlog("USB stick: NOT copied in a minute: on the card only");
}
static void media_clean(void)                             /* half files of a power cut: gone at the start */
{
    char dir[1200], f[1600];
    struct dirent *e;
    DIR *d;
    snprintf(dir, sizeof dir, "%s/media/VIBE FM/%s", opt.data, opt.id);
    if (!(d = opendir(dir)))
        return;
    while ((e = readdir(d))) {
        size_t n = strlen(e->d_name);
        if (n > 6 && !strcmp(e->d_name + n - 6, ".part~") && snprintf(f, sizeof f, "%s/%s", dir, e->d_name) < (int)sizeof f)
            unlink(f);
    }
    closedir(d);
}

__attribute__((weak)) void lnp_power_off(void);          /* (LIVEnPERF's, targets/vibe/livenperf; another firmware: VIBE_EV_SAVE) */
int vibe_host_store(int op, const char *name, int len, void *data, int n)
{
    char p[1200];
    long sz;
    switch (op) {
    case 0:                                          /* read */
        if (len == 13 && !memcmp(name, "lnp-host.caps", 13)) {   /* (what this host has: the firmware asks) */
            char caps[16];                          /* (tests: LNP_TEST_DIN) */
            snprintf(caps, sizeof caps, "%s,ped%s%s", din_c >= 0 || thru_fd >= 0 || getenv("LNP_TEST_DIN") ? "din" : "-", getenv("LNP_FW_MENU") ? ",fw" : "", opt.web ? ",web" : "");
            int l = (int)strlen(caps) < n ? (int)strlen(caps) : n;
            memcpy(data, caps, (size_t)l);
            return l;
        }
        if (len == 10 && !memcmp(name, "wifi.state", 10))    /* (v_wifi.c) no file: the network now; -1 without lnp-web */
            return web_state(data, n);
        if (store_path(p, sizeof p, name, len))
            return -1;
        store_wait(p);
        if ((sz = file_size(p)) < 0)
            return -1;
        return read_at(p, 0, data, n < sz ? n : (int)sz);
    case 1:                                          /* write */
        if (len == 8 && !memcmp(name, "wifi.run", 8)) {      /* (never kept: each start is with the Wi-Fi off) */
            web_ask(n >= 1 && ((const uint8_t *)data)[0] == 1);
            return 0;
        }
        if (store_path(p, sizeof p, name, len) || mkdirs(p, 0) || store_put(p, data, n))
            return -1;
        if (len == 13 && !memcmp(name, "midi-thru.cfg", 13) && n >= 1)
            thru_set(((const uint8_t *)data)[0]);
        if (len == 9 && !memcmp(name, "pedal.cfg", 9) && n >= 1)
            pedal_set(((const uint8_t *)data)[0]);
        return 0;
    case 2:                                          /* size */
        if (store_path(p, sizeof p, name, len))
            return -1;
        store_wait(p);
        return (int)file_size(p);
    case 3:                                          /* delete */
        if (store_path(p, sizeof p, name, len))
            return -1;
        store_wait(p);
        return unlink(p) ? -1 : 0;
    case 4: {                                        /* list: full names, one per line */
        int at = 0;
        store_wait(0);
        list_rec(store_dir, "", data, n, &at);
        return at;
    }
    case 5: {                                        /* read at: the offset in the data's first 4 bytes */
        const uint8_t *b = data;
        long off = (long)((uint32_t)b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24);
        if (store_path(p, sizeof p, name, len))
            return -1;
        store_wait(p);
        if (file_size(p) < 0)
            return -1;
        return read_at(p, off, data, n);
    }
    case 6: {                                        /* media sources */
        int k, at = 0;
        media_asked = 1;
        for (k = 0; k < nmsrc; k++) {
            char line[200];
            int l = snprintf(line, sizeof line, "%s\t%s\t%s\n", msrcs[k].key, msrcs[k].flags, msrcs[k].label);
            if (at + l > n)
                break;
            memcpy((char *)data + at, line, (size_t)l);
            at += l;
        }
        return at;
    }
    case 7: {                                        /* list a folder: the skip in the first 4 bytes */
        const uint8_t *b = data;
        int skip = (int)((uint32_t)b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24);
        return media_resolve(name, len, p, sizeof p) ? -1 : media_list(p, skip, data, n);
    }
    case 8: {                                        /* stat: bytes, mtime */
        struct stat st;
        uint64_t *t = data;
        if (media_resolve(name, len, p, sizeof p) || stat(p, &st))
            return -1;
        if (n >= 16)
            t[0] = (uint64_t)st.st_size, t[1] = (uint64_t)st.st_mtime;
        return S_ISDIR(st.st_mode) ? 2 : S_ISREG(st.st_mode) ? 1 : -1;
    }
    case 9: {                                        /* read: the offset in the first 8 bytes */
        const uint8_t *b = data;
        uint64_t off = 0;
        int i;
        for (i = 0; i < 8; i++)
            off |= (uint64_t)b[i] << (8 * i);
        if (media_resolve(name, len, p, sizeof p) || file_size(p) < 0)
            return -1;
        return read_at(p, (long)off, data, n);
    }
    case 10: {                                       /* create in "VIBE FM/<id>/" on the writing source */
        char dir[1200], wish[300];
        int h, k;
        if (len < 1 || len > 255 || memchr(name, '/', (size_t)len) || name[0] == '.')
            return -1;
        for (h = 1; h <= MH_MAX && mh[h].fd > 0; h++) {}
        if (h > MH_MAX)
            return -1;
        snprintf(wish, sizeof wish, "%.*s", len, name);
        snprintf(dir, sizeof dir, "%s/VIBE FM/%s", msrcs[0].root, opt.id);
        if (mkdirs(dir, 1))
            return -1;
        for (k = 1; k < 1000; k++) {
            const char *dot = strrchr(wish, '.');
            if (k == 1)
                snprintf(mh[h].fin, sizeof mh[h].fin, "%s/%s", dir, wish);
            else if (dot)
                snprintf(mh[h].fin, sizeof mh[h].fin, "%s/%.*s (%d)%s", dir, (int)(dot - wish), wish, k, dot);
            else
                snprintf(mh[h].fin, sizeof mh[h].fin, "%s/%s (%d)", dir, wish, k);
            if (access(mh[h].fin, F_OK))
                break;
        }
        snprintf(mh[h].tmp, sizeof mh[h].tmp, "%s.part~", mh[h].fin);
        mh[h].fd = open(mh[h].tmp, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
        if (mh[h].fd < 0) {
            mh[h].fd = 0;
            return -1;
        }
        snprintf(data, (size_t)n, "card%s", mh[h].fin + strlen(msrcs[0].root));
        return h;
    }
    case 11:                                         /* append */
        if (len < 1 || len > MH_MAX || mh[len].fd <= 0 || __atomic_load_n(&mh[len].closing, __ATOMIC_ACQUIRE) || __atomic_load_n(&media_written[len], __ATOMIC_ACQUIRE))
            return -1;
        return n == 0 || write(mh[len].fd, data, (size_t)n) == n ? 0 : -1;
    case 12: {                                       /* close: keep or throw away */
        pthread_attr_t at;
        pthread_t th;
        if (len < 1 || len > MH_MAX || mh[len].fd <= 0 || __atomic_load_n(&mh[len].closing, __ATOMIC_ACQUIRE) || __atomic_load_n(&media_written[len], __ATOMIC_ACQUIRE))
            return -1;
        if (!n) {
            close(mh[len].fd), unlink(mh[len].tmp), mh[len].fd = 0;
            return 0;
        }
        __atomic_store_n(&mh[len].closing, 1, __ATOMIC_RELAXED);
        pthread_attr_init(&at);
        pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
        if (pthread_create(&th, &at, mh_run, (void *)(intptr_t)len))
            mh_run((void *)(intptr_t)len);
        pthread_attr_destroy(&at);
        return 0;
    }
    case 13:                                         /* drops: none on this host */
        return -1;
#if LNP_WASM
    case 14: {                                       /* the device: the base, and the controller's eight faders */
        vibe_device_info d = { .keys = VIBE_KEYS, .pads = VIBE_PADS, .faders = 8, .touch = 1, .pad_cols = 4, .pad_rows = 4,
                               .display_w = VIBE_SCREEN_W, .display_h = VIBE_SCREEN_H, .name = "FW-HOST" };
        if (n < (int)sizeof d)
            return -1;
        memcpy(data, &d, sizeof d);
        return (int)sizeof d;
    }
#endif
    default:                                         /* 14 device, 15 media add, 16-18 scale: the SDK's defaults */
        return -1;
    }
}
static int in_on, in_ok;                         /* the firmware asked for the input; the card has a capture side */
void vibe_host_log(const char *s, int n) { fprintf(stderr, "[fw] %.*s\n", n, s); }
void vibe_host_request(int what)
{
    if (what == 2) {                                 /* VIBE_REQ_AUDIO_INPUT: IN 1 / IN 2 from the card's capture */
        if (!__atomic_exchange_n(&in_on, 1, __ATOMIC_RELEASE))
            hlog("audio input on (%s)", in_ok ? "the card's capture" : "this card has none: the firmware says NO INPUT");
    } else if (what == 3) {                          /* VIBE_REQ_RESTART: exit 75, the service starts us again */
        hlog("firmware asked for a restart");
        exit_code = 75; SET_QUIT();
#if LNP_WASM
    } else if (what == VIBE_REQ_FIRMWARE_MENU) {     /* HOME held 1 s */
        hlog("another firmware is wanted");
        if (!exit_code)
            exit_code = FW_EXIT_MENU;
        SET_QUIT();
#else
    } else if (what == VIBE_REQ_FIRMWARE_MENU && getenv("LNP_FW_MENU")) {   /* GLO > INFO (v_glo.c): the service opens the list */
        hlog("the other firmwares are wanted");
        exit_code = 77; SET_QUIT();
#endif
    } else if (opt.verbose)
        hlog("request %d (not on this host)", what);
}

#if LNP_WASM
#define FW_SHARE (64L << 20)                      /* a firmware's own files, all together */
#define FW_FREE  (64L << 20)                      /* left on the card for LIVEnPERF, always */
void fw_host_stop(int code) { exit_code = code == FW_EXIT_BROKEN ? fw_host_code(code) : code; SET_QUIT(); }   /* (asked to end, and it breaks: as asked) */
int fw_host_code(int code) { return exit_code ? exit_code : code; }
void fw_host_flush(void)
{
    double till = now_s() + 10;
    int left = 1;
    while (left && now_s() < till) {
        pthread_mutex_lock(&w_mu);
        left = w_q || w_now;
        pthread_mutex_unlock(&w_mu);
        usleep(5000);
    }
}
static long dir_size(const char *dir, int deep)
{
    DIR *d = opendir(dir);
    struct dirent *e;
    struct stat st;
    char p[1200];
    long sum = 0;
    while (d && (e = readdir(d)))
        if (e->d_name[0] != '.' && snprintf(p, sizeof p, "%s/%s", dir, e->d_name) < (int)sizeof p && !lstat(p, &st))
            sum += S_ISDIR(st.st_mode) ? (deep < 6 ? dir_size(p, deep + 1) : 0) : (long)st.st_size + 4096;
    if (d)
        closedir(d);
    return sum;
}
int fw_host_room(int more)
{
    static long taken;
    struct statvfs v;
    if (statvfs(opt.data, &v) || (double)v.f_bavail * (double)v.f_frsize < (double)FW_FREE + (more > 0 ? more : 0) ||
        (v.f_files && v.f_favail < 4096))              /* (LIVEnPERF's files need a place too: empty files take it) */
        return 0;
    if (more < 0)
        return 1;
    if (!taken || taken + more > FW_SHARE) {           /* (counted up between the looks: a write waits in its thread) */
        store_wait(0);
        taken = dir_size(store_dir, 0) + 1;
    }
    if (taken + more > FW_SHARE)
        return 0;
    taken += more + 4096;
    return 1;
}
#endif

/* ================================================================ audio ========================================= */
static volatile uint64_t blocks, xruns, allow;   /* allow: --fast, the blocks the control flow lets the audio run */
#define BLOCKS() __atomic_load_n(&blocks, __ATOMIC_ACQUIRE)   /* render writes, other flows read */
#define XRUNS() __atomic_load_n(&xruns, __ATOMIC_RELAXED)
static double worst_block_s, sum_block_s;
static float peak;
static FILE *wav;
static uint32_t wav_frames;
static void wav_header(void)
{
    uint32_t data = wav_frames * 4u, v;
    uint16_t s;
    fseek(wav, 0, SEEK_SET);
    fwrite("RIFF", 1, 4, wav); v = 36u + data; fwrite(&v, 4, 1, wav);
    fwrite("WAVEfmt ", 1, 8, wav); v = 16; fwrite(&v, 4, 1, wav);
    s = 1; fwrite(&s, 2, 1, wav); s = 2; fwrite(&s, 2, 1, wav);
    v = (uint32_t)opt.rate; fwrite(&v, 4, 1, wav); v = (uint32_t)opt.rate * 4u; fwrite(&v, 4, 1, wav);
    s = 4; fwrite(&s, 2, 1, wav); s = 16; fwrite(&s, 2, 1, wav);
    fwrite("data", 1, 4, wav); fwrite(&data, 4, 1, wav);
    fseek(wav, 0, SEEK_END);
}
static ctlr cx;                                    /* the controller of another make (its section, below MIDI) */
#include "lnp_latency.h"                          /* --latency */
static int capture(float *in1, float *in2, int frames);
#if LNP_WASM
static uint32_t fwc_gain = 0x3F800000u;                /* the volume, a float's bits: the main flow to the audio */
#define FWC_VOL_SET(v) do { float f_ = (v); uint32_t b_; memcpy(&b_, &f_, 4); __atomic_store_n(&fwc_gain, b_, __ATOMIC_RELAXED); } while (0)
static void fwc_gain_run(float *l, float *r, int frames)
{
    static float now = -1.0f;
    uint32_t b = __atomic_load_n(&fwc_gain, __ATOMIC_RELAXED);
    float to, d;
    int i;
    memcpy(&to, &b, 4);
    to *= to;                                          /* (as heard: half the way is about -12 dB) */
    now = now < 0.0f ? to : now;
    if (now == 1.0f && to == 1.0f)
        return;
    d = (to - now) / (float)frames;
    for (i = 0; i < frames; i++)
        now += d, l[i] *= now, r[i] *= now;
    now = to;
}
#endif
static void render(int16_t *pcm, int frames)
{
    float *io = vibe_wasm_io(), *l = io + VIBE_MAX_BLOCK, *r = io + 2 * VIBE_MAX_BLOCK;
    double t = now_s();
    int i, has_in = capture(io, io + 3 * VIBE_MAX_BLOCK, frames);   /* (the SDK's io: IN 1, L, R, IN 2) */
    vibe_wasm_audio(frames, has_in);
#if LNP_WASM
    fwc_gain_run(l, r, frames);
#endif
    t = now_s() - t;
    sum_block_s += t;
    if (t > worst_block_s)
        worst_block_s = t;
    for (i = 0; i < frames; i++) {
        float a = l[i], b = r[i];
        if (fabsf(a) > peak) peak = fabsf(a);
        if (fabsf(b) > peak) peak = fabsf(b);
        a = a > 1.0f ? 1.0f : a < -1.0f ? -1.0f : a;
        b = b > 1.0f ? 1.0f : b < -1.0f ? -1.0f : b;
        pcm[2 * i] = (int16_t)lrintf(a * 32767.0f);
        pcm[2 * i + 1] = (int16_t)lrintf(b * 32767.0f);
    }
    if (wav) {
        fwrite(pcm, 4, (size_t)frames, wav);
        wav_frames += (uint32_t)frames;
    }
    __atomic_fetch_add(&blocks, 1, __ATOMIC_RELEASE);
}
/* --cpu N: the audio and the control flow on ONE core, as on the FM-1, where the audio is an interrupt that stops the
 * main loop and never runs beside it. The firmware's core was written for that (its rings publish with a compiler
 * barrier only, and the main loop and the audio share state without locks): on one core with the audio at real-time
 * priority it behaves as on the FM-1, on four cores in parallel it does not (ThreadSanitizer, LNP-HOST.txt). */
static void pin_cpu(void)
{
    cpu_set_t c;
    if (opt.cpu < 0)
        return;
    CPU_ZERO(&c);
    CPU_SET(opt.cpu, &c);
    if (pthread_setaffinity_np(pthread_self(), sizeof c, &c))
        hlog("cannot pin to core %d", opt.cpu);
}
static void set_rt(int prio)
{
    pin_cpu();
    struct sched_param sp;
    sp.sched_priority = prio;
    if (opt.rt && pthread_setschedparam(pthread_self(), SCHED_FIFO, &sp) && opt.verbose)
        hlog("no real-time priority (%s): running as a normal thread", strerror(errno));
}
static void *audio_null(void *u)                     /* no device: real-time pacing, or as fast as it goes (--fast) */
{
    int16_t pcm[2 * VIBE_MAX_BLOCK];
    double t0 = now_s(), per = (double)opt.period / opt.rate;
    int late = 0;
    (void)u;
    set_rt(70);
    while (!QUIT()) {
        if (opt.fast && __atomic_load_n(&blocks, __ATOMIC_ACQUIRE) >= __atomic_load_n(&allow, __ATOMIC_ACQUIRE)) {
            sched_yield();                         /* (tests: audio and control in step, 15 ms of audio per picture) */
            continue;
        }
        render(pcm, opt.period);
        lat_block(pcm, opt.period, -1);
        if (!opt.fast) {
            double due = t0 + (double)BLOCKS() * per, w = due - now_s();
            if (w > 0) {
                struct timespec ts = { 0, (long)(w * 1e9) };
                nanosleep(&ts, 0);
                late = 0;
            } else if (w < -per * (opt.periods - 1) && !late)   /* (a card with this buffer would have run dry: once each time) */
                late = 1, __atomic_fetch_add(&xruns, 1, __ATOMIC_RELAXED);
        }
    }
    return 0;
}
#if LNP_ALSA
static snd_pcm_t *pcm_h, *cap_h;
/* The input: the same card's capture side, opened with the output and started with it (snd_pcm_link: one clock, a
 * fixed delay), read without waiting before each block. Always read, so it never overruns; handed to the firmware
 * only once it asked (VIBE_REQ_AUDIO_INPUT). A short read (the first blocks, an xrun) is filled with silence. */
static int capture(float *in1, float *in2, int frames)
{
    int16_t b[2 * VIBE_MAX_BLOCK];
    snd_pcm_sframes_t n;
    int i;
    if (!cap_h)
        return 0;
    n = snd_pcm_readi(cap_h, b, (snd_pcm_uframes_t)frames);
    if (n < 0) {
        if (n != -EAGAIN) {
            __atomic_fetch_add(&xruns, 1, __ATOMIC_RELAXED);
            if (snd_pcm_recover(cap_h, (int)n, 1) >= 0)
                snd_pcm_start(cap_h);
        }
        n = 0;
    }
    if (lat.want && n > 0)
        lat_input(b, (int)n, snd_pcm_avail(cap_h));
    if (!__atomic_load_n(&in_on, __ATOMIC_ACQUIRE))
        return 0;
    for (i = 0; i < frames; i++) {
        in1[i] = i < n ? (float)b[2 * i] * (1.0f / 32768.0f) : 0.0f;
        in2[i] = i < n ? (float)b[2 * i + 1] * (1.0f / 32768.0f) : 0.0f;
    }
    return 3;
}
static void capture_open(snd_pcm_uframes_t per)
{
    snd_pcm_hw_params_t *hw;
    snd_pcm_uframes_t buf = per * 8u;
    unsigned rate = (unsigned)opt.rate;
    int e;
    if ((e = snd_pcm_open(&cap_h, opt.audio_dev, SND_PCM_STREAM_CAPTURE, SND_PCM_NONBLOCK)) < 0) {
        hlog("audio: no input on %s (%s)", opt.audio_dev, snd_strerror(e));
        cap_h = 0;
        return;
    }
    snd_pcm_hw_params_alloca(&hw);
    snd_pcm_hw_params_any(cap_h, hw);
    snd_pcm_hw_params_set_access(cap_h, hw, SND_PCM_ACCESS_RW_INTERLEAVED);
    snd_pcm_hw_params_set_format(cap_h, hw, SND_PCM_FORMAT_S16_LE);
    snd_pcm_hw_params_set_channels(cap_h, hw, 2);
    snd_pcm_hw_params_set_rate(cap_h, hw, rate, 0);
    snd_pcm_hw_params_set_period_size_near(cap_h, hw, &per, 0);
    snd_pcm_hw_params_set_buffer_size_near(cap_h, hw, &buf);
    if ((e = snd_pcm_hw_params(cap_h, hw)) < 0) {
        hlog("audio: the input of %s refuses 16-bit stereo at %u Hz: %s", opt.audio_dev, rate, snd_strerror(e));
        snd_pcm_close(cap_h);
        cap_h = 0;
        return;
    }
    if (snd_pcm_link(pcm_h, cap_h) < 0) {          /* (not linkable: it starts now, a few ms ahead) */
        snd_pcm_prepare(cap_h);
        snd_pcm_start(cap_h);
    }
    in_ok = 1;
    hlog("audio: input on %s, 2 channels (IN 1 / IN 2)", opt.audio_dev);
}
static int alsa_open(void)
{
    snd_pcm_hw_params_t *hw;
    snd_pcm_sw_params_t *sw;
    snd_pcm_uframes_t per = (snd_pcm_uframes_t)opt.period, buf = (snd_pcm_uframes_t)(opt.period * opt.periods);
    unsigned rate = (unsigned)opt.rate;
    int e;
    if ((e = snd_pcm_open(&pcm_h, opt.audio_dev, SND_PCM_STREAM_PLAYBACK, 0)) < 0) {
        hlog("audio: cannot open %s: %s", opt.audio_dev, snd_strerror(e));
        return -1;
    }
    snd_pcm_hw_params_alloca(&hw);
    snd_pcm_hw_params_any(pcm_h, hw);
    snd_pcm_hw_params_set_access(pcm_h, hw, SND_PCM_ACCESS_RW_INTERLEAVED);
    snd_pcm_hw_params_set_format(pcm_h, hw, SND_PCM_FORMAT_S16_LE);
    snd_pcm_hw_params_set_channels(pcm_h, hw, 2);
    snd_pcm_hw_params_set_rate_near(pcm_h, hw, &rate, 0);
    snd_pcm_hw_params_set_period_size_near(pcm_h, hw, &per, 0);
    snd_pcm_hw_params_set_buffer_size_near(pcm_h, hw, &buf);
    if ((e = snd_pcm_hw_params(pcm_h, hw)) < 0) {
        hlog("audio: %s refuses 16-bit stereo: %s", opt.audio_dev, snd_strerror(e));
        return -1;
    }
    if (rate != (unsigned)opt.rate)
        hlog("audio: %s runs at %u Hz, not %d (use plughw: or default to convert)", opt.audio_dev, rate, opt.rate);
    opt.rate = (int)rate;
    opt.period = per > VIBE_MAX_BLOCK ? VIBE_MAX_BLOCK : (int)per;
    snd_pcm_sw_params_alloca(&sw);
    snd_pcm_sw_params_current(pcm_h, sw);
    snd_pcm_sw_params_set_start_threshold(pcm_h, sw, buf);
    snd_pcm_sw_params(pcm_h, sw);
    ((h_time *)vibe_wasm_time())->latency_out = (uint32_t)buf;
    if (!opt.no_input)
        capture_open((snd_pcm_uframes_t)opt.period);
    hlog("audio: %s, %u Hz, period %d, buffer %lu (%.1f ms)", opt.audio_dev, rate, opt.period, (unsigned long)buf, 1000.0 * (double)buf / rate);
    return 0;
}
static void *audio_alsa(void *u)
{
    int16_t pcm[2 * VIBE_MAX_BLOCK];
    (void)u;
    set_rt(70);
    while (!QUIT()) {
        snd_pcm_sframes_t w;
        int off = 0;
        if (opt.fast && BLOCKS() >= __atomic_load_n(&allow, __ATOMIC_ACQUIRE)) {
            sched_yield();                         /* (tests with a device that does not wait, ALSA's null: in step) */
            continue;
        }
        render(pcm, opt.period);
        if (lat.want) {
            snd_pcm_sframes_t d = 0;
            if (snd_pcm_delay(pcm_h, &d) < 0)
                d = 0;
            lat_block(pcm, opt.period, d);
        }
        while (off < opt.period && !QUIT()) {
            w = snd_pcm_writei(pcm_h, pcm + 2 * off, (snd_pcm_uframes_t)(opt.period - off));
            if (w < 0) {
                __atomic_fetch_add(&xruns, 1, __ATOMIC_RELAXED);
                if (snd_pcm_recover(pcm_h, (int)w, 1) < 0) {
                    hlog("audio: lost the device");
                    SET_QUIT();
                }
                continue;
            }
            off += (int)w;
        }
        if (wav && BLOCKS() * (uint64_t)opt.period >= (uint64_t)opt.rate * 600u)
            fclose(wav), wav = 0;                    /* (a recording stops by itself after 10 minutes) */
    }
    snd_pcm_drain(pcm_h);
    if (cap_h)
        snd_pcm_unlink(cap_h), snd_pcm_close(cap_h);
    return 0;
}
#else
static int capture(float *in1, float *in2, int frames) { (void)in1, (void)in2, (void)frames; return 0; }
#endif

/* ================================================================ DIN MIDI THRU ================================= */
/* The DIN port (the board's UART, serial-midi: "Serial MIDI ..."): its OUT is OUT (the firmware), OUT+THRU (the firmware
 * and what comes in on its IN, merged here) or THRU (its IN alone). The firmware's GLO > MIDI key writes the mode to
 * midi-thru.cfg in the store (v_glo.c); this answers "din" for lnp-host.caps so it shows the key. On a board with the
 * hardware THRU (a 74HC157 that hands the IN straight to the OUT, Layout Engineer), --thru-gpio /dev/gpiochipN:LINE
 * drives its select: 1 = the IN (THRU), 0 = the UART; then THRU needs no copy here. */
static void thru_gpio_open(void)
{
    struct gpio_v2_line_request rq;
    char dev[256];
    const char *c = opt.thru_gpio ? strrchr(opt.thru_gpio, ':') : 0;
    int fd;
    if (!c || c == opt.thru_gpio || (size_t)(c - opt.thru_gpio) >= sizeof dev)
        return;
    snprintf(dev, sizeof dev, "%.*s", (int)(c - opt.thru_gpio), opt.thru_gpio);
    if ((fd = open(dev, O_RDWR | O_CLOEXEC)) < 0) {
        hlog("thru: cannot open %s: %s", dev, strerror(errno));
        return;
    }
    memset(&rq, 0, sizeof rq);
    rq.offsets[0] = (uint32_t)atoi(c + 1);
    rq.num_lines = 1;
    rq.config.flags = GPIO_V2_LINE_FLAG_OUTPUT;
    snprintf(rq.consumer, sizeof rq.consumer, "lnp-midi-thru");
    if (ioctl(fd, GPIO_V2_GET_LINE_IOCTL, &rq) < 0) {
        hlog("thru: cannot take line %s: %s", c + 1, strerror(errno));
        close(fd);
        return;
    }
    close(fd);
    thru_fd = rq.fd;
}
static void thru_gpio_set(int v)
{
    struct gpio_v2_line_values lv = { (uint64_t)(v != 0), 1 };
    if (thru_fd >= 0 && ioctl(thru_fd, GPIO_V2_LINE_SET_VALUES_IOCTL, &lv) < 0)
        hlog("thru: cannot set the line: %s", strerror(errno));
}
static void thru_apply(void);
static void thru_set(int m)
{
    m = m < 0 || m > 2 ? 0 : m;
    if (m != thru_mode)
        hlog("DIN OUT: %s", m == 2 ? "THRU" : m == 1 ? "OUT+THRU" : "OUT");
    thru_mode = m;
    thru_gpio_set(m == 2);
    thru_apply();
}

/* ================================================================ MIDI ========================================== */
static void midi_drain(void);
static int midi_in_left;                             /* short messages this poll may still pass (see midi_poll) */
/* What is down in the firmware and whose it is: a keyboard unplugged, or a controller that stops being the one (channel
 * 16 changes hands), never lets go itself (Auditor, 21-dic). This flow only */
static lnp_route seq_route = {{-1, -1}, {-1, -1}, 0};                           /* (main flow only: midi_poll, midi_send, web_poll) */
static int in_c = -1, in_p = -1;                     /* the ALSA port of the message in hand (-1: a script's) */
static struct { int16_t c, p; uint8_t dn; } hn[16][128], hs[16], hb[16];   /* notes, sustain (CC 64), the pitch wheel off its centre */
static uint8_t h16[128];                             /* channel 16's buttons (CC 23, 90-92, 98-99, 102-115) */
static void held_note(const uint8_t *m, int n)
{
    int st = m[0] & 0xF0, ch = m[0] & 15, on;
    if (n < 3 || m[0] < 0x80 || m[1] > 127)
        return;
    on = m[2] > 0 && st != 0x80;
    if (st == 0x90 || st == 0x80)
        hn[ch][m[1]].c = (int16_t)in_c, hn[ch][m[1]].p = (int16_t)in_p, hn[ch][m[1]].dn = (uint8_t)on;
    else if (st == 0xB0 && m[1] == 64)
        hs[ch].c = (int16_t)in_c, hs[ch].p = (int16_t)in_p, hs[ch].dn = m[2] >= 64;
    else if (st == 0xE0)
        hb[ch].c = (int16_t)in_c, hb[ch].p = (int16_t)in_p, hb[ch].dn = m[1] || m[2] != 64;
    if (st == 0xB0 && ch == 15 && (m[1] == 23 || (m[1] >= 90 && m[1] <= 92) || m[1] == 98 || m[1] == 99 || (m[1] >= 102 && m[1] <= 115)))
        h16[m[1]] = (uint8_t)on;
}
static void midi_in_bytes(const uint8_t *m, int n);
static void held_gone(int c, int p)                  /* the port is gone (p < 0: its client) */
{
    int ch, k;
    for (ch = 0; ch < 16; ch++) {
        uint8_t b[3] = { (uint8_t)(0xB0 | ch), 64, 0 }, e[3] = { (uint8_t)(0xE0 | ch), 0, 64 };
        for (k = 0; k < 128; k++)
            if (hn[ch][k].dn && hn[ch][k].c == c && (p < 0 || hn[ch][k].p == p)) {
                uint8_t o[3] = { (uint8_t)(0x80 | ch), (uint8_t)k, 0 };
                midi_in_bytes(o, 3);
            }
        if (hs[ch].dn && hs[ch].c == c && (p < 0 || hs[ch].p == p))
            midi_in_bytes(b, 3);
        if (hb[ch].dn && hb[ch].c == c && (p < 0 || hb[ch].p == p))
            midi_in_bytes(e, 3);
    }
}
static void held_16(void)                            /* channel 16 is another one's from now on */
{
    int k;
    for (k = 0; k < 128; k++) {
        uint8_t o[3] = { 0x8F, (uint8_t)k, 0 }, b[3] = { 0xBF, (uint8_t)k, 0 };
        if (hn[15][k].dn)
            midi_in_bytes(o, 3);
        if (h16[k])
            midi_in_bytes(b, 3);
    }
}
#if LNP_WASM
static vc fwc;                                       /* the controller's contract, for a firmware that does not know it (this flow) */
static uint32_t cx_ms(void);
static void fwc_ev(void *u, int type, int id, int down, float value) { (void)u; vibe_wasm_event(type, id, down, value, 0); }
#endif
static void midi_in_bytes(const uint8_t *m, int n)   /* one complete message: a SysEx or a short one */
{
#if LNP_WASM
    if (n >= 1 && vc_in(&fwc, m, n, cx_ms())) {
        if (m[0] != 0xF0)
            held_note(m, n);
        return;
    }
#endif
    if (n >= 2 && m[0] == 0xF0) {
        if (n <= 4096) {
            memcpy(vibe_wasm_sysex_buf(), m, (size_t)n);
            vibe_wasm_sysex_in(n);
            midi_drain();                          /* the SDK keeps one SysEx out: send each reply before the next ask */
        }
        return;
    }
    held_note(m, n);
    if (n >= 1 && m[0] >= 0x80)
        vibe_wasm_event(VIBE_EV_MIDI, 0, 0, 0.0f, m[0] | (n > 1 ? m[1] << 8 : 0) | (n > 2 ? m[2] << 16 : 0)),
            midi_in_left--;
}
/* ---- a controller of another make (lnp_ctlr.h): its two ports here, the SMK's contract to the firmware. This flow only.
 * An SMK in CONTROL that says HELLO goes first: this one's buttons, knobs and pads then rest, its keys still play */
static int cx_c = -1, cx_p[CTLR_NROLE];                /* its ALSA client and ports; cx_c -1: none, or --ctlr's virtual one */
static FILE *cx_log;                                   /* --ctlr-log: each message to the device (tests) */
static uint32_t cx_ms(void) { return (uint32_t)((double)BLOCKS() * opt.period * 1000.0 / opt.rate); }
static int cx_smk(void);                               /* an SMK is the controller now */
static void cx_port_send(int role, const uint8_t *b, int n);
static void cx_dev(void *u, int role, const uint8_t *b, int n)
{
    int i;
    (void)u;
    if (cx_log) {
        fprintf(cx_log, "%u %d", (unsigned)cx_ms(), role);
        for (i = 0; i < n; i++)
            fprintf(cx_log, " %02x", b[i]);
        fputc('\n', cx_log);
    }
    if (cx_c >= 0)
        cx_port_send(role, b, n);
}
static void pedal_set(int m)                           /* a controller's pedal: GLO > MIDI OPTIONS (v_glo.c), pedal.cfg */
{
    m = m == 1;
    if (m != cx.ped)
        hlog("PEDAL: %s", m ? "SUSTAIN" : "NEXT BANK");
    cx.ped = (uint8_t)m;
}
static double lat_t_in;                                /* --latency: when the message in hand came (0: not said) */
static void cx_fw(void *u, const uint8_t *b, int n)
{
    (void)u;
    lat_note_in(b, n, lat_t_in);
    if ((b[0] == 0xF0 || (b[0] & 15) == 15) && cx_smk())
        return;
    midi_in_bytes(b, n);
}
static void cx_in(int role, const uint8_t *b, int n)
{
    double t = lat.want ? now_s() : 0;
    int was = cx.build;
    ctlr_dev_in(&cx, role, b, n);
    if (cx.build != was)
        hlog("controller: its firmware is build %d%s", cx.build, cx.old ? ", too old: update it (Novation Components)" : "");
    if (lat.want)
        lat_layer(now_s() - t, 0);
}
static int cx_who(void);                               /* whose channel 16 is: changes when another one takes it */
static void cx_hand(void)                              /* before each message, and each pass (a HELLO that stops) */
{
    static int was = -1;
    int w = cx_who();
    if (w != was)
        was = w, held_16();
}
static int cx_err;                                     /* a message did not reach the device: all of it again, soon */
static uint32_t cx_err_t;
static void cx_open(const ctlr_profile *p)
{
    cx.dev = cx_dev, cx.fw = cx_fw, cx.opt = opt.ctlr_opt, cx.light = opt.ctlr_light;
    ctlr_open(&cx, p, cx_ms());
    hlog("controller: %s", p->name);
}
static void cx_close(int unplugged)
{
    if (!cx.p)
        return;
    hlog("controller: %s %s", cx.p->name, unplugged ? "gone" : "let go");
    ctlr_close(&cx, unplugged);
    cx_c = -1;
}
static void lat_direct(const uint8_t *b, int n)        /* --latency without a sequencer: straight in, as a keyboard's */
{
    lat_t_in = now_s();
    if (cx.p)
        cx_in(CTLR_KEYS, b, n);
    else
        lat_note_in(b, n, lat_t_in), midi_in_bytes(b, n);
}
#if LNP_ALSA
static snd_seq_t *seq;
static int seq_port;
static snd_midi_event_t *seq_dec, *seq_enc;
static int cx_smk(void)
{
    return seq_route.ctl.c >= 0 && (uint32_t)(now_s() * 1000.0) - seq_route.ctl_ms < 5000u;
}
static int cx_who(void) { return cx_smk() ? seq_route.ctl.c << 8 | seq_route.ctl.p : cx.p ? -2 : -1; }
static void cx_port_send(int role, const uint8_t *b, int n)
{
    snd_seq_event_t ev;
    snd_seq_ev_clear(&ev);
    if (b[0] == 0xF0)
        snd_seq_ev_set_sysex(&ev, (unsigned)n, (void *)b);
    else if (snd_midi_event_encode(seq_enc, b, n, &ev) <= 0 || ev.type == SND_SEQ_EVENT_NONE)
        return;
    snd_seq_ev_set_source(&ev, seq_port);
    snd_seq_ev_set_dest(&ev, (unsigned char)cx_c, (unsigned char)cx_p[role]);
    snd_seq_ev_set_direct(&ev);
    if (snd_seq_event_output_direct(seq, &ev) < 0 && !cx_err)
        cx_err = 1, cx_err_t = cx_ms();
}
static void seq_connect_all(void)                     /* every hardware MIDI port, both ways (new ones too: hotplug) */
{
    snd_seq_client_info_t *ci;
    snd_seq_port_info_t *pi;
    snd_seq_client_info_alloca(&ci);
    snd_seq_port_info_alloca(&pi);
    snd_seq_client_info_set_client(ci, -1);
    while (snd_seq_query_next_client(seq, ci) >= 0) {
        int c = snd_seq_client_info_get_client(ci);
        if (c == snd_seq_client_id(seq) || c == SND_SEQ_CLIENT_SYSTEM)
            continue;
        const ctlr_profile *cp = opt.ctlr ? 0 : ctlr_find(snd_seq_client_info_get_name(ci));
        int cq[CTLR_NROLE] = { -1, -1 }, by_name = 0, np = 0;
        snd_seq_port_info_set_client(pi, c);
        snd_seq_port_info_set_port(pi, -1);
        while (snd_seq_query_next_port(seq, pi) >= 0) {
            unsigned cap = snd_seq_port_info_get_capability(pi), ty = snd_seq_port_info_get_type(pi);
            int p = snd_seq_port_info_get_port(pi);
            if (!(ty & SND_SEQ_PORT_TYPE_HARDWARE) && !getenv("LNP_MIDI_ALL"))
                continue;                          /* (hardware only: no loops through software ports) */
            if ((cap & SND_SEQ_PORT_CAP_READ) && (cap & SND_SEQ_PORT_CAP_SUBS_READ))
                snd_seq_connect_from(seq, seq_port, c, p);
            if (cp) {                                  /* (heard, but not one of the firmware's MIDI outs: its lights' */
                if (cp->ctl_port && strstr(snd_seq_port_info_get_name(pi), cp->ctl_port))   /* port would play them) */
                    cq[CTLR_CTL] = p, by_name = 1;
                else if (np == 1 && !by_name && cp->ctl_port)
                    cq[CTLR_CTL] = p;
                if (np++ == 0)
                    cq[CTLR_KEYS] = p;
                continue;
            }
            if (din_c < 0 && !strncmp(snd_seq_port_info_get_name(pi), "Serial MIDI", 11))
                din_c = c, din_p = p, hlog("DIN MIDI: port %d:%d (%s)", c, p, snd_seq_port_info_get_name(pi));
            if ((cap & SND_SEQ_PORT_CAP_WRITE) && (cap & SND_SEQ_PORT_CAP_SUBS_WRITE) &&
                !(c == din_c && p == din_p && thru_mode == 2))
                snd_seq_connect_to(seq, seq_port, c, p);   /* (DIN in THRU: the firmware's MIDI not on it) */
        }
        if (cp && !cx.p && cq[CTLR_KEYS] >= 0 && cq[CTLR_KEYS] != cq[CTLR_CTL] && (cq[CTLR_CTL] >= 0 || !cp->ctl_port)) {
            cx_c = c, cx_p[CTLR_KEYS] = cq[CTLR_KEYS], cx_p[CTLR_CTL] = cp->ctl_port ? cq[CTLR_CTL] : cq[CTLR_KEYS];
            hlog("controller: client %d, keys port %d, lights port %d", c, cx_p[CTLR_KEYS], cx_p[CTLR_CTL]);
            cx_open(cp);
        }
    }
}
static void thru_apply(void)
{
    if (!seq || din_c < 0)
        return;
    if (thru_mode == 2)
        snd_seq_disconnect_to(seq, seq_port, din_c, din_p);
    else
        snd_seq_connect_to(seq, seq_port, din_c, din_p);
}
static void thru_copy(const snd_seq_event_t *in)  /* what came in on the DIN IN, out on the DIN OUT (not the hardware's) */
{
    snd_seq_event_t ev;
    if (din_c < 0 || in->source.client != din_c || in->source.port != din_p ||
        !(thru_mode == 1 || (thru_mode == 2 && thru_fd < 0)))
        return;
    ev = *in;
    snd_seq_ev_set_source(&ev, seq_port);
    snd_seq_ev_set_dest(&ev, (unsigned char)din_c, (unsigned char)din_p);
    snd_seq_ev_set_direct(&ev);
    snd_seq_event_output_direct(seq, &ev);
}
static void lat_open(void);
static int midi_open(void)
{
    if (snd_seq_open(&seq, "default", SND_SEQ_OPEN_DUPLEX, SND_SEQ_NONBLOCK) < 0) {
        hlog("midi: no ALSA sequencer: running without MIDI");
        return -1;
    }
    snd_seq_set_client_name(seq, "LIVEnPERF");
    seq_port = snd_seq_create_simple_port(seq, "LIVEnPERF", SND_SEQ_PORT_CAP_READ | SND_SEQ_PORT_CAP_SUBS_READ |
                                          SND_SEQ_PORT_CAP_WRITE | SND_SEQ_PORT_CAP_SUBS_WRITE,
                                          SND_SEQ_PORT_TYPE_MIDI_GENERIC | SND_SEQ_PORT_TYPE_APPLICATION);
    snd_seq_connect_from(seq, seq_port, SND_SEQ_CLIENT_SYSTEM, SND_SEQ_PORT_SYSTEM_ANNOUNCE);
    snd_midi_event_new(4096, &seq_dec);
    snd_midi_event_new(4096, &seq_enc);
    snd_midi_event_no_status(seq_dec, 1);
    lnp_route_init(&seq_route);
    lat_open();
    seq_connect_all();
    return 0;
}
/* --latency: ALSA stamps what comes in with a queue's time; the notes it plays itself come from a client of their own */
static int lat_q = -1, lat_client = -1, lat_port;
static snd_seq_t *lat_seq;
static void lat_open(void)
{
    snd_seq_port_info_t *pi;
    if (!lat.want || !seq)
        return;
    snd_seq_port_info_alloca(&pi);
    if ((lat_q = snd_seq_alloc_queue(seq)) >= 0 && snd_seq_get_port_info(seq, seq_port, pi) >= 0) {
        snd_seq_port_info_set_timestamping(pi, 1);
        snd_seq_port_info_set_timestamp_real(pi, 1);
        snd_seq_port_info_set_timestamp_queue(pi, lat_q);
        if (snd_seq_set_port_info(seq, seq_port, pi) < 0)
            lat_q = -1;
        snd_seq_control_queue(seq, lat_q, SND_SEQ_EVENT_START, 0, 0);
        snd_seq_drain_output(seq);
    }
    if (!lat.live && snd_seq_open(&lat_seq, "default", SND_SEQ_OPEN_OUTPUT, 0) >= 0) {
        snd_seq_set_client_name(lat_seq, "LIVEnPERF latency");
        lat_client = snd_seq_client_id(lat_seq);
        lat_port = snd_seq_create_simple_port(lat_seq, "notes", SND_SEQ_PORT_CAP_READ, SND_SEQ_PORT_TYPE_APPLICATION);
    }
}
static double lat_stamp(const snd_seq_event_t *ev)     /* when the kernel had it, in now_s()'s time (0: unknown) */
{
    snd_seq_queue_status_t *qs;
    const snd_seq_real_time_t *t;
    double age;
    if (!lat.want || lat_q < 0 || ev->queue != lat_q || (ev->flags & SND_SEQ_TIME_STAMP_MASK) != SND_SEQ_TIME_STAMP_REAL) {
        lat.nostamp = 1;
        return 0;
    }
    snd_seq_queue_status_alloca(&qs);
    if (snd_seq_get_queue_status(seq, lat_q, qs) < 0)
        return 0;
    t = snd_seq_queue_status_get_real_time(qs);
    age = (double)t->tv_sec - ev->time.time.tv_sec + ((double)t->tv_nsec - ev->time.time.tv_nsec) * 1e-9;
    return now_s() - (age > 0 ? age : 0);
}
static void lat_send(const uint8_t *b, int n)
{
    snd_seq_event_t ev;
    (void)n;
    if (!lat_seq) {
        lat.nostamp = 1, lat_t_in = 0;
        lat_direct(b, n);
        return;
    }
    snd_seq_ev_clear(&ev);
    if ((b[0] & 0xF0) == 0x90)
        snd_seq_ev_set_noteon(&ev, 0, b[1], b[2]);
    else
        snd_seq_ev_set_noteoff(&ev, 0, b[1], b[2]);
    snd_seq_ev_set_source(&ev, lat_port);
    snd_seq_ev_set_dest(&ev, snd_seq_client_id(seq), seq_port);
    snd_seq_ev_set_direct(&ev);
    snd_seq_event_output_direct(lat_seq, &ev);
}
/* The firmware's MIDI queue (256 messages) is emptied by the audio, a block at a time, and drops what does not fit.
 * So a poll passes at most MIDI_PER_BLOCK short messages per audio block rendered since the last one; the rest waits
 * in ALSA's own queue (a DAW's panic: hundreds of messages at once, none lost). */
#define MIDI_PER_BLOCK 96
static uint64_t midi_blk = ~0ull;                           /* blocks rendered when the budget was last given */
static int midi_in_budget(void)                       /* 1: this poll may read; 0: wait for the audio to catch up */
{
    uint64_t b = BLOCKS();
    if (b != midi_blk)
        midi_blk = b, midi_in_left = MIDI_PER_BLOCK;
    return midi_in_left > 0;
}
static int map_take(const uint8_t *m, int n);          /* --map (below) */
static void midi_poll(void)
{
    snd_seq_event_t *ev;
    uint8_t b[4096];
    while (seq && midi_in_budget() && snd_seq_event_input(seq, &ev) >= 0 && ev) {
        if (ev->type == SND_SEQ_EVENT_PORT_START || ev->type == SND_SEQ_EVENT_CLIENT_START) {
            seq_connect_all();
            continue;
        }
        thru_copy(ev);
        if (ev->type == SND_SEQ_EVENT_PORT_EXIT || ev->type == SND_SEQ_EVENT_CLIENT_EXIT) {
            int gc = ev->data.addr.client, gp = ev->type == SND_SEQ_EVENT_PORT_EXIT ? ev->data.addr.port : -1;
            if (cx.p && gc == cx_c)
                cx_close(1);
            held_gone(gc, gp);
            lnp_route_gone(&seq_route, ev->data.addr.client, ev->type == SND_SEQ_EVENT_PORT_EXIT ? ev->data.addr.port : -1);
            cx_hand();
            if (gp < 0 && !cx.p)
                seq_connect_all();                     /* (another one of its kind, plugged in all along) */
            continue;
        }
        lat_t_in = lat_stamp(ev);
        in_c = ev->source.client, in_p = ev->source.port;
        cx_hand();
        if (cx.p && (ev->source.client == cx_c || ev->source.client == lat_client)) {   /* the controller's: through its profile */
            long n = ev->type == SND_SEQ_EVENT_SYSEX ? 0 : snd_midi_event_decode(seq_dec, b, sizeof b, ev);
            if (ev->type == SND_SEQ_EVENT_SYSEX && ev->data.ext.len > 0 && ev->data.ext.len <= sizeof b)
                memcpy(b, ev->data.ext.ptr, (size_t)(n = (long)ev->data.ext.len));   /* (its short answers, whole) */
            if (n > 0)
                cx_in(ev->source.client == cx_c && cx_p[CTLR_CTL] == ev->source.port ? CTLR_CTL : CTLR_KEYS, b, (int)n);
            continue;
        }
        if (ev->type == SND_SEQ_EVENT_SYSEX) {
            /* ALSA's rawmidi bridge hands a long SysEx over in pieces (about 256 bytes each): F0 starts one, F7 ends
             * it. The pieces are joined here, per sender; a piece from another sender, or too long, drops it. */
            static uint8_t sx[4096];
            static int sx_n, sx_c = -1, sx_p = -1;
            const uint8_t *d = (const uint8_t *)ev->data.ext.ptr;
            int n = (int)ev->data.ext.len;
            if (n <= 0)
                continue;
            if (d[0] == 0xF0 && d[n - 1] == 0xF7 && sx_n && (sx_c != ev->source.client || sx_p != ev->source.port)) {
                if (n <= (int)sizeof b) {         /* (a whole one from another sender, e.g. the SMK's HELLO, passes */
                    memcpy(b, d, (size_t)n);      /*  without breaking the one being joined) */
                    lnp_route_in(&seq_route, b, n, ev->source.client, ev->source.port, (uint32_t)(now_s() * 1000.0));
                    cx_hand(), midi_in_bytes(b, n);
                }
                continue;
            }
            if (d[0] == 0xF0)
                sx_n = 0, sx_c = ev->source.client, sx_p = ev->source.port;
            else if (sx_c != ev->source.client || sx_p != ev->source.port || sx_n == 0) {
                sx_n = 0;
                continue;
            }
            if (sx_n + n > (int)sizeof sx) {
                sx_n = 0;
                continue;
            }
            memcpy(sx + sx_n, d, (size_t)n);
            sx_n += n;
            if (sx[sx_n - 1] == 0xF7) {
                memcpy(b, sx, (size_t)sx_n);
                lnp_route_in(&seq_route, b, sx_n, ev->source.client, ev->source.port, (uint32_t)(now_s() * 1000.0));
                cx_hand(), midi_in_bytes(b, sx_n);
                sx_n = 0;
            }
            continue;
        }
        {
            long n = snd_midi_event_decode(seq_dec, b, sizeof b, ev);
            if (n > 0 && lnp_route_ch_ok(&seq_route, b, (int)n, ev->source.client, ev->source.port,
                                         (uint32_t)(now_s() * 1000.0)) &&  /* (channel 16 while hosted: the SMK's port only) */
                !(cx.p && !cx_smk() && b[0] >= 0x80 && b[0] < 0xF0 && (b[0] & 15) == 15) &&   /* (or the other controller's) */
                !map_take(b, (int)n))
                lat_note_in(b, (int)n, lat_t_in), midi_in_bytes(b, (int)n);
        }
    }
}
static void midi_send(const uint8_t *b, int n)
{
    snd_seq_event_t ev;
    lnp_rport to;
    int rt;
    if (!seq || (rt = lnp_route_out(&seq_route, b, n, &to)) == LNP_RT_NONE)
        return;
    snd_seq_ev_clear(&ev);
    snd_seq_ev_set_source(&ev, seq_port);
    snd_seq_ev_set_subs(&ev);
    snd_seq_ev_set_direct(&ev);
    if (b[0] == 0xF0)
        snd_seq_ev_set_sysex(&ev, (unsigned)n, (void *)b);
    else if (snd_midi_event_encode(seq_enc, b, n, &ev) <= 0 || ev.type == SND_SEQ_EVENT_NONE)
        return;
    snd_seq_ev_set_source(&ev, seq_port);
    if (rt == LNP_RT_ONE)
        snd_seq_ev_set_dest(&ev, (unsigned char)to.c, (unsigned char)to.p);   /* (only its own port) */
    else
        snd_seq_ev_set_subs(&ev);
    snd_seq_ev_set_direct(&ev);
    snd_seq_event_output_direct(seq, &ev);
}
#else
static int cx_smk(void) { return 0; }
static int cx_who(void) { return cx.p ? -2 : -1; }
static void cx_port_send(int role, const uint8_t *b, int n) { (void)role; (void)b; (void)n; }
static void midi_send(const uint8_t *b, int n) { (void)b; (void)n; }
static void lat_send(const uint8_t *b, int n) { lat.nostamp = 1; lat_direct(b, n); }
static void thru_apply(void) {}
#endif
/* ---- the editor on the box: lnp-web (lnp_web.c), another program, comes to this socket (--web PATH). What it brings are
 * the editor's frames and the page's notes, as from one more MIDI port (WEB_C); the replies go back by lnp_route.h. This
 * flow only, and never waits: a few messages a pass. */
#define WEB_C 0x7000                                  /* (no ALSA client: those are 0-191) */
#define WEB_PASS 8
#ifndef LNP_VERSION
#define LNP_VERSION "0"
#endif
static int web_lfd = -1, web_fd = -1, web_on;
static char web_st[256];
static uint8_t web_n;                                 /* the last ask's number: a state that answers an older one is not heard */
static uint64_t web_in_n, web_out_n, web_lost;
static void web_open(void)
{
    struct sockaddr_un u = {.sun_family = AF_UNIX};
    if (!opt.web)
        return;
    snprintf(u.sun_path, sizeof u.sun_path, "%s", opt.web);
    unlink(opt.web);
    web_lfd = socket(AF_UNIX, SOCK_SEQPACKET | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    if (web_lfd < 0 || bind(web_lfd, (struct sockaddr *)&u, sizeof u) || chmod(opt.web, 0600) || listen(web_lfd, 1)) {
        hlog("web: %s: %s", opt.web, strerror(errno));
        if (web_lfd >= 0)
            close(web_lfd);
        web_lfd = -1;
    }
}
static int web_put(int what, const uint8_t *b, int n)
{
    uint8_t p[600];
    if (web_fd < 0 || n + 1 > (int)sizeof p)
        return -1;
    p[0] = (uint8_t)what;
    if (n)
        memcpy(p + 1, b, (size_t)n);
    return send(web_fd, p, (size_t)n + 1, MSG_DONTWAIT | MSG_NOSIGNAL) < 0 ? -1 : 0;
}
static void web_ask(int on)
{
    if (web_on != on && web_fd >= 0)
        hlog("web: Wi-Fi %s", on ? "on" : "off");
    web_on = on;
    web_n = web_n == 255 ? 1 : (uint8_t)(web_n + 1);
    web_put(on ? 'U' : 'D', &web_n, 1);
    snprintf(web_st, sizeof web_st, on ? "st=wait\n" : "st=off\n");
}
static int web_state(char *o, int n)
{
    int l = (int)strlen(web_st);
    if (web_fd < 0)
        return -1;
    l = l < n ? l : n;
    memcpy(o, web_st, (size_t)l);
    return l;
}
/* A tap whose on and off come together (the radio hands them over in one go) would make no sound: its off waits till the key
 * has been down for 30 ms. By the clock here, never by the page's */
#define WEB_TAP 0.030
static struct { double on, due; uint8_t m[3]; } web_key[128];
static void web_gone(void)                            /* the page went: its keys let go, no reader for the pushes */
{
    memset(web_key, 0, sizeof web_key);
    held_gone(WEB_C, -1);
    lnp_route_gone(&seq_route, WEB_C, -1);
}
static void web_in(const uint8_t *m, int n)
{
    in_c = WEB_C, in_p = 0;
    lnp_route_in(&seq_route, m, n, WEB_C, 0, (uint32_t)(now_s() * 1000.0));
    midi_in_bytes(m, n);
    in_c = in_p = -1;
}
static void web_taps(double t)
{
    int k;
    for (k = 0; k < 128; k++)
        if (web_key[k].due > 0 && t >= web_key[k].due)
            web_key[k].due = 0, web_in(web_key[k].m, 3);
}
static void web_note(const uint8_t *m)
{
    int on = (m[0] & 0xF0) == 0x90 && m[2], k = m[1] & 127;
    double t = now_s();
    if ((m[0] & 0xF0) != 0xB0) {
        if (web_key[k].due > 0)                      /* (again before its off: the off first) */
            web_key[k].due = 0, web_in(web_key[k].m, 3);
        if (on)
            web_key[k].on = t;
        else if (t - web_key[k].on < WEB_TAP) {
            memcpy(web_key[k].m, m, 3), web_key[k].due = web_key[k].on + WEB_TAP;
            return;
        }
    }
    web_in(m, 3);
}
static void web_poll(void)
{
    uint8_t b[1100];
    int k;
    if (web_lfd < 0)
        return;
    web_taps(now_s());
    if (web_fd < 0) {
        if ((web_fd = accept4(web_lfd, 0, 0, SOCK_NONBLOCK | SOCK_CLOEXEC)) < 0)
            return;
        web_st[0] = 0, web_n = 0;
        web_put('I', (const uint8_t *)"LIVEnPERF\t" LNP_VERSION, (int)sizeof "LIVEnPERF\t" LNP_VERSION - 1);
        if (web_on)
            web_on = 0;                              /* (it fell while on: off, till asked again) */
    }
    for (k = 0; k < WEB_PASS; k++) {
        ssize_t n = recv(web_fd, b, sizeof b - 1, 0);
        if (n < 0 && (errno == EAGAIN || errno == EINTR))
            return;
        if (n <= 0) {
            close(web_fd), web_fd = -1, web_st[0] = 0, web_on = 0;
            web_gone();
            return;
        }
        if (b[0] == 'N') {
            size_t l = (size_t)n - 1 < sizeof web_st - 1 ? (size_t)n - 1 : sizeof web_st - 1;
            b[n] = 0;
            if (!strncmp((char *)b + 1, "ask=", 4) && atoi((char *)b + 5) == web_n)
                memcpy(web_st, b + 1, l), web_st[l] = 0;
        } else if (b[0] == 'G') {
            web_gone();
        } else if (b[0] == 'S' && web_on && n > 3 && (lnp_rt_kind(b + 1, (int)n - 1) == 2 || (n == 4 && b[1] >= 0x80 && b[1] < 0xC0 && (b[1] & 15) != 15))) {
            if (n == 4)
                web_note(b + 1);
            else
                web_in(b + 1, (int)n - 1);
            web_in_n++;
        }
    }
}
static int web_send(const uint8_t *b, int n)          /* 1: it was for the page */
{
    if (lnp_rt_kind(b, n) != 2 || seq_route.ed.c != WEB_C)
        return 0;
    if (web_put('S', b, n))
        web_lost++;
    else
        web_out_n++;
    return 1;
}
static uint64_t midi_out_count;
static FILE *midi_log;                                 /* --midi-log: each message out, before routing (tests) */
static void midi_log_line(const uint8_t *b, int n)
{
    int i;
    fprintf(midi_log, "%.0f", (double)BLOCKS() * opt.period * 1000.0 / opt.rate);
    for (i = 0; i < n; i++)
        fprintf(midi_log, " %02x", b[i]);
    fputc('\n', midi_log);
}
static void midi_drain(void)                           /* the firmware's MIDI out queue (one reader: this flow) */
{
    h_mout *q = vibe_wasm_midi_out();
    uint32_t w = __atomic_load_n(&q->w, __ATOMIC_ACQUIRE), r = q->r;
    for (; r != w; r++) {
        const h_midi_msg *m = &q->q[r % 256u];
        if (m->st == 0xF0 && m->len == 0) {
            if (midi_log)
                midi_log_line(q->sysex, (int)q->sysex_len);
            if (!web_send(q->sysex, (int)q->sysex_len) && (cx_smk() || !ctlr_fw_in(&cx, q->sysex, (int)q->sysex_len)))
                midi_send(q->sysex, (int)q->sysex_len);
            __atomic_store_n(&q->sysex_len, 0u, __ATOMIC_RELEASE);
        } else {
            uint8_t b[3] = { m->st, m->d1, m->d2 };
            if (midi_log)
                midi_log_line(b, m->len);
            midi_send(b, m->len);
        }
        midi_out_count++;
    }
    __atomic_store_n(&q->r, r, __ATOMIC_RELEASE);
}

#if LNP_WASM
static void fwc_out(void *u, const uint8_t *b, int n)
{
    (void)u;
    if (midi_log)
        midi_log_line(b, n);
    if (cx_smk() || !ctlr_fw_in(&cx, b, n))
        midi_send(b, n);
    midi_out_count++;
}
/* the volume (the controller's MASTER knob) starts where LIVEnPERF's MASTER was left ($LNP_MASTER, its master.cfg: 1-127,
 * no such file: where a LIVEnPERF never touched stands, 700 of 1023; no $LNP_MASTER: all of it), each time */
static void fwc_open(void)
{
    const char *p = getenv("LNP_MASTER");
    uint8_t v = 127;
    if (p && (read_at(p, 0, &v, 1) != 1 || v < 1 || v > 127))
        v = 87;
    fwc.ev = fwc_ev, fwc.out = fwc_out, fwc.id = opt.id, fwc.vol = (float)(v - 1) / 126.0f;
    FWC_VOL_SET(fwc.vol);
}
int fw_host_ctlr(void) { return cx.p && cx.p->nmap ? 2 : cx.p || cx_smk(); }
/* the way back with the screen alone: its top left corner held 2 s (the firmware hears the touch too) */
#define CORNER 64
static uint32_t corner_t;                              /* since (0: not held) */
static void corner_touch(int id, int x, int y)
{
    if (id == VIBE_TOUCH_UP || x >= CORNER || y >= CORNER)
        corner_t = 0;
    else if (id == VIBE_TOUCH_DOWN)
        corner_t = cx_ms() | 1u;
}
static void fwc_pass(void)                             /* after each picture */
{
    static vc_look k;
    fw_look(&k);
    vc_tick(&fwc, &k, cx_ms(), cx_smk() ? 33u : 0u);
    FWC_VOL_SET(fwc.vol);
    if (corner_t && (int32_t)(cx_ms() - corner_t) >= 2000)
        corner_t = 0, vibe_host_request(VIBE_REQ_FIRMWARE_MENU);
}
#endif

/* ================================================================ the picture ==================================== */
static uint16_t shown[VIBE_SCREEN_W * VIBE_SCREEN_H];
static uint64_t frames_drawn, rows_sent;
static int fb_fd = -1;
static uint8_t *fb_mem;
static struct fb_var_screeninfo fb_var;
static struct fb_fix_screeninfo fb_fix;
static int fb_open(void)
{
    if (!opt.fb_dev)
        return 0;
    fb_fd = open(opt.fb_dev, O_RDWR | O_CLOEXEC);
    if (fb_fd < 0 || ioctl(fb_fd, FBIOGET_VSCREENINFO, &fb_var) || ioctl(fb_fd, FBIOGET_FSCREENINFO, &fb_fix)) {
        hlog("display: cannot open %s", opt.fb_dev);
        return -1;
    }
    if (fb_var.bits_per_pixel != 16 || fb_var.xres < VIBE_SCREEN_W || fb_var.yres < VIBE_SCREEN_H) {
        hlog("display: %s is %ux%u at %u bits; RGB565 480x320 or more needed", opt.fb_dev, fb_var.xres, fb_var.yres,
             fb_var.bits_per_pixel);
        return -1;
    }
    fb_mem = mmap(0, fb_fix.smem_len, PROT_READ | PROT_WRITE, MAP_SHARED, fb_fd, 0);
    if (fb_mem == MAP_FAILED) {
        fb_mem = 0;
        return -1;
    }
    hlog("display: %s %ux%u", opt.fb_dev, fb_var.xres, fb_var.yres);
    return 0;
}
static void show(const uint16_t *px)                   /* only the rows that changed: an SPI display is slow */
{
    int y;
    frames_drawn++;
    for (y = 0; y < VIBE_SCREEN_H; y++) {
        const uint16_t *s = px + y * VIBE_SCREEN_W;
        if (!memcmp(s, shown + y * VIBE_SCREEN_W, VIBE_SCREEN_W * 2u) && frames_drawn > 1)
            continue;
        memcpy(shown + y * VIBE_SCREEN_W, s, VIBE_SCREEN_W * 2u);
        rows_sent++;
        if (fb_mem)
            memcpy(fb_mem + (size_t)y * fb_fix.line_length, s, VIBE_SCREEN_W * 2u);
    }
}
static int save_png_ppm(const char *path, const uint16_t *px)
{
    FILE *f = fopen(path, "wb");
    int i;
    if (!f)
        return -1;
    fprintf(f, "P6 %d %d 255\n", VIBE_SCREEN_W, VIBE_SCREEN_H);
    for (i = 0; i < VIBE_SCREEN_W * VIBE_SCREEN_H; i++) {
        uint16_t c = px[i];
        uint8_t o[3] = { (uint8_t)((c >> 11) << 3 | (c >> 13)), (uint8_t)(((c >> 5) & 63) << 2 | ((c >> 9) & 3)),
                         (uint8_t)((c & 31) << 3 | ((c >> 2) & 7)) };
        fwrite(o, 1, 3, f);
    }
    fclose(f);
    return 0;
}

/* ---- touch: an evdev touchscreen (the FT6336U through edt-ft5x06), scaled to 480 x 320 ---- */
static int touch_fd = -1, t_x, t_y, t_down, t_was, t_minx, t_maxx = 1, t_miny, t_maxy = 1;
static void touch_event(int id, int x, int y)
{
    x = x < 0 ? 0 : x >= VIBE_SCREEN_W ? VIBE_SCREEN_W - 1 : x;
    y = y < 0 ? 0 : y >= VIBE_SCREEN_H ? VIBE_SCREEN_H - 1 : y;
#if LNP_WASM
    corner_touch(id, x, y);
#endif
    vibe_wasm_event(VIBE_EV_TOUCH, id, id != VIBE_TOUCH_UP, (float)(y * 512 + x), 0);
}
static void touch_open(void)
{
    struct input_absinfo ax, ay;
    if (!opt.touch_dev)
        return;
    touch_fd = open(opt.touch_dev, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if (touch_fd < 0) {
        hlog("touch: cannot open %s", opt.touch_dev);
        return;
    }
    if (!ioctl(touch_fd, EVIOCGABS(ABS_X), &ax) && !ioctl(touch_fd, EVIOCGABS(ABS_Y), &ay))
        t_minx = ax.minimum, t_maxx = ax.maximum, t_miny = ay.minimum, t_maxy = ay.maximum;
}
static void touch_poll(void)
{
    struct input_event ev[32];
    ssize_t n;
    while (touch_fd >= 0 && (n = read(touch_fd, ev, sizeof ev)) > 0) {
        int i;
        for (i = 0; i < (int)(n / (ssize_t)sizeof ev[0]); i++) {
            if (ev[i].type == EV_ABS && (ev[i].code == ABS_X || ev[i].code == ABS_MT_POSITION_X))
                t_x = ev[i].value;
            else if (ev[i].type == EV_ABS && (ev[i].code == ABS_Y || ev[i].code == ABS_MT_POSITION_Y))
                t_y = ev[i].value;
            else if (ev[i].type == EV_KEY && ev[i].code == BTN_TOUCH)
                t_down = ev[i].value != 0;
            else if (ev[i].type == EV_SYN && ev[i].code == SYN_REPORT) {
                int a = t_x, b = t_y, x, y, sw = t_maxx - t_minx, sh = t_maxy - t_miny;
                if (opt.touch_swap) {
                    int c = a; a = b; b = c; c = sw; sw = sh; sh = c;
                }
                x = (int)((long)(a - (opt.touch_swap ? t_miny : t_minx)) * VIBE_SCREEN_W / (sw ? sw : 1));
                y = (int)((long)(b - (opt.touch_swap ? t_minx : t_miny)) * VIBE_SCREEN_H / (sh ? sh : 1));
                if (opt.touch_inv_x) x = VIBE_SCREEN_W - 1 - x;
                if (opt.touch_inv_y) y = VIBE_SCREEN_H - 1 - y;
                if (t_down && !t_was)
                    touch_event(VIBE_TOUCH_DOWN, x, y);
                else if (t_down)
                    touch_event(VIBE_TOUCH_MOVE, x, y);
                else if (t_was)
                    touch_event(VIBE_TOUCH_UP, x, y);
                t_was = t_down;
            }
        }
    }
}

/* ---- --card-test N: how long the card takes to keep the firmware's 1 MiB (flash.bin), N times, a second apart ---- */
static int cmp_dbl(const void *a, const void *b) { double x = *(const double *)a, y = *(const double *)b; return (x > y) - (x < y); }
static int card_test(int n)
{
    static uint8_t b[1 << 20];
    char p[1200];
    double v[200], t;
    int i, k, bad = 0;
    FILE *f = opt.latency_out ? fopen(opt.latency_out, "a") : stdout;
    n = n < 1 ? 1 : n > 200 ? 200 : n;
    snprintf(p, sizeof p, "%s/card-test.bin", opt.data);
    if (!f || mkdirs(p, 0))
        return 1;
    for (i = 0; i < n; i++) {
        for (k = 0; k < (int)sizeof b; k += 512)
            b[k] = (uint8_t)(i + k / 512);
        t = now_s();
        bad += write_atomic(p, b, (int)sizeof b) != 0;
        v[i] = (now_s() - t) * 1e3;
        if (i + 1 < n)
            usleep(1000000);
    }
    unlink(p);
    qsort(v, (size_t)n, sizeof v[0], cmp_dbl);
    fprintf(f, "  card: 1 MiB kept (written, fsync, renamed), %d times: median %.0f ms, most %.0f ms, failed %d\n", n, v[n / 2], v[n - 1], bad);
    if (f != stdout)
        fclose(f);
    return bad != 0;
}
/* ---- the power button (gpio-keys, KEY_POWER): held 2 s = save and switch off (exit 76: the service powers off) ---- */
static int key_fd = -1;
static double key_down_at;
static void key_open(void)
{
    if (opt.key_dev && (key_fd = open(opt.key_dev, O_RDONLY | O_NONBLOCK | O_CLOEXEC)) < 0)
        hlog("power key: cannot open %s", opt.key_dev);
    if (key_fd >= 0) {                                   /* a switch that stays: OFF since before we were here (the start, */
        uint8_t b[KEY_MAX / 8 + 1];                      /* a restart) sends no event */
        memset(b, 0, sizeof b);
        if (ioctl(key_fd, EVIOCGKEY(sizeof b), b) >= 0 && (b[KEY_POWER / 8] >> (KEY_POWER % 8) & 1))
            key_down_at = now_s(), hlog("power key: held at the start");
    }
}
static void key_poll(void)
{
    struct input_event ev[16];
    ssize_t n;
    while (key_fd >= 0 && (n = read(key_fd, ev, sizeof ev)) > 0) {
        int i;
        for (i = 0; i < (int)(n / (ssize_t)sizeof ev[0]); i++)
            if (ev[i].type == EV_KEY && ev[i].code == KEY_POWER)
                key_down_at = ev[i].value ? now_s() : 0.0;
    }
    if (key_down_at > 0.0 && now_s() - key_down_at >= 2.0) {
        hlog("power key held: saving and switching off");
        exit_code = 76; SET_QUIT(); key_down_at = 0.0;
    }
}
#if LNP_WASM
int fw_host_asked(void) { key_poll(); return QUIT(); }
#endif

/* ================================================================ the controller map ============================ */
/* A plain text file (--map): one line per control, "cc <ch 1-16> <num> enc|btn <name>" or "note <ch> <num> btn <name>".
 * A mapped message becomes the VIBE's control and does not reach the firmware as MIDI; the rest pass as they are
 * (LIVEnPERF's own MIDI remote, LEARN and the SMK controller bridge need nothing here). enc: a relative encoder
 * (65..127 = left, 1..63 = right, as the X-Touch Mini's relative mode). */
static const struct { const char *n; int id; } ctl_names[] = {
    { "F1", VB_F1 }, { "F2", VB_F2 }, { "F3", VB_F3 }, { "F4", VB_F4 }, { "F5", VB_F5 }, { "F6", VB_F6 },
    { "SHIFT", VB_SHIFT }, { "OCT_DOWN", VB_OCT_DOWN }, { "OCT_UP", VB_OCT_UP }, { "ENTER", VB_ENTER },
    { "K1", VB_K1 }, { "K2", VB_K2 }, { "K3", VB_K3 }, { "K4", VB_K4 }, { "K5", VB_K5 }, { "K6", VB_K6 },
    { "RETURN", VB_RETURN }, { "HOME", VB_HOME }, { "LEFT", VB_LEFT }, { "MENU", VB_MENU }, { "RIGHT", VB_RIGHT },
    { "REC", VB_REC }, { "STOP", VB_STOP }, { "PLAY", VB_PLAY }, { "DATA_PUSH", VB_DATA_PUSH },
    { "E1", 100 + VE_1 }, { "E2", 100 + VE_2 }, { "E3", 100 + VE_3 }, { "E4", 100 + VE_4 }, { "A", 100 + VE_A },
    { "B", 100 + VE_B }, { "DATA", 100 + VE_DATA } };
typedef struct { uint8_t kind, ch, num; int16_t id; } ctl_rule;   /* kind 1 cc, 2 note; id 0..99 button, 100+ encoder */
static ctl_rule rules[128];
static int nrules;
static void map_load(const char *path)
{
    FILE *f = fopen(path, "r");
    char line[200];
    if (!f) {
        hlog("map: cannot read %s", path);
        return;
    }
    while (fgets(line, sizeof line, f) && nrules < 128) {
        char kind[8], what[8], name[16];
        int ch, num;
        unsigned k;
        if (line[0] == '#' || sscanf(line, "%7s %d %d %7s %15s", kind, &ch, &num, what, name) != 5)
            continue;
        for (k = 0; k < sizeof ctl_names / sizeof ctl_names[0]; k++)
            if (!strcmp(name, ctl_names[k].n) && ch >= 1 && ch <= 16 && num >= 0 && num <= 127) {
                rules[nrules].kind = (uint8_t)(!strcmp(kind, "cc") ? 1 : !strcmp(kind, "note") ? 2 : 0);
                rules[nrules].ch = (uint8_t)(ch - 1), rules[nrules].num = (uint8_t)num;
                rules[nrules].id = (int16_t)ctl_names[k].id;
                if (rules[nrules].kind && ((ctl_names[k].id >= 100) == !strcmp(what, "enc")))
                    nrules++;
            }
    }
    fclose(f);
    hlog("map: %d controls from %s", nrules, path);
}
static int map_take(const uint8_t *m, int n)           /* 1 = it was a mapped control */
{
    int i, st = m[0] & 0xF0, ch = m[0] & 15;
    if (n < 3)
        return 0;
    for (i = 0; i < nrules; i++) {
        const ctl_rule *r = &rules[i];
        if (r->ch != ch || r->num != m[1])
            continue;
        if (r->kind == 1 && st == 0xB0) {
            if (r->id >= 100) {
                int d = m[2] == 0 || m[2] == 64 ? 0 : m[2] < 64 ? m[2] : m[2] - 128;
                if (d)
                    vibe_wasm_event(VIBE_EV_ENCODER, r->id - 100, 0, (float)d, 0);
            } else
                vibe_wasm_event(VIBE_EV_BUTTON, r->id, m[2] >= 64, 0.0f, 0);
            return 1;
        }
        if (r->kind == 2 && (st == 0x90 || st == 0x80) && r->id < 100) {
            vibe_wasm_event(VIBE_EV_BUTTON, r->id, st == 0x90 && m[2] > 0, 0.0f, 0);
            return 1;
        }
    }
    return 0;
}

/* ================================================================ scripted events (tests) ======================= */
/* --script: lines "<ms> <what> ...": "midi 90 3c 64", "btn <NAME> 1|0", "enc <NAME> <detents>", "touch <x> <y>" (down <x> <y>, move, up),
 * "sysex f0 .. f7", "shot <file.ppm>", "save", "quit", "dev 0|1 b0 73 7f" (--ctlr: from its keys' or controls' port). Times are milliseconds of audio (blocks rendered). */
typedef struct { double ms; char line[600]; } sc_line;
static sc_line *sc;
static int nsc, sc_at;
static void script_load(const char *path)
{
    FILE *f = fopen(path, "r");
    char line[700];
    int cap = 0;
    if (!f) {
        hlog("script: cannot read %s", path);
        exit(2);
    }
    while (fgets(line, sizeof line, f)) {
        double ms;
        int k;
        if (line[0] == '#' || sscanf(line, "%lf %n", &ms, &k) < 1)
            continue;
        if (nsc == cap)
            sc = realloc(sc, sizeof *sc * (size_t)(cap = cap ? cap * 2 : 64));
        sc[nsc].ms = ms;
        snprintf(sc[nsc].line, sizeof sc[nsc].line, "%s", line + k);
        nsc++;
    }
    fclose(f);
}
static int ctl_id(const char *n)
{
    unsigned k;
    for (k = 0; k < sizeof ctl_names / sizeof ctl_names[0]; k++)
        if (!strcmp(n, ctl_names[k].n))
            return ctl_names[k].id;
    return -1;
}
static void script_run(void)
{
    double ms = (double)BLOCKS() * opt.period * 1000.0 / opt.rate;
    while (sc_at < nsc && sc[sc_at].ms <= ms) {
        char *l = sc[sc_at++].line, w[16], a[64];
        int k, v, x, y;
        uint8_t b[300];
        if (sscanf(l, "%15s %n", w, &k) < 1)
            continue;
        l += k;
        if (!strcmp(w, "dev") && sscanf(l, "%d%n", &v, &k) == 1) {   /* (--ctlr: from the device's port, 0 keys, 1 controls) */
            int n = 0;
            unsigned u;
            l += k;
            while (n < 300 && sscanf(l, "%x%n", &u, &k) == 1)
                b[n++] = (uint8_t)u, l += k;
            cx_in(v != 0, b, n);
        } else if (!strcmp(w, "midi") || !strcmp(w, "sysex")) {
            int n = 0;
            unsigned u;
            while (n < 300 && sscanf(l, "%x%n", &u, &k) == 1)
                b[n++] = (uint8_t)u, l += k;
            if (n && !map_take(b, n))
                midi_in_bytes(b, n);
        } else if (!strcmp(w, "btn") && sscanf(l, "%63s %d", a, &v) == 2 && (k = ctl_id(a)) >= 0 && k < 100)
            vibe_wasm_event(VIBE_EV_BUTTON, k, v, 0.0f, 0);
        else if (!strcmp(w, "enc") && sscanf(l, "%63s %d", a, &v) == 2 && (k = ctl_id(a)) >= 100)
            vibe_wasm_event(VIBE_EV_ENCODER, k - 100, 0, (float)v, 0);
        else if (!strcmp(w, "touch") && sscanf(l, "%d %d", &x, &y) == 2) {
            touch_event(VIBE_TOUCH_DOWN, x, y);
            touch_event(VIBE_TOUCH_UP, x, y);
        } else if ((!strcmp(w, "down") || !strcmp(w, "move") || !strcmp(w, "up")) && sscanf(l, "%d %d", &x, &y) == 2) {
            touch_event(*w == 'd' ? VIBE_TOUCH_DOWN : *w == 'm' ? VIBE_TOUCH_MOVE : VIBE_TOUCH_UP, x, y);
        } else if (!strcmp(w, "shot") && sscanf(l, "%63s", a) == 1)
            save_png_ppm(a, vibe_wasm_draw());
        else if (!strcmp(w, "save"))
            vibe_wasm_event(VIBE_EV_SAVE, 0, 0, 0.0f, 0);
        else if (!strcmp(w, "quit"))
            SET_QUIT();
    }
}

/* ================================================================ a window on a PC (SDL) ======================= */
#if LNP_SDL
static SDL_Window *win;
static SDL_Renderer *ren;
static SDL_Texture *tex;
static int sdl_open(void)
{
    if (SDL_Init(SDL_INIT_VIDEO)) {
        hlog("window: %s", SDL_GetError());
        return -1;
    }
    win = SDL_CreateWindow("LIVEnPERF (lnp-host)", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, VIBE_SCREEN_W * 2,
                           VIBE_SCREEN_H * 2, SDL_WINDOW_RESIZABLE);
    ren = win ? SDL_CreateRenderer(win, -1, 0) : 0;
    tex = ren ? SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, VIBE_SCREEN_W, VIBE_SCREEN_H) : 0;
    if (!tex) {
        hlog("window: %s", SDL_GetError());
        return -1;
    }
    SDL_RenderSetLogicalSize(ren, VIBE_SCREEN_W, VIBE_SCREEN_H);
    return 0;
}
static const struct { SDL_Keycode k; int id; } sdl_btn[] = {   /* the VIBE's buttons on a PC keyboard (LNP-HOST.txt) */
    { SDLK_F1, VB_F1 }, { SDLK_F2, VB_F2 }, { SDLK_F3, VB_F3 }, { SDLK_F4, VB_F4 }, { SDLK_F5, VB_F5 }, { SDLK_F6, VB_F6 },
    { SDLK_1, VB_K1 }, { SDLK_2, VB_K2 }, { SDLK_3, VB_K3 }, { SDLK_4, VB_K4 }, { SDLK_5, VB_K5 }, { SDLK_6, VB_K6 },
    { SDLK_ESCAPE, VB_RETURN }, { SDLK_HOME, VB_HOME }, { SDLK_RETURN, VB_DATA_PUSH }, { SDLK_SPACE, VB_PLAY },
    { SDLK_END, VB_STOP }, { SDLK_INSERT, VB_REC }, { SDLK_MINUS, VB_OCT_DOWN }, { SDLK_EQUALS, VB_OCT_UP },
    { SDLK_LSHIFT, VB_SHIFT }, { SDLK_LEFT, VB_LEFT }, { SDLK_RIGHT, VB_RIGHT }, { SDLK_m, VB_MENU } };
static const struct { SDL_Keycode up, dn; int id; } sdl_enc[] = {
    { SDLK_q, SDLK_a, VE_1 }, { SDLK_w, SDLK_s, VE_2 }, { SDLK_e, SDLK_d, VE_3 }, { SDLK_r, SDLK_f, VE_4 },
    { SDLK_u, SDLK_j, VE_A }, { SDLK_i, SDLK_k, VE_B }, { SDLK_UP, SDLK_DOWN, VE_DATA } };
static int sdl_mouse_down;
static void sdl_poll(void)
{
    SDL_Event e;
    unsigned k;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_QUIT)
            SET_QUIT();
        else if ((e.type == SDL_KEYDOWN || e.type == SDL_KEYUP)) {
            for (k = 0; k < sizeof sdl_btn / sizeof sdl_btn[0]; k++)
                if (e.key.keysym.sym == sdl_btn[k].k && !e.key.repeat)
                    vibe_wasm_event(VIBE_EV_BUTTON, sdl_btn[k].id, e.type == SDL_KEYDOWN, 0.0f, 0);
            if (e.type == SDL_KEYDOWN)
                for (k = 0; k < sizeof sdl_enc / sizeof sdl_enc[0]; k++)
                    if (e.key.keysym.sym == sdl_enc[k].up || e.key.keysym.sym == sdl_enc[k].dn)
                        vibe_wasm_event(VIBE_EV_ENCODER, sdl_enc[k].id, 0, e.key.keysym.sym == sdl_enc[k].up ? 1.0f : -1.0f, 0);
        } else if (e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP || (e.type == SDL_MOUSEMOTION && sdl_mouse_down)) {
            int x = e.type == SDL_MOUSEMOTION ? e.motion.x : e.button.x, y = e.type == SDL_MOUSEMOTION ? e.motion.y : e.button.y;
            int id = e.type == SDL_MOUSEBUTTONDOWN ? VIBE_TOUCH_DOWN : e.type == SDL_MOUSEBUTTONUP ? VIBE_TOUCH_UP : VIBE_TOUCH_MOVE;
            sdl_mouse_down = e.type != SDL_MOUSEBUTTONUP;
            touch_event(id, x, y);
        }
    }
}
static void sdl_show(const uint16_t *px)
{
    SDL_UpdateTexture(tex, 0, px, VIBE_SCREEN_W * 2);
    SDL_RenderClear(ren);
    SDL_RenderCopy(ren, tex, 0, 0);
    SDL_RenderPresent(ren);
}
#endif

/* --load: what the battery must stand. Two chords of eight notes by turns, one always sounding (a cut is heard), and on a
 * controller every pad and button full (again each second: the firmware paints its own over them) */
static void load_run(double t)                         /* (t: seconds of audio) */
{
    static const uint8_t N[2][8] = { { 36, 48, 55, 60, 64, 67, 72, 76 }, { 41, 53, 57, 62, 65, 69, 74, 77 } };
    static double next;
    static int turn;
    int i;
    if (t < next)
        return;
    next = t + 1.0;
    for (i = 0; i < 8; i++) {                          /* (the new one first: the sound never stops) */
        uint8_t on[3] = { 0x90, N[turn][i], 100 };
        midi_in_bytes(on, 3);
    }
    for (i = 0; i < 8; i++) {
        uint8_t off[3] = { 0x80, N[!turn][i], 0 };
        midi_in_bytes(off, 3);
    }
    turn = !turn;
    if (!cx.p)
        return;
    for (i = 0; i < cx.p->npad; i++)
        cx.p->pad(&cx, i, 255, 255, 255);
    for (i = 0; i < cx.p->nled; i++)
        if (cx.p->led[i].id < CTLR_LPAD)
            cx.p->button(&cx, cx.p->led[i].id, 3);
    for (i = 0; i < cx.p->nmap; i++)
        cx.p->button(&cx, cx.p->map[i].num, 3);
}

/* ================================================================ main ========================================== */
static void usage(void)
{
    fputs("lnp-host: LIVEnPERF without Sven's host (built with the VIBE FM SDK)\n"
          "  --data DIR        files (store/, media/), default ./lnp-data\n"
          "  --audio DEV       ALSA device (default, hw:1, plughw:UGREEN...), or none (no device)\n"
          "  --no-input        do not open the card's capture side (IN 1 / IN 2 for RECORD SAMPLE; on by default)\n"
          "  --rate HZ --period N --periods N   48000 / 128 / 2\n"
          "  --fb /dev/fbN     the SPI display (RGB565)      --touch /dev/input/eventN [--touch-swap --touch-inv-x --touch-inv-y]\n"
          "  --window          a window on a PC (SDL)        --map FILE   controller map\n"
          "  --seconds N  --fast  --wav FILE  --script FILE  --shot FILE.ppm  --midi-log FILE   (tests)\n"
          "  --power-key /dev/input/eventN   KEY_POWER held 2 s: save, exit 76 (the service switches off)\n"
          "  --cpu N           audio and control on core N (as on the FM-1: the audio interrupts, never runs beside)\n"
          "  --thru-gpio /dev/gpiochipN:LINE   the DIN MIDI hardware THRU's select (1 = IN to OUT), as GLO > MIDI asks\n"
          "  --ctlr off        no controller profiles (lnp_ctlr.h: a Launchkey MK4 as the SMK-37); by default on when connected\n"
          "  --ctlr ID  --ctlr-log FILE   a virtual one, played by --script's \"dev\"; what it is sent (tests)\n"
          "  --ctlr-opt N      Launchkey: 1 the pads in DAW mode (any colour), not Drum (pressure); 2 the lights by the palette; 3 both\n"
          "  --ctlr-light N    Launchkey: its lights at most this bright, 1-100 % (less current from a battery; the unit keeps it)\n"
          "  --web PATH        the editor on the box: the socket lnp-web comes to (GLO > WI-FI turns the network on)\n"
          "  --latency N       N notes of its own, from the note to the sound, then quits (lnp_latency.h)\n"
          "  --latency-live N  the same with the notes played on a keyboard    --latency-out FILE   added to it\n"
          "  --card-test N     how long the card takes to keep 1 MiB, N times (what is saved: flash.bin)\n"
          "  --load            the most current it takes: chords without end, every light on (LNP_TEST=power)\n"
          "  --no-rt  -v\n"
#if LNP_WASM
          "fw-host: another firmware, untrusted, in place of LIVEnPERF (its files: store/<its name>)\n"
          "  --fw FILE.wasm    ends with 77 when HOME is held 1 s, 70 when the firmware fails\n"
          "  --jobs N          cores its worker jobs may take beside the audio, 0-3 (2)\n"
#endif
          , stderr);
}
int main(int argc, char **argv)
{
    pthread_t at;
    int i, use_alsa = 0;
    double t_frame = 0, t_media = 0, t_stat = 0, t0;
    for (i = 1; i < argc; i++) {
        const char *a = argv[i], *v = i + 1 < argc ? argv[i + 1] : 0;
#define ARG(s) (!strcmp(a, s) && v && ++i)
        if (ARG("--data")) opt.data = v;
        else if (ARG("--id")) opt.id = v;
#if LNP_WASM
        else if (ARG("--fw")) opt.fw = v;
        else if (ARG("--jobs")) opt.jobs = atoi(v);
#endif
        else if (ARG("--audio")) opt.audio_dev = v;
        else if (ARG("--rate")) opt.rate = atoi(v);
        else if (ARG("--period")) opt.period = atoi(v);
        else if (ARG("--periods")) opt.periods = atoi(v);
        else if (ARG("--fb")) opt.fb_dev = v;
        else if (ARG("--touch")) opt.touch_dev = v;
        else if (ARG("--map")) opt.map = v;
        else if (ARG("--web")) opt.web = v;
        else if (ARG("--cpu")) opt.cpu = atoi(v);
        else if (ARG("--thru-gpio")) opt.thru_gpio = v;
        else if (ARG("--power-key")) opt.key_dev = v;
        else if (ARG("--seconds")) opt.seconds = atoi(v);
        else if (ARG("--wav")) opt.wav = v;
        else if (ARG("--script")) opt.script = v;
        else if (ARG("--shot")) opt.shot = v;
        else if (ARG("--midi-log")) opt.midi_log = v;
        else if (ARG("--ctlr")) opt.ctlr = v;
        else if (ARG("--ctlr-opt")) opt.ctlr_opt = atoi(v);
        else if (ARG("--ctlr-light")) opt.ctlr_light = atoi(v);
        else if (ARG("--ctlr-log")) opt.ctlr_log = v;
        else if (ARG("--card-test")) opt.card_test = atoi(v);
        else if (ARG("--latency")) lat.want = atoi(v);
        else if (ARG("--latency-live")) lat.want = atoi(v), lat.live = 1;
        else if (ARG("--latency-out")) opt.latency_out = v;
        else if (!strcmp(a, "--fast")) opt.fast = 1;
        else if (!strcmp(a, "--load")) opt.load = 1, opt.ctlr_light = 100;
        else if (!strcmp(a, "--window")) opt.window = 1;
        else if (!strcmp(a, "--no-rt")) opt.rt = 0;
        else if (!strcmp(a, "--no-input")) opt.no_input = 1;
        else if (!strcmp(a, "--touch-swap")) opt.touch_swap = 1;
        else if (!strcmp(a, "--touch-inv-x")) opt.touch_inv_x = 1;
        else if (!strcmp(a, "--touch-inv-y")) opt.touch_inv_y = 1;
        else if (!strcmp(a, "-v")) opt.verbose = 1;
        else {
            usage();
            return 2;
        }
    }
    if (opt.period < 16 || opt.period > VIBE_MAX_BLOCK || opt.rate < 8000 || opt.periods < 2) {
        usage();
        return 2;
    }
#if LNP_WASM
    {                                                  /* its id: the file's name (the SDK: a-z 0-9 _ -, 1-31) */
        static char id[32];
        const char *b = opt.fw ? strrchr(opt.fw, '/') : 0;
        size_t l;
        b = b ? b + 1 : opt.fw ? opt.fw : "";
        l = strspn(b, "abcdefghijklmnopqrstuvwxyz0123456789_-");
        if (l < 1 || l > 31 || strcmp(b + l, ".wasm")) {
            hlog("--fw: a file <id>.wasm, its name a-z 0-9 _ -, 31 at most");
            return 2;
        }
        memcpy(id, b, l);
        opt.id = id;
    }
#endif
    lat.want = lat.want < 0 || opt.fast ? 0 : lat.want > LAT_MAX ? LAT_MAX : lat.want;   /* (in real time only) */
    signal(SIGINT, on_sig);
    signal(SIGTERM, on_sig);
    if (opt.rt && mlockall(MCL_CURRENT | MCL_FUTURE) && opt.verbose)
        hlog("memory not locked (%s)", strerror(errno));
    snprintf(store_dir, sizeof store_dir, "%s/store/%s", opt.data, opt.id);
    if (opt.card_test)
        return card_test(opt.card_test);
    if (mkdirs(store_dir, 1)) {
        hlog("cannot make %s", store_dir);
        return 1;
    }
    {
        char m[1100];
        snprintf(m, sizeof m, "%s/media", opt.data);
        mkdirs(m, 1);
    }
    media_clean();
    media_sig = scan_sources(msrcs, &nmsrc);
    if (opt.map)
        map_load(opt.map);
    if (opt.script)
        script_load(opt.script);
    if (opt.midi_log && !(midi_log = fopen(opt.midi_log, "w"))) {
        hlog("midi-log: cannot write %s", opt.midi_log);
        return 2;
    }
    if (opt.ctlr_log && !(cx_log = fopen(opt.ctlr_log, "w"))) {
        hlog("ctlr-log: cannot write %s", opt.ctlr_log);
        return 2;
    }
    if (opt.ctlr && strcmp(opt.ctlr, "off")) {
        const ctlr_profile *p = ctlr_by_id(opt.ctlr);
        if (!p) {
            hlog("ctlr: no profile %s", opt.ctlr);
            return 2;
        }
        cx_open(p);
    }
#if LNP_ALSA
    use_alsa = strcmp(opt.audio_dev, "none") != 0;
    if (use_alsa && alsa_open())
        return 1;
    midi_open();
#else
    opt.audio_dev = "none";
#endif
    if (opt.wav) {
        wav = fopen(opt.wav, "wb");
        if (wav)
            wav_header();
    }
    fb_open();
    touch_open();
    key_open();
#if LNP_SDL
    if (opt.window && sdl_open())
        return 1;
#endif
    web_open();
    pin_cpu();
#if LNP_WASM
    {
        char cache[1100];
        snprintf(cache, sizeof cache, "%s/fw-cache", opt.data);
        mkdirs(cache, 1);
        if (fw_open(opt.fw, cache, opt.jobs)) {
            hlog("%s does not run here: %s", opt.id, fw_why());
            return FW_EXIT_BROKEN;
        }
    }
#endif
    hlog("SDK protocol %d, %d flow(s), %d Hz, block %d, data %s", vibe_sdk_version(), vibe_wasm_flows(), opt.rate, opt.period, opt.data);
    thru_gpio_open();                                  /* DIN OUT: the mode the firmware left (it reads it too) */
    {
        uint8_t m = 0;
        if (vibe_host_store(0, "midi-thru.cfg", 13, &m, 1) == 1)
            thru_set(m);
        else
            thru_gpio_set(0);
        if (vibe_host_store(0, "pedal.cfg", 9, &m, 1) == 1)
            pedal_set(m);
    }
#if LNP_WASM
    fwc_open();
#endif
    vibe_wasm_init((float)opt.rate);
#if LNP_ALSA
    if (use_alsa)
        pthread_create(&at, 0, audio_alsa, 0);
    else
#endif
        pthread_create(&at, 0, audio_null, 0);
    (void)use_alsa;
    t0 = now_s();
    while (!QUIT()) {                                    /* the control flow */
        double t = now_s(), wait = t_frame - t;
#if LNP_ALSA
        struct pollfd pf[10];
        int full = seq && !midi_in_budget();      /* (MIDI waiting for the audio: don't spin on its descriptor) */
        int npf = seq && !full ? snd_seq_poll_descriptors(seq, pf, 6, POLLIN) : 0;
        if (full && wait > 0.001)
            wait = 0.001;
        if (touch_fd >= 0)
            pf[npf].fd = touch_fd, pf[npf].events = POLLIN, npf++;
        if (key_fd >= 0)
            pf[npf].fd = key_fd, pf[npf].events = POLLIN, npf++;
        if (web_lfd >= 0)
            pf[npf].fd = web_fd >= 0 ? web_fd : web_lfd, pf[npf].events = POLLIN, npf++;
        if (wait > 0)
            poll(pf, (nfds_t)npf, opt.fast ? 0 : (int)(wait * 1000.0) + 1);   /* (wakes at once for MIDI in) */
        midi_poll();
#else
        if (wait > 0 && !opt.fast) {
            struct timespec ts = { 0, (long)((wait > 0.002 ? 0.002 : wait) * 1e9) };
            nanosleep(&ts, 0);
        }
#endif
        web_poll();
        touch_poll();
        key_poll();
#if LNP_SDL
        if (opt.window)
            sdl_poll();
#endif
        if (sc)
            script_run();
        midi_drain();
        t = now_s();
        in_c = in_p = -1;
        cx_hand();
        if (cx_err && cx_ms() - cx_err_t >= 500u)
            cx_err = 0, cx.paint = 1;
        if (cx.p) {
            double c = lat.want ? now_s() : 0;
            ctlr_tick(&cx, cx_ms());
            if (lat.want)
                lat_layer(now_s() - c, 1);
        }
        lat_pass(lat_send);
        if (opt.load)
            load_run((double)BLOCKS() * opt.period / opt.rate);
        if (t >= t_frame || opt.fast) {                /* a picture every 15 ms, as the FM-1's main loop wants it */
            const uint16_t *px = vibe_wasm_draw();
            show(px);
#if LNP_WASM
            fwc_pass();
#endif
#if LNP_SDL
            if (opt.window)
                sdl_show(px);
#endif
            t_frame = t + 0.015;
        }
        if (opt.fast) {                                /* (tests: one picture per 15 ms of audio, not of wall time) */
            uint64_t a = allow + (uint64_t)(0.015 * opt.rate / opt.period + 1.0);
            __atomic_store_n(&allow, a, __ATOMIC_RELEASE);
            while (__atomic_load_n(&blocks, __ATOMIC_ACQUIRE) < a && !QUIT())
                sched_yield();
        }
        if (__atomic_exchange_n(&w_fail, 0, __ATOMIC_ACQUIRE))   /* (flash.bin not written: SAVE ERROR, and again) */
            vibe_wasm_event(VIBE_EV_MEDIA, 101, 0, 0, 0);
        {                                              /* COPIED TO USB / USB COPY FAILED (v_media.c) */
            int said = __atomic_exchange_n(&stick_said, 0, __ATOMIC_ACQUIRE);
            if (said)
                vibe_wasm_event(VIBE_EV_MEDIA, 100, said > 0, 0, 0);
        }
        if (t >= t_media) {                            /* sticks in and out, written files */
            uint32_t s;
            int n;
            msrc tmp[MSRC_MAX];
            t_media = t + 1.0;
            s = scan_sources(tmp, &n);
            if (s != media_sig) {
                memcpy(msrcs, tmp, sizeof tmp);
                nmsrc = n, media_sig = s;
                if (media_asked)
                    vibe_wasm_event(VIBE_EV_MEDIA, VIBE_MEDIA_EV_SOURCES, 1, (float)n, 0);
            }
            mh_told(1);
        }
        if (opt.verbose && t >= t_stat) {
            t_stat = t + 5.0;
            hlog("blocks %llu, worst %.3f ms, xruns %llu, pictures %llu, MIDI out %llu", (unsigned long long)BLOCKS(),
                 worst_block_s * 1e3, (unsigned long long)XRUNS(), (unsigned long long)frames_drawn, (unsigned long long)midi_out_count);
        }
        if (opt.seconds && (double)BLOCKS() * opt.period >= (double)opt.seconds * opt.rate)
            SET_QUIT();
    }
    if (cx.p)
        lat.profile = cx.p->name;
    cx_close(0);                                       /* (its own mode back, nothing left held) */
    if (cx_log)
        fclose(cx_log);
    pthread_join(at, 0);
    if (lat.want)
        lat_report(opt.latency_out);
    {                                                  /* (the firmware keeps its state, what waits for a rest too, and the */
        int k;                                         /* disk has it before this ends; a write that fails, 5 times) */
        for (k = 0; k < 5; k++) {
            if (__atomic_exchange_n(&w_fail, 0, __ATOMIC_ACQUIRE)) {
                usleep(200000);
                vibe_wasm_event(VIBE_EV_MEDIA, 101, 0, 0, 0);
            }
            if (lnp_power_off)
                lnp_power_off();
            else
                vibe_wasm_event(VIBE_EV_SAVE, 0, 0, 0.0f, 0);
            if (store_end()) {
                hlog("NOT SAVED: the disk does not answer");
                break;
            }
            if (!__atomic_load_n(&w_fail, __ATOMIC_ACQUIRE))
                break;
        }
        if (k == 5)
            hlog("NOT SAVED: the disk takes no flash.bin");
    }
#if LNP_WASM
    if (fw_close()) {
        hlog("a worker of the firmware does not come back: ended without it");
        fw_host_flush();
        _exit(exit_code);
    }
#endif
    if (opt.shot)
        save_png_ppm(opt.shot, vibe_wasm_draw());
    if (wav) {
        wav_header();
        fclose(wav);
    }
    printf("lnp-host: %.1f s of audio in %.1f s, %llu BLOCKS() of %d, block avg %.4f ms worst %.4f ms (budget %.3f ms), "
           "xruns %llu, peak %.3f, pictures %llu, rows sent %llu, MIDI out %llu\n",
           (double)BLOCKS() * opt.period / opt.rate, now_s() - t0, (unsigned long long)BLOCKS(), opt.period,
           BLOCKS() ? sum_block_s / (double)BLOCKS() * 1e3 : 0.0, worst_block_s * 1e3, 1000.0 * opt.period / opt.rate,
           (unsigned long long)XRUNS(), peak, (unsigned long long)frames_drawn, (unsigned long long)rows_sent,
           (unsigned long long)midi_out_count);
    media_end();
    if (web_lfd >= 0) {
        if (web_in_n || web_lost)
            hlog("web: %llu in, %llu out, %llu not taken", (unsigned long long)web_in_n, (unsigned long long)web_out_n, (unsigned long long)web_lost);
        unlink(opt.web);
    }
    return exit_code;
}
