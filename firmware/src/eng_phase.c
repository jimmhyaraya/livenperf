/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Phase distortion. The waveforms are a C port of the oscillator of
 * CrispyZebra (Leo Kuroshita, GPL-3.0, github.com/hugelton/CrispyZebra), the
 * author's own phase-distortion core: a -cos table read through a bent phase whose
 * bend is DCW. WAVE2 alternates with WAVE every other cycle. A second
 * line (DTN) can be mixed or ring-modulated; SUB adds a sine an octave down.
 * Envelopes are Felucca's own (ADSR, ENV -> DCW). */
static const char *const N_PD_WAVE[] = {"SAW", "SQR", "PLS", "DSIN", "SPLS", "RSAW", "RTRI", "RTRP"};
static const char *const N_PD_WAVE2[] = {"-", "SAW", "SQR", "PLS", "DSIN", "SPLS", "RSAW", "RTRI", "RTRP"};
static const char *const N_PD_LINE[] = {"MIX", "RING"};

static inline int32_t pd_cos(uint32_t ph16)             /* -cos, Q15, from the 16-bit PD phase */
{
    return -sine_i(((ph16 & 0xFFFFu) << 16) + 0x40000000u);
}

/* one wave's bend for a block: break points and the slopes of the bent phase
 * (Q16 reciprocals), so a sample costs a multiply instead of a divide (the
 * bent phase comes out the same or 1 lower in 65536) */
typedef struct {
    uint32_t w, x, peak, rez;
    uint32_t k0, k1;
} pd_t;

static inline uint32_t pd_slope(uint32_t span, uint32_t len) { return (span << 16) / (len ? len : 1u); }

static void pd_setup(pd_t *b, uint32_t w, uint32_t dcw)
{
    uint32_t x;
    b->w = w;
    switch (w) {
    case 0:                                                  /* SAW */
        x = 32768u + ((dcw * 32767u) >> 16);
        b->k0 = pd_slope(32768u, x);
        b->k1 = pd_slope(32767u, 65535u - x);
        break;
    case 1:                                                  /* SQUARE */
        x = 32768u - ((dcw * 31120u) >> 16);
        b->k0 = pd_slope(32768u, x);
        b->k1 = pd_slope(32767u, x);
        break;
    case 2:                                                  /* PULSE */
        x = 65535u - ((dcw * 63487u) >> 16);
        b->k0 = pd_slope(65535u, x);
        break;
    case 3:                                                  /* DOUBLE SINE */
        x = 65535u - ((dcw * 49151u) >> 16);
        b->k0 = pd_slope(65535u, x);
        b->k1 = pd_slope(65535u, 65535u - x);
        break;
    case 4:                                                  /* SAW-PULSE */
        x = 65535u - ((dcw * 32767u) >> 16);
        b->peak = (x * (32768u + ((dcw * 29491u) >> 16))) >> 16;
        if (!b->peak)
            b->peak = 1;
        b->k0 = pd_slope(32768u, b->peak);
        b->k1 = pd_slope(32767u, x - b->peak);
        break;
    default:                                                 /* RESONANCE */
        x = 0;
        b->rez = (dcw * 44000u) >> 16;
        break;
    }
    b->x = x;
}

