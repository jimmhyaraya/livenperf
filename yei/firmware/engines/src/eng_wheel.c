/* SPDX-License-Identifier: GPL-3.0-only AND MIT
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments (the WHEEL engine: MIT, notice below kept)
 * Copyright (C) 2026 Jimmhy Araya (COMBO additions, LIVEnPERF Yei Edition: GPL-3.0-only)
 *
 * The file as Felucca-Engines published it is under the MIT licence (firmware/engines/LICENSE,
 * LICENSES/MIT-Felucca-Engines.txt): "Permission is hereby granted, free of charge, ..." That notice still covers
 * the original WHEEL code here. The COMBO registrations, WT_COMBO tone, COMBO presets and WHEEL_X added in the
 * Yei Edition are GPL-3.0-only, so this file as a whole is distributed under GPL-3.0-only. Provenance:
 * yei/UPSTREAM-YEI.txt. */
/* WHEEL: a tonewheel-style additive organ. Felucca's own design.
 *
 * Partials: nine sines per voice at the classic drawbar footages, 16' 5 1/3' 8' 4' 2 2/3' 2'
 * 1 3/5' 1 1/3' 1' (0.5, 1.5, 1, 2, 3, 4, 5, 6, 8 times the note), each with a level 0..8
 * (about 3 dB a step). One shared sine table (plain lookup), one free-running integer phase
 * per partial: a note starts wherever its wheels are, as on the real generators. A partial
 * above ~6 kHz folds back an octave (as the top of a tonewheel set does), so nothing aliases.
 * Partials at level 0 are skipped (their phase still runs).
 *
 * Registration: 8 knobs cannot hold 9 drawbars, so REG picks one of 16 drawbar settings
 * (DRW_REG: our list of common registrations) and SUB / BODY / TOP add -8..+8 to its sub
 * bars (16', 5 1/3'), its body (8', 4') and its upper bars (2 2/3' .. 1'). The louder the
 * registration, the less each bar gets (a soft normalisation: full bars are louder than one
 * bar, but they do not stack up to clipping).
 *
 * PERC: a decaying partial on the 2nd (4') or 3rd (2 2/3') harmonic, normal or soft, fast
 * or slow. Single trigger: it only strikes on a note that starts while no other key of the
 * part is held (legato playing gets none). With PERC on the 1' bar is silent and, at normal
 * level, the bars drop by ~3 dB, as on the real circuit.
 * CLICK: a short burst of high-passed noise at the key contact (half as loud at the release).
 * DRIVE: a per-voice soft overdrive (tanh); for chord growl add the track's DIST.
 * ROTR: a cheap rotary speaker effect: two rotors (a low one and a high one, split by partial
 * frequency at ~800 Hz) that spin SLOW or FAST and ramp between the speeds (the high rotor in
 * ~1 s, the low one in ~4 s); each gives its partials an amplitude and a pitch (Doppler)
 * modulation whose depth follows its speed. All of it is folded into the per-block partial
 * gains and increments: no delay line, no per-sample cost. OFF fades it out and stops them.
 *
 * Envelope: an organ gate (the presets set A 0, S 127, a short R); the track ADSR still applies.
 * Cost: per sample and partial one table lookup and a multiply-add (a gain ramp only for the
 * partials whose gain moved: percussion, rotary, knobs); the bar levels, the rotor and the
 * percussion run once per block. State: the per-track rotor and bar gains (drw_trk) and the
 * per-voice phases / gains (drw_vc) live here, indexed by part and voice; voice_t is unused.
 *
 * Yei Edition (LIVEnPERF Yei Edition, 2026-12-18): this engine is J-FISA there. The COMBO registrations below
 * (REG 16..23, DRW_NREG / DRW_COMBO / DRW_CMB_LIM, drw_trk_t.combo, the WT_COMBO tone in wheel_render) were
 * written in LIVEnPERF (its eng_drawbar.c, which descends from this file; branch v20-sounds, "after 1.2.3",
 * Jimmhy Araya, 2026-12-13) and are GPL-3.0-only, as wt_combo.h; the COMBO presets and WHEEL_X are Yei Edition's.
 * The rest of the file is Felucca-Engines' (MIT) as it was. Provenance: yei/UPSTREAM-YEI.txt.
 *
 * COMBO (LIVEnPERF after 1.2.3, Jim 2026-12-13): REG 16..23 are the transistor combo organ's registrations (the
 * 60s' portable organs: garage, ska, surf, psych). The same nine footages, each a soft square of 7 harmonics
 * (wt_combo.h WT_COMBO) instead of a sine, below ~3 kHz (above it the sine: nothing aliases); its vibrato is the
 * track's LFO > PITCH (the presets set it). PERC, CLICK, DRIVE and ROTR work as on the wheels. */
#define DRW_NP 9                 /* partials */
#define DRW_FOLD 584366000u      /* ~6 kHz as a phase increment: partials above fold down an octave */
#define DRW_XOVER 77915000u      /* ~800 Hz: below the low rotor, above the high rotor */
#define DRW_NREG 24u             /* (LIVEnPERF after 1.2.3) 16 wheel registrations, then 8 COMBO ones */
#define DRW_COMBO 16u
#define DRW_CMB_LIM 292183000u   /* ~3 kHz: a COMBO partial above it is a sine (WT_COMBO's 7th harmonic < Nyquist) */
#include "wt_combo.h"            /* (LIVEnPERF, GPL-3.0-only) */

/* drawbar level 0..8 -> Q15, 3 dB a step */
static const uint16_t DRW_LV[9] = {0, 2920, 4125, 5827, 8231, 11627, 16423, 23198, 32767};

