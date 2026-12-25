/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF 2.0: stand-ins for the SMK-37's HAL and the rest of the firmware around lnp_ctl.c (the SMK as a MIDI
 * controller): what lnp_ctl.c reads (fm1_in, panel, the pads' queue, the wheels) and what it calls (lnp_ui_midi,
 * midi_out_note, padled_set, draw_text_box), its MIDI out kept as bytes in out[]. Used by tests/lnp_ctl_test.c (alone)
 * and tests/lnp_ctl_peer.c (the controller end of tests/lnp_ctl_e2e_test.c). */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define UI_SMALL
#define LNP_ELITE 0
#define SMK_NPAD 16u
#define SMK_NLED 19u
#define FM1_NKEY 37u
#define FM1_NBTN 18u
#define FM1_NENC 8u
#define SMK_KEY_F3 5u
#define SMK_EXT_DAW 0x60u
enum { SMK_BTN_KNOB_BANK = 0, SMK_BTN_FADER_BANK = 1, SMK_BTN_LEFT = 2, SMK_BTN_RIGHT = 3 };
enum { FM1_BTN_OCT_DOWN = 4, FM1_BTN_OCT_UP = 5 };
enum { B_FX, B_SCL, B_ENV, B_LFO, B_EDIT, B_GLO, B_HOME, B_SAVE, B_ARP, B_SEQ, B_PLAY, B_REC, B_OCTDN, B_OCTUP, NB };
#define LNP_PP_DEG(p) ((p) >= 8u ? (p) - 8u : (p) + 8u)
#define LNP_SMK_PED_TH 300u
#define LNP_SMK_PED_DEB 25u
#define C_BLACK 0
#define C_GRAY 1
#define C_WHITE 2
#define C_HI 3
#define C_AMB 4
#define UI_TICK_MS 16u
#define RGB(r, g, b) ((uint16_t)(((r) & 0xF8u) << 8 | ((g) & 0xFCu) << 3 | (b) >> 3))

static struct {
    uint32_t notes, buttons;
    uint8_t key_vel[FM1_NKEY], fader[4];
    uint16_t pedal;
} fm1_in;
static struct { uint8_t btn[NB], enc[7]; int8_t dir[7]; } panel;
static struct { int force; uint8_t msg_t; char msg[24]; } ui;
typedef struct { int h; } felucca_font_t;
static const felucca_font_t FONT_S = {16}, FONT_L = {32};
static uint32_t fm1_ms = 10000, kb_prev, lnp_fsig;
static volatile uint8_t smk_pad_daw, smk_master_hold, smk_glow, smk_mid, lights_lvl, lnp_smk_stage, lnp_gd_eat;
static volatile uint16_t smk_pad_pick, smk_pick_hits, lnp_smk_held, lnp_pad_pick;
static uint8_t smk_master_enc = 0, bend_up = 2, bend_dn = 2, lnp_pp_v[SMK_NPAD], fm1_led[SMK_NLED];
static struct { uint8_t config; uint32_t resets; } usb = {1, 0};   /* (2.5: the cable, lnp_ctl_poll) */
static int8_t smk_master_dir = 1;
static int32_t perf_bend, perf_modw, enc_steps[FM1_NENC];
static uint32_t pad_rgb[SMK_NPAD];
static char screen[8][32];
static int touched, said;

static volatile uint8_t lnp_ctl, lnp_ctl_want;
static uint8_t lnp_ctl_abs;                                  /* (2.4: BUTTON MAP > KNOBS ABS) */
static volatile int8_t lnp_ctl_oct;