/* one sample at phase ph (16 bit): bipolar Q15 */
static int32_t pd_wave(const pd_t *b, uint32_t ph)
{
    uint32_t pd, x = b->x;
    switch (b->w) {
    case 0:                                                  /* SAW */
        pd = ph < x ? (ph * b->k0) >> 16 : 32768u + (((ph - x) * b->k1) >> 16);
        break;
    case 1:                                                  /* SQUARE */
        if (ph < x)
            pd = (ph * b->k0) >> 16;
        else if (ph < 32768u)
            pd = 32768u;
        else if (ph < 32768u + x)
            pd = 32768u + (((ph - 32768u) * b->k1) >> 16);
        else
            pd = 65535u;
        break;
    case 2:                                                  /* PULSE */
        pd = ph < x ? (ph * b->k0) >> 16 : 65535u;
        break;
    case 3:                                                  /* DOUBLE SINE */
        pd = ph < x ? (ph * b->k0) >> 16 : ((ph - x) * b->k1) >> 16;
        break;
    case 4:                                                  /* SAW-PULSE */
        if (ph >= x)
            pd = 65535u;
        else if (ph < b->peak)
            pd = (ph * b->k0) >> 16;
        else
            pd = 32768u + (((ph - b->peak) * b->k1) >> 16);
        break;
    default: {                                               /* RESONANCE: windowed sine, rez = pitch of the core */
        uint32_t rp = (ph + ((ph * b->rez) >> 16) * 7u) & 0xFFFFu, win;
        int32_t core = (pd_cos(rp) * 5) >> 3;
        if (b->w == 5)
            win = 65535u - ph;                               /* saw window */
        else if (b->w == 6)
            win = ph < 32768u ? ph << 1 : (65535u - ph) << 1; /* triangle window */
        else
            win = ph < 16384u ? ph << 2 : ph > 49152u ? (65535u - ph) << 2 : 65535u;   /* trapezoid */
        if (win > 65535u)
            win = 65535u;
        return (core * (int32_t)win) >> 16;                  /* |core| <= 20479: fits 32 bits */
    }
    }
    return pd_cos(pd);
}

/* LIVEnPERF 2.5 (the Auditor's sound pass): the bend followed ENV / LFO / the aftertouch once a block (0.73 ms), a step
 * in the wave: a tic on a release and on a note repeated, grain in an attack. Now the break points and the slopes go
 * from the last block's (a) to this one's (b) sample by sample, i = 1 .. CTL. A slope between two is never under the
 * true one (1 / x is convex), so held at the break's phase (pd_seg) the wave has no step there however far the bend
 * goes; it is at most twice over (DCW 0 to full in one block): Q15, 32 bits, for a phase within its segment. DSIN's
 * second slope has no bound (its length goes to 0): a divide, in that part only */
static inline uint32_t pd_lerp(uint32_t a, uint32_t b, int32_t i)
{
    return a + (uint32_t)(((int32_t)(b - a) * i) >> CTL_LOG2);
}
static inline uint32_t pd_seg(uint32_t ph, uint32_t ka, uint32_t kb, int32_t i, uint32_t top)
{
    ph = (ph * (pd_lerp(ka, kb, i) >> 1)) >> 15;
    return ph < top ? ph : top;
}
static inline __attribute__((always_inline)) int32_t pd_glide(const pd_t *a, const pd_t *b, uint32_t ph, int32_t i)
{
    uint32_t w = b->w, pd = 65535u, x, pk;
    if (w > 4u) {                                            /* RESONANCE */
        pd_t c;
        if (b->rez - a->rez + 2340u > 4680u) {               /* (QA S25-01) over a quarter turn of the core in a block: */
            int32_t s = pd_wave(a, ph);                      /* swept, a chirp (a note repeated); faded instead */
            return s + (((pd_wave(b, ph) - s) * i) >> CTL_LOG2);
        }
        c.w = w, c.x = 0, c.rez = pd_lerp(a->rez, b->rez, i);
        return pd_wave(&c, ph);
    }
    x = pk = pd_lerp(a->x, b->x, i);
    if (w == 4u)
        pk = pd_lerp(a->peak, b->peak, i);
    if (ph < pk)                                             /* up to the (first) break */
        pd = pd_seg(ph, a->k0, b->k0, i, w == 2u || w == 3u ? 65535u : 32768u);
    else if (w == 3u)                                        /* DOUBLE SINE */
        pd = (ph - x) * 65535u / (x < 65535u ? 65535u - x : 1u);
    else if (w == 1u && ph < 32768u)                         /* SQUARE */
        pd = 32768u;
    else if (w == 0u || (w == 1u && ph < 32768u + x) || (w == 4u && ph < x))   /* SAW, SQUARE, SAW-PULSE */
        pd = 32768u + pd_seg(ph - (w == 1u ? 32768u : pk), a->k1, b->k1, i, 32767u);
    return pd_cos(pd);
}
static void pd_pair(pd_t *b1, pd_t *b2, uint32_t w1, uint32_t w2, uint32_t dcw)
{
    pd_setup(b1, w1, dcw);
    *b2 = *b1;
    if (w2)                                                  /* WAVE2 (every other cycle) */
        pd_setup(b2, w2 - 1u, dcw);
}

