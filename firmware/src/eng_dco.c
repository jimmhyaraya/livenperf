/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* J-106 (LIVEnPERF 2.6), ENGI_DCO: the J Edition's engine (shared/engines/je_106.c: Jr-106's voice, GPL-3.0, Fabio Lopes
 * Music; the KR-106's constants, GPL-3.0, Karl LaRocca and David Mansfield), as LIVEnPERF's pages have it (UX, 2026-12-23):
 * EDIT 1 WAVE PWM SUB NOIS, EDIT 2 HPF CUT RES CHOR (its own chorus: P_CHOR stays the CHORUS send), EDIT 3 KYBD VCA. ATK DEC REL
 * and the LFO's RATE and DELAY are the 106's sliders (0..100 %), not times: its envelope and LFO are its voice CPU's
 * (ENV SYNC, LFO SYNC: note values, the common ones). voice.c keeps no part of it: the envelope is made in .amp (the filter's in .fenv),
 * the LFO in .block over the common one's. The state is the part's arena (dco_part_t).
 * The original's 256 factory patches stay in the J Edition. */
#define JUNO_WAVE P_E0
#define JUNO_PWM P_E1
#define JUNO_SUB P_E2
#define JUNO_NOISE P_E3
#define JUNO_HPF P_E4
#define JUNO_CUTF P_E5
#define JUNO_RES P_E6
#define DCO_CHOR P_E7
#define JUNO_KYBD P_X0
#define JUNO_VCA P_X1
#define JUNO_PWM_SUM 1
#define JUNO_POLY 6                                   /* the voices, as this engine's before 2.6 (and the 106's) */
#define JUNO_MEM(t) eng_arena_of(t, ENGI_DCO)
#include "../../shared/engines/je_106.c"

typedef struct {
    juno_part_t j;                                    /* the shared engine's (first: JUNO_MEM) */
    int32_t lfo, now, fade, vib;                      /* this block's LFO as track_render has it, and the 106's (0 in DELAY's
                                                       * silence); its DELAY; the vibrato to add */
    int32_t rnd;                                      /* S&H's own noise (libc.c's rng draws stay track_lfo_tick's) */
    int32_t fix;                                      /* a step still to smooth (juno_drain) */
    int32_t nx[NVOICE];                               /* where each voice's last two samples point to */
    uint16_t e[NVOICE], lev[NVOICE], ref[NVOICE];     /* each voice's envelope, its level, the level its key held */
    uint8_t st[NVOICE], re;                           /* its stage; bit per voice: drained while it sounded */
} dco_part_t;
static dco_part_t *dco_of(const track_t *t) { return (dco_part_t *)eng_arena_of(t, ENGI_DCO); }
static int32_t lfo_wave(track_t *t, uint32_t ph);     /* (voice.c) */

static void dco_note_on(track_t *t, voice_t *v)
{
    dco_part_t *M = dco_of(t);
    uint32_t k = (uint32_t)(v - t->v) % NVOICE;
    int32_t s7 = v->s[7];
    int was = v->env || v->env_out;                   /* (it sounds: its envelope and its filter go on) */
    juno_note_on(t, v);
    if (was)
        v->s[7] = s7;
    else
        M->lev[k] = 0;
    M->e[k] = (uint16_t)(v->env >> 10);
    M->st[k] = 1;
    if (!t->lfo_fade)                                 /* (trk_note_on: the first key after none; dco_block keeps it >= 1) */
        juno_lfo_rest(t), M->fade = 0;
    M->re &= (uint8_t)~(1u << k);
    if (juno_drain(t, v) && v->env_out)
        M->re |= (uint8_t)(1u << k);
}

/* the LFO as the 106's CPU makes it, over track_lfo_tick's (its step of the phase taken back) */
static void dco_block(track_t *t)
{
    dco_part_t *M = dco_of(t);
    const int16_t *p = t->p;
    M->lfo = mulq15(M->j.loop.lfo >> 8, M->fade);
    M->now = M->fade > 1 ? M->lfo : 0;
    M->vib = juno_vib(M->now, p[P_LD_PIT]) - ((M->lfo * p[P_LD_PIT] * 3) >> 7);
    juno_loop_adv(t);
    if (!p[P_LSYNC]) {
        uint32_t ph = t->lfo_ph - LFO_INC[p[P_LRATE] & 127];
        t->lfo_ph = ph + (M->j.loop.tick ? juno_lfo_inc(t) : 0u);
        if (!M->rnd || t->lfo_ph < ph) {
            if (!M->rnd)
                M->rnd = 0x2468ACE + (int32_t)(t - trk);
            noise32(&M->rnd);
        }
        t->lfo_rnd = (uint32_t)M->rnd;
    }
    t->lfo_val = lfo_wave(t, t->lfo_ph);
    if (p[P_LPOL])
        t->lfo_val = (t->lfo_val + 32768) >> 1;
    juno_lfo_smooth(t);
    t->lfo_fade = M->fade;
    juno_lfo_fade(t);
    M->fade = t->lfo_fade += !t->lfo_fade;            /* (never 0 but by trk_note_on) */
}

/* the 106's envelope in place of env_tick's (which ran: put back), through its VCA; ENV SYNC: env_tick's. Then the J Edition's
 * limits (its voice.c voice_soft): up in no less than two blocks, down from the held level in no less than three (GATE, REL 0,
 * the VCA's switch: no click) */
static int32_t dco_amp(track_t *t, voice_t *v, int32_t adsr)
{
    dco_part_t *M = dco_of(t);
    uint32_t k = (uint32_t)(v - t->v) % NVOICE;
    int32_t a, a0 = M->lev[k], lo;
    if (v->stage == 4u || (!v->active && M->st[k] == 4u)) {   /* given up: out over KILL_BLOCKS */
        M->st[k] = 4;
        return M->lev[k] = (uint16_t)(v->active ? a0 >> 1 : 0);
    }
    if (t->p[P_ESYNC]) {
        v->s[7] = adsr << 9;
        v->s[3] &= ~32768;
    } else {
        v->stage = v->gate ? (M->st[k] == 2u ? 2u : 1u) : 3u;
        v->active = 1;
        v->env = (int32_t)M->e[k] << 10;
        adsr = juno_env(t, v);
    }
    a = juno_amp(t, v, adsr);
    if (a > a0 + 16384)
        a = a0 + 16384;
    lo = a0 - (v->gate ? 16384 : M->ref[k] / 3 + 1);
    if (a < lo)
        a = lo;
    if (v->gate)
        M->ref[k] = (uint16_t)a;
    if (a > 0 && !v->active)                          /* (its envelope is over: one more block) */
        v->active = 1, v->stage = 3;
    M->st[k] = v->stage;
    M->e[k] = (uint16_t)(v->env >> 10);
    return M->lev[k] = (uint16_t)a;
}
static int32_t dco_fenv(track_t *t, voice_t *v, int32_t env)   /* (the VCF follows the envelope, not the VCA: GATE too) */
{
    (void)t, (void)env;
    return v->s[7] >> 9;
}

static void dco_render_x(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m, int m_vs)   /* (LIVEnPERF: m_vs) */
{
    dco_part_t *M = dco_of(t);
    const int16_t *p = t->p;
    uint32_t k = (uint32_t)(v - t->v) % NVOICE;
    int32_t b0 = out[0], b1 = 2 * out[n - 1u] - out[n - 2u];
    vmod_t q = *m;
    /* voice.c's LFO and ENV made the 106's; what else moves the cutoff and the width (the accent, AFTERTOUCH) stays */
    q.cutoff += juno_cut_mod(p, M->now, m->envq15) - ((M->lfo * p[P_LD_FLT]) >> 7) - ((m->envq15 * p[P_ED_FLT]) >> 7);
    q.shape += ((M->now * p[P_LD_SHP]) >> 7) + (((M->j.loop.pwm >> 8) - M->now) * p[P_LD_SHP] >> 7) - ((M->lfo * p[P_LD_SHP]) >> 7);   /* (its PWM does not wait for DELAY) */
    if (M->vib) {
        int32_t f = m->fine + (((M->vib & 255) * 948) >> 14);
        q.inc = pitch_inc((uint32_t)clamp(m->pitch16 + (M->vib >> 8), 0, 2047));
        q.inc += (uint32_t)((int32_t)(q.inc >> 12) * f);
    }
    juno_render(t, v, out, n, &q);
    if (!m_vs && ((M->re >> k) & 1u)) {                /* (LIVEnPERF: not a voice core 1 renders: dco_vs_ok) */
        M->re &= (uint8_t)~(1u << k);
        M->fix += M->nx[k] - (out[0] - b0);
    }
    M->nx[k] = 2 * out[n - 1u] - out[n - 2u] - b1;
}
static void dco_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m) { dco_render_x(t, v, out, n, m, 0); }
/* LIVEnPERF (fx.c vsp): a voice the second core may render while this core renders the part's others: all it writes is
 * its own (voice_t, and its own places in nx[] and juno_part_t.nf[]); the part's (re, fix) only this core's voices touch.
 * Not a voice drained under a note: its step goes into the part's fix */
