/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF hardware tests (Jim 2026-12-05, D1 mixed: the reading in the release, STATS; what drives the unit only in
 * the LNP_TEST=1 build): cmd 98 TEST over the editor's SysEx, the contract with tools/hil/ in its TEST-PROTOCOL.txt.
 * Reply F0 7D 46 4C 62 sub rc data F7; rc 0 ok, 1 bad arguments, 2 locked, 3 taken back by a real control (until the
 * next UNLOCK), 4 the flash cap of this unlock reached (the command was done; the writes are refused).
 * The safety: UNLOCK 'LNPT' opens a 60 s window, every TEST command restarts it; none for 60 s, a real button, key or
 * knob, or LOCK: locked, every injected button and key let go. TEST in red in the header while unlocked (left out of
 * the screen's hash), "vX.Y TEST" on the boot screen. Nothing here runs while locked. */
#define LNP_T_WIN 60000u                                 /* (ms) */
#define LNP_T_NMK 16u
#define LNP_T_KEYS 0x7FFFFFFu                            /* (27 keys, fm1_in.notes) */
#if BOARD_SMK37
#define LNP_T_NBX 4u                                     /* BUTTONS' bits NB.. : KNOB BANK, FADER BANK, <, > (SMK ids 0..3) */
#else
#define LNP_T_NBX 0u
#endif
#define LNP_T_PHYS(b) ((b) < NB ? (uint32_t)panel.btn[b] : (b) - NB)
#ifndef LNP_TEST_H
static uint32_t lnp_t_wdt;                               /* (the FM-1's: lnp_test.h, the feeding wrapped) */
#endif
static uint8_t lnp_t_took, lnp_t_full;                   /* a real control took it back; a write was refused */
static uint8_t lnp_t_watch;                              /* WATCH (sub 10): the marks only, the person plays */
static uint32_t lnp_t_t, lnp_t_btn, lnp_t_bpend, lnp_t_key, lnp_t_kpend, lnp_t_cap = 200u, lnp_t_wr, lnp_t_bwas;
static struct { uint8_t type; uint16_t code; uint32_t us; } lnp_t_mk[LNP_T_NMK];
static volatile uint8_t lnp_t_mw, lnp_t_mr, lnp_t_mlost;   /* (lost: the ring was full, a mark dropped) */
#if LNP_HW
static uint8_t lnp_t_enc[FM1_NENC];                      /* the knobs' contacts at the unlock / the last look */
#endif
static uint32_t lnp_t_us(void)
{
#if LNP_HW
    return fm1_micros();                                 /* (TIMER4 / 24: wraps at 2^32 / 24 us, ~179 s) */
#else
    return fm1_ms * 1000u;
#endif
}
static void lnp_t_mark_at(uint32_t type, uint32_t code, uint32_t us)   /* (the audio side's and the UI's: IRQs off) */
{
    uint32_t f;
    if (!lnp_t_on)
        return;
    f = irq_save();
    if ((uint8_t)(lnp_t_mw - lnp_t_mr) < LNP_T_NMK) {
        lnp_t_mk[lnp_t_mw % LNP_T_NMK].type = (uint8_t)type;
        lnp_t_mk[lnp_t_mw % LNP_T_NMK].code = (uint16_t)code;
        lnp_t_mk[lnp_t_mw % LNP_T_NMK].us = us;
        lnp_t_mw++;
    } else {
        lnp_t_mlost = 1;                                 /* (said in MARKS' n, bit 6: Auditor C4) */
    }
    irq_restore(f);
}
static void lnp_t_mark(uint32_t type, uint32_t code) { lnp_t_mark_at(type, code, lnp_t_us()); }
/* A key's latency (Jim 2026-12-06, the SMK-37 Pro first): KEY (8) at the scan frame that saw the key down (the HAL's
 * fm1_t_ktk: after the debounce on the FM-1, at the second contact on the SMK-37), SOUND (9) when the note's first
 * sample leaves the I2S: the half being rendered starts playing one half after its interrupt, and the note starts at
 * its CTL block. Not in it: the key's travel before the scan sees it, the codec's own filter (a fraction of a ms) */
#if LNP_HW
#define LNP_T_HALF_TK ((uint32_t)((uint64_t)HALF_FRAMES * 1000000u * FM1_TICKS_PER_US / FS))
#define LNP_T_CTL_TK ((uint32_t)((uint64_t)CTL * 1000000u * FM1_TICKS_PER_US / FS))
static uint8_t lnp_t_hh = 2u, lnp_t_bk;
static uint32_t lnp_t_h0;
#endif
static void lnp_t_blk(void)                              /* seq.c keyboard_block, every audio block: its place */
{
#if LNP_HW
    uint32_t h = fm1_audio_free_half(), now = fm1_ticks();
    if (h != lnp_t_hh || now - lnp_t_h0 > LNP_T_HALF_TK + LNP_T_HALF_TK / 2u)
        lnp_t_hh = (uint8_t)h, lnp_t_bk = 0, lnp_t_h0 = now;      /* (a new half: its first block, ~its interrupt) */
    else if (lnp_t_bk < 255u)
        lnp_t_bk++;
#endif
}
static void lnp_t_klat(uint32_t k)                       /* lnp_on_key_down (audio side): a key's note starts now */
{
#if LNP_HW
    uint32_t tk = fm1_t_ktk;
    if (!lnp_t_on || k >= 27u || !((fm1_t_kbits >> k) & 1u) || fm1_ticks() - tk > 50000u * FM1_TICKS_PER_US)
        return;                                          /* (a key not from the scan, or a stale frame) */
    fm1_t_kbits &= ~(1u << k);
    lnp_t_mark_at(8u, k, tk / FM1_TICKS_PER_US);
    lnp_t_mark_at(9u, k, (lnp_t_h0 + LNP_T_HALF_TK + lnp_t_bk * LNP_T_CTL_TK) / FM1_TICKS_PER_US);
#else
    (void)k;
#endif
}
#if BOARD_SMK37
static void lnp_t_plat(uint32_t p)                       /* lnp_on_ext_pad (audio side): a pad's note starts now */
{
#if LNP_HW
    uint32_t tk = smk_t_pstart[p & 15u];
    if (!lnp_t_on || p >= 16u || !tk || fm1_ticks() - tk > 60000u * FM1_TICKS_PER_US)
        return;                                          /* (no hit seen, or a stale one) */
    smk_t_pstart[p] = 0;
    lnp_t_mark_at(8u, 64u + p, tk / FM1_TICKS_PER_US);   /* (KEY / SOUND of code 64 + pad: from its first sample) */
    lnp_t_mark_at(9u, 64u + p, (lnp_t_h0 + LNP_T_HALF_TK + lnp_t_bk * LNP_T_CTL_TK) / FM1_TICKS_PER_US);
#else
    (void)p;
#endif
}
#endif
#if FELUCCA_FLASH
static int lnp_t_st_save(uint32_t obj, const void *p, uint32_t n)   /* every st_save (felucca.c): capped while unlocked */
{
    int rc;
    if (lnp_t_on && lnp_t_wr >= lnp_t_cap) {
        lnp_t_full = 1;
        return -9;
    }
    lnp_t_mark(5u, obj);
    rc = (st_save)(obj, p, n);
    lnp_t_mark(6u, obj);
    if (lnp_t_on)
        lnp_t_wr++;
    return rc;
}
#endif
#if LNP_T_SET
/* (2.4, DevOps on the Elite: 35 erases with the cap at 0) the settings' write: capped, marked and counted as the others */
static int lnp_t_st_save3(uint32_t obj, const void *a, uint32_t na, const void *b, uint32_t nb, const void *c, uint32_t nc)
{
    int rc;
    if (lnp_t_on && lnp_t_wr >= lnp_t_cap) {
        lnp_t_full = 1;
        return -9;
    }
    lnp_t_mark(5u, obj);
    rc = (st_save3)(obj, a, na, b, nb, c, nc);
    lnp_t_mark(6u, obj);
    if (lnp_t_on)
        lnp_t_wr++;
    return rc;
}
/* what the settings have changed: bits 10..13 the settings, the MIDI part, the favourites, the tunings; bits 0..9 the first
 * word of the settings that differs (persist_t) */
static void lnp_t_set_why(const void *p, const void *was, uint32_t n, uint32_t why)
{
    const uint8_t *a = p, *b = was;
    uint32_t i;
    for (i = 0; i < n && a[i] == b[i]; i++)
        ;
    lnp_t_mark(10u, (i < n ? (i / 4u > 1023u ? 1023u : i / 4u) | 1u << 10 : 0u) | why);
}
#endif
static void lnp_t_apply(void)                            /* what is held: the asked, and the pressed not yet seen down */
{
    uint32_t b, m = 0;
    for (b = 0; b < NB + LNP_T_NBX; b++)
        if (((lnp_t_bpend >> b) & 1u) && ((fm1_in.buttons >> LNP_T_PHYS(b)) & 1u))
            lnp_t_bpend &= ~(1u << b);
    lnp_t_kpend &= ~fm1_in.notes;
    for (b = 0; b < NB + LNP_T_NBX; b++)
        if (((lnp_t_btn | lnp_t_bpend) >> b) & 1u)
            m |= 1u << LNP_T_PHYS(b);
    lnp_t_bm = m;                                        /* (ui_input.c remote_poll: with the MIDI remote's) */
#if LNP_HW
    fm1_remote_keys = lnp_t_key | lnp_t_kpend;           /* (fm1_input.h: read as closed by the debounce) */
#else
    fm1_in.notes = lnp_t_key | lnp_t_kpend;              /* (the host's, the emulator's: no debounce) */
#endif
}
/* LED (sub 13, 2.2): what the LEDs show, set over TEST for the LED test (tools/hil), nothing of the unit's state
 * touched: ui_leds builds its picture as always, then lnp_t_leds puts the overrides over it (LNP_T_LEDS, its last
 * step). An LED by its hardware id (the SMK-37: fm1_led's 0..18, smk_input.h SMK_LEDC; the FM-1: FM1_KEYMAP's ids
 * 0..40, the buttons and the 27 keys) or by its B_* label, a pad's colour (the SMK-37); ALL: every override let go, or
 * the panel dark under them. Let go by UNLOCK and lnp_t_lock (LOCK, the window's end, a real control). No knob rings,
 * no fader lights: the SMK-37 Pro's 595 word drives the 19 button LEDs only, the pads their own chain (lcd.c) */
#if BOARD_SMK37
#define LNP_T_NLED SMK_NLED
#define LNP_T_LMAX 3u                                    /* (fm1_led: 0 off, 1 lit, 2 glow, 3 mid) */
static uint8_t lnp_t_lpad[SMK_NPAD][4];                  /* a pad's: set, r, g, b */
#else
#define LNP_T_NLED 41u                                   /* (ui_input.c led_pos) */
#define LNP_T_LMAX 2u                                    /* (0 off, 1 lit, 2 glow: fm1_led_dim) */
#endif
#define LNP_T_LFREE 0xFFu
static uint8_t lnp_t_lon, lnp_t_ldark;                   /* an override set since UNLOCK; the rest dark */
static uint8_t lnp_t_lv[LNP_T_NLED];                     /* by hardware id: LNP_T_LFREE, or the value shown */
static void lnp_t_lfree(void)
{
    uint32_t i;
    lnp_t_lon = lnp_t_ldark = 0;
    for (i = 0; i < LNP_T_NLED; i++)
        lnp_t_lv[i] = LNP_T_LFREE;
#if BOARD_SMK37
    for (i = 0; i < SMK_NPAD; i++)
        lnp_t_lpad[i][0] = 0;
#endif
}
static void lnp_t_leds(void)                             /* ui_leds' last (LNP_T_LEDS): the overrides over its picture */
{
    uint32_t i, pl = panel.btn[B_PLAY];
    if (!lnp_t_on || !lnp_t_lon)
        return;
#if BOARD_SMK37
    for (i = 0; i < SMK_NLED; i++)
        if (lnp_t_lv[i] != LNP_T_LFREE || lnp_t_ldark)
            fm1_led[i] = lnp_t_lv[i] != LNP_T_LFREE ? lnp_t_lv[i] : 0u;
    for (i = 0; i < SMK_NPAD; i++)                       /* (through PAD LIGHT, as every colour: 100 % as sent) */
        if (lnp_t_lpad[i][0])
            padled_set(i, lnp_t_lpad[i][1], lnp_t_lpad[i][2], lnp_t_lpad[i][3]);
        else if (lnp_t_ldark)
            padled_set(i, 0, 0, 0);
#else
    if (lnp_t_ldark)
        for (i = 0; i < FM1_NCOL; i++)
            fm1_led[i] = fm1_led_dim[i] = fm1_led_bg[i] = 0;
    for (i = 0; i < LNP_T_NLED; i++) {
        uint32_t q = led_pos[i], m, v = lnp_t_lv[i];
        if (v == LNP_T_LFREE || q == 0xFFu)
            continue;
        m = 1u << (q & 7u), q >>= 3;
        fm1_led[q] = (uint8_t)(v == 1u ? fm1_led[q] | m : fm1_led[q] & ~m);
        fm1_led_dim[q] = (uint8_t)(v == 2u ? fm1_led_dim[q] | m : fm1_led_dim[q] & ~m);
        fm1_led_bg[q] &= (uint8_t)~m;
    }
#endif
    if (lnp_t_ldark || (pl < LNP_T_NLED && lnp_t_lv[pl] != LNP_T_LFREE))
        lnp_pled_p = lnp_pled_dp = lnp_pled_bp = 0;      /* (PLAY's beat, the clock's side: not over it; lnp_on_leds
                                                          * points it again next frame) */
}
static uint32_t lnp_t_led(const uint8_t *a, uint32_t na) /* sub 13's args after the sub: rc 0 or 1 */
{
    uint32_t g, i, v;
    if (na < 3u)
        return 1;
    g = a[0], i = a[1], v = a[2];
    if (g == 127u) {                                     /* ALL: index 0 let go (the picture again), 1 dark */
        if (i > 1u)
            return 1;
        lnp_t_lfree();
        lnp_t_ldark = lnp_t_lon = (uint8_t)i;
        return 0;
    }
    if (g == 2u) {                                       /* BUTTON: by its B_* label, the LED of the button it is on */
        if (i >= NB)
            return 1;
        g = 0, i = panel.btn[i];
    }
    if (g == 0u) {                                       /* LED: by hardware id; value 127 lets it go */
        if (i >= LNP_T_NLED || (v > LNP_T_LMAX && v != 127u))
            return 1;
#if !BOARD_SMK37
        if (led_pos[i] == 0xFFu)
            return 1;
#endif
        lnp_t_lv[i] = v == 127u ? LNP_T_LFREE : (uint8_t)v;
        lnp_t_lon = 1;
        return 0;
    }
#if BOARD_SMK37
    if (g == 1u) {                                       /* PAD: 0 dark, 1 r g b (7 bits each, sent x2), 127 let go */
        if (i >= SMK_NPAD || (v > 1u && v != 127u) || (v == 1u && na < 6u))
            return 1;
        lnp_t_lpad[i][0] = v != 127u;
        lnp_t_lpad[i][1] = (uint8_t)(v == 1u ? (a[3] & 127u) * 2u : 0u);
        lnp_t_lpad[i][2] = (uint8_t)(v == 1u ? (a[4] & 127u) * 2u : 0u);
        lnp_t_lpad[i][3] = (uint8_t)(v == 1u ? (a[5] & 127u) * 2u : 0u);
        lnp_t_lon = 1;
        return 0;
    }
#endif
    return 1;
}
static void lnp_t_lock(void)
{
    lnp_t_on = 0;
    lnp_t_watch = 0;
    lnp_t_btn = lnp_t_bpend = lnp_t_key = lnp_t_kpend = 0;
    lnp_t_bm = 0;
#if LNP_HW
    fm1_remote_keys = 0;
#else
    fm1_in.notes = 0;
#endif
    lnp_dh_on = 0;
    lnp_t_lfree();                                       /* (the LEDs' overrides: the picture again next frame) */
#if BOARD_SMK37 && LNP_HW
    smk_t_pads = 0;                                      /* (the pads TEST held: let go by the next scan) */
    if ((smk_t_fad[0] & smk_t_fad[1] & smk_t_fad[2] & smk_t_fad[3]) != 0xFFu)
        lnp_fquiet = (fm1_ms + 60u) | 1u;
    smk_t_fad[0] = smk_t_fad[1] = smk_t_fad[2] = smk_t_fad[3] = 0xFFu;
#endif
    ui.force = 1;                                        /* (TEST off the header) */
}
static void lnp_t_poll(void)                             /* lnp_poll, the main loop */
{
    uint32_t b, e;
    if (!lnp_t_on)
        return;
    if (fm1_ms - lnp_t_t >= LNP_T_WIN) {
        lnp_t_lock();
        return;
    }
#if LNP_HW
    {                                                    /* a real button, key or knob: the person wins */
        uint32_t p, r, real = 0;
#if BOARD_SMK37
        (void)r;                                         /* SMK-37: a keybed key, a button row (5, 6) or a pad down */
        if (fm1_in.keys)
            real = 1;
        for (p = 0; p < FM1_NCOL; p++)
            if (fm1_in.raw[p] & 0x60u)
                real = 1;
        for (p = 0; p < SMK_NPAD; p++)
            if (fm1_in.pad_st[p] && !((smk_t_pon >> p) & 1u))
                real = 1;
#else
        for (p = 0; p < FM1_NCOL; p++)
            for (r = 1; r < 5u; r++)
                if (FM1_KEYMAP[r][p] >= 0 && ((fm1_in.raw[p] >> r) & 1u))
                    real = 1;
#endif
        for (p = 0; p < FM1_NENC; p++)
            if (fm1_in.enc_last[p] != lnp_t_enc[p])
                real = 1, lnp_t_enc[p] = fm1_in.enc_last[p];
        if (real && !lnp_t_watch) {                      /* (WATCH: nothing injected, the person plays) */
            lnp_t_lock();
            lnp_t_took = 1;
            return;
        }
    }
#endif
    e = fm1_in.buttons & ~lnp_t_bwas;                    /* the buttons' edges the UI sees, by label */
    lnp_t_bwas = fm1_in.buttons;
    for (b = 0; b < NB; b++)
        if ((e >> panel.btn[b]) & 1u)
            lnp_t_mark(7u, b);
    lnp_t_apply();
}
static uint32_t lnp_t_u35(const uint8_t *a)
{
    return (uint32_t)a[0] | (uint32_t)a[1] << 7 | (uint32_t)a[2] << 14 | (uint32_t)a[3] << 21 | (uint32_t)a[4] << 28;
}
static void lnp_t_str(const char *s, uint32_t n)         /* 0-terminated, n at most */
{
    while (*s && n--)
        ed_b((uint8_t)*s++ & 127u);
    ed_b(0);
}
static void lnp_t_state(void)
{
    const page_t *pg = cur_page();
    char ti[17];
    uint32_t i, k = 0, n = 0;
    ed_b(lnp_show);
    ed_b(lnp_cur & 127u);                                /* (LNP_NONE: 127) */
    ed_b(lnp_scene & 127u);
    ed_b(song.playing);
    ed_b(ui.home || lnp_stage ? 0u : lnp_level(pg));
    ed_b(lnp_stage ? 127u : ui.page & 127u);             /* (STAGE: 127) */
    ti[0] = 0;
    if (lnp_stage)
        str_cpy(ti, lnp_show ? "SHOW" : "STAGE", sizeof ti);
    else if (ui.home)
        str_cpy(ti, "HOME", sizeof ti);
    else if (lnp_glo_page()) {
        uint32_t g = 0;
        for (i = 0; i <= ui.page && i < NPAGES; i++)
            g += PAGES[i].fam == FAM_GLO;
        str_cpy(ti, g >= 1u && g <= NELEM(LNP_GLO_TI) ? LNP_GLO_TI[g - 1u] : "GLO", sizeof ti);
    } else {
        str_cpy(ti, pg->title ? pg->title : "", sizeof ti);
        lnp_foot_title(pg, ti, &k, &n);
    }
    lnp_t_str(ti, 16u);
    lnp_t_str(ui.msg_t ? ui.msg : "", 24u);
    ed_b(lnp_rctl), ed_b(lnp_rmode);
    for (i = 0; i < LNP_RC; i++)
        ed_b(lnp_rc[i] & 127u), ed_b(lnp_rc[i] >> 7);    /* (a code: 7 bits and the 8th; NOTE n is 0x80 + n) */
    ed_b(lnp_play), ed_b(lnp_pedset), ed_b(lnp_multi), ed_b(!lnp_mpc_off);
    for (i = 0; i < LNP_RC; i++)
        ed_b(lnp_rch[i]);
#if BOARD_SMK37
    ed_b('S');                                           /* (the SMK-37's: its pads, faders and pressure) */
    ed_b(lnp_smk_play), ed_b(lnp_fbank), ed_b(lnp_pdepth & 127u), ed_b(lnp_pwet & 127u),
        ed_b((uint32_t)TSEL->p[P_AT] & 127u), ed_b(((uint32_t)TSEL->p[P_AT] >> 7) & 127u);   /* (the sound's AFTERTOUCH) */
    ed_b(song.sel & 127u);
    for (i = 0; i < NTRK; i++)
        ed_b((uint8_t)clamp(trk[i].p[P_LEVEL], 0, 127));
    ed_b((uint8_t)clamp(song.g[G_FILT] + 64, 0, 127)), ed_b(lnp_fcaught & 15u), ed_b(lnp_pp_at & 127u);
    ed_b(lnp_qscn & 127u), ed_b(lnp_smk_muted & 15u), ed_b(lnp_smk_stage);
    for (i = 0; i < 4u; i++)
        ed_b(fm1_in.fader[i] & 127u);
    for (i = 0; i < NTRK; i++)
        ed_b(trk[i].p[P_MUTE] ? 1u : 0u);
#endif
}
static int lnp_t_cmd(const uint8_t *a, uint32_t na)      /* lnp_on_ed_cmd: cmd 98's reply */
{
    uint32_t sub = na ? a[0] : 127u, rc = 0, i, v;
    ed_b(sub);
    if (sub == 0u) {                                     /* UNLOCK 'LNPT' */
        if (na < 5u || a[1] != 'L' || a[2] != 'N' || a[3] != 'P' || a[4] != 'T') {
            ed_b(1);
            return 1;
        }
        lnp_t_on = 1, lnp_t_took = 0, lnp_t_full = 0, lnp_t_t = fm1_ms, lnp_t_cap = 200u, lnp_t_wr = 0, lnp_t_watch = 0;
        lnp_t_mr = lnp_t_mw, lnp_t_mlost = 0, lnp_t_bwas = fm1_in.buttons;
#if LNP_HW
        for (i = 0; i < FM1_NENC; i++)
            lnp_t_enc[i] = fm1_in.enc_last[i];
#endif
        lnp_dh_reset(LNP_DH_HDR);
        lnp_t_lfree();
        ui.force = 1;
        ed_b(0), ed_b(1), ed_b(LNP_T_WIN / 1000u), ed_b(LNP_DH_HDR);
        lnp_bk_u35(lnp_t_cap);
        return 1;
    }
    if (!lnp_t_on) {
        ed_b(lnp_t_took ? 3u : 2u);
        return 1;
    }
    lnp_t_t = fm1_ms;
    switch (sub) {
    case 1:                                              /* LOCK */
        lnp_t_lock();
        break;
    case 2:                                              /* BUTTONS: B_* labels held */
        if (na < 6u || lnp_t_watch) { rc = 1; break; }
        v = lnp_t_u35(a + 1) & ((1u << (NB + LNP_T_NBX)) - 1u);
        lnp_t_bpend |= v & ~lnp_t_btn;
        lnp_t_btn = v;
        lnp_t_apply();
        break;
    case 3:                                              /* ENC: role (EN_*), steps (32 bits, two's complement) */
        if (na < 7u || a[1] >= NE || lnp_t_watch) { rc = 1; break; }
        {
            int32_t s = (int32_t)lnp_t_u35(a + 2), n;
            uint32_t f = irq_save();
            n = lnp_rsteps[a[1]] + (s > 512 ? 512 : s < -512 ? -512 : s);
            lnp_rsteps[a[1]] = (int16_t)(n > 512 ? 512 : n < -512 ? -512 : n);
            irq_restore(f);
        }
        break;
    case 4:                                              /* KEYS */
        if (na < 6u || lnp_t_watch) { rc = 1; break; }
        v = lnp_t_u35(a + 1) & LNP_T_KEYS;
        lnp_t_kpend |= v & ~lnp_t_key;
        lnp_t_key = v;
        lnp_t_apply();
        break;
    case 5:                                              /* SCREEN: 0 reset + a full redraw, 1 read */
        if (na < 2u || a[1] > 1u) { rc = 1; break; }
        if (!a[1]) {
            lnp_dh_reset(LNP_DH_HDR);
            ui.force = 1;
        }
        break;
    case 6: case 7: case 8:
        break;
    case 9:                                              /* CAP */
        if (na < 6u) { rc = 1; break; }
        lnp_t_cap = lnp_t_u35(a + 1);
        lnp_t_full = 0;
        break;
#if BOARD_SMK37 && LNP_HW
    case 11:                                             /* PADS: u35 mask held, velocity, pressure */
        if (na < 8u || lnp_t_watch) { rc = 1; break; }
        smk_t_pvel = a[6] ? a[6] : 1u, smk_t_ppress = a[7];
        smk_t_pads = (uint16_t)lnp_t_u35(a + 1);
        break;
    case 12:                                             /* FADER: n, on, value (on 0: the real one again) */
        if (na < 4u || a[1] > 3u) { rc = 1; break; }
        smk_t_fad[a[1]] = a[2] ? a[3] & 127u : 0xFFu;
        if (!a[2])                                       /* (the real one again: caught again where it is, not jumped to) */
            lnp_fquiet = (fm1_ms + 60u) | 1u;
        break;
#endif
    case 13:                                             /* LED: group, index, value (PAD: r g b); nothing else changes */
        rc = lnp_t_led(a + 1, na - 1u);
        break;
    case 14:                                             /* FLASH: the chip's status, read only */
        break;
    case 10:                                             /* WATCH: the marks while the person plays */
        lnp_t_watch = 1;
        lnp_t_btn = lnp_t_bpend = lnp_t_key = lnp_t_kpend = 0;
        lnp_t_apply();
        break;
    default:
        rc = 1;
    }
    ed_b(rc ? rc : lnp_t_full ? 4u : 0u);
    if (rc)
        return 1;
    if (sub == 5u && a[1]) {
        lnp_bk_u35(lnp_dh_crc());
        lnp_bk_u35(lnp_dh_draws | (uint32_t)lnp_dh_full << 31);   /* (bit 31: the table was full) */
        lnp_bk_u35(fm1_ms - lnp_dh_ms);
    } else if (sub == 6u) {
        uint32_t f = irq_save(), w = lnp_t_mw, lost = lnp_t_mlost;
        lnp_t_mlost = 0;
        irq_restore(f);
        ed_b((uint8_t)((w - lnp_t_mr) & 31u) | (uint8_t)(lost << 6));   /* (n <= 16; bit 6: marks dropped since the
                                                         * last read, the ring full) */
        for (; lnp_t_mr != (uint8_t)w; lnp_t_mr++) {
            ed_b(lnp_t_mk[lnp_t_mr % LNP_T_NMK].type);
            ed_b(lnp_t_mk[lnp_t_mr % LNP_T_NMK].code & 127u);   /* (2 bytes: a NOTE is 128 + n, a PC 256 + n) */
            ed_b((lnp_t_mk[lnp_t_mr % LNP_T_NMK].code >> 7) & 127u);
            lnp_bk_u35(lnp_t_mk[lnp_t_mr % LNP_T_NMK].us);
        }
    } else if (sub == 7u) {
        lnp_t_state();
    } else if (sub == 8u) {
        lnp_t_wdt = (fm1_ms + 100u) | 1u;
    } else if (sub == 9u) {
        lnp_bk_u35(lnp_t_wr);
    } else if (sub == 14u) {                             /* (2.5: are the language's sectors protected? SR1 | SR2 << 8) */
#if LNP_HW
        lnp_bk_u35(FL_FAR(fl_status_ram)());
        lnp_bk_u35(lnp_flash_id);
#else
        lnp_bk_u35(0xFFFFFFFFu);
        lnp_bk_u35(0);
#endif
    }
    return 1;
}
