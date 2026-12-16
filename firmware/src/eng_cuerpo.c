/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* CUERPO (LIVEnPERF 2.1, 2026-12-16; design: funciones-nuevas/motor-cuerpo-diseno-es.txt): a note is a SOURCE that
 * excites a BODY that rings. The bodies are PHYS's (phys_dsp.c, not changed): its modal bank (12 band-pass SVF modes:
 * px_svf_coef and the Q law px_modal_q) with CUERPO's own tables of mode ratios and levels, and, for a string that is
 * plucked or struck, its extended Karplus-Strong string (full band, and cheaper than 12 modes). The source is a small
 * exciter in front of the body. The values are stored: new ones are appended.
 *   SRC   PLUCK   a noise burst one period long (a pick, a finger), through the exciter's low-pass
 *         STRKE   an impulse through the low-pass: hard (bright) .. soft (dark) by BRIT; AIR the mallet's click
 *         BOW     a Helmholtz drive (a band-limited saw at the note: a bowed string's stick-slip) under a pressure;
 *                 AIR the rosin's noise and the bow's jitter. A driven exciter, not a friction loop: always in tune
 *         BLOW    a breath: a soft tone at the note and noise (AIR: more noise) under the pressure
 *         BUZZ    a reed: a band-limited pulse (REED's), narrower with BRIT, under the pressure; AIR the breath
 *         BOW, BLOW and BUZZ sound while the key is held: the pressure follows the velocity and, on the SMK, the pad's
 *         pressure (TOUCH); under them the body's Q is held down (the bow, the lips on it), so it speaks at once, and
 *         when they let go it rings on with DAMP
 *   BODY  STRNG   harmonic partials; SIZE the stiffness (0 harmonic .. 127 a stiff steel string). Plucked or struck:
 *                 PHYS's string (POS: a comb on the burst); bowed, blown or buzzed: the modal bank, sin(pi n pos)
 *         PLATE   inharmonic partials: SIZE goes wood bar (0) .. metal plate (64) .. bell (127), the losses with it
 *         TUBE    a pipe: SIZE opens it, closed (odd partials: a clarinet's) .. open (all: a flute's)
 *         BOX     a wooden box: six wide, damped modes; SIZE small .. large (the modes closer together)
 *   SIZE  the body's size / material (above); DAMP how long it rings (127 almost without loss)
 *   BRIT  the exciter's brightness and how long the high modes ring; the track's ENV / LFO -> FLT move it
 *   POS   where it is excited: the point on the string, the strike's place on the plate, tube or box
 *   TOUCH PLUCK, STRKE: how much the velocity changes the tone; BOW, BLOW, BUZZ: how much of the pressure is the
 *         pad's (0: the velocity alone holds the note, as on the FM-1, which has no key pressure; 127: only the pad's)
 *   AIR   the noise of the pick / mallet, or the rosin, the breath
 * (On the device the engine is REZO (Jim, 2026-12-16) and this parameter BODY.) Polyphony 3 (CB_POLY), as PHYS. State: the
 * part's engine arena (engines.c eng_arena_of): each voice's exciter, pressure and either the modes or the string. */
#ifndef CB_POLY
#define CB_POLY 3u
#endif
enum { CS_PLUCK, CS_STRIKE, CS_BOW, CS_BLOW, CS_BUZZ, CS_COUNT };
enum { CR_STRING, CR_PLATE, CR_TUBE, CR_BOX, CR_COUNT };
#define CS_HELD(s) ((s) >= CS_BOW)       /* sounds while held, under the pressure */
#define CB_BOXN 6u                       /* BOX: its modes */

typedef struct {
    uint8_t kind;                        /* what the union holds: 0 nothing yet, 1 the modes, 2 the string */
    uint8_t trig;
    uint8_t atseen;                      /* a pad's pressure came since the note began (TOUCH weighs it only then) */
    uint16_t burst;                      /* PLUCK on the modes: samples of the burst left */
    int32_t e1, e2;                      /* the exciter's low-pass, Q24 */
    int32_t pr;                          /* BOW / BLOW / BUZZ: the pressure now, Q15 */
    int32_t click;                       /* AIR's burst left (PLUCK / STRKE), Q15 */
    int32_t sk;                          /* STRKE on the string: samples to the second (comb) impulse, -1 none */
    uint32_t rng, ph;                    /* noise; the held sources' phase */
    int64_t imp2;                        /* that impulse, Q24 */
    uint32_t key[4];                     /* what the cached coefficients below were made from (key[0] 0: none) */
    uint32_t cut;                        /* the exciter's low-pass: its frequency and coefficients, cached */
    int32_t exb;                         /* the brightness they were made for (-1: none) */
    px_svf_t ex;
    union {
        struct {
            int32_t s[PX_NMODE][2];      /* the modes (s1, s2), Q22 */
            px_mode_t c[PX_NMODE];       /* their coefficients, cached: made again only when the key moves (two
                                          * 64-bit divisions a mode, a library call on the AC79) */
            uint32_t nm, q1;
        } m;
        px_string_t s;                   /* PHYS's string */
    } u;
} cb_vc_t;
typedef struct { cb_vc_t v[CB_POLY]; } cb_part_t;
_Static_assert(sizeof(cb_part_t) <= PHYS_ARENA, "CUERPO's voices fit the arena PHYS already takes (no RAM added)");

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
/* BOX: a small box .. a large one (Q12: the air mode, then the top's and the back's), their levels */
static const uint16_t CB_BOXR[2][CB_BOXN] = {{4096, 7782, 11059, 15974, 21299, 27853}, {4096, 5325, 6554, 8602, 10240, 12288}};
static const uint16_t CB_BOXL[CB_BOXN] = {32767, 24000, 20000, 14000, 10000, 7000};
/* the output gain per source and body, to PHYS's level (measured on the host: tests/cuerpo_test.c QUIET=1 GAINS=1) */
static const int32_t CB_GAIN[CS_COUNT][CR_COUNT] = {   /* (struck: the same peak; held: the same mean) */
    {31500, 14400, 40600, 42800}, {5200, 8130, 22300, 38200}, {6640, 2640, 2890, 2780},
    {6050, 2080, 2280, 2190}, {8250, 3310, 3640, 3480},
};
/* the Q (Q8) under a held source, per body: the bow / the lips damp the body while they play */
static const uint16_t CB_QHELD[CR_COUNT] = {120u * 256u, 44u * 256u, 160u * 256u, 60u * 256u};   /* (PLATE 44: as tuned) */

static void cuerpo_note_on(track_t *t, voice_t *v)
{
    cb_vc_t *V = cb_of(t, v);
    if (!V)
        return;
    if (!v->env && !v->env_out) {                       /* a fresh voice: the body at rest */
        V->kind = 0;
        V->burst = 0;
        V->e1 = V->e2 = V->pr = V->click = 0;
        V->ph = 0;
    }
    V->sk = -1;
    V->rng = (0x9E3779B9u ^ v->note * 0x7F4A7C15u) | 1u;   /* the same note, the same pluck (not the velocity: its
                                                         * noise would change with it, the level by +-3..7 dB, QA REZO-4) */
    V->atseen = 0;
    V->trig = 1;                                        /* a retrigger excites the ringing body again (the held
                                                         * sources keep the pressure they have) */
}

/* the union for a body of the other kind: from rest */
static void cuerpo_kind(cb_vc_t *V, uint32_t kind)
{
    uint32_t i, *w = (uint32_t *)&V->u;
    uint32_t nw = (kind == 2u ? sizeof(px_string_t) : sizeof V->u.m) / 4u;
    for (i = 0; i < nw; i++)
        w[i] = 0;
    if (kind == 2u) {                                   /* (as eng_phys.c phys_reset) */
        V->u.s.rng = V->rng;
        V->u.s.src = 1u << 30;
    }
    V->kind = (uint8_t)kind;
    V->key[0] = 0;
}

/* the per-block coefficients of the modes: their ratios, levels at the excitation point and Q */
static __attribute__((noinline)) uint32_t cuerpo_modes(px_mode_t *M, int32_t (*st)[2], uint32_t f0, uint32_t body,
                                                       int32_t size, int32_t brit, int32_t damp, int32_t pos,
                                                       uint32_t qcap, uint32_t *q1)
{
    uint32_t i, ph = 0, dph, mi = 0, a = 0, nmax = body == CR_BOX ? CB_BOXN : PX_NMODE;
    int32_t ql, mat = 0, bq = brit, str = 16384;
    uint64_t q8;
    if (body == CR_PLATE) {                             /* the material: 0 wood .. 64 metal .. 127 bell */
        mi = size < 64 ? 0u : 1u;
        a = (uint32_t)(size < 64 ? size : size - 64) * 1040u;   /* Q16 blend between table mi and mi + 1 */
        mat = size < 64 ? size * 1040 : 65536;          /* metal-ness, Q16: wood rings short and dull */
        damp = px_m(damp, 36045 + px_m(29491, mat, 16), 16);   /* x 0.55 .. 1 */
        bq = px_m(brit, 32768 + (mat >> 1), 16);
        str = 65536 - mat;
    } else if (body == CR_TUBE) {
        damp = px_m(damp, 55706, 16);                   /* x 0.85: the air column's losses */
    } else if (body == CR_BOX) {
        a = (uint32_t)size * 516u;
        damp = px_m(damp, 29491, 16);                   /* x 0.45: wood, wide modes */
        str = 65536;
        if (!qcap || qcap > (uint32_t)(20 + (damp >> 9)) * 256u)
            qcap = (uint32_t)(20 + (damp >> 9)) * 256u; /* Q 20 .. ~78 */
    }
    if (body == CR_STRING)
        dph = 0x00A3D70Au + (uint32_t)pos * 16573645u; /* sin(pi n p): p 0.02 .. 0.5, as half turns */
    else
        dph = (uint32_t)pos * 8454144u;                 /* cos(2 pi pos i), pos 0 .. 1/4 turn */
    q8 = px_modal_q(str, bq, damp, &ql);
    for (i = 0; i < nmax; i++) {
        uint32_t r, n = i + 1u;
        int32_t amp, att;
        uint64_t mf, q;
        px_svf_t c;
        ph += dph;
        switch (body) {
        case CR_PLATE: {
            int32_t lev = CB_LEVEL[mi][i] + px_m((int32_t)CB_LEVEL[mi + 1u][i] - (int32_t)CB_LEVEL[mi][i], (int32_t)a, 16);
            r = CB_RATIO[mi][i] + (uint32_t)px_m((int32_t)CB_RATIO[mi + 1u][i] - (int32_t)CB_RATIO[mi][i], (int32_t)a, 16);
            amp = px_m(px_sin(ph - dph + 0x40000000u), lev, 15);   /* Q30: cos(2 pi pos i) x the level */
            mf = ((uint64_t)f0 * r) >> 12;
            break;
        }
        case CR_TUBE:                                   /* harmonic; the even partials with the opening */
            amp = px_sin(ph - dph + 0x40000000u) / (int32_t)(n < 3u ? n : (n + 3u) >> 1);
            if (!(n & 1u))
                amp = px_m(amp, size * 516, 16);
            mf = (uint64_t)f0 * n;
            break;
        case CR_BOX:
            r = CB_BOXR[0][i] + (uint32_t)px_m((int32_t)CB_BOXR[1][i] - (int32_t)CB_BOXR[0][i], (int32_t)a, 16);
            amp = px_m(px_sin(ph - dph + 0x40000000u), CB_BOXL[i], 15);
            mf = ((uint64_t)f0 * r) >> 12;
            break;
        default:                                        /* STRNG: f n sqrt(1 + B n^2) ~ f n (1 + B n^2 / 2), B to ~0.004 */
            r = (n << 16) + (uint32_t)(((uint64_t)(uint32_t)(size * size) * n * n * n) >> 9);
            amp = px_sin(ph >> 1) / (int32_t)n;         /* sin(pi n p) / n: the point on the string */
            mf = ((uint64_t)f0 * r) >> 16;
            break;
        }
        if (mf >= 2143260078u)                          /* 0.499: out of the band */
            break;
        att = 65536 - (int32_t)(mf >> 15);              /* 1 - 2 f */
        q = 256u + ((mf * q8) >> 32);                   /* Q8 */
        if (qcap && q > qcap)
            q = qcap;
        if (q > 3000u * 256u)                           /* (QA) Q 3000 at most: a bell at full BRIT and no DAMP rang
                                                         * on for minutes (Q ~15000), into the next note on its voice */
            q = 3000u * 256u;
        px_svf_coef(&c, (uint32_t)mf, (uint32_t)q);
        if (!i)
            *q1 = (uint32_t)q;                          /* the lowest mode's Q (Q8) */
        M[i].g = c.g;
        M[i].rpg = c.rpg;
        M[i].gh = c.gh;
        M[i].a = px_m(amp >> 2, att, 18);               /* Q28 */
        q8 = (q8 * (uint32_t)ql) >> 16;
    }
    for (a = i; a < PX_NMODE; a++)
        st[a][0] = st[a][1] = 0;
    {                                                   /* a mode 48 dB under the loudest (a node, a closed tube's even
                                                         * partials): not run (cuerpo_render skips a = 0) */
        int32_t top = 0;
        for (a = 0; a < i; a++)
            top = M[a].a > top ? M[a].a : -M[a].a > top ? -M[a].a : top;
        for (a = 0; a < i; a++)
            if (M[a].a < (top >> 8) && M[a].a > -(top >> 8))
                M[a].a = 0;
        if (body == CR_STRING && top > 0 && top < (1 << 26)) {   /* (QA REZO-3) the string bowed near its end (POS
                                                         * low) every mode small: the loudest brought to the middle's
                                                         * fundamental (1 / 4 at most: +12 dB) */
            uint32_t sc = (uint32_t)(((uint64_t)1 << 34) / (uint32_t)top);   /* Q8 */
            if (sc > 4096u)
                sc = 4096u;
            for (a = 0; a < i; a++)
                M[a].a = (int32_t)(((int64_t)M[a].a * sc) >> 8);
        }
    }
    return i;
}

static void cuerpo_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    cb_vc_t *V = cb_of(t, v);
    uint32_t src = (uint32_t)p[P_E0] % CS_COUNT, body = (uint32_t)p[P_E1] % CR_COUNT, i, k, nm = 0, f0 = m->inc, cut;
    uint32_t held = CS_HELD(src), kar = body == CR_STRING && !held, q1 = 256u, rs, ph, pw = 0x80000000u;
    int32_t x[32], y[32], d[32];
    int32_t brit = clamp(p[P_E4] * 516 + m->cutoff * 2, 0, 65536), damp = p[P_E3] * 516, touch = p[P_E6];
    int32_t air = p[P_E7] * 258, g = CB_GAIN[src][body], oct, drive = 0, bowl = 0, tone = 32767, e1, e2;
    int64_t imp = 0;
    px_svf_t ex;
    if (!V)
        return;
    if (n > 32u)
        n = 32u;
    if (V->kind != (kar ? 2u : 1u))                     /* first block, or BODY / SRC changed under the note */
        cuerpo_kind(V, kar ? 2u : 1u);
    if (!held)                                          /* TOUCH: a hard note brighter, a soft one darker */
        brit = clamp(brit + (touch * (v->vel - 80) * 8), 0, 65536);
    else {                                              /* the pressure: the velocity's, and the pad's (TOUCH) */
        int32_t tgt = 8000 + v->vel * 194, at = 0;      /* Q15, 0.24 .. 1 */
#if LNP_AT
        {
            uint32_t ti = (uint32_t)(t - trk);
            at = ti < NTRK ? perf_at[ti] * 258 : 0;
        }
#endif
        if (at)
            V->atseen = 1;
        if (V->atseen)                                  /* (QA REZO-2) a key with no pressure (the FM-1's, the SMK's
                                                         * keys) plays by its velocity at any TOUCH; a pad's, once it
                                                         * presses, by its pressure, so letting go fades the note */
            tgt = (tgt * (127 - touch) + at * touch) / 127;
        if (v->stage >= 3u)                             /* the key let go: the bow / the breath lifts, it rings on */
            tgt = 0;
        V->pr += (tgt - V->pr) >> (tgt > V->pr ? 4 : 3);   /* ~25 ms up, ~12 ms down */
    }
    {                                                   /* the coefficients: again only when what makes them moves */
        uint32_t qc = !kar && held && V->pr > 600 ? CB_QHELD[body] : 0u;
        uint32_t k0 = f0 | 1u, k1 = (uint32_t)brit >> 11, k2 = (uint32_t)damp,   /* (the modes' Q in 32 steps of
                                                         * BRIT: an LFO on the filter remakes them only at a step) */
                 k3 = src | body << 3 | (uint32_t)p[P_E2] << 5 | (uint32_t)p[P_E5] << 12 | (qc >> 8) << 19;
        if (V->key[0] != k0 || V->key[1] != k1 || V->key[2] != k2 || V->key[3] != k3) {
            V->key[0] = k0;
            V->key[1] = k1;
            V->key[2] = k2;
            V->key[3] = k3;
            if (!kar)
                V->u.m.nm = cuerpo_modes(V->u.m.c, V->u.m.s, f0, body, p[P_E2], (int32_t)(k1 << 11), damp, p[P_E5],
                                         qc, &V->u.m.q1);
            V->exb = -1;
        }
        if (V->exb != brit) {                           /* the exciter's low-pass: f0 2^(-1 .. +6 octaves) by the
                                                         * brightness (held: +1 .. +6); two divisions */
            V->exb = brit;
            oct = held ? 65536 + px_m(brit, 327680, 16) : -65536 + px_m(brit, 458752, 16);
            {
                uint64_t fr = ((uint64_t)(f0 > 0x40000000u ? 0x40000000u : f0) * px_exp2(oct)) >> 16;
                V->cut = fr > 2000000000u ? 2000000000u : fr < 65536u ? 65536u : (uint32_t)fr;
            }
            px_svf_coef(&V->ex, V->cut, 181u);           /* q 0.7 */
        }
        if (!kar) {
            nm = V->u.m.nm;
            q1 = V->u.m.q1;
            for (k = 0; k < nm; k++) {                   /* bounded as phys_dsp.c: every sum fits in 32 bits */
                V->u.m.s[k][0] = px_clamp(V->u.m.s[k][0], -(1 << 28), 1 << 28);
                V->u.m.s[k][1] = px_clamp(V->u.m.s[k][1], -(1 << 28), 1 << 28);
            }
        }
        cut = V->cut;
        ex = V->ex;
    }
    if (held) {
        uint32_t sc = (uint32_t)(((uint64_t)1 << 29) / q1);   /* a driven mode grows to its Q: drive / Q, the body
                                                               * as loud at any DAMP (32 / Q, at most 1) */
        drive = px_m(V->pr, (int32_t)(sc > 65536u ? 65536u : sc), 16);
        bowl = px_m(air, drive, 15);                    /* the rosin / the breath: with the pressure */
        if (src == CS_BLOW) {
            tone = 32767 - (air >> 1);                  /* AIR: less tone, more breath */
            bowl = px_m(8192 + air, drive, 15);
        } else if (src == CS_BUZZ) {                    /* the reed's width 50 % .. ~12 %, REED's */
            pw = 0x80000000u - (uint32_t)px_m(brit, 65536, 16) * 24576u;
        }
    }
    if (V->trig) {
        V->trig = 0;
        if (src == CS_PLUCK) {
            if (kar)
                V->u.s.trig = 1;                        /* PHYS's string: its own burst, POS its comb */
            else {                                      /* one period of noise */
                uint32_t per = f0 ? (uint32_t)(0xFFFFFFFFu / f0) : 512u;
                V->burst = (uint16_t)(per < 8u ? 8u : per > 2048u ? 2048u : per);
            }
        } else if (src == CS_STRIKE) {                  /* an impulse */
            {                                           /* (QA REZO-1) the same area at any brightness: 2.4 / the
                                                         * low-pass at BRIT 64 (f0 2^2.5), Q24 (PHYS's strike x 16).
                                                         * Was 2.4 / cut: the same peak, so a darker strike (or a
                                                         * softer one, with TOUCH) put in far more of the note */
                uint64_t fr = ((uint64_t)(f0 > 0x40000000u ? 0x40000000u : f0) * 370728u) >> 16;
                uint32_t cref = fr > 2000000000u ? 2000000000u : fr < 65536u ? 65536u : (uint32_t)fr;
                imp = (int64_t)(172938225691027040ull / cref);
                if (!kar)                               /* (QA) the modes 4x quieter inside (out 4x louder, below):
                                                         * eight keys on three voices, each struck again while it
                                                         * rings, reached the modes' clamps */
                    imp >>= 2;
            }
            if (kar && p[P_E5]) {                       /* the string: minus itself POS / 2 periods later (a comb) */
                uint32_t per = f0 ? (uint32_t)(0xFFFFFFFFu / f0) : 512u;
                V->sk = (int32_t)((per * (uint32_t)p[P_E5]) >> 8);
                V->imp2 = -imp;
            }
        }
        if (!held)
            V->click = air ? 32767 : 0;
    }
    rs = V->rng;
    ph = V->ph;
    e1 = V->e1;
    e2 = V->e2;
    for (i = 0; i < n; i++) {
        int64_t in = 0;
        int32_t tt, bp;
        d[i] = 0;
        if (held) {
            uint32_t u = px_rand(&rs);
            int32_t z = (int32_t)u >> 16, s;            /* noise, Q15 */
            switch (src) {
            case CS_BOW:
                s = osc_saw(ph, f0);
                ph += f0 + (uint32_t)px_m((int32_t)(f0 >> 4), px_m(z, bowl, 16), 15);   /* the bow's jitter */
                break;
            case CS_BLOW:
                s = px_m(osc_tri(ph), tone, 15);
                ph += f0;
                break;
            default:                                    /* BUZZ */
                s = osc_pulse(ph, f0, pw);
                ph += f0;
                break;
            }
            in = ((int64_t)s * drive >> 6) + (((int64_t)z * bowl) >> 6);   /* Q15 x Q15 -> Q24 */
        } else if (V->burst) {                          /* PLUCK on the modes */
            in = (int64_t)((int32_t)px_rand(&rs) >> 7) * 3;   /* Q24, +-0.75 */
            V->burst--;
        } else if (!i && imp) {
            in = imp;
        }
        if (V->sk >= 0 && !V->sk--)                     /* STRKE on the string: the comb's second impulse */
            in += V->imp2;
        if (V->click) {                                 /* AIR: the pick's / the mallet's noise, ~4 ms */
            int32_t z = (int32_t)px_rand(&rs) >> 12;    /* Q20 */
            d[i] = px_m(px_m(z, V->click, 15), air, 15);
            in += (int64_t)d[i] * 8;
            V->click = px_m(V->click, 31900, 15);
            if (V->click < 64)
                V->click = 0;
        }
        in >>= 2;                                       /* Q22 through the low-pass: a bright strike's peak (its area
                                                         * now kept, QA REZO-1) up to ~11x the old, with headroom */
        tt = (int32_t)((ex.gh * (in - px_m(ex.rpg, e1, 28) - e2)) >> 30);   /* the low-pass (phys_dsp.c's exciter) */
        bp = e1 + tt;
        e1 = bp + tt;
        tt = px_m(ex.g, bp, 28);
        bp = e2 + tt;
        e2 = bp + tt;
        x[i] = kar ? bp >> 2 : bp;                      /* the string takes Q20, the modes run in Q22 */
    }
    if (!held && !V->burst && !V->click && V->sk < 0 && e1 > -64 && e1 < 64 && e2 > -64 && e2 < 64)
        e1 = e2 = 0;                                    /* rung out */
    V->e1 = px_clamp(e1, -(1 << 30), 1 << 30);
    V->e2 = px_clamp(e2, -(1 << 30), 1 << 30);
    V->rng = rs;
    V->ph = ph;
    if (kar) {                                          /* PHYS's string: STRC from SIZE (0.25 harmonic .. 1 stiff) */
        px_string_blk_t B;
        int32_t acc = clamp(touch * v->vel * 4, 0, 65536);
        px_string_block(&B, &V->u.s, f0, 16384 + p[P_E2] * 387, brit, damp, acc, 0, src == CS_PLUCK ? p[P_E5] * 516 : 0);
        if (src == CS_PLUCK) {
            px_string_excite(&B, &V->u.s, y, n);
            for (i = 0; i < n; i++)
                x[i] += y[i];
        }
        px_string_run(&B, &V->u.s, x, y, n);
        for (i = 0; i < n; i++)
            y[i] += d[i];
    } else {
        const uint32_t osh = src == CS_STRIKE ? 28u : 30u;   /* STRKE: its impulse a quarter (above) */
        for (i = 0; i < n; i++)                         /* AIR's click straight out */
            y[i] = d[i];
        for (k = 0; k < nm; k++) {                      /* the modes, band-pass (phys_dsp.c px_modal_run), one at a
                                                         * time through the block: its state and coefficients held */
            const px_mode_t c = V->u.m.c[k];
            int32_t s1 = V->u.m.s[k][0], s2 = V->u.m.s[k][1], tt, vv;
            if (!c.a) {                                 /* not heard: at rest */
                V->u.m.s[k][0] = V->u.m.s[k][1] = 0;
                continue;
            }
            for (i = 0; i < n; i++) {
                tt = px_m(c.gh, x[i] - px_m(c.rpg, s1, 28) - s2, 30);
                vv = s1 + tt;
                s1 = vv + tt;
                tt = px_m(c.g, vv, 28);
                s2 += tt + tt;
                y[i] += px_m(c.a, vv, osh);             /* Q20 */
            }
            V->u.m.s[k][0] = s1;
            V->u.m.s[k][1] = s2;
        }
    }
    for (i = 0; i < n; i++) {
        int32_t s = px_m(y[i], g, 20);
        out[i] += voice_amp(soft_knee(s, 24000), m, i) * 2;
    }
}

