/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* FELUCCA boot and main loop. Boot order: WDT first, boot-loop guard, fatal vectors,
 * guards; then LCD, input (TIMER5 IRQ, 10 kHz), audio (ALNK0 IRQ). */
extern uint32_t _data_start[], _data_end[], _data_load[], _bss_start[], _bss_end[];
extern uint32_t _pool_start[], _pool_end[], _rt_start[], _rt_end[], _rt_load[];
#if FELUCCA_CPU2
extern uint32_t _c1_start[], _c1_end[], _c1_load[], _hot_start[], _hot_end[], _hot_load[];
#endif


/* TIMER5 outranks ALNK0, so the scan keeps its 100 us pace while a half buffer renders: before,
 * the ticks stopped for the whole render (0.7 ms idle, several ms loaded), the column lit when it
 * began stayed lit that long (a ~16 Hz flicker over all LEDs, beating with the scan) and the
 * encoders lost frames. Nested in ALNK0 it only scans (GPIO + fm1_in, nothing the audio ISR touches)
 * and counts ms; USB and UART polls wait for the first tick after the render, as they always did,
 * and the time spent nested is handed to the audio ISR so its load figures stay render-only.
 * The USB audio stream cannot wait for the render (one packet per 1 ms frame, a render takes up to
 * ~5 ms): uac_service also runs nested. It touches only EP4 (INDEX is set on every access) and the
 * consumer side of the audio ring, and usb_poll never runs nested, so the two never interleave. */
void fm1_timer5_irq(void)
{
    static uint32_t sub, owed;
    uint32_t t0 = fm1_ticks(), usb_due = sub % 5u == 0u;
    fm1_timer5_ack();
    felucca_dbg.timer_irqs++;
    fm1_input_tick();
    {   /* milliseconds from the 24 MHz TIMER4 (robust to a late tick) */
        static uint32_t last, acc;
        acc += t0 - last;
        last = t0;
        while (acc >= 1000u * FM1_TICKS_PER_US) {
            acc -= 1000u * FM1_TICKS_PER_US;
            fm1_ms++;
        }
    }
    if (usb_due)
        owed |= 1u;                             /* 2 kHz: all USB SIE traffic lives here */
#if FELUCCA_UART
    if (sub % 5u == 2u)
        owed |= 2u;                             /* 2 kHz: <= ~7 bytes per call at 31250 baud */
#endif
    if (++sub == 10u)
        sub = 0;
    if (felucca_dbg.in_audio) {
        felucca_dbg.nested++;
#if FELUCCA_UAC
        if (usb_due)
            uac_service();
#endif
        t5_nested_ticks += fm1_ticks() - t0;
        return;
    }
    if (owed & 1u)
        usb_poll();
#if FELUCCA_UART
    if (owed & 2u)
        uart_midi_poll();
#endif
    owed = 0;
}
extern void isr_timer5(void);

static void timer5_start(void)                 /* OSC /4 = 6 MHz, PRD 600 -> 10 kHz */
{
    fm1_timer5_start(isr_timer5, 4);   /* above ALNK0 (3): the scan nests into the render (see fm1_timer5_irq) */
}

static void hexs(char *b, uint32_t v)
{
    uint32_t i;
    for (i = 0; i < 8u; i++)
        b[i] = "0123456789ABCDEF"[(v >> (28u - 4u * i)) & 15u];
    b[8] = 0;
}

#if BOARD_SMK37
/* pads as a step grid (1-8 top row): the DRUM grid, NAME, the layers' tiles (not SCL: notes) */
static void smk_grid(void)
{
    uint32_t l = UI_LAYER ? UI_LAYER : UI_LY;
    smk_pad_grid = (uint8_t)(grid_on() || (name_on() && !ui.menu) || (l && l != LAYER_SCL));
}

/* the SMK-37 Pro's 4 faders by FADER BANK (ui_input.c smk_fbank). Yei Edition (FELUCCA_JUNO on the SMK: YEI) plays
 * the selected track alone: ENV, its A D S R (jr106.c jr_fader), or FX, VOLUME REV-LEVEL DLY-LEVEL CHORUS (0.6;
 * J-BEAT: DRIVE; jr_ffx), each taking over once it reaches the value. Felucca: tracks 1..4 as the MIXER page, A LEVEL, B PAN (the
 * middle centre), C REV send, D DLY send. A fader takes over only once it moves (also after a bank change), so nothing
 * jumps. */
