/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* POLYMOD (LIVEnPERF 1.1, Jim 2026-12-11: the classic engines): the 1978 five-voice polysynth's sound. Two oscillators,
 * A synced to B when its wave says so, and its POLY MOD: the filter envelope (the track's ENV) and oscillator B bend
 * A's pitch, A's pulse width or the filter, at audio rate (the sync sweeps, the bells, the growls), then the 4-pole
 * ladder (eng_ladder.c lad4).
 *   WAVA  oscillator A: SAW, PLS, SAWS, PLSS (S: hard-synced to B)
 *   WAVB  oscillator B: SAW, TRI, PLS, LOW (a low-frequency B: an LFO for POLY MOD, not heard)
 *   TUNB  B above A, in semitones (LOW: its rate, 0.25 .. 80 Hz)
 *   MIXB  B's level in the mix
 *   PMOD  the POLY MOD amount; ROUT where it goes: E>A (envelope to A's pitch), B>A, E>PW, B>PW, B>FL, ALL
 *   CUT   the ladder's cutoff; RES its resonance
 * PLS's width: the track's SHP (LFO > SHP for PWM). B into the filter: the coefficient every 8 samples.
 *
 * Yei Edition (LIVEnPERF Yei Edition, 2026-12-18): ported from LIVEnPERF (branch v20-sounds, firmware/src/eng_polymod.c)
 * to Felucca's engine_t: J-PRO's voice, engine 15 (core.h ENGI_POLYMOD), five voices (.poly 5, as the panel says).
 * The DSP is LIVEnPERF's, unchanged. As eng_ladder.c (its header): no fil_page / color / macro; UNISON's spread of
 * both oscillators by engines.c yei_uni_spread; the presets' extra parameters, trims and glide times in POLYMOD_X;
 * PW (P_ED_FX) moves the pulse's width (0 = as before: the square). Presets 12..23 are Yei Edition's.
 *
 * Yei 0.6.4: closer to the original five-voice, by its service manual (revision 3). A sound carries its laws (PM_LAW):
 * the factory presets play the new ones, pm_render; what was saved before has 0 there and plays as it did, sample by
 * sample (pm_render_063; tests/yei_keep_test.c). The new laws:
 *   filter env  an ADSR of its own (PM_FATK ..), the attack an RC's curve; it is POLY MOD's envelope too, and reaches
 *               twice as far: FILTER ENV full is 9 octaves. The ADSR of the faders is the volume's alone
 *   volume      nothing under ~0.12 of the envelope, then straight (polymod_amp): the original's last transistor;
 *               a release is 40 dB down in 2.4 time constants, not 4.6
 *   filter      four TPT stages, the loop solved with no delay: the resonance in tune (1 V an octave) and the same at
 *               every cutoff; it sings from 8.25 of 10
 *   KEY TRACK   PM_TRK: 0 a fifth (what it always was), 1 none, 2 an octave an octave
 *   POLY MOD    in octaves. Full: the envelope +4 octaves to A's pitch (+2.7 at half); B +-7.5 semitones, +-3.5
 *               octaves to the filter, +-55 points of width as a triangle, and from 0 up twice that as a saw or a pulse
 *               (those are not centred on 0 in the original). The filter follows B every 2 samples
 *   pulse       4 .. 96 % wide, and as high as the saw, peak to peak
 *   SYNC        A restarts where B wrapped, inside the sample, the step band-limited (as eng_obx.c)
 * A sound of before with its F- knobs touched gets the envelope of its own too (its old laws stay); KEY TRACK works on
 * both. */
#define PM_FATK P_FM1_ATK              /* (the retired DIGITAL's operator values, as eng_obx.c: nothing else of J-PRO */
#define PM_FDEC P_FM1_DEC              /* reads them, every store keeps them) */
#define PM_FSUS P_FM1_SUS
#define PM_FREL P_FM1_REL
#define PM_LAW P_FM2_ATK               /* 0: saved before 0.6.4; 1: the laws above */
#define PM_TRK P_FM2_DEC
#define PM_FE_ATK (1 << 25)            /* s[7]: the filter envelope, Q24, and its attack's flag */
#define PM_FE_VAL ((1 << 25) - 1)
#define PM_FE_TOP 21810381             /* the attack's target: 1.3 (Q24) */
#define PM_WMAX 15073                  /* the pulse's width: this far from the half (Q15 of a turn: 46 points) */
static const char *const N_PM_WA[] = {"SAW", "PLS", "SAWS", "PLSS"};
static const char *const N_PM_WB[] = {"SAW", "TRI", "PLS", "LOW"};
static const char *const N_PM_RT[] = {"E>A", "B>A", "E>PW", "B>PW", "B>FL", "ALL"};
enum { PMR_EA, PMR_BA, PMR_EPW, PMR_BPW, PMR_BFL, PMR_ALL };

static void polymod_note_on(track_t *t, voice_t *v)
{
    if (!v->env && !v->env_out) {                     /* (Yei 0.2: the ladder's states too, as eng_ladder.c) */
        v->ph[0] = v->ph[1] = 0;
        v->s[0] = v->s[1] = v->s[2] = v->s[3] = v->s[4] = v->s[6] = 0;
        v->s[5] = t->p[P_E6] << 8;                    /* (eng_ladder.c yei_cut_glide: from the knob) */
        v->s[7] = 0;
        v->ph[2] = 0;
    }
    v->s[7] |= PM_FE_ATK;                             /* the filter envelope: its attack, from where it is */
}

/* the filter envelope is its own: by the new laws, and in a sound of before once one of its four was touched */
static inline int polymod_own(const int16_t *p)
{
    return p[PM_LAW] || p[PM_FATK] || p[PM_FDEC] || p[PM_FSUS] != 127 || p[PM_FREL];
}
/* a block of it, before the voice's modulation is made (voice.c track_render); env: the volume's. Q15 */
static int32_t polymod_fenv(const track_t *t, voice_t *v, int32_t env)
{
    const int16_t *p = t->p;
    int32_t f = v->s[7] & PM_FE_VAL, atk = v->s[7] & PM_FE_ATK;
    if (!polymod_own(p))
        return env;
    if (!v->gate) {
        atk = 0;
        f -= mulq16(f, ENV_EXP[p[PM_FREL] & 127]);
    } else if (atk) {
        f = p[PM_FATK] > 0 ? f + mulq16(PM_FE_TOP - f, 1u + ((ENV_EXP[p[PM_FATK] & 127] * 21u) >> 6)) : 1 << 24;
        if (f >= 1 << 24)
            f = 1 << 24, atk = 0;
    } else {
        f += mulq16(clamp(p[PM_FSUS], 0, 127) * 132104 - f, ENV_EXP[p[PM_FDEC] & 127]);   /* (127: 1.0) */
    }
    f = clamp(f, 0, 1 << 24);
    v->s[7] = f | atk;
    return f >= 1 << 24 ? 32767 : f >> 9;
}

/* the volume's law (engine_t.amp): 1.136 e - 0.136, its foot rounded between 0.04 and 0.2. A release there: over */
static int32_t polymod_amp(track_t *t, voice_t *v, int32_t e)
{
    int32_t d = e - 1311;
    if (!t->p[PM_LAW])
        return e;
    if (e >= 6554)
        return e - (((32767 - e) * 4456) >> 15);
    e = d > 0 ? (((d * d) >> 13) * 29) >> 5 : 0;        /* 3.55 d^2 (Q15: 3.55 / 32768 = 29 / 2^18) */
    if (!e && v->stage == 3 && !v->env_out)
        v->env = 0;                                     /* (silent: the voice is free) */
    return e;
}

/* the cutoff the key adds (q8; d: 1/16 semitones from C4) */
static inline int32_t polymod_track(const int16_t *p, int32_t d)
{
    return p[PM_TRK] == 1 ? 0 : p[PM_TRK] == 2 ? (d * 4786) >> 8 : (64 * d) >> 4;   /* (14.02 steps an octave) */
}

/* what was saved before 0.6.4 (0.6.3's code) */
static void pm_render_063(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    uint32_t wa = (uint32_t)p[P_E0] & 3u, wb = (uint32_t)p[P_E1] & 3u, rt = (uint32_t)p[P_E5] % 6u, i;
    uint32_t sync = wa >= 2u, pls = wa & 1u, low = wb == 3u, ia = m->inc, ib, pa = v->ph[0], pb = v->ph[1];
    uint32_t pw = 0x80000000u + (uint32_t)((ladder_shape(t, m) - (64 << 8)) << 15);   /* (Yei: + PW) */
    int32_t mixb = low ? 0 : p[P_E3] * 258, amt = p[P_E4] * 258, k = p[P_E7] * 15600 / 127, st[5], gk;
    int32_t env = mulq15(m->envq15, amt), cut;
    int sa = rt == PMR_EA || rt == PMR_ALL, sb = rt == PMR_BA || rt == PMR_ALL;   /* A's pitch from the env / B */
    int wpe = rt == PMR_EPW, wpb = rt == PMR_BPW, fb = rt == PMR_BFL || rt == PMR_ALL;
    int32_t dc = v->s[6], bl = sync || dc;            /* the synced A's DC (its cycles cut short: up to half the level, */
    for (i = 0; i < 5u; i++)                          /* a thump at each note's end) out, ~14 Hz, Q9; no sync: as it was */
        st[i] = v->s[i];
    v->s[5] &= 32767;                                 /* (pm_render's own part of it) */
    cut = yei_cut_glide(&v->s[5], p[P_E6]) + m->cutoff + polymod_track(p, yei_key16(t, v) - 60 * 16);
    if (low)
        ib = (uint32_t)(p[P_E2] * p[P_E2] / 4 + 1) * 24348u;                        /* 0.25 .. 80 Hz */
    else {
        ib = pitch_inc((uint32_t)clamp(m->pitch16 + p[P_E2] * 16, 0, 2047));
        if (m->fine)
            ib += (uint32_t)((int32_t)(ib >> 12) * m->fine);
    }
    if (wpe)
        pw += (uint32_t)env << 15;                                                 /* (the env narrows the pulse) */
    gk = lad_gk(cut);
    for (i = 0; i < n; i++) {
        int32_t b = wb == 1u ? osc_tri(pb) : wb == 2u ? osc_pulse(pb, ib, 0x80000000u) : osc_saw(pb, ib), a, s, mq;
        uint32_t pb0 = pb, inc = ia, w = pw;
        if (low)
            b = osc_tri(pb);
        mq = mulq15(b, amt);
        if (sa || sb) {                                                             /* A's pitch: up to an octave either way */
            int32_t d = (sa ? env : 0) + (sb ? mq : 0);
            inc = (uint32_t)clamp((int32_t)(((int64_t)ia * (32768 + clamp(d, -16384, 32767))) >> 15), 0, 0x7FFFFFFF);
        }
        if (wpb)
            w += (uint32_t)(mq >> 1) << 16;
        if (fb && !(i & 7u))
            gk = lad_gk(cut + (mq >> 3));                                           /* (B in the filter: up to ~16 steps) */
        a = pls ? osc_pulse(pa, inc, w) : osc_saw(pa, inc);
        pa += inc;
        pb += ib;
        if (sync && pb < pb0)                                                       /* B wrapped: A starts over */
            pa = 0;
        s = (a >> 1) + (mulq15(b, mixb) >> 1);
        s = lad4(s, st, gk, k);
        if (bl) {
            int32_t d = dc >> 9;
            dc += sync ? s - d : -d;                    /* (sync just off: it lets go) */
            s = clamp(s - d, -65000, 65000);
        }
        out[i] += mulq15(mulq15(s, amp_at(m, i)), VOICE_FS) << 1;
    }
    v->ph[0] = pa;
    v->ph[1] = pb;
    for (i = 0; i < 5u; i++)
        v->s[i] = st[i];
    v->s[6] = !sync && dc > -512 && dc < 512 ? 0 : dc;
}

/* a stage's coefficient g / (1 + g), g = tan(pi fc / FS), Q16, of the cutoff steps 0 .. 127 (30 Hz .. 16 kHz, CUTOFF_HZ):
 * straight from the frequency (SVF_G's Q12 is up to 3 % off at the bottom: half a semitone of a singing filter) */
static const uint16_t PM_G[129] = {
    140, 147, 154, 162, 170, 179, 188, 197, 207, 218, 229, 240,
    253, 265, 279, 293, 307, 323, 339, 356, 374, 393, 413, 434,
    456, 479, 503, 528, 554, 582, 612, 642, 674, 708, 744, 781,
    820, 861, 904, 949, 997, 1046, 1099, 1153, 1211, 1271, 1334, 1400,
    1470, 1542, 1619, 1699, 1782, 1870, 1962, 2059, 2160, 2265, 2376, 2492,
    2614, 2741, 2874, 3013, 3158, 3311, 3470, 3636, 3810, 3992, 4182, 4381,
    4588, 4804, 5030, 5266, 5512, 5768, 6035, 6314, 6604, 6906, 7220, 7548,
    7888, 8243, 8611, 8994, 9391, 9804, 10233, 10677, 11139, 11617, 12113, 12627,
    13159, 13710, 14281, 14871, 15482, 16114, 16767, 17443, 18141, 18864, 19610, 20382,
    21181, 22007, 22862, 23747, 24663, 25614, 26601, 27626, 28693, 29804, 30965, 32180,
    33455, 34796, 36214, 37716, 39318, 41034, 42884, 44893, 44893,
};
/* the filter at cutoff c (q8), feedback k (Q13): its loop solved, u = a1 x - ks S, S what the stages give by themselves */
typedef struct { uint32_t g; int32_t a1; uint32_t ks; } pm_coef_t;   /* a1 = 1 / (1 + k G^4), Q14; ks = k (1 - G) a1, Q13 */
static inline void pm_coef(pm_coef_t *q, int32_t c, uint32_t k)
{
    uint32_t i, g, g2;
    c = clamp(c, 0, 127 << 8);
    i = (uint32_t)c >> 8;
    q->g = g = PM_G[i] + (((uint32_t)(PM_G[i + 1u] - PM_G[i]) * ((uint32_t)c & 255u)) >> 8);
    g2 = (g * g) >> 16;
    g2 = 0xFFFFFFFFu / (65536u + ((k * ((g2 * g2) >> 16)) >> 13));
    g2 = g2 > 65535u ? 65535u : g2;
    q->a1 = (int32_t)(g2 >> 2);
    q->ks = (((k * (65536u - g)) >> 16) * g2) >> 16;
}
/* a sample of it: the stages st[0..3] Q15 << 7, the first one's input through tanh */
static inline int32_t pm_filter(int32_t x, int32_t *st, const pm_coef_t *q)
{
    uint32_t g = q->g;
    int32_t S = st[3] + mulq16(st[2] + mulq16(st[1] + mulq16(st[0], g), g), g);
    x = softclip(((x * q->a1) >> 14) - (mulq16(S, q->ks) >> 4)) * 128;
    x = lad_tpt(x, &st[0], (int32_t)g);
    x = lad_tpt(x, &st[1], (int32_t)g);
    x = lad_tpt(x, &st[2], (int32_t)g);
    return lad_tpt(x, &st[3], (int32_t)g) >> 7;
}
/* inc up d octaves (Q15, -1 .. 1.99), at most 3/8 of a turn a sample: 2^f by a parabola, exact at whole octaves */
static inline uint32_t pm_exp(uint32_t inc, int32_t d)
{
    int32_t f = d & 32767, r = mulq16((int32_t)inc, (uint32_t)(32768 + ((f * (21512 + ((f * 11256) >> 15))) >> 15)));
    d = (d >> 15) + 1;                                  /* (r: half of it) */
    f = (int32_t)((3u << 29) >> d);
    return (uint32_t)(r > f ? f : r) << d;
}
/* oscillator A, band-limited, and plain (SYNC's step is measured on that): the saw at half scale, the pulse as high */
static inline int32_t pm_osc(uint32_t pls, uint32_t ph, uint32_t inc, uint32_t w)
{
    return pls ? osc_pulse(ph, inc, w) : osc_saw(ph, inc) >> 1;
}
static inline int32_t pm_plain(uint32_t pls, uint32_t ph, uint32_t w)
{
    int32_t s = (int32_t)(ph >> 16) - 32768;
    return (pls ? s - ((int32_t)((ph + w) >> 16) - 32768) : s) >> 1;
}

/* voice state: s[0..3] the filter's stages (Q15 << 7), s[4] the mix's last sample (the mix runs one late: SYNC's step
 * reaches back into it), s[5] CUT's glide and, from bit 15, the last block's cutoff, s[6] the synced A's DC, s[7] the
 * filter envelope, ph[2] A's increment at the last block's end (POLY MOD's envelope on it) */
static void pm_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    uint32_t wa = (uint32_t)p[P_E0] & 3u, wb = (uint32_t)p[P_E1] & 3u, rt = (uint32_t)p[P_E5] % 6u, i;
    uint32_t sync = wa >= 2u, pls = wa & 1u, low = wb == 3u, ia = m->inc, ib, pa = v->ph[0], pb = v->ph[1];
    uint32_t k = (uint32_t)clamp(p[P_E7], 0, 127) * 312682u / 1000u, fp = rt == PMR_BFL || rt == PMR_ALL;   /* 4 at 104.8 */
    int32_t amt = clamp(p[P_E4], 0, 127), mixb = low ? 0 : p[P_E3] * 258, sb = 0, wm = 0, fm = 0, dia = 0;
    int32_t off = wb == 0u || wb == 2u ? 32768 : 0;     /* B's saw and pulse: from 0 up */
    int32_t glide = v->s[5] & 32767, c0 = (int32_t)((uint32_t)v->s[5] >> 15) - 32513, c1, cc;
    int32_t st[4] = {v->s[0], v->s[1], v->s[2], v->s[3]}, prev = v->s[4], dc = v->s[6], bl = sync || dc;
    int32_t pw = m->shape - (64 << 8) + p[P_ED_FX] * 256;
    uint32_t w = 1u << 31;
    pm_coef_t q;

    if (low)
        ib = (uint32_t)(p[P_E2] * p[P_E2] / 4 + 1) * 24348u;                        /* 0.25 .. 80 Hz */
    else {
        ib = pitch_inc((uint32_t)clamp(m->pitch16 + p[P_E2] * 16, 0, 2047));
        if (m->fine)
            ib += (uint32_t)((int32_t)(ib >> 12) * m->fine);
    }
    /* the envelope on A's pitch: 1306 x - 538 x^2 sixteenths of a semitone (768 at the top) */
    if ((rt == PMR_EA || rt == PMR_ALL) && amt) {
        int32_t e = mulq15(m->envq15, amt * (4936 - 16 * amt) / 30), f = clamp((m->pitch16 << 4) + e, 0, 2047 << 4);   /* (1/256 st) */
        ia = pitch_inc((uint32_t)f >> 4);
        ia += (uint32_t)((int32_t)(ia >> 12) * (((f & 15) * 15) >> 4));
        if (m->fine)
            ia += (uint32_t)((int32_t)(ia >> 12) * m->fine);
        if (v->ph[2]) {
            dia = (int32_t)(ia - v->ph[2]) / (int32_t)n;
            i = v->ph[2];
        } else {
            i = ia;
        }
        v->ph[2] = ia;
        ia = i;
    } else {
        v->ph[2] = 0;
    }
    if (rt == PMR_BA || rt == PMR_ALL)
        sb = amt * 161;                                 /* 0.624 octave (Q15) */
    if (rt == PMR_EPW)
        pw += mulq15(m->envq15, amt * 258);             /* (the envelope narrows the pulse: a whole turn) */
    if (rt == PMR_BPW)
        wm = amt * 142;                                 /* 0.55 of a turn */
    if (fp)
        fm = amt * 99;                                  /* 12573: 3.5 octaves (q8 steps) */
    if (!wm)
        w += (uint32_t)clamp(pw, -PM_WMAX, PM_WMAX) << 17;

    c1 = yei_cut_glide(&glide, p[P_E6]) + m->cutoff + ((m->envq15 * p[P_ED_FLT]) >> 7) +
         polymod_track(p, yei_key16(t, v) - 60 * 16);
    c1 = clamp(c1, -(127 << 8), 254 << 8);
    if (c0 == -32513)                                   /* (a fresh note) */
        c0 = c1;
    v->s[5] = (int32_t)((uint32_t)glide | (uint32_t)(c1 + 32513) << 15);
    cc = c1;
    pm_coef(&q, c1, k);
    c0 = c1 - c0 > 48 || c0 - c1 > 48 ? c0 : c1;

    for (i = 0; i < n; i++) {
        int32_t b, a, x, y;
        uint32_t inc = ia;
        if (wb == 0u) {
            b = osc_saw(pb, ib);
            x = mulq15(b, mixb) >> 1;
        } else if (wb == 2u) {
            b = osc_pulse(pb, ib, 1u << 31);
            x = mulq15(b, mixb);
            b *= 2;
        } else {
            b = osc_tri(pb);
            x = mulq15(b, mixb) >> 1;
        }
        b += off;
        if (sb)
            inc = pm_exp(ia, mulq15(b, sb));
        ia += (uint32_t)dia;
        if (wm)
            w = (1u << 31) + ((uint32_t)clamp(pw + mulq15(b, wm), -PM_WMAX, PM_WMAX) << 17);
        if (sync && pb < ib) {                          /* B wrapped since the last sample: A starts over there */
            uint32_t d = ib >> 15, tq = d ? pb / d : 0u, i2 = inc >> 15, pre, u;
            int32_t h;
            tq = tq > 32767u ? 32767u : tq;             /* how long ago, Q15 of a sample */
            pre = pa - tq * i2;                         /* where A was then */
            h = pm_plain(pls, 0, w) - pm_plain(pls, pre, w);   /* the step */
            if (pa >= inc)                              /* (A about to wrap by itself: its own is in already) */
                prev += ((h >> 2) * (int32_t)((tq * tq) >> 15)) >> 14;
            pa = tq * i2;
            u = 32767u - tq;
            a = pm_plain(pls, pa, w) - (((h >> 2) * (int32_t)((u * u) >> 15)) >> 14);
        } else {
            a = pm_osc(pls, pa, inc, w);
        }
        pa += inc;
        pb += ib;
        x += a;
        y = prev;
        prev = x;
        x = y;
        if (bl) {
            int32_t d = dc >> 9;
            dc += sync ? x - d : -d;                    /* (sync just off: it lets go) */
            x = clamp(x - d, -65000, 65000);
        }
        if (c0 != c1 && !(i & 7u)) {                    /* a cutoff that moves: four times a block */
            cc = c0 + ((c1 - c0) * (int32_t)(i + 8u)) / (int32_t)n;
            if (!fm)
                pm_coef(&q, cc, k);
        }
        if (fm && !(i & 1u))
            pm_coef(&q, cc + mulq15(b, fm), k);
        x = pm_filter(x, st, &q);
        out[i] += mulq15(mulq15(x, amp_at(m, i)), VOICE_FS) << 1;
    }
    v->ph[0] = pa;
    v->ph[1] = pb;
    for (i = 0; i < 4u; i++)
        v->s[i] = st[i];
    v->s[4] = prev;
    v->s[6] = !sync && dc > -512 && dc < 512 ? 0 : dc;
}

static void polymod_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    if (t->p[PM_LAW])
        pm_render(t, v, out, n, m);
    else
        pm_render_063(t, v, out, n, m);
}

