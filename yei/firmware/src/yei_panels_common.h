/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition: what the panel tables of J-MONO, J-FIVE and J-COMBO (yei_panels_mono.c, yei_panels_five.c,
 * yei_panels_combo.c) share: the knob codes of the global controls, the FX page (J-106's, jr106.c JR_NF), and the pad
 * functions every synth has (RANGE, LFO TRIG, HOLD, ARP, MANUAL). Included by each of the three files, once (the
 * firmware is one translation unit: they come after yei_panel.h, ui.c and the framework's yei_put / yei_manual).
 *
 * yei_knob_t.param holds a track parameter (P_*, all below 0xF0); these codes stand for the controls that are not one:
 *   YEI_K_VOLUME  the overall volume (jr106.c smk_master, 0..1023), J-106's FX K1
 *   YEI_K_RTYPE   REV TYPE: ROOM HALL SPRING (G_RTYPE with its size and damping, jr106.c JR_RTG / JR_RSZ / JR_RDP)
 *   YEI_K_DTYPE   DLY TYPE (G_JDTYPE)          YEI_K_DTIME  DLY TIME (G_JDTIME)
 *   YEI_K_TUNE    TUNE (G_TUNE, global, in cents, signed: as J-106's DCO K7)
 *   YEI_K_NONE    an empty knob
 * show: 0 = 0.0 .. 10.0 over the parameter's range (LFO depths P_LD_*: from 0, as jr106.c jr_step), 1 = the value as the
 * parameter formats it (param_format: enum names, or a number with its unit: OSC B TUNE "7st"), 2 = signed (P_ED_FLT:
 * the envelope amount and its sign; SUB / BODY / TOP -8..+8). */
#ifndef YEI_PANELS_COMMON_H
#define YEI_PANELS_COMMON_H

#define YEI_K_VOLUME 0xF0u
#define YEI_K_RTYPE 0xF1u
#define YEI_K_DTYPE 0xF2u
#define YEI_K_DTIME 0xF3u
#define YEI_K_TUNE 0xF4u
#define YEI_K_NONE 0xFFu

#define YEI_C_FX 0x4D1Fu          /* #4aa3ff: the FX page */
#define YEI_C_LFO 0xFE89u         /* #ffd34d: the LFO knobs */
/* the FX page, J-106's (jr106.c JR_NF and jr_turn's FX case) */
#define YEI_FX_PAGE                                                                                    \
    {"FX", YEI_C_FX, {{"VOL", "VOLUME", YEI_K_VOLUME, 0, 0}, {"RTY", "REV TYPE", YEI_K_RTYPE, 1, 0}, \
                      {"REV", "REV LEVEL", P_REV, 0, 0}, {"DTY", "DLY TYPE", YEI_K_DTYPE, 1, 0},     \
                      {"DTM", "DLY TIME", YEI_K_DTIME, 0, 0}, {"DLY", "DLY LEVEL", P_DLY, 0, 0},     \
                      {"DRV", "DRIVE", P_DIST, 0, 0}, {"INS", "INSERT", P_ITYPE, 1, 0}}}

/* the framework's (the panel framework that replaces jr106.c): a track parameter set as a knob or a pad sets it (jr106.c
 * jr_put: the value, motion_capture, the patch marked changed, the screen redrawn), and MANUAL (jr106.c jr_pad 15: the
 * ADSR where the faders stand, the faders caught) */
static void yei_put(track_t *t, uint32_t id, int32_t v);
static void yei_manual(void);

/* RANGE: 32' 16' 8' 4' (P_TRANS -24 -12 0 +12, the 106's three and the bass presets' 32'); the position 0..3 */
static uint32_t ypn_range(const track_t *t)
{
    int32_t r = t->p[P_TRANS];
    return r <= -18 ? 0u : r <= -6 ? 1u : r < 6 ? 2u : 3u;
}
static void ypn_range_next(track_t *t)
{
    static const char *const N[4] = {"32'", "16'", "8'", "4'"};
    uint32_t r = (ypn_range(t) + 1u) % 4u;
    yei_put(t, P_TRANS, (int32_t)r * 12 - 24);
    ui_say("RANGE ", N[r]);
}
/* an on / off parameter, its message */
static void ypn_toggle(track_t *t, uint32_t id, const char *say)
{
    yei_put(t, id, !t->p[id]);
    ui_say(say, t->p[id] ? "ON" : "OFF");
}
/* the pads every synth has, as J-106's (jr106.c jr_pad): 1 = it was one of them */
static int ypn_common_pad(track_t *t, int p, int trig, int hold, int arp, int manual)
{
    if (p == 1) {
        ypn_range_next(t);
    } else if (p == trig) {
        yei_put(t, P_LTRIG, !t->p[P_LTRIG]);
        ui_say("LFO TRIG ", N_LTRIG[t->p[P_LTRIG] ? 1 : 0]);
    } else if (p == hold) {
        ypn_toggle(t, P_AHOLD, "HOLD ");
    } else if (p == arp) {
        yei_put(t, P_AMODE, t->p[P_AMODE] ? 0 : 1);
        ui_say("ARP ", t->p[P_AMODE] ? "ON" : "OFF");
    } else if (p == manual) {
        yei_manual();
    } else {
        return 0;
    }
    return 1;
}
/* their LEDs: -1 = not one of them; RANGE: 1 + its position (1 dim .. 4 full, as J-106's RANGE in thirds) */
static int ypn_common_lit(const track_t *t, int p, int trig, int hold, int arp, int manual)
{
    if (p == 1)
        return (int)ypn_range(t) + 1;
    if (p == trig)
        return t->p[P_LTRIG] != 0;
    if (p == hold)
        return t->p[P_AHOLD] != 0;
    if (p == arp)
        return t->p[P_AMODE] != 0;
    if (p == manual)
        return 0;
    return -1;
}

/* a momentary function on a SEQ button: v while held, the value before back on the release */
typedef struct { int16_t was; uint8_t on, id; } ypn_hold_t;
static void ypn_momentary(ypn_hold_t *h, track_t *t, uint32_t id, int32_t v, int held, const char *say)
{
    if (held && !h->on) {
        h->on = 1;
        h->id = (uint8_t)id;
        h->was = t->p[id];
        yei_put(t, id, v);
        ui_say(say, "ON");
    } else if (!held && h->on) {
        h->on = 0;
        yei_put(t, h->id, h->was);
        ui_say(say, "OFF");
    }
}
#endif /* YEI_PANELS_COMMON_H */
