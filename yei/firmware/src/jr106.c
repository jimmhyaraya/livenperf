/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Fabio Lopes Music (FLM Firmware Lab)
 * Jr-106: the SMK-37 Pro's panel and screen for the JUNO engine (eng_juno.c), as the approved panel map has them.
 * LIVEnPERF Yei Edition: the same panel made table-driven, one yei_panel_t per synth (yei_panel.h, yei_panels_*.c):
 * J-106 (JUNO), J-MINI (LADDER), J-PRO (POLYMOD), J-FISA (WHEEL), J-C80 (DUAL). The selected track's engine picks the panel
 * (yei_panel_for); active while that track plays a Yei synth and the screen is on HOME with no menu, layer or dialog
 * open (jr_active). Anything else is Felucca as ever.
 *   K1..K8      three pages of the panel's (yei_page_t), PAD 1 (KNOBS) or KNOB BANK cycles them, each in its colour,
 *               then (Yei 0.3) the PADS page: the 16 pads drawn as their LEDs show them, each with its name
 *               (jr_center_pads); the knobs there still edit the page shown before it (FX), its knob's line on top.
 *               Continuous values read 0.0 .. 10.0, as the Juno's panel (the 128 steps underneath); the Jr-106's own
 *               acceleration (jr_kaccel: a click at a time, a step; a turn in ~1.8 s, the whole travel) and the values
 *               gliding to where the knob put them (jr_glide). J-106: VCF (orange) FREQ RES ENV KYBD VCF-LFO HPF
 *               LFO-RATE LFO-DELAY; DCO (red) DCO-LFO PWM SUB NOISE VCA-LEVEL PORTA TUNE (K8 empty); FX (blue) VOLUME
 *               REV-TYPE REV-LEVEL DLY-TYPE DLY-TIME DLY-LEVEL DRIVE INSERT (yei_panels_106.c)
 *   FADER 1..4  ENV bank: the selected track's A D S R, each taking over once it reaches the patch's value (the
 *               envelope view, for a moment: the patch's in grey, the faders' in colour, an arrow on each fader still
 *               to move); FADER BANK: ENV <-> FX, the FX page's VOLUME REV-LEVEL DLY-LEVEL DRIVE (jr_ffx, main.c);
 *               (Yei 0.3) the footer always says which: FADERS ENV / FX (jr_draw_fbank)
 *   PADS        SWITCHES layer: pad 1 KNOBS and pad 3 GROUP (the framework's), the others the synth's (pad_press /
 *               pad_lit; J-106: RANGE PULSE SAW PWM-LFO/MAN ENV+/- ENV/GATE | CHORUS OFF I II I+II, LFO TRIG, HOLD, -,
 *               MANUAL; a pad with no name is free: dark, nothing). PATCH layer (PATCH tapped): top row = BANK,
 *               bottom row = NUMBER, OCT- / OCT+ = the group
 *               (A B: 106, C D: 60, M: J-MINI, P: J-PRO, O: J-FISA, E: J-C80, U: the user's; an empty group is skipped)
 *   PATCH       tap: the PATCH layer; held: the menu (Felucca's HOME; Yei: RESTORE ALL there). < / > and K4 on Felucca
 *               pages: the presets in the order yei_order_at gives (yei_store.c; the web editor sets it)
 *   BT          tap: SAVE in place (the user's version of the preset, yei_store_save; a U preset: its slot again);
 *               held 2 s: WRITE, save as (into the U group: top pads BANK 1..4, bottom pads NUMBER)
 *   ARP         (Yei 0.3) tap: the arpeggiator on / off (pad 15's before; its LED lit while on, the beat while it
 *               plays); held JR_LR_HOLD: its settings pages (Felucca's ARP pages, as the button opened them before)
 *   NOTE REPEAT (Yei 0.3) HOLD: a tap on / off (pad 14's before), its LED lit while on (jr_hold_btn)
 *   SEQ, SEQ PLAY  the synth's (panel->seq_btn; J-106: SEQ the chorus, SEQ PLAY the arpeggio's mode). No sequencer:
 *               on Felucca's pages too they are the synth's, in the menu nothing (jr_seq_guard); no step ever plays
 *               (seq.c seq_play), nothing is recorded (song.rec off)
 *   SEQ REC     held 2 s: BACK TO FACTORY (yei_store_reset: the preset's user's version deleted, the factory sound
 *               loaded again; refused: it says so); a tap does nothing
 *   WRITE       an occupied U slot: the first tap asks ("U23 USED: TAP AGAIN"), the second replaces it
 *   MOD wheel   vibrato from the LFO (voice.c), as pushing the Juno's bender lever
 * Every preset load goes through yei_store_load first (the user's version, when there is one; the EDITED tag).
 * Preset numbers (yei_panel.h): group * 64 + bank * 8 + number, groups A B C D M P O E U. */
#if (BOARD_SMK37 || defined(JR_HOST)) && FELUCCA_JUNO
#define JR106 1
#if defined(JR_HOST) && !BOARD_SMK37                /* tests/yei_render.c: the screen alone, on the host */
static int32_t smk_master = 724;
static volatile uint8_t smk_pad_jr, smk_k1_jr;
static volatile uint16_t smk_pad_hits;
static int16_t jr_host_fader[4];
static uint8_t smk_fbank;                             /* (ui_input.c's on the SMK: FADER BANK 0 ENV, 1 FX) */
#define SMK_ENC_MASTER 0u
#define SMK_BTN_KNOB_BANK 0u
#define JR_FADER(i) jr_host_fader[i]
#define fm1__lock() 0u
#define fm1__unlock(k) ((void)(k))
#define padled_set(...) ((void)0)
#else
#define JR_FADER(i) fm1_in.fader[i]
#endif
#include "yei_panel.h"
#define YEI_NPRESETS YEI_NPRESET                     /* the store's key space: the 576 preset numbers (yei_panel.h) */
#include "yei_store.h"
#include "yei_logos.h"                               /* tools/gen_jr_logo.py: the "Yei" signature (YEI_SIG_*) */
static int up_store(uint32_t k, const char *name);  /* (upreset.c) */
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
    {'U', 0, YEI_NOENG, 0, JR_NUSER, "USER", 0xC8C8C8},
};

static uint8_t jr_page;                /* the knob page: 0 1 2 */
static uint8_t jr_pads;                /* (Yei 0.3) the PADS page shown, after the last knob page: the knobs still
                                        * edit jr_page's (the page shown before it) */
static uint8_t jr_patch;               /* pads: 0 SWITCHES, 1 PATCH */
static uint8_t jr_write;               /* 1: WRITE (BT held) is choosing the U slot */
static uint8_t jr_wr_arm;              /* WRITE: 1 + the occupied U slot tapped once (tapped again: replaced) */
static uint8_t jr_group, jr_bank;      /* PATCH / GROUP / WRITE: the group (YEI_GA .. YEI_GU) and the bank chosen */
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
#define JR_VIEW_T 50u                  /* ~1.5 s of the envelope view, then the bars again */
/* REV TYPE: ROOM HALL SPRING (G_RTYPE 0, 2, 1), each with its size and damping fixed (as the System-8's types) */
static const char *const JR_RTN[3] = {"ROOM", "HALL", "SPRING"};
static const uint8_t JR_RTG[3] = {0, 2, 1}, JR_RSZ[3] = {60, 85, 70}, JR_RDP[3] = {70, 60, 45};
static uint8_t jr_caught, jr_fpos[4] = {0xFF, 0xFF, 0xFF, 0xFF};   /* the faders that took over the ADSR; where they stand */
static uint16_t jr_caught_of = 0xFFFF;                           /* .. for this patch (another one: none) */
static uint32_t jr_load_gen = 1;       /* bumped by every load of the framework (the same number again too: BACK TO
                                        * FACTORY, PATCH to the patch playing, RESTORE ALL) */
static uint32_t jr_caught_gen;         /* .. jr_caught_of's load (another load of the same number: none caught) */

const yei_panel_t *yei_panel_for(uint8_t engi)
{
    static const yei_panel_t *const P[5] = {&YEI_P106, &YEI_PMONO, &YEI_PFIVE, &YEI_PCOMBO, &YEI_P80};
    uint32_t i;
    for (i = 0; i < 5u; i++)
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
    return yei_panel_for((uint8_t)eng_idx(TSEL->eng_req));
}
static int jr_track(void) { return jr_pn() != 0; }
static int jr_active(void)
{
    return jr_track() && ui.home && !ui.menu && !ui.confirm && !ui.layer && !ui.ly && !name_on();
}
static int32_t jr_rtype(void) { return song.g[G_RTYPE] == 2 ? 1 : song.g[G_RTYPE] == 1 ? 2 : 0; }   /* JR_RTN's */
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
static uint32_t yg_banks(uint32_t g) { return (yg_count(g) + 7u) / 8u; }

/* the patch the track plays: its preset number (yei_panel.h), YEI_NONE for a sound from elsewhere */
static uint32_t jr_cur(const track_t *t)
{
    uint32_t g, e = eng_idx(t->eng_req);
    if (t->user && t->user <= JR_NUSER)
        return YEI_GU * YEI_GSIZE + t->user - 1u;
    for (g = 0; g < YEI_GU; g++)
        if (YEI_GROUPS[g].engi == e && t->preset >= YEI_GROUPS[g].first && t->preset - YEI_GROUPS[g].first < yg_count(g))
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
/* "A11" .. "D88", "M11", "U11" .. "U48" */
static void jr_label(uint32_t idx, char *b)
{
    b[0] = idx < YEI_NPRESET ? YEI_GROUPS[idx / YEI_GSIZE].letter : '-';
    b[1] = (char)('1' + (idx / 8u) % 8u);
    b[2] = (char)('1' + idx % 8u);
    b[3] = 0;
}

/* the knob j of the page shown (0: an empty one) */
static const yei_knob_t *jr_knob(uint32_t j)
{
    const yei_panel_t *pn = jr_pn();
    const yei_knob_t *k;
    if (!pn || j >= 8u)
        return 0;
    k = &pn->pg[jr_page % 3u].k[j];
    return k->lab && k->lab[0] ? k : 0;
}
static uint32_t jr_npage(const yei_panel_t *pn)
{
    uint32_t n = 0;
    while (n < 3u && pn->pg[n].name)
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
    ui.force = 1;
}
/* (the panels' pads: yei_panels_*.c) a track parameter set, the patch marked changed */
static void yei_put(track_t *t, uint32_t id, int32_t v) { jr_put(t, id, v); }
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
    jr_gl_acc = clamp(jr_gl_acc + (int32_t)(now - jr_gl_ms) * JR_GLR, 0, 8 << 8);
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
static int32_t jr_lo(const param_desc_t *d, uint32_t show) { return show == 2u || d->min > 0 ? d->min : 0; }

/* a track parameter: s detents (accelerated, knob j); a continuous one glides there */
static void jr_step(track_t *t, uint32_t id, int32_t s, uint32_t j, uint32_t show)
{
    const param_desc_t *d = track_desc(t, id);
    int32_t lo = jr_lo(d, show);
    int32_t v = clamp(jr_target(t, id) + (d->fmt == F_ENUM ? s : jr_kaccel(j, s, d->max - lo)), lo, d->max);
    if (d->fmt == F_ENUM)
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

static void jr_turn(uint32_t j, int32_t s)
{
    track_t *t = TSEL;
    const yei_knob_t *k = jr_knob(j);
    if (!k)
        return;                                         /* (an empty knob) */
    jr_hot = (uint8_t)j;
    jr_view_t = 0;                                      /* (the bars again, at once) */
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
        int32_t r = clamp(jr_rtype() + (s > 0 ? 1 : -1), 0, 2);
        song.g[G_RTYPE] = JR_RTG[r];
        song.g[G_RSIZE] = JR_RSZ[r];
        song.g[G_RDAMP] = JR_RDP[r];
        return;
    }
    case YEI_K_DLYTYPE: jr_gstep(G_JDTYPE, s > 0 ? 1 : -1, j); return;
    case YEI_K_DLYTIME: jr_gstep(G_JDTIME, s, j); return;
    case YEI_K_TUNE:                                    /* TUNE: global, in cents */
        song.g[G_TUNE] = (int16_t)clamp(song.g[G_TUNE] + s, GP[G_TUNE].min, GP[G_TUNE].max);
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
        if (k->param < P_COUNT)
            jr_step(t, k->param, s, j, k->show);
        return;
    }
}

/* knob j of the page shown: its name and value as the screen says them (n holds 16, v 24); -> 0..100, its bar */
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
    str_cpy(n, k->name ? k->name : k->lab, 16);
    switch (k->param) {
    case YEI_K_ENV:
        x = jr_target(t, P_ED_FLT);
        if (x < 0)
            str_cpy(n + str_len(n), " -", 16 - str_len(n));
        {
            int32_t mx = x < 0 ? 64 : 63;               /* (the full travel either way reads 10.0: + 63, - 64) */
            x = x < 0 ? -x : x;
            jr_fmt10(v, x, 0, mx);
            return clamp(x, 0, mx) * 100 / mx;
        }
    case YEI_K_VOLUME:
        jr_fmt10(v, smk_master, 0, 1023);
        return clamp(smk_master, 0, 1023) * 100 / 1023;
    case YEI_K_REVTYPE:
        str_cpy(v, JR_RTN[jr_rtype()], 24);
        return jr_rtype() * 50;
    case YEI_K_DLYTYPE: case YEI_K_DLYTIME: case YEI_K_TUNE:
        id = k->param == YEI_K_DLYTYPE ? G_JDTYPE : k->param == YEI_K_DLYTIME ? G_JDTIME : G_TUNE;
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
    if (d->fmt == F_ENUM || k->show == 1u) {            /* the engine's names */
        param_format(d, x, v, &unit);
        str_cpy(v + str_len(v), unit, 24 - str_len(v));
    } else if (k->show == 2u)
        jr_fmt10s(v, x, lo, d->max);
    else
        jr_fmt10(v, x, lo, d->max);
    if (k->show == 2u && lo < 0 && d->max > 0)          /* signed: 50 at 0 */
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
        if (s)
            jr_turn(j, s);                              /* (jr_kaccel: the Jr-106's own acceleration) */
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
/* KNOBS / KNOB BANK: 1 -> 2 -> FX -> PADS -> 1. The PADS page keeps the page before it and its knob (the knobs edit
 * it) */
static void jr_page_next(void)
{
    const yei_panel_t *pn = jr_pn();
    if (!jr_pads && jr_page + 1u >= jr_npage(pn)) {
        jr_pads = 1;
        ui_message("KNOBS: PADS");
        return;
    }
    jr_page = (uint8_t)(jr_pads ? 0u : jr_page + 1u);
    jr_pads = 0;
    jr_hot = jr_first_knob();
    ui_say("KNOBS: ", pn->pg[jr_page].name);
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
    if (yei_store_edited((uint16_t)idx))                /* its parameters, yei_store_apply) */
        (void)yei_store_apply((uint16_t)idx);
}

/* load patch idx: a factory one, or a U slot that holds a Yei synth's sound (an empty one says so) */
static int jr_load_q(uint32_t idx, int quiet)
{
    char l[6], n[17];
    jr_label(idx, l);
    if (idx >= YEI_NPRESET || !jr_name_of(idx, n)) {
        if (!quiet)
            ui_say(l, idx >= YEI_NPRESET ? " -" : " EMPTY");
        return 0;
    }
    jr_seq_cancel_all();                                /* (a SEQ function held: back first, on the patch it was for) */
    {
        uint32_t k;
        for (k = 0; k < 4u; k++)                        /* (the knobs' glides: not into the patch loaded) */
            jr_gl[k].on = 0;
    }
    jr_load_gen++;                                      /* (the faders pick the values up again, also from the same */
    if (idx / YEI_GSIZE != YEI_GU)                      /* number: BACK TO FACTORY, PATCH, RESTORE ALL) */
        jr_apply(idx);
    else if (up_load(idx % YEI_GSIZE) == 0)
        TSEL->user = (uint8_t)(idx % YEI_GSIZE + 1u);
#ifdef ENGI_LADDER
    if (eng_idx(TSEL->eng_req) == ENGI_LADDER && TSEL->p[P_VOICE] == V_POLY)   /* (QA P-16 / P-18: J-MINI is mono, */
        TSEL->p[P_VOICE] = V_LEGATO;                    /* also a U slot saved in POLY) */
#endif
    jr_dirty = 0;
    jr_group = (uint8_t)(idx / YEI_GSIZE);
    jr_bank = (uint8_t)((idx / 8u) % 8u);
    ui.force = 1;
    if (!quiet) {
        str_cpy(l + 3, " ", 2);
        ui_say(l, n);
    }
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
/* (ui.c midi_pc_load) MIDI Program Change n on a Yei synth's selected track: the patch the panel's PATCH would load
 * (jr_load: the user's version when there is one), numbered within the current group's synth: 0.. the presets of its
 * groups from the current pair on (J-106: A B, or C D; J-FISA: O alone, never the WHEEL's other sounds), U its slots.
 * A program past the last, or an empty U slot, is ignored. 0: not the panel's (Felucca's own load) */
static int jr_midi_pc(track_t *t, uint32_t n)
{
    uint32_t cur, g, k, e;
    if (t != TSEL || !jr_track())
        return 0;
    cur = jr_cur(t);
    e = eng_idx(t->eng_req);
    if (cur != YEI_NONE)
        g = cur / YEI_GSIZE;
    else {
        for (g = 0; g < YEI_GU && !(YEI_GROUPS[g].engi == e && yg_count(g)); g++)
            ;
        if (g == YEI_GU)
            return 1;
    }
    if (g == YEI_GU) {
        char b[17];
        if (n < JR_NUSER && jr_name_of(YEI_GU * YEI_GSIZE + n, b))
            (void)jr_load(YEI_GU * YEI_GSIZE + n);
        return 1;
    }
    e = YEI_GROUPS[g].engi;
    for (k = 0; k < g && YEI_GROUPS[k].engi != e; k++)  /* (the synth's first group: the pair the current one is in) */
        ;
    if ((g - k) & 1u)
        g--;
    for (; g < YEI_GU && YEI_GROUPS[g].engi == e && n >= yg_count(g); g++)
        n -= yg_count(g);
    if (g < YEI_GU && YEI_GROUPS[g].engi == e && n < yg_count(g))
        (void)jr_load(g * YEI_GSIZE + n);
    return 1;
}

/* < / > (and K4 on Felucca's pages): the patch before / after in the order yei_order_at gives, those that hold one */
static void jr_patch_step(int32_t d)
{
    uint32_t n = yei_order_count(), cur = jr_cur(TSEL), pos, k, idx = YEI_NONE;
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
        if (jr_name_of(idx, b))
            break;
    }
    if (k < n)
        jr_load(idx);
}

/* Yei 0.2: < / > held (JR_LR_HOLD): the next / previous synth, in the order J-106 J-MINI J-PRO J-FISA J-C80 (round; the
 * user's U slots are no synth of their own: a U sound counts as its engine's synth). Its first preset in the < / >
 * order (yei_store.c: the user's order; A11 .. as shipped), its name shown large. jr_synth_of: the synth (0..4) of the
 * track's engine */
#define JR_LR_HOLD 600u
#if BOARD_SMK37
#define JR_BTN_L SMK_BTN_LEFT
#define JR_BTN_R SMK_BTN_RIGHT
#else
#define JR_BTN_L 2u                                     /* (the host tests: the SMK's bits) */
#define JR_BTN_R 3u
#endif
static const uint8_t JR_SYN_G[5] = {YEI_GA, YEI_GM, YEI_GP, YEI_GO, YEI_GE};
static const char *const JR_SYN_NAME[5] = {"J-106", "J-MINI", "J-PRO", "J-FISA", "J-C80"};
static uint32_t jr_synth_of(const track_t *t)
{
    uint32_t s, e = eng_idx(t->eng_req);
    for (s = 0; s < 5u; s++)
        if (YEI_GROUPS[JR_SYN_G[s]].engi == e)
            return s;
    return 0;
}
/* the first preset of synth s in the < / > order (YEI_NONE: none of its presets there) */
static uint32_t jr_synth_first(uint32_t s)
{
    uint32_t n = yei_order_count(), pos, idx, g;
    char b[17];
    for (pos = 0; pos < n; pos++) {
        idx = yei_order_at((uint16_t)pos);
        g = idx / YEI_GSIZE;
        if (g < YEI_GU && YEI_GROUPS[g].engi == YEI_GROUPS[JR_SYN_G[s]].engi && jr_name_of(idx, b))
            return idx;
    }
    return yg_count(JR_SYN_G[s]) && jr_name_of(JR_SYN_G[s] * YEI_GSIZE, b) ? JR_SYN_G[s] * YEI_GSIZE : YEI_NONE;
}
/* the synth after (d 1) / before (d -1) synth s that has a preset (s itself if none has) */
static uint32_t jr_synth_step(uint32_t s, int32_t d)
{
    uint32_t k, t = s % 5u;
    for (k = 0; k < 5u; k++) {
        t = (t + (d > 0 ? 1u : 4u)) % 5u;
        if (jr_synth_first(t) != YEI_NONE)
            return t;
    }
    return s;
}
static void jr_synth_jump(int32_t d)
{
    uint32_t s = jr_synth_step(jr_synth_of(TSEL), d), idx = jr_synth_first(s);
    if (idx == YEI_NONE || !jr_load_q(idx, 1))
        return;
    ui_message(JR_SYN_NAME[s]);
}

/* "U HAS BANKS 1-4": group g has fewer banks */
static void jr_say_banks(uint32_t g)
{
    char b[24] = {YEI_GROUPS[g % YEI_NGRP].letter, 0};
    char d[2] = {(char)('0' + yg_banks(g)), 0};
    str_cpy(b + 1, yg_banks(g) == 1u ? " HAS BANK " : " HAS BANKS 1-", sizeof b - 1);
    ui_say(b, d);
}
/* the group after (d 1) / before (d -1) g that has presets */
static uint32_t jr_group_step(uint32_t g, int32_t d)
{
    uint32_t k;
    for (k = 0; k < YEI_NGRP; k++) {
        g = (g + (d > 0 ? 1u : YEI_NGRP - 1u)) % YEI_NGRP;
        if (yg_count(g))
            break;
    }
    return g;
}

/* GROUP (pad 3): A -> B -> C -> D -> M -> P -> O -> E -> U -> A (the empty ones skipped), the same bank and number (as the
 * Juno's GROUP button) */
static void jr_group_next(void)
{
    uint32_t cur = jr_cur(TSEL), pos = cur == YEI_NONE ? 0u : cur % YEI_GSIZE;
    jr_group = (uint8_t)jr_group_step(jr_group, 1);
    if (pos >= yg_count(jr_group)) {                    /* (U has banks 1..4; M P O E as many as their presets) */
        jr_say_banks(jr_group);
        return;
    }
    jr_load(jr_group * YEI_GSIZE + pos);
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
    char n[17], l[4];
    int rc;
    jr_seq_cancel_all();                                /* (a SEQ function held: the patch's own value is written) */
    jr_glide_flush(t);                                  /* (the values as the screen shows them) */
    jr_name_of(jr_cur(t), n);
    n[12] = 0;                                          /* (a user slot's name: 12 characters) */
    rc = up_store(k, n);
    jr_write = 0;
    jr_label(YEI_GU * YEI_GSIZE + k, l);
    if (rc == 0 || rc == 3) {
        t->user = (uint8_t)(k + 1u);
        jr_caught_of = (uint16_t)jr_cur(t);             /* (the same sound, now a U slot: the faders stay on it) */
        jr_caught_gen = jr_load_gen;
        jr_dirty = 0;
        jr_group = YEI_GU;
        jr_bank = (uint8_t)(k / 8u);
        if (done)
            ui_message(done);
        else
            ui_say("WRITTEN ", l);
    } else {
        ui_say("WRITE FAILED ", l);
    }
}

/* BT tapped: SAVE in place, the user's version of the preset the track plays (a U preset: its slot again) */
static void jr_save_here(void)
{
    jr_stop_first();                                    /* (QA YEI-A-11) */
    track_t *t = TSEL;
    uint32_t cur = jr_cur(t);
    if (cur == YEI_NONE) {
        ui_message("NOTHING TO SAVE");
        return;
    }
    if (cur / YEI_GSIZE == YEI_GU) {
        jr_store(cur % YEI_GSIZE, "SAVED");
        return;
    }
    jr_seq_cancel_all();                                /* (a SEQ function held: the patch's own value is saved) */
    jr_glide_flush(t);
    {
        int rc = yei_store_save((uint16_t)cur);         /* 0 ok, < 0 YEI_E* */
        if (rc == YEI_OK) {
            jr_dirty = 0;
            ui_message("SAVED");
        } else {
            ui_message(rc == YEI_EBUSY ? "SAVE: STOP FIRST" : rc == YEI_EFULL ? "SAVE: 128 EDITED: FULL"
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
        jr_bank = (uint8_t)(c != YEI_NONE && c / YEI_GSIZE == YEI_GU ? (c % YEI_GSIZE) / 8u : 0u);
        ui_message("WRITE: U BANK, NUMBER");
    } else {
        ui_message("WRITE CANCELLED");
    }
    ui.force = 1;
}

/* SEQ REC held 2 s: the preset back to factory (its user's version deleted) and loaded again as it came */
static void jr_factory(void)
{
    jr_stop_first();                                    /* (QA YEI-A-11) */
    uint32_t cur = jr_cur(TSEL);
    if (cur == YEI_NONE || cur / YEI_GSIZE == YEI_GU) {
        ui_message(cur == YEI_NONE ? "NO PRESET" : "U: NO FACTORY SOUND");
        return;
    }
    {
        int rc = yei_store_reset((uint16_t)cur);       /* 0 ok (or nothing to delete), < 0 YEI_E*: kept as it was */
        if (rc != YEI_OK) {
            ui_message(rc == YEI_EBUSY ? "RESET: STOP FIRST" : "FACTORY FAILED");
            ui.force = 1;
            return;
        }
    }
    jr_load_q(cur, 1);
    ui_message("BACK TO FACTORY");
}

/* MENU > RESTORE ALL, after its dialog: every preset back to factory, the one playing loaded again as it came */
static void jr_restore_all(void)
{
    jr_stop_first();                                    /* (QA YEI-A-11) */
    uint32_t cur = jr_cur(TSEL);
    int rc;
    jr_seq_cancel_all();
    if ((rc = yei_store_reset_all()) != YEI_OK) {
        ui_message(rc == YEI_EBUSY ? "RESTORE: STOP FIRST" : "RESTORE FAILED");
        return;
    }
    if (cur != YEI_NONE && cur / YEI_GSIZE != YEI_GU)
        jr_load_q(cur, 1);
    ui_message("ALL PRESETS: FACTORY");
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

static void jr_pad(uint32_t p)
{
    const yei_panel_t *pn = jr_pn();
    if (jr_write) {                                     /* WRITE: top row the U bank (1..4), bottom row the number */
        if (p < 8u) {
            static const char *const B[8] = {"1", "2", "3", "4", "5", "6", "7", "8"};
            if (p >= JR_NUSER / 8u) {
                ui_message("U HAS BANKS 1-4");
                return;
            }
            jr_bank = (uint8_t)p;
            jr_wr_arm = 0;
            ui_say("WRITE TO U BANK ", B[p]);
        } else {
            uint32_t k = jr_bank * 8u + (p - 8u), cur = jr_cur(TSEL);
            char n[17], l[4];
            if (jr_user_info(k, n) && cur != YEI_GU * YEI_GSIZE + k && jr_wr_arm != k + 1u) {
                jr_wr_arm = (uint8_t)(k + 1u);          /* an occupied slot (not the sound's own): the first tap asks */
                jr_label(YEI_GU * YEI_GSIZE + k, l);
                ui_say(l, " USED: TAP AGAIN");
                str_cpy(ui.msg2, "TAP AGAIN TO REPLACE", sizeof ui.msg2);
                ui.force = 1;
                return;
            }
            jr_wr_arm = 0;
            jr_store(k, 0);
        }
        return;
    }
    if (jr_patch) {                                     /* PATCH: the bank (top) and the number (bottom) */
        if (p < 8u) {
            static const char *const B[8] = {"1", "2", "3", "4", "5", "6", "7", "8"};
            char g[10] = {YEI_GROUPS[jr_group % YEI_NGRP].letter, ' ', 'B', 'A', 'N', 'K', ' ', 0, 0, 0};
            if (p >= yg_banks(jr_group)) {
                jr_say_banks(jr_group);
                return;
            }
            jr_bank = (uint8_t)p;
            ui_say(g, B[p]);
        } else {
            jr_load(jr_group * YEI_GSIZE + jr_bank * 8u + (p - 8u));
        }
        return;
    }
    if (p == 0u)                                        /* KNOBS: the knob page */
        jr_page_next();
    else if (p == 2u)                                   /* GROUP */
        jr_group_next();
    else if (!pn->pad[p & 15u].name)                    /* a free pad: nothing */
        return;
    else if (pn->pad_press)
        pn->pad_press((int)p);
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

/* fader i in the ENV bank (main.c smk_faders): it takes over the patch's value once it reaches it (crosses it, or
 * stands within 2 of it), each fader on its own; until then it moves only its own line on the envelope view */
static void jr_fader(uint32_t i, uint32_t v)
{
    static const char *const N[4] = {"ATTACK", "DECAY", "SUSTAIN", "RELEASE"};
    track_t *t = TSEL;
    uint32_t p = (uint32_t)clamp(t->p[P_ATK + i], 0, 127), w = jr_fpos[i];
    jr_catch_check(t);
    if (!((jr_caught >> i) & 1u) &&
        ((w != 0xFFu && ((w <= p && v >= p) || (w >= p && v <= p))) || (v + 2u >= p && v <= p + 2u)))
        jr_caught |= (uint8_t)(1u << i);
    jr_fpos[i] = (uint8_t)v;
    if ((jr_caught >> i) & 1u) {
        jr_put(t, P_ATK + i, (int32_t)v);
        jr_say10(N[i], (int32_t)v, 0, 127);
    } else {                                            /* not yet: where it has to go */
        jr_say10(N[i], (int32_t)p, 0, 127);
        str_cpy(jr_name + str_len(jr_name), v < p ? " UP" : " DOWN", sizeof jr_name - str_len(jr_name));
    }
    jr_view = 2;
    jr_fhot = (uint8_t)i;
    jr_view_t = JR_VIEW_T;
}

/* Yei 0.2: fader i in the FX bank (main.c smk_faders; the Yei plays the selected track alone, so not the mixer's
 * tracks 1..4): 1 VOLUME, 2 REV LEVEL, 3 DLY LEVEL, 4 DRIVE, the very values the FX page's knobs set (jr_turn: VOLUME
 * global, smk_master ramped by master_ramp; the others the patch's, gliding, the asterisk). Each takes over once it
 * reaches the value (as the ENV bank); a value changed since by anything else (a knob, another patch, MIDI) has to be
 * reached again. The status bar says the value (and UP / DOWN until it is reached); on the FX page its bar is lit */
static int16_t jr_fxw[4] = {-1, -1, -1, -1};   /* the value each fader set last (-1: none, not taken over) */
static uint8_t jr_fxpos[4] = {0xFF, 0xFF, 0xFF, 0xFF};
static void jr_fx_reset(void)                   /* (a new bank: every fader has to reach its value again) */
{
    uint32_t i;
    for (i = 0; i < 4u; i++)
        jr_fxw[i] = -1;
}
/* (main.c smk_faders) where fader i stands before it moves (power-on, a new bank): a fast first push from there that
 * crosses the value takes it over (QA YEI-F-01: the first reading past it was taken as "no position yet") */
static void jr_fseed(uint32_t i, uint32_t v)
{
    jr_fpos[i & 3u] = jr_fxpos[i & 3u] = (uint8_t)v;
}
static void jr_ffx(uint32_t i, uint32_t v)
{
    static const char *const N[4] = {"VOLUME ", "REV LEVEL ", "DLY LEVEL ", "DRIVE "};
    static const uint8_t ID[4] = {YEI_K_VOLUME, P_REV, P_DLY, P_DIST}, KN[4] = {0, 2, 5, 6};   /* (the FX page's knobs) */
    track_t *t = TSEL;
    const yei_knob_t *k;
    char s[8];
    int32_t cur, p, n, w;
    i &= 3u;
    w = jr_fxpos[i];
    cur = i ? jr_target(t, ID[i]) : smk_master;                    /* (P_REV P_DLY P_DIST: 0..127, as the fader) */
    p = i ? cur : (cur * 127 + 511) / 1023;
    if (jr_fxw[i] != cur && ((w != 0xFF && ((w <= p && (int32_t)v >= p) || (w >= p && (int32_t)v <= p))) ||
                             ((int32_t)v + 2 >= p && (int32_t)v <= p + 2)))
        jr_fxw[i] = (int16_t)cur;                                  /* reached: taken over */
    jr_fxpos[i] = (uint8_t)v;
    if (jr_fxw[i] == cur) {
        n = i ? (int32_t)v : ((int32_t)v * 1023 + 63) / 127;
        if (n != cur) {
            if (i)
                jr_glide(t, ID[i], n);                             /* (as jr_step: the asterisk) */
            else
                smk_master = n;                                    /* (global: not the patch's) */
        }
        jr_fxw[i] = (int16_t)(cur = n);
    }
    jr_fmt10(s, cur, 0, i ? 127 : 1023);
    ui_say(N[i], s);
    if (jr_fxw[i] != cur)
        str_cpy(ui.msg + str_len(ui.msg), (int32_t)v < p ? " UP" : " DOWN", sizeof ui.msg - str_len(ui.msg));
    k = jr_knob(KN[i]);
    if (k && k->param == ID[i])                                    /* the FX page shown: its knob lit */
        jr_hot = KN[i];
    jr_view_t = 0;
    ui.force = 1;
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
    if (pn && pn->seq_btn)
        pn->seq_btn((int)w, -1);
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
            if (i >= 2u)
                jr_seq_cancel(i - 2u);                  /* (one still held from before: let go first) */
            jr_bt[i].t0 = now | 1u;
            jr_bt[i].done = jr_bt[i].hint = 0;
            if (i >= 2u && pn && pn->seq_btn) {
                jr_sq[i - 2u].pn = pn;                  /* SEQ / SEQ PLAY: pressed, on this panel and patch */
                jr_sq[i - 2u].of = (uint16_t)jr_cur(TSEL);
                jr_sq[i - 2u].gen = jr_load_gen;
                jr_sq[i - 2u].on = 1;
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
                ui_message(i == 0u ? jr_write ? "HOLD: CANCEL WRITE" : "HOLD: SAVE AS" : "HOLD: BACK TO FACTORY");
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
        } else if (i == 1u) {
            if (jr_bt[i].hint)
                ui_message("HOLD 2 S: TO FACTORY");
        } else if (jr_sq[i - 2u].on) {
            jr_sq[i - 2u].on = 0;                       /* SEQ / SEQ PLAY: let go, to the panel it was pressed on */
            if (jr_sq[i - 2u].pn->seq_btn)
                jr_sq[i - 2u].pn->seq_btn((int)(i - 2u), 0);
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
            open_family(FAM_ARP);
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
    yei_put_moment(t, P_AHOLD, !t->p[P_AHOLD]);
    ui_say("HOLD ", t->p[P_AHOLD] ? "ON" : "OFF");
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
    jr_arp_btn(pressed, jr_track() && !ui.menu && !ui.confirm && !name_on() && !ui.ly);
    jr_hold_btn(pressed, jr_track() && !ui.menu && !ui.confirm && !name_on() && !ui.ly);
    if (on) {
        if (!jr_polled)
            jr_buttons(pressed);
        took = 1;
    } else if (jr_track() && !ui.menu && !ui.confirm && !name_on()) {
        jr_bt[0].t0 = 0;                                /* (BT: Felucca's here) */
        jr_buttons_m(pressed, 14u);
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
    uint32_t hits, k, p;
    jr_screen_check(on);
    smk_k1_jr = (uint8_t)on;
    smk_pad_jr = (uint8_t)on;
    k = fm1__lock();
    hits = smk_pad_hits;
    smk_pad_hits = 0;
    fm1__unlock(k);
    if (!on) {
        if (jr_was)
            jr_patch = jr_write = 0;
        jr_was = 0;
        jr_lr_d = 0;                                    /* (a < / > held: not the panel's any more) */
        jr_bt[0].t0 = 0;                                /* (SEQ REC, SEQ, SEQ PLAY: jr_seq_guard, on any screen) */
        if (*home == BT_TAP && jr_track() && !ui.home && !ui.menu && !ui.confirm && !ui.layer && !ui.ly &&
            !name_on()) {                               /* on one of Felucca's pages (MIXER, CLOCK ..) of a Yei */
            go_home();                                  /* track: PATCH goes straight back to the panel's screen */
            *home = BT_NONE;
        }
        return 0;
    }
    jr_was = 1;
    if (jr_pn() != jr_pshown) {                         /* another synth: its first page, its first knob */
        jr_pshown = jr_pn();
        jr_page = jr_pads = 0;
        jr_hot = jr_first_knob();
        ui.force = 1;
    }
    jr_buttons(pressed);
    jr_polled = 1;
    if (*kb) {                                          /* KNOB BANK: the same as pad 1 */
        jr_page_next();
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
            ui_message("WRITE CANCELLED");
        } else {
            jr_patch ^= 1u;
            if (jr_patch) {
                uint32_t c = jr_cur(TSEL);
                jr_group = (uint8_t)(c == YEI_NONE ? YEI_GA : c / YEI_GSIZE);
                jr_bank = (uint8_t)(c == YEI_NONE ? 0u : (c / 8u) % 8u);
            }
            ui_message(jr_patch ? "PADS: PATCH" : "PADS: SWITCHES");
        }
        ui.force = 1;
    }
    if (jr_patch && (*pressed & 1u << panel.btn[B_OCTDN])) {   /* PATCH: OCT- / OCT+ the group before / after */
        char g[2] = {0, 0};
        jr_group = (uint8_t)jr_group_step(jr_group, -1);   /* (and not the octave) */
        if (jr_bank >= yg_banks(jr_group))
            jr_bank = 0;
        *pressed &= ~(1u << panel.btn[B_OCTDN]);
        g[0] = YEI_GROUPS[jr_group].letter;
        ui_say("GROUP ", g);
    }
    if (jr_patch && (*pressed & 1u << panel.btn[B_OCTUP])) {
        char g[2] = {0, 0};
        jr_group = (uint8_t)jr_group_step(jr_group, 1);
        if (jr_bank >= yg_banks(jr_group))
            jr_bank = 0;
        *pressed &= ~(1u << panel.btn[B_OCTUP]);
        g[0] = YEI_GROUPS[jr_group].letter;
        ui_say("GROUP ", g);
    }
    for (p = 0; hits; p++, hits >>= 1)
        if (hits & 1u)
            jr_pad(p);
    jr_glide_run();                                     /* (the knobs' values on their way) */
    jr_knobs();
    return 1;
}

static void jr_rgb(uint32_t c, uint32_t pct, uint8_t *q)   /* 0xRRGGBB at pct % */
{
    q[0] = (uint8_t)(((c >> 16) & 255u) * pct / 100u);
    q[1] = (uint8_t)(((c >> 8) & 255u) * pct / 100u);
    q[2] = (uint8_t)((c & 255u) * pct / 100u);
}

/* pad p's LED (0xRRGGBB, as lit): each switch in its section's colour, full when on, a tenth when off (a free pad
 * dark); the PATCH / WRITE layers' too. The PADS page draws the same (jr_center_pads) */
static uint32_t jr_pad_col(const yei_panel_t *pn, uint32_t p, uint32_t *lit)
{
    static const uint32_t PURPLE = 0x9646FF, RED = 0xFF0000;
    uint32_t c, pct, cur = jr_cur(TSEL);
    uint8_t q[3];
    if (jr_write) {                                     /* WRITE: red, the U banks and the slot chosen */
        c = RED;
        pct = p < 8u ? p == jr_bank : 1u;
        if (p < 8u && p >= JR_NUSER / 8u)
            pct = 0, c = PURPLE;
    } else if (jr_patch) {
        c = PURPLE;
        pct = p < 8u ? p == jr_bank : cur == jr_group * YEI_GSIZE + jr_bank * 8u + (p - 8u);
    } else if (p == 0u) {                               /* KNOBS (Yei 0.3): white, the page by its brightness: 1 a */
        c = YEI_PAD_PERF;                               /* third, 2 two, 3 and PADS full (as RANGE) */
        pct = jr_pads || jr_page >= 2u ? 1u : jr_page ? 67u : 33u;
    } else if (p == 2u) {                               /* GROUP: the group's */
        c = cur == YEI_NONE ? 0xC8C8C8u : YEI_GROUPS[cur / YEI_GSIZE].col;
        pct = 1;
    } else {
        c = pn->pad[p].col;
        pct = pn->pad_lit ? (uint32_t)pn->pad_lit((int)p) : 0u;
    }
    jr_rgb(c, pct == 0u ? 10u : pct == 1u ? 100u : pct > 100u ? 100u : pct, q);
    *lit = pct != 0u;
    return (uint32_t)q[0] << 16 | (uint32_t)q[1] << 8 | q[2];
}
/* the pad LEDs (ui_input.c smk_leds) */
static void jr_pad_leds(void)
{
    const yei_panel_t *pn = jr_pn();
    uint32_t p, c, l;
    if (!pn)
        return;
    for (p = 0; p < 16u; p++) {
        c = jr_pad_col(pn, p, &l);
        padled_set(p, (uint8_t)(c >> 16), (uint8_t)(c >> 8), (uint8_t)c);
    }
    fm1_led[SMK_BTN_KNOB_BANK] = jr_page != 0u || jr_pads;   /* KNOB BANK lit: a page other than the first */
}

/* ------------------------------------------------------------------ the screen --- */
/* 240 x 240 (Yei 0.1.1, UX's new synth screen, mock-up 2 variant B, edicion-especial/distintivo/nueva-pantalla/scr.py):
 * status (0-23: the synth's name as text and the "Yei" signature after it, the page, the battery), the band with the
 * preset's name, big (24-75), the centre (76-200: the knob's name and value, the page's 8 bars and their labels; the
 * envelope for a moment after a fader, or the PATCH / WRITE list), the footer (201-239: group and model small, then
 * BANK n, EDITED and the preset's number big).
 * Each part is redrawn only when what it shows changes (a hash of it). Colours: the panel's */
#define JR_BLACK RGB(5, 5, 6)
#define JR_WHITE RGB(255, 255, 255)
#define JR_GRAY RGB(154, 150, 141)
#define JR_AMBER RGB(242, 180, 65)
#define JR_PURPLE RGB(180, 156, 245)
#define JR_TEAL RGB(79, 209, 197)
#define JR_TRACK RGB(28, 29, 33)
#define JR_LED_ON RGB(255, 59, 47)
#define JR_SIG_AMBER RGB(255, 182, 74) /* the "Yei" signature (#ffb64a) and its underline (#e3cf5c) */
#define JR_SIG_LINE RGB(227, 207, 92)
#define JR_FB_X 205                    /* (Yei 0.3) the faders' bank, ENV / FX: the footer's small line, x 205..230 */
#define JR_STAT_Y 5                    /* the status bar's small text (AF_S): capitals on rows 8..16 */
#define JR_BAND_H 52                   /* the preset's band: rows 24..75 */
#define JR_FOOT_H 39                   /* the footer: rows 201..239 */
#define JR_CTR_H (240 - 24 - JR_BAND_H - JR_FOOT_H)   /* the centre: rows 76..200 (125) */
#define JR_BAR_X 13                    /* the bars (centre's rows): 8 tracks 12 px wide every 28 px from x 13, */
#define JR_BAR_Y 24                    /* .. rows 24..106 (screen 100..182), labels' capitals from 186 */
#define JR_BAR_H 83
#define JR_BAR_B (JR_BAR_Y + JR_BAR_H - 1)

static uint32_t jr_h(uint32_t h, uint32_t v) { return (h ^ v) * 16777619u; }
static uint32_t jr_hs(uint32_t h, const char *s) { while (*s) h = jr_h(h, (uint8_t)*s++); return h; }

/* the panel's name (Yei 0.1.1, UX's mock-up 2): as text, Rajdhani Bold 24 (AF_J, capitals 16 px), white, no stripes,
 * from x 8 on baseline 20; then, 8 px after it, the "Yei" signature (variant B: Mr Dafoe, amber, 26 px wide, its
 * letters centred on row 12, a 1 px yellow underline; tools/gen_jr_logo.py: build/gen/yei_logos.h). -> its right end */
static int32_t jr_logo_w(const yei_panel_t *pn, int sig)   /* its right end, drawn with the signature or not */
{
    return 8 + text_w(&AF_J, pn->logo ? pn->logo : "") + (sig ? 8 - YEI_SIG_DX + (int32_t)YEI_SIG_W : 0);
}
static int32_t jr_draw_logo(const yei_panel_t *pn, int sig)
{
    int32_t x = cv_text(8, 20 - (int32_t)AF_J.asc, &AF_J, pn->logo ? pn->logo : "", JR_WHITE) + 8;
    if (!sig)                                           /* (no room: the arpeggio's state takes it, jr_draw_status) */
        return x - 8;
    cv_alpha(x - YEI_SIG_DX, 12 - YEI_SIG_DY, YEI_SIG_W, YEI_SIG_H, YEI_SIG_A, ramp(JR_SIG_AMBER, JR_BLACK));
    cv_alpha(x - YEI_SIG_DX, 12 - YEI_SIG_DY, YEI_SIG_W, YEI_SIG_H, YEI_SIG_U, ramp(JR_SIG_LINE, JR_BLACK));
    return x - YEI_SIG_DX + (int32_t)YEI_SIG_W;
}

static char jr_arp_txt[16];            /* (tests) the arpeggio's state the status bar shows */
static void jr_draw_status(const yei_panel_t *pn)
{
    static uint32_t last;
    const track_t *t = TSEL;
    const yei_page_t *pg = &pn->pg[jr_page % 3u];
    int32_t lvl = batt_shown(), mode = clamp(t->p[P_AMODE], 0, (int32_t)NELEM(N_AMODE) - 1), x;
    int32_t arp = mode | (t->p[P_AHOLD] ? 0x100 : 0);   /* the arpeggio's mode and HOLD, as the pads set them */
    char ab[16];
    const char *st = pn->status ? pn->status() : 0;
    const char *pgn = jr_write ? "WRITE" : jr_patch ? "PATCH" : jr_view_t && jr_view == 2 ? "ENV" : jr_pads ? "PADS" :
                      pg->name;
    uint16_t pc = jr_write ? JR_LED_ON : jr_patch ? JR_PURPLE : (jr_view_t && jr_view == 2) || jr_pads ? JR_WHITE :
                  pg->col;
    uint32_t h = jr_h(jr_h(jr_hs(jr_h(jr_h(2166136261u, (uint32_t)lvl), (uint32_t)arp), pgn), ui.msg_t ? 1u : 0u), pc);
    h = jr_hs(jr_h(h, (uint32_t)(uintptr_t)pn), st ? st : "");
    if (ui.msg_t)
        h = jr_hs(h, ui.msg);
    if (h == last && !ui.force)
        return;
    last = h;
    cv_begin(240, 24, JR_BLACK);
    /* (QA G-13: a message has the whole bar, the logo and the signature are left out while it shows) */
    cv_icon_mid(HEAD_BAT_X, 12, 24, batt_icon(lvl), JR_WHITE, JR_BLACK);
    if (ui.msg_t) {                                     /* a message (a pad, a button) */
        int32_t x0 = 4;
        cv_text_in(x0, JR_STAT_Y, HEAD_BAT_X - 6 - x0, &AF_S, ui.msg, JR_WHITE, JR_BLACK);
    } else {
        int32_t xl = jr_logo_w(pn, 1) + 6, xr = HEAD_BAT_X - 8;   /* (nothing over the logo: what does not fit is
                                                        * left out; the page's name ends at x 206, UX's mock-up 2) */
        int sig = 1;
        char pb[8];
        jr_arp_txt[0] = 0;
        if (arp) {                                      /* "UPDN", "CHORD HOLD", "HOLD" (no arpeggio: the notes held) */
            const char *mn = mode ? N_AMODE[mode] : "";
            int32_t sw = st && st[0] ? text_w(&AF_S, st) + 4 : 0, k;
            /* YEI-A-13: too long with the panel's state and the page's name: HOLD as H; then (Yei 0.1.1) the "Yei"
             * signature left out, HOLD again, then H; then the page's name cut to its first 3 letters ("VIB", "VOI":
             * its colour says the rest); then ARP (H) */
            for (k = 0; k < 7; k++) {
                int kk = k < 2 ? k : k - 2;
                if (k == 2)
                    sig = 0, xl = jr_logo_w(pn, 0) + 6;
                str_cpy(ab, kk == 4 ? "ARP" : mn, sizeof ab);
                if (arp & 0x100) {
                    int sh = kk == 1 || kk == 3 || kk == 4;   /* (H) */
                    if (ab[0])
                        str_cpy(ab + str_len(ab), " ", sizeof ab - str_len(ab));
                    str_cpy(ab + str_len(ab), sh ? "H" : "HOLD", sizeof ab - str_len(ab));
                }
                str_cpy(pb, pgn, kk >= 2 && str_len(pgn) > 4u ? 4u : sizeof pb);
                if (xr - text_w(&AF_S, pb) - 8 - text_w(&AF_S, ab) - 16 - sw >= xl)
                    break;
            }
            x = cv_text_r(xr, JR_STAT_Y, &AF_S, pb, pc, JR_BLACK) - 8;
            str_cpy(jr_arp_txt, ab, sizeof jr_arp_txt);
            x = cv_text_r(x, JR_STAT_Y, &AF_S, ab, JR_AMBER, JR_BLACK) - 10;
            cv_rrect(x + 1, 9, 6, 6, 3, JR_AMBER, JR_BLACK);
            x -= 6;
        } else {
            x = cv_text_r(xr, JR_STAT_Y, &AF_S, pgn, pc, JR_BLACK) - 8;
        }
        jr_draw_logo(pn, sig);
        if (st && st[0] && x - text_w(&AF_S, st) >= xl)   /* the panel's state (J-106: the chorus mode) */
            cv_text_r(x, JR_STAT_Y, &AF_S, st, JR_TEAL, JR_BLACK);
    }
    cv_blit(0, 0);
}

static void jr_draw_name(const yei_panel_t *pn)
{
    static uint32_t last;
    const track_t *t = TSEL;
    uint32_t cur = jr_cur(t);
    int dirty = jr_dirty && jr_dirty_of == cur;
    int ed = cur != YEI_NONE && cur / YEI_GSIZE != YEI_GU && yei_store_edited((uint16_t)cur);
    char b[24];
    uint32_t h;
    if (cur == YEI_NONE)
        str_cpy(b, ENGINES[eng_idx(t->eng_req)]->presets && ENGINES[eng_idx(t->eng_req)]->npresets ?
                   ENGINES[eng_idx(t->eng_req)]->presets[t->preset % ENGINES[eng_idx(t->eng_req)]->npresets].name : "-",
                sizeof b);
    else
        jr_name_of(cur, b);
    h = jr_h(jr_h(jr_h(jr_hs(jr_h(2166136261u, cur), b), (uint32_t)dirty), (uint32_t)ed), pn->band);
    if (h == last && !ui.force)
        return;
    last = h;
    if (dirty)                                          /* changed: the asterisk (the Juno's MANUAL) */
        str_cpy(b + str_len(b), "*", sizeof b - str_len(b));
    cv_begin(240, JR_BAND_H, pn->band);
    /* Yei 0.1.1 (UX's mock-up 2): the preset is what matters: its name in Rajdhani Bold 46 (AF_Q, capitals 30 px) from
     * x 7, the capitals centred on the band (rows 35..64); one wider than 226 px a size down: 40 (AF_R, 26), 34 (AF_P,
     * 22), 24 (AF_J, 16; bold: twice, 1 px apart), else AF_M. (EDITED: in the footer, jr_draw_bank: a pill up here
     * would cross the capitals of most names) */
    if (text_w(&AF_Q, b) <= 226)
        cv_text(7, CAP_IN(Q, JR_BAND_H), &AF_Q, b, JR_WHITE);
    else if (text_w(&AF_R, b) <= 226)
        cv_text(7, CAP_IN(R, JR_BAND_H), &AF_R, b, JR_WHITE);
    else if (text_w(&AF_P, b) <= 226)
        cv_text(7, CAP_IN(P, JR_BAND_H), &AF_P, b, JR_WHITE);
    else if (text_w(&AF_J, b) <= 226) {
        cv_text(7, CAP_IN(J, JR_BAND_H), &AF_J, b, JR_WHITE);
        cv_text(8, CAP_IN(J, JR_BAND_H), &AF_J, b, JR_WHITE);
    } else
        cv_text(7, CAP_IN(M, JR_BAND_H), &AF_M, b, JR_WHITE);
    cv_blit(0, 24);
}

/* Yei 0.3 (approved item 14): the faders' bank, on every page of the panel's screen: the footer's small line ends
 * with FADERS and a pill, ENV white or FX blue (FADER BANK, ui_input.c smk_fbank); on the footer's canvas */
static void jr_draw_fbank(uint16_t bg)
{
    uint16_t fc = smk_fbank ? YEI_FX_COL : RGB(240, 240, 240);
    cv_text_r(JR_FB_X - 5, 0, &AF_S, "FADERS", ux_mix(bg, JR_WHITE, 65), bg);
    cv_rrect(JR_FB_X, 1, 26, 13, 3, fc, bg);
    cv_text_in(JR_FB_X, 1 + CAP_IN(S, 13), 26, &AF_S, smk_fbank ? "FX" : "ENV", JR_BLACK, fc);
}
static void jr_draw_bank(const yei_panel_t *pn)
{
    static uint32_t last;
    static const char *const D[8] = {"1", "2", "3", "4", "5", "6", "7", "8"};
    const track_t *t = TSEL;
    uint32_t cur = jr_cur(t), c8 = cur == YEI_NONE ? 0u : cur % 8u;
    uint32_t idx = jr_write ? YEI_GU * YEI_GSIZE + jr_bank * 8u + c8 :
                   jr_patch ? jr_group * YEI_GSIZE + jr_bank * 8u + c8 : cur;
    uint32_t none = idx == YEI_NONE, grp = none ? 0u : idx / YEI_GSIZE, bank = (idx % 64u) / 8u, num = idx % 8u, h;
    int32_t x;
    const char *model = none ? "" : YEI_GROUPS[grp].model ? YEI_GROUPS[grp].model : pn->model ? pn->model : "";
    int ed = !jr_patch && !jr_write && cur != YEI_NONE && cur / YEI_GSIZE != YEI_GU &&
             yei_store_edited((uint16_t)cur);   /* EDITED: the user's version of the preset playing */
    char b[12];
    h = jr_h(jr_h(jr_h(jr_h(jr_h(2166136261u, idx), jr_patch), jr_write), (uint32_t)(uintptr_t)pn), (uint32_t)ed);
    h = jr_h(h, smk_fbank);
    if (h == last && !ui.force)
        return;
    last = h;
    cv_begin(240, JR_FOOT_H, pn->band2);
    jr_draw_fbank(pn->band2);
    str_cpy(b, "GROUP ", sizeof b);
    b[6] = none ? '-' : YEI_GROUPS[grp].letter;
    b[7] = 0;
    /* Yei 0.1.1 (UX's mock-up 2): a small line, GROUP and the model dimmed (AF_S, capitals on rows 204..212); under
     * it BANK n in Rajdhani Bold 28 (AF_K, capitals 18 px: rows 218..235, baseline 236), white, from x 9, and the
     * preset's number the same size in plain figures (no 7-segment) in the bars' colour, ending at x 231. EDITED (the
     * user's version of the preset): a small white pill left of the number, centred on the capitals */
    x = cv_text(9, 0, &AF_S, b, ux_mix(pn->band2, JR_WHITE, 65));
    cv_text(x + 8, 0, &AF_S, model, ux_mix(pn->band2, JR_WHITE, 65));   /* the model: no trademarks (106, MINI ..) */
    str_cpy(b, "BANK ", sizeof b);
    str_cpy(b + 5, none ? "-" : D[bank], sizeof b - 5);
    cv_text(9, 35 - (int32_t)AF_K.asc, &AF_K, b, JR_WHITE);
    b[0] = none ? '-' : (char)('1' + bank);             /* the number: bank and slot, "23" (as the display showed it) */
    b[1] = none ? '-' : (char)('1' + num);
    b[2] = 0;
    x = cv_text_r(231, 35 - (int32_t)AF_K.asc, &AF_K, b, ux_mix(pn->seg, JR_WHITE, 20), pn->band2);
    if (ed) {
        cv_rrect(x - 54, 20, 46, 12, 3, JR_WHITE, pn->band2);
        cv_text_in(x - 54, 20 + CAP_IN(S, 12), 46, &AF_S, "EDITED", pn->band2, JR_WHITE);
    }
    cv_blit(0, 240 - JR_FOOT_H);
}

/* the page's 8 bars, always: the knob touched last (or the first) framed white, its name and value above */
/* YEI-P-14: a knob that is not the preset's (VOLUME, REV TYPE, DLY TYPE, DLY TIME, TUNE: globals, not saved with it) */
static int jr_kglobal(const yei_knob_t *k)
{
    return k && (k->param == YEI_K_VOLUME || k->param == YEI_K_REVTYPE || k->param == YEI_K_DLYTYPE ||
                 k->param == YEI_K_DLYTIME || k->param == YEI_K_TUNE);
}
/* .. its label's colour: teal (a G after the long name when it is the one shown); the preset's own: gray / white hot */
#define JR_GLOBAL_COL JR_TEAL
static uint8_t jr_cstrip;              /* the centre's strip being drawn (jr_draw_center): 0 the line of the knob's
                                        * name and value (rows 0..22), 1 the rest (rows 23..124) */
static void jr_center_knobs(const yei_panel_t *pn)
{
    const yei_page_t *pg = &pn->pg[jr_page % 3u];
    char n[16], v[24];
    uint32_t k;
    for (k = 0; jr_cstrip && k < 8u; k++) {
        const yei_knob_t *kn = jr_knob(k);
        int32_t x = JR_BAR_X + (int32_t)k * 28, nv, hgt, hot = k == jr_hot;
        uint16_t c;
        if (!kn)
            continue;                                   /* (an empty knob: no bar) */
        nv = jr_kshow(k, n, v);
        c = kn->col ? kn->col : pg->col;
        hgt = clamp(nv, 0, 100) * (JR_BAR_H - 1) / 100;
        if (hot)                                        /* the knob touched last: framed white, 1 px outside */
            cv_rect(x - 1, JR_BAR_Y - 1, 14, JR_BAR_H + 2, JR_WHITE);
        cv_rect(x, JR_BAR_Y, 12, JR_BAR_H, JR_TRACK);   /* the track, 12 px; the bar 8 px in it */
        if (kn->show == 2u) {                           /* signed: from the middle */
            int32_t m = JR_BAR_Y + JR_BAR_H / 2, hh = (JR_BAR_H - 1) / 2;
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
    if (jr_kglobal(jr_knob(k))) {                       /* "VOLUME G": global, not the preset's (YEI-P-14) */
        int32_t x = cv_text(10, 3, &AF_M, n, JR_GLOBAL_COL);   /* (capitals on rows 83..93: UX's 84..93) */
        cv_text(x + 6, 4, &AF_S, "G", JR_GLOBAL_COL);
    } else
        cv_text(10, 3, &AF_M, n, pg->col);
    cv_text_r(230, 3, &AF_M, v, JR_WHITE, JR_BLACK);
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
    const track_t *t = TSEL;
    int32_t pv[4], fv[4], k, y;
    jr_catch_check(t);
    for (k = 0; k < 4; k++) {
        pv[k] = clamp(t->p[P_ATK + k], 0, 127);
        fv[k] = (jr_caught >> k) & 1u ? pv[k] : clamp(JR_FADER(k), 0, 127);
    }
    if (!jr_cstrip) {
        cv_text(10, 3, &AF_M, jr_name, JR_WHITE);
        cv_text_r(230, 3, &AF_M, jr_val, JR_AMBER, JR_BLACK);
        return;
    }
    cv_rect(8, JR_BAR_B - 2, 224, 1, JR_TRACK);
    if (jr_caught != 0x0Fu)
        jr_env_line(pv, JR_GRAY, -1);                   /* the patch's */
    jr_env_line(fv, JR_AMBER, jr_fhot < 4u ? (int32_t)jr_fhot : -1);   /* the faders' */
    for (k = 0; k < 4; k++) {
        int32_t cx = 30 + k * 58, caught = (jr_caught >> k) & 1u;
        cv_text(cx - 12, JR_BAR_B + 1, &AF_S, L[k], caught ? JR_WHITE : JR_GRAY);
        if (caught)
            continue;
        for (y = 0; y < 6; y++)                         /* the arrow: up (the fader under the value) or down */
            cv_rect(cx + 6 - (fv[k] < pv[k] ? y : 5 - y), JR_BAR_B + 4 + y, 1 + 2 * (fv[k] < pv[k] ? y : 5 - y), 1, JR_AMBER);
    }
}

/* the 8 patches of the bank chosen (PATCH), or the 8 U slots of the bank chosen (WRITE: red) */
static void jr_center_patch(void)
{
    const track_t *t = TSEL;
    uint32_t k, cur = jr_cur(t), base = jr_write ? YEI_GU * YEI_GSIZE + jr_bank * 8u : jr_group * YEI_GSIZE + jr_bank * 8u;
    if (!jr_cstrip)
        return;                                         /* (all of it below the line of the bars' frame) */
    for (k = 0; k < 8u; k++) {
        uint32_t idx = base + k;
        int32_t x = k < 4u ? 6 : 122, y = JR_BAR_Y + 2 + (int32_t)(k % 4u) * 24;
        char n[17], l[4];
        int cur1 = idx == cur, has = jr_name_of(idx, n);
        jr_label(idx, l);
        if (cur1)
            cv_rrect(x, y, 112, 22, 4, jr_write ? RGB(70, 14, 20) : RGB(42, 35, 56), JR_BLACK);
        cv_text(x + 4, y + CAP_IN(S, 22), &AF_S, l + 1, jr_write ? JR_LED_ON : cur1 ? JR_LED_ON : JR_GRAY);
        cv_text(x + 26, y + CAP_IN(S, 22), &AF_S, has ? n : "(empty)", cur1 ? JR_WHITE : has ? JR_GRAY : JR_TRACK);
    }
}

/* (Yei 0.3) the PADS page: the 16 pads as two rows of 8 (as on the keyboard), each a square in the colour its LED
 * shows now (jr_pad_col; ux-pads-0.3 section 4): lit (a brightness too: RANGE, KNOBS, LFO WAVE) filled, off its 1 px
 * outline in the pad's colour; a free pad a gray outline. Its label under it (yei_pad_t.lab, else its name; two words:
 * a line each) in light gray, whatever the state. The line on top: the knob of the page the knobs edit (the one shown
 * before PADS), as on the other pages */
static void jr_center_pads(const yei_panel_t *pn)
{
    uint32_t p, lit, c;
    if (!jr_cstrip) {
        jr_center_knobs(pn);
        return;
    }
    for (p = 0; p < 16u; p++) {
        const yei_pad_t *pd = &pn->pad[p];
        const char *s = pd->lab ? pd->lab : pd->name;
        int32_t x = (int32_t)(p % 8u) * 30, y = 26 + (int32_t)(p / 8u) * 50, sp = -1, i;
        char b[12];
        c = jr_pad_col(pn, p, &lit);
        if (!lit)
            c = pd->col ? pd->col : 0x404046u;          /* (off: the outline in its colour; free: gray) */
        cv_rrect(x + 4, y, 22, 22, 4, RGB(c >> 16 & 255u, c >> 8 & 255u, c & 255u), JR_BLACK);
        if (!lit)
            cv_rrect(x + 5, y + 1, 20, 20, 3, JR_BLACK, JR_BLACK);
        if (!s)
            continue;                                   /* (a free pad) */
        str_cpy(b, s, sizeof b);
        for (i = 0; b[i]; i++)
            if (b[i] == ' ')
                sp = i;                                 /* (two words: split at the last space) */
        if (sp >= 0)
            b[sp] = 0;
        y += 25 - (int32_t)AF_S_CAP_Y;                  /* (the capitals 3 px under the square) */
        cv_text_in(x, y, 30, &AF_S, b, RGB(216, 216, 216), JR_BLACK);
        if (sp >= 0)
            cv_text_in(x, y + 11, 30, &AF_S, b + sp + 1, RGB(216, 216, 216), JR_BLACK);
    }
}

static void jr_draw_center(const yei_panel_t *pn)
{
    static uint32_t last;
    uint32_t v = jr_patch || jr_write ? 3u : jr_view_t && jr_view == 2u ? 2u : jr_pads ? 1u : 0u, h, k, l;
    h = jr_h(jr_h(jr_h(jr_h(2166136261u, v), jr_page), jr_hot), (uint32_t)(uintptr_t)pn);
    if (v <= 1u) {                                      /* the bars (PADS: its knob's line): what they show */
        char n[16], s[24];
        for (k = 0; k < 8u; k++)
            h = jr_hs(jr_h(h, (uint32_t)jr_kshow(k, n, s)), s);
        for (k = 0; v && k < 16u; k++)                  /* PADS: what the LEDs show */
            h = jr_h(h, jr_pad_col(pn, k, &l));
    } else if (v == 3u) {
        h = jr_h(jr_h(jr_h(jr_h(h, jr_group), jr_bank), jr_write), jr_cur(TSEL));
    } else {
        h = jr_hs(jr_hs(jr_h(h, (uint32_t)JR_FADER(0) | (uint32_t)JR_FADER(1) << 8 | (uint32_t)JR_FADER(2) << 16 |
                                    (uint32_t)JR_FADER(3) << 24), jr_name), jr_val);
        h = jr_h(jr_h(h, jr_caught), (uint32_t)TSEL->p[P_ATK] | (uint32_t)TSEL->p[P_DEC] << 8 |
                 (uint32_t)TSEL->p[P_SUS] << 16 | (uint32_t)TSEL->p[P_REL] << 24);
    }
    if (h == last && !ui.force)
        return;
    last = h;
    /* 125 rows, more than the canvas (CV_MAX, 124): two strips, the line of the knob's name and value (rows 0..22)
     * and the rest from the bars' white frame down; each drawn whole, cv_oy moving it up (nothing crosses row 23) */
    for (k = 0; k < 2u; k++) {
        int32_t y0 = k ? JR_BAR_Y - 1 : 0, hh = k ? JR_CTR_H - (JR_BAR_Y - 1) : JR_BAR_Y - 1;
        cv_begin(240, (uint32_t)hh, JR_BLACK);
        cv_oy = -y0;
        jr_cstrip = (uint8_t)k;
        if (v == 3u)
            jr_center_patch();
        else if (v == 2u)
            jr_center_env();
        else if (v == 1u)
            jr_center_pads(pn);
        else
            jr_center_knobs(pn);
        cv_oy = 0;
        cv_blit(0, (uint32_t)(24 + JR_BAND_H + y0));
    }
}

/* at power-on (main.c, after the session restored): one instrument. Track 1 plays a Yei synth (an old session with
 * another engine goes back to J-106's A11) with its patch loaded again through the store, as the Juno at power-on
 * (changes that were not saved are gone); tracks 2..4 play JUNO, muted; HOME on the panel's screen */
static uint8_t jr_old_cleared;                 /* main.c, from storage.c st_owner_cleared: another firmware's data was
                                                * cleared on this boot (host tests set it) */
static void jr_boot(void)
{
    uint32_t i;
    for (i = 0; i < NTRK; i++) {
        track_t *t = &trk[i];
        if (!i && yei_panel_for((uint8_t)eng_idx(t->eng_req))) {
            uint32_t c = jr_cur(t);                     /* (a U slot too: the session keeps it, project.c) */
            int ok = c != YEI_NONE && jr_load_q(c, 1);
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
    song.sel = 0;
    {
        uint32_t c = jr_cur(TSEL);
        jr_group = (uint8_t)(c == YEI_NONE ? 0u : c / YEI_GSIZE);
        jr_bank = (uint8_t)(c == YEI_NONE ? 0u : (c / 8u) % 8u);
    }
    jr_dirty = 0;
    ui.home = 1;
    ui.force = 1;
    if (jr_old_cleared) {                               /* YEI-G-10: the first boot after another firmware (LIVEnPERF)
                                                         * cleared its data: said once (the tag is ours from now on) */
        jr_old_cleared = 0;
        ui_message("OLD DATA CLEARED");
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
    if (pn != jr_pshown) {                              /* (another synth: its first page; jr_poll does it too) */
        jr_pshown = pn;
        jr_page = jr_pads = 0;
        jr_hot = jr_first_knob();
        ui.force = 1;
    }
    if (mono || light) {                                /* the panel's screen keeps its colours in any palette (GREY */
        ux.mono = ux.light = 0;                         /* and MONO would grey the text): the text ramps in colour */
        ux.gen++;
    }
    jr_draw_status(pn);
    jr_draw_name(pn);
    jr_draw_center(pn);
    jr_draw_bank(pn);
    if (mono || light) {
        ux.mono = mono;
        ux.light = light;
        ux.gen++;
    }
    if (ui.msg_t && !--ui.msg_t && ui.msg2[0]) {        /* (the timers Felucca's drawing runs) */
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
#else
#define JR106 0
#endif
