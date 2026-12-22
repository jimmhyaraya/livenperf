/* SPDX-License-Identifier: GPL-3.0-only */
/* QA 2.0 (2026-12-17): the whole MIDI implementation from an EXTERNAL CONTROLLER's point of view, on the real firmware
 * (tests/editor_host.c: flash in RAM, the screen's texts). FM-1, or the SMK-37 with -DBOARD_SMK37=1. Nothing in the
 * firmware is changed. Each check prints "OK <id>" or "HALLAZGO <id>" (a finding), "INFO" for what is measured.
 *
 *   A  factory channels and maps, collisions between them
 *   B  PLAY channel: notes, velocity, sustain, bend, CCs, the note-off after a sound change, other channels
 *   C  MULTI and the PLAYER channels (P1 P2 P3 DR) in 2.0
 *   D  the remote: buttons CC 102-115, KNOB 1-4 CC 116-119, SELECT / LEVELS / ALGO CC 86-88, the direct CCs
 *   E  the pedal: its 15 actions with their factory codes, rehearsal and SHOW
 *   F  generic controllers: knob banks (CC 21-28, 70-77, 1, 74), drum pads (ch 10, notes 36-51), sweeps
 *   G  aftertouch (channel / poly)
 *   H  Program Change (OFF / ON)
 *   I  clock and transport in (SYNC USB / TRS), clock out
 *   J  MIDI OUT: what the keys send, on which channel; a DAW that echoes everything back (loop)
 *   K  LEARN (remote, pedal)
 *   L  SHOW: everything above again, no flash write
 *   Z  fuzz: random MIDI on every channel, rehearsal and SHOW, invariants (ASan / UBSan in run_midi20.sh)
 * Usage: midi20_test [all | fuzz S0 S1 N | glo DIR] */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdarg.h>
#ifndef LNP_VIEW
#define LNP_VIEW 1
#endif
static const char *qa_ln(const char *s);
static uint16_t qa_ro(uint32_t c, uint32_t a, uint32_t n);
#define rgb565_over(a, b, c) QA_RO_##a, b, c)
#define QA_RO_uint32_t rgb565_over_real(uint32_t
#define QA_RO_c qa_ro(c
#define lnp_names(x) QA_LN_##x)
#define QA_LN_const lnp_names_real(const
#define QA_LN_s qa_ln(s
#include "../editor_host.c"
#undef rgb565_over
#undef lnp_names

#define BRD (BOARD_SMK37 ? "SMK" : "FM-1")
typedef struct { char s[40]; uint16_t c; } qa_txt_t;
static qa_txt_t qa_tx[400];
static uint32_t qa_ntx, qa_txt_arm, qa_txt_on;
static uint16_t qa_txt_c;
static uint16_t qa_ro(uint32_t c, uint32_t a, uint32_t n)
{
    if (n == 15u && a == 15u)
        qa_txt_arm = 1, qa_txt_c = (uint16_t)c;
    return rgb565_over_real(c, a, n);
}
static const char *qa_ln(const char *s)
{
    const char *r = lnp_names_real(s);
    if (qa_txt_arm) {
        qa_txt_arm = 0;
        if (qa_txt_on && qa_ntx < sizeof qa_tx / sizeof qa_tx[0]) {
            snprintf(qa_tx[qa_ntx].s, sizeof qa_tx[0].s, "%s", r);
            qa_tx[qa_ntx++].c = qa_txt_c;
        }
    }
    return r;
}

/* ------------------------------------------------------------------ report */
static int nok, nfind;
static char sec[8];
static void ok(const char *id, const char *fmt, ...)
{
    va_list a;
    va_start(a, fmt);
    printf("OK       %s %s-%s ", BRD, sec, id);
    vprintf(fmt, a);
    printf("\n");
    va_end(a);
    nok++;
}
static void find(const char *id, const char *fmt, ...)
{
    va_list a;
    va_start(a, fmt);
    printf("HALLAZGO %s %s-%s ", BRD, sec, id);
    vprintf(fmt, a);
    printf("\n");
    va_end(a);
    nfind++;
}
static void info(const char *fmt, ...)
{
    va_list a;
    va_start(a, fmt);
    printf("INFO     %s %s ", BRD, sec);
    vprintf(fmt, a);
    printf("\n");
    va_end(a);
}
#define EXPECT(id, cond, ...) do { if (cond) ok(id, __VA_ARGS__); else find(id, __VA_ARGS__); } while (0)

/* ------------------------------------------------------------------ the harness */
static uint32_t phys, keys;
static uint32_t out_log[4096], out_n;                   /* MIDI OUT packets seen */
static int loopback;                                    /* a DAW echoing every note / CC out back in (cable 0) */
static uint32_t loop_fed;
static uint32_t show_flash0, show_watch;
static uint32_t flash_w(void) { return fl_erases + fl_progs; }
static void drain_out(void)
{
    while (mo_r != mo_w) {
        uint32_t p = midi_out_q[mo_r % MQ];
        mo_r++;
        if (out_n < 4096u)
            out_log[out_n++] = p;
        if (loopback) {
            uint32_t cin = p & 15u;
            if (cin >= 8u && cin <= 0xEu) {
                midi_in_event(p & ~0xF0u);
                loop_fed++;
            }
        }
    }
}
static void frame1(void)
{
    uint32_t old = fm1_in.buttons, now = phys | fm1_remote_btn;
    fm1_in.buttons = now;
#if BOARD_SMK37
    fm1_in.pressed |= now & ~old;
    fm1_in.released |= old & ~now;
#else
    edges_btn |= now & ~old;
#endif
    fm1_in.notes = keys;
    ui_frame();
    lnp_poll();
    drain_out();
}
static void frames(uint32_t n) { while (n--) frame1(); }
static void wait_ms(uint32_t ms) { uint32_t t0 = fm1_ms; while (fm1_ms - t0 < ms) frame1(); }
static uint32_t BIT(uint32_t b) { return 1u << panel.btn[b]; }
static void tap(uint32_t b) { phys |= BIT(b); frames(3); phys &= ~BIT(b); frames(3); }
static void hold(uint32_t b, uint32_t ms) { phys |= BIT(b); wait_ms(ms); phys &= ~BIT(b); frames(3); }
static void knob(uint32_t role, int32_t d)
{
#if BOARD_SMK37
    fm1_in.enc_steps[panel.enc[role]] += d * panel.dir[role];
#else
    encs[panel.enc[role]] += d * panel.dir[role];
#endif
    frames(2);
}
/* a channel message from the computer (cable 0) or the TRS jack (cable 1), as usb.c / midi_uart.c queue it */
static void msg(uint32_t st, uint32_t d1, uint32_t d2) { midi_in_event((st >> 4) | st << 8 | (d1 & 127u) << 16 | (d2 & 127u) << 24); }
static void msg_trs(uint32_t st, uint32_t d1, uint32_t d2)
{
    midi_in_q[mi_w % MQ] = 0x10u | (st >> 4) | st << 8 | (d1 & 127u) << 16 | (d2 & 127u) << 24;
    mi_w++;
}
static void cc(uint32_t ch, uint32_t n, uint32_t v) { msg(0xB0u | (ch - 1u), n, v); frames(2); }
static void non(uint32_t ch, uint32_t n, uint32_t v) { msg(0x90u | (ch - 1u), n, v); frames(2); }
static void noff(uint32_t ch, uint32_t n) { msg(0x80u | (ch - 1u), n, 0); frames(2); }
static void pedal(uint32_t ch, uint32_t c) { cc(ch, c, 127); cc(ch, c, 0); wait_ms(200); }
static void snap(void)
{
    uint8_t mt = ui.msg_t, bt = ui.bpm_t;
    qa_ntx = 0, qa_txt_on = 1;
    ui.force = 1;
    ui_draw();
    qa_txt_on = 0;
    ui.msg_t = mt, ui.bpm_t = bt;
}
static int tx_has(const char *s)
{
    uint32_t i;
    for (i = 0; i < qa_ntx; i++)
        if (strstr(qa_tx[i].s, s))
            return 1;
    return 0;
}
static const char *msg_now(void) { return ui.msg_t ? ui.msg : ""; }
static uint32_t gate_on(uint32_t t)
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++)
        n += trk[t].v[i].active && trk[t].v[i].gate;
    return n;
}
static uint32_t gate_all(void) { uint32_t t, n = 0; for (t = 0; t < NPART; t++) n += gate_on(t); return n; }
static uint32_t act_all(void)
{
    uint32_t t, i, n = 0;
    for (t = 0; t < NTRK; t++)
        for (i = 0; i < NVOICE; i++)
            n += trk[t].v[i].active;
    return n;
}
/* the drums' hits since drums.hits was cleared (drums.c drum_on: the drums are not in trk[].v) */
static uint32_t dr_hits(void) { uint32_t i, n = drums.hits; for (i = 0; i < NDRUM; i++) n += drums.v[i].active; return n; }
static void all_notes_off(void)
{
    uint32_t c, n;
    for (c = 0; c < 16u; c++) {
        for (n = 0; n < 128u; n++)
            msg(0x80u | c, n, 0), frames(n % 16u == 15u);
        msg(0xB0u | c, 64, 0);
        msg(0xE0u | c, 0, 64);
        frames(1);
    }
    frames(4);
}

