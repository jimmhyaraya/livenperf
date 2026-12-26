/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* J-B3 as the console and its cabinet are wired. je_organ.c's one generator (91 tones, the foldback, tone_map, tone_rob,
 * the percussion's capacitor) with what that file folds into each voice taken out of the voices and put where the original
 * has it, once for the whole organ:
 *
 *   keys -> nine bars, 0 .. 8 each -> SCANNER (vibrato / chorus) -> + PERCUSSION -> AMPLIFIER (its drive) -> 800 Hz ->
 *   HORN / DRUM, left and right
 *
 * What a document says, and what is an estimate (E):
 *   - bars: 3 dB a step, each at its own level whatever the others are at (added, not shared out)
 *   - contacts: nine a key, that close one after the other, 1.5 mm of the key's way apart, 0.2 .. 1.4 m/s: 7.5 .. 1 ms
 *     (Moro, McPherson, Sandler 2017, on a C-3). Each switches its tone in at whatever point of its wave it is: that is the
 *     click, it follows the bars that are out, and a slow key has it longer. The order, the same for a key every time (E)
 *   - scanner: 412 rpm, 6.87 Hz; the whole line 1.5 % of pitch (V3), about a half of it (V2), about a third (V1) (service
 *     manual 5-19 .. 5-26). A sine: the taps lie closer at the line's ends. In the chorus a part of the signal drops across
 *     a resistor in series with the line, not scanned: as much as the scanned one (E)
 *   - percussion: into the amplifier after the scanner, so no vibrato on it; on with it the 1' bar is off. Its times and
 *     SLOW's level as je_organ.c's; against the bars (E)
 *   - VOLUME SOFT: the whole organ, percussion too, before the amplifier; 6 dB (E: no document found gives the figure)
 *   - expression pedal: a volume before the amplifier's last stages, a condenser with a LOUD plate and a SOFT one fed through
 *     a compensating network: down, the bass keeps more than the treble, and it never closes. So a chord growls less with it
 *     down, and the cabinet's tail does not follow it. How far down, 26 dB and 14 for the bass, and where they part (E)
 *   - amplifier: one for the whole organ, so a chord growls and a note does not. Its curve (E). DRIVE 0: not there at all
 *   - cabinet: the horn 0.83 turns a second and the drum 0.67, both 6.25 on FAST (SLOW a little apart on purpose: JJ, by
 *     ear; 122s measured 0.67 to 0.81), the horn 90 % there in 1.55 s and back in 0.9, the drum in 6.75
 *     and 4.8 (two 122s, measured on their videos); 800 Hz at 12 dB an octave (a 147, measured). The horn's circle (0.18 m), how much louder and brighter it is when it points at
 *     the microphone, and the drum's swell (E); two microphones close to the box, 45 degrees
 *     from each other (a recordist's pair, 0.38 m from the axis: E). The two never lock: each motor's belt lets
 *     its rotor's speed wander by itself, ~4 % at SLOW, 1.5 at FAST (E), and they come to rest facing front. Inside the box the horn is heard
 *     again off the wall across and off the back (a 147 is 74 by 52 cm; how much comes back, E): when it points away from a
 *     microphone it moves off from it and, in the wall, towards it. The horn moves the air: a breath as it turns, by its speed,
 *     only while the organ sounds (E)
 *
 * The host defines ORG_B3(t) (this sound plays as here), B3_MEM(t) the part's b3_part_t (zeroed when another engine had
 * it), and the ids B3_BAR(k) (k 0..8: 0..8), B3_VSEL (0..5: V1 C1 V2 C2 V3 C3), B3_VON, B3_PERC (bits: 1 on, 2 soft,
 * 4 fast, 8 third, 16 VOLUME SOFT); ORG_CLICK, ORG_DRIVE (0..127), ORG_ROT (0 brake, 1 slow, 2 fast); ORG_EXPR(t), the pedal,
 * 0 .. 127 (full; undefined: always); B3_WIDTH(t), how far apart the two sides are, 0 (one) .. 127 (undefined: always). It calls b3_block before the
 * voices, b3_amp on their sum, b3_cab where the sound turns stereo, on while b3_airs after the last voice. When another sound comes in after the old one's fade, the host clears b3_part_t. */
