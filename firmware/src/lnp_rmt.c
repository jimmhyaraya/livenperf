/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF: the MIDI remote (Jim 2026-12-05, "the FM-1 from another keyboard"; the design:
 * funciones-nuevas/propuesta-control-remoto-midi.txt, revision 2). Any keyboard or controller works the FM-1 as its own
 * panel: the 14 buttons (SLOOP's REMOTE, seq.c remote_cc / ui_input.c remote_poll: a press like a real one, holds and
 * layers too), the 7 knobs as steps (they follow the screen), and FILTER, SPACE, DUST and PUNCH's effect as values
 * whatever the screen. A factory map on CCs the MIDI standard leaves undefined (102..115 the buttons, 116..119 KNOB
 * 1..4, 86..88 SELECT PRESETS ALGORITHM, 3 9 14 15 the direct ones), on CONTROL's channel (ANY by default); LEARN takes
 * a CC or a NOTE and the channel it came on (pads on 10, keys on 1: one controller). Kept with the setlist object's
 * rmt[] (one map for the unit). The audio side: lnp_seq.c lnp_on_rmt_msg; GLO > REMOTE, REMOTE 2 here */
static const char *const LNP_RCN[LNP_RC] = {"FX", "SEL", "ENV", "LFO", "EDIT", "GLO", "HOME", "SAVE", "ARP", "SEQ",
                                            "PLAY", "REC", "OCT-", "OCT+", "KNOB 1", "KNOB 2", "KNOB 3", "KNOB 4",
                                            "PRESET", "BANK", "ALGO", "FILTER", "SPACE", "DUST", "PUNCH"};
/* (2.1, UX) the two wheels by what they turn on STAGE: SELECT's role (CC 86, PAGES before) the preset, PRESETS' role
 * (CC 87, LEVELS before) the bank; names only, the codes and the stored map as they were */
static const uint8_t LNP_RDEF[LNP_RC - 14u] = {116, 117, 118, 119, 86, 87, 88, 3, 9, 14, 15};
static uint8_t lnp_rsel;                                 /* GLO > REMOTE: the control picked */
static uint16_t lnp_rpend;                               /* (what LEARN took, to be confirmed: 0x8000 | ch << 8 | code) */

UI_SMALL static void lnp_rmt_sync(void)                  /* the codes in use (the ISR's look-up), the channels shared */
{
    uint32_t m[8] = {0}, i, c, sh;
    for (i = 0; i < LNP_RC; i++)
        if ((c = lnp_rc[i]) != LNP_PED_OFF && c != 128u)
            m[c >> 5] |= 1u << (c & 31u);
    {                                                    /* the channels (lnp_seq.h): PLAY, CONTROL (SAME: PLAY's), */
        uint32_t p = lnp_play >= 2u ? lnp_play - 1u : 0u;   /* PEDAL (SAME: CONTROL's); 0 none */
        uint32_t c = lnp_rctl == 1u ? p : lnp_rctl ? lnp_rctl - 1u : 0u;
        uint32_t d = lnp_pedset == 1u ? c : lnp_pedset ? lnp_pedset - 1u : 0u;
        if (!LNP_SEQ_UI) {                               /* (SLOOP's routing: IN = CH n, or NOTES with MULTI; OTHER */
            song.g[G_CHOTH] = 1;                         /* OFF: the other channels nobody's) */
            song.g[G_ROUTE] = (int16_t)(lnp_multi ? 0u : p ? p + 1u : 1u);
        }
        sh = d && (d == p || d == c);                   /* (the Show channel shared: no extra burst rule) */
        fm1_irq_off();
        for (i = 0; i < 8u; i++)
            lnp_rmap[i] = c ? m[i] : 0u;
        lnp_rshare = (uint8_t)sh;
        lnp_ron = (uint8_t)(c != 0u);
        lnp_pch = (uint8_t)p, lnp_cch = (uint8_t)c, lnp_mch = (uint8_t)d;
        fm1_irq_on();
    }
    lnp_ped_codes();                                     /* (2.5: lnp_pa_yield may have changed; a pedal held stays so) */
}
/* the graph's signature (lnp_pages.c lnp_sig): REMOTE's and MIDI 4's lists redrawn when what they show changes (Jim
 * 2026-12-05: KNOB 1 picked a control and the list stayed) */