static void smk_faders(void)
{
#if YEI
    static uint32_t fad_ms;
    if (fad_ms && fm1_ms - fad_ms > fad_gap)
        fad_gap = fm1_ms - fad_ms;
    fad_ms = fm1_ms;
#endif
    static uint8_t last[4] = {0xFF, 0xFF, 0xFF, 0xFF};
    uint32_t i;
    if (smk_fbank_new) {                                  /* a new bank: wait for each fader to move */
        smk_fbank_new = 0;
        for (i = 0; i < 4u; i++)
            last[i] = 0xFF;
#if FELUCCA_JUNO
        jr_fx_reset();
#endif
    }
    for (i = 0; i < 4u && i < NTRK; i++) {
        uint32_t v = fm1_in.fader[i];
#if !FELUCCA_JUNO
        int16_t *pv;
#endif
        if (last[i] == 0xFF || fm1_in.frames < 200u) {   /* (the first readings settle) */
            last[i] = (uint8_t)v;
#if FELUCCA_JUNO
            jr_fseed(i, v);                               /* (where it stands: a first push that crosses takes over) */
#endif
            continue;
        }
        if (v == last[i])
            continue;
#if YEI
        {
            uint32_t j = v > last[i] ? v - last[i] : last[i] - v;
            if (j > fad_jump)
                fad_jump = j;
        }
#endif
        last[i] = (uint8_t)v;
#if FELUCCA_JUNO
        if (!jr_fbfx())                                   /* Yei: the ENV bank, the selected track's ADSR */
            jr_fader(i, v);
        else                                              /* .. the FX bank */
            jr_ffx(i, v);
#else
        pv = smk_fbank == 1 ? &trk[i].p[P_PAN] : smk_fbank == 2 ? &trk[i].p[P_REV] :
             smk_fbank == 3 ? &trk[i].p[P_DLY] : &trk[i].p[P_LEVEL];
        *pv = (int16_t)(smk_fbank == 1 ? (int32_t)v - 64 : (int32_t)v);   /* (PAN -64..63) */
#endif
#if !YEI                                                  /* (JJ: the faders felt late. The Yei's screen compares what it shows: a
                                                           * forced one was all of it, 240 x 240, at every step of a fader) */
        ui.force = 1;
#endif
    }
}

/* the wheels (stock: mux C address 4 = pitch, 5 = mod), self-calibrating: the pitch wheel's rest is its centre
 * (taken at power-on, followed slowly while it rests), each wheel's range grows to what it has reached (the
 * travel is short: raw ~445..640 pitch, ~474..629 mod on a unit). Pitch: a 14-bit bend -8192..8191 with a dead
 * band around the centre; mod: 0..127, up (lower raw) = more. The audio ISR plays them as the selected track's
 * MIDI pitch bend and CC1 (seq.c smk_wheels_block) */
static void smk_wheels(void)
{
    enum { DEAD = 12, SPAN0 = 80, MOD_LO = 485, MOD_HI = 615 };
    static int32_t pc, plo, phi, mlo, mhi, rest;
    int32_t p = fm1_in.wheel[0], m = fm1_in.wheel[1], d, b, mw;
    if (fm1_in.frames < 300u)                     /* (the readings settle) */
        return;
    if (!pc) {
        pc = p;
        plo = p - SPAN0;
        phi = p + SPAN0;
        mlo = m < MOD_LO ? m : MOD_LO;
        mhi = m > MOD_HI ? m : MOD_HI;
    }
    if (p < plo)
        plo = p;
    if (p > phi)
        phi = p;
    if (m < mlo)
        mlo = m;
    if (m > mhi)
        mhi = m;
    d = p - pc;
    if (d > -DEAD && d < DEAD) {
        b = 0;
        if (++rest > 200) {                        /* resting: the centre follows a slow drift */
            pc += d > 0 ? 1 : d < 0 ? -1 : 0;
            rest = 0;
        }
    } else {
        rest = 0;
        b = d > 0 ? (d - DEAD) * 8191 / (phi - pc - DEAD > 1 ? phi - pc - DEAD : 1)
                  : (d + DEAD) * 8192 / (pc - plo - DEAD > 1 ? pc - plo - DEAD : 1);
        b = clamp(b, -8192, 8191);
    }
    mw = mhi - m <= DEAD ? 0 : (mhi - m - DEAD) * 127 / (mhi - mlo - DEAD > 1 ? mhi - mlo - DEAD : 1);
    smk_bend14 = (int16_t)b;
    smk_modw = (uint8_t)clamp(mw, 0, 127);
}
#endif

