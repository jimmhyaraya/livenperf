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
 * shaped sine, noise), the hard sync with its one-sample-late correction (its edges near a reset: below), the exponential cross modulation, the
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
 * their own loop, the HPF left out at 0 with nothing for it to do: an eighth less, the same sound. Then, the same samples
 * to the bit: what the voices share worked out once a block, two equal waves in one loop, VCO-2 synced from wrap to wrap,
 * a wrap found with one comparison, fewer additions a filter stage.) A voice costs about what JUNO's heaviest does
 * (the J Edition's tests), so the eight of the original fit. The knobs are smoothed (ju8_block) and the SLOPE switch
 * crosses its two taps over 3 ms: nothing clicks on a sounding note.
 *
 * JE_OLD_LAW 1 (the J Edition): its samples to the bit, for all it has saved: the HPF always on and the cross modulation's
 * exponential by a line between 64 points; no mark for those two. 0: neither (inaudible, and lighter). Both need the
 * host's FM6_EXP2 (felucca_tables.h).
 * JU8_LAW(p), a sound's mark, with JE_OLD_LAW 1 only: 0 (or not defined) saved up to 0.6.5, SYNC as it was (ju8_sync_065);
 * else, and always with JE_OLD_LAW 0, the clean one (ju8_sync: 11 to 21 dB less noise with a saw at the octave). Without SYNC they are the same.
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

#ifndef JU8_LAW                                     /* (JE_OLD_LAW 1 only) the sound's mark; a host without one: 0 for all */
#define JU8_LAW(p) (!JE_OLD_LAW)
#endif

/* JU8_SVC 1: the instrument's own ranges and switches, from its service manual (schematic, specifications, adjustments);
 * 0 (what is not defined): the ranges of Mini-Ju08, as described above. With 1:
 *   the depths     VCO MOD LFO an octave each way at 10 (adjustment 22), VCO MOD ENV-1 three (8), CROSS MOD 1.5 each way at
 *                  5 (10: a square of 0 .. +10 V moves VCO-1 three octaves up), VCF ENV six (15: 16 cycles for one), VCF LFO
 *                  0.8 (23: 50 %), PULSE WIDTH to 0.8 % (11: 30 us at middle C), the HPF to 3 kHz, in proportion to its
 *                  current. Each slider's voltage reaches its OTA through a grounded-base transistor: next to nothing under
 *                  0.6 V, then a line; here ju8_shp, a parabola to 5 and a line from there, so nothing is dead at the bottom
 *                  (ESTIMATED: the CPU between the slider and the voltage is taken as straight)
 *   VCO-2          its RANGE from 16' to 2' by itself (J8_TUN2 -12 .. 24 against 8'), whatever VCO-1's (J8_R1(p) 0 .. 3: 16'
 *                  8' 4' 2'); LOW FREQ three octaves under it, off the keyboard: 3.9 .. 31 Hz (the schematic: 13 V through
 *                  200 K into 47 K); SYNC and LOW FREQ are two switches (J8_V2MD bits 0 and 1). Its saw and its pulse are
 *                  0 .. +10 V, so CROSS MOD raises VCO-1 too. NOISE is white, pink with LOW FREQ (TR4 and TR5)
 *   the envelopes  KEY FOLLOW (J8_SWS(p) bits 0 ENV-1, 1 ENV-2: the host's, ju8_kf): the chip's clock is chopped by a
 *                  comparator with the key's voltage: full speed from middle C up, 0.77 0.59 0.44 0.31 of it an octave down each
 *   the bender     JU8_BEND(t), +-3072 at the ends, by J8_BVCO (an octave at 10: adjustment 25-1) and J8_BVCF (3 octaves,
 *                  ESTIMATED) to VCO-1, VCO-2 and the VCF (J8_SWS bits 4 5 6)
 *   the wheel      LFO MOD: the patch's LFO, with no DELAY, to the VCOs (+-50 cents, ESTIMATED) and the VCF (as VCF LFO at 10) as
 *                  J8_FSEL's bits 2 and 3 say */
#ifndef JU8_SVC
#define JU8_SVC 0
#endif
#ifndef JU8_BEND
#define JU8_BEND(t) 0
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
#if JU8_SVC
    uint8_t old;                                    /* (the host's POLY 2) a later key has been played */
    int32_t pk;                                     /* the pink noise, Q24 */
#endif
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
    int32_t lfoO, envO, o2, lg, de, fk, ka, hpg, pwv;   /* this block's, the same for every voice (ju8_block) */
#if JU8_SVC
    int32_t o1, b2;                                 /* VCO-1's and VCO-2's: RANGE, the bender, the wheel */
    uint32_t tick, last;                            /* blocks since the start, the last key's (the host's POLY 2) */
#endif
    uint32_t dest, v2md, pwmd;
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
/* the voices' tolerances: VCO-1, VCO-2, the cutoff (JU8_TOL: tenths of a cent -> cents, Q16) */
#define JU8_TOL(x) ((x) * 65536 / 10)
#define JU8_TOL8(a, b, c, d, e, f, g, h) {JU8_TOL(a), JU8_TOL(b), JU8_TOL(c), JU8_TOL(d), JU8_TOL(e), JU8_TOL(f), JU8_TOL(g), JU8_TOL(h)}
static const int32_t JU8_TP1[8] = JU8_TOL8(6, -11, 3, 14, -5, 9, -13, 2), JU8_TP2[8] = JU8_TOL8(-8, 5, 12, -2, 10, -14, 4, -6);
static const int32_t JU8_TC[8] = JU8_TOL8(40, -70, 20, 90, -50, 60, -90, 10);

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
/* the OTA stage: tanh(0.5625 d) / 0.5625, Q24, of q = d + JU8_OFF: d less what JU8_SATF holds (with JU8_OFF in it too; linear
 * between its points, which are under 2^19 apart: 32 bits) */
#define JU8_OFF (8 << 24)
static inline int32_t ju8_satq(uint32_t q)
{
    const int32_t *a;
    if (__builtin_expect(q >= 16u << 24, 0))        /* past +-8 */
        return (int32_t)(q - JU8_OFF) < 0 ? -JU8_SAT_LIM : JU8_SAT_LIM;
    a = JU8_SATF[q >> 19];
    return (int32_t)q - a[0] - ((a[1] * (int32_t)((q >> 7) & 4095u)) >> 12);
}
/* 2^(x / 2^16), x in 0..65535: 1.0 = 2^30 (the hosts' table of 1024 steps, FM6_EXP2, holds it less 1.0) */
#define JU8_2X(k) ((1u << 30) + FM6_EXP2[k])
/* inc x 2^x, x in octaves Q16 (cross modulation: under +-8), at most JU8_MAXINC (cap 0: it is known to be under it) */
static inline __attribute__((always_inline)) uint32_t ju8_inc_mul(uint32_t inc, int32_t x, int cap)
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
    return cap && v > JU8_MAXINC >> n ? JU8_MAXINC : v << n;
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

#if JU8_SVC
/* a slider's x (0 .. 1.0, Q16) as its OTA has it: 12/7 x^2 up to the middle, 3/7 + 8/7 (x - 1/2) from there */
static int32_t ju8_shp(int32_t x)
{
    return x < 32768 ? ju8_mulq((x * x) >> 15, 56174, 16) : 28087 + (((x - 32768) * 9362) >> 13);
}
/* the envelopes' KEY FOLLOW: their speed at a note, Q8 (the comparator's duty, t = -27 us ln(1 - V / 6.9), V = 4.88 + 0.675 an
 * octave, of 33 us) */
static uint32_t ju8_kf(uint32_t note)
{
    static const uint16_t K[6] = {256, 197, 150, 112, 80, 51};
    uint32_t d = note >= 60u ? 0u : 60u - note, o = d / 12u;
    return K[o] - (K[o] - K[o < 5u ? o + 1u : 5u]) * (d % 12u) / 12u;
}
#endif

/* ------------------------------------------------------------- oscillators */
/* the polyBLEP residual of a unit step around a wrap of the phase (Q24: -1..0 after the wrap, 0..1 before it: the same
 * curve upside down): t (Q15) the distance to it in samples, t (2 - t) - 1 */
static inline __attribute__((always_inline)) int32_t ju8_blep(uint32_t ph, uint32_t inc)
{
    uint32_t d, x, neg;
    int32_t r;
    if (__builtin_expect(ph + inc >= inc + inc, 1))  /* not within a sample of the wrap (inc is at most 0.45 of a turn) */
        return 0;
    d = inc >> 15;
    if (!d)
        return 0;
    neg = ph >= inc;
    x = (neg ? ~ph : ph) / d;
    if (x > 32767u)                                 /* (past 1.0 only for a VCO below ~1 Hz) */
        x = 32767u;
    r = (int32_t)(x + x - ((x * x) >> 15) - 32768u) * 512;
    return neg ? -r : r;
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
/* a VCO's sample, its steps band-limited: in the loops of the cross modulation (inlined there) */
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

/* a VCO by itself (no cross modulation, no sync): n samples to y, a loop a wave; its phase kept. pw: the pulse's (dp: a
 * sample's step).
 * SAW and PLS keep their phases m further on (m: the block's largest inc, to a multiple of 128: the same samples), so one
 * comparison finds what may be within a sample of a wrap */
static __attribute__((noinline)) void ju8_osc(int w, uint32_t *php, uint32_t inc, uint32_t di, uint32_t pw, uint32_t dp, int32_t *y, uint32_t n)
{
    const uint32_t m = ((((int32_t)di > 0 ? inc + di * n : inc + di) | 127u) + 1u), m2 = m + m;
    uint32_t ph = *php;
    int32_t *e = y + n;
    switch (w) {
    case J8W_TRI:
        while (y < e) {
            inc += di, ph += inc;
            *y++ = ju8_tri(ph);
        }
        break;
    case J8W_SAW: {
        const int32_t k = JU8_ONE24 + (int32_t)(m >> 7);
        ph += m;
        while (y < e) {
            int32_t v;
            inc += di, ph += inc;
            v = (int32_t)(ph >> 7) - k;
            if (__builtin_expect(ph < m2, 0))
                v = ju8_saw(ph - m, inc);
            *y++ = v;
        }
        ph -= m;
        break;
    }
    case J8W_PULSE: {
        uint32_t q = ph + m - pw;                   /* the falling edge's */
        ph += m;
        while (y < e) {
            int32_t v;
            inc += di, ph += inc, q += inc - dp;
            v = (int32_t)(q >> 7) - (int32_t)(ph >> 7);
            if (__builtin_expect(ph < m2, 0) || __builtin_expect(q < m2, 0))
                v = ju8_saw(q - m, inc) - ju8_saw(ph - m, inc);
            *y++ = v;
        }
        ph -= m;
        break;
    }
    default:
        while (y < e) {
            inc += di, ph += inc;
            *y++ = ju8_sine(ph);
        }
        break;
    }
    *php = ph;
}

/* both VCOs, the same wave, SAW or PLS (one width), and the mixer: each as in ju8_osc, in one loop (most of the presets) */
static __attribute__((noinline)) void ju8_osc2(int w, ju8_voice_t *s, uint32_t di1, uint32_t di2, uint32_t dp, int32_t g, int32_t g2, int32_t *x,
                                               uint32_t n)
{
    uint32_t i1 = s->inc1, i2 = s->inc2, pw = s->pw, m = i1 > i2 ? i1 : i2, m2, ph1, ph2;
    int32_t y, o2 = 0, y2 = s->nxt2, c = ju8_mulh(y2 * 4, g2), *e = x + n;      /* (c: VCO-2 is a sample late) */
    m2 = i1 + di1 * n, m = m2 > m ? m2 : m;
    m2 = i2 + di2 * n, m = m2 > m ? m2 : m;
    m = (m | 127u) + 1u, m2 = m + m;
    ph1 = s->ph1 + m, ph2 = s->ph2 + m;
    if (w == J8W_SAW) {
        const int32_t k = JU8_ONE24 + (int32_t)(m >> 7);
        while (x < e) {
            i1 += di1, ph1 += i1;
            y = (int32_t)(ph1 >> 7) - k;
            if (__builtin_expect(ph1 < m2, 0))
                y = ju8_saw(ph1 - m, i1);
            *x++ = ju8_mulh(y * 4, g) + c;
            if (JE_OLD_LAW)
                o2 = y2;
            i2 += di2, ph2 += i2;
            y2 = (int32_t)(ph2 >> 7) - k;
            if (__builtin_expect(ph2 < m2, 0))
                y2 = ju8_saw(ph2 - m, i2);
            c = ju8_mulh(y2 * 4, g2);
        }
    } else {
        while (x < e) {
            uint32_t q;
            i1 += di1, ph1 += i1, pw += dp, q = ph1 - pw;
            y = (int32_t)(q >> 7) - (int32_t)(ph1 >> 7);
            if (__builtin_expect(ph1 < m2, 0) || __builtin_expect(q < m2, 0))
                y = ju8_saw(q - m, i1) - ju8_saw(ph1 - m, i1);
            *x++ = ju8_mulh(y * 4, g) + c;
            if (JE_OLD_LAW)
                o2 = y2;
            i2 += di2, ph2 += i2, q = ph2 - pw;
            y2 = (int32_t)(q >> 7) - (int32_t)(ph2 >> 7);
            if (__builtin_expect(ph2 < m2, 0) || __builtin_expect(q < m2, 0))
                y2 = ju8_saw(q - m, i2) - ju8_saw(ph2 - m, i2);
            c = ju8_mulh(y2 * 4, g2);
        }
    }
    s->ph1 = ph1 - m, s->ph2 = ph2 - m, s->nxt2 = y2;
    s->o2 = JE_OLD_LAW ? o2 : y2;
}

/* VCO-1 bent by VCO-2's samples (y, one late): n samples to x, both at the mixer's gains; -> its phase */
static __attribute__((noinline)) uint32_t ju8_xosc(int w, uint32_t ph, uint32_t inc, uint32_t di, uint32_t pw, uint32_t dp, int32_t xm, int32_t g,
                                                   int32_t g2, const int32_t *y, int32_t *x, uint32_t n)
{
    int32_t *e = x + n;
    xm <<= 8;
    while (x < e) {
        uint32_t incm;
        inc += di, pw += dp;
        incm = ju8_inc_mul(inc, ju8_mulh(xm, *y++), 1);
        ph += incm;
        *x++ = ju8_mulh(ju8_wave(w, ph, incm, pw) * 4, g) + ju8_mulh(*y * 4, g2);
    }
    return ph;
}

/* the same with a triangle bent by a sine (the bells: E-PIANO, TUBULAR, KALIMBA), each sine worked out as it goes; VCO-1's
 * inc must stay under JU8_MAXINC (ju8_inc_mul's cap) */
static __attribute__((noinline)) void ju8_xbell(ju8_voice_t *s, uint32_t di1, uint32_t di2, int32_t xm, int32_t g, int32_t g2, int32_t *x,
                                                uint32_t n)
{
    uint32_t ph1 = s->ph1, ph2 = s->ph2, i1 = s->inc1, i2 = s->inc2;
    int32_t o2 = s->o2, y = s->nxt2, *e = x + n;
    xm <<= 8;
    while (x < e) {
        i1 += di1, ph1 += ju8_inc_mul(i1, ju8_mulh(xm, o2), 0);
        o2 = y;
        *x++ = ju8_mulh(ju8_tri(ph1) * 4, g) + ju8_mulh(y * 4, g2);
        i2 += di2, ph2 += i2;
        y = ju8_sine(ph2);
    }
    s->ph1 = ph1, s->ph2 = ph2, s->o2 = o2, s->nxt2 = y;
}

/* VCO-2 hard-synced: VCO-1 wrapped since the last sample (its phase is now ph1, its step incm). i2, pw: VCO-2's own at this
 * sample. y[0], the sample before (VCO-2 runs one late, for this), y[1] this one. Every step between the two is
 * corrected on both, each at its own moment: the reset's; an edge of VCO-2's just before the reset,
 * whose second half the reset would have cut; one that y[0] was getting ready for and the reset left out (at an octave
 * they fall together: every cycle has one or the other); the pulse's falling edge just after it */
static __attribute__((noinline)) void ju8_sync(int w, uint32_t ph1, uint32_t incm, uint32_t i2, uint32_t pw, uint32_t *ph2, int32_t *y)
{
    uint32_t q = ph1, d = incm ? incm : 1u, t, u, nw, end = *ph2 + i2, old;
    int32_t dd, y0 = y[0], y1;
    while (!(d & 0x80000000u)) {
        d <<= 1;
        q <<= 1;
    }
    t = (q >> 1) / (d >> 16);                       /* the time since the reset, Q15 of a sample */
    if (t > 32768u)
        t = 32768u;
    u = 32768u - t;
    nw = (uint32_t)(((uint64_t)i2 * t) >> 15);      /* its phase now; at the reset, before it */
    old = end - nw;
    *ph2 = nw;
    dd = -ju8_wave_raw(w, old, pw);
    y1 = ju8_wave_raw(w, nw, pw);
    dd += ju8_wave_raw(w, 0, pw);
    if (w != J8W_SINE) {                            /* (the sine has no edges) */
        int32_t r;
        if (w == J8W_PULSE) {
            uint32_t e = end - pw;
            if (e < i2) {                           /* its falling edge: before the reset, or no more */
                if (e >= nw)
                    y1 -= ju8_blep(e, i2);
                else
                    y0 += ju8_blep(e - i2, i2);
            }
            e = nw - pw;                            /* the new cycle's: to come, or past already */
            if (nw >= pw || e >= i2)
                y1 -= ju8_blep(e, i2);
            if (nw >= pw)
                y0 -= ju8_blep(e - i2, i2);
        }
        if (end < i2) {                             /* its wrap: the same (the pulse's rising edge: upside down) */
            if (end >= nw)
                r = ju8_blep(end, i2), y1 += w == J8W_PULSE ? r : -r;
            else
                r = ju8_blep(end - i2, i2), y0 += w == J8W_PULSE ? -r : r;
        }
    }
    y[0] = y0 + ju8_mulq(dd, (int32_t)((t * t) >> 16), 15);                                         /* 0.5 t^2 */
    y[1] = y1 - ju8_mulq(dd, (int32_t)((u * u) >> 16), 15);
}

#if JE_OLD_LAW
/* .. as it was up to 0.6.5 (JU8_LAW 0): the reset's step alone, whatever edge of VCO-2's own was near; -> y[0], *nxt2 y[1] */
static __attribute__((noinline)) int32_t ju8_sync_065(int w2, uint32_t ph1, uint32_t incm, uint32_t i2, uint32_t pw, uint32_t *ph2, int32_t *nxt2)
{
    uint32_t q = ph1, d = incm ? incm : 1u, sq15;
    int32_t dd, s2;
    while (!(d & 0x80000000u)) {
        d <<= 1;
        q <<= 1;
    }
    sq15 = (q >> 1) / (d >> 16);                    /* the time since the wrap, Q15 of a sample */
    if (sq15 > 32768u)
        sq15 = 32768u;
    dd = ju8_wave_raw(w2, 0, pw) - ju8_wave_raw(w2, *ph2 + (uint32_t)(((uint64_t)i2 * (32768u - sq15)) >> 15), pw);
    s2 = *nxt2 + (int32_t)(((int64_t)dd * (int32_t)((sq15 * sq15) >> 16)) >> 15);                    /* 0.5 t^2, Q15 */
    *ph2 = (uint32_t)(((uint64_t)i2 * sq15) >> 15);
    *nxt2 = ju8_wave_raw(w2, *ph2, pw) + (int32_t)(((int64_t)dd * -(int32_t)(((32768u - sq15) * (32768u - sq15)) >> 16)) >> 15);
    return s2;
}
#endif

/* cross modulation and sync, each VCO bending the other: both at once, n samples to x. pw1: SQR's width, else 0; law: JU8_LAW */
static __attribute__((noinline)) void ju8_xsync(int w1, int w2, ju8_voice_t *s, int32_t di1, int32_t di2, uint32_t pw1, uint32_t dp, int32_t xm,
                                                int32_t g, int32_t g2, int32_t *x, uint32_t n, int law)
{
    int32_t s2 = s->o2, nxt2 = s->nxt2, *e = x + n;
    uint32_t i1 = s->inc1, i2 = s->inc2, pw = s->pw, ph1 = s->ph1, ph2 = s->ph2;
    (void)law;
    xm <<= 8;
    while (x < e) {
        uint32_t incm;
        int32_t s1;
        i1 += (uint32_t)di1, i2 += (uint32_t)di2, pw += dp;
        incm = ju8_inc_mul(i1, ju8_mulh(xm, s2), 1);  /* (VCO-2's last output) */
        ph1 += incm;
        /* (past a quarter of a turn a sample, 11 kHz, its steps go uncorrected: the dearest block, a tenth less) */
        s1 = ju8_mulh((incm >> 30 ? ju8_wave_raw(w1, ph1, pw1 ? pw1 : pw)
                                  : ju8_wave(w1, ph1, incm, pw1 ? pw1 : pw)) * 4, g);
        if (ph1 < incm) {                           /* VCO-1 wrapped */
            uint32_t p = ph2;                       /* (copies: the loop's stay in registers) */
            int32_t y[2] = {nxt2, 0};
#if JE_OLD_LAW
            if (!law)
                y[1] = y[0], y[0] = ju8_sync_065(w2, ph1, incm, i2, pw, &p, &y[1]);
            else
#endif
            ju8_sync(w2, ph1, incm, i2, pw, &p, y);
            ph2 = p, s2 = y[0], nxt2 = y[1];
        } else {
            ph2 += i2;
            s2 = nxt2;
            nxt2 = ju8_wave(w2, ph2, i2, pw);
        }
        *x++ = s1 + ju8_mulh(s2 * 4, g2);
    }
    s->ph1 = ph1, s->ph2 = ph2, s->nxt2 = nxt2, s->o2 = s2;
}

/* the VCF, four OTA integrators in series with the feedback from the fourth, then the VCA: n samples of x into out. A loop
 * with the resonance at 0 and one with it on, both at 24 dB, and one for 12 dB and the way there */
#define JU8_OTA(in, z) (vv = ju8_mulh(G, ju8_satq((uint32_t)(in) - (uint32_t)(z))), y = z + vv * 2, z += vv * 4 + 2)
#define JU8_FBK() do { \
        const int32_t S = z4 + ju8_mulh(G, z3 + ju8_mulh(G, z2 + ju8_mulh(G, z1) * 2) * 2) * 2; \
        a += dA, b += dB; \
        u = ju8_mulh(u * 16, a) - ju8_mulh(S, b) * 8; \
    } while (0)
static __attribute__((noinline)) void ju8_vcf(ju8_voice_t *s, const int32_t *x, int32_t *out, uint32_t n, int32_t vca, int32_t dV, int32_t dG,
                                              int32_t dA, int32_t dB, int resOn, int tapMode)
{
    int32_t G = s->g, a = s->a, b = s->b, z1 = s->z[0], z2 = s->z[1], z3 = s->z[2], z4 = s->z[3], u, y, y2, vv;
    const int32_t *e = x + n;
    if (tapMode) {
        while (x < e) {
            u = *x >> 1, G += dG, vca += dV;
            if (resOn)
                JU8_FBK();
            JU8_OTA(u + JU8_OFF, z1);
            JU8_OTA(y + (JU8_OFF + 1), z2);
            y2 = y;
            JU8_OTA(y + (JU8_OFF + 1), z3);
            JU8_OTA(y + (JU8_OFF + 1), z4);
            if (tapMode == 1) {
                y = y2;
            } else {
                s->tap += s->dtap;
                y += ju8_mulh(y2 - y, s->tap) * 4;
            }
            *out += ju8_mulh(y + 1, vca);
            x++, out++;
        }
    } else if (resOn) {
        while (x < e) {
            u = *x >> 1, G += dG, vca += dV;
            JU8_FBK();
            JU8_OTA(u + JU8_OFF, z1);
            JU8_OTA(y + (JU8_OFF + 1), z2);
            JU8_OTA(y + (JU8_OFF + 1), z3);
            JU8_OTA(y + (JU8_OFF + 1), z4);
            *out += ju8_mulh(y + 1, vca);
            x++, out++;
        }
    } else {                                        /* (what is added to y above is in each state instead, once: fewer additions) */
        z1 -= JU8_OFF, z2 -= 2 * JU8_OFF + 1, z3 -= 3 * JU8_OFF + 2, z4 -= 4 * JU8_OFF + 3;
        while (x < e) {
            u = *x >> 1, G += dG, vca += dV;
            JU8_OTA(u, z1);
            JU8_OTA(y, z2);
            JU8_OTA(y, z3);
            JU8_OTA(y, z4);
            *out += ju8_mulh(y + (4 * JU8_OFF + 4), vca);
            x++, out++;
        }
        z1 += JU8_OFF, z2 += 2 * JU8_OFF + 1, z3 += 3 * JU8_OFF + 2, z4 += 4 * JU8_OFF + 3;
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
#if JU8_SVC
    return w == J8W_SAW ? 1u << 30 : w == J8W_PULSE ? (uint32_t)(ju8_shp(pw * 516) * 16122) - (1u << 30) : 0u;
#else
    return w == J8W_SAW ? 1u << 30 : w == J8W_PULSE ? (uint32_t)(pw * 7608500) - (1u << 30) : 0u;
#endif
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
    if (JU8_SVC ? !(p[J8_V2MD] & 2) : (uint32_t)p[J8_V2MD] % 3u != 2u)
        s->ph2 = s->ph1 + ju8_lead(JU8_W1[w1], w1 == 3u ? 0 : pw) - ju8_lead(JU8_W2[w2], pw) +
                 (p[J8_FINE] * 65536 + JU8_TP2[vi] > JU8_TP1[vi] ? 0u - d : d);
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
#define JU8_KFX(k) (JU8_SVC ? ((uint32_t)(k) * kf + 255u) >> 8 : (uint32_t)(k))
static int32_t ju8_env1(ju8_voice_t *s, const int16_t *p, int gate, uint32_t kf)
{
    int32_t e = s->env1;
    if (!gate)
        s->st1 = 2;
    if (s->st1 == 0) {
        /* tau = 0.62133 T: the coefficient 1 - exp(-x), x = 1.6094 x the linear step (Q24; 32-bit divides only:
         * the firmware has no 64-bit division) */
        uint32_t x = (uint32_t)(((uint64_t)ENV_LIN[p[J8_E1A] & 127] * (JU8_SVC ? kf * 103u : 26369u)) >> 14), x2, x3, x4;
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
        e += mulq16(sus - e, JU8_KFX(ENV_EXP[p[J8_E1D] & 127]));
    } else {
        e -= mulq16(e, JU8_KFX(ENV_EXP[p[J8_E1R] & 127]));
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
#if JU8_SVC
    int32_t mix = mx >= 127 ? 65536 : mx * 516, xm = ju8_shp(x * 516) * 7 / 2;   /* 3.5 octaves, Q16 */
#else
    int32_t mix = mx >= 127 ? 65536 : mx * 516, xm = (x * x * 3641) >> 8;   /* 3.5 x^2 octaves, Q16 */
#endif
    int32_t pw = clamp(p[J8_PW], 0, 127) * 516;
    int32_t fenv = clamp(p[J8_FENV], 0, 127) << 16;
#if JU8_FLFO_ON
    int32_t flfo = clamp(p[J8_FLFO], 0, 127) << 16;
#endif
    P->lfo = mulq15(t->lfo_val, t->lfo_fade);
#if JU8_WHEEL && !JU8_SVC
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
    {   /* what the voices share */
        const int32_t dl = JU8_LFO_PIT(p), de = JU8_ENV_PIT(p);
        const int32_t semi = clamp(p[J8_TUN2], -24, 24), fine = (clamp(p[J8_FINE], -50, 50) * 3495) >> 6;
        P->pwmd = (uint32_t)p[J8_PWMD] % 3u;
#if JU8_SVC
        {
            const int32_t sw = J8_SWS(p), bd = JU8_BEND(t), wl = (t->lfo_val * (int32_t)t->mw) >> 7;   /* (Q15) */
            const int32_t bo = bd * clamp(p[J8_BVCO], 0, 127), wo = p[J8_FSEL] & 4 ? (wl * 2731) >> 15 : 0;
            const int32_t lo = ((bo >> 4) * 11009) >> 12;                              /* (3072 x 127: an octave) */
            const int32_t sm = clamp(p[J8_TUN2], -12, 24);
            (void)semi;
            P->tick++;
            P->dest = (uint32_t)(p[J8_DEST] & 3) % 3u, P->v2md = (uint32_t)p[J8_V2MD] & 3u;
            P->o1 = (J8_R1(p) - 1) * 65536 + wo + (sw & 16 ? lo : 0);
            P->b2 = wo + (sw & 32 ? lo : 0);
            P->o2 = (P->v2md & 2u ? JU8_C(-6.81) + 65536 : 0) + (sm * 65536) / 12 + fine;
            P->lfoO = (P->lfo * (ju8_shp(clamp(dl, 0, 127) * 516) >> 2)) >> 13;         /* an octave */
            P->envO = (ju8_shp(clamp(de, 0, 127) * 516) * 3) >> 4;                      /* three, times ENV-1 */
            P->lg = (4 << 16) + ju8_mulq(P->cut, 5309, 16);                             /* log2(fc) = 4 + 10.2877 CUT / 127 */
            r = ju8_mulq(P->flfo, 516, 16);
            P->lg += (P->lfo * ((ju8_shp(r) * 13) >> 4)) >> 15;                         /* 0.81 octaves */
            if (p[J8_FSEL] & 8)
                P->lg += (wl * 53248) >> 15;
            if (sw & 64)
                P->lg += ((bd * clamp(p[J8_BVCF], 0, 127)) >> 1) + ((bd * clamp(p[J8_BVCF], 0, 127)) >> 8);   /* 3 octaves */
            P->de = ju8_mulq(ju8_shp(ju8_mulq(P->fenv, 516, 16)), 12288, 16);           /* 6 octaves */
            P->fk = ju8_mulq(ju8_shp(clamp(p[J8_FKEY], 0, 127) * 516), 78643, 16);      /* KEY FOLLOW, 120 % */
            P->ka = JU8_ONE24 + ju8_mulq(P->res, 358, 10);
            {                                       /* the HPF: tan(w) / (1 + tan(w)), w = pi fc / FS, up to 3 kHz */
                int32_t w = ju8_shp(ju8_mulq(P->hpf, 516, 16)) * (int32_t)(3000.0 * 3.14159265 / FS * 16384.0), w2 = ju8_mulq(w, w, 30);
                w += ju8_mulq(w2, w, 30) / 3;
                w2 = ju8_mulq(w, (1 << 30) - w, 30);
                P->hpg = (P->hpf < (1 << 15) ? ju8_g_of(JU8_C(2.585)) : w2 + ju8_mulq(w2, ju8_mulq(w, w, 30), 30)) << 1;
            }
            P->pwv = ju8_mulq(ju8_shp(P->pw), 32244, 16);                               /* 0.492 */
        }
#else
        P->dest = (uint32_t)p[J8_DEST] % 3u, P->v2md = (uint32_t)p[J8_V2MD] % 3u;
        /* VCO-2 against VCO-1, octaves; LOW FREQ: its pitch, a fixed rate whatever the key */
        P->o2 = P->v2md == 2u ? JU8_C(-10.7814) + (semi + 24) * 10923 + fine * 4 : (semi * 65536) / 12 + fine;
        P->lfoO = (P->lfo * ((dl * (dl < 0 ? -dl : dl) * 3121) >> 11)) >> 12;          /* 3 x^2 octaves */
        P->envO = (de * (de < 0 ? -de : de) * 5201) >> 12;                             /* 5 x^2, times ENV-1 */
#if JU8_WHEEL
        P->lfoO += P->wheel;
#endif
        P->lg = (4 << 16) + ju8_mulq(P->cut, 5309, 16);                                /* log2(fc) = 4 + 10.2877 CUT / 127 */
#if JU8_FLFO_ON
        r = P->flfo >> 8;
        P->lg += (P->lfo * ju8_mulq(r * r, 4161, 27)) >> 12;                           /* 4 x^2 */
#endif
        P->de = ju8_mulq(P->fenv, 4644, 16) >> 5;                                      /* 9 x octaves */
        P->fk = clamp(p[J8_FKEY], 0, 127) * 619;                                       /* KEY FOLLOW, 1.2 KEY / 127 */
        P->ka = JU8_ONE24 + ju8_mulq(P->res, 358, 10);                                 /* 1 + 0.35 k */
        /* the HPF: one pole, no resonance. 6 Hz at 0, then 16 Hz x 2^(7.6439 HPF / 127) (Q31) */
        P->hpg = (P->hpf < (1 << 15) ? ju8_g_of(JU8_C(2.585)) : ju8_g_of((4 << 16) + ju8_mulq(P->hpf, 3944, 16))) << 1;
        P->pwv = ju8_mulq(P->pw, 29491, 16);                                           /* 0.45 PW, Q16 */
#endif
    }
}

#define JU8_CENTS_OCT(cq) ((int32_t)(((int64_t)(cq) * 3495) >> 22))   /* cents Q16 -> octaves Q16 */
static void ju8_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    const uint32_t vi = (uint32_t)(v - t->v) & 7u;
    ju8_voice_t *s = ju8_voice(t, v);
    ju8_part_t *P = (ju8_part_t *)(s - vi);         /* (v[] is its first member) */
    const int32_t lfo = P->lfo;                     /* Q15 */
    const uint32_t dest = P->dest, v2md = P->v2md, fsel = JU8_FSEL(p), low = JU8_SVC ? v2md & 2u : v2md == 2u, syn = JU8_SVC ? v2md & 1u : v2md == 1u;
    int32_t e1, base, o1, o2, vm, m1, m2, lg, g30, gNew, kq, aNew, bNew, pwv, tapNew;
    const int32_t tapTo = p[J8_SLOPE] ? 0 : 1 << 30, hpNew = P->hpg;
    uint32_t inc1, inc2, pwNew, i;

    /* ENV-1 (Q15 from here, signed by its polarity) */
#if JU8_SVC
    e1 = ju8_env1(s, p, v->gate, J8_SWS(p) & 1 ? ju8_kf(v->note) : 256u) >> 9;
#else
    e1 = ju8_env1(s, p, v->gate, 256u) >> 9;
#endif
    if (fsel & 2u)
        e1 = -e1;

    /* the slow pitch drift: a random walk with a leak, in cents (Q16; 32 bits: it stays under 2^22) */
    s->drift1 += (ju8_rand24(&s->rng) >> 8) * 1966 / 65536 - ((s->drift1 * 39) >> 16);      /* 0.03 */
    s->drift2 += (ju8_rand24(&s->rng) >> 8) * 1966 / 65536 - ((s->drift2 * 39) >> 16);
    s->driftc += (ju8_rand24(&s->rng) >> 8) * 3277 / 65536 - ((s->driftc * 39) >> 16);      /* 0.05 */

    /* the pitch, in octaves from A4 (Q16): the host's (the key, glide, bend, TUNE, UNISON's detune), then VCO MOD */
    base = (((m->pitch16 - 69 * 16) * 21845 + 32) >> 6) + m->fine * 23 - JU8_PIT_OFF(t, v, lfo);
    vm = P->lfoO + ((e1 * P->envO) >> 11);
    m1 = dest == 2u ? 0 : vm;
    m2 = dest == 1u ? 0 : vm;
    o1 = base + m1 + JU8_CENTS_OCT(JU8_TP1[vi] + s->drift1);
    o2 = P->o2 + m2;
#if JU8_SVC
    o1 += P->o1, o2 += P->b2;
    if (JU8_W2[(uint32_t)p[J8_WAV2] & 3u] == J8W_SAW || JU8_W2[(uint32_t)p[J8_WAV2] & 3u] == J8W_PULSE)
        o1 += P->xm;                                /* (0 .. +10 V: its middle raises VCO-1) */
#endif
    if (!low)
        o2 += base + JU8_CENTS_OCT(JU8_TP2[vi] + s->drift2);
    inc1 = ju8_inc(o1);
    inc2 = ju8_inc(o2);

    /* the VCF's cutoff: log2(fc), Q16 octaves */
    lg = P->lg + (((fsel & 1u ? e1 : m->envq15) * P->de) >> 10) +
         /* KEY FOLLOW, 1.2 KEY / 127 octaves an octave from C4: by the key (RANGE, P_TRANS, moves the VCOs alone) */
         ju8_mulq(((je_key16(t, v) - p[P_TRANS] * 16 - 60 * 16) * 21845) >> 6, P->fk, 16) +
         ((m->cutoff * 5309) >> 8) +                /* the host's: ENV > FLT, LFO > FLT, the accent, the matrix */
         JU8_CENTS_OCT(JU8_TC[vi] + s->driftc);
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
        aNew = ju8_mulq(P->ka, inv, 26);
        bNew = ju8_mulq(ju8_mulq(kq, inv, 30), (1 << 30) - g30, 25);
    }

    /* the pulse width: the high part, a share of the cycle (0.5 - 0.45 PW x its mode's source); the track's SHP
     * (the matrix, LFO > SHP) moves it too */
    pwv = P->pwv;                                   /* Q16 */
    switch (P->pwmd) {
    case 0:
        pwv = ju8_mulq(pwv, 32768 + lfo, 16);
        break;
    case 2:
        pwv = ju8_mulq(pwv, clamp(s->env1 >> 8, 0, 65536), 16);
        break;
    default:
        break;
    }
    pwNew = (uint32_t)clamp(32768 - pwv - (((JU8_SHAPE(t, m, lfo) - (64 << 8)) * 29) >> 4), JU8_SVC ? 524 : 3277, JU8_SVC ? 65012 : 62259) << 16;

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
        const int xmOn = xm > 33, sync = syn && w2 != J8W_NOISE && (mix2 > 0 || xmOn);
        const int32_t dI1 = ((int32_t)inc1 - (int32_t)s->inc1) >> 5, dI2 = ((int32_t)inc2 - (int32_t)s->inc2) >> 5;
        const uint32_t dP = (uint32_t)((int32_t)(pwNew - s->pw) >> 5);            /* unsigned: 50 % is 2^31 */
        int32_t xb[CTL];                            /* VCO-1, then the VCOs' sum */
        int32_t yb[CTL + 2], *x = xb;               /* VCO-2, a sample late (where the sync corrects it), from its sample before
                                                     * this block; what goes on to the filters */

        /* the VCOs. What a patch does not use is not computed: a VCO the mixer has shut (VCO-2 still bends VCO-1 with XMOD
         * on). With sync and cross modulation, both at once; else each in its own loop */
        if (sync && xmOn) {
            ju8_xsync(w1, w2, s, dI1, dI2, pw1, dP, xm, mix1, mix2, xb, n, JU8_LAW(p));
        } else if (!sync && !xmOn && w1 == w2 && !pw1 && mix1 > 0 && mix2 > 0) {
            ju8_osc2(w1, s, (uint32_t)dI1, (uint32_t)dI2, dP, mix1, mix2, xb, n);
        } else if (xmOn && w1 == J8W_TRI && w2 == J8W_SINE && !sync &&               /* (VCO-2 under +-2.0, whatever its wave just was) */
                   (inc1 > s->inc1 ? inc1 : s->inc1) <= JU8_MAXINC >> (((2 * xm + 32) >> 16) + 1)) {
            ju8_xbell(s, (uint32_t)dI1, (uint32_t)dI2, xm, mix1, mix2, xb, n);
        } else {
            const uint32_t tri = n * (n + 1u) / 2u;
            yb[0] = s->o2, yb[1] = s->nxt2;
            /* VCO-2 */
            if (sync) {                             /* from one wrap of VCO-1 to the next (k: how many in this block) */
                uint32_t ph1 = s->ph1, i1 = s->inc1, a = 0;
                uint32_t k = (uint32_t)((ph1 + (uint64_t)i1 * n + (uint64_t)((int64_t)dI1 * (int32_t)tri)) >> 32);
                for (i = 0;; i++) {
                    if (k) {
                        i1 += (uint32_t)dI1, ph1 += i1;
                        if (ph1 >= i1)
                            continue;
                        k--;
                    } else {
                        i = n;
                    }
                    if (i > a)
                        ju8_osc(w2, &s->ph2, s->inc2 + (uint32_t)dI2 * a, (uint32_t)dI2, s->pw + dP * a, dP, yb + a + 2, i - a);
                    if (i >= n)
                        break;
                    a = i + 1u;
#if JE_OLD_LAW
                    if (!JU8_LAW(p))
                        yb[a + 1u] = yb[a], yb[a] = ju8_sync_065(w2, ph1, i1, s->inc2 + (uint32_t)dI2 * a, s->pw + dP * a, &s->ph2, &yb[a + 1u]);
                    else
#endif
                    ju8_sync(w2, ph1, i1, s->inc2 + (uint32_t)dI2 * a, s->pw + dP * a, &s->ph2, yb + a);
                }
            } else if (w2 != J8W_NOISE && (mix2 > 0 || xmOn)) {
                ju8_osc(w2, &s->ph2, s->inc2, (uint32_t)dI2, s->pw, dP, yb + 2, n);
            } else {
                s->ph2 += s->inc2 * n + (!JE_OLD_LAW && xmOn ? 0u : (uint32_t)dI2 * tri);
                yb[n] = 0, yb[n + 1u] = mix2 > 0 || xmOn ? s->nxt2 : 0;
                if (mix2 > 0 || xmOn)
                    for (i = 1; i <= n; i++) {
                        yb[i] = ju8_mulq(ju8_rand24(&s->rng), 179, 8);                /* 0.7 */
#if JU8_SVC
                        if (low)                    /* pink: 6 dB an octave from 72 Hz (220 K, 0.01 uF), as loud */
                            yb[i] = s->pk += ju8_mulh(yb[i] * 4, 154000000) - ju8_mulh(s->pk * 4, 11013000);
#endif
                    }
            }
            s->nxt2 = yb[n + 1u];
            /* (for a cross modulation turned on next. JE_OLD_LAW 0 keeps the sample after it when there is none yet) */
            s->o2 = JE_OLD_LAW || xmOn || sync || w2 == J8W_NOISE ? yb[n] : yb[n + 1u];
            /* VCO-1 and the mixer (a VCO alone passes as it is: its gain is 1.0) */
            if (xmOn) {
                s->ph1 = ju8_xosc(w1, s->ph1, s->inc1, (uint32_t)dI1, pw1 ? pw1 : s->pw, pw1 ? 0u : dP, xm, mix1, mix2, yb, xb, n);
            } else if (mix1 > 0) {
                ju8_osc(w1, &s->ph1, s->inc1, (uint32_t)dI1, pw1 ? pw1 : s->pw, pw1 ? 0u : dP, xb, n);
                if (mix2 > 0)
                    for (i = 0; i < n; i++)
                        xb[i] = ju8_mulh(xb[i] * 4, mix1) + ju8_mulh(yb[i + 1u] * 4, mix2);
            } else {
                s->ph1 += s->inc1 * n + (uint32_t)dI1 * tri;
                x = yb + 1;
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
            int32_t hpG = s->hp, hpz = s->hpz, *h2 = x, *e = x + n;
            while (h2 < e) {
                int32_t d = *h2 - hpz, h;
                hpG += dH;
                h = ju8_mulh(d, hpG);
                *h2 = d - h * 2 - 1;
                hpz += h * 4 + 2;
                h2++;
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
            ju8_vcf(s, x, out, n, m->amp0 * JU8_VCA, dV, dG, dA, dB, resOn, tapMode);
            if (n == CTL)                           /* a whole block: the ramps reached the new values */
                s->g = gNew, s->a = aNew, s->b = bNew, s->tap = tapNew;   /* (a shorter one: where they got to) */
        }
        if (n == CTL)
            s->inc1 = inc1, s->inc2 = inc2, s->hp = hpNew, s->pw = pwNew;
        else
            s->inc1 += (uint32_t)(dI1 * (int32_t)n), s->inc2 += (uint32_t)(dI2 * (int32_t)n), s->pw += dP * n;
    }
}
