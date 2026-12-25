/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* REED (LIVEnPERF after 1.3, Jim 2026-12-13, lot B): the free reeds, accordion, bandoneon and harmonica (cumbia,
 * Latin American folk, tango). A free reed is a narrow pulse that brightens with the air's pressure; an accordion
 * sounds several reeds a key (its registers), some tuned apart so they beat (the musette's wet tremolo). Each reed
 * a polyBLEP pulse (dsp.c osc_pulse), its width from the pressure and BRIG; the bellows' pressure a slow follower of
 * the velocity (an accordion's note swells with the bellows); air noise; the bellows shaken (a tremolo); the
 * cabinet a 2-pole low-pass (dsp.c tsvf).
 *   REG   the register: 8' (one reed), 16' (an octave down), 16+8, MUSET (three at 8', the outer two detuned),
 *         MASTR (16, 8, 8 detuned, 4), BANDO (8 and 4: the bandoneon's octave pair), HARMO (one reed, more air)
 *   DTUN  the detune of the beating reeds (0 dry .. ~35 cents)
 *   BRIG  the reed's brightness (the pulse's width)
 *   AIR   the air noise
 *   BELW  the bellows: how slowly the pressure follows the note (0 at once .. ~0.4 s)
 *   SHKE  the bellows shaken: a tremolo (0 off; depth and rate)
 *   CUT   the low-pass; RES its resonance
 * State: the part's arena (engines.c eng_arena_of): each voice's four reed phases, the shake's phase, the noise and
 * its filter; voice_t s[0..1] the low-pass, s[2] the pressure (Q15). Cost: up to four pulses a sample: REED_POLY. */
#ifndef REED_POLY
#define REED_POLY 8u
#endif
#define REED_RANKS 4
/* the registers: up to 4 reeds, each an octave code (0: x0.5, 1: x1, 2: x2) and a detune sign (in half DTUNs) */
static const int8_t REED_REG[7][REED_RANKS][2] = {
    {{1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},          /* 8' */
    {{0, 0}, {-1, 0}, {-1, 0}, {-1, 0}},          /* 16' */
    {{0, 0}, {1, 0}, {-1, 0}, {-1, 0}},           /* 16 + 8 */
    {{1, -2}, {1, 0}, {1, 2}, {-1, 0}},           /* MUSETTE */
    {{0, 0}, {1, 0}, {1, 2}, {2, 0}},             /* MASTER */
    {{1, 0}, {2, 1}, {-1, 0}, {-1, 0}},           /* BANDONEON */
    {{1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},          /* HARMONICA */
};
static const int16_t REED_GAIN[REED_RANKS + 1] = {0, 32767, 23170, 18919, 16384};   /* 1 / sqrt(reeds) */
static const char *const N_REED_REG[] = {"8'", "16'", "16+8", "MUSET", "MASTR", "BANDO", "HARMO"};

typedef struct {
    uint32_t ph[REED_RANKS], sh;
    int32_t ns, n1, n2;
} reed_vc_t;
typedef struct { reed_vc_t v[NVOICE]; } reed_part_t;
static reed_vc_t *reed_of(track_t *t, voice_t *v)
{
    return &((reed_part_t *)eng_arena_of(t, ENGI_REED))->v[(uint32_t)(v - t->v) % NVOICE];
}

static void reed_note_on(track_t *t, voice_t *v)
{
    reed_vc_t *V = reed_of(t, v);
    uint32_t k;
    if (!V->ns) {                                   /* (a fresh arena: the reeds spread, then free running) */
        for (k = 0; k < REED_RANKS; k++)
            V->ph[k] = (k + 1u) * 0x9E3779B9u ^ (uint32_t)(v - t->v) * 0x7F4A7C15u;
        V->ns = (int32_t)(0x2545F491u ^ (uint32_t)(v - t->v) * 0x9E3779B9u) | 1;
        V->sh = (uint32_t)(v - t->v) * 0x1F000000u;
    }
    if (!v->env && !v->env_out) {                   /* (a note into a sounding voice keeps the bellows' pressure; 2.4,
                                                     * Auditor: and the filters, cleared they were a click) */
        v->s[0] = v->s[1] = v->s[2] = 0;
        V->n1 = V->n2 = 0;
    }
}

static void reed_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    reed_vc_t *V = reed_of(t, v);
    uint32_t i, k, r = (uint32_t)p[P_E0] % 7u, nr = 0, ph[REED_RANKS], ik[REED_RANKS], pw, inc = m->inc;
    int32_t x[CTL];                                 /* the ranks' sum (not cleared: libc.c's memset goes byte by byte) */
    int32_t d = p[P_E1] * 5, pr = v->s[2], tgt = 18000 + v->vel * 115, kb, air = p[P_E3] * 150, g, ic1 = v->s[0];
    int32_t ic2 = v->s[1], n1 = V->n1, n2 = V->n2, ns = V->ns, sh = p[P_E5], trem = 32767, bq;
    tsvf_t c;
    kb = 32767 / (1 + p[P_E4] * p[P_E4] / 29);      /* the bellows: a follower per block */
    pr += (int32_t)(((int64_t)(tgt - pr) * kb) >> 15);
    pr = clamp(pr, 0, 32767);
    if (r == 6u)
        air += 6000;                                /* HARMO: the breath you hear */
    bq = mulq15(p[P_E2] * 258, 16384 + (pr >> 1));  /* brightness: BRIG, more with the pressure */
    pw = 0x80000000u - (uint32_t)bq * 49806u;       /* width 50 % .. ~12 % */
    if (r == 6u)
        pw -= pw >> 2;
    for (k = 0; k < REED_RANKS; k++) {
        int32_t o = REED_REG[r][k][0], s = REED_REG[r][k][1];
        uint32_t f;
        if (o < 0)
            break;
        f = o == 0 ? inc >> 1 : o == 2 ? inc << 1 : inc;
        ik[nr] = f + (uint32_t)(int32_t)(((int64_t)f * ((d * s) >> 1)) >> 15);
        ph[nr] = V->ph[k];
        nr++;
    }
    if (sh) {                                       /* the shake: ~3.5 .. 8 Hz, its depth from SHKE */
        V->sh += (uint32_t)(3500u + (uint32_t)sh * 35u) * 97u * CTL;   /* mHz x 2^32 / 44100000 */
        trem = 32767 - mulq15(sh * 120, 16384 + (sine_i(V->sh) >> 1));
    }
    g = mulq15(mulq15(REED_GAIN[nr], 16384 + (pr >> 1)), trem);
    tsvf_coef(&c, (p[P_E6] << 8) + m->cutoff + ((48 * (v->pitch16 - 60 * 16)) >> 4), p[P_E7]);
    for (k = 0; k < nr; k++) {
        uint32_t q = ph[k], iq = ik[k];
        if (!k)                                     /* (every register has a rank) */
            for (i = 0; i < n; i++, q += iq)
                x[i] = osc_pulse(q, iq, pw);
        else
            for (i = 0; i < n; i++, q += iq)
                x[i] += osc_pulse(q, iq, pw);
        ph[k] = q;
    }
    for (i = 0; i < n; i++) {
        int32_t s, z;
        s = mulq15(x[i], g);
        if (air) {                                  /* the air: a band of noise, with the pressure */
            z = (int32_t)noise32(&ns) >> 17;
            n1 += (z - n1) >> 1;
            n2 += (n1 - n2) >> 4;
            s += mulq15(n1 - n2, mulq15(air, pr));
        }
        out[i] += mulq15(mulq15(tsvf_lp(&c, s, &ic1, &ic2), amp_at(m, i)), VOICE_FS) << 1;
    }
    for (k = 0, nr = 0; k < REED_RANKS && REED_REG[r][k][0] >= 0; k++)
        V->ph[k] = ph[nr++];
    for (; k < REED_RANKS; k++)
        V->ph[k] += inc * n;
    v->s[0] = ic1, v->s[1] = ic2, v->s[2] = pr;
    V->n1 = n1, V->n2 = n2, V->ns = ns;
}

static void reed_spread(track_t *t, voice_t *v, uint32_t r)
{
    reed_vc_t *V = reed_of(t, v);
    uint32_t k;
    for (k = 0; k < REED_RANKS; k++)
        V->ph[k] += r * (k + 1u);
}

static const preset_t REED_PRESETS[] = {
    /* name, {REG, DTUN, BRIG, AIR, BELW, SHKE, CUT, RES}, {A D S R}, fenv, mono */
    {"CUMBIA ACC", {3, 50, 80, 10, 30, 0, 100, 0}, {4, 64, 127, 14}, 0, 0, FX(0, 0, 0, 5)},
    {"MUSETTE", {3, 80, 70, 10, 40, 0, 96, 0}, {6, 64, 127, 16}, 0, 0, FX(0, 0, 0, 5)},
    {"MASTER ACC", {4, 40, 80, 8, 30, 0, 104, 0}, {4, 64, 127, 14}, 0, 0, FX(0, 0, 0, 5)},
    {"BANDONEON", {5, 12, 60, 14, 60, 0, 88, 10}, {14, 64, 127, 24}, 0, 0, FX(0, 0, 0, 6)},
    {"TANGO BAND", {5, 18, 76, 12, 40, 0, 96, 0}, {6, 64, 127, 14}, 0, 0, FX(0, 0, 0, 5)},
    {"BLUES HARP", {6, 0, 90, 30, 30, 20, 92, 20}, {6, 64, 127, 18}, 0, 1, FX(10, 0, 0, 5)},
    {"FOLK HARP", {6, 0, 70, 24, 50, 0, 84, 10}, {10, 64, 127, 20}, 0, 0, FX(0, 0, 0, 6)},
    {"CLARINET", {0, 0, 30, 8, 50, 0, 80, 0}, {10, 64, 127, 18}, 0, 0, FX(0, 0, 0, 6)},
    {"BASSOON", {1, 0, 50, 6, 40, 0, 70, 0}, {8, 64, 127, 18}, 0, 0, FX(0, 0, 0, 5)},
    {"SHAKE ACC", {2, 30, 70, 10, 30, 70, 96, 0}, {4, 64, 127, 14}, 0, 0, FX(0, 0, 0, 5)},
    {"REED ORGAN", {2, 20, 40, 4, 80, 0, 76, 0}, {20, 64, 127, 30}, 0, 0, FX(0, 10, 0, 12)},
    {"INIT", {0, 0, 64, 0, 0, 0, 100, 0}, {0, 64, 127, 16}, 0, 0, FX(0, 0, 0, 0)},
};

static const engine_t ENG_REED = {
    "REED", {"REEDS", "BELLOWS"},
    {
        {"REG", F_ENUM, 0, 6, 0, N_REED_REG, 0},
        {"DTUN", F_PCT, 0, 127, 40, 0, 0},
        {"BRIG", F_PCT, 0, 127, 64, 0, 0},
        {"AIR", F_PCT, 0, 127, 0, 0, 0},
        {"BELW", F_PCT, 0, 127, 0, 0, 0},
        {"SHKE", F_PCT, 0, 127, 0, 0, 0},
        {"CUT", F_CUTOFF, 0, 127, 100, 0, 0},
        {"RES", F_PCT, 0, 127, 0, 0, 0},
    },
    REED_PRESETS, sizeof(REED_PRESETS) / sizeof(REED_PRESETS[0]), 1, reed_note_on, reed_render,
    0xFD20, {P_E0, P_E2, P_E4, P_E6}, REED_POLY, 0, 0, 0, 0, 0, reed_spread, 0,
};