static void fm1_fault(const fm1_crash_t *c)
{
    char b[12];
    uint32_t t0;
#if FELUCCA_CPU2
    if (fm1_c1_on)                                    /* (as LIVEnPERF 2.8.3, after X0X) a crash beside the second core: */
        fm1_cpu1_bar();                               /* one core until power-off (a misread on core 0 can't be caught) */
#endif
    fm1_audio_stop();
    scr_wake_now();                                   /* (MENU > SCREEN OFF: the panel on first) */
    lcd_fill(0, 0, 240, 240, UI_CRASH_BG);            /* fixed, outside the palettes */
    draw_text_line(0, 8, 240, &AF_M, YEI ? "LIVEnPERF Yei CRASH" : FELUCCA_JUNO ? "Jr-106 CRASH" : "FELUCCA CRASH", UI_CRASH_INK, UI_CRASH_BG, 1);
    hexs(b, c->vec);
    draw_text_line(10, 40, 220, &AF_M, b, UI_CRASH_INK, UI_CRASH_BG, 0);
    hexs(b, c->pc);
    draw_text_line(10, 60, 220, &AF_M, b, UI_CRASH_INK, UI_CRASH_BG, 0);
    hexs(b, c->emu);
    draw_text_line(10, 84, 220, &AF_M, b, UI_CRASH_INK, UI_CRASH_BG, 0);
    hexs(b, c->dbg);
    draw_text_line(10, 102, 220, &AF_M, b, UI_CRASH_INK, UI_CRASH_BG, 0);
    hexs(b, c->rets);
    draw_text_line(10, 120, 220, &AF_M, b, UI_CRASH_INK, UI_CRASH_BG, 0);
    t0 = fm1_ticks();
    while ((uint32_t)(fm1_ticks() - t0) < 4000u * 1000u * FM1_TICKS_PER_US)
        ;
    fm1_reboot();
}

/* power-on: the parts with their default sounds (TRK_DEF); the sequencers empty */
static void felucca_init(void)
{
    uint32_t i;
    chain_defaults(&chain_config);
    for (i = 0; i < G_COUNT; i++)
        song.g[i] = GP[i].def;
    undo_depth++;                             /* (no undo copy of the power-on loads) */
    fm6_init();                               /* every track's FM6 patch: the init voice */
    for (i = 0; i < NTRK; i++) {
        track_t *t = &trk[i];
        track_defaults(t);
        set_engine_of(t, TRK_DEF[i][0]);
        apply_preset_to(t, TRK_DEF[i][1]);    /* with its sends */
        t->engine = t->eng_req;
        eng_mem_claim(t);                     /* (zeros already: no note can come before) */
        track_defaults_steps(t);              /* (a sound load never touches them) */
        if (!FELUCCA_JUNO && TRK_DEF[i][2])            /* (Yei 0.4: no patterns, no sequencer) */
            load_pat16(t, PATTERNS[TRK_DEF[i][2] - 1u].note, PATTERNS[TRK_DEF[i][2] - 1u].flags);
        pat_sig[i] = steps_sig(t);            /* a default pattern, not the user's */
#if FELUCCA_JUNO
        if (i)
            t->p[P_MUTE] = 1;                 /* Jr-106: one instrument (track 1) */
#endif
        pat_last[i] = TRK_DEF[i][2];
    }
    undo_depth--;
    song.sel = 0;
    song.master_q12 = 2048;                   /* (the pot's level replaces it before the audio starts: master_boot) */
    ui.home = 1;
    ui.force = 1;
}