/* ------------------------------------------------------------------ setup (as show_test.c) */
static const char *const SNM[4] = {"OPENER", "RIVER", "NEON", "DUSK"};
static void setup(void)
{
    uint32_t k, i;
    harness_init();
    frames(200);
    for (k = 0; k < 4u; k++) {                           /* four songs, BPM 90 98 106 114, five sounds each */
        song.g[G_BPM] = (int16_t)(90 + 8 * k);
        lnp_put(k, 1);
        lnp_load_now(k);
        for (i = 3; i < 5u; i++) {
            song.sel = (uint8_t)(i % NPART);
            lnp_put_snd(i, i % NPART);
        }
        song.sel = 0;
        lnp_nm_sync();
        memset(lnp_nm, ' ', 12);
        memcpy(lnp_nm, SNM[k], strlen(SNM[k]));
        lnp_put_hdr(k);
        lnp_put(k, 1);
    }
    lnp_set.n = 3;
    for (k = 0; k < 3u; k++)
        lnp_set.slot[k] = (uint8_t)k;
    lnp_set.rsv[2] &= (uint8_t)~LNP_R2_ALLS;
    lnp_rmt_sync();
    lnp_set_touch();
    lnp_set_save();
    lnp_load_now(0);
    frames(100);
#if BOARD_SMK37
    if (lnp_gd)
        lnp_gd_close(1);
#endif
    ui.home = 0, lnp_stage = 1, song.sel = 0;
    lnp_play_place(0);
    frames(60);
    out_n = 0;
}
static void enter_show(void)
{
    uint32_t i;
    phys = keys = 0;
    for (i = 0; i < 6u && (!lnp_stage || ui.menu); i++)
        tap(B_HOME);
    hold(B_HOME, 3300);
    if (lnp_ask)
        tap(B_EDIT);
    frames(10);
    show_flash0 = flash_w();
}
static void exit_show(void)
{
    phys = keys = 0;
    hold(B_HOME, 3300);
    frames(10);
}
static void to_stage(void)
{
    uint32_t i;
    phys = keys = 0;
    for (i = 0; i < 8u && (!lnp_stage || ui.menu || ui.layer); i++)
        tap(B_HOME);
    frames(4);
}
static void stop_play(void) { if (song.playing) { transport_req = 2; frames(4); } }

/* ------------------------------------------------------------------ A: factory */
static void sec_A(void)
{
    uint32_t a, i, n = 0;
    strcpy(sec, "A");
    EXPECT("canales", lnp_play == 2u && lnp_rctl == 1u && lnp_pedset == 1u && !lnp_multi && lnp_mpc_off,
           "fabrica: PLAY 1, CONTROL SAME, PEDAL SAME, MULTI OFF, PC OFF (play %u ctl %u ped %u multi %u pcoff %u)",
           lnp_play, lnp_rctl, lnp_pedset, lnp_multi, lnp_mpc_off);
    info("canales PLAYER: P1 %d P2 %d P3 %d DR %d; SYNC %d OUT %d CLOCK OUT %d DRMAP %d", song.g[G_CH1], song.g[G_CH2],
         song.g[G_CH3], song.g[G_DRCH], song.g[G_SYNC], song.g[G_MIDI], song.g[G_CLKOUT], song.g[G_DRMAP]);
    /* the same code on the same channel, pedal x remote (both on channel 1 by default) */
    for (a = 0; a < LNP_PA; a++)
        for (i = 0; i < LNP_RC; i++)
            if (lnp_ped[a] != LNP_PED_OFF && lnp_ped[a] == lnp_rc[i] && !lnp_rch[i]) {
                find("choque", "el pedal %s y el remoto %s usan el mismo CC %u en el mismo canal (PEDAL SAME = CONTROL)",
                     LNP_PAN[a], LNP_RCN[i], lnp_ped[a]);
                n++;
            }
    if (!n)
        ok("choque", "pedal y remoto sin codigos repetidos");
    /* the pedal's codes a generic controller sends without asking (knob banks): 20..31 */
    for (a = n = 0; a < LNP_PA; a++)
        n += lnp_ped[a] >= 20u && lnp_ped[a] <= 31u;
    info("%u acciones de pedal en CC 20-31 por fabrica, en el canal 1 (= PLAY): CC que muchos controladores usan para perillas", n);
}

