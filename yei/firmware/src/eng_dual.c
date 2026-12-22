/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* DUAL (LIVEnPERF Yei Edition, 2026-12-18): J-C80's engine, engine 16 (core.h ENGI_DUAL), written for the Yei Edition.
 * Inspired by a classic 1977 eight-voice polysynth: every voice is two layers (I and II) of one oscillator each, mixed
 * into a 12 dB high-pass filter in series with a 12 dB resonant low-pass filter, with an initial-level transient on
 * the filter, touch (channel pressure) opening the filter and adding vibrato, and a sub-oscillator style LFO.
 *   WAV1  layer I's oscillator: SAW, PLS, SIN or a mix of them (S+P, S+SI, P+SI, ALL): bit 0 saw, 1 pulse, 2 sine of
 *         the value + 1. PLS's width: the track's SHP (LFO > SHP: PWM), moved by PW (P_ED_FX, as J-MINI / J-PRO)
 *   WAV2  layer II's, the same
 *   DET   layer II's detune against layer I, in cents (+-50: the chorus-like thickness of the two layers)
 *   BAL   the layers' balance: 0 layer I alone, 64 both at full level, 127 layer II alone
 *   BRI   BRILLIANCE: the low-pass filter's cutoff (the track's ENV > FLT, LFO > FLT and the touch move it)
 *   RES   the low-pass filter's resonance
 *   HPF   the high-pass filter's cutoff (0: off, no cost)
 *   IL    the filter envelope's INITIAL LEVEL: a signed offset of the cutoff at the note's start that decays to 0
 *         with the envelope's DEC time; the ATTACK LEVEL is the track's ENV > FLT (the ADSR to the filter)
 * The LFO is the track's (SIN TRI SAW SQR S&H; LFO > PITCH / FLT / AMP / SHP). The touch: channel pressure (t->at,
 * MIDI 0xD0; J-C80's SEQ held sets it full) up to ~+20 filter steps and up to +-0.5 semitone of vibrato from the LFO.
 * The pitch wheel bends as ever: a ribbon's slide.
 *
 * Approximated, for the CPU (one voice at most ~1x JUNO's heaviest on the host, tests/yei_engines_test.c): the two
 * layers share the filter settings, so one HPF + LPF pair filters their sum (with linear filters and the same
 * settings, the same sound as a pair per layer at half the cost); the filter envelope is the ADSR (ATTACK LEVEL)
 * plus the decaying INITIAL LEVEL, not a separate IL / AL / A / D / R envelope; one oscillator per layer (the
 * waves mixed in fixed proportions, not each with its own level).
 * Voice state: ph[0] layer I, ph[1] layer II; s[0] s[1] the low-pass integrators, s[4] s[5] the high-pass ones
 * (kept over a retrigger: .keep), s[6] the INITIAL LEVEL transient (Q24). */
static const char *const N_DUAL_W[] = {"SAW", "PLS", "S+P", "SIN", "S+SI", "P+SI", "ALL"};
#define DUAL_WB(x) (((uint32_t)(x) % 7u) + 1u)     /* WAV value -> its bits: 1 saw, 2 pulse, 4 sine */

/* s[6]: the INITIAL LEVEL transient, Q24, decaying; negative: ~ it, climbing to full in 4 blocks at most (2.9 ms): a note
 * again on a sounding voice moved the cutoff there at once, a click (a negative IL shut the filter, a big one opened it) */
#define DUAL_IL(s) ((s) < 0 ? ~(s) : (s))
static void dual_note_on(track_t *t, voice_t *v)
{
    if (!v->env && !v->env_out) {
        v->ph[0] = 0;
        v->ph[1] = 0x40000000u;                        /* (a quarter turn apart: no cancelling at DET 0) */
        v->s[7] = t->p[P_E4] << 8;                     /* (Yei 0.2: BRI glides, eng_ladder.c yei_cut_glide) */
        v->s[2] = t->p[P_E3] << 8;                     /* (Yei 0.5, QA C-01: the balance glides, LAYER SWAP) */
        v->s[3] = t->at;                               /* (.. and TOUCH's pressure) */
    }
    v->s[0] = v->s[1] = v->s[4] = v->s[5] = 0;
    v->s[6] = v->env || v->env_out ? ~DUAL_IL(v->s[6]) : 1 << 24;   /* the INITIAL LEVEL, from full (Q24); a voice */
}                                                      /* still sounding climbs to it (DUAL_IL) */

/* one layer's oscillator: its waves (bits b) summed, scaled so a mix peaks as a single wave would */
static inline int32_t dual_osc(uint32_t b, uint32_t ph, uint32_t inc, uint32_t pw)
{
    int32_t s = 0;
    if (b & 1u)
        s = osc_saw(ph, inc);
    if (b & 2u)
        s += osc_pulse(ph, inc, pw);
    if (b & 4u)
        s += sine_i(ph);
    return s;
}

static void dual_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    static const int16_t MIXG[8] = {0, 32767, 32767, 20000, 32767, 20000, 20000, 14000};   /* by the bits */
    const int16_t *p = t->p;
    uint32_t b1 = DUAL_WB(p[P_E0]), b2 = DUAL_WB(p[P_E1]), i;
    uint32_t pw = 0x80000000u + (uint32_t)((ladder_shape(t, m) - (64 << 8)) * 32768);
    uint32_t inc1 = m->inc, inc2, pa = v->ph[0], pb = v->ph[1];
    int32_t bal = (v->s[2] = v->s[2] + clamp((p[P_E3] << 8) - v->s[2], -YEI_SWG, YEI_SWG)) >> 8, g1, g2, il = DUAL_IL(v->s[6]), cut, hpc = p[P_E6] << 8, at;
    int32_t l1 = v->s[0], l2 = v->s[1], h1 = v->s[4], h2 = v->s[5];
    tsvf_t lp, hp;
    at = v->s[3] = v->s[3] + clamp((int32_t)t->at - v->s[3], -8, 8);   /* (0.5: TOUCH on / off, ~12 ms, no jump) */
    g1 = mulq15(clamp((127 - bal) * 520, 0, 32767), MIXG[b1]);
    g2 = mulq15(clamp(bal * 520, 0, 32767), MIXG[b2]);
    inc2 = cents_inc(m->pitch16, p[P_E2], m->fine);
    if (at) {                                          /* the touch: vibrato from the LFO, up to +-0.5 semitone */
        int32_t d = mulq15((t->lfo_val * at) >> 7, 960);
        inc1 += (uint32_t)((int32_t)(inc1 >> 15) * d);
        inc2 += (uint32_t)((int32_t)(inc2 >> 15) * d);
    }
    cut = yei_cut_glide(&v->s[7], p[P_E4]) + m->cutoff + ((64 * (yei_key16(t, v) - 60 * 16)) >> 4) + (((il >> 9) * p[P_E7]) >> 7) + at * 40;
    tsvf_coef(&lp, cut, p[P_E5]);
    if (hpc) {
        hpc += (32 * (yei_key16(t, v) - 60 * 16)) >> 4;      /* (half the key tracking of the low-pass) */
        tsvf_coef_k(&hp, hpc, 5793);                    /* (k = 1.41: no peak) */
    }
    for (i = 0; i < n; i++) {
        int32_t s = (mulq15(dual_osc(b1, pa, inc1, pw), g1) + mulq15(dual_osc(b2, pb, inc2, pw), g2)) >> 1;
        pa += inc1;
        pb += inc2;
        if (hpc) {                                     /* the high-pass first: the input less the band and the low */
            int32_t v3 = s - h2, v1 = (hp.a1 * h1 + hp.a2 * v3) >> 13, v2 = h2 + ((hp.a2 * h1 + hp.a3 * v3) >> 13);
            h1 = 2 * v1 - h1;
            h2 = 2 * v2 - h2;
            s = s - ((5793 * v1) >> 12) - v2;
        }
        s = clamp(tsvf_lp(&lp, s, &l1, &l2), -65000, 65000);   /* (the resonance's peak: mulq15 below) */
        out[i] += mulq15(mulq15(s, amp_at(m, i)), VOICE_FS) * 2;
    }
    v->ph[0] = pa;
    v->ph[1] = pb;
    v->s[0] = l1;
    v->s[1] = l2;
    v->s[4] = h1;
    v->s[5] = h2;
    if (v->s[6] < 0)
        v->s[6] = il >= 3 << 22 ? 1 << 24 : ~(il + (1 << 22));
    else
        v->s[6] = il - mulq16(il, ENV_EXP[p[P_DEC] & 127]);   /* the INITIAL LEVEL decays with DEC's time */
}