/* the 16 registrations (and COMBO's 8), one digit per bar: 16' 5 1/3' 8' 4' 2 2/3' 2' 1 3/5' 1 1/3' 1' */
static const char *const N_DRW_REG[] = {"FLUTE", "MELLO", "HOLLW", "SMOOT", "3BAR", "BLUES", "GOSPL", "ROCK",
                                        "TOPS", "CLARI", "REED", "STRNG", "CHAPL", "BRITE", "BASS", "FULL",
                                        "C-FLT", "C-248", "C-STR", "C-RED", "C-FUL", "C-BAS", "C-MIX", "C-SFT"};
static const char DRW_REG[DRW_NREG][DRW_NP + 1] = {
    "008000000", /* FLUTE  one soft flute */
    "008400000", /* MELLO  flute and octave */
    "800800000", /* HOLLW  sub and octave, hollow */
    "838000000", /* SMOOT  smooth comping */
    "888000000", /* 3BAR   the first three bars out */
    "888800000", /* BLUES  three bars and the octave */
    "888600006", /* GOSPL  body with a little shimmer */
    "888000888", /* ROCK   body and the top three */
    "800000888", /* TOPS   sub and the top only */
    "008080800", /* CLARI  odd harmonics, reedy-hollow */
    "008765432", /* REED   a falling slope, brassy */
    "006876540", /* STRNG  bright and thin */
    "004432000", /* CHAPL  soft, churchy */
    "008888000", /* BRITE  even bars, bright */
    "858000000", /* BASS   for the left hand */
    "888888888", /* FULL   everything */
    "008000000", /* C-FLT  COMBO (LIVEnPERF after 1.2.3): one 8' tab */
    "008808000", /* C-248  8' 4' 2' */
    "008606060", /* C-STR  thin and bright */
    "008080800", /* C-RED  odd footages, reedy */
    "808888888", /* C-FUL  all but the fifth below */
    "808000000", /* C-BAS  16' and 8', the bass keys */
    "008000888", /* C-MIX  8' and the mixture */
    "006400000", /* C-SFT  soft */
};
static const char *const N_DRW_PERC[] = {"OFF", "2ND", "3RD", "2SOFT", "3SOFT", "2SLOW", "3SLOW"};
static const char *const N_DRW_ROTR[] = {"OFF", "SLOW", "FAST"};

/* partial frequency / note frequency, as a shift-and-add of the note's increment; FOLD_LIM:
 * the note increment above which the partial would pass DRW_FOLD */
static const uint32_t DRW_FOLD_LIM[DRW_NP] = {
    DRW_FOLD * 2u, DRW_FOLD / 3u * 2u, DRW_FOLD, DRW_FOLD / 2u, DRW_FOLD / 3u, DRW_FOLD / 4u, DRW_FOLD / 5u,
    DRW_FOLD / 6u, DRW_FOLD / 8u,
};
static inline uint32_t drw_ratio(uint32_t k, uint32_t x)
{
    switch (k) {
    case 0: return x >> 1;
    case 1: return x + (x >> 1);
    case 2: return x;
    case 3: return x << 1;
    case 4: return x * 3u;
    case 5: return x << 2;
    case 6: return x * 5u;
    case 7: return x * 6u;
    default: return x << 3;
    }
}

/* rotor speeds as phase increments per block (CTL samples): Hz * CTL / FS * 2^32 */
#define DRW_HZ(h) ((int32_t)((h) * 3116457.0))
static const int32_t DRW_ROT_SPD[2][3] = {
    {0, DRW_HZ(0.8), DRW_HZ(6.7)},   /* high rotor: OFF (stops), SLOW, FAST */
    {0, DRW_HZ(0.7), DRW_HZ(5.8)},   /* low rotor */
};

typedef struct {                 /* per part, once per block (wheel_block) */
    int32_t g[DRW_NP];           /* bar gains, Q15, normalised */
    int32_t pk, plev;            /* percussion: partial (DRW_NP = off), level Q15 */
    uint32_t pdec;               /* its decay per block, Q16 */
    int32_t clk;                 /* click level Q15 */
    int32_t dg0, dc0;            /* dg and dcomp at this block's start: DRIVE turned is a ramp */
    int32_t dg, dcomp;           /* drive gain, Q8; output compensation, Q8 (0 = no drive) */
    int32_t dw, ddw;             /* (Yei 0.6, QA Y06-04) the drive's share, 0 .. 256, at this block's start; its step */
    uint32_t rph[2];             /* rotor phases (0 high, 1 low) */
    int32_t rsp[2];              /* rotor speeds (phase increment per block) */
    int32_t rwet[2];             /* rotary amount, Q15, per rotor (0.6.3: out as the rotor stops) */
    uint8_t brk, fresh;          /* a rotary switched off: its rotors slow down heard; blocks since another preset */
    uint16_t pre;                /* the preset last seen */
    int32_t am[2];               /* this block's amplitude, Q15, per rotor */
    int32_t fm[2];               /* this block's pitch offset, Q16 of the increment, per rotor */
    int32_t combo;               /* (LIVEnPERF after 1.2.3) a COMBO registration: WT_COMBO below DRW_CMB_LIM */
    int32_t law, pcap;           /* (Yei 0.6.5, J-B3) TONE_LAW: one generator; the percussion's capacitor, Q30 */
    uint16_t rob[92];            /* (TONE_LAW) a tone's gain by the keys that share it, Q15 (tone_rob) */
} drw_trk_t;