/* FOLD (LIVEnPERF 0.6, from Felucca-Engines eng_phase.c 04ffe90..9a304aa, MIT, Leo Kuroshita): a sine wavefolder
 * on the voice in the 8th slot (E7, empty before: 0 = off, the sound as it was). Ported as it is upstream */
/* s[4] at FOLD 0: the last block had no fold (phase_render: a FOLD going on or off crossfades a block) */
#define PD_UNFOLDED (-2147483647 - 1)

static void phase_note_on(track_t *t, voice_t *v)
{
    v->ph[1] = 0;
    v->ph[2] = 0;
    v->s[0] = 0;                 /* WAVE / WAVE2 toggle, line 1 */
    v->s[1] = 0;                 /* line 2 */
    if (v->env || v->env_out)    /* (LIVEnPERF 2.5) still sounding: FOLD's blocker and the bend go on as they are */
        return;
    v->s[4] = t->p[P_E7] > 0 ? 0 : PD_UNFOLDED;   /* FOLD's DC blocker (only FOLD > 0 reads them) */
    v->s[5] = 0;
    v->s[6] = 163;               /* FOLD's last gain (phase_xfade): FOLD 1's, PD_FOLD_G0, until a folded block */
    v->s[7] = -1;                /* (LIVEnPERF 2.5) the last block's bend (phase_bend), -1: none yet, a new note */
}

/* FOLD's gain (Q8) for a block: 0.64x at FOLD 1 (sin(pi/2 x) then has a small-signal gain of 1: a soft saturation),
 * ~8x at 127; the part above 0.64x scaled by A4 / the note's pitch above A4 (PD_FOLD_REF: 440 Hz, 42852281 at
 * 44.1 kHz) */
#define PD_FOLD_G0 163u
#define PD_FOLD_REF ((uint32_t)((440ull << 32) / FS))
static inline uint32_t pd_fold_gain(uint32_t fold, uint32_t inc)
{
    uint32_t ext = fold * ((2048u - PD_FOLD_G0) << 4) / 127u;          /* Q12, <= 30160 */
    if (inc > PD_FOLD_REF)
        ext = ext * (PD_FOLD_REF >> 12) / (inc >> 12);              /* < 2^32 */
    return PD_FOLD_G0 + (ext >> 4);
}

/* this block's bend (0 .. 56000); was: the last one's (LIVEnPERF 2.5), or this one's: a new note, a move too small to
 * hear as a step (8: under -55 dB). A voice given up fades out with the bend it has */
static __attribute__((noinline)) uint32_t phase_bend(track_t *t, voice_t *v, const vmod_t *m, uint32_t *was)
{
    int32_t depth = (t->p[P_E2] << 8) + m->cutoff + mulq15(m->envq15, t->p[P_E3] * 256), s7 = v->s[7];
    uint32_t dcw;
    depth = clamp(depth + (m->shape - (64 << 8)), 0, 127 << 8);
    dcw = (uint32_t)depth * 65535u / (127u << 8);
    dcw = (dcw * 56000u) >> 16;                              /* the classic range of the bend */
    if (v->stage == 4u && s7 >= 0)
        dcw = (uint32_t)s7;
    *was = s7 >= 0 && dcw - (uint32_t)s7 + 8u > 16u ? (uint32_t)s7 : dcw;
    v->s[7] = (int32_t)dcw;
    return dcw;
}

/* the loop: fg 0 (a constant: phase_render's loop, the code as it always was), fg > 0 the fold gain (phase_render_f's
 * own copy: the loop without FOLD gains nothing). was == dcw (a constant too): the bend stands still */
