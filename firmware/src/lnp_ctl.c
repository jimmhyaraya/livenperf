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
 *   K2..K8 by their role  the MIDI remote's factory CCs: PAGES 86, ALGORITHM 88, LEVELS 87, KNOB 1-4 116-119, relative
 *   the faders            CC 41..44 (bank A), 45..48 (bank B), 0..127, channel 16; FADER BANK changes the bank here
 *   the buttons           the FM-1 button BUTTON MAP gives each: the remote's CC 102..115 (127 down, 0 up); < > not
 *                         taught: CC 90, 91; KNOB BANK + FADER BANK (the pads' mode): CC 92
 *   the pedal             CC 23 (the PEDAL map's PART+), 127 down, 0 up
 *   HELLO                 F0 7D 4C 50 07 01 <1 Pro, 2 Elite> F7 every 2 s
 * and takes F0 7D 4C 50 <cmd> ... F7 (editor.c ed_service): 01 PAD, 02 PADS (pad 0 bottom left, r g b 0..127), 03
 * BUTTON, 04 BUTTONS (15 lights: the FM-1's buttons in the remote's order, as BUTTON MAP puts them here, then PLAY's
 * red; 0 off, 1 glow, 2 mid, 3 lit, 4 blink), 05
 * TEXT (field 0 song, 1 sound, 2 level/page, 3 message, 4 the sound in the list, 5 the control touched), 06 STATE, 07 HELLO,
 * (2.4) 09 the wheels' calibration (their rest, ends; OCTAVE+ takes each step). Every other
 * MIDI message is ignored. Without the receiver (nothing from it in 5 s): NO HOST, the pads a dim fixed palette; a pad or
 * a button down is lit whatever. HOME + SAVE (PATCH + PARA) held 2 s: back to SYNTH */
#define LNP_CTL_CH 15u
#define LNP_CTL_PAD0 36u
#define SMK_BTN_SEQ_PLAY 16u                             /* (smk_input.h: button 16, its LED two-colour, 18 the red) */
#define SMK_LED_PLAY_RED 18u
#define LNP_CTL_HOLD 2000u
#define LNP_CTL_HOST 5000u
#define LNP_CTL_EXIT "HOLD PATCH+PARA: SYNTH"          /* (2.3, QA mal-uso: CONTROL's only way out, said; 22 letters) */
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
static uint16_t lnp_ctl_ped0, lnp_ctl_pb;
static uint32_t lnp_ctl_ped_t, lnp_ctl_pb_t;
static uint8_t lnp_ctl_at[SMK_NPAD], lnp_ctl_wc;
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

UI_SMALL static void lnp_ctl_cc(uint32_t cc, uint32_t v) { lnp_ui_midi(0x0Bu | (0xB0u | LNP_CTL_CH) << 8 | (cc & 127u) << 16 | (v & 127u) << 24); }
UI_SMALL static void lnp_ctl_hello(void)                 /* F0 7D 4C 50 07 01 model F7: three packets */
{
    lnp_ui_midi(0x04u | 0xF0u << 8 | 0x7Du << 16 | 0x4Cu << 24);
    lnp_ui_midi(0x04u | 0x50u << 8 | 0x07u << 16 | 0x01u << 24);
    lnp_ui_midi(0x06u | LNP_CTL_MODEL << 8 | 0xF7u << 16);
    lnp_ctl_hello_t = fm1_ms;
}
UI_SMALL static int lnp_ctl_hosted(void) { return lnp_ctl_host_t && fm1_ms - (lnp_ctl_host_t & ~1u) < LNP_CTL_HOST; }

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
        if (lnp_any_snd_edited())                        /* (2.3.1, QA L231-6: what is not kept, said going in; kept in */
            ui_message("PRESET NOT STORED");             /* RAM for SYNTH) */
        else if (lnp_unsaved())
            ui_message("BANK NOT SAVED");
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
            if (panel.btn[i] < FM1_NBTN && ((lnp_ctl_btn >> panel.btn[i]) & 1u))
                lnp_ctl_cc(102u + i, 0u);
        if (lnp_ctl_pb != 8192u && lnp_ctl_pb)
            lnp_ui_midi(0x0Eu | 0xE0u << 8 | 64u << 24), lnp_ctl_pb = 8192u;
        if (lnp_ctl_mw)
            lnp_ui_midi(0x0Bu | 0xB0u << 8 | 1u << 16), lnp_ctl_mw = 0;
        memset(lnp_ctl_at, 0, sizeof lnp_ctl_at);
    }
    lnp_ctl_btn = fm1_in.buttons, lnp_ctl_combo_t = 0, lnp_ctl_host_t = 0, lnp_ctl_new = 1;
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
        lnp_ctl_hello();                                 /* (the receiver's: ours back, and it sends everything) */
    } else if (c == 9u) {
        lnp_ctl_wc = 1;                                  /* (2.4) the wheels' calibration, from lnp_ctl_poll */
    }
    ui.force = 1;
    return 1;
}

