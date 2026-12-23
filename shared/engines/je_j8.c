/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Stephane Schmitz (Mini-Ju08 / jupiter8_esp32: the voice engine this is a port of)
 * Copyright (C) 2026 Jimmhy Araya (LIVEnPERF Yei Edition: the port to Felucca's engine_t) */
/* J-8's voice (shared: see README.md; from the J Edition's eng_ju8.c). An eight-voice polysynth of 1981 in fixed point:
 * two VCOs with hard sync and cross modulation, a high-pass filter, a 12 / 24 dB low-pass filter of four OTA stages, two
 * envelopes and an LFO.
 *
 * A port of the voice of Mini-Ju08 (https://github.com/eldontyrellcorp/Mini-Ju08, GPL-3.0-only, by Stephane Schmitz:
 * firmware/src/ju_dsp.c, itself his fixed-point port of his jupiter8_esp32 for the FM-1). What is his, kept as he
 * wrote it: the oscillators (polyBLEP sawtooth, the pulse as two sawtooths so it carries no DC, the triangle, the
 * shaped sine, noise), the hard sync with its one-sample-late correction, the exponential cross modulation, the
 * mixer, the one-pole TPT high-pass, the filter (four TPT integrators, each through an OTA's tanh, the feedback
 * solved with no delay, 1 + 0.35 k of passband back, the 12 dB tap after the second stage), the resonance and depth
 * curves, the pulse width's three modes, the voices' tolerances and slow drift, every per-block value ramped sample by
 * sample, and the formats of the signal (audio and filter state Q24, phases a turn = 2^32, octaves Q16).
 *
 * What the host does in place of his (voice.c, as for every synth): the key assigner (POLY, MONO, LEGATO,
 * UNISON with DETUNE: his SOLO / UNISON / POLY), glide (his portamento), the bender and TUNE, velocity, the LFO
 * (RATE and DELAY are Felucca's tables, the same laws as his: 0.05 .. 40 Hz, a linear fade; its waves SIN TRI SAW SQR
 * S&H), ENV-2 (the track's ADSR, the four faders: Felucca's times, 1 ms .. 10 s as his decay and release; its attack
 * given his RC curve by ju8_amp), the VCA and its LFO (LFO > AMP), the level (LEVEL). Not ported: his arpeggiator,
 * sequencer, effects (the host has its own), the two parts (Dual / Split), the envelopes' key follow, POLY-2.
 * Changed for the J Edition (2026-12-22, Jimmhy Araya): the parameters run 0..127 (his 0..255: the same curves, computed
 * here instead of read from 256 value tables); VCO-2's pitch is an interval in semitones against VCO-1 (-24 .. +24:
 * his RANGE's octaves and every interval between) and VCO-1's RANGE is the track's (P_TRANS, the RANGE pad); the mod
 * wheel is a vibrato of +-50 cents at 5.5 Hz as on the other synths (his: 6 Hz, its depth a global); the VCF's
 * KEY FOLLOW goes by the key, whatever RANGE says. And the sample loop's arithmetic, for this
 * CPU (the same filter, the same curves): the OTA's drive (0.5625) is folded into the tanh table, kept as what the
 * tanh takes off (32-bit interpolation, a small signal untouched); the feedback's three factors are two, computed once
 * a block; every product is the high word of a 32 x 32 multiply (coefficients Q31 / Q30); a VCO the mixer has shut and
 * the feedback's sum at RES 0 are not computed. (Shared, 2026-12-23: the VCOs, the HPF and the VCF each in
 * their own loop, the HPF left out at 0 with nothing for it to do: an eighth less, the same sound.) A voice costs about what JUNO's heaviest does
 * (the J Edition's tests), so the eight of the original fit. The knobs are smoothed (ju8_block) and the SLOPE switch
 * crosses its two taps over 3 ms: nothing clicks on a sounding note.
 *
 * JE_OLD_LAW 1 (the J Edition): its samples to the bit, for all it has saved: the HPF always on and the cross modulation's
 * exponential by a line between 64 points; there is one law, no mark. 0: neither (inaudible, and lighter). Both need the
 * host's FM6_EXP2 (felucca_tables.h).
 *
 * What the host defines before the include: JU8_MEM(t), the part's memory (ju8_part_t: zeroed when the engine takes it),
 * and where each value lives in t->p:
 *   J8_WAV1  VCO-1: TRI SAW PLS SQR              J8_WAV2  VCO-2: SIN SAW PLS NOIS
 *   J8_TUN2  VCO-2 against VCO-1, -24..24 st      J8_FINE  .. and cents, -50..50
 *   J8_CUT   the VCF's cutoff, 16 Hz .. 20 kHz    J8_RES   its resonance
 *   J8_MIX   VCO-1 .. VCO-2                       J8_XMOD  cross modulation (VCO-2 bends VCO-1's pitch)
 *   J8_E1A J8_E1D J8_E1S J8_E1R  ENV-1 (Felucca's times, as the track's ADSR)
 *   J8_FKEY  VCF KEY FOLLOW: 127 = 1.2 octaves an octave
 *   J8_PWMD  PW MODE: 0 LFO, 1 MAN, 2 ENV-1       J8_PW    PULSE WIDTH: 50 % .. 5 %
 *   J8_SLOPE VCF SLOPE: 0 12 dB, else 24 dB       J8_FENV  VCF ENV MOD: up to 9 octaves
 *   J8_HPF   0 = 6 Hz, then 16 Hz .. 3.2 kHz      J8_DEST  VCO MOD's destination: 0 both, 1 VCO-1, 2 VCO-2
 *   J8_V2MD  VCO-2: 0 normal, 1 SYNC (to VCO-1), 2 LOW FREQ (J8_TUN2 its rate, 0.25 .. 64 Hz)
 * (0..127 where no range is given) and, unless it gives them another way (the macros below):
 *   J8_VLFO  VCO MOD, LFO: up to 3 octaves (squared)     J8_VENV  VCO MOD, ENV-1: up to 5 octaves (squared)
 *   J8_FLFO  VCF LFO MOD: up to 4 octaves (squared)
 *   J8_FSEL  bit 0: the VCF follows ENV-1 (else ENV-2, the track's); bit 1: ENV-1 inverted
 * A value from anywhere (a default, a CC) is read safely: the switches by their low bits or modulo.
 *
 * State: ju8_part_t, under 1 KB. The voices' oscillators run free, as analog ones, and the filter keeps its states over
 * a retrigger. A note from silence sets VCO-2 against VCO-1 (ju8_phases): two nearly equal waves left to chance add up
 * one time and cancel the next (Square Lead: the same key up to 28 dB apart). */
#include "je_j8_tables.h"

#ifndef JU8_LFO_PIT                                 /* VCO MOD's two depths, +-127 (< 0: the other way) */
#define JU8_LFO_PIT(p) clamp((p)[J8_VLFO], 0, 127)
#endif
#ifndef JU8_ENV_PIT
#define JU8_ENV_PIT(p) clamp((p)[J8_VENV], 0, 127)
#endif
#ifndef JU8_FLFO_ON                                 /* 0: the host's own LFO > FLT (m->cutoff) is the only one */
#define JU8_FLFO_ON 1
#endif
#ifndef JU8_FSEL
#define JU8_FSEL(p) ((uint32_t)(p)[J8_FSEL])
#endif
#ifndef JU8_PIT_OFF                                 /* octaves (Q16) of the host's own pitch modulation to leave out */
#define JU8_PIT_OFF(t, v, lfo) 0
#endif
#ifndef JU8_SHAPE                                   /* what moves PW besides its MODE: 64 << 8 = nothing */
#define JU8_SHAPE(t, m, lfo) (m)->shape
#endif
#ifndef JU8_WHEEL                                   /* 1: t->mw, the mod wheel, is the engine's vibrato (else the host's) */
#define JU8_WHEEL 0
#endif

#define JU8_ONE24 (1 << 24)
#define JU8_MAXINC 1932735283u                      /* 0.45 x 2^32 */
#define JU8_VCA 375                                 /* the output: voice (Q24) x vca >> 32, vca = amp (Q15) x this: a voice
                                                     * at 0.5 (a sawtooth through the open filter) peaks at VOICE_FS, as
                                                     * the other engines' */

typedef struct {                                    /* a voice */
    uint32_t ph1, ph2;
    int32_t nxt2, o2;                               /* VCO-2's output, one sample late (the sync's correction); its last */
    int32_t z[4], hpz;                              /* the filters' states, Q24 */
    int32_t g, a, b, hp;                            /* where the block before left the ramped values */
    int32_t tap, dtap;                              /* the output's tap, Q30: 0 the fourth stage (24 dB), 1.0 the second
                                                     * (12 dB); its step a sample while SLOPE crosses over */
    uint32_t inc1, inc2, pw;
    int32_t env1;                                   /* ENV-1, Q24 */
    int32_t drift1, drift2, driftc;                 /* cents, Q16 */
    uint32_t rng;                                   /* 0: the voice has never sounded (ju8_voice sets it up) */
    int16_t a0, l0, e2;                             /* ENV-2's attack: the level it started from (shaped, the ADSR's), its
                                                     * last value (ju8_amp), Q15 */
    uint8_t st1, fresh;                             /* ENV-1's stage: 0 attack, 1 decay / sustain, 2 release */
    uint8_t hpon;                                   /* the HPF runs (since its note's start, or since it was needed) */
} ju8_voice_t;
typedef struct {                                    /* a part */
    ju8_voice_t v[NVOICE];
    union {
        int32_t k[8];                               /* the knobs, smoothed (ju8_block) */
        struct {
            int32_t cut, hpf, mix, xm, pw;          /* Q16 (cut, hpf: the value << 16) */
            int32_t res;                            /* Q24 */
            int32_t fenv, flfo;                     /* the VCF's ENV MOD and LFO MOD, Q16 */
        };
    };
    int32_t lfo;                                    /* the track's LFO this block, Q15 */
#if JU8_WHEEL
    int32_t wheel;                                  /* the mod wheel's vibrato, octaves Q16 */
    uint32_t wph;
#endif
    uint8_t init;
} ju8_part_t;
#define JU8_PART(t) ((ju8_part_t *)JU8_MEM(t))

static const char *const N_JU8_W1[] = {"TRI", "SAW", "PLS", "SQR"};
static const char *const N_JU8_W2[] = {"SIN", "SAW", "PLS", "NOIS"};
enum { J8W_TRI, J8W_SAW, J8W_PULSE, J8W_SINE, J8W_NOISE };
static const uint8_t JU8_W1[4] = {J8W_TRI, J8W_SAW, J8W_PULSE, J8W_PULSE}, JU8_W2[4] = {J8W_SINE, J8W_SAW, J8W_PULSE, J8W_NOISE};
#define JU8_C(x) ((int32_t)((x) * 65536.0))
/* the voices' tolerances (tenths of a cent): VCO-1, VCO-2, the cutoff; JU8_TOL: in cents, Q16 */
static const int8_t JU8_TP1[8] = {6, -11, 3, 14, -5, 9, -13, 2}, JU8_TP2[8] = {-8, 5, 12, -2, 10, -14, 4, -6};
static const int8_t JU8_TC[8] = {40, -70, 20, 90, -50, 60, -90, 10};
#define JU8_TOL(x) ((x) * 65536 / 10)

/* ------------------------------------------------------------------ maths */
static inline int32_t ju8_mulq(int32_t a, int32_t b, int sh) { return (int32_t)(((int64_t)a * b) >> sh); }
/* (a b) >> 32: the product's high word, the cheap one on a 32-bit CPU (the sample loop's products are all this) */
static inline int32_t ju8_mulh(int32_t a, int32_t b) { return (int32_t)(((int64_t)a * b) >> 32); }
static inline int32_t ju8_rand24(uint32_t *s)       /* +-1.0, Q24 */
{
    uint32_t x = *s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x;
    return (int32_t)x >> 7;
}
/* the OTA stage: tanh(0.5625 d) / 0.5625, Q24 in and out: d less what JU8_SATF holds (linear between its points,
 * which are under 2^19 apart: 32 bits) */
static inline int32_t ju8_sat(int32_t d)
{
    uint32_t q = (uint32_t)d + (8u << 24), i;
    int32_t a;
    if (q >= 16u << 24)                             /* past +-8 */
        return d < 0 ? -JU8_SAT_LIM : JU8_SAT_LIM;
    i = q >> 19;
    a = JU8_SATF[i];
    return d - a - (((JU8_SATF[i + 1u] - a) * (int32_t)((q >> 7) & 4095u)) >> 12);
}
/* 2^(x / 2^16), x in 0..65535: 1.0 = 2^30 (the hosts' table of 1024 steps, FM6_EXP2, holds it less 1.0) */
#define JU8_2X(k) ((1u << 30) + FM6_EXP2[k])
/* inc x 2^x, x in octaves Q16 (cross modulation: under +-8), at most JU8_MAXINC */
static inline __attribute__((always_inline)) uint32_t ju8_inc_mul(uint32_t inc, int32_t x)
{
#if JE_OLD_LAW                                      /* (the J Edition's to the bit: 64 points, a line between them) */
    int32_t n = x >> 16;
    uint32_t i = ((uint32_t)x >> 6) & 1008u, a = (JU8_2X(i) + 8192u) >> 14;
    uint32_t v = a + ((((JU8_2X(i + 16u) + 8192u) >> 14) - a) * ((uint32_t)x & 1023u) >> 10);
    uint64_t w = ((uint64_t)inc * (n >= 0 ? v << n : v >> -n)) >> 16;
    return w > JU8_MAXINC ? JU8_MAXINC : (uint32_t)w;
#else                                               /* the nearest of its 1024 points: within 0.3 cents */
    int32_t n;
    uint32_t v;
    x += 32;
    n = (x >> 16) + 1;
    v = (uint32_t)(((uint64_t)inc * (JU8_2X(((uint32_t)x >> 6) & 1023u) << 1)) >> 32);              /* (half of it) */
    if (n <= 0)
        return v >> -n;
    return v > JU8_MAXINC >> n ? JU8_MAXINC : v << n;
#endif
}
/* the phase increment of 440 Hz x 2^o (o octaves Q16): 64 points an octave, a line between them */
static uint32_t ju8_inc64(uint32_t i) { return ((uint32_t)(((uint64_t)JU8_2X(i * 16u) * 1371273005u) >> 34) + 1u) >> 1; }
static uint32_t ju8_inc(int32_t o)
{
    int32_t n = o >> 16;
    uint32_t fr = (uint32_t)o & 0xFFFFu, i = fr >> 10, a = ju8_inc64(i), v = a + (((ju8_inc64(i + 1u) - a) * (fr & 1023u)) >> 10);
    if (n > 5)
        return JU8_MAXINC;
    if (n >= 0) {
        uint64_t w = (uint64_t)v << n;
        return w > JU8_MAXINC ? JU8_MAXINC : (uint32_t)w;
    }
    v = n <= -31 ? 0u : v >> -n;
    return v < 1u ? 1u : v;
}
/* g = T / (1 + T), T = tan(pi fc / FS), for log2(fc) in Q16: a one-pole's coefficient, Q30 */
static inline int32_t ju8_g_of(int32_t lg)
{
    int32_t x = lg - (JU8_G_L0 << 16);
    uint32_t i, a;
    if (x < 0)
        x = 0;
    if (x > (JU8_G_N - 2) * 4096)
        x = (JU8_G_N - 2) * 4096;
    i = (uint32_t)x >> 12;
    a = JU8_G[i];
    return (int32_t)(a + (uint32_t)(((int64_t)((int32_t)JU8_G[i + 1u] - (int32_t)a) * (int32_t)((uint32_t)x & 4095u)) >> 12));
}

/* ------------------------------------------------------------- oscillators */
/* the polyBLEP residual of a unit step around a wrap of the phase (Q24: -1..0 after the wrap, 0..1 before it) */
static inline int32_t ju8_blep(uint32_t ph, uint32_t inc)
{
    uint32_t d;
    int32_t x;
    if (ph + inc >= inc + inc)                      /* not within a sample of the wrap (inc is at most 0.45 of a turn) */
        return 0;
    d = inc >> 15;
    if (!d)
        return 0;
    if (ph < inc) {
        x = (int32_t)(ph / d);                      /* t, Q15 (past 1.0 only for a VCO below ~1 Hz) */
        if (x > 32767)
            x = 32767;
        return (x + x - ((x * x) >> 15) - 32768) * 512;
    }
    x = -(int32_t)((0xFFFFFFFFu - ph) / d);
    if (x < -32767)
        x = -32767;
    return (((x * x) >> 15) + x + x + 32768) * 512;
}
static inline int32_t ju8_saw(uint32_t ph, uint32_t inc) { return (int32_t)(ph >> 7) - JU8_ONE24 - ju8_blep(ph, inc); }
static inline int32_t ju8_saw_plain(uint32_t ph) { return (int32_t)(ph >> 7) - JU8_ONE24; }
static inline int32_t ju8_tri(uint32_t ph)          /* +1 at 0, -1 at the half turn */
{
    int32_t p = (int32_t)(ph >> 8) - (1 << 23);
    return (p < 0 ? -p : p) * 4 - JU8_ONE24;
}
static inline int32_t ju8_sine(uint32_t ph)         /* the analog-style sine: t (1.5 - 0.5 t^2) */
{
    int32_t t = ju8_tri(ph), t2 = ju8_mulh(t * 16, t * 16);
    return ju8_mulh(t * 4, ((3 << 24) - t2) * 32);
}
/* a VCO's sample, its steps band-limited: in the sample loop (inlined there, twice) */
static inline __attribute__((always_inline)) int32_t ju8_wave(int w, uint32_t ph, uint32_t inc, uint32_t pw)
{
    switch (w) {
    case J8W_TRI:
        return ju8_tri(ph);
    case J8W_SAW:
        return ju8_saw(ph, inc);
    case J8W_PULSE:                                 /* high for the first pw of the cycle */
        return ju8_saw(ph - pw, inc) - ju8_saw(ph, inc);
    default:
        return ju8_sine(ph);
    }
}
/* the same with its steps as they are: around a sync, whose own step the loop corrects (once a cycle of VCO-1) */
static __attribute__((noinline)) int32_t ju8_wave_raw(int w, uint32_t ph, uint32_t pw)
{
    switch (w) {
    case J8W_TRI:
        return ju8_tri(ph);
    case J8W_SAW:
        return ju8_saw_plain(ph);
    case J8W_PULSE:
        return ju8_saw_plain(ph - pw) - ju8_saw_plain(ph);
    default:
        return ju8_sine(ph);
    }
}

/* a VCO by itself (no cross modulation, no sync): n samples added to x at the mixer's gain (Q30), a loop a wave; its phase
 * kept; -> its last sample. pw: the pulse's (dp: a sample's step) */
static inline __attribute__((always_inline)) int32_t ju8_osc_loop(int w, uint32_t *php, uint32_t inc, uint32_t di, uint32_t pw, uint32_t dp,
                                                                  int32_t g, int32_t *x, uint32_t n)
{
    uint32_t ph = *php;
    int32_t y = 0, *e = x + n;
    while (x < e) {
        inc += di, ph += inc;
        if (w == J8W_PULSE)
            pw += dp;
        y = ju8_wave(w, ph, inc, pw);
        *x++ += ju8_mulh(y * 4, g);
    }
    *php = ph;
    return y;
}
static __attribute__((noinline)) int32_t ju8_osc(int w, uint32_t *ph, uint32_t inc, uint32_t di, uint32_t pw, uint32_t dp, int32_t g,
                                                 int32_t *x, uint32_t n)
{
    switch (w) {
    case J8W_TRI:
        return ju8_osc_loop(J8W_TRI, ph, inc, di, 0, 0, g, x, n);
    case J8W_SAW:
        return ju8_osc_loop(J8W_SAW, ph, inc, di, 0, 0, g, x, n);
    case J8W_PULSE:
        return ju8_osc_loop(J8W_PULSE, ph, inc, di, pw, dp, g, x, n);
    default:
        return ju8_osc_loop(J8W_SINE, ph, inc, di, 0, 0, g, x, n);
    }
}

/* VCO-1 bent by VCO-2's samples (y, one late): n samples to x, both at the mixer's gains; -> its phase */
static inline __attribute__((always_inline)) uint32_t ju8_xosc(int w, uint32_t ph, uint32_t inc, int32_t di, uint32_t pw, uint32_t dp,
                                                               int32_t xm, int32_t g, int32_t g2, const int32_t *y, int32_t *x, uint32_t n)
{
    int32_t *e = x + n;
    while (x < e) {
        uint32_t incm;
        inc += (uint32_t)di, pw += dp;
        incm = ju8_inc_mul(inc, ju8_mulh(xm << 8, *y++));
        ph += incm;
        *x++ = ju8_mulh(ju8_wave(w, ph, incm, pw) * 4, g) + ju8_mulh(*y * 4, g2);
    }
    return ph;
}

/* the VCF, four OTA integrators in series with the feedback from the fourth, then the VCA: n samples of x into out */
static inline __attribute__((always_inline)) void ju8_vcf(ju8_voice_t *s, const int32_t *x, int32_t *out, uint32_t n, int32_t vca, int32_t dV,
                                                          int32_t dG, int32_t dA, int32_t dB, int resOn, int tapMode)
{
    int32_t G = s->g, a = s->a, b = s->b, z1 = s->z[0], z2 = s->z[1], z3 = s->z[2], z4 = s->z[3];
    uint32_t i;
    for (i = 0; i < n; i++) {
        int32_t u = x[i] >> 1, y, y2, vv;
        G += dG, vca += dV;
        if (resOn) {
            int32_t S = z4 + ju8_mulh(G, z3 + ju8_mulh(G, z2 + ju8_mulh(G, z1) * 2) * 2) * 2;
            a += dA, b += dB;
            u = ju8_mulh(u * 16, a) - ju8_mulh(S, b) * 8;
        }
        vv = ju8_mulh(G, ju8_sat(u - z1)) * 2 + 1;
        y = vv + z1;
        z1 = y + vv;
        vv = ju8_mulh(G, ju8_sat(y - z2)) * 2 + 1;
        y = vv + z2;
        z2 = y + vv;
        y2 = y;
        vv = ju8_mulh(G, ju8_sat(y - z3)) * 2 + 1;
        y = vv + z3;
        z3 = y + vv;
        vv = ju8_mulh(G, ju8_sat(y - z4)) * 2 + 1;
        y = vv + z4;
        z4 = y + vv;
        if (tapMode) {
            if (tapMode == 1) {
                y = y2;
            } else {
                s->tap += s->dtap;
                y += ju8_mulh(y2 - y, s->tap) * 4;
            }
        }
        out[i] += ju8_mulh(y, vca);
    }
    s->z[0] = z1, s->z[1] = z2, s->z[2] = z3, s->z[3] = z4;
    s->g = G, s->a = a, s->b = b;
}

/* ------------------------------------------------------------ the voices */
/* voice v's state; one that never sounded (the part's memory is zeroed when the engine takes it) gets its noise seed
 * and its oscillators' phases, apart from the others' (a chord does not start in phase) */
static ju8_voice_t *ju8_voice(track_t *t, const voice_t *v)
{
    uint32_t i = (uint32_t)(v - t->v) % NVOICE;
    ju8_voice_t *s = &JU8_PART(t)->v[i];
    if (!s->rng) {
        s->rng = 0x9E3779B1u * (i + 1u) + 77u;
        s->ph1 = i * 588433530u;                    /* 0.137 of a turn */
        s->ph2 = i * 1249835483u;                   /* 0.291 */
        s->fresh = 1;
    }
    return s;
}

/* how far wave w's fundamental runs ahead of the triangle's (a turn = 2^32); pw: PW, for the pulse (its middle) */
static uint32_t ju8_lead(int w, int32_t pw)
{
    return w == J8W_SAW ? 1u << 30 : w == J8W_PULSE ? (uint32_t)(pw * 7608500) - (1u << 30) : 0u;
}
/* the oscillators of a note from silence: VCO-2's fundamental 1/8 .. 1/5 of a turn from VCO-1's, each voice its own
 * (never opposite, nor together), on the side its detune comes from: they pass each other first and cancel late. In
 * UNISON VCO-1 by the voice too, i^2 / 16 of a turn: the eight's sum stays level while DETUNE turns them. (LOW FREQ:
 * VCO-2 is an LFO, it runs on) */
static void ju8_phases(const track_t *t, ju8_voice_t *s, uint32_t vi)
{
    const int16_t *p = t->p;
    const uint32_t w1 = (uint32_t)p[J8_WAV1] & 3u, w2 = (uint32_t)p[J8_WAV2] & 3u, d = (1u << 29) + vi * 50000000u;
    const int32_t pw = clamp(p[J8_PW], 0, 127);
    if (p[P_VOICE] == V_UNISON)
        s->ph1 = (vi * vi & 15u) << 28;
    if ((uint32_t)p[J8_V2MD] % 3u != 2u)
        s->ph2 = s->ph1 + ju8_lead(JU8_W1[w1], w1 == 3u ? 0 : pw) - ju8_lead(JU8_W2[w2], pw) +
                 (p[J8_FINE] * 10 + JU8_TP2[vi] > JU8_TP1[vi] ? 0u - d : d);
}

static void ju8_note_on(track_t *t, voice_t *v)
{
    ju8_voice_t *s = ju8_voice(t, v);
    s->st1 = 0;                                     /* ENV-1: its attack, from where it is */
    if (!v->env && !v->env_out) {                   /* a voice starting from silence */
        uint32_t i, any = 0;
        for (i = 0; i < NVOICE; i++)
            any |= &t->v[i] != v && t->v[i].active;
        if (!any)
            JU8_PART(t)->init = 0;                  /* the first of a phrase: the knobs as they are (ju8_block) */
        ju8_phases(t, s, (uint32_t)(v - t->v) & 7u);
        s->env1 = 0;
        s->z[0] = s->z[1] = s->z[2] = s->z[3] = s->hpz = 0;
        s->nxt2 = 0;
        s->fresh = 1;
        s->e2 = 0;
    }
    s->l0 = (int16_t)clamp(v->env >> 9, 0, 32767);  /* ENV-2's attack goes on from here (ju8_amp) */
    s->a0 = s->e2;
}

/* ENV-2 is the track's ADSR; its attack, a straight line there, takes the RC's curve here (towards 1.25, stopped at
 * 1.0: JU8_ATK), from the level the attack started at, so a retrigger of a sounding voice goes on without a step */
static int32_t ju8_amp(track_t *t, voice_t *v, int32_t adsr)
{
    ju8_voice_t *s = ju8_voice(t, v);
    if (v->stage == 1u) {
        int32_t l0 = s->l0, a0 = s->a0, span = 32767 - l0;
        if (span > 0 && adsr > l0) {
            int32_t pq = clamp(((adsr - l0) << 15) / span, 0, 32767), i = pq >> 10;
            adsr = a0 + (((32767 - a0) * (JU8_ATK[i] + (((JU8_ATK[i + 1] - JU8_ATK[i]) * (pq & 1023)) >> 10))) >> 15);
        } else {
            adsr = a0;
        }
    }
    s->e2 = (int16_t)clamp(adsr, 0, 32767);
    return adsr;
}

/* ENV-1, one step a block: an RC's attack towards 1.25 stopped at 1.0, then exponential segments (the original's
 * shapes), at Felucca's times (ENV_LIN, ENV_EXP: ATK the time to 1.0, DEC and REL to 1 % of the way, as the
 * original's and as the track's ADSR beside it) */
static int32_t ju8_env1(ju8_voice_t *s, const int16_t *p, int gate)
{
    int32_t e = s->env1;
    if (!gate)
        s->st1 = 2;
    if (s->st1 == 0) {
        /* tau = 0.62133 T: the coefficient 1 - exp(-x), x = 1.6094 x the linear step (Q24; 32-bit divides only:
         * the firmware has no 64-bit division) */
        uint32_t x = (uint32_t)(((uint64_t)ENV_LIN[p[J8_E1A] & 127] * 26369u) >> 14), x2, x3, x4;
        int32_t k;
        if (x > 3u << 23)
            x = 3u << 23;
        x2 = (uint32_t)(((uint64_t)x * x) >> 24);
        x3 = (uint32_t)(((uint64_t)x2 * x) >> 24);
        x4 = (uint32_t)(((uint64_t)x3 * x) >> 24);
        k = (int32_t)(x - x2 / 2u + x3 / 6u - x4 / 24u);
        e += ju8_mulq(5 * (JU8_ONE24 / 4) - e, k, 24);
        if (e >= JU8_ONE24) {
            e = JU8_ONE24;
            s->st1 = 1;
        }
    } else if (s->st1 == 1) {
        int32_t sus = p[J8_E1S] >= 127 ? JU8_ONE24 : clamp(p[J8_E1S], 0, 127) << 17;
        e += mulq16(sus - e, ENV_EXP[p[J8_E1D] & 127]);
    } else {
        e -= mulq16(e, ENV_EXP[p[J8_E1R] & 127]);
    }
    return s->env1 = e;
}

/* the part's work, once a block before its voices: the LFO's value, the mod wheel's vibrato, the knobs smoothed
 * (5 / 64 of the way a block, about 8 ms: a CC's jump of the cutoff at a high resonance sweeps instead of ringing) */
static void ju8_block(track_t *t)
{
    ju8_part_t *P = JU8_PART(t);
    const int16_t *p = t->p;
    int32_t r = clamp(p[J8_RES], 0, 127), x = clamp(p[J8_XMOD], 0, 127), mx = clamp(p[J8_MIX], 0, 127);
    int32_t cut = clamp(p[J8_CUT], 0, 127) << 16, hpf = clamp(p[J8_HPF], 0, 127) << 16;
    int32_t res = r * (178011 + 2603 * r);          /* k = 3.85 x (0.35 + 0.65 x), Q24 */
    int32_t mix = mx >= 127 ? 65536 : mx * 516, xm = (x * x * 3641) >> 8;   /* 3.5 x^2 octaves, Q16 */
    int32_t pw = clamp(p[J8_PW], 0, 127) * 516;
    int32_t fenv = clamp(p[J8_FENV], 0, 127) << 16;
#if JU8_FLFO_ON
    int32_t flfo = clamp(p[J8_FLFO], 0, 127) << 16;
#endif
    P->lfo = mulq15(t->lfo_val, t->lfo_fade);
#if JU8_WHEEL
    P->wph += (uint32_t)(5.5 * 4294967296.0 / FS) * CTL;
    P->wheel = t->mw ? (osc_sine(P->wph) * (int32_t)t->mw * 43) >> 16 : 0;   /* +-50 cents at 127 */
#endif
    {
        const int32_t tg[] = {cut, hpf, mix, xm, pw, res, fenv,
#if JU8_FLFO_ON
                              flfo,
#endif
        };
        uint32_t i;
        for (i = 0; i < sizeof tg / sizeof tg[0]; i++) {
            int32_t d = tg[i] - P->k[i];
            P->k[i] += !P->init ? d : d > 0 ? (d * 5 + 63) >> 6 : (d * 5) >> 6;                      /* (gets there) */
        }
        P->init = 1;
    }
}

#define JU8_CENTS_OCT(cq) ((int32_t)(((int64_t)(cq) * 3495) >> 22))   /* cents Q16 -> octaves Q16 */
static void ju8_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    ju8_part_t *P = JU8_PART(t);
    ju8_voice_t *s = ju8_voice(t, v);
    const uint32_t vi = (uint32_t)(v - t->v) & 7u;
    const int32_t lfo = P->lfo;                     /* Q15 */
    const uint32_t dest = (uint32_t)p[J8_DEST] % 3u, v2md = (uint32_t)p[J8_V2MD] % 3u, fsel = JU8_FSEL(p);
    int32_t e1, base, o1, o2, lfoO, envO, m1, m2, lg, g30, gNew, kq, aNew, bNew, hpNew, pwv, tapNew;
    const int32_t tapTo = p[J8_SLOPE] ? 0 : 1 << 30;
    uint32_t inc1, inc2, pwNew, i;

    /* ENV-1 (Q15 from here, signed by its polarity) */
    e1 = ju8_env1(s, p, v->gate) >> 9;
    if (fsel & 2u)
        e1 = -e1;

    /* the slow pitch drift: a random walk with a leak, in cents (Q16) */
    s->drift1 += (ju8_rand24(&s->rng) >> 8) * 1966 / 65536 - ju8_mulq(s->drift1, 39, 16);      /* 0.03 */
    s->drift2 += (ju8_rand24(&s->rng) >> 8) * 1966 / 65536 - ju8_mulq(s->drift2, 39, 16);
    s->driftc += (ju8_rand24(&s->rng) >> 8) * 3277 / 65536 - ju8_mulq(s->driftc, 39, 16);      /* 0.05 */

    /* the pitch, in octaves from A4 (Q16): the host's (the key, glide, bend, TUNE, UNISON's detune), then VCO MOD */
    base = (((m->pitch16 - 69 * 16) * 21845 + 32) >> 6) + m->fine * 23 - JU8_PIT_OFF(t, v, lfo);
    {
        int32_t dl = JU8_LFO_PIT(p), de = JU8_ENV_PIT(p);
        lfoO = (lfo * ((dl * (dl < 0 ? -dl : dl) * 3121) >> 11)) >> 12;                /* 3 x^2 octaves */
        envO = (e1 * ((de * (de < 0 ? -de : de) * 5201) >> 12)) >> 11;                 /* 5 x^2 */
#if JU8_WHEEL
        lfoO += P->wheel;
#endif
    }
    m1 = dest == 2u ? 0 : lfoO + envO;
    m2 = dest == 1u ? 0 : lfoO + envO;
    o1 = base + m1 + JU8_CENTS_OCT(JU8_TOL(JU8_TP1[vi]) + s->drift1);
    {
        int32_t semi = clamp(p[J8_TUN2], -24, 24), fine = (clamp(p[J8_FINE], -50, 50) * 3495) >> 6;
        if (v2md == 2u)                             /* LOW FREQ: a fixed rate, whatever the key */
            o2 = JU8_C(-10.7814) + (semi + 24) * 10923 + fine * 4 + m2;
        else
            o2 = base + (semi * 65536) / 12 + fine + m2 + JU8_CENTS_OCT(JU8_TOL(JU8_TP2[vi]) + s->drift2);
    }
    inc1 = ju8_inc(o1);
    inc2 = ju8_inc(o2);

    /* the VCF's cutoff: log2(fc) = 4 + 10.2877 CUT / 127 + the modulation (Q16 octaves) */
    {
        int32_t env4f = fsel & 1u ? e1 : m->envq15;
        int32_t de = ju8_mulq(P->fenv, 4644, 16);                                        /* 9 x octaves */
        lg = (4 << 16) + ju8_mulq(P->cut, 5309, 16) + ((env4f * (de >> 5)) >> 10) +
             /* KEY FOLLOW, 1.2 KEY / 127 octaves an octave from C4: by the key (RANGE, P_TRANS, moves the VCOs alone) */
             ju8_mulq(((je_key16(t, v) - p[P_TRANS] * 16 - 60 * 16) * 21845) >> 6, clamp(p[J8_FKEY], 0, 127) * 619, 16) +
             ((m->cutoff * 5309) >> 8) +            /* the host's: ENV > FLT, LFO > FLT, the accent, the matrix */
             JU8_CENTS_OCT(JU8_TOL(JU8_TC[vi]) + s->driftc);
#if JU8_FLFO_ON
        de = P->flfo >> 8;
        lg += (lfo * ju8_mulq(de * de, 4161, 27)) >> 12;                                 /* 4 x^2 */
#endif
    }
    g30 = ju8_g_of(lg);
    gNew = g30 << 1;                                /* Q31 (under 0.89) */
    /* the resonance, k (Q24): the loop's feedback solved with no delay for the four stages taken as linear,
     * u = (x (1 + 0.35 k) - k (1 - g) S) / (1 + k g^4), S the stages' states summed (the loop below). The two
     * factors, once a block: a = (1 + 0.35 k) / (1 + k g^4), Q28 (under 2.35); b = k (1 - g) / (1 + k g^4), Q29
     * (under 3.85) */
    kq = P->res;
    aNew = 1 << 28, bNew = 0;
    if (kq > 0) {
        int32_t g2 = ju8_mulq(g30, g30, 30), g4 = ju8_mulq(g2, g2, 30);
        int32_t inv = (int32_t)(((1u << 31) / (uint32_t)((JU8_ONE24 + ju8_mulq(kq, g4, 30)) >> 9)) << 14);   /* Q30 */
        aNew = ju8_mulq(JU8_ONE24 + ju8_mulq(kq, 358, 10), inv, 26);
        bNew = ju8_mulq(ju8_mulq(kq, inv, 30), (1 << 30) - g30, 25);
    }

    /* the HPF: one pole, no resonance. 6 Hz at 0, then 16 Hz x 2^(7.6439 HPF / 127) (Q31) */
    hpNew = (P->hpf < (1 << 15) ? ju8_g_of(JU8_C(2.585)) : ju8_g_of((4 << 16) + ju8_mulq(P->hpf, 3944, 16))) << 1;

    /* the pulse width: the high part, a share of the cycle (0.5 - 0.45 PW x its mode's source); the track's SHP
     * (the matrix, LFO > SHP) moves it too */
    pwv = ju8_mulq(P->pw, 29491, 16);               /* Q16 */
    switch ((uint32_t)p[J8_PWMD] % 3u) {
    case 0:
        pwv = ju8_mulq(pwv, 32768 + lfo, 16);
        break;
    case 2:
        pwv = ju8_mulq(pwv, clamp(s->env1 >> 8, 0, 65536), 16);
        break;
    default:
        break;
    }
    pwNew = (uint32_t)clamp(32768 - pwv - (((JU8_SHAPE(t, m, lfo) - (64 << 8)) * 29) >> 4), 3277, 62259) << 16;

    if (s->fresh) {                                 /* a voice starting from silence: no ramp from old values */
        s->fresh = 0, s->hpon = 0;
        s->inc1 = inc1, s->inc2 = inc2, s->g = gNew, s->a = aNew, s->b = bNew, s->hp = hpNew, s->pw = pwNew;
        s->tap = tapTo;
    }
    /* the SLOPE switch on a sounding voice: the two taps cross over four blocks (3 ms), not in one sample (a click) */
    tapNew = s->tap + clamp(tapTo - s->tap, -(1 << 28), 1 << 28);
    {
        const int w1 = JU8_W1[(uint32_t)p[J8_WAV1] & 3u], w2 = JU8_W2[(uint32_t)p[J8_WAV2] & 3u];
        const uint32_t pw1 = ((uint32_t)p[J8_WAV1] & 3u) == 3u ? 0x80000000u : 0u;    /* SQR: a width of its own */
        const int32_t xm = P->xm, mix2 = clamp(P->mix, 0, 65536) << 14, mix1 = (1 << 30) - mix2;   /* Q30 */
        const int xmOn = xm > 33, sync = v2md == 1u && w2 != J8W_NOISE && (mix2 > 0 || xmOn);
        const int32_t dI1 = ((int32_t)inc1 - (int32_t)s->inc1) >> 5, dI2 = ((int32_t)inc2 - (int32_t)s->inc2) >> 5;
        const uint32_t dP = (uint32_t)((int32_t)(pwNew - s->pw) >> 5);            /* unsigned: 50 % is 2^31 */
        int32_t xb[CTL + 1];                        /* the VCOs' sum, then the HPF's output */

        for (i = 0; i <= n; i++)
            xb[i] = 0;
        /* the VCOs. What a patch does not use is not computed: a VCO the mixer has shut (VCO-2 still bends VCO-1 with XMOD
         * on). With sync, both at once; else each in its own loop, which is most of what plays */
        if (sync) {
            int32_t i1 = (int32_t)s->inc1, i2 = (int32_t)s->inc2, o2Last = s->o2, nxt2 = s->nxt2;
            uint32_t pw = s->pw, ph1 = s->ph1, ph2 = s->ph2;
            for (i = 0; i < n; i++) {
                int32_t s1, s2;
                uint32_t incm, old;
                i1 += dI1, i2 += dI2, pw += dP;

                /* VCO-1, with cross modulation from VCO-2's last output */
                incm = (uint32_t)i1;
                if (xmOn)
                    incm = ju8_inc_mul(incm, ju8_mulh(xm << 8, o2Last));
                old = ph1;
                ph1 += incm;
                s1 = mix1 > 0 ? ju8_wave(w1, ph1, incm, pw1 ? pw1 : pw) : 0;

                /* VCO-2, hard-synced to VCO-1; its output is one sample late so the sync's step can be corrected */
                if (w2 == J8W_NOISE) {
                    s2 = ju8_mulq(ju8_rand24(&s->rng), 179, 8);                       /* 0.7 */
                    ph2 += (uint32_t)i2;
                } else if (sync && ph1 < old) {         /* VCO-1 wrapped */
                    uint32_t q = ph1, d = incm, sq15, ph2pre;
                    int32_t before, dd, thisb, nextb;
                    if (d == 0)
                        d = 1;
                    while (!(d & 0x80000000u)) {
                        d <<= 1;
                        q <<= 1;
                    }
                    sq15 = (q >> 1) / (d >> 16);        /* the time since the wrap, Q15 of a sample */
                    if (sq15 > 32768u)
                        sq15 = 32768u;
                    ph2pre = ph2 + (uint32_t)(((uint64_t)(uint32_t)i2 * (32768u - sq15)) >> 15);
                    before = ju8_wave_raw(w2, ph2pre, pw);
                    dd = ju8_wave_raw(w2, 0, pw) - before;
                    thisb = (int32_t)(((int64_t)sq15 * sq15) >> 16);                  /* 0.5 t^2, Q15 */
                    nextb = -(int32_t)(((int64_t)(32768 - sq15) * (32768 - sq15)) >> 16);
                    s2 = nxt2 + (int32_t)(((int64_t)dd * thisb) >> 15);
                    ph2 = (uint32_t)(((uint64_t)(uint32_t)i2 * sq15) >> 15);
                    nxt2 = ju8_wave_raw(w2, ph2, pw) + (int32_t)(((int64_t)dd * nextb) >> 15);
                } else {
                    ph2 += (uint32_t)i2;
                    s2 = nxt2;
                    nxt2 = ju8_wave(w2, ph2, (uint32_t)i2, pw);
                }
                o2Last = s2;

                xb[i] = ju8_mulh(s1 * 4, mix1) + ju8_mulh(s2 * 4, mix2);
            }
            s->ph1 = ph1, s->ph2 = ph2, s->nxt2 = nxt2, s->o2 = o2Last;
        } else if (xmOn) {                          /* VCO-2 first, then VCO-1 bent by it */
            int32_t yb[CTL + 2];                    /* VCO-2, from its sample before this block */
            const uint32_t pwA = pw1 ? pw1 : s->pw, dA = pw1 ? 0u : dP;
            for (i = 0; i < n; i++)
                yb[i + 2u] = 0;
            yb[0] = s->o2, yb[1] = s->nxt2;
            if (w2 == J8W_NOISE) {
                for (i = 1; i <= n; i++)
                    yb[i] = ju8_mulq(ju8_rand24(&s->rng), 179, 8);
                s->ph2 += s->inc2 * n;
            } else {
                ju8_osc(w2, &s->ph2, s->inc2, (uint32_t)dI2, s->pw, dP, 1 << 30, yb + 2, n);
            }
            if (w1 == J8W_TRI)                      /* (the bells: a loop of its own) */
                s->ph1 = ju8_xosc(J8W_TRI, s->ph1, s->inc1, dI1, 0, 0, xm, mix1, mix2, yb, xb, n);
            else
                s->ph1 = ju8_xosc(w1, s->ph1, s->inc1, dI1, pwA, dA, xm, mix1, mix2, yb, xb, n);
            s->o2 = yb[n];
            if (w2 != J8W_NOISE)
                s->nxt2 = yb[n + 1u];
        } else {
            const uint32_t tri = n * (n + 1u) / 2u;
            if (mix1 > 0)
                ju8_osc(w1, &s->ph1, s->inc1, (uint32_t)dI1, pw1 ? pw1 : s->pw, pw1 ? 0u : dP, mix1, xb, n);
            else
                s->ph1 += s->inc1 * n + (uint32_t)dI1 * tri;
            if (mix2 > 0 && w2 != J8W_NOISE) {      /* (a sample late, as where the sync corrects it) */
                xb[0] += ju8_mulh(s->nxt2 * 4, mix2);
                s->o2 = s->nxt2 = ju8_osc(w2, &s->ph2, s->inc2, (uint32_t)dI2, s->pw, dP, mix2, xb + 1, n);
#if JE_OLD_LAW                                      /* (the one before it, for a cross modulation turned on next: to the bit) */
                {
                    uint32_t k = s->inc2 + (uint32_t)dI2 * n;
                    s->o2 = n > 1u ? ju8_wave(w2, s->ph2 - k, k - (uint32_t)dI2, s->pw + dP * (n - 1u)) : s->o2;
                }
#endif
            } else {
                s->ph2 += s->inc2 * n + (uint32_t)dI2 * tri;
                s->o2 = 0;
                if (mix2 > 0)
                    for (i = 0; i < n; i++)
                        xb[i] += ju8_mulh((s->o2 = ju8_mulq(ju8_rand24(&s->rng), 179, 8)) * 4, mix2);   /* 0.7 */
                else
                    s->nxt2 = 0;
            }
        }

        /* the products below are high words (ju8_mulh) of operands scaled up to fit: "x 2 + 1" after a Q31
         * coefficient is the result in Q24 to the nearest odd value, so a filter's state settles around 0 and not
         * below it (a truncated product pulls every state down: DC at a low cutoff) */
        /* the HPF (a one-pole TPT high-pass). At 0 (6 Hz) it is only there for the DC of a sync, a cross modulation or a
         * slow VCO-2 (the waves carry none): a note without any runs without it, till its next start or one of them (JE_OLD_LAW: always on) */
        s->hpon |= JE_OLD_LAW || P->hpf > 0 || xmOn || v2md != 0u;
        if (s->hpon) {
            const int32_t dH = (hpNew - s->hp) >> 5;
            int32_t hpG = s->hp, hpz = s->hpz;
            for (i = 0; i < n; i++) {
                int32_t x = xb[i], hv, hl;
                hpG += dH;
                hv = ju8_mulh(x - hpz, hpG) * 2 + 1;
                hl = hv + hpz;
                hpz = hl + hv;
                xb[i] = x - hl;
            }
            s->hpz = hpz;
            s->hp = hpG;
        }

        /* the VCF: four OTA integrators in series, the feedback from the fourth with no delay; then the VCA */
        {
            /* the output's tap: 0 the fourth stage, 1 the second, 2 on the way (kept in the voice, off the loop's
             * registers: a few blocks in a session). The feedback's sum is not computed with the resonance at 0 (then
             * a = 1: u = x) */
            const int tapMode = tapNew != s->tap ? 2 : s->tap != 0, resOn = (bNew | s->b) != 0 || s->a != 1 << 28;
            const int32_t dV = ((m->amp1 - m->amp0) * JU8_VCA) >> 5;
            const int32_t dG = (gNew - s->g) >> 5, dA = (aNew - s->a) >> 5, dB = (bNew - s->b) >> 5;
            s->dtap = (tapNew - s->tap) >> 5;
            if (resOn || tapMode)
                ju8_vcf(s, xb, out, n, m->amp0 * JU8_VCA, dV, dG, dA, dB, resOn, tapMode);
            else                                    /* (most of the heaviest, the cross modulation's: its loop shorter) */
                ju8_vcf(s, xb, out, n, m->amp0 * JU8_VCA, dV, dG, 0, 0, 0, 0);
            if (n == CTL)                           /* a whole block: the ramps reached the new values */
                s->g = gNew, s->a = aNew, s->b = bNew, s->tap = tapNew;   /* (a shorter one: where they got to) */
        }
        if (n == CTL)
            s->inc1 = inc1, s->inc2 = inc2, s->hp = hpNew, s->pw = pwNew;
        else
            s->inc1 += (uint32_t)(dI1 * (int32_t)n), s->inc2 += (uint32_t)(dI2 * (int32_t)n), s->pw += dP * n;
    }
}