static inline __attribute__((always_inline)) void phase_loop(track_t *t, voice_t *v, int32_t *out, uint32_t n,
                                                            const vmod_t *m, uint32_t fg, uint32_t was, uint32_t dcw)
{
    const int16_t *p = t->p;
    uint32_t w1 = (uint32_t)p[P_E0] & 7u, w2 = (uint32_t)p[P_E1], i;
    uint32_t inc = m->inc, inc2, mv = was != dcw;
    int32_t det = p[P_E4], line2 = det != 0 || p[P_E5], ring = p[P_E5], sub = p[P_E6] * 200;
    int32_t d16 = det * 16 / 100, rem = det * 16 - d16 * 100;   /* (cents_inc(), written out: the host
                                                                 * compiler makes the loop slower with it) */
    uint32_t ph0 = v->ph[0], ph1 = v->ph[1], ph2 = v->ph[2];
    int32_t tg0 = v->s[0], tg1 = v->s[1];                    /* WAVE / WAVE2 toggles */
    int32_t fx1 = fg ? v->s[4] : 0, fhp = fg ? v->s[5] : 0;  /* FOLD's DC blocker: the last fold, its output */
    pd_t b1, b2, a1, a2;                                     /* a1, a2: as the last block left them (pd_glide) */
    int32_t js[2][2];
    inc2 = pitch_inc(clamp(m->pitch16 + d16, 0, 2047));
    inc2 += (uint32_t)((int32_t)(inc2 >> 12) * (rem * 2367 / 16000));
    pd_pair(&b1, &b2, w1, w2, dcw);
    if (mv)
        pd_pair(&a1, &a2, w1, w2, was);
    /* (LIVEnPERF 1.1, Jim 2026-12-11: antialiasing) a cycle's end and the next one's start differ (RESO SAW's window,
     * WAVE2 another wave): the step at the wrap, polyBLEP-smoothed (dsp.c blep). js[a][b]: b's start - a's end, /2 */
    js[0][0] = (pd_wave(&b1, 0) - pd_wave(&b1, 65535u)) >> 1;
    js[0][1] = (pd_wave(&b2, 0) - pd_wave(&b1, 65535u)) >> 1;
    js[1][0] = (pd_wave(&b1, 0) - pd_wave(&b2, 65535u)) >> 1;
    js[1][1] = (pd_wave(&b2, 0) - pd_wave(&b2, 65535u)) >> 1;
    for (i = 0; i < n; i++) {
        uint32_t old = ph0;
        int32_t s;
        s = mv ? pd_glide(tg0 ? &a2 : &a1, tg0 ? &b2 : &b1, ph0 >> 16, (int32_t)i + 1)
               : pd_wave(tg0 ? &b2 : &b1, ph0 >> 16);
        if (ph0 < inc)                                       /* just after the wrap: from the other wave to this */
            s += (blep(ph0, inc) * js[tg0 ^ 1][tg0]) >> 15;
        else if (ph0 > ~inc)                                 /* just before it: from this one to the other */
            s += (blep(ph0, inc) * js[tg0][tg0 ^ 1]) >> 15;
        ph0 += inc;
        if (ph0 < old)
            tg0 ^= 1;
        if (line2) {
            uint32_t old2 = ph1;
            int32_t s2 = mv ? pd_glide(tg1 ? &a2 : &a1, tg1 ? &b2 : &b1, ph1 >> 16, (int32_t)i + 1)
                            : pd_wave(tg1 ? &b2 : &b1, ph1 >> 16);
            if (ph1 < inc2)
                s2 += (blep(ph1, inc2) * js[tg1 ^ 1][tg1]) >> 15;
            else if (ph1 > ~inc2)
                s2 += (blep(ph1, inc2) * js[tg1][tg1 ^ 1]) >> 15;
            ph1 += inc2;
            if (ph1 < old2)
                tg1 ^= 1;
            s = ring ? mulq15(s, s2) : (s + s2) >> 1;     /* both within +-32767 */
        }
        if (fg) {   /* sin(pi/2 s gain): full scale x1 is a quarter turn; then a DC blocker (~14 Hz): folding a wave
                     * that sits off centre (PLS, RING, the RESO windows) moves its DC around */
            int32_t f = sine_i((uint32_t)(s * (int32_t)fg) << 7);
            fhp += f - fx1 - (fhp >> 9);
            fx1 = f;
            s = fhp;
        }
        if (sub) {
            ph2 += inc >> 1;
            s += mulq15(osc_sine(ph2), sub);
        }
        if (fg)     /* (the blocker's step of a full-scale swing, +-65534, and SUB's 25400 on it: s x amp would wrap
                     * 32 bits past 65538; FOLD 0 stays within 58167) */
            s = clamp(s, -65535, 65535);
        out[i] += mulq15(mulq15(s, amp_at(m, i)), VOICE_FS) << 1;
    }
    v->ph[0] = ph0;
    v->ph[1] = ph1;
    v->ph[2] = ph2;
    v->s[0] = tg0;
    v->s[1] = tg1;
    if (fg) {
        v->s[4] = fx1;
        v->s[5] = fhp;
        v->s[6] = (int32_t)fg;
    }
}
/* (LIVEnPERF: the loop twice in flash, not three times: unfolded, and folded at a gain fg; 2.5: a third while the bend
 * moves, folded or not, so that a still one costs what it did) */
