/* QA (SMK-37 Pro / Elite, BOARD_SMK37=1): the SMK's own controls playing as a synth: pads in their 4 modes, faders
 * (2 banks x 4, pickup, dead band), the pads' lights, BUTTON MAP, K1-K8, the printed buttons, the pads' pressure per
 * sound (EDIT > PRESSURE), GLO > FADERS, the first power-on guide, the tips and hints (K5-K8, never "KNOB n").
 * Built by tests/qa/run_smk.sh on a copy of the tree with two probes added (the text drawn, the watchdog feed of the
 * blocking calibration loops): -DBOARD_SMK37=1 -DLNP_VIEW=1 [-fsanitize=address,undefined].
 * The input goes in where the SMK's HAL (firmware/hal/smk_input.h) puts it: fm1_in.buttons / pressed / released
 * (button ids 0..17), fm1_in.enc_steps[e] (K1..K8 = e 0..7), smk__padq + pad_st (pads, hardware slots 0..15),
 * fm1_in.fader[f] (0..127), smk__key_event (the keybed). Not panel.btn / edges_btn (the FM-1 build's).
 * Usage: smk_test [all|explore|fuzz N] ; prints "FAIL <ID> ..." per violation, "SUMMARY ..." at the end. */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stdlib.h>
/* ---- probes (called from the patched copy: gfx.c cv_text, editor_host.c fm1_wdt_feed) ---- */
static char qa_txt_log[256][64];
static unsigned qa_txt_n, qa_txt_on;
static void qa_text(const char *s)
{
    if (!qa_txt_on || !s || !s[0])
        return;
    if (qa_txt_n < 256u) {
        strncpy(qa_txt_log[qa_txt_n], s, 63);
        qa_txt_log[qa_txt_n][63] = 0;
        qa_txt_n++;
    }
}
static void qa_wdt(void);
#define LNP_ATUN 1
#include "../editor_host.c"

/* ============================================================== harness ======== */
static int fails, known;
static char cur_case[96];
static char qa_ids[128][24];
static unsigned qa_idn[128], qa_nid;
static int qa_show(const char *id)                       /* each id printed 30 times at most (counted always) */
{
    unsigned i;
    for (i = 0; i < qa_nid && strcmp(qa_ids[i], id); i++)
        ;
    if (i == qa_nid && qa_nid < 128u)
        strncpy(qa_ids[qa_nid++], id, 23);
    return i < 128u ? ++qa_idn[i] <= 30u : 1;
}
#define FAIL(id, ...) do { fails++; if (qa_show(id)) { printf("FAIL %s [%s] ", id, cur_case); printf(__VA_ARGS__); printf("\n"); } } while (0)
#define CHECK(id, c, ...) do { if (!(c)) FAIL(id, __VA_ARGS__); } while (0)
#define CASE(...) snprintf(cur_case, sizeof cur_case, __VA_ARGS__)

/* SMK button ids (smk_input.h, printed names) */
enum { KBNK = 0, FBNK, LEFT, RIGHT, OCTM, OCTP, ARP, NREP, SCALE, CHORD, GLOBE, BT, PATCH, PARA, FXB, SEQB, SPLAY, SREC };
static const char *const PRN[18] = {"KNOB BANK", "FADER BANK", "<", ">", "OCTAVE-", "OCTAVE+", "ARP", "NOTE REPEAT",
                                    "SCALE", "CHORD", "GLOBE", "BT", "PATCH", "PARA", "FX", "SEQ", "SEQ PLAY", "SEQ REC"};

static uint32_t qa_flash0;
static char qa_wr_where[96];
static unsigned long flash_writes(void) { return fl_erases + fl_progs; }

