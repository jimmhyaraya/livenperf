/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition 0.6: J-CZ1's engine (ENGINES[2], "PHASE" under FELUCCA_JUNO; eng_phase.c includes this file after its
 * preset table and keeps Felucca's own PHASE for the other builds). Up to 0.6 J-CZ1 played Felucca's PHASE
 * (CrispyZebra's bends): against recordings of the mid-80s phase-distortion synths it sounded noticeably different.
 * This is that sound generator's own arithmetic, in the integers it used:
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
 *                   point, 44.1 kHz and per-block control: see CREDITS.md / LICENSING.md).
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
 *   the output's treble (0.6.4, by the service manual's circuits: the 40 kHz hold and the line stage's 17.1 kHz)
 *                   -2.2 dB at 10 kHz, -4.6 at 15 kHz: an average of two samples, 21/32 and 11/32. The factory
 *                   sounds'; one saved before (P_FM4_DEC 0) keeps its flat top
 * Not the instrument's: SUB and FOLD (Felucca's PHASE had them; a stored sound keeps them: they are rendered at the
 * voice's level, without the 13-bit volume), velocity, the LFO's and the matrix's modulation of DCW.
 *
 * The parameters: E0..E7 as Felucca's PHASE (WAVE WAVE2 DCW ENV DTN LINE SUB FOLD; LINE gained NOISE). The rest live
 * in the track's OP ENV / OP LEVEL values (P_FM1.. P_FM3: DIGITAL's, unused in the Yei), whose defaults are what
 * J-CZ1 did before (a sound stored with 0.6 or earlier has them all at their defaults):
 *   P_FM1_ATK DEC SUS REL   the DCW envelope (0 0 127 0)        P_FM1_LEVEL  >= 64: the DCW envelope is the faders'
 *   P_FM2_ATK   line 2's wave (0: line 1's)                     P_FM2_DEC    line 2's interval, semitones up (0..48)
 *   P_FM2_SUS   line 2's level (127)                            P_FM2_REL    DCW key follow 0..9
 *   P_FM2_LEVEL line 2's share of DCW (127: all of it)          P_FM3_ATK    DCA key follow 0..9
 *   P_FM3_DEC   the pitch envelope's time                       P_FM3_REL    its height (0: none)
 *   P_FM3_SUS   line 2's own fade (127: none)                   P_FM3_LEVEL  line 1's level (127)
 *   P_FM4_LEVEL line 1's share of DCW (127: all of it)          P_FM4_DEC    1: the output's treble (below)
 *
 * A voice's state: ph[0], ph[1] the lines' phases (a cycle is 2^31: bit 31 is the WAVE / WAVE 2 turn), ph[2] SUB's;
 * s[0] the DCA's level (65536 an octave, CZ_LMAX full), s[1] the DCW envelope (Q24), s[2] the DCW knob gliding (Q8),
 * s[3] the blocks since the note-on and the flags, s[4] s[5] the DC blocker (the last input, the output in Q8), s[6]
 * the last block's DCW (-1: none yet), s[7] the waves / lines last rendered (a change is crossfaded over a block).
 * In the part's engine memory: where each line's level and DCW ended the last block (cz_vst_t), so that a repeated note
 * (line 2's fade starting over) or a turned level goes on from there. */
#include "cz_tables.h"

typedef struct {
    int32_t a[2], d[2];          /* the lines' level (Q15 << 5) and DCW ((0..1016) << 16) at the last block's end */
    int32_t lv;                  /* the voice's own level there (Q15); a cut voice's lines hold it */
} cz_vst_t;
ENG_MEM_FITS("CZ", sizeof(cz_vst_t) * NVOICE);

static const char *const N_CZ_LINE[] = {"MIX", "RING", "NOISE"};
static const char *const N_CZ_L2W[] = {"SAME", "SAW", "SQR", "PLS", "DSIN", "SPLS", "RSAW", "RTRI", "RTRP"};

#define CZ_DA P_FM1_ATK          /* the DCW envelope */
#define CZ_DD P_FM1_DEC
#define CZ_DS P_FM1_SUS
#define CZ_DR P_FM1_REL
#define CZ_DLINK P_FM1_LEVEL     /* >= 64: it is the amp's (ATK DEC SUS REL, the faders) */
#define CZ_L2W P_FM2_ATK         /* line 2: wave, interval, level, share of DCW, fade */
#define CZ_L2P P_FM2_DEC
#define CZ_L2L P_FM2_SUS
#define CZ_L2D P_FM2_LEVEL
#define CZ_L2T P_FM3_SUS
#define CZ_L1L P_FM3_LEVEL       /* line 1's level and share of DCW */
#define CZ_L1D P_FM4_LEVEL
#define CZ_KFW P_FM2_REL         /* key follow: DCW, DCA */
#define CZ_KFA P_FM3_ATK
#define CZ_HW P_FM4_DEC          /* the output's treble, the instrument's (cz_render) */
#define CZ_PT P_FM3_DEC          /* the pitch envelope: time, height */
#define CZ_PA P_FM3_REL

/* the track's values above as the knobs, the editor and a load see them on a J-CZ1 track (params.c track_desc,
 * param_desc_of): TP's ranges or narrower, TP's defaults */
static const param_desc_t CZ_PD[15] = {
    {"DATK", F_TIME, 0, 127, 0, 0, 0}, {"DDEC", F_TIME, 0, 127, 0, 0, 0}, {"DSUS", F_PCT, 0, 127, 127, 0, 0},
    {"DREL", F_TIME, 0, 127, 0, 0, 0}, {"DAMP", F_PCT, 0, 127, 127, 0, 0},
    {"L2W", F_ENUM, 0, 8, 0, N_CZ_L2W, 0}, {"L2P", F_SEMI, 0, 48, 0, 0, 0}, {"L2L", F_PCT, 0, 127, 127, 0, 0},
    {"KFW", F_INT, 0, 9, 0, 0, 0}, {"L2D", F_PCT, 0, 127, 127, 0, 0},
    {"KFA", F_INT, 0, 9, 0, 0, 0}, {"PTIM", F_TIME, 0, 127, 0, 0, 0}, {"L2T", F_TIME, 0, 127, 127, 0, 0},
    {"PENV", F_INT, 0, 127, 0, 0, 0}, {"L1L", F_PCT, 0, 127, 127, 0, 0},
};
static const param_desc_t CZ_PD_L1D = {"L1D", F_PCT, 0, 127, 127, 0, 0};
static const param_desc_t *cz_desc(uint32_t id)     /* 0: the common one */
{
    return id >= P_FM1_ATK && id <= P_FM3_LEVEL ? &CZ_PD[id - P_FM1_ATK] : id == P_FM4_LEVEL ? &CZ_PD_L1D : 0;
}

/* the ten key follow amounts, as the instrument's tone data holds them (DCW: 0..255, DCA: 0..95) */
static const uint8_t CZ_KFW_AMT[10] = {0x00, 0x1F, 0x2C, 0x39, 0x46, 0x53, 0x60, 0x6E, 0x92, 0xFF};
static const uint8_t CZ_KFA_AMT[10] = {0x00, 0x08, 0x11, 0x1A, 0x24, 0x2F, 0x3A, 0x45, 0x52, 0x5F};

#define CZ_LMAX (13 << 16)             /* the DCA's level: 65536 an octave, 13 octaves (78 dB) to full */
#define CZ_F_ATK 0x40000000            /* s[3]: the DCA is in its attack, the DCW envelope in its own */
#define CZ_F_WATK 0x20000000
#define CZ_F_LEG 0x10000000            /* s[3]: the last block went through FOLD / SUB's path (the blocker's state is its) */
#define CZ_AGE 0x00FFFFFF              /* s[3]: the blocks since the note-on */
#define CZ_TAIL (48 << 8)              /* the DC blocker's output (Q8) under which a silent voice may end: -60 dB */
#define YEI_SWG 512                    /* (Yei 0.5) Q8 a block: a switched value's glide in an engine (here the DCW knob:
                                        * a CC's jump 0 .. 127 takes ~23 ms; eng_dual.c's BALANCE too) */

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

