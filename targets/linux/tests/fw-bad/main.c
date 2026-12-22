/* SPDX-License-Identifier: GPL-3.0-only
 * A firmware that misbehaves on purpose (tests/fw.sh): program change N on channel 1 does the N-th thing below. */
#include "vibe.h"
#include "vibe_gfx.h"
#ifndef ONE_FLOW
VIBE_PARALLEL_AUDIO;
#endif
__attribute__((import_module("env"), import_name("vibe_host_store"))) int raw_store(int op, const char *n, int nl, void *d, int l);
__attribute__((import_module("env"), import_name("vibe_host_log"))) void raw_log(const char *s, int l);
void *vibe_wasm_midi_out(void);
static volatile int in_audio, in_draw, nan_on, sum;
static float ph;
#ifdef WORKER                                                     /* (make.py puts it in vibe_wasm_worker's place) */
VIBE_JOBS(2)
void vibe_on_job(int k, int frames) { (void)k; (void)frames; }
__attribute__((export_name("evil_worker"))) int evil_worker(int w) { for (;;) sum += w; }
#endif
__attribute__((export_name("evil"))) void evil(void) { for (;;) sum++; }   /* (make.py puts it in the start section) */
static uint8_t big[1 << 20];
static int deep(volatile int *p, int n) { volatile int a[64]; a[n & 63] = n + *p; return n == 0x7FFFFFFF ? 0 : deep(a, n + 1) + a[(n + 1) & 63]; }
static void bad(int k)
{
    volatile int *p;
    if (k == 1) p = (volatile int *)0xFFFFFFF0u, *p = 1;          /* outside its memory */
    else if (k == 2) { for (;;) sum++; }                          /* a loop with no end */
    else if (k == 3) sum = deep(&sum, 0);                         /* no stack left */
    else if (k == 4) __builtin_trap();
    else if (k == 5) { volatile int z = 0; sum = 7 / z; }
}
static void say(const char *t, int v) { char b[64]; int n = 0; while (t[n]) b[n] = t[n], n++; vg_itoa(v, b + n); vibe_log(b); }
void vibe_on_init(float sr) { (void)sr; vibe_store_write("keep.txt", "first", 5); vibe_log("fw-bad ready"); }
void vibe_on_event(const vibe_event *e)
{
    int k = e->type == VIBE_EV_MIDI && (e->midi[0] & 0xF0) == 0xC0 ? e->midi[1] : -1, i;
    if (k < 0) return;
    if (k < 10) bad(k);
    else if (k < 20) in_audio = k - 10;
    else if (k < 30) in_draw = k - 20;
    else if (k == 30) nan_on = 1;
    else if (k == 31) {                                           /* the host's functions with what the SDK would not let through */
        static char up[] = "../../escaped.txt", ab[] = "/tmp/fw-escaped.txt", nul[] = "a\0/../b", dot[] = ".hidden";
        char *w = (char *)(__builtin_wasm_memory_size(0) * 65536u - 4u);
        int ok = 0;
        ok |= (raw_store(1, up, sizeof up - 1, big, 4) >= 0) << 0;
        raw_store(1, ab, sizeof ab - 1, big, 4);   /* (lands in its own folder: fw.sh looks) */
        ok |= (raw_store(1, nul, 7, big, 4) >= 0) << 2;
        ok |= (raw_store(1, dot, sizeof dot - 1, big, 4) >= 0) << 3;
        ok |= (raw_store(1, "x", -5, big, 4) >= 0) << 4;
        ok |= (raw_store(1, "x", 1, big, -1) >= 0) << 5;
        ok |= (raw_store(1, "x", 1, w, 64) >= 0) << 6;                   /* over the end */
        ok |= (raw_store(1, (const char *)0xFFFFFF00u, 100, big, 4) >= 0) << 7;
        ok |= (raw_store(0, "keep.txt", 8, (void *)0xFFFFFFF0u, 0x7FFFFFFF) >= 0) << 8;
        ok |= (raw_store(5, "keep.txt", 8, big, 2) >= 0) << 9;
        ok |= (raw_store(8, "card/../store", 13, big, 16) >= 0) << 10;
        ok |= (raw_store(8, "card/link/hostname", 18, big, 16) >= 0) << 11;
        ok |= (raw_store(9, "card/link/passwd", 16, big, 64) >= 0) << 12;
        ok |= (raw_store(11, 0, 99, big, 64) >= 0) << 13;
        ok |= (raw_store(12, 0, -3, 0, 1) >= 0) << 14;
        ok |= (raw_store(-1, "x", 1, big, 4) >= 0) << 15;
        ok |= (raw_store(99, "x", 1, big, 4) >= 0) << 16;
        for (i = 0; i < 19; i++) raw_store(i, w, 0x7FFFFFFF, w, 0x7FFFFFFF);
        raw_log((const char *)0xFFFFFFF0u, 400); raw_log(w, -1);
        say("let through: ", ok);
    } else if (k == 32) {                                         /* fills the card */
        char n[8] = "f000"; int w = 0;
        for (i = 0; i < 200; i++) { n[1] = (char)('0' + i / 100); n[2] = (char)('0' + i / 10 % 10); n[3] = (char)('0' + i % 10); w += vibe_store_write(n, big, sizeof big) >= 0; }
        say("MB taken: ", w);
    } else if (k == 33) { for (i = 0; i < 100000; i++) vibe_log("flood"); }
    else if (k == 34) { int n = 0; while (n < 5000 && __builtin_wasm_memory_grow(0, 16) != (unsigned long)-1) n++; say("MB grown: ", n); }
    else if (k == 35) { uint32_t *q = (uint32_t *)vibe_wasm_midi_out(); q[0] = 0x90000000u; q[1] = 5; q[3] = 0xFFFFFFFFu; }
    else if (k == 36) vibe_store_write("keep.txt", "second", 6), bad(2);
    else if (k == 38) {                                           /* empty files, a thousand */
        char n[8] = "g00000"; int w = 0;
        for (i = 0; i < 1000; i++) { int j = i, d; for (d = 5; d > 0; d--) n[d] = (char)('0' + j % 10), j /= 10; w += raw_store(1, n, 6, big, 0) >= 0; }
        say("files made: ", w);
    } else if (k == 37) vibe_request(VIBE_REQ_FIRMWARE_MENU);
}
void vibe_on_audio(const float *in, float *l, float *r, int frames)
{
    (void)in;
    if (in_audio) bad(in_audio);
    for (int i = 0; i < frames; i++) { ph += 0.01f; if (ph > 1) ph -= 1; l[i] = r[i] = nan_on ? 0.0f / (float)(nan_on - 1) : ph - 0.5f; }
}
void vibe_on_draw(uint16_t *fb) { (void)fb; if (in_draw) bad(in_draw); vg_clear(0x203040); vg_text("FW-BAD", 240, 150, VG_BOLD, 0xFFFFFF, VG_CENTER); }