/* The power-on LED sweep (1.1, hal/fm1_led_anim.h: a soft light over the keys left to right, then the buttons swell
 * and settle on the glow; ~0.70 s), started before the scan and run by it: nothing waits for it, the splash's 430 ms
 * and the first ~0.27 s of the UI go by under it (the UI's LEDs from its end, or at once on a key or a button down).
 * Every LEDS setting: it is no idle glow; with DIM HI / DIM LO it ends on that glow (and is drawn over that glow
 * level), with OFF / INV dark. Not with MENU > ANIM OFF (no motion: the LEDs as the UI has them at once), not after a crash (a crash record newer than the last boot saw: the crash screen's
 * reset), a hang (a WDT reset) or a failed boot (bootguard: the last one died within its first 30 s): straight to the
 * UI. The UBOOT paths never get here. */
static uint32_t crash_seen __attribute__((section(".noinit")));   /* fm1_crash.count at the last boot */
static uint8_t boot_clean;                    /* no crash, hang (WDT) or failed boot before this one (boot_leds):
                                               * the sweep runs and the autosave is restored (project.c autosave_boot) */
static void boot_leds(void)
{
    uint32_t crashed = fm1_crash.magic == FM1_CRASH_MAGIC && fm1_crash.count != crash_seen
#if FELUCCA_CPU2
                       && fm1_crash.core != 1u    /* (the second core's own fault left core 0 playing) */
#endif
                       ;
    crash_seen = fm1_crash.count;
    boot_clean = !crashed && !bootguard.failed && !(fm1_boot.p3_rst & 4u);
#if YEI && FELUCCA_FLASH && BOARD_SMK37
    last_skip = crashed || (fm1_boot.p3_rst & 4u);  /* (0.6.1: a boot cut short by the power switch is no crash) */
#endif
    fm1_led_dim_level(settings_leds == LEDS_DIM_LO);
    if (boot_clean && !(ui_prefs & PREF_ANIM_OFF))
        fm1_led_anim_start(settings_leds == LEDS_DIM || settings_leds == LEDS_DIM_LO);
}

#if FELUCCA_CPU2 && YEI
/* the second core's test at power-on (after LIVEnPERF's cpu1.c, SLOOP's dualcore branch): 64 steps of an LCG, run
 * from the flash as the render will; a wrong or late answer holds it: one core until power-off (fm1_c1_bar) */
