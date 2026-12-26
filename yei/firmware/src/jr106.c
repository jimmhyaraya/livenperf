/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Fabio Lopes Music (FLM Firmware Lab)
 * Jr-106: the SMK-37 Pro's panel and screen for the JUNO engine (eng_juno.c), as the approved panel map has them.
 * LIVEnPERF Yei Edition: the same panel made table-driven, one yei_panel_t per synth (yei_panel.h, yei_panels_*.c):
 * J-106 (JUNO), J-MINI (LADDER), J-PRO (POLYMOD), J-FISA (WHEEL), J-C80 (DUAL). The selected track's engine picks the panel
 * (yei_panel_for); active while that track plays a Yei synth and the screen is on HOME with no menu, layer or dialog
 * open (jr_active). Anything else is Felucca as ever.
 *   K1..K8      three pages of the panel's (yei_page_t), KNOB BANK cycles them (0.6: pad 1 no more), each in its colour,
 *               then (Yei 0.3) the PADS page: the 16 pads drawn as their LEDs show them, each with its name
 *               (jr_center_pads); the knobs there still edit the page shown before it (FX), its knob's line on top.
 *               Continuous values read 0.0 .. 10.0, as the Juno's panel (the 128 steps underneath); the Jr-106's own
 *               acceleration (jr_kaccel: a click at a time, a step; a turn in ~1.8 s, the whole travel) and the values
 *               gliding to where the knob put them (jr_glide). J-106: VCF (orange) FREQ RES ENV KYBD VCF-LFO HPF
 *               LFO-RATE LFO-DELAY; DCO (red) DCO-LFO PWM SUB NOISE VCA-LEVEL PORTA TUNE (K8 empty); FX (blue) VOLUME
 *               REV-TYPE REV-LEVEL DLY-TYPE DLY-TIME DLY-LEVEL DRIVE INSERT (yei_panels_106.c)
 *   FADER 1..4  ENV bank: the selected track's A D S R, each taking over once it reaches the patch's value (the
 *               envelope view, for a moment: the patch's in grey, the faders' in colour, an arrow on each fader still
 *               to move); FADER BANK: ENV <-> FX, VOLUME REV-LEVEL DLY-LEVEL CHORUS (0.6; DRIVE before, and on J-BEAT:
 *               jr_ffx, main.c); (Yei 0.3) the footer always says which: FADERS ENV / FX (jr_draw_bank)
 *   PADS        SWITCHES layer: (0.6) pad 16, TAP, the framework's, whatever the panel's table holds
 *               there (jr_pad_def), the others the synth's (pad_press / pad_lit; a pad with no name is free: dark,
 *               nothing). PATCH layer (PATCH tapped): the list being played, top row = its pages
 *               of 8 (1-8 9-16 .. 57-64), bottom row = the 8 presets of the page, OCT- / OCT+ = the 64 before / after
 *               (J-106: 65-128 ..), past a list's ends the list before / after (J-FAV too; an empty one is skipped)
 *   LISTS       (Yei 0.3: no groups, no banks for the player) each synth's presets numbered 1..N in a row: J-106 1..256
 *               (its groups A B C D), J-MINI (M), J-PRO (P), J-FISA (O), J-C80 (E) ..; (0.6, JJ) J-FAV 1..32 (U, USER before:
 *               the player's favourites, any synth's sound saved with WRITE; empty as shipped: a stop that says so).
 *               SEQ REC / SEQ PLAY, or > / < held: the next / previous list (J-106 J-MINI J-PRO J-FISA J-C80 J-CZ1 J-B3 .. J-FAV, round), on its
 *               preset played last (RAM), else its first. MIDI Program Change n: the list's n + 1
 *   PATCH       tap: the PATCH layer; held: the menu (Felucca's HOME; Yei: RESTORE ALL there). < / > and K4 on Felucca
 *               pages: the presets of the list being played (round inside it), in the order yei_order_at gives
 *               (yei_store.c; the web editor sets it)
 *   BT          tap: SAVE in place (the user's version of the preset, yei_store_save; a USER preset: its slot again);
 *               held 2 s: WRITE, save as (into USER: top pads its pages 1-8 .. 25-32, bottom pads the number)
 *   ARP         (Yei 0.3) tap: the arpeggiator on / off (pad 15's before; its LED lit while on, the beat while it
 *               plays); held JR_LR_HOLD: its settings pages (Felucca's ARP pages, as the button opened them before)
 *   NOTE REPEAT (Yei 0.3) HOLD: a tap on / off (pad 14's before), its LED lit while on (jr_hold_btn)
 *   SEQ         the synth's (panel->seq_btn). (0.6, JJ) SEQ PLAY tapped: the synth before, SEQ REC tapped: the synth
 *               after (as < / > held), both together: J-FAV (Jim). No sequencer:
 *               on Felucca's pages too they are the synth's, in the menu nothing (jr_seq_guard); no step ever plays
 *               (seq.c seq_play), nothing is recorded (song.rec off)
 *   SEQ REC     held 2 s: BACK TO FACTORY (yei_store_reset: the preset's user's version deleted, the factory sound
 *               loaded again; refused: it says so); (0.6) a tap: the next synth
 *   WRITE       an occupied USER slot: the first tap asks ("23: REPLACE?"), the second replaces it
 *   MOD wheel   vibrato from the LFO (voice.c), as pushing the Juno's bender lever
 * Every preset load goes through yei_store_load first (the user's version, when there is one; the EDITED tag).
 * Preset numbers (yei_panel.h; inside, never shown since 0.3): group * 64 + bank * 8 + number, groups A B C D M P O E U. */
#if (BOARD_SMK37 || defined(JR_HOST)) && FELUCCA_JUNO
#define JR106 1
#if defined(JR_HOST) && !BOARD_SMK37                /* tests/yei_render.c: the screen alone, on the host */
static int32_t smk_master = 724;
static volatile uint8_t smk_pad_jr, smk_k1_jr;
static volatile uint16_t smk_pad_hits, smk_pad_fn;
static volatile uint8_t smk_pad_tap, smk_tap_n;
static volatile uint32_t smk_tap_ms[4];
static int16_t jr_host_fader[4];
static uint8_t smk_fbank;                             /* (ui_input.c's on the SMK: FADER BANK 0 ENV, 1 FX) */
static uint8_t smk_fbank_new;
#define SMK_ENC_MASTER 0u
#define SMK_BTN_KNOB_BANK 0u
#define JR_FADER(i) jr_host_fader[i]
#define fm1__lock() 0u
#define fm1__unlock(k) ((void)(k))
#ifndef padled_set                      /* (a host test may keep the LEDs: tests/yei_bpmpad_test.c) */
#define padled_set(...) ((void)0)
#endif
#else
#define JR_FADER(i) fm1_in.fader[i]
#endif
#include "yei_panel.h"
#define YEI_NPRESETS YEI_NPRESET                     /* the store's key space: every preset number (yei_panel.h) */
#include "yei_store.h"
static int up_store(uint32_t k, const char *name);  /* (upreset.c) */
static void sv_say(const char *wait, const char *done, const char *arg);   /* (.., 0.6: a save that waits for silence) */
static int jr_user_beat(uint32_t k);               /* (upreset.c: 1 = slot k holds a J-BEAT sound, that nothing plays now) */
static int jr_user_info(uint32_t k, char *name);    /* (upreset.c: 1 = slot k holds a Yei synth's sound, its name) */
static void apply_preset_rec(track_t *t, uint32_t pi, const preset_t *over);   /* (ui.c) */

#ifndef ENGI_WHEEL
#define ENGI_WHEEL 7u                                /* (engines.c: WHEEL, J-FISA's engine) */
#endif
#ifdef ENGI_LADDER                                   /* (an engine not in this build: its group is empty) */
#define YEI_E_MONO ENGI_LADDER
#else
#define YEI_E_MONO YEI_NOENG
#endif
#ifdef ENGI_POLYMOD
#define YEI_E_FIVE ENGI_POLYMOD
#else
#define YEI_E_FIVE YEI_NOENG
#endif
#ifdef ENGI_DUAL
#define YEI_E_80 ENGI_DUAL
#else
#define YEI_E_80 YEI_NOENG
#endif
#define JR_NUSER 32u                   /* U group: Felucca's user slots, banks 1..4 */
/* the groups: A B C D the JUNO's 256 (the Juno-106's, the Juno-60's), M P O E each synth's own, U the user's */
static const yei_group_t YEI_GROUPS[YEI_NGRP] = {
    {'A', &YEI_P106, ENGI_JUNO, 0, 64, "106", 0xFF6E14},
    {'B', &YEI_P106, ENGI_JUNO, 64, 64, "106", 0xFFC800},
    {'C', &YEI_P106, ENGI_JUNO, 128, 64, "60", 0x3CDC3C},
    {'D', &YEI_P106, ENGI_JUNO, 192, 64, "60", 0x00AAFF},
    {'M', &YEI_PMONO, YEI_E_MONO, 0, 0, "MINI", 0x00FF64u},
    {'P', &YEI_PFIVE, YEI_E_FIVE, 0, 0, "PRO", 0xFFD900u},
    {'O', &YEI_PCOMBO, ENGI_WHEEL, 5, 24, "FISA", 0xFF3000u},    /* WHEEL_PRESETS[5..28] (eng_wheel.c WHEEL_COMBO_P0) */
    {'E', &YEI_P80, YEI_E_80, 0, 0, "C80", 0xCF00FFu},
    {'U', 0, YEI_NOENG, 0, JR_NUSER, "FAV", 0xC8C8C8},     /* (0.6, JJ) J-FAV: the player's favourites (was USER) */
    {'Z', &YEI_PCZ, ENGI_PHASE, 0, 0, "CZ1", 0x00D2D2u},     /* (0.4) J-CZ1: PHASE_PRESETS (eng_phase.c, Yei's) */
    {'H', &YEI_PB3, ENGI_TONE, 0, 0, "B3", 0xFF8C1Eu},      /* (0.4) J-B3: TONE_PRESETS (eng_tone.c) */
    {'R', 0, YEI_NOENG, 0, 0, "", 0},                     /* (0.5's J-BEAT, gone after 0.9.4 (JJ): empty, its numbers kept) */
    {'T', 0, YEI_NOENG, 0, 0, "", 0},                     /* (0.5's J-TAPE, left in 0.6 (Jim): empty, its numbers kept) */
    {'J', &YEI_PJ8, ENGI_JU8, 0, 0, "8", 0xFF5050u},      /* J-8: JU8_PRESETS (eng_ju8.c), 832..895 */
    {'X', &YEI_POBX, ENGI_OBX, 0, 0, "OBX", 0x9696FFu},   /* J-OBX: OBX_PRESETS (eng_obx.c), 896..959 */
    {'Q', &YEI_PDX7, ENGI_FM6, 0, 0, "DX7", 0x50FFB4u},   /* J-DX7: DX7_PRESETS (yei_dx7_patches.h; eng_fm6.c), 960..1023 */
};

static uint8_t jr_page;                /* the knob page: 0 1 2 */
static uint8_t ypn_which;               /* (yei_panels_common.h, 0.5: the SEQ (0) / SEQ PLAY (1) a seq_btn call is for) */
static void ypn_drop(void);
#ifdef JU8_SVC                         /* yei_panels_j8pair.c: J-8's KEY MODE */
static void pair_before(uint32_t idx);
static void pair_after(void);
static void pair_poll(int spl);
static uint32_t pair_mode(void);
#endif
static void ypn_swap(int own);
static void ypn_poll(void);
static uint8_t jr_plv;                 /* (Yei 0.4, JJ) PARA: every parameter of the synth at once, its three pages in
                                        * three columns (jr_center_list); the knobs still edit jr_page's */
static uint8_t jr_pp2;                /* (0.7) the second page of pads shown (yei_panel_t.pad2) */
static uint32_t jr_kb_ms;              /* .. KNOB BANK's last press, and what was shown before it: twice in JR_KB_DBL ms */
#define JR_KB_DBL 350u
#define JR_P2(pn, p) (jr_pp2 && (pn)->pad2 && (p) < ((pn)->npad2 ? 16u : 15u))
#define JR_PX(pn, p) (JR_P2(pn, p) ? (p) + 16u : (p))   /* the pad as the panel numbers it */
static uint8_t jr_pads;                /* (Yei 0.3) the PADS page shown, after the last knob page: the knobs still
                                        * edit jr_page's (the page shown before it) */
static uint8_t jr_pk;                  /* (0.7.4, JJ) the PADS page is shown because a pad was pressed (jr_pad): the knobs
                                        * still edit jr_page, and the first one turned, or KNOB BANK, shows it again */
static uint8_t jr_patch;               /* pads: 0 SWITCHES, 1 PATCH */
static uint8_t jr_write;               /* 1: WRITE (BT held) is choosing the U slot */
static uint8_t jr_wr_arm;              /* WRITE: 1 + the occupied U slot tapped once (tapped again: replaced) */
static uint8_t jr_plist, jr_ppage;     /* (Yei 0.3) PATCH / WRITE: the list browsed (JR_L*: a synth's, USER) and its
                                        * page of 8 (0: 1-8, 1: 9-16 ..; WRITE: USER's) */
static uint16_t jr_last[12];            /* (Yei 0.3) each list's preset played last, + 1 (0: none yet; RAM only) */
static uint8_t jr_dirty;               /* the patch was changed since it was loaded (the asterisk: the Juno's MANUAL) */
static uint16_t jr_dirty_of;           /* .. the patch that held for (another load, by any path, clears it) */
static int8_t jr_lr_d;                 /* < (-1) / > (1) down since jr_lr_ms (fm1_ms), 0 none; jr_lr_fired: its hold done */
static uint8_t jr_lr_fired;
static uint32_t jr_lr_ms;
static uint8_t jr_was;                 /* jr_active on the last pass */
static uint8_t jr_view, jr_hot, jr_view_t;   /* screen: 0 the bars, 2 the envelope (a moment); the control; frames left */
static char jr_name[16], jr_val[24];   /* the fader moved last and its value (the envelope view) */
static uint8_t jr_fhot;                /* .. which one */
static const yei_panel_t *jr_pshown;   /* the panel the page / knob were for (another: page 1, knob 1) */
#ifdef JR_HOST
static const yei_panel_t *jr_force;    /* (tests/yei_render.c: a panel drawn whatever the track plays) */
#endif
#define JR_VIEW_T 67u                  /* ~2 s of the envelope view (0.3.1, JJ; 0.3: 50, ~1.5 s), then the bars again */
/* REV TYPE: ROOM HALL SPRING (G_RTYPE 0, 2, 1), each with its size and damping fixed (as the System-8's types) */
/* REV TYPE (0.5, JJ: more types): the three models (G_RTYPE 0 ROOM, 1 SPRING, 2 HALL) with their size and damping set */
/* (0.7.9, JJ by ear) the plate after Dattorro alone, named PLATE: the seven types before "degrade the sound". 0 brings
 * them back, the plate as PLATE II */
#ifndef JR_REV_ONE
#define JR_REV_ONE 1
#endif
#if JR_REV_ONE
#define JR_NRT 1
static const char *const JR_RTN[JR_NRT] = {"PLATE"};
static const uint8_t JR_RTG[JR_NRT] = {3}, JR_RSZ[JR_NRT] = {29}, JR_RDP[JR_NRT] = {60};   /* (fx.c rev_plate) */
#else
#define JR_NRT 8
static const char *const JR_RTN[JR_NRT] = {"ROOM", "HALL", "SPRING", "PLATE", "CATHEDRAL", "AMBIENCE", "STUDIO", "PLATE II"};
static const uint8_t JR_RTG[JR_NRT] = {0, 2, 1, 2, 2, 0, 0, 3}, JR_RSZ[JR_NRT] = {60, 85, 70, 50, 127, 28, 42, 29},
                     JR_RDP[JR_NRT] = {70, 60, 45, 20, 40, 85, 55, 60};   /* (PLATE II: fx.c rev_plate, a prototype) */
#endif
static uint8_t jr_caught, jr_fpos[4] = {0xFF, 0xFF, 0xFF, 0xFF};   /* the faders that took over the ADSR; where they stand */
static uint16_t jr_caught_of = 0xFFFF;                           /* .. for this patch (another one: none) */
#ifndef JR_SEQ_FN                       /* (0.7.9, JJ) SEQ does nothing for now, on every synth, its light off: what it did is
                                        * on the pads where the original had it (J-B3's ROTARY, GLIDE) or on the mod wheel (the
                                        * vibrato). The panels keep their seq_btn for the day it gets a function again */
#ifdef JR_HOST
static uint8_t jr_seq_fn;               /* (a host test may turn the panels' SEQ on: tests/yei_render.c keeps them tested) */
#define JR_SEQ_FN jr_seq_fn
#else
#define JR_SEQ_FN 0
#endif
#endif
static uint8_t jr_seq_mw;              /* (0.7) 1 + the track whose wheel a panel's SEQ holds all the way: a load lets go of it */
static uint32_t jr_bpm_ms;             /* (0.7.6, JJ) the BPM knob's last turn: pad 16 blinks red on the beat until 3 s after it */
static uint8_t jr_bpm_on;
#define JR_BPM_SHOW_MS 5000u                            /* (0.7.7, JJ: 5 s after the last turn; it was 3) */
static uint32_t jr_load_gen = 1;       /* bumped by every load of the framework (the same number again too: BACK TO
                                        * FACTORY, PATCH to the patch playing, RESTORE ALL) */
static uint32_t jr_caught_gen;         /* .. jr_caught_of's load (another load of the same number: none caught) */

const yei_panel_t *yei_panel_for(uint8_t engi)
{
    static const yei_panel_t *const P[10] = {&YEI_P106, &YEI_PMONO, &YEI_PFIVE, &YEI_PCOMBO, &YEI_P80, &YEI_PCZ, &YEI_PB3,
                                            &YEI_PJ8, &YEI_PDX7, &YEI_POBX};
    uint32_t i;
    for (i = 0; i < NELEM(P); i++)
        if (P[i]->engi == engi && engi != YEI_NOENG)
            return P[i];
    return 0;
}
/* the panel of the selected track (0: not a Yei synth) */
static const yei_panel_t *jr_pn(void)
{
#ifdef JR_HOST
    if (jr_force)
        return jr_force;
#endif
    {   /* (a track of an engine this build has not, from an older project: J-106's panel over silence, so every button
         * works and the next synth is a press away) */
        const yei_panel_t *pn = yei_panel_for((uint8_t)eng_idx(TSEL->eng_req));
        return pn || eng_ok(eng_idx(TSEL->eng_req)) ? pn : &YEI_P106;
    }
}
#if !YEI                                               /* (Yei: every track, ui.c) */
static int jr_track(void) { return jr_pn() != 0; }
#endif
static uint32_t jr_npage(const yei_panel_t *pn);
static const yei_panel_t *jr_pn(void);
/* (0.7.6, UX) ARP held: the arpeggiator's eight knobs as a page of round knobs in the synth's panel and colour (it was
 * Felucca's ARP and ARP 2 pages): BPM (from the FX page, JJ), MODE RATE OCT, GATE SWING PROB, ORDER, the values in the
 * arpeggio's own words. HOLD is the NOTE REPEAT button's alone (jr_hold_btn).
 * Not a preset's: kept across presets, as the ARP button's on / off. KNOB BANK, FX, PATCH or ARP held again: the page
 * as before; a pad shows PADS and a knob turned the arpeggio's again */
static uint8_t jr_arpg;
static yei_page_t jr_arp_pg = {"ARP", 0, {{"BPM", "TEMPO", YEI_K_BPM, 0, 0}, {"MOD", "MODE", P_AMODE, 1, 0},
                                          {"RTE", "RATE", P_ARATE, 1, 0}, {"OCT", "OCTAVES", P_AOCT, 1, 0},
                                          {"GAT", "GATE", P_AGATE, 1, 0}, {"SWG", "SWING", P_ASWING, 1, 0},
                                          {"PRB", "PROBABILITY", P_APROB, 1, 0}, {"ORD", "ORDER", P_AORDER, 1, 0}}};
static const yei_psec_t JR_ARP_KS[] = {{"TEMPO", 0, 0}, {"ARP", 1, 3, 1}, {"FEEL", 4, 6, 2}, {"KEYS", 7, 7}, {0, 0, 0}};
static const char *const JR_ARP_KD[8] = {"BPM", "MODE", "RATE", "OCT", "GATE", "SWING", "PROB", "ORDER"};
static const yei_page_t *jr_pgp(const yei_panel_t *pn)  /* the page of knobs shown */
{
    if (!jr_arpg)
        return &pn->pg[jr_page % YEI_NPG];
    jr_arp_pg.col = pn->pg[0].col;
    return &jr_arp_pg;
}
static const yei_psec_t *jr_ksp(const yei_panel_t *pn) { return jr_arpg ? JR_ARP_KS : pn->ksec[jr_page % YEI_NPG]; }
static const char *jr_kdp(const yei_panel_t *pn, uint32_t k) { return jr_arpg ? JR_ARP_KD[k] : pn->kdial[jr_page % YEI_NPG][k]; }
static const char *jr_pgname(const yei_panel_t *pn, uint32_t pg)   /* knob page pg's name */
{
    const char *s = pn->pgname ? pn->pgname(pg) : 0;
    return s ? s : pn->pg[pg % YEI_NPG].name;
}
/* (JJ) the knob being turned is filled, 2 s past its last detent; at rest, and on a page just opened, all eight look alike */
#define JR_LIT_MS 2000u
static uint8_t jr_litk, jr_litpg;                       /* 1 + that knob (0 none), and the page it was turned on */
static uint32_t jr_litms;
static const yei_panel_t *jr_litpn;
static uint32_t jr_litp(void) { return jr_page | (uint32_t)jr_arpg << 3; }
static void jr_light(uint32_t j) { jr_hot = (uint8_t)j, jr_litk = (uint8_t)(j + 1u), jr_litpg = (uint8_t)jr_litp(), jr_litms = fm1_ms, jr_litpn = jr_pn(); }
static uint32_t jr_lit(void)                            /* the knob filled, 8: none */
{
    if (jr_litk && (fm1_ms - jr_litms >= JR_LIT_MS || jr_litpg != jr_litp() || jr_litpn != jr_pn()))
        jr_litk = 0;
    return jr_litk ? jr_litk - 1u : 8u;
}
static uint8_t jr_opened;                               /* (a pad opened a knob page: jr_pad shows it, not the pads) */
static void yei_open_page(uint32_t pg, uint32_t knob)   /* (the panels' pads that choose what the knobs edit) */
{
    jr_page = (uint8_t)pg;
    jr_hot = (uint8_t)knob;
    jr_arpg = 0;
    jr_opened = 1;
    ui.force = 1;
}
static void yei_touch(track_t *t);                      /* (.. an edit of the sound beside its parameters: jr_put's mark) */
static uint32_t jr_fxp(void) { const yei_panel_t *pn = jr_pn(); return pn ? jr_npage(pn) - 1u : 2u; }   /* FX: a panel's last page */
static void jr_fx_page(void)                            /* (Yei 0.4: FX, ui_input.c) */
{
    jr_page = (uint8_t)jr_fxp();
    jr_arpg = 0;
    jr_pads = 0;
    jr_pk = 0;
    jr_plv = 0;
    if (!smk_fbank)                                     /* (0.7.4, JJ) .. and the faders: REVERB, DELAY, CHORUS, DRIVE at once, as */
        smk_fbank = 1, smk_fbank_new = 1;               /* FADER BANK would (each fader takes its value once it is moved) */
    ui.force = 1;
}
static int jr_active(void)
{
    return jr_track() && UI_HOME && !ui.menu && !ui.confirm && !UI_LAYER && !UI_LY && !name_on();
}
static int32_t jr_rtype(void)          /* JR_RTN's: the one set (model, size, damping), else the first of its model */
{
    int32_t r, first = -1;
    for (r = 0; r < JR_NRT; r++) {
        if (song.g[G_RTYPE] != JR_RTG[r])
            continue;
        if (first < 0)
            first = r;
        if (song.g[G_RDAMP] == JR_RDP[r])     /* (REV TIME moves the size: the damping tells them apart) */
            return r;
    }
    return first < 0 ? 0 : first;
}
static int jr_pwm_lfo(const track_t *t) { return t->p[P_LD_SHP] != 0; }   /* (J-106) PWM in LFO mode */

/* group g's presets: how many (U: its 32 slots; an engine not in the build: none) */
static uint32_t yg_count(uint32_t g)
{
    const yei_group_t *G = &YEI_GROUPS[g % YEI_NGRP];
    uint32_t n;
    if (g >= YEI_NGRP)
        return 0;
    if (g == YEI_GU)
        return JR_NUSER;
    if (G->engi >= NENGINES)
        return 0;
    n = ENGINES[G->engi]->npresets;
    n = n > G->first ? n - G->first : 0u;
    if (G->count && n > G->count)
        n = G->count;
    return n < YEI_GSIZE ? n : YEI_GSIZE;
}

/* the patch the track plays: its preset number (yei_panel.h), YEI_NONE for a sound from elsewhere */
static uint32_t jr_cur(const track_t *t)
{
    uint32_t g, e = eng_idx(t->eng_req);
    if (t->user && t->user <= JR_NUSER)
        return YEI_GU * YEI_GSIZE + t->user - 1u;
    for (g = 0; g < YEI_NGRP; g++)
        if (g != YEI_GU && YEI_GROUPS[g].engi == e && t->preset >= YEI_GROUPS[g].first && t->preset - YEI_GROUPS[g].first < yg_count(g))
            return g * YEI_GSIZE + t->preset - YEI_GROUPS[g].first;
    return YEI_NONE;
}
/* patch idx's name (b holds 17); 0: no such patch (an empty U slot, past a group's presets) */
static int jr_name_of(uint32_t idx, char *b)
{
    uint32_t g = idx / YEI_GSIZE, l = idx % YEI_GSIZE;
    if (idx < YEI_NPRESET && g != YEI_GU && l < yg_count(g)) {
        str_cpy(b, ENGINES[YEI_GROUPS[g].engi]->presets[YEI_GROUPS[g].first + l].name, 17);
        return 1;
    }
    if (idx < YEI_NPRESET && g == YEI_GU && jr_user_info(l, b))
        return 1;
    str_cpy(b, "-", 17);
    return 0;
}
/* ---- Yei 0.3: the lists the player sees (no groups, no banks) ----
 * Each synth's presets numbered 1..N in a row: J-106 its groups A B C D in that order (1..256), J-MINI M, J-PRO P,
 * J-FISA O, J-C80 E; the user's sounds (U) their own list, USER 1..32 (an empty slot skipped by < / >). Underneath the
 * preset numbers stay group * 64 + bank * 8 + n (the store's keys, the < / > order, the session): only what the
 * player sees and steps through changed. (JR_LIST_G / JR_LIST_G1 below) */
#define JR_NLIST 12u
_Static_assert(NELEM(jr_last) == JR_NLIST, "one last-played preset a list");
_Static_assert(P5_N == YEI_NAT_P5 && NELEM(POLYMOD_PRESETS) == YEI_NAT_P5 + YEI_NAT_N, "J-PRO: the original's programs first (yei_store.h)");
enum { JR_L106, JR_LMINI, JR_LPRO, JR_LFISA, JR_LC80, JR_LCZ1, JR_LB3, JR_LBEAT, JR_LJ8, JR_LDX7, JR_LOBX, JR_LUSER };   /* (JR_LUSER: J-FAV) */
/* list l: the groups JR_LIST_G[l] .. JR_LIST_G1[l] - 1 (0.4: J-CZ1's Z and J-B3's H come after U in the numbers, before
 * USER in the lists) */
static const uint8_t JR_LIST_G[JR_NLIST] = {YEI_GA, YEI_GM, YEI_GP, YEI_GO, YEI_GE, YEI_GZ, YEI_GH, YEI_GR, YEI_GJ, YEI_GQ, YEI_GX, YEI_GU};
static const uint8_t JR_LIST_G1[JR_NLIST] = {YEI_GM, YEI_GP, YEI_GO, YEI_GE, YEI_GU, YEI_GH, YEI_GR, YEI_GJ, YEI_GX, YEI_NGRP, YEI_GQ, YEI_GZ};   /* (J-BEAT's
                                             * R .. the end: T, 0.5's J-TAPE, empty) */
static const char *const JR_SYN_NAME[JR_NLIST] = {"Yei 106", "Yei MINI", "Yei PRO", "Yei FISA", "Yei C80", "Yei CZ1", "Yei B3", "J-BEAT",
                                                  "Yei 8", "Yei DX7", "Yei OBX", "Yei FAV"};   /* (as the player reads them: JJ, 26-Dec) */
static uint32_t jr_list_of(uint32_t idx)               /* the list preset number idx is in */
{
    uint32_t l, g = idx / YEI_GSIZE;
    for (l = 0; l < JR_NLIST; l++)
        if (g >= JR_LIST_G[l] && g < JR_LIST_G1[l])
            return l;
    return JR_LUSER;
}
static uint32_t jr_list_len(uint32_t l)                /* its presets (USER: its 32 slots, empty or not) */
{
    uint32_t g, n = 0;
    for (g = JR_LIST_G[l % JR_NLIST]; g < JR_LIST_G1[l % JR_NLIST]; g++)
        n += yg_count(g);
    return n;
}
static uint32_t jr_lin(uint32_t idx)                   /* its number in its list, from 0 (J-106's C11: 128; 0.3.1: */
{                                                       /* J-MINI's and J-PRO's INIT the 24th, yei_nat_pos) */
    uint32_t g, n = yei_nat_pos(idx) % YEI_GSIZE;
    for (g = JR_LIST_G[jr_list_of(idx)]; g < idx / YEI_GSIZE; g++)
        n += yg_count(g);
    return n;
}
static uint32_t jr_list_at(uint32_t l, uint32_t n)     /* the n-th (from 0) of list l, YEI_NONE past its last */
{
    uint32_t g;
    for (g = JR_LIST_G[l % JR_NLIST]; g < JR_LIST_G1[l % JR_NLIST]; g++) {
        if (n < yg_count(g))
            return yei_nat_at(g * YEI_GSIZE + n);
        n -= yg_count(g);
    }
    return YEI_NONE;
}
/* the list of what track t plays: its preset's; a sound from elsewhere: its engine's synth */
static uint32_t jr_list_cur(const track_t *t)
{
    uint32_t g, cur = jr_cur(t), e = eng_idx(t->eng_req);
    if (cur != YEI_NONE)
        return jr_list_of(cur);
    for (g = 0; g < YEI_NGRP; g++)
        if (g != YEI_GU && YEI_GROUPS[g].engi == e && yg_count(g))
            return jr_list_of(g * YEI_GSIZE);
    return JR_L106;
}
/* the preset's number as the player sees it: "12" (its synth's list), "FAV 14" (J-FAV); "-" none (b holds 12) */
static void jr_label(uint32_t idx, char *b)
{
    if (idx >= YEI_NPRESET) {
        str_cpy(b, "-", 2);
        return;
    }
    b[0] = 0;
    if (jr_list_of(idx) == JR_LUSER)
        str_cpy(b, "FAV ", 5);
    fmt_int(b + str_len(b), (int32_t)jr_lin(idx) + 1);
}
/* "9-16": page pg (from 0) of a list of n */
static void jr_range(char *b, uint32_t pg, uint32_t n)
{
    uint32_t a = pg * 8u + 1u, z = pg * 8u + 8u;
    fmt_int(b, (int32_t)a);
    str_cpy(b + str_len(b), "-", 2);
    fmt_int(b + str_len(b), (int32_t)(z < n ? z : n));
}

/* the knob j of the page shown (0: an empty one) */
static const yei_knob_t *jr_knob(uint32_t j)
{
    const yei_panel_t *pn = jr_pn();
    const yei_knob_t *k;
    if (!pn || j >= 8u)
        return 0;
    k = &jr_pgp(pn)->k[j];
    return k->lab && k->lab[0] ? k : 0;
}
static uint32_t jr_npage(const yei_panel_t *pn)
{
    uint32_t n = 0;
    while (n < YEI_NPG && pn->pg[n].name)
        n++;
    return n ? n : 1u;
}

/* a value as the Juno's panel reads: v in [lo, hi] as 0.0 .. 10.0 (b holds 8) */
static void jr_fmt10(char *b, int32_t v, int32_t lo, int32_t hi)
{
    int32_t t = hi > lo ? ((clamp(v, lo, hi) - lo) * 200 / (hi - lo) + 1) / 2 : 0;   /* tenths, rounded */
    fmt_int(b, t / 10);
    b += str_len(b);
    *b++ = '.';
    *b++ = (char)('0' + t % 10);
    *b = 0;
}
/* .. a signed one: -10.0 .. +10.0, 0 at 0 */
static void jr_fmt10s(char *b, int32_t v, int32_t lo, int32_t hi)
{
    if (v > 0 && hi > 0)
        *b++ = '+', jr_fmt10(b, v, 0, hi);
    else if (v < 0 && lo < 0)
        *b++ = '-', jr_fmt10(b, -v, 0, -lo);
    else
        str_cpy(b, "0.0", 4);
}
/* the fader moved and its value: the envelope view (jr_draw) shows them */
static void jr_say10(const char *name, int32_t v, int32_t lo, int32_t hi)
{
    jr_fmt10(jr_val, v, lo, hi);
    str_cpy(jr_name, name, sizeof jr_name);
}

static void jr_put(track_t *t, uint32_t id, int32_t v)
{
    if (t->p[id] == v)
        return;
    t->p[id] = (int16_t)v;
    (void)motion_capture(t, id, (int16_t)v);
    jr_dirty = 1;
    jr_dirty_of = (uint16_t)jr_cur(t);
    /* (0.7, JJ: the knobs felt late) no ui.force here: every part of the screen draws again when what it shows
     * changes (its own hash), and a round knob's value redraws its cell alone (jr_draw_center) */
}
static void yei_touch(track_t *t)
{
    jr_dirty = 1;
    jr_dirty_of = (uint16_t)jr_cur(t);
}
/* (the panels' pads: yei_panels_*.c) a track parameter set, the patch marked changed */
static void yei_put(track_t *t, uint32_t id, int32_t v) { jr_put(t, id, v); ui.force = 1; }
/* (the panels' momentary SEQ / SEQ PLAY functions) a value held for a moment: not an edit of the patch (no asterisk,
 * nothing recorded), the value before back on the release */
static void yei_put_moment(track_t *t, uint32_t id, int32_t v)
{
    if (id < P_COUNT && t->p[id] != v) {
        t->p[id] = (int16_t)v;
        ui.force = 1;
    }
}
static void jr_seq_cancel_all(void);   /* (below: SEQ / SEQ PLAY held let go first, before a load or a save) */

/* the knobs' acceleration, the Jr-106's own (the SMK-37's knobs: ~23 detents a turn). By the time a detent takes
 * (smoothed over the last few): a click at a time (160 ms or more) moves one step, the finest; faster, the steps per
 * detent grow evenly up to 8 at 40 ms: a turn in ~1.8 s (80 ms a detent, x 5.7) covers a 0..127 value, 1.5 s a bit
 * more, 2.5 s about 60 %. Scaled to the value's range (the same turn covers ENV's 0..64 and VOLUME's 0..1023), the
 * fractions kept (no rounding lost on a slow turn); a pause (400 ms) or a reversal starts over at one step */
#define JR_KNEW 400u
static uint32_t jr_kms[8];             /* the ms of each knob's last detent */
static uint16_t jr_kper[8];            /* its ms a detent (smoothed; JR_KNEW: a new turn) */
static int32_t jr_kfrac[8];            /* the step's fraction carried over (Q8) */
static int32_t jr_kaccel(uint32_t j, int32_t s, int32_t range)
{
    uint32_t now = fm1_ms, a = (uint32_t)(s < 0 ? -s : s), per;
    int32_t m8, q, n;
    j &= 7u;
    if (!s)
        return 0;
    per = jr_kms[j] && now - jr_kms[j] < JR_KNEW ? (now - jr_kms[j]) / a : JR_KNEW;
    if (per >= JR_KNEW || (jr_kfrac[j] > 0 && s < 0) || (jr_kfrac[j] < 0 && s > 0)) {
        jr_kper[j] = JR_KNEW;                            /* a new turn, or turned back */
        jr_kfrac[j] = 0;
    } else
        jr_kper[j] = (uint16_t)(jr_kper[j] >= JR_KNEW ? per : (jr_kper[j] + 3u * per) / 4u);
    jr_kms[j] = now;
    per = jr_kper[j];
    m8 = per >= 160u ? 256 : per <= 40u ? 2048 : 256 + (int32_t)(160u - per) * 1792 / 120;   /* Q8: x1 .. x8 */
    q = s * m8 * range / 127 + jr_kfrac[j];
    n = q / 256;                                        /* (towards 0: the fraction keeps the sign of the turn) */
    jr_kfrac[j] = q - n * 256;
    if (!n && per >= 160u)
        n = s > 0 ? 1 : -1;                             /* (a click at a time always moves) */
    return n;
}

/* the knobs' values glide: a jump of several steps (a fast turn) reaches its target at JR_GLR steps a ms (~25 ms for
 * 6), so FREQ and the rest sweep instead of stepping. The target is what the screen shows and what the next turn
 * starts from; another patch drops what is left (jr_cur) */
#define JR_GLR 77                      /* Q8 steps a ms: 0.3 */
static struct { uint8_t on, id; int16_t to; } jr_gl[4];
static uint16_t jr_gl_of = 0xFFFF;
static uint32_t jr_gl_ms;
static int32_t jr_gl_acc;
static int32_t jr_target(const track_t *t, uint32_t id)
{
    uint32_t k;
    for (k = 0; k < 4u; k++)
        if (jr_gl[k].on && jr_gl[k].id == id && jr_gl_of == jr_cur(t))
            return jr_gl[k].to;
    return t->p[id];
}
static void jr_glide_flush(track_t *t)                  /* every value at its target now (WRITE: as the screen says) */
{
    uint32_t k;
    for (k = 0; k < 4u; k++)
        if (jr_gl[k].on) {
            if (jr_gl_of == jr_cur(t))
                jr_put(t, jr_gl[k].id, jr_gl[k].to);
            jr_gl[k].on = 0;
        }
}
static void jr_glide(track_t *t, uint32_t id, int32_t v)
{
    uint32_t k, f = 4u;
    if (jr_gl_of != jr_cur(t)) {
        for (k = 0; k < 4u; k++)
            jr_gl[k].on = 0;
        jr_gl_of = (uint16_t)jr_cur(t);
    }
    for (k = 0; k < 4u; k++) {
        if (jr_gl[k].on && jr_gl[k].id == id)
            break;
        if (!jr_gl[k].on && f == 4u)
            f = k;
    }
    if (k == 4u) {
        if (f == 4u) {                                  /* (four at once: the first one lands now) */
            jr_put(t, jr_gl[0].id, jr_gl[0].to);
            f = 0;
        }
        k = f;
    }
    if (!jr_gl[0].on && !jr_gl[1].on && !jr_gl[2].on && !jr_gl[3].on)
        jr_gl_ms = fm1_ms, jr_gl_acc = 0;
    jr_gl[k].on = 1;
    jr_gl[k].id = (uint8_t)id;
    jr_gl[k].to = (int16_t)v;
    jr_dirty = 1;
    jr_dirty_of = (uint16_t)jr_cur(t);
}
/* a sound of an engine of before (engines.c yei_today) that no load brought, an editor's values one by one: once they have
 * been still for 250 ms (its mark may come before the rest). Every pass of jr_poll */
static void jr_today(void)
{
    static uint32_t at, sig;
    track_t *t = TSEL;
    uint32_t e = eng_idx(t->eng_req), s;
    if (!yei_past(t->p, e)) {
        sig = 0;
        return;
    }
    s = track_sig(t) | 1u;
    if (s != sig) {
        sig = s, at = fm1_ms;
        return;
    }
    if (fm1_ms - at < 250u)
        return;
    fm1_irq_off();
    (void)yei_today(t->p, e);
    fm1_irq_on();
    sync_reload = 1;
    ui.force = 1;
}
static void jr_glide_run(void)                          /* every pass of jr_poll */
{
    track_t *t = TSEL;
    uint32_t k, now = fm1_ms;
    int32_t n;
    if (!(jr_gl[0].on | jr_gl[1].on | jr_gl[2].on | jr_gl[3].on))
        return;
    if (jr_gl_of != jr_cur(t)) {                        /* another patch: nothing left to glide */
        for (k = 0; k < 4u; k++)
            jr_gl[k].on = 0;
        return;
    }
    jr_gl_acc = clamp(jr_gl_acc + (int32_t)(now - jr_gl_ms) * JR_GLR, 0, 40 << 8);   /* (0.7: 8 before: a slow pass, the screen drawn, held the value back) */
    jr_gl_ms = now;
    n = jr_gl_acc >> 8;
    if (!n)
        return;
    jr_gl_acc &= 255;
    for (k = 0; k < 4u; k++)
        if (jr_gl[k].on) {
            int32_t c = t->p[jr_gl[k].id], st = clamp(jr_gl[k].to - c, -n, n);
            jr_put(t, jr_gl[k].id, c + st);
            if (c + st == jr_gl[k].to)
                jr_gl[k].on = 0;
        }
}

/* the range a knob turns a track parameter through: show 2 (signed) the whole; else from 0 (a depth, signed
 * underneath, one way only) */
static int32_t jr_lo(const param_desc_t *d, uint32_t show) { return show >= 2u || d->min > 0 ? d->min : 0; }   /* (4 too: QA Y70-02) */

/* a track parameter: s detents (accelerated, knob j); a continuous one glides there */
static void jr_step(track_t *t, uint32_t id, int32_t s, uint32_t j, uint32_t show)
{
    const param_desc_t *d = track_desc(t, id);
    int32_t lo = jr_lo(d, show);
    int32_t v = clamp(jr_target(t, id) + (d->fmt == F_ENUM ? s : jr_kaccel(j, s, d->max - lo)), lo, d->max);
    if (d->fmt == F_ENUM) {
        while (enum_orig(d, v) != v && v + (s > 0 ? 1 : -1) >= lo && v + (s > 0 ? 1 : -1) <= d->max)
            v += s > 0 ? 1 : -1;                        /* (0.5: a retired alias stepped over: J-BEAT's KIT 1..3) */
        if (enum_orig(d, v) != v)
            return;
        jr_put(t, id, v);
    }
    /* (0.7, JJ: J-PRO's A PULSE WIDTH came up to half a second late, B's at once) the engine takes the width there
     * sample by sample: no glide here */
    else if (id == P_ED_FX && t->engine == ENGI_POLYMOD)
        jr_put(t, id, v);
    else
        jr_glide(t, id, v);
}
/* a global parameter (the delay's settings): the same, on song.g */
static void jr_gstep(uint32_t id, int32_t s, uint32_t j)
{
    const param_desc_t *d = &GP[id];
    song.g[id] = (int16_t)clamp(song.g[id] + (d->fmt == F_ENUM ? s : jr_kaccel(j, s, d->max - d->min)), d->min, d->max);
}

/* J-PRO's CUTOFF: the knob goes to the original's 0.0 and 10.0, past the value's two ends (PRO_CUTP, eng_polymod.c) */
static void jr_pro_cut(track_t *t, int32_t s, uint32_t j)
{
    int32_t off = pro_cutoff(t->p), e = jr_target(t, P_E6), n;
    int16_t was = t->p[P_E6];
    t->p[P_E6] = (int16_t)e;                            /* (the steps more count over a CUTOFF going to that end) */
    n = pro_cutn(t->p);
    t->p[P_E6] = was;
    n = clamp(e + n + jr_kaccel(j, s, 127), -clamp(off, 0, 40), clamp(148 - off, 127, 167));
    if (pro_cutp(t->p, n) != t->p[PRO_CUTP])
        jr_put(t, PRO_CUTP, pro_cutp(t->p, n));
    jr_glide(t, P_E6, clamp(n, 0, 127));
}
/* .. its filter envelope's DECAY or RELEASE in a sound whose 127 is the original's 7.8 (PRO_LONG): the first step past it
 * goes on from there on the original's law, to 10 */
static void jr_pro_long(track_t *t, uint32_t id, int32_t s)
{
    if (s <= 0 || jr_target(t, id) < 127 || PRO_LONG(t->p, id))
        return;
    jr_glide_flush(t);
    jr_put(t, PRO_FAP, (t->p[PRO_FAP] == 127 ? 0 : t->p[PRO_FAP]) | PRO_LBIT(id));
    jr_put(t, id, 98);                                  /* (98 x 165 / 127: the same 127 of ENV_EXP) */
}
static void jr_turn(uint32_t j, int32_t s)
{
    track_t *t = TSEL;
    const yei_knob_t *k = jr_knob(j);
    if (!k)
        return;                                         /* (an empty knob) */
    jr_light(j);
    if (jr_pk)                                          /* (0.7.4: the pads shown by a pad: the knob's page again) */
        jr_pk = jr_pads = 0, ui.force = 1;
    jr_view_t = 0;                                      /* (the bars again, at once) */
    if (k->param < P_COUNT)
        ml_knob(t, k->param);                           /* (MIDI LEARN: the knob's parameter picked) */
    else if (YEI_IS_OWN(k->param) && jr_pn() && jr_pn()->kparam)
        ml_knob(t, jr_pn()->kparam(k->param));          /* (QA Y70-08: a panel's own knob, by the parameter it says) */
    if (jr_arpg && k->param < P_COUNT) {                /* (0.7.6) the arpeggio's: not the preset's (no EDITED), at once */
        const param_desc_t *d = track_desc(t, k->param);
        int32_t r = d->max - d->min;
        yei_put_moment(t, k->param, clamp(t->p[k->param] + (r >= 48 ? jr_kaccel(j, s, r) : s > 0 ? 1 : -1), d->min, d->max));
        return;
    }
    switch (k->param) {
    case YEI_K_ENV: {                                   /* ENV: the amount; its sign is the ENV +/- pad */
        int32_t e = jr_target(t, P_ED_FLT), neg = e < 0, m = neg ? -e : e;
        m = clamp(m + jr_kaccel(j, s, 64), 0, neg ? 64 : 63);
        jr_glide(t, P_ED_FLT, neg ? -m : m);
        return;
    }
    case YEI_K_VOLUME:                                  /* VOLUME: the overall level (smk_input.h smk_master) */
        smk_master = clamp(smk_master + jr_kaccel(j, s, 1023), 0, 1023);
        return;
    case YEI_K_REVTYPE: {                               /* REV TYPE: ROOM HALL SPRING, size and damping fixed */
        int32_t r = clamp(jr_rtype() + (s > 0 ? 1 : -1), 0, JR_NRT - 1);
        if (r == jr_rtype()) return;                    /* no other type that way (or one type only): REV TIME stays */
        song.g[G_RTYPE] = JR_RTG[r];
        song.g[G_RSIZE] = JR_RSZ[r];
        song.g[G_RDAMP] = JR_RDP[r];
        return;
    }
    case YEI_K_REVTIME: jr_gstep(G_RSIZE, s, j); return;
    case YEI_K_DLYTYPE: jr_gstep(G_JDTYPE, s > 0 ? 1 : -1, j); return;
    case YEI_K_DLYTIME: jr_gstep(G_JDTIME, s, j); return;
    case YEI_K_DLYREP: jr_gstep(G_JDINT, s, j); return;
    case YEI_K_BPM:                                     /* BPM: the tempo; an external clock leads, said so */
        if (song.g[G_CLOCK])
            ui_message("CLOCK IS EXT");
        else
            song.g[G_BPM] = (int16_t)clamp(song.g[G_BPM] + jr_kaccel(j, s, 200), GP[G_BPM].min, GP[G_BPM].max);
        jr_bpm_ms = fm1_ms, jr_bpm_on = 1;              /* (0.7.6, JJ) pad 16 beats the tempo for a while: jr_pad_leds */
        return;
    case YEI_K_TUNE:                                    /* TUNE: global, in cents */
        song.g[G_TUNE] = (int16_t)clamp(song.g[G_TUNE] + jr_kaccel(j, s, 100), GP[G_TUNE].min, GP[G_TUNE].max);
        return;
    case YEI_K_PWM:                                     /* PWM: the width (MAN) or the LFO depth (LFO) */
        jr_step(t, jr_pwm_lfo(t) ? P_LD_SHP : P_E1, s, j, 0);
        return;
    case YEI_K_W2: {                                    /* J-MINI OSC 2 WAVE: the wave alone, its interval kept */
        int32_t w = t->p[P_E1];
        jr_put(t, P_E1, (w & ~3) | clamp((w & 3) + s, 0, 3));
        return;
    }
    default:
        if (k->param == P_E6 && eng_idx(t->eng_req) == ENGI_TONE && (s > 0 ? t->p[P_E6] < 127 : t->p[P_E6] > 0))
            b3_up(t->p);                                /* (J-B3's DRIVE, as its panel's others) */
        if (k->param == P_E6 && eng_idx(t->eng_req) == ENGI_POLYMOD)
            jr_pro_cut(t, s, j);
        else if (k->param == PM_FATK && eng_idx(t->eng_req) == ENGI_POLYMOD) {   /* (0.7.4) F-ATTACK past the value's 127:
                                                         * PRO_FAP, the steps more (eng_polymod.c) */
            int32_t e = jr_target(t, PM_FATK), n = PRO_FAN(t->p);
            int32_t c = clamp(e + (e == 127 ? n : 0) + jr_kaccel(j, s, 127), 0, 154);
            if (c > 127 || n)
                jr_put(t, PRO_FAP, (t->p[PRO_FAP] == 127 ? 0 : t->p[PRO_FAP] & 96) | (c > 127 ? c - 127 : 0));
            jr_glide(t, PM_FATK, c > 127 ? 127 : c);
        }
        else if (k->param < P_COUNT) {
            if ((k->param == PM_FDEC || k->param == PM_FREL) && eng_idx(t->eng_req) == ENGI_POLYMOD)
                jr_pro_long(t, k->param, s);
            if ((k->param == P_E4 || k->param == PRO_PMB) && eng_idx(t->eng_req) == ENGI_POLYMOD) {
                int16_t v[3];                           /* (0.7.6, QA Y75-3) a saved sound of before: POLY-MOD's two */
                if (pro_newform(t->p, v))               /* amounts on their knobs before one turns (yei_panels_five.c */
                    jr_put(t, PRO_PMB, v[0]), jr_put(t, P_E4, v[1]), jr_put(t, PRO_PMDST, v[2]);   /* yf_new) */
            }
            jr_step(t, k->param, s, j, k->show);
        }
        else if (YEI_IS_OWN(k->param) && jr_pn() && jr_pn()->kturn)
        {                                               /* (JJ: WHEEL-MOD's MIX took many turns: a panel's own knob over a
                                                         * wide value turns as the others do, faster when turned fast) */
            uint32_t q = jr_pn()->kparam ? jr_pn()->kparam(k->param) : P_COUNT;
            const param_desc_t *d = q < P_COUNT ? param_desc_of(t->eng_req % NENGINES, q) : 0;
            jr_pn()->kturn(t, k->param, d && d->max - d->min >= 48 ? jr_kaccel(j, s, d->max - d->min) : s);
        }
        return;
    }
}

/* knob j of the page shown: its name and value as the screen says them (n holds 16, v 24); -> 0..100, its bar */
#define JR_KN 24u                       /* a knob's name, as its panel prints it ("INITIAL BRILLIANCE") */
static int32_t jr_kshow(uint32_t j, char *n, char *v)
{
    const track_t *t = TSEL;
    const yei_knob_t *k = jr_knob(j);
    const param_desc_t *d;
    const char *unit;
    uint32_t id;
    int32_t x, lo;
    n[0] = v[0] = 0;
    if (!k)
        return 0;
    str_cpy(n, k->name ? k->name : k->lab, JR_KN);
    if (jr_pn() && jr_pn()->kshow && (x = jr_pn()->kshow(t, k->param, v)) >= 0)
        return x;
    switch (k->param) {
    case YEI_K_ENV:
        x = jr_target(t, P_ED_FLT);
        if (x < 0)
            str_cpy(n + str_len(n), " -", JR_KN - str_len(n));
        {
            int32_t mx = x < 0 ? 64 : 63;               /* (the full travel either way reads 10.0: + 63, - 64) */
            x = x < 0 ? -x : x;
            jr_fmt10(v, x, 0, mx);
            return clamp(x, 0, mx) * 100 / mx;
        }
    case YEI_K_VOLUME:
        jr_fmt10(v, smk_master, 0, 1023);
        return clamp(smk_master, 0, 1023) * 100 / 1023;
    case YEI_K_BPM:
        fmt_int(v, song.g[G_BPM]);
        return (song.g[G_BPM] - 40) / 2;
    case YEI_K_REVTYPE:
        str_cpy(v, JR_RTN[jr_rtype()], 24);
        return JR_NRT > 1 ? jr_rtype() * 100 / (JR_NRT > 1 ? JR_NRT - 1 : 1) : 0;
    case YEI_K_DLYTYPE: case YEI_K_DLYTIME: case YEI_K_DLYREP: case YEI_K_REVTIME: case YEI_K_TUNE:
        id = k->param == YEI_K_REVTIME ? G_RSIZE : k->param == YEI_K_DLYTYPE ? G_JDTYPE : k->param == YEI_K_DLYTIME ? G_JDTIME :
             k->param == YEI_K_DLYREP ? G_JDINT : G_TUNE;
        d = &GP[id];
        x = clamp(song.g[id], d->min, d->max);
        if (d->fmt == F_ENUM && d->names) {
            str_cpy(v, d->names[x], 24);                /* (the whole name: PING-PONG, not PING-) */
        } else if (d->fmt == F_ENUM || id == G_TUNE) {
            param_format(d, x, v, &unit);
            str_cpy(v + str_len(v), unit, 24 - str_len(v));
        } else
            jr_fmt10(v, x, d->min, d->max);
        return d->max > d->min ? (x - d->min) * 100 / (d->max - d->min) : 0;
    case YEI_K_W2:                                      /* (WAV2's first four names: the waves alone) */
        x = t->p[P_E1] & 3;
        param_format(track_desc(t, P_E1), x, v, &unit);
        return x * 100 / 3;
    case YEI_K_PWM:
        if (jr_pwm_lfo(t))
            str_cpy(n + str_len(n), " LFO", 16 - str_len(n));
        id = jr_pwm_lfo(t) ? P_LD_SHP : P_E1;
        d = track_desc(t, id);
        lo = jr_lo(d, 0);
        break;
    default:
        if (k->param >= P_COUNT)
            return 0;
        id = k->param;
        d = track_desc(t, id);
        lo = jr_lo(d, k->show);
        break;
    }
    x = clamp(jr_target(t, id), lo, d->max);
    if ((id == P_E4 || id == PRO_PMB) && eng_idx(t->eng_req) == ENGI_POLYMOD) {
        int16_t nf[3];                                  /* (0.7.6, QA Y76-1) a sound of before the two POLY-MOD knobs: */
        if (pro_newform(t->p, nf))                      /* each shows the amount it will have at its first turn (the */
            x = clamp(id == P_E4 ? nf[1] : nf[0], lo, d->max);   /* source the sound's route names), nothing written */
    }
    if (d->fmt == F_ENUM || k->show == 1u || k->show == 3u) {   /* the engine's names (3: signed, e.g. -7 ST) */
        param_format(d, x, v, &unit);
        str_cpy(v + str_len(v), unit, 24 - str_len(v));
    } else if (k->show == 2u)
        jr_fmt10s(v, x, lo, d->max);
    else
        jr_fmt10(v, x, lo, d->max);
    if ((k->show == 2u || k->show == 3u) && lo < 0 && d->max > 0)   /* signed: 50 at 0 */
        return x >= 0 ? 50 + x * 50 / d->max : 50 - x * 50 / lo;
    return d->max > lo ? (x - lo) * 100 / (d->max - lo) : 0;
}

/* the 8 knobs: K1 (the HAL's virtual MASTER pot, free while the Jr-106 is active) and K2..K8 by their roles */
static void jr_knobs(void)
{
    static const uint8_t ROLE[8] = {EN_SELECT, EN_SELECT, EN_ALGO, EN_PRESET, EN_K1, EN_K2, EN_K3, EN_K4};
    uint32_t j;
    for (j = 0; j < 8u; j++) {
        int32_t s = j ? panel_enc(ROLE[j]) : fm1_enc_take(SMK_ENC_MASTER);
        if (!s)
            continue;
        if (jr_write)                                   /* (0.4, QA UI-06: WRITE saved what a knob changed unseen: */
            continue;                                   /* the knobs wait; in PATCH a knob leaves the list for the */
        if (jr_patch) {                                 /* bars, so what it does shows) */
            jr_patch = 0;
            ui.force = 1;
        }
        jr_turn(j, s);                                  /* (jr_kaccel: the Jr-106's own acceleration) */
    }
}

/* the first knob of the page that is not empty */
static uint8_t jr_first_knob(void)
{
    uint32_t j;
    for (j = 0; j < 8u && !jr_knob(j); j++)
        ;
    return (uint8_t)(j & 7u);
}
/* another synth (JJ, 25-Dec: the page stays): the page of the same things, by what it holds and not by its number, OSC ->
 * OSC, FILTER -> FILTER, FX -> FX; none there: the one it opens on. What is looked for is the last page chosen by hand
 * (jr_kind, taken while a synth is on: jr_page_kind), so a synth without a FILTER on the way does not lose it. PADS, PARA's
 * list and the arpeggio's page stay as they are (0.3.1, JJ: PADS stays, its knobs the FX's, as when reached from FX) */
enum { JR_KNONE, JR_KOSC, JR_KFLT, JR_KMOD, JR_KMIX, JR_KFX };
static uint8_t jr_kind, jr_kat = 0xFF;                  /* .. and the page it was taken from (0xFF: none yet) */
static uint8_t jr_kind_of(const yei_panel_t *pn, uint32_t pg)
{
    static const char K[] = "\1DCO\1OSC\1VCO\1LINES\1FM\1VOICES\1BARS\1KIT\2VCF\2FILTER\3CTRL\3MOD\3VIB\3EFFECT\3LFO\4MIXER\4MIX\4MAIN\5FX\6";
    const char *n = pn->pg[pg % YEI_NPG].name, *k = K;
    uint32_t i;
    while (n && *k < 6) {
        for (i = 1; n[i - 1u] && k[i] == n[i - 1u]; i++)
            ;
        if (!n[i - 1u] && k[i] < 7)
            return (uint8_t)*k;
        for (k++; *k >= 7; k++)
            ;
    }
    return JR_KNONE;
}
static void jr_page_kind(const yei_panel_t *pn)         /* every pass: a page chosen by hand -> its kind */
{
    if (pn && jr_page != jr_kat) {
        jr_kat = jr_page;
        jr_kind = jr_kind_of(pn, jr_page);
    }
}
static void jr_page_for(const yei_panel_t *pn)
{
    uint32_t i;
    jr_page = pn ? pn->page0 : 0u;
    if (pn && jr_pads)
        jr_page = (uint8_t)jr_fxp();
    else if (pn && jr_kind)
        for (i = 0; i < jr_npage(pn); i++)
            if (jr_kind_of(pn, i) == jr_kind) {
                jr_page = (uint8_t)i;
                break;
            }
    jr_kat = jr_page;                                   /* (taken here: not a choice by hand) */
    jr_hot = jr_first_knob();
}
/* KNOB BANK: 1 -> 2 -> FX -> PADS -> 1. The PADS page keeps the page before it and its knob (the knobs edit
 * it) */
static void jr_page_next(void)
{
    const yei_panel_t *pn = jr_pn();
    if (jr_arpg) {                                      /* (0.7.6) the arpeggio's page: KNOB BANK, the page as before */
        jr_arpg = 0;
        jr_pads = jr_pk = 0;
        jr_hot = jr_first_knob();
        ui_say("KNOBS: ", jr_pgname(pn, jr_page));
        ui.force = 1;
        return;
    }
    if (jr_plv) {                                       /* (0.5, JJ) PARA's list stays: KNOB BANK picks the page the knobs
                                                         * edit, highlighted in it, 1 -> 2 -> FX -> 1 (no PADS); PARA,
                                                         * PATCH or SYNTH close it */
        jr_page = (uint8_t)((jr_page + 1u) % jr_npage(pn));
        jr_hot = jr_first_knob();
        ui_say("KNOBS: ", jr_pgname(pn, jr_page));
        ui.force = 1;
        return;
    }
    if (jr_pk)                                          /* (0.7.4: the pads shown by a pad: KNOB BANK as from its own page) */
        jr_pk = jr_pads = 0;
    if (!jr_pads && jr_page + 1u >= jr_npage(pn)) {
        jr_pads = 1;
        jr_plv = 0;
        ui_message("KNOBS: PADS");
        return;
    }
    jr_page = (uint8_t)(jr_pads ? 0u : jr_page + 1u);
    jr_pads = 0;
    jr_plv = 0;                                         /* (the list: KNOB BANK leaves it) */
    jr_hot = jr_first_knob();
    ui_say("KNOBS: ", jr_pgname(pn, jr_page));
}

/* preset idx into the selected track: the user's version when there is one (yei_store_load), else the factory one;
 * a preset of another synth switches the track's engine first (as Felucca's PRESETS: set_engine_of) */
static void jr_apply(uint32_t idx)
{
    track_t *t = TSEL;
    const yei_group_t *G = &YEI_GROUPS[idx / YEI_GSIZE];
    uint32_t pi = G->first + idx % YEI_GSIZE;
    preset_t p;
    char n[16];
    if (eng_idx(t->eng_req) != G->engi)
        set_engine_of(t, G->engi);
    (void)p;
    (void)n;
    apply_preset_to(t, pi);                             /* the factory sound, then its user's version over it (all of */
    if ((idx / YEI_GSIZE >= YEI_GM && idx / YEI_GSIZE < YEI_GR && idx / YEI_GSIZE != YEI_GU) || idx / YEI_GSIZE == YEI_GX)   /* (0.3.1, JJ) J-MINI J-PRO */
        t->p[P_REV] = t->p[P_DLY] = t->p[P_DIST] = 0;   /* J-FISA J-C80 (0.5: J-CZ1 J-B3 too): the originals had no reverb,
                                                         * delay or drive, the sends at 0; (0.5 QA JA-01) J-BEAT keeps its
                                                         * presets' own */
    if (yei_store_edited((uint16_t)idx))                /* its parameters, yei_store_apply) */
        (void)yei_store_apply((uint16_t)idx);
}

/* (0.3.1, JJ) BT SAVE: the first tap asks, the second within 3 s saves (jr_save_here) */
#define JR_SAVE_MS 3000u
static uint32_t jr_save_ms;            /* the first tap's time */
static uint16_t jr_save_of;            /* .. and the preset it was for, + 1 (0: none armed) */

/* load patch idx: a factory one, or a U slot that holds a Yei synth's sound (an empty one says so) */
static uint16_t jr_arm_key_v;          /* (QA YEI-L-02 / L-04) the second tap armed: the pad, PATCH or not, its list and page; 0 none */
static void jr_arm_key_clear(void) { jr_arm_key_v = 0; }
static int jr_gone(uint32_t idx)       /* a J-BEAT number, or a favourite that holds one of its sounds (still in its slot) */
{
    return idx / YEI_GSIZE == YEI_GR || (idx / YEI_GSIZE == YEI_GU && jr_user_beat(idx % YEI_GSIZE));
}
static int jr_load_q(uint32_t idx, int quiet)
{
    char l[24], n[17];
    track_t *t;
    jr_label(idx, l);
    if (idx >= YEI_NPRESET || !jr_name_of(idx, n)) {
        if (!quiet)
            jr_gone(idx) ? ui_message("NO J-BEAT") : ui_say(l, idx >= YEI_NPRESET ? " -" : " EMPTY");
        return 0;
    }
#ifdef JU8_SVC
    pair_before(idx);                                   /* (another synth's: UPPER again, the pair ends) */
#endif
    t = TSEL;
    snd_hold(t);                                        /* (voice.c: several loads in a row below, one sound) */
    jr_seq_cancel_all();                                /* (a SEQ function held: back first, on the patch it was for) */
    {
        uint32_t k;
        for (k = 0; k < 4u; k++)                        /* (the knobs' glides: not into the patch loaded) */
            jr_gl[k].on = 0;
    }
    ypn_drop();                                         /* (0.5: the SEQ switches off with the old preset) */
    if (jr_seq_mw) {
        trk[(jr_seq_mw - 1u) % NTRK].mw = 0;
        jr_seq_mw = 0;
    }
#if BOARD_SMK37 || defined(YEI_WHEELS)
    smk_mod_at = 1;                                     /* (and MODW where the wheel stands) */
#endif
    jr_load_gen++;                                      /* (the faders pick the values up again, also from the same */
    if (idx / YEI_GSIZE != YEI_GU)                      /* number: BACK TO FACTORY, PATCH, RESTORE ALL) */
        jr_apply(idx);
    else if (up_load(idx % YEI_GSIZE) == 0)
        TSEL->user = (uint8_t)(idx % YEI_GSIZE + 1u);
    snd_free(t);
    jr_dirty = 0;
    jr_arm_key_clear();                                 /* (QA YEI-L-02: an armed second tap ends with any load) */
    jr_save_of = 0;                                     /* (0.3.1) and an armed SAVE */
    jr_write = 0;                                       /* (QA 0.3: a load, a PC too, ends WRITE: it would save the
                                                         * sound loaded) */
    jr_plist = (uint8_t)jr_list_of(idx);                /* (PATCH opens on it: its list, its page) */
    jr_ppage = (uint8_t)(jr_lin(idx) / 8u);
    jr_last[jr_plist] = (uint16_t)(idx + 1u);
    ui.force = 1;
    if (!quiet) {
        str_cpy(l + str_len(l), " ", 2);
        ui_say(l, n);
    }
#ifdef JU8_SVC
    pair_after();
#endif
    return 1;
}
static int jr_load(uint32_t idx) { return jr_load_q(idx, 0); }

/* (ui.c midi_pc_poll) a parameter of track t changed outside the panel (a MIDI CC): the patch marked changed as jr_put does (the asterisk), when t is the track the panel shows */
static void jr_mark_edit(const track_t *t)
{
    if (t != TSEL || !jr_track())
        return;
    jr_dirty = 1;
    jr_dirty_of = (uint16_t)jr_cur(t);
    ui.force = 1;
}
/* (ui.c midi_pc_load) MIDI Program Change n on a Yei synth's selected track (Yei 0.3): the n-th preset (from 0: PC 0
 * loads 1) of the list being played (J-106: 1..256, J-MINI 1..24 ..; USER: its n-th slot), as the panel's PATCH loads
 * it (jr_load: the user's version when there is one). A program past the list's last, or an empty USER slot, is
 * ignored. 0: not the panel's (Felucca's own load) */
static int jr_midi_pc(track_t *t, uint32_t n)
{
    uint32_t idx;
    char b[17];
#ifdef JU8_SVC
    if (pair_mode())                                    /* (J-8's pair: the layer the panel shows) */
        t = TSEL;
#endif
    if (t != TSEL || !jr_track())
        return 0;
    if (n > 127u && jr_list_len(jr_list_cur(t)) <= 128u)   /* (QA YEI-D-03) Bank Select on a list of 24 / 32: */
        n &= 127u;                                      /* not used, the PC loads */
    idx = jr_list_at(jr_list_cur(t), n);
    if (idx != YEI_NONE && jr_name_of(idx, b))
        (void)jr_load(idx);
    return 1;
}

/* < / > (and K4 on Felucca's pages), Yei 0.3: the preset before / after within the list being played (round inside
 * it), in the order yei_order_at gives (the web editor's, kept to that list), those that hold one */
static void jr_patch_step(int32_t d)
{
    uint32_t n = yei_order_count(), cur = jr_cur(TSEL), l = jr_list_cur(TSEL), pos, k, idx = YEI_NONE;
    char b[17];
    if (!n)
        return;
    for (pos = 0; pos < n && yei_order_at((uint16_t)pos) != cur; pos++)
        ;
    if (pos == n)                                       /* (not in the order: from its start, or its end) */
        pos = d > 0 ? n - 1u : 0u;
    for (k = 0; k < n; k++) {
        pos = (pos + (d > 0 ? 1u : n - 1u)) % n;
        idx = yei_order_at((uint16_t)pos);
        if (idx < YEI_NPRESET && jr_list_of(idx) == l && jr_name_of(idx, b))
            break;
    }
    if (k < n && idx != cur)                            /* (the list's only one: nothing to step to) */
        jr_load(idx);
}

/* SEQ PLAY / SEQ REC (0.6) and < / > held (JR_LR_HOLD): the previous / next list, J-106 J-MINI J-PRO J-FISA J-C80 J-CZ1 J-B3 J-BEAT J-FAV
 * (round; USER skipped while it holds nothing, a synth missing from the build too). It loads the list's preset played
 * last (jr_last, RAM: from power-on), else its first in the < / > order (yei_store.c: the user's order; 1 as shipped),
 * the list's name shown. jr_synth_of: the list (0..5) being played */
#define JR_LR_HOLD 600u
#if BOARD_SMK37
#define JR_BTN_L SMK_BTN_LEFT
#define JR_BTN_R SMK_BTN_RIGHT
#else
#define JR_BTN_L 2u                                     /* (the host tests: the SMK's bits) */
#define JR_BTN_R 3u
#endif
static uint32_t jr_synth_of(const track_t *t) { return jr_list_cur(t); }
/* the first preset of list s in the < / > order (YEI_NONE: none of it holds one) */
static uint32_t jr_synth_first(uint32_t s)
{
    uint32_t n = yei_order_count(), pos, idx;
    char b[17];
    for (pos = 0; pos < n; pos++) {
        idx = yei_order_at((uint16_t)pos);
        if (idx < YEI_NPRESET && jr_list_of(idx) == s && jr_name_of(idx, b))
            return idx;
    }
    for (pos = 0; pos < jr_list_len(s); pos++)          /* (an order without it: its first that holds one) */
        if (jr_name_of(idx = jr_list_at(s, pos), b))
            return idx;
    return YEI_NONE;
}
/* what list s opens on: its preset played last (still there), else its first */
static uint32_t jr_synth_entry(uint32_t s)
{
    uint32_t idx = jr_last[s % JR_NLIST] ? jr_last[s % JR_NLIST] - 1u : YEI_NONE;
    char b[17];
    if (idx < YEI_NPRESET && jr_list_of(idx) == s && jr_name_of(idx, b))
        return idx;
    return jr_synth_first(s);
}
/* the list after (d 1) / before (d -1) list s that has a preset (s itself if none has); (0.6, JJ) J-FAV empty too:
 * a stop that only says how to fill it (jr_synth_jump) */
static uint32_t jr_synth_step(uint32_t s, int32_t d)
{
    uint32_t k, t = s % JR_NLIST;
    for (k = 0; k < JR_NLIST; k++) {
        t = (t + (d > 0 ? 1u : JR_NLIST - 1u)) % JR_NLIST;
        if (t == JR_LUSER || jr_synth_first(t) != YEI_NONE)
            return t;
    }
    return s;
}
static uint32_t jr_fav_stop;           /* (0.6) 1 + jr_load_gen: jr_synth_jump stopped on an empty J-FAV (the sound unchanged); the
                                        * next step goes on from J-FAV while no other load came in between */
static void jr_synth_jump(int32_t d)
{
    uint32_t s0 = jr_synth_of(TSEL), cur = jr_cur(TSEL), s, idx;
    if (jr_fav_stop == jr_load_gen + 1u)
        s0 = JR_LUSER;
    jr_fav_stop = 0;
    if (cur != YEI_NONE)                                /* (where it was: the list opens there again) */
        jr_last[jr_list_of(cur)] = (uint16_t)(cur + 1u);
    s = jr_synth_step(s0, d);
    idx = jr_synth_entry(s);
    if (s == JR_LUSER && idx == YEI_NONE && s != s0) {  /* (JJ never found the favourites: an empty J-FAV shows) */
        jr_fav_stop = jr_load_gen + 1u;
        ui_message("FAV: HOLD BT");
        return;
    }
    if (s == s0 || idx == YEI_NONE || !jr_load_q(idx, 1))
        return;
    ui.msg_t = 0;                                       /* (what was said was of the synth before) */
    if (s == JR_LUSER)                                  /* (the others: the panel's name, top left, says it) */
        ui_message(JR_SYN_NAME[s]);
}
/* (0.6, Jim) SEQ PLAY + SEQ REC together: straight to J-FAV (its sound played last, else its first), from any synth */
static void jr_fav_jump(void)
{
    uint32_t cur = jr_cur(TSEL), idx;
    jr_fav_stop = 0;
    if (cur != YEI_NONE && jr_list_of(cur) == JR_LUSER) {
        ui_message(JR_SYN_NAME[JR_LUSER]);
        return;
    }
    if (cur != YEI_NONE)
        jr_last[jr_list_of(cur)] = (uint16_t)(cur + 1u);
    idx = jr_synth_entry(JR_LUSER);
    if (idx == YEI_NONE) {
        jr_fav_stop = jr_load_gen + 1u;
        ui_message("FAV: HOLD BT");
        return;
    }
    if (jr_load_q(idx, 1))
        ui_message(JR_SYN_NAME[JR_LUSER]);
}

/* WRITE: the sound as it is now into U slot k, named as the patch it came from */
/* (QA YEI-A-11) a save, BACK TO FACTORY or RESTORE ALL while the transport runs (started by the editor, a DAW's MIDI
 * Start or its clock): there is no sequencer to stop on this keyboard, so it is stopped here first, as the editor's
 * own confirmed save does (the flash erase would silence the audio) */
static void jr_stop_first(void)
{
    uint32_t t0 = fm1_ms;
    if (!transport_busy())
        return;
    transport_req = 2;
#ifndef JR_HOST
    while ((song.playing || chain_busy()) && fm1_ms - t0 < 100u)
        fm1_wdt_feed();
#else
    (void)t0;
    seq_stop();                                         /* (the host tests: no audio ISR to take the request) */
    transport_req = 0;
#endif
}

static void jr_store(uint32_t k, const char *done)
{
    jr_stop_first();                                    /* (QA YEI-A-11) */
    track_t *t = TSEL;
    char n[17], l[12];
    int rc;
    jr_seq_cancel_all();                                /* (a SEQ function held: the patch's own value is written) */
    jr_glide_flush(t);                                  /* (the values as the screen shows them) */
    jr_name_of(jr_cur(t), n);
    n[12] = 0;                                          /* (a user slot's name: 12 characters) */
    ypn_swap(1);                                        /* (QA UI5-01: a SEQ switch on: the preset's own value written) */
    st_defer = 1;                                       /* (0.6: over a sound it is written once that is over) */
    rc = up_store(k, n);
    st_defer = 0;
    jr_write = 0;
    jr_label(YEI_GU * YEI_GSIZE + k, l);
    if (rc == 0 || rc == 3 || rc == UP_LATER) {
        t->user = (uint8_t)(k + 1u);
        jr_caught_of = (uint16_t)jr_cur(t);             /* (the same sound, now a U slot: the faders stay on it) */
        jr_caught_gen = jr_load_gen;
        jr_dirty = 0;
        jr_plist = JR_LUSER;
        jr_ppage = (uint8_t)(k / 8u);
        jr_last[JR_LUSER] = (uint16_t)(YEI_GU * YEI_GSIZE + k + 1u);
        if (rc == UP_LATER)
            sv_say(done ? "SAVE: WHEN QUIET" : "WRITE: WHEN QUIET", done ? done : "WRITTEN ", done ? "" : l);
        else if (done)
            ui_message(done);
        else
            ui_say("WRITTEN ", l);
    } else {
        ui_say("WRITE FAILED ", l);
    }
    ypn_swap(0);                                        /* (.. and the switch on again, on the USER slot now) */
}

/* BT tapped: SAVE in place, the user's version of the preset the track plays (a U preset: its slot again).
 * (0.3.1, JJ) the first tap asks, a second within 3 s on the same preset saves */
static void jr_save_here(void)
{
    jr_stop_first();                                    /* (QA YEI-A-11) */
    track_t *t = TSEL;
    uint32_t cur = jr_cur(t);
    if (cur == YEI_NONE) {
        ui_message("NO CHANGES");
        return;
    }
    if (jr_save_of != cur + 1u || fm1_ms - jr_save_ms >= JR_SAVE_MS) {
        jr_save_of = (uint16_t)(cur + 1u);
        jr_save_ms = fm1_ms;
        ui_message("SAVE? BT AGAIN");
        return;
    }
    jr_save_of = 0;
    if (cur / YEI_GSIZE == YEI_GU) {
        jr_store(cur % YEI_GSIZE, "SAVED");
        return;
    }
    jr_seq_cancel_all();                                /* (a SEQ function held: the patch's own value is saved) */
    jr_glide_flush(t);
    {
        int rc;
        ypn_swap(1);                                    /* (0.5: a SEQ switch on: the preset's own value saved) */
        st_defer = 1;
        rc = yei_store_save((uint16_t)cur);             /* 0 ok, YEI_LATER, < 0 YEI_E* */
        st_defer = 0;
        ypn_swap(0);
        if (rc >= YEI_OK) {
            jr_dirty = 0;
            if (rc)
                sv_say("SAVE: WHEN QUIET", "SAVED", "");
            else
                ui_message("SAVED");
        } else {
            ui_message(rc == YEI_EBUSY ? "STOP FIRST" : rc == YEI_EFULL ? "SAVE: FULL 128"
                                                                                  : "SAVE FAILED");
        }
    }
    ui.force = 1;
}

/* BT held 2 s: WRITE (save as) on / off */
static void jr_write_toggle(void)
{
    jr_write ^= 1u;
    jr_wr_arm = 0;
    jr_patch = 0;
    if (jr_write) {
        uint32_t c = jr_cur(TSEL);
        jr_ppage = (uint8_t)(c != YEI_NONE && c / YEI_GSIZE == YEI_GU ? (c % YEI_GSIZE) / 8u : 0u);
        ui_message("PAGE, NUMBER");
    } else {
        ui_message("CANCELLED");
    }
    ui.force = 1;
}

/* SEQ REC held 2 s: the preset back to factory (its user's version deleted) and loaded again as it came */
static void jr_factory(void)
{
    jr_stop_first();                                    /* (QA YEI-A-11) */
    uint32_t cur = jr_cur(TSEL);
    if (cur == YEI_NONE || cur / YEI_GSIZE == YEI_GU) {
        ui_message(cur == YEI_NONE ? "NO PRESET" : "FAV: NO SOUND");
        return;
    }
    int rc;
    {
        st_defer = 1;
        rc = yei_store_reset((uint16_t)cur);           /* 0 ok (or nothing to delete), YEI_LATER, < 0 YEI_E*: kept as it was */
        st_defer = 0;
        if (rc < YEI_OK) {
            ui_message(rc == YEI_EBUSY ? "STOP FIRST" : "FACTORY FAILED");
            ui.force = 1;
            return;
        }
    }
    jr_load_q(cur, 1);
    if (rc)
        sv_say("FACTORY: WHEN QUIET", "FACTORY", "");
    else
        ui_message("FACTORY");
}

/* MENU > RESTORE ALL, after its dialog: every preset back to factory, the one playing loaded again as it came */
static void jr_restore_all(void)
{
    jr_stop_first();                                    /* (QA YEI-A-11) */
    uint32_t cur = jr_cur(TSEL);
    int rc;
    jr_seq_cancel_all();
    st_defer = 1;
    rc = yei_store_reset_all();
    st_defer = 0;
    if (rc < YEI_OK) {
        ui_message(rc == YEI_EBUSY ? "STOP FIRST" : "RESTORE FAILED");
        return;
    }
    if (cur != YEI_NONE && cur / YEI_GSIZE != YEI_GU)
        jr_load_q(cur, 1);
    if (rc)
        sv_say("RESTORE: WHEN QUIET", "ALL: FACTORY", "");
    else
        ui_message("ALL: FACTORY");
}

/* (the panels' MANUAL pad) the ADSR where the faders stand, all four taken over */
static void yei_manual(void)
{
    track_t *t = TSEL;
    uint32_t i;
    for (i = 0; i < 4u; i++)
        jr_put(t, P_ATK + i, JR_FADER(i));
    jr_caught = 0x0F;                                   /* (all four have it now) */
    jr_caught_of = (uint16_t)jr_cur(t);
    jr_caught_gen = jr_load_gen;
}

/* the pad the framework keeps on every synth, whatever the panel's table holds there (yei_panel.h): 16, TAP (0.4: TAP
 * TEMPO; pad 3 up to 0.6). (0.6, JJ) Pads 1 (KNOBS before: KNOB BANK's alone now) and 3 are the synth's own; SYNTH, 16
 * before, is SEQ PLAY / SEQ REC */
/* (Yei 0.3, QA YEI-L-01) a pad that would load another preset (or the same again) over an unsaved edit (the asterisk):
 * the first tap only warns, a second tap of the same pad within 2 s goes (an edit is never lost to a stray tap on the
 * pad row; < > and Program Change load at once, as before). 1: go */
static uint32_t jr_arm_t;
static int jr_pad_go(uint32_t p)
{
    uint32_t cur = jr_cur(TSEL), key = (p + 1u) | (uint32_t)(jr_patch != 0) << 5 | (uint32_t)jr_ppage << 6 |
                                (uint32_t)(jr_plist % JR_NLIST) << 11;   /* (QA L-04: the list too) */
    if (!(jr_dirty && jr_dirty_of == cur)) {
        jr_arm_key_v = 0;
        return 1;
    }
    if (jr_arm_key_v == key && fm1_ms - jr_arm_t < 2000u) {
        jr_arm_key_v = 0;
        return 1;
    }
    jr_arm_key_v = (uint16_t)key;
    jr_arm_t = fm1_ms;
    ui_message("LOSE? AGAIN");
    return 0;
}
#define JR_MSG_MS 2500u                       /* (0.3.1, JJ: 1.5 s was short) */
#define JR_PAD_TAP 15u                          /* (0.6: pad 16; pad 3 before) */
/* TAP: from the third tap the tempo of the taps (the last 4; 2 s without one starts over), as LIVEnPERF's GLO TAP
 * (ui_layer.c glo_tap); the arpeggio and the delay follow G_BPM. An external MIDI clock leads: said so. (0.6) now: when
 * the finger came down (smk_input.h SMK_TAP_*), not when the screen's loop got to it: the tempo was off by its frames */
static void jr_tap(uint32_t now)
{
    static uint32_t tap[4];
    static uint8_t ntap;
    uint32_t n = ntap, i;
    char b[12];
    if (song.g[G_CLOCK]) {
        ui_message("TAP: CLK IS EXT");
        return;
    }
    if (n && now - tap[n - 1u] > 2000u)
        n = 0;
    if (n == 4u) {
        for (i = 0; i < 3u; i++)
            tap[i] = tap[i + 1u];
        n = 3;
    }
    tap[n++] = now;
    ntap = (uint8_t)n;
    if (n >= 3u && tap[n - 1u] != tap[0]) {
        uint32_t d = tap[n - 1u] - tap[0];              /* (to the nearest BPM; it cut the fraction off: 119 for 120) */
        song.g[G_BPM] = (int16_t)clamp((int32_t)((60000u * (n - 1u) + d / 2u) / d), GP[G_BPM].min, GP[G_BPM].max);
        fmt_int(b, song.g[G_BPM]);
        str_cpy(b + str_len(b), " BPM", 5);
        ui_say("TAP ", b);
    } else {
        ui_message(n == 1u ? "TAP ." : "TAP . .");
    }
}
static struct { uint32_t gen; int16_t v; } jr_ins;                       /* the INSERT pad 16 put out, until the next load */
static int jr_ins_on(void) { return eng_idx(TSEL->eng_req) != ENGI_DUAL && eng_idx(TSEL->eng_req) != ENGI_OBX && (TSEL->p[P_ITYPE] || (jr_ins.gen == jr_load_gen && jr_ins.v)); }
static yei_pad_t JR_PAD_FW;
/* INSERT's pad: 16, on a synth that has one of its own there (J-B3: LESLIE; J-MINI: POLY) 13 or 12, free on its panel */
#define JR_PAD_INS2(pn) ((pn)->engi == ENGI_LADDER ? 11u : 12u)
static int jr_pad_ins(const yei_panel_t *pn, uint32_t p) { return !(pn && (pn->engi == ENGI_DUAL || pn->engi == ENGI_OBX || (pn->npad2 && jr_pp2))) && p == (pn && pn->pad[JR_PAD_TAP].name ? JR_PAD_INS2(pn) : JR_PAD_TAP); }
static const yei_pad_t *jr_pad_def(const yei_panel_t *pn, uint32_t p)
{
    if (jr_pad_ins(pn, p)) {                            /* (0.7.3, JJ: TAP gone) pad 16: free and dark, but for a sound stored with
                                                         * an INSERT (its knob gone too): INS, to put it out and back */
        JR_PAD_FW = (yei_pad_t){0};
        if (jr_ins_on())
            JR_PAD_FW = (yei_pad_t){"INSERT", "INS"};
        return &JR_PAD_FW;
    }
    return JR_P2(pn, p) ? &pn->pad2[p & 15u] : &pn->pad[p & 15u];
}
/* PATCH: "J-MINI 1-24", "J-106 65-128": the 64 its top row shows now (window w) */
static void jr_say_window(uint32_t l, uint32_t w)
{
    char b[24];
    uint32_t n = jr_list_len(l), a = w * 64u + 1u, z = w * 64u + 64u;
    str_cpy(b, JR_SYN_NAME[l % JR_NLIST], sizeof b);
    str_cpy(b + str_len(b), " ", 2);
    fmt_int(b + str_len(b), (int32_t)a);
    str_cpy(b + str_len(b), "-", 2);
    fmt_int(b + str_len(b), (int32_t)(z < n ? z : n));
    ui_message(b);
}
/* PATCH: OCT- (d -1) / OCT+ (1): the 64 before / after (J-106: 1-64 65-128 129-192 193-256), past a list's ends the
 * list before / after (an empty one skipped): J-106 .. J-C80, USER, round. The same page of 8 when there is one */
static void jr_patch_window(int32_t d)
{
    uint32_t l = jr_plist % JR_NLIST, w = jr_ppage / 8u, off = jr_ppage % 8u, k, np;
    if (d > 0 && (w + 1u) * 64u < jr_list_len(l))
        w++;
    else if (d < 0 && w)
        w--;
    else {
        for (k = 0; k < JR_NLIST; k++) {
            l = (l + (d > 0 ? 1u : JR_NLIST - 1u)) % JR_NLIST;
            if (jr_synth_first(l) != YEI_NONE)      /* (QA 0.3: USER while it holds nothing) */
                break;
        }
        w = d > 0 ? 0u : (jr_list_len(l) + 63u) / 64u - 1u;
    }
    np = (jr_list_len(l) + 7u) / 8u;
    jr_plist = (uint8_t)l;
    jr_ppage = (uint8_t)(w * 8u + off < np ? w * 8u + off : w * 8u);
    jr_say_window(l, w);
}

/* (0.6) the pads that are function buttons, one press = one action (smk_input.h smk__pad_fn): all */
static uint16_t jr_pad_fns(void)
{
    return 0xFFFFu;
}
static void jr_pad(uint32_t p)
{
    const yei_panel_t *pn = jr_pn();
    char r[12];
    if (jr_write) {                                     /* WRITE: top row USER's pages (1-8 .. 25-32), bottom row the
                                                         * number */
        if (p < 8u) {
            if (p >= JR_NUSER / 8u) {
                ui_message("FAV HAS 1-32");
                return;
            }
            jr_ppage = (uint8_t)p;
            jr_wr_arm = 0;
            jr_range(r, p, JR_NUSER);
            ui_say("FAV ", r);
        } else {
            uint32_t k = jr_ppage * 8u + (p - 8u), cur = jr_cur(TSEL);
            char n[17], l[12];
            if (k >= JR_NUSER)
                return;
            if ((jr_user_info(k, n) || jr_user_beat(k)) && cur != YEI_GU * YEI_GSIZE + k && jr_wr_arm != k + 1u) {
                jr_wr_arm = (uint8_t)(k + 1u);          /* an occupied slot (not the sound's own): the first tap asks */
                fmt_int(l, (int32_t)k + 1);
                ui_say(l, ": REPLACE?");
                str_cpy(ui.msg2, "TAP AGAIN", sizeof ui.msg2);
                ui.force = 1;
                return;
            }
            jr_wr_arm = 0;
            jr_store(k, 0);
        }
        return;
    }
    if (jr_patch) {                                     /* PATCH (Yei 0.3): the top row the pages of 8 of the 64 shown
                                                         * (1-8 .. 57-64; OCT- / OCT+ the next 64, the next list), the
                                                         * bottom row the 8 presets of the page */
        uint32_t l = jr_plist % JR_NLIST, n = jr_list_len(l), w = jr_ppage / 8u;
        if (p < 8u) {
            uint32_t pg = w * 8u + p;
            if (pg * 8u >= n) {                         /* (past the list's last) */
                jr_say_window(l, w);
                return;
            }
            jr_ppage = (uint8_t)pg;
            str_cpy(r, JR_SYN_NAME[l], sizeof r);       /* "J-106 9-16" */
            str_cpy(r + str_len(r), " ", 2);
            ui_message(r);
            jr_range(r, pg, n);
            str_cpy(ui.msg + str_len(ui.msg), r, sizeof ui.msg - str_len(ui.msg));
        } else {
            uint32_t k = jr_ppage * 8u + (p - 8u);
            if (k < n && jr_pad_go(p))
                jr_load(jr_list_at(l, k));
        }
        return;
    }
    if (jr_pad_ins(pn, p)) {                            /* (0.7.3) INS: the stored INSERT out / back (jr_pad_def) */
        int32_t now = TSEL->p[P_ITYPE];
        if (jr_ins_on()) {                              /* (0.7.7, JJ: free, it shows the pads' page all the same) */
            if (now)
                jr_ins.gen = jr_load_gen, jr_ins.v = (int16_t)now;
            jr_put(TSEL, P_ITYPE, now ? 0 : jr_ins.v);
            ui_say("INSERT ", now ? "OFF" : "ON");
        }
    }
    else if (!jr_pad_def(pn, p)->name)                  /* a free pad: nothing but the pads' page (0.7.7, JJ) */
        ;
    else if (pn->pad_press)
        pn->pad_press((int)JR_PX(pn, p));
    if (jr_opened) {                                    /* (a pad that opens a knob page) */
        jr_opened = 0;
        jr_pads = jr_pk = jr_plv = 0;
        return;
    }
    if (!jr_pads && !jr_plv) {                          /* (0.7.4, JJ) a pad shows its page of pads at once: the screen only */
        jr_pads = jr_pk = 1;
        jr_view_t = 0;
    }
    ui.force = 1;
}

/* another patch (by any path), or the same one loaded again (BACK TO FACTORY, PATCH to it, RESTORE ALL): no fader
 * has its ADSR yet */
static void jr_catch_check(const track_t *t)
{
    uint32_t cur = jr_cur(t);
    if (cur != jr_caught_of || jr_caught_gen != jr_load_gen) {
        jr_caught = 0;
        jr_caught_of = (uint16_t)cur;
        jr_caught_gen = jr_load_gen;
    }
}

/* the faders are the FX bank's: FADER BANK's, or a synth with no envelope (yei_panel.h fxonly); the bank chosen is kept */
static int jr_fbfx(void) { return smk_fbank || (jr_pn() && jr_pn()->fxonly); }
static int32_t jr_adsr(track_t *t, uint32_t i)         /* the patch's A D S R as the faders have it */
{
    int32_t v = jr_pn() && jr_pn()->adsr ? jr_pn()->adsr(t, i, -1) : -1;
    return clamp(v >= 0 ? v : t->p[P_ATK + i], 0, 127);
}
/* fader i in the ENV bank (main.c smk_faders): it takes over the patch's value once it reaches it (crosses it, or
 * stands within 2 of it), each fader on its own; until then it moves only its own line on the envelope view */
static void jr_fader(uint32_t i, uint32_t v)
{
    static const char *const EN[4] = {"ATTACK", "DECAY", "SUSTAIN", "RELEASE"};
    const char *const *N = jr_pn() && jr_pn()->fbank ? jr_pn()->fname : EN;
    track_t *t = TSEL;
    uint32_t p = (uint32_t)jr_adsr(t, i), w = jr_fpos[i];
    jr_catch_check(t);
    if (!((jr_caught >> i) & 1u) &&
        ((w != 0xFFu && ((w <= p && v >= p) || (w >= p && v <= p))) || (v + 2u >= p && v <= p + 2u)))
        jr_caught |= (uint8_t)(1u << i);
    jr_fpos[i] = (uint8_t)v;
    if ((jr_caught >> i) & 1u) {
        if (!(jr_pn() && jr_pn()->adsr && jr_pn()->adsr(t, i, (int32_t)v) >= 0))
            jr_put(t, P_ATK + i, (int32_t)v);
        jr_say10(N[i], (int32_t)v, 0, 127);
    } else {                                            /* not yet: where it has to go */
        jr_say10(N[i], (int32_t)p, 0, 127);
        str_cpy(jr_name + str_len(jr_name), v < p ? " UP" : " DOWN", sizeof jr_name - str_len(jr_name));
    }
    if (jr_pn() && jr_pn()->kshow) {                    /* (0.7) the value in the synth's own words (J-PRO: the original's 0 .. 10) */
        char b[24];
        if (jr_pn()->kshow(t, P_ATK + i, b) >= 0)
            str_cpy(jr_val, b, sizeof jr_val);
    }
    jr_view = 2;
    jr_fhot = (uint8_t)i;
    jr_view_t = JR_VIEW_T;
}

/* Yei 0.2: fader i in the FX bank (main.c smk_faders; the Yei plays the selected track alone, so not the mixer's
 * tracks 1..4): 1 VOLUME, 2 REV LEVEL, 3 DLY LEVEL, 4 CHORUS (0.6; DRIVE before: the FX page's knob has it. J-BEAT keeps
 * DRIVE there: a chorus only blurs the drums), the very values the knobs set (jr_turn: VOLUME global, smk_master
 * ramped by master_ramp; the others the patch's, gliding, the asterisk). Each takes over once it reaches the value (as
 * the ENV bank); a value changed since by anything else (a knob, another patch, MIDI) has to be reached again. The
 * status bar says the value (and UP / DOWN until it is reached); on a page with its knob the knob's bar is lit.
 * J-106's chorus is a mode (OFF I II I+II): four zones of the travel, taken over once the fader is in the mode's */
static int16_t jr_fxw[4] = {-1, -1, -1, -1};   /* the value each fader set last (-1: none, not taken over) */
static uint8_t jr_fxpos[4] = {0xFF, 0xFF, 0xFF, 0xFF};
static uint8_t jr_chz = 0xFF;                   /* the zone fader 4 is in (0xFF: not known yet) */
#define JR_CHO_H 3u                             /* .. left only this far past its edge: no flutter between two modes */
static uint32_t jr_cho_zone(uint32_t v)
{
    uint32_t z = jr_chz;
    return z > 3u || v + JR_CHO_H < z * 32u || v > z * 32u + 31u + JR_CHO_H ? v / 32u & 3u : z;
}
static void jr_fx_reset(void)                   /* (a new bank: every fader has to reach its value again) */
{
    uint32_t i;
    for (i = 0; i < 4u; i++)
        jr_fxw[i] = -1;
    jr_caught = 0;                                      /* (QA Y74-2: .. the ADSR's too: back from FX a fader took its value at once) */
}
/* (main.c smk_faders) where fader i stands before it moves (power-on, a new bank): a fast first push from there that
 * crosses the value takes it over (QA YEI-F-01: the first reading past it was taken as "no position yet") */
static void jr_fseed(uint32_t i, uint32_t v)
{
    jr_fpos[i & 3u] = jr_fxpos[i & 3u] = (uint8_t)v;
    if (i == 3u)
        jr_chz = (uint8_t)(v / 32u & 3u);
}
static void jr_fbank_say(void)                  /* FADER BANK (ui_input.c): what the four faders set now */
{
    if (jr_fbfx())
        ui_message("FADERS: FX");
    else if (jr_pn() && jr_pn()->fbank)
        ui_say("FADERS: ", jr_pn()->fbank);
    else if (jr_pn() && jr_pn()->ename)
        ui_message(jr_pn()->ename);
    else
        ui_message("FADERS: ENV");
}
static void jr_ffx(uint32_t i, uint32_t v)
{
    static const char *const N[4] = {"VOL ", "REV ", "ECO ", "CH "};
    const uint8_t ID[4] = {YEI_K_VOLUME, P_REV, P_DLY, eng_idx(TSEL->eng_req) == ENGI_DUAL ? C8_CDP : P_CHOR};   /* (J-C80: the ensemble's DEPTH) */
    track_t *t = TSEL;
    const yei_knob_t *kn;
    char s[8];
    int32_t cur, p, w, x = (int32_t)v, tol = 2, tag = 0;
    uint32_t id, k, z = jr_chz;
    i &= 3u;
    id = ID[i];
    w = jr_fxpos[i];
    cur = i ? jr_target(t, id) : smk_master;                       /* (the sends: 0..127, as the fader) */
    p = i ? cur : (cur * 127 + 511) / 1023;
    if (i == 3u)
        jr_chz = (uint8_t)jr_cho_zone(v);
    if (id == P_CHOR && eng_idx(t->eng_req) == ENGI_JUNO)          /* (J-106: the zones as the positions) */
        w = (int32_t)z, x = jr_chz, tol = 0, tag = 0x1000;         /* (tag: a mode is never taken for a send's value) */
    if (jr_fxw[i] != (cur | tag) && ((w != 0xFF && ((w <= p && x >= p) || (w >= p && x <= p))) ||
                                     (x + tol >= p && x <= p + tol)))
        jr_fxw[i] = (int16_t)(cur | tag);                          /* reached: taken over */
    jr_fxpos[i] = (uint8_t)v;
    if (jr_fxw[i] == (cur | tag)) {
        int32_t n = i ? x : (x * 1023 + 63) / 127;
        if (n != cur) {
            if (!i)
                smk_master = n;                                    /* (global: not the patch's) */
            else if (tag)
                jr_put(t, id, n);                                  /* (a mode: at once, as its pads) */
            else
                jr_glide(t, id, n);                                /* (as jr_step: the asterisk) */
        }
        jr_fxw[i] = (int16_t)((cur = n) | tag);
    }
    jr_fmt10(s, cur, 0, i ? 127 : 1023);
    ui_say(id == P_DIST ? "DRIVE " : N[i], tag ? N_JUNO_CHO[cur & 3] : s);
    if (jr_fxw[i] != (cur | tag))
        str_cpy(ui.msg + str_len(ui.msg), x < p ? " UP" : " DOWN", sizeof ui.msg - str_len(ui.msg));
    for (k = 0; k < 8u; k++)                                       /* the page shown has its knob: lit */
        if ((kn = jr_knob(k)) && kn->param == id)
            jr_light(k);
    jr_view_t = 0;                                                 /* (what changed is drawn, as smk_faders: not the screen
                                                                    * whole, which held the next step 77 ms; QA YF-1) */
}

/* the buttons with no sequencer (Yei): BT (SAVE; held 2 s WRITE), SEQ REC (held 2 s BACK TO FACTORY), SEQ and SEQ
 * PLAY (the panel's seq_btn: held = 1 on the press, 0 on the release, -1 cancelled). Their presses are taken from
 * *pressed (no layer arms, no transport); ui_input drops their taps and holds (jr_poll -> 1, jr_seq_guard).
 * A SEQ / SEQ PLAY held belongs to the panel and the patch it was pressed on: its release goes to that panel, and it
 * is cancelled (seq_btn -1: back as before, nothing done) before a load or a save of the framework's, and when the
 * synth, the patch (by any path) or the screen changes; the button's own release then does nothing */
#define JR_HOLD2 2000u
#define JR_HOLD1 700u
static struct { uint32_t t0; uint8_t done, hint; } jr_bt[4];   /* BT, SEQ REC, SEQ, SEQ PLAY */
static struct { const yei_panel_t *pn; uint32_t gen; uint16_t of; uint8_t on; } jr_sq[2];   /* SEQ, SEQ PLAY held */
static uint8_t jr_polled;              /* jr_poll ran the buttons this pass (jr_seq_guard: not again) */
static void jr_seq_cancel(uint32_t w)
{
    const yei_panel_t *pn = jr_sq[w].pn;
    if (!jr_sq[w].on)
        return;
    jr_sq[w].on = 0;
    if (jr_bt[2u + w].t0)
        jr_bt[2u + w].done = 1;                         /* (its release: nothing) */
    if (pn && pn->seq_btn) {
        ypn_which = (uint8_t)w;
        pn->seq_btn((int)w, -1);
    }
}
static void jr_seq_cancel_all(void)
{
    jr_seq_cancel(0);
    jr_seq_cancel(1);
}
/* every pass: a SEQ / SEQ PLAY held over another synth or another patch (loaded by any path: MIDI, the editor ..) */
static void jr_seq_watch(void)
{
    uint32_t w;
    for (w = 0; w < 2u; w++)
        if (jr_sq[w].on && (jr_pn() != jr_sq[w].pn || jr_cur(TSEL) != jr_sq[w].of || jr_sq[w].gen != jr_load_gen))
            jr_seq_cancel(w);
}
/* the buttons in mask (bit i: BT, SEQ REC, SEQ, SEQ PLAY) */
static void jr_buttons_m(uint32_t *pressed, uint32_t mask)
{
    static const uint8_t L[4] = {B_SAVE, B_REC, B_SEQ, B_PLAY};
    const yei_panel_t *pn = jr_pn();
    uint32_t i, now = fm1_ms;
    jr_seq_watch();
    for (i = 0; i < 4u; i++) {
        uint32_t bit = 1u << panel.btn[L[i]], down = (fm1_in.buttons & bit) != 0u, held;
        if (!((mask >> i) & 1u))
            continue;
        if (*pressed & bit) {
            *pressed &= ~bit;
            if (i == 2u)
                jr_seq_cancel(0);                       /* (one still held from before: let go first) */
            jr_bt[i].t0 = now | 1u;
            jr_bt[i].done = jr_bt[i].hint = 0;
            if ((i == 1u || i == 3u) && jr_bt[4u - i].t0 && !jr_bt[4u - i].done) {   /* (0.6, Jim) SEQ PLAY + SEQ REC */
                jr_bt[i].done = jr_bt[4u - i].done = 1;                             /* together: J-FAV */
                jr_fav_jump();
                continue;
            }
            if (i == 2u && JR_SEQ_FN && pn && pn->seq_btn) {
                jr_sq[i - 2u].pn = pn;                  /* SEQ / SEQ PLAY: pressed, on this panel and patch */
                jr_sq[i - 2u].of = (uint16_t)jr_cur(TSEL);
                jr_sq[i - 2u].gen = jr_load_gen;
                jr_sq[i - 2u].on = 1;
                ypn_which = (uint8_t)(i - 2u);
                pn->seq_btn((int)(i - 2u), 1);
            }
        }
        if (!jr_bt[i].t0)
            continue;
        held = now - (jr_bt[i].t0 & ~1u);
        if (down) {
            if (jr_bt[i].done)
                continue;
            if (i < 2u && held >= JR_HOLD2) {
                jr_bt[i].done = 1;
                if (i == 0u)
                    jr_write_toggle();                  /* BT held: WRITE (save as) */
                else
                    jr_factory();                       /* SEQ REC held: back to factory */
            } else if (i < 2u && held >= 600u && !jr_bt[i].hint) {
                jr_bt[i].hint = 1;
                ui_message(i == 0u ? jr_write ? "HOLD: CANCEL" : "HOLD: SAVE AS" : "HOLD: FACTORY");
            }
            continue;
        }
        jr_bt[i].t0 = 0;                                /* let go */
        if (jr_bt[i].done)
            continue;
        if (i == 0u) {                                  /* BT tapped: SAVE (in WRITE: cancel) */
            if (jr_write)
                jr_write_toggle();
            else
                jr_save_here();
        } else if (i == 1u) {                           /* (0.6, JJ) SEQ REC tapped: the next synth */
            if (jr_bt[i].hint)
                ui_message("2 S: FACTORY");
            else
                jr_synth_jump(1);
        } else if (i == 3u) {                           /* (0.6, JJ) SEQ PLAY tapped: the synth before */
            jr_synth_jump(-1);
        } else if (jr_sq[i - 2u].on) {
            jr_sq[i - 2u].on = 0;                       /* SEQ / SEQ PLAY: let go, to the panel it was pressed on */
            if (jr_sq[i - 2u].pn->seq_btn) {
                ypn_which = (uint8_t)(i - 2u);
                jr_sq[i - 2u].pn->seq_btn((int)(i - 2u), 0);
            }
        }
    }
}
static void jr_buttons(uint32_t *pressed) { jr_buttons_m(pressed, 15u); }
/* the panel's screen shown or left (on: jr_active): a SEQ function held let go */
static void jr_screen_check(int on)
{
    static uint8_t was;
    if ((uint8_t)(on != 0) != was) {
        was = (uint8_t)(on != 0);
        jr_seq_cancel_all();
    }
}

/* Yei 0.3: the ARP button on a Yei synth's track (the panel's screen and Felucca's pages; not in the menu, a dialog,
 * NAME or with a layer's button held): a tap (let go before JR_LR_HOLD) the arpeggiator on / off, as pad 15 was (a
 * performance switch: kept across presets, not the preset's); held JR_LR_HOLD its pages (open_family: ARP, again ARP
 * 2), once, the release then nothing. ok 0: not ours (a press stays Felucca's, one held is forgotten) */
static uint32_t jr_arp_t0;             /* ARP down since (fm1_ms | 1), 0 none */
static uint8_t jr_arp_fired;           /* .. its hold done */
static void jr_arp_btn(uint32_t *pressed, int ok)
{
    uint32_t bit = 1u << panel.btn[B_ARP];
    track_t *t = TSEL;
    if (!ok) {
        jr_arp_t0 = 0;
        return;
    }
    if (*pressed & bit) {
        *pressed &= ~bit;
        jr_arp_t0 = fm1_ms | 1u;
        jr_arp_fired = 0;
    }
    if (!jr_arp_t0)
        return;
    if (fm1_in.buttons & bit) {
        if (!jr_arp_fired && fm1_ms - (jr_arp_t0 & ~1u) >= JR_LR_HOLD) {
            jr_arp_fired = 1;
            if (!jr_patch && !jr_write) {               /* (0.7.6, UX: its page of round knobs; it was open_family(FAM_ARP)) */
                jr_arpg ^= 1u;
                jr_pads = jr_pk = jr_plv = 0;
                jr_view_t = 0;
                jr_hot = jr_first_knob();
                ui_message(jr_arpg ? "KNOBS: ARP" : "KNOBS");
                ui.force = 1;
            }
        }
        return;
    }
    jr_arp_t0 = 0;
    if (jr_arp_fired)
        return;
    yei_put_moment(t, P_AMODE, t->p[P_AMODE] ? 0 : 1);   /* (UP; SEQ PLAY and the ARP page set the others) */
    ui_say("ARP ", t->p[P_AMODE] ? "ON" : "OFF");
    ui.force = 1;
}

/* Yei 0.3 (approved item 13): the NOTE REPEAT button (B_LFO) on a Yei synth's track is HOLD, as pad 14 was: a tap
 * on / off (a performance switch: kept across presets, not the preset's, no asterisk), its LED lit while on (ui_input.c
 * ui_leds). Felucca's LFO pages it opened were never reached from a Yei track (ui_input.c: "ON THE PANEL"). ok 0: not
 * ours (the press stays Felucca's) */
static void jr_hold_btn(uint32_t *pressed, int ok)
{
    uint32_t bit = 1u << panel.btn[B_LFO];
    track_t *t = TSEL;
    if (!ok || !(*pressed & bit))
        return;
    *pressed &= ~bit;
    if (!YEI_HOLD_SOLO && !t->p[P_AMODE] && !t->p[P_AHOLD]) {   /* (0.5, JJ: HOLD only with the ARP) */
        ui_message("HOLD: NO ARP");
        return;
    }
    yei_put_moment(t, P_AHOLD, !t->p[P_AHOLD]);
    ui_say("HOLD ", t->p[P_AHOLD] ? "ON" : "OFF");
    ui.force = 1;
}

/* Yei 0.4 (JJ): PARA (B_EDIT) on the panel's screen: the list of every parameter on (jr_plv), again: off. Felucca's EDIT
 * pages it opened were never a Yei synth's (ui_input.c: "ON THE PANEL"). ok 0: not ours */
static void jr_para_btn(uint32_t *pressed, int ok)
{
    uint32_t bit = 1u << panel.btn[B_EDIT];
    if (!ok || !(*pressed & bit))
        return;
    *pressed &= ~bit;
    jr_plv = !jr_plv;
    jr_pads = jr_pk = 0;
    ui_message(jr_plv ? "ALL VALUES" : "PARA: OFF");
    ui.force = 1;
}

/* Yei 0.4 (QA UI-01..03, "only synths"): FX, GLOBE and SCALE on a Yei synth's track never open Felucca's pages (FX 1/7,
 * SONG, SCL) nor their quick layers (ui_layer.c layer_bits): FX the panel's FX page, GLOBE and SCALE the panel's
 * screen. ok 0: not ours */
static void jr_legacy_btn(uint32_t *pressed, int ok)
{
    uint32_t fx = 1u << panel.btn[B_FX], m = fx | 1u << panel.btn[B_GLO] | 1u << panel.btn[B_SCL] | 1u << panel.btn[B_ENV];
    track_t *t = TSEL;
    if (!ok || !(*pressed & m))
        return;
    go_home();
    if (*pressed & 1u << panel.btn[B_SCL]) {            /* (0.5, JJ) SCALE: the arpeggio's type, UP DN UPDN .. round (the
                                                         * ARP off: on, UP); a performance setting, kept across presets */
        int32_t md = t->p[P_AMODE] + 1, mx = track_desc(t, P_AMODE)->max;
        if (md > mx)
            md = 1;
        yei_put_moment(t, P_AMODE, md);
        ui_say("ARP ", N_AMODE[md]);
    } else if (*pressed & 1u << panel.btn[B_ENV]) {     /* (0.5, JJ) CHORD: the arpeggio's rate, 1/4 1/8 1/8T 1/16
                                                         * 1/16T 1/32 round (N_DIV's) */
        static const uint8_t RT[6] = {0, 1, 4, 2, 5, 3};
        uint32_t k;
        for (k = 0; k < 6u && RT[k] != t->p[P_ARATE]; k++)
            ;
        k = k >= 5u ? 0u : k + 1u;
        yei_put_moment(t, P_ARATE, RT[k]);
        ui_say("ARP RATE ", N_DIV[RT[k]]);
    } else if (*pressed & fx) {
        jr_fx_page();
        ui_message("FX PAGE");
    } else if (*pressed & 1u << panel.btn[B_GLO]) {
        ml_toggle();                                    /* (0.4.1, Marketing: GLOBE was MIDI LEARN's only way in, the
                                                         * D4 layer; now GLOBE itself: on, a knob, a CC; GLOBE: done) */
    } else {
        ui_message("ON THE PANEL");
    }
    *pressed &= ~m;
    ui.force = 1;
}

/* Yei: SEQ, SEQ PLAY and SEQ REC are never Felucca's sequencer, on any screen (ui_input, every pass, after jr_poll).
 * On the panel's screen they are the panel's (jr_poll ran them; on the host, here); on Felucca's pages of a Yei synth's
 * track (ARP, FX, the layers ..) they still do the synth's function (SEQ REC held: back to factory); in the menu, a
 * dialog or NAME, or on another engine's track: nothing (a SEQ function held: cancelled). No recording, by any path
 * (song.rec off: MIDI, the editor). -> 1: BT was the panel's too (SAVE, WRITE): Felucca's SAVE does nothing */
static int jr_seq_guard(uint32_t *pressed)
{
    uint32_t m = 1u << panel.btn[B_REC] | 1u << panel.btn[B_SEQ] | 1u << panel.btn[B_PLAY], k;
    int took = 0, on = jr_active();
    song.rec = 0;
    jr_screen_check(on);
    jr_arp_btn(pressed, jr_track() && !ui.menu && !ui.confirm && !name_on() && !UI_LY);
    jr_hold_btn(pressed, jr_track() && !ui.menu && !ui.confirm && !name_on() && !UI_LY);
    jr_para_btn(pressed, on && !jr_patch && !jr_write);
    jr_legacy_btn(pressed, YEI && jr_track() && !ui.menu && !ui.confirm && !name_on() && !jr_write);
    if (on) {
        if (!jr_polled)
            jr_buttons(pressed);
        took = 1;
    } else if (jr_track() && !ui.menu && !ui.confirm && !name_on()) {
        jr_bt[0].t0 = 0;                                /* (BT: not the panel's SAVE here) */
        jr_buttons_m(pressed, 14u);
        if (YEI) {                                      /* Yei 0.4 (QA UI-01): BT on Felucca's pages (ARP's) never */
            uint32_t bt = 1u << panel.btn[B_SAVE];      /* opens its SLOT pages (another way to write the USER */
            if (*pressed & bt) {                        /* slots): the panel's screen, where BT saves */
                *pressed &= ~bt;
                go_home();
                ui_message("ON THE PANEL");
                ui.force = 1;
            }
            took = 1;                                   /* (ui_input: Felucca's SAVE, tap or held, nothing) */
        }
    } else {
        jr_seq_cancel_all();
        for (k = 0; k < 4u; k++)
            jr_bt[k].t0 = 0;
    }
    *pressed &= ~m;
    jr_polled = 0;
    return took;
}

/* once a pass of ui_input, before anything else reads the knobs: the pads, the knobs, KNOB BANK, PATCH, < >, BT, SEQ
 * REC, SEQ, SEQ PLAY. kb: KNOB BANK pressed (taken); home: PATCH tapped (BT_TAP: taken); lr: < or > (taken).
 * -> 1: the panel is active */
static int jr_poll(uint32_t *kb, uint32_t *home, uint32_t *pressed, int32_t *lr)
{
    int on = jr_active();
    uint32_t hits, k, p, nt, tt[4];
    static const yei_panel_t *ml_pn;                    /* (0.5, QA M-1) MIDI LEARN ends with another synth */
    if (ui.ml.on && ml_pn && ml_pn != jr_pn()) {
        ml_off();
        ui_message("LEARN DONE");
    }
    ml_pn = ui.ml.on ? jr_pn() : 0;
    jr_screen_check(on);
    smk_k1_jr = (uint8_t)on;
    smk_pad_fn = jr_pad_fns();
    smk_pad_jr = (uint8_t)on;
    smk_pad_tap = 0u;                                   /* (0.7.3, JJ: no TAP pad; the tempo is the FX page's first knob) */
    k = fm1__lock();
    hits = smk_pad_hits;
    smk_pad_hits = 0;
    nt = smk_tap_n;
    smk_tap_n = 0;
    for (p = 0; p < nt; p++)
        tt[p] = smk_tap_ms[p];
    fm1__unlock(k);
    if (!on) {
        if (jr_was)
            jr_patch = jr_write = 0;
        jr_was = 0;
        jr_lr_d = 0;                                    /* (a < / > held: not the panel's any more) */
        jr_kb_ms = 0;                                   /* (QA Y70-09: nor a KNOB BANK waiting for its second press) */
        jr_bt[0].t0 = 0;                                /* (SEQ REC, SEQ, SEQ PLAY: jr_seq_guard, on any screen) */
        if (*home == BT_TAP && jr_track() && !UI_HOME && !ui.menu && !ui.confirm && !UI_LAYER && !UI_LY &&
            !name_on()) {                               /* on one of Felucca's pages (MIXER, CLOCK ..) of a Yei */
            go_home();                                  /* track: PATCH goes straight back to the panel's screen */
            *home = BT_NONE;
        }
        if (YEI && *kb && jr_track() && !UI_HOME && !ui.menu && !ui.confirm && !name_on()) {
            go_home();                                  /* (0.4, QA UI-07: KNOB BANK on ARP's page opened MENU; */
            *kb = 0;                                    /* the panel's screen, where it changes page) */
            ui.force = 1;
        }
        return 0;
    }
    jr_was = 1;
    jr_page_kind(jr_pshown);
    if (jr_pn() != jr_pshown) {                         /* another synth: the page of the same kind, its first knob */
        jr_pshown = jr_pn();
        if (jr_pk)
            jr_pk = jr_pads = 0;
        jr_page_for(jr_pshown);
        ui.force = 1;
    }
    jr_buttons(pressed);
    jr_polled = 1;
    /* KNOB BANK: the knobs' next page. (0.7, Jim) Where the synth has a second page of pads, twice within JR_KB_DBL: the
     * pads' page, PADS from a knob page, the other one from PADS; so one press waits that long before it acts (as
     * LIVEnPERF's buttons with a second use, SHOW_MS: nothing flashes in between). The other synths: at once, as before */
    if (jr_kb_ms && fm1_ms - jr_kb_ms >= JR_KB_DBL) {
        jr_kb_ms = 0;
        jr_page_next();
    }
    if (*kb) {
        const yei_panel_t *pn = jr_pn();
        if (!pn->pad2 || jr_plv) {
            jr_kb_ms = 0;
            jr_page_next();
        } else if (jr_kb_ms) {
            jr_kb_ms = 0;
            jr_pp2 = (uint8_t)(jr_pads ? !jr_pp2 : jr_pp2);
            jr_pads = 1;
            jr_pk = 0;
            ui_message(jr_pp2 ? "KNOBS: PADS 2" : "KNOBS: PADS 1");
            ui.force = 1;
        } else {
            jr_kb_ms = fm1_ms ? fm1_ms : 1u;
        }
        *kb = 0;
    }
    /* < / >: the patches (not MIXER / CLOCK). Yei 0.2: a tap steps one on its release; held JR_LR_HOLD the next /
     * previous synth (jr_synth_jump), and its release nothing (no preset stepped first: the hold's load is the only
     * one). A press of the other while one is held takes over */
    if (*lr) {
        jr_lr_d = (int8_t)*lr;
        jr_lr_ms = fm1_ms;
        jr_lr_fired = 0;
        *lr = 0;
    }
    if (jr_lr_d) {
        if (fm1_in.buttons & 1u << (jr_lr_d > 0 ? JR_BTN_R : JR_BTN_L)) {
            if (!jr_lr_fired && fm1_ms - jr_lr_ms >= JR_LR_HOLD) {
                jr_lr_fired = 1;
                jr_synth_jump(jr_lr_d);
            }
        } else {
            if (!jr_lr_fired)
                jr_patch_step(jr_lr_d);
            jr_lr_d = 0;
        }
    }
    if (*home == BT_TAP) {
        *home = BT_NONE;
        if (jr_write) {
            jr_write = 0;
            ui_message("CANCELLED");
        } else if (ui.ml.on) {                          /* (0.5, QA M-1: PATCH ends MIDI LEARN, only that) */
            ml_off();
            ui_message("LEARN DONE");
        } else {
            jr_patch ^= 1u;
            jr_arpg = 0;
            jr_plv = 0;                                 /* (0.5, JJ: PATCH closes PARA's list; PATCH again: the bars) */
            if (jr_patch) {                             /* (the list played, the page of the preset playing) */
                uint32_t c = jr_cur(TSEL);
                jr_plist = (uint8_t)jr_list_cur(TSEL);
                jr_ppage = (uint8_t)(c == YEI_NONE ? 0u : jr_lin(c) / 8u);
            }
            ui_message(jr_patch ? "PADS: PATCH" : "SWITCHES");
        }
        ui.force = 1;
    }
    if (jr_patch && (*pressed & 1u << panel.btn[B_OCTDN])) {   /* PATCH: OCT- / OCT+ the 64 before / after, the list
                                                         * before / after (and not the octave) */
        jr_patch_window(-1);
        *pressed &= ~(1u << panel.btn[B_OCTDN]);
    }
    if (jr_patch && (*pressed & 1u << panel.btn[B_OCTUP])) {
        jr_patch_window(1);
        *pressed &= ~(1u << panel.btn[B_OCTUP]);
    }
    for (p = 0; hits; p++, hits >>= 1)
        if ((hits & 1u) && !(p == JR_PAD_TAP && nt))
            jr_pad(p);
    for (p = 0; p < nt; p++) {                          /* TAP: each press with its time */
        jr_tap(tt[p]);
        ui.force = 1;
    }
    jr_glide_run();                                     /* (the knobs' values on their way) */
    jr_today();
    ypn_poll();                                         /* (0.5: the switches: glide, let go when edited) */
#ifdef JU8_SVC
#if BOARD_SMK37
    pair_poll(jr_pp2 && !jr_patch && !jr_write && (fm1_in.fn_st[eng_idx(trk[0].eng_req) == ENGI_OBX ? 8 : 9] & 0x80u));   /* (SPLIT's pad of PADS 2) */
#else
    pair_poll(0);
#endif
#endif
#if JR_REV_ONE
    if (song.g[G_RTYPE] != JR_RTG[0])                   /* (a keyboard or a project with a type of before: the plate, */
        song.g[G_RTYPE] = JR_RTG[0], song.g[G_RSIZE] = JR_RSZ[0], song.g[G_RDAMP] = JR_RDP[0];   /* its own length) */
#endif
    jr_knobs();
    return 1;
}

static void jr_rgb(uint32_t c, uint32_t pct, uint8_t *q)   /* 0xRRGGBB at pct % */
{
    uint32_t i, v;
    for (i = 0; i < 3u; i++) {                          /* (rounded, and a channel the colour has never 0 while lit: the hue
                                                         * stays at a few percent) */
        v = (c >> (16u - 8u * i)) & 255u;
        q[i] = (uint8_t)(v && pct ? (v * pct + 50u) / 100u ? (v * pct + 50u) / 100u : 1u : 0u);
    }
}

/* (JJ, UX: 26-Dec) THE COLOURS of each synth, all of them here: a section of its panel (yei_psec_t) says 0 the synth's own
 * (its panel's pg[0].col), 1 or 2 these two, 3 white, never a colour of its own: to change them, only this table. s: on the
 * screen; l: the lights of the pads (0xRRGGBB, linear), of 0, 1 and 2: apart, the LEDs do not show a colour as the screen does.
 * JR_HUES tables: 1 the one JJ chose, UX's C (26-Dec); 4 (a build to compare on the keyboard: MENU > CONTROL > COLORS) the
 * brighter one before it, UX's A and B too */
#ifndef JR_HUES
#define JR_HUES 4
#endif
typedef struct { uint8_t engi; uint16_t s[2]; uint32_t l[3]; } jr_hue_t;
static const jr_hue_t JR_HUE[JR_HUES][10] = {{
    {ENGI_JUNO, {RGB(200, 176, 128), RGB(214, 214, 220)}, {0x0065FF, 0xFFAD31, 0xB4B4B4}},
    {ENGI_LADDER, {RGB(214, 214, 220), RGB(142, 166, 190)}, {0x00FF64, 0xB4B4B4, 0x4E9EFF}},
    {ENGI_POLYMOD, {RGB(142, 166, 190), RGB(214, 214, 220)}, {0xFFD900, 0x4E9EFF, 0xB4B4B4}},
    {ENGI_WHEEL, {RGB(200, 176, 128), RGB(214, 214, 220)}, {0xFF3C18, 0xFFAD31, 0xB4B4B4}},
    {ENGI_DUAL, {RGB(200, 176, 128), RGB(214, 214, 220)}, {0xCF00FF, 0xFFAD31, 0xB4B4B4}},
    {ENGI_PHASE, {RGB(214, 214, 220), RGB(200, 176, 128)}, {0x00D2D2, 0xB4B4B4, 0xFFAD31}},
    {ENGI_TONE, {RGB(142, 166, 190), RGB(214, 214, 220)}, {0xFF8C1E, 0x4E9EFF, 0xB4B4B4}},
    {ENGI_JU8, {RGB(200, 176, 128), RGB(214, 214, 220)}, {0xFF5050, 0xFFAD31, 0xB4B4B4}},
    {ENGI_FM6, {RGB(214, 214, 220), RGB(142, 166, 190)}, {0x00FFA0, 0xB4B4B4, 0x4E9EFF}},
    {ENGI_OBX, {RGB(200, 176, 128), RGB(214, 214, 220)}, {0x4646FF, 0xFFAD31, 0xB4B4B4}},
#if JR_HUES > 1
}, {
    {ENGI_JUNO, {RGB(79, 209, 197), RGB(220, 188, 86)}, {0x0065FF, 0x0EFFDD, 0xFFAD0E}},
    {ENGI_LADDER, {RGB(220, 220, 226), RGB(220, 188, 86)}, {0x00FF64, 0xB4B4B4, 0xFFAD0E}},
    {ENGI_POLYMOD, {RGB(79, 209, 197), RGB(220, 220, 226)}, {0xFFD900, 0x0EFFDD, 0xB4B4B4}},
    {ENGI_WHEEL, {RGB(79, 209, 197), RGB(220, 188, 86)}, {0xFF3C18, 0x0EFFDD, 0xFFAD0E}},
    {ENGI_DUAL, {RGB(79, 209, 197), RGB(220, 188, 86)}, {0xCF00FF, 0x0EFFDD, 0xFFAD0E}},
    {ENGI_PHASE, {RGB(220, 220, 226), RGB(220, 188, 86)}, {0x00D2D2, 0xB4B4B4, 0xFFAD0E}},
    {ENGI_TONE, {RGB(79, 209, 197), RGB(220, 220, 226)}, {0xFF8C1E, 0x0EFFDD, 0xB4B4B4}},
    {ENGI_JU8, {RGB(79, 209, 197), RGB(220, 188, 86)}, {0xFF5050, 0x0EFFDD, 0xFFAD0E}},
    {ENGI_FM6, {RGB(220, 220, 226), RGB(220, 188, 86)}, {0x00FFA0, 0xB4B4B4, 0xFFAD0E}},
    {ENGI_OBX, {RGB(79, 209, 197), RGB(220, 188, 86)}, {0x4646FF, 0x0EFFDD, 0xFFAD0E}},
}, {
    {ENGI_JUNO, {RGB(124, 176, 172), RGB(196, 174, 120)}, {0x0065FF, 0x42FFED, 0xFFB42C}},
    {ENGI_LADDER, {RGB(214, 214, 220), RGB(196, 174, 120)}, {0x00FF64, 0xB4B4B4, 0xFFB42C}},
    {ENGI_POLYMOD, {RGB(124, 176, 172), RGB(214, 214, 220)}, {0xFFD900, 0x42FFED, 0xB4B4B4}},
    {ENGI_WHEEL, {RGB(124, 176, 172), RGB(196, 174, 120)}, {0xFF3C18, 0x42FFED, 0xFFB42C}},
    {ENGI_DUAL, {RGB(124, 176, 172), RGB(196, 174, 120)}, {0xCF00FF, 0x42FFED, 0xFFB42C}},
    {ENGI_PHASE, {RGB(214, 214, 220), RGB(196, 174, 120)}, {0x00D2D2, 0xB4B4B4, 0xFFB42C}},
    {ENGI_TONE, {RGB(124, 176, 172), RGB(214, 214, 220)}, {0xFF8C1E, 0x42FFED, 0xB4B4B4}},
    {ENGI_JU8, {RGB(124, 176, 172), RGB(196, 174, 120)}, {0xFF5050, 0x42FFED, 0xFFB42C}},
    {ENGI_FM6, {RGB(214, 214, 220), RGB(196, 174, 120)}, {0x00FFA0, 0xB4B4B4, 0xFFB42C}},
    {ENGI_OBX, {RGB(124, 176, 172), RGB(196, 174, 120)}, {0x4646FF, 0x42FFED, 0xFFB42C}},
}, {
    {ENGI_JUNO, {RGB(193, 180, 237), RGB(214, 214, 220)}, {0x0065FF, 0x7351FF, 0xB4B4B4}},
    {ENGI_LADDER, {RGB(214, 214, 220), RGB(81, 177, 221)}, {0x00FF64, 0xB4B4B4, 0x0C94FF}},
    {ENGI_POLYMOD, {RGB(191, 157, 136), RGB(214, 214, 220)}, {0xFFD900, 0xFF8143, 0xB4B4B4}},
    {ENGI_WHEEL, {RGB(195, 143, 201), RGB(214, 214, 220)}, {0xFF3C18, 0xE843FF, 0xB4B4B4}},
    {ENGI_DUAL, {RGB(208, 162, 180), RGB(214, 214, 220)}, {0xCF00FF, 0xFF5994, 0xB4B4B4}},
    {ENGI_PHASE, {RGB(214, 214, 220), RGB(156, 175, 92)}, {0x00D2D2, 0xB4B4B4, 0xBCFF1E}},
    {ENGI_TONE, {RGB(214, 197, 119), RGB(214, 214, 220)}, {0xFF8C1E, 0xFFCB21, 0xB4B4B4}},
    {ENGI_JU8, {RGB(192, 153, 217), RGB(214, 214, 220)}, {0xFF5050, 0xAA41FF, 0xB4B4B4}},
    {ENGI_FM6, {RGB(214, 214, 220), RGB(93, 174, 226)}, {0x00FFA0, 0xB4B4B4, 0x1083FF}},
    {ENGI_OBX, {RGB(212, 150, 175), RGB(214, 214, 220)}, {0x4646FF, 0xFF4184, 0xB4B4B4}},
#endif
}};
#define JR_HUE_WHITE RGB(220, 220, 226)
#define JR_HUE_WLED 0xB4B4B4u
static uint32_t jr_hue_n(void) { return JR_HUES > 1 ? sel_mode() % JR_HUES : 0u; }   /* (MENU's row SELECT, that a Yei has no use for) */
static const jr_hue_t *jr_hue(const yei_panel_t *pn)
{
    const jr_hue_t *h = JR_HUE[jr_hue_n()];
    uint32_t i = 0;
    while (i < 9u && h[i].engi != pn->engi)
        i++;
    return &h[i];
}
/* 4: white, by a section of 2 (J-C80's CHANNEL by SUSTAIN): the synth's own where 2 is white too */
static uint32_t jr_slot(const yei_panel_t *pn, uint32_t c) { return c != 4u ? c : jr_hue(pn)->l[2] == JR_HUE_WLED ? 0u : 3u; }
static uint16_t jr_gcol(const yei_panel_t *pn, uint32_t c) { c = jr_slot(pn, c); return !c ? pn->pg[0].col : c > 2u ? JR_HUE_WHITE : jr_hue(pn)->s[c - 1u]; }
static uint32_t jr_gled(const yei_panel_t *pn, uint32_t c) { c = jr_slot(pn, c); return c > 2u ? JR_HUE_WLED : jr_hue(pn)->l[c]; }
static uint32_t jr_sec(const yei_psec_t *e, uint32_t i)  /* the colour of knob or pad i */
{
    for (; e && e->name; e++)
        if (i >= e->a && i <= e->b)
            return e->c;
    return 0;
}

/* pad p's LED (0xRRGGBB, as sent; *lit its light, 0 dark .. 100): its section's colour (JR_HUE) at the light its pad_lit gives
 * (yei_panel.h: the rule), TAP red, always full; (0.6, JJ) dark is dark (it was a tenth: the least of two options looked
 * like an off), a free pad too. The PATCH / WRITE layers': the chosen full, what there is to choose a tenth. The PADS page
 * draws the same (jr_center_pads) */
static uint32_t jr_pad_col(const yei_panel_t *pn, uint32_t p, uint32_t *lit)
{
    static const uint32_t PURPLE = 0x9646FF, RED = 0xFF0000;
    uint32_t c, pct, cur = jr_cur(TSEL), off = 10u;
    uint8_t q[3];
    if (jr_write) {                                     /* WRITE: red, USER's pages and the page chosen */
        c = RED;
        pct = p < 8u ? p == jr_ppage : 1u;
        if (p < 8u && p >= JR_NUSER / 8u)
            pct = 0, c = PURPLE;
    } else if (jr_patch) {                              /* PATCH: purple, the page chosen and the preset playing lit;
                                                         * a pad past the list's last dark */
        uint32_t l = jr_plist % JR_NLIST, n = jr_list_len(l), k;
        c = PURPLE;
        if (p < 8u) {
            k = (jr_ppage / 8u * 8u + p) * 8u;
            pct = p == jr_ppage % 8u;
        } else {
            k = jr_ppage * 8u + (p - 8u);
            pct = k < n && cur == jr_list_at(l, k);
        }
        if (k >= n)
            c = 0, pct = 0;
    } else {
        c = jr_gled(pn, jr_sec(pn->psec, jr_pp2 && pn->pad2 ? p + 16u : p));
        yei_step_n = 0;
        pct = jr_pad_ins(pn, p) ? (uint32_t)(TSEL->p[P_ITYPE] != 0) : pn->pad_lit ? (uint32_t)pn->pad_lit((int)JR_PX(pn, p)) : 0u;
        if (!pct) {                                     /* (0.7, Jim: a pad with a function, off: dim in its colour;
                                                         * one with none, a free pad: dark) */
            off = jr_pad_def(pn, p)->name ? YEI_PAD_OFF : 10u;
            if (off != 10u && settings_leds == LEDS_DIM_LO)
                off = YEI_PAD_OFF_LO;
            c = off != 10u ? c : 0;
        }
        if (pct && yei_step_n)                          /* (.. an option of several: on, full; which
                                                         * one: its label on the screen. No steps of light, no shades) */
            pct = 100u;
    }
    *lit = pct == 1u || pct > 100u ? 100u : pct;
    jr_rgb(c, *lit ? *lit : off, q);
    return (uint32_t)q[0] << 16 | (uint32_t)q[1] << 8 | q[2];
}
/* the pad LEDs (ui_input.c smk_leds) */
static void jr_pad_leds(void)
{
    const yei_panel_t *pn = jr_pn();
    uint32_t p, c, l;
    if (!pn)
        return;
    if (jr_bpm_on && fm1_ms - jr_bpm_ms >= JR_BPM_SHOW_MS)
        jr_bpm_on = 0;
    for (p = 0; p < 16u; p++) {
        if (p == JR_PAD_TAP && jr_bpm_on && !jr_write && !jr_patch)
            continue;                                   /* (below: one write a pass, never its own light in between) */
        c = jr_pad_col(pn, p, &l);
        padled_set(p, (uint8_t)(c >> 16), (uint8_t)(c >> 8), (uint8_t)c);
    }
    if (jr_bpm_on && !jr_write && !jr_patch) {          /* (0.7.6, JJ) the tempo seen while its knob turns: the last pad
                                                         * red on every beat, a quarter of it (the pad's own light, INS
                                                         * of a sound with an INSERT, is back after it; its press is the
                                                         * same all along) */
        /* (0.7.7, QA Y76-2) the song's own beat (seq.c beat_pos: from the top at PLAY, the external clock's while it
         * leads; dark with an external clock that is not running), not a clock of its own */
        uint32_t beat = beat_samples(), q = (uint32_t)FS * 60u / 1000u;
        uint32_t on = beat_pos < (beat / 4u > q ? beat / 4u : q) && !(song.g[G_CLOCK] && !song.playing);
        padled_set(JR_PAD_TAP, on ? 255u : 0u, 0u, 0u);
    }
#if BOARD_SMK37
    smk_led_put(SMK_BTN_KNOB_BANK, jr_page != 0u || (jr_pads && !jr_pk));   /* KNOB BANK lit: a page other than the first */
#else
    fm1_led[SMK_BTN_KNOB_BANK] = jr_page != 0u || (jr_pads && !jr_pk);
#endif
}

/* ------------------------------------------------------------------ the screen --- */
/* 240 x 240, Yei 0.4 screen B (UX's mock-up B, edicion-especial/distintivo/pantalla-0.3.1/scr031.py): the status
 * bar (0-27: the synth's name and the "Yei" signature, its state, the battery upright with its percent; a message takes
 * the whole line), the band with the preset's name (28-67, Rajdhani 40 at most), the centre (68-194: the knob's name and
 * value, the page's 8 bars and their labels; the envelope for a moment after a fader, the PARA list, or the PATCH /
 * WRITE list), the footer (195-239: the knobs' page big, the preset's number small with EDITED above it, the faders'
 * bank big). Each part is redrawn only when what it shows changes (a hash of it). Colours: the panel's */
#define JR_BLACK RGB(5, 5, 6)
#define JR_WHITE RGB(255, 255, 255)
#define JR_GRAY RGB(154, 150, 141)
#define JR_AMBER RGB(242, 180, 65)
#define JR_PURPLE RGB(180, 156, 245)
#define JR_TEAL RGB(79, 209, 197)
#define JR_TRACK RGB(28, 29, 33)
#define JR_LED_ON RGB(255, 59, 47)
#define JR_HEAD_H 28                   /* (Yei 0.4, screen B) the status bar: rows 0..27 */
#define JR_STAT_Y 6                    /* .. its small text (AF_B): capitals on rows 7..19, half way up the square of Yei (5..21) */
/* (0.7, Jim; every screen since 25-Dec, JJ) the preset's band and the footer thin, the centre taller; UX's measures */
#define JR_BAND_HC 28                  /* the band: rows 28..55 */
#define JR_FOOT_HC 30                  /* the footer: rows 210..239 */
#define JR_PADS_PITCH 67               /* .. its two rows of pads: a section's name at 23, the pads at 36 (JR_PAD_H) */
#define JR_PADS_TOP 36
static const yei_panel_t *jr_pn(void);
/* (0.7, JJ) the knob page shown as round knobs (yei_panel_t.kdial) */
static int jr_dial(void) { return jr_pn() && jr_pn()->kdial && !jr_pads && !jr_patch && !jr_write && !jr_plv && !(jr_view_t && jr_view == 2); }
#define JR_CH (240 - JR_HEAD_H - JR_BAND_HC - JR_FOOT_HC)   /* the centre: 154 rows */
#define JR_BAT_X 203                   /* the battery, lying (jr_draw_batt); the status bar's text ends 4 px before */
#define JR_BAR_X 13                    /* the bars (centre's rows): 8 tracks 12 px wide every 28 px from x 13, */
#define JR_BAR_Y 23                    /* .. rows 23..107 (screen 91..175), labels' capitals from 179 */
#define JR_BAR_H 85
#define JR_BAR_B (JR_BAR_Y + JR_BAR_H - 1)

static uint32_t jr_h(uint32_t h, uint32_t v) { return (h ^ v) * 16777619u; }
static uint32_t jr_hs(uint32_t h, const char *s) { while (*s) h = jr_h(h, (uint8_t)*s++); return h; }

/* the synth's name (JJ, 26-Dec, UX): "Yei" in a square of the preset band's colour at x 8, a part of the name, always there;
 * 6 px after it the model (yei_panel_t.model), Rajdhani Bold 24 drawn 17 px high (AF_T), white, as tall as the square, rows 5..21. -> its right end */
#define JR_YEI_W 17
/* the model's name from x on, a letter at a time (JJ, UX: 26-Dec: as far from one another by the eye: a 1 has more air than
 * the others in this face), for this name alone; draw 0: only its right end */
static int32_t jr_model(int32_t x, const char *s, int draw)
{
    static const struct { char a, b; int8_t dx; } K[] = {{0, '1', -2}, {'1', '0', -3}, {'Z', '1', -3}, {'X', '7', -1}, {'I', 'N', 1}};
    char c[2] = "", was = 0;
    uint32_t k;
    for (; *s; was = *s++) {
        for (k = 0; k < NELEM(K); k++)
            x += K[k].a == was && K[k].b == *s ? K[k].dx : 0;
        c[0] = *s;
        if (draw)
            cv_text(x, 22 - (int32_t)AF_T.asc, &AF_T, c, JR_WHITE);
        x += text_w(&AF_T, c);
    }
    return x;
}
static int32_t jr_logo_w(const yei_panel_t *pn) { return jr_model(14 + JR_YEI_W, pn->model, 0); }   /* its right end */
static int32_t jr_draw_logo(const yei_panel_t *pn)
{
    cv_rrect(8, 5, JR_YEI_W, 17, 3, pn->band, JR_BLACK);
    cv_text_in(8, 7 - (int32_t)AF_B_CAP_Y, JR_YEI_W, &AF_B, "Yei", JR_WHITE, pn->band);
    return jr_model(14 + JR_YEI_W, pn->model, 1);
}

static char jr_arp_txt[16];            /* (tests) the arpeggio's state the status bar shows */
/* the battery (JJ, 25-Dec): LIVEnPERF's (its ui_draw.c), lying, three bars in its two ambers (its lines and values):
 * over 63, 32 and 16 % of the time left; the last bar white, none under it (red, here). A USB host powers it (there is no charger
 * line): the bars fill 1, 2, 3 every 0.6 s. 27 x 13, half as big again, its right edge at 229, the SMK's last visible */
#define JR_BAT_Y 7
#define JR_BAT_W 25
#define JR_BAT_H 13
#define JR_BAT_T 3                      /* the tip's rows from the top and the bottom */
#define JR_BAT_B 5                      /* a bar's width, the gap after it */
#define JR_BAT_G 3
static int32_t jr_batt_shown(void)     /* 0..3 bars; 4..6 powered; no reading yet: 3 */
{
    return usb.config && !usb.suspended ? 4 + (int32_t)(fm1_ms / 600u % 3u) : !song.batt_raw ? 3 : batt_level();
}
static void jr_draw_batt(int32_t lvl)
{
    const int32_t x = JR_BAT_X, y = JR_BAT_Y, w = JR_BAT_W, h = JR_BAT_H;
    uint16_t ol = lvl ? RGB(176, 112, 32) : RGB(255, 80, 70), c = lvl == 1 ? JR_WHITE : RGB(255, 226, 176);
    int32_t k, n = lvl > 3 ? lvl - 3 : lvl;
    cv_rect(x, y, w, h, ol);
    cv_rect(x + 1, y + 1, w - 2, h - 2, JR_BLACK);
    cv_rect(x + w, y + JR_BAT_T, 2, h - 2 * JR_BAT_T, ol);
    for (k = 0; k < n; k++)
        cv_rect(x + 2 + k * (JR_BAT_B + JR_BAT_G), y + 2, JR_BAT_B, h - 4, c);
}
/* a message of two names (ui.c ui_two) from x on: what comes before and the one chosen amber, the other dim; where both do
 * not fit, without the other. 0: a plain message */
static int jr_two(const char *m, int32_t x)
{
    char b[4][20];
    uint8_t dim[4];
    uint32_t n = 0, i, k = 0, all, c = 0;
    int32_t w;
    const aafont_t *f = &AF_S;
    for (i = 0; m[i]; i++)
        k |= m[i] == UI_DIM || m[i] == UI_LIT;
    if (!k)
        return 0;
    b[0][0] = 0, dim[0] = 0;
    for (i = 0; m[i]; i++) {
        if (m[i] == UI_DIM || m[i] == UI_LIT) {
            if (n == 3u)
                break;
            n++, c = 0;
            dim[n] = m[i] == UI_DIM;
        } else if (c < sizeof b[0] - 1u) {
            b[n][c++] = m[i];
        }
        b[n][c] = 0;
    }
    for (all = 1u;; f = &AF_B) {                         /* (in the narrow letters before without the other) */
        for (w = 0, i = 0; i <= n; i++)
            w += all || !dim[i] ? text_w(f, b[i]) : 0;
        if (!all || w <= JR_BAT_X - 4 - x)
            break;
        all = f != &AF_B;
    }
    for (i = 0; i <= n; i++)
        if (all || !dim[i])
            x = cv_text(x, f == &AF_S ? CAP_IN(S, JR_HEAD_H) : 7 - (int32_t)AF_B_CAP_Y, f, b[i], dim[i] ? RGB(120, 120, 120) : JR_AMBER);
    return 1;
}
/* (0.6) LIM: how much the output limiter (fx.c master_out) turns the sound down, in dB with one decimal: its true lowest
 * gain, every sample's peak since the last look (lim_top) and where it stands (lim_env, on its way back). (JJ, UX: 26-Dec) on
 * the status bar, left of the battery, in a meter's red, and only while it works: from JR_LIM_MIN tenths of a dB on, until
 * JR_LIM_STAY after the last time; the highest of the last JR_LIM_HOLD, so it can be read */
#define JR_LIM_MS 125u
#define JR_LIM_HOLD 1000u
#define JR_LIM_MIN 10u
#define JR_LIM_STAY 2000u
#define JR_LIM_RED RGB(225, 24, 24)
static struct { uint32_t t, hold, on; uint16_t db, pk, show; } jr_lm;   /* tenths of a dB: the highest held, since t; the one shown, 0 none */
static uint32_t jr_lim_db10(uint32_t e)                 /* 20 log10(e / LIM_T) in tenths, rounded (integers: log2 by squares) */
{
    uint32_t l = 0, k, x;
    for (; e >= 2u * LIM_T; e >>= 1)
        l++;
    x = e <= LIM_T ? 32768u : (e << 15) / LIM_T;        /* 1 .. 2, Q15 */
    for (k = 0; k < 10u; k++) {
        x = x * x >> 15;
        l <<= 1;
        if (x >> 16)
            x >>= 1, l++;
    }
    return (l * 60206u + 512000u) / 1024000u;           /* (6.0206 dB an octave) */
}
static void jr_lim_poll(void)
{
    uint32_t k = fm1__lock(), d, now = fm1_ms;
    int32_t top = lim_top, env = lim_env;
    lim_top = 0;
    fm1__unlock(k);
    if (now - jr_lm.t >= JR_LIM_HOLD)                   /* (back from another screen: not what was played there) */
        top = jr_lm.pk = 0, jr_lm.t = jr_lm.hold = now - JR_LIM_HOLD;
    d = jr_lim_db10((uint32_t)(top > env ? top : env));
    if (d > jr_lm.pk)
        jr_lm.pk = (uint16_t)(d < 999u ? d : 999u);
    if (now - jr_lm.t < JR_LIM_MS)
        return;
    jr_lm.t = now;
    if (jr_lm.pk >= JR_LIM_MIN)
        jr_lm.on = now;
    if (jr_lm.pk >= jr_lm.db || now - jr_lm.hold >= JR_LIM_HOLD)
        jr_lm.db = jr_lm.pk, jr_lm.hold = now;
    jr_lm.pk = 0;
    if (jr_lm.db >= JR_LIM_MIN)
        jr_lm.show = jr_lm.db;
    else if (now - jr_lm.on >= JR_LIM_STAY)
        jr_lm.show = 0;
}
static int32_t jr_draw_lim(int32_t xr)                   /* its label, its right edge at xr -> its left one (xr: none) */
{
    char b[12] = "LIM ";
    int32_t w;
    if (!jr_lm.show)
        return xr;
    fmt_int(b + 4, jr_lm.show / 10);
    w = (int32_t)str_len(b);
    b[w] = '.', b[w + 1] = (char)('0' + jr_lm.show % 10u), b[w + 2] = 0;
    w = text_w(&AF_B, b) + 8;
    cv_rrect(xr - w, 5, w, 17, 3, JR_LIM_RED, JR_BLACK);
    cv_text_in(xr - w, 7 - (int32_t)AF_B_CAP_Y, w, &AF_B, b, JR_WHITE, JR_LIM_RED);
    return xr - w;
}
static void jr_draw_status(const yei_panel_t *pn)
{
    static uint32_t last;
    const track_t *t = TSEL;
    int32_t bat = jr_batt_shown(), mode = clamp(t->p[P_AMODE], 0, (int32_t)NELEM(N_AMODE) - 1), x;
    int32_t arp = mode | (t->p[P_AHOLD] ? 0x100 : 0);   /* the arpeggio's mode and HOLD, as the pads set them */
    char ab[16];
    const char *st = pn->status ? pn->status() : 0;
    uint32_t h = jr_h(jr_h(jr_h(2166136261u, (uint32_t)bat), (uint32_t)arp), ui.msg_t ? 1u : 0u);
    h = jr_hs(jr_h(h, (uint32_t)(uintptr_t)pn), st ? st : "");
    if (ui.msg_t)
        h = jr_hs(h, ui.msg);
    h = jr_h(jr_h(h, jr_lm.show), jr_hue_n());
    if (h == last && !ui.force)
        return;
    last = h;
    cv_begin(240, JR_HEAD_H, JR_BLACK);
    /* one line: the synth's name, its state right (CH I, HOLD, ARP), LIM, the battery. A message (2.5 s at least), amber, takes
     * the state's and LIM's place: the name never leaves (JJ, 25-Dec) */
    jr_draw_batt(bat);
    jr_arp_txt[0] = 0;
    if (ui.msg_t || ui.ml.on) {                         /* (0.5, QA M-1: MIDI LEARN on: its line stays, amber) */
        char lb[24];
        const char *m = ui.msg;
        const aafont_t *f;
        if (!ui.msg_t) {
            if (ui.ml.pick) {
                ml_name(lb);
                str_cpy(lb + str_len(lb), ": SEND CC", sizeof lb - str_len(lb));
            } else {
                str_cpy(lb, "LEARN: KNOB", sizeof lb);
            }
            m = lb;
        }
        x = jr_draw_logo(pn) + 8;
        if (jr_two(m, x))
            goto done;
        f = text_w(&AF_M, m) <= JR_BAT_X - 4 - x ? &AF_M : text_w(&AF_S, m) <= JR_BAT_X - 4 - x ? &AF_S : &AF_B;
        cv_text(x, f == &AF_S ? CAP_IN(S, JR_HEAD_H) : 7 - (int32_t)(f == &AF_M ? AF_M_CAP_Y : AF_B_CAP_Y), f, m, JR_AMBER);
    } else {
        int32_t xr = jr_draw_lim(JR_BAT_X - 6), xl, sw = st && st[0] ? text_w(&AF_B, st) + 8 : 0, k;
        xr -= jr_lm.show ? 4 : -2;
        x = xr;
        if (arp) {                                      /* "UPDN", "CHORD HOLD", "HOLD" (no arpeggio: the notes held) */
            const char *mn = mode ? N_AMODE[mode] : "";
            /* too long beside the name: HOLD as H; then ARP H */
            for (k = 0; k < 3; k++) {
                str_cpy(ab, k == 2 && mode ? "ARP" : mn, sizeof ab);
                if (arp & 0x100) {
                    if (ab[0])
                        str_cpy(ab + str_len(ab), " ", sizeof ab - str_len(ab));
                    str_cpy(ab + str_len(ab), k ? "H" : "HOLD", sizeof ab - str_len(ab));
                }
                xl = jr_logo_w(pn) + 6;
                if (xr - text_w(&AF_B, ab) - 10 - sw >= xl)
                    break;
            }
            str_cpy(jr_arp_txt, ab, sizeof jr_arp_txt);
            x = cv_text_r(xr, JR_STAT_Y, &AF_B, ab, JR_AMBER, JR_BLACK) - 10;
            cv_rrect(x, JR_STAT_Y + 4, 7, 7, 3, JR_AMBER, JR_BLACK);
            x -= 8;
        }
        xl = jr_logo_w(pn) + 6;
        jr_draw_logo(pn);
        if (st && st[0] && x - text_w(&AF_B, st) >= xl)  /* the panel's state (J-106: the chorus mode) */
            cv_text_r(x, JR_STAT_Y, &AF_B, st, jr_gcol(pn, 1), JR_BLACK);
    }
done:
    cv_blit(0, 0);
}

static void jr_draw_name(const yei_panel_t *pn)
{
    static uint32_t last;
    const track_t *t = TSEL;
    uint32_t cur = jr_cur(t);
    int dirty = jr_dirty && jr_dirty_of == cur;
    char b[24];
    uint32_t h, tag;
    if (cur == YEI_NONE && t->eng_req == ENGI_DRUM)
        str_cpy(b, "NO J-BEAT", sizeof b);
    else if (cur == YEI_NONE)
        str_cpy(b, ENGINES[eng_idx(t->eng_req)]->presets && ENGINES[eng_idx(t->eng_req)]->npresets ?
                   ENGINES[eng_idx(t->eng_req)]->presets[t->preset % ENGINES[eng_idx(t->eng_req)]->npresets].name : "-",
                sizeof b);
    else
        jr_name_of(cur, b);
    /* (QA Y70-20) the thin band has the footer's tag too: EDITED (the user's version plays), else J-FAV */
    tag = cur != YEI_NONE && cur / YEI_GSIZE != YEI_GU && yei_store_edited((uint16_t)cur) ? 1 :
          jr_list_cur(t) == JR_LUSER ? 2 : 0;
    h = jr_h(jr_h(jr_hs(jr_h(2166136261u, cur), b), (uint32_t)dirty | tag << 1), pn->band);
    if (h == last && !ui.force)
        return;
    last = h;
    if (dirty)                                          /* changed: the asterisk (the Juno's MANUAL) */
        str_cpy(b + str_len(b), "*", sizeof b - str_len(b));
    cv_begin(240, JR_BAND_HC, pn->band);
    {                                                   /* the name in AF_J, bold, the preset's number at its right */
        char nb[12];
        int32_t w;
        if (cur == YEI_NONE)
            str_cpy(nb, "-", sizeof nb);
        else
            fmt_int(nb, (int32_t)jr_lin(cur) + 1);
        w = text_w(&AF_J, nb);
        if (tag) {                                      /* .. small, left of the number: EDITED in a white pill */
            const char *ts = tag == 1u ? "EDITED" : "FAV";
            int32_t tw = text_w(&AF_S, ts) + 8, tx = 231 - w - 6 - tw;
            if (tag == 1u) {
                cv_rrect(tx, (JR_BAND_HC - 13) / 2, tw, 13, 3, JR_WHITE, pn->band);
                cv_text_in(tx, (JR_BAND_HC - 13) / 2 + CAP_IN(S, 13), tw, &AF_S, ts, pn->band, JR_WHITE);
            } else
                cv_text_in(tx, (JR_BAND_HC - 13) / 2 + CAP_IN(S, 13), tw, &AF_S, ts, ux_mix(pn->band, JR_WHITE, 65), pn->band);
            w += tw + 6;
        }
        if (text_w(&AF_J, b) <= 222 - w) {
            cv_text(7, CAP_IN(J, JR_BAND_HC), &AF_J, b, JR_WHITE);
            cv_text(8, CAP_IN(J, JR_BAND_HC), &AF_J, b, JR_WHITE);
        } else
            cv_text(7, CAP_IN(M, JR_BAND_HC), &AF_M, b, JR_WHITE);
        cv_text(231 - text_w(&AF_J, nb), CAP_IN(J, JR_BAND_HC), &AF_J, nb, ux_mix(pn->band, JR_WHITE, 85));
        cv_blit(0, JR_HEAD_H);
    }
}

/* the footer (0.7, one line; every screen since 25-Dec): left, the knobs' page in its colour; right, FADERS and their bank (ENV or the panel's own, FX: FADER BANK, ui_input.c smk_fbank) in the
 * synth's tone. PATCH and WRITE: between the two the list browsed and the page's numbers. The preset's number and its
 * tag (EDITED, J-FAV) are in the band */
static const char *jr_fbn(void) { return jr_pn() && jr_pn()->fbank ? jr_pn()->fbank : "ENV"; }   /* (J-B3: BARS) */
/* the envelope view's title: what the original calls the envelope the faders are (yei_panel.h ename), 0: only the bank's name */
static const char *jr_ename(const yei_panel_t *pn) { return !jr_patch && !jr_write && jr_view_t && jr_view == 2 ? pn->ename : 0; }
static uint16_t jr_fb_col(const yei_panel_t *pn) { return ux_mix(pn->pg[0].col, JR_WHITE, 15); }   /* the synth's tone, as a page's name */
static void jr_draw_bank(const yei_panel_t *pn)
{
    static uint32_t last;
    const track_t *t = TSEL;
    const yei_page_t *pg = jr_pgp(pn);
    uint32_t lay = jr_patch || jr_write, h;
    uint32_t l = jr_write ? JR_LUSER : jr_patch ? jr_plist % JR_NLIST : jr_list_cur(t);
    const char *sub = "";
    const char *pgn = jr_write ? "WRITE" : jr_patch ? "PATCH" : jr_ename(pn) ? jr_ename(pn) : jr_view_t && jr_view == 2 ? jr_fbn() : jr_pads ? (pn->pad2 ? jr_pp2 ? "PADS 2" : "PADS 1" : "PADS") :
                      jr_arpg ? pg->name : jr_pgname(pn, jr_page);
    uint16_t pc = jr_write ? JR_LED_ON : jr_patch ? JR_PURPLE :
                  ux_mix(pg->col, JR_WHITE, 15);
    char num[12] = "";
    if (lay) {                                          /* PATCH / WRITE: the list browsed, "9-16" */
        sub = JR_SYN_NAME[l];
        jr_range(num, jr_ppage, jr_list_len(l));
    }
    h = jr_hs(jr_hs(jr_hs(jr_h(jr_h(2166136261u, l), (uint32_t)(uintptr_t)pn), pgn), num), sub);
    h = jr_h(jr_h(h, (uint32_t)jr_fbfx()), pc);
    if (h == last && !ui.force)
        return;
    last = h;
    {
        const char *fs = jr_fbfx() ? "FX" : jr_fbn();
        int32_t fw = text_w(&AF_J, fs) + 1;
        cv_begin(240, JR_FOOT_HC, pn->band2);
        cv_text(9, CAP_IN(J, JR_FOOT_HC), &AF_J, pgn, pc);
        cv_text(10, CAP_IN(J, JR_FOOT_HC), &AF_J, pgn, pc);
        if (jr_ename(pn)) {                             /* (the name has the line) */
            cv_blit(0, 240 - JR_FOOT_HC);
            return;
        }
        if (lay) {                                      /* centred in the room left (by ENV: still when the bank changes) */
            int32_t l = 11 + text_w(&AF_J, pgn), r = 230 - text_w(&AF_J, jr_fbn()), w1, x, y = CAP_IN(S, JR_FOOT_HC);
            const aafont_t *f = &AF_S;
            if (text_w(f, sub) + 8 + text_w(f, num) > r - l - 6)   /* (three figures twice, beside BARS) */
                f = &AF_B, y = CAP_IN(B, JR_FOOT_HC);
            w1 = text_w(f, sub), x = (l + r - w1 - 8 - text_w(f, num)) / 2;
            cv_text(x, y, f, sub, ux_mix(pn->band2, JR_WHITE, 65));
            cv_text(x + w1 + 8, y, f, num, JR_WHITE);
        } else {
            cv_text_r(231 - fw - 5, 10 - (int32_t)AF_S_CAP_Y, &AF_S, "FADERS", ux_mix(pn->band2, JR_WHITE, 65), pn->band2);
        }
        cv_text(231 - fw, CAP_IN(J, JR_FOOT_HC), &AF_J, fs, jr_fb_col(pn));   /* (twice, a pixel apart: as the page's name) */
        cv_text(232 - fw, CAP_IN(J, JR_FOOT_HC), &AF_J, fs, jr_fb_col(pn));
        cv_blit(0, 240 - JR_FOOT_HC);
    }
}

/* the page's 8 bars, always: the knob being turned framed white; the name of the one touched last (or the first), and its value above */
/* YEI-P-14: a knob that is not the preset's (VOLUME, REV TYPE, DLY TYPE, DLY TIME, TUNE: globals, not saved with it) */
static int jr_kglobal(const yei_knob_t *k)
{
    return k && (k->param == YEI_K_VOLUME || k->param == YEI_K_BPM || k->param == YEI_K_REVTYPE || k->param == YEI_K_DLYTYPE ||
                 k->param == YEI_K_DLYTIME || k->param == YEI_K_DLYREP || k->param == YEI_K_REVTIME ||
                 k->param == YEI_K_TUNE || k->param == YEI_K_BEND);
}
/* .. its label's colour: teal (a G after the long name when it is the one shown); the preset's own: gray / white hot */
#define JR_GLOBAL_COL JR_TEAL
static uint8_t jr_cstrip;              /* the centre's strip being drawn (jr_draw_center): 0 the line of the knob's
                                        * name and value (rows 0..22), 1 the rest (rows 23..124) */
/* a value's word in four letters where there is no room for more (QA Y70-19: ANALOG reads ANLG) */
static void jr_cut4(char *v, int cut)
{
    if (!cut)
        return;
    if (v[0] == 'A' && v[1] == 'N' && v[2] == 'A' && v[3] == 'L')
        v[2] = 'L', v[3] = 'G';
    v[4] = 0;
}
/* a round knob (JJ, UX): the arc from 135 to 405 degrees, 4 px, lit in c up to v (0 .. 100), the rest grey; the disc
 * inside in `in`. Whole numbers: distances in 1/16 px, the arc's end by a sine */
/* (0.7, JJ: the knobs answered late, "as of rubber": the page was drawn again at each step of a turn, and a knob cost a
 * square root a pixel) the same pixels from a table: a quarter of the circle, the ring's cover (0 .. 16) and
 * the disc's (17: all of it), and each colour's 16 shades mixed once a knob */
#define JR_DIAL_R 20
#define JR_DIAL_W 22                    /* (the ring from 16.2 to 20.3, the disc up to 15.4: UX, 26-Dec) */
static const uint8_t JR_DIAL_KR[JR_DIAL_W * JR_DIAL_W] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 4, 16, 16, 16, 12, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 6, 16, 16, 16, 12, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 7, 16, 16, 16, 11, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 9, 16, 16, 16, 9, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 13, 16, 16, 16, 6, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 16, 16, 16, 16, 3, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 7, 16, 16, 16, 14, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 14, 16, 16, 16, 9, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 6, 16, 16, 16, 16, 2, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 15, 16, 16, 16, 11, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 12, 16, 16, 16, 16, 3, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 10, 16, 16, 16, 16, 9, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 10, 16, 16, 16, 16, 13, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 12, 16, 16, 16, 16, 15, 2, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 6, 15, 16, 16, 16, 16, 15, 4, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 2, 7, 14, 16, 16, 16, 16, 16, 15, 4, 0, 0, 0, 0, 0, 0, 0,
    4, 6, 7, 9, 13, 16, 16, 16, 16, 16, 16, 16, 13, 2, 0, 0, 0, 0, 0, 0, 0, 0,
    16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 16, 9, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    16, 16, 16, 16, 16, 16, 16, 16, 16, 11, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    16, 16, 16, 16, 16, 16, 14, 9, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    12, 12, 11, 9, 6, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
static const uint8_t JR_DIAL_KD[JR_DIAL_W * JR_DIAL_W] = {
    17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 14, 0, 0, 0, 0, 0, 0,
    17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 14, 0, 0, 0, 0, 0, 0,
    17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 12, 0, 0, 0, 0, 0, 0,
    17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 10, 0, 0, 0, 0, 0, 0,
    17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 6, 0, 0, 0, 0, 0, 0,
    17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 16, 1, 0, 0, 0, 0, 0, 0,
    17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 11, 0, 0, 0, 0, 0, 0, 0,
    17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 3, 0, 0, 0, 0, 0, 0, 0,
    17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 10, 0, 0, 0, 0, 0, 0, 0, 0,
    17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 14, 1, 0, 0, 0, 0, 0, 0, 0, 0,
    17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 16, 4, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    17, 17, 17, 17, 17, 17, 17, 17, 17, 17, 16, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    17, 17, 17, 17, 17, 17, 17, 17, 17, 14, 4, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    17, 17, 17, 17, 17, 17, 17, 17, 10, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    17, 17, 17, 17, 17, 16, 11, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    14, 14, 12, 10, 6, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
static void jr_dial_draw(int32_t cx, int32_t cy, int32_t v, uint16_t c, uint16_t in)
{
    const uint16_t off = RGB(62, 64, 72);
    uint32_t ph = (uint32_t)((135 + 27 * clamp(v, 0, 100) / 10) % 360) * 11930465u;   /* (2^32 / 360) */
    int32_t ex = osc_sine(ph + 0x40000000u), ey = osc_sine(ph), x, y, big = v * 27 / 10 > 180;
    uint16_t mc[17], mo[17], mi[17];
    uint32_t i;
    if (cy + cv_oy + JR_DIAL_R + 2 < 0 || cy + cv_oy - JR_DIAL_R - 2 >= (int32_t)cv_h)
        return;                                         /* (not in this strip) */
    for (i = 1; i <= 16u; i++) {
        mc[i] = ux_mix(JR_BLACK, c, i * 100u / 16u);
        mo[i] = ux_mix(JR_BLACK, off, i * 100u / 16u);
        mi[i] = ux_mix(JR_BLACK, in, i * 100u / 16u);
    }
    for (y = -JR_DIAL_R - 1; y <= JR_DIAL_R + 1; y++) {
        if (cy + y + cv_oy < 0 || cy + y + cv_oy >= (int32_t)cv_h)
            continue;                                   /* (a row of another strip) */
        for (x = -JR_DIAL_R - 1; x <= JR_DIAL_R + 1; x++) {
            uint32_t at = (uint32_t)((y < 0 ? -y : y) * JR_DIAL_W + (x < 0 ? -x : x)), k = JR_DIAL_KR[at], kd = JR_DIAL_KD[at];
            if (kd == 17u) {
                cv_pset(cx + x, cy + y, in);
            } else if (k && !(y > 0 && y > (x < 0 ? -x : x))) {   /* the arc (not the gap at the bottom) */
                int32_t s = -x - y, e = x * ey - y * ex;        /* past the start (135), before the end */
                int lit = v > 0 && (big ? s >= 0 || e >= 0 : s >= 0 && e >= 0);
                cv_pset(cx + x, cy + y, lit ? mc[k] : mo[k]);
            } else if (kd) {
                cv_pset(cx + x, cy + y, mi[kd]);
            }
        }
    }
}
/* the knob page as eight round knobs, four over four (154 rows): a section's name at 5, the circle's centre at 40 with the
 * value inside, the knob's name at 62; the lower row 77 below; each in its section's colour. The knob being turned:
 * its disc in it, the value black. A section that goes on in the lower row: its name again there */
/* (UX) a knob whose number with its unit would not go in the circle in the others' letters shows it with none, at every
 * value: semitones ("-12st"), the filter's KEYBOARD ("20 %") and the arpeggio's PROB (50, 100) */
static void jr_nounit(uint32_t par, char *v)
{
    uint32_t e = str_len(v);
    if (e < 2u || !((v[0] >= '0' && v[0] <= '9') || v[0] == '-' || v[0] == '+'))
        return;
    if (par == P_APROB || (v[e - 2u] == 's' && v[e - 1u] == 't') || (v[e - 2u] == ' ' && v[e - 1u] == '%') || (v[e - 2u] == 'm' && v[e - 1u] == 's' && jr_pn() == &YEI_PMONO))   /* (J-MINI's times, as its panel: 600, then 1s) */
        while (e > 1u && !(v[e - 1u] >= '0' && v[e - 1u] <= '9'))
            v[--e] = 0;
}
#if !JR_HOST
static void smk_faders(void);           /* (main.c) */
#endif
static uint8_t jr_dmask = 0xFF;        /* the knobs jr_center_dials draws: all, or one cell alone (jr_draw_center) */
static int32_t jr_dx;                  /* and that cell's left edge (the canvas is the cell) */
/* a section's name on the canvas, centred on cx, 2 px from the screen's edges at the least, its capitals from row y. (J-CZ1)
 * "\1 ENV STEP": the page's own name first; (J-C80) "\2FEET": of the channel the pads edit, I or II */
static void jr_title(const yei_panel_t *pn, const yei_psec_t *e, int32_t cx, int32_t y)
{
    char b[24], c[24];
    const char *s = e->name;
    int32_t w;
    if (s[0] == 1) {
        str_cpy(b, jr_pgname(pn, jr_page), sizeof b);
        str_cpy(b + str_len(b), s + 1, sizeof b - str_len(b));
        s = b;
    } else if (s[0] == 2) {
        w = pn->phead && pn->phead(b, c);
        str_cpy(b, s + 1, sizeof b);
        str_cpy(b + str_len(b), w ? " II" : " I", 4);
        s = b;
    }
    w = (text_w(&AF_S, s) + 1) / 2;
    cx = clamp(cx, 2 + w, 238 - w);
    cv_text_in(cx - 100, y - (int32_t)AF_S_CAP_Y, 200, &AF_S, s, jr_gcol(pn, e->c), JR_BLACK);
}
static void jr_center_dials(const yei_panel_t *pn)
{
    const yei_psec_t *ks = jr_ksp(pn), *e;
    char n[JR_KN], v[24];
    const int8_t *ic;
    uint32_t k, lit = jr_lit();
    for (e = ks; jr_dmask == 0xFFu && e && e->name; e++) {
        int32_t r;
        for (r = e->a / 4; e->name[0] && r <= e->b / 4; r++)
            jr_title(pn, e, ((r == e->a / 4 ? e->a % 4 : 0) + (r == e->b / 4 ? e->b % 4 : 3) + 1) * 30, 3 + r * 77);
    }
    for (k = 0; k < 8u; k++) {
        const char *nm = jr_kdp(pn, k);
        const aafont_t *f = &AF_X;
        int32_t x = 30 + (int32_t)(k % 4u) * 60 - jr_dx, y = 40 + (int32_t)(k / 4u) * 77, nv, hot = k == lit, cap = AF_X_CAP_Y, w;
        uint16_t gc, in, ink;
        if (!nm || !jr_knob(k) || !(jr_dmask >> k & 1u))
            continue;
        gc = jr_gcol(pn, jr_sec(ks, k));
        in = hot ? gc : RGB(30, 32, 38), ink = hot ? JR_BLACK : gc;
        nv = jr_kshow(k, n, v);
        jr_nounit(jr_knob(k)->param, v);
        /* the figures large; a word, or what does not go in the disc so, smaller; a long word its first four */
        if ((!((v[0] >= '0' && v[0] <= '9') || v[0] == '-' || v[0] == '+') && str_len(v) > 2u) || text_w(f, v) > 28) {
            f = &AF_S, cap = AF_S_CAP_Y;
            jr_cut4(v, text_w(f, v) > 30);
        }
        jr_dial_draw(x, y, nv, gc, in);
        ic = pn->kicon && !jr_arpg ? pn->kicon(TSEL, jr_knob(k)->param) : 0;
        for (; ic && ic[2] != YEI_ICON_END; ic += 2)
            cv_line_t(x + ic[0], y + ic[1], x + ic[2], y + ic[3], ink, 2);
        if (!ic)
            cv_text_in(x - 20, y - 6 - cap, 40, f, v, ink, in);
        if (jr_kglobal(jr_knob(k)))                     /* (a white dot: every sound's, not this one's alone) */
            cv_rect(x - 1, y + 13, 3, 5, JR_WHITE), cv_rect(x - 2, y + 14, 5, 3, JR_WHITE);
        w = text_w(&AF_M, nm);                          /* (UX: a name wider than its cell keeps 2 px from the screen's edge) */
        if (w > 56)
            x += k % 4u == 0u ? w / 2 - 28 : k % 4u == 3u ? 28 - w / 2 : 0;
        cv_text_in(x - 60, y + 21 - (int32_t)AF_M_CAP_Y, 120, &AF_M, nm, gc, JR_BLACK);
    }
    if (jr_dmask == 0xFFu && pn->curve && !jr_arpg)
        pn->curve(0, 1);
}
static void jr_center_knobs(const yei_panel_t *pn)
{
    if (jr_dial()) {
        jr_center_dials(pn);
        return;
    }
    const yei_page_t *pg = jr_pgp(pn);
    char n[JR_KN], v[24];
    uint32_t k, lit = jr_lit();
    const yei_psec_t *ks = jr_ksp(pn);
    int32_t JR_BAR_Y_ = JR_BAR_Y + (ks ? 14 : 0), JR_BAR_H_ = JR_BAR_H - (ks ? 14 : 0);   /* (the bars shorter under the names) */
    for (; jr_cstrip && ks && ks->name; ks++) {         /* (0.7, UX / JJ) the sections' names over their bars, a line under each */
        int32_t x0 = JR_BAR_X + ks->a * 28 - 6, x1 = JR_BAR_X + ks->b * 28 + 18;
        cv_text_in((x0 + x1) / 2 - 40, JR_BAR_Y - 2 - (int32_t)AF_S_CAP_Y, 80, &AF_S, ks->name, pg->col, JR_BLACK);
        cv_rect(x0, JR_BAR_Y + 9, x1 - x0, 1, pg->col);
    }
    for (k = 0; jr_cstrip && k < 8u; k++) {
        const yei_knob_t *kn = jr_knob(k);
        int32_t x = JR_BAR_X + (int32_t)k * 28, nv, hgt, hot = k == lit;
        uint16_t c;
        if (!kn)
            continue;                                   /* (an empty knob: no bar) */
        nv = jr_kshow(k, n, v);
        c = kn->col ? kn->col : pg->col;
        hgt = clamp(nv, 0, 100) * (JR_BAR_H_ - 1) / 100;
        if (hot)                                        /* the knob being turned: framed white, 1 px outside */
            cv_rect(x - 1, JR_BAR_Y_ - 1, 14, JR_BAR_H_ + 2, JR_WHITE);
        cv_rect(x, JR_BAR_Y_, 12, JR_BAR_H_, JR_TRACK);   /* the track, 12 px; the bar 8 px in it */
        if (kn->show == 2u || kn->show == 3u) {         /* signed: from the middle */
            int32_t m = JR_BAR_Y_ + JR_BAR_H_ / 2, hh = (JR_BAR_H_ - 1) / 2;
            cv_rect(x + 2, m, 8, 1, JR_GRAY);
            if (hgt >= hh)
                cv_rect(x + 2, JR_BAR_B - hgt, 8, hgt - hh + 1, c);
            else
                cv_rect(x + 2, m, 8, hh - hgt + 1, c);
        } else {
            if (!hgt && nv > 0)                         /* (a little: 2 px, as UX's mock-up) */
                hgt = 2;
            cv_rect(x + 2, JR_BAR_B - hgt + 1, 8, hgt, c);
        }
        cv_text_in(x - 8, JR_BAR_B + 1, 28, &AF_S, kn->lab, jr_kglobal(kn) ? JR_GLOBAL_COL : hot ? JR_WHITE : JR_GRAY,
                   JR_BLACK);
    }
    if (jr_cstrip)
        return;
    k = jr_knob(jr_hot) ? jr_hot : jr_first_knob();
    jr_kshow(k, n, v);
    cv_text(10, 2, &AF_M, n, pg->col);                  /* (capitals on rows 4..17 of the centre) */
    cv_text_r(230, 2, &AF_M, v, JR_WHITE, JR_BLACK);
}

/* an envelope's four segments: v = A D S R (0..127), its colour; hot: the segment drawn thicker (-1 none) */
static void jr_env_line(const int32_t *v, uint16_t c, int32_t hot)
{
    int32_t a = 6 + v[0] * 50 / 127, d = 6 + v[1] * 50 / 127, r = 6 + v[3] * 50 / 127;
    int32_t top = JR_BAR_Y, bot = JR_BAR_B - 2, s = bot - v[2] * (bot - top) / 127;
    int32_t x0 = 12, x1 = x0 + a, x2 = x1 + d, x3 = 228 - r, x4 = 228;
    cv_line_t(x0, bot, x1, top, c, hot == 0 ? 3 : 2);
    cv_line_t(x1, top, x2, s, c, hot == 1 ? 3 : 2);
    cv_line_t(x2, s, x3, s, c, hot == 2 ? 3 : 2);
    cv_line_t(x3, s, x4, bot, c, hot == 3 ? 3 : 2);
}

/* the envelope view: the patch's ADSR in grey, the faders' in colour (one line where they have it), and under it
 * A D S R, an arrow by each fader still to reach the patch's value (the way to move it) */
static void jr_center_env(void)
{
    static const char *const L[4] = {"A", "D", "S", "R"};
    track_t *t = TSEL;
    int32_t pv[4], fv[4], k, y;
    jr_catch_check(t);
    for (k = 0; k < 4; k++) {
        pv[k] = jr_adsr(t, (uint32_t)k);
        fv[k] = (jr_caught >> k) & 1u ? pv[k] : clamp(JR_FADER(k), 0, 127);
    }
    if (!jr_cstrip) {
        cv_text(10, 2, &AF_M, jr_name, JR_WHITE);
        cv_text_r(230, 2, &AF_M, jr_val, JR_AMBER, JR_BLACK);
        return;
    }
    if (jr_pn()->fbank) {                               /* drawbars: each as its fader stands, up is more, 0 .. 8 */
        for (k = 0; k < 4; k++) {
            int32_t cx = 34 + k * 58, h = JR_BAR_H - 6, c = (jr_caught >> k) & 1u;
            int32_t a = JR_BAR_Y + (127 - pv[k]) * (h - 12) / 127, b = JR_BAR_Y + (127 - fv[k]) * (h - 12) / 127;
            cv_rect(cx - 3, JR_BAR_Y, 6, h, JR_TRACK);
            if (!c)
                cv_rrect(cx - 13, b, 26, 12, 3, JR_GRAY, JR_BLACK);
            cv_rrect(cx - 13, a, 26, 12, 3, c ? JR_AMBER : JR_WHITE, JR_BLACK);
            cv_text_in(cx - 28, JR_BAR_B + 1, 56, &AF_S, jr_pn()->fname[k], c ? JR_WHITE : JR_GRAY, JR_BLACK);
        }
        return;
    }
    cv_rect(8, JR_BAR_B - 2, 224, 1, JR_TRACK);
    if (jr_caught != 0x0Fu)
        jr_env_line(pv, JR_GRAY, -1);                   /* the patch's */
    jr_env_line(fv, JR_AMBER, jr_fhot < 4u ? (int32_t)jr_fhot : -1);   /* the faders' */
    for (k = 0; k < 4; k++) {
        int32_t cx = 30 + k * 58, caught = (jr_caught >> k) & 1u;
        if (k == 3 && jr_pn()->norel)                   /* (J-MINI: three faders, as the original has three knobs) */
            break;
        cv_text(cx - 12, JR_BAR_B + 1, &AF_S, L[k], caught ? JR_WHITE : JR_GRAY);
        if (caught)
            continue;
        for (y = 0; y < 6; y++)                         /* the arrow: up (the fader under the value) or down */
            cv_rect(cx + 6 - (fv[k] < pv[k] ? y : 5 - y), JR_BAR_B + 4 + y, 1 + 2 * (fv[k] < pv[k] ? y : 5 - y), 1, JR_AMBER);
    }
}

/* the 8 presets of the page chosen (PATCH), or the 8 USER slots of the page chosen (WRITE: red): each its number in
 * its list (Yei 0.3) and its name */
static void jr_center_patch(void)
{
    const track_t *t = TSEL;
    uint32_t k, cur = jr_cur(t), l = jr_write ? JR_LUSER : jr_plist % JR_NLIST, n = jr_list_len(l);
    if (!jr_cstrip) {                                   /* (0.7.8, UX, JJ 28) the pages of 8 as the top row of pads has */
        uint32_t w = jr_ppage / 8u * 8u;                /* them: each its first number, the one shown filled */
        for (k = 0; k < 8u; k++) {
            uint32_t a = (w + k) * 8u, on = w + k == jr_ppage;
            char nb[8];
            if (a >= n)
                break;
            fmt_int(nb, (int32_t)a + 1);
            uint16_t oc = !on ? JR_TRACK : jr_write ? JR_LED_ON : JR_PURPLE;   /* (WRITE: red, as its screen) */
            cv_rrect(1 + (int32_t)k * 30, 2, 28, 18, 4, oc, JR_BLACK);
            cv_text_in(1 + (int32_t)k * 30, 2 + CAP_IN(S, 18), 28, &AF_S, nb, on ? JR_BLACK : JR_WHITE, oc);
        }
        return;
    }
    for (k = 0; k < 8u; k++) {
        uint32_t lin = jr_ppage * 8u + k, idx = lin < n ? jr_list_at(l, lin) : YEI_NONE;
        int32_t x = k < 4u ? 0 : 121, y = JR_BAR_Y + 3 + (int32_t)(k % 4u) * 32, nw;
        char nm[17], nb[8];
        int cur1 = idx != YEI_NONE && idx == cur, has = idx != YEI_NONE && jr_name_of(idx, nm);
        uint16_t bg = cur1 ? (jr_write ? RGB(70, 14, 20) : RGB(42, 35, 56)) : JR_BLACK;
        if (idx == YEI_NONE)
            continue;
        fmt_int(nb, (int32_t)lin + 1);
        if (cur1)
            cv_rrect(x, y, 119, 28, 4, bg, JR_BLACK);
        nw = lin >= 99u ? 23 : 16;
        cv_text_r(x + nw, y + CAP_IN(S, 28), &AF_S, nb, jr_write || cur1 ? JR_LED_ON : JR_GRAY, bg);
        cv_text_tight(x + nw + 2, y + CAP_IN(M, 28), &AF_M, has ? nm : "(empty)", has ? JR_WHITE : JR_GRAY, bg,
                      114 - nw);                         /* (JJ: every name one size; a long one closer, whole) */
    }
}

/* (Yei 0.3) the PADS page: the 16 pads as two rows of 8 (as on the keyboard), each in the light its LED shows now
 * (jr_pad_col), its label in it (yei_pad_t.lab, else its name; two words: a line each). The line on top: the knob of the
 * page the knobs edit (the one shown before PADS), as on the other pages */
/* (0.7, JJ) a pad of several options: the one chosen as its label (the panel's own words, or its table by the pad's name) */
static const char *jr_pad_opt(const yei_panel_t *pn, const yei_pad_t *pd, uint32_t p)
{
    const yei_opt_t *o;
    const char *s = pn->pad_label ? pn->pad_label((int)JR_PX(pn, p)) : 0;
    if (s || !pn->opt || !pn->pad_lit || jr_write || jr_patch)
        return s;
    yei_step_n = 0;
    if (pn->pad_lit((int)JR_PX(pn, p)) <= 0 || !yei_step_n || yei_step_k > 4u)
        return 0;
    for (o = pn->opt; o->name; o++)
        if (str_eq(o->name, pd->name))
            return o->o[yei_step_k];
    return 0;
}
/* (0.7, UX) a wave's label as the panel draws it, 19 x JR_WAVE_H, 2 px thick, in colour c: 1 if s names one, a ~ before it
 * (y -99: only asked); each column joined to the one before it, no gap on a steep slope */
#define JR_WAVE_H 15
static int jr_wave(int32_t x, int32_t y, const char *s, uint16_t c)
{
    const int32_t m = JR_WAVE_H - 2;
    int32_t i, a, b = 0, k = str_eq(s, "~SAW") ? 1 : str_eq(s, "~TRI") ? 2 : str_eq(s, "~PLS") || str_eq(s, "~SQR") ? 3 : str_eq(s, "~SINE") ? 4 : str_eq(s, "~INV") ? 5 : 0;
    if (!k || y == -99)
        return k != 0;
    if (k == 3) {
        cv_rect(x + 1, y + m, 5, 2, c), cv_rect(x + 5, y, 2, JR_WAVE_H, c), cv_rect(x + 5, y, 8, 2, c);
        cv_rect(x + 12, y, 2, JR_WAVE_H, c), cv_rect(x + 12, y + m, 6, 2, c);
        return 1;
    }
    if (k == 1 || k == 5)                               /* (the saw's upright: after it, before it) */
        cv_rect(k == 1 ? x + 19 : x, y, 2, JR_WAVE_H, c);
    for (i = 0; i < 19; i++, b = a) {
        a = k == 4 ? m / 2 - ((osc_sine((uint32_t)i * 238609294u) * (m / 2)) >> 15) : k == 5 ? i * m / 18 :
            k == 1 ? m - i * m / 18 : m - (i < 10 ? i : 18 - i) * m / 9;
        b = i ? b : a;
        cv_rect(x + i + (k == 5), y + (a < b ? a : b), 2, (a < b ? b - a : a - b) + 2, c);
    }
    return 1;
}
/* (0.9.4, UX, approved by JJ on 25-Dec) the PADS page: each pad as large as its place, 28 x 48, its label inside it, one
 * size on every synth (AF_Y, 13 px: JJ, 26-Dec), short, the whole name on top when touched, in up to three lines (yei_pad_t.lab). (JJ, 26-Dec) in its section's colour:
 * lit, all of it, the label black; off, a fifth of it, the label in the colour. A free pad its outline alone */
#define JR_PAD_W 28
#define JR_PAD_H 48
#define JR_PAD_LH(n) ((n) > 2u ? 15 : 19)               /* the pitch of its n lines */
static void jr_pad_text(int32_t x, int32_t y, const char *s, uint16_t fg, uint16_t bg)
{
    char b[3][12];
    uint32_t i, n = 0, c = 0;
    if (jr_wave(x + 4, y + (JR_PAD_H - JR_WAVE_H) / 2, s, fg))
        return;
    if (s[0] && s[1] == '+' && s[2]) {                  /* 1+2, 1+2': one over the other, 3 px from a sign in the pad's middle (JJ) */
        char d[2] = {s[0], 0};
        cv_rect(x + 11, y + 23, 6, 2, fg), cv_rect(x + 13, y + 21, 2, 6, fg);
        cv_text_in(x, y + 5 - (int32_t)AF_Y_CAP_Y, JR_PAD_W, &AF_Y, d, fg, bg);
        d[0] = s[2], y += 30 - (int32_t)AF_Y_CAP_Y;
        cv_text_in(x, y, JR_PAD_W, &AF_Y, d, fg, bg);
        if (s[3])                                       /* (the ' beside it: the numbers stay in line) */
            cv_rect(x + 20, y + (int32_t)AF_Y_CAP_Y, 2, 5, fg);
        return;
    }
    for (i = 0; s[i] && n < 2u; i++) {
        if (s[i] == '|')
            b[n++][c] = 0, c = 0;
        else if (c < sizeof b[0] - 1u)
            b[n][c++] = s[i];
    }
    for (; s[i] && c < sizeof b[0] - 1u; i++)
        b[n][c++] = s[i];
    b[n++][c] = 0;
    y += (JR_PAD_H - AF_Y_CAP_H - (int32_t)(n - 1u) * JR_PAD_LH(n)) / 2 - (int32_t)AF_Y_CAP_Y;
    for (i = 0; i < n; i++)
        cv_text_in(x, y + (int32_t)i * JR_PAD_LH(n), JR_PAD_W, &AF_Y, b[i], fg, bg);
}
static void jr_center_pads(const yei_panel_t *pn)
{
    uint32_t p, lit, g = jr_pp2 && pn->pad2 ? 16u : 0u;
    const yei_psec_t *e;
    if (!jr_cstrip && pn->phead) {
        char a[24], b[24];
        int r = pn->phead(a, b);                        /* (the one the pads edit white) */
        if (r < 0) {                                    /* (nothing of its own to say now) */
            jr_center_knobs(pn);
            return;
        }
        cv_text(10, 2, &AF_M, a, r ? JR_GRAY : JR_WHITE);
        cv_text_r(230, 2, &AF_M, b, r ? JR_WHITE : JR_GRAY, JR_BLACK);
        return;
    }
    if (!jr_cstrip) {
        jr_center_knobs(pn);
        return;
    }
    for (p = 0; p < 16u; p++) {
        const yei_pad_t *pd = jr_pad_def(pn, p);        /* (pad 16: the framework's) */
        const char *s = pd->lab ? pd->lab : pd->name, *o = s && !jr_pad_ins(pn, p) ? jr_pad_opt(pn, pd, p) : 0;
        int32_t x = (int32_t)(p % 8u) * 30 + 1, y = JR_PADS_TOP + (int32_t)(p / 8u) * JR_PADS_PITCH;
        uint16_t c, bg = RGB(44, 44, 48);
        if (!s) {
            cv_rrect(x, y, JR_PAD_W, JR_PAD_H, 5, bg, JR_BLACK);
            cv_rrect(x + 1, y + 1, JR_PAD_W - 2, JR_PAD_H - 2, 4, JR_BLACK, bg);
            continue;
        }
        (void)jr_pad_col(pn, p, &lit);
        c = jr_gcol(pn, jr_sec(pn->psec, p + g));
        bg = lit ? c : ux_mix(JR_BLACK, c, 20);
        cv_rrect(x, y, JR_PAD_W, JR_PAD_H, 5, bg, JR_BLACK);
        jr_pad_text(x, y, o ? o : s, lit ? JR_BLACK : c, bg);
    }
    for (e = pn->psec; e && e->name; e++) {             /* (0.7, UX) the sections' names over their pads */
        int32_t r, a = e->a - (int32_t)g, b = e->b - (int32_t)g;
        for (r = a / 8; e->name[0] && a >= 0 && a < 16 && r <= b / 8; r++)
            jr_title(pn, e, ((r == a / 8 ? a % 8 : 0) + (r == b / 8 ? b % 8 : 7) + 1) * 15, 22 + r * JR_PADS_PITCH);
    }
}

/* (Yei 0.4, JJ) PARA's list: the three pages side by side, 8 rows each, a knob's label in its page's colour and its
 * value; the page the knobs edit brighter, its touched knob white. The line above: as the bars' */
#define JR_LV_ROW 16                   /* (JJ, UX, 25-Dec: 12 before; the thin band and footer gave 27 rows) */
#define JR_LV_W 80                     /* a column, what it leaves each side, the least between a name and its value */
#define JR_LV_X 3
#define JR_LV_GAP 5
/* the name and the value the same size (JJ); a word with no room beside its name: its first letters, three at the least
 * (DTY MON) */
static int32_t jr_lv_over(const char *lab, const char *v) { return text_w(&AF_S, lab) + JR_LV_GAP + text_w(&AF_S, v) - (JR_LV_W - 2 * JR_LV_X); }
static void jr_lv_fit(const char *lab, char *v)
{
    uint32_t l;
    char c;
    v[8] = 0;
    l = str_len(v);
    c = l ? v[l - 1u] : 0;
    if (c == '0' && l > 4u && v[l - 2u] == '.') {       /* (+10.0: +10) */
        if (jr_lv_over(lab, v) > 0)
            v[l - 2u] = 0;
        return;
    }
    if (c < 'A' || c > 'Z')
        return;
    jr_cut4(v, l > 4u && jr_lv_over(lab, v) > 0);
    for (l = str_len(v); l > 3u && jr_lv_over(lab, v) > 0;)
        v[--l] = 0;
}
static void jr_center_list(const yei_panel_t *pn)
{
    uint32_t pg, k, lit = jr_lit(), keep = jr_page, np = jr_npage(pn);
    char n[JR_KN], v[24];
    if (!jr_cstrip) {
        jr_center_knobs(pn);
        return;
    }
    uint32_t p0 = keep > 2u ? keep - 2u : 0u;           /* (three pages at once: up to the one the knobs edit) */
    for (pg = p0; pg < np && pg < p0 + 3u; pg++) {
        int32_t x = (int32_t)(pg - p0) * JR_LV_W;
        uint16_t pc = pn->pg[pg].col;
        jr_page = (uint8_t)pg;
        for (k = 0; k < 8u; k++) {
            const yei_knob_t *kn = jr_knob(k);
            int32_t y = JR_BAR_Y + (int32_t)k * JR_LV_ROW, cur = pg == keep, hot = cur && k == lit;
            if (!kn)
                continue;
            jr_kshow(k, n, v);
            jr_lv_fit(kn->lab, v);
            cv_text(x + JR_LV_X, y + 1, &AF_S, kn->lab, hot ? JR_WHITE : cur ? pc : JR_GRAY);
            cv_text_r(x + JR_LV_W - JR_LV_X, y + 1, &AF_S, v, hot || cur ? JR_WHITE : JR_GRAY, JR_BLACK);
        }
        for (k = 0; pn->pgname && pn->pgname(pg) && k < 8u; k++)   /* (UX: a page of one of several: which, in its first free row) */
            if (!jr_knob(k)) {
                cv_text(x + JR_LV_X, JR_BAR_Y + (int32_t)k * JR_LV_ROW + 1, &AF_S, pn->pgname(pg), pg == keep ? pc : JR_GRAY);
                break;
            }
        if (x)
            cv_rect(x, JR_BAR_Y + 2, 1, 8 * JR_LV_ROW - 2, JR_TRACK);
    }
    jr_page = (uint8_t)keep;
}

static void jr_draw_center(const yei_panel_t *pn)
{
    static uint32_t last, dlast, clast, dsig[8];
    static uint8_t dhot = 0xFF;                         /* (the knob drawn filled) */
    static uint8_t dok;                                 /* the round knobs are on the screen, drawn whole, as dlast / dsig say */
    uint32_t v = jr_patch || jr_write ? 3u : jr_view_t && jr_view == 2u ? 2u : jr_plv ? 4u : jr_pads ? 1u : 0u, h, k, l;
    uint32_t dial = v == 0u && jr_dial(), dh = 0, cs = 0, ds[8] = { 0 }, lit = jr_lit();
    h = jr_h(jr_h(jr_h(jr_h(2166136261u, v | jr_hue_n() << 4), jr_page | (uint32_t)jr_arpg << 7), jr_hot | lit << 4), (uint32_t)(uintptr_t)pn);
    if (v <= 1u || v == 4u) {                           /* the bars (PADS: its knob's line): what they show */
        char n[JR_KN], s[24];
        uint32_t keep = jr_page, pg;
        for (k = 0; k < 8u; k++) {
            uint32_t nv = (uint32_t)jr_kshow(k, n, s);
            h = jr_hs(jr_h(h, nv), s);
            if (dial) {                                 /* (a cell: its knob, name, value, and if it is being turned) */
                const char *nm = jr_kdp(pn, k);
                ds[k] = jr_hs(jr_h(jr_h(jr_h(2166136261u, nv), (uint32_t)(k == lit) | (jr_knob(k) ? 2u : 0u)),
                                   (uint32_t)(uintptr_t)nm), s);
            }
        }
        if (dial)                                       /* (and what is not a cell's: the synth, the page) */
            dh = jr_hs(jr_h(jr_h(2166136261u, jr_hue_n() << 8 | jr_page | (uint32_t)jr_arpg << 7), (uint32_t)(uintptr_t)pn), jr_pgname(pn, jr_page));
        if (dial)
            h = jr_h(jr_h(h, dh), cs = pn->curve && !jr_arpg ? pn->curve(0, 0) : 0u);
        for (pg = 0; v == 4u && pg < jr_npage(pn); pg++) {   /* (the list: every page's) */
            jr_page = (uint8_t)pg;
            for (k = 0; k < 8u; k++)
                h = jr_hs(jr_h(h, (uint32_t)jr_kshow(k, n, s)), s);
            h = jr_hs(h, jr_pgname(pn, pg));
        }
        jr_page = (uint8_t)keep;
        for (k = 0; v && k < 16u; k++)                  /* PADS: what the LEDs show */
            h = jr_h(h, jr_pad_col(pn, k, &l));
    } else if (v == 3u) {
        h = jr_h(jr_h(jr_h(jr_h(h, jr_plist), jr_ppage), jr_write), jr_cur(TSEL));
    } else {
        h = jr_hs(jr_hs(jr_h(h, (uint32_t)JR_FADER(0) | (uint32_t)JR_FADER(1) << 8 | (uint32_t)JR_FADER(2) << 16 |
                                    (uint32_t)JR_FADER(3) << 24), jr_name), jr_val);
        h = jr_h(jr_h(h, jr_caught), (uint32_t)jr_adsr(TSEL, 0) | (uint32_t)jr_adsr(TSEL, 1) << 8 |
                 (uint32_t)jr_adsr(TSEL, 2) << 16 | (uint32_t)jr_adsr(TSEL, 3) << 24);
    }
    if (h == last && !ui.force)
        return;
    last = h;
    if (dial && dok && dh == dlast && !ui.force) {
        /* (0.7, JJ: the knobs felt late; as LIVEnPERF 2.7's lnp_panel_draw) the same page of round knobs and only
         * values moved: each cell that changed, alone: 60 x 60 from the strip's top (17, 94), the circle, the value
         * in it and the name under it; the sections' names and lines are over the cells and stay */
        uint32_t ch = 0;
        for (k = 0; k < 8u; k++) {
            if (ds[k] != dsig[k])
                ch |= 1u << k;
        }
        dhot = (uint8_t)lit;
        for (k = 0; k < 8u; k++) {
            int32_t y0 = 17 + (int32_t)(k / 4u) * 77;
            if (!(ch >> k & 1u))
                continue;
            dsig[k] = ds[k];
            cv_begin(60, 60, JR_BLACK);
            cv_oy = -y0;
            jr_dmask = (uint8_t)(1u << k);              /* (QA Y70-27: with its row's neighbours, cut by the canvas: a name
                                                         * wider than its cell, MOD MIX, reaches into the next one) */
            if (k % 4u)
                jr_dmask |= (uint8_t)(1u << (k - 1u));
            if (k % 4u != 3u)
                jr_dmask |= (uint8_t)(1u << (k + 1u));
            jr_dx = (int32_t)(k % 4u) * 60;
            jr_center_dials(pn);
            jr_dmask = 0xFF;
            jr_dx = 0;
            cv_oy = 0;
            cv_blit((k % 4u) * 60u, (uint32_t)(JR_HEAD_H + JR_BAND_HC + y0));
        }
        if (cs != clast || (cs && ch >> 5)) {           /* (the curve alone: it moved, or a cell under it was drawn) */
            clast = cs;
            cv_begin(180, 60, JR_BLACK);
            cv_oy = -94;
            pn->curve(60, 1);
            cv_oy = 0;
            cv_blit(60, (uint32_t)(JR_HEAD_H + JR_BAND_HC + 94));
        }
        return;
    }
    dok = (uint8_t)dial;
    dlast = dh;
    clast = cs;
    dhot = (uint8_t)lit;
    for (k = 0; k < 8u; k++)
        dsig[k] = ds[k];
    /* 125 rows, more than the canvas (CV_MAX, 124): two strips, the line of the knob's name and value (rows 0..22)
     * and the rest from the bars' white frame down; each drawn whole, cv_oy moving it up (nothing crosses row 23) */
    for (k = 0; k < 3u; k++) {                          /* (0.7: the PADS page's taller centre: the rest in two) */
        int32_t rest = JR_CH - (JR_BAR_Y - 1), h1 = rest > 124 ? rest / 2 : rest;
        int32_t y0 = k == 0u ? 0 : k == 1u ? JR_BAR_Y - 1 : JR_BAR_Y - 1 + h1, hh = k == 0u ? JR_BAR_Y - 1 : k == 1u ? h1 : rest - h1;
        if (v == 0u && jr_dial())                       /* (the round knobs: strips that cut no text: 0, 17, 77) */
            y0 = k == 0u ? 0 : k == 1u ? 17 : 77, hh = k == 0u ? 17 : k == 1u ? 60 : JR_CH - 77;
        if (hh <= 0)
            break;
        cv_begin(240, (uint32_t)hh, JR_BLACK);
        cv_oy = -y0;
        jr_cstrip = (uint8_t)k;
        if (v == 3u)
            jr_center_patch();
        else if (v == 2u)
            jr_center_env();
        else if (v == 4u)
            jr_center_list(pn);
        else if (v == 1u)
            jr_center_pads(pn);
        else
            jr_center_knobs(pn);
        cv_oy = 0;
        cv_blit(0, (uint32_t)(JR_HEAD_H + JR_BAND_HC + y0));
#if !JR_HOST
        if (v == 2u)
            smk_faders();                               /* (the envelope view while a fader moves: its sound is not late by the
                                                         * strips; what moved meanwhile is drawn in the next frame) */
#endif
    }
}

/* at power-on (main.c, after the session restored): one instrument. Track 1 plays a Yei synth (an old session with
 * another engine goes back to J-106's A11) with its patch loaded again through the store, as the Juno at power-on
 * (changes that were not saved are gone); tracks 2..4 play JUNO, muted; HOME on the panel's screen */
static uint8_t jr_old_cleared;                 /* main.c, from storage.c st_owner_cleared: another firmware's data was
                                                * cleared on this boot (host tests set it) */
static uint16_t jr_last_on = YEI_NONE;            /* main.c, from yei_last.c: the preset that was playing at power-off */
static void jr_boot(void)
{
    uint32_t i, was = jr_last_on;
    for (i = 0; i < JR_NLIST; i++)                      /* (the lists' last played: from power-on) */
        jr_last[i] = 0;
    song.sel = 0;
    for (i = 0; i < NTRK; i++) {
        track_t *t = &trk[i];
#ifdef JU8_SVC
        if (i == 1u && pair_mode())                     /* (J-8's LOWER, loaded with UPPER) */
            continue;
#endif
        if (!i && (was != YEI_NONE || yei_panel_for((uint8_t)eng_idx(t->eng_req)))) {
            uint32_t c = jr_cur(t);                     /* (a U slot too: the session keeps it, project.c) */
            int ok = (was != YEI_NONE && jr_load_q(was, 1)) || (c != YEI_NONE && jr_load_q(c, 1));
            if (!ok && t->user) {                       /* (that slot emptied since: the preset it came from) */
                t->user = 0;
                c = jr_cur(t);
                ok = c != YEI_NONE && jr_load_q(c, 1);
            }
            if (!ok)
                jr_load_q(0, 1);                        /* (a sound from elsewhere: A11) */
        } else if (eng_idx(t->eng_req) != ENGI_JUNO) {
            set_engine_of(t, ENGI_JUNO);
        }
        if (i)
            t->p[P_MUTE] = 1;
    }
#if YEI
    rp_put(RP_CLICK, 0);                                /* (0.4, QA: a CLICK, a COUNT-IN or AUTO SELECT set on 0.3 */
    rp_put(RP_COUNTIN, 0);                              /* stays off: their rows are gone, only synths) */
    ui_rec_prefs &= (uint8_t)~(PREF_MIDI_FOLLOW >> 8);
    if (mch_get(0) >= MCH_N - 1u)
        mch_set(0, 0);                                  /* (0.4, QA: OFF is gone from MIDI CHANNEL: channel 1) */
    song.g[G_ROUTE] = 5;                                /* (0.4, QA R-02: MIDI IN TRACK, its row gone: MENU > MIDI
                                                         * CHANNEL is the channel track 1 listens to, OMNI or 1..16) */
    ui_prefs &= ~PREF_RESTORE_OFF;                      /* (0.4, QA UI-10: RESTORE LAST is gone from MENU: always on, the
                                                         * last preset played comes back at power-on, autosave) */
#endif
    {
        uint32_t c = jr_cur(TSEL);
        jr_plist = (uint8_t)jr_list_cur(TSEL);
        jr_ppage = (uint8_t)(c == YEI_NONE ? 0u : jr_lin(c) / 8u);
    }
    jr_dirty = 0;
    ui.home = 1;
    ui.force = 1;
    if (jr_old_cleared) {                               /* YEI-G-10: the first boot after another firmware (LIVEnPERF)
                                                         * cleared its data: said once (the tag is ours from now on) */
        jr_old_cleared = 0;
        ui_message("OLD DATA GONE");
        ui.msg_t = 250;
    }
}

/* the whole screen (ui_draw.c ui_draw_page, on HOME with a Yei synth's track) */
static void jr_draw(void)
{
    uint8_t mono = ux.mono, light = ux.light;
    const yei_panel_t *pn = jr_pn();
    if (!pn)
        return;
    if (pn != jr_pshown) {                              /* (another synth: jr_poll does it too) */
        jr_page_kind(jr_pshown);
        jr_pshown = pn;
        jr_pp2 = 0;                                     /* (another synth: its first page of pads) */
        if (jr_pk)
            jr_pk = jr_pads = 0;
        jr_page_for(pn);
        ui.force = 1;
    }
    if (jr_page >= jr_npage(pn))                        /* (a page this synth does not have: its first) */
        jr_page = 0;
    if (mono || light) {                                /* the panel's screen keeps its colours in any palette (GREY */
        ux.mono = ux.light = 0;                         /* and MONO would grey the text): the text ramps in colour */
        ux.gen++;
    }
    jr_lim_poll();
    jr_draw_status(pn);
    jr_draw_name(pn);
    jr_draw_center(pn);
    jr_draw_bank(pn);
    if (mono || light) {
        ux.mono = mono;
        ux.light = light;
        ux.gen++;
    }
    if (ui.msg_t == 1u && fm1_ms - ui.msg_ms < JR_MSG_MS)
        ;                                               /* (Yei 0.3, JJ: a message stays 2.5 s at least (0.3.1); a new one
                                                         * replaces it at once) */
    else if (ui.msg_t && !--ui.msg_t && ui.msg2[0]) {   /* (the timers Felucca's drawing runs) */
        str_cpy(ui.msg, ui.msg2, sizeof ui.msg);
        ui.msg2[0] = 0;
        ui.msg_t = 60;
    }
    if (ui.bpm_t)
        ui.bpm_t--;
    if (ui.hot_t)
        ui.hot_t--;
    if (ui.help_t)
        ui.help_t--;
    if (jr_view_t && !--jr_view_t)
        jr_view = 0;
    ui.force = 0;
}

/* (0.7.6) the editor's commands 90 .. 92 (editor_yei.c): a preset loaded as < and > load it (the user's version, its
 * voice), what the selected track plays saved as BT saves it, and which preset that is */
#define JR_ED 1
static int jr_ed_load(uint32_t idx) { return jr_load_q(idx, 1); }
static uint32_t jr_ed_now(uint32_t *dirty)
{
    uint32_t c = jr_cur(TSEL);
    *dirty = c != YEI_NONE && jr_dirty && jr_dirty_of == c;
    return c;
}
static uint32_t jr_ed_store(uint32_t idx, const char *name)   /* the reply's rc: 0 ok, 1 arguments, 2 flash, 3 full, 4 stop */
{
    track_t *t = TSEL;
    uint32_t cur = jr_cur(t), k = idx % YEI_GSIZE;
    int rc;
    if (idx >= YEI_NPRESET || cur == YEI_NONE || (idx / YEI_GSIZE == YEI_GU ? k >= JR_NUSER : idx != cur))
        return 1;                                       /* (a preset's version: the one it plays; else a J-FAV slot) */
    jr_stop_first();
    if (transport_busy())
        return 4;
    jr_seq_cancel_all();
    jr_glide_flush(t);
    ypn_swap(1);
    st_defer = 1;
    if (idx / YEI_GSIZE == YEI_GU) {
        char n[17];
        if (!name[0]) {
            jr_name_of(cur, n);
            n[12] = 0;
            name = n;
        }
        rc = up_store(k, name);
        st_defer = 0;
        if (rc == 0 || rc == 3 || rc == UP_LATER) {
            t->user = (uint8_t)(k + 1u);
            jr_caught_of = (uint16_t)jr_cur(t);
            jr_caught_gen = jr_load_gen;
            jr_plist = JR_LUSER;
            jr_ppage = (uint8_t)(k / 8u);
            jr_last[JR_LUSER] = (uint16_t)(idx + 1u);
            rc = 0;
        } else {
            rc = rc == 1 ? -1 : -2;
        }
    } else {
        rc = yei_store_save_named((uint16_t)idx, name[0] ? name : 0);
        st_defer = 0;
        rc = rc >= YEI_OK ? 0 : rc == YEI_EARG ? -1 : rc == YEI_EFULL ? -3 : rc == YEI_EBUSY ? -4 : -2;
    }
    ypn_swap(0);
    jr_write = 0;
    jr_save_of = 0;
    if (!rc)
        jr_dirty = 0;
    ui.force = 1;
    return (uint32_t)-rc;
}
#else
#define JR106 0
#endif