/* ------------------------------------------------------------------ B: PLAY */
static void sec_B(void)
{
    uint32_t t, g, place0;
    strcpy(sec, "B");
    to_stage();
    lnp_play_place(0);
    frames(4);
    t = song.sel;
    non(1, 60, 100);
    EXPECT("nota", gate_on(t) == 1u, "nota en canal 1 (PLAY) suena en el sonido elegido (player %u, voces %u)", t, gate_on(t));
    noff(1, 60);
    wait_ms(50);
    EXPECT("nota-off", gate_on(t) == 0u, "note-off la suelta");
    non(2, 60, 100);
    non(5, 61, 100);
    non(16, 62, 100);
    EXPECT("otros", gate_all() == 0u, "canales 2, 5, 16 ignorados con MULTI OFF (voces %u)", gate_all());
    noff(2, 60), noff(5, 61), noff(16, 62);
    drums.hits = 0;
    non(10, 36, 100);
    audio_blocks(4);
    EXPECT("pads10", dr_hits() != 0u,
           "canal 10 (pads de bateria de casi todo controlador) toca la bateria tambien con MULTI OFF (decision coordinador M5; golpes 0x%x)",
           dr_hits());
    noff(10, 36);
    /* a sound changed with a key held: its note-off still ends it */
    place0 = lnp_place;
    non(1, 64, 100);
    t = song.sel;
    lnp_sound_step(1);
    frames(4);
    info("SELECT +1: lugar %u -> %u, player %u -> %u", place0, lnp_place, t, song.sel);
    noff(1, 64);
    wait_ms(50);
    EXPECT("cambio", gate_all() == 0u, "nota mantenida al cambiar de sonido: su note-off la suelta (voces %u)", gate_all());
    lnp_play_place(place0);
    frames(4);
    /* velocity */
    {
        uint32_t v1, v2, i;
        non(1, 60, 20);
        v1 = 0;
        for (i = 0; i < NVOICE; i++)
            if (trk[song.sel].v[i].active && trk[song.sel].v[i].gate)
                v1 = trk[song.sel].v[i].vel;
        noff(1, 60);
        non(1, 60, 127);
        v2 = 0;
        for (i = 0; i < NVOICE; i++)
            if (trk[song.sel].v[i].active && trk[song.sel].v[i].gate)
                v2 = trk[song.sel].v[i].vel;
        noff(1, 60);
        EXPECT("velocidad", v2 > v1, "velocidad 20 vs 127 llega a la voz (%u vs %u)", v1, v2);
    }
    /* sustain */
    cc(1, 64, 127);
    non(1, 67, 100);
    noff(1, 67);
    wait_ms(100);
    g = gate_on(song.sel);
    cc(1, 64, 0);
    wait_ms(100);
    EXPECT("sustain", g == 1u && gate_on(song.sel) == 0u, "CC 64 sostiene y suelta (con pedal %u, sin pedal %u)", g,
           gate_on(song.sel));
    /* sustain down, sound changed, sustain up: nothing left */
    cc(1, 64, 127);
    non(1, 69, 100);
    noff(1, 69);
    lnp_sound_step(1);
    frames(4);
    cc(1, 64, 0);
    wait_ms(100);
    EXPECT("sustain-cambio", gate_all() == 0u, "sustain apretado, cambio de sonido, sustain arriba: nada colgado (voces %u)",
           gate_all());
    lnp_play_place(place0);
    frames(4);
    /* bend */
    msg(0xE0u, 0, 127);
    frames(2);
    EXPECT("bend", trk[song.sel].bend > 8000, "pitch bend al sonido elegido (%d)", trk[song.sel].bend);
    {
        uint32_t t0 = song.sel;
        lnp_sound_step(1);
        frames(4);
        msg(0xE0u, 0, 64);
        frames(2);
        EXPECT("bend-cambio", trk[t0].bend == 0, "rueda soltada tras cambiar de sonido: el anterior vuelve a 0 (%d)", trk[t0].bend);
        lnp_play_place(place0);
        frames(4);
    }
    /* standard CCs */
    {
        int16_t lv = trk[song.sel].p[P_LEVEL], ex;
        cc(1, 7, 20);
        EXPECT("cc7", trk[song.sel].p[P_LEVEL] != lv, "CC 7 cambia el LEVEL del sonido elegido (%d -> %d)", lv,
               trk[song.sel].p[P_LEVEL]);
        cc(1, 7, 100);
        cc(1, 11, 30);
        ex = ex_off[song.sel];
        cc(1, 11, 127);
        EXPECT("cc11", ex == 97, "CC 11 EXPRESSION (ex_off %d)", ex);
        {
            int16_t snap_p[P_COUNT];
            memcpy(snap_p, trk[song.sel].p, sizeof snap_p);
            cc(1, 1, 127);
            cc(1, 1, 0);
            EXPECT("cc1", !memcmp(snap_p, trk[song.sel].p, sizeof snap_p),
                   "CC 1 (rueda de modulacion) no cambia nada del sonido (sin efecto)");
            if (!memcmp(snap_p, trk[song.sel].p, sizeof snap_p))
                info("CC 1 (mod wheel) no hace nada en el sonido: un teclado nuevo espera vibrato o brillo");
        }
    }
    all_notes_off();
}

/* ------------------------------------------------------------------ C: MULTI */
static void sec_C(void)
{
    uint32_t pl[5], i;
    strcpy(sec, "C");
    to_stage();
    lnp_multi = 1;
    lnp_rmt_sync();
    frames(4);
    lnp_play_place(lnp_place_of(2));                     /* the third sound chosen */
    frames(4);
    {
        uint32_t t = song.sel;
        non(1, 60, 100);
        info("MULTI ON: elegido el 3er sonido (player %u). Nota en canal 1 (PLAY y tambien P1) suena en player(s): %u%u%u",
             t, gate_on(0) > 0, gate_on(1) > 0, gate_on(2) > 0);
        EXPECT("play-multi", gate_on(t) == 1u && gate_all() == 1u,
               "con MULTI ON el canal PLAY sigue tocando el sonido elegido (player %u: %u voces; total %u)", t, gate_on(t),
               gate_all());
        noff(1, 60);
    }
    /* which sound a channel plays, as sounds are chosen */
    for (i = 0; i < 5u && i < lnp_nsounds(); i++) {
        lnp_play_place(lnp_place_of(i));
        frames(3);
        pl[i] = lnp_tsnd[1];
    }
    info("MULTI ON: el sonido en P2 (canal 2) al elegir los sonidos 1..5 en orden: %u %u %u %u %u", pl[0], pl[1], pl[2], pl[3],
         pl[4]);
    EXPECT("p2-fijo", pl[0] == pl[4], "un secuenciador en canal 2 toca siempre el mismo sonido (lugar %u al inicio, %u al final)",
           pl[0], pl[4]);
    drums.hits = 0;
    non(10, 36, 100);
    audio_blocks(4);
    EXPECT("dr", dr_hits() != 0u, "MULTI ON: canal 10 toca la bateria");
    noff(10, 36);
    lnp_multi = 0;
    lnp_rmt_sync();
    all_notes_off();
    lnp_play_place(0);
    frames(4);
}

/* ------------------------------------------------------------------ D: remote */
static void sec_D(void)
{
    uint32_t p0, b0;
    strcpy(sec, "D");
    to_stage();
    stop_play();
    cc(1, 112, 127);
    cc(1, 112, 0);
    frames(4);
    EXPECT("play", song.playing, "CC 112 (PLAY) arranca");
    cc(1, 112, 127);
    cc(1, 112, 0);
    frames(4);
    EXPECT("stop", !song.playing, "CC 112 otra vez detiene");
    /* SELECT = the sounds in 2.0: the remote's CC 86 */
    p0 = lnp_place;
    cc(1, 86, 65);
    frames(4);
    cc(1, 86, 66);
    wait_ms(300);
    info("CC 86 (remoto PAGES = SELECT): lugar %u -> %u; mensaje '%s'", p0, lnp_place, msg_now());
    EXPECT("select", lnp_place != p0, "CC 86 del remoto cambia de sonido en STAGE (lugar %u -> %u)", p0, lnp_place);
    lnp_play_place(0);
    frames(4);
    p0 = lnp_place;
    {
        int16_t b = song.g[G_BPM];
        cc(1, 87, 10);
        wait_ms(1100);
        cc(1, 87, 20);
        frames(6);
        info("CC 87 (remoto LEVELS = rueda PRESETS) en STAGE: lugar %u -> %u, BPM %d -> %d, capa %u, mensaje '%s'", p0, lnp_place, b,
             song.g[G_BPM], ui.layer, msg_now());
        to_stage();
        lnp_play_place(0);
        song.g[G_BPM] = b;
        frames(4);
    }
    /* ALGORITHM = tempo: CC 88 */
    b0 = (uint32_t)song.g[G_BPM];
    cc(1, 88, 10);
    wait_ms(1100);
    cc(1, 88, 20);
    cc(1, 88, 30);
    frames(4);
    EXPECT("tempo", (uint32_t)song.g[G_BPM] != b0, "CC 88 (ALGO) cambia el tempo en STAGE (%u -> %d)", b0, song.g[G_BPM]);
    song.g[G_BPM] = (int16_t)b0;
    /* KNOB 1-4 */
    {
        int16_t f0 = song.g[G_FILT];
        cc(1, 3, 10);
        wait_ms(50);
        EXPECT("filter", song.g[G_FILT] != f0, "CC 3 FILTER directo (%d -> %d)", f0, song.g[G_FILT]);
        cc(1, 3, 64);
        wait_ms(50);
    }
    /* SEL button (CC 103) */
    cc(1, 103, 127);
    cc(1, 103, 0);
    frames(6);
    info("CC 103 (SEL) en STAGE: capa %u, mensaje '%s'", ui.layer, msg_now());
    to_stage();
    /* a button that never lets go */
    cc(1, 110, 127);
    wait_ms(5600);
    EXPECT("suelta5s", !((remote_lbl >> 8) & 1u), "un boton remoto sin soltar se suelta a los 5 s");
    to_stage();
    all_notes_off();
}

