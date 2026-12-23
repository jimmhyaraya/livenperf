/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Novation Launchkey MK4 (37 and its sisters) and Launchkey Mini MK4: one family of messages, two profiles.
 * Written from published sources, then measured on a 37 (22-dic-2026, in Chrome). Where each fact comes from:
 *   [G] Novation, "Launchkey MK4 Programmer's Reference Guide" v2        [B] Bitwig's controller extension (MIT)
 *   [A] Ardour, libs/surfaces/launchkey_4 (GPL-2+)                      [M] measured by a third party on a Mini 25 MK4
 *       (github.com/chchatham, launchkey-fm1 and neptune-groovebox docs: AGPL, facts read, no code taken)
 *   [U] measured on our 37, firmware 2.0.1646 (the first day 1.1.1244, the one it came with)
 *   [?] ours, to be checked on the unit
 *
 * Two USB MIDI ports: the first the keys and wheels, the second "DAW" the pads, knobs, buttons, lights and screen [G].
 *   DAW mode on / off     9F 0C 7F / 00 [G][A]             SysEx header F0 00 20 29 02 14 (Mini: 13) [G][B]
 *   the settings, channel 7 (B6): 1D the pads' mode, 1E the knobs', 45 the knobs relative, 49 Arp, 4A Scale, 54 the Drum
 *                         pads lit by the host (the unit then calls the Drum mode 0F, not 1 [U]), 6C the pads' pressure (2 polyphonic [M]), 6E its own clock out (on from
 *                         the factory [M]: dropped here in any case)
 *   the pads, Drum mode   notes 36-51, channel 10, with pressure [G]; lit by 99 note colour (the palette) [G][B]
 *   the pads, DAW mode    notes 96-103 above, 112-119 below, channel 1; any colour by SysEx 01 43 [G]; NO pressure in
 *                         it [M][U] (1.1.1244 did send it [U]): so Drum is ours (the pads' pressure matters more than the
 *                         exact colour). ctlr.opt bit 0 asks for DAW mode
 *   the knobs             CC 85-92, channel 16, 64 + steps [M][A][U]; nothing while Shift is held [M]
 *   the buttons           CC, channel 1, 127 / 0 [B][A][U]; Shift CC 63, channel 7 [G][U]
 *   their lights          B3 cc brightness 0-127 [G]: three levels told apart, read in the dark [U]. B0 cc colour (1, 2, 3
 *                         on the one-colour ones) [B][A] is ctlr.opt bit 1
 *   its firmware          the answer to F0 7E 7F 06 01 F7 ends in major, minor, build / 128, build % 128 [U]. With 1.1.1244
 *                         nothing came from the 8 knobs, the arrows, > and Function [U]; 1563 has them [M]: older than
 *                         that, the screen asks for the update (Novation Components), till a knob does arrive
 *   the faders (49, 61)   CC 5-12, channel 16 [B]
 *   the screen            04 target config (2: three lines; 7F: show; 0: gone), 06 target field text; 20h the fixed one [G]
 *                         three lines: 16 letters whole in the first, 13 in the others [U]
 * Not ours: Octave -/+, Settings, Arp, Scale, Chord Map, Fixed Chord: the keyboard's own, nothing comes [G][M]. */
#ifndef LAUNCHKEY_MK4_H
#define LAUNCHKEY_MK4_H

