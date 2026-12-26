/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Fabio Lopes Music (FLM Firmware Lab)
 * LIVEnPERF Yei Edition: the panel framework's shared types (jr106.c is the framework; one yei_panel_t per synth,
 * yei_panels_*.c). The selected track's engine picks the panel (yei_panel_for); 0 = Felucca as ever.
 *
 * A panel: 3 pages of 8 knobs (KNOB BANK cycles them, then the PADS page: the 16 pads drawn, jr106.c
 * jr_center_pads), 16 pads (since 0.6 only pad 16, TAP, belongs to the framework: jr106.c handles it before the table
 * and draws its own name and LED, so a table leaves pads[15] YEI_PAD_FREE and its pad_press / pad_lit never see 15; the
 * others, pad 1 too, KNOBS before, are the synth's switches: pad_press / pad_lit; pads 1 and 3 a function of the
 * synth's that no other pad or button has; a pad with no name is free: dark, no function, YEI_PAD_FREE), the colours
 * of the screen's bands, its logo and what SEQ does (seq_btn).
 *
 * yei_knob_t.param: a track parameter P_xxx (P_E0..P_E7 or a common one), or one of the YEI_K_* below (the globals
 * and the few knobs that are more than one parameter). show: 0 the value as 0.0 .. 10.0 over [max(0, min), max] (a
 * depth that is signed underneath turns one way only, as Jr-106's), 1 the engine's enum names (desc; an F_ENUM
 * parameter always shows its names), 2 signed (-10.0 .. +10.0 over [min, max], the bar from its centre). (0.5) 3 signed, its value
 * in the engine's own words (a TUNE in semitones: -7 ST).
 * lab "" (or 0): an empty knob (no bar, the knob does nothing).
 * pad_lit: the pad's light: 0 dark, 1 full, 2..100 that percentage of it. The rule for every pad (0.6, JJ): an on / off
 * function dark / full; two or more options, none of them an "off", even steps from the least to full (ypn_step,
 * yei_panels_common.h); an off among them dark and the others so; one of several pads chosen (waves, registrations) full,
 * the others dark; a pad with one action (a drum, TAP) always lit */
#pragma once
#include <stdint.h>

/* the parts the panels' tables use (the layout below is the contract: fields are only ever added at the end) */
typedef struct { const char *lab;   /* 3-letter label under the bar, e.g. "FRQ" */
                 const char *name;  /* long name, e.g. "VCF LFO" */
                 uint8_t param;     /* P_xxx index of the track parameter it edits (P_E0..P_E7 or a track param) */
                 uint8_t show;      /* 0: 0.0-10.0 value, 1: the engine's enum names (desc), 2: signed, 3: signed in the engine's words, 4: 0.0-10.0 over all of [min, max] */
                 uint16_t col;      /* RGB565 bar colour, 0 = the page's */ } yei_knob_t;
typedef struct { const char *name; uint16_t col; yei_knob_t k[8]; } yei_page_t;
typedef struct { const char *name; uint32_t col;                  /* pad LED colour 0xRRGGBB: the synth's (YEI_PAD_RED: TAP's alone) */
                 const char *lab;   /* (added) its label on the PADS page, 0 = name: a word up to 26 px of AF_N
                                     * ("Cho"), or two ("LFO Trg": a line each); its letters: tools/gen_aa_font.py N_CHARS */
} yei_pad_t;
/* a free pad (pad 16 in the tables: the framework's TAP): no name, dark, pad_press never called */
#define YEI_PAD_FREE {0, 0, 0}
#define YEI_NPG 7u
/* a pad's light at option k of n as pad_lit gives it (yei_panels_common.h ypn_step): the last one 1 (full), the others
 * a step of light, 2 .. 99 %; ypn_step leaves which option of how many here for the framework (jr106.c jr_pad_col), which
 * shows a shade instead where the panel has them (yei_panel_t.tint) */
static uint8_t yei_step_n, yei_step_k;
/* (0.7, Jim, 23-Dec) every synth's pads: one with no function dark; with one and off, this much of its colour, %
 * (20 .. 30; the LED is linear: to be set on the keyboard); on: full, the synth's colour, also an option of several */
#define YEI_PAD_OFF 6u              /* (JJ, on the keyboard: 20 was far too bright; the LED is linear, the eye is not) */
#define YEI_PAD_OFF_LO 3u           /* .. with MENU > LEDS at DIM LO */
/* c: the knobs' colour (jr106.c JR_GC), 0 the synth's own; u: 1 the name alone, its module's line is another's (one of a
 * name "": the line alone, a .. b), as the original draws one module with several names over it */
typedef struct yei_psec { const char *name; uint8_t a, b, c, u; } yei_psec_t;
typedef struct yei_opt { const char *name; const char *o[5]; } yei_opt_t;
typedef struct yei_panel {
    uint8_t engi;                   /* ENGI_xxx this panel drives */
    const char *logo;               /* "J-106", "J-MINI", "J-PRO", "J-FISA", "J-C80" (drawn in the striped logo style) */
    const char *model;              /* bottom band text: NO trademarks (the per-group text below) */
    uint16_t band, band2, seg;      /* RGB565: preset band, bottom band, 7-segment digits */
    yei_page_t pg[YEI_NPG];         /* (up to seven, the last one FX; the ones left over empty) */
    yei_pad_t pad[16];
    void (*pad_press)(int i);       /* pads 1..16 as 0..15 in the SWITCHES layer (15 TAP is the framework's, never
                                     * passed) */
    int  (*pad_lit)(int i);         /* the pad's light: 0 dark, 1 full, 2..100 % (above) */
    void (*seq_btn)(int which, int held); /* which 0: SEQ, the synth's function (may be 0; 0.6: SEQ PLAY, 1, steps the synths). held: 1 pressed, 0 let go,
                                     * -1 cancelled (a load, a save, another synth, patch or screen while held: back as
                                     * before, nothing done; the release that follows is not passed) */
    /* (added) optional, 0 = none: a short state on the status bar left of the page name (J-106: the chorus) */
    const char *(*status)(void);
    const char *seq_name[2];        /* (Yei 0.4, QA UI-05) what SEQ does, on the PADS page ([1]: SEQ PLAY's up to 0.5, none) */
    uint8_t page0;                  /* (0.7) the page it opens on (J-PRO: OSC, its second, as the panel reads from the left) */
    /* (0.7) optional, 0 = none: a knob's value in the synth's own words (J-PRO: as the original's knob reads, 0.0 .. 10.0
     * by its law): the text into v (24), the bar's 0 .. 100 returned; -1: not this one, the framework's. And the knobs
     * that are the synth's alone, param YEI_K_OWN ..: s detents turned */
    int  (*kshow)(const track_t *t, uint32_t param, char *v);
    void (*kturn)(track_t *t, uint32_t param, int32_t s);
    /* (0.7, JJ) a pad with 2, 3 or 4 options ([0] [1] [2]): the colour of each, the first the coldest, the last
     * the warmest, 0xRRGGBB, every one at full light: shades of the synth's colour, not steps of its light (the pad's own
     * colour: the on / off switches'). None (0): the steps of
     * light, as up to 0.6.9 (YEI_STEP_L) */
    uint32_t tint[3][4];
    /* (0.7, JJ) optional, 0 = none: pad i's label on the PADS page as it stands now (the option chosen: "LFO SAW"); 0
     * from it: the table's */
    const char *(*pad_label)(int i);
    /* .. or a table, by the pad's name (its function: the pads' order is free to change), ended by a name 0: o[k] the label
     * of its k-th lit option, in the order of its light's steps (ypn_step; an off is none of them and keeps the pad's own);
     * two lines, split at the last space, 30 px each at most (tests/yei_panels_test.c) */
    const struct yei_opt *opt;
    /* (0.7, JJ) optional, 0 = none: a second page of pads, 15 more (KNOB BANK twice: PADS 1 <-> PADS 2; pad 16 TAP on
     * both): pad_press / pad_lit / pad_label see them as 16 .. 30 */
    const yei_pad_t *pad2;
    /* (0.7, UX) optional, 0 = none: the sections of the pads, their names over them on the PADS page (ended by a name
     * 0): pads a .. b of the page (0 .. 14, the second page's 16 .. 30, one row); with them a label is one line */
    const struct yei_psec *psec;
    uint32_t (*kparam)(uint32_t id);
    /* (0.7, UX / JJ) optional: the sections of each knob page, their names over the bars as over the pads (knobs a .. b,
     * 0 .. 7; ended by a name 0); a page with none: 0 */
    const struct yei_psec *ksec[YEI_NPG];
    /* (0.7, JJ) optional: the knob pages as eight round knobs, four over four, each with its value inside and this name
     * under it (a word of up to ~58 px of AF_M; 0: an empty knob), its sections' names over them; 0: the bars */
    const char *const (*kdial)[8];   /* (QA Y70-08) an own knob's parameter for MIDI LEARN (P_COUNT: none) */
    /* (J-CZ1 complete) optional, 0 = none:
     * pgname  knob page pg's name as it stands now (the envelope chosen: "DCW 1"); a section named "\1 ENV STEP" has it too */
    const char *(*pgname)(uint32_t pg);
    /* kicon   a knob's value drawn inside it instead of written (a wave, as the original's panel has it): points x y, pairs
     *         round the knob's centre, ended by YEI_ICON_END; 0: the text */
    const int8_t *(*kicon)(const track_t *t, uint32_t param);
    /* adsr    a sound whose volume is not the host's ADSR: fader i (0 A .. 3 R): v 0..127 sets it, v < 0 reads; what it is
     *         now, -1: the host's */
    int32_t (*adsr)(track_t *t, uint32_t i, int32_t v);
    /* curve   a drawing in the place of the lower row's last three knobs (x 60 .. 239, y 94 .. 153 of the centre; dx: the
     *         canvas's left edge): draw 0: only what it shows, as a number (0: none on this page) */
    uint32_t (*curve)(int32_t dx, int draw);
    /* fbank   (J-B3) what the faders are in the ENV bank, where they are not an envelope: the bank's name and the four's (adsr
     *         sets them, kshow P_ATK .. P_REL says them); drawn as four bars pulled out, not as a curve */
    const char *fbank;
    const char *fname[4];
    /* ename   (JJ) the original's own name for the envelope the faders are ("LOUDNESS CONTOUR"): the envelope view's title */
    const char *ename;
    uint8_t fxonly;                                    /* 1: (J-FISA) no envelope: the faders are the FX bank's, always */
    uint8_t norel;                                     /* 1: .. and it has no RELEASE of its own */
    /* phead   (J-C80) what the PADS pages' line says instead of the last knob: a left, b right (24 each); 1 the right
     *         is the one the pads edit */
    int  (*phead)(char *a, char *b);
    /* npad2   16: the second page of pads has a sixteenth too (J-8), pad_press / pad_lit see it as 31; 0: fifteen */
    uint8_t npad2;
} yei_panel_t;
extern const yei_panel_t YEI_P106, YEI_PMONO, YEI_PFIVE, YEI_PCOMBO, YEI_P80, YEI_PCZ, YEI_PB3, YEI_PJ8, YEI_PDX7, YEI_POBX;   /* yei_panels_*.c */
const yei_panel_t *yei_panel_for(uint8_t engi);   /* 0 = not a Yei synth */

/* yei_knob_t.param past the track's parameters (P_COUNT < 128): the knobs that are not one track parameter */
#define YEI_K_VOLUME  0xF0u        /* the overall level (smk_master 0..1023), 0.0 .. 10.0 */
#define YEI_K_REVTYPE 0xF1u        /* the reverb: ROOM HALL SPRING, each with its size and damping fixed (globals) */
#define YEI_K_DLYTYPE 0xF2u        /* the delay's TYPE (G_JDTYPE, params.c N_JDTYPE) */
#define YEI_K_DLYTIME 0xF3u        /* the delay's TIME (G_JDTIME) */
#define YEI_K_TUNE    0xF4u        /* fine tune, global, in cents (G_TUNE) */
#define YEI_K_ENV     0xF5u        /* P_ED_FLT's amount 0.0 .. 10.0; its sign is a pad's (yei_env_flip): "ENV -" */
#define YEI_K_PWM     0xF6u        /* J-106: the pulse width (P_E1, MAN) or its LFO depth (P_LD_SHP, LFO): pad PWM */
#define YEI_K_REVTIME 0xF9u        /* the reverb's TIME (G_RSIZE), global; REV TYPE loads its own */
#define YEI_K_DLYREP  0xFAu        /* the tape echo's INTENSITY, its repeats (G_JDINT) */
#define YEI_K_OWN     0xE0u        /* .. 0xEF: a panel's own knobs (its kshow / kturn); from 0xC0 where 16 are too few */
#define YEI_K_OWN0    0xC0u
#define YEI_IS_OWN(id) ((id) >= YEI_K_OWN0 && (id) < YEI_K_OWN + 16u)
#define YEI_K_BEND    0xDFu        /* (.. one of them) the synth's BEND, not the preset's */
#define YEI_ICON_END  127
#define YEI_K_BPM     0xF8u        /* the tempo (G_BPM), global: the arpeggio and the delay */
#define YEI_K_W2      0xF7u        /* J-MINI (Yei 0.3): OSC 2's wave alone (P_E1's bits 0-1, eng_ladder.c WAV2: SAW TRI SQR
                                    * PLS), its interval (the bits above: pads 9..11) kept */

/* J-FISA's COMBO registrations (its pads: yei_panels_combo.c) by the pads' names */
static const char *const JR_CRN[8] = {"GARAGE", "SKA", "SURF", "PSYCH", "BRIGHT", "MELLOW", "DEEP", "SOLO"};
static const uint8_t JR_CRG[8] = {20, 18, 19, 22, 17, 23, 21, 16};   /* eng_wheel.c C-FUL C-STR C-RED C-MIX C-248
                                                                    * C-SFT C-BAS C-FLT */

/* ---- the preset numbers (yei_store.c, yei_order_*, the web editor): group * 64 + bank * 8 + number ----
 * (Yei 0.3: the store's keys only; the player sees each synth's list numbered 1..N, J-106 A B C D in a row, USER 1..32:
 * jr106.c jr_lin / jr_list_at) 
 * A B C D: J-106 (JUNO's 256 factory patches), M: J-MINI, P: J-PRO, O: J-FISA, E: J-C80 (each engine's own preset
 * table, the first 64 at most; an engine missing from the build: an empty group, skipped), U: the user's (Felucca's 32
 * user slots, banks 1..4: a slot holding a sound of a Yei synth). A number whose slot holds nothing is skipped by < / >.
 * (J-C80's E came in before U: U's numbers moved from 448..511 to 512..575; the store never keeps a version of a U
 * number, only an order may name one, and a stored order's numbers past it follow in natural order) */
#define YEI_GSIZE 64u
enum { YEI_GA, YEI_GB, YEI_GC, YEI_GD, YEI_GM, YEI_GP, YEI_GO, YEI_GE, YEI_GU, YEI_GZ, YEI_GH, YEI_GR, YEI_GT, YEI_GJ,
       YEI_GX, YEI_GQ, YEI_NGRP };   /* (0.6: J-8's J 832..895, J-OBX's X 896..959, J-DX7's Q 960..1023) */
/* (0.4: J-CZ1 Z and J-B3 H after U, so no number before them moves: U stays 512..575; Z 576.., H 640..) */
/* (0.5: J-BEAT's R after H: 704..767; J-TAPE's T after R: 768..831, its synth left in 0.6 (Jim): T stays, empty,
 * so the store's keys and order chunks stay as 0.5 wrote them) */
#define YEI_NPRESET (YEI_NGRP * YEI_GSIZE)          /* 1024 numbers, 0..1023 */
#define YEI_NONE 0xFFFFu                             /* no preset number (a sound from elsewhere) */
#define YEI_NOENG 0xFFu                              /* a group without an engine (U; one not in this build) */
typedef struct {
    char letter;                    /* 'A' .. 'E', 'U' */
    const yei_panel_t *panel;       /* the synth it plays (U: the slot's sound's) */
    uint8_t engi;                   /* the engine whose presets it holds, YEI_NOENG: none (U: the user slots) */
    uint16_t first, count;          /* the engine's presets first .. first + count - 1 (count 0: all, up to 64) */
    const char *model;              /* the bottom band's text for it (0: the panel's model) */
    uint32_t col;                   /* its colour, 0xRRGGBB (pad 3 GROUP's until 0.3) */
} yei_group_t;

/* the FX page every synth can share (J-106's): VOLUME, the reverb's type and level, the delay's type, time and level,
 * DRIVE and (0.6) the preset's LEVEL, the last knob on every synth. In a table: {"FX", YEI_FX_COL, YEI_FX_KNOBS} */
#define YEI_FX_COL RGB(86, 150, 255)
/* (0.6, JJ: no white pads) every pad of a synth is its one colour, saturated enough not to look white on the LEDs (they
 * emit in proportion to the value: 0x9696FF there is a pale lavender); TAP a pure red no synth's comes near */
#define YEI_PAD_RED 0xFF0000u
#define YEI_FX_KNOBS {{"VOL", "VOLUME", YEI_K_VOLUME, 0, 0}, {"RTY", "REV TYPE", YEI_K_REVTYPE, 1, 0},          \
                      {"REV", "REV LEVEL", P_REV, 0, 0}, {"DTY", "DLY TYPE", YEI_K_DLYTYPE, 1, 0},              \
                      {"TIM", "DLY TIME", YEI_K_DLYTIME, 0, 0}, {"DLY", "DLY LEVEL", P_DLY, 0, 0},              \
                      {"DRV", "DRIVE", P_DIST, 0, 0}, {"LVL", "LEVEL", P_LEVEL, 0, 0}}

/* what the panels' functions may call (jr106.c, the framework; the panels are included after it):
 *   yei_put(P_xxx, v)   a track parameter of the selected track set (motion recorded, the patch marked changed *)
 *   yei_manual()        the ADSR where the four faders stand (MANUAL), all four taken over
 *   ui_say(a, b), ui_message(s)   the status bar's message; TSEL the selected track (t->p[P_xxx] its values) */
