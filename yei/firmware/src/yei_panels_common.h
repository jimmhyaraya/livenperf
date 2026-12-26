/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition: what the panel tables (yei_panels_*.c; J-106 since Yei 0.3 for GLIDE and UNISON) share: the knob codes of the global controls, the FX page (J-106's, jr106.c JR_NF), and the pad
 * functions every synth has (RANGE, LFO TRIG; Yei 0.3: the ARP is the ARP button's, jr106.c jr_arp_btn, HOLD the NOTE
 * REPEAT button's, jr_hold_btn; TAP the framework's pad 16), the lights' steps (ypn_step) and the switches several have
 * (GLIDE, UNISON, MONO, CHORUS, TREMOLO, LFO WAVE). Included by each of the panel files, once (the firmware is one translation unit: they come after
 * yei_panel.h, ui.c and the framework's yei_put / yei_manual).
 *
 * yei_knob_t.param holds a track parameter (P_*, all below 0xF0); these codes stand for the controls that are not one:
 *   YEI_K_VOLUME  the overall volume (jr106.c smk_master, 0..1023), J-106's FX K1
 *   YEI_K_RTYPE   REV TYPE: ROOM HALL SPRING (G_RTYPE with its size and damping, jr106.c JR_RTG / JR_RSZ / JR_RDP)
 *   YEI_K_DTYPE   ECHO HEADS (G_JDTYPE)        YEI_K_DTIME  ECHO TIME (G_JDTIME)
 *   YEI_K_TUNE    TUNE (G_TUNE, global, in cents, signed: as J-106's DCO K7)
 *   YEI_K_RTIME   REV TIME: the reverb's length (G_RSIZE; REV TYPE loads its own)
 *   YEI_K_DREP    ECHO REPEAT: the tape echo's INTENSITY (G_JDINT)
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
#define YEI_K_RTIME 0xF9u
#define YEI_K_DREP 0xFAu
#define YEI_K_NONE 0xFFu

#define YEI_C_FX 0x4D1Fu          /* #4aa3ff: the FX page */
#define YEI_C_LFO 0xFE89u         /* #ffd34d: the LFO knobs */
/* the FX page, J-106's (jr106.c JR_NF and jr_turn's FX case): (0.6, JJ) the preset's LEVEL is its last knob on every
 * synth, and on no other page */
#define YEI_FX_PAGE YEI_FX_PAGE_C(YEI_C_FX)
/* .. in the synth's own colour (Yei 0.1.1: each synth one hue, its FX page a darker shade of it) */
#define YEI_FX_PAGE_C(col) YEI_FX_PAGE_K1(col, "VIN", "VINTAGE", P_VINT)
#define YEI_FX_PAGE_INS(col) YEI_FX_PAGE_C(col)
/* K1 is VINTAGE (Jim), the sound's, on the ten synths with voices; on J-BEAT, that has none, its DRIVE. (JJ, 25-Dec) the
 * tape echo's four knobs together, HEADS TIME REPEAT LEVEL; the tempo is the ARP page's K1 (jr106.c jr_arp_pg) */
#define YEI_FX_PAGE_DRUM(col) YEI_FX_PAGE_K1(col, "DRV", "DRIVE", P_E7)
#define YEI_FX_PAGE_K1(col, lab, name, id)                                                            \
    {"FX", col, {{lab, name, id, 0, 0}, {"RTM", "REV TIME", YEI_K_RTIME, 0, 0},                      \
                      {"REV", "REV LEVEL", P_REV, 0, 0}, {"HDS", "ECHO HEADS", YEI_K_DTYPE, 1, 0},   \
                      {"ETM", "ECHO TIME", YEI_K_DTIME, 0, 0}, {"REP", "ECHO REPEAT", YEI_K_DREP, 0, 0}, \
                      {"ECH", "ECHO LEVEL", P_DLY, 0, 0}, {"LVL", "LEVEL", P_LEVEL, 0, 0}}}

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

/* (0.6, JJ) a pad's light at position k (0 ..) of its n options, as pad_lit gives it: the least .. full in steps the eye
 * sees even. The LEDs (WS2812, no gamma: lcd.c padled_set) emit in proportion to the value sent, so the steps are of
 * lightness (CIE L* 38 .. 100): 2: 10 100 %, 3: 10 39 100, 4: 10 26 55 100, 5: 10 21 39 65 100. An option that is an
 * off is not one of them: 0, dark */
static int ypn_step(uint32_t k, uint32_t n)
{
    static const uint8_t L[4][4] = {{10}, {10, 39}, {10, 26, 55}, {10, 21, 39, 65}};
    yei_step_n = (uint8_t)n, yei_step_k = (uint8_t)k;   /* (jr106.c jr_pad_col: a shade of the colour instead, 0.7) */
    return k + 1u >= n ? 1 : L[clamp((int32_t)n - 2, 0, 3)][k & 3u];
}
/* a pad that steps a value through st[0..n-1] (rising; st[0] 0 = its off): the position nearest to v, never the off for
 * a v that is not (a knob's or a preset's value between two steps) */
static uint32_t ypn_near(int32_t v, const uint8_t *st, uint32_t n)
{
    uint32_t i, b = 0;
    for (i = 1; i < n; i++)
        if (2 * v >= st[i] + st[i - 1u] || (i == 1u && v > st[0]))
            b = i;
    return b;
}
static int ypn_off_step(uint32_t k, uint32_t n) { return k ? ypn_step(k - 1u, n - 1u) : 0; }   /* .. its light (0: off) */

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
/* the pads every synth has (Yei 0.3: pad 2 RANGE and LFO TRIG where the synth has one; TAP is the framework's, jr106.c;
 * HOLD is the NOTE REPEAT button's): 1 = it was one of them */
static int ypn_common_pad(track_t *t, int p, int trig)
{
    if (p == 1) {
        ypn_range_next(t);
    } else if (p == trig) {
        yei_put(t, P_LTRIG, !t->p[P_LTRIG]);
        ui_two("TRIG ", N_LTRIG[0], N_LTRIG[1], t->p[P_LTRIG] != 0);
    } else {
        return 0;
    }
    return 1;
}
/* their LEDs: -1 = not one of them; RANGE's 32' .. 4' in four steps, LFO TRIG's NOTE the least, FREE full (two options,
 * no off) */
static int ypn_common_lit(const track_t *t, int p, int trig)
{
    if (p == 1)
        return ypn_step(ypn_range(t), 4);
    if (p == trig)
        return ypn_step(t->p[P_LTRIG] != 0, 2);
    return -1;
}

/* Yei 0.3: a switch over an amount on a knob (GLIDE, OSC 3, VIB ON, PERC, CHORUS): off keeps the amount (this load's,
 * YEI-P-13), on puts it back (or def); lit while not 0 */
static void ypn_release(track_t *t, uint32_t id);
static void ypn_switch(track_t *t, uint32_t id, ypn_keep_t *k, int16_t def, const char *say)
{
    ypn_release(t, id);                                 /* (QA Y63-01: SEQ's switch on it: off first, its value never kept) */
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
#define YPN_GLIDE_DEF 64         /* GLIDE on with no time kept: 180 ms an octave (voice.c gl_rate) */
static void ypn_glide(track_t *t) { ypn_switch(t, P_GLIDE, &ypn_glide_k, YPN_GLIDE_DEF, "GLIDE "); }
/* UNISON on / off (every voice on one note, detuned: P_VOICE UNISON <-> POLY; a mono preset, MONO on: back to that) */
static void ypn_unison(track_t *t)
{
    static ypn_keep_t was;                          /* (the voice mode it came from, + 1) */
    int32_t on = t->p[P_VOICE] == V_UNISON;
    if (!on)
        ypn_keep(&was, (int16_t)(t->p[P_VOICE] + 1));
    yei_put(t, P_VOICE, on ? ypn_kept(&was, V_POLY + 1) - 1 : V_UNISON);
    ui_say("UNISON ", on ? "OFF" : "ON");
}
static int ypn_mono_on(const track_t *t) { return t->p[P_VOICE] == V_LEGATO || t->p[P_VOICE] == V_MONO; }
/* VOICE (0.6.3, JJ: MONO and UNISON were two pads for one choice): POLY -> MONO (LEGATO, or the preset's own MONO) ->
 * UNISON, one light in three steps */
static void ypn_voice(track_t *t)
{
    static const char *const N[3] = {"POLY", "MONO", "UNISON"};
    static ypn_keep_t was;                          /* (the mono kind it had, + 1) */
    uint32_t k = ypn_mono_on(t) ? 2u : t->p[P_VOICE] == V_UNISON ? 0u : 1u;
    if (k == 2u)
        ypn_keep(&was, (int16_t)(t->p[P_VOICE] + 1));
    yei_put(t, P_VOICE, k == 0u ? V_POLY : k == 1u ? ypn_kept(&was, V_LEGATO + 1) - 1 : V_UNISON);
    ui_say("VOICE ", N[k]);
}
static int ypn_voice_lit(const track_t *t)
{
    return ypn_step(ypn_mono_on(t) ? 1u : t->p[P_VOICE] == V_UNISON ? 2u : 0u, 3);
}
/* CHORUS (the send), TREMOLO (LFO > AMP) on / off, their amount on the synth's knob (or fader) kept: one for the synths
 * (as GLIDE) */
#define YPN_CHO_DEF 64           /* .. on with no amount kept */
#define YPN_TRM_DEF 64
static ypn_keep_t ypn_cho_k, ypn_trm_k;
static void ypn_chorus(track_t *t) { ypn_switch(t, P_CHOR, &ypn_cho_k, YPN_CHO_DEF, "CHORUS "); }
static void ypn_tremolo(track_t *t) { ypn_switch(t, P_LD_AMP, &ypn_trm_k, YPN_TRM_DEF, "TREMOLO "); }
/* LFO WAVE: SINE -> SAW -> SQUARE -> S&H (N_LWAVE 0 2 3 4; TRI, 1, from elsewhere: as SINE, SAW next) */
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
static int ypn_lwave_lit(const track_t *t) { return ypn_step(t->p[P_LWAVE] == 1 ? 0u : ypn_lw(t), 4); }

/* a momentary function on a SEQ button (held: 1 pressed, 0 let go, -1 cancelled, jr106.c jr_buttons): v while held,
 * not an edit of the patch (yei_put_moment: no asterisk); the value before back on the release, only on the patch it
 * was pressed on (the same number, not loaded since: jr_load_gen) and only if nothing else changed it meanwhile (a
 * knob): a momentary never writes into another preset and never stays on */
typedef struct { int16_t was, v; uint8_t on, id; uint16_t of; uint32_t gen; track_t *t; } ypn_hold_t;
/* SEQ's function. Yei 0.5 (JJ, item 17 A): a switch, a tap on, a tap off (was: on only while held), the button lit
 * while on (ypn_seq_lit, ui_input.c). On: the value set without the asterisk (a performance switch); off, or another
 * preset loaded: the value it had back (a load drops it). jr106.c sets ypn_which before each seq_btn call: 0; the pads'
 * switches of this kind (0.6: J-BEAT's LONG, pad 3, and SNAP, pad 1) are 1 and 2 */
#define YPN_NSW 3u
static ypn_hold_t *ypn_cur[YPN_NSW];   /* the switch on: 0 SEQ's, 1 2 a pad's */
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
    for (w = 0; w < YPN_NSW; w++) {
        ypn_hold_t *h = ypn_cur[w];
        if (h && h->on && h->t && jr_cur(h->t) == h->of && jr_load_gen == h->gen && ypn_val(h) != h->v) {
            h->on = 0;
            if (!w)
                h->t->at = 0;                           /* (QA C-02: J-C80 TOUCH's pressure with it, as ypn_drop) */
        }
    }
}
static int ypn_seq_lit(uint32_t w) { return w < YPN_NSW && ypn_live(ypn_cur[w]); }
static void ypn_drop(void)             /* a preset loaded: the switches are off (their values went with the old one) */
{
    uint32_t w;
    ypn_gl.on = 0;
    for (w = 0; w < YPN_NSW; w++)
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
    for (w = 0; w < YPN_NSW; w++) {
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
 * value back (so the pad's off / on keeps that one, not the switch's) */
static void ypn_release(track_t *t, uint32_t id)
{
    uint32_t w;
    for (w = 0; w < YPN_NSW; w++) {
        ypn_hold_t *h = ypn_cur[w];
        if (ypn_live(h) && h->t == t && h->id == id) {
            ypn_gl_land();
            h->on = 0;
            if (!w)
                t->at = 0;                              /* (J-C80 TOUCH's pressure with it) */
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
    ypn_cur[ypn_which % YPN_NSW] = h;
    ui_say(say, "ON");
}
/* a control between two things, 0 .. 127: a's name and how far that way, 0.0 .. 10.0, or b's; mid in the middle */
static inline int ypn_ends(char *v, int32_t x, const char *a, const char *b, const char *mid)
{
    int32_t d = x - 64;
    str_cpy(v, d < 0 ? a : d > 0 ? b : mid, 24);
    if (d)
        jr_fmt10(v + str_len(v), d < 0 ? -d : d, 0, d < 0 ? 64 : 63);
    return (int)(x * 100 / 127);
}
#endif /* YEI_PANELS_COMMON_H */
