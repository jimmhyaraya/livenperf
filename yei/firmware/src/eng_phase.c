/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Phase distortion. The waveforms are a C port of the oscillator of
 * CrispyZebra (Leo Kuroshita, GPL-3.0, github.com/hugelton/CrispyZebra), the
 * author's own phase-distortion core: a -cos table read through a bent phase whose
 * bend is DCW. WAVE2 alternates with WAVE every other cycle. A second
 * line (DTN) can be mixed or ring-modulated; SUB adds a sine an octave down.
 * Envelopes are Felucca's own (ADSR, ENV -> DCW).
 * FOLD (E7, 1.5.5, #104): a sine wavefolder on the voice, after the lines and before SUB and the amp. 0 is off (the
 * loop and the sound as before). Up from 0 a soft sine saturation, then folds: the gain rises to ~8x (four folds of a
 * full-scale wave). Alias-aware: the sine fold has no corners (a triangle fold's sharp edges are what alias most), and
 * above A4 the gain added past the saturation falls with the pitch (1/f), so the top notes fold less. */
static const char *const N_PD_WAVE[] = {"SAW", "SQR", "PLS", "DSIN", "SPLS", "RSAW", "RTRI", "RTRP"};
static const char *const N_PD_WAVE2[] = {"-", "SAW", "SQR", "PLS", "DSIN", "SPLS", "RSAW", "RTRI", "RTRP"};
#if FELUCCA_JUNO
/* Yei Edition (J-CZ1, group Z): the Yei's PHASE is the mid-80s phase-distortion sound generator's own
 * arithmetic (0.6; shared with LIVEnPERF: shared/engines/je_cz1.c; up to 0.6 it was Felucca's engine below with a few changes: against recordings of the instrument it
 * sounded noticeably different). Felucca's PHASE, below, is the other builds'.
 * J-CZ1's sounds: three banks of 8 (classic, pads, bass / lead), INIT last as the other synths'; classic patches of
 * that kind of synth, our own. The table's eight values are E0..E7; the rest of a sound (its level, the DCW
 * envelope, line 2, key follow, the pitch envelope, the vibrato) is CZ_X. No delay, reverb or drive
 * (jr106.c plays a factory sound dry); the chorus only where the sound is a pad's.
 * PD Brass and PD Strings are fitted to recordings of the instrument's factory brass and strings (one saw on both
 * lines 12 cents apart; the brass's DCW starts open and closes in ~1 s, the strings' stays open; the vibrato, the
 * strings' only, has no delay).
 * (tools/gen_yei_names.py reads the names from this table: the first PHASE_PRESETS of the file). After them, forty tones of
 * the instrument's own, complete ones (CZ_HW 2): yei_cz_book.h, their values set by cz_preset_x */
#include "yei_cz_book.h"
static const preset_t PHASE_PRESETS[] = {
    /* name, {WAVE, WAVE2, DCW, ENV, DTN, LINE, SUB, FOLD}, {A D S R}, fenv, mono, FX(DIST, CHORUS, DELAY, REVERB) */
    {"PD Brass", {0, 0, 49, 78, 12, 0, 0, 0}, {38, 96, 118, 72}, 0, 0, FX(0, 0, 0, 0)},
    {"PD Strings", {0, 0, 115, 12, 12, 0, 0, 0}, {36, 100, 120, 80}, 0, 0, FX(0, 50, 0, 0)},
    {"PD E.Piano", {0, 0, 16, 84, 2, 0, 0, 0}, {0, 106, 0, 64}, 0, 0, FX(0, 30, 0, 0)},
    {"PD Sub Bass", {0, 0, 30, 90, 0, 0, 0, 0}, {0, 96, 100, 36}, 0, 1, FX(0, 0, 0, 0)},
    {"Reso Lead", {5, 0, 36, 70, 5, 0, 0, 0}, {14, 90, 115, 50}, 0, 1, FX(0, 0, 0, 0)},
    {"Glass Bell", {0, 0, 10, 50, 0, 1, 0, 0}, {0, 110, 0, 100}, 0, 0, FX(0, 0, 0, 0)},
    {"PD Organ", {3, 0, 64, 0, 0, 0, 0, 0}, {0, 127, 127, 24}, 0, 0, FX(0, 45, 0, 0)},
    {"Clavi", {2, 0, 70, 57, 0, 0, 0, 0}, {0, 88, 0, 30}, 0, 0, FX(0, 0, 0, 0)},
    {"Soft Pad", {0, 4, 70, 20, 9, 0, 0, 0}, {80, 100, 118, 88}, 0, 0, FX(0, 60, 0, 0)},
    {"Saw Pad", {0, 0, 100, 20, 12, 0, 0, 0}, {76, 100, 115, 86}, 0, 0, FX(0, 50, 0, 0)},
    {"Sweep Pad", {5, 0, 16, 100, 7, 0, 0, 0}, {70, 110, 110, 92}, 0, 0, FX(0, 40, 0, 0)},
    {"Air Pad", {6, 0, 40, 24, 0, 2, 0, 0}, {66, 100, 110, 84}, 0, 0, FX(0, 50, 0, 0)},
    {"Wire Pad", {4, 7, 80, 36, 7, 0, 0, 0}, {56, 96, 105, 84}, 0, 0, FX(0, 30, 0, 0)},
    {"Ring Pad", {3, 0, 50, 30, 5, 1, 0, 0}, {74, 100, 110, 90}, 0, 0, FX(0, 40, 0, 0)},
    {"Digi Harp", {2, 5, 60, 67, 0, 0, 0, 0}, {0, 102, 0, 88}, 0, 0, FX(0, 0, 0, 0)},
    {"Bright Keys", {1, 0, 40, 80, 5, 0, 0, 0}, {0, 100, 50, 60}, 0, 0, FX(0, 30, 0, 0)},
    {"PD Bass", {5, 0, 14, 110, 0, 0, 0, 0}, {0, 94, 80, 30}, 0, 1, FX(0, 0, 0, 0)},
    {"Square Bass", {1, 0, 30, 90, 0, 0, 0, 0}, {0, 92, 90, 30}, 0, 1, FX(0, 0, 0, 0)},
    {"PD Lead", {4, 0, 96, 26, 8, 0, 0, 0}, {8, 90, 115, 50}, 0, 1, FX(0, 0, 0, 0)},
    {"Sqr Lead", {1, 0, 100, 20, 6, 0, 0, 0}, {6, 90, 115, 50}, 0, 1, FX(0, 0, 0, 0)},
    {"Reso Sweep", {7, 0, 10, 117, 4, 0, 0, 0}, {0, 112, 70, 84}, 0, 0, FX(0, 0, 0, 0)},
    {"Metal", {6, 5, 90, 30, 0, 1, 0, 0}, {0, 98, 0, 84}, 0, 0, FX(0, 0, 0, 0)},
    {"Pluck", {5, 0, 10, 117, 3, 0, 0, 0}, {0, 88, 0, 60}, 0, 0, FX(0, 0, 0, 0)},
    {"Init", {0, 0, 60, 64, 0, 0, 0, 0}, {0, 64, 127, 30}, 0, 0, FX(0, 0, 0, 0)},
    CZ_BOOK_PRESETS
};
#include "je.h"
/* where the engine's values are: E0..E7 as Felucca's PHASE (LINE gained NOISE); the rest in the track's OP ENV / OP LEVEL
 * values (P_FM1.. P_FM4: DIGITAL's, unused in the Yei), whose defaults are what J-CZ1 did before (a sound stored with 0.6
 * or earlier has them all at their defaults) */
#define CZ_W1 P_E0
#define CZ_W2 P_E1
#define CZ_DCW P_E2
#define CZ_ENV P_E3
#define CZ_DTN P_E4
#define CZ_LINE P_E5
#define CZ_SUB P_E6
#define CZ_FOLD P_E7
#define CZ_DA P_FM1_ATK          /* the DCW envelope (0 0 127 0) */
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
#define CZ_HW P_FM4_DEC          /* 1: the output's treble, the instrument's (the factory sounds; before 0.6.4: 0) */
#define CZ_PT P_FM3_DEC          /* the pitch envelope: time, height */
#define CZ_PA P_FM3_REL
#define CZ_MEM(t) ((cz_part_t *)ENG_MEM((uint32_t)((t) - trk) % NPART))
/* the volume's steps: the tables' (ENV SYNC does not reach J-CZ1) */
#define CZ_ENVK(t) ((const uint32_t[3]){ENV_LIN[(t)->p[P_ATK] & 127], ENV_EXP[(t)->p[P_DEC] & 127], ENV_EXP[(t)->p[P_REL] & 127]})
#define CZ_SYNCED(t) 0
#define CZ_FADING(t) 0
#define CZ_SOFT_REL 0
/* The complete instrument (je_cz1.c CZ_FULL): a sound whose CZ_HW is 2. Its waves, LINE SELECT, DETUNE and key follows are
 * in the track's values, those a sound of the engine before it had other uses for; its six envelopes in cz_tone (a track's
 * own 128 bytes: a project keeps them where J-DX7's voice goes, a user's preset beside its record, up_fm6.c). Every older
 * sound has CZ_HW 0 or 1 and plays as it did */
#define CZ_FULL 1
#define CZ_POOL __attribute__((section(".pool")))
#define CZ_ISFULL(p) ((p)[CZ_HW] == 2)
#define CZ_TONE(t) (&cz_tone[(uint32_t)((t) - trk) % NTRK])
#define CF_W1A P_E0              /* line 1: FIRST, SECOND */
#define CF_W1B P_E1
#define CF_W2A P_FM2_ATK         /* line 2: FIRST 1..8, SECOND 0..8 */
#define CF_W2B P_FM1_ATK
#define CF_SEL P_FM1_DEC         /* LINE SELECT */
#define CF_NEG P_FM1_LEVEL       /* DETUNE: -, OCT, NOTE, FINE */
#define CF_OCT P_FM1_SUS
#define CF_NOTE P_FM1_REL
#define CF_FINE P_E4
#define CF_VODD P_FM4_REL        /* 1: the VIBRATO's DEPTH is odd (cz_vdepth) */
#define CF_MIX P_E6              /* TONE MIX: 1 + the second sound's number in the group, 0 none; its LEVEL 1..9, off: 16 */
#define CF_MIXL P_E7             /* more (the LEVEL it comes back with), 0 never set */
#define CF_MIXV P_FM3_LEVEL      /* the LEVEL (P_LEVEL) this sound had when its second one was chosen: the balance's */
#define CF_KFW(l) ((l) ? P_FM3_DEC : P_FM2_REL)
#define CF_KFA(l) ((l) ? P_FM3_REL : P_FM3_ATK)
#include JE_SRC(je_cz1.c)
ENG_MEM_FITS("CZ", sizeof(cz_part_t));
/* ---- a track's six envelopes (cz_tone): put, read, stored ---- */
/* the plain tone's: an organ's gate, DCW open, no pitch envelope */
static void cz_tone_init(cz_tone_t *q)
{
    uint32_t k;
    memset(q, 0, sizeof *q);
    for (k = 0; k < CZ_NENV; k++) {
        q->rate[k][0] = 99;
        q->rate[k][1] = k % 3u == CZE_DCA ? 60 : 50;
        q->level[k][0] = k % 3u == CZE_DCO ? 0 : 99;
        q->sus[k] = k % 3u == CZE_DCO ? 0 : 1;
        q->end[k] = k % 3u == CZE_DCO ? 1 : 2;
    }
    q->sig[0] = 'C', q->sig[1] = 'Z';
}
/* 128 bytes from outside -> *q, every one into its range; bytes that are not a tone's: the plain tone, 1 */
static int cz_tone_read(cz_tone_t *q, const uint8_t *b)
{
    uint32_t k, i;
    if (b[CZ_TONE_LEN - 2u] != 'C' || b[CZ_TONE_LEN - 1u] != 'Z') {
        cz_tone_init(q);
        return 1;
    }
    memcpy(q, b, sizeof *q);
    memset(q->rsv, 0, sizeof q->rsv);
    for (k = 0; k < CZ_NENV; k++) {
        for (i = 0; i < 8u; i++) {
            q->rate[k][i] = q->rate[k][i] > 99u ? 99u : q->rate[k][i];
            q->level[k][i] = q->level[k][i] > 99u ? 99u : q->level[k][i];
        }
        q->end[k] = (uint8_t)clamp(q->end[k], 1, 8);
        q->sus[k] = q->sus[k] >= q->end[k] ? 0u : q->sus[k];
    }
    return 0;
}
static void cz_tone_set(uint32_t tr, const uint8_t *b)       /* track tr's; b 0: the plain tone */
{
    cz_tone_t q;
    if (b)
        cz_tone_read(&q, b);
    else
        cz_tone_init(&q);
    cz_tone[tr % NTRK] = q;                                  /* (every byte valid at any moment: the audio ISR may see half) */
}
#define CZ_HAS_TONE(e, p) ((e) == ENGI_PHASE && CZ_ISFULL(p))  /* a sound of engine e, values p, has its envelopes beside it */

/* ---- a sound of the engine before it (values p) as a complete tone: p's new values, its envelopes in *q ----
 * Its two ADSRs and line 2's fade become steps with the nearest RATEs and LEVELs; what the instrument has not (SUB, FOLD,
 * the faders' link) goes. Near, not the same: a LEVEL is 0.6 dB, a RATE 10 %, DCW above its top is cut */
static uint8_t cz_rate_for(uint32_t k, int32_t st)           /* the RATE of envelope k nearest to a step st a block */
{
    int32_t r = 0;
    while (r < 99 && (cz_slope(cz_rate(k, r), 0) >> 1) + (cz_slope(cz_rate(k, r + 1), 0) >> 1) < st)
        r++;
    return (uint8_t)r;
}
static uint8_t cz_level_for(int32_t l)                       /* the DCA's LEVEL nearest to l (65536 an octave, CZ_LMAX full) */
{
    l = l <= 0 ? 0 : ((l >> 4) * 127 + (CZ_LMAX >> 5)) / (CZ_LMAX >> 4) - 28;
    return (uint8_t)clamp(l, 0, 99);
}
/* the older sounds' vibrato on the instrument's scales: the nearest RATE, the nearest DEPTH that is not none */
static void cz_conv_vib(int16_t *p)
{
    int32_t d = p[P_LD_PIT], a = (d < 0 ? -d : d) * 12, i, r = 0, x = 0;      /* (3/16 semitone a step, as 1/64 ones) */
    uint32_t w = LFO_INC[p[P_LRATE] & 127];
    for (i = 1; i < 100; i++) {
        uint32_t v = (uint32_t)cz_vseg(i) * CZ_VRATE_K, u = (uint32_t)cz_vseg(i - 1) * CZ_VRATE_K;
        if (v <= w || (u < w && v - w < w - u))
            r = i;
        if (a && (cz_vseg(i) <= a || cz_vseg(i) - a < a - cz_vseg(i - 1)))
            x = i;
    }
    p[P_LRATE] = (int16_t)((r * 254 + 99) / 198);
    cz_vdepth_set(p, x, d < 0);
}
static void cz_convert(int16_t *p, cz_tone_t *q)
{
    int32_t w1 = clamp(p[CZ_W1], 0, 7), w2 = clamp(p[CZ_W2], 0, 8), l2w = clamp(p[CZ_L2W], 0, 8), dtn = clamp(p[CZ_DTN], 0, 127);
    int32_t l2p = clamp(p[CZ_L2P], 0, 47), two = (cz_sig(p) - 1) >> 9 & 1, fine = (dtn * 3 + 2) / 5, own = p[CZ_DLINK] < 64;
    int32_t kfw = clamp(p[CZ_KFW], 0, 9), kfa = clamp(p[CZ_KFA], 0, 9), base = clamp(p[CZ_DCW], 0, 127) * 127, top, held, i;
    int32_t at = cz_step((int32_t)((ENV_LIN[p[P_ATK] & 127] * 13u) >> 8), 256);
    int32_t dt = cz_step((int32_t)((ENV_EXP[p[P_DEC] & 127] * 23637u) >> 14), 256);
    int32_t rt = cz_step((int32_t)((ENV_EXP[p[P_REL] & 127] * 23637u) >> 14), 256);
    int32_t wa = (int32_t)ENV_LIN[(own ? p[CZ_DA] : p[P_ATK]) & 127], wd = (int32_t)ENV_LIN[(own ? p[CZ_DD] : p[P_DEC]) & 127];
    int32_t wr = (int32_t)ENV_LIN[(own ? p[CZ_DR] : p[P_REL]) & 127], ws = clamp(own ? p[CZ_DS] : p[P_SUS], 0, 127), env = clamp(p[CZ_ENV], 0, 127);
    int32_t sus = (int32_t)CZ_LOG[clamp(p[P_SUS], 0, 127)] << 4, pa = clamp(p[CZ_PA], 0, 127), pt = (int32_t)ENV_LIN[p[CZ_PT] & 127];
    int32_t lv[2], sh[2], fade = 0;
    if (p[CZ_L2T] < 127)
        fade = (int32_t)(((uint32_t)ENV_EXP[p[CZ_L2T] & 127] * 23637u) >> 14) + 1;
    lv[0] = (int32_t)CZ_LOG[clamp(p[CZ_L1L], 0, 127)] << 4, lv[1] = (int32_t)CZ_LOG[clamp(p[CZ_L2L], 0, 127)] << 4;
    sh[0] = clamp(p[CZ_L1D], 0, 127), sh[1] = clamp(p[CZ_L2D], 0, 127);
    cz_tone_init(q);
#define CZ_ST(k, s, r, l) (q->rate[k][s] = (r), q->level[k][s] = (uint8_t)(l))
#define CZ_AX(st) ((int32_t)(((int64_t)(st) * CZ_XTOP) / CZ_LMAX))                       /* the DCA's step on CZ_XTOP's scale */
    top = base + env * 127;
    held = base + env * ws;
    top = top > 16129 ? 16129 : top;
    held = held > 16129 ? 16129 : held;
    for (i = 0; i < 2; i++) {
        uint32_t a = 3u * (uint32_t)i + CZE_DCA, w = a - 1u, o = a - 2u;
        int32_t off = lv[i] - CZ_LMAX, s2 = sus > 0 ? sus + off : 0;
        CZ_ST(a, 0, cz_rate_for(a, CZ_AX(at)), cz_level_for(lv[i]));
        if (i && fade) {                                     /* the fade runs under it from the start */
            int32_t t = (CZ_LMAX - sus) / dt;                /* DEC's time in blocks */
            s2 = s2 - (t < 4000 ? t * fade : CZ_LMAX);
            CZ_ST(a, 1, cz_rate_for(a, CZ_AX(dt + fade)), cz_level_for(s2));
            CZ_ST(a, 2, cz_rate_for(a, CZ_AX(fade)), 0);
            CZ_ST(a, 3, cz_rate_for(a, CZ_AX(rt + fade)), 0);
            q->sus[a] = 3, q->end[a] = 4;
        } else {
            CZ_ST(a, 1, cz_rate_for(a, CZ_AX(dt)), cz_level_for(s2));
            CZ_ST(a, 2, cz_rate_for(a, CZ_AX(rt)), 0);
            q->sus[a] = 2, q->end[a] = 3;
        }
#define CZ_WL(v) (((v) * sh[i] / 127 * 99 + 8064) / 16129)                               /* (127 x 127) -> 0..99 */
#define CZ_WS(st) ((int32_t)(((int64_t)((st) > (1 << 24) / 5 ? (1 << 24) / 5 : (st)) * env * sh[i] * 127) >> 22))
        CZ_ST(w, 0, 99, CZ_WL(base));
        CZ_ST(w, 1, cz_rate_for(w, CZ_WS(wa)), CZ_WL(top));
        CZ_ST(w, 2, cz_rate_for(w, CZ_WS(wd)), CZ_WL(held));
        CZ_ST(w, 3, cz_rate_for(w, CZ_WS(wr)), CZ_WL(base));
        CZ_ST(w, 4, 0, 0);
        q->sus[w] = 3, q->end[w] = 5;
        if (pa) {                                            /* the pitch falling to the note */
            int32_t u = pa <= 64 ? pa : 64 + (pa - 64) * 16; /* (1/16 semitone) */
            u = u < 128 ? (u + 1) / 2 : (u + 16) / 32 + 60;  /* (the LEVEL: 1/8 semitone up to 8, then 2 semitones) */
            CZ_ST(o, 0, 99, u > 99 ? 99 : u);
            CZ_ST(o, 1, cz_rate_for(o, (int32_t)(((int64_t)pt * q->level[o][0] << 16) >> 24)), 0);
            q->end[o] = 2;
        }
    }
    p[CF_SEL] = (int16_t)(two ? 2 : 0);
    p[CF_W1A] = (int16_t)w1, p[CF_W1B] = (int16_t)w2;
    p[CF_W2A] = (int16_t)(l2w ? l2w : w1 + 1), p[CF_W2B] = (int16_t)(l2w ? 0 : w2);
    p[CF_NEG] = 0, p[CF_OCT] = (int16_t)(l2p / 12), p[CF_NOTE] = (int16_t)(l2p % 12);
    if (fine > 60)
        fine = 60;
    p[CF_FINE] = (int16_t)fine;
    for (i = 0; i < 2; i++)
        p[CF_KFW(i)] = (int16_t)kfw, p[CF_KFA(i)] = (int16_t)kfa;
    p[CZ_SUB] = p[CZ_FOLD] = 0;                            /* (CF_MIX, CF_MIXL: no second sound) */
    p[CZ_DCW] = 0, p[CZ_ENV] = 0;
    cz_conv_vib(p);
    p[CZ_HW] = 2;
}
#define YEI_SWG CZ_SWG           /* Q8 a block: a switched value's glide in an engine (eng_dual.c's BALANCE too) */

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
static const cz_px_t CZ_X[NELEM(PHASE_PRESETS) - NELEM(CZ_BOOK_AT)] = {
    /* lv, RANGE, {own, DCW A D S R}, line 1's DCW, line 2 {wave, interval, level, DCW, fade}, key follow {DCW, DCA},
     * pitch {time, height}, vibrato {depth, rate, delay} */
    {62, 0, 1, 60, 100, 28, 80, 127, 0, 0, 127, 127, 127, 1, 0, 0, 0, 0, 0, 0},         /* PD Brass */
    {62, 0, 1, 30, 100, 100, 80, 127, 0, 0, 127, 127, 127, 0, 0, 0, 0, 1, 87, 0},       /* PD Strings */
    {78, 0, 1, 0, 86, 0, 60, 127, 4, 12, 70, 20, 74, 4, 5, 0, 0, 0, 0, 0},              /* PD E.Piano */
    {78, -12, 1, 0, 72, 30, 40, 20, 0, 12, 100, 127, 127, 0, 0, 0, 0, 0, 0, 0},         /* PD Sub Bass */
    {77, 0, 1, 24, 88, 40, 60, 127, 1, 0, 70, 80, 127, 3, 0, 0, 0, 1, 92, 98},          /* Reso Lead */
    {74, 0, 1, 0, 96, 0, 90, 127, 1, 22, 127, 40, 127, 3, 4, 0, 0, 0, 0, 0},            /* Glass Bell */
    {66, 0, 0, 0, 0, 127, 0, 127, 4, 7, 60, 20, 127, 0, 0, 0, 0, 0, 0, 0},              /* PD Organ */
    {78, 0, 1, 0, 70, 30, 30, 127, 5, 0, 100, 127, 127, 3, 4, 0, 0, 0, 0, 0},           /* Clavi */
    {63, 12, 1, 92, 100, 80, 90, 127, 0, 0, 127, 127, 127, 3, 0, 0, 0, 1, 88, 100},     /* Soft Pad */
    {63, 0, 1, 86, 104, 70, 86, 127, 0, 0, 127, 127, 127, 4, 0, 0, 0, 0, 0, 0},         /* Saw Pad */
    {69, 0, 1, 104, 110, 35, 96, 127, 1, 0, 100, 90, 127, 2, 0, 0, 0, 0, 0, 0},         /* Sweep Pad */
    {73, 0, 1, 76, 100, 60, 84, 127, 7, 0, 110, 127, 127, 0, 0, 0, 0, 0, 0, 0},         /* Air Pad */
    {71, 12, 1, 66, 100, 60, 84, 127, 0, 0, 127, 127, 127, 3, 0, 0, 0, 0, 0, 0},        /* Wire Pad */
    {69, 0, 1, 86, 100, 70, 90, 127, 1, 12, 127, 80, 127, 3, 0, 0, 0, 0, 0, 0},         /* Ring Pad */
    {80, 12, 1, 0, 80, 0, 70, 127, 0, 12, 60, 127, 90, 4, 5, 0, 0, 0, 0, 0},            /* Digi Harp */
    {64, 0, 1, 0, 78, 30, 60, 127, 0, 0, 127, 127, 127, 4, 4, 0, 0, 0, 0, 0},           /* Bright Keys */
    {78, -12, 1, 0, 72, 10, 40, 127, 1, 0, 110, 70, 127, 0, 0, 0, 0, 0, 0, 0},          /* PD Bass */
    {75, -12, 1, 0, 74, 20, 40, 50, 0, 12, 90, 127, 127, 0, 0, 0, 0, 0, 0, 0},          /* Square Bass */
    {69, 0, 1, 16, 90, 60, 60, 127, 0, 0, 127, 127, 127, 3, 0, 0, 0, 1, 92, 96},        /* PD Lead */
    {64, 0, 1, 10, 88, 70, 60, 127, 0, 0, 127, 127, 127, 3, 0, 0, 0, 1, 91, 98},        /* Sqr Lead */
    {67, 0, 1, 0, 108, 0, 84, 127, 0, 0, 127, 127, 127, 2, 0, 0, 0, 0, 0, 0},           /* Reso Sweep */
    {82, 0, 1, 0, 96, 30, 80, 127, 8, 17, 127, 127, 127, 0, 3, 0, 0, 0, 0, 0},          /* Metal */
    {79, 0, 1, 0, 64, 0, 60, 127, 1, 0, 90, 60, 127, 3, 5, 0, 0, 0, 0, 0},              /* Pluck */
    {59, 0, 0, 0, 0, 127, 0, 127, 0, 0, 127, 127, 127, 0, 0, 0, 0, 0, 0, 0},            /* Init */
};
/* the instrument's own tone n (tools/gen_cz_book.py): its values, its envelopes in *q */
static void cz_book_load(int16_t *p, cz_tone_t *q, uint32_t n)
{
    static const uint8_t W[4] = {1, 2, 2, 3};                /* VIBRATO's waves: 3 is 2 upside down */
    const uint8_t *b = CZ_BOOK + CZ_BOOK_AT[n];
    uint32_t l, k, i, h = b[0];
    cz_tone_init(q);
    p[CZ_HW] = 2;
    p[P_LEVEL] = CZ_BOOK_LV[n];
    p[CF_SEL] = (int16_t)(h & 3u), p[CZ_LINE] = (int16_t)(h >> 2 & 3u), p[CF_NEG] = h & 16u ? 127 : 0;
    p[P_TRANS] = (int16_t)(12 * ((int32_t)(h >> 5 & 3u) - 1));
    p[CF_OCT] = b[1] >> 4, p[CF_NOTE] = b[1] & 15u, p[CF_FINE] = b[2];
    p[P_LWAVE] = W[(b[3] - 1u) & 3u];
    p[P_LFADE] = (int16_t)((b[4] * 254 + 99) / 198), p[P_LRATE] = (int16_t)((b[5] * 254 + 99) / 198);
    cz_vdepth_set(p, b[6], b[3] == 3u);
    p[CF_W2A] = 1, p[CF_W2B] = 0;
    for (b += 7, l = 0; l < 1u + (h >> 7); l++, b += 2) {
        if (l)
            p[CF_W2A] = b[0] >> 4, p[CF_W2B] = b[0] & 15u;
        else
            p[CF_W1A] = (int16_t)((b[0] >> 4) - 1), p[CF_W1B] = b[0] & 15u;
        p[CF_KFW(l)] = b[1] >> 4, p[CF_KFA(l)] = b[1] & 15u;
        for (k = 3u * l; k < 3u * l + 3u; k++) {
            uint32_t m = b[2] & 15u;
            q->end[k] = (uint8_t)m, q->sus[k] = b[2] >> 4;
            for (i = 0; i < 8u; i++) {
                q->rate[k][i] = i < m ? b[3u + 2u * i] : 0;
                q->level[k][i] = i < m ? b[4u + 2u * i] : 0;
            }
            b += 1u + 2u * m;
        }
    }
}
/* q: where a complete one's envelopes go */
static void cz_preset_x(int16_t *p, uint32_t pi, cz_tone_t *q)
{
    const cz_px_t *x;
    if (pi >= NELEM(PHASE_PRESETS))
        return;
    if (pi >= NELEM(CZ_X)) {
        cz_book_load(p, q, pi - NELEM(CZ_X));
        return;
    }
    x = &CZ_X[pi];
    p[P_LEVEL] = x->lv;
    p[P_TRANS] = x->tr;
    p[CZ_DLINK] = x->own ? 0 : 127;
    p[CZ_DA] = x->da;
    p[CZ_DD] = x->dd;
    p[CZ_DS] = x->ds;
    p[CZ_DR] = x->dr;
    p[CZ_L1D] = x->l1d;
    p[CZ_L2W] = x->l2w;
    p[CZ_L2P] = x->l2p;
    p[CZ_L2L] = x->l2l;
    p[CZ_L2D] = x->l2d;
    p[CZ_L2T] = x->l2t;
    p[CZ_KFW] = x->kfw;
    p[CZ_KFA] = x->kfa;
    p[CZ_PT] = x->pt;
    p[CZ_PA] = x->pa;
    p[CZ_HW] = 1;
    if (x->vib) {
        p[P_LD_PIT] = x->vib;
        p[P_LRATE] = x->rate;
        p[P_LFADE] = x->dly;
    }
}

static const engine_t ENG_PHASE = {
    .name = "PHASE",
    .page_title = {"PHS", "LINE"},
    .edit = {
        {"WAVE", F_ENUM, 0, 7, 0, N_PD_WAVE, 0},
        {"WAVE2", F_ENUM, 0, 8, 0, N_PD_WAVE2, 0},
        {"DCW", F_PCT, 0, 127, 60, 0, 0},
        {"ENV", F_PCT, 0, 127, 64, 0, 0},
        {"DTN", F_INT, 0, 127, 0, 0, "ct"},
        {"LINE", F_ENUM, 0, 2, 0, N_CZ_LINE, 0},      /* (0.6: NOISE) */
        {"SUB", F_PCT, 0, 127, 0, 0, 0},
        {"FOLD", F_PCT, 0, 127, 0, 0, 0},
    },
    .presets = PHASE_PRESETS,
    .npresets = NELEM(PHASE_PRESETS),
    .note_on = cz_note_on,
    .render = cz_render,
    .amp = cz_amp,
    .mem = sizeof(cz_part_t),
    .keep = 0xF3,                /* a retrigger goes on from the envelopes' levels, FOLD's blocker, the last DCW and
                                  * waves (s[2], s[3]: cz_note_on) */
    .knob = {P_E2, P_E3, P_E4, P_REL},
};
#else
#define CZ_HAS_TONE(e, p) 0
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

/* s[4] at FOLD 0: the last block had no fold (phase_render: a FOLD going on or off crossfades a block) */
#define PD_UNFOLDED (-2147483647 - 1)

static void phase_note_on(track_t *t, voice_t *v)
{
    v->ph[1] = 0;
    v->ph[2] = 0;
    v->s[0] = 0;                 /* WAVE / WAVE2 toggle, line 1 */
    v->s[1] = 0;                 /* line 2 */
    v->s[4] = t->p[P_E7] > 0 ? 0 : PD_UNFOLDED;   /* FOLD's DC blocker (only FOLD > 0 reads them; kept on a */
    v->s[5] = 0;                                   /* retrigger: .keep) */
    v->s[6] = 163;               /* FOLD's last gain (phase_xfade): FOLD 1's, PD_FOLD_G0, until a folded block */
    v->s[7] = 0;                 /* (Yei 0.4) the waves / lines last rendered (pd_sig): none yet */
}

/* FOLD's gain (Q8) for a block: 0.64x at FOLD 1 (sin(pi/2 x) then has a small-signal gain of 1: a soft saturation),
 * ~8x at 127; the part above 0.64x scaled by A4 / the note's pitch above A4 (PD_FOLD_REF: 440 Hz at 44.1 kHz) */
#define PD_FOLD_G0 163u
#define PD_FOLD_REF 42852281u
static inline uint32_t pd_fold_gain(uint32_t fold, uint32_t inc)
{
    uint32_t ext = fold * ((2048u - PD_FOLD_G0) << 4) / 127u;          /* Q12, <= 30160 */
    if (inc > PD_FOLD_REF)
        ext = ext * (PD_FOLD_REF >> 12) / (inc >> 12);              /* < 2^32 */
    return PD_FOLD_G0 + (ext >> 4);
}

/* the loop: fg 0 (a constant: phase_render's loop, the code as it always was), fg > 0 the fold gain (phase_render_f's
 * own copy: the loop without FOLD gains nothing) */
/* the waves and lines a voice plays (WAVE, WAVE2, LINE 2 on, RING), 1 + ..: a change of it, a sounding voice's, is
 * crossfaded over a block (Yei 0.4, QA A-02 / A-04: the wave pads, RING and DETUNE crossing 0 clicked) */
#define YEI_SWG 512                    /* (Yei 0.5) Q8 a block: a switched value's glide in the engine */
static inline int32_t pd_sig(const int16_t *p)
{
    return 1 + (p[P_E0] & 7) + ((p[P_E1] & 15) << 3) + ((p[P_E5] != 0) << 7) + ((p[P_E4] != 0 || p[P_E5]) << 8);
}
static inline __attribute__((always_inline)) void phase_loop_s(track_t *t, voice_t *v, int32_t *out, uint32_t n,
                                                              const vmod_t *m, uint32_t fg, int32_t sg)
{
    const int16_t *p = t->p;
    uint32_t w1 = (uint32_t)p[P_E0] & 7u, w2 = (uint32_t)p[P_E1], i;
    int32_t depth = (p[P_E2] << 8) + m->cutoff + mulq15(m->envq15, p[P_E3] * 256);
    uint32_t dcw, inc = m->inc, inc2;
    int32_t det = p[P_E4], line2 = det != 0 || p[P_E5], ring = p[P_E5], sub = p[P_E6] * 200;
    if (sg) {                                                /* (another sig's waves and lines: the crossfade's old) */
        sg--;
        w1 = (uint32_t)sg & 7u;
        w2 = ((uint32_t)sg >> 3) & 15u;
        ring = (sg >> 7) & 1;
        line2 = (sg >> 8) & 1;
    }
    int32_t d16 = det * 16 / 100, rem = det * 16 - d16 * 100;   /* (cents_inc(), written out: the host
                                                                 * compiler makes the loop slower with it) */
    uint32_t ph0 = v->ph[0], ph1 = v->ph[1], ph2 = v->ph[2];
    int32_t tg0 = v->s[0], tg1 = v->s[1];                    /* WAVE / WAVE2 toggles */
    int32_t fx1 = fg ? v->s[4] : 0, fhp = fg ? v->s[5] : 0;  /* FOLD's DC blocker: the last fold, its output */    pd_t b1, b2;
    depth = clamp(depth + (m->shape - (64 << 8)), 0, 127 << 8);
    dcw = (uint32_t)depth * 65535u / (127u << 8);
    dcw = (dcw * 56000u) >> 16;                              /* the classic range of the bend */
    inc2 = pitch_inc(clamp(m->pitch16 + d16, 0, 2047));
    inc2 += (uint32_t)((int32_t)(inc2 >> 12) * (rem * 2367 / 16000));
    pd_setup(&b1, w1, dcw);
    pd_setup(&b2, w2 ? w2 - 1u : w1, dcw);                   /* WAVE2 (every other cycle) */
    for (i = 0; i < n; i++) {
        uint32_t old = ph0;
        int32_t s;
        s = pd_wave(tg0 ? &b2 : &b1, ph0 >> 16);
        ph0 += inc;
        if (ph0 < old)
            tg0 ^= 1;
        if (line2) {
            uint32_t old2 = ph1;
            int32_t s2 = pd_wave(tg1 ? &b2 : &b1, ph1 >> 16);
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
        out[i] += voice_amp(s, m, i) << 1;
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
#define phase_loop(t, v, out, n, m, fg) phase_loop_s(t, v, out, n, m, fg, 0)
static __attribute__((noinline)) void phase_render_f(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    phase_loop(t, v, out, n, m, pd_fold_gain((uint32_t)t->p[P_E7], m->inc));
}

/* FOLD going on or off (a knob, LFO / MOD, automation): FOLD 0 has no DC blocker (the sound as before 1.5.5) and the
 * fold's output has none of the wave's DC, so the switch would step (up to half full scale on PLS / RING). That block
 * is rendered both ways and crossfaded, unfolded -> folded or back (going off: at the last FOLD's gain); going on, the
 * blocker starts afresh as on a note-on (its state from the last FOLD long gone). Once per switch: not the loop's cost */
static int32_t pd_xa[CTL], pd_xb[CTL];
static __attribute__((noinline)) void phase_xfade(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m,
                                                  uint32_t on)
{
    uint32_t ph0 = v->ph[0], ph1 = v->ph[1], ph2 = v->ph[2], i;
    int32_t tg0 = v->s[0], tg1 = v->s[1], k;
    if (n > CTL)
        n = CTL;
    for (i = 0; i < n; i++)
        pd_xa[i] = pd_xb[i] = 0;
    phase_loop(t, v, pd_xa, n, m, 0);                               /* unfolded; then from the same phases: */
    v->ph[0] = ph0;
    v->ph[1] = ph1;
    v->ph[2] = ph2;
    v->s[0] = tg0;
    v->s[1] = tg1;
    if (on) {
        v->s[4] = v->s[5] = 0;
        phase_render_f(t, v, pd_xb, n, m);
    } else {
        phase_loop(t, v, pd_xb, n, m, (uint32_t)v->s[6]);          /* (s[6]: set with the last folded block) */
        v->s[4] = PD_UNFOLDED;
    }
    for (i = 0; i < n; i++) {
        k = (int32_t)(on ? i + 1u : n - 1u - i);                    /* the folded one's share, of n */
        out[i] += pd_xa[i] + (pd_xb[i] - pd_xa[i]) * k / (int32_t)n;
    }
}


static void phase_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    if (t->p[P_E7] > 0) {
        if (v->s[4] == PD_UNFOLDED)
            phase_xfade(t, v, out, n, m, 1);
        else
            phase_render_f(t, v, out, n, m);
    } else if (v->s[4] != PD_UNFOLDED) {
        phase_xfade(t, v, out, n, m, 0);
    } else {
        phase_loop(t, v, out, n, m, 0);
    }
}

static const preset_t PHASE_PRESETS[] = {
    /* name, {WAVE, WAVE2, DCW, ENV, DTN, LINE, SUB, FOLD}, {A D S R}, fenv, mono */
    {"BRASS", {0, 0, 30, 90, 0, 0, 0, 0}, {8, 70, 90, 40}, 0, 0, FX(0, 20, 20, 40), PAT(6)},
    {"ORGAN", {3, 0, 40, 0, 0, 0, 0, 0}, {0, 127, 127, 30}, 0, 0, FX(0, 40, 0, 30), PAT(6)},
    {"STRING", {0, 4, 50, 40, 12, 0, 0, 0}, {40, 90, 100, 70}, 0, 0, FX(0, 50, 20, 60), PAT(5)},
    {"RESO", {5, 0, 60, 60, 0, 0, 0, 0}, {0, 70, 30, 60}, 0, 0, FX(0, 0, 40, 40), PAT(1)},
    {"BELL", {6, 0, 80, 50, 0, 0, 0, 0}, {0, 95, 0, 90}, 0, 0, FX(0, 0, 30, 70), PAT(7)},
    {"WIRE", {4, 7, 70, 40, 7, 0, 0, 0}, {10, 80, 80, 60}, 0, 0, FX(15, 30, 30, 40), PAT(4)},
};

static const engine_t ENG_PHASE = {
    .name = "PHASE",
    .page_title = {"PHS", "LINE"},
    .edit = {
        {"WAVE", F_ENUM, 0, 7, 0, N_PD_WAVE, 0},
        {"WAVE2", F_ENUM, 0, 8, 0, N_PD_WAVE2, 0},
        {"DCW", F_PCT, 0, 127, 60, 0, 0},
        {"ENV", F_PCT, 0, 127, 64, 0, 0},
        {"DTN", F_INT, 0, 127, 0, 0, "ct"},
        {"LINE", F_ENUM, 0, 1, 0, N_PD_LINE, 0},
        {"SUB", F_PCT, 0, 127, 0, 0, 0},
        {"FOLD", F_PCT, 0, 127, 0, 0, 0},       /* 1.5.5 (#104): 0 = off, the sound as before */
    },
    .presets = PHASE_PRESETS,
    .npresets = NELEM(PHASE_PRESETS),
    .note_on = phase_note_on,
    .render = phase_render,
    .keep = FELUCCA_JUNO ? 0xB3 : 0x30,   /* FOLD's DC blocker (1.5.5): a retrigger does not restart it; Yei 0.4 (QA
                                  * A-03): nor the WAVE2 toggles (a cycle's wave swapped mid-way) and the last sig */
    .knob = {P_E2, P_E3, P_E4, P_REL},
};
#endif