static __attribute__((noinline)) void phase_glide(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m,
                                                  uint32_t fg, uint32_t was, uint32_t dcw)
{
    phase_loop(t, v, out, n, m, fg, was, dcw);
}
static __attribute__((noinline)) void phase_plain(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t was, dcw = phase_bend(t, v, m, &was);
    if (was != dcw)
        phase_glide(t, v, out, n, m, 0, was, dcw);
    else
        phase_loop(t, v, out, n, m, 0, dcw, dcw);
}
static __attribute__((noinline)) void phase_fold(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m,
                                                 uint32_t fg)
{
    uint32_t was, dcw = phase_bend(t, v, m, &was);
    if (was != dcw)
        phase_glide(t, v, out, n, m, fg, was, dcw);
    else
        phase_loop(t, v, out, n, m, fg, dcw, dcw);
}
static void phase_render_f(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    phase_fold(t, v, out, n, m, pd_fold_gain((uint32_t)t->p[P_E7], m->inc));
}

/* FOLD going on or off (a knob, LFO / MOD, automation): FOLD 0 has no DC blocker (the sound without FOLD) and the
 * fold's output has none of the wave's DC, so the switch would step (up to half full scale on PLS / RING). That block
 * is rendered both ways and crossfaded, unfolded -> folded or back (going off: at the last FOLD's gain); going on, the
 * blocker starts afresh as on a note-on (its state from the last FOLD long gone). Once per switch: not the loop's cost */
static int32_t pd_x[NPART][2][CTL];   /* (LIVEnPERF: a pair a part, the parts render on both cores at once) */
static __attribute__((noinline)) void phase_xfade(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m,
                                                  uint32_t on)
{
    uint32_t ph0 = v->ph[0], ph1 = v->ph[1], ph2 = v->ph[2], i;
    int32_t tg0 = v->s[0], tg1 = v->s[1], s7 = v->s[7], k;
    int32_t *pd_xa = pd_x[(uint32_t)(t - trk) % NPART][0], *pd_xb = pd_x[(uint32_t)(t - trk) % NPART][1];
    if (n > CTL)
        n = CTL;
    for (i = 0; i < n; i++)
        pd_xa[i] = pd_xb[i] = 0;
    phase_plain(t, v, pd_xa, n, m);                               /* unfolded; then from the same phases: */
    v->ph[0] = ph0;
    v->ph[1] = ph1;
    v->ph[2] = ph2;
    v->s[0] = tg0;
    v->s[1] = tg1;
    v->s[7] = s7;
    if (on) {
        v->s[4] = v->s[5] = 0;
        phase_render_f(t, v, pd_xb, n, m);
    } else {
        phase_fold(t, v, pd_xb, n, m, (uint32_t)v->s[6]);          /* (s[6]: set with the last folded block) */
        v->s[4] = PD_UNFOLDED;
    }
    for (i = 0; i < n; i++) {
        k = (int32_t)(on ? i + 1u : n - 1u - i);                    /* the folded one's share, of n */
        out[i] += pd_xa[i] + (pd_xb[i] - pd_xa[i]) * k / (int32_t)n;
    }
}

