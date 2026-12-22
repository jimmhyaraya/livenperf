/* SPDX-License-Identifier: GPL-3.0-only */
/* QA (2026-12-16): TOCAR EN VIVO. The STAGE screen in rehearsal (REH) and SHOW, on the real firmware (the editor's
 * host harness, tests/editor_host.c: flash in RAM, screen[], fl_erases / fl_progs). FM-1, or the SMK-37 with
 * -DBOARD_SMK37=1. Nothing in the firmware is changed: the screen's texts are read where gfx.c draws them (cv_text's
 * colour and lnp_names' text, below), the state from the firmware's own variables.
 *
 *   show_test matrix [file]     every control x every state (fork per cell): its effect, the invariants after it
 *   show_test directed          the scenarios behind each finding, one by one
 *   show_test fuzz show|reh S0 S1 N   seeds S0..S1-1, N random actions each, invariants every step; every new
 *                               violation minimized (ddmin) to its shortest sequence
 * Invariants: A no flash write / no persistent change in SHOW; B every toggle shown while on (PUNCH's effect always);
 * C BPM, song, place, part, CUE on screen = state; D no note left sounding; E nothing in SHOW opens an editing page or
 * asks a destructive question; F leaving SHOW lands on STAGE with the same song / place, as saved.
 * Exit 0: no violation outside KNOWN[] (the findings already reported). */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
#include <signal.h>
#include <stdarg.h>
#ifndef LNP_VIEW
#define LNP_VIEW 1
#endif
/* ---- the texts drawn: cv_text (gfx.c) asks rgb565_over(c, 15, 15) for its colour, then lnp_names(s) for its text;
 * text_w asks lnp_names alone. Both renamed by token pasting (the definitions keep their bodies) */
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
#define RED ((uint16_t)RGB(255, 60, 60))