static void lk_sx(ctlr *c, const uint8_t *b, int n)
{
    uint8_t m[48] = { 0xF0, 0x00, 0x20, 0x29, 0x02, (uint8_t)c->p->model };
    memcpy(m + 6, b, (size_t)n);
    m[6 + n] = 0xF7;
    ctlr_send(c, CTLR_CTL, m, n + 7);
}
static void lk_set(ctlr *c, int cc, int v) { ctlr_send3(c, CTLR_CTL, 0xB6, cc, v); }
#define LK_BUILD_MIN 1563                                 /* the oldest firmware seen to send the knobs [M] */
static void lk_modes(ctlr *c)                             /* the pads and the knobs as this profile reads them */
{
    lk_set(c, 0x1D, c->opt & 1 ? 2 : 1);
    lk_set(c, 0x54, 1);
    lk_set(c, 0x1E, 2);
    lk_set(c, 0x45, 127);                                 /* (last: a new knobs' mode forgets it, [B]) */
}
static void lk_open(ctlr *c)
{
    int i;
    ctlr_send3(c, CTLR_CTL, 0x9F, 0x0C, 127);
    lk_set(c, 0x49, 0), lk_set(c, 0x4A, 0);               /* its own Arp and Scale: off (the notes are the firmware's) */
    lk_set(c, 0x6C, 2);
    lk_set(c, 0x6E, 0);
    if (c->light > 0)                                     /* less current (a battery): LED brightness, the unit keeps it [G] */
        lk_set(c, 0x6F, c->light > 100 ? 127 : c->light * 127 / 100);
    lk_modes(c);
    for (i = 0x15; i <= 0x1C; i++) {                      /* a knob's own pop-up on the screen: none [?] */
        uint8_t m[3] = { 4, (uint8_t)i, 2 };
        lk_sx(c, m, 3);
    }
    {
        static const uint8_t m[3] = { 4, 0x20, 2 }, who[6] = { 0xF0, 0x7E, 0x7F, 6, 1, 0xF7 };
        lk_sx(c, m, 3);
        ctlr_send(c, CTLR_CTL, who, 6);                   /* (lk_raw has the answer) */
    }
}
static void lk_close(ctlr *c)                             /* the keyboard as it was: alone */
{
    lk_set(c, 0x54, 0);
    ctlr_send3(c, CTLR_CTL, 0x9F, 0x0C, 0);
}
/* the palette's hues: every fourth entry from 5 the full colour, + 1 its middle, + 2 its dim one; 1, 2, 3 the greys */
static int lk_colour(int r, int g, int b)
{
    static const struct { short deg; uint8_t ix; } H[] = {   /* (their degrees: from the guide's chart, by eye) */
        { 0, 5 }, { 30, 9 }, { 60, 13 }, { 82, 17 }, { 120, 21 }, { 136, 25 }, { 161, 29 }, { 172, 33 }, { 187, 37 },
        { 201, 41 }, { 240, 45 }, { 264, 49 }, { 300, 53 }, { 323, 57 }, { 360, 5 } };
    int mx = r > g ? r : g, mn = r < g ? r : g, h, i, d, best = 999, ix = 5, lv;
    mx = b > mx ? b : mx, mn = b < mn ? b : mn;
    if (!mx)
        return 0;
    lv = mx > 70 ? 0 : mx > 20 ? 1 : 2;
    if ((mx - mn) * 4 <= mx)
        return 3 - lv;
    d = mx - mn;
    h = mx == r ? 60 * (g - b) / d : mx == g ? 120 + 60 * (b - r) / d : 240 + 60 * (r - g) / d;
    h = h < 0 ? h + 360 : h;
    for (i = 0; i < (int)(sizeof H / sizeof H[0]); i++) {
        d = h > H[i].deg ? h - H[i].deg : H[i].deg - h;
        if (d < best)
            best = d, ix = H[i].ix;
    }
    return ix + lv;
}
/* the contract's pad 0 is the bottom left one, 0-7 the bottom row */
static const uint8_t LK_DRUM[16] = { 36, 37, 38, 39, 44, 45, 46, 47, 40, 41, 42, 43, 48, 49, 50, 51 };
static const uint8_t LK_DAW[16] = { 112, 113, 114, 115, 116, 117, 118, 119, 96, 97, 98, 99, 100, 101, 102, 103 };
static void lk_pad(ctlr *c, int pad, int r, int g, int b)
{
    if (c->opt & 1) {
        uint8_t m[6] = { 0x01, 0x43, LK_DAW[pad], (uint8_t)r, (uint8_t)g, (uint8_t)b };
        lk_sx(c, m, 6);
    } else
        ctlr_send3(c, CTLR_CTL, 0x99, LK_DRUM[pad], lk_colour(r, g, b));
}
static void lk_button(ctlr *c, int id, int lvl)
{
    /* white only, Play and Record too: the labels' ink gives the colour, and a coloured light behind another colour looks
     * black (UX, 22-dic). Recording (CTLR_RED) is the brightest white */
    lvl = lvl & CTLR_RED ? 3 : lvl & 3;
    static const uint8_t V[4] = { 0, 12, 50, 127 };       /* the glow: read in the dark, not taken for lit [U] */
    if (c->opt & 2)
        ctlr_send3(c, CTLR_CTL, 0xB0, id, lvl);
    else
        ctlr_send3(c, CTLR_CTL, 0xB3, id, V[lvl]);
}
static void lk_text(ctlr *c, const char l[3][21])
{
    uint8_t m[3 + 20];
    int i, n;
    for (i = 0; i < 3; i++) {
        n = (int)strlen(l[i]);
        n = n > (i ? c->p->cols2 : c->p->cols) ? (i ? c->p->cols2 : c->p->cols) : n;
        m[0] = 6, m[1] = 0x20, m[2] = (uint8_t)i;
        memcpy(m + 3, l[i], (size_t)n);
        lk_sx(c, m, 3 + n);
    }
    m[0] = 4, m[1] = 0x20, m[2] = 0x7F;
    lk_sx(c, m, 3);
}
/* Shift and a pad, or Arp, change the pads' or the knobs' mode on the unit itself, and it says so [G]: put back, and all
 * the lights again (the new mode came with its own), at ctlr_tick */