/* ------------------------------------------------------------------ E: pedal */
static void sec_E(int show)
{
    uint32_t c0, p0;
    strcpy(sec, show ? "L" : "E");
    to_stage();
    lnp_load_now(0);
    frames(10);
    lnp_play_place(0);
    frames(4);
    if (show)
        enter_show();
    c0 = lnp_cur;
    pedal(1, 21);
    wait_ms(300);
    info("pedal SONG+ (CC 21): cancion %u -> %u (cue %u) '%s'", c0, lnp_cur, lnp_cue, msg_now());
    EXPECT("song+", lnp_cur != c0 || lnp_cue != LNP_NONE, "SONG+ cambia o pone en cola la cancion");
    pedal(1, 20);
    wait_ms(300);
    EXPECT("song-", lnp_cur == c0, "SONG- vuelve (cancion %u)", lnp_cur);
    p0 = lnp_place;
    pedal(1, 27);
    EXPECT("snd+", lnp_place != p0, "SND+ (CC 27) cambia de sonido (%u -> %u)", p0, lnp_place);
    pedal(1, 26);
    EXPECT("snd-", lnp_place == p0, "SND- (CC 26) vuelve (%u)", lnp_place);
    pedal(1, 22);
    info("PART- (CC 22) con partes ocultas: mensaje '%s'", msg_now());
    pedal(1, 25);
    info("PART# (CC 25 valor 127): cancion %u, mensaje '%s'", lnp_cur, msg_now());
    cc(1, 25, 1);
    cc(1, 25, 0);
    wait_ms(300);
    info("PART# (CC 25 valor 1): cancion %u '%s'", lnp_cur, msg_now());
    lnp_load_now(0);
    frames(10);
    lnp_play_place(0);
    frames(4);
    /* LATCH */
    pedal(1, 28);
    EXPECT("latch", lnp_latch != 0u, "LATCH (CC 28) arma");
    non(1, 60, 100);
    noff(1, 60);
    wait_ms(200);
    EXPECT("latch-suena", gate_on(song.sel) == 1u, "con LATCH la nota queda sonando (%u)", gate_on(song.sel));
    pedal(1, 28);
    wait_ms(200);
    EXPECT("latch-off", gate_all() == 0u && !lnp_latch, "LATCH otra vez suelta (voces %u)", gate_all());
    /* DRUMS */
    pedal(1, 29);
    EXPECT("drums", lnp_drums_muted(), "DRUMS (CC 29) silencia la bateria");
    pedal(1, 29);
    EXPECT("drums-on", !lnp_drums_muted(), "DRUMS otra vez la devuelve");
    /* PUNCH held */
    cc(1, 30, 127);
    frames(4);
    EXPECT("punch", lnp_pon, "PUNCH (CC 30) mantenido activa el efecto");
    cc(1, 30, 0);
    frames(4);
    EXPECT("punch-off", !lnp_pon, "PUNCH soltado lo apaga");
    /* TAP */
    {
        int16_t b = song.g[G_BPM];
        uint32_t k;
        for (k = 0; k < 5u; k++) {
            cc(1, 24, 127);
            cc(1, 24, 0);
            wait_ms(500 - 4 * 16);
        }
        wait_ms(200);
        info("TAP (CC 24) cada 500 ms: BPM %d -> %d", b, song.g[G_BPM]);
        EXPECT("tap", song.g[G_BPM] >= 115 && song.g[G_BPM] <= 125, "TAP cada 500 ms da ~120 BPM (%d)", song.g[G_BPM]);
        song.g[G_BPM] = b;
    }
    /* END, DROP, STOP, MUTE (master: OFF by default) */
    tap(B_PLAY);
    wait_ms(2600);
    info("PLAY: playing %u w1 %u ci %u bg %u layer %u stage %u", song.playing, lnp_w1, ci_on, lnp_bg, ui.layer, lnp_stage);
    pedal(1, 31);
    info("END (CC 31) sonando: '%s' (end_s %u)", msg_now(), lnp_end_s);
    EXPECT("end", lnp_end_s != LNP_S_NONE, "END queda armado");
    pedal(1, 31);
    cc(1, 85, 127);
    frames(4);
    EXPECT("drop", lnp_drop, "DROP (CC 85) mantenido");
    cc(1, 85, 0);
    wait_ms(2500);
    EXPECT("drop-off", !lnp_drop, "DROP soltado vuelve al compas");
    pedal(1, 86);
    info("STOP (CC 86): '%s'", msg_now());
    stop_play();
    if (show)
        EXPECT("flash", flash_w() == show_flash0, "SHOW: ninguna escritura a flash con el pedal (%u)", flash_w() - show_flash0);
    if (show)
        exit_show();
    all_notes_off();
}

/* ------------------------------------------------------------------ F: generic controllers */
static uint32_t actions_seen;
static void sweep(uint32_t ch, uint32_t c, uint32_t ms_each, const char *what)
{
    uint32_t v, c0 = lnp_cur, p0 = lnp_place, l0 = lnp_latch, d0 = lnp_drums_muted(), b0 = (uint32_t)song.g[G_BPM];
    uint32_t pl = song.playing, e0 = lnp_end_s;
    for (v = 0; v <= 127u; v += 4u) {
        msg(0xB0u | (ch - 1u), c, v);
        wait_ms(ms_each);
    }
    wait_ms(400);
    if (lnp_cur != c0 || lnp_cue != LNP_NONE || lnp_place != p0 || lnp_latch != l0 || (uint32_t)lnp_drums_muted() != d0 ||
        (uint32_t)song.g[G_BPM] != b0 || song.playing != pl || lnp_end_s != e0 || lnp_pon || lnp_drop) {
        find("perilla", "%s: girar una perilla que manda CC %u (canal %u) dispara acciones: cancion %u->%u cue %u lugar %u->%u "
                        "latch %u drums %u->%u BPM %u->%d playing %u->%u end %u punch %u drop %u; mensaje '%s'",
             what, c, ch, c0, lnp_cur, lnp_cue, p0, lnp_place, lnp_latch != 0, d0, lnp_drums_muted(), b0, song.g[G_BPM], pl,
             song.playing, lnp_end_s != LNP_S_NONE, lnp_pon, lnp_drop, msg_now());
        actions_seen++;
    }
    /* back */
    lnp_cue = LNP_NONE;
    stop_play();
    if (lnp_latch)
        lnp_latch_off();
    if (lnp_pon)
        lnp_punch_hold(0);
    lnp_drop = 0;
    lnp_end_s = LNP_S_NONE;
    if (lnp_cur != c0)
        lnp_load_now(c0), frames(10);
    if ((uint32_t)lnp_drums_muted() != d0)
        lnp_drums_mute((int)d0);
    lnp_play_place(p0);
    song.g[G_BPM] = (int16_t)b0;
    frames(4);
}
static void sec_F(int show)
{
    uint32_t c;
    strcpy(sec, show ? "LF" : "F");
    to_stage();
    lnp_load_now(0);
    frames(10);
    lnp_play_place(0);
    frames(4);
    if (show)
        enter_show();
    actions_seen = 0;
    /* a Novation-style bank: CC 21-28; an Akai-style: 70-77; an Arturia-style: 74 71 76 77 93 18 19 16; slow sweeps */
    for (c = 21; c <= 28; c++) {
        char w[40];
        snprintf(w, sizeof w, "perillas CC 21-28 (tipo Launchkey)");
        sweep(1, c, 30, w);
    }
    for (c = 70; c <= 77; c++)
        sweep(1, c, 30, "perillas CC 70-77 (tipo MPK)");
    {
        static const uint8_t AR[] = {74, 71, 76, 77, 93, 18, 19, 16, 17, 1, 2, 11};
        uint32_t i;
        for (i = 0; i < sizeof AR; i++)
            sweep(1, AR[i], 30, "perillas tipo Arturia / rueda / expresion");
    }
    for (c = 102; c <= 119; c++)
        if (c != 112u && c != 108u)
            sweep(1, c, 30, "CC 102-119 (perillas de algunos controladores)");
    sweep(1, 86, 30, "CC 86");
    sweep(1, 87, 30, "CC 87");
    sweep(1, 88, 30, "CC 88");
    sweep(1, 85, 30, "CC 85");
    sweep(1, 3, 30, "CC 3");
    sweep(1, 9, 30, "CC 9");
    if (!actions_seen)
        ok("perillas", "ninguna perilla generica dispara acciones");
    else
        info("%u barridos de perilla dispararon acciones", actions_seen);
    /* a fast sweep (a knob turned quickly: 20 messages in 100 ms) on CC 21 */
    {
        uint32_t c0 = lnp_cur, v;
        for (v = 0; v < 128u; v += 6u)
            msg(0xB0u, 21, v), audio_blocks(2), fm1_ms += 5;
        wait_ms(500);
        info("barrido rapido CC 21 (SONG+): cancion %u -> %u cue %u, mensaje '%s'", c0, lnp_cur, lnp_cue, msg_now());
        lnp_cue = LNP_NONE;
        if (lnp_cur != c0)
            lnp_load_now(c0), frames(10);
    }
    /* drum pads on channel 10, notes 36-51 (MULTI OFF): nothing; on channel 1: played as melody */
    {
        uint32_t n, hit = 0;
        for (n = 36; n < 52u; n++) {
            drums.hits = 0;
            msg(0x99u, n, 100), audio_blocks(2);
            hit += dr_hits() != 0u;
            msg(0x89u, n, 0), audio_blocks(2);
        }
        info("pads en canal 10 (notas 36-51), MULTI OFF: %u de 16 tocan la bateria", hit);
    }
    if (show) {
        EXPECT("flash", flash_w() == show_flash0, "SHOW: ninguna escritura a flash con perillas genericas (%u)", flash_w() - show_flash0);
        exit_show();
    }
    all_notes_off();
}