/* the amp hook (voice.c: once a block, after its ADSR): both envelopes. The DCA's level in s[0]: the attack a line up
 * to full in ATK's time (in dB: the swell comes late), then a line down to SUS (DEC: 40 dB in its time, as the ADSR's
 * exponential fell), the release a line down to nothing (REL); the voice ends there. The host's ADSR only gates: its
 * value is pinned so that it neither ends the voice nor reads as a voice that never sounded (cz_note_on). The DCW
 * envelope in s[1]: lines too (ATK's time up, DEC's down to SUS, REL's to 0), from its own values or the faders'. */
static int32_t cz_amp(track_t *t, voice_t *v, int32_t adsr)
{
    const int16_t *p = t->p;
    int32_t l = v->s[0], w = v->s[1], f = v->s[3], kf, st, tg;
    int own = p[CZ_DLINK] < 64, legacy = p[P_E6] > 0 || p[P_E7] > 0;
    (void)adsr;
    if (!v->active)                                     /* the host ended it (given up for another part) */
        return 0;
    if ((f & CZ_AGE) < CZ_AGE)
        f++;
    kf = cz_kfa(p, v->note);
    if (v->stage == 3u) {                               /* released */
        st = (int32_t)ENV_LIN[(own ? p[CZ_DR] : p[P_REL]) & 127];
        w -= st > (1 << 24) / 5 ? (1 << 24) / 5 : st;
        if (w < 0)
            w = 0;
        l -= cz_step((int32_t)(((uint32_t)ENV_EXP[p[P_REL] & 127] * 23637u) >> 14), kf);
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
            st = (int32_t)ENV_LIN[(own ? p[CZ_DA] : p[P_ATK]) & 127];
            w += st > (1 << 24) / 5 ? (1 << 24) / 5 : st;
            if (w >= (1 << 24)) {
                w = 1 << 24;
                f &= ~CZ_F_WATK;
            }
        } else {
            tg = clamp(own ? p[CZ_DS] : p[P_SUS], 0, 127) * 132104;      /* (1 << 24) / 127 */
            st = (int32_t)ENV_LIN[(own ? p[CZ_DD] : p[P_DEC]) & 127];
            if (st > (1 << 24) / 5)
                st = (1 << 24) / 5;
            w = w > tg ? (w - st < tg ? tg : w - st) : (w + st > tg ? tg : w + st);
        }
        if (f & CZ_F_ATK) {
            l += cz_step((int32_t)((ENV_LIN[p[P_ATK] & 127] * 13u) >> 8), kf);   /* CZ_LMAX in ATK's time */
            if (l >= CZ_LMAX) {
                l = CZ_LMAX;
                f &= ~CZ_F_ATK;
            }
        } else {
            tg = (int32_t)CZ_LOG[clamp(p[P_SUS], 0, 127)] << 4;
            st = cz_step((int32_t)(((uint32_t)ENV_EXP[p[P_DEC] & 127] * 23637u) >> 14), kf);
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

static void cz_note_on(track_t *t, voice_t *v)
{
    v->ph[0] = 0;                /* the phase counters start at 0 with a note, as the instrument's (a sounding voice */
    v->ph[1] = 0;                /* keeps its own: voice.c voice_start); the level starts at nothing, so no step */
    v->ph[2] = 0;
    v->s[0] = 0;                 /* the DCA's level and the DCW envelope (a retrigger goes on from where they are: */
    v->s[1] = 0;                 /* .keep) */
    if (!v->env && !v->env_out)
        v->s[2] = t->p[P_E2] << 8;   /* the DCW knob, gliding (a sounding voice's goes on from where it is) */
    v->s[3] = (v->s[3] & CZ_F_LEG) | CZ_F_ATK | CZ_F_WATK;   /* both attacks, the note's age 0: the pitch envelope
                                  * and line 2's fade restart (the blocker's path as it was) */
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

/* a line's sample: 13 bits, signed, at its level aq. pos: the phase's 11 bits; pv: the pivot (0x400 at DCW 0: every
 * function is then the plain cosine, the double sine's an octave up); the slopes by CZ_RCP (a product stays under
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
        x = pos < pv ? (pos * CZ_RCP[pv]) >> 16 : 0x400u + (((pos - pv) * (CZ_RCP[(0x800u - pv) >> 1] >> 1)) >> 16);
        break;
    case 1: {                                                /* square: up over [0, pv), held to 0x400, then again */
        uint32_t q = pos & 0x3FFu;
        x = (q < pv ? (q * CZ_RCP[pv]) >> 16 : 0x3FFu) | (pos & 0x400u);
        break;
    }
    case 2:                                                  /* pulse: up and down over [0, 2 pv), then low */
        x = pos < 2u * pv ? (pos * CZ_RCP[pv]) >> 16 : 0x7FFu;
        break;
    case 3:                                                  /* double sine: a cycle over [0, pv), one over the rest */
        x = pos < pv ? (pos * CZ_RCP[pv]) >> 15 : ((pos - pv) * (CZ_RCP[(0x800u - pv) >> 1] >> 1)) >> 15;
        break;
    case 4:                                                  /* saw-pulse: up over half, down over pv, then low */
        x = pos < 0x400u ? pos : pos < pv + 0x400u ? 0x400u + (((pos & 0x3FFu) * CZ_RCP[pv]) >> 16) : 0x7FFu;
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

static uint32_t cz_rng = 0x2545F491u;                        /* the noise modulation's draws (any voice's) */

/* a block of the lines, mixed, at the block's gain (a full line: +-4096 x gain); the phases move on */
static void cz_lines(const cz_blk_t *b, voice_t *v, int32_t *buf, uint32_t n)
{
    cz_line_t a = b->l[0], c = b->l[1];
    uint32_t ph0 = v->ph[0], ph1 = v->ph[1], inc1 = c.inc, lim1 = c.lim, i;
    int32_t g = b->gain;
    if (!b->two) {
        for (i = 0; i < n; i++) {
            buf[i] = cz_osc(&a, ph0, a.dq, a.lim, a.aq) * g;
            ph0 += a.inc;
            a.dq += a.dd;
            a.aq += a.ad;
        }
    } else {
        uint32_t ring = b->mode == 1u, noise = b->mode == 2u, r = cz_rng;
        for (i = 0; i < n; i++) {
            int32_t s = cz_osc(&a, ph0, a.dq, a.lim, a.aq), s2;
            if (noise && !(i & 7u)) {                        /* the note's pitch or 32 semitones above it */
                r ^= r << 13;
                r ^= r >> 17;
                r ^= r << 5;
                inc1 = r & 65536u ? b->inc_n : c.inc;
                lim1 = r & 65536u ? b->lim_n : c.lim;
            }
            s2 = cz_osc(&c, ph1, c.dq, lim1, c.aq);
            if (ring)
                s2 = (s2 * s) >> 12;                         /* after both volumes; line 1 is still heard */
            buf[i] = (s + s2) * g;
            ph0 += a.inc;
            ph1 += inc1;
            a.dq += a.dd;
            c.dq += c.dd;
            a.aq += a.ad;
            c.aq += c.ad;
        }
        cz_rng = r;
    }
    v->ph[0] = ph0;
    v->ph[1] = ph1;
}

/* the waves and lines a voice plays, 1 + ..: WAVE, WAVE2, LINE, line 2 on, line 2's wave. A sounding voice's change
 * of it is crossfaded over a block (the wave pads, RING / NOISE, DETUNE crossing 0) */
static inline int32_t cz_sig(const int16_t *p)
{
    int32_t mode = clamp(p[P_E5], 0, 2), l2w = clamp(p[CZ_L2W], 0, 8);
    int32_t two = (p[P_E4] != 0 || mode || l2w || p[CZ_L2P] != 0) && p[CZ_L2L] > 0;
    return 1 + (p[P_E0] & 7) + ((clamp(p[P_E1], 0, 8) & 15) << 3) + (mode << 7) + (two << 9) + (l2w << 10);
}
static inline uint32_t cz_tf(uint32_t w) { return w > 5u ? 5u : w; }     /* RSAW RTRI RTRP: the resonance function */
static inline uint32_t cz_win(uint32_t w1, uint32_t w2)                  /* the pair's window: the resonant one's */
{
    return w1 >= 5u ? w1 - 4u : w2 >= 5u ? w2 - 4u : 0u;
}
static void cz_cfg(cz_blk_t *b, int32_t sg, int legacy)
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
    /* a full line is +-49152 alone and +-24576 beside the other (Felucca's PHASE: the same peaks); FOLD / SUB's
     * path (cz_post) takes Q15 */
    b->gain = legacy ? (b->two ? 4 : 8) : (b->two ? 6 : 12);
}

/* FOLD's gain (Q8), as Felucca's PHASE: 0.64x at FOLD 1 .. ~8x at 127, the part above 0.64x falling with the pitch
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
static void cz_levels(const int16_t *p, int32_t e, int32_t age, int32_t *a)
{
    int32_t l1 = clamp(p[CZ_L1L], 0, 127), l2 = clamp(p[CZ_L2L], 0, 127);
    a[0] = ((e * (l1 + (l1 >> 6))) >> 7) << 5;
    if (p[CZ_L2T] < 127) {                                   /* line 2's own fade: 40 dB in its time, from the note-on */
        int32_t st = (int32_t)(((uint32_t)ENV_EXP[p[CZ_L2T] & 127] * 23637u) >> 14) + 1;
        e = mulq15(e, cz_exp(age >= CZ_LMAX / st + 1 ? 0 : CZ_LMAX - age * st));
    }
    a[1] = ((e * (l2 + (l2 >> 6))) >> 7) << 5;
}

