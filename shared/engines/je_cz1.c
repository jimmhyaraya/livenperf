/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* The phase-distortion engine of both firmwares (J-CZ1), from the J Edition's eng_cz.c (0.6 .. 0.6.4). It is the mid-80s
 * phase-distortion sound generator's own arithmetic, in the integers it used:
 *
 *   the oscillator  an 11-bit phase counter read through a transfer function into a 12-bit, unipolar cosine; DCW
 *                   (10 bits) is how far the function's pivot is from the middle. The transfer functions (sawtooth,
 *                   square, pulse, double sine, saw-pulse, resonance), the three windows of the resonance waves
 *                   (sawtooth, triangle, trapezoid), the pitch's limit on DCW (the pivot is never under ~4 samples),
 *                   the exponential volume (78 dB) applied before the wave is centred (13 bits a line: tails turn
 *                   grainy as the instrument's), ring modulation after the volumes (line 1 x line 2, line 1 still
 *                   heard) and the noise modulation (line 2's pitch is the note or 32 semitones above it, drawn every
 *                   8 samples) follow the NEC uPD933's behaviour as documented by MAME's emulation of the chip
 *                   (src/devices/sound/upd933.cpp, Copyright Devin Acker, BSD-3-Clause: its text and notice are in
 *                   LICENSES/BSD-3-Clause-MAME-upd933.txt; the formulas were re-written here for this engine's fixed
 *                   point, 44.1 kHz and per-block control: see LICENSING.md).
 *   WAVE / WAVE 2   alternate every other cycle (the phase's top bit); one window for the pair, the resonant one's
 *   DCW             per sample (a line from the last block's value to this one's): no steps in a sweep
 *   the envelopes   level ramps, as the instrument's: the DCA's level is linear in dB (the attack swells late, a
 *                   decay falls at a steady dB / s and reaches SUS in a finite time), DCW's is linear. Felucca's ADSR
 *                   values drive them (the four faders: the DCA; the DCW envelope: its own A D S R, or the faders'
 *                   while DCW ENV is AMP), not the instrument's 8 steps.
 *   key follow      DCW (duller up the keyboard) and DCA (faster up the keyboard), 0..9. The instrument's own
 *                   curves are not public: these are approximations with its ten amounts.
 *   line 2          its own wave (or line 1's pair), interval, detune, level, share of DCW and a fade of its own
 *                   (an attack layer), mixed, ring-modulated or noise-modulated; a pitch envelope (up, falling to
 *                   the note).
 *   the output      the chip's wave has a DC part that follows the level (a pulse rests at its floor); the instrument's
 *                   output is AC-coupled, so a voice is too here (a one-pole blocker, ~14 Hz, whose tail the voice
 *                   waits for before it ends). A voice the host cuts (taken for another note, killed) cannot wait: its
 *                   lines hold their level and the fade goes after the blocker, down to nothing
 *   the output's treble (by the service manual's circuits: the 40 kHz hold and the line stage's 17.1 kHz)
 *                   -2.2 dB at 10 kHz, -4.6 at 15 kHz: an average of two samples, 21/32 and 11/32
 * Not the instrument's: SUB and FOLD (rendered at the voice's level, without the 13-bit volume; FOLD's sine folder is
 * Felucca-Engines', Leo Kuroshita), velocity, the LFO's modulation of DCW.
 *
 * The host defines, before the include, where each value is (ids of t->p):
 *   CZ_W1 CZ_W2   WAVE 0..7, WAVE 2 0..8 (0 none)      CZ_DCW CZ_ENV   DCW, its envelope's amount
 *   CZ_DTN        line 2's detune, cents 0..127        CZ_LINE         MIX RING NOISE
 *   CZ_SUB CZ_FOLD                                     CZ_DA DD DS DR  the DCW envelope (0 0 127 0)
 *   CZ_DLINK      >= 64: the DCW envelope is the volume's
 *   CZ_L2W        line 2's wave (0: line 1's)          CZ_L2P          line 2's interval, semitones up (0..48)
 *   CZ_L1L CZ_L2L the lines' levels (127)              CZ_L1D CZ_L2D   their shares of DCW (127: all of it)
 *   CZ_L2T        line 2's own fade (127: none)        CZ_KFW CZ_KFA   key follow 0..9: DCW, DCA
 *   CZ_PT CZ_PA   the pitch envelope's time, height (0: none)
 *   CZ_HW         (JE_OLD_LAW only) 0: a sound of before 0.6.4, without the output's treble
 * and CZ_MEM(t) (the part's cz_part_t, cleared at first use), CZ_ENVK(t) (the volume's steps this block: ATK's linear,
 * DEC's and REL's exponential, as ENV_LIN / ENV_EXP give them), CZ_SYNCED(t) (they are not the tables': a tempo's),
 * CZ_FADING(t) (the host is taking the part down or up: treated as a voice given up); CZ_SOFT_REL 1: a host that does not
 * hold a release under ~2 ms back itself.
 *
 * A voice's state: ph[0], ph[1] the lines' phases (a cycle is 2^31: bit 31 is the WAVE / WAVE 2 turn), ph[2] SUB's;
 * s[0] the DCA's level (65536 an octave, CZ_LMAX full), s[1] the DCW envelope (Q24), s[2] the DCW knob gliding (Q8),
 * s[3] the blocks since the note-on and the flags, s[4] s[5] the DC blocker (the last input, the output in Q8), s[6]
 * the last block's DCW (-1: none yet), s[7] the waves / lines last rendered (a change is crossfaded over a block).
 * In the part's engine memory: where each line's level and DCW, SUB, FOLD and the fade ended the last block (cz_vst_t),
 * so that a repeated note (line 2's fade starting over), a turned value or a voice taken back goes on from there. */
#include "je_cz1_tables.h"
#ifndef JE_HOT
#define JE_HOT                                  /* the host's: where a voice's loop goes (fast memory) .. */
#define JE_FAR(f) f                             /* .. and a call from there to a function that stays in the flash */
#endif

/* CZ_FULL 1 (the host's; 0: none of this): the instrument complete, in the sounds that ask for it (CZ_ISFULL(p)); the
 * others play as before, sample for sample. What it has over them, as the owner's manual tells it:
 *   two lines       each with FIRST and SECOND waves (SECOND in turns with FIRST), its own DCO, DCW and DCA envelopes and
 *                   its own DCW and DCA key follow
 *   the envelopes   up to eight steps of RATE and LEVEL, 0..99: a RATE is a slope, so a step lasts as long as its LEVEL
 *                   is far. A step may be the SUSTAIN one (held there while the key is), one is END (its LEVEL is 0). A key
 *                   let go sends the envelope to the step after SUSTAIN, or to END if none is
 *   LINE SELECT     1, 2, 1+2', 1+1' (line 1 twice); RING or NOISE where two lines sound
 *   DETUNE          of the second line heard: + or -, octaves, notes, sixtieths of a semitone
 * and its tone's values: CF_W1A CF_W1B line 1's FIRST 0..7 and SECOND 0..8 (0 none), CF_W2A (1..8) CF_W2B line 2's,
 * CF_SEL 0..3, CZ_LINE, CF_NEG CF_OCT CF_NOTE CF_FINE, CF_KFW(k) CF_KFA(k); its envelopes: CZ_TONE(t), a cz_tone_t.
 * Documented: all of the above. ESTIMATED: a RATE's time (a slope that doubles each 8 of the 127 steps the tone data
 * holds, a full swing from about a minute to about 1 ms), the DCA's LEVEL (0.6 dB a step), the key follows' curves.
 * The DCO's LEVEL, derived: an eighth of a semitone up to 63, then 2 semitones: Casio's Sound Data Book says of ELEC. BASS 2
 * (LEVEL 66 once the key is let go) "1 octave higher", and COMPUTER GAME's 32, 58, 66 are then a third, a fifth, an octave. */
#ifndef CZ_FULL
#define CZ_FULL 0
#endif
#ifndef CZ_TMIX
#define CZ_TMIX CZ_FULL                         /* the host's: 0, a complete tone without TONE MIX (LIVEnPERF: its LAYER) */
#endif
#if CZ_FULL
enum { CZE_DCO, CZE_DCW, CZE_DCA };     /* + 3 for line 2 */
#define CZ_NENV 6u
#define CZ_TONE_LEN 128u
typedef struct {                        /* 7-bit bytes, so that it travels and is stored as they are */
    uint8_t rate[CZ_NENV][8], level[CZ_NENV][8];   /* 0..99 */
    uint8_t sus[CZ_NENV], end[CZ_NENV];            /* the SUSTAIN step 1..8 (0: none), the END one 1..8 */
    uint8_t rsv[18];
    uint8_t sig[2];                                /* 'C' 'Z' */
} cz_tone_t;
_Static_assert(sizeof(cz_tone_t) == CZ_TONE_LEN, "a CZ tone's envelopes: 128 bytes");
#define CZ_XTOP (127 << 16)             /* an envelope's value at full */
#define CZ_SLOPE_K ((int32_t)(8323072.0 * CTL / 44.1 / 65536.0 * 1.0905077 * 8.0 * 0.5))   /* cz_slope: 127's step a block (2 ms for all of it: SYNTH. STRINGS 2's release, RATE 39, measured on a recording: 35 to 40 dB a second) */
#ifdef CZ_TONE_HOST                     /* (a host that keeps them its own way: CZ_TONE(t) is this, its own) */
static const cz_tone_t *cz_tone_of(const track_t *t);
#else
static cz_tone_t cz_tone[NTRK] CZ_POOL;      /* the tracks' */
#endif
static inline uint32_t cz_line_of(const int16_t *p, uint32_t i)      /* the i-th line heard: 0 line 1, 1 line 2 */
{
    int32_t s = clamp(p[CF_SEL], 0, 3);
    return s == 1 || (s == 2 && i) ? 1u : 0u;
}
#endif

typedef struct {
    int32_t a[2], d[2];          /* the lines' level (Q15 << 5) and DCW ((0..1016) << 16) at the last block's end */
    int32_t lv;                  /* the voice's own level there (Q15); a cut voice's lines hold it */
    int32_t g;                   /* the fade of a voice given up, after the blocker (Q15) */
    int32_t sub, fold;           /* SUB, FOLD gliding (Q8) */
#if CZ_SOFT_REL
    int32_t am, ref;             /* the volume's last value, its last one with the key down (Q15) */
#endif
#if CZ_FULL
    int32_t ev[CZ_NENV];         /* the envelopes' values (0 .. CZ_XTOP) and the steps they are in (8: past END) */
    uint8_t es[CZ_NENV];
    uint8_t mx;                  /* the sound it plays: 0 the track's, 1 2 one of mix (TONE MIX) */
#endif
} cz_vst_t;
#if CZ_FULL
/* TONE MIX: a second sound over the track's, on voices of its own (the host starts them, cz_part_t.next). Kept here, whole
 * and by itself: the track holds only which one and its level */
typedef struct {
    int16_t p[P_COUNT];
    cz_tone_t q;                 /* (a complete tone, always) */
    int16_t ref, oct;            /* CF_MIX's value it was made for; its octaves over the track's sound */
    int32_t g;                   /* its level against the track's sound, LEVEL at 9 (Q15) */
} cz_mix_t;
#endif
typedef struct {
    cz_vst_t v[NVOICE];
#if CZ_TMIX
    cz_mix_t mix[2];             /* the one for the notes to come (cur: 1 2, 0 none) and the one before it, still sounding */
    uint8_t cur, next;           /* next: the coming note-on's sound (cz_vst_t.mx), 0 again after it */
#endif
    uint32_t rng;                /* the noise modulation's draws (the part's own: two cores may render two parts) */
} cz_part_t;

static const char *const N_CZ_LINE[] = {"MIX", "RING", "NOISE"};
static const char *const N_CZ_L2W[] = {"SAME", "SAW", "SQR", "PLS", "DSIN", "SPLS", "RSAW", "RTRI", "RTRP"};

/* the ten key follow amounts, as the instrument's tone data holds them (DCW: 0..255, DCA: 0..95) */
static const uint8_t CZ_KFW_AMT[10] = {0x00, 0x1F, 0x2C, 0x39, 0x46, 0x53, 0x60, 0x6E, 0x92, 0xFF};
static const uint8_t CZ_KFA_AMT[10] = {0x00, 0x08, 0x11, 0x1A, 0x24, 0x2F, 0x3A, 0x45, 0x52, 0x5F};

#define CZ_LMAX (13 << 16)             /* the DCA's level: 65536 an octave, 13 octaves (78 dB) to full */
#define CZ_F_ATK 0x40000000            /* s[3]: the DCA is in its attack, the DCW envelope in its own */
#define CZ_F_WATK 0x20000000
#define CZ_F_LEG 0x10000000            /* s[3]: the last block went through FOLD / SUB's path (the blocker's state is its) */
#define CZ_F_RE 0x08000000             /* s[3]: struck again while it sounded, DCW still on its way up */
#define CZ_AGE 0x00FFFFFF              /* s[3]: the blocks since the note-on */
#define CZ_TAIL (48 << 8)              /* the DC blocker's output (Q8) under which a silent voice may end: -60 dB */
#define CZ_SWG 512                     /* Q8 a block: DCW's, SUB's and FOLD's knob gliding (a CC's jump 0 .. 127: 46 ms) */

/* the DCA's level to an amplitude, Q15: 2^(l / 65536) / 8192, 0 at 0 (the chip's volume table) */
static inline int32_t cz_exp(int32_t l)
{
    uint32_t o, f, i;
    int32_t m;
    if (l <= 0)
        return 0;
    if (l >= CZ_LMAX)
        return 32767;
    o = (uint32_t)l >> 16;
    f = (uint32_t)l & 0xFFFFu;
    i = f >> 10;
    m = CZ_EXP[i] + ((((int32_t)CZ_EXP[i + 1u] - CZ_EXP[i]) * (int32_t)(f & 1023u)) >> 10);   /* 16384 .. 32768 */
    return m >> (12u - o);
}

/* how much faster the DCA's envelope runs at this key (DCA key follow), Q8: at 9 twice as fast an octave, above C2 */
static inline int32_t cz_kfa(const int16_t *p, uint32_t note)
{
    int32_t nn = clamp((int32_t)note - 36, 0, 72), e, m;
    uint32_t i, f;
    if (p[CZ_KFA] <= 0)
        return 256;
    e = CZ_KFA_AMT[clamp(p[CZ_KFA], 0, 9)] * nn * 57;                    /* octaves, Q16: amount / 95 x nn / 12 */
    f = (uint32_t)e & 0xFFFFu;
    i = f >> 10;
    m = CZ_EXP[i] + ((((int32_t)CZ_EXP[i + 1u] - CZ_EXP[i]) * (int32_t)(f & 1023u)) >> 10);
    return (m >> 6) << ((uint32_t)e >> 16);                              /* <= 256 x 2^6 */
}

/* a level step a block, key follow applied, at most a quarter of the range (the chip's fastest rate: ~3 ms) */
static inline int32_t cz_step(int32_t st, int32_t kf)
{
    if (st > CZ_LMAX / 4)
        st = CZ_LMAX / 4;
    if (kf != 256)
        st = (st * (kf >> 4)) >> 4;                                      /* <= 2^18 x 2^10 */
    return st > CZ_LMAX / 4 ? CZ_LMAX / 4 : st < 1 ? 1 : st;
}

/* the volume's DEC / REL as a line (what DCW does with them): the table's; a tempo's (k, exponential) by its time */
static inline int32_t cz_lin(const track_t *t, uint32_t id, uint32_t k)
{
    return CZ_SYNCED(t) ? (int32_t)((k * 1781u) >> 5) : (int32_t)ENV_LIN[t->p[id] & 127];   /* 256 / 4.6 */
}

#if CZ_FULL
/* VIBRATO's RATE and DEPTH, 0..99, in the tone data: 1 a step up to 31, then 2, 4, 8, 16, 32 each 16 (99: 639) */
static inline int32_t cz_vseg(int32_t x)
{
    int32_t s = x < 32 ? 0 : (x >> 4) - 1;
    return x < 32 ? x : ((17 + (x & 15)) << s) - 1;
}
/* RATE's unit as a step a block: 0.0585 Hz. Measured on recordings of the instrument whose sheets are known (51: 4.7 Hz,
 * 53: 5.0 Hz) */
#define CZ_VRATE_K ((uint32_t)(0.0585 * 4294967296.0 * CTL / 44100.0))
static inline uint32_t cz_vinc(int32_t r127) { return (uint32_t)cz_vseg((clamp(r127, 0, 127) * 198 + 127) / 254) * CZ_VRATE_K; }
/* DEPTH: LFO > PITCH holds half of it (a signed 7-bit value; below 0 the falling wave), CF_VODD whether it is odd. Its
 * unit 1/64 semitone (18: 28 cents to the peak, the 21 to 23 of the fundamental measured on two string sounds) */
static inline int32_t cz_vdepth99(const int16_t *p)
{
    int32_t d = p[P_LD_PIT];
    d = 2 * (d < 0 ? -d : d) - (d && p[CF_VODD] ? 1 : 0);
    return d > 99 ? 99 : d;
}
static inline void cz_vdepth_set(int16_t *p, int32_t x, int neg)
{
    p[P_LD_PIT] = (int16_t)(neg ? -((x + 1) / 2) : (x + 1) / 2);
    p[CF_VODD] = (int16_t)(x & 1);
}
static inline int32_t cz_vdepth(const int16_t *p)
{
    int32_t v = cz_vseg(cz_vdepth99(p));
    return p[P_LD_PIT] < 0 ? -v : v;
}
/* a RATE of envelope k as the tone data holds it, 0..127 */
static inline int32_t cz_rate(uint32_t k, int32_t r)
{
    r = clamp(r, 0, 99);
    return k % 3u == CZE_DCO ? r * 127 / 99 : r * 119 / 99 + (k % 3u == CZE_DCW ? 8 : 0);
}
/* .. and as a step a block of CZ_XTOP's scale, kf octaves (Q16) faster: 2 ms for all of it at 127, twice as long each 8 */
static int32_t cz_slope(int32_t r, int32_t kf)
{
    int32_t e = (r << 13) + kf, m, i, st;
    if (e > (127 << 13))
        e = 127 << 13;
    i = (e >> 10) & 63;
    m = CZ_EXP[i] + ((((int32_t)CZ_EXP[i + 1] - CZ_EXP[i]) * (e & 1023)) >> 10);         /* 16384 .. 32768 */
    st = (m * CZ_SLOPE_K) >> (17 - (e >> 16));
    return st < 1 ? 1 : st;
}
/* a LEVEL, 0..99, on CZ_XTOP's scale */
static inline int32_t cz_level(uint32_t k, int32_t l)
{
    l = clamp(l, 0, 99);
    if (k % 3u == CZE_DCA)
        l = l ? l + 28 : 0;
    else if (k % 3u == CZE_DCW)
        return l * ((127 << 16) / 99);
    else if (l > 63)
        l += 4;
    return l << 16;
}
/* the octaves (Q16) the DCA's envelope runs faster at this key, cz_kfa's */
static inline int32_t cz_kfa_oct(int32_t amt, uint32_t note)
{
    return CZ_KFA_AMT[clamp(amt, 0, 9)] * clamp((int32_t)note - 36, 0, 72) * 57;
}
/* envelope k a block on */
static void cz_env(const cz_tone_t *q, cz_vst_t *z, uint32_t k, int held, int32_t kf)
{
    int32_t end = clamp(q->end[k], 1, 8) - 1, sus = (int32_t)clamp(q->sus[k], 0, 8) - 1, s = z->es[k], x = z->ev[k], tg, st;
    if (sus >= end)
        sus = -1;                                        /* (END is never held) */
    if (!held && s <= sus)
        s = sus + 1;
    else if (!held && sus < 0 && s < end)
        s = end;
    if (s > end) {
        x = 0;
    } else {
        tg = s == end ? 0 : cz_level(k, q->level[k][s]);
        st = cz_slope(cz_rate(k, q->rate[k][s]), kf);
        x = x > tg ? (x - st < tg ? tg : x - st) : (x + st > tg ? tg : x + st);
        if (x == tg && !(held && s == sus))
            s++;
    }
    z->ev[k] = x;
    z->es[k] = (uint8_t)s;
}
static inline int32_t cz_xexp(int32_t x) { return cz_exp((((x >> 7) * 13417) >> 10)); }   /* the DCA's value: Q15 */
#if CZ_TMIX
static inline const cz_mix_t *cz_mx(track_t *t, const cz_vst_t *z) { return z->mx ? &CZ_MEM(t)->mix[(z->mx - 1u) & 1u] : 0; }
/* TONE MIX on in values p: its LEVEL 1..9, else 0 */
static inline int32_t cz_mix_lv(const int16_t *p) { return CZ_ISFULL(p) && p[CF_MIX] > 0 && p[CF_MIXL] > 0 && p[CF_MIXL] < 10 ? p[CF_MIXL] : 0; }
#else
#define cz_mx(t, z) ((const cz_mix_t *)0)
#define cz_mix_lv(p) 9
#endif
static inline uint32_t cz_nlines(const int16_t *p) { return clamp(p[CF_SEL], 0, 3) > 1 ? 2u : 1u; }
static inline int cz_full_on(track_t *t)
{
    const cz_tone_t *q = CZ_TONE(t);
    return CZ_ISFULL(t->p) && q->sig[0] == 'C' && q->sig[1] == 'Z';
}
/* the amp hook of a complete tone: the lines' own DCA set their levels (cz_render), the voice's is full while one sounds */
static int32_t cz_full_amp(track_t *t, voice_t *v, int32_t adsr)
{
    cz_vst_t *z = &CZ_MEM(t)->v[(uint32_t)(v - t->v) % NVOICE];
    const cz_mix_t *x = cz_mx(t, z);
    const cz_tone_t *q = x ? &x->q : CZ_TONE(t);
    const int16_t *p = x ? x->p : t->p;
    uint32_t i, n = cz_nlines(p), l0 = cz_line_of(p, 0);
    int held = v->stage != 3u, on = 0;
    if (!v->active)
        return 0;
    if (v->stage == 4u)                                  /* given up: the host's fade */
        return clamp(adsr, 0, 32767);
    if ((v->s[3] & CZ_AGE) < CZ_AGE)
        v->s[3]++;
    for (i = 0; i < n; i++) {
        uint32_t l = 3u * cz_line_of(p, i);
        if (i && l == 3u * l0)                           /* (1+1': line 1's, once) */
            continue;
        cz_env(q, z, l + CZE_DCO, held, 0);
        cz_env(q, z, l + CZE_DCW, held, 0);
        cz_env(q, z, l + CZE_DCA, held, cz_kfa_oct(p[CF_KFA(l / 3u)], (uint32_t)clamp(v->note + (x ? x->oct * 12 : 0), 0, 127)));
        on |= z->ev[l + CZE_DCA] > 0 || (z->es[l + CZE_DCA] < clamp(q->end[l + CZE_DCA], 1, 8) &&
                                         !(held && z->es[l + CZE_DCA] + 1 == q->sus[l + CZE_DCA]));
    }
    if (!on && v->s[5] < CZ_TAIL && v->s[5] > -CZ_TAIL) {
        if (!held) {
            v->env = 0;
            v->stage = 0;
            v->active = 0;
        } else {
            v->stage = 2;
            v->env = 1 << 24;
        }
        return 0;
    }
    if (held)
        v->stage = 2;
    v->env = 1 << 24;
    return on ? 32767 : 1;
}
#endif
/* the amp hook (once a block, after the host's ADSR): both envelopes. The DCA's level in s[0]: the attack a line up
 * to full in ATK's time (in dB: the swell comes late), then a line down to SUS (DEC: 40 dB in its time, as the ADSR's
 * exponential fell), the release a line down to nothing (REL); the voice ends there. The host's ADSR only gates: its
 * value is pinned so that it neither ends the voice nor reads as a voice that never sounded (cz_note_on). The DCW
 * envelope in s[1]: lines too (ATK's time up, DEC's down to SUS, REL's to 0), from its own values or the faders'. */
static int32_t cz_amp1(track_t *t, voice_t *v, int32_t adsr)
{
    const int16_t *p = t->p;
    int32_t l = v->s[0], w = v->s[1], f = v->s[3], kf, st, tg;
    const uint32_t *ek = CZ_ENVK(t);
    int own = p[CZ_DLINK] < 64;
#if JE_OLD_LAW
    int legacy = p[CZ_SUB] > 0 || p[CZ_FOLD] > 0;
#else
    int legacy = (f & CZ_F_LEG) != 0;
#endif
#if CZ_FULL
    if (cz_full_on(t))
        return cz_full_amp(t, v, adsr);
#endif
    if (!v->active)                                     /* the host ended it (given up for another part) */
        return 0;
#if !JE_OLD_LAW                                         /* (the J Edition: its host puts the stage back and fades it) */
    if (v->stage == 4u)                                 /* given up: as it is, by the host's fade (its pinned value falling) */
        return mulq15(cz_exp(l), clamp(f & CZ_F_ATK ? adsr << 4 : adsr, 0, 32767));
#endif
    if ((f & CZ_AGE) < CZ_AGE)
        f++;
    kf = cz_kfa(p, v->note);
    if (v->stage == 3u) {                               /* released */
        st = own ? (int32_t)ENV_LIN[p[CZ_DR] & 127] : cz_lin(t, P_REL, ek[2]);
        w -= st > (1 << 24) / 5 ? (1 << 24) / 5 : st;
        if (w < 0)
            w = 0;
        l -= cz_step((int32_t)((ek[2] * 23637u) >> 14), kf);
        if (l <= 0) {
            l = 0;
            if (legacy || (v->s[5] < CZ_TAIL && v->s[5] > -CZ_TAIL)) {   /* (the blocker's tail has rung out) */
                v->s[0] = 0;
                v->s[1] = w;
                v->s[3] = f;
                v->env = 0;
                v->stage = 0;
                v->active = 0;
                return 0;
            }
        }
        v->env = 1 << 24;
    } else {                                            /* held */
        if (f & CZ_F_WATK) {
            st = (int32_t)(own ? ENV_LIN[p[CZ_DA] & 127] : ek[0]);
            w += st > (1 << 24) / 5 ? (1 << 24) / 5 : st;
            if (w >= (1 << 24)) {
                w = 1 << 24;
                f &= ~(CZ_F_WATK | CZ_F_RE);
            }
        } else {
            tg = clamp(own ? p[CZ_DS] : p[P_SUS], 0, 127) * 132104;      /* (1 << 24) / 127 */
            st = own ? (int32_t)ENV_LIN[p[CZ_DD] & 127] : cz_lin(t, P_DEC, ek[1]);
            if (st > (1 << 24) / 5)
                st = (1 << 24) / 5;
            w = w > tg ? (w - st < tg ? tg : w - st) : (w + st > tg ? tg : w + st);
        }
        if (f & CZ_F_ATK) {
            l += cz_step((int32_t)((ek[0] * 13u) >> 8), kf);   /* CZ_LMAX in ATK's time */
            if (l >= CZ_LMAX) {
                l = CZ_LMAX;
                f &= ~CZ_F_ATK;
            }
        } else {
            tg = (int32_t)CZ_LOG[clamp(p[P_SUS], 0, 127)] << 4;
            st = cz_step((int32_t)((ek[1] * 23637u) >> 14), kf);
            l = l > tg ? (l - st < tg ? tg : l - st) : (l + st > tg ? tg : l + st);
        }
        v->stage = f & CZ_F_ATK ? 1u : 2u;
        v->env = f & CZ_F_ATK ? 1 << 20 : 1 << 24;
    }
    v->s[0] = l;
    v->s[1] = w;
    v->s[3] = f;
    adsr = cz_exp(l);
    if (!adsr && !legacy && (v->s[5] >= CZ_TAIL || v->s[5] <= -CZ_TAIL))
        adsr = 1;                                       /* silent, the blocker's tail still sounding: rendered on */
    return adsr;
}
#if CZ_SOFT_REL
/* (a host without it) a release takes ~2.2 ms at least, however fast the DCA falls: no click on the bass of a GATE */
static int32_t cz_amp(track_t *t, voice_t *v, int32_t adsr)
{
    cz_vst_t *z = &CZ_MEM(t)->v[(uint32_t)(v - t->v) % NVOICE];
    int32_t rel = v->stage == 3u, a = cz_amp1(t, v, adsr), lo = z->am - z->ref / 3 - 1;
    if (rel && a < lo) {
        a = lo;
        v->active = 1, v->stage = 3, v->env = 1 << 24;   /* (its envelope may be over: one more block) */
    } else if (!rel) {
        z->ref = a;
    }
    z->am = a;
    return a;
}
#else
#define cz_amp cz_amp1
#endif

static void cz_note_on(track_t *t, voice_t *v)
{
    int again = v->env || v->env_out;                    /* still sounding: the levels, the blocker, the last DCW and waves */
#if CZ_FULL
    {   /* the envelopes from their first step, from where they are if the voice still sounds */
        cz_vst_t *z = &CZ_MEM(t)->v[(uint32_t)(v - t->v) % NVOICE];
        uint32_t k;
        for (k = 0; k < CZ_NENV; k++) {
            z->es[k] = 0;
            if (!again)
                z->ev[k] = 0;
        }
#if CZ_TMIX
        z->mx = CZ_MEM(t)->next;
        CZ_MEM(t)->next = 0;
#endif
    }
#endif
    v->s[3] = (v->s[3] & CZ_F_LEG) | CZ_F_ATK | CZ_F_WATK;   /* go on; both attacks and the note's age start over (the pitch */
#if !JE_OLD_LAW                                          /* (the J Edition: its host puts back what goes on, engine_t.keep) */
    if (again) {                                         /* envelope, line 2's fade); the host keeps the phases */
        v->s[3] |= CZ_F_RE;
        return;
    }
#endif
    v->ph[0] = 0;                /* the phase counters start at 0 with a note, as the instrument's; the level starts at */
    v->ph[1] = 0;                /* nothing, so no step */
    v->ph[2] = 0;
    v->s[0] = 0;                 /* the DCA's level and the DCW envelope */
    v->s[1] = 0;
#if JE_OLD_LAW
    if (!again)
#endif
    v->s[2] = t->p[CZ_DCW] << 8; /* the DCW knob, gliding */
    v->s[4] = 0;                 /* the DC blocker */
    v->s[5] = 0;
    v->s[6] = -1;                /* no DCW rendered yet */
    v->s[7] = 0;                 /* nor waves / lines */
}

/* ------------------------------------------------------------------ the oscillator --- */
typedef struct {
    uint32_t inc;                /* the phase's step: a cycle is 2^31 (bit 31: WAVE or WAVE 2) */
    uint32_t lim;                /* the most DCW the pitch lets through */
    int32_t dq, dd;              /* DCW (0..1016) << 16 at the block's start, its step a sample */
    int32_t aq, ad;              /* the line's level, Q15 << 5, and its step */
    uint8_t w[2], win;           /* the two cycles' transfer functions (0..5), the window (0 none, 1 saw, 2 tri, 3 trap) */
} cz_line_t;
typedef struct {
    cz_line_t l[2];
    uint32_t inc_n, lim_n;       /* NOISE: line 2's step and limit 32 semitones up */
    int32_t gain;
    uint8_t two, mode;           /* line 2 sounds; 0 mixed, 1 ring, 2 noise */
} cz_blk_t;

/* the chip's cosine: 12 bits, unipolar, 0 at phase 0 and full half way (x: 11 bits; SINE's 1024 points, the odd
 * ones between two) */
static inline uint32_t cz_cos(uint32_t x)
{
    uint32_t i = ((x >> 1) + 768u) & 1023u;
    return (uint32_t)(((SINE[i] + SINE[i + (x & 1u)]) >> 1) + 32768) >> 4;
}

/* 0x400 / p of a bent phase's segment, Q16 (p 1..1024; 0 as 1): a divide of 32 bits, 0 .. 2 a block while DCW stands; a
 * table of them is 4 KB */
#define CZ_SLOPE(p) (0x4000000u / ((p) | !(p)))

/* a line's sample as the chip's functions are written (cz_line below: the same numbers, by segments): 13 bits, signed,
 * at its level aq. pos: the phase's 11 bits; pv: the pivot (0x400 at DCW 0: every
 * function is then the plain cosine, the double sine's an octave up); the slopes by CZ_SLOPE (a product stays under
 * 2^27). The function's value x is the cosine's phase. */
static inline __attribute__((always_inline)) int32_t cz_osc(const cz_line_t *l, uint32_t ph, int32_t dq, uint32_t lim,
                                                            int32_t aq)
{
    uint32_t pos = (ph >> 20) & 0x7FFu, dcw = (uint32_t)dq >> 16, pv, x, u;
    int32_t vol = aq >> 7;                                   /* 13 bits */
    if (dcw > lim)
        dcw = lim;
    pv = 0x400u - dcw;
    switch (l->w[ph >> 31]) {
    case 0:                                                  /* sawtooth: up over [0, pv), down over [pv, 0x800) */
        x = pos < pv ? (pos * CZ_SLOPE(pv)) >> 16 : 0x400u + (((pos - pv) * (CZ_SLOPE((0x800u - pv) >> 1) >> 1)) >> 16);
        break;
    case 1: {                                                /* square: up over [0, pv), held to 0x400, then again */
        uint32_t q = pos & 0x3FFu;
        x = (q < pv ? (q * CZ_SLOPE(pv)) >> 16 : 0x3FFu) | (pos & 0x400u);
        break;
    }
    case 2:                                                  /* pulse: up and down over [0, 2 pv), then low */
        x = pos < 2u * pv ? (pos * CZ_SLOPE(pv)) >> 16 : 0x7FFu;
        break;
    case 3:                                                  /* double sine: a cycle over [0, pv), one over the rest */
        x = pos < pv ? (pos * CZ_SLOPE(pv)) >> 15 : ((pos - pv) * (CZ_SLOPE((0x800u - pv) >> 1) >> 1)) >> 15;
        break;
    case 4:                                                  /* saw-pulse: up over half, down over pv, then low */
        x = pos < 0x400u ? pos : pos < pv + 0x400u ? 0x400u + (((pos & 0x3FFu) * CZ_SLOPE(pv)) >> 16) : 0x7FFu;
        break;
    default:                                                 /* resonance: the cosine at 1 + DCW / 64 times the */
        x = pos + ((pos * dcw) >> 6);                        /* pitch, restarted by the cycle */
        break;
    }
    u = cz_cos(x & 0x7FFu);
    if (l->win) {                                            /* the window: the wave falls to its floor with it */
        uint32_t wn;
        if (l->win == 1u)
            wn = pos;
        else if (l->win == 2u)
            wn = pos < 0x400u ? (pos << 1) ^ 0x7FEu : (pos & 0x3FFu) << 1;
        else
            wn = pos >= 0x400u ? (pos & 0x3FFu) << 1 : 0u;
        u = (u * (0x800u - wn)) >> 11;
    }
    return (int32_t)((u * (uint32_t)vol) >> 12) - (vol >> 1);
}

/* the same functions at a DCW that stands, as 2 .. 4 segments of the phase p (31 bits), each up to e (excluded), where
 * the cosine's phase is x = (pos k + c) >> 16: a sample costs no choice between them */
typedef struct {
    uint32_t e, k, c;
} cz_seg_t;
static void cz_segs(cz_seg_t *g, uint32_t w, uint32_t dcw)
{
    uint32_t pv = 0x400u - dcw, r = w < 5u ? CZ_SLOPE(pv) : 0u, q = w && w != 3u ? 0u : CZ_SLOPE((0x800u - pv) >> 1) >> 1;
#define SEG(n, end, slope, from, at) (g[n].e = (uint32_t)(end) << 20, g[n].k = (slope), g[n].c = ((uint32_t)(from) << 16) - (at) * (slope))
    switch (w) {
    case 0: SEG(0, pv, r, 0u, 0u), SEG(1, 0x800u, q, 0x400u, pv); break;
    case 1:
        SEG(0, pv, r, 0u, 0u), SEG(1, 0x400u, 0u, 0x3FFu, 0u);
        SEG(2, 0x400u + pv, r, 0x400u, 0x400u), SEG(3, 0x800u, 0u, 0x7FFu, 0u);
        break;
    case 2: SEG(0, 2u * pv, r, 0u, 0u), SEG(1, 0x800u, 0u, 0x7FFu, 0u); break;
    case 3: SEG(0, pv, r * 2u, 0u, 0u), SEG(1, 0x800u, q * 2u, 0u, pv); break;
    case 4: SEG(0, 0x400u, 65536u, 0u, 0u), SEG(1, 0x400u + pv, r, 0x400u, 0x400u), SEG(2, 0x800u, 0u, 0x7FFu, 0u); break;
    default: SEG(0, 0x800u, 65536u + (dcw << 10), 0u, 0u); break;
    }
#undef SEG
}

/* n samples of a line; its phase, DCW and level move on */
static void cz_line(cz_line_t *l, uint32_t *php, int32_t *out, uint32_t n)
{
    uint32_t ph = *php, inc = l->inc, i, cyc = ph >> 31, dcw = ~0u, win = l->win;
    int32_t dq = l->dq, dd = l->dd, aq = l->aq, ad = l->ad, *end = out + n;
    cz_seg_t g[4];
    const cz_seg_t *s = g;
    l->dq = dq + dd * (int32_t)n;
    l->aq = aq + ad * (int32_t)n;
    *php = ph + inc * n;
    if (!(aq | ad)) {                                        /* silent (line 2's fade over, a level at 0) */
        while (out < end)
            *out++ = 0;
        return;
    }
    if ((uint32_t)(dd + 16384) > 32768u) {                   /* DCW on the run (a new one each 4 samples or less) */
        for (i = 0; i < n; i++) {
            out[i] = cz_osc(l, ph, dq, l->lim, aq);
            ph += inc;
            dq += dd;
            aq += ad;
        }
        return;
    }
    ph &= 0x7FFFFFFFu;
    while (out < end) {
        uint32_t e, k, c, d = (uint32_t)dq >> 16, wc = 0, wk = 0;
        int32_t *stop = end;
        if (d != dcw) {
            cz_segs(g, l->w[cyc], d < l->lim ? d : l->lim);
            dcw = d;
            s = g;
        }
        while (ph >= s->e)
            s++;
        e = s->e, k = s->k, c = s->c;
        if (dd) {                                            /* .. as far as DCW's 10 bits stay */
            i = dd > 0 ? (65535u - ((uint32_t)dq & 65535u)) / (uint32_t)dd + 1u : ((uint32_t)dq & 65535u) / (uint32_t)-dd + 1u;
            if (i < (uint32_t)(end - out))
                stop = out + i;
        }
        if (win) {                                           /* the window, wc + pos wk of 0x800: the wave falls to its */
            if (win == 1u) {                                 /* floor with it */
                wc = 0x800u, wk = ~0u;
            } else if (ph >= 0x400u << 20) {
                wc = 0x1000u, wk = ~1u;
            } else {
                wc = win == 2u ? 2u : 0x800u, wk = win == 2u ? 2u : 0u;
                if (e > 0x400u << 20)
                    e = 0x400u << 20;
            }
        }
        i = (uint32_t)(stop - out);
        if (win) {
            do {
                uint32_t pos = ph >> 20, u = (cz_cos((pos * k + c) >> 16) * (wc + pos * wk)) >> 11;
                int32_t vol = aq >> 7;
                *out++ = (int32_t)((u * (uint32_t)vol) >> 12) - (vol >> 1);
                ph += inc;
                aq += ad;
            } while (ph < e && out < stop);
        } else {
            do {
                uint32_t u = cz_cos(((ph >> 20) * k + c) >> 16);
                int32_t vol = aq >> 7;
                *out++ = (int32_t)((u * (uint32_t)vol) >> 12) - (vol >> 1);
                ph += inc;
                aq += ad;
            } while (ph < e && out < stop);
        }
        dq += dd * (int32_t)(i - (uint32_t)(stop - out));
        if (ph >> 31) {                                      /* the cycle over: the other wave's turn */
            ph &= 0x7FFFFFFFu;
            cyc ^= 1u;
            s = g;
            if (l->w[0] != l->w[1])
                dcw = ~0u;
        }
    }
}

static inline __attribute__((always_inline)) void cz_line_cp(cz_line_t *d, const cz_line_t *l)   /* (= is a call to memcpy: too far from JE_HOT) */
{
    d->inc = l->inc, d->lim = l->lim;
    d->dq = l->dq, d->dd = l->dd;
    d->aq = l->aq, d->ad = l->ad;
    d->w[0] = l->w[0], d->w[1] = l->w[1], d->win = l->win;
}
/* a block of the lines, mixed, at the block's gain (a full line: +-4096 x gain); the phases move on */
static JE_HOT void cz_lines(const cz_blk_t *b, voice_t *v, int32_t *buf, uint32_t n, uint32_t *rng)
{
    cz_line_t a, c;
    int32_t s2[CTL], g = b->gain;
    uint32_t i;
    cz_line_cp(&a, &b->l[0]);
    cz_line_cp(&c, &b->l[1]);
    cz_line(&a, &v->ph[0], buf, n);
    if (!b->two) {
        for (i = 0; i < n; i++)
            buf[i] *= g;
        return;
    }
    if (b->mode == 2u) {                                     /* the note's pitch or 32 semitones above it */
        uint32_t r = *rng ? *rng : 0x2545F491u;
        for (i = 0; i < n; i += 8u) {
            r ^= r << 13;
            r ^= r >> 17;
            r ^= r << 5;
            c.inc = r & 65536u ? b->inc_n : b->l[1].inc;
            c.lim = r & 65536u ? b->lim_n : b->l[1].lim;
            cz_line(&c, &v->ph[1], s2 + i, n - i < 8u ? n - i : 8u);
        }
        *rng = r;
    } else {
        cz_line(&c, &v->ph[1], s2, n);
    }
    if (b->mode == 1u)
        for (i = 0; i < n; i++)
            buf[i] = (buf[i] + ((s2[i] * buf[i]) >> 12)) * g;   /* after both volumes; line 1 is still heard */
    else
        for (i = 0; i < n; i++)
            buf[i] = (buf[i] + s2[i]) * g;
}

/* the waves and lines a voice plays, 1 + ..: WAVE, WAVE2, LINE, line 2 on, line 2's wave. A sounding voice's change
 * of it is crossfaded over a block (the wave pads, RING / NOISE, DETUNE crossing 0) */
static inline int32_t cz_sig(const int16_t *p)
{
    int32_t mode = clamp(p[CZ_LINE], 0, 2), l2w = clamp(p[CZ_L2W], 0, 8);
    int32_t two = (p[CZ_DTN] != 0 || mode || l2w || p[CZ_L2P] != 0) && p[CZ_L2L] > 0;
    return 1 + (p[CZ_W1] & 7) + ((clamp(p[CZ_W2], 0, 8) & 15) << 3) + (mode << 7) + (two << 9) + (l2w << 10);
}
static inline uint32_t cz_tf(uint32_t w) { return w > 5u ? 5u : w; }     /* RSAW RTRI RTRP: the resonance function */
static inline uint32_t cz_win(uint32_t w1, uint32_t w2)                  /* the pair's window: the resonant one's */
{
    return w1 >= 5u ? w1 - 4u : w2 >= 5u ? w2 - 4u : 0u;
}
static JE_HOT void cz_cfg(cz_blk_t *b, int32_t sg, int legacy)
{
    uint32_t s = (uint32_t)sg - 1u, w1 = s & 7u, w2 = (s >> 3) & 15u, l2w = (s >> 10) & 15u;
    w2 = w2 ? w2 - 1u : w1;
    b->l[0].w[0] = (uint8_t)cz_tf(w1);
    b->l[0].w[1] = (uint8_t)cz_tf(w2);
    b->l[0].win = (uint8_t)cz_win(w1, w2);
    if (l2w) {                                               /* line 2: one wave of its own */
        b->l[1].w[0] = b->l[1].w[1] = (uint8_t)cz_tf(l2w - 1u);
        b->l[1].win = (uint8_t)cz_win(l2w - 1u, 0u);
    } else {
        b->l[1].w[0] = b->l[0].w[0];
        b->l[1].w[1] = b->l[0].w[1];
        b->l[1].win = b->l[0].win;
    }
    b->mode = (uint8_t)((s >> 7) & 3u);
    b->two = (uint8_t)((s >> 9) & 1u);
    /* a full line is +-49152 alone and +-24576 beside the other ; FOLD / SUB's path takes Q15 */
    b->gain = legacy ? (b->two ? 4 : 8) : (b->two ? 6 : 12);
}

#if CZ_FULL
/* a complete tone's: 1 + the waves of the first line heard (3 + 4 bits), of the second (3 + 4), RING / NOISE (2), two lines */
#define CZ_SGF (1 << 20)
static inline __attribute__((always_inline)) int32_t cz_fsig_in(const int16_t *p)
{
    int32_t s = CZ_SGF, two = cz_nlines(p) > 1u;
    uint32_t i;
    for (i = 0; i < 2u; i++) {
        uint32_t l = cz_line_of(p, i);
        int32_t a = l ? clamp(p[CF_W2A], 1, 8) - 1 : clamp(p[CF_W1A], 0, 7), b = clamp(l ? p[CF_W2B] : p[CF_W1B], 0, 8);
        s |= (a | b << 3) << (i * 7u);
    }
    return 1 + (s | (two ? clamp(p[CZ_LINE], 0, 2) << 14 | 1 << 16 : 0));
}
static int32_t cz_fsig(const int16_t *p) { return cz_fsig_in(p); }
static inline int cz_noisy(int32_t sg)                   /* a voice's waves (s[7]): NOISE among them */
{
    return sg && (((sg - 1) & CZ_SGF ? (sg - 1) >> 14 : (sg - 1) >> 7) & 3) == 2;
}
static JE_HOT void cz_fcfg(cz_blk_t *b, int32_t sg)
{
    uint32_t s = (uint32_t)sg - 1u, i;
    for (i = 0; i < 2u; i++, s >>= 7) {
        uint32_t w1 = s & 7u, w2 = (s >> 3) & 15u;
        w2 = w2 ? w2 - 1u : w1;
        b->l[i].w[0] = (uint8_t)cz_tf(w1);
        b->l[i].w[1] = (uint8_t)cz_tf(w2);
        b->l[i].win = (uint8_t)cz_win(w1, w2);
    }
    b->mode = (uint8_t)(s & 3u);
    b->two = (uint8_t)((s >> 2) & 1u);
    b->gain = b->two ? 6 : 12;
}
#define CZ_CFG(b, sg, legacy) (((sg) - 1) & CZ_SGF ? cz_fcfg(b, sg) : cz_cfg(b, sg, legacy))
/* envelope k's rise of the pitch in 1/256 semitone */
static inline int32_t cz_epitch(int32_t x)
{
    x >>= 8;
    return x <= 64 * 256 ? x >> 3 : x < 68 * 256 ? 2048 : (x - 64 * 256) * 2;
}
#else
#define CZ_CFG cz_cfg
#endif

/* FOLD's gain (Q8): 0.64x at FOLD 1 .. ~8x at 127, the part above 0.64x falling with the pitch
 * above A4 */
static inline uint32_t cz_fold_gain(uint32_t fold, uint32_t inc)
{
    uint32_t ext = fold * ((2048u - 163u) << 4) / 127u;
    if (inc > 42852281u)
        ext = ext * (42852281u >> 12) / (inc >> 12);
    return 163u + (ext >> 4);
}

/* a line's DCW limit: the pivot is at least ~4 of the chip's samples (4.41 of ours) of the phase's turn */
static inline uint32_t cz_lim(uint32_t inc)
{
    uint32_t pm = ((inc >> 12) * 1129u) >> 17;
    return pm >= 0x400u ? 0u : 0x400u - pm;
}

/* the two lines' levels (Q15 << 5) in a voice at level e, its note's age in blocks */
static JE_HOT void cz_levels(const int16_t *p, int32_t e, int32_t age, int32_t *a)
{
    int32_t l1 = clamp(p[CZ_L1L], 0, 127), l2 = clamp(p[CZ_L2L], 0, 127);
    a[0] = ((e * (l1 + (l1 >> 6))) >> 7) << 5;
    if (p[CZ_L2T] < 127) {                                   /* line 2's own fade: 40 dB in its time, from the note-on */
        int32_t st = (int32_t)(((uint32_t)ENV_EXP[p[CZ_L2T] & 127] * 23637u) >> 14) + 1;
        e = mulq15(e, cz_exp(age >= CZ_LMAX / st + 1 ? 0 : CZ_LMAX - age * st));
    }
    a[1] = ((e * (l2 + (l2 >> 6))) >> 7) << 5;
}

#if !JE_OLD_LAW
/* the DC blocker's state (the last input, the output) from the lines' path, at the voice's level lv, to FOLD / SUB's, at
 * full, or back: the output goes on where it was (a wave's DC would step). 22370: a line's gain there over here */
static void cz_path(voice_t *v, int32_t lv, int to_full)
{
    int32_t k, i;
    for (i = 4; i < 6; i++) {
        k = (i == 4 ? v->s[4] : v->s[5] >> 8) >> 2;          /* (|k| < 2^16 / lv's share) */
        k = lv < 256 ? 0 : (to_full ? clamp(k, -(lv * 3 / 2), lv * 3 / 2) * 22370 / lv : k * lv / 22370) * 4;
        v->s[i] = i == 4 ? k : k * 256;
    }
}
#endif

static JE_HOT void cz_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    cz_part_t *zp = CZ_MEM(t);
    cz_vst_t *z = &zp->v[(uint32_t)(v - t->v) % NVOICE];
#if CZ_FULL
    const cz_mix_t *mx = cz_mx(t, z);
    const int16_t *p = mx ? mx->p : t->p;
    const int32_t mp = m->pitch16 + (mx ? mx->oct * 192 : 0);
#else
    const int16_t *p = t->p;
    const int32_t mp = m->pitch16;
#endif
    cz_blk_t b;
    int32_t buf[CTL];
    int32_t sg = cz_sig(p), old = v->s[7], fold = clamp(p[CZ_FOLD], 0, 127) << 8, sub = clamp(p[CZ_SUB], 0, 127) << 8;
    int32_t legacy, age = v->s[3] & CZ_AGE, depth, dq1, pe = 0, fine = m->fine, p16, det;
    int32_t a1[2], d1[2], xd[2] = {0, 0}, cut, fold0, sub0;
#if JE_OLD_LAW
    int32_t ka = p[CZ_HW] ? 11 : 0;                          /* the output's treble: y - (y - y') ka / 32 */
#else
    const int32_t ka = 11;
#endif
    int32_t yo;
    uint32_t inc, inc2, i;
#if CZ_FULL
    int full = cz_full_on(t);
    uint32_t la = cz_line_of(p, 0), lb = cz_line_of(p, 1);
    if (full)
        sg = cz_fsig_in(p), fold = sub = 0;
    if (((old - 1) ^ (sg - 1)) & CZ_SGF)                     /* (the other kind of sound: no fade between them) */
        old = 0;
#else
    const int full = 0;
#endif
    if (n > CTL)
        n = CTL;
    if (v->s[6] < 0) {                                       /* a new note: SUB and FOLD at the knobs, no fade */
        z->sub = sub, z->fold = fold;
        z->g = 32768;
    }
#if JE_OLD_LAW
    z->sub = sub, z->fold = fold;                            /* (SUB and FOLD at the knobs, always) */
#endif
    sub0 = z->sub, fold0 = z->fold;
    z->sub = sub = sub0 + clamp(sub - sub0, -CZ_SWG, CZ_SWG);
    z->fold = fold = fold0 + clamp(fold - fold0, -CZ_SWG, CZ_SWG);
    legacy = fold > 0 || sub > 0 || fold0 > 0 || sub0 > 0;
    cut = !legacy && (v->stage == 4u || !v->active || CZ_FADING(t));
    /* the pitch: the envelope's rise above the note (1/256 semitone), falling to it over its time */
#if CZ_FULL
    if (full)
        pe = cz_epitch(z->ev[3u * la + CZE_DCO]);
    else
#endif
    if (p[CZ_PA] > 0) {
        int32_t a = clamp(p[CZ_PA], 0, 127), fr;
        uint32_t st = ENV_LIN[p[CZ_PT] & 127];
        a = a <= 64 ? a * 16 : (64 + (a - 64) * 16) * 16;    /* to 4 semitones in 1/16s, then in semitones */
        fr = (uint32_t)age >= (1u << 24) / st + 1u ? 0 : (1 << 24) - (int32_t)((uint32_t)age * st);
        pe = fr > 0 ? (a * (fr >> 10)) >> 14 : 0;            /* (a <= 17152: fits) */
    }
    p16 = mp + (pe >> 4);
    inc = m->inc;
    if (pe || mp != m->pitch16) {
        fine += ((pe & 15) * 15) >> 4;
        inc = pitch_inc((uint32_t)clamp(p16, 0, 2047));
        if (fine)
            inc += (uint32_t)((int32_t)(inc >> 12) * fine);
    }
    det = clamp(p[CZ_DTN], 0, 127);
    {
        int32_t d16 = det * 16 / 100, rem = det * 16 - d16 * 100, q = p16 + clamp(p[CZ_L2P], 0, 48) * 16 + d16;
        int32_t f2 = rem * 2367 / 16000 + fine;
        inc2 = pitch_inc((uint32_t)clamp(q, 0, 2047));
        inc2 += (uint32_t)((int32_t)(inc2 >> 12) * f2);
        b.inc_n = inc2;
        if (p[CZ_LINE] == 2 || (old && ((old - 1) >> 7 & 3) == 2)) {                        /* (NOISE, or it was) */
            b.inc_n = pitch_inc((uint32_t)clamp(q + 32 * 16, 0, 2047));
            b.inc_n += (uint32_t)((int32_t)(b.inc_n >> 12) * f2);
        }
    }
#if CZ_FULL
    if (full) {                                              /* the second line heard: its own envelope, DETUNE */
        int32_t d = (clamp(p[CF_OCT], 0, 3) * 12 + clamp(p[CF_NOTE], 0, 11)) * 256 + clamp(p[CF_FINE], 0, 60) * 256 / 60, q, f2;
        d = cz_epitch(z->ev[3u * lb + CZE_DCO]) + (p[CF_NEG] ? -d : d);
        q = mp + (d >> 4);
        f2 = m->fine + (((d & 15) * 15) >> 4);
        inc2 = pitch_inc((uint32_t)clamp(q, 0, 2047));
        inc2 += (uint32_t)((int32_t)(inc2 >> 12) * f2);
        b.inc_n = inc2;
        if (p[CZ_LINE] == 2 || ((old - 1) >> 14 & 3) == 2) {
            b.inc_n = pitch_inc((uint32_t)clamp(q + 32 * 16, 0, 2047));
            b.inc_n += (uint32_t)((int32_t)(b.inc_n >> 12) * f2);
        }
    }
#endif
    b.l[0].inc = inc >> 1;
    b.l[1].inc = inc2 >> 1;
    b.l[0].lim = cz_lim(inc);
    b.l[1].lim = cz_lim(inc2);
    b.lim_n = cz_lim(b.inc_n);
    b.inc_n >>= 1;
    /* DCW: the knob (gliding), the envelope by ENV, the LFO / the matrix (cutoff, shape), key follow; then a line
     * from the last block's to this one's */
    v->s[2] += clamp((p[CZ_DCW] << 8) - v->s[2], -CZ_SWG, CZ_SWG);
    depth = v->s[2] + m->cutoff + (m->shape - (64 << 8)) + mulq15(v->s[1] >> 9, p[CZ_ENV] * 256);
    depth = clamp(depth, 0, 127 << 8);
    if (p[CZ_KFW] > 0)
        depth -= (depth * ((CZ_KFW_AMT[clamp(p[CZ_KFW], 0, 9)] * clamp(m->pitch16 - 36 * 16, 0, 1024)) >> 10)) >> 8;
    dq1 = depth << 11;                                       /* 127 << 8 -> 1016 << 16 */
    d1[0] = clamp(p[CZ_L1D], 0, 127);                        /* each line's share of it (127: all) */
    d1[1] = clamp(p[CZ_L2D], 0, 127);
    d1[0] = (dq1 >> 7) * (d1[0] + (d1[0] >> 6));
    d1[1] = (dq1 >> 7) * (d1[1] + (d1[1] >> 6));
#if CZ_FULL
    if (full)                                                /* each line's own envelope and key follow; the LFO's, the */
        for (i = 0; i < 2u; i++) {                           /* matrix's added */
            uint32_t l = i ? lb : la;
            depth = clamp((z->ev[3u * l + CZE_DCW] >> 8) + m->cutoff + (m->shape - (64 << 8)), 0, 127 << 8);
            depth -= (depth * ((CZ_KFW_AMT[clamp(p[CF_KFW(l)], 0, 9)] * clamp(mp - 36 * 16, 0, 1024)) >> 10)) >> 8;
            d1[i] = depth << 11;
        }
#endif
    /* the levels: the voice's (the 13-bit volume), or full for FOLD / SUB's path, which applies it after. A cut voice's
     * lines stay at the last one: the fade is the output's, below. Both go on from the last block's end, from the
     * voice's own start in a new note or after the other path */
    if (v->s[6] < 0 || (v->s[3] & CZ_F_LEG) != (legacy ? CZ_F_LEG : 0)) {
        cz_levels(p, legacy ? 32767 : m->amp0, age > 0 ? age - 1 : 0, z->a);
        z->lv = m->amp0;
        if (v->s[6] < 0) {
            z->d[0] = d1[0];
            z->d[1] = d1[1];
        }
    }
    if (full && v->s[6] < 0)
        z->a[0] = z->a[1] = 0;                               /* (a complete tone's note starts from nothing) */
    v->s[6] = dq1;
    if (!cut)
        z->lv = m->amp1;
    cz_levels(p, legacy ? 32767 : z->lv, age, a1);
#if CZ_FULL
    if (full) {
        int32_t g = mx ? mulq15(z->lv, mx->g * cz_mix_lv(t->p) / 9) : z->lv;   /* (0: just taken off) */
        for (i = 0; i < 2u; i++)
            a1[i] = mulq15(g, cz_xexp(z->ev[3u * (i ? lb : la) + CZE_DCA])) << 5;
    }
#endif
    for (i = 0; i < 2u; i++) {
        b.l[i].dq = z->d[i];
        b.l[i].dd = (d1[i] - z->d[i]) >> CTL_LOG2;
        b.l[i].aq = z->a[i];
        b.l[i].ad = (a1[i] - z->a[i]) >> CTL_LOG2;
        z->d[i] = d1[i];
        z->a[i] = a1[i];
    }
    v->s[7] = sg;
    CZ_CFG(&b, sg, legacy);
    i = (v->s[3] & CZ_F_RE) && (b.l[0].win | b.l[1].win) && ((uint32_t)(b.l[0].dd + 65536) > 131072u || (uint32_t)(b.l[1].dd + 65536) > 131072u);
    if ((old && old != sg) || i) {                           /* other waves / lines: both from the same phases */
        int32_t xa[CTL];                                     /* (i: a resonant one struck again: DCW jumps up, a chirp in */
        uint32_t ph0 = v->ph[0], ph1 = v->ph[1];             /* a full wave: faded instead) */
        CZ_CFG(&b, i ? sg : old, legacy);
        if (i)
            for (i = 0; i < 2u; i++) {
                xd[i] = b.l[i].dd;
                b.l[i].dd = 0;
            }
        cz_lines(&b, v, xa, n, &zp->rng);
        v->ph[0] = ph0;
        v->ph[1] = ph1;
        for (i = 0; i < 2u; i++)
            b.l[i].dq += xd[i] * CTL;
        CZ_CFG(&b, sg, legacy);
        cz_lines(&b, v, buf, n, &zp->rng);
        for (i = 0; i < n; i++)
            buf[i] = xa[i] + (buf[i] - xa[i]) * (int32_t)(i + 1u) / (int32_t)n;
    } else {
        cz_lines(&b, v, buf, n, &zp->rng);
    }
    if ((v->s[3] & CZ_F_LEG) != (legacy ? CZ_F_LEG : 0)) {    /* the other path */
        v->s[3] ^= CZ_F_LEG;
#if JE_OLD_LAW
        v->s[4] = v->s[5] = 0;                               /* (the blocker starts afresh) */
#else
        cz_path(v, m->amp0, legacy);
#endif
    }
    if (!legacy) {                                           /* the output's AC coupling: y += x - x' - y / 512 */
        int32_t x1 = v->s[4], y = v->s[5];
#if JE_OLD_LAW                                              /* a cut voice: the host's fade, of the level held (Q15) */
        int32_t g = cut && z->lv > 0 ? clamp((m->amp0 << 15) / z->lv, 0, 32768) : 32768, gd = 32768;
#else                                                       /* .. from the last block's; one taken back: up to full */
        int32_t g = z->g, gd = 32768;                       /* again in a block */
#endif
        if (cut)
            gd = z->lv > 0 ? clamp((m->amp1 << 15) / z->lv, 0, 32768) : v->active ? 32768 : 0;
        z->g = gd;
#if !JE_OLD_LAW
        cut = (g & gd) != 32768;
#endif
        gd = (gd - g) >> CTL_LOG2;
        for (i = 0; i < n; i++) {
            yo = ((buf[i] - x1) << 8) - (y >> 9);            /* (|x| <= 98304: Q8 fits, its difference x 11 too) */
            y += yo;
            yo = y - ((yo * ka) >> 5);
            x1 = buf[i];
            if (cut) {
                g += gd;
                out[i] += ((yo >> 10) * g) >> 13;            /* (|y >> 8| under 2 x 98304: fits) */
            } else {
                out[i] += yo >> 8;
            }
        }
        v->s[4] = x1;
        v->s[5] = y;
        return;
    }
    {   /* FOLD (a sine wavefolder; under FOLD 8 mixed in by eighths: on and off without a step), the DC blocker (before
         * the level here), SUB (a sine an octave down), then the voice's level. Each in a line from the last block's */
        int32_t fg = (int32_t)cz_fold_gain((uint32_t)fold0 >> 8, inc) << 8;
        int32_t fd = (((int32_t)cz_fold_gain((uint32_t)fold >> 8, inc) << 8) - fg) >> CTL_LOG2;
        int32_t x1 = v->s[4], y = v->s[5], mix = fold0 < 2048 ? fold0 : 2048, md = ((fold < 2048 ? fold : 2048) - mix) >> CTL_LOG2;
        int32_t sg1 = sub0 * 200, sd = (sub * 200 - sg1) >> CTL_LOG2, folds = (fold | fold0) != 0, subs = (sub | sub0) != 0;
        uint32_t ph2 = v->ph[2];
        z->g = 32768;
        for (i = 0; i < n; i++) {
            int32_t s = clamp(buf[i], -32767, 32767), f = s;
            if (folds) {
                fg += fd, mix += md;
                f = sine_i((uint32_t)(s * (fg >> 8)) << 7);
                f = s + (((f - s) * mix) >> 11);
            }
            yo = y;
            y += ((f - x1) << 8) - (y >> 9);
            x1 = f;
            s = (y - (((y - yo) * ka) >> 5)) >> 8;
            if (subs) {
                ph2 += inc >> 1;
                sg1 += sd;
                s += mulq15(osc_sine(ph2), sg1 >> 8);
            }
            s = clamp(s, -65535, 65535);
            out[i] += voice_amp(s, m, i) << 1;
        }
        v->ph[2] = ph2;
        v->s[4] = x1;
        v->s[5] = y;
    }
}