#ifndef B3_WIDTH
#define B3_WIDTH(t) 127
#endif
#ifndef ORG_EXPR
#define ORG_EXPR(t) 127
#endif
#define B3_LN 128u                                      /* the lines' samples (2.9 ms) */
#define B3_BAR_G 13763                                  /* a bar at 8, Q15: nine, 3.8 (a voice's sum has room for 4) */
#define B3_VRATE 21409700u                              /* 6.87 Hz a block */
#define B3_VMAX 7850                                    /* the line, samples Q8: 0.695 ms, 1.5 % at 6.87 Hz */
#define B3_VLO 55u                                      /* the velocity of the slowest key (the host's curve for an organ) */
#define B3_HN 256u                                      /* the horn's line (5.8 ms): the way by the walls too */
#define B3_WALL (95 << 8)                               /* the wall across: 0.74 m more; the back: 0.52 */
#define B3_BACK (67 << 8)
#ifndef B3_DRUM_D
#define B3_DRUM 37000                                   /* the drum, at its microphone: the gain, and how much less when it points away (E) */
#define B3_DRUM_D 21500
#endif
#ifndef B3_AIR
#define B3_AIR 96                                       /* the breath's gain at FAST, Q15; SLOW an eighth of it */
#endif
#define B3_HORN 5924                                    /* the horn's circle, samples Q8: 0.18 m, 0.525 ms */
#ifndef B3_ROT_T                                        /* 90 % of the way, s: horn up, down, drum up, down */
#define B3_ROT_T(n) ((n) == 0 ? 1.55 : (n) == 1 ? 0.9 : (n) == 2 ? 6.75 : 4.8)
#endif
#define B3_SLOW(k) ((k) ? DRW_HZ(0.67) : DRW_HZ(0.83))
#define B3_FAST(k) DRW_HZ(6.25)
static const int32_t B3_ROT_SPD[2][3] = {{0, B3_SLOW(0), B3_FAST(0)}, {0, B3_SLOW(1), B3_FAST(1)}};     /* brake, SLOW, FAST */
/* the motors pull by what is left of the way, its root (measured: hard at first, eased at the end: half of the way in 0.4 of
 * the time), but the drum's going up, a straight line, its last eighth eased: the root by eighths, Q12, and the part of the
 * whole way a block at its full, Q24 */
static const uint16_t B3_ROOT[2][10] = {{0, 1448, 2048, 2508, 2896, 3238, 3547, 3831, 4096, 4344}, {0, 4096, 4096, 4096, 4096, 4096, 4096, 4096, 4096, 4096}};
#define B3_RA(n, c) (int32_t)((c) * 16777216.0 * CTL / FS / B3_ROT_T(n) + 0.5)
static const int32_t B3_ROT_ACC[2][2] = {{B3_RA(0, 1.373), B3_RA(1, 1.373)}, {B3_RA(2, 0.903), B3_RA(3, 1.373)}};
typedef struct {
    int32_t ln[B3_LN];                                  /* the scanner's line */
    int32_t hn[B3_HN], dn[B3_LN];                       /* the horn's air, and the drum's: as far as the horn's middle */
    int32_t lp[4], hl[5];                               /* the crossover and the drum's low end, the horn's dull side, L R, its echoes: across L R, the back */
    uint32_t w, vph;
    int32_t vd, vg, vt;                                 /* the scan's width; direct and scanned gains, Q15, at the block's end */
    int32_t tap, hd[3], hg[3], dg[4];                   /* .. the taps and the rotors' gains there */
    int32_t el, er;                                     /* the echoes, held */
    int32_t wob[2];                                     /* how far each rotor's speed is off, Q27 */
    int32_t air, ag;                                    /* .. the breath's share by the keys, Q15; its gain at the block's end */
    uint32_t rng;
    int32_t dr;                                         /* .. DRIVE, Q8 */
    int32_t sg;                                         /* .. VOLUME SOFT's gain, Q15 */
    int32_t pg;                                         /* .. the percussion's */
    int32_t wd;                                         /* .. the two sides' width, Q14, and 1 */
    int32_t nr[2], dw[2], lbr, lo[2];                   /* .. how near the horn is to each microphone, the drum's ways, R's low end, held */
    int32_t ex, xl;                                     /* .. the pedal's place, Q8; the bass it keeps */
    uint8_t up;                                         /* the above are of the block before */
    struct {
        uint32_t pinc;                                  /* the percussion's tone */
        int32_t amp;                                    /* the key's level when it was let go */
        uint16_t cd[DRW_NP];                            /* the contacts: samples after the key's */
        uint16_t age;                                   /* samples since the key moved */
        uint8_t mv;                                     /* 1: they are closing, 2: opening */
        uint8_t pk;                                     /* the percussion's bar */
        uint8_t p1;                                     /* .. sounded in the block before */
    } v[NVOICE];
} b3_part_t;