static int dco_vs_ok(const track_t *t, const voice_t *v)
{
    return !((dco_of(t)->re >> ((uint32_t)(v - t->v) % NVOICE)) & 1u);
}
static void dco_render_vs(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m) { dco_render_x(t, v, out, n, m, 1); }

/* the part's voices: the chorus, its two lines averaged into the part's block (mono until its PAN), their half difference into its side
 * channel (eng_bbd.c bbd_side) */
static void dco_post(track_t *t, int32_t *out, uint32_t n)
{
    dco_part_t *M = dco_of(t);
    uint32_t i, ti = (uint32_t)(t - trk) % BBD_NSIDE, mode = (uint32_t)t->p[DCO_CHOR] & 3u, on = mode | M->j.ch.pm;
    int32_t *sd = bbd_side[ti];
    for (i = 0; M->fix && i < n; i++) {               /* (~4 ms, as the J Edition's voice_smooth) */
        out[i] += M->fix;
        M->fix -= (M->fix + (M->fix > 0 ? 63 : 0)) >> 6;
    }
    juno_chorus(&M->j.ch, mode, 2u, out, out, sd, n);
    if (!on)
        return;
    for (i = 0; i < n; i++) {
        int32_t l = out[i], r = sd[i];
        out[i] = (l + r) >> 1;
        sd[i] = (l - r) >> 1;
    }
    bbd_side_on[ti] = 1;
}
static void dco_rest(track_t *t)                      /* (voice.c engine_block: the old sound not in the new one's chorus) */
{
    dco_part_t *M = dco_of(t);
    memset(M->j.ch.buf, 0, sizeof M->j.ch.buf);
    memset(M->j.ch.lp, 0, sizeof M->j.ch.lp);
    M->j.ch.pm = 0;
    M->fix = 0;
}