UI_SMALL static uint32_t lnp_rmt_sig(void)
{
    uint32_t h = (uint32_t)lnp_rsel * 0x9E37u ^ (uint32_t)lnp_rctl * 0x3F1u ^ (uint32_t)(lnp_rlrn != 0u) * 0x1B3u ^
                 (uint32_t)lnp_mch * 0x7F07u ^ (uint32_t)lnp_play * 65539u ^ (uint32_t)lnp_pedset * 0x2F0001u ^
                 (uint32_t)lnp_multi * 0x5000001u ^ (uint32_t)lnp_mpc_off * 0x777u, i;
#if LNP_MLAST
    if (!ui.home && cur_page()->graph == GR_LMCH)        /* (2.0: LAST IN, drawn again as it changes; that page only) */
        h ^= lnp_min * 0x2545F491u;
#endif
    for (i = 0; i < 4u; i++)                             /* (the tracks' channels: MIDI 3/8, TRACK CH) */
        h = (h ^ (uint32_t)song.g[i < 3u ? G_CH1 + i : G_DRCH]) * 16777619u;
    for (i = 0; i < LNP_RC; i++)
        h = (h ^ (uint32_t)lnp_rc[i] ^ (uint32_t)lnp_rch[i] << 8) * 16777619u;
    for (i = 0; i < LNP_PA; i++)
        h = (h ^ (uint32_t)lnp_ped[i]) * 16777619u;
    return h;
}
UI_SMALL static void lnp_rmt_get(const uint8_t *r)       /* the map from the setlist object (0: the factory's) */
{
    uint32_t i;
    int ok = r && r[0] == LNP_RMT_OK && r[1] <= 17u && r[2] <= 2u;
    for (i = 0; i < LNP_RC; i++) {
        lnp_rc[i] = ok ? r[3u + i] : (uint8_t)(i < 14u ? 102u + i : LNP_RDEF[i - 14u]);
        lnp_rch[i] = ok && r[3u + LNP_RC + i] <= 16u ? r[3u + LNP_RC + i] : 0u;
    }
    lnp_rctl = ok ? r[1] : 1u;
    lnp_rmode = ok ? r[2] : 0u;
    lnp_play = ok && r[53] >= 1u && r[53] <= 17u ? r[53] : 2u;   /* (PLAY channel 1 by default; a map of before the */
    lnp_multi = ok && (r[54] & 1u);                      /* two channels: CONTROL ANY is SAME, the Show channel the */
    lnp_pedset = ok && r[55] >= 1u && r[55] <= 18u ? r[55] - 1u : lnp_mch ? lnp_mch + 1u : 1u;   /* PEDAL's) */
    lnp_asoff = (uint8_t)(ok && (r[54] & LNP_RMT_NOAS));   /* (2.4, Jim: bit 5, AUTOSAVE OFF; on by default) */
    lng_want = ok && (r[54] & LNP_RMT_LANG) ? 1u : 0u;   /* (2.5: bit 6, the loaded language; none loaded: English) */
    lnp_lang_upd();
    lnp_mpc_off = !(ok && (r[54] & 2u));                 /* (PC: bit 1 of 54, OFF by default; rsv[2] bit 7 is AMBER's) */
#if BOARD_SMK37
    lnp_ctl_want = (uint8_t)(ok && (r[54] & 4u));        /* (2.0: bit 2, the SMK-37 as a controller; lnp_ctl.c) */
    lnp_ctl_abs = (uint8_t)(ok && (r[54] & LNP_RMT_CABS));   /* (2.4: bit 4, its knobs absolute, a DAW's) */
#endif
    lnp_rmt_sync();
}
UI_SMALL static void lnp_rmt_put(uint8_t *r)
{
    uint32_t i;
    memset(r, 0, sizeof((lnp_setobj_t *)0)->rmt);
    r[0] = LNP_RMT_OK, r[1] = lnp_rctl, r[2] = lnp_rmode;
    r[53] = lnp_play, r[54] = (uint8_t)(lnp_multi | !lnp_mpc_off << 1 | LNP_CTL_WANT << 2 | (LNP_CTL_ABS ? LNP_RMT_CABS : 0u) |
                                 (lnp_asoff ? LNP_RMT_NOAS : 0u) | (lng_want ? LNP_RMT_LANG : 0u)),
    r[55] = (uint8_t)(lnp_pedset + 1u);                  /* (0 in 53, 55: a map of before) */
    for (i = 0; i < LNP_RC; i++)
        r[3u + i] = lnp_rc[i], r[3u + LNP_RC + i] = lnp_rch[i];
}
_Static_assert(3u + 2u * LNP_RC <= 53u && sizeof(((lnp_setobj_t *)0)->rmt) == 56u, "the remote's map: rmt[], 53..55 the channels");

UI_SMALL static void lnp_rmt_code(char *b, uint32_t c, uint32_t ch)   /* "C116", "N36/10", "--" */
{
    if (c == LNP_PED_OFF || c == 128u) {
        str_cpy(b, "--", 3);
        return;
    }
    str_cpy(b, c < 128u ? "C" : "N", 2);
    fmt_int(b + 1, (int32_t)(c & 0x7Fu));
    if (ch)
        str_cpy(b + str_len(b), "/", 2), fmt_int(b + str_len(b), (int32_t)ch);
}
/* LEARN's checks (D3, D7): what the standard reserves never, what plays music only when SAVE says so again; a code
 * another control or the pedal map has: not */
UI_SMALL static uint32_t lnp_rmt_std(uint32_t c)         /* 0 free, 1 a standard CC or a note that plays, 2 never */
{
    if (c == 0u || c == 32u || c == 64u || (c >= 120u && c < 128u))
        return 2;
    if (c >= 128u)
        return 1;
    return c < 32u ? !(c == 3u || c == 9u || c == 14u || c == 15u || (c >= 20u && c <= 31u)) :
                     (c >= 33u && c <= 79u) || c == 84u || (c >= 91u && c <= 101u);
}
/* a code taken (the CODE knob skips it, QA C10-1): by another remote control on the same channel, or the pedal map's
 * on the PEDAL channel when it is the same; the pedal's: another action's, or a remote control's on its channel */
static uint32_t lnp_rc_ch(uint32_t i) { return lnp_rch[i] ? lnp_rch[i] : lnp_cch; }
/* (2.5, QA B-2) PART- / PART+ hidden (the parts off) keep their CC 22 / 23, stepping the banks, but no one sees them to
 * free it: their code can be given to another action or, on the PEDAL channel, a remote control, which has it then */