/* the UI side, every pass of ui_input: the buttons and the knobs */
UI_SMALL static void lnp_ctl_input(void)
{
    static const uint8_t ROLE_CC[7] = {86, 88, 87, 116, 117, 118, 119};   /* SELECT (PAGES), ALGORITHM, PRESETS (LEVELS), KNOB 1-4 */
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
    for (id = 0; ch && id < FM1_NBTN; id++) {
        uint32_t dn = (cur >> id) & 1u;
        if (!((ch >> id) & 1u))
            continue;
        for (k = 0; k < NB && panel.btn[k] != id; k++)
            ;
        if (k < NB) {                                    /* an FM-1 button: the remote's CC */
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
    for (e = 0; e < FM1_NENC; e++) {
        if (!(s = fm1_enc_take(e)))
            continue;
        if (e == smk_master_enc % FM1_NENC) {
            s *= smk_master_dir;
            k = 89u;
        } else {
            for (r = 0; r < 7u && panel.enc[r] != e; r++)
                ;
            if (r == 7u)
                continue;
            s *= panel.dir[r];
            k = ROLE_CC[r];
        }
        s = clamp(s, -63, 63);
        lnp_ctl_cc(k, s < 0 ? (uint32_t)(128 + s) : (uint32_t)s);
    }
}

/* the main loop, every frame (lnp_smk_poll): the faders, the pressure, the wheels, the pedal, HELLO */
UI_SMALL static void lnp_ctl_poll(void)
{
    uint32_t f, p, v, d;
    if (lnp_ctl_wc) {                                    /* (2.4, SysEx 09: the wheels taught here, its screens; the
                                                          * wheels sent as they rest after) */
        lnp_ctl_wc = 0;
#ifndef LNP_NO_CALIB
        lnp_wheels_only();
#endif
        lnp_ctl_new = 1;
    }
    for (f = 0; f < 4u; f++)
        if ((v = fm1_in.fader[f]) != lnp_ctl_fad[f]) {
            lnp_ctl_fad[f] = (uint8_t)v;
            lnp_ctl_cc(41u + 4u * lnp_ctl_bank + f, v);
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
        }
        if ((v = (uint32_t)clamp(perf_modw, 0, 127)) != lnp_ctl_mw) {
            lnp_ctl_mw = (uint8_t)v;
            lnp_ui_midi(0x0Bu | 0xB0u << 8 | 1u << 16 | v << 24);
        }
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

/* the screen (lnp_on_draw's first): what the receiver says, big; the control touched for ~2 s; NO HOST */
UI_SMALL static void lnp_ctl_draw(void)
{
    char b[24];
    uint32_t h = lnp_ctl_hosted(), sig, i, t = lnp_ctl_touch_t && fm1_ms - (lnp_ctl_touch_t & ~1u) < 2000u;
    sig = h | t << 1 | (uint32_t)lnp_ctl_bank << 2 | (uint32_t)(lnp_ctl_oct + 3) << 3;
    for (i = 0; i < sizeof lnp_ctl_txt; i++)
        sig = (sig ^ (uint8_t)((const char *)lnp_ctl_txt)[i]) * 16777619u;
    for (i = 0; i < sizeof lnp_ctl_st; i++)
        sig = (sig ^ lnp_ctl_st[i]) * 16777619u;
    if (sig == lnp_ctl_sig >> 1 && !ui.force && !lnp_ctl_new)
        return;
    lnp_ctl_sig = sig << 1 | (lnp_ctl_sig & 1u), lnp_ctl_new = 0;
    draw_text_box(0, 4, 240, &FONT_S, "CONTROLLER", C_GRAY, 1);
    if (!h) {
        draw_text_box(0, 70, 240, &FONT_L, "NO HOST", C_WHITE, 1);
        draw_text_box(0, 120, 240, &FONT_S, "CONNECT USB OR TRS", C_GRAY, 1);
        draw_text_box(0, 150, 240, &FONT_S, "", C_GRAY, 1);
        draw_text_box(0, 180, 240, &FONT_S, LNP_CTL_EXIT, C_GRAY, 1);   /* (2.3, QA: the way out said) */
    } else if (t) {
        draw_text_box(0, 70, 240, &FONT_L, lnp_ctl_txt[5], C_WHITE, 1);
        draw_text_box(0, 120, 240, &FONT_S, "", C_GRAY, 1);
        draw_text_box(0, 150, 240, &FONT_S, "", C_GRAY, 1);
        draw_text_box(0, 180, 240, &FONT_S, LNP_CTL_EXIT, C_GRAY, 1);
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
        draw_text_box(0, 180, 240, &FONT_S, b[0] ? b : LNP_CTL_EXIT, b[0] ? C_HI : C_GRAY, 1);   /* (nothing on: the
                                                          * way out) */
    }
    str_cpy(b, lnp_ctl_bank ? "FADERS B  OCT " : "FADERS A  OCT ", sizeof b);
    if (lnp_ctl_oct > 0)
        str_cpy(b + str_len(b), "+", 2);
    fmt_int(b + str_len(b), lnp_ctl_oct);
    draw_text_box(0, 214, 240, &FONT_S, b, C_GRAY, 1);
}