static void dco_spread(track_t *t, voice_t *v, uint32_t r)
{
    (void)t;
    v->ph[0] += r;
    v->ph[1] += r >> 1;
}

/* A USER sound of before 2.6 (PLS SAW SUB NOIS HPF CUT RES CHOR; ATK DEC REL, the LFO's RATE and FADE times). Its times to
 * the nearest slider; what the 106 does not reach: ATK over 3.3 s, a vibrato over 4 semitones, LFO DEST FLT over half
 * its travel, the LFO over 29.5 Hz. SAW's level goes to TRIM */
#define DCO_TRIM(cho) ((cho) ? 7 : 10)                /* the old engine's level over the new one's, 1/2 dB */
static int32_t dco_abs(int32_t x) { return x < 0 ? -x : x; }
static int16_t dco_decay(int32_t ms10)               /* DEC, REL: the slider that falls to 10 % as soon (x = ln 10 / its loops) */
{
    int32_t x = 12777021 / ms10, m, i, b = 0;         /* (Q16) */
    if (x > 131072)
        x = 131072;
    m = (int32_t)(((uint32_t)(131072 - x) << 13) / (uint32_t)((131072 + x) >> 3)) + 9;   /* e^-x, Q16; + the cut to whole numbers */
    for (i = 1; i < 128; i++)
        if (dco_abs((int32_t)jenv_dr((uint32_t)(i)) - m) < dco_abs((int32_t)jenv_dr((uint32_t)(b)) - m))
            b = i;
    return (int16_t)b;
}
UI_SMALL static void dco_from25(int16_t *p)
{
    int32_t pls = p[P_E0], saw = p[P_E1], sh = p[P_ED_SHP], ld = dco_abs(p[P_LD_SHP]), i, w, b;
    p[JUNO_WAVE] = (int16_t)(pls > 0 ? (saw > 0 ? 2 : 1) : saw > 0 ? 0 : 3);
    w = pls > 0 ? pls - 1 : 0;
    ld = (ld * 141 + 128) >> 8;                       /* (half) the LFO's sweep of the width, in PWM's steps: both ways round it .. */
    p[P_LD_SHP] = (int16_t)clamp(ld > w ? w + ld : 2 * ld, 0, 63);   /* .. now up from its start */
    p[JUNO_PWM] = (int16_t)clamp(w - ld, 0, 127);
    p[P_ED_SHP] = (int16_t)((-sh * 141) / 256);       /* (the pulse's other side: ENV and the pressure the other way) */
    if (LNP_AT_DST(p[P_AT]) == LNP_AT_SHAPE)
        p[P_AT] = LNP_AT_PACK(LNP_AT_SENS(p[P_AT]), LNP_AT_SHAPE, -LNP_AT_AMT(p[P_AT]) * 141 / 256);
    p[P_ED_FLT] = (int16_t)((p[P_ED_FLT] + (p[P_ED_FLT] > 0)) >> 1);   /* (the 106's ENV and LFO reach: twice, half) */
    p[P_LD_FLT] = (int16_t)clamp(2 * p[P_LD_FLT], -64, 63);
    w = dco_abs(p[P_LD_PIT]) * 768;                   /* the vibrato, 1/4096 semitone */
    for (i = b = 0; i < 64; i++)
        if (dco_abs(juno_vib(32767, i) - w) < dco_abs(juno_vib(32767, b) - w))
            b = i;
    p[P_LD_PIT] = (int16_t)(p[P_LD_PIT] < 0 ? -b : b);
    if (!p[P_ESYNC]) {
        w = 16383 * 42 / (int32_t)TIME_MS_X10[p[P_ATK] & 127];   /* the step a loop that takes ATK's time */
        for (i = b = 0; i < 128; i++)
            if (dco_abs((int32_t)jenv_atk((uint32_t)(i)) - w) < dco_abs((int32_t)jenv_atk((uint32_t)(b)) - w))
                b = i;
        p[P_ATK] = (int16_t)b;
        p[P_DEC] = dco_decay((int32_t)TIME_MS_X10[p[P_DEC] & 127]);
        p[P_REL] = dco_decay((int32_t)TIME_MS_X10[p[P_REL] & 127]);
    }
    w = p[P_LFADE] ? (int32_t)TIME_MS_X10[p[P_LFADE] & 127] / 84 : 0;   /* FADE: DELAY half way as soon, in loops */
#define DCO_HALF(i) ((i ? 16384 / (int32_t)jenv_atk((uint32_t)(i)) : 0) + 32640 / JLFO_RAMP[(i) >> 4])
    for (i = b = 0; w && i < 128; i++)
        if (dco_abs(DCO_HALF(i) - w) < dco_abs(DCO_HALF(b) - w))
            b = i;
#undef DCO_HALF
    p[P_LFADE] = (int16_t)b;
    w = 59053 / (int32_t)LFO_HZ_X1000[p[P_LRATE] & 127];
    for (i = b = 0; i < 128; i++)
        if (dco_abs((int32_t)jlfo_pass((uint32_t)(i)) - w) < dco_abs((int32_t)jlfo_pass((uint32_t)(b)) - w))
            b = i;
    p[P_LRATE] = (int16_t)b;
    for (i = 0; saw > 0 && saw < 100 && i < 12; i++)  /* SAW's level under the whole: about 1/2 dB a step */
        saw = saw * 271 / 256 + 1;
    p[P_ED_FX] = (int16_t)clamp(p[P_ED_FX] + DCO_TRIM(p[DCO_CHOR]) - (p[JUNO_WAVE] == 0 ? i : 0), -64, 63);
    p[JUNO_KYBD] = 64;
    p[JUNO_VCA] = 0;
}

