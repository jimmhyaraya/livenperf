/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF on the M-Vave SMK-37 Pro (BOARD_SMK37): what its controls do beyond the FM-1's. The hardware layer is
 * Snoop37's (hal/smk_input.h); the keys, knobs and buttons behave as the FM-1's (panel.c). The PO's control map
 * (/smk37/mapa-controles-smk37-en-es.txt, Jim's decisions 2026-12-06):
 *   a  the button LEDs; away from STAGE the pads are the FM-1's 16 white keys F3..G5, lit in the song's colour (2.0)
 *   b  on STAGE (REH and SHOW) the pads are the stage's: the top row the song's parts 1-8, the bottom row (2.0)
 *      SOUND- SOUND+ STOP > DRUMS (2.1: PRESET- PRESET+ TAP DRUMS; lnp_pads.c),
 *      PUNCH and DROP while held, LATCH, END / the next song (SHOW); the pedal jack: NEXT PART, held 1 s in SHOW the
 *      next song
 *   c  the faders: 2 banks of 4, each assigned (GLO > FADERS), with pickup and a dead band
 *   d  KNOB BANK + FADER BANK: the pads STAGE -> PLAY (an instrument) -> SOUNDS (pad n the song's sound n, Jim 2026-12-08)
 * (2.0) The pads' modes and the faders' table are any board's now (lnp_pads.c); here what the SMK's hardware gives them:
 * its pads' pressure, the buttons' and pads' lights, the faders read, FADER BANK, < >, the pedal, the wheels. */

static int32_t lnp_wh_plo, lnp_wh_phi;                 /* (2.4, QA M-2R) the pitch wheel, let go, while MOD rests */
/* (1.0, Jim 2026-12-09) HARDWARE CALIBRATION's wheels, after the buttons and knobs (ui_input.c panel_setup), as
 * Snoop37's wheel_setup: one step a screen, the reading shown, OCTAVE+ (as just taught) takes it. A step at an end
 * counts the furthest reading of the whole step; a step at rest samples 0.3 s after OCTAVE+ (its noise: the dead band).
 * Kept in the settings (project.c persist_t wcal); 30 s idle or too little travel: the wheels as they were */
static int lnp_wheel_step(uint32_t ch, const char *wheel, const char *where, int rest, int32_t *lo, int32_t *hi)
{
    uint32_t t0 = fm1_ms, shown = 0, ok = 1u << panel.btn[B_OCTUP], e;
    char b[8];
    lcd_fill(0, 60, 240, 130, C_BLACK);
    draw_text_box(0, 70, 240, &FONT_S, wheel, C_GRAY, 1);
    draw_text_box(0, 92, 240, &FONT_L, where, C_WHITE, 1);
    draw_text_box(0, 160, 240, &FONT_S, "THEN PRESS OCTAVE+", C_GRAY, 1);
    draw_text_box(0, 182, 240, &FONT_S, "ANY OTHER: CANCEL", C_GRAY, 1);
    *lo = 1023, *hi = 0;
    fm1_input_edges(0);
    for (;;) {
        int32_t v = fm1_in.wheel[ch];
        fm1_wdt_feed();
        *lo = v < *lo ? v : *lo, *hi = v > *hi ? v : *hi;
        if ((e = fm1_input_edges(0)) & ok)
            break;
        if (e & ((1u << FM1_NBTN) - 1u))                 /* (2.4, QA B-2 / M4: another button: let go, as they were) */
            return 0;
        if (fm1_ms - t0 > SETUP_IDLE_MS)
            return 0;
        if (fm1_ms - shown >= 100u) {                    /* (the reading, ten times a second) */
            shown = fm1_ms;
            fmt_int(b, v);
            draw_text_box(0, 128, 240, &FONT_S, b, C_AMB, 1);
        }
    }
    if (rest)                                            /* (at rest: the readings after OCTAVE+) */
        for (*lo = lnp_wh_plo = 1023, *hi = lnp_wh_phi = 0, t0 = fm1_ms; fm1_ms - t0 < 300u;) {
            int32_t v = fm1_in.wheel[ch], p = fm1_in.wheel[0];
            lnp_wh_plo = p < lnp_wh_plo ? p : lnp_wh_plo, lnp_wh_phi = p > lnp_wh_phi ? p : lnp_wh_phi;
            fm1_wdt_feed();
            *lo = v < *lo ? v : *lo, *hi = v > *hi ? v : *hi;
        }
    return 1;
}
static int lnp_wheel_setup(void)                         /* 1: both taught */
{
    int32_t rlo, rhi, lo, hi = 0, dlo, dhi, up;
    smk_wcal_t c = wcal, t;
    const char *msg = 0;
    if (!lnp_wheel_step(0, "PITCH WHEEL", "LET IT REST", 1, &rlo, &rhi) ||
        !lnp_wheel_step(0, "PITCH WHEEL", "FULL DOWN", 0, &dlo, &dhi) ||
        !lnp_wheel_step(0, "PITCH WHEEL", "FULL UP", 0, &lo, &hi))
        msg = "WHEELS NOT CHANGED";
    else if (t = c, !smk_wcal_pitch(&t, (dlo + hi) / 2, (dlo + hi) / 2, dlo, hi))
        msg = "PITCH: TOO LITTLE MOVE";                  /* (QA B-2: 23 letters at most; 2.5, QA B-1: the travel first, a
                                                          * short one's rest looks off its middle) */
    else if (!smk_wcal_centred(rlo, rhi, dlo, hi))
        msg = "PITCH: REST NOT CENTRED";                 /* (2.4, QA M-3, M-2: a rest taken with the wheel moved, its
                                                          * middle off the travel's by over 15 %: it would bend at rest) */
    else if (!smk_wcal_pitch(&c, rlo, rhi, dlo, hi))
        msg = "PITCH: TOO LITTLE MOVE";
    up = hi;
    if (!msg && (!lnp_wheel_step(1, "MOD WHEEL", "AT THE BOTTOM", 1, &rlo, &rhi) ||
                 !lnp_wheel_step(1, "MOD WHEEL", "FULL UP", 0, &lo, &hi)))
        msg = "MOD WHEEL NOT CHANGED";
    else if (!msg && !smk_wcal_mod(&c, rlo, rhi, lo))
        msg = "MOD: TOO LITTLE MOVE";
    if (!msg)
        smk_wcal_rest(&c, lnp_wh_plo, lnp_wh_phi, dlo, up);   /* (QA M-2R: its rest where the spring leaves it) */
    if (memcmp(&wcal, &c, sizeof c)) {                   /* (what was taught: the pitch wheel even if the mod was not; */
        wcal = c;                                        /* QA M-9: nothing taught, not started over: the wheel held now */
        wcal_gen++;                                      /* was taken as its centre) */
    }
    if (msg)
        ui_message(msg);
    return !msg;
}
/* (2.4, Jim 2026-12-21) the wheels alone, their ends and rest (GLO > SETUP's WHEELS; in CONTROL, the receiver's SysEx
 * 09): not the buttons and knobs again; kept with the settings when quiet */
UI_SMALL static void lnp_wheels_only(void)
{
    lcd_fill(0, 0, 240, 240, C_BLACK);
    draw_text_box(0, 10, 240, &FONT_S, "WHEEL CALIBRATION", C_WHITE, 1);
    draw_text_box(0, 30, 240, &FONT_S, "MIN, REST AND MAX", C_GRAY, 1);
    if (lnp_wheel_setup())
        ui_message("WHEELS CALIBRATED");
    settings_later = 1;
    lcd_fill(0, 0, 240, 240, C_BLACK);
    ui.force = 1;
}
/* the pads' pressure as the sounds take it (lnp_pads.c lnp_pp_v: over the pad's rest, nothing in the hit's first 40 ms,
 * then rising to it in ~120 ms at most, falling at once) */
static uint16_t lnp_pp_on;                             /* the pads on, as seen here */
static uint32_t lnp_pp_t0[SMK_NPAD], lnp_pp_lt;
UI_SMALL static void lnp_smk_ppoll(void)
{
    uint32_t p, dt = fm1_ms - lnp_pp_lt < 1000u ? fm1_ms - lnp_pp_lt : 1000u, up = dt * 127u / 120u + 1u;
    lnp_pp_lt = fm1_ms;
    for (p = 0; p < SMK_NPAD; p++) {
        uint32_t r = fm1_in.pad_raw[p] > fm1_in.pad_base[p] ? fm1_in.pad_raw[p] - fm1_in.pad_base[p] : 0u, g;
        if (!(fm1_in.pad_st[p] & 0x80u)) {
            lnp_pp_on = (uint16_t)(lnp_pp_on & ~(1u << p)), lnp_pp_v[p] = 0;
            continue;
        }
        if (!((lnp_pp_on >> p) & 1u))
            lnp_pp_on = (uint16_t)(lnp_pp_on | 1u << p), lnp_pp_t0[p] = fm1_ms;
#if LNP_TEST
        if ((smk_t_pon >> p) & 1u) {                     /* (TEST's pad: its pressure as set) */
            lnp_pp_v[p] = fm1_in.pad_press[p];
            continue;
        }
#endif
        g = fm1_ms - lnp_pp_t0[p] < 40u ? 0u : r <= 0x200u ? r >> 4 : (r - 0x200u) / 4u + 32u > 127u ? 127u : (r - 0x200u) / 4u + 32u;
        lnp_pp_v[p] = (uint8_t)(g <= lnp_pp_v[p] ? g : lnp_pp_v[p] + up < g ? lnp_pp_v[p] + up : g);
    }
}

/* ui_leds (ui_input.c) hands over its picture: one byte per id, buttons 0..18, the note keys LED_KEY(k) */
UI_SMALL static void lnp_smk_leds(const uint8_t *nl, const uint8_t *dl, const uint8_t *bl)
{
    uint32_t c;
    if (lnp_ctl) {                                       /* (2.0) the receiver's lights (lnp_ctl.c) */
        lnp_ctl_leds();
        return;
    }
    for (c = 0; c < SMK_NLED; c++)                 /* the buttons: on, a glow (1.0.1, the lights' rule: a software */
        fm1_led[c] = (uint8_t)(nl[c] ? 1u : dl[c] || bl[c] ? 2u : 0u);   /* one, in the scan: GLO > SETUP 2 LIGHTS */
    smk_glow = (uint8_t)(lights_lvl ? lights_lvl : 1u);   /* its ticks, smk_input.h), off */
    c = panel.btn[B_PLAY];                         /* (1.2.3: PLAY's mid level, the clock's; lnp_seq.c lnp_pled_blk) */
    if (lnp_pled == 3u && c < SMK_NLED)
        fm1_led[c] = 3u;
    smk_mid = (uint8_t)(smk_glow + 2u);
    fm1_led[SMK_BTN_FADER_BANK] = lnp_fbank;       /* (lit: the faders' bank B) */
    smk_pad_piano = 0, smk_pad_grid = 0, smk_pad_drums = 0, smk_pad_steps = 0;
    lnp_pads_leds(nl, dl, bl);                     /* (2.0, lnp_pads.c: the pads' mode, else the white keys) */
    smk_pad_daw = lnp_pad_play;                    /* (PLAY: every pad to lnp_on_ext_pad, smk_input.h) */
}

/* the pedal jack (fm1_in.pedal, 0..1023): a footswitch, its rest read at power-on, so either polarity. REH: a press
 * steps to the next part. SHOW: let go before 1 s the next part, held 1 s the next song */
#define LNP_SMK_PED_TH 300u                              /* away from the rest by this: down */
#define LNP_SMK_PED_DEB 25u                              /* ms the new state must hold */
static uint16_t lnp_smk_ped0;
static uint8_t lnp_smk_ped_ok, lnp_smk_ped_dn, lnp_smk_ped_long;
static uint32_t lnp_smk_ped_t, lnp_smk_ped_chg;
UI_SMALL static void lnp_smk_pedal(void)
{
    uint32_t v = fm1_in.pedal, dn;
    if (!lnp_smk_ped_ok) {
        if (fm1_ms < 500u)                               /* (the analog cycle settled) */
            return;
        lnp_smk_ped0 = (uint16_t)v, lnp_smk_ped_ok = 1;
        return;
    }
    dn = (v > lnp_smk_ped0 ? v - lnp_smk_ped0 : lnp_smk_ped0 - v) > LNP_SMK_PED_TH;
    if (dn == lnp_smk_ped_dn) {
        lnp_smk_ped_chg = fm1_ms;
        if (dn && lnp_show && !lnp_smk_ped_long && fm1_ms - lnp_smk_ped_t >= 1000u) {
            lnp_smk_ped_long = 1;
            lnp_step(1);                                 /* held 1 s in SHOW: the next song */
        }
        return;
    }
    if (fm1_ms - lnp_smk_ped_chg < LNP_SMK_PED_DEB)
        return;
    lnp_smk_ped_dn = (uint8_t)dn;
    if (dn) {
        lnp_smk_ped_t = fm1_ms, lnp_smk_ped_long = 0;
        lnp_nsv_touch(LNP_NS_CTLH(9u));                 /* (2.2, Auditor L3 of 2.1: the jack's pedal, its own id: */
        lnp_nsv_src = LNP_NS_CTLH(9u);                   /* another control's question a no, its own answered by it) */
        if (!lnp_show)
            lnp_scene_step(1);
        lnp_nsv_src = 0;
    } else if (lnp_show && !lnp_smk_ped_long) {
        lnp_scene_step(1);
    }
}

/* the faders read (fm1_in.fader, 0..127): the bank's 4 to lnp_fader_in (lnp_pads.c) */
static uint8_t lnp_fok, lnp_fbtn;
static uint8_t lnp_fcombo;                               /* (1.2) FADER BANK held: 1 KNOB BANK just before, 2 the mode done */
static uint32_t lnp_kb_t;                                /* KNOB BANK last seen down (fm1_ms | 1; 0 never) */
#define LNP_BANK_TOL 150u
static uint32_t lnp_fquiet;                              /* (until then nothing read; TEST's fader let go) */
UI_SMALL static void lnp_faders(void)
{
    uint32_t f, kb, fb, e;
    if (!lnp_fok) {                                      /* (the analog cycle settled: where the faders are) */
        if (fm1_ms < 500u)
            return;
        lnp_fok = 1, lnp_fsig = ~0u;
    }
    if (lnp_fquiet) {                                    /* (then every fader caught again where it is) */
        if ((int32_t)(fm1_ms - lnp_fquiet) < 0)
            return;
        lnp_fquiet = 0, lnp_fsig = ~0u;
    }
    kb = (fm1_in.buttons >> SMK_BTN_KNOB_BANK) & 1u, fb = (fm1_in.buttons >> SMK_BTN_FADER_BANK) & 1u;
    /* (1.2, Jim on the Elite: the two together were easy to miss) KNOB BANK + FADER BANK in any order: KNOB BANK down
     * at any time FADER BANK is held, or let go less than LNP_BANK_TOL ms before it went down, is the pads' mode (once
     * a hold); FADER BANK alone toggles the faders' bank when let go, only if it made no pads' mode */
    if (kb)
        lnp_kb_t = fm1_ms | 1u;
    e = fb & ~lnp_fbtn;
    if (e)
        lnp_fcombo = (uint8_t)(lnp_kb_t && fm1_ms - lnp_kb_t < LNP_BANK_TOL ? 1u : 0u);
    if (fb && kb)
        e = 1u;
    if (fb && e && lnp_fcombo != 2u && (kb || lnp_fcombo == 1u)) {   /* KNOB BANK + FADER BANK: STAGE -> PLAY -> SOUNDS */
        lnp_fcombo = 2u;
        lnp_pads_mode_next();
    } else if (!fb && lnp_fbtn && lnp_fcombo != 2u) {    /* FADER BANK let go, alone: A <-> B */
        lnp_fbank ^= 1u;
        ui_message(lnp_fbank ? "FADERS B" : "FADERS A");
        ui.force = 1;
    }
    lnp_fbtn = (uint8_t)fb;
    {   /* (0.9.1, Jim 2026-12-09) < and > (over OCTAVE- / +): on STAGE and in Show the previous / next song, elsewhere
         * the page (a SELECT step); BUTTON MAP: SONGS, PAGES or OFF instead, and a function taught to them wins */
        static uint8_t lr0;
        uint32_t lr = (fm1_in.buttons >> SMK_BTN_LEFT) & 3u, m = LNP_R0_LR(lnp_set.rsv[0]), b;
        e = lr & ~(uint32_t)lr0;
        lr0 = (uint8_t)lr;
        for (b = 0; b < 2u && !ui.menu && m != 3u && !lnp_in_glo(); b++) {   /* (2.3, the coordinator on UX's GLO
                                                          * review 5.4: nothing while GLO is open, BANKS' bank loads
                                                          * included; its pages by K2, K3, K4 and GLOBE) */
            if (!((e >> b) & 1u) || panel_btn_of(SMK_BTN_LEFT + b) != NB)
                continue;
            if (m == 1u || (m == 0u && (lnp_stage || lnp_show))) {
                lnp_nsv_src = LNP_NS_BTN(SMK_BTN_LEFT + b);   /* (2.1, S21-11: the same one answers NOT SAVED) */
                lnp_song_dir(b ? 1 : -1);                /* (1.1.2: < > as GLOBE / BT, one side whichever) */
                lnp_show_list = 0;
            } else {
                uint32_t r = lnp_show ? EN_SELECT : lnp_lists_pages_role();   /* (2.7: in Show the presets' wheel, K3: the
                                                         * preset, as in 2.6, S27-09; K2 is the bank there)
                                                         * (2.1: the pages' step; on the lists the banks' wheel's, K2,
                                                         * the wheels swapped there: lnp_stage.c lnp_lists_wheel) */
                fm1_irq_off();
                lnp_rsteps[r] = (int16_t)(lnp_rsteps[r] + (b ? 1 : -1));
                fm1_irq_on();
            }
        }
    }
    for (f = 0; f < 4u; f++)
        lnp_fader_in(lnp_fbank * 4u + f, fm1_in.fader[f]);
}

/* EDIT > PRESSURE: the sound's AFTERTOUCH (P_AT, lnp_core.h; after Felucca 1.8): KNOB 1 SENS (OFF, 1 firm .. 10 light),
 * KNOB 2 where it goes, KNOB 3 how much and which way; the pads' pressure in PLAY, its MIDI the channel aftertouch */
static const char *const LNP_ATN[LNP_AT_NDST] = {"OFF", "PITCH", "FILTER", "SHAPE", "VIBRATO"};
/* where it goes: OFF for FILTER and SHAPE on an engine without them (2.6, the organs: .cdesc says "--"); as stored */
static uint32_t lnp_at_none(uint32_t d)
{
    return (d == LNP_AT_CUT || d == LNP_AT_SHAPE) && track_desc(TSEL, P_LD_FLT)->label[0] == '-';
}
static uint32_t lnp_at_dst(uint32_t v)
{
    uint32_t d = LNP_AT_DST(v) % LNP_AT_NDST;
    return lnp_at_none(d) ? 0u : d;
}
UI_SMALL static void lnp_graph_at(void)
{
    uint32_t v = (uint32_t)TSEL->p[P_AT], on = LNP_AT_SENS(v) && lnp_at_dst(v) && LNP_AT_AMT(v);
    static const char *const W[LNP_AT_NDST] = {"", "THE PITCH BENDS", "THE FILTER MOVES", "THE TONE CHANGES", "IT VIBRATES"};
    cv_text(14, 4, &FONT_S, "PRESS THIS PRESET HARDER:", C_HI);
    cv_text(14, 22, &FONT_S, on ? W[lnp_at_dst(v)] : "IT STAYS AS IT IS", on ? C_HI : C_DIM);
    cv_text(14, 44, &FONT_S, "PADS: PLAY MODE ONLY", C_GRAY);
    cv_text(14, 62, &FONT_S, "MIDI OUT: CHANNEL AFTERTOUCH", C_GRAY);
}
UI_SMALL static void lnp_cols_at(void)
{
    char v[8];
    uint32_t p = (uint32_t)TSEL->p[P_AT], s = LNP_AT_SENS(p), d = lnp_at_dst(p);
    int32_t a = LNP_AT_AMT(p);
    if (s)
        fmt_int(v, (int32_t)s);
    else
        str_cpy(v, "OFF", sizeof v);
    draw_column(0, "SENS", v, "", VAL(0u), -1, ICON_AUTO);
    draw_column(1, "DEST", LNP_ATN[d], "", s ? VAL(1u) : C_DIM, -1, ICON_AUTO);
    v[0] = a > 0 ? '+' : 0, fmt_int(v + (a > 0), a);
    draw_column(2, "AMOUNT", v, "", s && d ? VAL(2u) : C_DIM, -1, ICON_AUTO);
    draw_column(3, "", "", "", C_DIM, -1, ICON_AUTO);
}
UI_SMALL static void lnp_knob_at(uint32_t slot, int32_t steps)
{
    uint32_t p = (uint32_t)TSEL->p[P_AT], s = LNP_AT_SENS(p), d = lnp_at_dst(p);
    int32_t a = LNP_AT_AMT(p);
    if (lnp_show || is_drum(TSEL))
        return;                                          /* (SHOW: nothing edited; the drums: their pads are the lanes) */
    if (slot == 0u)
        s = (uint32_t)clamp((int32_t)s + (steps > 0 ? 1 : -1), 0, 10);
    else if (slot == 1u)
        do
            d = (uint32_t)clamp((int32_t)d + (steps > 0 ? 1 : -1), 0, LNP_AT_NDST - 1);
        while (lnp_at_none(d));
    else if (slot == 2u)
        a = clamp(a + accel(EN_K1 + 2u, steps, 127), -64, 63);
    else
        return;
    TSEL->p[P_AT] = LNP_AT_PACK(s, d, a);
}

/* the main loop, every frame: the pedal, the faders, the pads' pressure, then the pads (lnp_pads.c) */
UI_SMALL static void lnp_smk_poll(void)
{
    bend_up = bend_dn = (uint8_t)clamp(song.g[G_BEND], 1, 12);   /* (2.4, Jim: GLO > MIDI 2 > BEND is the pitch wheel's
                                                          * range too, main.c smk_wheels; was 2 fixed, SLOOP's HOME menu
                                                          * not here) */
    if (lnp_ctl_want != lnp_ctl && !lnp_show)
        lnp_ctl_set(lnp_ctl_want);                       /* (2.0: BUTTON MAP > MODE, the setlist at power-on) */
    if (lnp_ctl) {
        lnp_ctl_poll();
        return;
    }
    lnp_smk_pedal();
    lnp_faders();
    lnp_smk_ppoll();                                     /* (1.0: the pads' pressure, without the hit) */
    lnp_pads_poll();
}