/* LIVEnPERF 2.2 (Jim: no click from a value turned live): DCW, ENV, DTN, SUB or FOLD's amount moved under a note
 * bent the wave anew in the middle of its turn (a step of up to 22 times its slope, tests/lnp_ramp_test.c; a bend's
 * break points are no gain to ramp; ENV > FLT, SHP and LFO's amounts move DCW too). That block is rendered both ways from the same phases, with the last block's
 * values and with this one's, and crossfaded (as FOLD going on or off: once a move, not the loop's cost) */
static __attribute__((noinline)) void phase_move(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t ph0 = v->ph[0], ph1 = v->ph[1], ph2 = v->ph[2], i;
    int32_t tg0 = v->s[0], tg1 = v->s[1], s4 = v->s[4], s5 = v->s[5], s7 = v->s[7], k;
    int32_t *xa = pd_x[(uint32_t)(t - trk) % NPART][0], *xb = pd_x[(uint32_t)(t - trk) % NPART][1];
    int16_t pn[8];
    vmod_t m0 = *m;                                               /* (the ENV / LFO amounts as they were, voice.c) */
    m0.cutoff = m->cut0, m0.shape = m->shp0;
    if (n > CTL)
        n = CTL;
    for (i = 0; i < n; i++)
        xa[i] = xb[i] = 0;
    for (i = 0; i < 8u; i++)                                      /* the last block's values */
        pn[i] = t->p[P_E0 + i], t->p[P_E0 + i] = (int16_t)pe_was(t, P_E0 + i);
    if (t->p[P_E7] > 0)
        phase_render_f(t, v, xa, n, &m0);
    else
        phase_plain(t, v, xa, n, &m0);
    for (i = 0; i < 8u; i++)
        t->p[P_E0 + i] = pn[i];
    v->ph[0] = ph0, v->ph[1] = ph1, v->ph[2] = ph2;               /* this block's, from the same phases */
    v->s[0] = tg0, v->s[1] = tg1, v->s[4] = s4, v->s[5] = s5, v->s[7] = s7;
    if (t->p[P_E7] > 0)
        phase_render_f(t, v, xb, n, m);
    else
        phase_plain(t, v, xb, n, m);
    for (i = 0; i < n; i++) {
        k = (int32_t)i + 1;
        out[i] += xa[i] + (xb[i] - xa[i]) * k / (int32_t)n;
    }
}

static void phase_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    if ((pe_moved(t, P_E2) | pe_moved(t, P_E3) | pe_moved(t, P_E4) | pe_moved(t, P_E6) | pe_moved(t, P_E7) |
         (m->cut0 != m->cutoff) | (m->shp0 != m->shape)) && m->amp0 &&
        (t->p[P_E7] > 0) == (pe_was(t, P_E7) > 0) && (t->p[P_E7] > 0) == (v->s[4] != PD_UNFOLDED))
        phase_move(t, v, out, n, m);
    else if (t->p[P_E7] > 0) {
        if (v->s[4] == PD_UNFOLDED)
            phase_xfade(t, v, out, n, m, 1);
        else
            phase_render_f(t, v, out, n, m);
    } else if (v->s[4] != PD_UNFOLDED) {
        phase_xfade(t, v, out, n, m, 0);
    } else {
        phase_plain(t, v, out, n, m);
    }
}