static volatile uint32_t c1_test_out;
static uint8_t c1_test_bad;                             /* (console) */
static uint32_t c1_lcg(uint32_t x)
{
    uint32_t i;
    for (i = 0; i < 64u; i++)
        x = x * 1664525u + 1013904223u;
    return x;
}
static void c1_test_job(uint32_t arg) { c1_test_out = c1_lcg(arg); }
static void c1_selftest(void)
{
    if (!fm1_c1_on)
        return;
    c1_test_out = 0;
    if (!fm1_cpu1_run(c1_test_job, 20261224u) || fm1_cpu1_wait() != 0 || c1_test_out != c1_lcg(20261224u)) {
        if (!fm1_c1_gave_up) {                          /* (in time, but wrong: fm1_cpu1_wait did not see it) */
            fm1_cpu1_hold();
            fm1_cpu1_bar();
            fm1_c1_gave_up = 1;
        }
        c1_test_bad = 1;
    }
}
#endif
static void fm1_main(void)
{
    uint32_t ms;
#if FELUCCA_CPU2
    uint8_t c1_told = 0;                                /* 2ND CORE MISREAD shown (and, not the Yei, ON cleared) */
#endif
    persist_boot();
#if FELUCCA_OTA
    if (flash_ok)
        ota_boot_cleanup();                             /* staging area left by an update */
#endif
    settings_init();
    usb_serial_apply();                                 /* (#67: the saved USB SERIAL before usb_start) */
    lcd_init();
    draw_splash();                                      /* ui_draw.c (1.1.5) */
    if (felucca_dbg.magic != DBG_MAGIC) {
        memset(&felucca_dbg, 0, sizeof felucca_dbg);
        felucca_dbg.magic = DBG_MAGIC;
    }
    felucca_dbg.boots++;
    felucca_dbg.max_us = 0;
    felucca_dbg.in_audio = 0;                       /* .noinit: a reset inside the audio ISR left it set, and
                                                       TIMER5 would treat every tick as nested (no USB poll) */
    felucca_dbg.prev_stage = felucca_dbg.stage;     /* a WDT reset leaves the last breadcrumb here */
    felucca_dbg.prev_page = felucca_dbg.page;
    felucca_dbg.prev_home = felucca_dbg.home;
    felucca_dbg.prev_frames = felucca_dbg.ui_frames;
    felucca_dbg.prev_rst = fm1_boot.p3_rst;
    fm1_input_init();
#if BOARD_SMK37 && FELUCCA_FLASH
    fl_leds_ready = 1;
#endif
    fm1_adc_init();
#if BOARD_SMK37 && FELUCCA_FLASH
    if (flash_ok)                                   /* the factory key / pad velocity curves (USRTRIM, read only) */
        smk_trim_load(fm1_xip_ptr(SMK_TRIM_FLASH));
#endif
    panel_init();
    felucca_init();
    master_boot();
    kb_boot_hold = 1;                         /* #137: no notes from the keys before the UI (seq.c keyboard_block) */
#if FELUCCA_CPU2
    if (!bootguard.failed && (YEI || (ui_prefs2 & (PREF_CPU2_ON >> 16)))) {   /* (the Yei: at every power-on) */
        /* the second core (hal/fm1_cpu1.h; fx.c mix_block hands it parts), at power-on, before the audio and
         * the timers (started later it never reaches its entry). It starts in the chip's ROM: the PC limits open
         * meanwhile. MENU > 2ND CORE OFF (the default), a crash in the last boot's first 30 s, or no answer: it is
         * never started, one core, as 1.6 */
        fm1_guard_pc_open();
        fm1_cpu1_start();
        fm1_guard_enable(FM1_GUARD_PC);
#if YEI
        c1_selftest();                                  /* (as LIVEnPERF's cpu1_boot) a job it must answer right, or one core */
#endif
    }
#endif
    audio_init();
    usb_start();
#if FELUCCA_UART
    uart_midi_init();
#endif
    boot_leds();
    timer5_start();
    fm1_guard_lock_top();
    fm1_irq_enable_all();
    fm1_delay_ms(30);
    if ((fm1_in.buttons & FM1_OCT_BOTH) == FM1_OCT_BOTH) {
        panel_setup();                        /* OCT- + OCT+ held at power-on */
        settings_save();
    }
    autosave_boot(boot_clean);                /* (1.2) the last session's music, under the splash */
#if BOARD_SMK37 && FELUCCA_JUNO
    yei_store_init();                         /* Yei Edition: the user's versions of the presets, the order (yei_store.c) */
#if FELUCCA_FLASH
    jr_old_cleared = st_owner_cleared;        /* (YEI-G-10: jr_boot says OLD DATA CLEARED, once) */
#endif
    jr_last_on = (uint16_t)last_boot();       /* (0.6.1) the preset that was playing: yei_last.c */
    master_boot();                            /* (0.6.2) .. and VOLUME: at once, no glide from the default */
    jr_boot();                                /* Jr-106: track 1 JUNO, the others muted, the Jr-106 screen (jr106.c) */
#endif
    for (ms = 0; ms < 400u; ms += 10u) {      /* the splash; the pot followed (MIDI IN plays under it) */
        fm1_delay_ms(10);
        master_poll();
    }
    kb_boot_hold = 0;
    lcd_fill(0, 0, 240, 240, T_BG);
    scrn.idle = fm1_ms;                        /* (MENU > SCREEN OFF: from here) */

    for (;;) {
        uint32_t m = fm1_ms;
        fm1_wdt_feed();
        usb_retry(fm1_ms);
        if (fm1_ms > 30000u && bootguard.pending) {     /* a crash or hang in the first 30 s counts */
            bootguard_clear(&bootguard);
        }
#if FELUCCA_CPU2
        uint32_t c1_why = *(volatile uint8_t *)&fm1_c1_gave_up;   /* (the ISR's) */
        if (c1_why && c1_why != 3u && !c1_told) {       /* (3: barred since an earlier start, which said it) */
            c1_told = 1;                                /* (once: ON set again afterwards stays, for the next power-on) */
#if !YEI                                                /* (the Yei has no 2ND CORE row: nothing to clear or save) */
            if (ui_prefs2 & (PREF_CPU2_ON >> 16)) {
                ui_prefs2 &= (uint8_t)~(PREF_CPU2_ON >> 16);   /* core 1 misread or stopped answering on this FM-1: one
                                                         * core from now on (MENU > 2ND CORE ON tries again) */
                settings_later();
            }
#endif
            ui_message("2ND CORE MISREAD: OFF");     /* (ui.msg: 23 characters at most) */
        }
#endif
        {
            int32_t b = fm1_adc_read(FM1_ADC_BATT);     /* battery: slow IIR */
            static int32_t acc;                         /* x32 (0.6.2: (b - raw) / 32 in whole steps was 0 up to 31 off:
                                                         * the first reading stayed for hours, then lagged by 31) */
            if (b > 0) {
                acc = song.batt_raw ? acc + b - acc / 32 : b * 32;
                b = acc / 32 - song.batt_raw;
                if (b > 1 || b < -1)                    /* (one off: the number would flicker) */
                    song.batt_raw = acc / 32;
            }
        }
        master_poll();
        {   /* OCT- + OCT+ held 5 s: enter UBOOT with RAM intact (debug / update); a countdown
             * shows from 2 s over the whole screen (the menu and the dialogs too: ui_draw), letting
             * go cancels it */
            static uint32_t t0;
            uint32_t both = (1u << panel.btn[B_OCTDN]) | (1u << panel.btn[B_OCTUP]);
            if ((fm1_in.buttons & both) != both) {
                if (ui.uboot) {
                    ui.uboot = 0;
                    ui.force = 1;                       /* what the countdown covered */
                    ui_message("UPDATE CANCELLED");
                }
                t0 = fm1_ms;
            } else if (fm1_ms - t0 > 2000u && fm1_ms - t0 <= 5000u) {
                uint32_t left = (5000u - (fm1_ms - t0) + 999u) / 1000u;
                if (left != ui.uboot) {
                    ui.uboot = (uint8_t)left;
                    ui.force = 1;
                }
            } else if (fm1_ms - t0 > 5000u) {
                flash_settle();                         /* (0.6: saves that wait for silence, now) */
                fm1_audio_stop();
                scr_wake_now();
                lcd_fill(0, 0, 240, 240, T_BG);
                draw_text_box(0, 110, 240, &AF_M, "UBOOT", T_THEME, 1);
                usb_detach();
                fm1_delay_ms(30);
                bootguard_clear(&bootguard);            /* intentional reset: not a failed boot */
                fm1_enter_uboot();
            }
        }
#if FELUCCA_OTA
        ed_service();                                   /* web editor SysEx */
        if (!ed_held)                                   /* (its write waits for silence: the frame is its own) */
            ota_service();                              /* M-UPGRADE handshake */
        if (usb.ota_req) {                              /* M-UPGRADE upgrade command */
            usb.ota_req = 0;
            panic_req = (1u << NTRK) - 1u;               /* every track (bit per track) */
            scr_wake_now();                             /* (its progress on the screen) */
            flash_settle();
            if (flash_ok)
                ota_session();                          /* returns only if nothing was committed */
            lcd_fill(0, 0, 240, 240, T_BG);
            ui.force = 1;
        }
#endif
        if (usb.uboot_req) {                            /* SysEx F0 22 24 35 7D F7 from the host */
            flash_settle();
            fm1_audio_stop();
            scr_wake_now();
            lcd_fill(0, 0, 240, 240, T_BG);
            draw_text_box(0, 110, 240, &AF_M, "UBOOT (USB)", T_THEME, 1);
            fm1_delay_ms(20);
            usb_detach();
            fm1_delay_ms(30);
            bootguard_clear(&bootguard);
            fm1_enter_uboot();
        }
#if FELUCCA_CDC
        cdc_task();
#endif
        felucca_dbg.ui_frames++;
        felucca_dbg.page = ui.page;
        felucca_dbg.home = UI_HOME;
        felucca_dbg.stage = 1;
        ui_input();
        settings_poll();                              /* queued saves: once it is quiet (quiet.c) */
        autosave_poll();                              /* (1.2) the music, stopped and idle: project.c */
#if BOARD_SMK37 && FELUCCA_JUNO
        last_poll();                                  /* (Yei 0.6.1) the preset playing: yei_last.c */
#endif
        yei_idle_poll();                              /* (YEI-G-05) a store sector erased ahead: project.c */
        felucca_dbg.stage = 2;
#if BOARD_SMK37
        smk_grid();
#endif
        ui_leds();
#if BOARD_SMK37
        smk_faders();
        smk_wheels();
        padled_flush();                                 /* the pads' colours, between LCD transfers */
#endif
        ui_draw();
        felucca_dbg.stage = 9;
        while (fm1_ms - m < 15u) {                               /* ~60 UI frames/s at most */
            ui_input();
#if BOARD_SMK37
            smk_wheels();                       /* (bends follow the wheel, not the screen) */
#if YEI
            smk_faders();                       /* (.. and the faders: the sound does not wait for the next frame) */
#endif
            smk_grid();
#endif
#if FELUCCA_OTA
            ed_service();                       /* editor replies without waiting for the next frame */
#endif
        }
    }
}