static const preset_t CUERPO_PRESETS[] = {
    /* name, {SRC, BODY, SIZE, DAMP, BRIT, POS, TOUCH, AIR}, {A D S R}, fenv, mono. The held sources (BOW, BLOW, BUZZ)
     * keep TOUCH low: on the FM-1 the velocity alone holds them */
    {"SHORT HARP", {CS_PLUCK, CR_STRING, 8, 88, 70, 30, 60, 10}, {0, 100, 127, 60}, 0, 0, FX(0, 15, 20, 45)},
    {"PSALTERY", {CS_STRIKE, CR_STRING, 30, 100, 80, 20, 60, 20}, {0, 100, 127, 70}, 0, 0, FX(0, 15, 20, 50)},
    {"BOWED STR", {CS_BOW, CR_STRING, 4, 110, 60, 18, 0, 30}, {30, 90, 127, 50}, 0, 0, FX(0, 20, 10, 55)},
    {"AEOLIAN", {CS_BLOW, CR_STRING, 10, 112, 70, 30, 0, 50}, {50, 90, 127, 80}, 0, 0, FX(0, 20, 20, 70)},
    {"MARIMBA LO", {CS_STRIKE, CR_TUBE, 127, 90, 40, 10, 60, 10}, {0, 100, 127, 60}, 0, 0, FX(0, 0, 15, 35), XP(P_TRANS + 1, -12)},
    {"QUENA", {CS_BLOW, CR_TUBE, 120, 100, 50, 10, 0, 40}, {20, 90, 127, 30}, 0, 1, FX(0, 0, 20, 50)},
    {"REED PIPE", {CS_BUZZ, CR_TUBE, 0, 100, 50, 8, 0, 10}, {10, 90, 127, 24}, 0, 0, FX(0, 10, 10, 40)},
    {"HARP BELL", {CS_PLUCK, CR_PLATE, 100, 110, 80, 14, 60, 6}, {0, 100, 127, 90}, 0, 0, FX(0, 15, 25, 60)},
    {"VIBES", {CS_STRIKE, CR_PLATE, 64, 104, 60, 20, 70, 0}, {0, 100, 127, 80}, 0, 0, FX(0, 20, 15, 45)},
    {"BELL", {CS_STRIKE, CR_PLATE, 127, 118, 90, 10, 70, 10}, {0, 100, 127, 110}, 0, 0, FX(0, 10, 20, 65)},
    {"WOOD BAR", {CS_STRIKE, CR_PLATE, 0, 80, 50, 24, 70, 30}, {0, 100, 127, 40}, 0, 0, FX(0, 0, 15, 30)},
    {"SAW BLADE", {CS_BOW, CR_PLATE, 72, 116, 40, 6, 0, 20}, {40, 90, 127, 70}, 0, 0, FX(0, 20, 20, 70)},
    {"GLASS HARM", {CS_BUZZ, CR_PLATE, 110, 110, 20, 4, 0, 0}, {40, 90, 127, 70}, 0, 0, FX(0, 20, 20, 70)},
    {"SLIT DRUM", {CS_STRIKE, CR_BOX, 50, 100, 50, 20, 70, 20}, {0, 100, 127, 40}, 0, 0, FX(0, 0, 15, 30)},
    {"BOX BASS", {CS_BUZZ, CR_BOX, 100, 100, 60, 10, 0, 10}, {4, 90, 127, 20}, 0, 1, FX(0, 0, 0, 10), XP(P_TRANS + 1, -12)},
    {"INIT", {CS_PLUCK, CR_STRING, 0, 80, 70, 30, 40, 0}, {0, 64, 127, 40}, 0, 0, FX(0, 0, 0, 0)},
};

static const engine_t ENG_CUERPO = {
    .name = "REZO",
    .page_title = {"BODY", "TOUCH"},
    .edit = {
        {"SRC", F_ENUM, 0, CS_COUNT - 1, 0, (const char *const[]){"PLUCK", "STRKE", "BOW", "BLOW", "BUZZ"}, 0},
        {"BODY", F_ENUM, 0, CR_COUNT - 1, 0, (const char *const[]){"STRNG", "PLATE", "TUBE", "BOX"}, 0},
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
