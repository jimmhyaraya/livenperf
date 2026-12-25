/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* What more than one of the shared engines uses. See README.md: the host includes this once, after its dsp code
 * (clamp, mulq15, mulq16, softclip, osc_*, pitch_inc, cents_inc, SVF_G, ENV_LIN, ENV_EXP ...), before the engines. */
#ifndef JE_COMMON_H
#define JE_COMMON_H
#ifndef JE_OLD_LAW               /* 1: the host keeps the laws of before for the sounds saved with them (the J Edition); */
#define JE_OLD_LAW 0             /* 0: not built (LIVEnPERF: it converts its old sounds, engine_t.from25) */
#endif
/* the pitch a filter follows: the key's, or where GLIDE has it now (one control voltage drives both) */
static inline int32_t je_key16(const track_t *t, const voice_t *v) { return t->p[P_GLIDE] ? v->pitch_cur : v->pitch16; }
/* a cutoff knob's glide, per voice (q8 in an engine state slot, JE_CGL a block: a CC's jump of the whole range takes about
 * 90 ms): stepped, at a high resonance, it rang the filter, a click. A fresh note starts at the knob */
#define JE_CGL 256
static inline int32_t je_cut_glide(int32_t *st, int32_t knob)
{
    int32_t c = *st + clamp((knob << 8) - *st, -JE_CGL, JE_CGL);
    *st = c;
    return c;
}
#endif