static int lk_raw(ctlr *c, int role, const uint8_t *b, int n)
{
    if (n >= 17 && b[0] == 0xF0 && b[1] == 0x7E && b[3] == 6 && b[4] == 2 && b[5] == 0 && b[6] == 0x20 && b[7] == 0x29) {
        c->build = (uint16_t)(b[14] << 7 | b[15]);        /* (either port) */
        c->old = c->build < LK_BUILD_MIN;
        return 1;
    }
    if (role == CTLR_CTL && n == 3 && b[0] == 0xBF && b[1] >= 0x55 && b[1] <= 0x5C)
        c->old = 0;                                       /* its knobs do arrive: a good one, whatever its number (QA) */
    if (role != CTLR_CTL || n < 3 || b[0] != 0xB6 || (b[1] != 0x1D && b[1] != 0x1E))
        return 0;
    if (b[1] == 0x1E ? b[2] != 2 : c->opt & 1 ? b[2] != 2 : b[2] != 1 && b[2] != 0x0F)   /* (0F: Drum, lit by us) */
        c->remode = 1;
    return 1;
}

#define LK_B(num, arg, layer) { CTLR_CTL, 0xB0, 0, num, CI_BTN, arg, layer }
#define LK_T(num, arg, layer) { CTLR_CTL, 0xB0, 0, num, CI_TAP, arg, layer }
#define LK_K(i, cc) { CTLR_CTL, 0xB0, 15, 0x55 + (i), CI_REL64, cc, CL_ANY }
#define LK_F(i) { CTLR_CTL, 0xB0, 15, 5 + (i), CI_FADER, i, CL_ANY }
#define LK_P(p, drum, daw) { CTLR_CTL, 0x90, CH_ANY, drum, CI_PAD, p, CL_ANY }, { CTLR_CTL, 0xA0, CH_ANY, drum, CI_PADAT, p, CL_ANY }, \
                           { CTLR_CTL, 0x90, 0, daw, CI_PAD, p, CL_ANY }, { CTLR_CTL, 0xA0, 0, daw, CI_PADAT, p, CL_ANY }