/* ------------------------------------------------------------------ G: aftertouch */
/* a board with pads: perf_at is the harder of the pads' and the MIDI keyboard's (lnp_at_ext), made in the UI's pads poll
 * (lnp_pads.c lnp_smk_pressure), which this harness's frames() does not run */
#if LNP_PADS && LNP_AT
#define AT_POLL() lnp_smk_pressure()
#else
#define AT_POLL() ((void)0)
#endif
static void sec_G(void)
{
    uint32_t t;
    strcpy(sec, "G");
    to_stage();
    t = song.sel;
    non(1, 60, 100);
#if LNP_AT
    perf_at[t] = 0;
    msg(0xD0u, 100, 0);
    frames(2);
    AT_POLL();
    EXPECT("canal", perf_at[t] == 100u, "aftertouch de canal (D0) de un teclado externo llega al sonido (perf_at %u)", perf_at[t]);
    msg(0xA0u, 60, 90);
    frames(2);
    AT_POLL();
    EXPECT("poly", perf_at[t] == 90u, "aftertouch polifonico (A0) llega (perf_at %u)", perf_at[t]);
#else
    find("aftertouch", "aftertouch de un teclado externo (D0 / A0) se ignora en el FM-1 (LNP_AT 0): la presion no hace nada");
#endif
    noff(1, 60);
}

/* ------------------------------------------------------------------ H: PC */
static void sec_H(void)
{
    uint32_t c0;
    strcpy(sec, "H");
    to_stage();
    lnp_load_now(0);
    frames(10);
    c0 = lnp_cur;
    msg(0xC0u, 2, 0);
    wait_ms(300);
    EXPECT("pc-off", lnp_cur == c0 && lnp_cue == LNP_NONE, "PC OFF (fabrica): Program Change ignorado (cancion %u)", lnp_cur);
    {
        int16_t e0 = trk[song.sel].eng_req, pr = trk[song.sel].p[P_LEVEL];
        (void)pr;
        info("PC OFF: el sonido elegido sigue igual (motor %d -> %d)", e0, trk[song.sel].eng_req);
    }
    lnp_mpc_off = 0;
    msg(0xC0u, 2, 0);
    wait_ms(300);
    EXPECT("pc-on", lnp_cur == lnp_set.slot[2] || lnp_cue == lnp_set.slot[2], "PC ON: PC 2 va a la cancion 3 del set (%u, cue %u)",
           lnp_cur, lnp_cue);
    msg(0xC0u, 40, 0);
    wait_ms(100);
    info("PC 40 fuera del set: '%s'", msg_now());
    msg(0xC1u, 1, 0);
    wait_ms(300);
    info("PC en canal 2 (no es el de PEDAL): cancion %u cue %u", lnp_cur, lnp_cue);
    lnp_mpc_off = 1;
    lnp_cue = LNP_NONE;
    lnp_load_now(0);
    frames(10);
}

/* ------------------------------------------------------------------ I: clock */
static void clock_run(uint32_t bpm, uint32_t ms, int trs)
{
    uint32_t t0 = fm1_ms, k = 0;
    double iv = 60000.0 / bpm / 24.0;
    while (fm1_ms - t0 < ms) {
        uint32_t due = t0 + (uint32_t)(k * iv);
        if (fm1_ms >= due) {
            if (trs) {
                midi_in_q[mi_w % MQ] = 0x1Fu | 0xF8u << 8;
                mi_w++;
            } else
                midi_in_event(0xFu | 0xF8u << 8);
            k++;
        }
        audio_blocks(1);
        fm1_ms += 1;
        if ((fm1_ms & 15u) == 0)
            ui_input(), ui_draw(), lnp_poll(), drain_out();
    }
}
static void rt(uint32_t st, int trs)
{
    if (trs) {
        midi_in_q[mi_w % MQ] = 0x1Fu | st << 8;
        mi_w++;
    } else
        midi_in_event(0xFu | st << 8);
    frames(3);
}
static void sec_I(void)
{
    strcpy(sec, "I");
    to_stage();
    stop_play();
    song.g[G_SYNC] = 0;
    rt(0xFA, 0);
    EXPECT("int", !song.playing, "SYNC INT (fabrica): START externo ignorado");
    song.g[G_SYNC] = 1;
    rt(0xFA, 0);
    clock_run(128, 4000, 0);
    EXPECT("start", song.playing, "SYNC USB: START arranca");
    EXPECT("tempo", song.g[G_BPM] >= 127 && song.g[G_BPM] <= 129, "SYNC USB: sigue el tempo 128 (%d)", song.g[G_BPM]);
    rt(0xFC, 0);
    EXPECT("stop", !song.playing, "STOP detiene");
    rt(0xFB, 0);
    clock_run(128, 500, 0);
    EXPECT("continue", song.playing, "CONTINUE sigue");
    rt(0xFC, 0);
    rt(0xFA, 1);
    EXPECT("trs-ignorado", !song.playing, "SYNC USB: START por TRS ignorado");
    song.g[G_SYNC] = 2;
    rt(0xFA, 1);
    clock_run(100, 4000, 1);
    EXPECT("trs", song.playing && song.g[G_BPM] >= 99 && song.g[G_BPM] <= 101, "SYNC TRS: START y tempo 100 (%d)", song.g[G_BPM]);
    rt(0xFC, 1);
    /* the clock stops, PLAY still works */
    wait_ms(800);
    tap(B_PLAY);
    wait_ms(200);
    EXPECT("sin-reloj", song.playing, "sin pulsos, PLAY del equipo arranca igual");
    stop_play();
    song.g[G_SYNC] = 0;
    /* clock out */
    song.g[G_CLKOUT] = 1;
    frames(4);
    out_n = 0;
    tap(B_PLAY);
    wait_ms(3000);
    info("CLOCK OUT: PLAY -> playing %u", song.playing);
    {
        uint32_t i, f8 = 0, fa = 0;
        for (i = 0; i < out_n; i++) {
            uint32_t st = (out_log[i] >> 8) & 0xFFu;
            f8 += st == 0xF8u, fa += st == 0xFAu;
        }
        info("CLOCK OUT: 3 s a %d BPM: %u pulsos (esperado ~%d), START %u", song.g[G_BPM], f8, song.g[G_BPM] * 24 / 20, fa);
        EXPECT("clkout", fa == 1u && f8 > 0u, "CLOCK OUT manda START y pulsos");
    }
    stop_play();
    song.g[G_CLKOUT] = 0;
}

