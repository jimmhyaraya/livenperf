/* SPDX-License-Identifier: GPL-3.0-only
 * fw-host's other half: another firmware for the VIBE FM SDK, as its .wasm. Copyright (C) 2026 jimmhy araya.
 *
 * lnp_linux.c calls a firmware by the SDK's names (vibe_wasm_init, vibe_wasm_audio ...). In lnp-host they are LIVEnPERF's own
 * C. Here they are the exports of a .wasm run by Wasmtime (Apache-2.0 WITH LLVM-exception), compiled to the machine's code on
 * the machine itself. Written from the SDK's public sources and documents only. LNP-HOST.txt, "Other firmwares".
 *
 * The firmware is not trusted:
 *   - it reaches nothing but its own memory and the three functions of the SDK; anything else it imports: not loaded
 *   - every address and length it gives is checked, what the host reads often (sound, MIDI out) is copied and cleaned first
 *   - a trap (an address outside, a division by zero, its stack full) or a call that never comes back: the sound fades, what it
 *     had already written is kept, and fw-host ends with 70. The service then starts LIVEnPERF, which never ran beside it.
 *
 * Flows. A firmware with VIBE_PARALLEL_AUDIO (flows = 2) and shared memory runs its audio beside the rest. Wasmtime wants one
 * store for each thread, so each flow has an instance of its own over the ONE memory: the module is rewritten to import its
 * memory instead of defining it, and to export its stack pointer, and each flow gets a stack of its own behind the firmware's
 * data. Any other firmware runs in one flow: one instance, a lock with priority inheritance. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <pthread.h>
#include <sched.h>
#include <time.h>
#include <unistd.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <wasm.h>
#include <wasmtime.h>
#include "vibe.h"
#include "lnp_wasm.h"

#define PAGE 65536u
#define MAX_FILE (16u << 20)                          /* a .wasm (the SDK: 4 MB SHOULD) */
#define MAX_PAGES 2048u                               /* 128 MB: twice what the SDK's build.sh allows */
#define STACK_PAGES 4u                                /* a flow's stack: 256 KB, as the SDK's build.sh gives the first */
#define NWORK 3
#define NFLOW (2 + NWORK)                             /* control, audio, workers */

enum { F_VERSION, F_FLOWS, F_INIT, F_EVENT, F_IO, F_AUDIO, F_DRAW, F_MOUT, F_TIME, F_SXBUF, F_SXIN, F_WORKERS, F_WORKER, F_WSTOP, F_LEDS, F_LABELS, F_LINK, NFN };
static const struct { const char *name, *sig; int need; } FN[NFN] = {   /* sig: the parameters, then '>' and the result (i, f) */
    [F_VERSION] = { "vibe_sdk_version", ">i", 1 }, [F_FLOWS] = { "vibe_wasm_flows", ">i", 0 },
    [F_INIT] = { "vibe_wasm_init", "f>", 1 }, [F_EVENT] = { "vibe_wasm_event", "iiifi>", 1 },
    [F_IO] = { "vibe_wasm_io", ">i", 1 }, [F_AUDIO] = { "vibe_wasm_audio", "ii>", 1 },
    [F_DRAW] = { "vibe_wasm_draw", ">i", 1 }, [F_MOUT] = { "vibe_wasm_midi_out", ">i", 0 },
    [F_TIME] = { "vibe_wasm_time", ">i", 0 }, [F_SXBUF] = { "vibe_wasm_sysex_buf", ">i", 0 },
    [F_SXIN] = { "vibe_wasm_sysex_in", "i>", 0 }, [F_WORKERS] = { "vibe_wasm_workers", ">i", 0 },
    [F_WORKER] = { "vibe_wasm_worker", "i>i", 0 }, [F_WSTOP] = { "vibe_wasm_workers_stop", ">", 0 },
    [F_LEDS] = { "vibe_wasm_leds", ">i", 0 }, [F_LABELS] = { "vibe_wasm_labels", ">i", 0 }, [F_LINK] = { "vibe_wasm_link", ">i", 0 } };

typedef struct {
    int k;                                            /* 0 control, 1 audio, 2.. workers */
    wasmtime_store_t *store;
    wasmtime_context_t *cx;
    wasmtime_instance_t inst;
    wasmtime_func_t fn[NFN];
    uint8_t has[NFN];
} flow;
static struct {
    wasm_engine_t *eng;
    wasmtime_module_t *mod;
    wasmtime_sharedmemory_t *shm;                     /* 0: the memory is the instance's own */
    wasmtime_memory_t mem;
    uint8_t *base;
    size_t size;
    flow f[NFLOW];
    int par;                                          /* two flows: an instance each */
    int workers;
    uint32_t sp0, pages;                              /* where the added stacks start; the firmware's own pages */
    pthread_mutex_t one;                              /* one flow: one call at a time */
    pthread_t wt[NWORK], dog;
    int memok, opening;                               /* its memory is known; not started yet */
    uint32_t io, mout, vtime, sxbuf, leds, labels, link;                /* the firmware's tables */
    int version;
} W;
static char why[256];                                 /* the first thing that went wrong */
static int dead;                                      /* no more calls: the sound fades, the host ends */
#define DEAD() __atomic_load_n(&dead, __ATOMIC_ACQUIRE)