typedef struct {                 /* per voice */
    uint32_t ph[DRW_NP];
    int32_t gp[DRW_NP];          /* each partial's gain at the end of the last block (the ramp start) */
    int32_t perc;                /* percussion envelope, Q15 */
    int32_t clk;                 /* click envelope, Q15 */
    int32_t nz, hp;              /* click noise state, its high-pass state */
    uint8_t gate, init;
    uint8_t key, join;           /* (TONE_LAW) map's note + 1; 2, 1: another key on a sounding voice (tone_join) */
    uint8_t map[DRW_NP];         /* (TONE_LAW) each bar: the bar that plays its tone | its octave + 8 << 4 (tone_map) */
} drw_vc_t;

static drw_trk_t drw_t[NPART];
static drw_vc_t drw_v[NPART][NVOICE];

static uint32_t drw_part(const track_t *t) { return (uint32_t)(t - trk) % NPART; }
#if FELUCCA_JUNO
/* Yei Edition 0.5 (JJ: "the rotary widens the stereo"): the rotors as a pan, the high rotor (the horn) most of it, the
 * low one under it, so the sound turns between left and right as a Leslie's two mics hear it; its depth follows the
 * rotors' amount (rwet: in and out with them). Q15 at this block's start (*p0, the last block's end) and end (*p1);
 * 0 back: no rotary, mono as before (fx.c mix_part) */
#define DRW_PAN_DEPTH 18000            /* +-55 %: L / R gains 1 +- p */
static int32_t drw_pan_last[NPART];
static int wheel_rot_pan(const track_t *t, int32_t *p0, int32_t *p1)
{
    const drw_trk_t *T = &drw_t[drw_part(t)];
    int on = T->rwet[0] > 64 || T->rwet[1] > 64;
    int32_t s = (mulq15(sine_i(T->rph[0]), T->rwet[0]) * 3 + mulq15(sine_i(T->rph[1] + 0x40000000u), T->rwet[1])) >> 2, p;
    p = on ? mulq15(s, DRW_PAN_DEPTH) : 0;
    *p0 = drw_pan_last[drw_part(t)];
    *p1 = p;
    drw_pan_last[drw_part(t)] = p;
    return on || *p0 != 0;                              /* (rwet eases out and stops under 32) */
}
#endif

#if FELUCCA_JUNO
/* ---- Yei Edition 0.6.5 (GPL-3.0-only): J-B3's sounds marked TONE_LAW, by the original's service manual. One generator of
 * 91 tones (1 = MIDI 24 .. 91 = MIDI 114) for every key:
 *   - a bar plays the tempered tone nearest its harmonic (the fifths 2 cents flat, 1 3/5' 14 sharp), and past tone 91 the
 *     one an octave down, by the KEY: a bend or a vibrato no longer throws a bar an octave
 *   - the 16' bar's lowest octave (MIDI 36..47) repeats the octave above. Under it (BASS) the pedals' tones: 1..12 are
 *     complex, odd harmonics (WT_COMBO)
 *   - a tone is one wheel, whoever plays it: two bars of a key on one tone sound once, as loud as both (and cost one
 *     partial), and a key takes the phase of the tones the others already sound: octaves add up the same every time
 *   - keys on one tone load its pickup: the tone grows as the root of the sum of their squares, not as their sum, so a big
 *     chord is as loud beside the other synths as before 0.6.5 (up to 5 dB over it if they just add up; the manual gives
 *     no value). One key is not touched
 *   - the percussion is one envelope for all keys (wheel_block): every note of a rolled chord has it. A capacitor empties
 *     from the first key (0.38 s fast, 1.55 s slow; the tube's gain taken as its voltage squared) and fills again only with
 *     all keys up (34 ms); FAST 3.5 dB over SLOW */