UI_SMALL static int lnp_pa_yield(uint32_t a)
{
    uint32_t i;
    if (!LNP_PA_HID(a))
        return 0;
    for (i = 0; i < LNP_PA; i++)
        if (!LNP_PA_HID(i) && lnp_ped[i] == lnp_ped[a])
            return 1;
    for (i = 0; i < LNP_RC; i++)
        if (lnp_rc[i] == lnp_ped[a] && lnp_rc_ch(i) == lnp_mch)
            return 1;
    return 0;
}
UI_SMALL static int lnp_rc_busy(uint32_t c)
{
    uint32_t i, ch = lnp_rc_ch(lnp_rsel);
    if (lnp_rmt_std(c) == 2u)
        return 1;                                        /* (reserved: LEARN refuses them too) */
    for (i = 0; i < LNP_RC; i++)
        if (i != lnp_rsel && lnp_rc[i] == c && lnp_rc_ch(i) == ch)
            return 1;
    for (i = 0; i < LNP_PA; i++)
        if (lnp_ped[i] == c && lnp_mch == ch && !LNP_PA_HID(i))
            return 1;
    return 0;
}
UI_SMALL static int lnp_ped_busy(uint32_t c)
{
    uint32_t i;
    for (i = 0; i < LNP_PA; i++)
        if (i != lnp_pact && lnp_ped[i] == c && !LNP_PA_HID(i))
            return 1;
    for (i = 0; i < LNP_RC; i++)
        if (lnp_rc[i] == c && lnp_rc_ch(i) == lnp_mch)
            return 1;
    return 0;
}
UI_SMALL static void lnp_rmt_take(uint32_t e, int sure)  /* LEARN: e = 0x8000 | ch << 8 | code */
{
    uint32_t c = e & 0xFFu, ch = ((e >> 8) & 15u) + 1u, i;
    char b[24];
    for (i = 0; i < LNP_RC; i++)
        if (i != lnp_rsel && lnp_rc[i] == c && (!lnp_rch[i] || lnp_rch[i] == ch)) {
            str_cpy(b, "USED BY ", sizeof b);
            str_cpy(b + 8, LNP_RCN[i], sizeof b - 8);
            ui_message(b);
            return;
        }
    for (i = 0; i < LNP_PA; i++)
        if (lnp_mch == ch && lnp_ped[i] == c && !LNP_PA_HID(i)) {   /* (QA C10-2: which pedal action) */
            str_cpy(b, "USED BY PEDAL ", sizeof b);
            str_cpy(b + 14, LNP_PAN[i], sizeof b - 14);
            ui_message(b);
            return;
        }
    if (lnp_rmt_std(c) == 2u) {
        ui_message("RESERVED: NOT ALLOWED");
        return;
    }
    if (lnp_rmt_std(c) && !sure) {
        lnp_rpend = (uint16_t)e;
        lnp_rmt_code(b, c, ch);
        str_cpy(b + str_len(b), c < 128u ? " STANDARD:SAVE" : " PLAYS:SAVE", 15);
        ui_message(b);
        return;
    }
    lnp_rc[lnp_rsel] = (uint8_t)c;
    lnp_rch[lnp_rsel] = (uint8_t)(ch == lnp_cch ? 0u : ch);   /* (on CONTROL's channel: SAME, it follows CONTROL) */
    lnp_rpend = 0;
    lnp_rmt_sync();
    lnp_set_touch();
    ui_message("LEARNED");
}
/* (2.0, QA MIDI M7) the pedal's LEARN (lnp_midi_poll), the remote's rules: what the standard reserves never (CC 0, 32,
 * 64 the sustain, 120..127), a remote control's code on the PEDAL channel not, a standard CC (1, 7, 11..) or a note
 * the keys play (PEDAL on PLAY's channel) only when SAVE says so again; c a pedal code (CC, 0x81.. NOTE) */
UI_SMALL static void lnp_ped_take(uint32_t c, int sure)
{
    uint32_t a, sd = lnp_rmt_std(c);
    char b[24];
    for (a = 0; a < LNP_RC; a++)
        if (lnp_rc[a] == c && lnp_rc_ch(a) == lnp_mch) {
            str_cpy(b, "USED BY ", sizeof b);
            str_cpy(b + 8, LNP_RCN[a], sizeof b - 8);
            ui_message(b);
            return;
        }
    if (sd == 2u) {
        ui_message("RESERVED: NOT ALLOWED");
        return;
    }
    if (c >= 128u && lnp_mch != lnp_pch)
        sd = 0;                                          /* (a note not on PLAY's channel plays nothing) */
    if (sd && !sure) {
        lnp_ppend = (uint16_t)(0x100u | c);
        lnp_plearn = 0;
        lnp_rmt_code(b, c, 0);
        str_cpy(b + str_len(b), c < 128u ? " STANDARD:SAVE" : " PLAYS:SAVE", 15);
        ui_message(b);
        return;
    }
    for (a = 0; a < LNP_PA; a++)
        if (lnp_ped[a] == c)
            lnp_ped[a] = LNP_PED_OFF;                    /* (one action a pedal: the one it had is let go) */
    lnp_ped[lnp_pact] = (uint8_t)c;
    lnp_plearn = 0, lnp_ppend = 0;
    lnp_ped_sync();
    lnp_set_touch();
    ui_message("LEARNED");
    ui.force = 1;
}

/* the main loop's tick (lnp_poll): the direct values, a button that never let go,
 * LEARN */