static const char *const N_DCO_WAVE[] = {"SAW", "PLS", "S+P", "OFF"};
static const char *const N_DCO_HPF[] = {"0", "1", "2", "3"};
static const char *const N_DCO_CH[] = {"OFF", "I", "II", "I+II"};
static const char *const N_DCO_VCA[] = {"ENV", "GATE"};

static const preset_t DCO_PRESETS[] = {
    /* (2.6: the J Edition's list for this engine, dry; a number 2.5 had keeps a sound of its job.) name, {WAVE, PWM, SUB, NOIS,
     * HPF, CUT, RES, CHOR}, {A D S R} (sliders), fenv, mono (HPF: 0 boost, 1 flat) */
    {"PULSE HAZE", {1, 0, 0, 0, 2, 70, 4, 3}, {74, 60, 118, 86}, 0, 0, FX(0, 0, 0, 0),
     XP(P_LRATE + 1, 30, P_LD_SHP + 1, 46, P_LWAVE + 1, 1)},
    {"NASAL BASS", {1, 108, 64, 0, 1, 44, 72, 0}, {0, 54, 40, 14}, 22, 0, FX(0, 0, 0, 0),
     XP(P_TRANS + 1, -12)},
    {"WIDE STRNG", {0, 0, 0, 0, 2, 66, 0, 1}, {5, 33, 120, 13}, 4, 0, FX(0, 0, 0, 0)},   /* (2.5's, not listed: ui.c) */
    {"HARD STAB", {2, 60, 120, 14, 2, 38, 66, 2}, {0, 40, 20, 26}, 40, 0, FX(0, 0, 0, 0)},
    {"REED KEYS", {1, 104, 0, 0, 2, 40, 96, 2}, {0, 66, 28, 24}, 20, 0, FX(0, 0, 0, 0)},
    {"INIT", {0, 0, 0, 0, 1, 70, 10, 1}, {0, 20, 127, 6}, 0, 0, FX(0, 0, 0, 0)},
    {"CHORUS PAD", {0, 0, 40, 0, 1, 60, 10, 3}, {40, 33, 115, 33}, 7, 0, FX(0, 0, 0, 0)},   /* (2.5's, not listed: ui.c) */
    {"LOW MIST", {2, 40, 127, 12, 1, 40, 36, 2}, {66, 96, 104, 100}, 4, 0, FX(0, 0, 0, 0),
     XP(P_LRATE + 1, 16, P_LD_FLT + 1, 12, P_LD_SHP + 1, 24, P_LWAVE + 1, 1)},
    {"HOUSE CHRD", {0, 0, 30, 0, 1, 80, 30, 2}, {0, 18, 50, 0}, 30, 0, FX(0, 0, 0, 0)},   /* (2.5's, not listed: ui.c) */
    {"SONG LEAD", {2, 94, 0, 0, 2, 46, 82, 0}, {10, 74, 90, 30}, 18, 0, FX(0, 0, 0, 0),
     XP(P_LRATE + 1, 76, P_LFADE + 1, 54, P_LD_PIT + 1, 11, P_LWAVE + 1, 1)},
    {"WOOD KEYS", {1, 92, 120, 0, 1, 22, 58, 1}, {0, 54, 0, 46}, 30, 0, FX(0, 0, 0, 0)},
    {"SQUARE BAS", {1, 0, 100, 0, 0, 30, 20, 0}, {0, 12, 90, 4}, 20, 1, FX(0, 0, 0, 0), XP(P_TRANS + 1, -24)},   /* (not listed: ui.c) */
    {"STATIC SEA", {3, 0, 40, 110, 1, 44, 104, 3}, {90, 96, 110, 108}, 10, 0, FX(0, 0, 0, 0),
     XP(P_LRATE + 1, 12, P_LD_FLT + 1, 40, P_LWAVE + 1, 1)},
    {"OWL LEAD", {3, 0, 120, 5, 1, 44, 66, 1}, {22, 40, 120, 30}, 5, 0, FX(0, 0, 0, 0),
     XP(P_LRATE + 1, 70, P_LFADE + 1, 60, P_LD_PIT + 1, 9, P_TRANS + 1, 12)},
    {"DRY PLUCK", {2, 96, 30, 0, 1, 26, 20, 0}, {0, 46, 0, 38}, 38, 0, FX(0, 0, 0, 0)},
    {"PIPE TONE", {1, 0, 127, 10, 2, 70, 0, 2}, {8, 0, 127, 16}, 0, 0, FX(0, 0, 0, 0),
     XP(P_TRANS + 1, 12)},
    {"PALE AIR", {1, 70, 0, 26, 3, 62, 98, 1}, {84, 90, 96, 102}, 6, 0, FX(0, 0, 0, 0),
     XP(P_LRATE + 1, 26, P_LD_FLT + 1, 10, P_LWAVE + 1, 1)},
    {"SLOW DAWN", {2, 34, 34, 0, 1, 22, 48, 2}, {98, 112, 84, 98}, 30, 0, FX(0, 0, 0, 0),
     XP(P_LRATE + 1, 20, P_LD_FLT + 1, 6, P_LWAVE + 1, 1)},
    {"RAIN PLUCK", {1, 86, 0, 0, 2, 20, 92, 2}, {0, 42, 0, 52}, 38, 0, FX(0, 0, 0, 0),
     XP(P_TRANS + 1, 12)},
};
static const int8_t DCO_XPRE[][2] = {               /* KYBD, VCA */
    {76, 0}, {58, 0}, {64, 0}, {64, 0}, {104, 0}, {64, 0}, {64, 0}, {30, 0}, {64, 0}, {92, 0}, {90, 0}, {40, 0}, {60, 0}, {127, 0}, {70, 0}, {110, 0},
    {100, 0}, {64, 0}, {100, 0},
};
_Static_assert(sizeof DCO_XPRE / sizeof DCO_XPRE[0] == sizeof DCO_PRESETS / sizeof DCO_PRESETS[0], "a row a preset");
enum { DCO_NX = 2 };                 /* how many P_X it has */
static const param_desc_t DCO_X[DCO_NX] = {
    {"KYBD", F_PCT, 0, 127, 64, 0, 0},
    {"VCA", F_ENUM, 0, 1, 0, N_DCO_VCA, 0},
};
/* the 106's sliders among the common values (their ranges and defaults as ever) */
static const param_desc_t *dco_cdesc(const track_t *t, uint32_t id)
{
    static const param_desc_t D[5] = {{"ATK", F_PCT, 0, 127, 10, 0, 0}, {"DEC", F_PCT, 0, 127, 70, 0, 0},
                                      {"REL", F_PCT, 0, 127, 60, 0, 0}, {"RATE", F_PCT, 0, 127, 60, 0, 0},
                                      {"DELAY", F_PCT, 0, 127, 0, 0, 0}};
    (void)t;
    return id == P_ATK ? &D[0] : id == P_DEC ? &D[1] : id == P_REL ? &D[2] : id == P_LRATE ? &D[3] : id == P_LFADE ? &D[4] : 0;
}