#define TONE_LAW P_FM2_ATK       /* 0: a sound saved before 0.6.5 (sample by sample as it was); 1: the above */
#define DRW_LAW(t) ((t)->engine == ENGI_TONE && (t)->p[TONE_LAW])
#define TONE_CAP (1 << 30)
static const int8_t TONE_OCT[DRW_NP] = {-1, 0, 0, 1, 1, 2, 2, 2, 3};      /* a bar's tone over the 8' one: octaves */
static const uint8_t TONE_SEM[DRW_NP] = {0, 7, 0, 0, 7, 0, 4, 7, 0};      /* .. and semitones */
static const uint8_t TONE_DN[DRW_NP] = {0, 1, 0, 2, 1, 3, 6, 4, 5};       /* the bar an octave under it (none: itself) */
#define TONE_TO(m, k) ((m)[k] & 15u)
#define TONE_O(m, k) ((int32_t)((m)[k] >> 4) - 8)
#define TONE_F(note, m, k) ((int32_t)(note) - 23 + 12 * TONE_O(m, k) + TONE_SEM[k])   /* the tone, 1 .. 91 */
static void tone_map(drw_vc_t *V, uint32_t note)
{
    uint32_t k, j;
    int32_t f, o;
    V->key = (uint8_t)(note + 1u);
    for (k = 0; k < DRW_NP; k++) {
        o = TONE_OCT[k], j = k;
        f = (int32_t)note - 23 + 12 * o + TONE_SEM[k];
        if (!k && f < 13)
            f += 12, o++, j = 2;
        for (; f < 1; f += 12)
            o++;
        for (; f > 91; f -= 12)
            o--, j = TONE_DN[j];
        V->map[k] = (uint8_t)(j | (uint32_t)(o + 8) << 4);
    }
}
/* v's phases from the voices that sound the same tones (between two blocks: all at the same instant) */
static void tone_join(const track_t *t, const voice_t *v, drw_vc_t *V)
{
    const drw_vc_t *W = drw_v[drw_part(t)];
    uint8_t at[92] = {0};
    uint32_t i, k, f;
    for (k = 0; k < DRW_NP; k++)
        if (TONE_TO(V->map, k) == k)
            at[TONE_F(v->note, V->map, k)] = (uint8_t)(k + 1u);
    for (i = 0; i < NVOICE; i++, W++) {
        uint32_t n = t->v[i].note;
        if (W == V || !t->v[i].active || W->join || t->v[i].fine != v->fine || W->key != n + 1u)   /* (UNISON: detuned) */
            continue;
        for (k = 0; k < DRW_NP; k++) {
            f = (uint32_t)TONE_F(n, W->map, k);
            if (TONE_TO(W->map, k) == k && at[f]) {
                V->ph[at[f] - 1u] = W->ph[k];
                at[f] = 0;
            }
        }
    }
    for (k = 0; k < DRW_NP; k++)
        V->ph[k] = V->ph[TONE_TO(V->map, k)];
}
static uint32_t trk_vmode(const track_t *t);            /* voice.c */
/* each tone's gain for the keys that sound it now: sqrt(sum a^2) / sum a, by their envelopes (it moves with them) */
static void tone_rob(const track_t *t, drw_trk_t *T)
{
    static const uint16_t RT[18] = {0, 8192, 11585, 14189, 16384, 18318, 20066, 21674, 23170, 24576, 25905, 27170, 28378, 29537,
                                    30652, 31727, 32767, 32767};     /* sqrt(i / 16), Q15 */
    uint16_t sum[92] = {0};
    uint32_t sq[92] = {0}, i, k, f;
    const drw_vc_t *V = drw_v[drw_part(t)];
    for (f = 0; f < 92u; f++)
        T->rob[f] = 32767;
    if (trk_vmode(t) == V_UNISON)                       /* (detuned: no tone in common) */
        return;
    for (i = 0; i < NVOICE; i++, V++) {
        const voice_t *v = &t->v[i];
        uint32_t e = (uint32_t)clamp(v->env_out, 0, 32767) >> 7;
        int32_t g[DRW_NP] = {0};
        if (!v->active || !e || V->join || V->key != v->note + 1u)
            continue;
        for (k = 0; k < DRW_NP; k++)
            g[TONE_TO(V->map, k)] += T->g[k];
        for (k = 0; k < DRW_NP; k++)
            if (g[k]) {
                uint32_t a = ((uint32_t)g[k] >> 4) * e >> 8;   /* <= 4200: 8 of them squared fit */
                f = (uint32_t)TONE_F(v->note, V->map, k);
                sum[f] = (uint16_t)(sum[f] + a), sq[f] += a * a;
            }
    }
    for (f = 1; f < 92u; f++) {
        uint32_t q = (uint32_t)sum[f] * sum[f];
        if (sq[f] < q && q > 4096u) {                   /* (two keys or more) */
            q = sq[f] / (q >> 8);                       /* Q8, 1/8 .. 1 */
            k = q >> 4 > 16u ? 16u : q >> 4;
            T->rob[f] = (uint16_t)(RT[k] + (((RT[k + 1u] - RT[k]) * (int32_t)(q & 15u)) >> 4));
        }
    }
}
#else
#define DRW_LAW(t) 0
#endif

/* the bar level 0..8 of partial k: the registration plus SUB / BODY / TOP */
static int32_t drw_level(const int16_t *p, uint32_t k)
{
    int32_t d = DRW_REG[(uint32_t)p[P_E0] % DRW_NREG][k] - '0';   /* (LIVEnPERF after 1.2.3: 24) */
    d += k < 2u ? p[P_E1] : k < 4u ? p[P_E2] : p[P_E3];
    return clamp(d, 0, 8);
}