UI_SMALL static void lnp_rmt_poll(void)
{
    uint32_t i;
    lnp_rmt_sync();                                      /* (the channels may have changed: GLO > MIDI, SHOW CH) */
    for (i = 0; i < 4u; i++) {
        uint32_t v = lnp_rdv[i];
        char b[24];
        const char *u = "%";
        if (!(v & 0x80u))
            continue;
        fm1_irq_off();                                   /* taken only if still the same: one the ISR wrote just now */
        if (lnp_rdv[i] == v)                             /* stays for the next tick */
            lnp_rdv[i] = 0;
        fm1_irq_on();
        v &= 127u;
        if (i == 0u) {
            song.g[G_FILT] = (int16_t)((int32_t)v - 64);
            str_cpy(b, "FILTER ", sizeof b);
            param_format(&GP[G_FILT], song.g[G_FILT], b + 7, &u);
        } else if (i == 1u) {
            fx_space = (uint8_t)v;
            str_cpy(b, "SPACE ", sizeof b), fmt_int(b + 6, (int32_t)v * 100 / 127);
        } else if (i == 2u) {
            song.g[G_DUST] = (int16_t)v;
            str_cpy(b, "DUST ", sizeof b), fmt_int(b + 5, (int32_t)v * 100 / 127);
        } else {
            uint32_t f = v * PUNCH_NFX / 128u;
            u = "";
            if (f != lnp_pfx) {
                lnp_pfx = (uint8_t)f;
                if (!lnp_show) {                         /* (2.5, QA Web S-7: Show's, not kept: lnp_show_exit) */
                    lnp_set.rsv[2] = (uint8_t)((lnp_set.rsv[2] & 0x83u) | f << 2);
                    lnp_set_touch();
                }
                if (lnp_pon)
                    punch.req = (int8_t)lnp_pfx;
            }
            str_cpy(b, "PUNCH ", sizeof b), str_cpy(b + 6, PUNCH_NAME[lnp_pfx], sizeof b - 6);
        }
        str_cpy(b + str_len(b), u, 3);
        ui_message(b);
        ui.force = 1;
    }
    for (i = 0; i < 14u; i++)                            /* (R1: a let-go that never came, a cable pulled, a toggle */
        if (lnp_show && (i == B_FX || i == B_SCL))       /* button: up after 5 s. In Show FX / SEL, PUNCH / DROP, */
            lnp_rbt[i] = fm1_ms | 1u;                    /* held as long as wanted (Jim 2026-12-06); their 5 s count
                                                         * from Show left */
        else if (((remote_lbl >> i) & 1u) && !((remote_up >> i) & 1u) && fm1_ms - lnp_rbt[i] > 5000u)
            remote_cc(i, 0);
    {   /* USB gone (a cable pulled, a computer asleep): what its pedal map or remote held is let go, no let-go will come
         * (App Developer, 2026-12-06). What TRS holds stays held: TRS has no such sign (Auditor P2) */
        static uint8_t up;
        static uint32_t rs;
        if (up && (!usb.config || usb.resets != rs)) {
            for (i = 0; i < 14u; i++)
                if (((remote_lbl >> i) & 1u) && !((remote_up >> i) & 1u) && !((lnp_rtrs >> i) & 1u))
                    remote_cc(i, 0);
            if ((lnp_ped_hi & ~lnp_ped_trs) >> LNP_PA_DROP & 1u)
                lnp_drop_hold(0);
            if ((lnp_ped_hi & ~lnp_ped_trs) >> LNP_PA_PUNCH & 1u)
                lnp_punch_hold(0);
            lnp_ped_hi &= lnp_ped_trs;
        }
        up = (uint8_t)(usb.config != 0), rs = usb.resets;
    }
    if (lnp_rlrn & 0x8000u) {
        uint32_t e = lnp_rlrn;
        lnp_rlrn = 0;
        lnp_rmt_take(e, 0);
        ui.force = 1;
    }
    if (lnp_rlrn && (ui.home || lnp_stage || ui.menu || cur_page()->graph != GR_LRMT))
        lnp_rlrn = 0;                                    /* (LEARN only on its page) */
    if (lnp_rpend && cur_page()->graph != GR_LRMT)
        lnp_rpend = 0;
}

/* GLO > REMOTE: CTRL (the control), TYPE, NUM, LEARN (SAVE). GLO > REMOTE 2: CONTROL's channel, the knobs' mode, the
 * picked control's channel, the factory map (SAVE twice) */
UI_SMALL static void lnp_graph_rmt(void)
{
    uint32_t i, top = lnp_rsel >= 7u ? lnp_rsel - 6u : 0u;
    if (!lnp_cch) {                                      /* (REMOTE OFF: lnp_glo_help) */
        lnp_glo_draw(GR_LRMT);
        return;
    }
    for (i = top; i < top + 7u && i < LNP_RC; i++) {     /* (the lists' rule, Jim 2026-12-05: the picked row a bar, */
        char b[16];                                      /* black on amber; the code, its own channel if any) */
        int32_t y = 4 + (int32_t)(i - top) * 17;
        int sel = i == lnp_rsel;
        if (sel)
            lnp_rrect(0, y - 1, 240, 17, C_AMB);
        cv_text(14, y, &FONT_S, LNP_RCN[i], sel ? C_BLACK : C_HI);
        lnp_rmt_code(b, lnp_rc[i], 0);
        cv_text(100, y, &FONT_S, b, sel ? C_BLACK : lnp_rc[i] == LNP_PED_OFF ? C_DIM : C_HI);
        if (lnp_rch[i] && lnp_rc[i] != LNP_PED_OFF) {
            str_cpy(b, "CH ", sizeof b);
            fmt_int(b + 3, lnp_rch[i]);
            cv_text(170, y, &FONT_S, b, sel ? C_BLACK : C_GRAY);
        }
    }
}
UI_SMALL static void lnp_cols_rmt(uint32_t g)            /* GLO > REMOTE MAP: CTRL, CODE, CH, LEARN / INIT */
{
    char val[16];
    uint32_t m = lnp_rc[lnp_rsel];
    (void)g;
    fmt_int(val, (int32_t)lnp_rsel + 1);                 /* (k/25: where in the list, as LIBRARY's No.; PEDAL MAP's */
    str_cpy(val + str_len(val), "/25", 4);               /* 13, all shown: the action's name) */
    draw_column(0, "CTRL", val, "", VAL(0u), -1, ICON_AUTO);
    lnp_code_lbl(val, m);
    draw_column(1, "CODE", val, "", VAL(1u), -1, ICON_AUTO);
    if (lnp_rch[lnp_rsel])
        fmt_int(val, lnp_rch[lnp_rsel]);
    draw_column(2, "CH", lnp_rch[lnp_rsel] ? val : "SAME", "", m == LNP_PED_OFF ? C_DIM : VAL(2u), -1, ICON_AUTO);
    lnp_act_cols(3);
}
UI_SMALL static void lnp_knob_rmt(uint32_t g, uint32_t slot, int32_t steps)
{
    (void)g;
    if (slot == 0u) {
        lnp_rsel = (uint8_t)clamp((int32_t)lnp_rsel + steps, 0, LNP_RC - 1);
        if (lnp_rlrn)
            ui_message("LEARN OFF");                     /* (2.3, as PEDAL MAP's: "MOVE OR PRESS IT" not left over) */
        lnp_rlrn = 0, lnp_rpend = 0;
        return;
    }
    if (slot == 2u && lnp_act_run) {                     /* INIT (SAVE twice): the factory map; the channels kept */
        if (lnp_armed(0xD9u, "FACTORY MAP")) {
            uint8_t p = lnp_play, d = lnp_pedset, mu = lnp_multi, c = lnp_rctl, md = lnp_rmode, pc = lnp_mpc_off, lg = lng_want;
            lnp_rmt_get(0);
            lnp_play = p, lnp_pedset = d, lnp_multi = mu, lnp_rctl = c, lnp_rmode = md, lnp_mpc_off = pc;
            lng_want = lg, lnp_lang_upd();
            lnp_rmt_sync();
            lnp_set_touch();
            ui_message("FACTORY MAP");
        }
        return;
    }
    if (slot == 3u) {                                    /* LEARN (SAVE): on; again: off. A standard one waiting: taken */
        if (lnp_act_run && lnp_rpend) {
            lnp_rmt_take(lnp_rpend, 1);
            return;
        }
        lnp_rlrn = (uint16_t)(lnp_act_run ? !lnp_rlrn && lnp_cch : steps > 0 && lnp_cch);
        {
            char m[28];                                  /* (2.3: "GLO k/n" by the table, lnp_glo_ref) */
            lnp_glo_ref(m, sizeof m, "CTRL CH OFF: ", GR_LMCH, "");
            ui_message(!lnp_cch ? m : lnp_rlrn ? "MOVE OR PRESS IT" : "LEARN OFF");
        }
        return;
    }
    if (slot == 1u)                                      /* CODE: OFF, C0..C127, N1..N127 (LEARN the way in) */
        lnp_rc[lnp_rsel] = (uint8_t)lnp_code_walk(lnp_rc[lnp_rsel], accel(EN_K1 + 1u, steps, 255), lnp_rc_busy);
    else if (slot == 2u)                                 /* CH: SAME (CONTROL's) or its own */
        lnp_rch[lnp_rsel] = (uint8_t)clamp((int32_t)lnp_rch[lnp_rsel] + steps, 0, 16);
    else
        return;
    lnp_rmt_sync();
    lnp_set_touch();
}