void fm1_cstart(void)
{
    uint32_t *s, *d, p3, src, wdt, boot_mode;
#if FELUCCA_CPU2
    fm1_cpu1_halt();                           /* (after Jangada, X0X): a second core still running from before
                                                * this reset (a watchdog, a fault, another firmware) would read the RAM
                                                * cleared below */
#endif
    fm1_time_init();
#if FELUCCA_CPU2 && YEI
    fm1_supplies_stock();                       /* (two cores, as LIVEnPERF 2.7 and M-VAVE's own firmware) VDC14 1.60 V,
                                                 * SYSVDD 1.38 V: at the boot loader's lower ones, with both cores
                                                 * running, some units read the flash and the SRAM wrong (fm1_sys.h) */
#endif
    fm1_reset_reason();
    p3 = fm1_boot.p3_rst;
    src = fm1_boot.rst_src;
    wdt = fm1_boot.wdt_con;
    fm1_wdt_arm(0x0D);
    if ((p3 & 1u) && !(p3 & (4u | 0x40u)))
        bootguard_clear(&bootguard);            /* a power-on (not a watchdog or soft reset): no failed boot to count */
    boot_mode = bootguard_begin(&bootguard);
    if (boot_mode == BOOT_ROM)
        fm1_enter_uboot();
    fm1_irq_init();
    for (d = _bss_start; d < _bss_end; d++)
        *d = 0;
    for (d = _pool_start; d < _pool_end; d++)
        *d = 0;
    for (s = _data_load, d = _data_start; d < _data_end; s++, d++)
        *d = *s;
    for (s = _rt_load, d = _rt_start; d < _rt_end; s++, d++)
        *d = *s;                                /* flash driver code that must run from RAM */
#if FELUCCA_CPU2
    for (s = _c1_load, d = _c1_start; d < _c1_end; s++, d++)
        *d = *s;                                /* the second core's waiting loop (hal/fm1_cpu1.h) */
    for (s = _hot_load, d = _hot_start; d < _hot_end; s++, d++)
        *d = *s;                                /* the heaviest voices' loops (JE_HOT) */
#endif
    fm1_mailbox_clear();
    fm1_guard_enable(FM1_GUARD_STACK | FM1_GUARD_WRITE | FM1_GUARD_BUS | FM1_GUARD_PC);
    fm1_boot.p3_rst = (uint8_t)p3;
    fm1_boot.rst_src = src;
    fm1_boot.wdt_con = (uint8_t)wdt;
#if FELUCCA_OTA
    if (boot_mode == BOOT_RECOVERY || recovery_key())
        recovery_main();                        /* never returns */
#else
    if (boot_mode == BOOT_RECOVERY)
        fm1_enter_uboot();
#endif
    fm1_main();
    for (;;)
        ;
}
