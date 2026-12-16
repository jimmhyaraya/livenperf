/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF 2.0: the core on a platform whose AUDIO side and MAIN side run in parallel (two threads on two cores: the
 * VIBE host, lnp-host on the Orange Pi). On the FM-1 and the SMK-37 the audio is an interrupt: it stops the main loop
 * and never runs beside it, and the core's shared state (voices, tracks, the song, LEDs, the screen) is written by
 * both sides on that assumption. ThreadSanitizer on lnp-host (16-dic) shows it: 171 races between the two threads.
 * Making each of those fields atomic is neither possible nor safe; the core instead keeps the FM-1's rule, "the two
 * sides never run at the same time", with one lock:
 *
 *   AUDIO side  LNP_MT_LOCK() ... LNP_MT_UNLOCK() around each block it renders, with the MIDI it applies before it
 *               (midi_in_event, mix_block, the device milliseconds)
 *   MAIN side   LNP_MT_LOCK() ... LNP_MT_UNLOCK() around each step that reads or writes the core (inputs, ui_input,
 *               ui_draw, lnp_poll, ed_service, the autosave; a port's own controls and the native pages that read
 *               the core); never around a wait for the audio (the audio could not run)
 *
 * The lock is held for one step at a time, so the audio waits at most one main step (ui_draw is the longest: measured
 * by tests/lnp_mt_test.c). A port with the steps short enough for its buffer needs nothing more.
 *
 * The lock is NOT reentrant: taking it twice on one thread hangs (the mutex) or spins forever (the spin lock). Take it
 * at the outermost entry only. A host may call an entry from inside another (the VIBE SDK re-sends vibe_on_event from
 * an event: FOCUS, keyboard notes; web_sysex runs inside an event): keep a depth count on the main side and lock only
 * when it goes 0 -> 1 (the VIBE port does, livenperf.c 8779c93). Copy what the native pages draw from (lnp_view)
 * under the lock, and draw outside it.
 *
 * LNP_MT 0 (the FM-1, the SMK-37, the emulator, the host tests): both macros are empty; nothing changes.
 * LNP_MT 1, Linux (lnp-host): a pthread mutex with priority inheritance (a spin lock there, with the audio at
 * real-time priority and both threads on one core, would never let the main thread finish). Anywhere else (wasm32, the
 * VIBE host; LNP_MT_SPIN on Linux too): a spin lock on __atomic (gcc, clang, zig cc with -matomics). A port may give
 * its own instead, defining LNP_MT_LOCK and LNP_MT_UNLOCK before this file.
 * Only the ports include this file (the core's own sources do not), so the FM-1's and the SMK's builds are the same. */
#ifndef LNP_MT_H
#define LNP_MT_H
#ifndef LNP_MT
#define LNP_MT 0
#endif
#if LNP_MT
#if !defined(LNP_MT_LOCK) && defined(__linux__) && !defined(__wasm__) && !defined(LNP_MT_SPIN)
/* Linux (lnp-host): a pthread mutex with priority inheritance. The audio thread at SCHED_FIFO waiting for it lifts the
 * main thread to its priority until it unlocks: right also with both threads on one core (--cpu) */
#include <pthread.h>
static pthread_mutex_t lnp_mt_mx;
static pthread_once_t lnp_mt_once = PTHREAD_ONCE_INIT;
static void lnp_mt_init(void)
{
    pthread_mutexattr_t a;
    pthread_mutexattr_init(&a);
    pthread_mutexattr_setprotocol(&a, PTHREAD_PRIO_INHERIT);
    pthread_mutex_init(&lnp_mt_mx, &a);
    pthread_mutexattr_destroy(&a);
}
static inline void lnp_mt_lock(void)
{
    pthread_once(&lnp_mt_once, lnp_mt_init);
    pthread_mutex_lock(&lnp_mt_mx);
}
static inline void lnp_mt_unlock(void) { pthread_mutex_unlock(&lnp_mt_mx); }
#define LNP_MT_LOCK() lnp_mt_lock()
#define LNP_MT_UNLOCK() lnp_mt_unlock()
#endif
#ifndef LNP_MT_LOCK                                     /* anywhere else (wasm32: the VIBE host): a spin lock */
#if defined(__x86_64__) || defined(__i386__)
#define LNP_MT_RELAX() __builtin_ia32_pause()
#elif defined(__clang__) && (defined(__aarch64__) || defined(__arm__))
#define LNP_MT_RELAX() __builtin_arm_yield()    /* no inline asm outside hal/ */
#else
#define LNP_MT_RELAX() ((void)0)
#endif
static int lnp_mt_word;                                 /* 0 free, 1 held */
static inline void lnp_mt_lock(void)
{
    while (__atomic_exchange_n(&lnp_mt_word, 1, __ATOMIC_ACQUIRE))
        while (__atomic_load_n(&lnp_mt_word, __ATOMIC_RELAXED))
            LNP_MT_RELAX();
}
static inline void lnp_mt_unlock(void)
{
    __atomic_store_n(&lnp_mt_word, 0, __ATOMIC_RELEASE);
}
#define LNP_MT_LOCK() lnp_mt_lock()
#define LNP_MT_UNLOCK() lnp_mt_unlock()
#endif
#else
#define LNP_MT_LOCK() ((void)0)
#define LNP_MT_UNLOCK() ((void)0)
#endif
#endif