/* GLO > MIDI CHANNELS (3/8, Jim 2026-12-05): PLAY, CTRL, PEDAL, MULTI; what each comes to */
static const char *const LNP_CHN[3] = {"KEYS", "PADS KNOBS", "PEDALS"};
UI_SMALL static void lnp_ch_lbl(char *b, uint32_t c)     /* "CH 5", "OFF" */
{
    if (!c) {
        str_cpy(b, "OFF", 4);
        return;
    }
    str_cpy(b, "CH ", 4);
    fmt_int(b + 3, (int32_t)c);
}
#if LNP_MLAST
/* (2.0, coordinator, QA MIDI 7) the last message in and what it came to, by the maps as they are now: "C21/1 > BANK+",
 * "N36/10 > DRUMS", "C74/1 > PRESET", "C21/5 > IGNORED"; none yet: "--" */
UI_SMALL static void lnp_min_what(char *b)
{
    uint32_t m = lnp_min, s = (m >> 24) & 15u, ch = ((m >> 16) & 15u) + 1u, d1 = (m >> 8) & 0x7Fu, code, i;
    const char *w = "IGNORED";
    if (!(m >> 31)) {
        str_cpy(b, "--", 3);
        return;
    }
    code = s == 9u ? 128u + d1 : s == 11u ? d1 : 0x200u;
    if (code < 256u) {
        lnp_rmt_code(b, code, ch);
    } else {
        str_cpy(b, s == 12u ? "PC" : s == 14u ? "BEND" : "AT", 5);
        if (s == 12u)
            fmt_int(b + 2, (int32_t)d1 + 1);
        str_cpy(b + str_len(b), "/", 2), fmt_int(b + str_len(b), (int32_t)ch);
    }
    for (i = 0; ch == lnp_mch && code < 256u && i < LNP_PA; i++)
        if (lnp_ped[i] == code && !lnp_pa_yield(i))
            w = LNP_PAN[LNP_PA_HID(i) ? i - 2u : i];     /* (2.4: a hidden PART- / PART+ steps the banks: said so) */
    if (ch == lnp_mch && s == 12u && !lnp_mpc_off)
        w = "BANK";
    for (i = 0; w[0] == 'I' && code < 256u && i < LNP_RC; i++)
        if (lnp_rc[i] == code && lnp_rc_ch(i) == ch)
            w = LNP_RCN[i];
    if (w[0] == 'I') {
        if (ch == lnp_pch && s != 12u)                   /* (QA QW-V20-M3: a PC with PC off does nothing: IGNORED) */
            w = s == 9u ? "KEYS" : "PRESET";
        else if (s == 9u && song.g[G_DRCH] && ch == (uint32_t)song.g[G_DRCH])
            w = "DRUMS";
        else if (lnp_multi && midi_own(ch - 1u))
            w = "PLAYER";
    }
    str_cpy(b + str_len(b), " > ", 4);
    str_cpy(b + str_len(b), w, 9);
}
#endif
UI_SMALL static void lnp_graph_mch(void)
{
    char b[12];
    uint32_t i, e[3] = {lnp_pch, lnp_cch, lnp_mch};
    for (i = 0; i < 3u; i++) {
        cv_text(14, 4 + (int32_t)i * 17, &FONT_S, LNP_CHN[i], e[i] ? C_HI : C_DIM);
        lnp_ch_lbl(b, e[i]);
        cv_text(130, 4 + (int32_t)i * 17, &FONT_S, b, e[i] ? C_HI : C_DIM);
    }
    lnp_glo_draw(GR_LMCH);                               /* (what PLAY, MULTI come to: lnp_glo_help) */
#if LNP_MLAST
    {
        char w[32];                                      /* (the longest fills 28: Auditor, a margin) */
        str_cpy(w, "LAST IN: ", sizeof w);
        lnp_min_what(w + 9);
        cv_text(14, 98, &FONT_S, w, C_GRAY);
    }
#endif
}
UI_SMALL static void lnp_cols_mch(void)
{
    char v[3][8];
    uint8_t s[3] = {lnp_play >= 2u ? (uint8_t)(lnp_play - 1u) : 0u, lnp_rctl, lnp_pedset};
    static const char *const L[3] = {"PLAY", "CTRL", "PEDAL"};
    uint32_t i;
    for (i = 0; i < 3u; i++) {
        if (i && s[i] == 1u)
            str_cpy(v[i], "SAME", 8);
        else if (!s[i])
            str_cpy(v[i], "OFF", 8);
        else
            fmt_int(v[i], (int32_t)s[i] - (i ? 1 : 0));
        draw_column(i, L[i], v[i], "", VAL(i), -1, ICON_AUTO);
    }
    draw_column(3, "MULTI", lnp_multi ? "ON" : "OFF", "", VAL(3u), -1, ICON_AUTO);
}
UI_SMALL static void lnp_knob_mch(uint32_t slot, int32_t steps)
{
    if (slot == 0u)
        lnp_play = (uint8_t)clamp((int32_t)lnp_play + steps, 1, 17);
    else if (slot == 1u)
        lnp_rctl = (uint8_t)clamp((int32_t)lnp_rctl + steps, 0, 17);
    else if (slot == 2u)
        lnp_pedset = (uint8_t)clamp((int32_t)lnp_pedset + steps, 0, 17);
    else
        lnp_multi = steps > 0;
    lnp_plearn = 0, lnp_rlrn = 0;
    lnp_rmt_sync();
    lnp_ped_sync();
    lnp_set_touch();
}
/* GLO > TRACK CH MULTI (5/8): each track's channel, in with MULTI, out always; never PLAY's, CTRL's, PEDAL's. (2.0
 * "sounds", coordinator 2026-12-17: no T1-T3 shown; the tracks are the 3 players of the song's sounds, P1-P3 here
 * only, said by a line: "PLAYER CH") */