static void cz_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    cz_vst_t *z = (cz_vst_t *)ENG_MEM((uint32_t)(t - trk) % NPART) + (uint32_t)(v - t->v) % NVOICE;
    const int16_t *p = t->p;
    cz_blk_t b;
    int32_t buf[CTL];
    int32_t sg = cz_sig(p), old = v->s[7], fold = clamp(p[P_E7], 0, 127), sub = clamp(p[P_E6], 0, 127) * 200;
    int32_t legacy = fold > 0 || sub > 0, age = v->s[3] & CZ_AGE, depth, dq1, pe = 0, fine = m->fine, p16, det;
    int32_t a1[2], d1[2], cut = !legacy && (v->stage == 4u || !v->active);
    int32_t ka = p[CZ_HW] ? 11 : 0, yo;                      /* the output's treble: y - (y - y') ka / 32 */
    uint32_t inc, inc2, i;
    if (n > CTL)
        n = CTL;
    /* the pitch: the envelope's rise above the note (1/256 semitone), falling to it over its time */
    if (p[CZ_PA] > 0) {
        int32_t a = clamp(p[CZ_PA], 0, 127), fr;
        uint32_t st = ENV_LIN[p[CZ_PT] & 127];
        a = a <= 64 ? a * 16 : (64 + (a - 64) * 16) * 16;    /* to 4 semitones in 1/16s, then in semitones */
        fr = (uint32_t)age >= (1u << 24) / st + 1u ? 0 : (1 << 24) - (int32_t)((uint32_t)age * st);
        pe = fr > 0 ? (a * (fr >> 10)) >> 14 : 0;            /* (a <= 17152: fits) */
    }
    p16 = m->pitch16 + (pe >> 4);
    inc = m->inc;
    if (pe) {
        fine += ((pe & 15) * 15) >> 4;
        inc = pitch_inc((uint32_t)clamp(p16, 0, 2047));
        if (fine)
            inc += (uint32_t)((int32_t)(inc >> 12) * fine);
    }
    det = clamp(p[P_E4], 0, 127);
    {
        int32_t d16 = det * 16 / 100, rem = det * 16 - d16 * 100, q = p16 + clamp(p[CZ_L2P], 0, 48) * 16 + d16;
        int32_t f2 = rem * 2367 / 16000 + fine;
        inc2 = pitch_inc((uint32_t)clamp(q, 0, 2047));
        inc2 += (uint32_t)((int32_t)(inc2 >> 12) * f2);
        b.inc_n = pitch_inc((uint32_t)clamp(q + 32 * 16, 0, 2047));
        b.inc_n += (uint32_t)((int32_t)(b.inc_n >> 12) * f2);
    }
    b.l[0].inc = inc >> 1;
    b.l[1].inc = inc2 >> 1;
    b.l[0].lim = cz_lim(inc);
    b.l[1].lim = cz_lim(inc2);
    b.lim_n = cz_lim(b.inc_n);
    b.inc_n >>= 1;
    /* DCW: the knob (gliding), the envelope by ENV, the LFO / the matrix (cutoff, shape), key follow; then a line
     * from the last block's to this one's */
    v->s[2] += clamp((p[P_E2] << 8) - v->s[2], -YEI_SWG, YEI_SWG);
    depth = v->s[2] + m->cutoff + (m->shape - (64 << 8)) + mulq15(v->s[1] >> 9, p[P_E3] * 256);
    depth = clamp(depth, 0, 127 << 8);
    if (p[CZ_KFW] > 0)
        depth -= (depth * ((CZ_KFW_AMT[clamp(p[CZ_KFW], 0, 9)] * clamp(m->pitch16 - 36 * 16, 0, 1024)) >> 10)) >> 8;
    dq1 = depth << 11;                                       /* 127 << 8 -> 1016 << 16 */
    d1[0] = clamp(p[CZ_L1D], 0, 127);                        /* each line's share of it (127: all) */
    d1[1] = clamp(p[CZ_L2D], 0, 127);
    d1[0] = (dq1 >> 7) * (d1[0] + (d1[0] >> 6));
    d1[1] = (dq1 >> 7) * (d1[1] + (d1[1] >> 6));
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
    v->s[6] = dq1;
    if (!cut)
        z->lv = m->amp1;
    cz_levels(p, legacy ? 32767 : z->lv, age, a1);
    for (i = 0; i < 2u; i++) {
        b.l[i].dq = z->d[i];
        b.l[i].dd = (d1[i] - z->d[i]) >> CTL_LOG2;
        b.l[i].aq = z->a[i];
        b.l[i].ad = (a1[i] - z->a[i]) >> CTL_LOG2;
        z->d[i] = d1[i];
        z->a[i] = a1[i];
    }
    v->s[7] = sg;
    if (old && old != sg) {                                  /* other waves / lines: both from the same phases */
        int32_t xa[CTL];
        uint32_t ph0 = v->ph[0], ph1 = v->ph[1];
        cz_cfg(&b, old, legacy);
        cz_lines(&b, v, xa, n);
        v->ph[0] = ph0;
        v->ph[1] = ph1;
        cz_cfg(&b, sg, legacy);
        cz_lines(&b, v, buf, n);
        for (i = 0; i < n; i++)
            buf[i] = xa[i] + (buf[i] - xa[i]) * (int32_t)(i + 1u) / (int32_t)n;
    } else {
        cz_cfg(&b, sg, legacy);
        cz_lines(&b, v, buf, n);
    }
    if ((v->s[3] & CZ_F_LEG) != (legacy ? CZ_F_LEG : 0)) {    /* the other path: the blocker starts afresh */
        v->s[3] ^= CZ_F_LEG;
        v->s[4] = v->s[5] = 0;
    }
    if (!legacy) {                                           /* the output's AC coupling: y += x - x' - y / 512 */
        int32_t x1 = v->s[4], y = v->s[5];
        int32_t g = 32768, gd = 0;                           /* a cut voice: the host's fade, of the level held (Q15) */
        if (cut) {
            g = z->lv > 0 ? clamp((m->amp0 << 15) / z->lv, 0, 32768) : 32768;
            gd = ((z->lv > 0 ? clamp((m->amp1 << 15) / z->lv, 0, 32768) : v->active ? 32768 : 0) - g) >> CTL_LOG2;
        }
        for (i = 0; i < n; i++) {
            yo = y;
            y += ((buf[i] - x1) << 8) - (y >> 9);            /* (|x| <= 98304: Q8 fits, its difference x 11 too) */
            yo = y - (((y - yo) * ka) >> 5);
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
    {   /* FOLD (a sine wavefolder; under FOLD 8 mixed in by eighths: on and off without a step), the DC blocker
         * (before the level here), SUB (a sine an octave down), then the voice's level: Felucca's PHASE's, for the
         * sounds that have them */
        uint32_t fg = fold ? cz_fold_gain((uint32_t)fold, inc) : 0u, ph2 = v->ph[2];
        int32_t x1 = v->s[4], y = v->s[5], mix = fold < 8 ? fold : 8;
        for (i = 0; i < n; i++) {
            int32_t s = clamp(buf[i], -32767, 32767), f = s;
            if (fg) {
                f = sine_i((uint32_t)(s * (int32_t)fg) << 7);
                f = s + (((f - s) * mix) >> 3);
            }
            yo = y;
            y += ((f - x1) << 8) - (y >> 9);
            x1 = f;
            s = (y - (((y - yo) * ka) >> 5)) >> 8;
            if (sub) {
                ph2 += inc >> 1;
                s += mulq15(osc_sine(ph2), sub);
            }
            s = clamp(s, -65535, 65535);
            out[i] += voice_amp(s, m, i) << 1;
        }
        v->ph[2] = ph2;
        v->s[4] = x1;
        v->s[5] = y;
    }
}

/* ---------------------------------------------------------------- the factory sounds' rest --- */
/* what a J-CZ1 preset sets past Felucca's preset_t (engines.c yei_preset_x -> cz_preset_x): its level, the DCW
 * envelope, line 2, the key follows, the pitch envelope and the vibrato */
typedef struct {
    uint8_t lv;                  /* LEVEL (tools/yei_levels.py writes it) */
    int8_t tr;                   /* RANGE (P_TRANS): -12 = 16' */
    uint8_t own, da, dd, ds, dr; /* the DCW envelope: own = 1 its A D S R, 0 the faders' */
    uint8_t l1d;                 /* line 1's share of DCW */
    uint8_t l2w, l2p, l2l, l2d, l2t;   /* line 2: wave (0 line 1's), semitones up, level, share of DCW, fade (127 none) */
    uint8_t kfw, kfa;            /* key follow: DCW, DCA */
    uint8_t pt, pa;              /* the pitch envelope: time, height */
    uint8_t vib, rate, dly;      /* LFO > PITCH, the LFO's rate and delay (0 0 0: the track's defaults) */
} cz_px_t;