#define LK_COMMON \
    LK_K(0, CC_MASTER), LK_K(1, CC_LEFT2), LK_K(2, CC_LEFT3), LK_K(3, CC_LEFT4), \
    LK_K(4, CC_KNOB1), LK_K(5, CC_KNOB2), LK_K(6, CC_LEFT7), LK_K(7, CC_KNOB4),   /* never anything else (Jim, 21-dic) */ \
    LK_P(0, 36, 112), LK_P(1, 37, 113), LK_P(2, 38, 114), LK_P(3, 39, 115), LK_P(4, 44, 116), LK_P(5, 45, 117), \
    LK_P(6, 46, 118), LK_P(7, 47, 119), LK_P(8, 40, 96), LK_P(9, 41, 97), LK_P(10, 42, 98), LK_P(11, 43, 99), \
    LK_P(12, 48, 100), LK_P(13, 49, 101), LK_P(14, 50, 102), LK_P(15, 51, 103), \
    { CTLR_CTL, 0xB0, 6, 0x3F, CI_SHIFT, 0, CL_ANY }

/* WHAT EACH BUTTON OF THE 37 DOES (25, 49, 61, 88 alike): one line a button, nothing else to change (Jim, 23-dic-2026: a
 * starting point, he will change it as he plays). UX's map: mapa-botones-launchkey-es.xlsx, its lines these. Each pair of
 * arrows moves what is beside it: Track the bank, the knobs' the page, the pads' their mode. GLO is the screen's; EDIT
 * held and FX, if the screen does not answer. The words printed on the keyboard are others: stickers.
 * Not here: Shift, Settings, Scale, Chord Map, Arp, Fixed Chord and the octave, the keyboard's own */
static const ctlr_btn lk37_map[] = {
    /* its CC   in rehearsal  in SHOW    EDIT held   printed on it */
    { 0x4A,     CF_HOME,      CF_HOME,   CF_OCTDN },  /* Capture MIDI, left (Jim: it says MENU, SAVE's ENTER); EDIT + OCT-: as saved */
    { 0x4D,     CF_SAVE,      CF_NONE,   0 },         /* Undo */
    { 0x67,     CF_BANKP,     CF_BANKP,  0 },         /* Track < */
    { 0x66,     CF_BANKN,     CF_BANKN,  0 },         /* Track > */
    { 0x33,     CF_PAGEP,     CF_NONE,   0 },         /* up, by the knobs */
    { 0x34,     CF_PAGEN,     CF_NONE,   0 },         /* down, by the knobs */
    { 0x6A,     CF_PADSP,     CF_PADSP,  0 },         /* up, by the pads */
    { 0x6B,     CF_PADSN,     CF_PADSN,  0 },         /* down, by the pads */
    { 0x68,     CF_EDIT,      CF_NONE,   0 },         /* > */
    { 0x69,     CF_FX,        CF_FX,     CF_GLOBAL }, /* Function; in SHOW: PUNCH while held */
    { 0x4B,     CF_ARPSEL,    CF_ARP,    0 },         /* Quantise; in SHOW: LATCH */
    { 0x4C,     CF_ENVLFO,    CF_SEL,    0 },         /* Metronome; in SHOW: SEL is DROP while held */
    { 0x74,     CF_STOP,      CF_STOP,   0 },         /* Stop */
    { 0x76,     CF_SEQ,       CF_SEQ,    0 },         /* Loop; in SHOW: the drums muted */
    { 0x73,     CF_PLAY,      CF_PLAY,   0 },         /* Play */
    { 0x75,     CF_REC,       CF_REC,    0 } };       /* Record: TAP; on GRID, record */
static const ctlr_in lk37_in[] = {
    LK_COMMON,
    LK_F(0), LK_F(1), LK_F(2), LK_F(3), LK_F(4), LK_F(5), LK_F(6), LK_F(7) };

