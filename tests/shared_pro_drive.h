/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* The same J-PRO notes in either firmware's host: pd_case(c) plays case c on the engine's own functions (no mix, no
 * voice.c) and gives a hash of its samples and their peak. tests/shared_pro_test.c holds the hashes of the J Edition's
 * own source (0.9.7 with a56674de); cases 120 .. 199: one of the original's programs (its laws, the values 2.7 added), B in LO
 * FREQ in half of them. To make them again: in the J Edition's folder,
 *   cc -O2 -w -DPD_YEI -Ibuild/gen -Ifirmware/src -Itests -o x LIVENPERF/tests/shared_pro_drive_yei.c -lm && ./x */
#ifndef PD_LAW                   /* (0: the laws of before 0.6.4) */
#define PD_LAW 1
#endif
static int pd_law = PD_LAW;
#ifdef PD_YEI
static const uint8_t PD_ID[15] = {P_E0, P_E1, P_E2, P_E3, P_E4, P_E5, P_E6, P_E7, P_ED_FX, PM_TRK, PM_FATK, PM_FDEC, PM_FSUS, PM_FREL, P_ED_FLT};
#define PD_NOTE_ON pro_note_on
#define PD_AMP pro_amp
#define PD_FENV pro_fenv
#define PD_RENDER pro_render
#else
static const uint8_t PD_ID[15] = {P_E0, P_E1, P_E2, P_E3, P_E4, P_E5, P_E6, P_E7, P_X0, P_X1, P_X8, P_X9, P_X10, P_X11, P_ED_FLT};
#define PD_NOTE_ON pro_note_on
#define PD_AMP pro_amp
#define PD_FENV pro_fenv
#define PD_RENDER pro_render
#endif
static const int8_t PD_MIN[15] = {0, 0, 0, 0, 0, 0, 0, 0, -64, 0, 0, 0, 0, 0, -64};
static const int8_t PD_MAX[15] = {3, 3, 36, 127, 127, 5, 127, 127, 63, 2, 127, 127, 127, 127, 63};
static uint32_t pd_r;
static uint32_t pd_rnd(uint32_t n) { return ((pd_r = pd_r * 1664525u + 1013904223u) >> 12) % n; }
static uint32_t pd_case(uint32_t c, int32_t *peak)
{
    track_t *t = &trk[0];
    voice_t *v = &t->v[0];
    uint32_t h = 2166136261u, b, i;
    int32_t adsr = 0, a0 = 0, lfo = 0, dl;
    memset(v, 0, sizeof *v);
    pd_r = 0x9E3779B9u * (c + 1u);
    for (i = 0; i < 15u; i++)
        t->p[PD_ID[i]] = (int16_t)(PD_MIN[i] + (int32_t)pd_rnd((uint32_t)(PD_MAX[i] - PD_MIN[i] + 1)));
    if (c < 24u)
        t->p[PD_ID[0]] = c & 3u, t->p[PD_ID[5]] = c >> 2;   /* (every WAVA by every ROUT) */
    if (c >= 120u) {                                    /* the original's laws, and the mixer, the waves, POLY MOD's destinations */
        t->p[PRO_NOISE] = (int16_t)(pd_rnd(2) ? pd_rnd(128) : 0), t->p[PRO_WMORE] = (int16_t)pd_rnd(32), t->p[PRO_PWB] = (int16_t)(1u + pd_rnd(127));
        t->p[PRO_PMDST] = (int16_t)(pd_rnd(8) | 8u | (pd_rnd(8) ? 0u : 16u) | (pd_rnd(8) ? 0u : 32u));
        t->p[PRO_PMB] = (int16_t)pd_rnd(128), t->p[PRO_FINEB] = (int16_t)pd_rnd(128), t->p[PRO_FRQA] = (int16_t)(pd_rnd(49) | pd_rnd(2) << 6);
        t->p[PRO_CUTP] = (int16_t)(t->p[PD_ID[6]] == 127 ? pd_rnd(41) : t->p[PD_ID[6]] == 0 ? 41 + pd_rnd(40) : 0);
        t->p[PD_ID[1]] = (int16_t)(c & 1u ? 3 : pd_rnd(3));
        i = pd_rnd(128);
#ifdef PD_YEI
        t->p[PRO_MIXA] = (int16_t)i;
#else
        t->p[P_X12] = (int16_t)(127 - i), t->p[P_X19] = 1;
#endif
    }
#ifdef PD_YEI
    t->p[PM_LAW] = c >= 120u ? 3 : pd_law;
    t->p[PM_TRK] = (int16_t)(t->p[PM_TRK] == 0 ? 1 : t->p[PM_TRK] == 1 ? 0 : 2);   /* (OFF HALF FULL, as kept there) */
#else
#ifdef PRO_TEST_OLD
    t->p[PRO_LAW] = pd_law;
#endif
    for (i = 2; i < NPX && c < 120u; i++)                           /* (2.7) the values 2.6 had not, as a sound of 2.6 has them */
        if (i < 8u || (i >= 12u && i < 18u))
            t->p[P_X0 + i] = 0;
    if (c < 120u)
        t->p[P_X18] = t->p[P_X19] = 0;
    memset(pe_last[0], 0, sizeof pe_last[0]);
    for (i = 0; i < 8u; i++)
        pe_last[0][i] = t->p[P_E0 + i];                 /* (nothing moves) */
#endif
    t->p[P_GLIDE] = 0;
    pro_rngs[0] = 0;
#ifdef PD_YEI
    if (c < 120u)                                       /* (what every store had there) */
        t->p[PRO_MIXA] = 127, t->p[PRO_NOISE] = t->p[PRO_WMORE] = t->p[PRO_PWB] = t->p[PRO_PMDST] = t->p[PRO_PMB] = 0,
        t->p[PRO_FINEB] = t->p[PRO_FRQA] = 0, t->p[PRO_CUTP] = 127;
    yei_pro_block(0, t->p, 0), yei_pro_tick = 0;        /* (the glides of ENV AMOUNT and FILT ENV: at the knobs) */
#else
    lnp_pro_block(0, t->p, 0), lnp_pro_tk[0] = 0;
#endif
    v->active = v->gate = 1, v->note = 60, v->vel = 100, v->stage = 1;
    v->pitch16 = v->pitch_cur = (int32_t)(24u + pd_rnd(80)) * 16 + (int32_t)pd_rnd(16);
    dl = (int32_t)pd_rnd(600) - 300;
    *peak = 0;
    PD_NOTE_ON(t, v);
    for (b = 0; b < 300u; b++) {
        int32_t o[CTL] = {0}, e;
        vmod_t m;
        memset(&m, 0, sizeof m);
        if (b == 90u)
            PD_NOTE_ON(t, v), v->stage = 1;             /* (again, over itself) */
        if (b == 200u)
            v->gate = 0, v->stage = 3;
        adsr += v->stage == 1 ? 3000 : v->stage == 3 ? -(adsr >> 5) : 0;
        if (adsr > 32767)
            adsr = 32767, v->stage = 2;
        v->env = adsr << 9;
        e = PD_AMP(t, v, adsr);
        m.envq15 = PD_FENV(t, v, adsr);
        m.amp0 = a0, m.amp1 = a0 = v->env_out = mulq15(e, 100 * 258);
        lfo += dl;
        if (lfo > 32000 || lfo < -32000)
            dl = -dl;
        m.pitch16 = v->pitch16 + (lfo >> 12);
        m.inc = pitch_inc((uint32_t)m.pitch16);
        m.fine = (int32_t)(c % 5u) * 7 - 14;
        m.inc += (uint32_t)((int32_t)(m.inc >> 12) * m.fine);
        m.cutoff = ((lfo * (int32_t)(c % 40u)) >> 7) + ((m.envq15 * t->p[P_ED_FLT]) >> 7);
        m.shape = (64 << 8) + ((lfo * (int32_t)(c * 7u % 50u)) >> 7);
#ifdef PD_YEI
        yei_pro_tick++;
#else
        lnp_pro_tk[0]++;
#endif
        PD_RENDER(t, v, o, CTL, &m);
        for (i = 0; i < CTL; i++) {
            h = (h ^ (uint32_t)o[i]) * 16777619u;
            *peak = o[i] > *peak ? o[i] : -o[i] > *peak ? -o[i] : *peak;
        }
    }
    return h;
}
