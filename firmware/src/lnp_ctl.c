/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF: the SMK-37 as a MIDI controller (Jim 2026-12-15/16: "que el SMK sea solo un controlador con todas sus
 * capacidades", the sound and the logic in another LIVEnPERF: the VIBE, an FM-1, another SMK). One firmware: an option,
 * GLO > BUTTON MAP > MODE (SYNTH / CONTROL), kept with the setlist (rmt[54] bit 2). The contract:
 * vibe/contrato-smk-controlador-core-es.txt. In CONTROL the unit makes no sound and plays nothing itself; it sends:
 *   the keys              notes, channel 1, the factory-trimmed velocity (the receiver's VELO curves apply), OCTAVE-/+
 *                         transpose them here (and go out as their buttons too: the receiver's PLAY pads follow)
 *   the wheels            pitch bend and CC 1, channel 1
 *   the pads              notes 36..51 on channel 16, pad 1 bottom left; their pressure as poly aftertouch (a change of
 *                         2 or more, 10 ms apart at most a pad)
 *   K1                    CC 89 (MASTER), relative (two's complement: 1..63 up, 65..127 down), channel 16
 *   K2..K8 by their role  the MIDI remote's factory CCs: PRESET 86, ALGORITHM 88, BANK 87, KNOB 1-4 116-119, relative
 *   the faders            CC 41..44 (bank A), 45..48 (bank B), 0..127, channel 16; FADER BANK changes the bank here
 *   the buttons           the FM-1 button BUTTON MAP gives each: the remote's CC 102..115 (127 down, 0 up); < > not
 *                         taught: CC 90, 91; KNOB BANK + FADER BANK (the pads' mode): CC 92
 *   the pedal             CC 23 (the PEDAL map's PART+), 127 down, 0 up
 *   HELLO                 F0 7D 4C 50 07 01 <1 Pro, 2 Elite> F7 every 2 s
 * and takes F0 7D 4C 50 <cmd> ... F7 (editor.c ed_service): 01 PAD, 02 PADS (pad 0 bottom left, r g b 0..127), 03
 * BUTTON, 04 BUTTONS (15 lights: the FM-1's buttons in the remote's order, as BUTTON MAP puts them here, then PLAY's
 * red; 0 off, 1 glow, 2 mid, 3 lit, 4 blink), 05
 * TEXT (field 0 song, 1 sound, 2 level/page, 3 message, 4 the sound in the list, 5 the control touched), 06 STATE, 07 HELLO,
 * (2.4) 09 the wheels' calibration (their rest, ends; OCTAVE+ takes each step), 0A VALUE (a control's value for the
 * screen: id, 0..127, flags bit 0 from the middle, then "NAME|TEXT"), 0B COLOR (id, r g b 0..127; id 127 every one).
 * The controls by id: 0 K1, 1..7 K2..K8 by role (PRESET, ALGORITHM, BANK, KNOB 1-4), 8..15 the faders A1..B4, 16 the
 * pitch wheel, 17 the mod wheel. (2.4, Jim) Each control moved: its name, value (%) and a bar on the screen ~2 s, the
 * faders and wheels from here, the knobs from the receiver's VALUE or, BUTTON MAP > KNOBS ABS (a DAW), each knob's own
 * 0..127 sent absolute, a CC back on channel 16 setting it. Every other
 * MIDI message is ignored. Without the receiver (nothing from it in 5 s): NO HOST, the pads a dim fixed palette; a pad or
 * a button down is lit whatever. HOME + SAVE (PATCH + PARA) held 2 s: back to SYNTH */
#define LNP_CTL_CH 15u
#define LNP_CTL_PAD0 36u
#define SMK_BTN_SEQ_PLAY 16u                             /* (smk_input.h: button 16, its LED two-colour, 18 the red) */
#define SMK_LED_PLAY_RED 18u
#define LNP_CTL_HOLD 2000u
#define LNP_CTL_HOST 5000u
#define LNP_CTL_SHOW 2000u                               /* (2.4) the control moved, on the screen */
#define LNP_CTL_EXIT ""                                 /* (2.3, QA: the way out said; 2.4, Jim: not shown, PATCH + PARA
                                                          * held 2 s still does it) */
#define LNP_CTL_NAME0 "LIVEnPERF"
static uint32_t lnp_ctl_x0;                              /* (2.5) CONTROL at power-on, when: its way out said 5 s */
#define LNP_CTL_CHORD 100u                               /* (2.5, UX S7) HOME, SAVE sent this late: both pressed within it */
static uint32_t lnp_ctl_hst[2];                          /* are the way out (or nothing), never the receiver's. Pressed, */
static uint8_t lnp_ctl_hsw;                              /* when (ms | 1), 0 sent or up; both, until both are up */
static char lnp_ctl_name[13] = LNP_CTL_NAME0;           /* (2.4, Jim) the title: NAME Controls; SysEx 0C, its firmware's */
#if LNP_ELITE
#define LNP_CTL_MODEL 2u                                 /* (HELLO: 1 Pro, 2 Elite) */
#else
#define LNP_CTL_MODEL 1u
#endif
static uint8_t lnp_ctl_rgb[SMK_NPAD][3];                 /* the receiver's colours (0..127), by pad number (0 bottom left) */
#define LNP_CTL_NL (NB + 1u)                             /* the receiver's lights: by the FM-1 button (the remote's order), */
static uint8_t lnp_ctl_lvl[LNP_CTL_NL];                  /* then PLAY's red; BUTTON MAP puts them on the SMK's */
static char lnp_ctl_txt[6][21];
static uint8_t lnp_ctl_st[8];                            /* STATE as sent */
static uint32_t lnp_ctl_host_t, lnp_ctl_hello_t, lnp_ctl_touch_t, lnp_ctl_sig, lnp_ctl_combo_t;
static uint32_t lnp_ctl_btn;                             /* the buttons as last sent */
static uint8_t lnp_ctl_fad[4], lnp_ctl_bank, lnp_ctl_fb, lnp_ctl_kbt, lnp_ctl_ped, lnp_ctl_ped_ok, lnp_ctl_mw, lnp_ctl_new;
#define LNP_CTL_PBNO 0xFFFFu                             /* (Web: the pitch wheel never sent; 0 is its lowest) */
static uint16_t lnp_ctl_ped0, lnp_ctl_pb = LNP_CTL_PBNO;
static uint32_t lnp_ctl_ped_t, lnp_ctl_pb_t;
static uint8_t lnp_ctl_at[SMK_NPAD], lnp_ctl_wc;
static uint8_t lnp_ctl_hrel;                              /* (2.4, Auditor M-4) the host's HELLO asked for relative knobs
                                                          * (a LIVEnPERF unit: 07 01 00 01): ABS not used while
                                                          * it is there (lnp_ctl_isabs) */
static uint32_t lnp_ctl_w9t;                              /* (2.4, Auditor M-2) the last 09 taken (fm1_ms | 1) */
#define LNP_CTL_NC 18u                                   /* (2.4) the controls the screen shows, by id (the header) */
#define LNP_CTL_PB 16u
#define LNP_CTL_MW 17u
static const uint8_t LNP_CTL_RCC[7] = {86, 88, 87, 116, 117, 118, 119};   /* K2..K8 by role: SELECT (PRESET), ALGORITHM,
                                                                           * PRESETS (BANK), KNOB 1-4 (2.5, UX: by what they turn
                                                                           * on STAGE, as REMOTE MAP; PAGES, LEVELS before) */
static const char *const LNP_CTL_KN[8] = {"MASTER", "PRESET", "ALGORITHM", "BANK", "KNOB 1", "KNOB 2", "KNOB 3", "KNOB 4"};
static volatile uint8_t lnp_ctl_kv[8];                   /* (ABS) each knob's value: 0 K1, 1 + its role */
static uint8_t lnp_ctl_kvi;                              /* (Auditor L-3) they were put at the middle, once */
static uint8_t lnp_ctl_tk = 0xFFu;                       /* the control last moved, and when (ms, bit 0 set) */
static uint32_t lnp_ctl_tt;
static uint16_t lnp_ctl_col[LNP_CTL_NC];                 /* the receiver's colours (0: the kind's) */
static uint8_t lnp_ctl_vid = 0xFFu, lnp_ctl_vv, lnp_ctl_vf;   /* the receiver's VALUE: id, 0..127, flags, its text, when */
static char lnp_ctl_vtx[21];
static uint32_t lnp_ctl_vt;
static uint8_t lnp_ctl_cvp;                              /* (the control's view drawn last) */
static uint8_t lnp_ctl_w0;                               /* (the wheels' first send, going in: not a move) */
UI_SMALL static void lnp_ctl_touch(uint32_t id) { lnp_ctl_tk = (uint8_t)id, lnp_ctl_tt = fm1_ms | 1u; }
UI_SMALL static uint32_t lnp_ctl_ccof(uint32_t id)      /* a knob's CC (id 0..7) */
{
    return id ? LNP_CTL_RCC[(id - 1u) % 7u] : 89u;
}
/* the audio side (lnp_seq.c lnp_on_show_msg, CONTROL): a CC on channel 16 of a knob's number sets its value (ABS: a
 * DAW's own value back, its automation; nothing sent back) */
static void lnp_ctl_midi(uint32_t st, uint32_t ch, uint32_t d1, uint32_t d2)
{
    uint32_t id;
    if (st != 0xB0u || ch != LNP_CTL_CH)
        return;
    for (id = 0; id < 8u; id++)
        if (lnp_ctl_ccof(id) == d1)
            lnp_ctl_kv[id] = (uint8_t)(d2 & 127u);
}
static uint32_t lnp_ctl_at_t[SMK_NPAD];

/* the audio side, keyboard_block's first: the keys and the pads (the outer-key queue, smk_pad_daw) as notes */
static uint8_t lnp_ctl_kn[FM1_NKEY];                     /* each keybed key: its note + 1 sounding */
static volatile uint16_t lnp_ctl_pdn;                    /* the pads down (by hardware pad) */
static int lnp_ctl_keys(void)
{
    uint32_t cur, ch, k, n;
    int32_t e;
    if (!lnp_ctl)
        return 0;
    cur = fm1_in.notes, ch = cur ^ kb_prev;
    for (k = 0; ch && k < 27u; k++) {
        uint32_t kk = SMK_KEY_F3 + k;
        if (!((ch >> k) & 1u))
            continue;
        if ((cur >> k) & 1u) {
            n = (uint32_t)clamp(48 + (int32_t)kk + 12 * lnp_ctl_oct, 0, 127);
            lnp_ctl_kn[kk] = (uint8_t)(n + 1u);
            midi_out_note(0, n, fm1_in.key_vel[kk] ? fm1_in.key_vel[kk] : 1u);
        } else if (lnp_ctl_kn[kk]) {
            midi_out_note(0, lnp_ctl_kn[kk] - 1u, 0);
            lnp_ctl_kn[kk] = 0;
        }
    }
    kb_prev = cur;                                       /* (SYNTH again: no key seen as new) */
    while ((e = smk_extkey_take()) >= 0) {
        uint32_t kk = (uint32_t)e >> 8, v = (uint32_t)e & 0xFFu;
        if (kk >= SMK_EXT_DAW && kk < SMK_EXT_DAW + SMK_NPAD) {
            uint32_t p = kk - SMK_EXT_DAW;
            midi_out_note(LNP_CTL_CH, LNP_CTL_PAD0 + LNP_PP_DEG(p), v > 127u ? 127u : v);
            lnp_ctl_pdn = (uint16_t)(v ? lnp_ctl_pdn | 1u << p : lnp_ctl_pdn & ~(1u << p));
        } else if (kk < FM1_NKEY) {                      /* (the 10 keys beyond the FM-1's) */
            if (v) {
                n = (uint32_t)clamp(48 + (int32_t)kk + 12 * lnp_ctl_oct, 0, 127);
                lnp_ctl_kn[kk] = (uint8_t)(n + 1u);
                midi_out_note(0, n, v > 127u ? 127u : v);
            } else if (lnp_ctl_kn[kk]) {
                midi_out_note(0, lnp_ctl_kn[kk] - 1u, 0);
                lnp_ctl_kn[kk] = 0;
            }
        }
    }
    return 1;
}

UI_SMALL static void lnp_ctl_cc(uint32_t cc, uint32_t v)   /* (2.4, Auditor M-3: playing the controller is input: no
                                                            * flash write lands in it, sections_flush, the autosaves) */
{
    lnp_ui_midi(0x0Bu | (0xB0u | LNP_CTL_CH) << 8 | (cc & 127u) << 16 | (v & 127u) << 24);
    ui_input_ms = fm1_ms;
}
UI_SMALL static void lnp_ctl_hello(void)                 /* F0 7D 4C 50 07 01 model F7: three packets */
{
    lnp_ui_midi(0x04u | 0xF0u << 8 | 0x7Du << 16 | 0x4Cu << 24);
    lnp_ui_midi(0x04u | 0x50u << 8 | 0x07u << 16 | 0x01u << 24);
    lnp_ui_midi(0x06u | LNP_CTL_MODEL << 8 | 0xF7u << 16);
    lnp_ctl_hello_t = fm1_ms;
}
UI_SMALL static int lnp_ctl_hosted(void) { return lnp_ctl_host_t && fm1_ms - (lnp_ctl_host_t & ~1u) < LNP_CTL_HOST; }
/* the knobs absolute (KNOBS ABS): not while a host that asked for them relative is there (Auditor M-4, L-B) */
UI_SMALL static int lnp_ctl_isabs(void) { return lnp_ctl_abs && !(lnp_ctl_hrel && lnp_ctl_hosted()); }

/* SYNTH <-> CONTROL, from lnp_smk_poll when lnp_ctl_want changed (BUTTON MAP's MODE, HOME + SAVE held, the setlist read
 * at power-on) */
UI_SMALL static void lnp_ctl_set(uint32_t on)
{
    uint32_t i;
    uint8_t kn[FM1_NKEY];
    uint16_t pd;
    on = on != 0u;
    if (on == lnp_ctl)
        return;
    fm1_irq_off();
    memcpy(kn, lnp_ctl_kn, sizeof kn), memset(lnp_ctl_kn, 0, sizeof lnp_ctl_kn);   /* (Auditor M2: what it sent, ended */
    pd = lnp_ctl_pdn, lnp_ctl_pdn = 0;                   /* at the receiver; what sounds here, ended going in) */
    if (on)
        for (i = 0; i < NTRK; i++)
            trk_all_off(&trk[i]);
    lnp_ctl = (uint8_t)on;
    smk_pad_daw = (uint8_t)on, smk_pad_pick = 0, smk_pick_hits = 0, smk_master_hold = (uint8_t)on;
    fm1_irq_on();
    if (on) {                                            /* CONTROL makes no sound: the transport, LATCH */
        if (song.playing)
            transport_req = 2;
        lnp_latch_off();
        ui.msg_t = 0;                                    /* (2.5, UX: STAGE's tip at power-on is not CONTROL's) */
        if (lnp_kit_dirty())
            ui_message("KIT NOT SAVED");
        else if (lnp_any_snd_edited())                   /* (2.3.1, QA L231-6: what is not kept, said going in; kept in */
            ui_message("PRESET NOT STORED");             /* RAM for SYNTH) */
        else if (lnp_unsaved_said())                     /* (2.5, S-8: a preset only heard is not an edit) */
            ui_message("BANK NOT SAVED");
        ui.msg_t = ui.msg_t ? (uint8_t)(LNP_CTL_SHOW / UI_TICK_MS) : 0u;   /* (UX S2: 2 s) */
    } else {                                             /* SYNTH: the receiver lets go of the keys, pads, pedal, buttons */
        for (i = 0; i < FM1_NKEY; i++)
            if (kn[i])
                lnp_ui_midi(0x08u | 0x80u << 8 | (uint32_t)(kn[i] - 1u) << 16);   /* (the UI's way out, not the audio's) */
        for (i = 0; i < SMK_NPAD; i++)
            if ((pd >> i) & 1u)
                lnp_ui_midi(0x08u | (0x80u | LNP_CTL_CH) << 8 | (LNP_CTL_PAD0 + LNP_PP_DEG(i)) << 16);
        if (lnp_ctl_ped)
            lnp_ctl_cc(23u, 0u), lnp_ctl_ped = 0;
        for (i = 0; i < NB; i++)
            if (panel.btn[i] < FM1_NBTN && ((lnp_ctl_btn >> panel.btn[i]) & 1u) &&
                !(i == B_HOME && lnp_ctl_hst[0]) && !(i == B_SAVE && lnp_ctl_hst[1]))
                lnp_ctl_cc(102u + i, 0u);
        if (lnp_ctl_pb != 8192u && lnp_ctl_pb != LNP_CTL_PBNO)
            lnp_ui_midi(0x0Eu | 0xE0u << 8 | 64u << 24), lnp_ctl_pb = 8192u;
        if (lnp_ctl_mw)
            lnp_ui_midi(0x0Bu | 0xB0u << 8 | 1u << 16), lnp_ctl_mw = 0;
        memset(lnp_ctl_at, 0, sizeof lnp_ctl_at);
    }
    lnp_ctl_btn = fm1_in.buttons, lnp_ctl_combo_t = 0, lnp_ctl_host_t = 0, lnp_ctl_new = 1;
    lnp_ctl_hst[0] = lnp_ctl_hst[1] = 0, lnp_ctl_hsw = 0;
    lnp_ctl_x0 = on && fm1_ms < 5000u ? fm1_ms | 1u : 0u;
    lnp_ctl_wc = 0, lnp_ctl_hrel = 0;                    /* (Auditor M-2: a 09 heard before: not run at the next CONTROL) */
    lnp_ctl_tk = 0xFFu, lnp_ctl_vid = 0xFFu, lnp_ctl_w0 = 1;   /* (2.4: nothing moved yet) */
    if (!lnp_ctl_kvi && on)                              /* (ABS: the knobs from the middle, once; a DAW's own back; */
        for (lnp_ctl_kvi = 1, i = 0; i < 8u; i++)        /* Auditor L-3: MASTER at 0 is a value, not a first time) */
            lnp_ctl_kv[i] = 64u;
    for (i = 0; i < 4u; i++)
        lnp_ctl_fad[i] = fm1_in.fader[i];
    for (i = 0; i < FM1_NENC; i++)
        (void)fm1_enc_take(i);                           /* (what was turned before: not sent) */
    memset(lnp_ctl_txt, 0, sizeof lnp_ctl_txt);
    memset(lnp_ctl_lvl, 0, sizeof lnp_ctl_lvl);
    lnp_smk_stage = 0, lnp_smk_held = 0, lnp_pad_pick = 0;   /* (lnp_pads.c: the pads the UI took, none) */
    lnp_fsig = ~0u;                                      /* (SYNTH again: the faders caught again) */
    lcd_fill(0, 0, 240, 240, C_BLACK);
    ui.force = 1;
    if (on)
        lnp_ctl_hello();
}

/* SysEx F0 7D 4C 50 cmd ... F7 (the frame without F0 / F7), from the receiver: 1 taken */
static int lnp_ctl_frame(const uint8_t *p, uint32_t n)
{
    uint32_t c, i, k;
    if (n < 4u || p[0] != 0x7Du || p[1] != 0x4Cu || p[2] != 0x50u)
        return 0;
    if (!lnp_ctl)
        return lnp_ctlh_frame(p, n), 1;                  /* (ours; in SYNTH another SMK's HELLO, lnp_ctlh.c) */
    c = p[3], p += 4, n -= 4u;
    lnp_ctl_host_t = fm1_ms | 1u;
    if ((c == 1u && n >= 4u && p[0] < SMK_NPAD) || (c == 2u && n >= 3u * SMK_NPAD)) {
        for (k = c == 1u ? 1u : 0u, i = c == 1u ? p[0] : 0u; i < SMK_NPAD; i++, k += 3u) {
            lnp_ctl_rgb[i][0] = p[k] & 127u, lnp_ctl_rgb[i][1] = p[k + 1u] & 127u, lnp_ctl_rgb[i][2] = p[k + 2u] & 127u;
            if (c == 1u)
                break;
        }
    } else if (c == 3u && n >= 2u && p[0] < LNP_CTL_NL) {
        lnp_ctl_lvl[p[0]] = p[1] <= 4u ? p[1] : 0u;
    } else if (c == 4u) {
        for (i = 0; i < LNP_CTL_NL && i < n; i++)
            lnp_ctl_lvl[i] = p[i] <= 4u ? p[i] : 0u;
    } else if (c == 5u && n >= 1u && p[0] < 6u) {
        char *t = lnp_ctl_txt[p[0]];
        for (i = 0; i < 20u && i + 1u < n && p[i + 1u] >= 0x20u && p[i + 1u] <= 0x7Eu; i++)
            t[i] = (char)p[i + 1u];
        t[i] = 0;
        if (p[0] == 5u)
            lnp_ctl_touch_t = fm1_ms | 1u;
    } else if (c == 6u && n >= 8u) {
        memcpy(lnp_ctl_st, p, 8);
    } else if (c == 7u) {
        lnp_ctl_hrel = (uint8_t)(n >= 3u && (p[2] & 1u));   /* (2.4: flags, bit 0 relative knobs wanted) */
        if (fm1_ms - lnp_ctl_hello_t >= 1000u)          /* (the receiver's: ours back, and it sends everything; QA M3: */
            lnp_ctl_hello();                             /* not within 1 s of ours: a host answering each one, no loop) */
    } else if (c == 9u) {
        if (!song.playing && !transport_req && !ci_on && !lnp_show && !lnp_ctl_st[2] && !(lnp_ctl_st[5] & 3u) &&   /* (2.4)
                                                          * the wheels' calibration, from lnp_ctl_poll; QA M4: the host
                                                          * stopped and out of SHOW as its STATE says; */
            (!lnp_ctl_w9t || fm1_ms - (lnp_ctl_w9t & ~1u) >= 10000u))   /* (Auditor M-2: stopped, once in 10 s) */
            lnp_ctl_wc = 1, lnp_ctl_w9t = fm1_ms | 1u;
    } else if (c == 10u && n >= 3u && p[0] < LNP_CTL_NC && p[0] == lnp_ctl_tk && lnp_ctl_tt &&
               fm1_ms - (lnp_ctl_tt & ~1u) < LNP_CTL_SHOW) {   /* (2.4) VALUE: id, 0..127, flags, "NAME|TEXT"; the
                                                          * control moved only, while it is shown (a DAW's automation:
                                                          * not the screen's; Auditor L-2: nor kept for its next move) */
        lnp_ctl_vid = p[0], lnp_ctl_vv = p[1] & 127u, lnp_ctl_vf = p[2], lnp_ctl_vt = fm1_ms | 1u;
        for (i = 0; i < 20u && i + 3u < n && p[i + 3u] >= 0x20u && p[i + 3u] <= 0x7Eu; i++)
            lnp_ctl_vtx[i] = (char)p[i + 3u];
        lnp_ctl_vtx[i] = 0;
    } else if (c == 12u) {                               /* (2.4) NAME: the title's name, 1..12 letters (RAM: sent with
                                                          * HELLO's refresh; Auditor L-6: no data, LIVEnPERF again) */
        for (i = 0; i < 12u && i < n && p[i] >= 0x20u && p[i] <= 0x7Eu; i++)
            lnp_ctl_name[i] = (char)p[i];
        if (i)
            lnp_ctl_name[i] = 0;
        else if (!n)
            str_cpy(lnp_ctl_name, LNP_CTL_NAME0, sizeof lnp_ctl_name);
    } else if (c == 11u && n >= 4u && (p[0] < LNP_CTL_NC || p[0] == 127u)) {   /* (2.4) COLOR: id (127 all), r g b */
        uint16_t col = (p[1] | p[2] | p[3]) ? RGB((p[1] & 127u) * 2u, (p[2] & 127u) * 2u, (p[3] & 127u) * 2u) : 0u;
        if (!col && (p[1] | p[2] | p[3]))                /* (Auditor L-5: too dark for the screen's 5-6-5 bits: the */
            col = 1u;                                    /* darkest blue, not 0, the kind's own) */
        for (i = 0; i < LNP_CTL_NC; i++)
            if (p[0] == 127u || p[0] == i)
                lnp_ctl_col[i] = col;
    }
    ui.force = 1;
    return 1;
}

/* the UI side, every pass of ui_input: the buttons and the knobs */
UI_SMALL static void lnp_ctl_input(void)
{
    uint32_t cur = fm1_in.buttons & ((1u << FM1_NBTN) - 1u), ch = cur ^ lnp_ctl_btn, id, k, e, r;
    uint32_t hs = 1u << panel.btn[B_HOME] | 1u << panel.btn[B_SAVE];
    int32_t s;
    if ((cur & hs) == hs && panel.btn[B_HOME] < FM1_NBTN && panel.btn[B_SAVE] < FM1_NBTN) {   /* HOME + SAVE 2 s: SYNTH */
        if (!lnp_ctl_combo_t)
            lnp_ctl_combo_t = fm1_ms | 1u;
        else if (fm1_ms - (lnp_ctl_combo_t & ~1u) >= LNP_CTL_HOLD) {   /* (bit 0: set) */
            lnp_ctl_want = 0;
            lnp_ctl_set(0);
            lnp_set_touch();                             /* (kept: SYNTH at the next power-on too) */
            lnp_gd_eat = 1;                              /* (their release: not HOME's, not SAVE's) */
            ui_message("MODE: SYNTH");
            return;
        }
    } else {
        lnp_ctl_combo_t = 0;
    }
    for (k = 0; k < 2u; k++) {                           /* (2.5, UX S7: HOME, SAVE) */
        uint32_t b = k ? B_SAVE : B_HOME, m = panel.btn[b] < FM1_NBTN ? 1u << panel.btn[b] : 0u;
        if (ch & cur & m)
            lnp_ctl_hst[k] = fm1_ms | 1u;
    }
    if (lnp_ctl_hst[0] && lnp_ctl_hst[1])
        lnp_ctl_hsw = 1;
    for (k = 0; k < 2u; k++) {
        uint32_t b = k ? B_SAVE : B_HOME, dn = panel.btn[b] < FM1_NBTN && ((cur >> panel.btn[b]) & 1u);
        if (lnp_ctl_hst[k] && !lnp_ctl_hsw && (!dn || fm1_ms - (lnp_ctl_hst[k] & ~1u) >= LNP_CTL_CHORD))
            lnp_ctl_cc(102u + b, 127u), lnp_ctl_hst[k] = 0;   /* (let go before: down, then up, below) */
    }
    for (id = 0; ch && id < FM1_NBTN; id++) {
        uint32_t dn = (cur >> id) & 1u;
        if (!((ch >> id) & 1u))
            continue;
        for (k = 0; k < NB && panel.btn[k] != id; k++)
            ;
        if (k == B_HOME || k == B_SAVE) {                /* (sent above; up: only what went down) */
            uint32_t j = k == B_SAVE;
            if (!dn && !lnp_ctl_hst[j])
                lnp_ctl_cc(102u + k, 0u);
            else if (!dn)
                lnp_ctl_hst[j] = 0;
        } else if (k < NB) {                             /* an FM-1 button: the remote's CC */
            lnp_ctl_cc(102u + k, dn ? 127u : 0u);
            if (dn && (k == B_OCTDN || k == B_OCTUP))
                lnp_ctl_oct = (int8_t)clamp(lnp_ctl_oct + (k == B_OCTUP ? 1 : -1), -3, 3);
        } else if (id == SMK_BTN_LEFT || id == SMK_BTN_RIGHT) {
            lnp_ctl_cc(90u + (id - SMK_BTN_LEFT), dn ? 127u : 0u);
        } else if (id == SMK_BTN_KNOB_BANK) {
            lnp_ctl_kbt = (uint8_t)dn;
        } else if (id == SMK_BTN_FADER_BANK) {
            if (dn && lnp_ctl_kbt) {                     /* KNOB BANK + FADER BANK: the pads' mode */
                lnp_ctl_cc(92u, 127u), lnp_ctl_cc(92u, 0u);
                lnp_ctl_fb = 2u;
            } else if (dn) {
                lnp_ctl_fb = 1u;
            } else if (lnp_ctl_fb == 1u) {               /* let go, alone: the faders' bank */
                lnp_ctl_bank ^= 1u;
                lnp_ctl_fb = 0;
            } else {
                lnp_ctl_fb = 0;
            }
        }
        ui.force = 1;
    }
    lnp_ctl_btn = cur;
    if (!(cur & hs))
        lnp_ctl_hsw = 0;
    for (e = 0; e < FM1_NENC; e++) {
        if (!(s = fm1_enc_take(e)))
            continue;
        if (e == smk_master_enc % FM1_NENC) {
            s *= smk_master_dir;
            r = 0;
        } else {
            for (r = 0; r < 7u && panel.enc[r] != e; r++)
                ;
            if (r == 7u)
                continue;
            s *= panel.dir[r];
            r++;
        }
        k = lnp_ctl_ccof(r);
        s = clamp(s, -63, 63);
        if (lnp_ctl_isabs()) {                           /* (2.4, a DAW) its own value, absolute */
            fm1_irq_off();                               /* (Auditor L-4: the DAW's CC back, lnp_ctl_midi, never lost */
            s = clamp((int32_t)lnp_ctl_kv[r] + s, 0, 127);   /* between the read and the write) */
            lnp_ctl_kv[r] = (uint8_t)s;
            fm1_irq_on();
            lnp_ctl_cc(k, (uint32_t)s);
        } else {
            lnp_ctl_cc(k, s < 0 ? (uint32_t)(128 + s) : (uint32_t)s);
        }
        lnp_ctl_touch(r);
    }
}

/* the main loop, every frame (lnp_smk_poll): the faders, the pressure, the wheels, the pedal, HELLO */
UI_SMALL static void lnp_ctl_poll(void)
{
    uint32_t f, p, v, d;
    if (lnp_ctl_wc) {                                    /* (2.4, SysEx 09: the wheels taught here, its screens; the
                                                          * wheels sent as they rest after) */
        v = lnp_ctl_hosted();
        lnp_ctl_wc = 0;
#ifndef LNP_NO_CALIB
        lnp_wheels_only();
#endif
        lnp_ctl_w9t = fm1_ms | 1u;                       /* (QA M4: the next 09 10 s after this one ended) */
        if (v)                                           /* (Auditor L-B: its frames not read meanwhile: the host is */
            lnp_ctl_host_t = fm1_ms | 1u;                /* not gone for that, it has its 5 s again) */
        lnp_ctl_new = 1;
        lnp_ctl_btn = fm1_in.buttons & ((1u << FM1_NBTN) - 1u);   /* (Auditor M-1: its last OCTAVE+ not a press here) */
        for (f = 0; f < FM1_NENC; f++)
            (void)fm1_enc_take(f);
        ui_input_ms = fm1_ms;
    }
    {                                                    /* (2.5, QA M-10) the cable back: what was let go meanwhile */
        static uint32_t rs;                              /* never went: the receiver lets go of the keys, */
        static uint8_t up;                               /* its wheels at rest; then ours as they stand */
        uint8_t u = (uint8_t)(usb.config != 0);
        if (u && (!up || usb.resets != rs)) {
            lnp_ui_midi(0x0Bu | 0xB0u << 8 | 123u << 16);
            lnp_ui_midi(0x0Bu | 0xB0u << 8 | 121u << 16);
            lnp_ctl_pb = LNP_CTL_PBNO, lnp_ctl_mw = 0xFFu, lnp_ctl_w0 = 1;
            for (f = 0; f < SMK_NPAD; f++)               /* (2.5, UX S1) channel 16 too: each pad, button and the pedal */
                if (!((lnp_ctl_pdn >> f) & 1u))          /* not down now (PUNCH, DROP, a pad or the pedal stayed) */
                    lnp_ui_midi(0x08u | (0x80u | LNP_CTL_CH) << 8 | (LNP_CTL_PAD0 + LNP_PP_DEG(f)) << 16);
            for (f = 0; f < NB; f++)
                if (panel.btn[f] >= FM1_NBTN || !((lnp_ctl_btn >> panel.btn[f]) & 1u))
                    lnp_ctl_cc(102u + f, 0u);
            for (f = 0; f < 2u; f++)
                if (!((lnp_ctl_btn >> (SMK_BTN_LEFT + f)) & 1u))
                    lnp_ctl_cc(90u + f, 0u);
            if (!lnp_ctl_ped)
                lnp_ctl_cc(23u, 0u);
        }
        up = u, rs = usb.resets;
    }
    for (f = 0; f < FM1_NKEY; f++)                       /* (Auditor M-3: keys or pads held: playing) */
        if (lnp_ctl_kn[f])
            break;
    if (f < FM1_NKEY || lnp_ctl_pdn)
        ui_input_ms = fm1_ms;
    for (f = 0; f < 4u; f++)
        if ((v = fm1_in.fader[f]) != lnp_ctl_fad[f]) {
            lnp_ctl_fad[f] = (uint8_t)v;
            lnp_ctl_cc(41u + 4u * lnp_ctl_bank + f, v);
            lnp_ctl_touch(8u + 4u * lnp_ctl_bank + f);
        }
    lnp_smk_ppoll();                                     /* (lnp_pp_v: each pad's pressure, without the hit) */
    for (p = 0; p < SMK_NPAD; p++) {
        v = ((lnp_ctl_pdn >> p) & 1u) ? lnp_pp_v[p] : 0u;
        if (v == lnp_ctl_at[p] || (v && (v + 2u > lnp_ctl_at[p] && v < lnp_ctl_at[p] + 2u)) ||
            fm1_ms - lnp_ctl_at_t[p] < 10u)
            continue;
        lnp_ctl_at[p] = (uint8_t)v, lnp_ctl_at_t[p] = fm1_ms;
        lnp_ui_midi(0x0Au | (0xA0u | LNP_CTL_CH) << 8 | (LNP_CTL_PAD0 + LNP_PP_DEG(p)) << 16 | v << 24);
    }
    {                                                    /* the wheels (main.c smk_wheels: perf_bend, perf_modw) */
        int32_t b = perf_bend, st = b >= 0 ? (int32_t)bend_up : (int32_t)bend_dn;
        uint32_t pb = (uint32_t)clamp(st ? 8192 + b * 8191 / (st * 4096) : 8192, 0, 16383);
        if (pb != lnp_ctl_pb && fm1_ms - lnp_ctl_pb_t >= 5u) {
            lnp_ctl_pb = (uint16_t)pb, lnp_ctl_pb_t = fm1_ms;
            lnp_ui_midi(0x0Eu | 0xE0u << 8 | (pb & 127u) << 16 | (pb >> 7) << 24);
            if (!lnp_ctl_w0)
                lnp_ctl_touch(LNP_CTL_PB);
        }
        if ((v = (uint32_t)clamp(perf_modw, 0, 127)) != lnp_ctl_mw) {
            lnp_ctl_mw = (uint8_t)v;
            lnp_ui_midi(0x0Bu | 0xB0u << 8 | 1u << 16 | v << 24);
            if (!lnp_ctl_w0)
                lnp_ctl_touch(LNP_CTL_MW);
        }
        if (fm1_ms - lnp_ctl_pb_t >= 5u)
            lnp_ctl_w0 = 0;                              /* (what they read going in, sent) */
    }
    v = fm1_in.pedal;                                    /* the pedal (as lnp_smk_pedal) */
    if (!lnp_ctl_ped_ok) {
        if (fm1_ms >= 500u)
            lnp_ctl_ped0 = (uint16_t)v, lnp_ctl_ped_ok = 1, lnp_ctl_ped_t = fm1_ms;
    } else {
        d = (v > lnp_ctl_ped0 ? v - lnp_ctl_ped0 : lnp_ctl_ped0 - v) > LNP_SMK_PED_TH;
        if (d == lnp_ctl_ped)
            lnp_ctl_ped_t = fm1_ms;
        else if (fm1_ms - lnp_ctl_ped_t >= LNP_SMK_PED_DEB) {
            lnp_ctl_ped = (uint8_t)d;
            lnp_ctl_cc(23u, d ? 127u : 0u);
        }
    }
    if (fm1_ms - lnp_ctl_hello_t >= 2000u)
        lnp_ctl_hello();
    v = lnp_ctl_hosted();
    if (!v && fm1_ms - (lnp_ctl_host_t & ~1u) >= 2u * LNP_CTL_HOST)   /* (Auditor L-B: gone: what it asked is dropped, */
        lnp_ctl_hrel = 0;                                /* the next host's own. Not at 5 s, only not used: a unit held
                                                          * up for that long goes on without a new HELLO) */
    if (v != (lnp_ctl_sig & 1u))
        lnp_ctl_sig ^= 1u, ui.force = 1;                 /* (NO HOST shown or gone) */
}

/* the lights, from ui_leds (lnp_smk_leds' first) */
UI_SMALL static void lnp_ctl_leds(void)
{
    static const uint8_t L[5] = {0, 2, 3, 1, 1};
    uint32_t i, h = lnp_ctl_hosted(), dn = lnp_ctl_pdn, blink = (fm1_ms / 250u) & 1u;
    smk_pad_daw = 1;
    smk_glow = (uint8_t)(lights_lvl ? lights_lvl : 1u), smk_mid = (uint8_t)(smk_glow + 2u);
    for (i = 0; i < SMK_NLED; i++)
        fm1_led[i] = 0;
    for (i = 0; h && i < LNP_CTL_NL; i++) {              /* (by the FM-1 button: on the SMK's BUTTON MAP gives it; PLAY's
                                                          * red only where SEQ PLAY's LED has it) */
        uint32_t id = i < NB ? panel.btn[i] : panel.btn[B_PLAY] == SMK_BTN_SEQ_PLAY ? SMK_LED_PLAY_RED : SMK_NLED;
        if (id < SMK_NLED)
            fm1_led[id] = (uint8_t)(lnp_ctl_lvl[i] == 4u ? blink : L[lnp_ctl_lvl[i] % 5u]);
    }
    for (i = 0; i < FM1_NBTN; i++)                       /* (a button down: lit) */
        if ((lnp_ctl_btn >> i) & 1u)
            fm1_led[i] = 1u;
    fm1_led[SMK_BTN_FADER_BANK] = (uint8_t)(lnp_ctl_bank | ((lnp_ctl_btn >> SMK_BTN_FADER_BANK) & 1u));
    if (lnp_ctl_oct && panel.btn[lnp_ctl_oct < 0 ? B_OCTDN : B_OCTUP] < SMK_NLED)
        fm1_led[panel.btn[lnp_ctl_oct < 0 ? B_OCTDN : B_OCTUP]] = 1u;
    for (i = 0; i < SMK_NPAD; i++) {
        uint32_t d = LNP_PP_DEG(i);                      /* (hardware pad i: its number, 0 bottom left) */
        if ((dn >> i) & 1u)
            padled_set(i, 255, 255, 255);
        else if (h)
            padled_set(i, (uint8_t)(lnp_ctl_rgb[d][0] * 2u), (uint8_t)(lnp_ctl_rgb[d][1] * 2u), (uint8_t)(lnp_ctl_rgb[d][2] * 2u));
        else
            padled_set(i, d < 8u ? 0u : 12u, 0u, d < 8u ? 16u : 12u);   /* (no receiver: bottom row blue, top violet, dim) */
    }
}

/* (2.4, Jim 2026-12-21) the control moved: its name, its value big (% here, the receiver's text where it gave one), a
 * bar with its range's ends, its CC; ~2 s. The faders and wheels from here; the knobs from the receiver's VALUE, ABS's
 * own value, else the receiver's TEXT 5 (an older one) or REL */
UI_SMALL static uint32_t lnp_ctl_cview(char *nm, char *vt, int32_t *bar, uint32_t *ccl)   /* 1: a control to show */
{
    uint32_t id = lnp_ctl_tk, v = 0, bip = 0, ok = 1, hv = 0;
    const char *bar_sep;
    if (id >= LNP_CTL_NC || !lnp_ctl_tt || fm1_ms - (lnp_ctl_tt & ~1u) >= LNP_CTL_SHOW)
        return 0;
    nm[0] = vt[0] = 0;
    if (id < 8u) {
        str_cpy(nm, LNP_CTL_KN[id], 13);
        *ccl = lnp_ctl_ccof(id);
        if (lnp_ctl_isabs()) {
            v = lnp_ctl_kv[id];
        } else if (lnp_ctl_touch_t && fm1_ms - (lnp_ctl_touch_t & ~1u) < LNP_CTL_SHOW && lnp_ctl_txt[5][0]) {
            str_cpy(vt, lnp_ctl_txt[5], 12), ok = 0;     /* (an older receiver: its text, no range) */
        } else {
            str_cpy(vt, "REL", 4), ok = 0;
        }
    } else if (id < LNP_CTL_PB) {
        str_cpy(nm, "FADER A1", 9);
        nm[6] = (char)('A' + (id - 8u) / 4u), nm[7] = (char)('1' + (id - 8u) % 4u);
        v = lnp_ctl_fad[(id - 8u) % 4u], *ccl = 41u + (id - 8u);
    } else if (id == LNP_CTL_PB) {
        str_cpy(nm, "PITCH", 6);
        v = lnp_ctl_pb >> 7, bip = 1, *ccl = 0x100u;     /* (14 bits: the bar by its top 7) */
    } else {
        str_cpy(nm, "MOD", 4);
        v = lnp_ctl_mw, *ccl = 0x101u;
    }
    if (lnp_ctl_vid == id && lnp_ctl_vt && fm1_ms - (lnp_ctl_vt & ~1u) < LNP_CTL_SHOW) {   /* the receiver's VALUE: its
                                                          * range, its name and text where it gave them */
        v = lnp_ctl_vv, bip = lnp_ctl_vf & 1u, ok = 1, hv = 1, vt[0] = 0;
        for (bar_sep = lnp_ctl_vtx; *bar_sep && *bar_sep != '|'; bar_sep++)
            ;
        if (bar_sep != lnp_ctl_vtx) {
            uint32_t k = (uint32_t)(bar_sep - lnp_ctl_vtx);
            str_cpy(nm, lnp_ctl_vtx, k + 1u < 13u ? k + 1u : 13u);
        }
        if (*bar_sep)
            str_cpy(vt, bar_sep + 1, 13);                /* (Auditor L-1: 12 letters, as PROTOCOL.md 4.3) */
    }
    if (!ok) {
        *bar = -1;
        return 1;
    }
    if (!vt[0]) {                                        /* its % */
        int32_t pc = bip ? (id == LNP_CTL_PB && !hv ? ((int32_t)lnp_ctl_pb - 8192) * 100 / 8191 : ((int32_t)v - 64) * 100 / 63)
                         : (int32_t)v * 100 / 127;
        pc = clamp(pc, -100, 100);
        if (bip && pc > 0)
            str_cpy(vt, "+", 2);
        fmt_int(vt + str_len(vt), pc);
        str_cpy(vt + str_len(vt), "%", 2);
    }
    *bar = (int32_t)(v | bip << 8);
    return 1;
}
UI_SMALL static void lnp_ctl_cdraw(const char *nm, const char *vt, int32_t bar, uint32_t ccl)
{
    uint32_t id = lnp_ctl_tk, v = (uint32_t)bar & 127u, bip = ((uint32_t)bar >> 8) & 1u, x;
    uint16_t c = lnp_ctl_col[id] ? lnp_ctl_col[id] : id < 8u ? C_HI : id < LNP_CTL_PB ? RGB(80, 200, 255)
                                                                                      : RGB(200, 120, 255);   /* (knobs,
                                                          * faders, wheels) */
    char b[24];
    draw_text_box(0, 40, 240, &FONT_S, nm, C_GRAY, 1);
    draw_text_box(0, 66, 240, &FONT_L, vt, C_WHITE, 1);
    lcd_fill(20, 118, 200, 14, RGB(40, 40, 40));
    if (bar >= 0) {
        x = v * 200u / 127u;
        if (bip) {
            if (x >= 100u)
                lcd_fill(120, 118, x - 100u, 14, c);
            else
                lcd_fill(20 + x, 118, 100u - x, 14, c);
            lcd_fill(119, 114, 2, 22, C_GRAY);           /* (its middle) */
        } else {
            lcd_fill(20, 118, x, 14, c);
            lcd_fill(119, 114, 2, 22, C_BLACK);
        }
        draw_text_box(20, 140, 100, &FONT_S, bip ? "-100%" : "0%", C_GRAY, 0);
        draw_text_box(120, 140, 100, &FONT_S, bip ? "+100%" : "100%", C_GRAY, 2);
    } else {
        lcd_fill(119, 114, 2, 22, C_BLACK);
        draw_text_box(20, 140, 200, &FONT_S, "", C_GRAY, 0);
    }
    if (ccl == 0x100u)
        str_cpy(b, "PITCH BEND  CH 1", sizeof b);
    else {
        str_cpy(b, "CC ", sizeof b);
        fmt_int(b + 3, (int32_t)(ccl & 127u));
        str_cpy(b + str_len(b), ccl == 0x101u ? "  CH 1" : id < 8u && lnp_ctl_isabs() ? "  CH 16  ABS" : "  CH 16", 13);
    }
    draw_text_box(0, 180, 240, &FONT_S, b, C_GRAY, 1);
}
/* the screen (lnp_on_draw's first): what the receiver says, big; the control moved for ~2 s (2.4); NO HOST */
UI_SMALL static void lnp_ctl_draw(void)
{
    char b[24], nm[13], vt[13], xb[40];
    const char *ex = lnp_ctl_x0 && fm1_ms - (lnp_ctl_x0 & ~1u) < 5000u ? xb : LNP_CTL_EXIT;   /* (2.5: at
                                                          * power-on only) */
    uint32_t us = (uint32_t)lnp_dirty(), ms = ui.msg_t != 0;   /* (2.5, UX S2: something not saved here; a message) */
    int32_t bar = -1;
    uint32_t ccl = 0, cv = lnp_ctl_cview(nm, vt, &bar, &ccl);
    uint32_t h = lnp_ctl_hosted(), sig, i, t = lnp_ctl_touch_t && fm1_ms - (lnp_ctl_touch_t & ~1u) < 2000u &&
                                               !(lnp_ctl_vt && fm1_ms - (lnp_ctl_vt & ~1u) < 2100u);   /* (2.4: a
                                                          * receiver with VALUE: its TEXT 5 not shown after) */
    str_cpy(xb, lnp_bname(B_HOME), sizeof xb);           /* ("PATCH + PARA: SYNTH", as printed) */
    str_cpy(xb + str_len(xb), " + ", 4);
    str_cpy(xb + str_len(xb), lnp_bname(B_SAVE), 12);
    str_cpy(xb + str_len(xb), ": SYNTH", 8);
    sig = us << 30 | ms << 29 | (uint32_t)(ex[0] != 0) << 28 | h | t << 1 | (uint32_t)lnp_ctl_bank << 2 |
          (uint32_t)(lnp_ctl_oct + 3) << 3 | cv << 7;
    if (cv) {
        sig = (sig ^ (uint32_t)bar * 2654435761u ^ ccl << 20 ^ (uint32_t)lnp_ctl_tk << 12) * 16777619u;
        for (i = 0; nm[i]; i++)
            sig = (sig ^ (uint8_t)nm[i]) * 16777619u;
        for (i = 0; vt[i]; i++)
            sig = (sig ^ (uint8_t)vt[i]) * 16777619u;
    }
    for (i = 0; i < sizeof lnp_ctl_txt; i++)
        sig = (sig ^ (uint8_t)((const char *)lnp_ctl_txt)[i]) * 16777619u;
    for (i = 0; i < sizeof lnp_ctl_st; i++)
        sig = (sig ^ lnp_ctl_st[i]) * 16777619u;
    for (i = 0; ms && ui.msg[i]; i++)
        sig = (sig ^ (uint8_t)ui.msg[i]) * 16777619u;
    sig &= 0x7FFFFFFFu;                                  /* (2.5: bit 0 of lnp_ctl_sig is the host's: 31 bits kept) */
    if (sig == lnp_ctl_sig >> 1 && !ui.force && !lnp_ctl_new)
        return;
    lnp_ctl_sig = sig << 1 | (lnp_ctl_sig & 1u), lnp_ctl_new = 0;
    if (cv != lnp_ctl_cvp)                               /* (2.4: one view to the other, the middle cleared) */
        lcd_fill(0, 30, 240, 180, C_BLACK), lnp_ctl_cvp = (uint8_t)cv;
    str_cpy(b, lnp_ctl_name, 13);
    str_cpy(b + str_len(b), " Controls", 10);
    draw_text_box(0, 4, 240, &FONT_S, b, C_GRAY, 1);     /* (2.4, Jim: "LIVEnPERF Controls"; was CONTROLLER) */
    lcd_fill(229, 9, 6, 6, us ? RGB(255, 60, 60) : C_BLACK);
    if (!cv) {                                           /* (2.5, Port) NOT SAVED at the host (STATE's flags bit 5): its
                                                          * header's red mark, over the end of the bank's name; the row
                                                          * in three pieces, so it does not blink as the beat goes by */
        int32_t x = 120 + text_w(&FONT_L, lnp_ctl_txt[0]) / 2;
        x = x > 230 ? 230 : x;
        lcd_fill(0, 62, (uint32_t)x, 6, C_BLACK);
        lcd_fill((uint32_t)x, 62, 6, 6, h && !t && (lnp_ctl_st[5] & 32u) ? RGB(255, 60, 60) : C_BLACK);
        lcd_fill((uint32_t)x + 6u, 62, 234u - (uint32_t)x, 6, C_BLACK);
    }
    if (cv) {
        lnp_ctl_cdraw(nm, vt, bar, ccl);
    } else if (!h) {
        draw_text_box(0, 70, 240, &FONT_L, "CONTROL STATE", C_WHITE, 1);   /* (2.4, Jim: this screen shows each
                                                          * control moved; was NO HOST) */
        draw_text_box(0, 120, 240, &FONT_S, "MOVE ANY CONTROL", C_GRAY, 1);
        draw_text_box(0, 150, 240, &FONT_S, "", C_GRAY, 1);
        draw_text_box(0, 180, 240, &FONT_S, ex, C_GRAY, 1);   /* (2.3, QA: the way out said) */
    } else if (t) {
        draw_text_box(0, 70, 240, &FONT_L, lnp_ctl_txt[5], C_WHITE, 1);
        draw_text_box(0, 120, 240, &FONT_S, "", C_GRAY, 1);
        draw_text_box(0, 150, 240, &FONT_S, "", C_GRAY, 1);
        draw_text_box(0, 180, 240, &FONT_S, ex, C_GRAY, 1);
    } else {
        uint32_t bpm = (uint32_t)lnp_ctl_st[0] << 7 | lnp_ctl_st[1], fl = lnp_ctl_st[5];
        draw_text_box(0, 70, 240, &FONT_L, lnp_ctl_txt[0][0] ? lnp_ctl_txt[0] : "-", C_WHITE, 1);
        str_cpy(b, lnp_ctl_txt[4], sizeof b);
        str_cpy(b + str_len(b), b[0] ? "  " : "", 3);
        str_cpy(b + str_len(b), lnp_ctl_txt[1], sizeof b - str_len(b));
        draw_text_box(0, 120, 240, &FONT_S, b, C_HI, 1);
        fmt_int(b, (int32_t)bpm);
        str_cpy(b + str_len(b), lnp_ctl_st[2] ? " BPM  SHOW" : " BPM  REH", 11);
        draw_text_box(0, 150, 240, &FONT_S, b, C_GRAY, 1);
        b[0] = 0;
        str_cpy(b, fl & 1u ? "PLAY " : "", sizeof b);
        str_cpy(b + str_len(b), fl & 4u ? "PCH " : "", 5);
        str_cpy(b + str_len(b), fl & 8u ? "DRP " : "", 5);
        str_cpy(b + str_len(b), fl & 16u ? "LAT" : "", 4);
        draw_text_box(0, 180, 240, &FONT_S, b[0] ? b : ex, b[0] ? C_HI : C_GRAY, 1);   /* (nothing on: the
                                                          * way out) */
    }
    if (ms) {                                            /* (its 2 s, over the last line) */
        draw_text_box(0, 214, 240, &FONT_S, ui.msg, C_AMB, 1);
        return;
    }
    str_cpy(b, lnp_ctl_bank ? "FADERS B  OCT " : "FADERS A  OCT ", sizeof b);
    if (lnp_ctl_oct > 0)
        str_cpy(b + str_len(b), "+", 2);
    fmt_int(b + str_len(b), lnp_ctl_oct);
    draw_text_box(0, 214, 240, &FONT_S, b, C_GRAY, 1);
}