/* the Mini: 8 buttons [M]; FX SEL ENV LFO are the four pads on the right (on GRID they are steps), the pads' mode
 * two buttons together, < > knobs 2 and 3 */
#define LK_PB(drum, daw, cb) LK_NB(drum, CH_ANY, cb), LK_NB(daw, 0, cb)
#define LK_NB(note, ch, cb) { CTLR_CTL, 0x90, ch, note, CI_BTN, cb, CL_NOGRID }
static const ctlr_in lkmini_in[] = {
    LK_B(0x33, CB_OCTDN, CL_EDIT),
    LK_B(0x33, CB_HOME, CL_ANY), LK_B(0x34, CB_SAVE, CL_ANY), LK_B(0x73, CB_PLAY, CL_ANY), LK_B(0x75, CB_REC, CL_ANY),
    LK_B(0x6A, CB_EDIT, CL_ANY), LK_B(0x6B, CB_GLO, CL_ANY), LK_B(0x69, CB_SEQ, CL_ANY), LK_B(0x68, CB_ARP, CL_ANY),
    LK_T(0x67, CC_PREV, CL_ANY), LK_T(0x66, CC_NEXT, CL_ANY),   /* (Shift and up / down [M]: < > too) */
    LK_PB(50, 102, CB_FX), LK_PB(51, 103, CB_SEL), LK_PB(46, 118, CB_ENV), LK_PB(47, 119, CB_LFO),
    LK_COMMON };
static const ctlr_led lkmini_led[] = {
    { CB_HOME, 0x33, CL_ANY }, { CB_SAVE, 0x34, CL_ANY }, { CB_PLAY, 0x73, CL_ANY }, { CB_REC, 0x75, CL_ANY },
    { CB_EDIT, 0x6A, CL_ANY }, { CB_GLO, 0x6B, CL_ANY }, { CB_SEQ, 0x69, CL_ANY }, { CB_ARP, 0x68, CL_ANY },
    { CB_FX, CTLR_LPAD + 14, CL_NOGRID }, { CB_SEL, CTLR_LPAD + 15, CL_NOGRID },
    { CB_ENV, CTLR_LPAD + 6, CL_NOGRID }, { CB_LFO, CTLR_LPAD + 7, CL_NOGRID } };
static const ctlr_pair lkmini_pair[] = { { 0x6A, 0x6B, CC_PADMODE } };

_Static_assert(sizeof lk37_in / sizeof lk37_in[0] <= 256 && sizeof lkmini_in / sizeof lkmini_in[0] <= 256, "ctlr.held[256]");
_Static_assert(sizeof lk37_map / sizeof lk37_map[0] <= 24, "ctlr.mdn[24]");
#define LK_N(a) a, (int)(sizeof a / sizeof a[0])
static const ctlr_profile ctlr_launchkey_mk4 = {
    .id = "launchkey-mk4", .name = "Novation Launchkey MK4", .client = "Launchkey MK4", .ctl_port = "DAW", .model = 0x14,
    .npad = 16, .cols = 16, .cols2 = 13, .in = LK_N(lk37_in), .map = LK_N(lk37_map), .open = lk_open, .close = lk_close,
    .pad = lk_pad, .button = lk_button, .text = lk_text, .modes = lk_modes, .raw = lk_raw };
static const ctlr_profile ctlr_launchkey_mini_mk4 = {
    .id = "launchkey-mini-mk4", .name = "Novation Launchkey Mini MK4", .client = "Launchkey Mini MK4", .ctl_port = "DAW",
    .model = 0x13, .npad = 16, .cols = 16, .cols2 = 13, .in = LK_N(lkmini_in), .led = LK_N(lkmini_led), .pair = LK_N(lkmini_pair), .open = lk_open,
    .close = lk_close, .pad = lk_pad, .button = lk_button, .text = lk_text, .modes = lk_modes, .raw = lk_raw };
#endif