/* ------------------------------------------------------------------ J: MIDI OUT and the loop */
static void sec_J(void)
{
    uint32_t i, chs = 0;
    strcpy(sec, "J");
    to_stage();
    /* the keys: which channel, sound by sound */
    for (i = 0; i < lnp_nsounds() && i < 5u; i++) {
        uint32_t k;
        lnp_play_place(lnp_place_of(i));
        frames(3);
        out_n = 0;
        keys = 1u << 4;
        frames(3);
        keys = 0;
        frames(3);
        for (k = 0; k < out_n; k++)
            if (((out_log[k] >> 8) & 0xF0u) == 0x90u) {
                chs |= 1u << ((out_log[k] >> 8) & 15u);
                info("tecla con el sonido %u (player %u) sale por el canal %u", i + 1u, song.sel, ((out_log[k] >> 8) & 15u) + 1u);
                break;
            }
        if (k == out_n)
            info("tecla con el sonido %u: no sale nada por MIDI OUT", i + 1u);
    }
    EXPECT("canal-out", __builtin_popcount(chs) <= 1, "las teclas salen siempre por el mismo canal al cambiar de sonido (mascara 0x%x)",
           chs);
    for (i = 0; i < lnp_nsounds(); i++) {               /* a sound whose player's channel is PLAY's (P1 = 1) */
        lnp_play_place(lnp_place_of(i));
        frames(3);
        if (song.sel == 0u)
            break;
    }
    info("eco: sonido %u en player %u (canal de salida %u)", i + 1u, song.sel, song.g[G_CH1]);
    /* the DAW echoes everything back (REAPER with the FM-1 as input and output, monitoring on) */
    loopback = 1;
    loop_fed = 0;
    out_n = 0;
    keys = 1u << 4;
    frames(3);
    {
        uint32_t g = gate_on(song.sel);
        keys = 0;
        frames(6);
        wait_ms(300);
        info("eco: una tecla, %u mensajes devueltos, voces con la tecla abajo %u, voces despues %u", loop_fed, g, gate_all());
        EXPECT("eco-tecla", g <= 1u && gate_all() == 0u, "eco del DAW: una tecla no se duplica ni queda colgada (voces %u, luego %u)", g,
               gate_all());
    }
    /* with the arp and OUT = SEQ: the notes it plays go out and come back */
    song.g[G_MIDI] = 1;
    loop_fed = 0;
    tap(B_PLAY);
    wait_ms(2000);
    info("eco con OUT = SEQ, sonando 2 s: %u mensajes devueltos; voces %u", loop_fed, act_all());
    stop_play();
    wait_ms(300);
    EXPECT("eco-seq", gate_all() == 0u, "eco con OUT = SEQ: nada colgado al parar (voces %u)", gate_all());
    song.g[G_MIDI] = 0;
    loopback = 0;
    all_notes_off();
}

/* ------------------------------------------------------------------ K: LEARN */
static void glo_page(uint32_t k)                          /* GLO page k (0-based, as the table has them, 2.2's places) */
{                                                         /* (QA 2.3, 0b10cba7: by the page's graph, not its place now:
                                                           * GLO > PLAYER CH is hidden while MULTI is OFF, the places move) */
    uint32_t i, a = 0, g = GR_NONE;
    for (i = 0; i < NPAGES; i++)
        if (PAGES[i].fam == FAM_GLO) {
            if (a == k) { g = PAGES[i].graph; break; }
            a++;
        }
    to_stage();
    tap(B_GLO);
    frames(6);
    knob(EN_SELECT, -20);
    for (i = 0; i < 16u && cur_page()->graph != g; i++)
        knob(EN_SELECT, 1);
    frames(6);
}
static void sec_K(void)
{
    uint32_t p0;
    strcpy(sec, "K");
    /* remote LEARN, through GLO > REMOTE MAP: PLAY to the NOTE 40 of channel 10 (a pad) */
    glo_page(7);
    knob(EN_K1, -30);
    knob(EN_K1, 10);
    info("REMOTE MAP: control elegido %s", LNP_RCN[lnp_rsel]);
    tap(B_SAVE);
    frames(4);
    info("SAVE (LEARN): '%s'", msg_now());
    non(10, 40, 100);
    noff(10, 40);
    frames(6);
    snap();
    info("tras la NOTA 40 canal 10: '%s' (pendiente 0x%x)", msg_now(), lnp_rpend);
    if (lnp_rpend) {
        tap(B_SAVE);
        frames(6);
        info("SAVE confirma: '%s'", msg_now());
    }
    EXPECT("rlearn", lnp_rc[10] == 168u && lnp_rch[10] == 10u, "LEARN remoto: PLAY = NOTA 40 canal 10 (codigo %u canal %u)", lnp_rc[10],
           lnp_rch[10]);
    to_stage();
    stop_play();
    non(10, 40, 100);
    noff(10, 40);
    wait_ms(2600);
    EXPECT("rlearn-usa", song.playing, "el pad aprendido arranca PLAY");
    stop_play();
    lnp_rc[10] = 112, lnp_rch[10] = 0;
    lnp_rmt_sync();
    /* remote LEARN refuses CC 64 */
    glo_page(7);
    knob(EN_K1, -30);
    knob(EN_K1, 10);
    tap(B_SAVE);
    cc(1, 64, 127);
    cc(1, 64, 0);
    frames(6);
    info("LEARN remoto con CC 64: '%s' (PLAY = %u)", msg_now(), lnp_rc[10]);
    /* pedal LEARN through GLO > PEDAL MAP: SONG+ with the sustain pedal (CC 64) */
    glo_page(6);
    knob(EN_K1, -20);
    knob(EN_K1, 1);
    info("PEDAL MAP: accion elegida %s", LNP_PAN[lnp_pact]);
    tap(B_SAVE);
    frames(4);
    info("SAVE (LEARN) pedal: '%s'", msg_now());
    cc(1, 64, 127);
    cc(1, 64, 0);
    frames(6);
    info("LEARN de pedal con CC 64 (sustain): SONG+ = %u, '%s'", lnp_ped[LNP_PA_SONGU], msg_now());
    EXPECT("plearn64", lnp_ped[LNP_PA_SONGU] != 64u,
           "LEARN de pedal rechaza CC 64 (sustain) como el remoto (RESERVED); si no, el sustain deja de sostener y cambia de cancion");
    if (lnp_ped[LNP_PA_SONGU] == 64u) {
        uint32_t c0;
        to_stage();
        c0 = lnp_cur;
        cc(1, 64, 127);
        non(1, 60, 100);
        noff(1, 60);
        wait_ms(200);
        info("despues: pisar el sustain: cancion %u -> %u, mensaje '%s', voces sostenidas %u (el sustain ya no sostiene)", c0, lnp_cur, msg_now(), gate_all());
        cc(1, 64, 0);
        lnp_load_now(c0), frames(10);
    }
    lnp_ped[LNP_PA_SONGU] = 21;
    lnp_ped_sync();
    /* pedal LEARN of a key of the keyboard (NOTE on PLAY's channel) */
    glo_page(6);
    knob(EN_K1, -20);
    knob(EN_K1, (int32_t)LNP_PA_SNDU);
    tap(B_SAVE);
    non(1, 72, 100);
    noff(1, 72);
    frames(6);
    info("LEARN de pedal con la NOTA 72 del canal 1 (= teclas): SND+ = %u, '%s'", lnp_ped[LNP_PA_SNDU], msg_now());
    to_stage();
    p0 = lnp_place;
    non(1, 72, 100);
    {
        uint32_t g = gate_all();
        noff(1, 72);
        wait_ms(200);
        info("despues: esa tecla cambia de sonido (%u -> %u) y deja de sonar (%u voces); mensaje '%s'", p0,
             lnp_place, g, msg_now());
    }
    lnp_ped[LNP_PA_SNDU] = 27;
    lnp_ped_sync();
    lnp_play_place(0);
    frames(4);
    to_stage();
    all_notes_off();
}