/* once per block, before the voices: bar gains, percussion, click, drive, the rotors */
static void wheel_block(track_t *t)
{
    drw_trk_t *T = &drw_t[drw_part(t)];
    const int16_t *p = t->p;
    uint32_t k, perc = (uint32_t)p[P_E4] % 7u, rot = (uint32_t)p[P_E7] % 3u;
    int32_t s = 0, lv[DRW_NP];
    uint32_t norm;
    for (k = 0; k < DRW_NP; k++) {
        lv[k] = perc && k == DRW_NP - 1u ? 0 : DRW_LV[drw_level(p, k)];   /* PERC on: the 1' bar is off */
        s += lv[k];
    }
    /* sum of the gains = 2.4 s / (s + 1.5) (s in units of a full bar): one bar 0.96, three 1.6,
     * all nine 2.06 */
    norm = (uint32_t)(2u * 39322u * 32768u) / (uint32_t)(s + 49152);
    if (perc == 1u || perc == 2u || perc == 5u || perc == 6u)
        norm = (norm * 23170u) >> 15;                   /* normal percussion: the bars -3 dB */
    for (k = 0; k < DRW_NP; k++)
        T->g[k] = (int32_t)(((uint32_t)lv[k] * norm) >> 15);
    T->combo = (uint32_t)p[P_E0] % DRW_NREG >= DRW_COMBO;
    T->pk = perc ? (int32_t)(3u + ((perc - 1u) & 1u)) : DRW_NP;   /* 2ND: 4', 3RD: 2 2/3' */
    T->plev = perc == 3u || perc == 4u ? 12000 : 24000;
    T->pdec = perc >= 5u ? 65457u : 65219u;             /* tau 0.6 s / 0.15 s */
    T->law = DRW_LAW(t);
#if FELUCCA_JUNO
    if (T->law) {
        int32_t held = 0;
        for (k = 0; k < NVOICE; k++) {
            const voice_t *v = &t->v[k];
            drw_vc_t *V = &drw_v[drw_part(t)][k];
            held |= v->active && v->gate && v->stage != 4u;
            if (V->join == 1u)
                tone_join(t, v, V), V->join = 0;
        }
        if (perc >= 5u)
            T->plev = 16040;                            /* SLOW: -3.5 dB */
        if (held)
            T->pcap -= ((T->pcap >> 10) * (perc >= 5u ? 491 : 2000)) >> 10;
        else
            T->pcap += ((TONE_CAP - T->pcap) >> 15) * 692;
        k = perc >= 5u ? 65475u : 65411u;               /* (a key let go: its own share goes on down) */
        T->pdec = (k * k) >> 16;
        tone_rob(t, T);
    }
#endif
    T->clk = p[P_E5] * 180;
    T->dg0 = T->dg, T->dc0 = T->dcomp;
    if (p[P_E6]) {                                      /* y = 6 / (2 + g) tanh(g x / 2) */
        T->dg = 256 + p[P_E6] * 6;                      /* 1 .. 4 */
        T->dcomp = (6 * 256 * 256) / (512 + T->dg);
    }
    if (!T->dw && !T->ddw)
        T->dg0 = T->dg, T->dc0 = T->dcomp;               /* (it was off: at once, its share comes in) */
    T->dw = clamp(T->dw + T->ddw, 0, 256);              /* switched on a sounding note: in or out in ~6 ms */
    T->ddw = clamp((p[P_E6] ? 256 : 0) - T->dw, -32, 32);
    for (k = 0; k < NVOICE && !(t->v[k].active && t->v[k].env_out); k++) {}
    if (k == NVOICE)                                    /* (nothing sounds: at once) */
        T->dw = p[P_E6] ? 256 : 0, T->ddw = 0, T->dg0 = T->dg, T->dc0 = T->dcomp;
    /* rotors: each speed eases to its target (high rotor tau ~0.37 s, low ~1.5 s) */
    for (k = 0; k < 2u; k++) {
        int32_t sp, c, sn, dep;
        T->rsp[k] += (DRW_ROT_SPD[k][rot] - T->rsp[k]) >> (k ? 11 : 9);
        sp = T->rsp[k];
        T->rph[k] += (uint32_t)sp;
        sn = sine_i(T->rph[k]);
        c = sine_i(T->rph[k] + 0x40000000u);
        dep = k ? 7000 : 13000;                         /* AM depth: low rotor 21 %, high 40 % */
        T->am[k] = 32767 - mulq15(dep, (32767 - c) >> 1);
        T->fm[k] = (sn * (sp >> (k ? 17 : 16))) >> 15;  /* Doppler: +-0.5 % fast (high), +-0.2 % (low) */
    }
    /* 0.6.3 (Jaime: from FAST to OFF it was cut dead): switched off, the rotors are heard slowing down, each at its own
     * pace (above); once slower than SLOW a rotor's share goes out with its speed: from FAST the high one is gone in
     * ~2 s, the low one in ~6. Another preset with no rotary: out in ~25 ms, as before */
    k = t->preset | (uint32_t)t->user << 8;
    if (T->pre != (uint16_t)k)
        T->pre = (uint16_t)k, T->fresh = 64;
    if (rot)
        T->brk = 1;
    else if (T->fresh)
        T->brk = 0;
    T->fresh -= T->fresh != 0;
    for (k = 0; k < 2u; k++) {
        int32_t slow = DRW_ROT_SPD[k][1], w = rot ? 32767 : 0;
        if (!rot && T->brk)
            w = T->rsp[k] >= slow ? 32767 : (T->rsp[k] >> 6) * 32767 / (slow >> 6);
        T->rwet[k] += (w - T->rwet[k]) >> 5;            /* ~25 ms */
        T->am[k] = 32767 - mulq15(T->rwet[k], 32767 - T->am[k]);
        T->fm[k] = mulq15(T->fm[k], T->rwet[k]);
    }
}

static void wheel_note_on(track_t *t, voice_t *v)
{
    uint32_t vi = (uint32_t)(v - t->v) % NVOICE, k, held = 0;
    drw_vc_t *V = &drw_v[drw_part(t)][vi];
    for (k = 0; k < NVOICE; k++)                        /* single trigger: another key of the part held? */
        if (&t->v[k] != v && t->v[k].active && t->v[k].gate && t->v[k].stage != 4u)
            held = 1;
    if (!V->init) {                                     /* the wheels: spread start phases, then free running */
        for (k = 0; k < DRW_NP; k++)
            V->ph[k] = (k * 0x9E3779B9u) ^ (vi * 0x7F4A7C15u);
        V->nz = 0x13579BDF + (int32_t)vi;
        V->init = 1;
    }
#if FELUCCA_JUNO
    if (DRW_LAW(t)) {
        uint32_t other = 0;
        for (k = 0; k < NVOICE; k++)
            other |= &t->v[k] != v && t->v[k].active;
        if (other && V->key != v->note + 1u && (v->env || v->env_out))
            V->join = 2;                                /* sounding: down over a block, the phases, up over the next */
        tone_map(V, v->note);
        if (!v->env && !v->env_out)
            tone_join(t, v, V), V->join = 0;
        held = 1;                                       /* (its percussion: the part's, wheel_render) */
    }
#endif
    V->perc = held ? 0 : 32767;
    V->clk = 32767;
    V->hp = 0;
    V->gate = v->env || v->env_out ? 2 : 1;             /* 2: a voice still sounding (its click fades in, below) */
}

