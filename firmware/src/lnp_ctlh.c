/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF 2.0: an SMK-37 in CONTROL mode (lnp_ctl.c) heard here, any board (the VIBE, an FM-1, an SMK in SYNTH). The
 * contract: vibe/contrato-smk-controlador-core-es.txt, lnp_ctl.c's header. While its HELLO comes (F0 7D 4C 50 07 ...,
 * over USB, or the TRS jack's: midi_uart.c LNP_UM_HELLO), at most 5 s apart, channel 16 is the controller's, whatever
 * GLO says, and nothing saved changes:
 *   notes 36..51         the pads (pad 0 bottom left): lnp_pads.c's modes where the board has them (LNP_PADS), else
 *                        the white keys F3..G5 as the FM-1's own (keyboard_block: lnp_ctlh_kb)
 *   poly aftertouch      their pressure (LNP_PADS)
 *   CC 102..115          the FM-1's buttons, the remote's order (lnp_seq.c lnp_rmt_btn): holds and layers as the panel's
 *   CC 86 / 87 / 88      SELECT (PAGES), PRESETS (LEVELS), ALGORITHM; CC 116..119 KNOB 1-4: relative, two's complement
 *   CC 89                MASTER, relative (ed_master, as the editor's LIVE page: until the unit's own knob turns)
 *   CC 90 / 91           < >: on STAGE and in Show the previous / next song, elsewhere a page (as the SMK's own)
 *   CC 92                the pads' mode (STAGE -> PLAY -> SOUNDS -> SONG+TRACKS; LNP_PADS)
 *   CC 41..48            the faders, A1..B4: GLO > FADERS (LNP_FADERS), picked up where the value is
 *   CC 49..56            (2.5, Port) the same slots, relative: an endless knob of another make, from the level as it is
 *   CC 23                the pedal: REH a press the next part; SHOW let go before 1 s the next part, held 1 s the next song
 * Any other controller, no HELLO: the pads (their pressure) and CC 41..48 only, where channel 16 is nobody's in GLO >
 * MIDI (lnp_seq.c lnp_ctlh_any). Without LNP_FADERS (the FM-1) CC 41..48 are the table as it comes: lnp_ctlh_fader.
 * Channel 1 (the keys, the wheels) is the PLAY channel's as any keyboard's. Back to the SMK (USB only, ed_service's
 * time, as STATE's pushes: lnp_ctlh_out), changes only, at most 30 messages a second, all again at its HELLO and every
 * 2 s: 02 PADS (the colours, 0..127), 04 BUTTONS (15 levels: the B_* order, then PLAY's red), 06 STATE, 05 TEXT (0 song,
 * 1 sound, 2 the screen, 3 the message, 4 the sound's place in the list "3/9" (2.0; was the track), 5 the control
 * touched, (2.5) 6 the bank cued, empty for none); 07 HELLO once, when it is first heard; (2.4) 0A VALUE, the control
 * moved (MASTER, KNOB 1-4): its id there, 0..127 in its range, bipolar, "NAME|TEXT", before TEXT 5 (which an SMK before 2.4 shows);
 * (2.5) CC 49..56's too. (2.5) STATE's flags bit 5: NOT SAVED. HELLO's model: 1, 2 an SMK-37; another number, another
 * make translated to this contract (lnp-host): the messages do not say SMK */
#define LNP_CH_HOST 5000u
#define LNP_CH_NL (NB + 1u)
static const uint8_t LNP_CH_PAL[NTRK][3] = {{40, 124, 255}, {30, 204, 112}, {255, 198, 24}, {255, 98, 26}};
static volatile uint32_t lnp_ctlh_t;                     /* the last HELLO (fm1_ms | 1; 0 none) */
#define LNP_CH_AGO(t) ((fm1_ms - ((t) & 0xFFFFFEu)) & 0xFFFFFFu)
static uint8_t lnp_ctlh_hi, lnp_ctlh_pdn, lnp_ctlh_plong, lnp_ctlh_rr;
static uint32_t lnp_ctlh_pt, lnp_ctlh_ot, lnp_ctlh_rt;
static uint8_t lnp_ctlh_lvl[LNP_CH_NL];                  /* the buttons' lights now (lnp_ctlh_leds) */
static uint8_t lnp_ctlh_rgb[16][3];                      /* the pads' colours now, by pad number (without LNP_PADS) */
static uint8_t lnp_ctlh_s_rgb[16][3], lnp_ctlh_s_lvl[LNP_CH_NL], lnp_ctlh_s_st[8];   /* as sent */
static char lnp_ctlh_s_txt[7][21];
static uint16_t lnp_ctlh_due;                            /* what goes again: 1 PADS, 2 BUTTONS, 4 STATE, 8 << n TEXT n
                                                          * (0..4, 6; 5 only when touched: lnp_ctlh_m5d) */
static uint8_t lnp_ctlh_mdl = 1u;                        /* (2.5, Port) the model of its last HELLO by USB (1, 2: an SMK) */
static char lnp_ctlh_msg5[21], lnp_ctlh_lastmsg[sizeof ui.msg];   /* TEXT 5, and the message last seen */
static uint32_t lnp_ctlh_m5t, lnp_ctlh_m5s;               /* (when it was made from a message; sent) */
static uint8_t lnp_ctlh_m5d;                             /* TEXT 5 to send (it shows ~2 s there, so only when touched) */
static uint8_t lnp_ctlh_fr;                              /* (2.4, QA M1-R) STAGE's KNOB 1-4 whose message last went: id + 1 */
static char lnp_ctlh_ftm[13];                            /* (QA B-11) its words, its value then */
static uint8_t lnp_ctlh_fv;
static uint8_t lnp_ctlh_va[3u + 21u], lnp_ctlh_vn;      /* (2.4) VALUE to send: id, 0..127, flags, "NAME|TEXT"; its length */
/* the control moved, its VALUE (lnp_ctl.c's ids: 0 MASTER, 1 + the encoder, EN_SELECT..EN_K4): v from lo..hi (bipolar
 * where it goes both ways), nm up to 12 letters, tx after it, 20 in all */
UI_SMALL static void lnp_ctlh_val(uint32_t id, int32_t v, int32_t lo, int32_t hi, const char *nm, const char *tx)
{
    char *t = (char *)lnp_ctlh_va + 3;
    uint32_t k;
    if (hi <= lo)
        hi = lo + 1;
    lnp_ctlh_va[0] = (uint8_t)id;
    lnp_ctlh_va[1] = (uint8_t)((clamp(v, lo, hi) - lo) * 127 / (hi - lo));
    lnp_ctlh_va[2] = (uint8_t)(lo < 0 && hi > 0);
    str_cpy(t, nm, 13);
    k = str_len(t);
    t[k++] = '|';
    str_cpy(t + k, tx, 21u - k);
    lnp_ctlh_vn = (uint8_t)(3u + str_len(t));
}

static uint32_t lnp_ctlh_trs;                            /* the TRS jack's last HELLO (fm1_ms | 1; one way: nothing goes back) */
/* hosted: 0 no, 1 by USB, 2 by the TRS jack (QA, coordinator 16-dic: channel 16 is the controller's only from the
 * input its HELLO came by, lnp_seq.c lnp_ctlh_msg) */
static int lnp_ctlh_hosted(void)
{
    uint32_t t = lnp_ctlh_t;
#ifdef LNP_UM_HELLO
    static uint8_t seen;
    if (lnp_um_hello != seen)                            /* (midi_uart.c counts them) */
        seen = lnp_um_hello, lnp_ctlh_trs = fm1_ms | 1u;
#endif
    if (LNP_CTL_ON())
        return 0;
    if (t && fm1_ms - (t & ~1u) < LNP_CH_HOST)
        return 1;                                        /* (USB first: both cables in, it stays put) */
    t = lnp_ctlh_trs;
    return t && fm1_ms - (t & ~1u) < LNP_CH_HOST ? 2 : 0;
}

/* the audio side (lnp_ctlh_msg, lnp_on_show_msg's first): lnp_seq.c, with the remote it shares */

/* SysEx F0 7D 4C 50 cmd ... F7 (without F0 / F7), editor.c ed_service (the SMK's: lnp_ctl.c, in SYNTH): 1 ours */
static int lnp_ctlh_frame(const uint8_t *p, uint32_t n)
{
    if (n < 4u || p[0] != 0x7Du || p[1] != 0x4Cu || p[2] != 0x50u)
        return 0;
    if (p[3] == 7u && n >= 6u && p[5] >= 1u && !LNP_CTL_ON()) {   /* a HELLO (model 1, 2 an SMK's): all again */
        if (!lnp_ctlh_hosted())
            lnp_ctlh_hi = 1;                             /* (ours back once: its reply is not answered, no ping-pong) */
        lnp_ctlh_t = fm1_ms | 1u, lnp_ctlh_mdl = p[5];
        lnp_ctlh_due = 0xFFFFu;
    }
    return 1;
}

/* the main loop (lnp_poll): connected or gone, then what the audio side left */
static uint32_t lnp_ctlh_isqrt(uint32_t x)
{
    uint32_t r = 0, b = 1u << 30;
    while (b > x)
        b >>= 2;
    for (; b; b >>= 2)
        if (x >= r + b)
            x -= r + b, r = (r >> 1) + b;
        else
            r >>= 1;
    return r;
}
UI_SMALL static void lnp_ctlh_input(void)
{
    uint32_t h = (uint32_t)lnp_ctlh_hosted(), ev, f, i;
    int32_t m;
    if (h != lnp_ctlh_on) {
        uint32_t md = lnp_ctlh_mdl;                      /* (2.5, Port: the model of the one that comes, or that went) */
#ifdef LNP_UM_HELLO
        if ((h ? h : lnp_ctlh_on) == 2u)
            md = lnp_um_hm;
#endif
        lnp_ctlh_on = (uint8_t)h;
        f = irq_save();
        lnp_ctlh_ev = 0, lnp_ctlh_mst = 0, lnp_ctlh_kb = 0, lnp_ctlh_hit = 0, lnp_ctlh_touch = 0;   /* (gone: the white keys it held let go) */
        for (i = 0; i < 8u; i++)
            lnp_ctlh_fad[i] = 0, lnp_ctlh_frl[i] = 0;
        for (i = 0; i < NB; i++)                         /* (Auditor M1: its buttons and pads let go too, their own */
            if ((lnp_ctlh_bt >> i) & 1u)                 /* release lost with it: a held FX / HOME, a PLAY pad's note) */
                lnp_rmt_btn(i, 0);
#if LNP_PADS
        for (i = 0; i < 16u; i++)
            if ((lnp_ctlh_pd >> i) & 1u)
                lnp_pad_in(i, 0);
#endif
        lnp_ctlh_bt = 0, lnp_ctlh_pd = 0;
        if (!h)                                          /* (2.5, QA M-10) its keys and wheels, channel 1: a cable out */
            lnp_midi_panic(0, 123u), lnp_midi_rac(0);    /* with one held left the note on, or the unit out of tune */
        irq_restore(f);
        lnp_ctlh_pdn = 0, lnp_ctlh_due = 0xFFFFu;
#if LNP_FADERS
        lnp_fsig = ~0u;                                  /* (its faders caught again) */
#endif
        if (md == 1u || md == 2u)
            ui_message(h ? "SMK CONTROLLER" : "SMK CONTROLLER GONE");
        else                                             /* (2.5, Port) another make */
            ui_message(h ? "CONTROLLER ON" : "CONTROLLER GONE");
        ui.force = 1;
    }
    for (i = 0; i < 8u; i++) {                           /* (hosted or not: lnp_seq.c lnp_ctlh_any) */
        uint32_t v = lnp_ctlh_fad[i];
        if (!(v & 0x80u))
            continue;
        lnp_ctlh_fad[i] = 0;
#if LNP_FADERS
        lnp_fader_in(LNP_FD_MIDI + i, v & 127u);
        if (h)
            lnp_ctlh_touch = ((fm1_ms | 1u) & 0xFFFFFFu) | 0xFEu << 24;
#endif
    }
    if (!h)
        return;
    f = irq_save();
    ev = lnp_ctlh_ev, lnp_ctlh_ev = 0;
    m = lnp_ctlh_mst, lnp_ctlh_mst = 0;
    irq_restore(f);
    for (i = 0; i < 2u; i++) {                           /* < > (lnp_smk.c's, BUTTON MAP's default) */
        if (!((ev >> i) & 1u) || ui.menu)
            continue;
        if (lnp_stage || lnp_show) {
            lnp_nsv_touch(LNP_NS_CTLH(i));              /* (2.1, S21-10 / S21-11: NOT SAVED, the same one answers) */
            lnp_nsv_src = LNP_NS_CTLH(i);
            lnp_song_dir(i ? 1 : -1);
            lnp_nsv_src = 0;                             /* (2.2, Auditor L3 of 2.1) */
            lnp_show_list = 0;
        } else {
            uint32_t r = lnp_lists_pages_role();
            fm1_irq_off();                               /* (2.1, risks R4: lnp_rsteps is the audio side's too, as */
            lnp_rmt_steps(r, i ? 1 : -1);                /* lnp_smk.c's < >: a step never lost; 2.1: the pages' step, on
                                                         * the lists the banks' wheel's, lnp_stage.c lnp_lists_wheel) */
            fm1_irq_on();
        }
    }
#if LNP_PADS
    if (ev & 4u)
        lnp_pads_mode_next();
#endif
    if (ev & 8u) {                                       /* the pedal (lnp_smk.c lnp_smk_pedal's) */
        lnp_ctlh_pdn = 1, lnp_ctlh_plong = 0, lnp_ctlh_pt = fm1_ms;
        lnp_nsv_touch(LNP_NS_CTLH(8u));                 /* (2.1, S21-10: its pedal, as a pedal) */
        lnp_nsv_src = LNP_NS_CTLH(8u);
        if (!lnp_show)
            lnp_scene_step(1);
        lnp_nsv_src = 0;                                 /* (2.2, Auditor L3 of 2.1: not left for another control) */
    }
    if (ev & 16u) {
        if (lnp_ctlh_pdn && lnp_show && !lnp_ctlh_plong)
            lnp_scene_step(1);
        lnp_ctlh_pdn = 0;
    }
    if (lnp_ctlh_pdn && lnp_show && !lnp_ctlh_plong && fm1_ms - lnp_ctlh_pt >= 1000u) {
        lnp_ctlh_plong = 1;
        lnp_step(1);                                     /* held 1 s in SHOW: the next song */
    }
    if (m) {                                             /* MASTER: from where it is now, as the editor's LIVE page */
        int32_t v = ed_master ? ((int32_t)ed_master - 1) * 127 / 126
                              : (int32_t)(lnp_ctlh_isqrt(song.master_q12 << 8) * 127u / 1023u);
        char b[8];
        for (v = clamp(v + m, 0, 127); v > 0 && v < 127 && ed_master == (uint8_t)(1 + v * 126 / 127); )
            v += m < 0 ? -1 : 1;                         /* (2.5: 127 levels, 128 values: on to the next one, else a step
                                                          * up at a time stayed where it was; as lnp_fader_rel) */
        ed_master_k = 0xFFFFu;
        ed_master = (uint8_t)(1 + v * 126 / 127);
        fmt_int(b, v * 100 / 127);
        str_cpy(b + str_len(b), "%", 2);
        ui_say("MASTER ", b);
        lnp_ctlh_val(0, v, 0, 127, "MASTER", b);       /* (2.4) */
        lnp_ctlh_touch = ((fm1_ms | 1u) & 0xFFFFFFu) | 0xFFu << 24;
    }
#if LNP_FADERS
    for (i = 0; i < 8u; i++) {                           /* (2.5, Port) the levels by an endless knob: its slot moved from */
        char b[24];                                      /* where it is; back, TEXT 5 as a fader's and its VALUE */
        uint32_t k, sp = 0;
        int32_t v;
        if (!lnp_ctlh_frl[i])
            continue;
        f = irq_save();                                  /* (no step of the audio side's lost between the two) */
        m = lnp_ctlh_frl[i], lnp_ctlh_frl[i] = 0;
        irq_restore(f);
        if ((v = lnp_fader_rel(i, m)) < 0)
            continue;                                    /* (OFF, or a KNOB n with no parameter on this page) */
        str_cpy(b, ui.msg, sizeof b);                    /* ("PRST LEVEL 62%": the name, the value) */
        for (k = 0; b[k]; k++)
            if (b[k] == ' ')
                sp = k;
        b[sp] = 0;
        lnp_ctlh_val(8u + i, v, 0, 127, b, b + sp + 1u);
        lnp_ctlh_touch = ((fm1_ms | 1u) & 0xFFFFFFu) | 0xFEu << 24;
    }
#endif
}

/* ui_leds (lnp_stage.c lnp_on_leds' last): the buttons' lights by the FM-1 button, three levels; the pads without
 * LNP_PADS, the white keys as lnp_pads.c lights them */
#if BOARD_SMK37
#define LNP_CH_LIT(l, id) ((id) < LED_BUF && (l)[id])
#else
#define LNP_CH_LIT(l, id) ((id) < sizeof led_pos && led_pos[id] != 0xFFu && (((l)[led_pos[id] >> 3] >> (led_pos[id] & 7u)) & 1u))
#endif
UI_SMALL static void lnp_ctlh_leds(const uint8_t *nl, const uint8_t *dl, const uint8_t *bl)
{
    uint32_t k, id;
    if (!lnp_ctlh_on)
        return;
    for (k = 0; k < NB; k++) {
        id = panel.btn[k];
        lnp_ctlh_lvl[k] = (uint8_t)(LNP_CH_LIT(nl, id) ? 3u : LNP_CH_LIT(dl, id) ? 2u : LNP_CH_LIT(bl, id) ? 1u : 0u);
    }
    if (lnp_pled)                                        /* PLAY with the beat (lnp_seq.c lnp_pled_blk): not sampled at */
        lnp_ctlh_lvl[B_PLAY] = 4u;                       /* 30 a second (it came out 0 1 2 at random): the SMK's own */
                                                         /* even blink (coordinator, 16-dic, QA C1) */
    lnp_ctlh_lvl[NB] = (uint8_t)(song.playing && SONG_REC ? 3u : 0u);   /* (PLAY's red: recording) */
#if !LNP_PADS
    {
        const uint8_t *c = LNP_CH_PAL[0];                /* (2.0 "sounds": one colour, no tracks) */
        for (k = 0; k < 16u; k++) {
            uint32_t sh = 0;
            id = LED_KEY(LNP_CH_WHITE[grid_keys_on() ? k ^ 8u : k]);   /* (2.5: the GRID in reading order) */
            if (LNP_CH_LIT(nl, id))
                sh = 1u;
            else if (LNP_CH_LIT(dl, id))
                sh = 4u;
            if (sh)
                lnp_ctlh_rgb[k][0] = (uint8_t)(c[0] >> sh), lnp_ctlh_rgb[k][1] = (uint8_t)(c[1] >> sh),
                lnp_ctlh_rgb[k][2] = (uint8_t)(c[2] >> sh);
            else
                lnp_ctlh_rgb[k][0] = lnp_ctlh_rgb[k][1] = lnp_ctlh_rgb[k][2] = LNP_CH_LIT(bl, id) ? 5u : 0u;
        }
    }
#endif
}

/* editor.c ed_service, after STATE's pushes: one message at a time, 33 ms apart, while USB is up and has room */
static void lnp_ctlh_text(uint32_t f, char *b)           /* TEXT field f now, b holds 21 */
{
    uint32_t at;
    b[0] = 0;
    switch (f) {
    case 0:
        if (lnp_cur < LNP_SONGS)
            lnp_name(lnp_cur, b);
        break;
    case 1: trk_short_name(song.sel % NTRK, b); break;
    case 2: str_cpy(b, lnp_sv_screen(), 21); break;
    case 3:
        if (ui.msg_t)
            str_cpy(b, ui.msg, 21);
        break;
    case 4:                                              /* (2.0) the chosen sound in the list: "3/9" */
        at = lnp_place != LNP_NONE ? lnp_list_pos(lnp_place) : LNP_NONE;
        if (lnp_cur < LNP_SONGS && at != LNP_NONE) {
            fmt_int(b, (int32_t)at + 1);
            str_cpy(b + str_len(b), "/", 2);
            fmt_int(b + str_len(b), (int32_t)lnp_nsounds());
        }
        break;
    case 6:                                              /* (2.5, Port) the bank cued, SHOW's NEXT line; none: empty */
        if (lnp_cue < LNP_SONGS)
            lnp_name(lnp_cue, b);
        break;
    default: str_cpy(b, lnp_ctlh_msg5, 21); break;
    }
}
UI_SMALL static void lnp_ctlh_touched(void)              /* TEXT 5: what the controller's knob, fader, MASTER moved */
{
    static const char *const SK[4] = {"FILTER", "SPACE", "DUST", "PUNCH"};
    uint32_t t = lnp_ctlh_touch, r = t >> 24;
    const param_desc_t *d = 0;
    int16_t *vp = 0;
    char v[8];
    const char *u = "";
    char b[21], tm[13];
    int fresh = 0, stg = (lnp_stage || lnp_show) && r >= EN_K1 && r <= EN_K1 + 3u;
    if (ui.msg_t && memcmp(ui.msg, lnp_ctlh_lastmsg, sizeof ui.msg)) {
        memcpy(lnp_ctlh_lastmsg, ui.msg, sizeof ui.msg);
        if (t && LNP_CH_AGO(t) < 300u) {               /* (a message it made: MASTER's, a fader's) */
            str_cpy(lnp_ctlh_msg5, ui.msg, sizeof lnp_ctlh_msg5);
            lnp_ctlh_m5t = fm1_ms, lnp_ctlh_m5d = 1;
            if (!stg)
                return;
            fresh = 1;                                   /* (2.4, QA M1: STAGE's KNOB 1-4: VALUE with it, each step) */
            lnp_ctlh_fr = (uint8_t)(r + 1u);
        }
    }
    if (stg && !fresh && lnp_ctlh_fr == r + 1u && fm1_ms - lnp_ctlh_m5t < 1500u)
        return;                                          /* (QA M1-R: its message's VALUE stands; a VALUE without words
                                                          * after it showed "PUNCH 0%" over "PUNCH STUTTER") */
    if (!t || r < EN_K1 || r > EN_K1 + 3u || LNP_CH_AGO(t) > 1500u || (!fresh && fm1_ms - lnp_ctlh_m5t < 300u))
        return;                                          /* (KNOB 1-4: its parameter, while it turns) */
    str_cpy(b, lnp_ctlh_msg5, sizeof b);
    if (lnp_stage || lnp_show) {
        uint8_t s[LNP_SV_N];
        const char *m = ui.msg, *n = SK[r - EN_K1];
        lnp_sv_fill(s);
        tm[0] = 0;
        if (fresh) {                                     /* (the message's words, its knob's name off: "HP 2%", "LOOP 16") */
            while (*n && *m == *n)
                m++, n++;
            if (!*n)
                while (*m == ' ' || *m == ':')
                    m++;
            else
                m = ui.msg;
            str_cpy(tm, m, sizeof tm);
            str_cpy(lnp_ctlh_ftm, tm, sizeof lnp_ctlh_ftm);
            lnp_ctlh_fv = s[14u + r - EN_K1];
        } else if (r == EN_K1 || r == EN_K1 + 3u) {      /* (QA B-11: FILTER, PUNCH never without words: the same value, */
            if (lnp_ctlh_fr != r + 1u || s[14u + r - EN_K1] != lnp_ctlh_fv)   /* its words again (FILTER at its end); */
                return;                                  /* another, its message comes a frame later) */
            str_cpy(tm, lnp_ctlh_ftm, sizeof tm);
            str_cpy(lnp_ctlh_msg5, n, sizeof lnp_ctlh_msg5);
            str_cpy(lnp_ctlh_msg5 + str_len(lnp_ctlh_msg5), " ", 2);
            str_cpy(lnp_ctlh_msg5 + str_len(lnp_ctlh_msg5), tm, sizeof lnp_ctlh_msg5 - str_len(lnp_ctlh_msg5));
        } else {
            str_cpy(lnp_ctlh_msg5, SK[r - EN_K1], sizeof lnp_ctlh_msg5);
            str_cpy(lnp_ctlh_msg5 + str_len(lnp_ctlh_msg5), " ", 2);
            fmt_int(lnp_ctlh_msg5 + str_len(lnp_ctlh_msg5), s[14u + r - EN_K1]);
        }
        (void)v;                                         /* (2.4: FILTER -64..63 from its middle, the rest 0..127) */
        lnp_ctlh_val(r + 1u, r == EN_K1 ? (int32_t)s[14] - 64 : s[14u + r - EN_K1], r == EN_K1 ? -64 : 0,
                     r == EN_K1 ? 63 : 127, SK[r - EN_K1], tm);
        if (fresh)
            return;                                      /* (TEXT 5 already marked to go, VALUE with it) */
    } else {
        if (ui.menu)
            return;
        if (ui.home)
            d = home_param(r - EN_K1, &vp);
        else if (!LNP_PAGE(cur_page()))
            d = page_desc(cur_page(), r - EN_K1, &vp);
        if (!d || !vp || !d->label)
            return;
        param_format(d, *vp, v, &u);
        str_cpy(lnp_ctlh_msg5, d->label, sizeof lnp_ctlh_msg5);
        str_cpy(lnp_ctlh_msg5 + str_len(lnp_ctlh_msg5), " ", 2);
        str_cpy(lnp_ctlh_msg5 + str_len(lnp_ctlh_msg5), v, sizeof lnp_ctlh_msg5 - str_len(lnp_ctlh_msg5));
        str_cpy(lnp_ctlh_msg5 + str_len(lnp_ctlh_msg5), u, sizeof lnp_ctlh_msg5 - str_len(lnp_ctlh_msg5));
        {
            char tv[21];                                 /* (2.4) its value and unit, in its range */
            str_cpy(tv, v, sizeof tv);
            str_cpy(tv + str_len(tv), u, sizeof tv - str_len(tv));
            lnp_ctlh_val(r + 1u, *vp, d->min, d->max, d->label, tv);
        }
    }
    if (!str_eq(b, lnp_ctlh_msg5) || fm1_ms - lnp_ctlh_m5s > 1500u)   /* (a new value; or the same, touched again) */
        lnp_ctlh_m5d = 1;
    else
        lnp_ctlh_vn = 0;                                 /* (2.4: VALUE with it, only) */
}
static int lnp_ctlh_send(uint32_t cmd, const uint8_t *a, uint32_t na)   /* F0 7D 4C 50 cmd a F7, whole or not at all */
{
    uint8_t f[64];
    uint32_t i;
    if (na + 6u > sizeof f || so_w - so_r + (na + 8u) / 3u + 1u + 16u > SXQ)
        return 0;                                        /* (room kept for the editor's replies) */
    f[0] = 0xF0u, f[1] = 0x7Du, f[2] = 0x4Cu, f[3] = 0x50u, f[4] = (uint8_t)cmd;
    for (i = 0; i < na; i++)
        f[5u + i] = a[i] & 127u;
    f[5u + na] = 0xF7u;
    return ota_wire_send(f, na + 6u) == 0;
}
/* kind w (0 PADS, 1 BUTTONS, 2 STATE, 3.. TEXT w - 3), if it changed or is due: 1 sent */
UI_SMALL static int lnp_ctlh_one(uint32_t w)
{
    uint8_t a[48], s[LNP_SV_N];
    char b[21];
    uint32_t i, k;
    if (w == 0u) {
#if LNP_PADS
        lnp_pads_rgb(lnp_ctlh_rgb);
#endif
        for (i = 0; i < 16u; i++)
            for (k = 0; k < 3u; k++)
                a[i * 3u + k] = (uint8_t)(lnp_ctlh_rgb[i][k] >> 1);
        if ((!(lnp_ctlh_due & 1u) && !memcmp(a, lnp_ctlh_s_rgb, 48)) || !lnp_ctlh_send(2u, a, 48u))
            return 0;
        memcpy(lnp_ctlh_s_rgb, a, 48);
    } else if (w == 1u) {
        if ((!(lnp_ctlh_due & 2u) && !memcmp(lnp_ctlh_lvl, lnp_ctlh_s_lvl, LNP_CH_NL)) ||
            !lnp_ctlh_send(4u, lnp_ctlh_lvl, LNP_CH_NL))
            return 0;
        memcpy(lnp_ctlh_s_lvl, lnp_ctlh_lvl, LNP_CH_NL);
    } else if (w == 2u) {
        lnp_sv_fill(s);
        a[0] = (uint8_t)((uint32_t)song.g[G_BPM] >> 7), a[1] = (uint8_t)((uint32_t)song.g[G_BPM] & 127u);
        a[2] = (uint8_t)(lnp_show != 0), a[3] = (uint8_t)(lnp_place < 16u ? lnp_place : 127u), a[4] = s[18];
        a[5] = (uint8_t)((song.playing != 0) | (SONG_REC != 0u) << 1 | (lnp_pon != 0) << 2 | (lnp_drop != 0) << 3 |
                         (lnp_latch != 0) << 4 | (lnp_dirty() != 0) << 5);   /* (2.5, Port: NOT SAVED, the header's red
                                                          * mark; a peer before 2.5 looks at bits 0..4 only) */
        a[6] = s[8], a[7] = (uint8_t)(song.playing ? s[10] / 4u : 0u);   /* (the bar, the beat in it) */
        if ((!(lnp_ctlh_due & 4u) && !memcmp(a, lnp_ctlh_s_st, 8)) || !lnp_ctlh_send(6u, a, 8u))
            return 0;
        memcpy(lnp_ctlh_s_st, a, 8);
    } else {
        i = w - 3u;
        lnp_ctlh_text(i, b);
        if (i == 5u ? !lnp_ctlh_m5d || !b[0]
                    : (!((lnp_ctlh_due >> (3u + i)) & 1u) && !memcmp(b, lnp_ctlh_s_txt[i], str_len(b) + 1u)))
            return 0;
        a[0] = (uint8_t)i;
        k = str_len(b);
        memcpy(a + 1, b, k);
        if (!lnp_ctlh_send(5u, a, k + 1u))
            return 0;
        str_cpy(lnp_ctlh_s_txt[i], b, 21);
        if (i == 5u)
            lnp_ctlh_m5d = 0, lnp_ctlh_m5s = fm1_ms;
    }
    lnp_ctlh_due &= (uint16_t)~(w < 3u ? 1u << w : 8u << (w - 3u));
    return 1;
}
UI_SMALL static void lnp_ctlh_out(void)
{
    uint32_t j;
    if (lnp_ctlh_on != 1u || !usb.config) {              /* (by TRS: one way, nothing back; Auditor L-7: no VALUE left */
        lnp_ctlh_vn = 0;                                 /* for later, it would be old by then) */
        return;
    }
    if (fm1_ms - lnp_ctlh_ot < 33u)
        return;
    lnp_ctlh_touched();
    if (fm1_ms - lnp_ctlh_rt >= 2000u)                   /* (every 2 s all again: the SMK may have come back) */
        lnp_ctlh_rt = fm1_ms, lnp_ctlh_due = 0xFFFFu;
    if (lnp_ctlh_hi) {
        uint8_t a[3] = {1, 0, 1u | (LNP_FADERS ? 2u : 0u)};   /* (HELLO: version 1, model 0: a unit; 2.4 flags: bit 0 its
                                                          * knobs relative, an SMK in ABS sends them so: Auditor M-4;
                                                          * 2.5 bit 1: CC 49..56 taken; an SMK reads bit 0) */
        if (lnp_ctlh_send(7u, a, 3u))
            lnp_ctlh_hi = 0, lnp_ctlh_ot = fm1_ms;
        return;
    }
    if (lnp_ctlh_vn && lnp_ctlh_send(10u, lnp_ctlh_va, lnp_ctlh_vn)) {   /* (2.4) VALUE first, TEXT 5 with it (an SMK
                                                          * before 2.4's): two messages, a control moving only */
        lnp_ctlh_vn = 0, lnp_ctlh_ot = fm1_ms;
        if (!lnp_ctlh_m5d)
            return;
    }
    if (lnp_ctlh_m5d && lnp_ctlh_one(8u)) {              /* (the control touched first: it is shown while it turns) */
        lnp_ctlh_ot = fm1_ms;
        return;
    }
    for (j = 0; j < 10u; j++) {                          /* (by turns from the one after the last sent: a light that
                                                          * blinks never holds the rest back) */
        uint32_t w = (lnp_ctlh_rr + 1u + j) % 10u;
        if (lnp_ctlh_one(w)) {
            lnp_ctlh_rr = (uint8_t)w, lnp_ctlh_ot = fm1_ms;
            return;
        }
    }
}
