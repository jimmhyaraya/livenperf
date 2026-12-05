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
                                            "SELECT", "PRESETS", "ALGO", "FILTER", "SPACE", "DUST", "PUNCH"};
static const uint8_t LNP_RDEF[LNP_RC - 14u] = {116, 117, 118, 119, 86, 87, 88, 3, 9, 14, 15};
static uint8_t lnp_rsel, lnp_rask;                       /* GLO > REMOTE: the control picked; LEARN waits for SAVE */
static uint16_t lnp_rpend;                               /* (what LEARN took, to be confirmed: 0x8000 | ch << 8 | code) */

UI_SMALL static void lnp_rmt_sync(void)                  /* the codes in use (the ISR's look-up), the channels shared */
{
    uint32_t m[8] = {0}, i, c, sh;
    for (i = 0; i < LNP_RC; i++)
        if ((c = lnp_rc[i]) != LNP_PED_OFF && c != 128u)
            m[c >> 5] |= 1u << (c & 31u);
    sh = lnp_rctl == 1u || lnp_rctl == lnp_mch + 1u || !song.g[G_CHOTH] || song.g[G_DRCH] == lnp_mch;
    for (i = 0; i < 3u; i++)
        sh |= song.g[G_CH1 + i] == lnp_mch;
    fm1_irq_off();
    for (i = 0; i < 8u; i++)
        lnp_rmap[i] = lnp_rctl ? m[i] : 0u;
    lnp_rshare = (uint8_t)sh;
    lnp_ron = (uint8_t)(lnp_rctl != 0u);
    fm1_irq_on();
}
/* the graph's signature (lnp_pages.c lnp_sig): REMOTE's and MIDI 4's lists redrawn when what they show changes (Jim
 * 2026-12-05: KNOB 1 picked a control and the list stayed) */