static const char *const LNP_TCH_L[4] = {"P1", "P2", "P3", "DR"};
UI_SMALL static void lnp_graph_tch(void)
{
    lnp_glo_draw(GR_LTCH);                               /* (MULTI, MIDI OUT, a track on a taken channel: lnp_glo_help) */
}
UI_SMALL static void lnp_cols_tch(void)
{
    uint32_t i;
    for (i = 0; i < 4u; i++) {
        int32_t c = song.g[i < 3u ? G_CH1 + i : G_DRCH];
        char v[8];
        if (c)
            fmt_int(v, c);
        draw_column(i, LNP_TCH_L[i], c ? v : "OFF", "", c && LNP_CH_FREE((uint32_t)c - 1u) ? C_DIM : VAL(i), -1, ICON_AUTO);
    }
}
UI_SMALL static void lnp_knob_tch(uint32_t slot, int32_t steps)   /* (a setting of the unit: SLOOP's autosave) */
{
    uint32_t gi = slot < 3u ? G_CH1 + slot : G_DRCH;
    int32_t c = song.g[gi], d = steps > 0 ? 1 : -1, n = steps < 0 ? -steps : steps;
    while (n--) {
        int32_t k = c + d;
        while (k >= 1 && k <= 16 && LNP_CH_FREE((uint32_t)k - 1u) && k != GP[gi].def)   /* (PLAY's, CTRL's, PEDAL's:
                                                         * skipped; but the track's factory one, T1's 1 under PLAY's
                                                         * 1: back to how it came, Jim J5) */
            k += d;
        if (k < 0 || k > 16)
            break;
        c = k;
    }
    song.g[gi] = (int16_t)c;
}

/* (2.0, Jim 2026-12-16: the VIBE's GLO, a phrase by each knob, the same words on every board) GLO's help lines, as the
 * FM-1 has drawn them since 1.1: the text, where (x, y), pal[] tone (1 DIM, 2 GRAY, 4 HI; 0x80: the SMK-37's button
 * names, lnp_bw), the knob it speaks of (0xFF: the page). A NULL text: said by the state, below.
 * LNP_GH_ALL (a port's, UX Expert 2026-12-16): a phrase for the knobs the FM-1 has none for, x 0 (not drawn there,
 * no room in 240 x 240), at the end of their page; GR_NONE then is GLO's first page (CLICK, TUNE, SYNC, CLOCK) */