static void b3_block(track_t *t)
{
    organ_part_t *P = ORGAN_MEM(t);
    organ_trk_t *T = &P->t;
    b3_part_t *B = B3_MEM(t);
    const int16_t *p = t->p;
    uint32_t k, held = 0, ps = (uint32_t)p[B3_PERC], rot = (uint32_t)p[ORG_ROT] % 3u;
    for (k = 0; k < DRW_NP; k++) {
        int32_t s = mulq15(DRW_LV[clamp(p[B3_BAR(k)], 0, 8)], (ps & 3u) == 1u ? B3_BAR_G * 23170 >> 15 : B3_BAR_G);
        if (k == 8u && (ps & 1u))
            s = 0;
        T->moved |= s != T->g[k];
        T->g[k] = s;
    }
    T->law = 1, T->combo = 0;
    T->dw = T->ddw = 0;
    for (k = 0; k < NVOICE; k++) {
        const voice_t *v = &t->v[k];
        organ_vc_t *V = &P->v[k];
        uint32_t e = 0;
        if (T->moved & 1u)
            tone_fold(T, V);
        if (v->active) {
            held |= v->gate && v->stage != 4u;
            if (V->join == 1u)
                tone_join(t, v, V), V->join = 0;
            if (!V->join && V->key == v->note + 1u && !ORG_UNISON(t))
                e = (uint32_t)clamp(v->env_out, 0, 32767) >> 7;
            e = e ? e << 8 | V->key : 0;
        }
        if (e != T->loud[k])
            T->loud[k] = (uint16_t)e, T->moved |= 2u;
    }
    if (held)
        T->pcap -= ((T->pcap >> 10) * (ps & 4u ? 2000 : 491)) >> 10;
    else
        T->pcap += ((TONE_CAP - T->pcap) >> 15) * 692;
    if (T->moved)
        tone_rob(P);
    T->moved = 0;
    B->air += held ? (32767 - B->air + 511) >> 9 : -((B->air + 1023) >> 10);     /* ~0.4 s in, 0.7 out, to 0 */
    for (k = 0; k < 2u; k++) {                          /* the rotors: the brake lets them run out */
        const int32_t *spd = B3_ROT_SPD[k];
        B->rng = B->rng * 1664525u + 1013904223u;       /* (the belt: a slow walk, ~3 s, each its own) */
        B->wob[k] += (int32_t)(B->rng >> 16) - 32768 - (B->wob[k] >> 12);
        {
            int32_t d = spd[rot] - T->rsp[k], z = d < 0 ? -d : d, whole = spd[2] - spd[1];
            const uint16_t *R = B3_ROOT[k && d > 0];
            uint32_t f = (uint32_t)((z >> 8) * 256 / (whole >> 11)), i = f >> 8 < 9u ? f >> 8 : 8u;     /* what is left, eighths Q8 */
            int32_t q = R[i] + (((R[i + 1u] - R[i]) * (int32_t)(f & 255u)) >> 8), st;
            st = (int32_t)(((int64_t)((whole >> 12) * q) * B3_ROT_ACC[k][d < 0]) >> 24) + 1;
            T->rsp[k] += d < 0 ? -(st < z ? st : z) : st < z ? st : z;                  /* (never past) */
        }
        T->rph[k] += (uint32_t)(T->rsp[k] + (T->rsp[k] >> 12) * (B->wob[k] >> 12) * (rot == 2u ? 3 : 8) / 10);
        if (!rot && !B->up && !T->rsp[k])               /* .. and they come to rest facing front: as loud left as right (E) */
            T->rph[k] = 0x40000000u;
        else if (!rot && T->rsp[k] < spd[1] >> 1)
            T->rph[k] += (uint32_t)((int32_t)(0x40000000u - T->rph[k]) >> 10);
    }
}

static void b3_note_on(track_t *t, voice_t *v)
{
    organ_part_t *P = ORGAN_MEM(t);
    b3_part_t *B = B3_MEM(t);
    uint32_t vi = (uint32_t)(v - t->v) % NVOICE, k, other = 0, on = v->env || v->env_out, h = v->note * 0x9E3779B1u, w;
    organ_vc_t *V = &P->v[vi];
    for (k = 0; k < NVOICE; k++)
        other |= &t->v[k] != v && t->v[k].active;
    if (!V->init) {
        for (k = 0; k < DRW_NP; k++)
            V->ph[k] = (k * 0x9E3779B9u) ^ (vi * 0x7F4A7C15u);
        V->init = 1;
    }
    tone_map(&P->t, V, v->note, other && on);
    if (!on)
        tone_join(t, v, V), V->join = 0;
    w = v->vel > B3_VLO ? v->vel - B3_VLO : 0;
    w = 331u * (127u - B3_VLO) / (127u - B3_VLO + 6u * w);      /* 7.5 ms at 0.2 m/s .. 1.1 at 1.4: samples */
    for (k = 0; k < DRW_NP; k++, h = h * 1664525u + 1013904223u)
        B->v[vi].cd[k] = (uint16_t)((h >> 16) * w >> 16);
    B->v[vi].age = 0;
    B->v[vi].mv = on ? 0 : 1;                           /* (a voice still sounding: its gains go over a block, as ever) */
    B->v[vi].p1 = 0;
    V->gate = 1;
}

