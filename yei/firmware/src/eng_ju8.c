/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Stephane Schmitz (Mini-Ju08 / jupiter8_esp32: the voice engine this is a port of)
 * Copyright (C) 2026 Jimmhy Araya (LIVEnPERF Yei Edition: the port to Felucca's engine_t) */
/* JU8 (LIVEnPERF Yei Edition): J-8's voice, engine 20 (core.h ENGI_JU8). An eight-voice polysynth of 1981 in fixed
 * point: two VCOs with hard sync and cross modulation, a high-pass filter, a 12 / 24 dB low-pass filter of four OTA
 * stages, two envelopes and an LFO.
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
 * What the Yei's host does in place of his (voice.c, as for every Yei synth): the key assigner (POLY, MONO, LEGATO,
 * UNISON with DETUNE: his SOLO / UNISON / POLY), glide (his portamento), the bender and TUNE, velocity, the LFO
 * (RATE and DELAY are Felucca's tables, the same laws as his: 0.05 .. 40 Hz, a linear fade; its waves SIN TRI SAW SQR
 * S&H), ENV-2 (the track's ADSR, the four faders: Felucca's times, 1 ms .. 10 s as his decay and release; its attack
 * given his RC curve by ju8_amp), the VCA and its LFO (LFO > AMP), the level (LEVEL). Not ported: his arpeggiator,
 * sequencer, effects (the Yei has its own), the two parts (Dual / Split), the envelopes' key follow, POLY-2.
 * Changed for the Yei (2026-12-22, Jimmhy Araya): the parameters run 0..127 (his 0..255: the same curves, computed
 * here instead of read from 256 value tables); VCO-2's pitch is an interval in semitones against VCO-1 (-24 .. +24:
 * his RANGE's octaves and every interval between) and VCO-1's RANGE is the track's (P_TRANS, the RANGE pad); the mod
 * wheel is a vibrato of +-50 cents at 5.5 Hz as on the other Yei synths (his: 6 Hz, its depth a global); the VCF's
 * KEY FOLLOW goes by the key, whatever RANGE says. And the sample loop's arithmetic, for this
 * CPU (the same filter, the same curves): the OTA's drive (0.5625) is folded into the tanh table, kept as what the
 * tanh takes off (32-bit interpolation, a small signal untouched); the feedback's three factors are two, computed once
 * a block; every product is the high word of a 32 x 32 multiply (coefficients Q31 / Q30); a VCO the mixer has shut and
 * the feedback's sum at RES 0 are not computed. A voice costs about what JUNO's heaviest does
 * (tests/yei_j8_test.c), so the eight of the original fit. The knobs are smoothed (ju8_block) and the SLOPE switch
 * crosses its two taps over 3 ms: nothing clicks on a sounding note.
 *
 * Where each control lives (the panel: yei_panels_j8.c). The engine's eight:
 *   WAV1  VCO-1: TRI SAW PLS SQR            WAV2  VCO-2: SIN SAW PLS NOIS
 *   TUN2  VCO-2 against VCO-1, semitones    FINE  .. and cents (+-50)
 *   CUT   the VCF's cutoff (16 Hz .. 20 kHz)  RES  its resonance
 *   MIX   VCO-1 .. VCO-2                    XMOD  cross modulation (VCO-2 bends VCO-1's pitch)
 * The rest in the track's parameters no Yei synth uses (DIGITAL's operator values, P_FM*: 0..127 each, kept by the
 * user slots, the store and the projects): J8_* below. ENV-1 is P_FM1's ATK DEC SUS REL.
 * A value from anywhere (a default, a CC) is read safely: the switches by their low bits or modulo.
 *
 * State: the part's engine memory (engines.c eng_mem, engine_t.mem: ju8_part_t, under 1 KB of the 12.9 KB a part
 * has): the voices' oscillators run free, as analog ones, and the filter keeps its states over a retrigger. A note from
 * silence sets VCO-2 against VCO-1 (ju8_phases): two nearly equal waves left to chance add up one time and cancel the
 * next (Square Lead: the same key up to 28 dB apart). */
#include "ju8_tables.h"

#define J8_WAV1 P_E0
#define J8_WAV2 P_E1
#define J8_TUN2 P_E2
#define J8_FINE P_E3
#define J8_CUT P_E4
#define J8_RES P_E5
#define J8_MIX P_E6
#define J8_XMOD P_E7
#define J8_E1A P_FM1_ATK          /* ENV-1 (Felucca's times, as the track's ADSR) */
#define J8_E1D P_FM1_DEC
#define J8_E1S P_FM1_SUS
#define J8_E1R P_FM1_REL
#define J8_FKEY P_FM1_LEVEL       /* VCF KEY FOLLOW: 127 = 1.2 octaves an octave */
#define J8_VLFO P_FM2_ATK         /* VCO MOD, LFO: up to 3 octaves (squared) */
#define J8_VENV P_FM2_DEC         /* VCO MOD, ENV-1: up to 5 octaves (squared) */
#define J8_PWMD P_FM2_SUS         /* PW MODE: 0 LFO, 1 MAN, 2 ENV-1 (modulo 3: the default 127 is MAN) */
#define J8_PW P_FM2_REL           /* PULSE WIDTH: 50 % .. 5 % */
#define J8_SLOPE P_FM2_LEVEL      /* VCF SLOPE: 0 12 dB, else 24 dB */
#define J8_FLFO P_FM3_ATK         /* VCF LFO MOD: up to 4 octaves (squared) */
#define J8_FENV P_FM3_DEC         /* VCF ENV MOD: up to 9 octaves */
#define J8_HPF P_FM3_REL          /* HPF: 0 = 6 Hz, then 16 Hz .. 3.2 kHz */
#define J8_DEST P_FM4_ATK         /* VCO MOD's destination: 0 both, 1 VCO-1, 2 VCO-2 (modulo 3) */
#define J8_V2MD P_FM4_DEC         /* VCO-2: 0 normal, 1 SYNC (to VCO-1), 2 LOW FREQ (TUN2 its rate, 0.25 .. 64 Hz) */
#define J8_FSEL P_FM4_REL         /* bit 0: the VCF follows ENV-1 (else ENV-2); bit 1: ENV-1 inverted */
/* (P_FM3_SUS, P_FM3_LEVEL, P_FM4_SUS, P_FM4_LEVEL: free) */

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
} ju8_voice_t;
typedef struct {                                    /* a part */
    ju8_voice_t v[NVOICE];
    int32_t cut, hpf, mix, xm, pw;                  /* the knobs, smoothed: Q16 (cut, hpf: the value << 16) */
    int32_t res;                                    /* Q24 */
    int32_t flfo, fenv;                             /* the VCF's LFO MOD and ENV MOD, Q16 */
    int32_t lfo;                                    /* the track's LFO this block, Q15 */
    int32_t wheel;                                  /* the mod wheel's vibrato, octaves Q16 */
    uint32_t wph;
    uint8_t init;
} ju8_part_t;
ENG_MEM_FITS("JU8", sizeof(ju8_part_t));
#define JU8_PART(t) ((ju8_part_t *)ENG_MEM((uint32_t)((t) - trk) % NPART))