#ifndef LNP_GH_ALL
#define LNP_GH_ALL 0
#endif
typedef struct {
    const char *s;
    uint8_t x, y, tone, knob;
} lnp_ghl_t;
#define LNP_GH_BW 0x80u
static const lnp_ghl_t LNP_GH_PLAY[] = {{"QUANT: A BANK ASKED FOR", 14, 4, 4, 0},   /* (2.0.1, Web Dev: no parts since 1.1) */
                                        {"COMES ON THE BAR", 14, 22, 4, 0},          /* (2.0.1, QA P201-H-02) */
                                        {"COUNT IN: A BAR OF CLICKS", 14, 44, 2, 1},
                                        {"BEFORE PLAY", 14, 62, 2, 1},
#if LNP_LOAD
                                        {"NOTES: FEWER, STEADIER", 14, 84, 2, 2},   /* (2.7; under it, how many) */
#endif
#if LNP_GH_ALL
                                        {"DUCK: KICK DIPS THE SYNTHS", 0, 0, 2, 3},
#endif
};
static const lnp_ghl_t LNP_GH_VEL[] = {{"PLAYED", 148, 24, 2, 0xFF},   /* (2.1, QA M21-19: x 148, was 152: 11 letters */
                                       {"-> GIVEN", 148, 38, 2, 0xFF},   /* end at 236, not on the screen's edge) */
#if BOARD_SMK37
                                       {"KEYS, PADS", 148, 60, 1, 0xFF},
                                       {"AND MIDI IN", 148, 74, 1, 0xFF},
#else
                                       {"MIDI IN", 148, 60, 1, 0xFF},
                                       {"(KEYS: 100)", 148, 74, 1, 0xFF},
#endif
#if LNP_GH_ALL
                                       {"CURVE: SOFT, HARD, S, FIXED", 0, 0, 2, 0},
                                       {"MIN: THE SOFTEST NOTE GIVEN", 0, 0, 2, 1},
                                       {"MAX: THE HARDEST NOTE GIVEN", 0, 0, 2, 2},
                                       {"ENGINE: EACH HAS ITS CURVE", 0, 0, 2, 3},
#endif
};
static const lnp_ghl_t LNP_GH_MCH[] = {{"KEYS PLAY THE PRESET IN USE", 14, 62, 2, 0}, {0, 14, 80, 1, 3},
#if LNP_GH_ALL
                                       {"CTRL: REMOTE KNOBS, BUTTONS", 0, 0, 2, 1},
                                       {"PEDAL: FOOT SWITCHES AND PC", 0, 0, 2, 2},
#endif
};
#if LNP_GH_ALL
static const lnp_ghl_t LNP_GH_GLOBAL[] = {{"CLICK: METRONOME", 0, 0, 2, 0},
                                          {"TUNE: WHOLE UNIT, IN CENTS", 0, 0, 2, 1},
                                          {"SYNC: INTERNAL OR MIDI CLOCK", 0, 0, 2, 2},
                                          {"CLOCK: SENDS THE MIDI CLOCK", 0, 0, 2, 3}};   /* (no USB, TRS named:
                                                                                     * the VIBE's MIDI is its host's) */
#endif
static const lnp_ghl_t LNP_GH_MIDI[] = {{"PC n ON PEDAL CH: BANK n+1", 14, 4, 4, 0},   /* (DIM: PC off, or no PEDAL CH) */
                                        {"OUT: THE KEYS, OR SEQ TOO", 14, 22, 4, 1},
                                        {"BEND: PITCH BEND RANGE", 14, 40, 4, 2},
                                        {"DRMAP: THE DRUMS' NOTES", 14, 58, 4, 3}};
static const lnp_ghl_t LNP_GH_TCH[] = {{0, 14, 4, 4, 0xFF}, {0, 14, 22, 2, 0xFF},
                                       {"P1-P3: THE 3 PRESET PLAYERS", 14, 44, 2, 0xFF},   /* (2.0, no T1-T3) */
                                       {"MIDI OUT: EACH PLAYER'S CH", 14, 62, 2, 0xFF}, {0, 14, 84, 1, 0xFF}};
static const lnp_ghl_t LNP_GH_PED[] = {{"PEDAL CH OFF", 14, 22, 1, 0xFF}, {0, 14, 40, 1, 0xFF}};   /* (2.3: "SET IT IN
                                                          * GLO k/n", lnp_glo_ref) */
static const lnp_ghl_t LNP_GH_RMT[] = {{"REMOTE OFF", 14, 22, 1, 0xFF},
                                       {0, 14, 40, 1, 0xFF}};   /* (2.3: "CTRL CHANNEL: GLO k/n") */
static const lnp_ghl_t LNP_GH_INFO[] = {{"CREATED BY JIMMHY ARAYA", 14, 36, 4, 0xFF},   /* (the credits, Jim 2.7; then BETA) */
                                        {"FEATURING YEI ENGINES", 14, 49, 4, 0xFF},
                                        {"BY JAIME MEDEL", 14, 62, 4, 0xFF},
                                        {"THANKS TO FELUCCA, SLOOP", 14, 76, 2, 0xFF},
                                        {"AND SNOOP37", 14, 89, 2, 0xFF},
                                        {"BETA: UPDATE MAY WIPE DATA", 14, 102, 4, 0xFF}};
static const lnp_ghl_t LNP_GH_SETUP[] = {{"KNOB 4, SAVE: CALIB, FACTORY", 14, 4, 4 | LNP_GH_BW, 3},
#if BOARD_SMK37
                                         {"CALIB ALL, OR WHEELS ONLY", 14, 26, 2, 3},   /* (2.4, Marketing) */
#else
                                         {"CALIB: TEACH THE CONTROLS", 14, 26, 2, 3},
#endif
                                         {"KNOBS: REMOTE ABS OR REL", 14, 44, 1, 0},   /* (1.4.3, QA E5) */
                                         {"TIPS: STAGE'S HINTS", 14, 62, 1, 2},
                                         {"SAVING: GRID, BPM, NAME", 14, 80, 1, 1},
                                         {"THE REST: HOLD SAVE", 14, 98, 1 | LNP_GH_BW, 1}};   /* (2.6, UX) */   /* (2.4, Jim) */   /* (1.1: VELO its own page; 2.1:
                                                          * no NAMES) */
static const lnp_ghl_t LNP_GH_SET2[] = {{"LIGHTS: THE BUTTONS' LEDS", 14, 4, 2, 0},
                                        {"OUTPUT: STEREO OR MONO", 14, 22, 2, 1},
                                        {"LOWCUT: LESS LOW END", 14, 40, 2, 2},
                                        {"USB: THE MIX OR", 14, 58, 2, 3},
                                        {"EACH PLAYER (FULL)", 14, 76, 2, 3}};
static const lnp_ghl_t LNP_GH_USB[] = {{"RATE THE COMPUTER RECORDS", 14, 4, 2, 0},   /* (2.7) */
                                       {"44.1: AS IT IS PLAYED", 14, 22, 2, 0},
                                       {"48: LOADS THE UNIT MORE", 14, 40, 2, 0},
                                       {"AUTO: THE COMPUTER PICKS", 14, 58, 2, 0},
                                       {"NEW RATE: TURN OFF AND ON", 14, 76, 1, 0}};