UI_SMALL static uint32_t lnp_rmt_sig(void)
{
    uint32_t h = (uint32_t)lnp_rsel * 0x9E37u ^ (uint32_t)lnp_rctl * 0x3F1u ^ (uint32_t)(lnp_rlrn != 0u) * 0x1B3u ^
                 (uint32_t)lnp_mch * 0x7F07u, i;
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
    lnp_rmt_sync();
}
UI_SMALL static void lnp_rmt_put(uint8_t *r)
{
    uint32_t i;
    memset(r, 0, sizeof((lnp_setobj_t *)0)->rmt);
    r[0] = LNP_RMT_OK, r[1] = lnp_rctl, r[2] = lnp_rmode;
    for (i = 0; i < LNP_RC; i++)
        r[3u + i] = lnp_rc[i], r[3u + LNP_RC + i] = lnp_rch[i];
}
_Static_assert(3u + 2u * LNP_RC <= sizeof(((lnp_setobj_t *)0)->rmt), "the remote's map: the setlist object's rmt[]");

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
    if (lnp_mch == ch && ((lnp_pmap[c >> 5] >> (c & 31u)) & 1u)) {
        ui_message("USED BY THE PEDALS");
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
    lnp_rch[lnp_rsel] = (uint8_t)ch;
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
        if (((remote_lbl >> i) & 1u) && !((remote_up >> i) & 1u) && fm1_ms - lnp_rbt[i] > 5000u)   /* button: up */
            remote_cc(i, 0);                             /* after 5 s) */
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
    if (!lnp_rctl) {
        cv_text(14, 22, &FONT_S, "REMOTE OFF", C_DIM);
        cv_text(14, 40, &FONT_S, "CONTROL CH IN REMOTE 2", C_DIM);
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
UI_SMALL static void lnp_cols_rmt(uint32_t g)
{
    char val[16];
    uint32_t m = lnp_rc[lnp_rsel];
    if (g == GR_LRMT2) {
        static const char *const MD[3] = {"ABS", "REL64", "REL2C"};
        if (lnp_rctl >= 2u)
            fmt_int(val, (int32_t)lnp_rctl - 1);
        draw_column(0, "CONTROL", !lnp_rctl ? "OFF" : lnp_rctl == 1u ? "ANY" : val, "", VAL(0u), -1, ICON_AUTO);
        draw_column(1, "KNOBS", MD[lnp_rmode % 3u], "", VAL(1u), -1, ICON_AUTO);
        str_cpy(val, "CH CTL", sizeof val);              /* (the control's name above, its channel whole: QA C8-1) */
        if (lnp_rch[lnp_rsel])
            fmt_int(val + 3, lnp_rch[lnp_rsel]);
        draw_column(2, LNP_RCN[lnp_rsel], val, "", VAL(2u), -1, ICON_AUTO);
        lnp_act_cols(3);
        return;
    }
    fmt_int(val, (int32_t)lnp_rsel + 1);                 /* (k/25: where in the list, as LIBRARY's No.) */
    draw_column(0, "CTRL", val, "/25", VAL(0u), -1, ICON_AUTO);
    draw_column(1, "TYPE", m == LNP_PED_OFF ? "OFF" : m < 128u ? "CC" : "NOTE", "", VAL(1u), -1, ICON_AUTO);
    if (m != LNP_PED_OFF)
        fmt_int(val, (int32_t)(m & 0x7Fu));
    draw_column(2, "NUM", m == LNP_PED_OFF ? "--" : val, "", m == LNP_PED_OFF ? C_DIM : VAL(2u), -1, ICON_AUTO);
    lnp_act_cols(3);
}
UI_SMALL static void lnp_knob_rmt(uint32_t g, uint32_t slot, int32_t steps)
{
    uint32_t m = lnp_rc[lnp_rsel], n = m == LNP_PED_OFF ? 0u : m & 0x7Fu;
    int32_t ty = m == LNP_PED_OFF ? 2 : m < 128u ? 0 : 1;
    if (g == GR_LRMT2) {
        if (slot == 0u)
            lnp_rctl = (uint8_t)clamp((int32_t)lnp_rctl + steps, 0, 17);
        else if (slot == 1u)
            lnp_rmode = (uint8_t)clamp((int32_t)lnp_rmode + steps, 0, 2);
        else if (slot == 2u)
            lnp_rch[lnp_rsel] = (uint8_t)clamp((int32_t)lnp_rch[lnp_rsel] + steps, 0, 16);
        else if (slot == 3u && lnp_armed(0xD9u, "FACTORY MAP")) {
            lnp_rmt_get(0);
            ui_message("FACTORY MAP");
        } else
            return;
        lnp_rmt_sync();
        lnp_set_touch();
        return;
    }
    if (slot == 0u) {
        lnp_rsel = (uint8_t)clamp((int32_t)lnp_rsel + steps, 0, LNP_RC - 1);
        lnp_rlrn = 0, lnp_rpend = 0;
        return;
    }
    if (slot == 3u) {                                    /* LEARN (SAVE): on; again: off. A standard one waiting: taken */
        if (lnp_act_run && lnp_rpend) {
            lnp_rmt_take(lnp_rpend, 1);
            return;
        }
        lnp_rlrn = (uint16_t)(lnp_act_run ? !lnp_rlrn && lnp_rctl : steps > 0 && lnp_rctl);
        ui_message(!lnp_rctl ? "REMOTE OFF: REMOTE 2" : lnp_rlrn ? "MOVE OR PRESS IT" : "LEARN OFF");
        return;
    }
    if (slot == 1u)
        ty = clamp(ty + steps, 0, 2);
    else if (slot == 2u && ty < 2)
        n = (uint32_t)clamp((int32_t)n + steps, ty, 127);
    else
        return;
    lnp_rc[lnp_rsel] = (uint8_t)(ty == 2 ? LNP_PED_OFF : ty ? 0x80u | (n ? n : 1u) : n);
    lnp_rmt_sync();
    lnp_set_touch();
}