static const preset_t POLYMOD_PRESETS[] = {
    /* name, {WAVA, WAVB, TUNB, MIXB, PMOD, ROUT, CUT, RES}, {A D S R}, fenv, mono (LIVEnPERF's 0..11, as they were;
     * their glide and transpose: POLYMOD_X; 0.6.4: all retuned for the new laws, the envelope times a little longer
     * for the volume's, FILTER ENV half, RES for the same feedback) */
    {"Sync Sweep", {2, 0, 7, 0, 70, 0, 84, 24}, {0, 96, 94, 36}, 10, 1, FX(0, 10, 24, 24)},                  /* P11 */
    {"Poly Brass", {0, 0, 7, 70, 0, 0, 52, 20}, {18, 86, 103, 46}, 22, 0, FX(0, 20, 12, 30)},
    {"Bell Mod", {1, 1, 19, 60, 44, 3, 80, 16}, {0, 78, 64, 68}, 6, 0, FX(0, 20, 30, 50)},
    {"Warm Poly", {0, 3, 12, 0, 18, 3, 60, 14}, {60, 94, 112, 87}, 8, 0, FX(0, 40, 20, 60)},
    {"Init", {0, 0, 7, 60, 0, 0, 70, 16}, {0, 64, 127, 20}, 0, 0, FX(0, 0, 0, 0)},
    /* (LIVEnPERF after 1.2.3, Jim 2026-12-13: more factory sounds; after INIT, so the stored numbers stay) */
    {"Poly Pad", {0, 0, 12, 50, 0, 0, 56, 8}, {70, 94, 116, 87}, 10, 0, FX(0, 40, 20, 60)},
    {"PWM String", {1, 3, 0, 0, 26, 3, 64, 8}, {50, 94, 121, 77}, 5, 0, FX(0, 30, 16, 50)},
    {"Bell Pad", {0, 1, 19, 40, 24, 4, 66, 16}, {40, 94, 103, 96}, 5, 0, FX(0, 30, 30, 60)},
    {"Sync Brass", {2, 0, 5, 0, 36, 0, 60, 16}, {10, 86, 103, 46}, 18, 0, FX(0, 20, 12, 30)},                /* P21 */
    {"Growl Bass", {2, 0, 7, 40, 70, 1, 76, 32}, {0, 76, 94, 24}, 25, 1, FX(0, 0, 0, 6)},
    {"Metal Keys", {1, 1, 24, 40, 50, 3, 70, 16}, {0, 78, 50, 58}, 10, 0, FX(0, 20, 24, 40)},
    {"Sweep Lead", {2, 2, 12, 0, 84, 0, 70, 24}, {2, 86, 112, 40}, 15, 1, FX(0, 0, 30, 26)},
    /* (Yei Edition: J-PRO's group P, banks 2 and 3) */
    {"Oct Brass", {0, 0, 12, 60, 0, 0, 50, 16}, {20, 86, 103, 46}, 23, 0, FX(0, 20, 12, 30)},
    {"Scream Syn", {2, 0, 0, 0, 110, 0, 84, 36}, {0, 86, 103, 36}, 15, 1, FX(0, 0, 26, 24)},
    {"80s Sync", {2, 2, 0, 40, 64, 0, 80, 16}, {2, 78, 94, 36}, 10, 1, FX(0, 10, 24, 24)},
    {"Strings 5", {1, 3, 0, 0, 20, 3, 70, 8}, {60, 94, 121, 87}, 4, 0, FX(0, 40, 16, 56)},
    {"Glass Bell", {1, 1, 24, 30, 110, 1, 95, 8}, {0, 86, 0, 90}, 0, 0, FX(0, 20, 30, 56)},                 /* P31 */
    {"Clav 5", {1, 0, 12, 40, 0, 0, 80, 24}, {0, 82, 0, 24}, 25, 0, FX(0, 0, 10, 16)},
    {"Choir Pad", {0, 3, 20, 0, 15, 4, 58, 34}, {60, 94, 112, 87}, 10, 0, FX(0, 40, 20, 60)},
    {"Fifth Stab", {0, 0, 7, 60, 0, 0, 56, 24}, {0, 70, 50, 26}, 28, 0, FX(0, 10, 16, 24)},
    {"Pluck 5", {1, 1, 12, 40, 0, 0, 82, 8}, {0, 84, 0, 70}, 15, 0, FX(0, 20, 24, 40)},
    {"Wow Bass", {0, 0, 12, 60, 0, 0, 30, 50}, {0, 70, 77, 24}, 30, 1, FX(0, 0, 0, 6)},
    {"Pulse Bass", {1, 2, 12, 50, 0, 0, 40, 24}, {0, 70, 86, 20}, 20, 1, FX(0, 0, 0, 6)},
    {"Wah Chord", {0, 3, 30, 0, 30, 4, 60, 40}, {0, 64, 127, 36}, 0, 0, FX(0, 20, 16, 30)},
};
#define POLYMOD_GL(g) P_GLIDE + 1, (g)   /* ms an octave (voice.c gl_rate): 30 39, 35 49, 38 56 */
#define POLYMOD_LV(trim) P_LEVEL + 1, 104 + (trim)
/* (Yei Edition) the rest of each preset, as LADDER_X (eng_ladder.c) */
static const yei_px_t POLYMOD_X[NELEM(POLYMOD_PRESETS)] = {
    {{POLYMOD_GL(30), POLYMOD_LV(-9)}},                         /* SYNC SWEEP */
    {{POLYMOD_LV(-22)}},                                         /* POLY BRASS */
    {{POLYMOD_LV(-9)}},                                         /* BELL MOD */
    {{POLYMOD_LV(-17)}},                                          /* WARM POLY */
    {{POLYMOD_LV(-24)}},                                         /* INIT */
    {{POLYMOD_LV(-25)}},                                         /* POLY PAD */
    {{POLYMOD_LV(-23)}},                                         /* PWM STRING */
    {{POLYMOD_LV(-20)}},                                         /* BELL PAD */
    {{POLYMOD_LV(-18)}},                                          /* SYNC BRASS */
    {{P_TRANS + 1, -24, POLYMOD_LV(-6)}},                       /* GROWL BASS */
    {{POLYMOD_LV(-7)}},                                         /* METAL KEYS */
    {{POLYMOD_GL(38), POLYMOD_LV(-8)}},                         /* SWEEP LEAD */
    {{POLYMOD_LV(-22)}},                                         /* OCT BRASS */
    {{POLYMOD_GL(35), POLYMOD_LV(-8)}},                          /* SCREAM SYN */
    {{POLYMOD_GL(30), POLYMOD_LV(-9)}},                          /* 80S SYNC */
    {{P_LD_PIT + 1, 1, P_LRATE + 1, 84, POLYMOD_LV(-23)}},       /* STRINGS 5 */
    {{POLYMOD_LV(-9)}},                                         /* GLASS BELL */
    {{P_ED_FX + 1, 44, POLYMOD_LV(-12)}},                                          /* CLAV 5 */
    {{POLYMOD_LV(-17)}},                                         /* CHOIR PAD */
    {{POLYMOD_LV(-19)}},                                          /* FIFTH STAB */
    {{POLYMOD_LV(-12)}},                                          /* PLUCK 5 */
    {{P_TRANS + 1, -24, POLYMOD_LV(-3)}},                       /* WOW BASS */
    {{P_TRANS + 1, -24, P_ED_FX + 1, 20, POLYMOD_LV(-2)}},                       /* PULSE BASS */
    {{POLYMOD_LV(-17)}},                                          /* WAH CHORD */
};
/* (0.6.4) .. and its filter envelope, POLY MOD's (PM_FATK DEC SUS REL), and KEY TRACK (PM_TRK) */
static const uint8_t POLYMOD_FE[NELEM(POLYMOD_PRESETS)][5] = {
    {0, 106, 30, 60, 0},       /* SYNC SWEEP */
    {50, 92, 86, 50, 0},       /* POLY BRASS */
    {0, 86, 40, 74, 2},        /* BELL MOD */
    {66, 98, 100, 86, 0},      /* WARM POLY */
    {0, 84, 64, 50, 0},        /* INIT */
    {80, 102, 100, 88, 0},     /* POLY PAD */
    {60, 96, 100, 78, 0},      /* PWM STRING */
    {50, 100, 80, 96, 2},      /* BELL PAD */
    {46, 94, 72, 50, 0},       /* SYNC BRASS */
    {0, 86, 70, 40, 0},        /* GROWL BASS */
    {0, 82, 30, 60, 2},        /* METAL KEYS */
    {76, 112, 40, 60, 0},      /* SWEEP LEAD */
    {54, 94, 82, 50, 0},       /* OCT BRASS */
    {0, 110, 50, 50, 0},       /* SCREAM SYN */
    {0, 98, 0, 50, 0},         /* 80S SYNC */
    {66, 96, 100, 86, 0},      /* STRINGS 5 */
    {0, 90, 0, 90, 2},         /* GLASS BELL */
    {0, 80, 0, 30, 2},         /* CLAV 5 */
    {70, 98, 96, 86, 0},       /* CHOIR PAD */
    {0, 78, 24, 30, 0},        /* FIFTH STAB */
    {0, 82, 0, 70, 2},         /* PLUCK 5 */
    {56, 84, 60, 30, 0},       /* WOW BASS */
    {0, 80, 60, 30, 0},        /* PULSE BASS */
    {0, 84, 64, 50, 0},        /* WAH CHORD */
};
static void polymod_preset_x(int16_t *p, uint32_t pi)
{
    uint32_t i;
    for (i = 0; i < 4u; i++)
        p[PM_FATK + i] = POLYMOD_FE[pi][i];
    p[PM_TRK] = POLYMOD_FE[pi][4];
    p[PM_LAW] = 1;
}
#undef POLYMOD_GL
#undef POLYMOD_LV