static void master_read(void)                            /* main.c's K1 (fm1_adc_read FM1_ADC_MASTER) */
{
    static int32_t knob = 724 * 16;
    int32_t a = fm1_adc_read(FM1_ADC_MASTER);
    uint32_t k10;
    if (a < 0)
        return;
    knob += (a * 16 - knob) / 8;
    k10 = (uint32_t)(knob / 16);
    song.master_q12 = (k10 * k10) >> 8;
}
static void smk_wheels(void)                             /* main.c's (not built on the host): as it is */
{
    static smk_pw_t pw;
    static smk_mw_t mw;
    static smk_mw_at_t mw_at;
    static uint8_t gen;
    if (fm1_in.frames < 300u)
        return;
    if (gen != wcal_gen) {
        smk_pw_t zp = {0};
        smk_mw_t zm = {0};
        pw = zp, mw = zm, gen = wcal_gen;
    }
    perf_bend = smk_pw_bend(&pw, &wcal, fm1_in.wheel[0], fm1_ms, bend_up, bend_dn);
    perf_modw = smk_mw_val(&mw, &mw_at, &wcal, fm1_in.wheel[1], fm1_ms);
}
static void frame(void)                                  /* main.c's loop, the SMK's order */
{
    unsigned long w0 = fl_erases + fl_progs;
    int sh = lnp_show;
#define QA_W(step) if (sh && lnp_show && fl_erases + fl_progs != w0 && !qa_wr_where[0]) \
        snprintf(qa_wr_where, sizeof qa_wr_where, "%s (playing %u, mode_pend %u, set_dirty %u)", step, song.playing, \
                 lnp_mode_pend, lnp_set_dirty);
    audio_blocks(4);
    ed_service();
    master_read();
    QA_W("audio");
    ui_input();
    QA_W("ui_input");
    ui_leds();
    smk_wheels();
    lnp_smk_poll();
    QA_W("lnp_smk_poll");
    ui_draw();
    QA_W("ui_draw");
    if (!lnp_show) {
        autosave_tick();
        sections_flush();
    }
    lnp_poll();
    QA_W("lnp_poll");
    fm1_ms += 16;
    fm1_in.frames++;
}
static void frames(uint32_t n) { while (n--) frame(); }
static void bdown(uint32_t id)
{
    fm1_in.buttons |= 1u << id;
    fm1_in.pressed |= 1u << id;
    fm1_press_ms = fm1_ms;
}
static void bup(uint32_t id)
{
    fm1_in.buttons &= ~(1u << id);
    fm1_in.released |= 1u << id;
}
static void press(uint32_t id) { bdown(id); frames(2); bup(id); frames(3); }
static void hold(uint32_t id, uint32_t ms)
{
    uint32_t t0 = fm1_ms;
    bdown(id);
    while (fm1_ms - t0 < ms)
        frame();
    bup(id);
    frames(3);
}
static void knob(uint32_t k, int32_t s)                  /* K1..K8 = k 1..8 */
{
    fm1_in.enc_steps[(k - 1u) & 7u] = (int16_t)(fm1_in.enc_steps[(k - 1u) & 7u] + s);
    frames(2);
}
static uint8_t pad_dn[16];
static void pad_on(uint32_t p, uint32_t vel)             /* hardware slot p (0..7 top row, 8..15 bottom) */
{
    fm1_in.pad_base[p] = 100;
    fm1_in.pad_raw[p] = 400;
    fm1_in.pad_st[p] = 0x80;
    fm1_in.pad_press[p] = 0;
    smk__padq(p, vel);
    pad_dn[p] = 1;
}
static void pad_press(uint32_t p, uint32_t raw) { fm1_in.pad_raw[p] = (uint16_t)raw; }
static void pad_off(uint32_t p)
{
    fm1_in.pad_raw[p] = fm1_in.pad_base[p];
    fm1_in.pad_st[p] = 0;
    fm1_in.pad_press[p] = 0;
    smk__padq(p, 0);
    pad_dn[p] = 0;
}
static void pad_tap(uint32_t p) { pad_on(p, 100); frames(2); pad_off(p); frames(2); }
static void fader(uint32_t f, uint32_t v) { fm1_in.fader[f & 3u] = (uint8_t)v; frames(1); }
static void key_on(uint32_t k, uint32_t v) { smk__key_event(k, v); }
static void key_off(uint32_t k) { smk__key_event(k, 0); }

static void release_all(void)
{
    uint32_t p;
    for (p = 0; p < 16u; p++)
        if (pad_dn[p])
            pad_off(p);
    for (p = 0; p < FM1_NKEY; p++)
        if ((fm1_in.keys >> p) & 1u)
            key_off(p);
    for (p = 0; p < 18u; p++)
        if ((fm1_in.buttons >> p) & 1u)
            bup(p);
    frames(3);
}

/* the screen's name, as the navigation map's */
static const char *scr(void)
{
    static char b[48];
    lnp_vhead_t h;
    if (lnp_gd && !lnp_show) { snprintf(b, sizeof b, "GUIDE %u", lnp_gd); return b; }
    if (ui.menu) return "MENU";
    if (vis_on) return "VIS";
    if (lnp_stage || lnp_show) {
        snprintf(b, sizeof b, "%s%s%s%s", lnp_show ? "SHOW" : "STAGE", lnp_ask ? " ASK" : "", lnp_show_list ? " LIST" : "",
                 lnp_pick ? " LAYER" : "");
        return b;
    }
    if (ui.home) return "TRACKS";
    if (on_drum_page()) { snprintf(b, sizeof b, "DRUMS %u", drum_page); return b; }
    lnp_view_head(&h);
    snprintf(b, sizeof b, "%s fam%u g%u", cur_page()->title, cur_page()->fam, cur_page()->graph);
    return b;
}

