/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* OBX (LIVEnPERF Yei Edition, 2026-12-21): J-OBX's engine, engine 19 (core.h ENGI_OBX), written for the Yei Edition,
 * from scratch, in fixed point. Inspired by a classic 1980 eight-voice American polysynth: two oscillators a voice
 * (saw, pulse, both, or a triangle with neither; the second synced to the first, its pitch swept by the filter
 * envelope), noise, a 2-pole (12 dB) state-variable low-pass, its signature, or a 4-pole (24 dB) one, a filter
 * envelope of its own beside the amplitude's, one LFO (sine, square, S&H) to the pitch, the pulse width and the
 * filter, UNISON, and the voices never quite alike: each a little off in pitch and cutoff, and wandering (DRIFT).
 *   WAV1  oscillator 1: TRI, SAW, PLS, S+P (bit 0 the saw, bit 1 the pulse, as the panel's two switches; neither: a
 *         triangle). The pulse's width: PW (P_ED_FX, as J-MINI / J-PRO / J-C80) and the track's SHP (LFO > SHP: PWM)
 *   WAV2  oscillator 2, the same
 *   FRQ2  oscillator 2 above oscillator 1, in semitones (-24 .. +36)
 *   DET   .. and in cents (0 .. 60): the two saws' slow beat
 *   CUT   the filter's cutoff; RES its resonance (neither mode self-oscillates, as the original)
 *   MIX   the oscillators' balance: 0 oscillator 1 alone, 64 both at full level, 127 oscillator 2 alone
 *   FENV  the filter envelope's amount to the cutoff, signed (full: 94 steps, 6.7 octaves)
 * The rest of the sound is in track parameters the Yei's other synths leave alone (their ids are the retired
 * DIGITAL's operator values, 0..127 each, kept by every store: core.h P_FM1_ATK ..; and ANALOG's filter TYPE):
 *   OBX_FATK FDEC FSUS FREL   the filter envelope: an ADSR, the attack an RC's curve (towards 1.3, cut at 1), times
 *                             as the amplitude envelope's (ENV_EXP)
 *   OBX_TRK    the cutoff's keyboard tracking, 0 .. 127: none .. 1 : 1 (by the key: RANGE does not move the filter)
 *   OBX_SYNC   oscillator 2 hard-synced to oscillator 1 (0 / 1)
 *   OBX_NOISE  white noise into the filter, its level
 *   OBX_PENV   F-ENV: the filter envelope to oscillator 2's pitch, 2/7 semitone a step (42 an octave, 126 three):
 *              the sync sweep
 *   OBX_LDST   the oscillators the LFO's vibrato and PWM reach: 0 both, 1 oscillator 1, 2 oscillator 2
 *   OBX_DRIFT  the voices' differences: a fixed offset per voice of each oscillator's pitch (full: +-8 cents) and of
 *              the cutoff (+-5 steps), and a slow wander of the pitch (+-4 cents, 0.07 .. 0.27 Hz, each its own)
 *   OBX_POLE   (P_FTYPE) 0: the 2-pole filter, 1: the 4-pole
 *   OBX_HW     1: the laws of the original's service manual (3rd ed., June 1982), every factory preset's from 0.6.4 on;
 *              0: 0.6.3's, for what was saved before (no store and no knob of 0.6.3 reaches this value: P_FM4_DEC);
 *              2: those of 1, and each voice at its own place across the stereo (OBX_PL)
 * By the service manual (OBX_HW):
 *   filter envelope   its amplifier (a 3080, 104 mV at its input) flattens the top: tanh(2 e) / tanh(2). Half way
 *                     down the filter is still 79 % open, then it shuts fast. F-ENV to oscillator 2 the same
 *   volume            the envelope drives a transistor through 24K: nothing under its 0.6 V, 12 % of the envelope; a
 *                     tail is at -40 dB in 2.3 time constants, not 4.6, and the voice is free there (obx_amp)
 *   2-pole RES        the damping falls almost in a line (1.74 1.45 1.04 0.44 .. 0.05, the trimmer's "just below
 *                     oscillation"); two diodes hold it back only past ~1.9 times one saw's top
 *   4-pole            nothing gives back the low end RES takes; its input is 2.15 times the 2-pole's; k 0.41 .. 3.9
 *   LFO SQUARE        a diode cuts its negative half: the filter and the pulse width go up and back, the pitch down
 *   NOISE             pink
 *   SPREAD            (OBX_HW 2) the original has a pan trimmer on each voice card, set by hand: a voice has its own
 *                     place, not left and right by turns as far each time. A recording's notes stand unevenly, from the
 *                     middle to 1.15 times SPREAD. The two sides' sum is what it was, whatever the voice
 * The amplitude envelope, the LFO, glide, UNISON with its detune, SPREAD (the voices left and right of PAN) are the
 * track's. The track's ENV > FLT plays no part here (FENV is the filter's own
 * envelope) and a hard key does not open the filter (voice.c gives it no accent: no velocity on the original).
 * The vibrato is the engine's own sum: voice.c's LFO > PIT part (1/16 semitone steps, 63 = 12 semitones) is taken
 * out again and put back squared and fine (1/256 semitone): 63 still an octave, 8 a fifth of a semitone, 4 five
 * cents, so the knob's low end is a string player's vibrato. The MOD wheel adds a 5.5 Hz vibrato, +-50 cents at 127,
 * as on the Yei's other synths, made here too (voice.c's list of engines for it must not name OBX: twice the depth).
 *
 * The DSP (the damping, the 4-pole's gains and the noise: 0.6.3's; OBX_HW's above):
 *   oscillators  band-limited saws (dsp.c's polyBLEP), the pulse two of them (1.5x: a little over the saw, as the
 *                chip's), the triangle plain. SYNC: oscillator 2 restarts where oscillator 1 wrapped, inside the
 *                sample (a divide a cycle), and the step that makes is band-limited too: its polyBLEP before the
 *                step goes into the sample before (the mix runs one sample late for it)
 *   mixer        each oscillator at half scale, MIX's gains ramped over the block; another wave on a sounding
 *                voice: the old one down to 0 in a block, the new one up in the next (no click)
 *   drive        tanh of half the mix: the two saws' peaks a little rounder, one oscillator all but clean
 *   12 dB        the trapezoidal (zero-delay) state-variable filter, its low-pass output: v1 = a1 (ic1 + g v3),
 *                v2 = ic2 + g v1 (Simper). Coefficients Q16 on signals << 7 (mulq16): a slow sweep at a low cutoff
 *                neither steps nor sticks. Damping 1.8 .. 0.12 (Q 0.55 .. 8), exponential in RES, and more of it the
 *                louder the band-pass is (0.6.3: + 0.5 at the drive's full scale, with its square; the original's
 *                transconductance amplifiers giving way): two oscillators round and hold back the resonance one alone
 *                lets ring
 *   24 dB        four one-pole stages (TPT), the feedback solved with no delay (u = (x - k S) / (1 + k G^4)): the
 *                resonance stays in tune and stable up to the top; k 0 .. 3.6, half of the low end it takes given
 *                back. The feedback saturates (0.6.3: tanh), so a loud resonance does not run away from the note
 *   cutoff       tan(pi fc / FS) by the pitch table (30 Hz .. 16 kHz) and tan's series (obx_g); when it moves, four
 *                times a block (every 8 samples), in between the blocks' values
 * Voice state: ph[0] ph[1] the oscillators; s[0..3] the filter (12 dB: s[0] s[1]; kept over a retrigger: .keep, and
 * s[2] s[3] left alone by note_on), s[7] the pink noise's low-pass, s[4] the filter envelope (Q24) and two flags, s[5] the last block's cutoff + 1
 * (0: none), s[6] the mix's last sample. The part's state (the gains' ramps, the knobs' glides, the LFO as voice.c
 * used it, the drift's clock, the noise) in its engine memory (engines.c eng_mem: no RAM of its own). */

#define OBX_FATK P_FM1_ATK
#define OBX_FDEC P_FM1_DEC
#define OBX_FSUS P_FM1_SUS
#define OBX_FREL P_FM1_REL
#define OBX_TRK P_FM1_LEVEL
#define OBX_SYNC P_FM2_ATK
#define OBX_NOISE P_FM2_DEC
#define OBX_PENV P_FM2_REL
#define OBX_LDST P_FM3_ATK
#define OBX_DRIFT P_FM3_DEC
#define OBX_POLE P_FTYPE
#define OBX_HW P_FM4_DEC

static const char *const N_OBX_W[] = {"TRI", "SAW", "PLS", "S+P"};

#define OBX_FE_VAL 0x1FFFFFF           /* s[4]: the filter envelope, Q24 (up to 1 << 24) */
#define OBX_FE_ATK (1 << 25)           /* .. in its attack */
#define OBX_FE_P4 (1 << 26)            /* .. the filter the states are the 4-pole's */
#define OBX_FE_TOP 21810381            /* the attack's target: 1.3 (Q24) */
#define OBX_CGL 256                    /* CUT's glide, q8 a block (eng_ladder.c YEI_CGL: a CC's jump takes ~90 ms) */
#define OBX_RGL 512                    /* RES's (as eng_phase.c YEI_SWG: ~45 ms) */
#define OBX_FGL 170                    /* FENV's: the cutoff under it no faster than under CUT (x 1.5) */
#define OBX_GST 4096                   /* a gain's (MIX): Q15 a block, 6 ms the whole way */
#define OBX_DIO 1911000                /* where the 2-pole filter's diodes start (its states: << 7) */
#define OBX_VIB 17140913u              /* the MOD wheel's vibrato: 5.5 Hz (a turn = 2^32, a block = CTL samples) */

/* the part's state (its engine memory: zeroed when another engine's was there) */
typedef struct {
    uint8_t on, w[2];                  /* set up; the waves sounding (WAV1 / WAV2 once the old one faded) */
    int32_t ga[2], gb[2];              /* the oscillators' gains at the block's start and end (Q15) */
    int32_t cutg, resg, feg;           /* CUT, RES and FENV where they glide (q8) */
    int32_t lfo, lfo_used;             /* the LFO as voice.c takes it next block, and as it did this one (Q15) */
    uint32_t tick;                     /* blocks: the drift's clock */
    uint32_t vib;                      /* the MOD wheel's vibrato: its sine's phase */
    int32_t mwq;                       /* .. its depth now (1/256 semitone) */
    int32_t nz;                        /* the noise */
} obx_part_t;
ENG_MEM_FITS("OBX", sizeof(obx_part_t));
static inline obx_part_t *obx_part(const track_t *t)
{
    return (obx_part_t *)ENG_MEM(t >= &trk[0] && t < &trk[NPART] ? t - trk : 0);
}

/* the voices' differences (OBX_DRIFT), by the voice's number: oscillator 1's and 2's pitch, the cutoff (+-64) and the
 * wander's rate (a turn's part a block) */
static const int8_t OBX_DP1[NVOICE] = {-23, 41, 7, -52, 30, -11, 58, -37};
static const int8_t OBX_DP2[NVOICE] = {35, -18, -49, 22, -60, 47, -5, 12};
static const int8_t OBX_DC[NVOICE] = {18, -44, 55, -9, -30, 39, -62, 25};
static const uint32_t OBX_WR[NVOICE] = {218162u, 380225u, 289844u, 529822u, 455024u, 641917u, 835249u, 719935u};

/* where each voice stands (OBX_HW 2): the part of it that is on the left, Q15 (obx_side), 16384 (1 - x) of x = -0.8 0.9
 * 0.45 -1.2 1.1 -1.05 1.15 -0.55, 1 being SPREAD's own place on the right, the voices in the order they are taken. The
 * eight add up to 0 (UNISON; over its detune too), the middle of any 3 or 4 in a row is within 0.4; their rms is 0.94,
 * so a chord is 0.6 dB narrower than with 1's law */
static const int32_t OBX_PL[NVOICE] = {29491, 1638, 9011, 36045, -1638, 33587, -2458, 25395};
static int32_t *obx_side(const track_t *t);          /* voice.c: SPREAD's left buffer for them, 0: not this sound */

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
    int32_t f = p[P_E3] * 127 * 64 + (OBX_DP2[vi] - OBX_DP1[vi]) * clamp(p[OBX_DRIFT], 0, 127) * 8;
    return obx_lead((uint32_t)p[P_E0] & 3u, p[P_ED_FX]) - obx_lead((uint32_t)p[P_E1] & 3u, p[P_ED_FX]) + (f > 0 ? 0u - d : d);
}

static void obx_note_on(track_t *t, voice_t *v)
{
    uint32_t i, any = 0;
    if (!v->env && !v->env_out) {                     /* a fresh note */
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
/* .. band-limited: the saw, the pulse (two saws, 1.5x), both, or the triangle */
static inline int32_t obx_osc(uint32_t w, uint32_t ph, uint32_t inc, uint32_t pw)
{
    int32_t s, q;
    if (!w)
        return osc_tri(ph);
    s = osc_saw(ph, inc);
    if (w == 1u)
        return s;
    q = (s - osc_saw(ph + pw, inc)) >> 1;
    q += q >> 1;
    return w == 2u ? q : s + q;
}
/* the pulse's width of a shape (0..127 << 8, 64 << 8 the square): 4 % .. 96 % */
static inline uint32_t obx_pw(int32_t sh)
{
    return 0x80000000u + (uint32_t)(clamp(sh - (64 << 8), -15000, 15000) * 131072);
}

/* g = tan(pi fc / FS), Q24, of a cutoff 0..127 << 8 (30 Hz .. 16 kHz, as CUTOFF_HZ): the cutoff as a pitch (30 Hz is
 * 360.1 sixteenths of a semitone, a step 13.695 of them) through the pitch table, the fraction of a sixteenth too,
 * then tan's series x + x^3 / 3 + 2 x^5 / 15 + 17 x^7 / 315; past x = 0.5 (7 kHz) by the half angle, 2 t / (1 - t^2)
 * (a divide). Within 0.03 % all the way, never falling */
static int32_t obx_g(int32_t cut)
{
    uint32_t q = (uint32_t)clamp(cut, 0, 127 << 8) * 3506u + 6554u, p = 360u + (q >> 16), inc;
    int32_t x, x2, t, half = 0;
    inc = p > 2047u ? pitch_inc(p - 192u) << 1 : pitch_inc(p);
    inc += (uint32_t)mulq16(mulq16((int32_t)inc, q & 0xFFFFu), 237);   /* (2^(1/192) - 1 = 237 / 65536) */
    x = mulq16((int32_t)inc, 804) + (int32_t)(inc >> 18);              /* pi inc / 2^32, Q24 */
    if (x > 1 << 23)
        half = 1, x >>= 1;
    x2 = ((x >> 9) * (x >> 9)) >> 14;                 /* x^2, Q16 (x < 0.58) */
    t = mulq16(x, (uint32_t)x2);                      /* x^3 */
    x += t / 3;
    t = mulq16(t, (uint32_t)x2);                      /* x^5 */
    x += t * 2 / 15;
    x += mulq16(t, (uint32_t)x2) * 17 / 315;          /* x^7 */
    if (half) {
        t = ((x >> 9) * (x >> 9)) >> 6;               /* t^2, Q24 */
        x = (int32_t)((((uint32_t)x << 8) / (uint32_t)(((1 << 24) - t) >> 9)) << 8);
    }
    return x;
}

/* the 12 dB filter's damping (Q12) of RES 0..127 << 8: 1.8 .. 0.12, a factor 2 every quarter of the way; hw: the
 * manual's 1.74 1.45 1.04 0.44, and 0.05 (the original: ~0) */
static inline int32_t obx_k2(int32_t res, uint32_t hw)
{
    static const int16_t K2[2][5] = {{7400, 3700, 1850, 925, 480}, {7127, 5939, 4260, 1802, 205}};
    const int16_t *K = K2[hw];
    int32_t i = clamp(res, 0, (127 << 8) - 1) * 4 / (127 << 8), f = res * 4 - i * (127 << 8);   /* f: 0 .. 127 << 8 */
    return K[i] + (K[i + 1] - K[i]) * (f >> 5) / 1016;
}

/* the voice's level from its envelope (the .amp hook, Q15): OBX_HW the transistor's, 1.12 e - 0.12 with a parabola for
 * its corner (within 1.5 dB of the circuit's down to -45, nothing from 7 % on). A released voice at nothing is free */
static int32_t obx_amp(track_t *t, voice_t *v, int32_t adsr)
{
    int32_t x;
    if (!t->p[OBX_HW])
        return adsr;
    x = ((adsr * 9175) >> 13) - 3932;
    if (x < 1280)
        x = x <= -1280 ? 0 : (x + 1280) * (x + 1280) / 5120;
    if (!x && v->stage == 3u)
        v->env = v->stage = v->active = 0;              /* (voice.c voice_soft: the last step down is a block's ramp) */
    return x > 32767 ? 32767 : x;
}

/* once a block, before the part's voices: the oscillators' gains (MIX, and a change of wave: the old one down, then
 * the new one up), the knobs' glides, the LFO's value voice.c made this block's pitch and shape with */
static void obx_block(track_t *t)
{
    static const int16_t WG[4] = {32767, 32767, 32767, 21000};   /* (S+P: the two at 0.64) */
    obx_part_t *ps = obx_part(t);
    const int16_t *p = t->p;
    int32_t bal = clamp(p[P_E6], 0, 127);
    uint32_t k;
    for (k = 0; k < 2u; k++) {
        uint32_t r = (uint32_t)p[P_E0 + k] & 3u;
        int32_t tgt = mulq15(clamp((k ? bal : 127 - bal) * 520, 0, 32767), WG[r]), st = OBX_GST;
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
        ps->cutg = p[P_E4] << 8;
        ps->resg = p[P_E5] << 8;
        ps->feg = p[P_E7] << 8;
        ps->on = 1;
    }
    ps->feg += clamp((p[P_E7] << 8) - ps->feg, -OBX_FGL, OBX_FGL);
    ps->cutg += clamp((p[P_E4] << 8) - ps->cutg, -OBX_CGL, OBX_CGL);
    ps->resg += clamp((p[P_E5] << 8) - ps->resg, -OBX_RGL, OBX_RGL);
    ps->tick++;
    ps->lfo_used = ps->lfo;
    ps->lfo = mulq15(t->lfo_val, t->lfo_fade);
    ps->vib += OBX_VIB;
    ps->mwq = (sine_i(ps->vib) * (int32_t)t->mw) >> 15;
}

/* a block of a voice through the 2-pole filter or (pole4) the 4-pole */
static __attribute__((noinline)) void obx_voice(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m, uint32_t pole4)
{
    const int16_t *p = t->p;
    obx_part_t *ps = obx_part(t);
    uint32_t vi = (uint32_t)(v - t->v) % NVOICE, i = 0, sb, nsb;
    uint32_t w1 = ps->w[0] & 3u, w2 = ps->w[1] & 3u, sync = p[OBX_SYNC] != 0, hw = p[OBX_HW] != 0;
    int32_t drift = clamp(p[OBX_DRIFT], 0, 127), dst = p[OBX_LDST], gn = clamp(p[OBX_NOISE], 0, 127) * 258;
    int32_t fe = v->s[4], fv = fe & OBX_FE_VAL, fq, c0 = v->s[5] - 1, c1, prev = v->s[6], nst = ps->nz, nf = v->s[7];
    int32_t s1 = v->s[0], s2 = v->s[1], s3 = v->s[2], s4 = v->s[3];
    int32_t lv = ps->lfo_used, sq = hw && p[P_LWAVE] == 3 && !p[P_LPOL] ? (lv < 0 ? lv : 0) : 0;   /* (SQUARE: its lower half) */
    int32_t lp = (lv * p[P_LD_PIT] * 3) >> 15, ls = ((lv - sq) * p[P_LD_SHP]) >> 7, sh, pe, lq, f1, f2, wd;
    int32_t g1 = ps->ga[0] << 8, g2 = ps->ga[1] << 8, dg1, dg2, res = clamp(ps->resg, 0, 127 << 8);
    uint32_t ph0 = v->ph[0], ph1 = v->ph[1], inc1, inc2, pw1, pw2;
    int32_t *left = obx_side(t), pl = OBX_PL[vi];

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
        fq = clamp((softclip(2 * fq) * 531) >> 9, 0, 32767);                                   /* tanh(2 e) / tanh(2) */

    /* the pitches (1/256 semitone over voice.c's, less its own LFO part: 1/16 semitone steps there): the LFO's vibrato
     * (lq: LFO > PITCH squared, 63 an octave, 8 a fifth of a semitone) on the oscillators it reaches, the MOD wheel's on
     * both, oscillator 2's interval, detune and the filter envelope's sweep; the voice's own offsets and wander */
    wd = (int32_t)(ps->tick * OBX_WR[vi]);
    f1 = ((OBX_DP1[vi] * drift * 19) >> 13) + ((((sine_i((uint32_t)wd) * drift) >> 7) * 9) >> 15);
    f2 = ((OBX_DP2[vi] * drift * 19) >> 13) + ((((sine_i((uint32_t)wd + 0x50000000u) * drift) >> 7) * 9) >> 15);
    if (hw && p[P_LWAVE] == 3 && !p[P_LPOL])
        lv = sq - lv;                                   /* (0 or down) */
    lq = (lv * ((p[P_LD_PIT] * (p[P_LD_PIT] < 0 ? -p[P_LD_PIT] : p[P_LD_PIT]) * 793) >> 10)) >> 15;
    pe = ps->mwq + (dst == 2 ? 0 : lq);
    inc1 = cents_inc(m->pitch16 - lp + (pe >> 4), 0, m->fine + f1 + (((pe & 15) * 15) >> 4));
    pe = ps->mwq + (dst == 1 ? 0 : lq) + ((((fq * clamp(p[OBX_PENV], 0, 127)) >> 7) * 9362) >> 15);
    inc2 = cents_inc(m->pitch16 - lp + p[P_E2] * 16 + (pe >> 4), clamp(p[P_E3], 0, 60),
                     m->fine + f2 + (((pe & 15) * 15) >> 4));
    sh = m->shape + p[P_ED_FX] * 256 - ((sq * p[P_LD_SHP]) >> 7);
    pw1 = obx_pw(dst == 2 ? sh - ls : sh);
    pw2 = obx_pw(dst == 1 ? sh - ls : sh);

    /* the cutoff (q8): the knob, the track's LFO > FLT, the filter envelope, the key, the voice */
    c1 = ps->cutg + m->cutoff - ((sq * p[P_LD_FLT]) >> 7) + ((fq * ps->feg * 3) >> 16) +
         (((v->pitch_cur - p[P_TRANS] * 16 - 60 * 16) * clamp(p[OBX_TRK], 0, 127) * 151) >> 10) +
         ((OBX_DC[vi] * drift * 1280) >> 13);
    c1 = clamp(c1, 0, 127 << 8);
    if (c0 < 0)
        c0 = c1;
    nsb = (c1 - c0 > 48 || c0 - c1 > 48) && !(n & 3u) ? 4u : 1u;

    /* the other filter's states as this one's: the output stays where it was */
    if (!(fe & OBX_FE_P4) != !pole4) {
        if (pole4)
            s1 = s3 = s4 = s2;
        else
            s2 = s4, s1 = 0;
        fe ^= OBX_FE_P4;
    }
    dg1 = ((ps->gb[0] << 8) - g1) / (int32_t)n;
    dg2 = ((ps->gb[1] << 8) - g2) / (int32_t)n;

    for (sb = 0; sb < nsb; sb++) {
        uint32_t end = n * (sb + 1u) / nsb, gq, gm, a1, k14 = 0, comp = 4096, nl = 0, nd = 0;
        int32_t g = obx_g(c0 + (c1 - c0) * (int32_t)(sb + 1u) / (int32_t)nsb);
        if (pole4) {                                    /* G = g / (1 + g), 1 / (1 + k G^4), Q16 */
            uint32_t G2;
            gq = ((uint32_t)g << 6) / (((1u << 24) + (uint32_t)g) >> 10);
            G2 = (gq * gq) >> 16;
            k14 = hw ? 6717u + (uint32_t)res * 57181u / (127u << 8) : (uint32_t)res * 58982u / (127u << 8);
            a1 = 0xFFFFFFFFu / (65536u + ((k14 * ((G2 * G2) >> 16)) >> 14));
            comp = hw ? 8806u : 4096u + (k14 >> 3);
            gm = 1;
        } else {                                        /* a1 = 1 / (1 + g (g + k)), Q16; g Q16, or Q14 x 4 from 1 up */
            uint32_t gk = (uint32_t)(g >> 10) + ((uint32_t)obx_k2(res, hw) << 2);
            a1 = 0xFFFFFFFFu / (uint32_t)(((1 << 24) + mulq16(g, gk > 65535u ? 65535u : gk) * 4) >> 8);
            gm = g < (1 << 24) ? 1u : 4u;
            gq = (uint32_t)g >> (gm == 1u ? 8 : 10);
            nl = (uint32_t)g >> 8 > 65535u ? 65535u : (uint32_t)g >> 8;
            nd = (nl * 22151u) >> 16;
        }
        if (a1 > 65535u)
            a1 = 65535u;
        for (; i < end; i++) {
            int32_t o1 = obx_osc(w1, ph0, inc1, pw1), o2, x, y;
            if (sync && ph0 < inc1) {                   /* oscillator 1 wrapped since the last sample: 2 restarts there */
                uint32_t d = inc1 >> 15, tq = d ? ph0 / d : 0u, i2 = inc2 >> 15, pre, u;
                int32_t h;
                tq = tq > 32767u ? 32767u : tq;         /* how long ago, Q15 of a sample */
                pre = ph1 - tq * i2;                    /* where 2 was then */
                h = obx_naive(w2, 0, pw2) - obx_naive(w2, pre, pw2);   /* the step */
                if (ph1 >= inc2)                        /* (2 about to wrap by itself: its own BLEP is in already) */
                    prev += mulq15((int32_t)(((h >> 2) * (int32_t)((tq * tq) >> 15)) >> 14), g2 >> 8) >> 1;
                ph1 = tq * i2;
                u = 32767u - tq;
                o2 = obx_naive(w2, ph1, pw2) - (int32_t)(((h >> 2) * (int32_t)((u * u) >> 15)) >> 14);
            } else {
                o2 = obx_osc(w2, ph1, inc2, pw2);
            }
            ph0 += inc1;
            ph1 += inc2;
            x = (mulq15(o1, g1 >> 8) >> 1) + (mulq15(o2, g2 >> 8) >> 1);
            g1 += dg1;
            g2 += dg2;
            if (gn) {
                int32_t w = (int32_t)(noise32(&nst) >> 17) - 16384;
                if (hw) {                               /* pink within 1.5 dB, 80 Hz .. 7 kHz: a low-pass at 280 Hz and */
                    nf += mulq16(w * 1178 - nf, 2560);  /* some of it as it is; the white's power */
                    w = (nf >> 8) + ((w * 157) >> 8);
                }
                x += (w * (gn >> 1)) >> 14;
            }
            y = prev;                                   /* (a sample late: SYNC's BLEP reaches back into it) */
            prev = x;
            x = softclip(y >> 1);                       /* the drive: tanh of half the mix */
            if (pole4) {
                int32_t S, u, vv;
                x = ((x * (int32_t)comp) >> 12) * 128;
                S = s4 + mulq16(s3 + mulq16(s2 + mulq16(s1, gq), gq), gq);
                S -= mulq16(S, gq);
                u = mulq16(x - softclip(mulq16(S, k14) >> 5) * 128, a1);
                vv = mulq16(u - s1, gq);
                u = vv + s1;
                s1 = u + vv;
                vv = mulq16(u - s2, gq);
                u = vv + s2;
                s2 = u + vv;
                vv = mulq16(u - s3, gq);
                u = vv + s3;
                s3 = u + vv;
                vv = mulq16(u - s4, gq);
                y = vv + s4;
                s4 = y + vv;
            } else {
                int32_t v1;
                x *= 128;
                v1 = mulq16(s1 + mulq16(x - s2, gq) * (int32_t)gm, a1);
                y = s2 + mulq16(v1, gq) * (int32_t)gm;
                s1 = clamp(2 * v1 - s1, -(1 << 28), 1 << 28);
                if (hw) {                               /* the diodes: nothing up to 1.9 times a saw, then a line */
                    if (s1 > OBX_DIO || s1 < -OBX_DIO)
                        s1 -= mulq16(s1 > 0 ? s1 - OBX_DIO : s1 + OBX_DIO, nd);
                } else {
                    v1 = clamp(s1 >> 10, -23170, 23170);    /* the band-pass (the drive's full scale 4096): the extra */
                    v1 = (int32_t)mulq16((v1 * v1) >> 9, nl);       /* damping, g (s1 / full)^2, Q15 .. */
                    s1 -= mulq16(s1, (uint32_t)(v1 > 24576 ? 24576 : v1) << 1);   /* .. at most 3/4: always inwards */
                }
                s2 = clamp(2 * y - s2, -(1 << 28), 1 << 28);
            }
            y = clamp(y >> 6, -65000, 65000);
            y = mulq15(mulq15(y, amp_at(m, i)), VOICE_FS);
            out[i] += y * 2;
            if (left)
                left[i] += mulq15(y, pl) * 2;
        }
    }
    v->ph[0] = ph0;
    v->ph[1] = ph1;
    v->s[0] = s1;
    v->s[1] = s2;
    v->s[2] = s3;
    v->s[3] = s4;
    v->s[4] = fv | (fe & ~OBX_FE_VAL);
    v->s[5] = c1 + 1;
    v->s[6] = prev;
    v->s[7] = nf;
    ps->nz = nst ? nst : 0x2468ACE;
}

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
        obx_part(t)->nz = nz;
        a.amp0 = 0, a.amp1 = m->amp1;
        obx_voice(t, v, out, n, &a, pole4);
    } else {
        obx_voice(t, v, out, n, m, pole4);
    }
}

/* the rest of a factory preset (engines.c yei_preset_x -> obx_preset_x, after ui.c apply_preset_to set the preset and
 * every other sound value to its default) */
typedef struct {
    uint8_t fa, fd, fs, fr;            /* the filter envelope */
    uint8_t sw;                        /* OBX_X_* */
    uint8_t noise, penv, drift;
    int8_t pw;                         /* P_ED_FX */
    uint8_t lrate, lwave, lfade;       /* the LFO: RATE, WAVE (0 sine, 3 square, 4 S&H), its DELAY */
    int8_t ldpit, ldflt, ldshp;        /* .. to the pitch, the filter, the pulse width */
    uint8_t level;                     /* P_LEVEL (tools/yei_levels.py writes it) */
    int8_t trans;                      /* RANGE: -24 32', -12 16', 0 8', 12 4' */
    uint8_t glide, detune, spread;     /* GLIDE (voice.c gl_rate: 20 25 ms an octave, 36 51, 47 84, 74 286), UNISON's
                                        * detune, SPREAD */
} obx_x_t;
#define OBX_X_P4 1u                    /* the 4-pole filter */
#define OBX_X_SYNC 2u
#define OBX_X_TRK 4u                   /* the filter follows the keyboard */
#define OBX_X_UNI 8u                   /* UNISON */
#define OBX_X_LO1 16u                  /* the LFO to oscillator 1 alone */
#define OBX_X_LO2 32u                  /* .. to oscillator 2 alone */
#define OBX_X_FREE 64u                 /* the LFO runs on (LFO TRIG FREE), as the original's */
#define OBX_X_RTG 128u                 /* a mono preset: every key again (MONO; else LEGATO) */

#define P4 OBX_X_P4
#define SY OBX_X_SYNC
#define TK OBX_X_TRK
#define UN OBX_X_UNI
#define L1 OBX_X_LO1
#define L2 OBX_X_LO2
#define FR OBX_X_FREE
#define RT OBX_X_RTG
/* (0.6.3, JJ: "it does not sound that much like it".) CUT, and the basses' filter sustain, are higher than 0.6's: its
 * basses had 20 .. 30 dB less between 250 and 1000 Hz than J-PRO's and J-MINI's (the cutoff follows the key, down there
 * by two octaves), and the brass, strings and pads too little above 1 kHz for a 12 dB filter's synth.
 * (0.6.4, for OBX_HW's laws.) F-SUSTAIN, SUS and RES say what 0.6.3's said, on the new curves (the filter as open, the
 * note as loud, the same damping while the key is held); DEC and REL 5 longer, for the volume's shorter tail; the slow
 * attacks 3 shorter. The brass, basses and stabs open wider at the start (FENV x 1.2 .. 1.5) down to the same sustain,
 * their volume's sustain 1 .. 1.5 dB under 0.6.3's.
 * DET, DRIFT and SPREAD (0.6.4) by a recording of the instrument the same riff was played on (JJ): its oscillators stand
 * about 20 cents apart where Arena Brass had 8, and its side signal is 16 dB under the middle (0.6.3: 22) */
static const preset_t OBX_PRESETS[] = {
    /* name, {WAV1, WAV2, FRQ2, DET, CUT, RES, MIX, FENV}, the amplitude's {A D S R}, 0 (ENV > FLT: unused), mono, the
     * sends FX(drive, chorus, delay, reverb) (the panel plays them dry: jr106.c jr_apply) */
    /* bank 1: brass */
    {"Arena Brass", {1, 1, 0, 20, 70, 30, 64, 43}, {0, 80, 107, 65}, 0, 0, FX(0, 0, 0, 20)},
    {"Poly Brass", {1, 1, 0, 17, 58, 39, 64, 54}, {8, 80, 104, 61}, 0, 0, FX(0, 0, 0, 24)},
    {"Fat Brass", {1, 3, 0, 26, 60, 39, 64, 57}, {6, 84, 102, 63}, 0, 0, FX(0, 0, 0, 24)},
    {"Soft Horns", {1, 0, 0, 12, 60, 18, 52, 36}, {41, 84, 108, 67}, 0, 0, FX(0, 0, 0, 30)},
    {"Brass Swell", {1, 1, 0, 24, 40, 48, 64, 55}, {67, 90, 117, 77}, 0, 0, FX(0, 0, 0, 36)},
    {"Power Stab", {1, 1, 0, 19, 62, 26, 64, 62}, {0, 80, 78, 59}, 0, 0, FX(0, 0, 10, 20)},
    {"Oct Brass", {1, 1, 12, 8, 66, 35, 54, 51}, {4, 80, 104, 61}, 0, 0, FX(0, 0, 0, 24)},
    {"Fifth Brass", {1, 1, 7, 6, 66, 35, 58, 51}, {4, 80, 104, 61}, 0, 0, FX(0, 0, 0, 24)},
    /* bank 2: pads */
    {"Warm Pad", {1, 1, 0, 22, 60, 24, 64, 16}, {81, 90, 117, 101}, 0, 0, FX(0, 0, 14, 50)},
    {"Slow Sweep", {3, 1, 0, 18, 26, 76, 64, 52}, {67, 100, 121, 105}, 0, 0, FX(0, 0, 20, 50)},
    {"PWM Pad", {2, 2, 0, 14, 76, 11, 64, 10}, {73, 90, 119, 97}, 0, 0, FX(0, 0, 12, 48)},
    {"Glass Pad", {2, 1, 12, 9, 72, 94, 60, 8}, {57, 96, 110, 105}, 0, 0, FX(0, 0, 24, 56)},
    {"Dark Pad", {1, 1, 0, 26, 58, 6, 64, 14}, {87, 100, 121, 105}, 0, 0, FX(0, 0, 10, 50)},
    {"Wide Pad", {3, 3, 0, 26, 66, 30, 64, 16}, {77, 96, 119, 103}, 0, 0, FX(0, 0, 14, 52)},
    {"Fifth Pad", {1, 1, 7, 12, 64, 35, 60, 16}, {79, 96, 117, 101}, 0, 0, FX(0, 0, 16, 52)},
    {"Breath Pad", {0, 1, 0, 11, 54, 80, 50, 12}, {75, 96, 114, 101}, 0, 0, FX(0, 0, 16, 56)},
    /* bank 3: strings */
    {"Poly Strings", {1, 1, 0, 24, 92, 5, 64, 8}, {67, 80, 119, 89}, 0, 0, FX(0, 0, 8, 44)},
    {"PWM Strings", {2, 2, 0, 17, 92, 5, 64, 6}, {65, 80, 119, 87}, 0, 0, FX(0, 0, 8, 44)},
    {"Solo Strings", {1, 1, 0, 10, 80, 18, 40, 10}, {53, 80, 117, 79}, 0, 0, FX(0, 0, 10, 40)},
    {"Oct Strings", {1, 1, 12, 14, 90, 5, 54, 8}, {67, 80, 119, 89}, 0, 0, FX(0, 0, 8, 46)},
    {"Soft Strings", {1, 0, 0, 14, 84, 0, 56, 8}, {77, 86, 119, 95}, 0, 0, FX(0, 0, 8, 48)},
    {"Phase Strngs", {1, 1, 0, 7, 88, 11, 64, 6}, {69, 80, 119, 91}, 0, 0, FX(0, 0, 8, 46)},
    {"Ensemble", {3, 1, 0, 26, 84, 5, 64, 8}, {69, 80, 119, 91}, 0, 0, FX(0, 0, 8, 46)},
    {"Low Strings", {1, 1, 0, 17, 76, 11, 64, 10}, {71, 84, 119, 93}, 0, 0, FX(0, 0, 8, 46)},
    /* bank 4: leads, sync */
    {"Sync Lead", {1, 1, 19, 0, 104, 18, 112, 0}, {0, 80, 121, 51}, 0, 1, FX(0, 0, 26, 24)},
    {"Sync Sweep", {1, 1, 12, 0, 100, 24, 116, 0}, {4, 90, 121, 65}, 0, 1, FX(0, 0, 28, 30)},
    {"Uni Lead", {1, 1, 0, 16, 82, 48, 64, 26}, {0, 80, 117, 51}, 0, 1, FX(0, 0, 24, 24)},
    {"Square Lead", {2, 2, -12, 6, 88, 53, 44, 16}, {2, 80, 119, 51}, 0, 1, FX(0, 0, 26, 24)},
    {"Soft Lead", {0, 2, 0, 8, 74, 35, 46, 14}, {8, 80, 119, 55}, 0, 1, FX(0, 0, 28, 30)},
    {"Sync Brass", {1, 1, 7, 0, 80, 30, 100, 36}, {4, 80, 104, 59}, 0, 0, FX(0, 0, 0, 24)},
    {"Screamer", {1, 2, 24, 0, 84, 60, 118, 14}, {0, 80, 119, 49}, 0, 1, FX(0, 0, 30, 24)},
    {"Glide Lead", {1, 1, 12, 9, 72, 57, 50, 28}, {2, 80, 117, 53}, 0, 1, FX(0, 0, 26, 26)},
    /* bank 5: bass */
    {"Fat Bass", {1, 1, 0, 13, 60, 12, 64, 58}, {0, 72, 93, 45}, 0, 1, FX(0, 0, 0, 0)},
    {"Uni Bass", {1, 1, 0, 8, 64, 4, 64, 52}, {0, 72, 95, 45}, 0, 1, FX(0, 0, 0, 0)},
    {"Pulse Bass", {2, 1, -12, 6, 54, 16, 50, 55}, {0, 70, 89, 43}, 0, 1, FX(0, 0, 0, 0)},
    {"Rubber Bass", {1, 2, 0, 6, 56, 84, 60, 63}, {0, 70, 80, 45}, 0, 1, FX(0, 0, 0, 0)},
    {"Sub Bass", {0, 1, -12, 0, 58, 0, 40, 34}, {0, 80, 102, 45}, 0, 1, FX(0, 0, 0, 0)},
    {"Sync Bass", {1, 1, 12, 0, 62, 6, 104, 44}, {0, 72, 91, 45}, 0, 1, FX(0, 0, 0, 0)},
    {"Pluck Bass", {1, 1, 0, 9, 66, 68, 64, 62}, {0, 85, 0, 55}, 0, 1, FX(0, 0, 0, 4)},
    {"Oct Bass", {1, 2, 12, 8, 62, 8, 46, 58}, {0, 72, 89, 45}, 0, 1, FX(0, 0, 0, 0)},
    /* bank 6: keys, bells, the rest */
    {"Clav Keys", {2, 1, 0, 6, 76, 81, 34, 54}, {0, 97, 0, 55}, 0, 0, FX(0, 0, 8, 16)},
    {"Soft Keys", {0, 2, 12, 6, 68, 24, 40, 26}, {0, 101, 51, 69}, 0, 0, FX(0, 0, 12, 34)},
    {"Bell Tones", {0, 0, 19, 0, 88, 68, 56, 20}, {0, 109, 0, 103}, 0, 0, FX(0, 0, 26, 50)},
    {"Glass Bells", {2, 0, 31, 0, 92, 98, 76, 10}, {0, 107, 0, 101}, 0, 0, FX(0, 0, 28, 54)},
    {"Pluck Harp", {1, 0, 12, 6, 66, 39, 48, 44}, {0, 101, 0, 91}, 0, 0, FX(0, 0, 20, 46)},
    {"Organ Tone", {2, 0, 12, 0, 80, 11, 52, 0}, {0, 64, 127, 35}, 0, 0, FX(0, 0, 0, 28)},
    {"Sample Hold", {1, 2, 0, 9, 54, 96, 64, 10}, {0, 80, 117, 61}, 0, 0, FX(0, 0, 30, 30)},
    {"Init", {1, 1, 0, 9, 70, 48, 64, 30}, {0, 64, 127, 35}, 0, 0, FX(0, 0, 0, 0)},
};
/* {filter A D S R, switches, NOISE, F-ENV, DRIFT, PW, LFO RATE, WAVE, DELAY, > PITCH, > FILTER, > PW, LEVEL, RANGE,
 *  GLIDE, UNISON's detune, SPREAD (0.6.4, JJ: 0.6's was too wide, 0.6.3's quarter of it too narrow: 0.6 of it, as recorded)} */
static const obx_x_t OBX_X[NELEM(OBX_PRESETS)] = {
    {0, 76, 36, 56, TK, 0, 0, 60, 0, 80, 0, 0, 0, 0, 0, 70, 0, 0, 40, 35},                         /* Arena Brass */
    {50, 82, 28, 58, TK, 0, 0, 66, 0, 80, 0, 0, 0, 0, 0, 72, 0, 0, 40, 38},                        /* Poly Brass */
    {40, 80, 26, 58, TK, 0, 0, 90, 30, 80, 0, 0, 0, 0, 0, 70, 0, 0, 40, 42},                       /* Fat Brass */
    {62, 84, 26, 62, TK, 0, 0, 60, 0, 89, 0, 80, 5, 0, 0, 74, 0, 0, 40, 35},                      /* Soft Horns */
    {93, 96, 51, 76, TK, 0, 0, 75, 0, 88, 0, 90, 5, 0, 0, 70, 0, 0, 40, 42},                       /* Brass Swell */
    {0, 80, 18, 54, P4 | TK, 0, 0, 60, 0, 80, 0, 0, 0, 0, 0, 74, 0, 0, 40, 31},                   /* Power Stab */
    {30, 78, 28, 56, TK, 0, 0, 60, 0, 80, 0, 0, 0, 0, 0, 74, 0, 0, 40, 35},                       /* Oct Brass */
    {30, 78, 28, 56, TK, 0, 0, 60, 0, 80, 0, 0, 0, 0, 0, 74, 0, 0, 40, 35},                       /* Fifth Brass */
    {90, 100, 53, 96, TK | FR, 0, 0, 75, 0, 50, 0, 0, 0, 0, 0, 76, 0, 0, 40, 54},                 /* Warm Pad */
    {113, 112, 20, 100, P4 | FR, 0, 0, 36, 20, 50, 0, 0, 0, 0, 0, 71, 0, 0, 40, 54},              /* Slow Sweep */
    {80, 100, 63, 92, TK | FR, 0, 0, 60, 0, 54, 0, 0, 0, 0, 44, 70, 0, 0, 40, 59},                /* PWM Pad */
    {70, 100, 45, 100, TK | FR, 0, 0, 75, 40, 46, 0, 0, 0, 4, 0, 69, 0, 0, 40, 59},               /* Glass Pad */
    {96, 104, 53, 100, P4 | TK | FR, 0, 0, 90, 0, 50, 0, 0, 0, 0, 0, 71, 0, 0, 40, 54},           /* Dark Pad */
    {88, 100, 59, 98, TK | FR, 0, 0, 100, 24, 44, 0, 0, 0, 6, 20, 70, 0, 0, 40, 76},               /* Wide Pad */
    {88, 100, 53, 96, TK | FR, 0, 0, 75, 0, 50, 0, 0, 0, 0, 0, 77, 0, 0, 40, 54},                 /* Fifth Pad */
    {84, 100, 53, 96, TK | FR, 46, 0, 75, 0, 40, 0, 0, 0, 8, 0, 75, 0, 0, 40, 59},               /* Breath Pad */
    {70, 90, 76, 84, TK | FR, 0, 0, 90, 0, 90, 0, 90, 5, 0, 0, 70, 0, 0, 40, 59},                 /* Poly Strings */
    {70, 90, 76, 84, TK | FR | L1, 0, 0, 75, 0, 62, 0, 0, 0, 0, 50, 66, 0, 0, 40, 59},            /* PWM Strings */
    {60, 90, 76, 76, TK | FR, 0, 0, 60, 0, 91, 0, 84, 6, 0, 0, 73, 0, 0, 40, 31},                 /* Solo Strings */
    {70, 90, 76, 84, TK | FR, 0, 0, 90, 0, 90, 0, 90, 5, 0, 0, 71, 0, 0, 40, 59},                 /* Oct Strings */
    {80, 90, 76, 90, P4 | TK | FR, 0, 0, 75, 0, 88, 0, 90, 5, 0, 0, 69, 0, 0, 40, 54},            /* Soft Strings */
    {72, 90, 76, 86, TK | FR | L2, 0, 0, 60, 0, 40, 0, 0, 5, 0, 0, 69, 0, 0, 40, 66},             /* Phase Strngs */
    {72, 90, 76, 86, TK | FR, 0, 0, 100, 10, 58, 0, 0, 0, 0, 30, 68, 0, 0, 40, 76},                /* Ensemble */
    {74, 90, 76, 88, TK | FR, 0, 0, 90, 0, 88, 0, 90, 5, 0, 0, 69, -12, 0, 40, 54},                /* Low Strings */
    {0, 84, 18, 50, SY | TK, 0, 70, 30, 0, 90, 0, 80, 7, 0, 0, 77, 0, 36, 40, 0},                 /* Sync Lead */
    {99, 104, 31, 70, SY | TK, 0, 96, 30, 0, 90, 0, 80, 7, 0, 0, 77, 0, 0, 40, 0},                /* Sync Sweep */
    {0, 76, 38, 46, TK | UN, 0, 0, 90, 0, 90, 0, 80, 6, 0, 0, 70, 0, 47, 50, 47},                  /* Uni Lead */
    {0, 76, 38, 46, TK, 0, 0, 45, 0, 90, 0, 84, 7, 0, 0, 68, 0, 36, 40, 0},                        /* Square Lead */
    {20, 80, 45, 50, TK, 0, 0, 45, 10, 89, 0, 86, 7, 0, 0, 68, 0, 41, 40, 0},                      /* Soft Lead */
    {30, 80, 23, 54, SY | TK, 0, 40, 60, 0, 80, 0, 0, 0, 0, 0, 77, 0, 0, 40, 35},                 /* Sync Brass */
    {0, 90, 25, 44, P4 | SY | TK, 0, 104, 30, 30, 90, 0, 76, 8, 0, 0, 72, 0, 32, 40, 0},          /* Screamer */
    {0, 78, 38, 48, TK, 0, 0, 60, 0, 90, 0, 84, 7, 0, 0, 75, 0, 74, 40, 0},                       /* Glide Lead */
    {0, 67, 14, 40, P4 | TK | RT, 0, 0, 45, 0, 80, 0, 0, 0, 0, 0, 76, -12, 0, 40, 0},             /* Fat Bass */
    {0, 69, 9, 40, P4 | TK | UN, 0, 0, 60, 0, 80, 0, 0, 0, 0, 0, 73, -12, 0, 36, 35},              /* Uni Bass */
    {0, 65, 17, 38, P4 | TK | RT, 0, 0, 45, 30, 80, 0, 0, 0, 0, 0, 79, -12, 0, 40, 0},            /* Pulse Bass */
    {0, 65, 10, 40, P4 | TK | RT, 0, 0, 45, 0, 80, 0, 0, 0, 0, 0, 78, -12, 0, 40, 0},             /* Rubber Bass */
    {0, 72, 24, 40, P4 | TK, 0, 0, 30, 0, 80, 0, 0, 0, 0, 0, 74, -12, 20, 40, 0},                 /* Sub Bass */
    {0, 63, 11, 40, P4 | SY | TK | RT, 0, 50, 30, 0, 80, 0, 0, 0, 0, 0, 80, -12, 0, 40, 0},        /* Sync Bass */
    {0, 63, 0, 46, TK | RT, 0, 0, 45, 0, 80, 0, 0, 0, 0, 0, 90, -12, 0, 40, 0},                   /* Pluck Bass */
    {0, 67, 18, 40, P4 | TK | RT, 0, 0, 45, 20, 80, 0, 0, 0, 0, 0, 77, -12, 0, 40, 0},            /* Oct Bass */
    {0, 64, 4, 44, TK, 0, 0, 45, 44, 80, 0, 0, 0, 0, 0, 73, 0, 0, 40, 19},                        /* Clav Keys */
    {0, 76, 15, 60, TK, 0, 0, 45, 0, 86, 0, 0, 0, 0, 0, 77, 0, 0, 40, 31},                        /* Soft Keys */
    {0, 84, 0, 90, TK, 0, 0, 30, 0, 80, 0, 0, 0, 0, 0, 77, 0, 0, 40, 42},                         /* Bell Tones */
    {0, 88, 0, 90, TK, 0, 0, 30, 50, 80, 0, 0, 0, 0, 0, 75, 0, 0, 40, 47},                        /* Glass Bells */
    {0, 72, 0, 80, TK, 0, 0, 45, 0, 80, 0, 0, 0, 0, 0, 78, 0, 0, 40, 35},                         /* Pluck Harp */
    {0, 0, 127, 0, TK, 0, 0, 30, 0, 92, 0, 0, 0, 0, 0, 69, 0, 0, 40, 24},                          /* Organ Tone */
    {0, 70, 31, 50, FR, 0, 0, 45, 20, 98, 4, 0, 0, 30, 0, 62, 0, 0, 40, 35},                       /* Sample Hold */
    {0, 64, 34, 30, TK, 0, 0, 45, 0, 80, 0, 0, 0, 0, 0, 63, 0, 0, 40, 0},                          /* Init */
};
#undef P4
#undef SY
#undef TK
#undef UN
#undef L1
#undef L2
#undef FR
#undef RT

static void obx_preset_x(int16_t *p, uint32_t pi)
{
    const obx_x_t *x;
    if (pi >= NELEM(OBX_X))
        return;
    x = &OBX_X[pi];
    p[OBX_FATK] = x->fa;
    p[OBX_FDEC] = x->fd;
    p[OBX_FSUS] = x->fs;
    p[OBX_FREL] = x->fr;
    p[OBX_POLE] = (x->sw & OBX_X_P4) != 0;
    p[OBX_SYNC] = (x->sw & OBX_X_SYNC) != 0;
    p[OBX_TRK] = x->sw & OBX_X_TRK ? 127 : 0;
    p[OBX_LDST] = x->sw & OBX_X_LO1 ? 1 : x->sw & OBX_X_LO2 ? 2 : 0;
    p[OBX_NOISE] = x->noise;
    p[OBX_PENV] = x->penv;
    p[OBX_DRIFT] = x->drift;
    p[P_ED_FX] = x->pw;
    p[P_LRATE] = x->lrate;
    p[P_LWAVE] = x->lwave;
    p[P_LFADE] = x->lfade;
    p[P_LTRIG] = (x->sw & OBX_X_FREE) != 0;
    p[P_LD_PIT] = x->ldpit;
    p[P_LD_FLT] = x->ldflt;
    p[P_LD_SHP] = x->ldshp;
    p[P_LEVEL] = x->level;
    p[P_TRANS] = x->trans;
    p[P_GLIDE] = x->glide;
    p[P_DETUNE] = x->detune;
    p[P_SPRD] = x->spread;
    p[OBX_HW] = 2;
    if (x->sw & OBX_X_UNI)
        p[P_VOICE] = V_UNISON;
    else if (x->sw & OBX_X_RTG)
        p[P_VOICE] = V_MONO;
}

static const engine_t ENG_OBX = {
    .name = "OBX",
    .page_title = {"OSC", "FILTER"},
    .edit = {
        {"WAV1", F_ENUM, 0, 3, 1, N_OBX_W, 0},
        {"WAV2", F_ENUM, 0, 3, 1, N_OBX_W, 0},
        {"FRQ2", F_INT, -24, 36, 0, 0, "st"},
        {"DET", F_INT, 0, 60, 6, 0, "ct"},
        {"CUT", F_CUTOFF, 0, 127, 70, 0, 0},
        {"RES", F_PCT, 0, 127, 20, 0, 0},
        {"MIX", F_PCT, 0, 127, 64, 0, 0},
        {"FENV", F_BIPCT, -64, 63, 30, 0, 0},
    },
    .presets = OBX_PRESETS,
    .npresets = NELEM(OBX_PRESETS),
    .knob = {P_E4, P_E5, P_E7, P_E3},
    .poly = 8,                     /* eight voices, as the largest of the original */
    .keep = 0x63u,                 /* the 12 dB filter's two states, the last cutoff, the mix's last sample (s[2] s[3]:
                                    * obx_note_on leaves them; s[4]: it restarts the envelope from where it is) */
    .amp = obx_amp,
    .note_on = obx_note_on,
    .render = obx_render,
    .block = obx_block,
    .mem = sizeof(obx_part_t),
};