static void b3_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    organ_part_t *P = ORGAN_MEM(t);
    const organ_trk_t *T = &P->t;
    uint32_t vi = (uint32_t)(v - t->v) % NVOICE, i, k, xs[3], nc = 0, nr = DRW_NP, ps = (uint32_t)t->p[B3_PERC], mv, last = 1;
    organ_vc_t *V = &P->v[vi];
    b3_part_t *B = B3_MEM(t);
    int32_t acc[CTL], amp, damp, a0 = m->amp0, soft = 32 - ((t->p[ORG_CLICK] & 127) >> 2);    /* a contact's edge, samples */
    organ_pt_t L[DRW_NP + 1u], *A;
    if (n > CTL)
        n = CTL;
    memset(acc, 0, sizeof acc);
    xs[0] = m->inc;
    xs[1] = m->inc + (uint32_t)(((uint64_t)m->inc * 1116352409u) >> 32);
    xs[2] = m->inc + (uint32_t)(((uint64_t)m->inc * 2140212599u) >> 32);
    tone_map(T, V, v->note, 0);
    B->v[vi].pk = (uint8_t)TONE_TO(V->map, ps & 8u ? 4 : 3);
    if (V->gate && !v->gate && v->stage != 4u) {        /* let go: the contacts open, the order they closed in */
        V->gate = 0;
        B->v[vi].mv = 2, B->v[vi].age = 0;
        B->v[vi].amp = m->amp0;
    }
    mv = v->stage == 4u ? 0 : B->v[vi].mv;
    for (k = 0; k < DRW_NP; k++) {
        uint32_t inc, x, ph = V->ph[k];
        int32_t g1 = V->g[k], g0 = V->gp[k], o = TONE_O(V->map, k), s;
        const int16_t *tb = V->tn[k] <= 12u ? WT_COMBO : SINE;
        x = xs[(TONE_SEM[k] + 1u) >> 2];
        inc = o < 0 ? x >> -o : x << o;
        if (k == B->v[vi].pk)
            B->v[vi].pinc = inc;
        V->ph[k] = ph + inc * n;
        g1 = V->join || (!V->gate && !mv && v->stage != 4u) ? 0 : mulq15(g1 > 65535 ? 65535 : g1, 32767 - T->rob[V->tn[k]]);
                                                        /* (keys past the original's 61: more than four bars on a tone) */
        if (mv) {                                       /* a contact that closes, or opens, in this block or a later one */
            s = (int32_t)B->v[vi].cd[k] - B->v[vi].age;
            last &= s + soft < (int32_t)n;
            if (mv == 1u ? s + soft >= 0 : s < (int32_t)n) {
                int32_t s1 = s, g = mv == 1u ? g1 : g0, q = (g << 5) / soft, e = mv == 1u ? 0 : g << 5;
                if (mv == 1u)
                    s = s < 0 ? (e = -s * q, 0) : s;
                else if (s < 0)
                    e -= -s * q, s = 0;
                if (mv == 2u)
                    for (i = 0; i < (uint32_t)s; i++)
                        ph += inc, acc[i] += (tb[ph >> 22] * g) >> 15;
                else if (s < (int32_t)n)
                    ph += inc * (uint32_t)s;
                for (i = (uint32_t)s; i < n; i++) {
                    e = mv == 1u ? (e + q > g << 5 ? g << 5 : e + q) : (e - q < 0 ? 0 : e - q);
                    ph += inc, acc[i] += (tb[ph >> 22] * (e >> 5)) >> 15;
                }
                if (mv == 1u ? s1 + soft <= (int32_t)n : e <= 0)     /* (closed by the block's end: q's remainder left it a hair under) */
                    V->gp[k] = mv == 1u ? g1 : 0;
                continue;
            }
            if (mv == 2u)
                g1 = g0;                                /* (still closed) */
        }
        if (!(g0 | g1))
            continue;
        V->gp[k] = g1;
        A = g0 == g1 ? &L[nc++] : &L[--nr];
        A->ph = ph, A->inc = inc, A->tb = tb;
        A->g = g0, A->dg = g1 - g0;
    }
    V->join = V->join == 2u;
    organ_sum(L, nc, nr, acc, n);
    if (mv == 1u)
        a0 = m->amp1;                                   /* (the contacts are the attack) */
    damp = m->amp1 - a0;
    if (mv == 2u)
        a0 = B->v[vi].amp, damp = 0;                    /* .. and the end */
    if (mv) {
        B->v[vi].age = (uint16_t)(B->v[vi].age + n);
        if (last)
            B->v[vi].mv = 0;
    }
    amp = (a0 << CTL_LOG2) + (damp < 0 ? (int32_t)CTL - 1 : 0);
    for (i = 0; i < n; i++, amp += damp)
        out[i] += mulq15(mulq15(acc[i] >> 1, amp >> CTL_LOG2), VOICE_FS) << 1;
}