/* a unit as new, the guide closed, ATUN loaded (a song with parts and sounds) */
static void boot(void)
{
    uint32_t k;
    for (k = 0; k < NTRK; k++)                          /* (a new power-on: no voice state from the run before) */
        memset(trk[k].v, 0, sizeof trk[k].v);
    harness_init();
    frames(40);                                         /* (the faders / pedal settle at 500 ms) */
    if (lnp_gd) {                                       /* PATCH + PARA: the guide closed for good */
        bdown(PATCH); frames(1); bdown(PARA); frames(2); bup(PARA); bup(PATCH); frames(4);
    }
    frames(5);
}

/* -------------------------------------------- pads: colours by slot (host_padled), helpers */
static int pad_is(uint32_t p, uint32_t r, uint32_t g, uint32_t b)
{
    return host_padled[p][0] == r && host_padled[p][1] == g && host_padled[p][2] == b;
}
static uint32_t pad_lum(uint32_t p) { return host_padled[p][0] + host_padled[p][1] + host_padled[p][2]; }

/* -------------------------------------------- hung notes: every synth track's held keys and gates, the drums' lanes */
static int notes_quiet(char *why, size_t n)
{
    uint32_t k, i;
    for (k = 0; k < NPART; k++) {
        if (trk[k].nheld) { snprintf(why, n, "T%u nheld %u", k + 1, trk[k].nheld); return 0; }
        for (i = 0; i < NVOICE; i++)
            if (trk[k].v[i].gate) { snprintf(why, n, "T%u voice %u gate (note %u)", k + 1, i, trk[k].v[i].note); return 0; }
    }
    for (i = 0; i < 16u; i++)
        if (lnp_pp_note[i]) { snprintf(why, n, "lnp_pp_note[%u] = %u", i, lnp_pp_note[i]); return 0; }
    if (fm1_in.pnotes) { snprintf(why, n, "pnotes %x", fm1_in.pnotes); return 0; }
    return 1;
}

/* -------------------------------------------- text probe: no "KNOB n" on the SMK, the FM-1's names neither */
static unsigned bad_txt_n;
static char bad_txt[64][80];
static void txt_note(const char *what, const char *s)
{
    char e[80];
    unsigned i;
    snprintf(e, sizeof e, "%s: %s", what, s);
    for (i = 0; i < bad_txt_n; i++)
        if (!strcmp(bad_txt[i], e))
            return;
    if (bad_txt_n < 64u)
        strcpy(bad_txt[bad_txt_n++], e);
}
static FILE *txt_all;
static void txt_scan(const char *where)
{
    unsigned i;
    if (!txt_all) {                                    /* $QA_SMK_DIR (run_smk.sh exports it), default /tmp/qa-smk */
        const char *d = getenv("QA_SMK_DIR");
        char fn[512];
        snprintf(fn, sizeof fn, "%s/texts_raw.txt", d && *d ? d : "/tmp/qa-smk");
        txt_all = fopen(fn, "w");
    }
    for (i = 0; i < qa_txt_n; i++) {
        const char *s = qa_txt_log[i], *q;
        if (txt_all) fprintf(txt_all, "%s\t%s\n", s, where);
        for (q = s; (q = strstr(q, "KNOB ")) != 0; q++)
            if (q[5] >= '1' && q[5] <= '4' && (q == s || q[-1] == ' ' || q[-1] == '\n' || q[-1] == ':'))
                txt_note(where, s);
    }
}

/* -------------------------------------------- the watchdog probe: the calibration's blocking loops, scripted */
static int cal_on;
static uint32_t cal_step, cal_tick;
static uint8_t cal_btn[NB];                              /* the matrix button to press for each label */
static uint8_t cal_enc[NE];
static void qa_wdt(void)
{
    fm1_ms += 1;                                         /* (time goes on inside the loop) */
    if (!cal_on)
        return;
    if (++cal_tick < 20u)
        return;
    cal_tick = 0;
    if (cal_step < NB) {
        fm1_in.pressed |= 1u << cal_btn[cal_step];
        cal_step++;
    } else if (cal_step < NB + NE) {
        fm1_in.enc_steps[cal_enc[cal_step - NB]] += 1;
        cal_step++;
    } else {
        fm1_in.pressed |= 1u << panel.btn[B_OCTUP];      /* the wheels' 5 steps: OCTAVE+ each */
        cal_step++;
    }
}

#include "smk_test_cases.h"

int main(int argc, char **argv)
{
    const char *m = argc > 1 ? argv[1] : "all";
    setvbuf(stdout, 0, _IOLBF, 0);
    if (!strcmp(m, "dbg")) dbg_guide(); else if (!strcmp(m, "explore"))
        explore();
    else if (!strcmp(m, "fuzz"))
        fuzz(argc > 2 ? (uint32_t)atoi(argv[2]) : 200u, argc > 3 ? (uint32_t)atoi(argv[3]) : 1u);
    else
        all_cases();
    {
        unsigned i;
        for (i = 0; i < qa_nid; i++)
            printf("COUNT %s %u\n", qa_ids[i], qa_idn[i]);
    }
    printf("SUMMARY %s fails=%d\n", m, fails);
    return 0;
}
