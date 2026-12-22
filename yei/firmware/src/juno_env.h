/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya (LIVEnPERF Yei Edition)
 * Derived from Ultramaster KR-106 (GPL-3.0), Copyright (C) Karl LaRocca, David Mansfield
 * J-106, the Juno-106's envelope and LFO as its voice CPU makes them (the KR-106's KR106ADSR.h, KR106LFO.h: the
 * firmware's arithmetic, its loop measured on hardware): both move once a loop, every 4.23 ms, in integers, and the
 * analog side smooths the steps (an RC of 0.69 ms). ATK, DEC, REL, LFO RATE and DELAY are the sliders' own positions
 * (0..127), so their travel is the original's: attack 1 ms .. 3.3 s, a straight line; decay and release a multiply a
 * loop, cut to whole numbers (a long tail ends sooner than an exponential's); LFO 0.04 .. 30 Hz; DELAY a silence, then
 * a ramp.
 * For the Juno-106's patches (A / B) from Yei 0.6.4 on: P_ED_FX 2. What was saved before (P_ED_FX 0) and the Juno-60's
 * (C / D, 1) keep Felucca's envelope and LFO, their values being times; so do ENV SYNC and LFO SYNC */
#ifndef JUNO_ENV_H
#define JUNO_ENV_H
#include "juno_env_tables.h"          /* JENV_ATK, JENV_DR, JLFO_PASS, JLFO_RAMP, JENV_K, JENV_STEP (tools/jr106/gen_env.py) */

typedef struct {
    uint32_t acc;                     /* the loop's phase */
    uint32_t hold, ramp;              /* the LFO's DELAY: the silence's count, then the ramp's */
    int32_t lfo, pwm;                 /* the LFO after its RC (track_t.lfo_val's), and after PWM's slower one; Q15 << 8 */
    uint16_t k0, k1;                  /* the RC's share in this block, before and after the loop's step */
    uint8_t tick;                     /* the loop's step falls in this block */
} juno_loop_t;
static juno_loop_t juno_loop[NTRK];
#define JLOOP(t) (&juno_loop[(uint32_t)((t) - trk) % NTRK])

static int juno_native(const track_t *t) { return t->engine == ENGI_JUNO && t->p[P_ED_FX] == 2; }

/* the block's clock (track_render, once a block, before the voices) */
static __attribute__((noinline)) void juno_loop_adv(track_t *t)
{
    juno_loop_t *j = JLOOP(t);
    uint32_t old = j->acc;
    j->acc += JENV_STEP;
    j->tick = j->acc < old;
    if (j->tick) {
        uint32_t q = j->acc / (JENV_STEP / 16u);        /* sixteenths of the block after the step */
        q = q > 16u ? 16u : q;
        j->k0 = JENV_K[16u - q];
        j->k1 = JENV_K[q];
    } else
        j->k0 = JENV_K[16];
}

/* the CPU's 16 x 16 multiply of three 8-bit products (the low bytes' left out) */
static uint32_t juno_mul(uint32_t v, uint32_t c)
{
    return (v >> 8) * (c >> 8) + (((v >> 8) * (c & 255u)) >> 8) + (((v & 255u) * (c >> 8)) >> 8);
}

static void juno_env_step(const track_t *t, voice_t *v)
{
    uint32_t e = (uint32_t)v->env >> 10, sus = (uint32_t)clamp(t->p[P_SUS], 0, 127) << 7;
    switch (v->stage) {
    case 1:
        e += JENV_ATK[t->p[P_ATK] & 127];
        if (e >= 0x3FFFu) {
            e = 0x3FFFu;
            v->stage = 2;
        }
        break;
    case 2:
        e = e > sus ? sus + juno_mul(e - sus, JENV_DR[t->p[P_DEC] & 127]) : sus;
        break;
    case 3:
        e = juno_mul(e, JENV_DR[t->p[P_REL] & 127]);
        if (!e) {
            v->stage = 0;
            v->active = 0;
        }
        break;
    case 4:                                             /* given up for another part: track_render fades it */
        return;
    default:
        e = 0;
        break;
    }
    v->env = (int32_t)(e << 10);
}

/* one block of the envelope, Q15; s[7]: what the RC holds, Q24. A new note's first step is made at once (s[3]'s bit 15,
 * juno_note_on), as the firmware does */
static int32_t juno_env(const track_t *t, voice_t *v)
{
    const juno_loop_t *j = JLOOP(t);
    int32_t y = v->s[7];
    if (v->s[3] & 32768) {
        v->s[3] &= ~32768;
        juno_env_step(t, v);
    }
    y += mulq16(v->env - y, j->k0);
    if (j->tick) {
        juno_env_step(t, v);
        y += mulq16(v->env - y, j->k1);
    }
    v->s[7] = y;
    return y >> 9;
}

/* the LFO's steps through the RCs: the VCF's as the envelope's; PWM's 3.2 ms (69K, 0.047 uF) */
static void juno_lfo_smooth(track_t *t)
{
    juno_loop_t *j = JLOOP(t);
    int32_t x = t->lfo_val * 256;
    j->lfo += mulq16(x - j->lfo, j->tick ? j->k1 : j->k0);
    j->pwm += mulq16(x - j->pwm, 13305);
    t->lfo_val = j->lfo >> 8;
}
static int32_t juno_pwm_lfo(const track_t *t) { return juno_native(t) ? JLOOP(t)->pwm >> 8 : t->lfo_val; }
/* DCO LFO (P_LD_PIT, half the slider's byte) by the firmware's curve: fine at first, +-4 semitones at the top. The
 * vibrato in 1/16 semitones, Q8 */
static int32_t juno_vib(int32_t lfo, int32_t d)
{
    int32_t i = 2 * (d < 0 ? -d : d), c = i < 3 ? 0 : i < 64 ? i - 2 : i < 96 ? 2 * i - 66 : 4 * i - 256;
    c = c > 255 ? 255 : c;
    return ((d < 0 ? -lfo : lfo) * (c * 257)) >> 17;
}

/* the LFO's DELAY starts over (the first key after none) */
static void juno_lfo_rest(track_t *t)
{
    juno_loop_t *j = JLOOP(t);
    j->hold = j->ramp = 0;
}
/* RATE's step of the loop: a quarter of a cycle takes a whole number of loops */
static uint32_t juno_lfo_inc(const track_t *t) { return (1u << 30) / JLFO_PASS[t->p[P_LRATE] & 127]; }
static void juno_lfo_fade(track_t *t)
{
    juno_loop_t *j = JLOOP(t);
    uint32_t d = (uint32_t)t->p[P_LFADE] & 127u, a = JENV_ATK[d];
    if (!j->tick)
        return;
    if (a < 0x3FFFu && j->hold < 0x4000u) {
        j->hold += a;
        t->lfo_fade = 0;
        return;
    }
    j->ramp += j->ramp < 65536u ? JLFO_RAMP[d >> 4] : 0u;
    t->lfo_fade = j->ramp >= 65280u ? 32767 : (int32_t)((j->ramp >> 8) * 32767u / 255u);
}
#endif