/* a line's sample D (Q8) ago; w: where the next one goes */
static inline int32_t b3_tap(const int32_t *q, uint32_t len, uint32_t w, int32_t d)
{
    uint32_t j = w - 1u - ((uint32_t)d >> 8);
    int32_t a = q[j % len], b = q[(j - 1u) % len];
    return a + (((b - a) >> 4) * (d & 255) >> 4);
}

/* DRIVE d (Q8, 0..127): the gain into the curve and the one after it, Q12. The knob goes from as good as clean, 1/8, to 8,
 * an octave of gain every 21 of it, and what it takes in it gives back: a chord with three bars stays within 3 dB from end
 * to end */
static void b3_drive(int32_t d, int32_t *a, int32_t *m)
{
    static const uint16_t M[8] = {33300, 16900, 9300, 6000, 4100, 3500, 3500, 3500};
    int32_t q = clamp(d, 0, 127 << 8) * 6 / 127, i = q >> 8, f = q & 255;
    *a = (512 << i) + ((512 << i) * f >> 8);
    *m = M[i] + (((int32_t)M[i + 1] - M[i]) * f >> 8);
}

/* the whole organ's sound b (the voices' sum): the scanner, the percussion, the amplifier */
static void b3_amp(track_t *t, int32_t *b, uint32_t n)
{
    static const uint16_t DEP[3] = {B3_VMAX / 3, B3_VMAX / 2, B3_VMAX};
    organ_part_t *P = ORGAN_MEM(t);
    b3_part_t *B = B3_MEM(t);
    const int16_t *p = t->p;
    uint32_t i, k, w = B->w, ps = (uint32_t)p[B3_PERC], sel = (uint32_t)clamp(p[B3_VSEL], 0, 5), on = p[B3_VON] > 0;
    int32_t g = B->vg, h = B->vt, tap = B->tap, g1, h1, t1, dg, dh, dt, r = B->dr, r1, e;
    int32_t dep = DEP[sel >> 1];
    /* off: the signal by itself. V: the scanned one. C: both. Turned over ~6 ms, the width slower */
    g1 = on ? (sel & 1u ? 23170 : 0) : 32767, h1 = on ? (sel & 1u ? 23170 : 32767) : 0;
    B->vph += B3_VRATE;
    B->vd += B->up ? (dep - B->vd) / 16 : dep - B->vd;
    t1 = 256 + ((((32767 - sine_i(B->vph)) >> 2) * B->vd) >> 14);
    r1 = clamp(p[ORG_DRIVE], 0, 127) << 8;
    if (!B->up)
        g = g1, h = h1, tap = t1, r = r1;
    r1 = r + (r1 - r) / 8 + (r1 > r) - (r1 < r);        /* (~6 ms) */
    g1 = g + clamp(g1 - g, -4096, 4096), h1 = h + clamp(h1 - h, -4096, 4096);
    dg = (g1 - g) >> CTL_LOG2, dh = (h1 - h) >> CTL_LOG2, dt = (t1 - tap) >> CTL_LOG2;
    for (i = 0; i < n; i++, w++) {
        int32_t x = b[i];
        B->ln[w % B3_LN] = x;
        g += dg, h += dh, tap += dt;
        x = g >= 32767 - 31 ? x : (x >> 3) * (g >> 3) >> 9;
        if (h > 31)
            x += (b3_tap(B->ln, B3_LN, w + 1u, tap) >> 3) * (h >> 3) >> 9;
        b[i] = x;
    }
    B->vg = g1, B->vt = h1, B->tap = t1;
    B->w = w;
    /* the percussion: one envelope for all the keys */
    e = mulq15(P->t.pcap >> 15, P->t.pcap >> 15);
    e = ps & 1u ? mulq15(mulq15(ps & 2u ? 9500 : 19300, ps & 4u ? 32767 : 21900), clamp(e, 0, 32767)) : 0;
    for (k = 0; k < NVOICE && (e | B->pg) > 8; k++) {
        const voice_t *v = &t->v[k];
        organ_vc_t *V = &P->v[k];
        uint32_t inc = B->v[k].pinc, ph;
        int32_t a0, a1, da;
        if (!v->active || V->join || (!v->gate && !B->v[k].p1)) {
            B->v[k].p1 = 0;
            continue;
        }
        a1 = v->gate && v->stage != 4u ? mulq15(e, v->env_out) : 0;
        a0 = B->v[k].p1 ? mulq15(B->pg, v->env_out) : 0;
        B->v[k].p1 = a1 != 0;
        a0 = mulq15(a0, VOICE_FS), a1 = mulq15(a1, VOICE_FS);
        ph = V->ph[B->v[k].pk % DRW_NP] - inc * n;
        a0 <<= CTL_LOG2, da = a1 - (a0 >> CTL_LOG2);
        for (i = 0; i < n; i++)
            ph += inc, a0 += da, b[i] += (SINE[ph >> 22] * (a0 >> CTL_LOG2)) >> 15;
    }
    B->pg = e;
    h1 = ps & 16u ? 16384 : 32767;
    h = B->up ? B->sg : h1;
    h1 = h + clamp(h1 - h, -2048, 2048);                /* (~6 ms) */
    B->sg = h1;
    if (h != 32767 || h1 != 32767)
        for (dh = (h1 - h) >> CTL_LOG2, i = 0; i < n; i++)
            h += dh, b[i] = (b[i] >> 3) * (h >> 3) >> 9;
    h1 = clamp(ORG_EXPR(t), 0, 127) << 8;
    h = B->up ? B->ex : h1;
    h1 = h + clamp((h1 - h) >> 3, -640, 640) + (h1 > h) - (h1 < h);        /* (~20 ms: no steps from a wheel's 128) */
    B->ex = h1;
    if (h != 127 << 8 || h1 != 127 << 8) {
        int32_t a0, a1, l0, l1, xl = B->xl;
        a0 = (h >> 4) * (h >> 4) >> 7, a1 = (h1 >> 4) * (h1 >> 4) >> 7;    /* 0 .. 32258: the taper */
        l0 = 6538 + mulq15(26650, a0), l1 = 6538 + mulq15(26650, a1);      /* -14 dB .. 0 */
        a0 = 1642 + mulq15(31622, a0), a1 = 1642 + mulq15(31622, a1);      /* -26 dB .. 0 */
        for (dt = (l1 - l0) >> CTL_LOG2, dh = (a1 - a0) >> CTL_LOG2, i = 0; i < n; i++) {
            int32_t x = b[i];
            l0 += dt, a0 += dh;
            xl += (x - xl) >> 5;                        /* ~220 Hz */
            b[i] = ((xl >> 3) * (l0 >> 3) >> 9) + (((x - xl) >> 3) * (a0 >> 3) >> 9);
        }
        B->xl = xl;
    } else {
        B->xl = 0;
    }
    if (r | r1) {                                       /* a triode's curve, a little to one side: its even harmonics too */
        int32_t a0, a1, m0, m1, w0 = r < 256 ? r : 256, w1 = r1 < 256 ? r1 : 256, dw;
        b3_drive(r, &a0, &m0), b3_drive(r1, &a1, &m1);
        a1 = (a1 - a0) / (int32_t)CTL, m1 = (m1 - m0) / (int32_t)CTL;
        w0 <<= CTL_LOG2, dw = w1 - (w0 >> CTL_LOG2);
        for (i = 0; i < n; i++) {
            int32_t x = clamp(b[i], -262144, 262143), y;
            a0 += a1, m0 += m1, w0 += dw;
            y = softclip(((x >> 3) * a0 >> 9) + 4915) - 4879;
            y = (y * (m0 >> 4)) >> 8;
            /* (from nothing: its share comes in with the knob) */
            b[i] = w0 >= 256 << CTL_LOG2 ? y : x + ((y - x) >> 8) * (w0 >> CTL_LOG2);
        }
    }
    B->dr = r1;
    B->up = 1;
}

