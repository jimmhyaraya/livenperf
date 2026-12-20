/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition: what the panel tables (yei_panels_*.c; J-106 since Yei 0.3 for GLIDE and UNISON) share: the knob codes of the global controls, the FX page (J-106's, jr106.c JR_NF), and the pad
 * functions every synth has (RANGE, LFO TRIG; Yei 0.3: the ARP is the ARP button's, jr106.c jr_arp_btn, HOLD the NOTE
 * REPEAT button's, jr_hold_btn; KNOBS MANUAL SYNTH the framework's pads 1 3 16) and the switches several have (GLIDE,
 * UNISON, LFO WAVE). Included by each of the panel files, once (the firmware is one translation unit: they come after
 * yei_panel.h, ui.c and the framework's yei_put / yei_manual).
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
#define YEI_FX_PAGE YEI_FX_PAGE_C(YEI_C_FX, 0)
/* .. in the synth's own colour (Yei 0.1.1: each synth one hue, its FX page a darker shade of it) and its KNOBS pad's */
#define YEI_FX_PAGE_C(col, pad)                                                                        \
    {"FX", col, {{"VOL", "VOLUME", YEI_K_VOLUME, 0, 0}, {"RTY", "REV TYPE", YEI_K_RTYPE, 1, 0}, \
                      {"REV", "REV LEVEL", P_REV, 0, 0}, {"DTY", "DLY TYPE", YEI_K_DTYPE, 1, 0},     \
                      {"DTM", "DLY TIME", YEI_K_DTIME, 0, 0}, {"DLY", "DLY LEVEL", P_DLY, 0, 0},     \
                      {"DRV", "DRIVE", P_DIST, 0, 0}, {"INS", "INSERT", P_ITYPE, 1, 0}}, pad}
/* (0.5, JJ: each preset's own level) the FX page with the preset's LEVEL first, for a panel whose pages have no LEVEL
 * knob (J-C80); VOLUME, the overall one, stays on the FX faders */
#define YEI_FX_PAGE_LVL(col, pad)                                                                      \
    {"FX", col, {{"LVL", "LEVEL", P_LEVEL, 0, 0}, {"RTY", "REV TYPE", YEI_K_RTYPE, 1, 0},         \
                      {"REV", "REV LEVEL", P_REV, 0, 0}, {"DTY", "DLY TYPE", YEI_K_DTYPE, 1, 0},     \
                      {"DTM", "DLY TIME", YEI_K_DTIME, 0, 0}, {"DLY", "DLY LEVEL", P_DLY, 0, 0},     \
                      {"DRV", "DRIVE", P_DIST, 0, 0}, {"INS", "INSERT", P_ITYPE, 1, 0}}, pad}

/* the framework's (the panel framework that replaces jr106.c): a track parameter set as a knob or a pad sets it (jr106.c
 * jr_put: the value, motion_capture, the patch marked changed, the screen redrawn) */
static void yei_put(track_t *t, uint32_t id, int32_t v);
static void yei_put_moment(track_t *t, uint32_t id, int32_t v);

/* YEI-P-13: a value a pad keeps to put back (J-MINI GLIDE's time, J-PRO B's wave before LO FREQ, J-FISA VIB ON's
 * depth and PERC's kind) belongs to the preset it was taken from: any load (another preset, the same one again, BACK
 * TO FACTORY: jr106.c jr_load_gen) forgets it, and the pad puts back its default */
typedef struct { uint32_t gen; int16_t v; } ypn_keep_t;
static int16_t ypn_kept(const ypn_keep_t *k, int16_t def) { return k->gen == jr_load_gen && k->v ? k->v : def; }
static void ypn_keep(ypn_keep_t *k, int16_t v) { k->gen = jr_load_gen; k->v = v; }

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
/* the pads every synth has (Yei 0.3: pad 2 RANGE and LFO TRIG where the synth has one; KNOBS, MANUAL and SYNTH are
 * the framework's, jr106.c; HOLD is the NOTE REPEAT button's): 1 = it was one of them */
static int ypn_common_pad(track_t *t, int p, int trig)
{
    if (p == 1) {
        ypn_range_next(t);
    } else if (p == trig) {
        yei_put(t, P_LTRIG, !t->p[P_LTRIG]);
        ui_say("LFO TRIG ", N_LTRIG[t->p[P_LTRIG] ? 1 : 0]);
    } else {
        return 0;
    }
    return 1;
}
/* their LEDs: -1 = not one of them; RANGE: its position as a brightness (jr106.c jr_pad_leds: 1 full, 2..100 that
 * percentage): 32' 25 %, 16' 50 %, 8' 75 %, 4' full (as J-106's RANGE in thirds) */
static int ypn_common_lit(const track_t *t, int p, int trig)
{
    static const uint8_t PCT[4] = {25, 50, 75, 1};
    if (p == 1)
        return PCT[ypn_range(t) & 3u];
    if (p == trig)
        return t->p[P_LTRIG] != 0;
    return -1;
}

/* Yei 0.3: a switch over an amount on a knob (GLIDE, OSC 3, VIB ON, PERC, CHORUS): off keeps the amount (this load's,
 * YEI-P-13), on puts it back (or def); lit while not 0 */
static void ypn_switch(track_t *t, uint32_t id, ypn_keep_t *k, int16_t def, const char *say)
{
    if (t->p[id]) {
        ypn_keep(k, t->p[id]);
        yei_put(t, id, 0);
    } else {
        yei_put(t, id, ypn_kept(k, def));
    }
    ui_say(say, t->p[id] ? "ON" : "OFF");
}
/* Yei 0.3: GLIDE on / off, the time on the synth's GLIDE / PORTA knob (one kept for the five synths: the pad of the
 * synth shown) */
static ypn_keep_t ypn_glide_k;
#define YPN_GLIDE_DEF 53         /* GLIDE on with no time kept: LIVEnPERF's 30 (eng_ladder.c LADDER_GL) */
static void ypn_glide(track_t *t) { ypn_switch(t, P_GLIDE, &ypn_glide_k, YPN_GLIDE_DEF, "GLIDE "); }
/* UNISON on / off (every voice on one note, detuned: P_VOICE UNISON <-> POLY; a mono preset: back to LEGATO) */
static void ypn_unison(track_t *t)
{
    int32_t mono = t->p[P_VOICE] == V_LEGATO || t->p[P_VOICE] == V_MONO;
    yei_put(t, P_VOICE, t->p[P_VOICE] == V_UNISON ? (mono ? V_LEGATO : V_POLY) : V_UNISON);
    ui_say("UNISON ", t->p[P_VOICE] == V_UNISON ? "ON" : "OFF");
}
/* LFO WAVE: SINE -> SAW -> SQUARE -> S&H (N_LWAVE 0 2 3 4; TRI, 1, from elsewhere: SAW next); its LED by brightness
 * 25 50 75 100 % (TRI 10 %) */
static const uint8_t YPN_LW[4] = {0, 2, 3, 4};
static uint32_t ypn_lw(const track_t *t)
{
    static const uint8_t K[5] = {0, 1, 1, 2, 3};
    return K[(uint32_t)t->p[P_LWAVE] % 5u];
}
static void ypn_lwave(track_t *t)
{
    static const char *const LN[4] = {"SINE", "SAW", "SQUARE", "S&H"};
    uint32_t k = t->p[P_LWAVE] == 1 ? 1u : (ypn_lw(t) + 1u) % 4u;
    yei_put(t, P_LWAVE, YPN_LW[k]);
    ui_say("LFO ", LN[k]);
}
static int ypn_lwave_lit(const track_t *t) { return t->p[P_LWAVE] == 1 ? 10 : 25 * (int)(ypn_lw(t) + 1u); }

/* a momentary function on a SEQ button (held: 1 pressed, 0 let go, -1 cancelled, jr106.c jr_buttons): v while held,
 * not an edit of the patch (yei_put_moment: no asterisk); the value before back on the release, only on the patch it
 * was pressed on (the same number, not loaded since: jr_load_gen) and only if nothing else changed it meanwhile (a
 * knob): a momentary never writes into another preset and never stays on */
typedef struct { int16_t was, v; uint8_t on, id; uint16_t of; uint32_t gen; track_t *t; } ypn_hold_t;
/* SEQ / SEQ PLAY functions. Yei 0.5 (JJ, item 17 A): a switch, a tap on, a tap off (was: on only while held), the
 * button lit while on (ypn_seq_lit, ui_input.c). On: the value set without the asterisk (a performance switch); off,
 * or another preset loaded: the value it had back (a load drops it). jr106.c sets ypn_which before each seq_btn call */
static ypn_hold_t *ypn_cur[2];         /* the switch each button has on */
/* (0.5, QA A5-03) a switch of a continuous value (J-CZ1 DCW) glides there in ~25 ms instead of a jump (a click on a
 * sounding note): ypn_glide_next set before ypn_momentary. One at a time; a knob or pad moving it meanwhile ends it */
static struct { track_t *t; uint8_t id, on; int16_t to, cur; int32_t acc; uint32_t ms; } ypn_gl;
static uint8_t ypn_glide_next;
#define YPN_GLR 1280                   /* Q8 steps a ms: 5 (0 .. 127 in ~25 ms) */
static void ypn_set(track_t *t, uint32_t id, int32_t v, int glide)
{
    if (ypn_gl.on && ypn_gl.t == t && ypn_gl.id == id)
        ypn_gl.on = 0;
    if (!glide || id >= P_COUNT || t->p[id] == v) {
        yei_put_moment(t, id, v);
        return;
    }
    if (ypn_gl.on)                                      /* (another still gliding: it lands now) */
        yei_put_moment(ypn_gl.t, ypn_gl.id, ypn_gl.to);
    ypn_gl.t = t, ypn_gl.id = (uint8_t)id, ypn_gl.on = 1;
    ypn_gl.to = (int16_t)v, ypn_gl.cur = t->p[id];
    ypn_gl.acc = 0, ypn_gl.ms = fm1_ms;
}
static void ypn_gl_land(void)
{
    if (ypn_gl.on && ypn_gl.t->p[ypn_gl.id] == ypn_gl.cur)
        yei_put_moment(ypn_gl.t, ypn_gl.id, ypn_gl.to);
    ypn_gl.on = 0;
}
static int32_t ypn_val(const ypn_hold_t *h)           /* the switch's parameter, where it is going */
{
    return ypn_gl.on && ypn_gl.t == h->t && ypn_gl.id == h->id ? ypn_gl.to : h->t->p[h->id];
}
static int ypn_live(const ypn_hold_t *h)
{
    return h && h->on && h->t && jr_cur(h->t) == h->of && jr_load_gen == h->gen && ypn_val(h) == h->v;
}
/* every pass of jr_poll: the glide on; (0.5, QA R-01) a switch whose value a knob or pad moved is let go there (the
 * edit stands, BT saves it), so it never comes back on if the value returns to the switch's */
static void ypn_poll(void)
{
    uint32_t w;
    if (ypn_gl.on) {
        track_t *t = ypn_gl.t;
        int32_t n, c = ypn_gl.cur;
        if (t->p[ypn_gl.id] != c) {                     /* (moved meanwhile: the edit wins) */
            ypn_gl.on = 0;
        } else {
            ypn_gl.acc = clamp(ypn_gl.acc + (int32_t)(fm1_ms - ypn_gl.ms) * YPN_GLR, 0, 128 << 8);
            ypn_gl.ms = fm1_ms;
            n = ypn_gl.acc >> 8;
            ypn_gl.acc -= n << 8;
            c = ypn_gl.to > c ? (c + n < ypn_gl.to ? c + n : ypn_gl.to) : (c - n > ypn_gl.to ? c - n : ypn_gl.to);
            yei_put_moment(t, ypn_gl.id, c);
            ypn_gl.cur = (int16_t)c;
            ypn_gl.on = c != ypn_gl.to;
        }
    }
    for (w = 0; w < 2u; w++) {
        ypn_hold_t *h = ypn_cur[w];
        if (h && h->on && h->t && jr_cur(h->t) == h->of && jr_load_gen == h->gen && ypn_val(h) != h->v) {
            h->on = 0;
            h->t->at = 0;                               /* (QA C-02: J-C80 TOUCH's pressure with it, as ypn_drop) */
        }
    }
}
static int ypn_seq_lit(uint32_t w) { return ypn_live(ypn_cur[w & 1u]); }
static void ypn_drop(void)             /* a preset loaded: the switches are off (their values went with the old one) */
{
    uint32_t w;
    ypn_gl.on = 0;
    for (w = 0; w < 2u; w++)
        if (ypn_cur[w] && ypn_cur[w]->on) {
            ypn_cur[w]->on = 0;
            if (ypn_cur[w]->t)
                ypn_cur[w]->t->at = 0;          /* (J-C80 TOUCH's pressure with it) */
        }
}
/* BT SAVE with a switch on: the preset's own value saved, the switch's back after (own 1: the preset's; 0: the switch's) */
static uint8_t ypn_swapped;
static void ypn_swap(int own)
{
    uint32_t w;
    for (w = 0; w < 2u; w++) {
        ypn_hold_t *h = ypn_cur[w];
        if (own && ypn_live(h)) {
            ypn_gl_land();
            h->t->p[h->id] = h->was;
            ypn_swapped |= (uint8_t)(1u << w);
        } else if (!own && (ypn_swapped >> w & 1u) && h) {
            h->t->p[h->id] = h->v;
            h->of = (uint16_t)jr_cur(h->t);             /* (QA UI5-01: WRITE moved the sound to a USER slot: the */
            h->gen = jr_load_gen;                       /* switch follows it, its LED on, SEQ turns it off) */
        }
    }
    if (!own)
        ypn_swapped = 0;
}
/* (0.5, QA JT-01) a pad about to switch the parameter a SEQ switch has on: the switch off first, the preset's own
 * value back (so the pad's off / on keeps that one, not the switch's: J-TAPE WARP then pad WOW) */
static void ypn_release(track_t *t, uint32_t id)
{
    uint32_t w;
    for (w = 0; w < 2u; w++) {
        ypn_hold_t *h = ypn_cur[w];
        if (ypn_live(h) && h->t == t && h->id == id) {
            ypn_gl_land();
            h->on = 0;
            yei_put_moment(t, id, h->was);
        }
    }
}
/* (0.5, QA A5-01 / A5-06) a switch that adds: the preset's own value when already at least that */
static int32_t ypn_more(int32_t p, int32_t v) { return p > v ? p : v; }
static void ypn_momentary(ypn_hold_t *h, track_t *t, uint32_t id, int32_t v, int held, const char *say)
{
    int glide = ypn_glide_next;
    ypn_glide_next = 0;
    if (held <= 0)                                      /* (let go, or cancelled: the switch stays as it is) */
        return;
    if (ypn_live(h)) {                                  /* on: off, the value it had back */
        h->on = 0;
        ypn_set(h->t, h->id, h->was, glide);
        ui_say(say, "OFF");
        return;
    }
    h->on = 1;
    h->id = (uint8_t)id;
    h->t = t;
    h->of = (uint16_t)jr_cur(t);
    h->gen = jr_load_gen;
    h->was = t->p[id];
    ypn_set(t, id, v, glide);
    h->v = (int16_t)ypn_val(h);
    ypn_cur[ypn_which & 1u] = h;
    ui_say(say, "ON");
}
#endif /* YEI_PANELS_COMMON_H */