static const char *const N_JU8_W1[] = {"TRI", "SAW", "PLS", "SQR"};
static const char *const N_JU8_W2[] = {"SIN", "SAW", "PLS", "NOIS"};
enum { J8W_TRI, J8W_SAW, J8W_PULSE, J8W_SINE, J8W_NOISE };
static const uint8_t JU8_W1[4] = {J8W_TRI, J8W_SAW, J8W_PULSE, J8W_PULSE}, JU8_W2[4] = {J8W_SINE, J8W_SAW, J8W_PULSE, J8W_NOISE};
#define JU8_C(x) ((int32_t)((x) * 65536.0))
/* the voices' tolerances (cents, Q16): VCO-1, VCO-2, the cutoff */
static const int32_t JU8_TP1[8] = {JU8_C(0.6), JU8_C(-1.1), JU8_C(0.3), JU8_C(1.4), JU8_C(-0.5), JU8_C(0.9), JU8_C(-1.3), JU8_C(0.2)};
static const int32_t JU8_TP2[8] = {JU8_C(-0.8), JU8_C(0.5), JU8_C(1.2), JU8_C(-0.2), JU8_C(1.0), JU8_C(-1.4), JU8_C(0.4), JU8_C(-0.6)};
static const int32_t JU8_TC[8] = {JU8_C(4), JU8_C(-7), JU8_C(2), JU8_C(9), JU8_C(-5), JU8_C(6), JU8_C(-9), JU8_C(1)};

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
/* 2^x for x in octaves Q16 -> Q16 (saturates) */
static inline uint32_t ju8_exp2(int32_t x)
{
    int32_t n = x >> 16;
    uint32_t fr = (uint32_t)x & 0xFFFFu, i = fr >> 10, a = JU8_EXP2[i], v = a + (((JU8_EXP2[i + 1u] - a) * (fr & 1023u)) >> 10);
    if (n >= 14)
        return 0x7FFFFFFFu;
    if (n >= 0)
        return v << n;
    return n <= -31 ? 0u : v >> -n;
}
/* the phase increment of 440 Hz x 2^o (o octaves Q16) */
static inline uint32_t ju8_inc(int32_t o)
{
    int32_t n = o >> 16;
    uint32_t fr = (uint32_t)o & 0xFFFFu, i = fr >> 10, a = JU8_INC[i], v = a + (((JU8_INC[i + 1u] - a) * (fr & 1023u)) >> 10);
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
    int32_t p = (int32_t)(ph >> 8);
    return p < (1 << 23) ? JU8_ONE24 - 4 * p : 4 * p - 3 * JU8_ONE24;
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
#define JU8_SMOOTH(x, tg) ((x) += ((tg) - (x)) > 0 ? (((tg) - (x)) * 5 + 63) >> 6 : (((tg) - (x)) * 5) >> 6)   /* (gets there) */
static void ju8_block(track_t *t)
{
    ju8_part_t *P = JU8_PART(t);
    const int16_t *p = t->p;
    int32_t r = clamp(p[J8_RES], 0, 127), x = clamp(p[J8_XMOD], 0, 127), mx = clamp(p[J8_MIX], 0, 127);
    int32_t cut = clamp(p[J8_CUT], 0, 127) << 16, hpf = clamp(p[J8_HPF], 0, 127) << 16;
    int32_t res = r * (178011 + 2603 * r);          /* k = 3.85 x (0.35 + 0.65 x), Q24 */
    int32_t mix = mx >= 127 ? 65536 : mx * 516, xm = (x * x * 3641) >> 8;   /* 3.5 x^2 octaves, Q16 */
    int32_t pw = clamp(p[J8_PW], 0, 127) * 516;
    int32_t flfo = clamp(p[J8_FLFO], 0, 127) << 16, fenv = clamp(p[J8_FENV], 0, 127) << 16;
    P->lfo = mulq15(t->lfo_val, t->lfo_fade);
    P->wph += (uint32_t)(5.5 * 4294967296.0 / FS) * CTL;
    P->wheel = t->mw ? (osc_sine(P->wph) * (int32_t)t->mw * 43) >> 16 : 0;   /* +-50 cents at 127 */
    if (!P->init) {
        P->init = 1;
        P->cut = cut, P->hpf = hpf, P->mix = mix, P->xm = xm, P->pw = pw, P->res = res;
        P->flfo = flfo, P->fenv = fenv;
        return;
    }
    JU8_SMOOTH(P->cut, cut);
    JU8_SMOOTH(P->hpf, hpf);
    JU8_SMOOTH(P->mix, mix);
    JU8_SMOOTH(P->xm, xm);
    JU8_SMOOTH(P->pw, pw);
    JU8_SMOOTH(P->res, res);
    JU8_SMOOTH(P->flfo, flfo);
    JU8_SMOOTH(P->fenv, fenv);
}

#define JU8_CENTS_OCT(cq) ((int32_t)(((int64_t)(cq) * 3495) >> 22))   /* cents Q16 -> octaves Q16 */
static void ju8_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    ju8_part_t *P = JU8_PART(t);
    ju8_voice_t *s = ju8_voice(t, v);
    const uint32_t vi = (uint32_t)(v - t->v) & 7u;
    const int32_t lfo = P->lfo;                     /* Q15 */
    const uint32_t dest = (uint32_t)p[J8_DEST] % 3u, v2md = (uint32_t)p[J8_V2MD] % 3u, fsel = (uint32_t)p[J8_FSEL];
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
    base = (((m->pitch16 - 69 * 16) * 21845 + 32) >> 6) + m->fine * 23;
    {
        int32_t dl = clamp(p[J8_VLFO], 0, 127), de = clamp(p[J8_VENV], 0, 127);
        lfoO = ((lfo * ((dl * dl * 3121) >> 11)) >> 12) + P->wheel;                   /* 3 x^2 octaves */
        envO = (e1 * ((de * de * 5201) >> 12)) >> 11;                                  /* 5 x^2 */
    }
    m1 = dest == 2u ? 0 : lfoO + envO;
    m2 = dest == 1u ? 0 : lfoO + envO;
    o1 = base + m1 + JU8_CENTS_OCT(JU8_TP1[vi] + s->drift1);
    {
        int32_t semi = clamp(p[J8_TUN2], -24, 24), fine = (clamp(p[J8_FINE], -50, 50) * 3495) >> 6;
        if (v2md == 2u)                             /* LOW FREQ: a fixed rate, whatever the key */
            o2 = JU8_C(-10.7814) + (semi + 24) * 10923 + fine * 4 + m2;
        else
            o2 = base + (semi * 65536) / 12 + fine + m2 + JU8_CENTS_OCT(JU8_TP2[vi] + s->drift2);
    }
    inc1 = ju8_inc(o1);
    inc2 = ju8_inc(o2);

    /* the VCF's cutoff: log2(fc) = 4 + 10.2877 CUT / 127 + the modulation (Q16 octaves) */
    {
        int32_t env4f = fsel & 1u ? e1 : m->envq15;
        int32_t de = ju8_mulq(P->fenv, 4644, 16), dl = P->flfo >> 8;                     /* 9 x octaves; 4 x^2 */
        lg = (4 << 16) + ju8_mulq(P->cut, 5309, 16) + ((env4f * (de >> 5)) >> 10) + ((lfo * ju8_mulq(dl * dl, 4161, 27)) >> 12) +
             /* KEY FOLLOW, 1.2 KEY / 127 octaves an octave from C4: by the key (RANGE, P_TRANS, moves the VCOs alone) */
             ju8_mulq(((yei_key16(t, v) - p[P_TRANS] * 16 - 60 * 16) * 21845) >> 6, clamp(p[J8_FKEY], 0, 127) * 619, 16) +
             ((m->cutoff * 5309) >> 8) +            /* the host's: ENV > FLT, LFO > FLT, the accent, the matrix */
             JU8_CENTS_OCT(JU8_TC[vi] + s->driftc);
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
    pwNew = (uint32_t)clamp(32768 - pwv - (((m->shape - (64 << 8)) * 29) >> 4), 3277, 62259) << 16;

    if (s->fresh) {                                 /* a voice starting from silence: no ramp from old values */
        s->fresh = 0;
        s->inc1 = inc1, s->inc2 = inc2, s->g = gNew, s->a = aNew, s->b = bNew, s->hp = hpNew, s->pw = pwNew;
        s->tap = tapTo;
    }
    /* the SLOPE switch on a sounding voice: the two taps cross over four blocks (3 ms), not in one sample (a click) */
    tapNew = s->tap + clamp(tapTo - s->tap, -(1 << 28), 1 << 28);
    {
        const int w1 = JU8_W1[(uint32_t)p[J8_WAV1] & 3u], w2 = JU8_W2[(uint32_t)p[J8_WAV2] & 3u];
        const int sq1 = ((uint32_t)p[J8_WAV1] & 3u) == 3u, sync = v2md == 1u && w2 != J8W_NOISE;
        const int32_t xm = P->xm, mix2 = clamp(P->mix, 0, 65536) << 14, mix1 = (1 << 30) - mix2;   /* Q30 */
        /* the output's tap: 0 the fourth stage, 1 the second, 2 on the way (kept in the voice, off the loop's
         * registers: a few blocks in a session) */
        const int xmOn = xm > 33, tapMode = tapNew != s->tap ? 2 : s->tap != 0;
        /* what a patch does not use is not computed: a VCO the mixer has shut (VCO-2 still bends VCO-1 with XMOD on,
         * VCO-1's phase still syncs VCO-2), the feedback's sum with the resonance at 0 (then a = 1: u = x) */
        const int use1 = mix1 > 0, use2 = mix2 > 0 || xmOn, resOn = (bNew | s->b) != 0 || s->a != 1 << 28;
        const int32_t vca0 = m->amp0 * JU8_VCA, dV = ((m->amp1 - m->amp0) * JU8_VCA) >> 5;
        const int32_t dI1 = ((int32_t)inc1 - (int32_t)s->inc1) >> 5, dI2 = ((int32_t)inc2 - (int32_t)s->inc2) >> 5;
        const int32_t dG = (gNew - s->g) >> 5, dA = (aNew - s->a) >> 5, dB = (bNew - s->b) >> 5, dH = (hpNew - s->hp) >> 5;
        const uint32_t dP = (uint32_t)((int32_t)(pwNew - s->pw) >> 5);            /* unsigned: 50 % is 2^31 */
        int32_t i1 = (int32_t)s->inc1, i2 = (int32_t)s->inc2, G = s->g, a = s->a, b = s->b, hpG = s->hp;
        int32_t vca = vca0, o2Last = s->o2, z1 = s->z[0], z2 = s->z[1], z3 = s->z[2], z4 = s->z[3], hpz = s->hpz, nxt2 = s->nxt2;
        uint32_t pw = s->pw, ph1 = s->ph1, ph2 = s->ph2;

        s->dtap = (tapNew - s->tap) >> 5;
        if (!use2)
            nxt2 = 0;
        /* the products below are high words (ju8_mulh) of operands scaled up to fit: "x 2 + 1" after a Q31
         * coefficient is the result in Q24 to the nearest odd value, so a filter's state settles around 0 and not
         * below it (a truncated product pulls every state down: DC at a low cutoff) */
        for (i = 0; i < n; i++) {
            int32_t s1, s2, x, hv, hl, u, y, y2, vv;
            uint32_t incm, old;
            i1 += dI1, i2 += dI2, G += dG, a += dA, b += dB, hpG += dH, vca += dV, pw += dP;

            /* VCO-1, with cross modulation from VCO-2's last output */
            incm = (uint32_t)i1;
            if (xmOn) {
                uint64_t w = ((uint64_t)incm * ju8_exp2(ju8_mulq(xm, o2Last, 24))) >> 16;
                incm = w > JU8_MAXINC ? JU8_MAXINC : (uint32_t)w;
            }
            old = ph1;
            ph1 += incm;
            s1 = use1 ? ju8_wave(w1, ph1, incm, sq1 ? 0x80000000u : pw) : 0;

            /* VCO-2, hard-synced to VCO-1; its output is one sample late so the sync's step can be corrected */
            if (!use2) {
                s2 = 0;
                ph2 += (uint32_t)i2;
            } else if (w2 == J8W_NOISE) {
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

            /* the mixer into the HPF (a one-pole TPT high-pass); the pulses carry no DC */
            x = ju8_mulh(s1 * 4, mix1) + ju8_mulh(s2 * 4, mix2);
            hv = ju8_mulh(x - hpz, hpG) * 2 + 1;
            hl = hv + hpz;
            hpz = hl + hv;
            x = (x - hl) >> 1;

            /* the VCF: four OTA integrators in series, the feedback from the fourth with no delay */
            u = x;
            if (resOn) {
                int32_t S = z4 + ju8_mulh(G, z3 + ju8_mulh(G, z2 + ju8_mulh(G, z1) * 2) * 2) * 2;
                u = ju8_mulh(x * 16, a) - ju8_mulh(S, b) * 8;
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
        s->ph1 = ph1, s->ph2 = ph2, s->nxt2 = nxt2, s->o2 = o2Last;
        s->z[0] = z1, s->z[1] = z2, s->z[2] = z3, s->z[3] = z4, s->hpz = hpz;
        if (n == CTL) {                             /* a whole block: the ramps reached the new values */
            s->inc1 = inc1, s->inc2 = inc2, s->g = gNew, s->a = aNew, s->b = bNew, s->hp = hpNew, s->pw = pwNew;
            s->tap = tapNew;
        } else {                                    /* a shorter one: where they got to (the tap: in the loop) */
            s->inc1 = (uint32_t)i1, s->inc2 = (uint32_t)i2, s->g = G, s->a = a, s->b = b, s->hp = hpG, s->pw = pw;
        }
    }
}

/* the patches: Mini-Ju08's 64 (ju_presets.h, by Stephane Schmitz), converted to the Yei's parameters by
 * tools/gen_j8_presets.py. preset_t holds what Felucca loads (ui.c apply_preset_to: the engine's eight, ENV-2, the
 * sends); ju8_x_t the rest, set by ju8_preset_x at the end of the load (engines.c yei_preset_x) */
typedef struct {
    uint8_t e1[4];                                  /* ENV-1: A D S R */
    uint8_t fkey, vlfo, venv, pwmd, pw, slope, flfo, fenv, hpf, dest, v2md, fsel;
    uint8_t lrate, lfade, lwave, ldamp, level, voice, detune;
    int8_t trans;
} ju8_x_t;
#include "ju8_presets.h"

static void ju8_preset_x(int16_t *p, uint32_t pi)
{
    const ju8_x_t *x = &JU8_X[pi % NELEM(JU8_X)];
    p[J8_E1A] = x->e1[0], p[J8_E1D] = x->e1[1], p[J8_E1S] = x->e1[2], p[J8_E1R] = x->e1[3];
    p[J8_FKEY] = x->fkey, p[J8_VLFO] = x->vlfo, p[J8_VENV] = x->venv, p[J8_PWMD] = x->pwmd, p[J8_PW] = x->pw;
    p[J8_SLOPE] = x->slope, p[J8_FLFO] = x->flfo, p[J8_FENV] = x->fenv, p[J8_HPF] = x->hpf, p[J8_DEST] = x->dest;
    p[J8_V2MD] = x->v2md, p[J8_FSEL] = x->fsel;
    p[P_LRATE] = x->lrate, p[P_LFADE] = x->lfade, p[P_LWAVE] = x->lwave, p[P_LD_AMP] = x->ldamp;
    p[P_LEVEL] = x->level, p[P_VOICE] = x->voice, p[P_DETUNE] = x->detune, p[P_TRANS] = x->trans;
}

static const engine_t ENG_JU8 = {
    .name = "J-8",
    .page_title = {"VCO", "VCF+MIX"},
    .edit = {
        {"WAV1", F_ENUM, 0, 3, 1, N_JU8_W1, 0},
        {"WAV2", F_ENUM, 0, 3, 1, N_JU8_W2, 0},
        {"TUN2", F_INT, -24, 24, 0, 0, "st"},
        {"FINE", F_INT, -50, 50, 5, 0, "ct"},
        {"CUT", F_CUTOFF, 0, 127, 100, 0, 0},
        {"RES", F_PCT, 0, 127, 0, 0, 0},
        {"MIX", F_PCT, 0, 127, 64, 0, 0},
        {"XMOD", F_PCT, 0, 127, 0, 0, 0},
    },
    .presets = JU8_PRESETS,
    .npresets = NELEM(JU8_PRESETS),
    .knob = {P_E4, P_E5, P_ATK, P_REL},
    .poly = 8,                     /* eight voices (tests/yei_j8_test.c: a voice is about JUNO's heaviest) */
    .note_on = ju8_note_on,
    .render = ju8_render,
    .amp = ju8_amp,
    .block = ju8_block,
    .mem = sizeof(ju8_part_t),
};
