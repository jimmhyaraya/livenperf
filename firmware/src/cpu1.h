/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Andre Rezemini (the SLOOP dualcore branch, github.com/andrerezemini/sloop-lab) */
/* The second core as the render sees it: one job at a time.
 *   cpu1_run(fn, arg)  hands a job over: 1 = core 1 took it, 0 = run it yourself (no second core, or held)
 *   cpu1_wait()        0 = the job is done; -1 = core 1 did not finish in time: it is held from now on and
 *                      the caller runs the job itself, once
 *   cpu1_on()          1 while core 1 runs and answers
 *   cpu1_mark()        core 1, inside a job: its first part is done (LIVEnPERF 2.7, the voices lent: voice.c cv_go)
 *   cpu1_wait_mark()   core 0 waits for that; -1 as cpu1_wait's (then no cpu1_wait: nothing runs any more)
 * Between run and wait the caller must not touch what the job reads or writes. The firmware defines these
 * in cpu1.c over hal/fm1_cpu1.h; the host tests in tests/cpu1_host.c (inline, or a POSIX thread with
 * CORES=2, with random delays and a lost job on request), so the same render code is proven on the Mac. */
#pragma once
typedef void (*cpu1_job_t)(uint32_t);
static int cpu1_run(cpu1_job_t fn, uint32_t arg);
static int cpu1_wait(void);
static int cpu1_on(void);
static void cpu1_mark(void);
static int cpu1_wait_mark(void);
/* the render units core 1 gets (fx.c units_split): -1 the firmware's share (the last part and the drums), else a
 * mask of them, bit k = synth part k, bit NPART = the drums; 0 = none (the menu's 2ND CORE OFF, the tests:
 * CPU1_UNITS=mask in the host double). Whatever the value, the output is the same, bit for bit */
static int32_t cpu1_units = -1;
/* LIVEnPERF 2.7: of the part shared out (voice.c cv_go), the voices core 1 renders: -1 the plan's (fx.c cv_plan), else at
 * most so many (the tests: CPU1_LEND in the host double); 0 none. The same output too */
static int32_t cv_set = -1;
/* what comes after the mix (fx.c fx_here): -1 the firmware's choice; the tests: 0 core 0, 1 core 1, 2 by turns
 * (CPU1_POST in the host double). The same output */
static int8_t fx_side = -1;
/* a 24 MHz tick counter for the load figures (fx.c cpu1_load_half): the device's TIMER4, readable by both
 * cores; the host double's is 0 (its figures mean nothing) */
#define CPU1_TICKS_PER_US 24u
static uint32_t cpu1_ticks(void);

/* LIVEnPERF (a measuring build, LNP_PROF=1, never a release): what each function costs, in ticks (24 a us): its sum,
 * its longest and its count since STATS_CLR, after STATS' own values (lnp_stats.c), three a counter in this order.
 * Off: nothing of it is compiled. Two clock reads a counter: its figures share out the block, they are not 2.6.2's */
#ifndef LNP_PROF
#define LNP_PROF 0
#endif
#ifndef LNP_SWITCH
#define LNP_SWITCH 0
#endif
enum { PF_EVENTS, PF_UNITS0, PF_WAIT, PF_BUSES, PF_DUST, PF_PUNCH, PF_TAIL, PF_BLOCK, PF_CLICK, PF_DRUMS,
       PF_T5_IN, PF_T5_HALF, PF_UAC, PF_USB, PF_UART, PF_T5_OUT, PF_LEDS, PF_PADS, PF_DRAW, PF_INPUT,
       PF_TAP,                                           /* (the USB audio's copy of a block, usb.c uac_tap) */
       PF_EV_HEAD, PF_EV_SEQ,                            /* (inside PF_EVENTS, seq.c events_block: up to the tracks' loop
                                                          * (the transport, the grid, the clocks); the four seq_tick) */
       PF_N };
/* the USB audio's two switches of a measuring build (STATS_CLR's byte, lnp_stats.c; 0 at power on, never stored): with
 * each on, the same recording costs what is left, so the difference is that piece's cost. The recording itself is
 * then of no use: NONEST loses the packets due while a half renders, NOTAP sends what the ring held before */
#define LNP_PF_SW_NONEST 1u                              /* (uac_service not nested in the render: after it, usb_poll) */
#define LNP_PF_SW_NOTAP 2u                               /* (uac_tap moves the ring's index without copying the block) */
/* the 2.7's savings, each off by its bit in the same build (so the code's place does not change with it; the same sound) */
#define LNP_PF_SW_FX0 4u                                 /* (fx.c: the buses on core 0) */
#define LNP_PF_SW_TAIL 8u                                /* (fx.c: DUST, PUNCH and the master on core 0, after the wait; it was
                                                          * PUNCH's idle recorder, measured) */
#define LNP_PF_SW_EV 16u                                 /* (seq.c: the tracks' clock worked out every block) */
#define LNP_PF_SW_CV 32u                                 /* (fx.c cv_plan: a part's voices all on one core) */
#define LNP_PF_SW_LEAN 64u                               /* (fx.c fx_here: what comes after the mix always core 1's) */
/* LNP_SWITCH=1 (a measuring build, never a release): the switches alone, no counter: the same image on and off */
#if LNP_PROF || LNP_SWITCH
static uint8_t lnp_pf_sw;
#else
#define lnp_pf_sw 0u
#endif
#if LNP_SWITCH
static uint32_t fx_here_n;                               /* blocks since STATS_CLR whose rest after the mix core 0 took (fx_here) */
#endif
#if LNP_PROF
static struct { uint32_t sum, max, n; } lnp_pf[PF_N];
#define PF_T(x) uint32_t x = cpu1_ticks()
#define PF_ADD(id, t0) do { uint32_t pf_dt_ = cpu1_ticks() - (t0); lnp_pf[id].sum += pf_dt_, lnp_pf[id].n++; \
                            if (pf_dt_ > lnp_pf[id].max) lnp_pf[id].max = pf_dt_; } while (0)
#define PF_VAL(id, d) do { uint32_t pf_dt_ = (d); lnp_pf[id].sum += pf_dt_, lnp_pf[id].n++; \
                           if (pf_dt_ > lnp_pf[id].max) lnp_pf[id].max = pf_dt_; } while (0)
#else
#define PF_T(x) do { } while (0)
#define PF_ADD(id, t0) do { } while (0)
#define PF_VAL(id, d) do { } while (0)
#endif