static int32_t clamp(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }
static void str_cpy(char *d, const char *s, unsigned max) { snprintf(d, max, "%s", s); }
static uint32_t str_len(const char *s) { return (uint32_t)strlen(s); }
static void fmt_int(char *b, int32_t v) { sprintf(b, "%d", (int)v); }
static void (*irq_hook)(void);                         /* (Auditor L-4: what the audio side does just before the UI masks it) */
static int irq_depth;
static void fm1_irq_off(void)
{
    void (*h)(void) = irq_hook;
    irq_hook = 0;
    if (h)
        h();
    irq_depth++;
}
static void fm1_irq_on(void) { irq_depth--; }
static int dot;                                          /* (2.5, UX S2) the title's red dot: not saved here */
static uint16_t mark[240];                              /* (2.5) the row over the bank's name (y 64): NOT SAVED's mark */
static void lcd_fill(int x, int y, int w, int h, int c)
{
    int i;
    if (x == 229 && y == 9)
        dot = c == RGB(255, 60, 60);
    for (i = x; y <= 64 && 64 < y + h && i < x + w && i < 240; i++)
        mark[i] = (uint16_t)c;
}
static int mark_x(void)                                  /* its x, -1 none */
{
    int i;
    for (i = 0; i < 240 && mark[i] != RGB(255, 60, 60); i++)
        ;
    return i < 240 ? i : -1;
}
static int32_t text_w(const felucca_font_t *f, const char *s) { return (int32_t)strlen(s) * f->h / 2; }
static void lnp_set_touch(void) { touched++; }
static void ui_message(const char *s) { str_cpy(ui.msg, s, sizeof ui.msg), ui.msg_t = 60, said++; }
static const char *lnp_bname(uint32_t b) { return b == B_HOME ? "PATCH" : "PARA"; }
static void lnp_smk_ppoll(void) {}
static void padled_set(uint32_t p, uint8_t r, uint8_t g, uint8_t b) { pad_rgb[p] = (uint32_t)r << 16 | (uint32_t)g << 8 | b; }
static void draw_text_box(uint32_t x, uint32_t y, uint32_t w, const felucca_font_t *f, const char *s, uint16_t c, int a)
{
    (void)x, (void)w, (void)f, (void)c, (void)a;
    if (y / 30u < 8u)
        str_cpy(screen[y / 30u], s, sizeof screen[0]);
}
static int32_t fm1_enc_take(uint32_t e) { int32_t s = enc_steps[e]; enc_steps[e] = 0; return s; }

/* what went out: the audio side's (midi_out_note) and the UI's (lnp_ui_midi), as MIDI bytes */
static uint8_t out[4096];
static uint32_t nout;
static void put3(uint32_t a, uint32_t b, uint32_t c, uint32_t n) { out[nout++] = (uint8_t)a; if (n > 1) out[nout++] = (uint8_t)b; if (n > 2) out[nout++] = (uint8_t)c; }
static void midi_out_note(uint32_t ch, uint32_t note, uint32_t vel) { put3((vel ? 0x90u : 0x80u) | ch, note, vel, 3); }
static void lnp_ui_midi(uint32_t pkt)
{
    uint32_t cin = pkt & 15u, n = cin == 4u || cin == 7u ? 3u : cin == 6u ? 2u : cin == 5u ? 1u : cin == 12u || cin == 13u ? 2u : 3u;
    put3(pkt >> 8 & 255u, pkt >> 16 & 255u, pkt >> 24 & 255u, n);
}
static int32_t extq[64];
static uint32_t extw, extr;
static int32_t smk_extkey_take(void) { return extr < extw ? extq[extr++] : -1; }
static int lnp_ctlh_frame(const uint8_t *p, uint32_t n) { (void)p; (void)n; return 1; }   /* (SYNTH: the receiver's, lnp_ctlh_test) */

/* (Auditor M2: going into CONTROL ends what sounds here: the voices, the transport, LATCH) */
#define NTRK 4u
typedef struct { int sounding; } track_t;
static track_t trk[NTRK];
static struct { uint8_t playing; } song;
static volatile uint8_t transport_req, ci_on, lnp_show;   /* (2.4: SysEx 09 only stopped, Auditor M-2) */
static uint32_t ui_input_ms;                            /* (2.4: playing the controller is input, Auditor M-1/M-3) */
static int latch_offs;
static void trk_all_off(track_t *t) { t->sounding = 0; }
static void lnp_latch_off(void) { latch_offs++; }
static uint32_t wheels_only;
static uint32_t wheels_ms;                             /* (how long its screens take) */
static void lnp_wheels_only(void) { wheels_only++, fm1_ms += wheels_ms; }   /* (2.4: SysEx 09) */
static int kit_edited;
static int lnp_dirty(void) { return kit_edited; }
static int lnp_kit_dirty(void) { return kit_edited; }  /* (2.5: a kit edited, lnp_kit.c) */
static int lnp_any_snd_edited(void) { return 0; }   /* (2.3.1: CONTROL entered over an edit says so; lnp_231s) */
static int lnp_unsaved_said(void) { return 0; }
#include "lnp_ctl.c"