static const preset_t DUAL_PRESETS[] = {
    /* name, {WAV1, WAV2, DET, BAL, BRI, RES, HPF, IL}, {A D S R}, ENV > FLT (the ATTACK LEVEL), mono, FX
     * bank 1: brass, leads, bass */
    {"Dual Brass", {0, 0, 7, 64, 44, 24, 6, 0}, {26, 84, 100, 52}, 40, 0, FX(0, 20, 16, 48)},
    {"Brass Swell", {0, 2, 9, 64, 36, 30, 8, -20}, {60, 100, 110, 70}, 46, 0, FX(0, 24, 20, 60)},
    {"Soft Horns", {0, 4, 5, 60, 38, 12, 10, 0}, {34, 90, 104, 56}, 30, 0, FX(0, 20, 16, 56)},
    {"Bright Stab", {0, 2, 11, 64, 58, 34, 14, 30}, {0, 66, 50, 36}, 34, 0, FX(0, 10, 20, 40)},
    {"Touch Lead", {0, 1, 6, 64, 50, 40, 4, 0}, {4, 80, 110, 40}, 28, 1, FX(0, 10, 30, 40)},
    {"Sine Lead", {3, 4, 4, 48, 70, 10, 0, 0}, {6, 80, 120, 40}, 10, 1, FX(0, 20, 34, 44)},
    {"Glide Lead", {2, 0, 12, 64, 54, 46, 8, 24}, {2, 76, 100, 36}, 30, 1, FX(0, 10, 30, 36)},
    {"Fat Bass", {0, 1, 8, 64, 30, 38, 0, 40}, {0, 64, 80, 20}, 40, 1, FX(0, 0, 0, 8)},
    /* bank 2: strings, pads, choirs, sweeps */
    {"Dual String", {0, 0, 14, 64, 56, 6, 24, 0}, {56, 90, 116, 76}, 8, 0, FX(0, 40, 16, 64)},
    {"Slow String", {1, 0, 12, 64, 50, 8, 20, -16}, {84, 100, 120, 90}, 14, 0, FX(0, 40, 20, 70)},
    {"Warm Pad", {2, 4, 10, 64, 40, 14, 4, 0}, {72, 100, 116, 88}, 16, 0, FX(0, 36, 20, 68)},
    {"Glass Pad", {3, 1, 9, 72, 66, 26, 30, 20}, {60, 96, 110, 90}, 10, 0, FX(0, 30, 30, 70)},
    {"Air Choir", {5, 3, 6, 64, 42, 44, 36, 0}, {70, 100, 116, 84}, 6, 0, FX(0, 40, 16, 72)},
    {"Dark Sweep", {0, 2, 16, 64, 20, 56, 4, 50}, {50, 118, 100, 96}, 20, 0, FX(0, 30, 30, 70)},
    {"Rising Tide", {2, 0, 10, 64, 16, 50, 8, -40}, {90, 118, 120, 100}, 50, 0, FX(0, 30, 30, 72)},
    {"PWM Ens.", {1, 1, 8, 64, 58, 10, 18, 0}, {50, 90, 116, 80}, 6, 0, FX(0, 36, 16, 62)},
    /* bank 3: bells, keys, plucks, bass, init */
    {"Tine Bells", {3, 4, 50, 64, 80, 10, 20, 30}, {0, 96, 0, 92}, 10, 0, FX(0, 20, 30, 64)},
    {"Chime Keys", {5, 3, 31, 56, 70, 20, 16, 40}, {0, 88, 20, 70}, 16, 0, FX(0, 20, 24, 56)},
    {"Dual Piano", {4, 3, 8, 50, 54, 8, 12, 50}, {0, 90, 30, 60}, 20, 0, FX(0, 30, 16, 44)},
    {"Touch Clav", {1, 0, 4, 64, 64, 36, 40, 44}, {0, 70, 30, 24}, 30, 0, FX(0, 10, 10, 30)},
    {"Pluck Harp", {0, 3, 7, 60, 50, 20, 10, 56}, {0, 84, 0, 80}, 24, 0, FX(0, 20, 24, 60)},
    {"Deep Bass", {0, 3, 6, 56, 26, 20, 0, 30}, {0, 70, 90, 24}, 30, 1, FX(0, 0, 0, 6)},
    {"Wah Bass", {1, 0, 10, 64, 20, 60, 0, 60}, {0, 72, 70, 24}, 46, 1, FX(0, 0, 0, 6)},
    {"Init", {0, 0, 7, 64, 70, 20, 0, 0}, {0, 64, 127, 16}, 0, 0, FX(0, 0, 0, 0)},
};
#define DUAL_LV(trim) P_LEVEL + 1, 104 + (trim)
#define DUAL_GL(g) P_GLIDE + 1, (g)      /* ms an octave (voice.c gl_rate): 36 51, 40 62, 72 261 */
#define DUAL_VIB(d, r) P_LD_PIT + 1, (d), P_LRATE + 1, (r)
/* the rest of each preset (engines.c yei_preset_x): up to four (track parameter id + 1, value) pairs */
static const yei_px_t DUAL_X[NELEM(DUAL_PRESETS)] = {
    {{DUAL_LV(-32)}},                                             /* DUAL BRASS */
    {{DUAL_VIB(1, 80), DUAL_LV(-35)}},                            /* BRASS SWELL */
    {{DUAL_LV(-25)}},                                             /* SOFT HORNS */
    {{DUAL_LV(-30)}},                                             /* BRIGHT STAB */
    {{DUAL_GL(40), DUAL_LV(-26)}},                                /* TOUCH LEAD */
    {{DUAL_VIB(2, 84), DUAL_GL(36), DUAL_LV(-28)}},               /* SINE LEAD */
    {{DUAL_GL(72), DUAL_LV(-28)}},                                /* GLIDE LEAD */
    {{P_TRANS + 1, -12, DUAL_LV(-19)}},                           /* FAT BASS */
    {{P_LD_SHP + 1, 20, DUAL_LV(-32)}},                           /* DUAL STRING */
    {{P_LD_SHP + 1, 24, DUAL_VIB(1, 76), DUAL_LV(-32)}},          /* SLOW STRING */
    {{DUAL_LV(-26)}},                                             /* WARM PAD */
    {{DUAL_LV(-37)}},                                             /* GLASS PAD */
    {{DUAL_VIB(1, 70), DUAL_LV(-29)}},                            /* AIR CHOIR */
    {{P_LD_FLT + 1, 10, P_LRATE + 1, 30, DUAL_LV(-36)}},          /* DARK SWEEP */
    {{DUAL_LV(-33)}},                                             /* RISING TIDE */
    {{P_LD_SHP + 1, 40, P_LRATE + 1, 60, DUAL_LV(-30)}},          /* PWM ENSEMBLE */
    {{DUAL_LV(-25)}},                                             /* TINE BELLS */
    {{DUAL_LV(-22)}},                                             /* CHIME KEYS */
    {{DUAL_LV(-25)}},                                             /* DUAL PIANO */
    {{DUAL_LV(-20)}},                                             /* TOUCH CLAV */
    {{DUAL_LV(-31)}},                                             /* PLUCK HARP */
    {{P_TRANS + 1, -24, DUAL_LV(-20)}},                           /* DEEP BASS */
    {{P_TRANS + 1, -24, P_LWAVE + 1, 4, DUAL_LV(-20)}},           /* WAH BASS */
    {{DUAL_LV(-33)}},                                             /* INIT */
};
#undef DUAL_LV
#undef DUAL_GL
#undef DUAL_VIB

static const engine_t ENG_DUAL = {
    .name = "DUAL",
    .page_title = {"LAYERS", "FILTER"},
    .edit = {
        {"WAV1", F_ENUM, 0, 6, 0, N_DUAL_W, 0},
        {"WAV2", F_ENUM, 0, 6, 0, N_DUAL_W, 0},
        {"DET", F_INT, -50, 50, 7, 0, "ct"},
        {"BAL", F_PCT, 0, 127, 64, 0, 0},
        {"BRI", F_CUTOFF, 0, 127, 70, 0, 0},
        {"RES", F_PCT, 0, 127, 20, 0, 0},
        {"HPF", F_CUTOFF, 0, 127, 0, 0, 0},
        {"IL", F_BIPCT, -64, 63, 0, 0, 0},
    },
    .presets = DUAL_PRESETS,
    .npresets = NELEM(DUAL_PRESETS),
    .knob = {P_E4, P_E5, P_E3, P_E2},
    .poly = 8,                     /* eight voices (tests/yei_engines_test.c: a voice <= JUNO's heaviest) */
    .keep = 0x33u,                 /* the filters' integrators over a retrigger */
    .note_on = dual_note_on,
    .render = dual_render,
};
