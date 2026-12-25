/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF: STATS, the unit's own counters read over the editor's SysEx (Jim 2026-12-05, the hardware tests' phase 0:
 * "the reading in the release"): what SLOOP's serial console showed (console.c, out of the FM-1 build for its 6-8 KB),
 * read only, compact. cmd 96 STATS -> version, count, then count values (5 x 7 bits each, LSB first; LNP_ST_* below, in
 * that order; a value the build does not have: 0). cmd 97 STATS_CLR: the maxima and the counts of trouble back to 0
 * (audio_max_us, late, the voices shed and given up, the flash's longest write, USB's longest gap), then as 96.
 * Nothing else is changed: safe in a show. The hardware's counters only in the FM-1 build (LNP_HW, felucca.c) */
#ifndef LNP_HW
#define LNP_HW 0
#endif
#define LNP_ED_STATS 96u
#define LNP_ED_STATS_CLR 97u
#define LNP_STATS_VER 1u
enum { LNP_ST_UPTIME, LNP_ST_CPU_Q8, LNP_ST_AUDIO_MAX_US, LNP_ST_LATE, LNP_ST_HALVES, LNP_ST_SHED, LNP_ST_GIVEN_UP,
       LNP_ST_C1_STATE, LNP_ST_C1_TIMEOUTS, LNP_ST_C1_GAVE_UP, LNP_ST_C1_BUSY_Q8, LNP_ST_C1_WAIT_Q8,
       LNP_ST_STACK_MAIN, LNP_ST_STACK_SUP, LNP_ST_STACK_C1, LNP_ST_LOWRAM, LNP_ST_FLASH_OK, LNP_ST_BOOTS,
       LNP_ST_PREV_RST, LNP_ST_RST_SRC, LNP_ST_CRASHES, LNP_ST_CRASH_PC, LNP_ST_USB_RESETS, LNP_ST_USB_SUSPENDS,
       LNP_ST_USB_RETRIES, LNP_ST_USB_STALLS, LNP_ST_USB_MAX_GAP, LNP_ST_MIDI_RX, LNP_ST_MIDI_TX, LNP_ST_FLASH_MAX_MS,
       LNP_ST_FLASH_WRITES, LNP_ST_SHOW, LNP_ST_SONG, LNP_ST_PART, LNP_ST_PLAYING,
       LNP_ST_FLASH_ID, LNP_ST_VOICES, LNP_ST_LOOP_MAX_MS, LNP_ST_LOOP_SLOW, LNP_ST_LOOP_SLOW_AT, LNP_ST_SX_DROPS,
       LNP_ST_ERASES, LNP_ST_ERASE_MAX_US, LNP_ST_SX_IN, LNP_ST_SX_LOST, LNP_ST_SX_OUT,
       LNP_ST_C1_JOB_MAX_US, LNP_ST_C1_WAIT_MAX_US, LNP_ST_VS_SET, LNP_ST_VS_BLOCKS, LNP_ST_VS_VOICES,   /* (voices over the two
                                                          * cores, fx.c vsp: core 1's longest job and this core's longest
                                                          * wait of a block since STATS_CLR, in us; cpu1_voices + 1 (0: the
                                                          * firmware's share); blocks shared and voices given since then) */
       LNP_ST_N };   /* (0.5: the flash's JEDEC id, after the rest: same version;
                                                          * 1.1: the voices sounding now, every synth part; 1.4.3: the
                                                          * main loop's longest turn, its turns of 1 s or more and when
                                                          * the last, the replies dropped, every erase and the longest;
                                                          * the SysEx frames in, lost in (one still waiting), replies out) */
#if LNP_HW
static uint32_t lowram_state(void);                      /* main.c (after this file), as console.c has them */
static uint32_t stack_free_main(void), stack_free_sup(void);
#endif
#if LNP_TEST
#define LNP_ED_TEST 98u
static int lnp_t_cmd(const uint8_t *a, uint32_t na);
#endif
UI_SMALL static void lnp_bk_u35(uint32_t v) { uint32_t i; for (i = 0; i < 5u; i++) ed_b((v >> (7u * i)) & 127u); }
static uint32_t lnp_sv_req;                              /* (lnp_state.c) the last request: STATE's watch alive */
static int lnp_sv_cmd(const uint8_t *a, uint32_t na);
/* (LIVEnPERF 1.4, Web Developer 2026-12-13: the editor's Hear in one message, not ~13 TRACK_PARAM one after another)
 * cmd 101 TRACK_PUT: track, engine, preset, P_COUNT x v14 -> track, rc. The whole sound on the track, in RAM, as
 * TRACK_DUMP reads it (each value clamped for that engine), every parameter, the mix too; SHOW and playing as
 * TRACK_PARAM (no flash). (2.6) Then, optional: the engine's own values, NPX x v14, then VINTAGE's (without them: its preset's); or, in
 * their place, one byte 1: a USER sound stored before 2.6 (its record's values), converted as the unit does. rc 1: the drum track, an engine there is not, a short frame */
