/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition (JJ, 25-Dec): J-CZ1's panel, the complete instrument's (je_cz1.c CZ_FULL), on the panel framework
 * (yei_panel.h), with the original's names and its order:
 *   K1..K8   EFFECT:  BEND RANGE (the synth's, not the preset's), PORTA TIME, KEY TRANS (G .. C .. F#) | VIBRATO WAVE
 *                     DELAY RATE DEPTH
 *            LINES:   DCO 1 WAVE FORM FIRST SECOND, KEY FOLLOW DCW 1 DCA 1 | line 2's
 *            DCO 1 .. DCA 2: the envelope chosen on PADS 2: STEP, its RATE and LEVEL, the SUSTAIN and END points; its
 *                     curve in the place of K6 .. K8
 *            DET:     DETUNE + / -, OCT, NOTE, FINE
 *            FX:      every synth's
 *   PADS 1   BEND RANGE, VIBRATO ON | LINE SELECT 1 2 1+2' 1+1' || PORTA TIME, ON | SOLO | KEY TRANS | RING NOISE
 *   PADS 2   VIBRATO | DCO 1: WAVE FORM ENV | DCW 1: KEY FOLLOW ENV | DCA 1: so | DETUNE || line 2's
 * The pads that choose (BEND RANGE, PORTA TIME, KEY TRANS and all of PADS 2) open the page with their knob; one of them
 * is lit, the last. The faders (ENV) are the volume's envelopes', both lines': ATTACK the first step's RATE, DECAY those
 * up to SUSTAIN, SUSTAIN that step's LEVEL, RELEASE the RATEs after it.
 * A sound of the engine before (CZ_HW 0, 1) plays as it did and shows what it would be here (cz_convert); the first
 * knob or pad of the tone's makes it that, in the track only: the preset stored stays until it is written over */
#include "yei_panels_common.h"

#ifndef YCZ_CURVE
#define YCZ_CURVE 1              /* the envelope's drawing; 0: none (K6 .. K8 empty) */
#endif
/* one hue per synth (P2 LIVEnPERF, as the others): cyan, the same tone on every page */
#define YZ_COL0 0x6DF7u   /* #6cbebe */
#define YZ_COL1 YZ_COL0
#define YZ_COLFX YZ_COL0
#define YZ_PA 0x00D2D2u          /* the synth's pads */
#define YZ_SYN 5u                /* (yei_velo.h) its number there: BEND */

/* its own knobs. The first eight and OCT NOTE FINE NEG: the tone's values, YZ_P their parameters */
enum { YZ_W1A = YEI_K_OWN0, YZ_W1B, YZ_KW1, YZ_KA1, YZ_W2A, YZ_W2B, YZ_KW2, YZ_KA2, YZ_NEG, YZ_OCT, YZ_NOTE, YZ_FINE, YZ_NTV,
       YZ_STEP = YZ_NTV, YZ_RATE, YZ_LEVEL, YZ_SUS, YZ_END, YZ_VWAVE, YZ_VDELAY, YZ_VRATE, YZ_VDEPTH, YZ_PTIME, YZ_KEYT, YZ_TMIX, YZ_TMLV,
       YZ_BEND = YEI_K_BEND };
#define YZ_NV (YZ_NTV - YZ_W1A)
static const uint8_t YZ_P[YZ_NV] = {CF_W1A, CF_W1B, CF_KFW(0), CF_KFA(0), CF_W2A, CF_W2B, CF_KFW(1), CF_KFA(1),
                                    CF_NEG, CF_OCT, CF_NOTE, CF_FINE};
static const uint8_t YZ_MAX[YZ_NV] = {7, 8, 9, 9, 8, 8, 9, 9, 127, 3, 11, 60};
enum { YZ_PG_FX1, YZ_PG_LINES, YZ_PG_ENV, YZ_PG_DET };

/* ---- the tone as the panel shows it ---- */
static struct { uint32_t sig; uint8_t v[YZ_NV], sel; cz_tone_t q; } ycz_old CZ_POOL;   /* the last older sound's, converted */
static const cz_tone_t *ycz_tone(const track_t *t)
{
    uint32_t i, h = 2166136261u;
    int16_t p[P_COUNT];
    if (CZ_ISFULL(t->p))
        return CZ_TONE(t);
    for (i = 0; i < P_COUNT; i++)
        h = (h ^ (uint32_t)(uint16_t)t->p[i]) * 16777619u;
    if (h != ycz_old.sig) {
        memcpy(p, t->p, sizeof p);
        cz_convert(p, &ycz_old.q);
        for (i = 0; i < YZ_NV; i++)
            ycz_old.v[i] = (uint8_t)p[YZ_P[i]];
        ycz_old.sel = (uint8_t)p[CF_SEL];
        ycz_old.sig = h;
    }
    return &ycz_old.q;
}
static int32_t ycz_val(const track_t *t, uint32_t k)        /* value k of the tone's */
{
    k = (k - YZ_W1A) % YZ_NV;
    if (CZ_ISFULL(t->p))
        return clamp(t->p[YZ_P[k]], k == 4u ? 1 : 0, YZ_MAX[k]);
    (void)ycz_tone(t);
    return ycz_old.v[k];
}
static int32_t ycz_sel(const track_t *t)
{
    if (CZ_ISFULL(t->p))
        return clamp(t->p[CF_SEL], 0, 3);
    (void)ycz_tone(t);
    return ycz_old.sel;
}
static int32_t ycz_vib_val(const track_t *t, int rate)      /* VIBRATO's RATE or DEPTH, 0..99 */
{
    int16_t p[P_COUNT];
    memcpy(p, t->p, sizeof p);
    if (!CZ_ISFULL(p))
        cz_conv_vib(p);
    return rate ? (p[P_LRATE] * 198 + 127) / 254 : cz_vdepth99(p);
}
/* the track's sound a complete tone from here on (once; the notes sounding start their envelopes again) */
static cz_tone_t *ycz_full(track_t *t)
{
    if (!CZ_ISFULL(t->p)) {
        int16_t p[P_COUNT];
        cz_tone_t q;
        uint32_t k, i;
        memcpy(p, t->p, sizeof p);
        cz_convert(p, &q);
        k = fm1__lock();
        for (i = 0; i < NVOICE; i++) {
            cz_vst_t *z = &CZ_MEM(t)->v[i];
            memset(z->ev, 0, sizeof z->ev);
            memset(z->es, 0, sizeof z->es);
            t->v[i].s[6] = -1;
            t->v[i].s[7] = 0;
        }
        *CZ_TONE(t) = q;
        memcpy(t->p, p, sizeof p);
        fm1__unlock(k);
        yei_touch(t);
    }
    return CZ_TONE(t);
}
static void ycz_set(track_t *t, uint32_t k, int32_t v)
{
    (void)ycz_full(t);
    yei_put(t, YZ_P[(k - YZ_W1A) % YZ_NV], v);
}

/* ---- the envelope chosen and its step ---- */
static const char *const YCZ_ENVN[6] = {"DCO 1", "DCW 1", "DCA 1", "DCO 2", "DCW 2", "DCA 2"};
static uint8_t ycz_env = CZE_DCA, ycz_step;                     /* 0 .. 5, 0 .. 7 */
static uint32_t ycz_st(const cz_tone_t *q)                      /* the step shown: none past END */
{
    uint32_t e = (uint32_t)clamp(q->end[ycz_env], 1, 8) - 1u;
    return ycz_step > e ? e : ycz_step;
}
static const char *ycz_pgname(uint32_t pg) { return pg == YZ_PG_ENV ? YCZ_ENVN[ycz_env] : 0; }

/* the vibrato's four waves as the panel numbers them: 0 triangle, 1 rising, 2 falling, 3 square; 4: another's (S&H) */
static int32_t ycz_vw(const track_t *t)
{
    int32_t w = t->p[P_LWAVE];
    return w <= 1 ? 0 : w == 2 ? (t->p[P_LD_PIT] < 0 ? 2 : 1) : w == 3 ? 3 : 4;
}
static int32_t ycz_99(int32_t v, int32_t top) { return (clamp(v, 0, top) * 198 + top) / (2 * top); }   /* 0..top as 0..99 */
static int32_t ycz_tmlv(const track_t *t)                       /* TONE MIX's LEVEL, 1..9, on or off */
{
    int32_t v = CZ_ISFULL(t->p) ? t->p[CF_MIXL] & 15 : 0;
    return v >= 1 && v <= 9 ? v : 5;
}
static int32_t ycz_key(const track_t *t)                        /* KEY TRANS, -5 (G) .. 0 (C) .. 6 (F#), of P_TRANS */
{
    int32_t v = t->p[P_TRANS] + 53;                             /* (the rest its octave, OCT- / OCT+'s kind) */
    return v % 12 - 5;
}

static int32_t ycz_num(char *v, int32_t x, int32_t top) { fmt_int(v, x); return x * 100 / top; }
static int ycz_kshow(const track_t *t, uint32_t id, char *v)
{
    static const char *const K[12] = {"G", "G#", "A", "A#", "B", "C", "C#", "D", "D#", "E", "F", "F#"};
    const cz_tone_t *q;
    int32_t x;
    uint32_t s;
    if (id >= YZ_W1A && id < YZ_NTV) {
        x = ycz_val(t, id);
        switch (id) {
        case YZ_W1A: x++; break;                                /* (FIRST: 1 .. 8) */
        case YZ_NEG: str_cpy(v, x >= 64 ? "-" : "+", 24); return x >= 64 ? 0 : 100;
        case YZ_W1B: case YZ_W2B:
            if (!x) {
                str_cpy(v, "OFF", 24);
                return 0;
            }
            break;
        default: break;
        }
        return ycz_num(v, x, id == YZ_W1A || id == YZ_W2A ? 8 : YZ_MAX[id - YZ_W1A]);
    }
    if (id >= YZ_STEP && id <= YZ_END) {
        q = ycz_tone(t);
        s = ycz_st(q);
        switch (id) {
        case YZ_STEP: return ycz_num(v, (int32_t)s + 1, 8);
        case YZ_RATE: return ycz_num(v, q->rate[ycz_env][s], 99);
        case YZ_LEVEL: return ycz_num(v, s + 1u >= q->end[ycz_env] ? 0 : q->level[ycz_env][s], 99);
        case YZ_SUS:
            if (q->sus[ycz_env])
                return ycz_num(v, q->sus[ycz_env], 8);
            str_cpy(v, "OFF", 24);
            return 0;
        default: return ycz_num(v, q->end[ycz_env], 8);
        }
    }
    switch (id) {
    case YZ_VWAVE:
        x = ycz_vw(t);
        if (x == 4)
            str_cpy(v, "S&H", 24);
        else
            fmt_int(v, x + 1);
        return (x + 1) * 25 > 100 ? 100 : (x + 1) * 25;
    case YZ_VDELAY: return ycz_num(v, ycz_99(t->p[P_LFADE], 127), 99);
    case YZ_VRATE: return ycz_num(v, ycz_vib_val(t, 1), 99);
    case YZ_VDEPTH: return ycz_num(v, ycz_vib_val(t, 0), 99);
    case YZ_PTIME: return ycz_num(v, ycz_99(t->p[P_GLIDE], 127), 99);
    case YZ_KEYT:
        x = ycz_key(t) + 5;
        str_cpy(v, K[x % 12], 24);
        return x * 100 / 11;
    case YZ_TMIX:
        x = CZ_ISFULL(t->p) ? t->p[CF_MIX] : 0;
        if (x)
            return ycz_num(v, x, (int32_t)yg_count(YEI_GZ));
        str_cpy(v, "OFF", 24);
        return 0;
    case YZ_TMLV: return ycz_num(v, ycz_tmlv(t), 9);
    case YZ_BEND: return ycz_num(v, (int32_t)bend_get(YZ_SYN), 12);
    default: return -1;
    }
}
/* TONE MIX: tone n of the group (0 none) under the track's sound at its LEVEL, on */
static ypn_keep_t ycz_vib;                                       /* the DEPTH VIBRATO ON puts back */
static void ycz_tmix(track_t *t, int32_t n, int32_t lv, int on)
{
    char b[16];
    (void)ycz_full(t);
    if (on && ypn_mono_on(t))                           /* (0.9.6) SOLO and TONE MIX: one puts the other out, as the original's */
        yei_put(t, P_VOICE, V_POLY);
    if (n != t->p[CF_MIX])
        yei_put(t, CF_MIXV, t->p[P_LEVEL]);
    yei_put(t, CF_MIX, n);
    yei_put(t, CF_MIXL, on ? lv : lv + 16);
    if (n && jr_name_of(YEI_GZ * YEI_GSIZE + (uint32_t)n - 1u, b))
        ui_say(on ? "MIX " : "OFF ", b);
    else
        ui_message("TONE MIX OFF");
}
/* x of 0..99 s detents on, as the value 0..top it stands for (top 127: every one of the 100 has its own) */
static int32_t ycz_turn99(int32_t v, int32_t s, int32_t top)
{
    int32_t x = clamp(ycz_99(v, top) + jr_kaccel(jr_hot, s, 99), 0, 99), r = (x * top * 2 + 99) / 198;
    return r == v && s ? clamp(v + (s > 0 ? 1 : -1), 0, top) : r;
}
static void ycz_kturn(track_t *t, uint32_t id, int32_t s)
{
    cz_tone_t *q;
    uint32_t e = ycz_env, st;
    int32_t x, d = s > 0 ? 1 : -1;
    if (!s)
        return;
    if (id >= YZ_W1A && id < YZ_NTV) {
        x = ycz_val(t, id);
        if (id == YZ_NEG)
            x = s < 0 ? 127 : 0;
        else
            x = clamp(x + (id == YZ_FINE ? jr_kaccel(jr_hot, s, 60) : d), id == YZ_W2A ? 1 : 0, YZ_MAX[id - YZ_W1A]);
        if ((id == YZ_W1B || id == YZ_W2B) && x > 5 && ycz_val(t, id - 1u) + (id == YZ_W1B) > 5)
            x = 5;                                              /* (the instrument: one of the two from 6 .. 8, not both) */
        ycz_set(t, id, x);
        if ((id == YZ_W1A || id == YZ_W2A) && x + (id == YZ_W1A) > 5 && ycz_val(t, id + 1u) > 5)
            ycz_set(t, id + 1u, 5);
        return;
    }
    if (id == YZ_STEP) {                                        /* (not the sound's: where RATE and LEVEL are) */
        q = (cz_tone_t *)ycz_tone(t);
        ycz_step = (uint8_t)clamp((int32_t)ycz_st(q) + d, 0, q->end[e] - 1);
        return;
    }
    if (id >= YZ_RATE && id <= YZ_END) {
        q = ycz_full(t);
        st = ycz_st(q);
        switch (id) {
        case YZ_RATE: q->rate[e][st] = (uint8_t)clamp(q->rate[e][st] + jr_kaccel(jr_hot, s, 99), 0, 99); break;
        case YZ_LEVEL:
            if (st + 1u >= q->end[e]) {
                ui_message("END: LEVEL 0");
                return;
            }
            q->level[e][st] = (uint8_t)clamp(q->level[e][st] + jr_kaccel(jr_hot, s, 99), 0, 99);
            break;
        case YZ_SUS: q->sus[e] = (uint8_t)clamp(q->sus[e] + d, 0, q->end[e] - 1); break;   /* (END is never held) */
        default: q->end[e] = (uint8_t)clamp(q->end[e] + d, q->sus[e] + 1, 8); break;
        }
        yei_touch(t);
        return;
    }
    switch (id) {
    case YZ_VWAVE: {
        static const uint8_t W[4] = {1, 2, 2, 3};
        int32_t dp = t->p[P_LD_PIT] < 0 ? -t->p[P_LD_PIT] : t->p[P_LD_PIT];
        x = clamp(ycz_vw(t) + d, 0, 3);
        yei_put(t, P_LWAVE, W[x]);
        yei_put(t, P_LD_PIT, x == 2 ? -dp : dp > 63 ? 63 : dp);
        break;
    }
    case YZ_VDELAY: yei_put(t, P_LFADE, ycz_turn99(t->p[P_LFADE], s, 127)); break;
    case YZ_VRATE:
        (void)ycz_full(t);
        yei_put(t, P_LRATE, ycz_turn99(t->p[P_LRATE], s, 127));
        break;
    case YZ_VDEPTH: {
        int32_t n;
        int16_t p[P_COUNT];
        (void)ycz_full(t);
        memcpy(p, t->p, sizeof p);
        n = p[P_LWAVE] == 2 && p[P_LD_PIT] < 0;
        cz_vdepth_set(p, clamp(cz_vdepth99(p) + jr_kaccel(jr_hot, s, 99), n, 99), n);   /* (the falling wave is the sign: 1 is its least) */
        yei_put(t, P_LD_PIT, p[P_LD_PIT]);
        yei_put(t, CF_VODD, p[CF_VODD]);
        if (!p[P_LD_PIT])                               /* (DEPTH down to 0: off, and nothing for the pad to bring back) */
            ypn_keep(&ycz_vib, 0);
        break;
    }
    case YZ_PTIME: yei_put(t, P_GLIDE, ycz_turn99(t->p[P_GLIDE], s, 127)); break;
    case YZ_TMIX:
        x = clamp((CZ_ISFULL(t->p) ? t->p[CF_MIX] : 0) + d, 0, (int32_t)yg_count(YEI_GZ));
        ycz_tmix(t, x, ycz_tmlv(t), x > 0);
        break;
    case YZ_TMLV:
        (void)ycz_full(t);
        x = clamp(ycz_tmlv(t) + d, 1, 9);
        yei_put(t, CF_MIXL, t->p[CF_MIXL] > 0 && t->p[CF_MIXL] < 10 ? x : x + 16);
        break;
    case YZ_KEYT:
        x = ycz_key(t);
        x = t->p[P_TRANS] - x + clamp(x + d, -5, 6);
        if (x >= -24 && x <= 24)
            yei_put(t, P_TRANS, x);
        break;
    case YZ_BEND:
        bend_set(YZ_SYN, (uint32_t)clamp((int32_t)bend_get(YZ_SYN) + d, 1, 12));
        velo_export(favorites.factory);
        settings_later();
        break;
    default: break;
    }
}

/* the waves as the panel draws them, 24 x 16 px round the knob's centre */
#define YI YEI_ICON_END
static const int8_t YCZ_WI[8][24] = {
    {-12, 7, -12, -8, 12, 7, YI, YI}, {-12, 7, -12, -8, 0, -8, 0, 7, 12, 7, YI, YI},
    {-12, 7, -9, -8, -6, 7, 12, 7, YI, YI}, {-12, 7, -10, -8, -7, 5, -2, -6, 2, -8, 6, -6, 12, 7, YI, YI},
    {-12, 7, -9, -1, -5, -6, 0, -8, 0, 7, 12, 7, YI, YI}, {-12, 7, -10, -8, -7, 5, -4, -5, -1, 6, 2, -1, 5, 7, 8, 3, 12, 7, YI, YI},
    {-12, 7, -9, 3, -7, 7, -4, -3, -2, 5, 0, -8, 2, 5, 4, -3, 7, 7, 9, 3, 12, 7, YI, YI},
    {-12, 7, -9, -8, -6, 5, -3, -8, 0, 5, 3, -8, 6, 5, 9, -8, 12, 7, YI, YI}};
static const int8_t YCZ_VI[4][16] = {
    {-12, 3, -6, -7, 6, 6, 12, -3, YI, YI}, {-12, 7, 12, -8, 12, 7, YI, YI}, {-12, 7, -12, -8, 12, 7, YI, YI},
    {-12, 7, -12, -8, 0, -8, 0, 7, 12, 7, 12, -8, YI, YI}};
static const int8_t *ycz_kicon(const track_t *t, uint32_t id)
{
    int32_t w;
    if (id == YZ_VWAVE)
        return (w = ycz_vw(t)) < 4 ? YCZ_VI[w] : 0;
    if (id != YZ_W1A && id != YZ_W1B && id != YZ_W2A && id != YZ_W2B)
        return 0;
    w = ycz_val(t, id) + (id == YZ_W1A);
    return w ? YCZ_WI[(w - 1) & 7] : 0;
}

/* ---- the faders: the volume's envelopes, both lines' ---- */
static int32_t ycz_adsr(track_t *t, uint32_t i, int32_t v)
{
    const cz_tone_t *q = CZ_TONE(t);
    uint32_t l, k, a, b, first;
    int32_t was = -1, d = 0, x;
    if (!CZ_ISFULL(t->p))
        return -1;                                              /* (an older sound: its own A D S R) */
    first = cz_line_of(t->p, 0);
    for (l = 0; l < 2u; l++) {                                  /* the line heard first, then the other by as much */
        uint32_t e = 3u * (first ^ l) + CZE_DCA, sus = q->sus[e], end = q->end[e];
        uint8_t *y = i == 2u ? CZ_TONE(t)->level[e] : CZ_TONE(t)->rate[e];
        a = i == 0u ? 0u : i == 1u ? 1u : i == 2u ? (sus ? sus - 1u : 0u) : sus ? sus : end - 1u;
        b = i == 0u ? 1u : i == 1u ? (sus ? sus : end - 1u) : i == 2u ? (sus ? sus : 0u) : end;
        if (a >= b)                                             /* (no such step) */
            continue;
        if (was < 0) {
            was = y[a];
            if (v < 0)
                break;
            x = (v * 99 + 63) / 127;
            d = (i == 2u ? x : 99 - x) - was;
            was = i == 2u ? x : 99 - x;
        }
        for (k = a; d && k < b; k++)
            y[k] = (uint8_t)clamp(y[k] + d, 0, 99);
    }
    if (d)
        yei_touch(t);
    if (was < 0)
        return v < 0 ? 0 : v;
    return v >= 0 ? v : ((i == 2u ? was : 99 - was) * 127 + 49) / 99;
}

/* ---- the envelope's curve ---- */
#if YCZ_CURVE
#define YCZ_CX0 70                      /* on the centre (its row 0 at the screen's 56): rows 148 .. 196 of the screen */
#define YCZ_CX1 231
#define YCZ_CY0 98
#define YCZ_CY1 140
static uint32_t ycz_curve(int32_t dx, int draw)
{
    const cz_tone_t *q;
    uint32_t e = ycz_env, end, sus, st, s, sum = 0, w[9], h = 2166136261u;
    int32_t x = YCZ_CX0, y = YCZ_CY1, i;
    if (jr_page != YZ_PG_ENV)
        return 0;
    q = ycz_tone(TSEL);
    end = q->end[e], sus = q->sus[e], st = ycz_st(q);
    for (s = 0; s < end; s++) {                                 /* a step's width: slower, wider */
        w[s] = 8u + (99u - q->rate[e][s]) / 3u;
        sum += w[s];
        h = ((h ^ q->rate[e][s]) * 16777619u ^ q->level[e][s]) * 16777619u;
    }
    if (!draw)
        return (h ^ (end | sus << 4 | st << 8 | e << 12)) * 16777619u | 1u;
    w[8] = sus ? sum / 4u + 8u : 0u;                            /* (held: dashed) */
    sum += w[8];
    cv_rect(YCZ_CX0 - dx, YCZ_CY1 + 2, YCZ_CX1 - YCZ_CX0, 1, JR_TRACK);
    for (s = 0; s < end; s++) {
        int32_t x1 = x + (int32_t)(w[s] * (YCZ_CX1 - YCZ_CX0) / sum);
        int32_t y1 = YCZ_CY1 - (s + 1u == end ? 0 : q->level[e][s]) * (YCZ_CY1 - YCZ_CY0) / 99;
        for (i = 0; i < (s == st ? 3 : 2); i++)                  /* (as thick across as down) */
            cv_line_t(x - dx + i, y, x1 - dx + i, y1, s == st ? JR_WHITE : YZ_COL0, s == st ? 3 : 2);
        x = x1, y = y1;
        if (s + 1u == sus) {
            x1 = x + (int32_t)(w[8] * (YCZ_CX1 - YCZ_CX0) / sum);
            for (i = x + 3; i + 4 < x1; i += 8)
                cv_rect(i - dx, y, 5, 2, YZ_COL0);
            x = x1;
        }
    }
    return 0;
}
#endif

/* ---- the pads ---- */
enum { YZ_BNDR, YZ_VIBON, YZ_L1, YZ_L2, YZ_L12, YZ_L11, YZ_TIME, YZ_PON, YZ_SOLO, YZ_TMON, YZ_KEY, YZ_RING, YZ_NOISE,
       YZ_VIB, YZ_WF1, YZ_EN0, YZ_KF1, YZ_EN1, YZ_KA, YZ_EN2, YZ_DET, YZ_WF2, YZ_EN3, YZ_KF2, YZ_EN4, YZ_KB, YZ_EN5, YZ_NONE };
#define YZ_ORDER_1 YZ_BNDR, YZ_VIBON, YZ_NONE, YZ_NONE, YZ_L1, YZ_L2, YZ_L12, YZ_L11, \
                   YZ_TIME, YZ_PON, YZ_SOLO, YZ_TMON, YZ_KEY, YZ_RING, YZ_NOISE
#define YZ_ORDER_2 YZ_VIB, YZ_WF1, YZ_EN0, YZ_KF1, YZ_EN1, YZ_KA, YZ_EN2, YZ_DET, \
                   YZ_NONE, YZ_WF2, YZ_EN3, YZ_KF2, YZ_EN4, YZ_KB, YZ_EN5
static const uint8_t YZ_AT[31] = {YZ_ORDER_1, YZ_NONE, YZ_ORDER_2};
/* what a choosing pad opens: page * 8 + knob, 0xF0 + e: envelope e */
static const uint8_t YZ_OPEN[YZ_NONE] = {
    [YZ_BNDR] = YZ_PG_FX1 * 8 + 0, [YZ_TIME] = YZ_PG_FX1 * 8 + 1, [YZ_KEY] = YZ_PG_FX1 * 8 + 2, [YZ_VIB] = YZ_PG_FX1 * 8 + 3,
    [YZ_WF1] = YZ_PG_LINES * 8 + 0, [YZ_KF1] = YZ_PG_LINES * 8 + 2, [YZ_KA] = YZ_PG_LINES * 8 + 3,
    [YZ_WF2] = YZ_PG_LINES * 8 + 4, [YZ_KF2] = YZ_PG_LINES * 8 + 6, [YZ_KB] = YZ_PG_LINES * 8 + 7, [YZ_DET] = YZ_PG_DET * 8,
    [YZ_EN0] = 0xF0, [YZ_EN1] = 0xF1, [YZ_EN2] = 0xF2, [YZ_EN3] = 0xF3, [YZ_EN4] = 0xF4, [YZ_EN5] = 0xF5};
static uint8_t ycz_chosen = YZ_NONE;                            /* the last of them: lit */

static void ycz_press(int p)
{
    track_t *t = TSEL;
    uint32_t f = p >= 0 && p < 31 ? YZ_AT[p] : YZ_NONE;
    int32_t m;
    switch (f) {
    case YZ_NONE: return;
    case YZ_VIBON:                                      /* (0.9.6, as the original's: at DEPTH 0 it does not come on) */
        if (!t->p[P_LD_PIT] && !ypn_kept(&ycz_vib, 0)) {
            ui_message("VIB DEPTH IS 0");
            return;
        }
        ypn_switch(t, P_LD_PIT, &ycz_vib, 0, "VIBRATO ");
        return;
    case YZ_PON: ypn_switch(t, P_GLIDE, &ypn_glide_k, YPN_GLIDE_DEF, "Porta "); return;
    case YZ_TMON:
        m = cz_mix_lv(t->p) != 0;
        ycz_tmix(t, CZ_ISFULL(t->p) && t->p[CF_MIX] ? t->p[CF_MIX] : 1, ycz_tmlv(t), !m);
        return;
    case YZ_SOLO:
        m = ypn_mono_on(t);
        if (!m && cz_mix_lv(t->p))
            ycz_tmix(t, t->p[CF_MIX], ycz_tmlv(t), 0);
        yei_put(t, P_VOICE, m ? V_POLY : V_LEGATO);
        ui_say("SOLO ", m ? "OFF" : "ON");
        return;
    case YZ_L1: case YZ_L2: case YZ_L12: case YZ_L11: {
        static const char *const N[4] = {"1", "2", "1+2'", "1+1'"};
        (void)ycz_full(t);
        yei_put(t, CF_SEL, (int32_t)(f - YZ_L1));
        ui_say("LINE SELECT ", N[f - YZ_L1]);
        return;
    }
    case YZ_RING: case YZ_NOISE:
        if (ycz_sel(t) < 2) {
            ui_message("USE 1+2' 1+1'");
            return;
        }
        (void)ycz_full(t);
        m = f == YZ_RING ? 1 : 2;
        m = t->p[CZ_LINE] == m ? 0 : m;
        yei_put(t, CZ_LINE, m);
        ui_say(f == YZ_RING ? "RING " : "NOISE ", m ? "ON" : "OFF");
        return;
    default: break;
    }
    ycz_chosen = (uint8_t)f;
    if (YZ_OPEN[f] >= 0xF0u) {
        if (ycz_env != (YZ_OPEN[f] & 7u))
            ycz_step = 0;
        ycz_env = YZ_OPEN[f] & 7u;
        yei_open_page(YZ_PG_ENV, 0);
    } else
        yei_open_page(YZ_OPEN[f] >> 3, YZ_OPEN[f] & 7u);
}
static int ycz_lit(int p)
{
    const track_t *t = TSEL;
    uint32_t f = p >= 0 && p < 31 ? YZ_AT[p] : YZ_NONE;
    switch (f) {
    case YZ_NONE: return 0;
    case YZ_VIBON: return t->p[P_LD_PIT] != 0;
    case YZ_PON: return t->p[P_GLIDE] != 0;
    case YZ_SOLO: return ypn_mono_on(t);
    case YZ_TMON: return cz_mix_lv(t->p) != 0;
    case YZ_L1: case YZ_L2: case YZ_L12: case YZ_L11: return ycz_sel(t) == (int32_t)(f - YZ_L1);
    case YZ_RING: case YZ_NOISE: return ycz_sel(t) >= 2 && t->p[CZ_LINE] == (f == YZ_RING ? 1 : 2);
    default: return f == ycz_chosen;
    }
}

static const yei_psec_t YCZ_KS_0[] = {{"BEND", 0, 0}, {"PORTAMENTO", 1, 1, 1}, {"KEY", 2, 2, 2}, {"VIBRATO", 3, 6}, {0}};
static const yei_psec_t YCZ_KS_1[] = {{"DCO 1 WAVE FORM", 0, 1}, {"KEY FOLLOW", 2, 3, 1}, {"DCO 2 WAVE FORM", 4, 5, 2}, {"KEY FOLLOW", 6, 7}, {0}};
static const yei_psec_t YCZ_KS_2[] = {{"\1 ENV STEP", 0, 2}, {"POINT", 3, 3, 1}, {"POINT", 4, 4, 1}, {0}};
static const yei_psec_t YCZ_KS_3[] = {{"DETUNE", 0, 3}, {"TONE MIX", 4, 5, 1}, {0}};
static const yei_psec_t YCZ_KS_FX[] = {{"SOUND", 0, 0}, {"REVERB", 1, 2, 2}, {"ECHO", 3, 6, 1}, {"OUTPUT", 7, 7}, {0}};
static const char *const YCZ_DIAL[YEI_NPG][8] = {
    {"RANGE", "TIME", "TRANSPOSE", "WAVE", "DELAY", "RATE", "DEPTH", 0},
    {"FIRST", "SECOND", "DCW 1", "DCA 1", "FIRST", "SECOND", "DCW 2", "DCA 2"},
    {"STEP", "RATE", "LEVEL", "SUSTAIN", "END", 0, 0, 0},
    {"+ / -", "OCTAVE", "NOTE", "FINE", "TONE", "LEVEL", 0, 0},
    {"VINTAGE", "TIME", "LEVEL", "HEADS", "TIME", "REPEAT", "LEVEL", "LEVEL"}};
static const yei_psec_t YCZ_SEC[] = {{"EFFECT", 0, 1}, {"LINE SELECT", 4, 7}, {"PORTAMENTO", 8, 9}, {"MODULATION", 13, 14},
    {"DCO 1", 17, 18}, {"DCW 1", 19, 20}, {"DCA 1", 21, 22}, {"DCO 2", 25, 26}, {"DCW 2", 27, 28}, {"DCA 2", 29, 30}, {0}};
static const yei_pad_t YCZ_PAD2[15] = {
    {"VIBRATO", YZ_PA, "VIBRATO"}, {"DCO 1 WAVE", YZ_PA, "WAVE FORM"}, {"DCO 1 ENV", YZ_PA, "ENV"}, {"DCW 1 KEY", YZ_PA, "KEY FOLLOW"},
    {"DCW 1 ENV", YZ_PA, "ENV"}, {"DCA 1 KEY", YZ_PA, "KEY FOLLOW"}, {"DCA 1 ENV", YZ_PA, "ENV"}, {"DETUNE", YZ_PA, "DETUNE"},
    YEI_PAD_FREE, {"DCO 2 WAVE", YZ_PA, "WAVE FORM"}, {"DCO 2 ENV", YZ_PA, "ENV"}, {"DCW 2 KEY", YZ_PA, "KEY FOLLOW"},
    {"DCW 2 ENV", YZ_PA, "ENV"}, {"DCA 2 KEY", YZ_PA, "KEY FOLLOW"}, {"DCA 2 ENV", YZ_PA, "ENV"}};
#define YZ_EMPTY {"", 0, YEI_K_NONE, 0, 0}
const yei_panel_t YEI_PCZ = {
    .engi = ENGI_PHASE,
    .logo = "J-CZ1",
    .ename = "DCA ENVELOPE",
    .model = "CZ1",
    .band = 0x2AEBu,   /* #295d5a */
    .band2 = 0x08E3u,   /* #0e1f1f: the band at 22 % */
    .seg = 0x6DF7u,   /* #6cbebe: the preset number, the bars' colour */
    .pg = {
        {"EFFECT", YZ_COL0, {{"BND", "BEND RANGE", YZ_BEND, 0, 0}, {"PTM", "PORTAMENTO TIME", YZ_PTIME, 0, 0},
            {"KEY", "KEY TRANSPOSE", YZ_KEYT, 0, 0}, {"VWV", "VIBRATO WAVE", YZ_VWAVE, 0, 0},
            {"VDL", "VIBRATO DELAY", YZ_VDELAY, 0, 0}, {"VRT", "VIBRATO RATE", YZ_VRATE, 0, 0}, {"VDP", "VIBRATO DEPTH", YZ_VDEPTH, 0, 0}, YZ_EMPTY}},
        {"LINES", YZ_COL0, {{"W1A", "DCO 1 FIRST", YZ_W1A, 0, 0}, {"W1B", "DCO 1 SECOND", YZ_W1B, 0, 0},
            {"KW1", "DCW 1 KEY FOLLOW", YZ_KW1, 0, 0}, {"KA1", "DCA 1 KEY FOLLOW", YZ_KA1, 0, 0}, {"W2A", "DCO 2 FIRST", YZ_W2A, 0, 0},
            {"W2B", "DCO 2 SECOND", YZ_W2B, 0, 0}, {"KW2", "DCW 2 KEY FOLLOW", YZ_KW2, 0, 0}, {"KA2", "DCA 2 KEY FOLLOW", YZ_KA2, 0, 0}}},
        {"ENV", YZ_COL0, {{"STP", "ENV STEP", YZ_STEP, 0, 0}, {"RTE", "RATE", YZ_RATE, 0, 0}, {"LVL", "LEVEL", YZ_LEVEL, 0, 0},
            {"SUS", "SUSTAIN", YZ_SUS, 0, 0}, {"END", "END", YZ_END, 0, 0}, YZ_EMPTY, YZ_EMPTY, YZ_EMPTY}},
        {"DET", YZ_COL0, {{"+/-", "DETUNE + / -", YZ_NEG, 0, 0}, {"OCT", "DETUNE OCTAVE", YZ_OCT, 0, 0},
            {"NOT", "DETUNE NOTE", YZ_NOTE, 0, 0}, {"FIN", "DETUNE FINE", YZ_FINE, 0, 0},
            {"TMX", "TONE MIX", YZ_TMIX, 0, 0}, {"TML", "TONE MIX LEVEL", YZ_TMLV, 0, 0}, YZ_EMPTY, YZ_EMPTY}},
        YEI_FX_PAGE_INS(YZ_COLFX),
    },
    .pad = {
        {"BEND RANGE", YZ_PA, "BEND RANGE"}, {"VIBRATO ON", YZ_PA, "VIBRATO ON"}, YEI_PAD_FREE, YEI_PAD_FREE, {"LINE 1", YZ_PA, "1"},
        {"LINE 2", YZ_PA, "2"}, {"LINE 1+2'", YZ_PA, "1+2'"}, {"LINE 1+1'", YZ_PA, "1+1'"}, {"PORTA TIME", YZ_PA, "TIME"},
        {"PORTA ON", YZ_PA, "ON"}, {"SOLO", YZ_PA, "SOLO"}, {"TONE MIX", YZ_PA, "TONE MIX"}, {"KEY TRANS", YZ_PA, "KEY TRANS"}, {"RING", YZ_PA, "RING"},
        {"NOISE", YZ_PA, "NOISE"}, YEI_PAD_FREE,
    },
    .pad2 = YCZ_PAD2,
    .psec = YCZ_SEC,
    .pad_press = ycz_press,
    .pad_lit = ycz_lit,
    .kshow = ycz_kshow,
    .kturn = ycz_kturn,
    .ksec = {YCZ_KS_0, YCZ_KS_1, YCZ_KS_2, YCZ_KS_3, YCZ_KS_FX},
    .kdial = YCZ_DIAL,
    .pgname = ycz_pgname,
    .kicon = ycz_kicon,
    .adsr = ycz_adsr,
#if YCZ_CURVE
    .curve = ycz_curve,
#endif
};
