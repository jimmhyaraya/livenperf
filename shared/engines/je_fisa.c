/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* J-FISA as a 1967 transistor combo organ is wired, for the Yei Edition and LIVEnPERF. From its circuit drawings:
 *
 *   twelve oscillators, each divided by two down to 16' -> a key's four contacts (16' 8' 4' 2 2/3') -> the VOICES, each a
 *   filter of coils and condensers -> + BOOSTERS (the contacts as they are) -> + BASS (the grey keys) -> + PERCUSSION
 *
 * What the drawings say, and what is an estimate (E):
 *   - all the notes of a name come from one oscillator, so they are in step, whatever key is down first
 *   - STRINGS 8 and 4 and OBOE: a filter each for all their notes, from the parts' values (poles and zeros), so an octave
 *     up a string is another colour, as there
 * And from a recording of one, tab by tab (JJ's choice: a Compact Duo; harmonics and levels of every third key):
 *   - the wave is a pulse, on for 27 to 31 % of its turn, by the note's name (D F G# B: not measured, the mean)
 *   - BASS 16, FLUTE 8, FLUTE 4, the 2 2/3 and the boosters: a low-pass for each octave, two poles, and a level for each
 *     octave of the keys; STRINGS 16 and TRUMPET: fitted, they are not the drawings'; every tab's level
 *   - BRILLIANT: the 2 2/3 of the recording's tenth tab, louder and a little brighter
 *   - MULTI-TONE BOOSTER: a filter on the boosters that opens with the expression pedal (two lamps in the pedal's wire)
 *   - VIBRATO: one oscillator for the twelve; SLOW / FAST, LIGHT / HEAVY: 5.2 or 6.6 a second, 10 or 24 cents (E), a trimmer
 *     inside the original for its speed
 *   - PERCUSSION: a lamp lit by a key with the others up lights a cell: one envelope for all, SHORT or LONG (E: 0.12, 0.45 s),
 *     on the 4' and the 2 2/3 (E)
 *   - GREY KEYS BASS: the lowest octave plays the bass alone, SOFT or SHARP (E: 300 Hz, 2.2 kHz), with a volume of its own
 *
 * The host defines FS_MEM(t), the part's fisa_part_t (zeroed when another engine had it), and the ids FS_TAB (bits 0..6:
 * BASS 16, STRINGS 16, FLUTE 8, OBOE 8, TRUMPET 8, STRINGS 8, FLUTE 4), FS_TAB2 (STRINGS 4, 2 2/3, BRILLIANT), FS_BOO
 * (16' 8' 4' 2 2/3 ALL MULTI), FS_VIB (FAST HEAVY ON), FS_PER (SHORT ON), FS_BAS (ON SHARP PERC), FS_BVOL FS_VSPD FS_PLEV
 * 0..127; ORG_EXPR(t) the pedal. fisa_note_on, fisa_render for each voice (its contacts, into sums of the part's own: nothing
 * in its out), then fisa_amp once a block, the filters on those sums, adds the organ to the voices' sum.
 * A host with two cores may render voices on both at once: it calls fisa_prep for each voice first, in their order, on one
 * core (what they share: the gains, the vibrato, each oscillator's pitch), and FS_CORE(out) says which of the two sums the
 * voice goes to (0, 1); they are integers, so it is the same sound to the last bit. Core 1 lost: fisa_lost before fisa_amp. */
#ifndef FS_CORE
#define FS_CORE(out) 0u
#endif
#define FS_SPLIT 48u                                    /* the grey keys: under this one */
#define FS_OP(k) ((int32_t)((k) * 65536.0 + 0.5))        /* a one-pole's k, Q16 */

/* a voice in this block: its gain (and how it moves), its contacts' oscillators (where they are, how fast), and which */
typedef struct { int32_t a, da; uint32_t ph[4], inc[4]; uint8_t c[4], r[4], need, lo, ko, on; } fisa_vc_t;
enum { FS_RAW = 0, FS_FL = 4, FS_BB = 14, FS_NR = 15 };  /* the sums' rows: the contacts, the flutes', the bass */
typedef struct { int32_t x[FS_NR][CTL]; uint32_t used; } fisa_sum_t;     /* (a row not in used: as if zeros) */
typedef struct {
    fisa_vc_t v[NVOICE];
    fisa_sum_t sum[2];
    int32_t w[16];                                      /* the gains at the block's start; the oscillators' pitches in it */
    uint32_t pinc[12], used, voices;
    int32_t vr;
    uint32_t ph[12];                                    /* the twelve, where MIDI octave 0 is */
    uint32_t vph;                                       /* the vibrato's */
    int32_t fl[10][2], ss[2], sc[2], st[3], ob[2], oc[2], tr[2], tc[2], bs[2], bo[2];    /* the filters */
    int32_t g[16], bg, pg, pe;                          /* the tabs' gains (Q15, glided), the bass's, the percussion's, its envelope */
    int32_t dc, mu;
    uint8_t up, any, begun;                             /* .. begun: this block's gains are worked out */
} fisa_part_t;

/* the flutes' poles (Q16 at 44.1 kHz): six by the octave that sounds, from 65 Hz; four, the 2 2/3's, by the keys' octave */
static const uint16_t FS_FK[10][2] = {{1066, 5871}, {2865, 2865}, {4554, 4554}, {12649, 3803}, {4506, 26356}, {45439, 45439},
                                      {16327, 16326}, {13580, 20124}, {5370, 24816}, {6876, 13236}};
/* their levels (4096: 1) by the keys' octave: BASS 16, FLUTE 8, FLUTE 4, 2 2/3, it with BRILLIANT, the boosters 16 8 4 2 2/3 */
static const uint16_t FS_FG[9][4] = {{1408, 1243, 829, 622}, {3261, 2102, 988, 487}, {2439, 2038, 1453, 454}, {1855, 1335, 2342, 4289},
                                     {3807, 3777, 6627, 19157}, {5228, 8818, 5603, 6510}, {11843, 6661, 5932, 5493},
                                     {6262, 5903, 5292, 3449}, {3973, 5118, 10679, 32163}};
/* the part of a turn each of the twelve is up, C to B, in 1/65536 */
static const uint16_t FS_PW[12] = {20185, 18481, 18547, 17695, 18088, 18547, 19923, 18088, 18547, 17826, 18088, 18547};

static inline int32_t fs_m(int32_t x, int32_t k) { return (int32_t)(((int64_t)x * k) >> 16); }

static void fisa_note_on(track_t *t, voice_t *v)
{
    fisa_part_t *F = FS_MEM(t);
    uint32_t vi = (uint32_t)(v - t->v) % NVOICE, i, other = 0;
    for (i = 0; i < NVOICE; i++)
        other |= &t->v[i] != v && t->v[i].gate;
    if (!other)
        F->pe = 1 << 24;                                /* (the lamp: only with the other keys up) */
    F->v[vi].on = 0;
}
/* the pulse, 16384 from top to bottom, with no mean (a key does not thump); pw: where it falls */
static inline int32_t fs_pulse(uint32_t ph, uint32_t inc, uint32_t pw)
{
    int32_t s = (ph < pw ? 65534 : 0) - (int32_t)(pw >> 16);
    uint32_t h = ph - pw;
    if (ph + inc < inc + inc)
        s += blep(ph, inc);
    if (h + inc < inc + inc)
        s -= blep(h, inc);
    return s >> 2;
}
/* this block's gains and vibrato: once, before its first voice (or in fisa_amp, with none) */
static void fisa_begin(track_t *t)
{
    fisa_part_t *F = FS_MEM(t);
    const int16_t *p = t->p;
    int32_t tab = p[FS_TAB] | p[FS_TAB2] << 7, boo = p[FS_BOO], vib = p[FS_VIB];
    uint32_t k;
    if (F->begun)
        return;
    F->begun = 1, F->voices = F->used = F->any = 0;
    /* the gains: 0..8 the tabs, 9 BRILLIANT, 12..15 the boosters (with MULTI-TONE they go another way, below) */
    for (k = 0; k < 16u; k++) {
        int32_t to = k < 10u ? (tab >> k & 1) * 32767 : k >= 12u && !(boo & 32) && (boo >> (k - 12u) & 1 || boo & 16) ? 32767 : 0;
        if (!F->up)
            F->g[k] = to;
        F->w[k] = F->g[k], F->g[k] += clamp(to - F->g[k], -5461, 5461);      /* (~4 ms) */
        F->voices |= (F->w[k] | F->g[k]) ? 1u << k : 0;
    }
    /* the vibrato, all twelve at once */
    F->vph += (uint32_t)(((vib & 1 ? 20567000ull : 16204000ull) * (uint32_t)(64 + p[FS_VSPD])) >> 7);
    F->vr = vib & 4 ? mulq15(sine_i(F->vph), vib & 2 ? 29900 : 12400) : 0;   /* 2^31 a whole: ratio - 1, Q21 */
}
/* .. and a voice's: what it takes from the others or gives them (a note's name sounds at the pitch of its first voice) */
static void fisa_prep(track_t *t, voice_t *v, const vmod_t *m)
{
    fisa_part_t *F = FS_MEM(t);
    fisa_vc_t *V = &F->v[(uint32_t)(v - t->v) % NVOICE];
    const int16_t *p = t->p;
    int32_t boo = p[FS_BOO];
    uint32_t inc = m->inc, no = v->note, lo = ((uint32_t)p[FS_BAS] & 1u) && no < FS_SPLIT, need, voices, c, o, f;
    fisa_begin(t);
    voices = F->voices;
    V->on = 1, F->any = 1;
    inc += (uint32_t)(int32_t)(((int64_t)(int32_t)inc * F->vr) >> 21);
    V->a = mulq15(m->amp0, VOICE_FS) << CTL_LOG2, V->da = mulq15(m->amp1, VOICE_FS) - (V->a >> CTL_LOG2);
    need = lo ? 3u : ((voices & 3u) != 0) | ((voices & 0x3Cu) != 0) << 1 | ((voices & 0xC0u) != 0) << 2 | ((voices & 0x100u) != 0) << 3;
    if (!lo)
        need |= (boo & 31 ? boo & 16 ? 15u : (uint32_t)boo & 15u : 0) | voices >> 12;
    if (!lo && ((p[FS_PER] & 2) || F->pg))
        need |= 12u;
    V->need = (uint8_t)need, V->lo = (uint8_t)lo, V->ko = no < 60u ? 0 : no < 72u ? 1 : no < 84u ? 2 : 3;
    for (f = 0; f < 4u; f++) {
        int32_t nn = (int32_t)no + (f == 0u ? -12 : f == 2u ? 12 : f == 3u ? 19 : 0);
        uint32_t ic, r;
        if (!(need >> f & 1u))
            continue;
        ic = f == 0u ? inc >> 1 : f == 2u ? inc << 1 : f == 3u ? (inc + (uint32_t)(((uint64_t)inc * 2140212599u) >> 32)) << 1 : inc;
        while (nn < 0)
            nn += 12, ic <<= 1;
        while (ic > 0x30000000u)
            nn -= 12, ic >>= 1;                         /* (past 8 kHz: an octave down) */
        c = (uint32_t)nn % 12u, o = (uint32_t)nn / 12u;
        if (!(F->used >> c & 1u))
            F->used |= 1u << c, F->pinc[c] = ic >> o;
        r = f == 3u ? 6u + V->ko : nn < 48 ? 0u : (uint32_t)(nn - 36) / 12u;
        V->c[f] = (uint8_t)c, V->r[f] = (uint8_t)(f < 3u && r > 5u ? 5u : r);
        V->inc[f] = F->pinc[c] << o, V->ph[f] = F->ph[c] << o;
    }
}
static int32_t *fs_row(fisa_sum_t *S, uint32_t k)
{
    if (!(S->used >> k & 1u))
        S->used |= 1u << k, memset(S->x[k], 0, sizeof S->x[k]);
    return S->x[k];
}
/* a voice's contacts into its core's sums */
static void fisa_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    fisa_part_t *F = FS_MEM(t);
    fisa_vc_t *V = &F->v[(uint32_t)(v - t->v) % NVOICE];
    fisa_sum_t *S = &F->sum[FS_CORE(out)];
    uint32_t f, k, voices;
    (void)out;
    if (!V->on)
        fisa_prep(t, v, m);
    V->on = 0, voices = F->voices;
    if (n > CTL)
        n = CTL;
    for (f = 0; f < 4u; f++) {
        uint32_t q = f == 0u ? 0u : f == 1u ? 2u : f == 2u ? 6u : 8u, ph = V->ph[f], ic = V->inc[f], ko = V->ko;       /* q: its flute */
        uint32_t pw = (uint32_t)FS_PW[V->c[f]] << 16;
        int32_t e = V->a, da = V->da, *R, *L, g0 = 0, g1 = 0;    /* .. its level, and where it goes to in this block (Q12) */
        if (!(V->need >> f & 1u))
            continue;
        if (V->lo) {
            R = fs_row(S, FS_BB);
            for (k = 0; k < n; k++) {
                int32_t s = fs_pulse(ph, ic, pw) * (e >> CTL_LOG2) >> 15;
                R[k] += f & 1u ? -s : s;
                ph += ic, e += da;
            }
            continue;
        }
        if ((voices >> q & 1u) | (voices >> (12u + f) & 1u)) {
            int32_t G = FS_FG[f][ko], B = FS_FG[5u + f][ko];
            if (f == 3u)
                G += mulq15(FS_FG[4][ko] - G, F->g[9]);
            g0 = (int32_t)(((int64_t)F->w[q] * G + (int64_t)F->w[12u + f] * B) >> 15);
            g1 = (int32_t)(((int64_t)F->g[q] * G + (int64_t)F->g[12u + f] * B) >> 15);
        }
        R = fs_row(S, FS_RAW + f), L = g0 | g1 ? fs_row(S, FS_FL + V->r[f]) : 0;
        g0 <<= CTL_LOG2, g1 = g1 - (g0 >> CTL_LOG2);
        for (k = 0; k < n; k++) {
            int32_t s = fs_pulse(ph, ic, pw) * (e >> CTL_LOG2) >> 15;
            s = f & 1u ? -s : s;                        /* (E: the 8' and the 2 2/3' the other way up: which way is not known, and so they peak less) */
            ph += ic, e += da;
            R[k] += s;
            if (L)
                L[k] += s * (g0 >> CTL_LOG2) >> 12;
            g0 += g1;
        }
    }
}
/* the second core stopped: what it had rendered of its voices is not played */
static inline void fisa_lost(track_t *t) { FS_MEM(t)->sum[1].used = 0; }
/* a row of both cores' sums in one; zeros when neither has it */
static int32_t *fs_both(fisa_part_t *F, uint32_t k, uint32_t n)
{
    int32_t *a = F->sum[0].x[k], *b = F->sum[1].x[k];
    uint32_t i;
    if (!(F->sum[1].used >> k & 1u))
        return fs_row(&F->sum[0], k);
    if (!(F->sum[0].used >> k & 1u))
        return b;
    for (i = 0; i < n; i++)
        a[i] += b[i];
    return a;
}
static void fisa_amp(track_t *t, int32_t *b, uint32_t n)
{
    fisa_part_t *F = FS_MEM(t);
    const int16_t *p = t->p;
    int32_t *raw[4], *bb, sb[CTL], *w = F->w, dw[16], boo = p[FS_BOO], x, gb, dgb, gp, dgp, ks, kd;
    uint32_t i, k, f, rows, voices, any, bass = (uint32_t)p[FS_BAS];
    if (n > CTL)
        n = CTL;
    fisa_begin(t);
    F->begun = 0, voices = F->voices, any = F->any;
    rows = (F->sum[0].used | F->sum[1].used) >> FS_FL & 0x3FFu;
    for (k = 0; k < 4u; k++)
        raw[k] = fs_both(F, FS_RAW + k, n);
    for (k = 0; k < 16u; k++)
        dw[k] = F->g[k] - w[k];
    for (k = 0; k < 12u; k++)                           /* (they run on, keys or not) */
        F->ph[k] += (F->used >> k & 1u ? F->pinc[k] : pitch_inc((uint32_t)k * 16u)) * n;
    /* the flutes, an octave each */
    memset(sb, 0, sizeof sb);
    for (k = 0; k < 10u; k++) {
        int32_t *s = F->fl[k], k0 = FS_FK[k][0], k1 = FS_FK[k][1], *fb;
        if (!(rows >> k & 1u) && !(s[0] | s[1]))
            continue;
        fb = fs_both(F, FS_FL + k, n);
        for (i = 0; i < n; i++) {
            s[0] += fs_m((fb[i] << 6) - s[0], k0), s[1] += fs_m(s[0] - s[1], k1);
            sb[i] += s[1] >> 6;
        }
        if (!(rows >> k & 1u))
            for (f = 0; f < 2u; f++)
                s[f] = s[f] > -64 && s[f] < 64 ? 0 : s[f];
    }
    /* STRINGS, OBOE, TRUMPET: a filter each, in parallel one-poles and a coil's pair */
    if ((voices & 0xBAu) | F->ss[0] | F->sc[0] | F->st[0] | F->st[1] | F->st[2] | F->ob[0] | F->tr[0] | F->oc[0] | F->tc[0]) {
        int32_t *a = F->st, *o = F->ob, *q = F->tr, *c = F->oc, *d = F->tc, *h = F->ss, *l = F->sc;
        for (i = 0; i < n; i++) {
            int32_t g0, g1;
#define FS_W(j) ((w[j] + (dw[j] * (int32_t)i >> CTL_LOG2)) >> 3)
            x = raw[0][i] * FS_W(1) >> 6;               /* << 6 */
            h[0] += fs_m(x - h[0], 17125), h[1] += fs_m(x - h[1], 20835);
            g0 = x + fs_m(l[0], 63078) - fs_m(l[1], 7152), g1 = fs_m(l[0], 7152) + fs_m(l[1], 63078), l[0] = g0, l[1] = g1;
            sb[i] += (int32_t)(((int64_t)x * 305 + (int64_t)h[0] * 12145 - (int64_t)h[1] * 9869 - (int64_t)l[0] * 40 - (int64_t)l[1] * 143) >> 18);
            x = (raw[1][i] * FS_W(5) >> 12) * 23 + (raw[2][i] * FS_W(7) >> 12) * 20;     /* (their levels, .36 and .31) */
            a[0] += fs_m(x - a[0], FS_OP(.678871)), a[1] += fs_m(x - a[1], FS_OP(.169292)), a[2] += fs_m(x - a[2], FS_OP(.0262833));
            sb[i] += (int32_t)(((int64_t)x * 143165 - (int64_t)a[0] * 155202 + (int64_t)a[1] * 24797 - (int64_t)a[2] * 12761) >> 20);
            x = (raw[1][i] * FS_W(3) >> 8) * 61 >> 6;    /* (.24) */
            o[0] += fs_m(x - o[0], FS_OP(.0523206)), o[1] += fs_m(x - o[1], FS_OP(.0256192));
            g0 = x + fs_m(c[0], 61727) - fs_m(c[1], 8737), g1 = fs_m(c[0], 8737) + fs_m(c[1], 61727), c[0] = g0, c[1] = g1;
            sb[i] += (int32_t)(((int64_t)x * -531 + (int64_t)o[0] * 646 + (int64_t)o[1] * 843 + (int64_t)c[0] * 942 - (int64_t)c[1] * 563) >> 18);
            x = raw[1][i] * FS_W(4) >> 6;
            q[0] += fs_m(x - q[0], 1356), q[1] += fs_m(x - q[1], 2043);
            g0 = x + fs_m(d[0], 56460) - fs_m(d[1], 20918), g1 = fs_m(d[0], 20918) + fs_m(d[1], 56460), d[0] = g0, d[1] = g1;
            sb[i] += (int32_t)(((int64_t)x * -89 + (int64_t)q[0] * 14071 - (int64_t)q[1] * 13560 + (int64_t)d[0] * 52 - (int64_t)d[1] * 276) >> 18);
        }
        if (!any)
            for (k = 0; k < 2u; k++)
                a[k] = o[k] = q[k] = c[k] = d[k] = h[k] = l[k] = 0, a[2] = 0;
    }
    /* the boosters with MULTI-TONE: as they leave the contacts, and the filter the pedal opens */
    if ((boo & 32) && (boo & 31)) {
        int32_t mk = 1500 + ORG_EXPR(t) * ORG_EXPR(t) * 3;
        F->mu = F->up ? F->mu + (mk - F->mu) / 16 : mk;
        for (i = 0; i < n; i++) {
            for (x = 0, k = 0; k < 4u; k++)
                x += (boo >> k & 1) || (boo & 16) ? raw[k][i] >> 1 : 0;
            /* (a condenser to ground and a small one across: a peak that moves) */
            x <<= 4;
            F->bo[0] += fs_m(x - F->bo[0], F->mu > 60000 ? 60000 : F->mu), F->bo[1] += fs_m(F->bo[0] - F->bo[1], (F->mu > 60000 ? 60000 : F->mu) >> 2);
            x = (F->bo[0] * 2 - F->bo[1]) >> 4;
            sb[i] += x;
        }
    }
    /* the percussion: one envelope, on 4' and 2 2/3 */
    F->pe -= F->pe / ((p[FS_PER] & 1) ? 72 : F->pe > 1 << 21 ? 270 : 630);      /* (LONG: as recorded, fast and from -18 dB slower) */
    gp = F->pg, F->pg = ((p[FS_PER] & 2) || (bass & 4u)) ? mulq15(F->pe >> 9, p[FS_PLEV] << 8) : 0;
    gp <<= CTL_LOG2, dgp = F->pg - (gp >> CTL_LOG2);
    if (gp | F->pg)
        for (i = 0; i < n; i++) {
            gp += dgp;
            if (p[FS_PER] & 2)
                sb[i] += ((raw[2][i] + raw[3][i]) >> 1) * (gp >> CTL_LOG2) >> 13;
        }
    /* the bass */
    gb = F->up ? F->bg : p[FS_BVOL] << 8, F->bg = gb + clamp((p[FS_BVOL] << 8) - gb, -2048, 2048);
    gb <<= CTL_LOG2, dgb = F->bg - (gb >> CTL_LOG2);
    ks = bass & 2u ? 17600 : 2740, kd = bass & 4u ? F->pg : 0;
    if ((bass & 1u) | F->bs[0] | F->bs[1]) {
        bb = fs_both(F, FS_BB, n);
        for (i = 0; i < n; i++) {
            F->bs[0] += fs_m((bb[i] << 6) - F->bs[0], ks), F->bs[1] += fs_m(F->bs[0] - F->bs[1], ks);
            gb += dgb;
            x = (F->bs[1] >> 6) * ((gb >> CTL_LOG2) >> 2) >> 12;
            sb[i] += x + (kd ? x * (kd >> 3) >> 11 : 0);
        }
    }
    if (!any)
        F->bs[0] = F->bs[1] = 0;
    for (i = 0; i < n; i++) {                           /* the condenser on the way out */
        F->dc += (sb[i] * 256 - F->dc) >> 9;
        b[i] += sb[i] - (F->dc >> 8);
    }
    F->sum[0].used = F->sum[1].used = 0;
    F->up = 1;
}
#undef FS_W