#define LNP_ED_TRACK_PUT 101u
static void ed_known(uint32_t k, uint32_t id);           /* (editor.c, after this file) */
UI_SMALL static int lnp_track_put(const uint8_t *a, uint32_t na)
{
    int16_t v[P_NALL];
    track_t *t;
    uint32_t i, k = na ? a[0] : 0u, e, ps;
    int32_t reg = 0;
    ed_b(k);
    if (na < 3u + 2u * P_COUNT || k >= NTRK || is_drum(&trk[k]) || a[1] >= NENGINES) {
        ed_b(1);
        return 1;
    }
    t = &trk[k];
    e = a[1], ps = a[2];
    if (org_reg_live(e, (int32_t)(a[3u + 2u * P_E0] | a[4u + 2u * P_E0] << 7) - 8192)) {   /* (2.6: J-FISA's, up_eng) */
        reg = 16;
        if (!org_fac_live(&e, &ps))
            e = ENGI_FISA, ps = 0;
    }
    for (i = 0; i < P_COUNT; i++) {
        const param_desc_t *d = up_desc(e, i);
        v[i] = (int16_t)clamp((int32_t)(a[3u + 2u * i] | a[4u + 2u * i] << 7) - 8192 - (i == P_E0 ? reg : 0), d->min, d->max);
    }
    preset_x(v, e, ps < ENGINES[e]->npresets ? ps : 0u);
    if (na >= 3u + 2u * P_VINT) {                        /* (without VINTAGE, an editor of before it: 0) */
        for (; i < (na >= 3u + 2u * P_NALL ? P_NALL : P_VINT); i++) {
            const param_desc_t *d = up_desc(e, i);
            v[i] = (int16_t)clamp((int32_t)(a[3u + 2u * i] | a[4u + 2u * i] << 7) - 8192, d->min, d->max);
        }
    } else if (na == 4u + 2u * P_COUNT && a[3u + 2u * P_COUNT] == 1u && ENGINES[e]->from25) {
        int16_t def[P_NALL];
        up_defs(e, def);
        up_xvals(e, 0, 0, v, def);
        up_clampv(e, v);
    }
    sound_change(t);                                     /* (as up_load_to: what sounds fades with the old sound) */
    panic_req |= (uint8_t)(1u << k);
    fm1_irq_off();
    t->eng_req = (uint8_t)e;
    for (i = 0; i < P_NALL; i++)
        t->p[i] = v[i];
    t->preset = (uint8_t)(ps < ENGINES[e]->npresets ? ps : 0u);   /* (Auditor 1.4 M1: a preset there is) */
    fm1_irq_on();
    fm6_track_loaded(t);
    t->user = 0;
    for (i = 0; i < P_NALL; i++)
        ed_known(k, i);                                  /* (the editor's own: no WATCH push back) */
    if (t == TSEL)
        sync_reload = 1;
    ui.force = 1;
    ed_b(0);
    return 1;
}
UI_SMALL static int lnp_on_ed_cmd(uint32_t cmd, const uint8_t *a, uint32_t na)   /* 1: a LIVEnPERF command (reply built) */
{
    uint32_t v[LNP_ST_N], i;
    lnp_sv_req = fm1_ms;
    if (cmd == 99u)
        return lnp_sv_cmd(a, na);
    if (cmd == LNP_ED_TRACK_PUT)
        return lnp_track_put(a, na);
#if LNP_TEST
    if (cmd == LNP_ED_TEST)
        return lnp_t_cmd(a, na);
#endif
    if (cmd != LNP_ED_STATS && cmd != LNP_ED_STATS_CLR)
        return 0;
    if (cmd == LNP_ED_STATS_CLR) {
#if LNP_HW
        felucca_dbg.max_us = 0, felucca_dbg.late = 0;
#endif
        shed_count = 0, voice_kills = 0, lnp_flash_max = 0, usb.max_gap = 0, lnp_loop_max = 0;
        cpu1_job_max = cpu1_wait_max = 0, vsp.blocks = vsp.voices = 0;
        if (na >= 1u)                                    /* (STATS_CLR n: the voices core 1 is given, 0 none (as before
                                                          * this), 1 .. 8; 127 the firmware's share. Not stored) */
            cpu1_voices = a[0] == 127u ? -1 : a[0] <= NVOICE ? (int32_t)a[0] : cpu1_voices;
#if LNP_HW
        lnp_er_max = 0;
#endif
    }
    memset(v, 0, sizeof v);
    v[LNP_ST_UPTIME] = fm1_ms;
    v[LNP_ST_CPU_Q8] = song.cpu_q8;
    v[LNP_ST_SHED] = shed_count;
    v[LNP_ST_GIVEN_UP] = voice_kills;
#if LNP_HW
    v[LNP_ST_AUDIO_MAX_US] = felucca_dbg.max_us;
    v[LNP_ST_LATE] = felucca_dbg.late;
    v[LNP_ST_HALVES] = felucca_dbg.halves;
#if FELUCCA_CPU1
    v[LNP_ST_C1_STATE] = cpu1_state;
    v[LNP_ST_C1_TIMEOUTS] = cpu1_timeouts;
    v[LNP_ST_C1_GAVE_UP] = fm1_c1_gave_up;
    v[LNP_ST_C1_BUSY_Q8] = cpu1_busy_q8;
    v[LNP_ST_C1_WAIT_Q8] = cpu1_wait_q8;
    v[LNP_ST_STACK_C1] = cpu1_stack_free();
#endif
    v[LNP_ST_STACK_MAIN] = stack_free_main();
    v[LNP_ST_STACK_SUP] = stack_free_sup();
    v[LNP_ST_LOWRAM] = lowram_state();
    v[LNP_ST_BOOTS] = felucca_dbg.boots;
    v[LNP_ST_PREV_RST] = felucca_dbg.prev_rst;
    v[LNP_ST_RST_SRC] = fm1_boot.rst_src;
    if (fm1_crash.magic == FM1_CRASH_MAGIC)
        v[LNP_ST_CRASHES] = fm1_crash.count, v[LNP_ST_CRASH_PC] = fm1_crash.pc;
#endif
#if FELUCCA_FLASH
    v[LNP_ST_FLASH_OK] = flash_ok;
#endif
    v[LNP_ST_USB_RESETS] = usb.resets;
    v[LNP_ST_USB_SUSPENDS] = usb.suspends;
    v[LNP_ST_USB_RETRIES] = usb.retries;
    v[LNP_ST_USB_STALLS] = usb.frame_stalls;
    v[LNP_ST_USB_MAX_GAP] = usb.max_gap;
    v[LNP_ST_MIDI_RX] = usb.rx_pkts;
    v[LNP_ST_MIDI_TX] = usb.tx_pkts;
    v[LNP_ST_FLASH_MAX_MS] = lnp_flash_max;
    v[LNP_ST_FLASH_WRITES] = lnp_flash_n;
    v[LNP_ST_SHOW] = lnp_show;
    v[LNP_ST_SONG] = lnp_cur;
    v[LNP_ST_PART] = lnp_scene;
    v[LNP_ST_PLAYING] = song.playing;
    v[LNP_ST_FLASH_ID] = lnp_flash_id;
    v[LNP_ST_LOOP_MAX_MS] = lnp_loop_max;
    v[LNP_ST_LOOP_SLOW] = lnp_loop_slow;
    v[LNP_ST_LOOP_SLOW_AT] = lnp_loop_slow_at;
    v[LNP_ST_SX_DROPS] = lnp_sx_drops;
    v[LNP_ST_SX_IN] = lnp_sx_in;
    v[LNP_ST_SX_LOST] = lnp_sx_lost;
    v[LNP_ST_SX_OUT] = lnp_sx_out;
    v[LNP_ST_C1_JOB_MAX_US] = cpu1_job_max / CPU1_TICKS_PER_US;
    v[LNP_ST_C1_WAIT_MAX_US] = cpu1_wait_max / CPU1_TICKS_PER_US;
    v[LNP_ST_VS_SET] = (uint32_t)(cpu1_voices + 1);
    v[LNP_ST_VS_BLOCKS] = vsp.blocks;
    v[LNP_ST_VS_VOICES] = vsp.voices;
#if LNP_HW
    v[LNP_ST_ERASES] = lnp_er_n;
    v[LNP_ST_ERASE_MAX_US] = lnp_er_max;
#endif
    for (i = 0; i < NPART; i++) {                        /* (1.1: the HIL's cpu suite checks its notes sound) */
        uint32_t k;
        for (k = 0; k < NVOICE; k++)
            v[LNP_ST_VOICES] += trk[i].v[k].active != 0;
    }
    ed_b(LNP_STATS_VER);
    ed_b(LNP_ST_N);
    for (i = 0; i < LNP_ST_N; i++)
        lnp_bk_u35(v[i]);
    return 1;
}
