/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* J-FISA as a 1967 transistor combo organ is wired, for the Yei Edition and LIVEnPERF. From its circuit drawings:
 *
 *   twelve oscillators, each divided by two down to 16' -> a key's four contacts (16' 8' 4' 2 2/3') -> the VOICES, each a
 *   filter of coils and condensers -> + BOOSTERS (the contacts as they are) -> + BASS (the grey keys) -> + PERCUSSION
 *
 * What the drawings say, and what is an estimate (E):
 *   - a square wave; all the notes of a name come from one oscillator, so they are in step, whatever key is down first
 *   - BASS 16, FLUTE 8, FLUTE 4 and 2 2/3: six low-passes, one an octave of what sounds; STRINGS, OBOE and TRUMPET: a
 *     filter each for all their notes. Worked out from the parts' values (poles and zeros), so an octave up a string is
 *     another colour, as there. How loud each is against the others (E: about as loud at middle C)
 *   - BRILLIANT: the 2 2/3 as it leaves the contacts (E: what it acts on)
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
 * 0..127; ORG_EXPR(t) the pedal. fisa_note_on, fisa_render for each voice (it leaves its pitch and gain, no sound), then
 * fisa_amp once a block adds the organ to the voices' sum. */
#define FS_SPLIT 48u                                    /* the grey keys: under this one */
#define FS_OP(k) ((int32_t)((k) * 65536.0 + 0.5))        /* a one-pole's k, Q16 */

typedef struct { int32_t inc, a0, a1; uint8_t note, on; } fisa_vc_t;
typedef struct {
    fisa_vc_t v[NVOICE];
    uint32_t ph[12];                                    /* the twelve, where MIDI octave 0 is */
    uint32_t vph;                                       /* the vibrato's */
    int32_t fl[6][4], st[3], ob[2], oc[2], tr[2], tc[2], bs[2], bo[2];    /* the filters */
    int32_t g[12], bg, pg, pe;                          /* the tabs' gains (Q15, glided), the bass's, the percussion's, its envelope */
    int32_t dc, mu;
    uint8_t up, held;
} fisa_part_t;

/* the six flutes' poles (Q16) and their gain (Q15): the parts' values at 44.1 kHz */
static const uint16_t FS_FK[6][4] = {{286, 1353, 3613, 6998}, {893, 4842, 14322, 0}, {1955, 10207, 27495, 0},
                                     {3563, 16993, 40157, 0}, {10489, 0, 0, 0}, {18889, 0, 0, 0}};