/* the breath still sounds: the host goes on with the cabinet after the last key */
static int b3_airs(const track_t *t) { return B3_MEM(t)->ag >> 8 != 0; }

/* A microphone 0.38 m from a rotor's axis, close to the box, and the 0.18 m circle that sounds: the true distance by the
 * cosine of the angle between them, -1 .. 1 in 32 steps. The way, samples Q8 (from 2: b3_tap's own), and 1 / distance, Q14,
 * one turn's power at 1. 0.38 m is an estimate (E) */
static const int16_t B3_WAY[33] = {
    12361, 12108, 11852, 11591, 11327, 11059, 10786, 10509, 10228, 9941, 9649,
    9352, 9048, 8739, 8423, 8099, 7769, 7430, 7083, 6726, 6358, 5980,
    5589, 5185, 4766, 4330, 3874, 3397, 2895, 2363, 1794, 1181, 512};
static const int16_t B3_NEAR[33] = {
    9791, 9928, 10070, 10218, 10373, 10536, 10706, 10885, 11073, 11271, 11481,
    11702, 11937, 12186, 12452, 12736, 13040, 13368, 13721, 14103, 14520, 14976,
    15478, 16034, 16654, 17352, 18147, 19061, 20129, 21400, 22946, 24885, 27416};
static int32_t b3_near(const int16_t *q, int32_t m)
{
    uint32_t x = (uint32_t)(m + 32768), k = x >> 11;
    return q[k] + ((q[k + 1u] - q[k]) * (int32_t)(x & 2047u) >> 11);
}