/* (polymod_spread: engines.c yei_uni_spread, Yei Edition: voice.c has moved ph[0] already) */

static const engine_t ENG_POLYMOD = {
    .name = "POLYMOD",
    .page_title = {"OSC", "MOD+FLT"},
    .edit = {
        {"WAVA", F_ENUM, 0, 3, 0, N_PM_WA, 0},
        {"WAVB", F_ENUM, 0, 3, 0, N_PM_WB, 0},
        {"TUNB", F_INT, 0, 36, 7, 0, "st"},
        {"MIXB", F_PCT, 0, 127, 60, 0, 0},
        {"PMOD", F_PCT, 0, 127, 0, 0, 0},
        {"ROUT", F_ENUM, 0, 5, 0, N_PM_RT, 0},
        {"CUT", F_CUTOFF, 0, 127, 70, 0, 0},
        {"RES", F_PCT, 0, 127, 20, 0, 0},
    },
    .presets = POLYMOD_PRESETS,
    .npresets = NELEM(POLYMOD_PRESETS),
    .knob = {P_E4, P_E6, P_E7, P_REL},
    .poly = 5,                     /* (Yei Edition: J-PRO, five voices; LIVEnPERF: 0, all) */
    .note_on = polymod_note_on,
    .amp = polymod_amp,
    .render = polymod_render,
};
