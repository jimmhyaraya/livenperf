/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* J-OBX, the engine LIVEnPERF and the J Edition share (README.md). Origin: the J Edition's eng_obx.c (0.6.4), written
 * for it from scratch, in fixed point. Inspired by a classic 1980 eight-voice American polysynth: two oscillators a
 * voice (each a saw or a pulse, always one of them: its voice card has one line an oscillator to choose; the second synced to the first, its pitch swept by the filter
 * envelope), noise, a 2-pole (12 dB) state-variable low-pass, its signature, or a 4-pole (24 dB) one, a filter
 * envelope of its own beside the amplitude's, one LFO to the pitch, the pulse width and the filter, UNISON, and the
 * voices never quite alike: each a little off in pitch and cutoff, and wandering (DRIFT).
 *
 * The values (the host defines each as its parameter's id, before the include):
 *   OBX_WAV1 WAV2  0..3 TRI SAW PLS S+P (bit 0 the saw, bit 1 the pulse). The original has SAW and PLS alone; TRI (neither)
 *                  and S+P are this engine's, for sounds of before: no pad gives them
 *   OBX_FRQ2       oscillator 2 above oscillator 1, semitones (-24 .. +36); OBX_DET .. and cents (0 .. 60)
 *   OBX_CUT RES    0..127 (neither mode self-oscillates, as the original)
 *   OBX_MIX        0 oscillator 1 alone, 64 both at full level, 127 oscillator 2 alone
 *   OBX_FENV       the filter envelope's amount to the cutoff, -64..63 (full: 94 steps, 6.7 octaves)
 *   OBX_FATK FDEC FSUS FREL   the filter envelope: an ADSR, the attack an RC's curve (towards 1.3, cut at 1), times as
 *                  the amplitude envelope's (ENV_EXP)
 *   OBX_TRK        the cutoff's keyboard tracking, 0 .. 127: none .. 1 : 1 (by the key: P_TRANS does not move the filter)
 *   OBX_SYNC       oscillator 2 hard-synced to oscillator 1 (0 / 1)
 *   OBX_NOISE      noise into the filter, its level, 0..127
 *   OBX_PW         the pulses' width, -64..63 (0 the square)
 *   OBX_LDST       the oscillators the LFO's vibrato and PWM reach: 0 both, 1 oscillator 1, 2 oscillator 2
 *   OBX_DRIFT      0..127: a fixed offset per voice of each oscillator's pitch (full: +-8 cents) and of the cutoff (+-5
 *                  steps), and a slow wander of the pitch (+-4 cents, 0.07 .. 0.27 Hz, each its own)
 *   OBX_POLE       0: the 2-pole filter, 1: the 4-pole
 *   OBX_HW         (JE_OLD_LAW only) 1: the laws below; 0: 0.6.3's, for what the J Edition saved before; 2: those of 1, and
 *                  each voice at its own place across the stereo (the host's OBX_LEFT looks at it)
 * and these macros (defaults: the J Edition's where one is given):
 *   OBX_MEM(t)       the part's memory, sizeof(obx_part_t)
 *   OBX_SWEEP(p)     the filter envelope to oscillator 2's pitch, 1/7 semitone a unit (0..254)
 *   OBX_LFO_PIT(l,d) what voice.c's LFO > PIT adds to the pitch, exactly, 1/4096 semitone (l the LFO Q15, d the depth)
 *   OBX_MW(t)        the MOD wheel, 0..127, for a vibrato made here (0: voice.c makes it)
 *   OBX_LEFT(t)      a second buffer for each voice's own place (OBX_PL), or 0 for this sound; undefined: not built.
 *                    out has every voice whole either way. OBX_PLACE(q): what goes there of a voice whose left part is
 *                    q, Q15 (default q itself: the left side)
 *   OBX_POLE_FADE    1: OBX_POLE moved under a sounding voice fades over a block here, 0: the host sees to it
 *   OBX_SOFT         1: obx_soft is the .amp hook (voice.c does not hold a level's fall back), 0: obx_amp
 * The host gives the filter no envelope of its own (engine_t.fenv 0) and no accent: the original has no velocity.
 *
 * The laws, by the original's service manual (3rd ed., June 1982):
 *   filter envelope   its amplifier (a 3080, 104 mV at its input) flattens the top: tanh(2 e) / tanh(2). Half way
 *                     down the filter is still 79 % open, then it shuts fast. The sweep of oscillator 2 the same
 *   volume            the envelope drives a transistor through 24K: nothing under its 0.6 V, 12 % of the envelope; a
 *                     tail is at -40 dB in 2.3 time constants, not 4.6, and the voice is free there (obx_amp)
 *   2-pole RES        the damping falls almost in a line (1.74 1.45 1.04 0.44 .. 0.05, the trimmer's "just below
 *                     oscillation"); two diodes hold it back only past ~1.9 times one saw's top
 *   4-pole            nothing gives back the low end RES takes; its input is 2.15 times the 2-pole's; k 0.41 .. 3.9
 *   LFO SQUARE        a diode cuts its negative half: the filter and the pulse width go up and back, the pitch down
 *   NOISE             pink
 *   places            the original has a pan trimmer on each voice card, set by hand: a voice has its own place, not
 *                     left and right by turns
 * The vibrato is the engine's own sum: voice.c's LFO > PIT part is taken out again and put back squared and fine (1/256
 * semitone): 63 still an octave, 8 a fifth of a semitone, 4 five cents, so the knob's low end is a string player's
 * vibrato. The MOD wheel (OBX_MW) adds a 5.5 Hz vibrato, +-50 cents at 127.
 *
 * The DSP (the damping, the 4-pole's gains and the noise: the old law's; the manual's above):
 *   oscillators  band-limited saws (dsp.c's polyBLEP), the pulse two of them (1.5x: a little over the saw, as the
 *                chip's), the triangle plain. SYNC: oscillator 2 restarts where oscillator 1 wrapped, inside the
 *                sample (a divide a cycle), and the step that makes is band-limited too: its polyBLEP before the
 *                step goes into the sample before (the mix runs one sample late for it)
 *   mixer        each oscillator at half scale, MIX's gains ramped over the block; another wave on a sounding
 *                voice: the old one down to 0 in a block, the new one up in the next (no click)
 *   drive        tanh of half the mix: the two saws' peaks a little rounder, one oscillator all but clean
 *   12 dB        the trapezoidal (zero-delay) state-variable filter, its low-pass output: v1 = a1 (ic1 + g v3),
 *                v2 = ic2 + g v1 (Simper). Coefficients Q16 on signals << 7, held doubled (obx_hi): a slow sweep at a low cutoff
 *                neither steps nor sticks. Damping 1.8 .. 0.12 (Q 0.55 .. 8), exponential in RES, and more of it the
 *                louder the band-pass is (0.6.3: + 0.5 at the drive's full scale, with its square; the original's
 *                transconductance amplifiers giving way): two oscillators round and hold back the resonance one alone
 *                lets ring
 *   24 dB        four one-pole stages (TPT), the feedback solved with no delay (u = (x - k S) / (1 + k G^4)): the
 *                resonance stays in tune and stable up to the top; k 0 .. 3.6, half of the low end it takes given
 *                back. The feedback saturates (0.6.3: tanh), so a loud resonance does not run away from the note
 *   cutoff       tan(pi fc / FS) by the pitch table (30 Hz .. 16 kHz) and tan's series (obx_g); when it moves, four
 *                times a block (every 8 samples), in between the blocks' values
 * Voice state: ph[0] ph[1] the oscillators, ph[2] OBX_SOFT's levels; s[0..3] the filter, doubled (12 dB: s[0] s[1];
 * kept over a retrigger), s[4] the filter envelope (Q24) and two flags, s[5] the last block's cutoff + 1 (0: none), s[6] the mix's
 * last sample, s[7] the pink noise's low-pass. The part's state (the gains' ramps, the knobs' glides, the LFO as voice.c
 * used it, the drift's clock, the noise) in OBX_MEM. */

#ifndef OBX_SWEEP
#define OBX_SWEEP(p) (2 * clamp((p)[OBX_PENV], 0, 127))
#endif
#ifndef OBX_LFO_PIT
#define OBX_LFO_PIT(l, d) ((((l) * (d) * 3) >> 15) * 256)
#endif
#ifndef OBX_MW
#define OBX_MW(t) (t)->mw
#endif
/* OBX_LEVER(t) 1: the original's modulation panel (service manual [54]) in place of that vibrato, and the bender. The host gives
 *   OBX_BEND(t)    the bender, +-3072 (1/256 semitone: an octave, trimmed at 1.000 V), 0 on a layer LEVERS leaves out
 *   OBX_MWL(t)     the MOD lever, 0 .. 127, linear; OBX_MRATE, OBX_MDEP, OBX_MSW: the parameters, of OBX_LP(t)
 *   OBX_MSW        bits: 1 PULL FOR SAW, 2 PULL ON, 4 8 MOD to oscillator 1 and 2, 16 BEND's OSC 2 ONLY, 32 NARROW (0.167 V: two)
 *   OBX_MPH(t)     where its phase is kept, OBX_MOWN(t) 1: this part moves it (one oscillator for the two layers)
 * Its oscillator: an integrator (1.5M, .1 uF) between thresholds of 10K / 100K: 16.7 Hz with RATE up, 0.1 Hz down (50K and 300
 * ohms), whatever the supply. SAW: the triangle and its inverse by turns, so twice the rate, all on one side: the pitch up
 * and back at once. The lever's 82K against 100K and 390K, times 11: 8.8 semitones each way; DEPTH's 390K is another way in,
 * 1.85, that PULL ON connects: with it off DEPTH does nothing. Both by the bend's gain, whose resistors have no value on the
 * drawing (*): 51.1K, a tenth of the 511K of MOD's, is taken. All to be heard */
#ifndef OBX_LEVER
#define OBX_LEVER(t) 0
#define OBX_BEND(t) 0
#define OBX_MWL(t) 0
#define OBX_LP(t) (t)->p
#define OBX_MRATE OBX_LDST
#define OBX_MDEP OBX_LDST
#define OBX_MSW OBX_LDST
#define OBX_MPH(t) (&obx_part(t)->vib)
#define OBX_MOWN(t) 1
#endif
#ifndef OBX_SOFT
#define OBX_SOFT 0
#endif
#ifndef OBX_POLE_FADE
#define OBX_POLE_FADE 1
#endif
/* OBX_MAN(p) 1: this sound has the original's own controls and the parts of its circuit the laws above left out (service manual,
 * the pages in brackets); the host then gives OBX_SW, the switches, and OBX_FRQ1, oscillator 1's semitones over the key + 60:
 *   OBX_SW         bits: 1 oscillator 1 into the filter, 2 oscillator 2, 4 that one HALF (7.1 dB less), 8 the LFO to the filter
 *   OBX_LDST       bits: 1 2 the LFO to oscillator 1's and 2's pitch, 4 8 the PWM to 1 and 2. OBX_MIX and the host's LFO > FLT
 *                  are not looked at
 *   OBX_FRQ2       .. from the key too, not from oscillator 1
 *   LFO > PIT      the one DEPTH, 0 .. 63: at 63 +-6.2 semitones and +-4.2 octaves of cutoff, both with its square
 *   2-pole input   straight in, no tanh (its two diodes stay)
 *   output         obx_out on the voices' sum (and on the left buffer): 150K with 100 pF [44] and 10K with .001 uF [45], 10.6
 *                  and 15.9 kHz. Within 0.05 dB of the two up to 14 kHz
 * The volume's attack, an RC's curve as the filter's, is the host's. */
#ifndef OBX_MAN
#define OBX_MAN(p) 0
#define OBX_SW OBX_LDST
#define OBX_FRQ1 OBX_LDST
#endif
#if JE_OLD_LAW
#define OBX_LAW(p) ((p)[OBX_HW] != 0)
#else
#define OBX_LAW(p) 1u
#endif

#define OBX_FE_VAL 0x1FFFFFF           /* s[4]: the filter envelope, Q24 (up to 1 << 24) */
#define OBX_FE_ATK (1 << 25)           /* .. in its attack */
#define OBX_FE_P4 (1 << 26)            /* .. the filter the states are the 4-pole's */
#define OBX_FE_TOP 21810381            /* the attack's target: 1.3 (Q24) */
#define OBX_CGL 256                    /* CUT's glide, q8 a block (as JE_CGL: a CC's jump takes ~90 ms) */
#define OBX_RGL 512                    /* RES's: ~45 ms */
#define OBX_FGL 170                    /* FENV's: the cutoff under it no faster than under CUT (x 1.5) */
#define OBX_GST 4096                   /* a gain's (MIX): Q15 a block, 6 ms the whole way */
#define OBX_DIO 1911000                /* where the 2-pole filter's diodes start (its states: << 7) */
#define OBX_VIB 17140913u              /* the MOD wheel's vibrato: 5.5 Hz (a turn = 2^32, a block = CTL samples) */

/* the part's state (OBX_MEM: zeroed when another engine's was there) */
typedef struct {
    uint8_t on, w[2];                  /* set up; the waves sounding (WAV1 / WAV2 once the old one faded) */
    int32_t ga[2], gb[2];              /* the oscillators' gains at the block's start and end (Q15) */
    int32_t cutg, resg, feg;           /* CUT, RES and FENV where they glide (q8) */
    int32_t lfo, lfo_used;             /* the LFO as voice.c takes it next block, and as it did this one (Q15) */
    uint32_t tick;                     /* blocks: the drift's clock */
    uint32_t vib;                      /* the MOD wheel's vibrato: its sine's phase */
    int32_t nz;                        /* the noise: one generator a part, its voices draw from it one after the other */
    int32_t oz[2][2];                  /* obx_out's: the sum's and the left buffer's last in and out */
    int32_t nzv[NVOICE];               /* .. where each voice's draws start this block (OBX_SPLIT) */
    /* what the voices share this block (obx_block) */
    int32_t k[2];                      /* RES: the 2-pole's damping (Q14), the 4-pole's feedback (Q14) */
    int32_t pit[2], fin[2], pe2;       /* each oscillator's pitch over the voice's: 1/16 semitones, 1/4096ths; and 2's in
                                        * 1/256 semitones, the sweep to be added */
    int32_t pw[2];                     /* .. its pulse's width over m->shape */
    int32_t cut, sweep, trk, drift;    /* CUT with the LFO's law; OBX_SWEEP; TRK x 151; DRIFT */
} obx_part_t;
static inline obx_part_t *obx_part(const track_t *t) { return (obx_part_t *)OBX_MEM(t); }

/* the voices' differences (OBX_DRIFT), by the voice's number: oscillator 1's and 2's pitch, the cutoff (+-64) and the
 * wander's rate (a turn's part a block) */
static const int8_t OBX_DP1[NVOICE] = {-23, 41, 7, -52, 30, -11, 58, -37};
static const int8_t OBX_DP2[NVOICE] = {35, -18, -49, 22, -60, 47, -5, 12};
static const int8_t OBX_DC[NVOICE] = {18, -44, 55, -9, -30, 39, -62, 25};
static const uint32_t OBX_WR[NVOICE] = {218162u, 380225u, 289844u, 529822u, 455024u, 641917u, 835249u, 719935u};

#ifdef OBX_LEFT
/* where each voice stands: the part of it that is on the left, Q15, 16384 (1 - x) of x = -0.8 0.9 0.45 -1.2 1.1 -1.05
 * 1.15 -0.55, 1 being the host's own full place on the right, the voices in the order they are taken. The eight add up
 * to 0 (UNISON; over its detune too), the middle of any 3 or 4 in a row is within 0.4; their rms is 0.94 */
#ifndef OBX_PLACE
#define OBX_PLACE(q) (q)
#endif
static const int32_t OBX_PL[NVOICE] = {OBX_PLACE(29491), OBX_PLACE(1638), OBX_PLACE(9011), OBX_PLACE(36045),
                                       OBX_PLACE(-1638), OBX_PLACE(33587), OBX_PLACE(-2458), OBX_PLACE(25395)};
#endif

/* how far wave w's fundamental runs ahead of its phase (a turn = 2^32); pw: PW, for the pulse (its middle) */
static uint32_t obx_lead(uint32_t w, int32_t pw)
{
    return !w ? 1u << 31 : w == 2u ? (1u << 30) + (uint32_t)(clamp(pw, -58, 58) * 16777216) : 1u << 30;
}
/* where a note from silence starts oscillator 2 against 1: its fundamental 1/8 .. 1/5 of a turn away, each voice its
 * own (never opposite: the same key gave up to 10 dB of difference), on the side its detune comes from, so they pass
 * each other first and cancel late */
static uint32_t obx_ph2(const int16_t *p, uint32_t vi)
{
    uint32_t d = (1u << 29) + vi * 50000000u;
    int32_t f = p[OBX_DET] * 127 * 64 + (OBX_DP2[vi] - OBX_DP1[vi]) * clamp(p[OBX_DRIFT], 0, 127) * 8;
    return obx_lead((uint32_t)p[OBX_WAV1] & 3u, p[OBX_PW]) - obx_lead((uint32_t)p[OBX_WAV2] & 3u, p[OBX_PW]) + (f > 0 ? 0u - d : d);
}

static void obx_note_on(track_t *t, voice_t *v)
{
    uint32_t i, any = 0;
    if (!v->env && !v->env_out) {                     /* a fresh note */
        v->ph[2] = 0;
        v->ph[0] = 0;
        v->ph[1] = obx_ph2(t->p, (uint32_t)(v - t->v) % NVOICE);
        v->s[0] = v->s[1] = v->s[2] = v->s[3] = 0;
        v->s[4] = t->p[OBX_POLE] ? OBX_FE_P4 : 0;
        v->s[5] = v->s[6] = 0;
        for (i = 0; i < NVOICE; i++)
            any |= &t->v[i] != v && t->v[i].active;
        if (!any)
            obx_part(t)->on = 0;                      /* the first of a phrase: the glides from the knobs (obx_block) */
    }
    v->s[4] |= OBX_FE_ATK;                            /* the filter envelope: its attack, from where it is */
    obx_part(t)->lfo = mulq15(t->lfo_val, t->lfo_fade);   /* (a phrase's first note set the LFO's DELAY off again) */
}

/* the wave w at phase ph, plain: the step SYNC makes is measured on it */
static inline int32_t obx_naive(uint32_t w, uint32_t ph, uint32_t pw)
{
    int32_t s = (int32_t)(ph >> 16) - 32768, q;
    if (!w)
        return osc_tri(ph);
    if (w == 1u)
        return s;
    q = (s - ((int32_t)((ph + pw) >> 16) - 32768)) >> 1;
    q += q >> 1;
    return w == 2u ? q : s + q;
}
/* the pulse's width of a shape (0..127 << 8, 64 << 8 the square): 4 % .. 96 % */
static inline uint32_t obx_pw(int32_t sh)
{
    return 0x80000000u + (uint32_t)(clamp(sh - (64 << 8), -15000, 15000) * 131072);
}

/* the upper half of a long multiply: no 64-bit shift. A state held doubled times k << 15 (k Q16, 0 .. 65535) is dsp.c
 * mulq16 of the state and k, to the bit: the filters' loops */
static inline int32_t obx_hi(int32_t a, int32_t k) { return (int32_t)(((int64_t)a * k) >> 32); }
/* .. unsigned: a times the fraction k (Q32), dsp.c mulq16 of a and k >> 16 */
static inline uint32_t obx_uhi(uint32_t a, uint32_t k) { return (uint32_t)(((uint64_t)a * k) >> 32); }

/* g = tan(pi fc / FS), Q24, of a cutoff 0..127 << 8 (30 Hz .. 16 kHz, as CUTOFF_HZ): the cutoff as a pitch (30 Hz is
 * 360.1 sixteenths of a semitone, a step 13.695 of them) through the pitch table, the fraction of a sixteenth too,
 * then tan's series x + x^3 / 3 + 2 x^5 / 15 + 17 x^7 / 315; past x = 0.5 (7 kHz) by the half angle, 2 t / (1 - t^2)
 * (a divide). Within 0.03 % all the way, never falling */
static int32_t obx_g(int32_t cut)
{
    uint32_t q = (uint32_t)clamp(cut, 0, 127 << 8) * 3506u + 6554u, p = 360u + (q >> 16), inc;
    uint32_t x, x2, t, half = 0;
    inc = p > 2047u ? pitch_inc(p - 192u) << 1 : pitch_inc(p);
    inc += obx_uhi(obx_uhi(inc, q << 16), 237u << 16);     /* (2^(1/192) - 1 = 237 / 65536) */
    x = obx_uhi(inc, 804u << 16) + (inc >> 18);       /* pi inc / 2^32, Q24 */
    if (x > 1 << 23)
        half = 1, x >>= 1;
    x2 = ((x >> 9) * (x >> 9)) >> 14;                 /* x^2, Q16 (x < 0.58) */
    x2 <<= 16;
    t = obx_uhi(x, x2);                               /* x^3 */
    x += t / 3u;
    t = obx_uhi(t, x2);                               /* x^5 */
    x += t * 2u / 15u;
    x += obx_uhi(t, x2) * 17u / 315u;                 /* x^7 */
    if (half) {
        t = ((x >> 9) * (x >> 9)) >> 6;               /* t^2, Q24 */
        x = ((x << 8) / (((1u << 24) - t) >> 9)) << 8;
    }
    return (int32_t)x;
}

/* the 12 dB filter's damping (Q12) of RES 0..127 << 8: the manual's 1.74 1.45 1.04 0.44, and 0.05 (the original: ~0) */
static inline int32_t obx_k2(int32_t res, uint32_t hw)
{
    static const int16_t KM[5] = {7127, 5939, 4260, 1802, 205};
#if JE_OLD_LAW                                          /* (1.8 .. 0.12, a factor 2 every quarter of the way) */
    static const int16_t KO[5] = {7400, 3700, 1850, 925, 480};
    const int16_t *K = hw ? KM : KO;
#else
    const int16_t *K = KM;
#endif
    int32_t i = clamp(res, 0, (127 << 8) - 1) * 4 / (127 << 8), f = res * 4 - i * (127 << 8);   /* f: 0 .. 127 << 8 */
    return K[i] + (K[i + 1] - K[i]) * (f >> 5) / 1016;
}

/* the voice's level from its envelope (the .amp hook, Q15): the transistor's, 1.12 e - 0.12 with a parabola for
 * its corner (within 1.5 dB of the circuit's down to -45, nothing from 7 % on). A released voice at nothing is free */
static int32_t obx_amp(track_t *t, voice_t *v, int32_t adsr)
{
    int32_t x;
#if JE_OLD_LAW
    if (!t->p[OBX_HW])
        return adsr;
#endif
    x = ((adsr * 9175) >> 13) - 3932;
    if (x < 1280)
        x = x <= -1280 ? 0 : (x + 1280) * (x + 1280) / 5120;
    if (!x && v->stage == 3u)
        v->env = v->stage = v->active = 0;              /* (voice.c voice_soft: the last step down is a block's ramp) */
    return x > 32767 ? 32767 : x;
}

#if OBX_SOFT
/* a host whose voice.c does not hold a level's fall back: let go, never from the held level to 0 in less than ~2.2 ms,
 * whatever REL (the Yei's voice_soft). ph[2]: the level when held, and the last one (16 bits each) */
static int32_t obx_soft(track_t *t, voice_t *v, int32_t adsr)
{
    int32_t a = obx_amp(t, v, adsr), a0 = (int32_t)(v->ph[2] & 0xFFFFu), ref = (int32_t)(v->ph[2] >> 16), lo = a0 - ref / 3 - 1;
    if (v->gate) {
        ref = a;
    } else if (v->stage != 4u && a < lo) {            /* (its envelope may be over: one more block) */
        a = lo;
        v->active = 1;
        v->stage = 3;
    }
    v->ph[2] = (uint32_t)ref << 16 | (uint32_t)a;
    return a;
}
#endif

/* once a block, before the part's voices: the oscillators' gains (MIX, and a change of wave: the old one down, then
 * the new one up), the knobs' glides, the LFO's value voice.c made this block's pitch and shape with, and all that is
 * the same for every voice */
static void obx_block(track_t *t)
{
    static const int16_t WG[4] = {32767, 32767, 32767, 21000};   /* (S+P: the two at 0.64) */
    obx_part_t *ps = obx_part(t);
    const int16_t *p = t->p;
    int32_t bal = clamp(p[OBX_MIX], 0, 127), dst = p[OBX_LDST], det = clamp(p[OBX_DET], 0, 60) * 16;
    int32_t res, lv, lp, lq, ls, sq = 0, pe, man = OBX_MAN(p), fl = 0, sw = p[OBX_SW], m1, m2;
    uint32_t k;
    for (k = 0; k < 2u; k++) {
        uint32_t r = (uint32_t)p[k ? OBX_WAV2 : OBX_WAV1] & 3u;
        int32_t tgt = mulq15(clamp((k ? bal : 127 - bal) * 520, 0, 32767), WG[r]), st = OBX_GST;
        if (man)
            tgt = !((sw >> k) & 1) ? 0 : k && (sw & 4) ? (WG[r] * 14418) >> 15 : WG[r];
        if (!ps->on) {
            ps->w[k] = (uint8_t)r;
            ps->gb[k] = tgt;
        }
        ps->ga[k] = ps->gb[k];
        if (ps->w[k] != r) {
            if (ps->ga[k])
                tgt = 0;
            else
                ps->w[k] = (uint8_t)r;
            st = 32767;
        }
        ps->gb[k] = ps->ga[k] + clamp(tgt - ps->ga[k], -st, st);
    }
    if (!ps->on) {
        ps->cutg = p[OBX_CUT] << 8;
        ps->resg = p[OBX_RES] << 8;
        ps->feg = p[OBX_FENV] << 8;
        ps->oz[0][0] = ps->oz[0][1] = ps->oz[1][0] = ps->oz[1][1] = 0;   /* (what a sound cut short left there) */
        ps->on = 1;
    }
    ps->feg += clamp((p[OBX_FENV] << 8) - ps->feg, -OBX_FGL, OBX_FGL);
    {                                                /* (JJ: a knob's click was a step: as je_common.h's je_cut_glide, a ramp of
                                                      * ~37 ms a click, a 32nd of what is left a block on a jump) */
        int32_t d = (p[OBX_CUT] << 8) - ps->cutg, r = (d < 0 ? -d : d) >> 5;
        r = r < 5 ? 5 : r;
        ps->cutg += clamp(d, -r, r);
    }
    ps->resg += clamp((p[OBX_RES] << 8) - ps->resg, -OBX_RGL, OBX_RGL);
    res = clamp(ps->resg, 0, 127 << 8);
    ps->k[0] = obx_k2(res, OBX_LAW(p)) << 2;
    ps->k[1] = 6717 + res * 57181 / (127 << 8);
#if JE_OLD_LAW
    if (!OBX_LAW(p))
        ps->k[1] = (int32_t)((uint32_t)res * 58982u / (127u << 8));
#endif
    ps->tick++;
    ps->lfo_used = ps->lfo;
    ps->lfo = mulq15(t->lfo_val, t->lfo_fade);
    if (OBX_LEVER(t)) {
        const int16_t *q = OBX_LP(t);
        int32_t ms = q[OBX_MSW], bd = OBX_BEND(t), w;
        uint32_t *ph = OBX_MPH(t);
        if (OBX_MOWN(t))
            *ph += ((uint32_t)clamp(q[OBX_MRATE], 0, 127) * 394u + 300u) * 1033u;
        w = ms & 1 ? 1704 + (int32_t)(((*ph << 1) >> 17) * 30835u >> 15) : osc_tri(*ph);
        w = mulq15(w, (OBX_MWL(t) * 2247 + (ms & 2 ? clamp(q[OBX_MDEP], 0, 127) * 472 : 0)) / 127);
        if (ms & 32)
            bd /= 6;
        m1 = (ms & 4 ? w : 0) + (ms & 16 ? 0 : bd);
        m2 = (ms & 8 ? w : 0) + bd;
    } else {
        ps->vib += OBX_VIB;
        m1 = m2 = (sine_i(ps->vib) * (int32_t)OBX_MW(t)) >> 15;
    }

    /* the pitches (1/256 semitone over voice.c's, less its own LFO part: 1/16 semitone steps there): the LFO's vibrato
     * (lq: LFO > PITCH squared, 63 an octave, 8 a fifth of a semitone) on the oscillators it reaches, the MOD wheel's on
     * both, oscillator 2's interval and detune */
    lv = ps->lfo_used;
    lp = OBX_LFO_PIT(lv, p[P_LD_PIT]);
    if (OBX_LAW(p) && p[P_LWAVE] == 3 && !p[P_LPOL])
        sq = lv < 0 ? lv : 0;                           /* (SQUARE: its lower half) */
    ls = ((lv - sq) * p[P_LD_SHP]) >> 7;
    if (OBX_LAW(p) && p[P_LWAVE] == 3 && !p[P_LPOL])
        lv = sq - lv;                                   /* (0 or down) */
    lq = (lv * ((p[P_LD_PIT] * (p[P_LD_PIT] < 0 ? -p[P_LD_PIT] : p[P_LD_PIT]) * 793) >> 10)) >> 15;
    if (man) {                                          /* (the filter's: 15075 at 63, of the upper half with SQUARE) */
        if (sw & 8)
            fl = (mulq15(ps->lfo_used - sq, clamp(p[P_LD_PIT], 0, 63) * clamp(p[P_LD_PIT], 0, 63)) * 15557) >> 12;
        lq = (lq * 529) >> 10;
        dst = (dst & 3) == 1 ? 1 : (dst & 3) == 2 ? 2 : dst & 3 ? 0 : 3;
    }
    pe = m1 + (dst >= 2 ? 0 : lq);
    ps->pe2 = m2 + (dst & 1 ? 0 : lq);
    ps->pit[0] = (pe >> 4) - (lp >> 8) + (man ? (p[OBX_FRQ1] - 60) * 16 : 0);
    ps->fin[0] = (((pe & 15) * 15) >> 4) - (((lp & 255) * 3792) >> 16);
    ps->pit[1] = p[OBX_FRQ2] * 16 + det / 100 - (lp >> 8);
    ps->fin[1] = det % 100 * 2367 / 16000 - (((lp & 255) * 3792) >> 16);   /* (engines.c cents_inc) */
    ps->sweep = OBX_SWEEP(p);
    ps->pw[0] = ps->pw[1] = p[OBX_PW] * 256 - ((sq * p[P_LD_SHP]) >> 7);
    if (man) {
        for (k = 0; k < 2u; k++)
            if (!((p[OBX_LDST] >> (2u + k)) & 1))
                ps->pw[k] = p[OBX_PW] * 256 - ((ps->lfo_used * p[P_LD_SHP]) >> 7);
    } else if (dst == 1 || dst == 2)
        ps->pw[2 - dst] -= ls;
    ps->cut = ps->cutg - ((sq * p[P_LD_FLT]) >> 7) + fl;
    ps->trk = clamp(p[OBX_TRK], 0, 127) * 151;
    ps->drift = clamp(p[OBX_DRIFT], 0, 127);
}

/* dsp.c softclip to the bit, the sign without a branch */
static inline int32_t obx_clip(int32_t x)
{
    int32_t m = x >> 31, y;
    uint32_t a = (uint32_t)((x ^ m) - m);
    if (__builtin_expect(a > 65535u, 0)) {
        y = TANH_Q15[256];
    } else {
        const int16_t *T = &TANH_Q15[a >> 8];
        y = T[0] + (((T[1] - T[0]) * (int32_t)(a & 255u)) >> 8);
    }
    return (y ^ m) - m;
}

/* A wave between its corners is a line: the BLEP reaches only the sample before a wrap (ph >= 2^32 - inc) and the one
 * after it (ph < inc). The steps from ph to the first of those, CTL at most (the divide only when a wrap is near) */
static inline uint32_t obx_far(uint32_t ph, uint32_t inc) { return ~ph >> CTL_LOG2 >= inc ? CTL : ~ph / inc; }

/* dsp.c osc_saw to the bit, for a phase that may be at its corner (inc >= 2^15: any note's) */
static inline int32_t obx_saw(uint32_t ph, uint32_t inc)
{
    int32_t s = (int32_t)(ph >> 16) - 32768, x;
    if (ph + inc >= inc * 2u)
        return s;
    if (ph < inc) {
        x = (int32_t)(ph / (inc >> 15));
        return s - x - x + ((x * x) >> 15) + 32768;
    }
    x = (int32_t)(~ph / (inc >> 15));
    return s + x + x - ((x * x) >> 15) - 32768;
}

/* n samples of wave w at the gain g (Q15 << 8, dg more each sample), added to b */
static __attribute__((noinline)) void obx_run(int32_t *b, uint32_t n, uint32_t w, uint32_t ph, uint32_t inc, uint32_t pw,
                                              int32_t g, int32_t dg)
{
    uint32_t x2 = inc * 2u, m, k;
    int32_t *e = b + n, *f, c = -32768, q;
    if (!(g >> 8 | dg))                                 /* (MIX at an end) */
        return;
    if (!w) {
        for (; b < e; b++, ph += inc, g += dg)          /* osc_tri: the phase folded */
            *b += (((int32_t)((ph ^ (uint32_t)((int32_t)ph >> 31)) >> 15) - 32768) * (g >> 8)) >> 16;
        return;
    }
    for (pw += ph; b < e;) {                            /* the pulse: the saw less another PW behind, 1.5x */
        while (ph + inc < x2 || (w != 1u && pw + inc < x2)) {   /* at a corner */
            c = obx_saw(ph, inc);
            if (w != 1u) {
                q = (c - obx_saw(pw, inc)) >> 1;
                c = (w == 3u ? c : 0) + q + (q >> 1);
            }
            *b++ += (c * (g >> 8)) >> 16;
            ph += inc, pw += inc, g += dg;
            if (b == e)
                return;
        }
        m = (uint32_t)(e - b);
        k = obx_far(w != 1u && pw > ph ? pw : ph, inc); /* (the first to wrap) */
        m = k < m ? k : m;
        c = -32768;
        if (w != 1u) {                                  /* (PW has no bits under 2^16: the two saws' distance is one value) */
            q = ((int32_t)(ph >> 16) - (int32_t)(pw >> 16)) >> 1;
            q += q >> 1;
            c = w == 3u ? q - 32768 : q;
        }
        f = b + m;
        k = ph, ph += inc * m, pw += inc * m;
        if (dg) {                                       /* (MIX moving, a wave changing) */
            for (q = w == 2u ? 0 : -1; b < f; b++, k += inc, g += dg)
                *b += ((((int32_t)(k >> 16) & q) + c) * (g >> 8)) >> 16;
        } else if (w == 2u) {
            for (c = (c * (g >> 8)) >> 16; b < f; b++)
                *b += c;
        } else {
            for (q = g >> 8; b < f; b++, k += inc)
                *b += (((int32_t)(k >> 16) + c) * q) >> 16;
        }
    }
}
/* .. of oscillator 2 (ph1, inc2) restarted where 1 (ph0, inc1) wraps; b[-1]: the sample before */
static __attribute__((noinline)) uint32_t obx_sync(int32_t *b, uint32_t n, uint32_t w, uint32_t ph0, uint32_t inc1, uint32_t ph1,
                                                   uint32_t inc2, uint32_t pw, int32_t g, int32_t dg)
{
    uint32_t d = inc1 >> 15, i2 = inc2 >> 15, i = 0, k;
    while (i < n) {
        k = i;                                          /* up to where 1 wraps */
        if (ph0 >= inc1) {
            k += obx_far(ph0, inc1) + 1u;
            k = k < n ? k : n;
            ph0 += inc1 * (k - i);
        }
        if (k > i) {
            obx_run(b + i, k - i, w, ph1, inc2, pw, g, dg);
            ph1 += inc2 * (k - i);
            g += dg * (int32_t)(k - i);
            i = k;
        }
        if (i < n) {                                    /* oscillator 1 wrapped since the last sample: 2 restarts there */
            uint32_t tq = d ? ph0 / d : 0u, pre, u;
            int32_t h, o2;
            tq = tq > 32767u ? 32767u : tq;             /* how long ago, Q15 of a sample */
            pre = ph1 - tq * i2;                        /* where 2 was then */
            h = obx_naive(w, 0, pw) - obx_naive(w, pre, pw);   /* the step */
            if (ph1 >= inc2)                            /* (2 about to wrap by itself: its own BLEP is in already) */
                b[(int32_t)i - 1] += mulq15((int32_t)(((h >> 2) * (int32_t)((tq * tq) >> 15)) >> 14), g >> 8) >> 1;
            ph1 = tq * i2;
            u = 32767u - tq;
            o2 = obx_naive(w, ph1, pw) - (int32_t)(((h >> 2) * (int32_t)((u * u) >> 15)) >> 14);
            b[i++] += mulq15(o2, g >> 8) >> 1;
            ph0 += inc1;
            ph1 += inc2;
            g += dg;
        }
    }
    return ph1;
}

/* two saws at steady gains, as most sounds: b set, not added to */
static __attribute__((noinline)) void obx_saws(int32_t *b, uint32_t n, uint32_t a1, uint32_t inc1, int32_t g1, uint32_t a2,
                                               uint32_t inc2, int32_t g2)
{
    int32_t *e = b + n, *f;
    uint32_t k, m;
    while (b < e) {
        if (a1 + inc1 < inc1 * 2u || a2 + inc2 < inc2 * 2u) {   /* a corner of either */
            *b++ = ((obx_saw(a1, inc1) * g1) >> 16) + ((obx_saw(a2, inc2) * g2) >> 16);
            a1 += inc1, a2 += inc2;
            continue;
        }
        k = obx_far(a1, inc1);
        m = obx_far(a2, inc2);
        m = m < k ? m : k;
        k = (uint32_t)(e - b);
        for (f = b + (m < k ? m : k); b < f; b++, a1 += inc1, a2 += inc2)
            *b = ((((int32_t)(a1 >> 16) - 32768) * g1) >> 16) + ((((int32_t)(a2 >> 16) - 32768) * g2) >> 16);
    }
}

/* the filters, b .. e - 1 in place; s: the states, and the coefficients << 15 (obx_hi). Their own functions, as the
 * level's: a CPU of 16 registers keeps all of a loop in them */
static __attribute__((noinline)) void obx_lp4(int32_t *b, int32_t *e, int32_t *s, int32_t gq, int32_t a1, int32_t k,
                                              int32_t comp)
{
    int32_t s1 = s[0], s2 = s[1], s3 = s[2], s4 = s[3];
    for (; b < e; b++) {
        int32_t x = (obx_clip(*b >> 1) * comp) >> 12, v;  /* (the drive: tanh of half the mix) */
        v = obx_hi(s2 + 2 * obx_hi(s1, gq), gq);      /* where the output would go with nothing in */
        v = s4 + 2 * obx_hi(s3 + 2 * v, gq);
        v -= 2 * obx_hi(v, gq);
        x = 2 * obx_hi((x - obx_clip(obx_hi(v, k))) * 256, a1);
        v = 2 * obx_hi(x - s1, gq);
        x = s1 + v;
        s1 = x + v;
        v = 2 * obx_hi(x - s2, gq);
        x = s2 + v;
        s2 = x + v;
        v = 2 * obx_hi(x - s3, gq);
        x = s3 + v;
        s3 = x + v;
        v = 2 * obx_hi(x - s4, gq);
        x = s4 + v;
        s4 = x + v;
        *b = x;
    }
    s[0] = s1, s[1] = s2, s[2] = s3, s[3] = s4;
}
/* the output's two poles on a sum b (z: its state), OBX_MAN */
static void obx_out(int32_t *z, int32_t *b, uint32_t n)
{
    int32_t x1 = z[0], y = z[1];
    for (; n; n--, b++) {
        int32_t x = *b;
        y = (y >> 2) + (x >> 1) + (x >> 4) - (x >> 7) + (x >> 10) + ((x1 * 3) >> 4) + (x1 >> 7) - (x1 >> 10);
        x1 = x;
        *b = y;
    }
    z[0] = x1, z[1] = y;
}
/* lin: straight in (OBX_MAN); nd: the diodes' line; nl (JE_OLD_LAW): g for the old law's damping in their place, below 0: the diodes */
static __attribute__((noinline)) void obx_lp2(int32_t *b, int32_t *e, int32_t *s, int32_t gq, uint32_t gm, int32_t a1,
                                              int32_t nd, int32_t nl, int32_t lin)
{
    int32_t s1 = s[0], s2 = s[1], dio;
    __asm__("" : "=r"(dio) : "0"(2 * OBX_DIO));   /* (a value: as a constant, its negative reads as a chip ROM address to build.py) */
    for (; b < e; b++) {
        int32_t v = lin ? *b * 128 : obx_clip(*b >> 1) * 256;
        v = obx_hi(s1 + (int32_t)((uint32_t)obx_hi(v - s2, gq) << gm), a1) * 2;
        s1 = 2 * v - s1;
        v = s2 + (int32_t)((uint32_t)obx_hi(v, gq) << gm);
        s2 = 2 * v - s2;
        *b = v;
#if JE_OLD_LAW
        if (nl >= 0) {
            v = clamp(s1 >> 11, -23170, 23170);         /* the band-pass (the drive's full scale 4096): the extra */
            v = (int32_t)(((uint32_t)((v * v) >> 9) * (uint32_t)nl) >> 16);   /* damping, g (s1 / full)^2, Q15 .. */
            s1 -= 2 * obx_hi(s1, (v > 24576 ? 24576 : v) << 16);   /* .. at most 3/4: always inwards */
        } else
#endif
        if ((uint32_t)(s1 + dio) > 4u * OBX_DIO)   /* the diodes: nothing up to 1.9 times a saw, then a line */
            s1 -= 2 * obx_hi(s1 > 0 ? s1 - dio : s1 + dio, nd);
    }
    s[0] = s1, s[1] = s2;
}
/* the voice into out, and its place's part into left (0: none): dsp.c amp_at's ramp, to the bit */
static inline int32_t obx_amped(int32_t x, int32_t a)
{
    x >>= 7;
    if (__builtin_expect((uint32_t)(x + 65000) > 130000u, 0))   /* (hardly ever: no work for the rest) */
        x = x < 0 ? -65000 : 65000;
    return mulq15(mulq15(x, a >> CTL_LOG2), VOICE_FS);
}
static __attribute__((noinline)) void obx_level(const int32_t *b, uint32_t n, const vmod_t *m, int32_t *out, int32_t *left,
                                                int32_t pl)
{
    int32_t da = m->amp1 - m->amp0, a = m->amp0 * (int32_t)CTL + (da < 0 ? (int32_t)CTL - 1 : 0), y;
    const int32_t *e = b + n;
    if (left)
        for (; b < e; a += da) {
            y = obx_amped(*b++, a);
            *out++ += y * 2;
            *left++ += mulq15(y, pl) * 2;
        }
    else
        for (; b < e; a += da)
            *out++ += obx_amped(*b++, a) * 2;
}

/* A host that renders a part's voices on both cores: OBX_SPLIT(t) is 1 while it does, and it calls obx_prep for each voice it
 * is going to render, in the voices' order, on one core, before the first render: the voice's place in the part's noise,
 * the same sequence to the last bit. OBX_LEFT(t) must then be the rendering core's own (it may look at obx_voice's out) */
#ifndef OBX_SPLIT
#define OBX_SPLIT(t) 0
#endif
static void obx_prep(track_t *t, voice_t *v, uint32_t n)
{
    obx_part_t *ps = obx_part(t);
    ps->nzv[(uint32_t)(v - t->v) % NVOICE] = ps->nz;
    for (; t->p[OBX_NOISE] > 0 && n; n--)
        noise32(&ps->nz);
    if (!ps->nz)
        ps->nz = 0x2468ACE;
}

/* a block of a voice through the 2-pole filter or (pole4) the 4-pole. By passes over the block (oscillator 1, 2, the noise,
 * the filter, the level): few values alive in each, so a CPU of 16 registers keeps them in them */
static __attribute__((noinline)) void obx_voice(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m, uint32_t pole4)
{
    const int16_t *p = t->p;
    obx_part_t *ps = obx_part(t);
    uint32_t vi = (uint32_t)(v - t->v) % NVOICE, i, sb, nsb, ns;
    uint32_t w1 = ps->w[0] & 3u, w2 = ps->w[1] & 3u, sync = p[OBX_SYNC] != 0, hw = OBX_LAW(p);
    int32_t drift = ps->drift, gn = clamp(p[OBX_NOISE], 0, 127) * 258;
    int32_t fe = v->s[4], fv = fe & OBX_FE_VAL, fq, c0 = v->s[5] - 1, c1, bf[CTL + 1u], *b = bf + 1;
    int32_t *s = v->s, k = ps->k[pole4], comp = 8806;
    int32_t g1 = ps->ga[0] << 8, g2 = ps->ga[1] << 8, dg1 = 0, dg2 = 0, pe, f1, f2, wd;
    uint32_t ph0 = v->ph[0], ph1 = v->ph[1], inc1, inc2, pw1, pw2;

    if (c0 < 0 && p[P_VOICE] == V_UNISON) {             /* UNISON from silence: not voice.c's phases by chance (one time */
        ph0 = (vi * vi & 15u) << 28;                    /* they add up, the next they cancel) but i^2 / 16 of a turn: */
        ph1 = ph0 + obx_ph2(p, vi);                     /* the eight's sum stays level while the detune turns them */
    }
    /* the filter envelope, a block on */
    if (!v->gate) {
        fe &= ~OBX_FE_ATK;
        fv -= mulq16(fv, ENV_EXP[p[OBX_FREL] & 127]);
    } else if (fe & OBX_FE_ATK) {
        fv = p[OBX_FATK] > 0 ? fv + mulq16(OBX_FE_TOP - fv, 1u + ((ENV_EXP[p[OBX_FATK] & 127] * 21u) >> 6)) : 1 << 24;
        if (fv >= 1 << 24) {
            fv = 1 << 24;
            fe &= ~OBX_FE_ATK;
        }
    } else {
        fv += mulq16((clamp(p[OBX_FSUS], 0, 127) * 132104) - fv, ENV_EXP[p[OBX_FDEC] & 127]);   /* (127: 1.0) */
    }
    fv = clamp(fv, 0, 1 << 24);
    fq = fv >> 9;                                                                              /* Q15 */
    if (hw)
        fq = clamp((obx_clip(2 * fq) * 531) >> 9, 0, 32767);                                   /* tanh(2 e) / tanh(2) */

    /* the pitches: the part's (obx_block), the voice's own offsets and wander, the filter envelope's sweep of 2 */
    wd = (int32_t)(ps->tick * OBX_WR[vi]);
    f1 = ((OBX_DP1[vi] * drift * 19) >> 13) + ((((sine_i((uint32_t)wd) * drift) >> 7) * 9) >> 15);
    f2 = ((OBX_DP2[vi] * drift * 19) >> 13) + ((((sine_i((uint32_t)wd + 0x50000000u) * drift) >> 7) * 9) >> 15);
    pe = ps->pe2 + ((((fq * ps->sweep) >> 8) * 9362) >> 15);
    inc1 = cents_inc(m->pitch16 + ps->pit[0], 0, m->fine + ps->fin[0] + f1);
    inc2 = cents_inc(m->pitch16 + ps->pit[1] + (pe >> 4), 0, m->fine + ps->fin[1] + f2 + (((pe & 15) * 15) >> 4));
    pw1 = obx_pw(m->shape + ps->pw[0]);
    pw2 = obx_pw(m->shape + ps->pw[1]);

    /* the cutoff (q8): the knob, the track's LFO > FLT, the filter envelope, the key, the voice */
    c1 = ps->cut + m->cutoff + ((fq * ps->feg * 3) >> 16) + (((v->pitch_cur - p[P_TRANS] * 16 - 60 * 16) * ps->trk) >> 10) +
         ((OBX_DC[vi] * drift * 1280) >> 13);
    c1 = clamp(c1, 0, 127 << 8);
    if (c0 < 0)
        c0 = c1;
    nsb = (c1 - c0 > 48 || c0 - c1 > 48) && !(n & 3u) ? 4u : 1u;
    ns = nsb == 1u ? n : n >> 2;

    /* the other filter's states as this one's: the output stays where it was */
    if (!(fe & OBX_FE_P4) != !pole4) {
        if (pole4)
            s[0] = s[2] = s[3] = s[1];
        else
            s[1] = s[3], s[0] = 0;
        fe ^= OBX_FE_P4;
    }
    if (ps->gb[0] != ps->ga[0])
        dg1 = ((ps->gb[0] << 8) - g1) / (int32_t)n;
    if (ps->gb[1] != ps->ga[1])
        dg2 = ((ps->gb[1] << 8) - g2) / (int32_t)n;

    /* the oscillators, into b[0 .. n - 1]; the filter takes b[-1 .. n - 2], a sample late (SYNC's BLEP reaches back) */
    b[-1] = v->s[6];
    if (!sync && w1 == 1u && w2 == 1u && !(dg1 | dg2)) {
        obx_saws(b, n, ph0, inc1, g1 >> 8, ph1, inc2, g2 >> 8);
    } else {
        for (i = 0; i < n; i++)
            b[i] = 0;
        obx_run(b, n, w1, ph0, inc1, pw1, g1, dg1);
        if (sync)
            ph1 = obx_sync(b, n, w2, ph0, inc1, ph1, inc2, pw2, g2, dg2);
        else
            obx_run(b, n, w2, ph1, inc2, pw2, g2, dg2);
    }
    ph0 += inc1 * n;
    if (!sync)
        ph1 += inc2 * n;
    if (gn) {
        int32_t nst = OBX_SPLIT(t) ? ps->nzv[vi] : ps->nz, nf = v->s[7];
        for (i = 0; i < n; i++) {
            int32_t w = (int32_t)(noise32(&nst) >> 17) - 16384;
            if (hw) {                                   /* pink within 1.5 dB, 80 Hz .. 7 kHz: a low-pass at 280 Hz and */
                nf += obx_hi(w * 1178 - nf, 2560 << 16);   /* some of it as it is; the white's power */
                w = (nf >> 8) + ((w * 157) >> 8);
            }
            b[i] += (w * (gn >> 1)) >> 14;
        }
        v->s[7] = nf;
        if (!OBX_SPLIT(t))
            ps->nz = nst;
    }
    if (!OBX_SPLIT(t) && !ps->nz)
        ps->nz = 0x2468ACE;
    v->s[6] = b[n - 1u];

    /* the filter: its states are kept doubled (obx_hi), and what it leaves in b (they stay under 2^28: the input 2^23, at
     * most 20 times it) */
#if JE_OLD_LAW
    if (!hw)
        comp = 4096 + (k >> 3);
#endif
    for (b = bf, sb = 0; sb < nsb; sb++, b += ns) {
        int32_t g = obx_g(nsb == 1u ? c1 : c0 + (c1 - c0) * (int32_t)(sb + 1u) / 4), *e = b + ns, gq, a1;
        if (pole4) {                                    /* G = g / (1 + g), 1 / (1 + k G^4), Q16 */
            uint32_t G2;
            gq = (int32_t)(((uint32_t)g << 6) / (((1u << 24) + (uint32_t)g) >> 10));
            G2 = ((uint32_t)gq * (uint32_t)gq) >> 16;
            G2 = 0xFFFFFFFFu / (65536u + (((uint32_t)k * ((G2 * G2) >> 16)) >> 14));
            a1 = (int32_t)(G2 > 65535u ? 65535u : G2) << 15;
            gq <<= 15;
            obx_lp4(b, e, s, gq, a1, k << 10, comp);
        } else {                                        /* a1 = 1 / (1 + g (g + k)), Q16; g Q16, or Q14 x 4 from 1 up */
            uint32_t gk = (uint32_t)(g >> 10) + (uint32_t)k, gm = g < (1 << 24) ? 1u : 3u;
            int32_t nl = g >> 8 > 65535 ? 65535 : g >> 8, nd = (int32_t)(((uint32_t)nl * 22151u) >> 16) << 15;
            gk = 0xFFFFFFFFu / (uint32_t)(((1 << 24) + mulq16(g, gk > 65535u ? 65535u : gk) * 4) >> 8);
            a1 = (int32_t)(gk > 65535u ? 65535u : gk) << 15;
            gq = (g >> (7u + gm)) << 15;
            obx_lp2(b, e, s, gq, gm, a1, nd, hw ? -1 : nl, OBX_MAN(p));
        }
    }
#ifdef OBX_LEFT
    obx_level(bf, n, m, out, OBX_LEFT(t), OBX_PL[vi]);
#else
    obx_level(bf, n, m, out, 0, 0);
#endif
    v->ph[0] = ph0;
    v->ph[1] = ph1;
    v->s[4] = fv | (fe & ~OBX_FE_VAL);
    v->s[5] = c1 + 1;
}

#if OBX_POLE_FADE
/* the 4 POLE pad on a sounding voice: the block once more through the filter it had, falling, under the new one's, rising
 * (the cut alone was a tick on the soft sounds, up to 9 dB over their own treble) */
static void obx_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    uint32_t pole4 = t->p[OBX_POLE] != 0, was = (v->s[4] & OBX_FE_P4) != 0;
    if (pole4 != was && m->amp0) {
        voice_t v0 = *v;
        vmod_t a = *m;
        int32_t nz = obx_part(t)->nz;
        a.amp1 = 0;
        obx_voice(t, v, out, n, &a, was);
        *v = v0;
        if (!OBX_SPLIT(t))
            obx_part(t)->nz = nz;
        a.amp0 = 0, a.amp1 = m->amp1;
        obx_voice(t, v, out, n, &a, pole4);
    } else {
        obx_voice(t, v, out, n, m, pole4);
    }
}
#else
static void obx_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    obx_voice(t, v, out, n, m, t->p[OBX_POLE] != 0);
}
#endif