/* ------------------------------------------------------------------ violations */
static const char *const KNOWN[] = {
    /* filled with the findings confirmed by reading the code (see /tmp/qa-show/informe.txt) */
    "B_LIST_MUTE", "B_LIST_LATCH", "B_LIST_PUNCH", "B_LIST_DROP", "B_LIST_PFX", "B_LIST_END",
    "B_PICK_LATCH", "B_PICK_CUE", "B_DROP_UNDER_MUTE", "B_COUNT_TEXT", "C_BAND_CUE", "A_FLASH_MODEPEND",
    "A_PERSIST_PFX", "A_PERSIST_PADS", "X_ENVLFO_TWICE", "B_PICK_OCT", "B_ASK_TOGGLES", "B_LIST_CUE_NAME",
    "F_EXIT_SCREEN_HELD", "Y_REH_PEDAL_DISCARDS", "Y_SHOW_OCT_STAYS", "X_PARTNUM_RELEASE", "X_FX_ENDS_PEDAL_PUNCH",
    "X_SEL_ENDS_PEDAL_DROP", "F_EXIT_DRUMPAGE", "F_STAGE_OVER_DRUMS",
    /* (2.0, 51d61cb) STAGE's tempo left out when "REH|SHOW SONG n/N" + "nnn BPM" do not fit the header (lnp_stage.c:385,
     * no fallback): SHOW at >= 100 BPM (core1-st_show.png has none), the SMK's REH with its PADS/SNDS mark at any BPM */
    "C_BPM_ROOM",
};
static int qa_known(const char *id)
{
    uint32_t i;
    for (i = 0; i < sizeof KNOWN / sizeof KNOWN[0]; i++)
        if (!strcmp(KNOWN[i], id))
            return 1;
    return 0;
}
#define NVID 64
static struct { char id[28]; char first[240]; uint32_t n; } vtab[NVID];
static uint32_t nvid, vquiet;
static char vctx[160];                                  /* the state / control in play */
static int (*vhook)(const char *id, const char *msg);  /* (fuzz: report and maybe stop) */
static void viol(const char *id, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
static void viol(const char *id, const char *fmt, ...)
{
    char m[200];
    uint32_t i;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(m, sizeof m, fmt, ap);
    va_end(ap);
    for (i = 0; i < nvid && strcmp(vtab[i].id, id); i++)
        ;
    if (i == nvid && nvid < NVID) {
        snprintf(vtab[i].id, sizeof vtab[i].id, "%s", id);
        snprintf(vtab[i].first, sizeof vtab[i].first, "[%s] %s", vctx, m);
        nvid++;
    }
    if (i < NVID)
        vtab[i].n++;
    if (vhook)
        vhook(id, m);
}

/* ------------------------------------------------------------------ the panel, MIDI */
static uint32_t phys;                                   /* the panel's buttons held (matrix bits) */
static uint32_t keys;                                   /* the keys held */
static uint32_t fl_e0, fl_p0, show_base_ok;             /* SHOW: the flash's counters at its entry */
static uint8_t was_mode_pend;
static uint32_t qa_inputs, qa_trace;                              /* presses, knob steps, keys, MIDI values > 0 (releases not) */
static void inv_frame(void);
static void sid(char *b);
static void frame1(void)
{
    uint32_t old = fm1_in.buttons, now = phys | fm1_remote_btn;
    fm1_in.buttons = now;
    qa_inputs += (now & ~old) != 0u;
#if BOARD_SMK37
    fm1_in.pressed |= now & ~old;
    fm1_in.released |= old & ~now;
#else
    edges_btn |= now & ~old;
#endif
    fm1_in.notes = keys;
    was_mode_pend = lnp_mode_pend;
    ui_frame();
    lnp_poll();
    inv_frame();
    if (qa_trace) {
        static char last[40];
        char sc[40];
        sid(sc);
        if (strcmp(sc, last))
            printf("    [t %u ms] %s (show %u stage %u ui.page %u home %u btn 0x%x)\n", fm1_ms, sc, lnp_show, lnp_stage,
                   ui.page, ui.home, fm1_in.buttons), strcpy(last, sc);
    }
}
static void frames(uint32_t n) { while (n--) frame1(); }
static void wait_ms(uint32_t ms) { uint32_t t0 = fm1_ms; while (fm1_ms - t0 < ms) frame1(); }
static uint32_t BIT(uint32_t b) { return 1u << panel.btn[b]; }
static void bdown(uint32_t b) { phys |= BIT(b); frames(2); }
static void bup(uint32_t b) { phys &= ~BIT(b); frames(2); }
static void tap(uint32_t b) { phys |= BIT(b); frames(3); phys &= ~BIT(b); frames(3); }
static void hold(uint32_t b, uint32_t ms) { phys |= BIT(b); wait_ms(ms); phys &= ~BIT(b); frames(3); }
static void knob(uint32_t role, int32_t d)
{
#if BOARD_SMK37
    fm1_in.enc_steps[panel.enc[role]] += d * panel.dir[role];
#else
    encs[panel.enc[role]] += d * panel.dir[role];
#endif
    qa_inputs++;
    frames(2);
}
static void kdown(uint32_t k) { keys |= 1u << k; qa_inputs++; frames(2); }
static void kup(uint32_t k) { keys &= ~(1u << k); frames(2); }
static void usbmidi(uint32_t st, uint32_t d1, uint32_t d2)
{
    midi_in_q[mi_w % MQ] = (st >> 4) | st << 8 | (d1 & 127u) << 16 | (d2 & 127u) << 24;
    mi_w++;
    qa_inputs += (d2 & 127u) != 0u || (st & 0xF0u) == 0xC0u;
}
static void ped(uint32_t cc, uint32_t v) { usbmidi(0xB0u, cc, v); frames(3); }
static void pedal(uint32_t cc) { ped(cc, 127); ped(cc, 0); wait_ms(200); }   /* a pedal pressed, let go, past its guard */
static void pc(uint32_t n) { usbmidi(0xC0u, n, 0); frames(4); }
static void rbtn(uint32_t i, uint32_t v) { usbmidi(0xB0u, 102u + i, v); frames(3); }
static void all_up(void)
{
    uint32_t i;
    phys = 0, keys = 0;
    for (i = 0; i < 14u; i++)
        if ((remote_lbl >> i) & 1u)
            usbmidi(0xB0u, 102u + i, 0);
    frames(4);
}

/* ------------------------------------------------------------------ the screen */
static void snap(void)                                  /* the screen as it is: every text drawn, a full redraw */
{
    uint8_t mt = ui.msg_t, bt = ui.bpm_t;
    qa_ntx = 0, qa_txt_on = 1;
    ui.force = 1;
    ui_draw();
    qa_txt_on = 0;
    ui.msg_t = mt, ui.bpm_t = bt;                       /* (the extra draw must not age the message) */
}
static int tx_has(const char *s, int col)               /* col < 0: any colour */
{
    uint32_t i;
    for (i = 0; i < qa_ntx; i++)
        if (!strcmp(qa_tx[i].s, s) && (col < 0 || qa_tx[i].c == (uint16_t)col))
            return 1;
    return 0;
}
static const char *tx_pre(const char *p, uint32_t from)   /* the first text from 'from' starting with p */
{
    uint32_t i;
    for (i = from; i < qa_ntx; i++)
        if (!strncmp(qa_tx[i].s, p, strlen(p)))
            return qa_tx[i].s;
    return 0;
}
static void tx_dump(FILE *f)
{
    uint32_t i;
    for (i = 0; i < qa_ntx; i++)
        fprintf(f, "%s'%s'", i ? " " : "", qa_tx[i].s);
}
static int pick_icon(void)                              /* the pick (mic), top left: some pixel lit at x 2..13 y 1..12 */
{
    uint32_t x, y;
    for (y = 1; y < 13u; y++)
        for (x = 2; x < 14u; x++)
            if (screen[y * 240u + x])
                return 1;
    return 0;
}
static void sid(char *b)
{
    if (ui.menu) { strcpy(b, "MENU"); return; }
    if (lnp_gd) { strcpy(b, "GUIDE"); return; }
    if (vis_on) { strcpy(b, "VISUALIZER"); return; }
    if (lnp_stage) {
        if (lnp_ask) strcpy(b, "NOT SAVED (ask)");
        else if (lnp_show_list && lnp_show) strcpy(b, "SHOW SETLIST");
        else if (lnp_pick) strcpy(b, lnp_show ? "SHOW PICK" : "PICK");
        else strcpy(b, lnp_show ? "SHOW STAGE" : "STAGE");
        return;
    }
    if (ui.home) { strcpy(b, "TRACKS"); return; }
    if (on_drum_page()) { sprintf(b, "DRUMS %u", drum_page); return; }
    sprintf(b, "PAGE %s", cur_page()->title);
}
static void pfx_short(char *pn)                         /* as lnp_stage.c lnp_knob_names shortens it */
{
    uint32_t i, j;
    snprintf(pn, 12, "%s", PUNCH_NAME[lnp_pfx % PUNCH_NFX]);
    if (strlen(pn) > 7u) {
        if (pn[0] == 'K')
            pn[6] = 0;
        else
            for (i = j = 0; (pn[j] = pn[i]) != 0; i++)
                j += pn[i] != ' ' && pn[i] != '-';
    }
}
static int32_t at_now(void) { return lnp_at(lnp_cur, lnp_spos); }
static void name_of(uint32_t k, char *nm) { lnp_name(k, nm); }

/* ------------------------------------------------------------------ the invariants */
static uint8_t persist0[sizeof(persist_t)];
static uint8_t setobj0[sizeof(lnp_setobj_t)];
static uint32_t inv_on = 1, inv_in_frame;
static void inv_frame(void)                             /* every frame: A (flash) and E (no edit screen) in SHOW */
{
    if (!inv_on)
        return;
    if (lnp_show && show_base_ok) {
        if (fl_erases != fl_e0 || fl_progs != fl_p0) {
            if (was_mode_pend && !lnp_mode_pend)
                viol("A_FLASH_MODEPEND", "SHOW entered while playing: the mode written at STOP, in SHOW (%u erases, %u writes)",
                     fl_erases - fl_e0, fl_progs - fl_p0);
            else
                viol("A_FLASH", "flash written in SHOW: %u erases, %u writes", fl_erases - fl_e0, fl_progs - fl_p0);
            fl_e0 = fl_erases, fl_p0 = fl_progs;
        }
        if (!lnp_stage || ui.menu || lnp_ask || vis_on || lnp_gd || ui.arm || lnp_lconf || lnp_spk) {
            char s[40];
            sid(s);
            viol("E_EDIT_IN_SHOW", "SHOW shows %s (menu %u ask %u arm %u)", s, ui.menu, lnp_ask, ui.arm);
        }
    }
    if (!lnp_show)
        show_base_ok = 0;
    {   /* F: SHOW left: 20 frames later, the STAGE screen (in REH) */
        static uint8_t was_show, held;
        static uint32_t left_at, in0;
        static uint8_t drum;
        if (was_show && !lnp_show)
            left_at = 20u, held = (uint8_t)(((phys | fm1_remote_btn) & ~BIT(B_HOME)) != 0u), in0 = qa_inputs,
            drum = (uint8_t)on_drum_page();
        was_show = lnp_show;
        if (left_at && qa_inputs != in0)
            left_at = 0;                                 /* (something else pressed since: its own doing) */
        if (left_at && !--left_at && !lnp_show && (!lnp_stage || ui.menu || lnp_pick)) {
            char sc[40];
            sid(sc);
            viol(drum ? "F_EXIT_DRUMPAGE" : held ? "F_EXIT_SCREEN_HELD" : "F_EXIT_SCREEN",
                 "SHOW left: it lands on %s, not on STAGE%s", sc,
                 drum ? " (SHOW entered from a drum page: that page stayed under STAGE)" :
                 held ? " (a button held while leaving, let go after)" : "");
        }
    }
}
static void show_base(void)                             /* SHOW entered: the flash as it is the reference */
{
    fl_e0 = fl_erases, fl_p0 = fl_progs, show_base_ok = 1;
}
static void persist_take(uint8_t *p, uint8_t *so)
{
    lnp_setobj_t *o = lnp_set_stage();
    persist_fill((persist_t *)p);
    if (lnp_cur < LNP_SONGS)
        memcpy(o->scn[lnp_cur], lnp_scn, sizeof lnp_scn);   /* (as lnp_set_save writes it) */
    memcpy(so, o, sizeof *o);
}
static void scn_norm(lnp_setobj_t *o)                  /* each song's parts as lnp_scn_read would give them */
{
    uint32_t k, i, t;
    for (k = 0; k < LNP_SONGS; k++) {
        lnp_scn_t *sc = o->scn[k];
        if (sc[0].used != LNP_SCN_USED)
            lnp_scn_default(sc);
        for (i = 0; i < LNP_SCN; i++) {
            for (t = 0; t < 3u; t++)
                if (sc[i].snd[t] >= LNP_SNDS)
                    sc[i].snd[t] = LNP_NONE;
            if (!(sc[i].drum & 1u) || (uint32_t)(sc[i].drum >> 1) > LNP_NGALL)
                sc[i].drum &= 1u;
        }
    }
}
/* B and C: on a STAGE screen (REH or SHOW), what is on must be seen, what is seen must be so */
static void inv_screen(void)
{
    char pn[12], nm[16], want[40];
    const char *t;
    int32_t at = at_now();
    uint32_t list = lnp_show && lnp_show_list, pick = lnp_pick && !list, ask = lnp_ask && !list, plain, sl;
    if (!inv_on || !lnp_stage || ui.menu || lnp_gd || ui.layer != LY_PLAY || ui.hold_kind)
        return;                                          /* (REH: a layer button held shows its layer's screen) */
    if (!lnp_show && on_drum_page())
        viol("F_STAGE_OVER_DRUMS", "REH STAGE shown, the drum page (%u) still under it: it reads the knobs and buttons",
             drum_page);
    snap();
    plain = !list && !pick && !ask;
    if (!pick_icon())
        viol("B_NO_PICK_ICON", "no pick (mic) at the top left on %s", list ? "SHOW SETLIST" : "STAGE");
    pfx_short(pn);
    /* B: the toggles */
    if (lnp_mute && !tx_has("MUTE", RED))
        viol(list ? "B_LIST_MUTE" : "B_MUTE", "MUTE on, not shown (%s)", list ? "SHOW SETLIST" : "STAGE");
    if (lnp_drop && !tx_has("DROP", RED) && !tx_has("DRP", C_BLACK))
        viol(list ? "B_LIST_DROP" : lnp_mute ? "B_DROP_UNDER_MUTE" : "B_DROP", "DROP on, not shown (%s%s)",
             list ? "SHOW SETLIST" : lnp_show ? "SHOW" : "REH", lnp_mute ? ", MUTE on too" : "");
    if (lnp_latch && !tx_has("LAT", C_BLACK))
        viol(list ? "B_LIST_LATCH" : pick ? "B_PICK_LATCH" : ask ? "B_ASK_TOGGLES" : lnp_show ? "B_LATCH" : "B_LATCH_REH",
             "LATCH on, not shown (%s)", list ? "SHOW SETLIST" : pick ? "PICK" : lnp_show ? "SHOW" : "REH STAGE");
    sl = !list && lnp_snd_listing();                     /* (2.2, UX 13: the presets' list, 1 s after the wheel's last
                                                          * detent, lies over the knobs: PUNCH's column back with them) */
    if (lnp_pon && !sl && !tx_has(pn, RED) && !tx_has("PCH", C_BLACK))
        viol(list ? "B_LIST_PUNCH" : "B_PUNCH", "PUNCH on, not shown (%s)", list ? "SHOW SETLIST" : "STAGE");
    if (!sl && !tx_has(pn, -1))
        viol(list ? "B_LIST_PFX" : "B_PFX", "PUNCH's effect (%s) not on screen (%s)", pn, list ? "SHOW SETLIST" : "STAGE");
    if (lnp_end_s != LNP_S_NONE && lnp_cur != LNP_NONE && !tx_has("> END", -1))
        viol(list ? "B_LIST_END" : "B_END", "END armed, not shown");
    if (ci_on && !tx_has("COUNT", -1))
        viol("B_COUNT_TEXT", "count-in running: no COUNT on STAGE (the manual: \"STAGE shows COUNT\")");
    if (lnp_cue != LNP_NONE) {
        name_of(lnp_cue, nm);
        snprintf(want, sizeof want, "NEXT: %s", nm);
        if (list) {
            if (!tx_has("NXT", -1))
                viol("B_LIST_CUE", "a song waits, the setlist marks none");
        } else if (pick || ask) {
            if (!tx_has(want, -1))
                viol(pick ? "B_PICK_CUE" : "B_ASK_TOGGLES", "a song waits (%s), not shown (%s)", nm, pick ? "PICK" : "NOT SAVED");
        } else if (!tx_has(want, -1)) {
            viol("B_CUE", "a song waits (%s), not shown", nm);
        }
        {                                                /* C: no other song named as the next one (2.1: the
                                                          * band says "NEXT BANK: name", the cue "NEXT: name") */
            static const char *const NP[2] = {"NEXT: ", "NEXT BANK: "};
            uint32_t p;
            for (p = 0; p < 2u; p++)
                for (t = tx_pre(NP[p], 0); t; ) {
                    uint32_t i;
                    if (strcmp(t + strlen(NP[p]), nm) && !list)
                        viol("C_BAND_CUE", "'%s' and '%s' on the same screen (the cue is %s)", t, want, nm);
                    for (i = 0; i < qa_ntx && qa_tx[i].s != t; i++)
                        ;
                    t = tx_pre(NP[p], i + 1u);
                }
        }
    }
    if (song.octave && plain) {
        snprintf(want, sizeof want, "OCT %c%d", song.octave > 0 ? '+' : '-', song.octave > 0 ? song.octave : -song.octave);
        if (!tx_has(want, -1))
            viol("B_OCT", "octave %d not shown", song.octave);
    } else if (song.octave && pick) {
        snprintf(want, sizeof want, "OCT %c%d", song.octave > 0 ? '+' : '-', song.octave > 0 ? song.octave : -song.octave);
        if (!tx_has(want, -1))
            viol("B_PICK_OCT", "octave %d not shown on PICK", song.octave);
    }
    /* C: what is shown = the state */
    if (list) {
        snprintf(want, sizeof want, "BANK ORDER %d/%u", at >= 0 ? at + 1 : 0, lnp_set.n);   /* (2.1: was SETLIST; 2.3: BANK LIST) */
        if (!tx_has(want, -1))
            viol("C_LIST_POS", "SHOW SETLIST's footer is not '%s'", want);
        if (lnp_cue != LNP_NONE) {
            int32_t cq = lnp_at(lnp_cue, lnp_qpos);
            if (cq < 0)
                viol("B_LIST_CUE_NAME", "the song waiting (slot %u) is not in the set: the setlist cannot mark it", lnp_cue);
        }
        return;
    }
    if (pick || ask)
        return;
    {   /* BPM: 1.x "100 BPM  C MAJ 4/4"; 2.0 (lnp_stage.c lnp_stage_half) "100 BPM" alone, right in the header */
        char b[16], b2[16];
        snprintf(b, sizeof b, "%d BPM ", song.g[G_BPM]);
        snprintf(b2, sizeof b2, "%d BPM", song.g[G_BPM]);
        char b3[8];
        snprintf(b3, sizeof b3, "%d", song.g[G_BPM]);
        int ok = tx_pre(b, 0) || tx_has(b2, -1) ||
                 (lnp_show && tx_has(b3, C_WHITE) && tx_has("BPM", -1));   /* (2.2, UX 13: Show's tempo white, 20 px,
                                                          * "BPM" small beside it) */
        uint32_t i;
        for (i = 0; !ok && lnp_parts_on && i < qa_ntx; i++) {   /* (a part in the header: "C MAJ 4/4 90") */
            size_t n = strlen(qa_tx[i].s), m;
            snprintf(b, sizeof b, " %d", song.g[G_BPM]);
            m = strlen(b);
            ok = n > m && strchr(qa_tx[i].s, '/') && !strcmp(qa_tx[i].s + n - m, b);
        }
        if (!ok) {
            /* 2.0 (lnp_stage.c lnp_stage_half, "the tempo, right in the header"): drawn only if it fits between
             * "REH|SHOW|MUTE|DROP SONG n/N" and the marks (battery, SMK's PADS/SNDS/TRKS: lnp_head_marks); else left
             * out, no fallback. Measured here as the firmware does: C_BPM_ROOM (known: the tempo gone for lack of
             * room), C_BPM any other absence */
            int32_t x = 44 + (int32_t)text_w(&FONT_S, lnp_mute ? "MUTE" : lnp_drop ? "DROP" : lnp_show ? "SHOW" : "REH") + 7,
                    hr = 236 - 19 - 9 - (LNP_SMK_PLAY ? 38 : 0) - 5;
            char sb[16];
            if (at >= 0)
                snprintf(sb, sizeof sb, "BANK %d/%u", at + 1, lnp_set.n);   /* (2.1: was SONG) */
            else
                snprintf(sb, sizeof sb, "BANK --");
            x += (int32_t)text_w(&FONT_S, sb) + 7;
            if (!lnp_parts_on && hr - (int32_t)text_w(&FONT_S, b2) <= x)
                viol("C_BPM_ROOM", "BPM %d not on screen: \"%s\" + \"%s\" leave no room (x %d, right %d)%s",
                     song.g[G_BPM], lnp_mute ? "MUTE" : lnp_drop ? "DROP" : lnp_show ? "SHOW" : "REH", sb, x, hr,
                     LNP_SMK_PLAY ? " (SMK's PADS/SNDS mark)" : "");
            else
                viol("C_BPM", "BPM %d not on screen", song.g[G_BPM]);
        }
    }
    {   /* the place: "BANK 2/3" (or "2/3", "BANK --"; 2.1: was SONG) */
        char a[24], b[24];
        if (at >= 0)
            snprintf(a, sizeof a, "BANK %d/%u", at + 1, lnp_set.n), snprintf(b, sizeof b, "%d/%u", at + 1, lnp_set.n);
        else
            strcpy(a, "BANK --"), strcpy(b, "--");
        if (!tx_has(a, -1) && !tx_has(b, -1))
            viol("C_POS", "the place in the set (%s) not on screen", a);
    }
    if (lnp_cur != LNP_NONE) {
        name_of(lnp_cur, nm);
        if (!tx_has(nm, -1))
            viol("C_NAME", "the song's name %s not on screen", nm);
    } else if (!tx_has("NO BANK", -1)) {
        viol("C_NAME", "no song: NO BANK not on screen");
    }
    if (lnp_cur != LNP_NONE && !lnp_parts_on && lnp_qscn == LNP_NONE && lnp_end_s == LNP_S_NONE) {   /* the band */
        if (at >= 0 && at + 1 < (int32_t)lnp_set.n) {
            char nx[16];
            name_of(lnp_set.slot[at + 1], nx);
            lnp_fitn(nx, 12);
            snprintf(want, sizeof want, "%s >", nx);   /* (2.2, Jim: the bank line, the next bank right; 2.1: "NEXT
                                                          * BANK: %s" on the band) */
            if (!tx_has(want, -1))
                viol("C_BAND", "the bank line does not say %s", want);
        } else if (at >= 0 && !tx_has("LAST BANK", -1)) {
            viol("C_BAND", "the last song: the bank line does not say LAST BANK");
        }
        if (at > 0) {                                    /* (2.2: the bank before, left) */
            char pv[16];
            name_of(lnp_set.slot[at - 1], pv);
            lnp_fitn(pv, 12);
            snprintf(want, sizeof want, "< %s", pv);
            if (!tx_has(want, -1))
                viol("C_BAND", "the bank line does not say %s", want);
        } else if (at == 0 && !tx_has("FIRST BANK", -1)) {
            viol("C_BAND", "the first bank: the bank line does not say FIRST BANK");
        }
    }
    if (lnp_cur != LNP_NONE && lnp_parts_on) {           /* "PART 2/3" */
        char b[12];
        uint32_t i, ok = 0;
        snprintf(b, sizeof b, " %u/%u", lnp_scene + 1u, lnp_scn_count());
        for (i = 0; i < qa_ntx; i++)
            if (strlen(qa_tx[i].s) >= strlen(b) && !strcmp(qa_tx[i].s + strlen(qa_tx[i].s) - strlen(b), b) &&
                strncmp(qa_tx[i].s, "BANK", 4))
                ok = 1;
        if (!ok)
            viol("C_PART", "part%s not on screen", b);
    }
    {   /* lnp_view_head (a port's header) = the state */
        lnp_vhead_t h;
        lnp_view_head(&h);
        if (h.show != (lnp_show != 0) || h.bpm != (uint16_t)song.g[G_BPM] || h.set_n != lnp_set.n ||
            h.song_pos != (at >= 0 ? (uint8_t)at : 0xFFu) || h.cue != (lnp_cue < LNP_SONGS ? lnp_cue : 0xFFu) ||
            h.latch != (lnp_latch != 0) || h.mute != (lnp_mute != 0) || h.punch_fx != lnp_pfx)
            viol("C_VIEW_HEAD", "lnp_view_head differs from the state");
    }
}
static uint32_t gate_voices(void)                       /* synth voices with their gate on */
{
    uint32_t t, i, n = 0;
    for (t = 0; t < NPART; t++)
        for (i = 0; i < NVOICE; i++)
            n += trk[t].v[i].active && trk[t].v[i].gate;
    return n;
}
static uint32_t act_voices(void)
{
    uint32_t t, i, n = 0;
    for (t = 0; t < NTRK; t++)
        for (i = 0; i < NVOICE; i++)
            n += trk[t].v[i].active;
    return n;
}
/* a track whose ARP HOLD is TGL (P_AHOLD 2, set on the ARP page): its keys latch by design, as LATCH does */
static int ahold_tgl(void)
{
    uint32_t t;
    for (t = 0; t < NTRK; t++)
        if (trk[t].p[P_AHOLD] == 2)
            return 1;
    return 0;
}
/* D: everything let go (keys, LATCH, the music), 3 s later no gate on, 6 s later nothing sounds */
static void inv_notes(const char *when)
{
    all_up();
    if (lnp_latch) {
        if (lnp_show && !lnp_show_list)
            tap(B_ARP);
        else
            pedal(28);
    }
    if (song.playing || ci_on)
        transport_req = 2, frames(3);
    wait_ms(2500);
    if (gate_voices() && !lnp_latch && !ahold_tgl())
        viol("D_HUNG", "%s: %u voice(s) still held 3 s after everything was let go", when, gate_voices());
    wait_ms(3500);
    if (act_voices() && !lnp_latch && !lnp_mute && !ahold_tgl())
        viol("D_TAIL", "%s: %u voice(s) still sounding 6 s after everything was let go", when, act_voices());
}

/* ------------------------------------------------------------------ the setup */
static const char *const SNM[4] = {"OPENER", "RIVER", "NEON", "DUSK"};
static void setup(void)
{
    uint32_t k, i;
    harness_init();
    settings.palette = 1;
    palette_set(1);
    frames(200);
    for (k = 0; k < 4u; k++) {                           /* four songs, BPM 90 98 106 114, two sounds more each */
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
        lnp_set.slot[k] = (uint8_t)k;                    /* (DUSK stored, out of the set) */
    lnp_set.rsv[2] &= (uint8_t)~LNP_R2_ALLS;            /* (a unit in use: the "all sounds" tip gone) */
    lnp_mpc_off = 0;                                     /* (GLO > MIDI OPTIONS PC: SONG) */
    lnp_rmt_sync();
    lnp_load_now(0);
    memcpy(lnp_scn[0].name, "INTRO", 5);                /* (song 1's parts, for the parts-shown states) */
    lnp_scn[1] = lnp_scn[0];
    lnp_scn[1].used = LNP_SCN_USED;
    lnp_scn[1].snd[0] = 3;
    lnp_scn[1].col = 2;
    memset(lnp_scn[1].name, 0, 6);
    memcpy(lnp_scn[1].name, "VERSE", 5);
    lnp_set_touch();
    lnp_set_save();
    lnp_scene_apply(0, 1);
    lnp_load_now(0);
    frames(100);
    if (lnp_gd)
        lnp_gd_close(1);                                 /* (the SMK's GUIDE at the first power-on: seen) */
    ui.home = 0, lnp_stage = 1, song.sel = 0;
    frames(100);
    if (lnp_unsaved())
        printf("show_test: setup: the song is not saved (a harness problem)\n");
}
static void enter_show(void)                            /* HOME held 3 s, as the player does */
{
    uint32_t i;
    all_up();
    for (i = 0; i < 6u && (!lnp_stage || ui.menu); i++)
        tap(B_HOME);
    hold(B_HOME, 3300);
    if (lnp_ask)
        tap(B_EDIT);                                     /* (NOT SAVED: discard and go) */
    frames(10);
    if (lnp_show && !lnp_mode_pend)
        show_base();
}
static void exit_show(void)
{
    all_up();
    hold(B_HOME, 3300);
    frames(10);
}

/* ------------------------------------------------------------------ the states */
typedef struct { const char *name; uint8_t show; void (*go)(void); } qa_state_t;
static void st_pre(void (*go)(void));
static void st_none(void) {}
static void st_play(void) { tap(B_PLAY); wait_ms(1200); }
static void st_countin(void) { tap(B_PLAY); frames(4); }   /* (COUNT IN 1 BAR: set before, ST[].pre) */
static void st_cue(void) { st_play(); if (lnp_show) tap(BOARD_SMK37 ? B_EDIT : B_GLO); else pedal(21); }
static void st_cueq(void) { st_cue(); }   /* (QUANT 2 BARS: set before) */
static void st_latch(void) { if (lnp_show) tap(B_ARP); else pedal(28); kdown(4); wait_ms(300); kup(4); }
static void st_latch_play(void) { st_play(); st_latch(); }
static void st_mute(void) { st_play(); pedal(29); }
static void st_punch(void) { st_play(); ped(30, 127); frames(5); }          /* (the pedal held: the control under it) */
static void st_drop(void) { st_play(); ped(85, 127); frames(5); }
static void st_end(void) { st_play(); pedal(31); }
static void st_last(void) { if (lnp_show) { tap(BOARD_SMK37 ? B_EDIT : B_GLO); tap(BOARD_SMK37 ? B_EDIT : B_GLO); } else { pedal(21); pedal(21); } }
static void st_last_play(void) { st_last(); st_play(); }
static void st_list(void) { tap(B_HOME); }
static void st_list_play(void) { st_play(); tap(B_HOME); }
static void st_pick(void) { tap(B_SEQ); }
static void st_oct(void) { tap(B_OCTUP); }
static void st_held_note(void) { st_play(); kdown(2); wait_ms(300); }   /* (a key held: the control while it sounds) */
static const qa_state_t ST[] = {
    {"REH parado", 0, st_none},          {"REH sonando", 0, st_play},       {"REH count-in", 0, st_countin},
    {"REH CUE (pedal)", 0, st_cue},      {"REH CUE QUANT", 0, st_cueq},     {"REH LATCH", 0, st_latch},
    {"REH MUTE", 0, st_mute},            {"REH PUNCH pedal", 0, st_punch},  {"REH DROP pedal", 0, st_drop},
    {"REH END", 0, st_end},              {"REH ultima", 0, st_last},        {"REH OCT+", 0, st_oct},
    {"REH tecla", 0, st_held_note},
    {"SHOW parado", 1, st_none},         {"SHOW sonando", 1, st_play},      {"SHOW count-in", 1, st_countin},
    {"SHOW CUE", 1, st_cue},             {"SHOW CUE QUANT", 1, st_cueq},    {"SHOW LATCH", 1, st_latch},
    {"SHOW LATCH sonando", 1, st_latch_play},                               {"SHOW MUTE", 1, st_mute},
    {"SHOW PUNCH pedal", 1, st_punch},   {"SHOW DROP pedal", 1, st_drop},   {"SHOW END", 1, st_end},
    {"SHOW ultima", 1, st_last},         {"SHOW ultima sonando", 1, st_last_play},
    {"SHOW SETLIST", 1, st_list},        {"SHOW SETLIST sonando", 1, st_list_play},
    {"SHOW PICK", 1, st_pick},           {"SHOW OCT+", 1, st_oct},          {"SHOW tecla", 1, st_held_note},
};
#define NST (sizeof ST / sizeof ST[0])
static void st_pre(void (*go)(void))                    /* GLO > LIVE TIMING, set in REH before the state */
{
    if (go == st_countin)
        lnp_cin = 1, lnp_set_touch();
    if (go == st_cueq)
        lnp_quant = 2, lnp_set_touch();
    frames(2);
}
/* the set's variants: 0 three songs, 1 one, 2 none, 3 a song twice (OPENER RIVER OPENER NEON-out: DUSK), 4 parts shown */
static const char *const SETV[] = {"set 3", "set 1", "set vacio", "set con repetida", "partes visibles"};
static void set_variant(uint32_t v)
{
    if (v == 1u)
        lnp_set.n = 1, lnp_set.slot[0] = 1;
    else if (v == 2u)
        lnp_set.n = 0;
    else if (v == 3u)
        lnp_set.n = 4, lnp_set.slot[0] = 0, lnp_set.slot[1] = 1, lnp_set.slot[2] = 0, lnp_set.slot[3] = 3;
    else if (v == 4u)
        lnp_parts_on = 1;
    if (v) {
        lnp_set_touch();
        lnp_set_save();
        if (lnp_set.n)
            lnp_want = 0, lnp_load_now(lnp_set.slot[0]);
        frames(30);
    }
}

/* ------------------------------------------------------------------ the controls */
typedef struct { const char *name; uint8_t kind, a; int8_t d; } qa_ctl_t;
enum { K_TAP, K_HOLD, K_HOLD3, K_KNOB, K_KNOB5, K_COMBO, K_KEY, K_KEYHOLD, K_PED, K_PEDV, K_PC, K_RBTN, K_RHOLD, K_RCC,
       K_SMKPED, K_SMKPEDL, K_SMKLR };
static const qa_ctl_t CT[] = {
    {"FX", K_TAP, B_FX, 0}, {"SEL", K_TAP, B_SCL, 0}, {"ENV", K_TAP, B_ENV, 0}, {"LFO", K_TAP, B_LFO, 0},
    {"EDIT", K_TAP, B_EDIT, 0}, {"GLO", K_TAP, B_GLO, 0}, {"HOME", K_TAP, B_HOME, 0}, {"SAVE", K_TAP, B_SAVE, 0},
    {"ARP", K_TAP, B_ARP, 0}, {"SEQ", K_TAP, B_SEQ, 0}, {"PLAY", K_TAP, B_PLAY, 0}, {"REC", K_TAP, B_REC, 0},
    {"OCT-", K_TAP, B_OCTDN, 0}, {"OCT+", K_TAP, B_OCTUP, 0},
    {"FX 1.2s", K_HOLD, B_FX, 0}, {"SEL 1.2s", K_HOLD, B_SCL, 0}, {"ENV 1.2s", K_HOLD, B_ENV, 0},
    {"LFO 1.2s", K_HOLD, B_LFO, 0}, {"EDIT 1.2s", K_HOLD, B_EDIT, 0}, {"GLO 1.2s", K_HOLD, B_GLO, 0},
    {"HOME 1.2s", K_HOLD, B_HOME, 0}, {"SAVE 1.2s", K_HOLD, B_SAVE, 0}, {"ARP 1.2s", K_HOLD, B_ARP, 0},
    {"SEQ 1.2s", K_HOLD, B_SEQ, 0}, {"PLAY 1.2s", K_HOLD, B_PLAY, 0}, {"REC 1.2s", K_HOLD, B_REC, 0},
    {"OCT- 1.2s", K_HOLD, B_OCTDN, 0}, {"OCT+ 1.2s", K_HOLD, B_OCTUP, 0}, {"HOME 3.3s", K_HOLD3, B_HOME, 0},
    {"SELECT +", K_KNOB, EN_SELECT, 1}, {"SELECT -", K_KNOB, EN_SELECT, -1}, {"PRESETS +", K_KNOB, EN_PRESET, 1},
    {"PRESETS -", K_KNOB, EN_PRESET, -1}, {"ALGO +", K_KNOB, EN_ALGO, 1}, {"ALGO -", K_KNOB, EN_ALGO, -1},
    {"KNOB1 +", K_KNOB, EN_K1, 1}, {"KNOB1 -", K_KNOB, EN_K1, -1}, {"KNOB2 +", K_KNOB, EN_K2, 1},
    {"KNOB2 -", K_KNOB, EN_K2, -1}, {"KNOB3 +", K_KNOB, EN_K3, 1}, {"KNOB3 -", K_KNOB, EN_K3, -1},
    {"KNOB4 +", K_KNOB, EN_K4, 1}, {"KNOB4 -", K_KNOB, EN_K4, -1}, {"SELECT +8 rapido", K_KNOB5, EN_SELECT, 8},
    {"FX+KNOB4", K_COMBO, 0, 0}, {"HOME+GLO", K_COMBO, 1, 0}, {"HOME+SAVE", K_COMBO, 2, 0}, {"EDIT+OCT-", K_COMBO, 3, 0},
    {"OCT-+OCT+", K_COMBO, 4, 0}, {"SEQ+tecla", K_COMBO, 5, 0}, {"FX+SEL", K_COMBO, 6, 0}, {"HOME+FX 3.3s", K_COMBO, 7, 0},
    {"SEL+ARP", K_COMBO, 8, 0}, {"FX+tecla", K_COMBO, 9, 0},
    {"tecla", K_KEY, 0, 0}, {"tecla 1.5s", K_KEYHOLD, 4, 0},
    {"PED SONG-", K_PED, 20, 0}, {"PED SONG+", K_PED, 21, 0}, {"PED PART-", K_PED, 22, 0}, {"PED PART+", K_PED, 23, 0},
    {"PED TAP", K_PED, 24, 0}, {"PED PART#0", K_PEDV, 25, 0}, {"PED PART#2", K_PEDV, 25, 2}, {"PED SND-", K_PED, 26, 0},
    {"PED SND+", K_PED, 27, 0}, {"PED LATCH", K_PED, 28, 0}, {"PED MUTE", K_PED, 29, 0}, {"PED PUNCH", K_PED, 30, 0},
    {"PED END", K_PED, 31, 0}, {"PED DROP", K_PED, 85, 0}, {"PC 0", K_PC, 0, 0}, {"PC 2", K_PC, 2, 0}, {"PC 9", K_PC, 9, 0},
    {"R FX", K_RBTN, 0, 0}, {"R SEL", K_RBTN, 1, 0}, {"R ENV", K_RBTN, 2, 0}, {"R LFO", K_RBTN, 3, 0},
    {"R EDIT", K_RBTN, 4, 0}, {"R GLO", K_RBTN, 5, 0}, {"R HOME", K_RBTN, 6, 0}, {"R SAVE", K_RBTN, 7, 0},
    {"R ARP", K_RBTN, 8, 0}, {"R SEQ", K_RBTN, 9, 0}, {"R PLAY", K_RBTN, 10, 0}, {"R REC", K_RBTN, 11, 0},
    {"R OCT-", K_RBTN, 12, 0}, {"R OCT+", K_RBTN, 13, 0}, {"R HOME 3.5s", K_RHOLD, 6, 0}, {"R SAVE 1.5s", K_RHOLD, 7, 0},
    {"R FX 6s", K_RHOLD, 0, 0},
    {"R KNOB1 cc116", K_RCC, 116, 0}, {"R KNOB4 cc119", K_RCC, 119, 0}, {"R SELECT cc86", K_RCC, 86, 0},
    {"R PRESETS cc87", K_RCC, 87, 0}, {"R ALGO cc88", K_RCC, 88, 0}, {"R FILTER cc3", K_RCC, 3, 0},
    {"R SPACE cc9", K_RCC, 9, 0}, {"R DUST cc14", K_RCC, 14, 0}, {"R PUNCHFX cc15", K_RCC, 15, 0},
#if BOARD_SMK37
    {"SMK pedal jack", K_SMKPED, 0, 0}, {"SMK pedal jack 1.5s", K_SMKPEDL, 0, 0}, {"SMK <", K_SMKLR, 0, 0},
    {"SMK >", K_SMKLR, 1, 0},
#endif
};
#define NCT (sizeof CT / sizeof CT[0])
static void smk_pedal(uint32_t ms)
{
#if BOARD_SMK37
    fm1_in.pedal = 0;                                    /* (its rest was read at power-on: 0) */
    frames(2);
    fm1_in.pedal = 1000;
    wait_ms(ms);
    fm1_in.pedal = 0;
    wait_ms(100);
#else
    (void)ms;
#endif
}
static void smk_lr(uint32_t b)
{
#if BOARD_SMK37
    phys |= 1u << (SMK_BTN_LEFT + b);
    frames(3);
    phys &= ~(1u << (SMK_BTN_LEFT + b));
    frames(3);
#else
    (void)b;
#endif
}
static void ctl_do(const qa_ctl_t *c)
{
    switch (c->kind) {
    case K_TAP: tap(c->a); break;
    case K_HOLD: hold(c->a, 1200); break;
    case K_HOLD3: hold(c->a, 3300); break;
    case K_KNOB: knob(c->a, c->d); break;
    case K_KNOB5: knob(c->a, c->d); break;
    case K_COMBO:
        switch (c->a) {
        case 0: bdown(B_FX); knob(EN_K4, 1); frames(10); bup(B_FX); break;
        case 1: bdown(B_HOME); tap(B_GLO); bup(B_HOME); break;
        case 2: bdown(B_HOME); tap(B_SAVE); bup(B_HOME); break;
        case 3: bdown(B_EDIT); tap(B_OCTDN); bup(B_EDIT); break;
        case 4: bdown(B_OCTDN); bdown(B_OCTUP); bup(B_OCTUP); bup(B_OCTDN); break;
        case 5: bdown(B_SEQ); kdown(2); kup(2); bup(B_SEQ); break;
        case 6: bdown(B_FX); bdown(B_SCL); wait_ms(500); bup(B_FX); bup(B_SCL); break;
        case 7: bdown(B_FX); hold(B_HOME, 3300); bup(B_FX); break;
        case 8: bdown(B_SCL); tap(B_ARP); bup(B_SCL); break;
        default: bdown(B_FX); kdown(0); wait_ms(300); kup(0); bup(B_FX); break;
        }
        break;
    case K_KEY: kdown(c->a); frames(3); kup(c->a); break;
    case K_KEYHOLD: kdown(c->a); wait_ms(1500); kup(c->a); break;
    case K_PED: pedal(c->a); break;
    case K_PEDV: ped(c->a, (uint32_t)c->d); ped(c->a, 0); wait_ms(200); break;
    case K_PC: pc(c->a); break;
    case K_RBTN: rbtn(c->a, 127); frames(3); rbtn(c->a, 0); frames(3); break;
    case K_RHOLD: rbtn(c->a, 127); wait_ms(c->a == 6 ? 3500 : c->a == 7 ? 1500 : 6000); rbtn(c->a, 0); frames(4); break;
    case K_RCC: usbmidi(0xB0u, c->a, 100); frames(3); usbmidi(0xB0u, c->a, 110); frames(3); break;
    case K_SMKPED: smk_pedal(150); break;
    case K_SMKPEDL: smk_pedal(1500); break;
    case K_SMKLR: smk_lr(c->a); break;
    }
}

/* the state's picture, for the matrix: what changed */
typedef struct {
    uint8_t show, stage, list, pick, ask, menu, playing, ci, latch, mute, pon, drop, end, pfx, sel, cur, spos, cue,
        scene, space, tsnd0, dsnd;
    int8_t oct;
    int16_t bpm, filt, dust;
    char scr[40];
} qa_pic_t;
static void pic(qa_pic_t *p)
{
    memset(p, 0, sizeof *p);
    p->show = lnp_show, p->stage = lnp_stage, p->list = lnp_show_list, p->pick = lnp_pick, p->ask = lnp_ask;
    p->menu = ui.menu, p->playing = song.playing, p->ci = ci_on, p->latch = lnp_latch != 0, p->mute = lnp_mute;
    p->pon = lnp_pon, p->drop = lnp_drop, p->end = lnp_end_s != LNP_S_NONE, p->pfx = lnp_pfx, p->sel = song.sel;
    p->cur = lnp_cur, p->spos = lnp_spos, p->cue = lnp_cue, p->scene = lnp_scene, p->space = fx_space;
    p->tsnd0 = lnp_tsnd[song.sel % 3u], p->dsnd = lnp_drum_snd, p->oct = (int8_t)song.octave;
    p->bpm = song.g[G_BPM], p->filt = song.g[G_FILT], p->dust = song.g[G_DUST];
    sid(p->scr);
}
static void pic_diff(const qa_pic_t *a, const qa_pic_t *b, char *o, size_t n)
{
    size_t l = 0;
    o[0] = 0;
#define DF(f, nm) if (a->f != b->f) l += (size_t)snprintf(o + l, l < n ? n - l : 0, nm " %d>%d ", (int)a->f, (int)b->f)
    DF(show, "SHOW"); DF(list, "LIST"); DF(pick, "PICK"); DF(ask, "ASK"); DF(menu, "MENU"); DF(playing, "PLAY");
    DF(ci, "COUNTIN"); DF(latch, "LATCH"); DF(mute, "MUTE"); DF(pon, "PUNCH"); DF(drop, "DROP"); DF(end, "END");
    DF(pfx, "PFX"); DF(sel, "TRK"); DF(cur, "SONG"); DF(spos, "POS"); DF(cue, "CUE"); DF(scene, "PART");
    DF(space, "SPACE"); DF(tsnd0, "SND"); DF(dsnd, "DRSND"); DF(oct, "OCT"); DF(bpm, "BPM"); DF(filt, "FILT");
    DF(dust, "DUST");
#undef DF
    if (strcmp(a->scr, b->scr) && l < n)
        l += (size_t)snprintf(o + l, n - l, "[%s -> %s]", a->scr, b->scr);
    if (!o[0])
        snprintf(o, n, "(sin cambio)");
}

/* ------------------------------------------------------------------ the matrix */
static FILE *mout;
static int matrix_cell(uint32_t v, uint32_t s, uint32_t c, int pfd)
{
    qa_pic_t a, b;
    char d[300], msg[40];
    uint32_t e0, p0;
    uint8_t po[sizeof(persist_t)];
    static uint8_t so[sizeof(lnp_setobj_t)];
    snprintf(vctx, sizeof vctx, "%s | %s | %s | %s", BRD, SETV[v], ST[s].name, CT[c].name);
    if (ST[s].show && !lnp_show) {
        viol("Z_SETUP", "could not enter SHOW");
        return 1;
    }
    pic(&a);
    e0 = fl_erases, p0 = fl_progs;
    ctl_do(&CT[c]);
    snprintf(msg, sizeof msg, "%s", ui.msg_t ? ui.msg : "");
    frames(20);
    pic(&b);
    pic_diff(&a, &b, d, sizeof d);
    inv_screen();
    if (ST[s].show && lnp_show && (fl_erases != e0 || fl_progs != p0))
        viol("A_FLASH", "the control wrote the flash in SHOW");
    {
        char line[600];
        int n = snprintf(line, sizeof line, "%s\t%s\t%s\t%s\t%s\t%s\n", SETV[v], ST[s].name, CT[c].name, d, msg,
                         fl_erases != e0 || fl_progs != p0 ? "FLASH" : "");
        if (write(pfd, line, (size_t)n) < 0)
            return 1;
    }
    /* F: leaving SHOW (if the control did not) and the persistent state against the one before SHOW */
    if (ST[s].show) {
        uint32_t cur = lnp_cur, pos = lnp_spos, moving = lnp_cue != LNP_NONE || lnp_end_s != LNP_S_NONE;
        if (lnp_show) {
            qa_pic_t c0;
            pic(&c0);
            exit_show();
            if (lnp_show || !lnp_stage || ui.menu || lnp_pick || lnp_show_list)
                viol("F_EXIT_SCREEN", "HOME 3 s did not land on STAGE (show %u stage %u)", lnp_show, lnp_stage);
            if ((lnp_cur != cur || lnp_spos != pos) && !moving)
                viol("F_EXIT_SONG", "leaving SHOW changed the song / place (%u/%u -> %u/%u)", cur, pos, lnp_cur, lnp_spos);
        }
        frames(5);
        if (!lnp_show && lnp_cur != LNP_NONE) {
            const lnp_song_t *sv = lnp_song(lnp_cur);
            if (song.g[G_BPM] != clamp(sv->bpm, GP[G_BPM].min, GP[G_BPM].max) || song.g[G_FILT] || song.g[G_DUST] || fx_space)
                viol("F_EXIT_ASSAVED", "after SHOW the song is not as saved (BPM %d, saved %d)", song.g[G_BPM], sv->bpm);
            if (lnp_unsaved())
                viol("F_EXIT_UNSAVED", "after SHOW the song reads as unsaved");
        }
        persist_take(po, so);
        if (memcmp(po, persist0, sizeof po))
            viol("A_PERSIST_SETTINGS", "a SHOW session changed the unit's settings (persist_t)");
        {
            lnp_setobj_t *x = (lnp_setobj_t *)so, *y = (lnp_setobj_t *)setobj0;
            x->set.rsv[0] &= (uint8_t)~LNP_R0_SHOW, y->set.rsv[0] &= (uint8_t)~LNP_R0_SHOW;
            if ((x->set.rsv[2] ^ y->set.rsv[2]) & 0x7Cu)
                viol("A_PERSIST_PFX", "the PUNCH effect picked in SHOW (KNOB 4) is kept in the setlist after SHOW");
            x->set.rsv[2] = y->set.rsv[2];
            if (x->ext[6] != y->ext[6])
                viol("A_PERSIST_PADS", "the pads' mode changed in SHOW is kept in the setlist");
            x->ext[6] = y->ext[6];
            if (memcmp(&x->set, &y->set, sizeof x->set))
                viol("A_PERSIST_SET", "a SHOW session changed the setlist");
            if (memcmp(x->ped, y->ped, sizeof x->ped) || memcmp(x->ext, y->ext, sizeof x->ext) ||
                memcmp(x->rmt, y->rmt, sizeof x->rmt))
                viol("A_PERSIST_MAPS", "a SHOW session changed the pedal / remote / LIVE TIMING settings");
            scn_norm(x), scn_norm(y);
            if (memcmp(x->scn, y->scn, sizeof x->scn))
                viol("A_PERSIST_PARTS", "a SHOW session changed the songs' parts");
        }
    }
    inv_notes(vctx);
    return 0;
}
static void report_viol(FILE *f)
{
    uint32_t i;
    for (i = 0; i < nvid; i++)
        fprintf(f, "VIOL %s %s x%u %s\n", qa_known(vtab[i].id) ? "conocida" : "NUEVA", vtab[i].id, vtab[i].n, vtab[i].first);
}
/* each cell in a child; its violations back through a pipe */
static int run_cells(uint32_t v, const char *outfile)
{
    uint32_t s, c, bad = 0;
    int pf[2];
    static char buf[1 << 16];
    for (s = 0; s < NST; s++) {
        pid_t pid;
        if (v && !(ST[s].go == st_none || ST[s].go == st_play || ST[s].go == st_cue || ST[s].go == st_last ||
                   ST[s].go == st_list || ST[s].go == st_last_play))
            continue;                                    /* (the other sets: the states where the set matters) */
        /* the state's own prefix once (a child), then a child per control */
        if (pipe(pf))
            return 1;
        pid = fork();
        if (pid == 0) {
            close(pf[0]);
            set_variant(v);
            st_pre(ST[s].go);
            persist_take(persist0, setobj0);
            if (ST[s].show)
                enter_show();
            snprintf(vctx, sizeof vctx, "%s | %s | %s | (estado)", BRD, SETV[v], ST[s].name);
            ST[s].go();
            frames(10);
            inv_screen();
            for (c = 0; c < NCT; c++) {
                pid_t q = fork();
                if (q == 0) {
                    nvid = 0;                            /* (the cell's own; the state's are sent once, below) */
                    matrix_cell(v, s, c, pf[1]);
                    {
                        char line[1200];
                        uint32_t i;
                        for (i = 0; i < nvid; i++) {
                            int n = snprintf(line, sizeof line, "VIOL %s %s\n", vtab[i].id, vtab[i].first);
                            if (write(pf[1], line, (size_t)n) < 0)
                                break;
                        }
                    }
                    _exit(0);
                }
                {
                    int st = 0;
                    waitpid(q, &st, 0);
                    if (!WIFEXITED(st) || WEXITSTATUS(st)) {
                        char line[300];
                        int n = snprintf(line, sizeof line, "VIOL X_CRASH %s | %s | %s | %s: the run died (status %d)\n",
                                         BRD, SETV[v], ST[s].name, CT[c].name, st);
                        if (write(pf[1], line, (size_t)n) < 0)
                            break;
                    }
                }
            }
            {   /* the state's own violations (before any control) */
                char line[1200];
                uint32_t i;
                for (i = 0; i < nvid; i++) {
                    int n = snprintf(line, sizeof line, "VIOL %s %s\n", vtab[i].id, vtab[i].first);
                    if (write(pf[1], line, (size_t)n) < 0)
                        break;
                }
            }
            _exit(0);
        }
        close(pf[1]);
        {
            FILE *in = fdopen(pf[0], "r");
            while (fgets(buf, sizeof buf, in)) {
                if (!strncmp(buf, "VIOL ", 5)) {
                    char id[28];
                    char *sp;
                    sscanf(buf + 5, "%27s", id);
                    sp = buf + 5 + strlen(id) + 1;
                    sp[strcspn(sp, "\n")] = 0;
                    snprintf(vctx, sizeof vctx, "%s", "");
                    {
                        uint32_t i;
                        for (i = 0; i < nvid && strcmp(vtab[i].id, id); i++)
                            ;
                        if (i == nvid && nvid < NVID) {
                            snprintf(vtab[i].id, sizeof vtab[i].id, "%s", id);
                            snprintf(vtab[i].first, sizeof vtab[i].first, "%s", sp);
                            nvid++;
                        }
                        if (i < NVID)
                            vtab[i].n++;
                    }
                } else if (mout) {
                    fputs(buf, mout);
                }
            }
            fclose(in);
        }
        waitpid(pid, 0, 0);
    }
    (void)outfile;
    (void)bad;
    return 0;
}

/* ------------------------------------------------------------------ directed scenarios */
static int directed(void)
{
    char nm[16];
    pid_t p;
#define SCEN(title) for (p = fork(), (p == 0 ? (void)snprintf(vctx, sizeof vctx, "%s | %s", BRD, title) : (void)0); \
                         p == 0; _exit(0))
#define JOIN() do { int st_ = 0; waitpid(p, &st_, 0); } while (0)
    /* 1. ENV / LFO twice while playing (parts hidden): the manual says "as EDIT and GLO", and EDIT / GLO twice load
     *    the song waiting at once */
    SCEN("SHOW sonando: LFO, LFO") {
        uint32_t c0;
        enter_show();
        st_play();
        c0 = lnp_cur;
        tap(B_LFO);
        tap(B_LFO);
        frames(10);
        printf("  LFO x2 sonando: cancion %u -> %u, CUE %u (GLO x2 la carga de inmediato)\n", c0, lnp_cur, lnp_cue);
        if (lnp_cur == c0)
            viol("X_ENVLFO_TWICE", "SHOW playing: LFO twice does not load the cued song at once as GLO twice does: it cues "
                                   "the song after (cue slot %u)", lnp_cue);
        report_viol(stdout);
    }
    JOIN();
    SCEN("SHOW sonando: GLO, GLO") {
        uint32_t c0;
        enter_show();
        st_play();
        c0 = lnp_cur;
        tap(BOARD_SMK37 ? B_EDIT : B_GLO);
        tap(BOARD_SMK37 ? B_EDIT : B_GLO);
        frames(10);
        printf("  GLO x2 sonando: cancion %u -> %u, CUE %u\n", c0, lnp_cur, lnp_cue);
        report_viol(stdout);
    }
    JOIN();
    /* 2. the band and the CUE: playing song 2, the one before asked */
    SCEN("SHOW sonando cancion 2: EDIT (anterior)") {
        enter_show();
        tap(BOARD_SMK37 ? B_EDIT : B_GLO);
        st_play();
        tap(BOARD_SMK37 ? B_GLO : B_EDIT);
        frames(5);
        snap();
        printf("  textos: ");
        tx_dump(stdout);
        printf("\n");
        inv_screen();
        report_viol(stdout);
    }
    JOIN();
    /* 3. REH: LATCH by its pedal on STAGE */
    SCEN("REH STAGE: pedal LATCH") {
        pedal(28);
        kdown(4);
        wait_ms(300);
        kup(4);
        snap();
        printf("  REH LATCH %u, voces con gate %u; textos: ", lnp_latch != 0, gate_voices());
        tx_dump(stdout);
        printf("\n");
        inv_screen();
        report_viol(stdout);
    }
    JOIN();
    /* 4. SHOW SETLIST with everything on */
    SCEN("SHOW SETLIST con MUTE, LATCH, PUNCH, DROP, END") {
        enter_show();
        st_play();
        tap(B_ARP);
        pedal(29);
        ped(30, 127);
        ped(85, 127);
        pedal(31);
        tap(B_HOME);
        frames(3);
        snap();
        printf("  textos: ");
        tx_dump(stdout);
        printf("\n");
        inv_screen();
        report_viol(stdout);
    }
    JOIN();
    /* 5. KNOB 4 in SHOW, then out: kept? */
    SCEN("SHOW: KNOB 4 +3, salir") {
        uint32_t f0;
        persist_take(persist0, setobj0);
        f0 = lnp_pfx;
        enter_show();
        knob(EN_K4, 1), knob(EN_K4, 1), knob(EN_K4, 1);
        exit_show();
        wait_ms(3000);
        printf("  PUNCH fx antes %u, en SHOW %u, tras salir %u; en flash (set rsv[2]) %u\n", f0, lnp_pfx, lnp_pfx,
               (lnp_setobj_xip ? (lnp_setobj_xip->set.rsv[2] >> 2) & 31u : 99u));
        if (lnp_setobj_xip && ((lnp_setobj_xip->set.rsv[2] >> 2) & 31u) != f0)
            viol("A_PERSIST_PFX", "KNOB 4 in SHOW: the PUNCH effect written to the flash at SHOW's exit");
        report_viol(stdout);
    }
    JOIN();
    /* 6. count-in on STAGE */
    SCEN("SHOW count-in") {
        enter_show();
        lnp_cin = 1;
        tap(B_PLAY);
        frames(3);
        snap();
        printf("  ci_on %u; textos: ", ci_on);
        tx_dump(stdout);
        printf("\n");
        inv_screen();
        report_viol(stdout);
    }
    JOIN();
    /* 7. SHOW entered while playing: the mode written at STOP, in SHOW */
    SCEN("REH sonando -> SHOW -> STOP") {
        uint32_t e, w;
        st_play();
        enter_show();
        show_base();
        e = fl_erases, w = fl_progs;
        tap(B_PLAY);
        wait_ms(2000);
        printf("  en SHOW tras STOP: %u borrados, %u escrituras de flash\n", fl_erases - e, fl_progs - w);
        report_viol(stdout);
    }
    JOIN();
    /* 8. REH: a song edited, not saved, the pedal's SONG+ */
    SCEN("REH: SND+ por pedal (cancion sin guardar), pedal SONG+, SONG-") {
        uint32_t s0, s1;
        s0 = lnp_tsnd[0];
        pedal(27);                                       /* SND+: another of the song's sounds on T1 (a song change) */
        frames(30);
        s1 = lnp_tsnd[0];
        printf("  T1 sonido %u -> %u, sin guardar: %d (marca roja %u)\n", s0, s1, lnp_unsaved(), lnp_dirty_c);
        pedal(21);
        frames(20);
        printf("  tras SONG+: cancion %u mensaje '%s'\n", lnp_cur, ui.msg_t ? ui.msg : "");
        pedal(20);
        frames(20);
        printf("  de vuelta (cancion %u): T1 sonido %u (elegido %u, guardado %u)\n", lnp_cur, lnp_tsnd[0], s1, s0);
        if (s1 != s0 && lnp_tsnd[0] != s1)
            viol("Y_REH_PEDAL_DISCARDS", "REH: the pedal's SONG+ loads the next song over an unsaved change, without "
                                         "asking (a part change asks NOT SAVED: AGAIN TO GO; SHOW asks before entering)");
        report_viol(stdout);
    }
    JOIN();
    /* 9. octave set in SHOW stays after */
    SCEN("SHOW: OCT+ x2, salir") {
        enter_show();
        tap(B_OCTUP), tap(B_OCTUP);
        exit_show();
        printf("  octava tras salir de SHOW: %d\n", song.octave);
        if (song.octave)
            viol("Y_SHOW_OCT_STAYS", "the octave moved in SHOW stays in REH");
        report_viol(stdout);
    }
    JOIN();
    /* 10. REH: MUTE and DROP together */
    SCEN("REH: MUTE + DROP") {
        st_play();
        pedal(29);
        ped(85, 127);
        frames(3);
        inv_screen();
        report_viol(stdout);
    }
    JOIN();
    /* 11. empty set: SHOW */
    SCEN("set vacio: SHOW, EDIT, GLO, PC 0, HOME") {
        set_variant(2);
        enter_show();
        printf("  show %u cancion %u\n", lnp_show, lnp_cur);
        tap(B_GLO);
        printf("  GLO: '%s'\n", ui.msg_t ? ui.msg : "");
        tap(B_EDIT);
        pc(0);
        frames(5);
        tap(B_HOME);
        inv_screen();
        report_viol(stdout);
    }
    JOIN();
    /* 12. PICK with LATCH and CUE */
    SCEN("SHOW sonando: LATCH, GLO, SEQ (PICK)") {
        enter_show();
        st_play();
        tap(B_ARP);
        tap(BOARD_SMK37 ? B_EDIT : B_GLO);
        tap(B_SEQ);
        tap(B_OCTUP);
        frames(3);
        snap();
        printf("  textos: ");
        tx_dump(stdout);
        printf("\n");
        inv_screen();
        report_viol(stdout);
    }
    JOIN();
    /* 13. a song waiting that is not in the set (a PC to a stored song out of the set is refused; the SETLIST in
     *     REH can cue DUSK only if it is in the set): the set with OPENER twice, CUE to the second OPENER */
    SCEN("set con repetida: SHOW sonando, GLO GLO (OPENER otra vez)") {
        set_variant(3);
        enter_show();
        tap(BOARD_SMK37 ? B_EDIT : B_GLO);
        st_play();
        tap(BOARD_SMK37 ? B_EDIT : B_GLO);
        frames(3);
        name_of(lnp_cur, nm);
        printf("  sonando %s pos %d, CUE %u qpos %u\n", nm, at_now(), lnp_cue, lnp_qpos);
        inv_screen();
        tap(B_HOME);
        inv_screen();
        snap();
        printf("  SETLIST: ");
        tx_dump(stdout);
        printf("\n");
        report_viol(stdout);
    }
    JOIN();
    /* 14. notes held across a song change and SHOW's exit */
    SCEN("SHOW: tecla mantenida, GLO, salir de SHOW con la tecla") {
        enter_show();
        st_play();
        kdown(2);
        wait_ms(300);
        tap(BOARD_SMK37 ? B_EDIT : B_GLO);
        tap(BOARD_SMK37 ? B_EDIT : B_GLO);
        wait_ms(300);
        hold(B_HOME, 3300);
        kup(2);
        inv_notes("tecla + cambio + salida");
        report_viol(stdout);
    }
    JOIN();
    /* 15. LATCH on a held key, latch off by ARP, the key still held, STOP */
    SCEN("SHOW: LATCH, tecla, LATCH off, STOP") {
        enter_show();
        st_play();
        tap(B_ARP);
        kdown(5);
        wait_ms(300);
        kup(5);
        kdown(5);
        wait_ms(300);
        kup(5);
        kdown(7);
        wait_ms(200);
        tap(B_ARP);
        wait_ms(500);
        kup(7);
        inv_notes("LATCH off");
        report_viol(stdout);
    }
    JOIN();
    /* 16. PART# (CC 25 by its value) from a momentary pedal: the value, then 0 at the release */
    SCEN("SHOW parado: PART# = 2 (CC25 2, luego 0 al soltar)") {
        enter_show();
        ped(25, 2);
        printf("  tras CC25=2: cancion %u pos %d\n", lnp_cur, at_now());
        ped(25, 0);
        frames(5);
        printf("  tras CC25=0 (soltar): cancion %u pos %d\n", lnp_cur, at_now());
        if (at_now() != 2)
            viol("X_PARTNUM_RELEASE", "PART# by CC value: the release (value 0) picks place 1: a momentary pedal on "
                                      "PART# 3 ends on song 1 (stopped: two loads; playing: the cue cancelled)");
        report_viol(stdout);
    }
    JOIN();
    /* 17. the PUNCH pedal held, FX tapped: PUNCH ends while the pedal is still down */
    SCEN("SHOW sonando: pedal PUNCH mantenido, FX tocado") {
        enter_show();
        st_play();
        ped(30, 127);
        frames(5);
        tap(B_FX);
        frames(5);
        printf("  pedal PUNCH abajo, FX tocado: PUNCH %u\n", lnp_pon);
        if (!lnp_pon)
            viol("X_FX_ENDS_PEDAL_PUNCH", "the PUNCH pedal still held: tapping FX ends PUNCH (the SMK's PUNCH pad is guarded "
                                          "against FX, the pedal is not)");
        ped(30, 0);
        ped(85, 127);
        frames(5);
        tap(B_SCL);
        frames(5);
        printf("  pedal DROP abajo, SEL tocado: DROP %u (drop_s %s)\n", lnp_drop, lnp_drop_s == LNP_S_NONE ? "-" : "al compas");
        if (lnp_drop_s != LNP_S_NONE)
            viol("X_SEL_ENDS_PEDAL_DROP", "the DROP pedal still held: tapping SEL lets DROP go (back on the next bar)");
        report_viol(stdout);
    }
    JOIN();
    /* 18. GLO during the count-in */
    SCEN("SHOW count-in: GLO") {
        lnp_cin = 1;
        enter_show();
        tap(B_PLAY);
        frames(4);
        tap(BOARD_SMK37 ? B_EDIT : B_GLO);
        frames(4);
        printf("  count-in %u, sonando %u, cancion %u, CUE %u\n", ci_on, song.playing, lnp_cur, lnp_cue);
        wait_ms(4000);
        printf("  4 s despues: sonando %u, cancion %u\n", song.playing, lnp_cur);
        inv_screen();
        report_viol(stdout);
    }
    JOIN();
    /* 19. SEL held while HOME is held 3 s (leaving SHOW), SEL let go after */
    SCEN("SHOW: SEL mantenido + HOME 3.3 s") {
        enter_show();
        phys |= BIT(B_SCL);
        frames(2);
        hold(B_HOME, 3300);
        snap();
        printf("  tras salir con SEL abajo: show %u stage %u pfx %u; textos: ", lnp_show, lnp_stage, lnp_pfx);
        tx_dump(stdout);
        printf("\n");
        inv_screen();
        phys &= ~BIT(B_SCL);
        frames(25);
        {
            char sc[40];
            sid(sc);
            printf("  SEL soltado: %s\n", sc);
        }
        report_viol(stdout);
    }
    JOIN();
    /* 20. SHOW entered from the drums' pages (HOME held 3 s works on any page), then left */
    SCEN("REH GRID de la bateria -> HOME 3 s (SHOW) -> HOME 3 s") {
        char sc[40];
        tap(B_SEQ);                                      /* GROOVES */
        tap(B_SEQ);                                      /* the drum GRID */
        sid(sc);
        printf("  REH: %s, pista %u\n", sc, song.sel);
        hold(B_HOME, 3300);
        sid(sc);
        printf("  HOME 3 s: %s, pista %u\n", sc, song.sel);
        hold(B_HOME, 3300);
        frames(10);
        sid(sc);
        printf("  HOME 3 s otra vez: %s (stage %u), pista %u\n", sc, lnp_stage, song.sel);
        report_viol(stdout);
    }
    JOIN();
    SCEN("REH DR, EDIT (KIT) -> HOME 3 s (SHOW) -> HOME 3 s -> controles en STAGE") {
        char sc[40];
        uint32_t kit0;
        knob(EN_ALGO, 1), knob(EN_ALGO, 1), knob(EN_ALGO, 1);   /* DR */
        tap(B_EDIT);                                     /* the drums' KIT */
        sid(sc);
        printf("  REH: %s, pista %u\n", sc, song.sel);
        hold(B_HOME, 3300);
        hold(B_HOME, 3300);
        frames(10);
        sid(sc);
        kit0 = (uint32_t)TDRUM->p[P_E0];
        printf("  tras SHOW: %s (stage %u), pista %u, kit %u, drum_page %u\n", sc, lnp_stage, song.sel, kit0, drum_page);
        inv_screen();
        qa_trace = 1;
        knob(EN_K1, 1);
        frames(5);
        printf("  KNOB1+: filtro %d kit %u\n", song.g[G_FILT], (uint32_t)TDRUM->p[P_E0]);
        if ((uint32_t)TDRUM->p[P_E0] != kit0)
            viol("F_STAGE_OVER_DRUMS", "REH STAGE on screen after SHOW: KNOB 1 changed the drum KIT (%u -> %u), not FILTER",
                 kit0, (uint32_t)TDRUM->p[P_E0]);
        tap(B_EDIT);
        frames(5);
        tap(B_OCTUP);
        frames(5);
        qa_trace = 0;
        report_viol(stdout);
    }
    JOIN();
    return 0;
}

/* ------------------------------------------------------------------ fuzz */
typedef struct { uint8_t k, a; int8_t d; uint16_t w; } qa_act_t;
#define MAXA 4000
static qa_act_t acts[MAXA];
static uint32_t na_, fuzz_show;
static uint32_t rs;
static uint32_t rnd(uint32_t n) { rs = rs * 1664525u + 1013904223u; return (rs >> 8) % (n ? n : 1u); }
enum { A_TAP, A_DOWN, A_UP, A_KNOB, A_KDOWN, A_KUP, A_PED, A_PEDDN, A_PEDUP, A_PC, A_RB, A_RCC, A_WAIT, A_HOME3, A_ALLUP,
       A_STAGE, A_PLAY, A_SMKPED, A_TRS };
static void gen(uint32_t seed, uint32_t n, int show)
{
    static const uint8_t PEDS[] = {20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 85};
    static const uint8_t RCC[] = {116, 117, 118, 119, 86, 87, 88, 3, 9, 14, 15};
    uint32_t i;
    rs = seed * 2654435761u + 12345u;
    na_ = n;
    for (i = 0; i < n; i++) {
        qa_act_t *a = &acts[i];
        uint32_t r = rnd(100);
        memset(a, 0, sizeof *a);
        a->w = (uint16_t)rnd(300);
        if (r < 22) {
            a->k = A_TAP, a->a = (uint8_t)rnd(NB);
            if (!show && a->a == B_GLO)
                a->a = B_HOME;                            /* (REH: no GLO, the unit's settings: other QA's) */
        } else if (r < 30) {
            a->k = rnd(2) ? A_DOWN : A_UP, a->a = (uint8_t)rnd(NB);
            if (!show && a->a == B_GLO)
                a->a = B_FX;
        } else if (r < 46) {
            static const uint8_t RO[] = {EN_SELECT, EN_ALGO, EN_PRESET, EN_K1, EN_K2, EN_K3, EN_K4};
            a->k = A_KNOB, a->a = RO[rnd(7)], a->d = (int8_t)(rnd(2) ? 1 + (int)rnd(3) : -1 - (int)rnd(3));
        } else if (r < 54) {
            a->k = rnd(2) ? A_KDOWN : A_KUP, a->a = (uint8_t)rnd(25);
        } else if (r < 66) {
            a->k = A_PED, a->a = PEDS[rnd(sizeof PEDS)], a->d = (int8_t)rnd(4);
        } else if (r < 69) {
            a->k = rnd(2) ? A_PEDDN : A_PEDUP, a->a = rnd(2) ? 30 : 85;
        } else if (r < 71) {
            a->k = A_PC, a->a = (uint8_t)rnd(6);
        } else if (r < 78) {
            a->k = A_RB, a->a = (uint8_t)rnd(14), a->d = (int8_t)(rnd(2) ? 127 : 0);
            if (!show && a->a == 5)
                a->a = 4;
        } else if (r < 82) {
            a->k = A_RCC, a->a = RCC[rnd(sizeof RCC)], a->d = (int8_t)rnd(128);
        } else if (r < 88) {
            a->k = A_WAIT, a->w = (uint16_t)(200 + rnd(3000));
        } else if (r < 89) {
            a->k = A_HOME3;
        } else if (r < 91) {
            a->k = A_ALLUP;
        } else if (r < 95) {
            a->k = A_STAGE;
        } else if (r < 98) {
            a->k = A_PLAY;
        } else if (r < 99) {
            a->k = BOARD_SMK37 ? A_SMKPED : A_TRS, a->a = (uint8_t)rnd(256), a->w = (uint16_t)(rnd(2) ? 150 : 1300);
        } else {
            a->k = A_TRS, a->a = (uint8_t)rnd(256);
        }
    }
}
static void act_do(const qa_act_t *a)
{
    switch (a->k) {
    case A_TAP: tap(a->a); break;
    case A_DOWN: phys |= BIT(a->a); frames(2); break;
    case A_UP: phys &= ~BIT(a->a); frames(2); break;
    case A_KNOB: knob(a->a, a->d); break;
    case A_KDOWN: kdown(a->a); break;
    case A_KUP: kup(a->a); break;
    case A_PED:
        if (a->a == 25)
            ped(25, (uint32_t)a->d), ped(25, 0);
        else
            ped(a->a, 127), ped(a->a, 0);
        break;
    case A_PEDDN: ped(a->a, 127); break;
    case A_PEDUP: ped(a->a, 0); break;
    case A_PC: pc(a->a); break;
    case A_RB: rbtn(a->a, (uint8_t)a->d); break;
    case A_RCC: usbmidi(0xB0u, a->a, (uint8_t)a->d); frames(2); break;
    case A_WAIT: wait_ms(a->w); break;
    case A_HOME3: phys &= ~BIT(B_HOME); hold(B_HOME, 3300); break;
    case A_ALLUP: all_up(); break;
    case A_STAGE: {                                      /* back to the stage (REH: HOME taps; SHOW: as it is) */
        uint32_t i;
        if (!lnp_show) {
            phys = 0, frames(2);
            for (i = 0; i < 6u && (!lnp_stage || ui.menu || lnp_ask); i++)
                tap(B_HOME);
        }
        if (fuzz_show && !lnp_show && lnp_stage)
            enter_show();
        break;
    }
    case A_PLAY: tap(B_PLAY); wait_ms(a->w * 4u); break;
    case A_SMKPED: smk_pedal(a->w); break;
    case A_TRS:                                          /* (the FM-1's TRS parser: a byte, any) */
#if !BOARD_SMK37
        um_byte(a->a);
#endif
        frames(1);
        break;
    }
    if (a->k != A_WAIT && a->k != A_PLAY && a->w)
        wait_ms(a->w / 4u);
}
/* run the actions in idx[0..n); report the first step a given id (or any id not KNOWN, want == 0) shows */
static const char *fz_want;
static int32_t fz_hit;
static uint32_t fz_step;
static char fz_hit_id[28], fz_hit_msg[200];
static int fz_hook(const char *id, const char *msg)
{
    if (fz_hit >= 0)
        return 0;
    if (fz_want ? !strcmp(id, fz_want) : !qa_known(id)) {
        fz_hit = (int32_t)fz_step;
        snprintf(fz_hit_id, sizeof fz_hit_id, "%s", id);
        snprintf(fz_hit_msg, sizeof fz_hit_msg, "%s", msg);
    }
    return 0;
}
static void fz_check(void)
{
    if (lnp_stage && !ui.menu)
        inv_screen();
}
/* a child: runs idx, writes "HIT step id msg" / "ID id" lines (every id seen) to fd; 0 */
static void fz_child(const uint32_t *idx, uint32_t n, int fd, const char *want)
{
    uint32_t i;
    char line[400];
    vhook = fz_hook;
    fz_want = want, fz_hit = -1;
    for (i = 0; i < n && fz_hit < 0; i++) {
        fz_step = i;
        snprintf(vctx, sizeof vctx, "paso %u", i);
        act_do(&acts[idx[i]]);
        fz_check();
        if (!(i % 25u) && !song.playing && !keys && !lnp_latch && !phys && !fm1_remote_btn && !ci_on) {
            if (gate_voices()) {                       /* (a quiet moment: nothing may hold its gate after 3 s) */
                wait_ms(3000);
                if (gate_voices() && !song.playing && !lnp_latch && !keys && !fm1_remote_btn && !phys && !ahold_tgl())
                    viol("D_HUNG", "%u voice(s) held, nothing pressed, stopped, no LATCH", gate_voices());
            }
        }
    }
    if (fz_hit < 0 && n) {                               /* the end: everything let go */
        fz_step = n;
        inv_notes("fin");
    }
    for (i = 0; i < nvid; i++) {
        int k = snprintf(line, sizeof line, "ID %s %u %s\n", vtab[i].id, vtab[i].n, vtab[i].first);
        if (write(fd, line, (size_t)k) < 0)
            break;
    }
    if (fz_hit >= 0) {
        int k = snprintf(line, sizeof line, "HIT %d %s %s\n", fz_hit, fz_hit_id, fz_hit_msg);
        if (write(fd, line, (size_t)k) < 0)
            return;
    }
}
typedef struct { int32_t hit; char id[28]; char msg[200]; int crashed; } fz_res_t;
static FILE *fz_ids;                                     /* every id seen, for the summary */
static void fz_run(const uint32_t *idx, uint32_t n, const char *want, fz_res_t *r, int log_ids)
{
    int pf[2];
    pid_t p;
    char buf[600];
    memset(r, 0, sizeof *r);
    r->hit = -1;
    if (pipe(pf))
        return;
    p = fork();
    if (p == 0) {
        close(pf[0]);
        fz_child(idx, n, pf[1], want);
        _exit(0);
    }
    close(pf[1]);
    {
        FILE *in = fdopen(pf[0], "r");
        while (fgets(buf, sizeof buf, in)) {
            buf[strcspn(buf, "\n")] = 0;
            if (!strncmp(buf, "HIT ", 4)) {
                char *e;
                r->hit = (int32_t)strtol(buf + 4, &e, 10);
                sscanf(e, " %27s", r->id);
                snprintf(r->msg, sizeof r->msg, "%s", e + 1 + strlen(r->id) + 1);
            } else if (!strncmp(buf, "ID ", 3) && log_ids && fz_ids) {
                fprintf(fz_ids, "%s\n", buf + 3);
            }
        }
        fclose(in);
    }
    {
        int st = 0;
        waitpid(p, &st, 0);
        if (!WIFEXITED(st) || WEXITSTATUS(st)) {
            r->crashed = 1;
            if (r->hit < 0 && (!want || !strcmp(want, "X_CRASH"))) {
                r->hit = (int32_t)n;
                snprintf(r->id, sizeof r->id, "X_CRASH");
                snprintf(r->msg, sizeof r->msg, "the run died (status %d)", st);
            }
        }
    }
}
static uint32_t mini[MAXA];
static uint32_t ddmin(uint32_t *idx, uint32_t n, const char *id)   /* the shortest subsequence still showing id */
{
    uint32_t gran = 2, tries = 0;
    static uint32_t cand[MAXA];
    fz_res_t r;
    while (n >= 2 && tries < 400) {
        uint32_t chunk = (n + gran - 1) / gran, i, j, k, reduced = 0;
        for (i = 0; i < gran && !reduced; i++) {
            for (j = k = 0; j < n; j++)
                if (j / chunk != i)
                    cand[k++] = idx[j];
            if (!k)
                continue;
            tries++;
            fz_run(cand, k, id, &r, 0);
            if (r.hit >= 0) {
                memcpy(idx, cand, (size_t)((uint32_t)r.hit + 1u < k ? (uint32_t)r.hit + 1u : k) * sizeof *idx);
                n = (uint32_t)r.hit + 1u < k ? (uint32_t)r.hit + 1u : k;
                gran = gran > 2 ? gran - 1 : 2;
                reduced = 1;
            }
        }
        if (!reduced) {
            if (gran >= n)
                break;
            gran = gran * 2 < n ? gran * 2 : n;
        }
    }
    return n;
}
static void act_name(const qa_act_t *a, char *b, size_t n)
{
    static const char *const AK[] = {"toca", "aprieta", "suelta", "perilla", "tecla abajo", "tecla arriba", "pedal",
                                     "pedal abajo", "pedal arriba", "PC", "remoto", "remoto CC", "espera", "HOME 3.3s",
                                     "suelta todo", "vuelve a STAGE", "PLAY", "pedal SMK", "byte TRS"};
    static const char *const EN[] = {"SELECT", "ALGO", "PRESETS", "KNOB1", "KNOB2", "KNOB3", "KNOB4"};
    switch (a->k) {
    case A_TAP: case A_DOWN: case A_UP: snprintf(b, n, "%s %s", AK[a->k], B_NAME[a->a]); break;
    case A_KNOB: snprintf(b, n, "%s %s %+d", AK[a->k], EN[a->a], a->d); break;
    case A_KDOWN: case A_KUP: snprintf(b, n, "%s %u", AK[a->k], a->a); break;
    case A_PED: case A_PEDDN: case A_PEDUP: snprintf(b, n, "%s CC%u", AK[a->k], a->a); break;
    case A_PC: snprintf(b, n, "PC %u", a->a); break;
    case A_RB: snprintf(b, n, "remoto %s %s", B_NAME[a->a], a->d ? "abajo" : "arriba"); break;
    case A_RCC: snprintf(b, n, "remoto CC%u=%d", a->a, a->d); break;
    case A_WAIT: snprintf(b, n, "espera %u ms", a->w); break;
    case A_SMKPED: snprintf(b, n, "pedal SMK %u ms", a->w); break;
    case A_TRS: snprintf(b, n, "byte TRS 0x%02X", a->a); break;
    default: snprintf(b, n, "%s", AK[a->k]); break;
    }
}
/* where the reports go: $QA_SHOW_DIR (run_show.sh exports it), default /tmp/qa-show */
static const char *qa_dir(void)
{
    const char *d = getenv("QA_SHOW_DIR");
    return d && *d ? d : "/tmp/qa-show";
}
static int fuzz(int show, uint32_t s0, uint32_t s1, uint32_t n)
{
    uint32_t s, i, bad = 0, nnew = 0;
    static uint32_t idx[MAXA];
    static char seen[64][28];
    uint32_t nseen = 0;
    char fn[512];
    fuzz_show = (uint32_t)show;
    if (n > MAXA)
        n = MAXA;
    snprintf(fn, sizeof fn, "%s/fuzz_ids_%s_%s_%u.txt", qa_dir(), BOARD_SMK37 ? "smk" : "fm1", show ? "show" : "reh", s0);
    fz_ids = fopen(fn, "w");
    if (show)
        enter_show();
    for (s = s0; s < s1; s++) {
        fz_res_t r;
        gen(s, n, show);
        for (i = 0; i < n; i++)
            idx[i] = i;
        fz_run(idx, n, 0, &r, 1);
        if (r.hit < 0)
            continue;
        for (i = 0; i < nseen && strcmp(seen[i], r.id); i++)
            ;
        if (i < nseen) {
            printf("fuzz %s semilla %u: %s otra vez (paso %d)\n", show ? "SHOW" : "REH", s, r.id, r.hit);
            bad++;
            continue;
        }
        if (nseen < 64)
            snprintf(seen[nseen++], 28, "%s", r.id);
        nnew++;
        bad++;
        printf("fuzz %s semilla %u: NUEVA %s en el paso %d: %s\n", show ? "SHOW" : "REH", s, r.id, r.hit, r.msg);
        {
            uint32_t m = (uint32_t)r.hit + 1u, k;
            char an[64];
            for (i = 0; i < m; i++)
                mini[i] = i;
            m = ddmin(mini, m, r.id);
            printf("  minima (%u acciones, desde %s):", m, show ? "SHOW parado, set 3" : "REH STAGE parado, set 3");
            for (k = 0; k < m; k++) {
                act_name(&acts[mini[k]], an, sizeof an);
                printf("%s %s", k ? "," : "", an);
            }
            printf("\n  (replay %s %u %u ", show ? "show" : "reh", s, n);
            for (k = 0; k < m; k++)
                printf("%s%u", k ? "," : "", mini[k]);
            printf(")\n");
        }
        fflush(stdout);
    }
    if (fz_ids)
        fclose(fz_ids);
    printf("fuzz %s %s semillas %u..%u x %u acciones: %u semillas con violaciones fuera de la lista, %u nuevas\n", BRD,
           show ? "SHOW" : "REH", s0, s1 - 1u, n, bad, nnew);
    return bad != 0;
}

int main(int argc, char **argv)
{
    const char *mode = argc > 1 ? argv[1] : "matrix";
    setvbuf(stdout, 0, _IOLBF, 0);
    setup();
    if (!strcmp(mode, "matrix")) {
        uint32_t v, i, bad = 0, v0 = argc > 2 ? (uint32_t)atoi(argv[2]) : 0u, v1 = argc > 3 ? (uint32_t)atoi(argv[3]) : 5u;
        char mfn[512];
        snprintf(mfn, sizeof mfn, "%s/matrix.tsv", qa_dir());
        mout = fopen(argc > 4 ? argv[4] : mfn, "w");
        if (mout)
            fprintf(mout, "set\testado\tcontrol\tefecto\tmensaje\tflash\n");
        for (v = v0; v < v1 && v < 5u; v++) {
            run_cells(v, 0);
            fflush(mout);
        }
        if (mout)
            fclose(mout);
        report_viol(stdout);
        for (i = 0; i < nvid; i++)
            bad += !qa_known(vtab[i].id);
        printf("show_test %s matrix sets %u..%u: %u estados x %u controles; %u violaciones distintas, %u fuera de la lista\n",
               BRD, v0, v1 - 1u, (unsigned)NST, (unsigned)NCT, nvid, bad);
        return bad != 0;
    }
    if (!strcmp(mode, "directed"))
        return directed();
    if (!strcmp(mode, "replay") && argc > 5) {         /* replay show|reh SEED N i,j,k: the actions, verbose */
        uint32_t idx[MAXA], n = 0, i;
        char *q = argv[5], an[64];
        fuzz_show = !strcmp(argv[2], "show");
        gen((uint32_t)atoi(argv[3]), (uint32_t)atoi(argv[4]), (int)fuzz_show);
        while (*q && n < MAXA) {
            idx[n++] = (uint32_t)strtoul(q, &q, 10);
            if (*q == ',')
                q++;
        }
        if (fuzz_show)
            enter_show();
        qa_trace = getenv("QA_TRACE") != 0;
        for (i = 0; i < n; i++) {
            qa_pic_t a, b;
            char d[300];
            pic(&a);
            act_do(&acts[idx[i]]);
            pic(&b);
            pic_diff(&a, &b, d, sizeof d);
            act_name(&acts[idx[i]], an, sizeof an);
            snprintf(vctx, sizeof vctx, "replay paso %u (%s)", i, an);
            printf("  %u %s (w %u): %s  msg '%s'\n", idx[i], an, acts[idx[i]].w, d, ui.msg_t ? ui.msg : "");
            fz_check();
        }
        snap();
        printf("  textos: ");
        tx_dump(stdout);
        printf("\n");
        report_viol(stdout);
        return 0;
    }
    if (!strcmp(mode, "fuzz") && argc > 5)
        return fuzz(!strcmp(argv[2], "show"), (uint32_t)atoi(argv[3]), (uint32_t)atoi(argv[4]), (uint32_t)atoi(argv[5]));
    printf("usage: show_test matrix [v0 v1 [file]] | directed | fuzz show|reh S0 S1 N\n");
    return 2;
}