static void wheel_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const drw_trk_t *T = &drw_t[drw_part(t)];
    drw_vc_t *V = &drw_v[drw_part(t)][(uint32_t)(v - t->v) % NVOICE];
    int32_t acc[CTL], perc1, clk0, clk1;
    uint32_t i, k;
    if (n > CTL)
        n = CTL;
    for (i = 0; i < n; i++)
        acc[i] = 0;
    perc1 = (int32_t)(((uint32_t)V->perc * T->pdec) >> 16);
#if FELUCCA_JUNO
    int32_t g[DRW_NP];
    if (T->law) {
        if (v->gate)
            perc1 = mulq15(T->pcap >> 15, T->pcap >> 15);
        perc1 = clamp(perc1, 0, 32767);
        if (V->key != v->note + 1u)                     /* (LEGATO: no note-on) */
            tone_map(V, v->note);
        for (k = 0; k < DRW_NP; k++)
            g[k] = 0;
        for (k = 0; k < DRW_NP && !V->join; k++)
            g[TONE_TO(V->map, k)] += T->g[k] + ((int32_t)k == T->pk ? mulq15(T->plev, perc1) : 0);
        V->join = V->join == 2u;
    }
#endif
    for (k = 0; k < DRW_NP; k++) {
        uint32_t x = m->inc, inc, ph = V->ph[k];
        int32_t g1 = T->g[k], g0 = V->gp[k], r;
        const int16_t *tb;
#if FELUCCA_JUNO
        if (T->law) {
            static const uint32_t SEM[8] = {[4] = 1116352409u, [7] = 2140212599u};   /* 2^(n / 12) - 1, Q32 */
            int32_t o = TONE_O(V->map, k);
            x += (uint32_t)(((uint64_t)x * SEM[TONE_SEM[k]]) >> 32);
            inc = o < 0 ? x >> -o : x << o;
            g1 = g[k];
            if (g1)
                g1 = mulq15(g1, T->rob[TONE_F(v->note, V->map, k)]);
        } else
#endif
        {
            if ((int32_t)k == T->pk)
                g1 += mulq15(T->plev, perc1);
            while (x > DRW_FOLD_LIM[k])                 /* fold back above ~6 kHz */
                x >>= 1;
            inc = drw_ratio(k, x);
        }
        r = inc < DRW_XOVER;                            /* 1: the low rotor */
        tb = T->combo && inc < DRW_CMB_LIM ? WT_COMBO : SINE;   /* (LIVEnPERF after 1.2.3: COMBO) */
#if FELUCCA_JUNO
        if (T->law)
            tb = v->note < 36u && TONE_F(v->note, V->map, k) <= 12 ? WT_COMBO : SINE;     /* (the complex tones) */
#endif
        g1 = mulq15(g1, T->am[r]);
        inc += (uint32_t)((int32_t)(inc >> 16) * T->fm[r]);
        V->gp[k] = g1;
        if (!g0 && !g1) {
            V->ph[k] = ph + inc * n;
            continue;
        }
        if (g0 == g1) {
            for (i = 0; i < n; i++) {
                ph += inc;
                acc[i] += (tb[ph >> 22] * g1) >> 15;
            }
        } else {                                        /* gain ramp over the block (CTL = 32) */
            int32_t gq = g0 << 5, dg = g1 - g0;
            for (i = 0; i < n; i++) {
                ph += inc;
                gq += dg;
                acc[i] += (tb[ph >> 22] * (gq >> 5)) >> 15;
            }
        }
        V->ph[k] = ph;
    }
    V->perc = perc1;
    /* key click: high-passed noise, at the key contact and (half) at the release */
    if (V->gate && !v->gate) {
        V->gate = 0;
        if (v->stage != 4u)                             /* (given up, no key let go: no click) */
            V->clk = 16384;
    }
    clk0 = mulq15(V->clk, T->clk);
    if (clk0 > 16) {
        int32_t nst = V->nz, hp = V->hp, dc;
        V->clk = (V->clk * 3) >> 2;                     /* tau ~2.5 ms */
        clk1 = mulq15(V->clk, T->clk);
        if (V->gate == 2u)                              /* (as from silence, where the VCA opens over this block) */
            clk0 = 0;
        dc = clk1 - clk0;
        clk0 <<= 5;
        for (i = 0; i < n; i++) {
            int32_t z = (int32_t)(noise32(&nst) >> 17) - 16384, y = z - hp;
            hp += y >> 3;
            clk0 += dc;
            acc[i] += (y * (clk0 >> 5)) >> 15;
        }
        V->nz = nst;
        V->hp = hp;
    }
    V->gate = V->gate != 0;
    if (T->ddw) {                                       /* overdrive, coming in or going out */
        int32_t w = T->dw * 32;
        for (i = 0; i < n; i++) {
            int32_t dg = T->dg0 + (((T->dg - T->dg0) * (int32_t)(i + 1u)) >> 5), dcomp = T->dc0 + (((T->dcomp - T->dc0) * (int32_t)(i + 1u)) >> 5);
            int32_t y = (softclip((acc[i] * dg) >> 9) * dcomp) >> 8;
            w += T->ddw;                                /* (n = 32) */
            acc[i] += (int32_t)(((int64_t)(y - acc[i]) * w) >> 13);
        }
    } else if (T->dw && T->dg0 == T->dg) {              /* overdrive */
        int32_t dg = T->dg, dcomp = T->dcomp;
        for (i = 0; i < n; i++)
            acc[i] = (softclip((acc[i] * dg) >> 9) * dcomp) >> 8;
    } else if (T->dw) {                                 /* .. its knob moving */
        for (i = 0; i < n; i++) {
            int32_t dg = T->dg0 + (((T->dg - T->dg0) * (int32_t)(i + 1u)) >> 5), dcomp = T->dc0 + (((T->dcomp - T->dc0) * (int32_t)(i + 1u)) >> 5);
            acc[i] = (softclip((acc[i] * dg) >> 9) * dcomp) >> 8;
        }
    }
    for (i = 0; i < n; i++)                             /* acc: Q15 with headroom to 4.0 */
        out[i] += voice_amp(acc[i] >> 1, m, i) << 1;
}