/* ------------------------------------------------------------------ P: M-VAVE Chocolate Plus (Jim's foot controller)
 * Public data (not measured on the unit): 4 switches A-D, combos A+B and C+D; USB-C, BLE, USB-A host, a TRS jack (expression
 * or TRS MIDI out). Modes (CubeSuite): PC A (factory, reported): PC 0..3 per group of 4 on channel 1, press only; A+B / C+D
 * CC 2 / CC 3 value 5 (group down / up). PC B: CC 0..3 value 0, press only. MANUFACTURER CONTROL: CC 20..23 127 on press,
 * 0 on release; combos CC 24 / 25. CUSTOM: a channel and a CC per switch, 127 / 0 */
static void choc_cc(int trs, uint32_t ch, uint32_t c, uint32_t v)
{
    if (trs)
        msg_trs(0xB0u | (ch - 1u), c, v), frames(2);
    else
        cc(ch, c, v);
}
static void choc_press(int trs, uint32_t ch, uint32_t c) { choc_cc(trs, ch, c, 127); wait_ms(120); choc_cc(trs, ch, c, 0); wait_ms(250); }
static void choc_state(char *b, size_t n)
{
    snprintf(b, n, "cancion %u lugar %u BPM %d FILTER %d latch %u drums %u msg '%s'", lnp_cur, lnp_place, song.g[G_BPM],
             song.g[G_FILT], lnp_latch != 0, lnp_drums_muted(), msg_now());
}
static void choc_reset(void)
{
    stop_play();
    if (lnp_latch)
        lnp_latch_off();
    if (lnp_drums_muted())
        lnp_drums_mute(0);
    song.g[G_FILT] = 0;
    lnp_cue = LNP_NONE;
    lnp_load_now(0);
    frames(10);
    lnp_play_place(0);
    frames(4);
}
static void sec_P(int show, int trs)
{
    char b[160];
    uint32_t k, f0;
    snprintf(sec, sizeof sec, "P%s%s", show ? "S" : "R", trs ? "T" : "U");
    to_stage();
    choc_reset();
    if (show)
        enter_show();
    f0 = flash_w();
    /* 1. factory: PC A */
    for (k = 0; k < 4u; k++) {
        if (trs) msg_trs(0xC0u, k, 0); else msg(0xC0u, k, 0);
        wait_ms(300);
        choc_state(b, sizeof b);
        info("fabrica PC A, pedal %c (PC %u), PC OFF de fabrica: %s", 'A' + (int)k, k, b);
    }
    EXPECT("pc-off", lnp_cur == 0u, "modo de fabrica (PC) con PC OFF: no cambia nada");
    choc_cc(trs, 1, 3, 5);                               /* C+D: next group */
    wait_ms(300);
    choc_state(b, sizeof b);
    info("fabrica, C+D (CC 3 valor 5): %s", b);
    EXPECT("cd-filtro", song.g[G_FILT] == 0, "C+D del modo de fabrica no toca el sonido (FILTER %d)", song.g[G_FILT]);
    choc_cc(trs, 1, 2, 5);
    wait_ms(300);
    choc_reset();
    lnp_mpc_off = 0;                                     /* GLO 5: PC ON */
    for (k = 0; k < 3u; k++) {
        if (trs) msg_trs(0xC0u, k, 0); else msg(0xC0u, k, 0);
        wait_ms(300);
        info("fabrica PC A con PC ON, pedal %c: cancion %u cue %u '%s'", 'A' + (int)k, lnp_cur, lnp_cue, msg_now());
        EXPECT("pc-on", lnp_cur == lnp_set.slot[k] || lnp_cue == lnp_set.slot[k], "PC ON: pedal %c va a la cancion %u del set",
               'A' + (int)k, k + 1u);
        lnp_cue = LNP_NONE;
    }
    if (trs) msg_trs(0xC0u, 3, 0); else msg(0xC0u, 3, 0);
    wait_ms(300);
    info("pedal D (PC 3) con un set de 3 canciones: '%s'", msg_now());
    lnp_mpc_off = 1;
    choc_reset();
    /* 2. PC B: CC 0..3 value 0 */
    for (k = 0; k < 4u; k++) {
        choc_cc(trs, 1, k, 0);
        wait_ms(200);
    }
    choc_state(b, sizeof b);
    info("modo PC B (CC 0-3 valor 0): %s", b);
    EXPECT("pcb", song.g[G_FILT] == 0, "modo PC B no cambia el sonido (FILTER %d)", song.g[G_FILT]);
    choc_reset();
    /* 3. MANUFACTURER CONTROL: CC 20..23, combos 24 / 25, channel 1 */
    {
        static const char *const SW[6] = {"A (CC 20)", "B (CC 21)", "C (CC 22)", "D (CC 23)", "A+B (CC 24)", "C+D (CC 25)"};
        for (k = 0; k < 6u; k++) {
            choc_reset();
            if (show)
                show_flash0 = flash_w();
            choc_press(trs, 1, 20u + k);
            choc_state(b, sizeof b);
            info("MANUFACTURER %s: %s", SW[k], b);
        }
        choc_reset();
        choc_press(trs, 1, 21);
        EXPECT("mfr-b", lnp_cur == 1u, "MANUFACTURER: B = SONG+ (cancion %u)", lnp_cur);
        choc_press(trs, 1, 20);
        EXPECT("mfr-a", lnp_cur == 0u, "MANUFACTURER: A = SONG- (cancion %u)", lnp_cur);
        /* a combo that also sends its first switch (not known: the worst case) */
        choc_reset();
        choc_cc(trs, 1, 20, 127);
        choc_cc(trs, 1, 24, 127);
        wait_ms(100);
        choc_cc(trs, 1, 24, 0);
        choc_cc(trs, 1, 20, 0);
        wait_ms(300);
        choc_state(b, sizeof b);
        info("A+B si el pedal manda A antes del combo (peor caso, no verificado): %s", b);
    }
    choc_reset();
    /* 4. recommended: CUSTOM on channel 15, CC 20..23 momentary; GLO 4 PEDAL = 15; C = SND-, D = SND+ by LEARN-like map */
    lnp_pedset = 16;                                     /* (2..17: channel 1..16) */
    lnp_ped[LNP_PA_SCND] = LNP_PED_OFF, lnp_ped[LNP_PA_SCNU] = LNP_PED_OFF;
    lnp_ped[LNP_PA_SNDD] = 22, lnp_ped[LNP_PA_SNDU] = 23;
    lnp_ped[LNP_PA_TAP] = 24, lnp_ped[LNP_PA_LATCH] = 25;
    lnp_ped[LNP_PA_SCN] = LNP_PED_OFF;
    lnp_ped[LNP_PA_DROP] = LNP_PED_OFF;                  /* (CC 25 was LATCH's; keep the rest as factory) */
    lnp_ped_sync();
    lnp_rmt_sync();
    frames(4);
    choc_press(trs, 15, 21);
    EXPECT("rec-b", lnp_cur == 1u, "recomendado (canal 15): B = SONG+ (cancion %u)", lnp_cur);
    choc_press(trs, 15, 20);
    choc_press(trs, 15, 23);
    EXPECT("rec-d", lnp_place != 0u, "recomendado: D = SND+ (lugar %u)", lnp_place);
    choc_press(trs, 15, 22);
    EXPECT("rec-c", lnp_place == 0u, "recomendado: C = SND- (lugar %u)", lnp_place);
    choc_press(trs, 15, 25);
    EXPECT("rec-cd", lnp_latch != 0u, "recomendado: C+D = LATCH");
    choc_press(trs, 15, 25);
    /* a keyboard on channel 1 with knobs on CC 20..28: the pedal no longer listens there */
    {
        uint32_t c0 = lnp_cur, v;
        for (v = 0; v <= 127u; v += 4u)
            msg(0xB0u, 21, v), wait_ms(30);
        wait_ms(300);
        EXPECT("rec-perilla", lnp_cur == c0, "recomendado: una perilla del teclado en CC 21 canal 1 ya no cambia de cancion (%u)", lnp_cur);
    }
    for (k = 0; k < 4u; k++)
        choc_press(trs, 15, 20u + (k & 1u));
    if (show)
        EXPECT("flash", flash_w() == f0, "SHOW: el Chocolate no escribe flash (%u)", flash_w() - f0);
    /* back to the factory pedal map */
    lnp_pedset = 1;
    for (k = 0; k < LNP_PA; k++)
        lnp_ped[k] = (uint8_t)(20u + k);
    lnp_ped[LNP_PA_DROP] = 85, lnp_ped[LNP_PA_STOP] = 86, lnp_ped[LNP_PA_MALL] = LNP_PED_OFF;
    lnp_ped_sync();
    lnp_rmt_sync();
    if (show)
        exit_show();
    choc_reset();
    all_notes_off();
}

