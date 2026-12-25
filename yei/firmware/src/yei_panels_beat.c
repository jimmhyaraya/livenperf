/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition 0.5 (Jim 2026-12-20: "an electronic drum synth, an 808 kind of thing"): J-BEAT's panel (DRUM,
 * eng_drum.c, engine 10: Felucca's 8-lane kit, every hit synthesized, je_beat.c; no samples, no patterns, no
 * sequencer), on the panel framework (yei_panel.h). The keys play the General MIDI drum map (the kick on the first C,
 * eng_drum.c drum_keys); the pads strike the drums too.
 *   K1..K8   KIT:   KIT (STD or a classic machine's pieces: 80 10 66 55 77, DEEP TIGHT PERC), TUNE (5.0 as designed, +-12 st),
 *                   TONE, DECAY, SNAP (each lane's extra: the snare's snappiness, the hats' noise ..), ACCENT (at full
 *                   velocity), KICK (PUNCH / ROUND), DRIVE
 *            MIX:   each lane's level: KICK SNARE CLAP HAT CL HAT OP TOM RIM BELL/CYM
 *            FX:    J-106's with INSERT first (as J-C80's)
 *   PADS     SNAP (0.6: KIT K5 at its top, a switch: the snare's wires, the kick's and the toms' stick, the clap's and the
 *            hats' noise) RANGE LONG (0.6; SEQ PLAY up to 0.5: DECAY +40, a switch) | 12 drums: KICK SNARE CLAP RIM HAT CL HAT OP TOM L TOM M TOM H
 *            BELL/CYM (the kit's own: a cowbell or a cymbal) KICK 2 SNARE 2 (a hit at velocity 110, through the synth's
 *            VELOCITY curve; the pad flashes) | (TAP: the framework's). QA A-03: no two pads the same sound (CONGA was TOM M's,
 *            CYMBAL BELL's on every machine kit: 8 lanes)
 *   SEQ      DRIVE, a switch */
#include "yei_panels_common.h"

/* one hue per synth (P2 LIVEnPERF, as the others): pink, each page a shade of it */
#define YR_COL0 0xC352u   /* #c76a95 */
#define YR_COL1 0xD476u   /* #d68fb0 */
#define YR_COLFX 0xB26Fu   /* #b04c7a */
#define YR_PA 0xFF2D8Cu          /* the synth's pads */
#define YR_VEL 110u              /* a pad's hit */
#define YR_FLASH_MS 120u         /* .. its LED lit that long */

/* pads 4..15 (3..14): the General MIDI notes they strike (eng_drum.c DRUM_GM) */
static const uint8_t YR_NOTE[12] = {36, 38, 39, 37, 42, 46, 41, 45, 48, 56, 35, 40};   /* (QA A-03: 12 sounds) */
static uint32_t yr_hit_ms[12];
static uint16_t yr_hit_on;               /* (bit p: pad p struck since power-on) */

/* (0.5, QA A-02/A-05: ACCENT and KICK were hardly heard) SEQ: DRIVE (a kit without: 90; with: none); pad 3: LONG (DECAY
 * +40, the 808's long boom), pad 1: SNAP (full), the same kind of switch: played, not the preset's (no asterisk), a load
 * drops it */
static ypn_hold_t yr_drv, yr_long, yr_snap;

static void ybeat_press(int p)
{
    track_t *t = TSEL;
    if (ypn_common_pad(t, p, -1))
        return;
    if (p == 0) {
        ypn_which = 2;
        ypn_momentary(&yr_snap, t, P_E4, 127, 1, "SNAP ");
    }
    if (p == 2) {
        ypn_which = 1;                       /* (a pad's switch, not SEQ's) */
        ypn_momentary(&yr_long, t, P_E3, clamp(t->p[P_E3] + 40, 0, 127), 1, "LONG ");
    }
    if (p >= 3 && p <= 14) {
        yei_hit(t, YR_NOTE[p - 3], YR_VEL);
        yr_hit_ms[p - 3] = fm1_ms;
        yr_hit_on |= (uint16_t)(1u << (p - 3));
    }
}

static int ybeat_lit(int p)
{
    const track_t *t = TSEL;
    int c = ypn_common_lit(t, p, -1);
    if (c >= 0)
        return c;
    if (p == 0)
        return ypn_live(&yr_snap);
    if (p == 2)
        return ypn_live(&yr_long);
    if (p >= 3 && p <= 14)                       /* a drum: always lit (the middle), full for a moment on its hit */
        return (yr_hit_on >> (p - 3) & 1u) && fm1_ms - yr_hit_ms[p - 3] < YR_FLASH_MS ? 1 : 26;   /* (a step of light, not an option: no shade) */
    return 0;
}

static void ybeat_seq(int which, int held)
{
    track_t *t = TSEL;
    (void)which;
    ypn_momentary(&yr_drv, t, P_E7, ypn_more(t->p[P_E7], 90), held, "DRIVE ");
}

/* (UX) the knob pages in the order of the original panel, eight round knobs: sections and names */
static const yei_psec_t YBEAT_KS_0[] = {{"KIT", 0, 3}, {"SOUND", 4, 6}, {0}};
static const yei_psec_t YBEAT_KS_1[] = {{"LEVEL", 0, 7}, {0}};
static const yei_psec_t YBEAT_KS_FX[] = {{"SOUND", 0, 0}, {"REVERB", 1, 2}, {"ECHO", 3, 6}, {"OUTPUT", 7, 7}, {0}};
static const char *const YBEAT_DIAL[YEI_NPG][8] = {
    {"KIT", "TUNE", "TONE", "DECAY", "SNAP", "ACCENT", "KICK", 0},
    {"KICK", "SNARE", "CLAP", "HAT CL", "HAT OP", "TOM", "RIM", "BELL"},
    {"DRIVE", "TIME", "LEVEL", "HEADS", "TIME", "REPEAT", "LEVEL", "LEVEL"}};
const yei_panel_t YEI_PBEAT = {
    .tint = {{0xD22DB9, 0xFF2E5C}, {0xD22DB9, 0xFF2D8C, 0xFF2E5C}, {0xD22DB9, 0xF02D9B, 0xFF2D7B, 0xFF2E5C}},   /* (0.7, JJ) a pad's options, cold to warm within the synth's colour, its own in the middle */
    .engi = ENGI_DRUM,
    .logo = "J-BEAT",
    .model = "BEAT",
    .band = 0x89ECu,   /* #8f3e62 */
    .band2 = 0x1862u,   /* #1f0e15: the band at 22 % */
    .seg = 0xC352u,   /* #c76a95: the preset number, the bars' colour */
    .pg = {
        {"KIT", YR_COL0, {{"KIT", "KIT", P_E0, 1, 0}, {"TUN", "TUNE", P_E1, 0, 0},
            {"TON", "TONE", P_E2, 0, 0}, {"DEC", "DECAY", P_E3, 0, 0},
            {"SNP", "SNAP", P_E4, 0, 0}, {"ACC", "ACCENT", P_E5, 0, 0},
            {"KCK", "KICK", P_E6, 1, 0}, {"", 0, YEI_K_NONE, 0, 0}}},   /* (DRIVE: the FX page's K1) */
        {"MIX", YR_COL1, {{"BD", "KICK LEVEL", P_LN0, 0, 0}, {"SD", "SNARE LEVEL", P_LN1, 0, 0},
            {"CP", "CLAP LEVEL", P_LN2, 0, 0}, {"CH", "HAT CL LEVEL", P_LN3, 0, 0},
            {"OH", "HAT OP LEVEL", P_LN4, 0, 0}, {"TM", "TOM LEVEL", P_LN5, 0, 0},
            {"RS", "RIM LEVEL", P_LN6, 0, 0}, {"CB", "BELL/CYM LVL", P_LN7, 0, 0}}},
        YEI_FX_PAGE_DRUM(YR_COLFX),
    },
    .pad = {
        {"SNAP", YR_PA, "SNP"}, {"RANGE", YR_PA, "RNG"}, {"LONG", YR_PA}, {"KICK", YR_PA, "KCK"},
        {"SNARE", YR_PA, "SNR"}, {"CLAP", YR_PA, "CLP"}, {"RIM", YR_PA}, {"HAT CL", YR_PA, "CH"}, {"HAT OP", YR_PA, "OH"},
        {"TOM L", YR_PA, "LT"}, {"TOM M", YR_PA, "MT"}, {"TOM H", YR_PA, "HT"}, {"BELL/CYM", YR_PA, "B/C"},
        {"KICK 2", YR_PA, "BD2"}, {"SNARE 2", YR_PA, "SD2"}, YEI_PAD_FREE,
    },
    .pad_press = ybeat_press,
    .pad_lit = ybeat_lit,
    .seq_btn = ybeat_seq,
    .seq_name = {"DRIVE"},
    .ksec = {YBEAT_KS_0, YBEAT_KS_1, YBEAT_KS_FX},
    .kdial = YBEAT_DIAL,
};