static const preset_t WHEEL_PRESETS[] = {
    /* name, {REG, SUB, BODY, TOP, PERC, CLICK, DRIVE, ROTR}, {A D S R}, fenv, mono */
    {"Full Organ", {15, 0, 0, 0, 0, 30, 20, 1}, {0, 64, 127, 45}, 0, 0, FX(0, 0, 10, 35), PAT(5)},
    {"Jazz Perc", {4, 0, 0, 0, 2, 50, 8, 1}, {0, 64, 127, 40}, 0, 0, FX(0, 0, 0, 25), PAT(3)},
    {"Gospel", {6, 0, 0, 0, 1, 60, 40, 2}, {0, 64, 127, 45}, 0, 0, FX(0, 0, 0, 40), PAT(6)},
    {"Soft Flute", {1, 0, -2, 0, 0, 10, 0, 1}, {0, 64, 127, 55}, 0, 0, FX(0, 20, 15, 55), PAT(5)},
    {"Rock Drive", {7, 0, 0, 0, 0, 70, 100, 2}, {0, 64, 127, 40}, 0, 0, FX(35, 0, 10, 25), PAT(4)},
    /* Yei Edition: J-FISA's sounds, group O (WHEEL_COMBO_P0 on, three banks of 8). The first seven are LIVEnPERF's
     * COMBO presets (eng_drawbar.c, after 1.2.3), as they were; their vibrato, transpose and level trim: WHEEL_X */
    {"Garage Org", {20, 0, 0, 0, 0, 40, 60, 0}, {0, 64, 127, 30}, 0, 0, FX(20, 0, 6, 16)},           /* O11 */
    {"Ska Organ", {18, 0, 0, 0, 0, 30, 10, 0}, {0, 70, 40, 20}, 0, 0, FX(0, 0, 14, 16)},
    {"Surf Organ", {19, 0, 0, 0, 0, 20, 0, 1}, {0, 64, 127, 40}, 0, 0, FX(0, 0, 30, 40)},
    {"Psych Org", {22, 0, 0, 0, 0, 30, 30, 2}, {0, 64, 127, 40}, 0, 0, FX(0, 0, 20, 30)},
    {"60s Combo", {16, 0, 0, 0, 0, 10, 0, 0}, {0, 64, 127, 30}, 0, 0, FX(0, 0, 12, 24)},
    {"Combo Org", {17, 0, 0, 0, 0, 20, 0, 0}, {0, 64, 127, 30}, 0, 0, FX(0, 0, 10, 20)},
    {"Combo Bass", {21, 0, 0, 0, 0, 30, 20, 0}, {0, 64, 127, 16}, 0, 1, FX(0, 0, 0, 8)},
    {"Mellow Tab", {23, 0, 0, 0, 0, 10, 0, 0}, {4, 64, 127, 50}, 0, 0, FX(0, 10, 10, 40)},
    {"Full Combo", {20, 0, 1, 1, 0, 30, 20, 0}, {0, 64, 127, 35}, 0, 0, FX(0, 0, 10, 24)},           /* O21 */
    {"Solo Reed", {19, 0, 0, 2, 0, 20, 30, 0}, {0, 64, 127, 30}, 0, 1, FX(0, 0, 24, 22)},
    {"Bright Tab", {17, 0, 0, 2, 0, 40, 0, 0}, {0, 64, 127, 30}, 0, 0, FX(0, 0, 12, 20)},
    {"Perc Combo", {18, 0, 0, 0, 1, 30, 0, 0}, {0, 64, 127, 30}, 0, 0, FX(0, 0, 10, 20)},
    {"Tremolo Org", {16, 0, 1, 0, 0, 10, 0, 0}, {0, 64, 127, 40}, 0, 0, FX(0, 0, 16, 30)},
    {"Rotary Cmb", {20, 0, 0, 0, 0, 30, 30, 1}, {0, 64, 127, 35}, 0, 0, FX(0, 0, 8, 22)},
    {"Fuzz Organ", {22, 0, 1, 0, 0, 40, 110, 0}, {0, 64, 127, 30}, 0, 0, FX(40, 0, 8, 16)},
    {"Spy Theme", {19, 0, 0, 0, 0, 20, 10, 0}, {0, 64, 127, 60}, 0, 0, FX(0, 0, 40, 50)},
    {"Tex Mex", {20, 0, 0, 1, 0, 40, 40, 0}, {0, 64, 127, 25}, 0, 0, FX(0, 0, 6, 14)},               /* O31 */
    {"Ballad Org", {23, 0, 1, 0, 0, 5, 0, 1}, {10, 64, 127, 70}, 0, 0, FX(0, 30, 10, 50)},
    {"Dub Skank", {18, 0, 0, 0, 0, 40, 20, 0}, {0, 60, 0, 18}, 0, 0, FX(0, 0, 30, 20)},
    {"Mod Organ", {16, 0, 0, 3, 0, 30, 20, 2}, {0, 64, 127, 40}, 0, 0, FX(0, 0, 14, 26)},
    {"Carnival", {17, 0, 0, 1, 0, 20, 0, 0}, {0, 64, 127, 40}, 0, 0, FX(0, 0, 10, 30)},
    {"Drive Solo", {22, 0, 0, 0, 0, 50, 90, 2}, {0, 64, 127, 35}, 0, 1, FX(20, 0, 20, 20)},
    {"Psych Lead", {19, 0, 0, 2, 0, 30, 60, 2}, {0, 64, 127, 40}, 0, 1, FX(0, 0, 30, 40)},
    {"Lo Bass", {21, 2, 0, 0, 0, 40, 0, 0}, {0, 64, 127, 12}, 0, 1, FX(0, 0, 0, 6)},
};
#define WHEEL_COMBO_P0 5u        /* (Yei Edition) the first COMBO preset: J-FISA's group O is WHEEL_PRESETS[5..28] */
#ifdef YEI_PX
/* (Yei Edition) the rest of each COMBO preset (as LIVEnPERF's preset_t.x): up to four (track parameter id + 1,
 * value) pairs, set after the load (engines.c yei_preset_x). The vibrato is LFO > PITCH (P_LD_PIT) at P_LRATE; the
 * level (P_LEVEL, 1/2 dB a step: YLVL) is written by tools/yei_levels.py, every sound about as loud as the others;
 * the tonewheel presets 0..4: none */