/* WIDTH, w Q14: what the middle and the side are multiplied by. The side goes, and what is left comes up as much as the
 * chord loses by it (2 dB in mono, measured), so the knob opens and closes without changing the volume */
static int32_t b3_mid(int32_t w) { return 16384 + mulq15(3700, 32767 - (w * w >> 13)); }
static int32_t b3_side(int32_t w) { return (w >> 2) * (b3_mid(w) >> 2) >> 10; }

/* .. and its cabinet: x in, l and r out */
static void b3_cab(track_t *t, const int32_t *x, int32_t *l, int32_t *r, uint32_t n)
{
    organ_trk_t *T = &ORGAN_MEM(t)->t;
    b3_part_t *B = B3_MEM(t);
    uint32_t i, w = B->w - n, s, z = B->rng;
    int32_t d[3], dd[3], g[3], dg[3], q[4], dq[4], nr[2], dnr[2], dy[2], ddy[2], lb = B->lp[3], lbr = B->lbr, lo0 = B->lo[0], lo1 = B->lo[1],
            lp0 = B->lp[0], lp1 = B->lp[1], h0 = B->lp[2];
    int32_t hl0 = B->hl[0], hl1 = B->hl[1], e0 = B->hl[2], e1 = B->hl[3], e2 = B->hl[4], ag = B->ag, dag, el = B->el, er = B->er;
    const int32_t c = sine_i(T->rph[0] + 0x10000000u), cr = sine_i(T->rph[0] - 0x10000000u), c1 = sine_i(T->rph[0] - 0x80000000u),
                  a1 = sine_i(T->rph[1] - 0x10000000u), a2 = sine_i(T->rph[1] + 0x10000000u);
    for (s = 0; s < 3u; s++) {                          /* this block's end: the horn's way and its aim, L, R and the back */
        int32_t m = s == 0u ? c : s == 1u ? cr : c1;
        int32_t e = s < 2u ? b3_near(B3_WAY, m) : 512 + B3_HORN - ((m * (B3_HORN >> 4)) >> 11), f = (32767 + m) >> 1;     /* nearer when it points here */
        if (!B->hd[s])                                  /* (the first block) */
            B->hd[s] = e, B->hg[s] = f;
        d[s] = B->hd[s], dd[s] = (e - d[s]) >> CTL_LOG2, B->hd[s] = e;
        g[s] = B->hg[s], dg[s] = (f - g[s]) >> CTL_LOG2, B->hg[s] = f;
    }
    /* .. the drum's: L, R, and both of its low end. It turns the other way: the horn goes from L to R by the front, the
     * drum from R to L (microphones face to face would give both the same) */
    for (s = 0; s < 4u; s++) {
        int32_t u = ((32767 - (s & 1u ? a2 : a1)) >> 1);
        u = s < 2u ? (B3_DRUM - mulq15(u, B3_DRUM_D) >> 2) * b3_near(B3_NEAR, s ? a2 : a1) >> 12 : 28671 - (u >> 2);
        if (!B->dg[s])
            B->dg[s] = u;
        q[s] = B->dg[s], dq[s] = (u - q[s]) >> CTL_LOG2, B->dg[s] = u;
    }
    for (s = 0; s < 2u; s++) {                          /* how near the horn is to each, and the drum's way */
        int32_t e = b3_near(B3_WAY, s ? a2 : a1), f = b3_near(B3_NEAR, s ? cr : c);
        if (!B->nr[s])
            B->nr[s] = f, B->dw[s] = e;
        nr[s] = B->nr[s], dnr[s] = (f - nr[s]) >> CTL_LOG2, B->nr[s] = f;
        dy[s] = B->dw[s], ddy[s] = (e - dy[s]) >> CTL_LOG2, B->dw[s] = e;
    }
    i = (uint32_t)(T->rsp[0] >> 10) * 1000u / (uint32_t)(B3_ROT_SPD[0][2] >> 10);          /* .. the breath's */
    B->ag = (int32_t)(i * (uint32_t)(B->air >> 5) >> 10) * (B3_AIR << 8) / 1000;
    dag = (B->ag - ag) >> CTL_LOG2;
    for (i = 0; i < n; i++, w++) {
        int32_t v = (x[i] >> 4) * 11, a, b, k, lo, hi;  /* (-3.3 dB: so close, both rotors are louder) */
        lp0 += ((v - lp0) >> 4) * 7 >> 2;               /* 800 Hz, twice each way */
        lp1 += ((lp0 - lp1) >> 4) * 7 >> 2;
        lo = lp1;
        hi = v - lp0;
        h0 += ((hi - h0) >> 4) * 7 >> 2;
        hi = h0 - hi;                                   /* (turned round: the two halves add up flat) */
        z = z * 1664525u + 1013904223u;
        ag += dag;
        hi += ((int32_t)(z >> 16) - 32768) * (ag >> 5) >> 18;
        B->hn[w % B3_HN] = hi, B->dn[w % B3_LN] = lo;
        dy[0] += ddy[0], dy[1] += ddy[1], nr[0] += dnr[0], nr[1] += dnr[1];
        if (!(w & 1u)) {                                /* the drum, below 800 Hz: every other sample, not the walls' */
            lo0 = b3_tap(B->dn, B3_LN, w + 1u, dy[0]), lb += (lo0 - lb) >> 5, lo0 -= lb;      /* ~110 Hz: under it a drum */
            lo1 = b3_tap(B->dn, B3_LN, w + 1u, dy[1]), lbr += (lo1 - lbr) >> 5, lo1 -= lbr;    /* hardly aims */
        }
        d[0] += dd[0], d[1] += dd[1], g[0] += dg[0], g[1] += dg[1], q[0] += dq[0], q[1] += dq[1], q[2] += dq[2], q[3] += dq[3];
        d[2] += dd[2], g[2] += dg[2];
        a = b3_tap(B->hn, B3_HN, w + 1u, d[0]), b = b3_tap(B->hn, B3_HN, w + 1u, d[1]);
        hl0 += (a - hl0) >> 2, hl1 += (b - hl1) >> 2;   /* ~2 kHz: what is left when it points away, and 6 dB down */
        a = (hl0 >> 1) + (((a - (hl0 >> 1)) >> 4) * (g[0] >> 3) >> 8);
        b = (hl1 >> 1) + (((b - (hl1 >> 1)) >> 4) * (g[1] >> 3) >> 8);
        a = (a >> 4) * (nr[0] >> 3) >> 7, b = (b >> 4) * (nr[1] >> 3) >> 7;
        if (w & 1u) {                                   /* the walls: ~3 kHz, so every other sample does */
            k = b3_tap(B->hn, B3_HN, w + 1u, d[1] + B3_WALL), e0 += (k - e0) * 5 >> 3;
            k = b3_tap(B->hn, B3_HN, w + 1u, d[0] + B3_WALL), e1 += (k - e1) * 5 >> 3;
            k = b3_tap(B->hn, B3_HN, w + 1u, d[2] + B3_BACK), e2 += (k - e2) * 5 >> 3;
            k = (e2 >> 4) * ((g[2] >> 3) + 1024) >> 10;
            el = (k + ((e0 >> 4) * ((g[1] >> 3) + 1024) >> 10)) >> 1;      /* (half: the microphones are close) */
            er = (k + ((e1 >> 4) * ((g[0] >> 3) + 1024) >> 10)) >> 1;
        }
        l[i] = a + el + ((lo0 >> 4) * (q[0] >> 3) >> 8) + ((lb >> 4) * (q[2] >> 3) >> 8);
        r[i] = b + er + ((lo1 >> 4) * (q[1] >> 3) >> 8) + ((lbr >> 4) * (q[3] >> 3) >> 8);
    }
    s = (uint32_t)clamp(B3_WIDTH(t), 0, 127) * 129u + (B3_WIDTH(t) >= 127);      /* the two sides closer, to one: Q14 */
    if (!B->wd)
        B->wd = (int32_t)s + 1;
    if (B->wd != 16385 || s != 16384u) {
        int32_t g0 = B->wd - 1, g1 = g0 + clamp((int32_t)s - g0, -1024, 1024);
        int32_t cm = b3_mid(g1), ch = b3_side(g1), dm = 0, dh = 0;
        B->wd = g1 + 1;
        if (n == CTL)
            dm = (cm - b3_mid(g0)) >> CTL_LOG2, dh = (ch - b3_side(g0)) >> CTL_LOG2, cm -= dm << CTL_LOG2, ch -= dh << CTL_LOG2;
        for (i = 0; i < n; i++) {
            int32_t m = (l[i] >> 1) + (r[i] >> 1), h = (l[i] >> 1) - (r[i] >> 1);
            cm += dm, ch += dh;
            m = (m >> 4) * (cm >> 2) >> 8, h = (h >> 4) * (ch >> 2) >> 8;
            l[i] = m + h, r[i] = m - h;
        }
    }
    B->lbr = lbr, B->lo[0] = lo0, B->lo[1] = lo1;
    B->lp[0] = lp0, B->lp[1] = lp1, B->lp[2] = h0, B->lp[3] = lb, B->rng = z;
    B->hl[0] = hl0, B->hl[1] = hl1, B->hl[2] = e0, B->hl[3] = e1, B->hl[4] = e2, B->el = el, B->er = er;
}
