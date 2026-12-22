/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* The HQ sound (Jim 2026-12-22: the VIBE and the Linux box alike; a switch back to the original). LNP_HQ 1 (those two
 * targets) builds the better blocks of lib/stagedsp in, called from here; lnp_hq, live, picks them. LNP_HQ 0 (the FM-1,
 * the SMK-37): nothing of this file but empty macros, the same code and size. With lnp_hq 0 the output is the
 * original's, sample by sample. A move of the switch fades over HQ_XF blocks with both rendered, notes held on. */
#ifndef LNP_HQ
#define LNP_HQ 0
#endif
#if LNP_HQ
#include "../../lib/stagedsp/stagedsp.h"
static volatile uint8_t lnp_hq;                         /* 0 the original, 1 HQ (each block's bit below) */
static volatile uint8_t lnp_hq_mask = 0xFF;             /* the blocks HQ uses (tests, listening pages) */
static uint8_t hq_now;                                  /* the audio's own: what this block uses, read once (HQ_BLOCK) */
enum { HQB_LADDER = 1, HQB_REVERB = 2, HQB_AMP = 4 };
#define HQ_XF_LOG2 4u
#define HQ_XF (1u << HQ_XF_LOG2)                        /* blocks: 11.6 ms */
static inline int hq_want(uint32_t b) { return hq_now & b; }
#define HQ_BLOCK() (hq_now = __atomic_load_n(&lnp_hq, __ATOMIC_RELAXED) ? lnp_hq_mask : 0u)
#define HQ_SET(v) __atomic_store_n(&lnp_hq, (uint8_t)(v), __ATOMIC_RELAXED)
#else
#define HQ_BLOCK() ((void)0)
#endif