#define YVIB(d, r) P_LD_PIT + 1, d, P_LRATE + 1, r
#define YLVL(l) P_LEVEL + 1, l
static const yei_px_t WHEEL_X[] = {
    [WHEEL_COMBO_P0 + 0] = {{YVIB(2, 90), YLVL(75)}},                       /* GARAGE ORG */
    [WHEEL_COMBO_P0 + 1] = {{YLVL(86)}},                                   /* SKA ORGAN */
    [WHEEL_COMBO_P0 + 2] = {{YLVL(68)}},                                    /* SURF ORGAN */
    [WHEEL_COMBO_P0 + 3] = {{YVIB(3, 94), YLVL(73)}},                       /* PSYCH ORG */
    [WHEEL_COMBO_P0 + 4] = {{YVIB(2, 90), YLVL(77)}},                      /* 60S COMBO */
    [WHEEL_COMBO_P0 + 5] = {{YVIB(2, 90), YLVL(76)}},                       /* COMBO ORG */
    [WHEEL_COMBO_P0 + 6] = {{P_TRANS + 1, -12, YLVL(79)}},                 /* COMBO BASS */
    [WHEEL_COMBO_P0 + 7] = {{YVIB(1, 88), YLVL(77)}},                      /* MELLOW TAB */
    [WHEEL_COMBO_P0 + 8] = {{YVIB(2, 90), YLVL(74)}},                      /* FULL COMBO */
    [WHEEL_COMBO_P0 + 9] = {{YVIB(3, 92), YLVL(77)}},                      /* SOLO REED */
    [WHEEL_COMBO_P0 + 10] = {{YLVL(74)}},                                  /* BRIGHT TAB */
    [WHEEL_COMBO_P0 + 11] = {{YLVL(77)}},                                  /* PERC COMBO */
    [WHEEL_COMBO_P0 + 12] = {{P_LD_AMP + 1, 50, P_LRATE + 1, 88, YLVL(73)}},   /* TREMOLO OR */
    [WHEEL_COMBO_P0 + 13] = {{YLVL(73)}},                                  /* ROTARY CMB */
    [WHEEL_COMBO_P0 + 14] = {{YVIB(2, 90), YLVL(72)}},                      /* FUZZ ORGAN */
    [WHEEL_COMBO_P0 + 15] = {{YVIB(3, 86), YLVL(71)}},                      /* SPY THEME */
    [WHEEL_COMBO_P0 + 16] = {{YVIB(2, 92), YLVL(73)}},                     /* TEX MEX */
    [WHEEL_COMBO_P0 + 17] = {{YVIB(1, 86), YLVL(73)}},                     /* BALLAD ORG */
    [WHEEL_COMBO_P0 + 18] = {{YLVL(89)}},                                  /* DUB SKANK */
    [WHEEL_COMBO_P0 + 19] = {{YLVL(73)}},                                  /* MOD ORGAN */
    [WHEEL_COMBO_P0 + 20] = {{YVIB(5, 96), YLVL(73)}},                     /* CARNIVAL */
    [WHEEL_COMBO_P0 + 21] = {{YVIB(2, 92), YLVL(75)}},                      /* DRIVE SOLO */
    [WHEEL_COMBO_P0 + 22] = {{YVIB(3, 94), YLVL(76)}},                      /* PSYCH LEAD */
    [WHEEL_COMBO_P0 + 23] = {{P_TRANS + 1, -12, YLVL(81)}},                /* LO BASS */
};
#undef YVIB
#undef YLVL
#endif

static const engine_t ENG_WHEEL = {
    .name = "WHEEL",
    .page_title = {"BARS", "TONE"},
    .edit = {
        {"REG", F_ENUM, 0, DRW_NREG - 1u, 4, N_DRW_REG, 0},   /* (LIVEnPERF after 1.2.3: + COMBO) */
        {"SUB", F_INT, -8, 8, 0, 0, 0},
        {"BODY", F_INT, -8, 8, 0, 0, 0},
        {"TOP", F_INT, -8, 8, 0, 0, 0},
        {"PERC", F_ENUM, 0, 6, 0, N_DRW_PERC, 0},
        {"CLICK", F_PCT, 0, 127, 40, 0, 0},
        {"DRV", F_PCT, 0, 127, 0, 0, 0},
        {"ROTR", F_ENUM, 0, 2, 1, N_DRW_ROTR, 0},
    },
    .presets = WHEEL_PRESETS,
    .npresets = NELEM(WHEEL_PRESETS),
    .note_on = wheel_note_on,
    .render = wheel_render,
    .knob = {P_E0, P_E4, P_E6, P_E7},
    .block = wheel_block,
};
