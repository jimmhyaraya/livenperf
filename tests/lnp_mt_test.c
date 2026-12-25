/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.0: the core with its AUDIO side and its MAIN side on two threads (lnp_mt.h, LNP_MT 1), under
 * ThreadSanitizer, as a port whose flows run in parallel (the VIBE host, lnp-host on the Orange Pi).
 *   audio thread  blocks of mix_block with MIDI in before them (notes, CC, program changes, clock), the device ms
 *   main thread   random panel use (buttons, knobs, keys), the editor's SysEx, ui_input, ui_leds, ui_draw, lnp_poll,
 *                 the autosave: each step under the lock, as lnp_mt.h asks a port
 * Built with -fsanitize=thread: any race between the two is a report (TSAN_OPTIONS=halt_on_error=1 exitcode=66 in
 * run_tests.sh). Also prints the longest time the main side held the lock (what the audio may wait).
 * -DNOLOCK: the same without the lock, to show the test sees the races (run_tests.sh expects it to fail). */
#define LNP_ATUN 1
#define LNP_MT 1
#ifdef NOLOCK
#define LNP_MT_LOCK() ((void)0)
#define LNP_MT_UNLOCK() ((void)0)
#endif
#include <stdint.h>
#include <stdio.h>
#include <pthread.h>
#include <time.h>
#include "editor_host.c"
#include "lnp_mt.h"

static uint32_t rs = 0x2545F491u;
static uint32_t rn(uint32_t n) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return n ? rs % n : 0u; }
static uint32_t ra = 0x9E3779B9u;                        /* (the audio thread's own) */
static uint32_t rna(uint32_t n) { ra ^= ra << 13; ra ^= ra >> 17; ra ^= ra << 5; return n ? ra % n : 0u; }
static int run_for_ms = 3000, stop;

static uint64_t mt_ns(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000000u + (uint64_t)t.tv_nsec;
}

static uint32_t blocks;
static void *audio(void *arg)
{
    static int32_t o[CTL * 2];
    (void)arg;
    while (!__atomic_load_n(&stop, __ATOMIC_RELAXED)) {
        LNP_MT_LOCK();
        {
            uint32_t k = rna(4);                        /* MIDI in before the block, as a port's queue drains */
            while (k--) {
                uint32_t m = rna(10), n = 36u + rna(48), ch = rna(16);
                uint32_t st = m < 4u ? 0x90u : m < 7u ? 0x80u : m == 7u ? 0xB0u : m == 8u ? 0xC0u : 0xF8u;
                uint32_t cin = st == 0xF8u ? 0x0Fu : st >> 4;
                if (st != 0xF8u)
                    st |= ch;
                midi_in_event(cin | st << 8 | (st == 0xB0u ? 1u + rna(119) : n) << 16 | (1u + rna(126)) << 24);
            }
        }
        mix_block(o, CTL);
        blocks++;
        if (blocks % 3u == 0u)                          /* (the device ms: ~2.9 ms a block at 44.1 kHz) */
            fm1_ms += 3;
        LNP_MT_UNLOCK();
    }
    return 0;
}

static uint64_t held_max, held_sum, steps;
static void timed(void (*f)(void))
{
    uint64_t t0;
    LNP_MT_LOCK();
    t0 = mt_ns();
    f();
    t0 = mt_ns() - t0;
    LNP_MT_UNLOCK();
    held_max = t0 > held_max ? t0 : held_max, held_sum += t0, steps++;
}
static uint32_t held;
static void inputs(void)                                 /* random panel use (as tests/editor_fuzz.c ui_rand) */
{
    if (rn(6) == 0) {
        uint32_t bt = rn(NB);
        edges_btn |= 1u << panel.btn[bt];
        if (bt != B_HOME && rn(3) == 0)
            held ^= 1u << panel.btn[bt];
    }
    if (rn(30) == 0)
        held = 0;
    fm1_in.buttons = held & ~(1u << panel.btn[B_HOME]);
    if (rn(3) == 0)
        encs[rn(7)] += (int32_t)rn(5) - 2;
    fm1_in.notes = rn(8) == 0 ? (1u << rn(27)) : (rn(3) ? fm1_in.notes : 0);
    if (ui.menu && rn(4))
        ui.menu = 0, ui.force = 1;
}
static void s_ui_input(void) { ui_input(); }
static void s_ui_leds(void) { ui_leds(); }
static void s_ui_draw(void) { ui_draw(); }
static void s_lnp_poll(void) { lnp_poll(); }
static void s_ed(void) { ed_service(); }
static void s_save(void) { if (!lnp_show) { autosave_tick(); sections_flush(); } }

int main(int argc, char **argv)
{
    pthread_t a;
    uint64_t t_end;
    if (argc > 1)
        run_for_ms = atoi(argv[1]);
    harness_init();
    ui_frame();                                          /* (booted, one frame on this thread) */
    pthread_create(&a, 0, audio, 0);
    t_end = mt_ns() + (uint64_t)run_for_ms * 1000000u;
    while (mt_ns() < t_end) {
        timed(inputs);
        timed(s_ed);
        timed(s_ui_input);
        timed(s_ui_leds);
        timed(s_ui_draw);
        timed(s_save);
        timed(s_lnp_poll);
        if (rn(50) == 0) {                               /* now and then a screen drawn whole */
            LNP_MT_LOCK();
            ui.force = 1;
            LNP_MT_UNLOCK();
        }
    }
    __atomic_store_n(&stop, 1, __ATOMIC_RELAXED);
    pthread_join(a, 0);
#if defined(__SANITIZE_THREAD__)
#define UNDER " under TSan (several times slower than a plain build)"
#else
#define UNDER ""
#endif
    printf("lnp_mt: ok (%u audio blocks, %llu main steps; the main side held the lock %.3f ms at most, %.4f ms on "
           "average%s)\n", blocks, (unsigned long long)steps, (double)held_max / 1e6,
           steps ? (double)held_sum / (double)steps / 1e6 : 0.0, UNDER);
    return 0;
}
