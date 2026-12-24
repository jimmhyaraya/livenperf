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
/* a cutoff knob's glide, per voice (q8 in an engine state slot): stepped, at a high resonance, it rang the filter, a click,
 * and a knob turned slowly was heard as a staircase, a semitone a step (JJ). So a step of the knob is a ramp of ~37 ms
 * (JE_CGL_MIN a block), and a jump goes a 32nd of what is left every block: most of the whole range in ~50 ms, no later
 * than the 90 ms it took. A fresh note starts at the knob */
#define JE_CGL 256                   /* (a block's most for the glides that are not a cutoff knob's: je_c80.c HPF) */
#define JE_CGL_MIN 5
static inline int32_t je_cut_glide(int32_t *st, int32_t knob)
{
    int32_t d = (knob << 8) - *st, r = (d < 0 ? -d : d) >> 5, c;
    if (r < JE_CGL_MIN)
        r = JE_CGL_MIN;
    c = *st + clamp(d, -r, r);
    *st = c;
    return c;
}
#endif
