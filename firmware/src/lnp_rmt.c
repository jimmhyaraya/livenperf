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
                                            "PAGES", "LEVELS", "ALGO", "FILTER", "SPACE", "DUST", "PUNCH"};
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
}
/* the graph's signature (lnp_pages.c lnp_sig): REMOTE's and MIDI 4's lists redrawn when what they show changes (Jim
 * 2026-12-05: KNOB 1 picked a control and the list stayed) */
UI_SMALL static uint32_t lnp_rmt_sig(void)
{
    uint32_t h = (uint32_t)lnp_rsel * 0x9E37u ^ (uint32_t)lnp_rctl * 0x3F1u ^ (uint32_t)(lnp_rlrn != 0u) * 0x1B3u ^
                 (uint32_t)lnp_mch * 0x7F07u ^ (uint32_t)lnp_play * 65539u ^ (uint32_t)lnp_pedset * 0x2F0001u ^
                 (uint32_t)lnp_multi * 0x5000001u ^ (uint32_t)lnp_mpc_off * 0x777u, i;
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
    lnp_mpc_off = !(ok && (r[54] & 2u));                 /* (PC: bit 1 of 54, OFF by default; rsv[2] bit 7 is AMBER's) */
#if BOARD_SMK37
    lnp_ctl_want = (uint8_t)(ok && (r[54] & 4u));        /* (2.0: bit 2, the SMK-37 as a controller; lnp_ctl.c) */
#endif
    lnp_rmt_sync();
}
UI_SMALL static void lnp_rmt_put(uint8_t *r)
{
    uint32_t i;
    memset(r, 0, sizeof((lnp_setobj_t *)0)->rmt);
    r[0] = LNP_RMT_OK, r[1] = lnp_rctl, r[2] = lnp_rmode;
    r[53] = lnp_play, r[54] = (uint8_t)(lnp_multi | !lnp_mpc_off << 1 | LNP_CTL_WANT << 2), r[55] = (uint8_t)(lnp_pedset + 1u);   /* (0 in 53, 55: a map of before) */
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
UI_SMALL static int lnp_rc_busy(uint32_t c)
{
    uint32_t i, ch = lnp_rc_ch(lnp_rsel);
    if (lnp_rmt_std(c) == 2u)
        return 1;                                        /* (reserved: LEARN refuses them too) */
    for (i = 0; i < LNP_RC; i++)
        if (i != lnp_rsel && lnp_rc[i] == c && lnp_rc_ch(i) == ch)
            return 1;
    for (i = 0; i < LNP_PA; i++)
        if (lnp_ped[i] == c && lnp_mch == ch)
            return 1;
    return 0;
}
UI_SMALL static int lnp_ped_busy(uint32_t c)
{
    uint32_t i;
    for (i = 0; i < LNP_PA; i++)
        if (i != lnp_pact && lnp_ped[i] == c)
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
        if (lnp_mch == ch && lnp_ped[i] == c) {          /* (QA C10-2: which pedal action) */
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
                lnp_set.rsv[2] = (uint8_t)((lnp_set.rsv[2] & 0x83u) | f << 2);
                if (!lnp_show)
                    lnp_set_touch();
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
    if (!lnp_cch) {
        cv_text(14, 22, &FONT_S, "REMOTE OFF", C_DIM);
        cv_text(14, 40, &FONT_S, "CTRL CHANNEL: GLO 3" LNP_GLO_OF, C_DIM);
        return;
    }
    for (i = top; i < top + 7u && i < LNP_RC; i++) {     /* (the lists' rule, Jim 2026-12-05: the picked row a bar, */
        char b[16];                                      /* black on amber; the code, its own channel if any) */
        int32_t y = 4 + (int32_t)(i - top) * 17;
        int sel = i == lnp_rsel;
        if (sel)
            cv_rect(0, y - 1, 240, 17, C_AMB);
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
        lnp_rlrn = 0, lnp_rpend = 0;
        return;
    }
    if (slot == 2u && lnp_act_run) {                     /* INIT (SAVE twice): the factory map; the channels kept */
        if (lnp_armed(0xD9u, "FACTORY MAP")) {
            uint8_t p = lnp_play, d = lnp_pedset, mu = lnp_multi, c = lnp_rctl, md = lnp_rmode, pc = lnp_mpc_off;
            lnp_rmt_get(0);
            lnp_play = p, lnp_pedset = d, lnp_multi = mu, lnp_rctl = c, lnp_rmode = md, lnp_mpc_off = pc;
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
        ui_message(!lnp_cch ? "CTRL CH OFF: GLO 3" LNP_GLO_OF : lnp_rlrn ? "MOVE OR PRESS IT" : "LEARN OFF");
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
UI_SMALL static void lnp_graph_mch(void)
{
    char b[12];
    uint32_t i, e[3] = {lnp_pch, lnp_cch, lnp_mch};
    for (i = 0; i < 3u; i++) {
        cv_text(14, 4 + (int32_t)i * 17, &FONT_S, LNP_CHN[i], e[i] ? C_HI : C_DIM);
        lnp_ch_lbl(b, e[i]);
        cv_text(130, 4 + (int32_t)i * 17, &FONT_S, b, e[i] ? C_HI : C_DIM);
    }
    cv_text(14, 62, &FONT_S, "KEYS PLAY THE TRACK IN USE", C_GRAY);
    cv_text(14, 80, &FONT_S, lnp_multi ? "MULTI: TRACK CH, GLO 5" LNP_GLO_OF : "ALL OTHER CHANNELS: IGNORED", C_DIM);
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
/* GLO > TRACK CH MULTI (5/8): each track's channel, in with MULTI, out always; never PLAY's, CTRL's, PEDAL's */
static const char *const LNP_TCH_L[4] = {"T1", "T2", "T3", "DR"};
UI_SMALL static void lnp_graph_tch(void)
{
    uint32_t i, x = 4u;
    char b[28];
    for (i = 4u; i--;)                                   /* (the first track on PLAY's, CTRL's or PEDAL's channel) */
        if (song.g[i < 3u ? G_CH1 + i : G_DRCH] && LNP_CH_FREE((uint32_t)song.g[i < 3u ? G_CH1 + i : G_DRCH] - 1u))
            x = i;
    cv_text(14, 4, &FONT_S, lnp_multi ? "MULTI ON: EACH TRACK ALSO" : "MULTI OFF: KEYS ON PLAY ONLY", C_HI);
    cv_text(14, 22, &FONT_S, lnp_multi ? "PLAYS FROM ITS CHANNEL" : "(MULTI: GLO 3" LNP_GLO_OF ")", C_GRAY);
    cv_text(14, 44, &FONT_S, "MIDI OUT: EACH TRACK'S CH", C_GRAY);
    if (x < 4u) {                                        /* (UX Expert: said plainly, not an error; out still on it) */
        uint32_t c = (uint32_t)song.g[x < 3u ? G_CH1 + x : G_DRCH];
        str_cpy(b, LNP_TCH_L[x], sizeof b);
        str_cpy(b + 2, c == lnp_pch ? " = PLAY CH: NO OWN INPUT" : c == lnp_cch ? " = CTRL CH: NO OWN INPUT" :
                       " = PEDAL CH: NO OWN INPUT", sizeof b - 2u);
        cv_text(14, 66, &FONT_S, b, C_DIM);
    }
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