/* (2.7) the panel, from the shared list: the values as this firmware keeps them; 0xFF: no value for it here yet */
#define J6_CHORUS DCO_CHOR
#define J6_RANGE P_TRANS          /* (the sound's transpose: 16', 8', 4' are -12, 0, 12) */
#define J6_PWMLFO P_LD_SHP       /* (PWM by hand and by the LFO are two values here, both always on) */
static const synpanel_t DCO_PANEL = {
#define JE_PANEL_LIST "../../shared/engines/je_106_panel.h"
#include "lnp_panel.h"
};
static const engine_t ENG_DCO = {
    "J-106", {"OSC", "FLT"},
    {
        {"WAVE", F_ENUM, 0, 3, 0, N_DCO_WAVE, 0},
        {"PWM", F_PCT, 0, 127, 0, 0, 0},
        {"SUB", F_PCT, 0, 127, 0, 0, 0},
        {"NOIS", F_PCT, 0, 127, 0, 0, 0},
        {"HPF", F_ENUM, 0, 3, 1, N_DCO_HPF, 0},
        {"CUT", F_CUTOFF, 0, 127, 70, 0, 0},
        {"RES", F_PCT, 0, 127, 10, 0, 0},
        {"CHOR", F_ENUM, 0, 3, 1, N_DCO_CH, 0},
    },
    DCO_PRESETS, sizeof(DCO_PRESETS) / sizeof(DCO_PRESETS[0]), 1, dco_note_on, dco_render,
    0x4E1F, {P_E5, P_E6, P_E7, P_REL}, JUNO_POLY, dco_amp, 0, dco_block, 0, 0, dco_spread, dco_post,
    .xedit = DCO_X, .xn = DCO_NX, .xpre = DCO_XPRE[0], .fenv = dco_fenv, .from25 = dco_from25, .xtitle = {"MORE", 0, 0}, .cdesc = dco_cdesc, .panel = &DCO_PANEL,
    .vs_render = dco_render_vs, .vs_ok = dco_vs_ok,   /* (LIVEnPERF: fx.c vsp) */
};