/* ------------------------------------------------------------------ Z: fuzz */
static uint32_t rs;
static uint32_t rnd(void) { rs = rs * 1103515245u + 12345u; return rs >> 8; }
static uint32_t z_on[16][4];
static void fuzz(int show, uint32_t seed, uint32_t steps)
{
    uint32_t s, c;
    strcpy(sec, show ? "ZS" : "ZR");
    rs = seed * 2654435761u + 7u;
    memset(z_on, 0, sizeof z_on);
    to_stage();
    lnp_load_now(0);
    frames(10);
    lnp_play_place(0);
    frames(4);
    if (show)
        enter_show();
    for (s = 0; s < steps; s++) {
        uint32_t k = rnd() % 100u, ch = rnd() % 4u ? 0u : rnd() % 16u, n = rnd() % 128u, v = rnd() % 128u;
        if (k < 30u) {
            msg(0x90u | ch, n, v | 1u);
            z_on[ch][n >> 5] |= 1u << (n & 31u);
        } else if (k < 55u) {
            msg(0x80u | ch, n, 0);
            z_on[ch][n >> 5] &= ~(1u << (n & 31u));
        } else if (k < 80u) {
            static const uint8_t C[] = {1, 7, 10, 11, 64, 74, 21, 26, 27, 28, 29, 30, 85, 86, 87, 88, 102, 103, 110, 112, 116, 3, 0, 32, 121, 123};
            msg(0xB0u | ch, C[rnd() % sizeof C], v);
        } else if (k < 84u) {
            msg(0xE0u | ch, n, v);
        } else if (k < 87u) {
            msg(0xD0u | ch, n, 0);
        } else if (k < 89u) {
            msg(0xA0u | ch, n, v);
        } else if (k < 90u) {
            msg(0xC0u | ch, n % 5u, 0);
        } else if (k < 93u) {
            midi_in_event(0xFu | (k == 90u ? 0xFAu : k == 91u ? 0xFCu : 0xF8u) << 8);
        } else if (k < 94u) {
            uint8_t f[8] = {0x7D, 0x46, 0x4C, (uint8_t)(rnd() & 0x7F), (uint8_t)(rnd() & 0x7F), 0, 0, 0};
            usb_sysex(f, 3u + rnd() % 5u);
        } else if (k < 95u) {
            msg_trs(0xB0u | ch, (rnd() & 1u) ? 21u : 112u, v);
        }
        if (rnd() % 3u == 0u)
            frame1();
        else
            audio_blocks(1), fm1_ms += 2;
        if (show && flash_w() != show_flash0) {
            find("flash", "semilla %u paso %u: SHOW escribio flash", seed, s);
            show_flash0 = flash_w();
        }
        if (lnp_cur != LNP_NONE && lnp_cur >= LNP_SONGS) {
            find("estado", "semilla %u paso %u: cancion %u fuera de rango", seed, s, lnp_cur);
            break;
        }
        if (song.g[G_BPM] < 40 || song.g[G_BPM] > 240) {
            find("bpm", "semilla %u paso %u: BPM %d", seed, s, song.g[G_BPM]);
            break;
        }
    }
    /* everything let go: the note-offs of what is on, the pedal up, LATCH off, stopped */
    for (c = 0; c < 16u; c++) {
        uint32_t n;
        for (n = 0; n < 128u; n++)
            if ((z_on[c][n >> 5] >> (n & 31u)) & 1u)
                msg(0x80u | c, n, 0), audio_blocks(1);
        msg(0xB0u | c, 64, 0);
        for (n = 102; n < 120u; n++)
            msg(0xB0u | c, n, 0);
        msg(0xB0u | c, 30, 0);
        msg(0xB0u | c, 85, 0);
        frames(1);
    }
    if (lnp_latch)
        lnp_latch_off();
    song.g[G_SYNC] = 0;
    stop_play();
    wait_ms(3000);
    if (gate_all() && !lnp_latch) {
        uint32_t t;
        int hold = 0;
        for (t = 0; t < NPART; t++)
            hold |= trk[t].p[P_AHOLD] != 0 || kh_any(&trk[t]);
        if (hold)
            info("semilla %u: %u voces sostenidas por HOLD/ARP del sonido (no MIDI)", seed, gate_all());
        else
            find("colgada", "semilla %u: %u voces con gate tras soltar todo (todas las notas off, pedal arriba)", seed, gate_all());
    }
    if (show) {
        if (flash_w() != show_flash0)
            find("flash", "semilla %u: SHOW escribio flash al final", seed);
        exit_show();
    }
    all_notes_off();
    to_stage();
}

static void dbg(void);
static const char *dbg_dir = "/tmp";
int main(int argc, char **argv)
{
    setup();
    if (argc >= 2 && !strcmp(argv[1], "glo")) { if (argc > 2) dbg_dir = argv[2]; dbg(); return 0; }
    if (argc >= 2 && !strcmp(argv[1], "fuzz")) {
        uint32_t s0 = argc > 2 ? (uint32_t)atoi(argv[2]) : 0, s1 = argc > 3 ? (uint32_t)atoi(argv[3]) : 10;
        uint32_t n = argc > 4 ? (uint32_t)atoi(argv[4]) : 3000, s;
        for (s = s0; s < s1; s++) {
            fuzz(0, s, n);
            fuzz(1, s, n);
        }
    } else if (argc >= 2 && !strcmp(argv[1], "choc")) {
        sec_P(0, 0);
        sec_P(1, 0);
        sec_P(0, 1);
        sec_P(1, 1);
    } else {
        sec_A();
        sec_B();
        sec_C();
        sec_D();
        sec_E(0);
        sec_E(1);
        sec_F(0);
        sec_F(1);
        sec_G();
        sec_H();
        sec_I();
        sec_J();
        sec_K();
        sec_P(0, 0);
        sec_P(1, 0);
        sec_P(0, 1);
        sec_P(1, 1);
    }
    printf("RESUMEN %s: %d OK, %d HALLAZGOS\n", BRD, nok, nfind);
    return 0;
}

static void dump_ppm(const char *fn)
{
    FILE *f = fopen(fn, "wb");
    uint32_t i;
    if (!f) return;
    fprintf(f, "P6 240 240 255\n");
    for (i = 0; i < 240u * 240u; i++) {
        uint16_t c = screen[i];
        fputc((c >> 11) << 3, f), fputc(((c >> 5) & 63u) << 2, f), fputc((c & 31u) << 3, f);
    }
    fclose(f);
}
static void dbg(void)                                    /* "glo DIR": the GLO pages as PPM pictures, their texts */
{
    uint32_t i, k;
    char fn[96];
    to_stage();
    tap(B_GLO);
    frames(10);
    knob(EN_SELECT, -20);
    for (k = 0; k < 13u; k++) {
        snap();
        printf("--- GLO %u:", k + 1u);
        for (i = 0; i < qa_ntx; i++)
            printf(" [%s]", qa_tx[i].s);
        printf("\n");
        snprintf(fn, sizeof fn, "%s/%s-glo-%02u.ppm", dbg_dir, BOARD_SMK37 ? "smk" : "fm1", k + 1u);
        dump_ppm(fn);
        knob(EN_SELECT, 1);
        frames(10);
    }
}