#define LNP_GH_N(t) (uint32_t)(sizeof(t) / sizeof((t)[0]))
UI_SMALL static uint32_t lnp_tch_taken(void)            /* the first track on PLAY's, CTRL's or PEDAL's channel (4: none) */
{
    uint32_t i, x = 4u;
    for (i = 4u; i--;)
        if (song.g[i < 3u ? G_CH1 + i : G_DRCH] && LNP_CH_FREE((uint32_t)song.g[i < 3u ? G_CH1 + i : G_DRCH] - 1u))
            x = i;
    return x;
}
UI_SMALL static const char *lnp_glo_help(uint32_t g, uint32_t k, lnp_gh_t *m)
{
    static char b[28];
    const lnp_ghl_t *t;
    const char *s;
    uint32_t n, tone;
    switch (g) {
#if LNP_GH_ALL
    case GR_NONE: t = LNP_GH_GLOBAL, n = LNP_GH_N(LNP_GH_GLOBAL); break;
#endif
    case GR_LPLAY: t = LNP_GH_PLAY, n = LNP_GH_N(LNP_GH_PLAY); break;
    case GR_LVEL: t = LNP_GH_VEL, n = LNP_GH_N(LNP_GH_VEL); break;
    case GR_LMCH: t = LNP_GH_MCH, n = LNP_GH_N(LNP_GH_MCH); break;
    case GR_LMIDI: t = LNP_GH_MIDI, n = LNP_GH_N(LNP_GH_MIDI); break;
    case GR_LTCH: t = LNP_GH_TCH, n = LNP_GH_N(LNP_GH_TCH) - (lnp_tch_taken() > 3u); break;
    case GR_LPED: t = LNP_GH_PED, n = lnp_mch ? 0u : LNP_GH_N(LNP_GH_PED); break;   /* (its list when on) */
    case GR_LRMT: t = LNP_GH_RMT, n = lnp_cch ? 0u : LNP_GH_N(LNP_GH_RMT); break;
    case GR_LINFO: t = LNP_GH_INFO, n = LNP_GH_N(LNP_GH_INFO); break;
    case GR_LSETUP: t = LNP_GH_SETUP, n = LNP_GH_N(LNP_GH_SETUP); break;
    case GR_LSET2: t = LNP_GH_SET2, n = LNP_GH_N(LNP_GH_SET2); break;
    case GR_LUSB: t = LNP_GH_USB, n = LNP_GH_N(LNP_GH_USB); break;
    default: return 0;
    }
    if (k >= n)
        return 0;
    t += k, s = t->s, tone = t->tone;
    if (g == GR_LPLAY)                                   /* (2.7, UX) the knob turned last: its lines lit */
        tone = t->knob == lnp_play_k ? 4u : 2u;
    if (g == GR_LMIDI && !k && (lnp_mpc_off || !lnp_mch))
        tone = 1u;
    if (g == GR_LMCH && k == 1u && !t->s) {
        s = lnp_multi ? (lnp_glo_ref(b, sizeof b, "MULTI: PLAYER CH, ", GR_LTCH, ""), b) : "ALL OTHER CHANNELS: IGNORED";
        if (!lnp_multi && song.g[G_DRCH] > 0 && !LNP_CH_FREE((uint32_t)song.g[G_DRCH] - 1u)) {   /* (2.0, QA QW-V20-E20:
                                                          * the drums' channel plays them, MULTI */
            str_cpy(b, "CH ", sizeof b);                 /* or not: QA MIDI M5) */
            fmt_int(b + 3, song.g[G_DRCH]);
            str_cpy(b + str_len(b), " DRUMS, OTHERS IGNORED", sizeof b - str_len(b));
            s = b;                                       /* (QA QW-V20-E24: not on PLAY's, CONTROL's or PEDAL's channel,
                                                          * GLO 6's "NO OWN INPUT") */
        }
    }
    if (!s && k == 1u && (g == GR_LPED || g == GR_LRMT))   /* (2.3) where the channel is set, as the table has it now */
        lnp_glo_ref(b, sizeof b, g == GR_LPED ? "SET IT IN " : "CTRL CHANNEL: ", GR_LMCH, ""), s = b;
    if (g == GR_LTCH && k == 0u)
        s = lnp_multi ? "MULTI ON: EACH PLAYER ALSO" : "MULTI OFF: KEYS ON PLAY ONLY";
    if (g == GR_LTCH && k == 1u)
        s = lnp_multi ? "PLAYS FROM ITS CHANNEL" : (lnp_glo_ref(b, sizeof b, "(MULTI: ", GR_LMCH, ")"), b);
    if (g == GR_LTCH && k == 4u) {                       /* (UX Expert: said plainly, not an error; out still on it) */
        uint32_t x = lnp_tch_taken(), c = (uint32_t)song.g[x < 3u ? G_CH1 + x : G_DRCH];
        str_cpy(b, LNP_TCH_L[x], sizeof b);
        str_cpy(b + 2, c == lnp_pch ? " = PLAY CH: NO OWN INPUT" : c == lnp_cch ? " = CTRL CH: NO OWN INPUT" :
                       " = PEDAL CH: NO OWN INPUT", sizeof b - 2u);
        s = b;
    }
    if (tone & LNP_GH_BW)
        s = lnp_bw(s), tone &= ~LNP_GH_BW;
    if (m)
        m->x = t->x, m->y = t->y, m->tone = (uint8_t)tone, m->knob = t->knob;
    return s;
}
UI_SMALL static void lnp_glo_draw(uint32_t g)            /* the FM-1's, the SMK-37's: every line where it has been */
{
    lnp_gh_t m;
    const char *s;
    uint32_t k;
    for (k = 0; (s = lnp_glo_help(g, k, &m)) != 0; k++)
        if (m.x)                                         /* (x 0: a port's only, LNP_GH_ALL) */
            cv_text(m.x, m.y, &FONT_S, s, pal[m.tone]);
}