static const preset_t PHASE_PRESETS[] = {
    /* name, {WAVE, WAVE2, DCW, ENV, DTN, LINE, SUB, FOLD}, {A D S R}, fenv, mono */
    {"PD BASS", {5, 0, 36, 70, 0, 0, 72, 0}, {0, 64, 64, 22}, 0, 1, FX(5, 0, 0, 4), XP(P_GLIDE + 1, 36, P_TRANS + 1, -24)},
    {"SOFT KEYS", {3, 0, 40, 70, 0, 0, 0, 0}, {0, 80, 20, 50}, 0, 0, FX(0, 35, 14, 28)},
    {"PD STRING", {0, 4, 50, 40, 12, 0, 0, 0}, {50, 90, 105, 75}, 0, 0, FX(0, 50, 20, 55)},
    {"RESO PLUCK", {5, 0, 60, 60, 0, 0, 0, 0}, {0, 70, 30, 60}, 0, 0, FX(0, 0, 30, 30)},
    {"PD BRASS", {0, 0, 30, 90, 0, 0, 0, 0}, {8, 70, 90, 40}, 0, 0, FX(0, 20, 14, 26)},
    /* SLOOP 2.5 */
    {"PD LEAD", {0, 0, 70, 60, 6, 0, 0, 0}, {2, 70, 110, 30}, 0, 1, FX(0, 10, 25, 25), XP(P_GLIDE + 1, 30)},
    {"PD PAD", {1, 4, 45, 30, 14, 0, 0, 0}, {70, 90, 115, 85}, 0, 0, FX(0, 50, 20, 60)},
    {"PD RESO", {6, 0, 80, 90, 0, 0, 0, 0}, {0, 70, 60, 40}, 0, 0, FX(0, 10, 25, 30)},
    /* LIVEnPERF 0.6: FOLD */
    {"FOLD BASS", {3, 0, 30, 40, 0, 0, 40, 50}, {0, 70, 80, 25}, 0, 1, FX(0, 0, 0, 4), XP(P_TRANS + 1, -12)},
    {"FOLD LEAD", {0, 0, 50, 60, 6, 0, 0, 80}, {2, 70, 110, 30}, 0, 1, FX(0, 10, 25, 25), XP(P_GLIDE + 1, 30)},
    {"INIT", {0, 0, 60, 64, 0, 0, 0, 0}, {0, 64, 127, 16}, 0, 0, FX(0, 0, 0, 0)},   /* (LIVEnPERF 1.1, Jim: INIT, the engine as it starts) */
};

/* (after Clipper 1.2) UNISON (voice.c unison_spread): line 1, line 2 (DTN cents up) and the sub (an octave
 * down) moved by r (Q32) of a turn of the note, each by its share (lines 2 and the sub from 0 at each note) */
static void phase_spread(track_t *t, voice_t *v, uint32_t r)
{
    v->ph[0] += r;
    v->ph[1] += uni_turns(r, v->pitch16, t->p[P_E4] * 16 / 100);
    v->ph[2] += r >> 1;
}

static const engine_t ENG_PHASE = {
    "PHASE", {"PHS", "LINE"},
    {
        {"WAVE", F_ENUM, 0, 7, 0, N_PD_WAVE, 0},
        {"WAVE2", F_ENUM, 0, 8, 0, N_PD_WAVE2, 0},
        {"DCW", F_PCT, 0, 127, 60, 0, 0},
        {"ENV", F_PCT, 0, 127, 64, 0, 0},
        {"DTN", F_INT, 0, 127, 0, 0, "ct"},
        {"LINE", F_ENUM, 0, 1, 0, N_PD_LINE, 0},
        {"SUB", F_PCT, 0, 127, 0, 0, 0},
        {"FOLD", F_PCT, 0, 127, 0, 0, 0},       /* 0 = off (LIVEnPERF 0.6, Felucca-Engines) */
    },
    PHASE_PRESETS, sizeof(PHASE_PRESETS) / sizeof(PHASE_PRESETS[0]), 0, phase_note_on, phase_render,
    0x05DF, {P_E2, P_E3, P_E4, P_REL},
};