static const uint16_t FS_FG[6] = {13054, 15030, 15030, 16393, 16718, 19634};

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
static void fisa_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    fisa_vc_t *V = &FS_MEM(t)->v[(uint32_t)(v - t->v) % NVOICE];
    (void)out, (void)n;
    V->inc = (int32_t)m->inc, V->a0 = m->amp0, V->a1 = m->amp1, V->note = v->note, V->on = 1;
}
/* a square, + - 8192 at gain 1 */
static inline int32_t fs_sq(uint32_t ph, uint32_t inc)
{
    int32_t s = ph >> 31 ? -32767 : 32767;
    uint32_t h = ph + 0x80000000u;
    if (ph + inc < inc + inc)
        s += blep(ph, inc);
    else if (h + inc < inc + inc)
        s -= blep(h, inc);
    return s >> 2;
}
static void fisa_amp(track_t *t, int32_t *b, uint32_t n)
{
    fisa_part_t *F = FS_MEM(t);
    const int16_t *p = t->p;
    int32_t raw[4][CTL], fb[6][CTL], sb[CTL], bb[CTL], w[12], dw[12], tab = p[FS_TAB] | p[FS_TAB2] << 7, boo = p[FS_BOO], vib = p[FS_VIB], x, vr, gb, dgb, gp, dgp, ks, kd;
    uint32_t i, k, f, used[12] = {0}, pinc[12], rows = 0, voices = 0, any = 0, bass = (uint32_t)p[FS_BAS];
    if (n > CTL)
        n = CTL;
    memset(raw, 0, sizeof raw), memset(fb, 0, sizeof fb), memset(bb, 0, sizeof bb);
    /* the gains: 0..9 the tabs, 10 BRILLIANT with 2 2/3, 11 the boosters */
    for (k = 0; k < 12u; k++) {
        int32_t to = k < 10u ? (tab >> k & 1) * 32767 : 32767;
        if (!F->up)
            F->g[k] = to;
        w[k] = F->g[k], F->g[k] += clamp(to - F->g[k], -5461, 5461), dw[k] = F->g[k] - w[k];     /* (~4 ms) */
        voices |= (w[k] | F->g[k]) ? 1u << k : 0;
    }
    /* the vibrato, all twelve at once */
    F->vph += (uint32_t)(((vib & 1 ? 20567000ull : 16204000ull) * (uint32_t)(64 + p[FS_VSPD])) >> 7);
    vr = vib & 4 ? mulq15(sine_i(F->vph), vib & 2 ? 29900 : 12400) : 0;      /* 2^31 a whole: ratio - 1, Q21 */
    for (i = 0; i < NVOICE; i++) {
        fisa_vc_t *V = &F->v[i];
        uint32_t inc, no = V->note, lo = (bass & 1u) && no < FS_SPLIT, need, c, o;
        int32_t a, da;
        if (!V->on)
            continue;
        V->on = 0, any = 1;
        inc = (uint32_t)V->inc + (uint32_t)(int32_t)(((int64_t)V->inc * vr) >> 21);
        a = mulq15(V->a0, VOICE_FS) << CTL_LOG2, da = mulq15(V->a1, VOICE_FS) - (a >> CTL_LOG2);
        need = lo ? 3u : ((voices & 3u) != 0) | ((voices & 0x3Cu) != 0) << 1 | ((voices & 0xC0u) != 0) << 2 | ((voices & 0x100u) != 0) << 3;
        if (!lo && (boo & 31))
            need |= boo & 16 ? 15u : (uint32_t)boo & 15u;
        if (!lo && ((p[FS_PER] & 2) || F->pg))
            need |= 12u;
        for (f = 0; f < 4u; f++) {
            uint32_t q, ph, ic, r;
            int32_t e = a, *R = raw[f], *L;
            int32_t nn = (int32_t)no + (f == 0u ? -12 : f == 2u ? 12 : f == 3u ? 19 : 0);
            if (!(need >> f & 1u))
                continue;
            ic = f == 0u ? inc >> 1 : f == 2u ? inc << 1 : f == 3u ? (inc + (uint32_t)(((uint64_t)inc * 2140212599u) >> 32)) << 1 : inc;
            while (nn < 0)
                nn += 12, ic <<= 1;
            while (ic > 0x30000000u)
                nn -= 12, ic >>= 1;                     /* (past 8 kHz: an octave down) */
            c = (uint32_t)nn % 12u, o = (uint32_t)nn / 12u;
            if (!used[c])
                used[c] = 1, pinc[c] = ic >> o;
            ic = pinc[c] << o, ph = F->ph[c] << o;
            r = nn < 36 ? 0u : (uint32_t)(nn - 24) / 12u;
            r = r > 5u ? 5u : r;
            q = f == 0u ? 0u : f == 1u ? 2u : f == 2u ? 6u : 8u;         /* its flute */
            L = !lo && (voices >> q & 1u) ? fb[r] : 0;
            if (L)
                rows |= 1u << r;
            for (k = 0; k < n; k++) {
                int32_t s = fs_sq(ph, ic) * (e >> CTL_LOG2) >> 15;
                ph += ic, e += da;
                if (lo) {
                    bb[k] += s;
                } else {
                    R[k] += s;
                    if (L)
                        L[k] += s * ((w[q] + (dw[q] * (int32_t)k >> CTL_LOG2)) >> 3) >> 12;
                }
            }
        }
    }
    for (k = 0; k < 12u; k++) {                         /* (they run on, keys or not) */
        if (!used[k])
            pinc[k] = pitch_inc((uint32_t)k * 16u) ;
        F->ph[k] += pinc[k] * n;
    }
    /* the flutes, an octave each */
    memset(sb, 0, sizeof sb);
    for (k = 0; k < 6u; k++) {
        int32_t *s = F->fl[k], q = 0;
        const uint16_t *K = FS_FK[k];
        if (!(rows >> k & 1u) && !(s[0] | s[1] | s[2] | s[3]))
            continue;
        for (i = 0; i < n; i++) {
            s[0] += fs_m((fb[k][i] << 6) - s[0], K[0]), q = s[0];
            if (K[1])
                s[1] += fs_m(q - s[1], K[1]), s[2] += fs_m(s[1] - s[2], K[2]), q = s[2];
            if (K[3])
                s[3] += fs_m(q - s[3], K[3]), q = s[3];
            sb[i] += (q >> 6) * FS_FG[k] >> 14;
        }
        if (!(rows >> k & 1u))
            for (f = 0; f < 4u; f++)
                s[f] = s[f] > -64 && s[f] < 64 ? 0 : s[f];
    }
    /* STRINGS, OBOE, TRUMPET: a filter each, in parallel one-poles and a coil's pair */
    if ((voices & 0xBAu) | F->st[0] | F->st[1] | F->st[2] | F->ob[0] | F->tr[0] | F->oc[0] | F->tc[0]) {
        int32_t *a = F->st, *o = F->ob, *q = F->tr, *c = F->oc, *d = F->tc;
        for (i = 0; i < n; i++) {
            int32_t g0, g1;
#define FS_W(j) ((w[j] + (dw[j] * (int32_t)i >> CTL_LOG2)) >> 3)
            x = ((raw[0][i] * FS_W(1) >> 6) + (raw[1][i] * FS_W(5) >> 6) + (raw[2][i] * FS_W(7) >> 6));      /* << 6 */
            a[0] += fs_m(x - a[0], FS_OP(.678871)), a[1] += fs_m(x - a[1], FS_OP(.169292)), a[2] += fs_m(x - a[2], FS_OP(.0262833));
            sb[i] += (int32_t)(((int64_t)x * 143165 - (int64_t)a[0] * 155202 + (int64_t)a[1] * 24797 - (int64_t)a[2] * 12761) >> 20);
            x = raw[1][i] * FS_W(3) >> 6;
            o[0] += fs_m(x - o[0], FS_OP(.0523206)), o[1] += fs_m(x - o[1], FS_OP(.0256192));
            g0 = x + fs_m(c[0], 61727) - fs_m(c[1], 8737), g1 = fs_m(c[0], 8737) + fs_m(c[1], 61727), c[0] = g0, c[1] = g1;
            sb[i] += (int32_t)(((int64_t)x * -531 + (int64_t)o[0] * 646 + (int64_t)o[1] * 843 + (int64_t)c[0] * 942 - (int64_t)c[1] * 563) >> 18);
            x = raw[1][i] * FS_W(4) >> 6;
            q[0] += fs_m(x - q[0], FS_OP(.0540398)), q[1] += fs_m(x - q[1], FS_OP(.00716659));
            g0 = x + fs_m(d[0], 60473) - fs_m(d[1], 19942), g1 = fs_m(d[0], 19942) + fs_m(d[1], 60473), d[0] = g0, d[1] = g1;
            sb[i] += (int32_t)(((int64_t)x * 187 + (int64_t)q[0] * 7338 - (int64_t)q[1] * 14532 - (int64_t)d[0] * 296 + (int64_t)d[1] * 2345) >> 20);
        }
        if (!any)
            for (k = 0; k < 2u; k++)
                a[k] = o[k] = q[k] = c[k] = d[k] = 0, a[2] = 0;
    }
    /* BRILLIANT, the boosters and the filter the pedal opens */
    if ((tab & 0x300) == 0x300)
        for (i = 0; i < n; i++)
            sb[i] += raw[3][i] >> 1;
    if (boo & 31) {
        int32_t mk = boo & 32 ? 1500 + ORG_EXPR(t) * ORG_EXPR(t) * 3 : 65536;
        F->mu = F->up ? F->mu + (mk - F->mu) / 16 : mk;
        for (i = 0; i < n; i++) {
            for (x = 0, k = 0; k < 4u; k++)
                x += (boo >> k & 1) || (boo & 16) ? raw[k][i] >> 1 : 0;
            if (boo & 32) {                             /* (a condenser to ground and a small one across: a peak that moves) */
                x <<= 4;
                F->bo[0] += fs_m(x - F->bo[0], F->mu > 60000 ? 60000 : F->mu), F->bo[1] += fs_m(F->bo[0] - F->bo[1], (F->mu > 60000 ? 60000 : F->mu) >> 2);
                x = (F->bo[0] * 2 - F->bo[1]) >> 4;
            }
            sb[i] += x;
        }
    }
    /* the percussion: one envelope, on 4' and 2 2/3 */
    F->pe -= F->pe / ((p[FS_PER] & 1) ? 72 : 270);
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
    if ((bass & 1u) | F->bs[0] | F->bs[1])
        for (i = 0; i < n; i++) {
            F->bs[0] += fs_m((bb[i] << 6) - F->bs[0], ks), F->bs[1] += fs_m(F->bs[0] - F->bs[1], ks);
            gb += dgb;
            x = (F->bs[1] >> 6) * ((gb >> CTL_LOG2) >> 2) >> 12;
            sb[i] += x + (kd ? x * (kd >> 3) >> 11 : 0);
        }
    if (!any)
        F->bs[0] = F->bs[1] = 0;
    for (i = 0; i < n; i++) {                           /* the condenser on the way out */
        F->dc += (sb[i] * 256 - F->dc) >> 9;
        b[i] += sb[i] - (F->dc >> 8);
    }
    F->up = 1;
}
#undef FS_W
