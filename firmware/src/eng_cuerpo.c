/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* CUERPO (LIVEnPERF 2.1 prototype, 2026-12-16; design: funciones-nuevas/motor-cuerpo-diseno-es.txt): a note is a
 * SOURCE that excites a BODY that rings. The body is PHYS's modal bank (phys_dsp.c: 12 band-pass SVF modes, the
 * same coefficients px_svf_coef and Q law px_modal_q), with its own tables of mode ratios and levels; the source is
 * a small exciter in front of it. Prototype: two bodies and three sources (the stored order is final, the others
 * are appended later):
 *   SRC   PLUCK   a noise burst one period long (a pick, a finger), through the exciter's low-pass
 *         STRIKE  an impulse through the low-pass: hard (bright) .. soft (dark) by BRIT; AIR adds the mallet's click
 *         BOW     a Helmholtz drive (a band-limited saw at the note, the stick-slip of a bowed string) under a
 *                 pressure that follows the velocity, and on the SMK the pad's pressure; AIR the rosin's noise and
 *                 the bow's jitter. Not a friction loop: a driven exciter (always in tune, never unstable)
 *   RESO  STRNG   harmonic partials, sin(pi n pos) at the excitation point; SIZE the stiffness (0 harmonic ..
 *                 127 a stiff steel string, the partials stretched as f n sqrt(1 + B n^2))
 *         PLATE   inharmonic partials: SIZE goes wood bar (0) .. metal plate (64) .. bell (127), the levels and
 *                 the losses with it (wood rings short, metal long)
 *   SIZE  the body's size / material (above); DAMP how long it rings (127 almost without loss)
 *   BRIT  the exciter's brightness and how long the high modes ring; the track's ENV / LFO -> FLT move it
 *   POS   where it is excited: the point on the string, the strike's place on the plate
 *   TOUCH how much the velocity changes the tone (PLUCK, STRIKE); BOW: how much of the pressure is the pad's
 *         (0: the velocity alone holds the bow, as on the FM-1, which has no key pressure; 127: only the pad's)
 *   AIR   the noise of the pick / mallet, or the bow's rosin and jitter
 * (The parameter is RESO, not BODY: PHYS's first page is titled BODY.) Polyphony 3 (CB_POLY), as PHYS. State: the
 * part's engine arena (engines.c eng_arena_of), each voice's modes, exciter, pressure and noise. */
#ifndef CB_POLY
#define CB_POLY 3u
#endif
enum { CS_PLUCK, CS_STRIKE, CS_BOW, CS_COUNT };
enum { CR_STRING, CR_PLATE, CR_COUNT };

typedef struct {
    int32_t s[PX_NMODE][2];              /* the modes (s1, s2), Q22 */
    int32_t e1, e2;                      /* the exciter's low-pass, Q24 */
    int32_t pr;                          /* BOW: the pressure now, Q15 */
    int32_t click;                       /* AIR's burst left (PLUCK / STRIKE), Q15 */
    uint32_t rng, ph;                    /* noise; BOW: the drive's phase */
    uint16_t burst;                      /* PLUCK: samples of the burst left */
    uint8_t trig;
} cb_vc_t;
typedef struct { cb_vc_t v[CB_POLY]; } cb_part_t;

static cb_vc_t *cb_of(track_t *t, voice_t *v)
{
    uint32_t i = (uint32_t)(v - t->v);
    return i < CB_POLY ? &((cb_part_t *)eng_arena_of(t, ENGI_CUERPO))->v[i] : 0;
}

#if LNP_AT
static volatile uint8_t perf_at[NTRK];   /* (voice.c: each track's pressure now, 0..127; a tentative definition) */
#endif

/* PLATE: the mode ratios (Q12) and levels (Q15) of three materials, SIZE blends 0 -> 64 -> 127.
 * Wood: a free bar (1 : 2.76 : 5.40 : 8.93 ...). Metal: a free circular plate (Rossing: 1 : 1.73 : 2.33 : 3.91 ...).
 * Bell: a minor-third bell from the prime (the note) up: tierce, quint, nominal ... (the hum an octave below is left
 * out: every table's first mode is the note, so a bow and the tuning hold across SIZE) */
static const uint32_t CB_RATIO[3][PX_NMODE] = {
    {4096, 11288, 22135, 36590, 54640, 76300, 101560, 130400, 162870, 198900, 238600, 281800},
    {4096, 7086, 9544, 16015, 16835, 21709, 25805, 27484, 30065, 36413, 40960, 46285},
    {4096, 4874, 6144, 8192, 10281, 10895, 12329, 16384, 17408, 21955, 24576, 27034},
};
static const uint16_t CB_LEVEL[3][PX_NMODE] = {
    {32767, 21000, 13000, 8500, 5600, 3800, 2600, 1800, 1200, 900, 600, 400},
    {32767, 29000, 26000, 22000, 20000, 17000, 15000, 13000, 11000, 9500, 8000, 7000},
    {32767, 26000, 15000, 29000, 15000, 15000, 12000, 9000, 9000, 6000, 6000, 4000},
};
/* the output gain per source and body (to a level beside PHYS's; measured on the host: tests/cuerpo_test.c) */
static const int32_t CB_GAIN[CS_COUNT][CR_COUNT] = {{30000, 18000}, {18700, 10400}, {4800, 3800}};

static void cuerpo_note_on(track_t *t, voice_t *v)
{
    cb_vc_t *V = cb_of(t, v);
    uint32_t k;
    if (!V)
        return;
    if (!v->env && !v->env_out) {                       /* a fresh voice: the body at rest */
        uint32_t *w = (uint32_t *)V;
        for (k = 0; k < sizeof *V / 4u; k++)
            w[k] = 0;
    }
    V->rng = (0x9E3779B9u ^ v->note * 0x7F4A7C15u ^ v->vel * 0x2545F491u) | 1u;   /* the same note, the same pluck */
    V->trig = 1;                                        /* a retrigger excites the ringing body again (BOW: the
                                                         * pressure it has is kept) */
}

/* the per-block coefficients: the modes (their ratios, levels at the excitation point and Q) */
static __attribute__((noinline)) uint32_t cuerpo_modes(px_mode_t *M, int32_t (*st)[2], uint32_t f0, uint32_t body,
                                                       int32_t size, int32_t brit, int32_t damp, int32_t pos, uint32_t qcap, uint32_t *q1)
{
    uint32_t i, ph = 0, dph, mi = 0, a = 0;
    int32_t ql, mat = 0, bq = brit;
    uint64_t q8;
    if (body == CR_PLATE) {                             /* the material: 0 wood .. 64 metal .. 127 bell */
        mi = size < 64 ? 0u : 1u;
        a = (uint32_t)(size < 64 ? size : size - 64) * 1040u;   /* Q16 blend between table mi and mi + 1 */
        mat = size < 64 ? size * 1040 : 65536;          /* metal-ness, Q16: wood rings short and dull */
        damp = px_m(damp, 36045 + px_m(29491, mat, 16), 16);   /* x 0.55 .. 1 */
        bq = px_m(brit, 32768 + (mat >> 1), 16);
        dph = (uint32_t)pos * 8454144u;                 /* cos(2 pi pos i), pos 0 .. 1/4 turn */
    } else {
        dph = 0x00A3D70Au + (uint32_t)pos * 16573645u;  /* sin(pi n p): p 0.02 .. 0.5, as half turns */
    }
    q8 = px_modal_q(body == CR_PLATE ? 65536 - mat : 16384, bq, damp, &ql);
    for (i = 0; i < PX_NMODE; i++) {
        uint32_t r;
        int32_t lev, amp, att;
        uint64_t mf;
        px_svf_t c;
        ph += dph;
        if (body == CR_PLATE) {
            r = CB_RATIO[mi][i] + (uint32_t)px_m((int32_t)CB_RATIO[mi + 1u][i] - (int32_t)CB_RATIO[mi][i], (int32_t)a, 16);
            lev = CB_LEVEL[mi][i] + px_m((int32_t)CB_LEVEL[mi + 1u][i] - (int32_t)CB_LEVEL[mi][i], (int32_t)a, 16);
            amp = px_m(px_sin(ph - dph + 0x40000000u), lev, 15);   /* Q30: cos(2 pi pos i) x the level */
            mf = ((uint64_t)f0 * r) >> 12;
        } else {                                        /* f n sqrt(1 + B n^2) ~ f n (1 + B n^2 / 2), B to ~0.004 */
            uint32_t n = i + 1u;
            r = (n << 16) + (uint32_t)(((uint64_t)(uint32_t)(size * size) * n * n * n) >> 9);
            amp = px_sin(ph >> 1) / (int32_t)n;          /* sin(pi n p) / n: the point on the string */
            mf = ((uint64_t)f0 * r) >> 16;
        }
        if (mf >= 2143260078u)                          /* 0.499: out of the band */
            break;
        att = 65536 - (int32_t)(mf >> 15);              /* 1 - 2 f */
        {
            uint64_t q = 256u + ((mf * q8) >> 32);      /* Q8 */
            if (qcap && q > qcap)                       /* BOW: the bow on the body damps it while it plays */
                q = qcap;
            px_svf_coef(&c, (uint32_t)mf, (uint32_t)q);
            if (!i)
                *q1 = (uint32_t)q;                      /* the lowest mode's Q (Q8) */
        }
        M[i].g = c.g;
        M[i].rpg = c.rpg;
        M[i].gh = c.gh;
        M[i].a = px_m(amp >> 2, att, 18);               /* Q28 */
        q8 = (q8 * (uint32_t)ql) >> 16;
    }
    for (a = i; a < PX_NMODE; a++)
        st[a][0] = st[a][1] = 0;
    for (a = 0; a < i; a++) {                           /* bounded as phys_dsp.c: every sum fits in 32 bits */
        st[a][0] = px_clamp(st[a][0], -(1 << 28), 1 << 28);
        st[a][1] = px_clamp(st[a][1], -(1 << 28), 1 << 28);
    }
    return i;
}

static void cuerpo_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    cb_vc_t *V = cb_of(t, v);
    uint32_t src = (uint32_t)p[P_E0] % CS_COUNT, body = (uint32_t)p[P_E1] % CR_COUNT, i, k, nm, f0 = m->inc, cut;
    int32_t x[32], y[32], d[32];
    int32_t brit = clamp(p[P_E4] * 516 + m->cutoff * 2, 0, 65536), damp = p[P_E3] * 516, touch = p[P_E6];
    int32_t air = p[P_E7] * 258, g = CB_GAIN[src][body], oct, drive = 0, bowl = 0;
    int64_t imp = 0;
    px_mode_t M[PX_NMODE];
    px_svf_t ex;
    uint32_t rs, ph, bi = 0, q1 = 256u;
    int32_t e1, e2;
    if (!V)
        return;
    if (n > 32u)
        n = 32u;
    if (src != CS_BOW)                                  /* TOUCH: a hard note brighter, a soft one darker */
        brit = clamp(brit + (touch * (v->vel - 80) * 8), 0, 65536);
    nm = cuerpo_modes(M, V->s, f0, body, p[P_E2], brit, damp, p[P_E5],
                     src == CS_BOW && V->pr > 600 ? (body == CR_PLATE ? 300u : 120u) * 256u : 0u, &q1);   /* (Q under the bow:
                     * a string 120, a plate 300, which keeps it on its own mode) */
    /* the exciter's low-pass: f0 2^(-1 .. +6 octaves) by the brightness (BOW: +1 .. +6) */
    oct = src == CS_BOW ? 65536 + px_m(brit, 327680, 16) : -65536 + px_m(brit, 458752, 16);
    {
        uint64_t fr = ((uint64_t)(f0 > 0x40000000u ? 0x40000000u : f0) * px_exp2(oct)) >> 16;
        cut = fr > 2000000000u ? 2000000000u : fr < 65536u ? 65536u : (uint32_t)fr;
    }
    px_svf_coef(&ex, cut, 181u);                        /* q 0.7 */
    rs = V->rng;
    ph = V->ph;
    if (V->trig) {
        V->trig = 0;
        if (src == CS_PLUCK) {                          /* one period of noise */
            uint32_t per = f0 ? (uint32_t)(0xFFFFFFFFu / f0) : 512u;
            V->burst = (uint16_t)(per < 8u ? 8u : per > 2048u ? 2048u : per);
        } else if (src == CS_STRIKE) {                  /* an impulse, its area kept as the low-pass narrows */
            imp = (int64_t)(172938225691027040ull / cut);   /* 2.4 / cut, Q24 (PHYS's strike x 16) */
        }
        if (src != CS_BOW)
            V->click = air ? 32767 : 0;
    }
    if (src == CS_BOW) {                                /* the pressure: the velocity's, and the pad's (TOUCH) */
        int32_t tgt = 8000 + v->vel * 194, at = 0;      /* Q15, 0.24 .. 1 */
#if LNP_AT
        {
            uint32_t ti = (uint32_t)(t - trk);
            at = ti < NTRK ? perf_at[ti] * 258 : 0;
        }
#endif
        tgt = (tgt * (127 - touch) + at * touch) / 127;
        if (v->stage >= 3u)                             /* the key let go: the bow lifts, the body rings on */
            tgt = 0;
        V->pr += (tgt - V->pr) >> (tgt > V->pr ? 4 : 3);   /* ~25 ms up, ~12 ms down */
        drive = V->pr;
        bowl = px_m(air, drive, 15);
        {   /* a driven mode grows to its Q: the drive / Q, the body as loud at any DAMP (32 / Q, at most 1) */
            uint32_t sc = (uint32_t)(((uint64_t)1 << 29) / q1);
            drive = px_m(drive, (int32_t)(sc > 65536u ? 65536u : sc), 16);
            bowl = px_m(bowl, (int32_t)(sc > 65536u ? 65536u : sc), 16);
        }                    /* rosin: with the pressure */
    }
    e1 = V->e1;
    e2 = V->e2;
    for (i = 0; i < n; i++) {
        int64_t in = 0;
        int32_t tt, bp;
        d[i] = 0;
        if (src == CS_BOW) {
            uint32_t u = px_rand(&rs);
            int32_t jit = px_m((int32_t)u >> 16, bowl, 16);   /* the bow's jitter: the period wanders a little */
            in = (int64_t)osc_saw(ph, f0) * drive >> 6;  /* Q15 x Q15 -> Q24 */
            in += ((int64_t)((int32_t)u >> 8) * bowl) >> 15;   /* rosin noise, Q24 */
            ph += f0 + (uint32_t)px_m((int32_t)(f0 >> 4), jit, 15);
        } else if (V->burst) {                          /* PLUCK */
            in = (int64_t)((int32_t)px_rand(&rs) >> 7) * 3;   /* Q24, +-0.75 */
            V->burst--;
        } else if (!i && imp) {
            in = imp;
        }
        if (V->click) {                                 /* AIR: the pick's / the mallet's noise, ~4 ms */
            int32_t z = (int32_t)px_rand(&rs) >> 12;   /* Q20 */
            d[i] = px_m(px_m(z, V->click, 15), air, 15);
            in += (int64_t)d[i] << 3;
            V->click = px_m(V->click, 31900, 15);
            if (V->click < 64)
                V->click = 0;
        }
        tt = (int32_t)((ex.gh * (in - px_m(ex.rpg, e1, 28) - e2)) >> 30);   /* the low-pass (phys_dsp.c's exciter) */
        bp = e1 + tt;
        e1 = bp + tt;
        tt = px_m(ex.g, bp, 28);
        bp = e2 + tt;
        e2 = bp + tt;
        x[i] = bp >> 2;                                 /* the modes run in Q22 */
    }
    if (src != CS_BOW && !V->burst && !V->click && e1 > -256 && e1 < 256 && e2 > -256 && e2 < 256)
        e1 = e2 = 0;                                    /* rung out */
    V->e1 = px_clamp(e1, -(1 << 30), 1 << 30);
    V->e2 = px_clamp(e2, -(1 << 30), 1 << 30);
    V->rng = rs;
    V->ph = ph;
    for (i = 0; i < n; i++) {                           /* the modes, band-pass (phys_dsp.c px_modal_run) */
        int64_t acc = 0;
        const px_mode_t *c = M;
        int32_t (*st)[2] = V->s, xi = x[i];
        for (k = 0; k < nm; k++, c++, st++) {
            int32_t s1 = st[0][0], s2 = st[0][1], tt, vv;
            tt = px_m(c->gh, xi - px_m(c->rpg, s1, 28) - s2, 30);
            vv = s1 + tt;
            st[0][0] = vv + tt;
            tt = px_m(c->g, vv, 28);
            st[0][1] = s2 + tt + tt;
            acc += (int64_t)c->a * vv;
        }
        y[i] = (int32_t)(acc >> 30) + d[i];            /* Q20, and AIR's click straight out */
    }
    for (i = 0; i < n; i++) {
        int32_t s = px_m(y[i], g, 20);
        out[i] += voice_amp(soft_knee(s, 24000), m, i) * 2;
    }
    (void)bi;
}

static const preset_t CUERPO_PRESETS[] = {
    /* name, {SRC, RESO, SIZE, DAMP, BRIT, POS, TOUCH, AIR}, {A D S R}, fenv, mono */
    {"SHORT HARP", {CS_PLUCK, CR_STRING, 8, 88, 70, 30, 60, 10}, {0, 100, 127, 60}, 0, 0, FX(0, 15, 20, 45)},
    {"PSALTERY", {CS_STRIKE, CR_STRING, 30, 100, 80, 20, 60, 20}, {0, 100, 127, 70}, 0, 0, FX(0, 15, 20, 50)},
    {"BOWED STR", {CS_BOW, CR_STRING, 4, 110, 60, 18, 0, 30}, {30, 90, 127, 50}, 0, 0, FX(0, 20, 10, 55)},
    {"HARP BELL", {CS_PLUCK, CR_PLATE, 100, 110, 80, 14, 60, 6}, {0, 100, 127, 90}, 0, 0, FX(0, 15, 25, 60)},
    {"VIBES", {CS_STRIKE, CR_PLATE, 64, 104, 60, 20, 70, 0}, {0, 100, 127, 80}, 0, 0, FX(0, 20, 15, 45)},
    {"BELL", {CS_STRIKE, CR_PLATE, 127, 118, 90, 10, 70, 10}, {0, 100, 127, 110}, 0, 0, FX(0, 10, 20, 65)},
    {"WOOD BAR", {CS_STRIKE, CR_PLATE, 0, 80, 50, 24, 70, 30}, {0, 100, 127, 40}, 0, 0, FX(0, 0, 15, 30)},
    {"SAW BLADE", {CS_BOW, CR_PLATE, 72, 116, 40, 6, 0, 20}, {40, 90, 127, 70}, 0, 0, FX(0, 20, 20, 70)},
    {"INIT", {CS_PLUCK, CR_STRING, 0, 80, 70, 30, 40, 0}, {0, 64, 127, 40}, 0, 0, FX(0, 0, 0, 0)},
};

static const engine_t ENG_CUERPO = {
    .name = "CUERPO",
    .page_title = {"RESO", "TOUCH"},
    .edit = {
        {"SRC", F_ENUM, 0, CS_COUNT - 1, 0, (const char *const[]){"PLUCK", "STRKE", "BOW"}, 0},
        {"RESO", F_ENUM, 0, CR_COUNT - 1, 0, (const char *const[]){"STRNG", "PLATE"}, 0},
        {"SIZE", F_PCT, 0, 127, 0, 0, 0},
        {"DAMP", F_PCT, 0, 127, 80, 0, 0},
        {"BRIT", F_PCT, 0, 127, 70, 0, 0},
        {"POS", F_PCT, 0, 127, 30, 0, 0},
        {"TOUCH", F_PCT, 0, 127, 40, 0, 0},
        {"AIR", F_PCT, 0, 127, 0, 0, 0},
    },
    .presets = CUERPO_PRESETS,
    .npresets = NELEM(CUERPO_PRESETS),
    .note_on = cuerpo_note_on,
    .render = cuerpo_render,
    .fil_page = -1,
    .color = 0xC4A0,
    .macro = {P_E2, P_E3, P_E4, P_E5},
    .poly = CB_POLY,
};