static uint64_t now_ns(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint64_t)t.tv_sec * 1000000000ull + (uint64_t)t.tv_nsec; }
static void die(const char *f, const char *a, const char *b)
{
    int z = 0;
    if (!__atomic_compare_exchange_n(&dead, &z, 1, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
        return;
    snprintf(why, sizeof why, f, a, b);
    for (z = 0; why[z]; z++)                          /* (names out of the file: nothing for a terminal in them) */
        if ((uint8_t)why[z] < 32 || (uint8_t)why[z] > 126)
            why[z] = ' ';
    fprintf(stderr, "fw-host: the firmware is stopped: %s\n", why);
    fw_host_stop(FW_EXIT_BROKEN);
}

/* ================================================================ the memory ======================================= */
static uint8_t *mem_base(size_t *n)
{
    if (W.shm) {
        *n = wasmtime_sharedmemory_data_size(W.shm);
        return wasmtime_sharedmemory_data(W.shm);
    }
    *n = __atomic_load_n(&W.size, __ATOMIC_ACQUIRE);      /* (one flow: kept from its last call, never asked of a store in use) */
    return __atomic_load_n(&W.base, __ATOMIC_ACQUIRE);
}
static void mem_kept(void)
{
    if (W.shm || !W.memok)                            /* (asked from its start section: nothing to give yet) */
        return;
    __atomic_store_n(&W.base, wasmtime_memory_data(W.f[0].cx, &W.mem), __ATOMIC_RELEASE);
    __atomic_store_n(&W.size, wasmtime_memory_data_size(W.f[0].cx, &W.mem), __ATOMIC_RELEASE);
}
static void *at(uint32_t p, uint64_t bytes, unsigned align)   /* the firmware's address as ours; 0 = not all of it is its memory */
{
    size_t n;
    uint8_t *b = mem_base(&n);
    return !p || p % align || bytes > n || p > n - bytes ? 0 : b + p;
}

/* ================================================================ the module, rewritten ============================ */
typedef struct { const uint8_t *b; size_t at, end; int bad; } rd;
typedef struct { uint8_t *b; size_t n, max; } wr;
static uint32_t leb(rd *r)
{
    uint32_t v = 0;
    int s = 0;
    for (;;) {
        uint8_t c;
        if (r->at >= r->end || s > 28) {
            r->bad = 1;
            return 0;
        }
        c = r->b[r->at++];
        v |= (uint32_t)(c & 127) << s;
        s += 7;
        if (!(c & 128))
            return v;
    }
}
static void put(wr *w, const void *d, size_t n) { if (w->n + n <= w->max) memcpy(w->b + w->n, d, n); w->n += n; }
static void put1(wr *w, uint8_t c) { put(w, &c, 1); }
static void put_leb(wr *w, uint32_t v) { do put1(w, (uint8_t)((v & 127) | (v > 127 ? 128 : 0))); while (v >>= 7); }
static int leb_len(uint32_t v) { int n = 1; while (v >>= 7) n++; return n; }
typedef struct { int shared, has_max, sp, nimp, nmem; uint32_t min, max; } minfo;

/* what the module says of its memory and its globals. 0 = understood (it is validated in full by Wasmtime later) */
static int module_look(const uint8_t *b, size_t n, minfo *m)
{
    rd r = { b, 8, n, 0 };
    memset(m, 0, sizeof *m);
    m->sp = -1;
    if (n < 8 || memcmp(b, "\0asm\1\0\0\0", 8))
        return -1;
    while (r.at < r.end) {
        uint8_t id = b[r.at++];
        uint32_t len = leb(&r), c, i;
        rd s = { b, r.at, r.at + len, 0 };
        if (r.bad || len > r.end - r.at)
            return -1;
        if (id == 2)
            m->nimp = (int)leb(&s);
        else if (id == 5) {
            uint32_t fl;
            m->nmem = (int)leb(&s);
            if (m->nmem != 1)
                return -1;
            fl = leb(&s);
            if (fl > 3)
                return -1;                            /* (64 bits, other page sizes) */
            m->min = leb(&s);
            m->has_max = (int)(fl & 1);
            m->max = fl & 1 ? leb(&s) : 65536u;
            m->shared = fl == 3;
        } else if (id == 6) {                         /* the stack pointer: the one changing i32 that does not start at 0 */
            int others = 0;
            c = leb(&s);
            for (i = 0; i < c && !s.bad && s.at + 2 < s.end; i++) {
                uint8_t t = b[s.at], mut = b[s.at + 1], op = b[s.at + 2];
                uint32_t v;
                s.at += 3;
                if (op != 0x41) {                     /* (not a plain i32: no build of the SDK has one) */
                    others++;
                    break;
                }
                v = leb(&s);
                if (s.at >= s.end || b[s.at++] != 0x0b)
                    return -1;
                if (mut && t == 0x7f && v && m->sp < 0)
                    m->sp = (int)i;
                else if (mut && v)
                    others++;
            }
            if (others)
                m->sp = -1;
        }
        if (s.bad)
            return -1;
        r.at += len;
    }
    return m->nmem == 1 && m->min <= m->max ? 0 : -1;
}
#define SP_NAME "lnp:sp"
static uint8_t *module_rewrite(const uint8_t *b, size_t n, const minfo *m, size_t *out)   /* its memory imported, its stack pointer out */
{
    wr w = { malloc(n + 128), 0, n + 128 };
    rd r = { b, 8, n, 0 };
    int done = 0;
    if (!w.b)
        return 0;
    put(&w, b, 8);
    while (r.at < r.end) {
        size_t at0 = r.at;
        uint8_t id = b[r.at++];
        uint32_t len = leb(&r), c;
        rd s = { b, r.at, r.at + len, 0 };
        int extra = 1 + 3 + 1 + 6 + 2 + leb_len(m->min) + leb_len(m->max);
        r.at += len;
        if (id && id != 1 && !done) {                 /* the import: at the end of the imports, or the first behind the types */
            uint32_t have = 0;
            size_t body = 0;
            done = 1;
            if (id == 2)
                have = leb(&s), body = s.end - s.at;
            put1(&w, 2), put_leb(&w, (uint32_t)(leb_len(have + 1) + (int)body + extra)), put_leb(&w, have + 1);
            if (body)
                put(&w, b + s.at, body);
            put1(&w, 3), put(&w, "env", 3), put1(&w, 6), put(&w, "memory", 6);
            put1(&w, 2), put1(&w, 3), put_leb(&w, m->min), put_leb(&w, m->max);
            if (id == 2)
                continue;
        }
        if (id == 5)
            continue;
        if (id == 7 && m->sp >= 0) {
            c = leb(&s);
            put1(&w, 7), put_leb(&w, (uint32_t)(leb_len(c + 1) + (int)(s.end - s.at) + 1 + (int)strlen(SP_NAME) + 1 + leb_len((uint32_t)m->sp)));
            put_leb(&w, c + 1), put(&w, b + s.at, s.end - s.at);
            put1(&w, (uint8_t)strlen(SP_NAME)), put(&w, SP_NAME, strlen(SP_NAME)), put1(&w, 3), put_leb(&w, (uint32_t)m->sp);
            continue;
        }
        put(&w, b + at0, r.at - at0);
    }
    if (w.n > w.max) {
        free(w.b);
        return 0;
    }
    *out = w.n;
    return w.b;
}

/* ---- SHA-256: the compiled code is kept under the .wasm's own sum ---- */
static void sha256(const uint8_t *d, size_t n, char hex[65])
{
    static const uint32_t K[64] = {
        0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,
        0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
        0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,
        0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
        0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,
        0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2 };
    uint32_t h[8] = { 0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19 };
    size_t total = (n + 9 + 63) / 64 * 64, o;
    int i;
#define ROR(x, k) ((x) >> (k) | (x) << (32 - (k)))
    for (o = 0; o < total; o += 64) {
        uint32_t w[64], v[8];
        uint8_t c[64];
        for (i = 0; i < 64; i++) {
            size_t p = o + (size_t)i;
            c[i] = p < n ? d[p] : p == n ? 0x80 : p >= total - 8 ? (uint8_t)((uint64_t)n * 8 >> (8 * (total - 1 - p))) : 0;
        }
        for (i = 0; i < 16; i++)
            w[i] = (uint32_t)c[4 * i] << 24 | (uint32_t)c[4 * i + 1] << 16 | (uint32_t)c[4 * i + 2] << 8 | c[4 * i + 3];
        for (; i < 64; i++)
            w[i] = w[i - 16] + (ROR(w[i - 15], 7) ^ ROR(w[i - 15], 18) ^ w[i - 15] >> 3) + w[i - 7] +
                   (ROR(w[i - 2], 17) ^ ROR(w[i - 2], 19) ^ w[i - 2] >> 10);
        memcpy(v, h, sizeof v);
        for (i = 0; i < 64; i++) {
            uint32_t a = v[7] + (ROR(v[4], 6) ^ ROR(v[4], 11) ^ ROR(v[4], 25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + K[i] + w[i];
            uint32_t e = (ROR(v[0], 2) ^ ROR(v[0], 13) ^ ROR(v[0], 22)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
            memmove(v + 1, v, 7 * sizeof *v);
            v[4] += a, v[0] = a + e;
        }
        for (i = 0; i < 8; i++)
            h[i] += v[i];
    }
    for (i = 0; i < 8; i++)
        snprintf(hex + 8 * i, 9, "%08x", h[i]);
}

/* ================================================================ calls ============================================ */
/* the watchdog: when each flow's call began (0 = it is with the host), and how long one may take */
static uint64_t busy[NFLOW], limit[NFLOW];
static double slow = 1.0;                             /* (LNP_WASM_SLOW: under an emulated processor) */
static const char *step;                              /* what the control flow is at, while it opens */
#define COMPILE_S 120.0                               /* (a firmware as the SDK's: some seconds on the board) */
static void from(int k, double seconds)
{
    __atomic_store_n(&limit[k], (uint64_t)(seconds * slow * 1e9), __ATOMIC_RELAXED);
    __atomic_store_n(&busy[k], now_ns(), __ATOMIC_RELEASE);
}
static void till(int k) { __atomic_store_n(&busy[k], 0, __ATOMIC_RELEASE); }
static void err_text(wasmtime_error_t *e, wasm_trap_t *t, char *o, size_t max)
{
    wasm_message_t m = WASM_EMPTY_VEC;
    size_t i;
    if (e)
        wasmtime_error_message(e, &m), wasmtime_error_delete(e);
    else if (t)
        wasm_trap_message(t, &m), wasm_trap_delete(t);
    for (i = 0; i < m.size && i + 1 < max && m.data[i]; i++)
        o[i] = m.data[i] == '\n' ? ' ' : m.data[i];
    o[i] = 0;
    wasm_byte_vec_delete(&m);
}
static int32_t call(flow *f, int fn, const wasmtime_val_t *a, size_t na, double seconds)
{
    wasmtime_val_t r = { 0 };
    wasm_trap_t *t = 0;
    wasmtime_error_t *e;
    size_t nr = strchr(FN[fn].sig, '>')[1] ? 1 : 0;
    if (DEAD() || !f->has[fn])
        return 0;
    if (!W.par)
        pthread_mutex_lock(&W.one);
    from(f->k, seconds);
    e = wasmtime_func_call(f->cx, &f->fn[fn], a, na, &r, nr, &t);
    till(f->k);
    mem_kept();
    if (!W.par)
        pthread_mutex_unlock(&W.one);
    if (e || t) {
        char m[160];
        err_text(e, t, m, sizeof m);
        die("%s: %s", FN[fn].name, m);
        return 0;
    }
    return r.of.i32;
}
#define I32(v) { .kind = WASMTIME_I32, .of.i32 = (int32_t)(v) }
#define F32(v) { .kind = WASMTIME_F32, .of.f32 = (v) }
static void *dog_run(void *u)                         /* above the audio: a firmware that hangs cannot hold it back */
{
    struct sched_param p = { .sched_priority = 80 };
    struct timespec ts = { 0, 20000000 };
    int k;
    (void)u;
    pthread_setschedparam(pthread_self(), SCHED_FIFO, &p);
    for (;;) {
        nanosleep(&ts, 0);
        if (__atomic_load_n(&W.opening, __ATOMIC_ACQUIRE) && fw_host_asked())
            _exit(fw_host_code(0));                   /* (the button, SIGTERM: nobody else is there to see them yet) */
        for (k = 0; k < 2; k++) {
            uint64_t b = __atomic_load_n(&busy[k], __ATOMIC_ACQUIRE), n = now_ns();
            if (b && n > b && n - b > __atomic_load_n(&limit[k], __ATOMIC_RELAXED)) {
                const char *w = __atomic_load_n(&step, __ATOMIC_ACQUIRE);
                die("%s does not come back%s", k ? "the audio" : w ? w : "the control flow", "");
                usleep(100000);                       /* (the other flow fades the sound) */
                fw_host_flush();                      /* (what it wrote before: on the disk) */
                _exit(fw_host_code(FW_EXIT_BROKEN));
            }
        }
    }
    return 0;
}

/* ---- the three functions it may call ---- */
static wasm_trap_t *im_log(void *env, wasmtime_caller_t *c, const wasmtime_val_t *a, size_t na, wasmtime_val_t *r, size_t nr)
{
    static uint64_t sec;
    static int lines;
    char b[241];
    int n = a[1].of.i32, i;
    const char *s;
    uint64_t t = now_ns() / 1000000000ull;
    (void)env, (void)c, (void)na, (void)r, (void)nr;
    if (t != sec)
        sec = t, lines = 0;
    if (n <= 0 || lines++ >= 40)                      /* (40 lines a second: a log cannot fill the card) */
        return 0;
    n = n > 240 ? 240 : n;
    if (!(s = at((uint32_t)a[0].of.i32, (uint64_t)n, 1)))
        return 0;
    for (i = 0; i < n; i++)
        b[i] = (uint8_t)s[i] < 32 || s[i] == 127 ? ' ' : s[i];
    vibe_host_log(b, n);
    return 0;
}
static wasm_trap_t *im_request(void *env, wasmtime_caller_t *c, const wasmtime_val_t *a, size_t na, wasmtime_val_t *r, size_t nr)
{
    (void)env, (void)c, (void)na, (void)r, (void)nr;
    vibe_host_request(a[0].of.i32);
    return 0;
}
static wasm_trap_t *im_store(void *env, wasmtime_caller_t *c, const wasmtime_val_t *a, size_t na, wasmtime_val_t *r, size_t nr)
{
    static const uint8_t least[19] = { [4] = 1, [5] = 4, [6] = 1, [7] = 4, [8] = 16, [9] = 8, [10] = 2, [13] = 13, [14] = 52, [16] = 4, [17] = 1, [18] = 3 };
    flow *f = env;
    int op = a[0].of.i32, len = a[2].of.i32, n = a[4].of.i32, named;
    char name[1025] = "";
    void *d = 0;
    const void *s;
    (void)c, (void)na, (void)nr;
    r[0].kind = WASMTIME_I32;
    r[0].of.i32 = -1;
    mem_kept();                                       /* (it may have grown in this very call) */
    if (op < 0 || op > 18 || (W.par && f->k))         /* (the SDK: the audio flow stores and reads nothing) */
        return 0;
    named = op < 4 || op == 5 || (op >= 7 && op <= 10);
    if (named) {
        if (len < 1 || len > 1023 || !(s = at((uint32_t)a[1].of.i32, (uint64_t)len, 1)))
            return 0;
        memcpy(name, s, (size_t)len);                 /* (a copy: checked once, and then nobody else's) */
    }
    if (op != 2 && op != 3 && op != 12 && op != 15) {
        if (n < least[op] || (n > 0 && !(d = at((uint32_t)a[3].of.i32, (uint64_t)n, 1))))
            return 0;
        if (!d)
            d = name + 1024;                          /* (0 bytes: an address all the same) */
    }
    if ((op == 1 || op == 11) && !fw_host_room(op == 1 ? n : -1)) {
        fprintf(stderr, "fw-host: not written, the card is nearly full or the firmware has its share\n");
        return 0;
    }
    if (op == 8) {                                    /* (the host writes 8 byte words: the firmware's address need not be even) */
        uint64_t t[2] = { 0, 0 };
        r[0].of.i32 = vibe_host_store(op, name, len, t, 16);
        memcpy(d, t, 16);
        return 0;
    }
    r[0].of.i32 = vibe_host_store(op, named ? name : "", len, d, n);
    return 0;
}

/* ================================================================ loading ========================================== */
static int sig_ok(const wasm_functype_t *t, const char *sig)
{
    const wasm_valtype_vec_t *p = wasm_functype_params(t), *r = wasm_functype_results(t);
    size_t i;
    for (i = 0; sig[i] != '>'; i++)
        if (i >= p->size || wasm_valtype_kind(p->data[i]) != (sig[i] == 'i' ? WASM_I32 : WASM_F32))
            return 0;
    if (i != p->size)
        return 0;
    return sig[i + 1] ? r->size == 1 && wasm_valtype_kind(r->data[0]) == WASM_I32 : r->size == 0;
}
static wasm_functype_t *ftype(int np, int nr)
{
    wasm_valtype_t *p[5], *r[1];
    wasm_valtype_vec_t a, b;
    int i;
    for (i = 0; i < np; i++)
        p[i] = wasm_valtype_new(WASM_I32);
    for (i = 0; i < nr; i++)
        r[i] = wasm_valtype_new(WASM_I32);
    wasm_valtype_vec_new(&a, (size_t)np, p);
    wasm_valtype_vec_new(&b, (size_t)nr, r);
    return wasm_functype_new(&a, &b);
}
static int flow_open(int k)                           /* an instance: its store, its functions, its stack */
{
    static const struct { const char *n; int np, nr; wasmtime_func_callback_t f; } im[3] = {
        { "vibe_host_log", 2, 0, im_log }, { "vibe_host_request", 1, 0, im_request }, { "vibe_host_store", 5, 1, im_store } };
    flow *f = &W.f[k];
    wasmtime_linker_t *l = wasmtime_linker_new(W.eng);
    wasmtime_error_t *e = 0;
    wasm_trap_t *t = 0;
    wasmtime_extern_t x;
    char m[160];
    int i;
    f->k = k;
    f->store = wasmtime_store_new(W.eng, f, 0);
    f->cx = wasmtime_store_context(f->store);
    wasmtime_store_limiter(f->store, (int64_t)MAX_PAGES * PAGE, 65536, 1, 2, 1);
    for (i = 0; i < 3; i++) {
        wasm_functype_t *ty = ftype(im[i].np, im[i].nr);
        if (!e)
            e = wasmtime_linker_define_func(l, "env", 3, im[i].n, strlen(im[i].n), ty, im[i].f, f, 0);
        wasm_functype_delete(ty);
    }
    if (!e && W.shm) {
        x.kind = WASMTIME_EXTERN_SHAREDMEMORY;
        x.of.sharedmemory = W.shm;
        e = wasmtime_linker_define(l, f->cx, "env", 3, "memory", 6, &x);
    }
    if (!e) {
        from(0, 5);                                   /* (its start section runs in here: this thread's, whichever flow) */
        e = wasmtime_linker_instantiate(l, f->cx, W.mod, &f->inst, &t);
        till(0);
    }
    wasmtime_linker_delete(l);
    if (e || t) {
        err_text(e, t, m, sizeof m);
        snprintf(why, sizeof why, "%s", m);
        return -1;
    }
    for (i = 0; i < NFN; i++) {
        if (!wasmtime_instance_export_get(f->cx, &f->inst, FN[i].name, strlen(FN[i].name), &x)) {
            if (FN[i].need) {
                snprintf(why, sizeof why, "not a VIBE firmware: no %s", FN[i].name);
                return -1;
            }
            continue;
        }
        if (x.kind == WASMTIME_EXTERN_FUNC) {
            wasm_functype_t *ty = wasmtime_func_type(f->cx, &x.of.func);
            if (sig_ok(ty, FN[i].sig))
                f->fn[i] = x.of.func, f->has[i] = 1;
            wasm_functype_delete(ty);
        }
        wasmtime_extern_delete(&x);
        if (!f->has[i]) {
            snprintf(why, sizeof why, "%s is not what the SDK's is", FN[i].name);
            return -1;
        }
    }
    if (!W.shm) {
        if (!wasmtime_instance_export_get(f->cx, &f->inst, "memory", 6, &x) || x.kind != WASMTIME_EXTERN_MEMORY) {
            snprintf(why, sizeof why, "not a VIBE firmware: no memory");
            return -1;
        }
        W.mem = x.of.memory, W.memok = 1;
        mem_kept();
    }
    if (k) {                                          /* (its stack: they grow down, 16 bytes aligned) */
        wasmtime_val_t v = I32(W.sp0 + (uint32_t)k * STACK_PAGES * PAGE);
        if (!wasmtime_instance_export_get(f->cx, &f->inst, SP_NAME, strlen(SP_NAME), &x) || x.kind != WASMTIME_EXTERN_GLOBAL ||
            (e = wasmtime_global_set(f->cx, &x.of.global, &v))) {
            snprintf(why, sizeof why, "no stack for a second flow");
            return -1;
        }
    }
    return 0;
}
static uint8_t *slurp(const char *p, size_t *n, size_t max)
{
    FILE *f = fopen(p, "rb");
    struct stat st;
    uint8_t *b = 0;
    if (f && !fstat(fileno(f), &st) && S_ISREG(st.st_mode) && st.st_size > 0 && (uint64_t)st.st_size <= max && (b = malloc((size_t)st.st_size))) {
        *n = (size_t)st.st_size;
        if (fread(b, 1, *n, f) != *n)
            free(b), b = 0;
    }
    if (f)
        fclose(f);
    return b;
}
static int module_get(const uint8_t *b, size_t n, const char *hex, const char *cache)   /* compiled before, or now */
{
    char p[1100], q[1110], m[160];
    wasmtime_error_t *e;
    wasm_byte_vec_t v;
    double t0 = (double)now_ns() * 1e-9;
    FILE *f;
    snprintf(p, sizeof p, "%s/%s-%s.cwasm", cache, hex, WASMTIME_VERSION);
    if (!access(p, R_OK)) {
        e = wasmtime_module_deserialize_file(W.eng, p, &W.mod);   /* (Wasmtime checks its version, its settings, the processor) */
        if (!e)
            return 0;
        wasmtime_error_delete(e);
        W.mod = 0;
        unlink(p);
    }
    from(0, getenv("LNP_WASM_COMPILE") ? atof(getenv("LNP_WASM_COMPILE")) : COMPILE_S);   /* (the variable: tests) */
    e = wasmtime_module_new(W.eng, b, n, &W.mod);
    till(0);
    if (e) {
        err_text(e, 0, m, sizeof m);
        snprintf(why, sizeof why, "not compiled: %s", m);
        return -1;
    }
    fprintf(stderr, "fw-host: compiled in %.1f s\n", (double)now_ns() * 1e-9 - t0);
    if (!(e = wasmtime_module_serialize(W.mod, &v))) {
        snprintf(q, sizeof q, "%s~", p);              /* (a power cut: the old file, or none) */
        if (fw_host_room((int)v.size) && (f = fopen(q, "wb"))) {
            int ok = fwrite(v.data, 1, v.size, f) == v.size && !fflush(f) && !fsync(fileno(f));
            fclose(f);
            if (!ok || rename(q, p))
                unlink(q);
        }
        wasm_byte_vec_delete(&v);
    } else
        wasmtime_error_delete(e);
    return 0;
}
static void *worker_run(void *u)                      /* (the SDK's worker w: it loops inside until vibe_wasm_workers_stop) */
{
    int w = (int)(intptr_t)u;
    flow *f = &W.f[2 + w];
    wasmtime_val_t a = I32(w), r;
    wasm_trap_t *t = 0;
    wasmtime_error_t *e;
    struct sched_param p = { .sched_priority = 69 };
    pthread_setschedparam(pthread_self(), SCHED_FIFO, &p);
    e = wasmtime_func_call(f->cx, &f->fn[F_WORKER], &a, 1, &r, 1, &t);
    if (e || t) {
        char m[160];
        err_text(e, t, m, sizeof m);
        die("%s: %s", "a worker", m);
    }
    return 0;
}
/* What it may take of the memory, compiled and run: 768 MB or half the unit's; past that an allocation fails and only fw-host
 * ends. And if the kernel must end something, this one */
static void tamed(void)
{
    uint64_t all = (uint64_t)sysconf(_SC_PHYS_PAGES) * (uint64_t)sysconf(_SC_PAGESIZE), most = 768u << 20;
    struct rlimit r;
    FILE *f = fopen("/proc/self/oom_score_adj", "w");
    if (f)
        fputs("1000", f), fclose(f);
    if (all / 2 < most)
        most = all / 2;
    r.rlim_cur = r.rlim_max = most;
#ifndef __SANITIZE_THREAD__                           /* (a sanitizer's shadow memory is far past it) */
    setrlimit(RLIMIT_DATA, &r);
#else
    (void)r;
#endif
}
static int fw_open1(const char *path, const char *cache, int workers)
{
    const char *sl = getenv("LNP_WASM_SLOW");
    pthread_mutexattr_t ma;
    wasm_config_t *c = wasm_config_new();
    uint8_t *b, *q = 0;
    size_t n = 0, qn = 0;
    char hex[65];
    minfo m;
    int i;
    if (sl && atof(sl) >= 1.0)
        slow = atof(sl);
    if (!(b = slurp(path, &n, MAX_FILE))) {
        snprintf(why, sizeof why, "cannot read %.200s (16 MB at most)", path);
        return -1;
    }
    if (module_look(b, n, &m) || m.min > MAX_PAGES) {
        snprintf(why, sizeof why, "not a VIBE firmware's .wasm");
        free(b);
        return -1;
    }
    wasmtime_config_wasm_threads_set(c, true);
    wasmtime_config_shared_memory_set(c, true);
    wasmtime_config_wasm_memory64_set(c, false);
    wasmtime_config_wasm_multi_memory_set(c, false);
    wasmtime_config_max_wasm_stack_set(c, 512u << 10);
    wasmtime_config_strategy_set(c, WASMTIME_STRATEGY_CRANELIFT);
    wasmtime_config_cranelift_opt_level_set(c, WASMTIME_OPT_LEVEL_SPEED);
    wasmtime_config_parallel_compilation_set(c, true);
    tamed();
    W.eng = wasm_engine_new_with_config(c);
    if (pthread_create(&W.dog, 0, dog_run, 0)) {      /* (first of all: a module can hang while it is compiled or instantiated) */
        snprintf(why, sizeof why, "no thread for the watchdog");
        return -1;
    }
    pthread_mutexattr_init(&ma);
    pthread_mutexattr_setprotocol(&ma, PTHREAD_PRIO_INHERIT);
    pthread_mutex_init(&W.one, &ma);
    W.pages = m.min;
    if (m.shared) {
        uint32_t top = m.max > MAX_PAGES ? MAX_PAGES : m.max, want = m.min + (NFLOW - 1) * STACK_PAGES;
        wasm_memorytype_t *ty = 0;
        wasmtime_error_t *e;
        if (m.sp < 0 || want > top)
            m.sp = -1, want = m.min;                  /* (no stacks to give: one flow) */
        W.sp0 = m.min * PAGE;
        if (!(q = module_rewrite(b, n, &m, &qn)))
            return -1;
        e = wasmtime_memorytype_new(want, true, top, false, true, 16, &ty);
        if (!e)
            e = wasmtime_sharedmemory_new(W.eng, ty, &W.shm);
        if (ty)
            wasm_memorytype_delete(ty);
        if (e) {
            char t[160];
            err_text(e, 0, t, sizeof t);
            snprintf(why, sizeof why, "no memory for it: %s", t);
            return -1;
        }
    }
    sha256(b, n, hex);
    __atomic_store_n(&step, "compiling it", __ATOMIC_RELEASE);
    if (module_get(q ? q : b, q ? qn : n, hex, cache))
        return -1;
    __atomic_store_n(&step, "its start", __ATOMIC_RELEASE);
    if (flow_open(0))
        return -1;
    free(b), free(q);
    W.version = call(&W.f[0], F_VERSION, 0, 0, 5);
    W.par = 0;
    if (W.shm && m.sp >= 0 && W.f[0].has[F_FLOWS] && call(&W.f[0], F_FLOWS, 0, 0, 5) >= 2) {
        if (flow_open(1))
            return -1;
        W.par = 1;
    }
    W.io = (uint32_t)call(&W.f[0], F_IO, 0, 0, 5);
    W.mout = (uint32_t)call(&W.f[0], F_MOUT, 0, 0, 5);
    W.vtime = (uint32_t)call(&W.f[0], F_TIME, 0, 0, 5);
    W.sxbuf = (uint32_t)call(&W.f[0], F_SXBUF, 0, 0, 5);
    W.leds = (uint32_t)call(&W.f[0], F_LEDS, 0, 0, 5);
    W.labels = (uint32_t)call(&W.f[0], F_LABELS, 0, 0, 5);
    W.link = (uint32_t)call(&W.f[0], F_LINK, 0, 0, 5);
    if (DEAD())
        return -1;
    if (!at(W.io, (W.version >= 2 ? 4 : 3) * 4 * VIBE_MAX_BLOCK, 4)) {
        snprintf(why, sizeof why, "its sound buffers are not in its memory");
        return -1;
    }
    if (W.par && workers && W.f[0].has[F_WORKER]) {
        W.workers = call(&W.f[0], F_WORKERS, 0, 0, 5);
        W.workers = W.workers < 0 ? 0 : W.workers > NWORK ? NWORK : W.workers > workers ? workers : W.workers;
        for (i = 0; i < W.workers; i++)
            if (flow_open(2 + i))
                return -1;
    }
    return DEAD() ? -1 : 0;
}
int fw_open(const char *path, const char *cache, int workers)
{
    int r;
    __atomic_store_n(&W.opening, 1, __ATOMIC_RELEASE);
    r = fw_open1(path, cache, workers);
    __atomic_store_n(&step, 0, __ATOMIC_RELEASE);
    __atomic_store_n(&W.opening, 0, __ATOMIC_RELEASE);
    return r;
}
const char *fw_why(void) { return why; }
int fw_flows(void) { return W.par ? 2 : 1; }

/* ================================================================ the SDK's names, for lnp_linux.c ================= */
static float io[4 * VIBE_MAX_BLOCK];                  /* IN 1, L, R, IN 2: ours */
typedef struct { uint16_t frame; uint8_t st, d1, d2, len; } mmsg;
typedef struct { volatile uint32_t w, r, dropped, sysex_len; mmsg q[256]; uint8_t sysex[256]; } mout;
static mout mo;                                       /* the queue the host reads: the firmware's, checked */
static uint32_t mo_seen;                              /* the firmware's w up to which it is copied */
static int mo_sx;
static struct { uint32_t w[8]; } tm;
static uint8_t sx[4096];
static uint64_t home_t;                               /* HOME down since */
static int home_said, shift_dn;

int vibe_sdk_version(void) { return W.version; }
int vibe_wasm_flows(void) { return fw_flows(); }
float *vibe_wasm_io(void) { return io; }
void *vibe_wasm_time(void) { return &tm; }
uint8_t *vibe_wasm_sysex_buf(void) { return sx; }
static void mo_back(void)                             /* what the host has taken: the firmware's again */
{
    mout *g = at(W.mout, sizeof *g, 4);
    if (!g || mo.r != mo.w)
        return;
    if (mo_sx && !mo.sysex_len)
        __atomic_store_n(&g->sysex_len, 0, __ATOMIC_RELEASE), mo_sx = 0;
    if (g->r != mo_seen)
        __atomic_store_n(&g->r, mo_seen, __ATOMIC_RELEASE);
}
void *vibe_wasm_midi_out(void)
{
    mout *g = DEAD() ? 0 : at(W.mout, sizeof *g, 4);
    uint32_t w, n;
    if (!g)
        return &mo;
    mo_back();
    if (mo.r != mo.w)
        return &mo;
    w = __atomic_load_n(&g->w, __ATOMIC_ACQUIRE);
    n = w - mo_seen;
    if (n > 256)                                      /* (more than the queue holds: the newest) */
        mo_seen = w - 256;
    for (; mo_seen != w; mo_seen++) {
        mmsg m = g->q[mo_seen % 256u];
        if (m.st == 0xF0 && !m.len) {
            uint32_t k = __atomic_load_n(&g->sysex_len, __ATOMIC_ACQUIRE);
            if (mo_sx || k < 2 || k > 256)
                continue;
            memcpy(mo.sysex, g->sysex, k);
            if (mo.sysex[0] != 0xF0 || mo.sysex[k - 1] != 0xF7)
                k = 0;
            mo_sx = 1;
            if (!(mo.sysex_len = k))
                continue;
        } else if (m.st < 0x80 || m.st == 0xF0 || m.st == 0xF7 || m.len < 1 || m.len > 3 || m.d1 > 127 || m.d2 > 127)
            continue;
        mo.q[mo.w % 256u] = m;
        mo.w = mo.w + 1u;
    }
    return &mo;
}
void fw_look(vc_look *k)                              /* its lights, labels, page and knobs, as after its last picture */
{
    static const vc_look none;
    const size_t nl = offsetof(vc_look, label), nk = sizeof *k - offsetof(vc_look, page);
    const void *p;
    int i;
    *k = none;
    if (DEAD())
        return;
    if ((p = at(W.leds, nl, 4)))
        memcpy(k, p, nl);
    if ((p = at(W.labels, sizeof k->label, 1)))
        memcpy(k->label, p, sizeof k->label);
    if ((p = at(W.link, 4 + nk, 4)))
        memcpy(k->page, (const uint8_t *)p + 4, nk);
    for (i = 0; i < VB_COUNT; i++)
        k->label[i][7] = 0;
    for (i = 0; i < VE_COUNT; i++)
        k->name[i][11] = k->value[i][11] = 0;
    k->page[19] = 0;
}
void vibe_wasm_init(float sr)
{
    wasmtime_val_t a = F32(sr);
    int i;
    call(&W.f[0], F_INIT, &a, 1, 20);
    for (i = 0; i < W.workers && !DEAD(); i++)
        if (pthread_create(&W.wt[i], 0, worker_run, (void *)(intptr_t)i))
            break;
}
static void ev(int type, int id, int down, float value, int midi)
{
    wasmtime_val_t a[5] = { I32(type), I32(id), I32(down), F32(value), I32(midi) };
    mo_back();
    call(&W.f[0], F_EVENT, a, 5, 3);
}
void vibe_wasm_event(int type, int id, int down, float value, int midi)
{
    if (type == VIBE_EV_BUTTON && id == VB_SHIFT)
        shift_dn = down;
    if (type == VIBE_EV_BUTTON && id == VB_HOME) {    /* (HARDWARE.md: HOME held 1 s, SHIFT + HOME: the host's) */
        if (down && shift_dn) {
            vibe_host_request(VIBE_REQ_FIRMWARE_MENU);
            return;
        }
        home_t = down ? now_ns() : 0;
        home_said = 0;
    }
    ev(type, id, down, value, midi);
}
void vibe_wasm_sysex_in(int n)
{
    wasmtime_val_t a = I32(n);
    void *d = n >= 2 && n <= (int)sizeof sx ? at(W.sxbuf, sizeof sx, 1) : 0;
    if (!d || DEAD())
        return;
    mo_back();
    memcpy(d, sx, (size_t)n);
    call(&W.f[0], F_SXIN, &a, 1, 3);
}
uint16_t *vibe_wasm_draw(void)
{
    static uint16_t last[VIBE_SCREEN_W * VIBE_SCREEN_H];
    uint16_t *p;
    if (home_t && !home_said && now_ns() - home_t > 1000000000ull)
        home_said = 1, vibe_host_request(VIBE_REQ_FIRMWARE_MENU);
    if (DEAD())
        return last;
    p = at((uint32_t)call(&W.f[0], F_DRAW, 0, 0, 3), sizeof last, 2);
    if (p)
        memcpy(last, p, sizeof last);
    else if (!DEAD())
        die("%s: %s", "vibe_wasm_draw", "its picture is not in its memory");
    return last;
}
void vibe_wasm_audio(int frames, int has_input)
{
    static float end[2];                              /* the last sample: what a stop fades from */
    static int faded;
    wasmtime_val_t a[2] = { I32(frames), I32(has_input) };
    float *l = io + VIBE_MAX_BLOCK, *r = io + 2 * VIBE_MAX_BLOCK, *g;
    int i;
    if (!DEAD() && frames > 0 && frames <= VIBE_MAX_BLOCK && (g = at(W.io, 3 * 4 * VIBE_MAX_BLOCK, 4))) {
        void *t = at(W.vtime, sizeof tm, 4);
        if (t)
            memcpy(t, &tm, sizeof tm);
        if (has_input & 1)
            memcpy(g, io, (size_t)frames * 4);
        if (W.version < 2)
            has_input &= 1;
        else if (has_input & 2)
            memcpy(g + 3 * VIBE_MAX_BLOCK, io + 3 * VIBE_MAX_BLOCK, (size_t)frames * 4);
        a[1].of.i32 = has_input;
        call(&W.f[W.par ? 1 : 0], F_AUDIO, a, 2, 0.5);
        if (!DEAD() && (g = at(W.io, 3 * 4 * VIBE_MAX_BLOCK, 4))) {
            for (i = 0; i < 2 * VIBE_MAX_BLOCK; i++) {
                float v = g[VIBE_MAX_BLOCK + i];
                uint32_t u;
                memcpy(&u, &v, 4);                    /* (by its bits: -ffast-math takes isfinite away) */
                l[i] = (u & 0x7F800000u) == 0x7F800000u ? 0.0f : v;
            }
            end[0] = l[frames - 1], end[1] = r[frames - 1];
            return;
        }
    }
    for (i = 0; i < frames && i < VIBE_MAX_BLOCK; i++) {
        float k = faded ? 0.0f : 1.0f - (float)(i + 1) / (float)frames;
        l[i] = end[0] * k, r[i] = end[1] * k;
    }
    faded = 1;
}
int fw_close(void)                                    /* the workers back, 1 s at most. 0; -1: one does not come, end without it */
{
    struct timespec t;
    int i;
    if (!W.workers || DEAD())
        return 0;
    call(&W.f[0], F_WSTOP, 0, 0, 1);
    clock_gettime(CLOCK_REALTIME, &t);
    t.tv_sec += (time_t)(slow < 60 ? slow : 60);
    for (i = 0; i < W.workers; i++)
        if (W.wt[i] && pthread_timedjoin_np(W.wt[i], 0, &t))
            return -1;
    return 0;
}
