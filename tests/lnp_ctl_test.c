/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF 2.0: the SMK-37 as a MIDI controller (firmware/src/lnp_ctl.c) alone, on stand-ins for the SMK's HAL and the
 * rest of the firmware: what each control sends (vibe/contrato-smk-controlador-core-es.txt), the receiver's SysEx taken
 * (lights, text, state), NO HOST, HELLO every 2 s, HOME + SAVE held 2 s back to SYNTH.
 *   cc -O2 -Wall -Ifirmware/src -o lnp_ctl_test tests/lnp_ctl_test.c && ./lnp_ctl_test */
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

static struct {
    uint32_t notes, buttons;
    uint8_t key_vel[FM1_NKEY], fader[4];
    uint16_t pedal;
} fm1_in;
static struct { uint8_t btn[NB], enc[7]; int8_t dir[7]; } panel;
static struct { int force; } ui;
typedef struct { int h; } felucca_font_t;
static const felucca_font_t FONT_S = {16}, FONT_L = {32};
static uint32_t fm1_ms = 1000, kb_prev, lnp_fsig;
static volatile uint8_t smk_pad_daw, smk_master_hold, smk_glow, smk_mid, lights_lvl, lnp_smk_stage, lnp_gd_eat;
static volatile uint16_t smk_pad_pick, smk_pick_hits, lnp_smk_held, lnp_pad_pick;
static uint8_t smk_master_enc = 0, bend_up = 2, bend_dn = 2, lnp_pp_v[SMK_NPAD], fm1_led[SMK_NLED];
static int8_t smk_master_dir = 1;
static int32_t perf_bend, perf_modw, enc_steps[FM1_NENC];
static uint32_t pad_rgb[SMK_NPAD];
static char screen[8][32];
static int touched, said;

static volatile uint8_t lnp_ctl, lnp_ctl_want;
static volatile int8_t lnp_ctl_oct;

static int32_t clamp(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }
static void str_cpy(char *d, const char *s, unsigned max) { snprintf(d, max, "%s", s); }
static uint32_t str_len(const char *s) { return (uint32_t)strlen(s); }
static void fmt_int(char *b, int32_t v) { sprintf(b, "%d", (int)v); }
static void fm1_irq_off(void) {}
static void fm1_irq_on(void) {}
static void lcd_fill(int x, int y, int w, int h, int c) { (void)x, (void)y, (void)w, (void)h, (void)c; }
static void lnp_set_touch(void) { touched++; }
static void ui_message(const char *s) { (void)s, said++; }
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

#include "lnp_ctl.c"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static int sent(const uint8_t *m, uint32_t n)                 /* m went out since the last clear */
{
    uint32_t i;
    for (i = 0; i + n <= nout; i++)
        if (!memcmp(out + i, m, n))
            return 1;
    return 0;
}
#define SENT(...) sent((const uint8_t[]){__VA_ARGS__}, sizeof((const uint8_t[]){__VA_ARGS__}))
static void frame(const uint8_t *f, uint32_t n) { CHECK(lnp_ctl_frame(f, n) == 1, "frame not taken"); }

int main(void)
{
    uint32_t i;
    for (i = 0; i < NB; i++)
        panel.btn[i] = (uint8_t)(i + 6u);                  /* (FX on button 6 ... REC on 17, as a map) */
    panel.btn[B_OCTDN] = FM1_BTN_OCT_DOWN, panel.btn[B_OCTUP] = FM1_BTN_OCT_UP;
    for (i = 0; i < 7u; i++)
        panel.enc[i] = (uint8_t)(i + 1u), panel.dir[i] = 1;
    panel.enc[0] = 2, panel.enc[2] = 1;                    /* (the SMK's: K2 LEVELS = PRESETS' role, K3 PAGES) */

    /* SYNTH: nothing taken, but our SysEx is still ours */
    CHECK(lnp_ctl_keys() == 0, "keys taken in SYNTH");
    CHECK(lnp_ctl_frame((const uint8_t[]){0x7D, 0x4C, 0x50, 7, 1}, 5) == 1, "ours in SYNTH");
    CHECK(lnp_ctl_frame((const uint8_t[]){0x7D, 0x46, 0x4C, 1}, 4) == 0, "the editor's taken");

    lnp_ctl_set(1);
    CHECK(lnp_ctl && smk_pad_daw && smk_master_hold, "CONTROL on");
    CHECK(SENT(0xF0, 0x7D, 0x4C, 0x50, 0x07, 0x01, 0x01, 0xF7), "HELLO at once");
    nout = 0;

    /* the keys: F3 (key 0 of the 27) = 53, velocity as read; the octave moves the next ones, not the held one */
    fm1_in.key_vel[SMK_KEY_F3] = 90, fm1_in.notes = 1;
    lnp_ctl_keys();
    CHECK(SENT(0x90, 53, 90), "F3 on");
    fm1_in.buttons = 1u << FM1_BTN_OCT_UP;
    lnp_ctl_input();
    CHECK(lnp_ctl_oct == 1 && SENT(0xBF, 102 + B_OCTUP, 127), "OCT+ here and out");
    fm1_in.buttons = 0, lnp_ctl_input();
    fm1_in.notes = 0, lnp_ctl_keys();
    CHECK(SENT(0x80, 53, 0), "F3 off as it went on");
    fm1_in.key_vel[SMK_KEY_F3 + 2u] = 64, fm1_in.notes = 4, lnp_ctl_keys();
    CHECK(SENT(0x90, 67, 64), "G3 an octave up");
    fm1_in.notes = 0, lnp_ctl_keys();
    lnp_ctl_oct = 0;
    /* an outer key (C3 = keybed 0) and the pads: hardware pad 8 = bottom left = 36, pad 7 = top right = 51 */
    extq[extw++] = 0 << 8 | 70;
    extq[extw++] = (int32_t)(SMK_EXT_DAW + 8u) << 8 | 100;
    extq[extw++] = (int32_t)(SMK_EXT_DAW + 7u) << 8 | 127;
    lnp_ctl_keys();
    CHECK(SENT(0x90, 48, 70), "C3 on");
    CHECK(SENT(0x9F, 36, 100), "pad 1 (bottom left) = 36 on channel 16");
    CHECK(SENT(0x9F, 51, 127), "pad 16 (top right) = 51");
    CHECK(lnp_ctl_pdn == (1u << 8 | 1u << 7), "pads down");
    /* their pressure: a change of 2 or more, 10 ms apart */
    nout = 0, lnp_pp_v[8] = 40, fm1_ms += 20, lnp_ctl_poll();
    CHECK(SENT(0xAF, 36, 40), "pressure");
    nout = 0, lnp_pp_v[8] = 60, fm1_ms += 2, lnp_ctl_poll();
    CHECK(!SENT(0xAF, 36, 60), "within 10 ms: not yet");
    fm1_ms += 10, lnp_ctl_poll();
    CHECK(SENT(0xAF, 36, 60), "then");
    nout = 0, lnp_pp_v[8] = 61, fm1_ms += 20, lnp_ctl_poll();
    CHECK(!SENT(0xAF, 36, 61), "a change of 1: not sent");
    extq[extw++] = (int32_t)(SMK_EXT_DAW + 8u) << 8 | 0;
    lnp_ctl_keys();
    CHECK(SENT(0x8F, 36, 0), "pad 1 off");
    nout = 0, fm1_ms += 20, lnp_ctl_poll();
    CHECK(SENT(0xAF, 36, 0), "its pressure back to 0");

    /* the knobs: K1 = CC 89, by role the remote's (the PRESETS role, K2: LEVELS 87; SELECT, K3: PAGES 86), rel 2C */
    nout = 0;
    enc_steps[0] = 3, enc_steps[1] = -2, enc_steps[2] = 1, enc_steps[4] = 100;
    lnp_ctl_input();
    CHECK(SENT(0xBF, 89, 3), "K1 +3");
    CHECK(SENT(0xBF, 87, 126), "K2 -2 (LEVELS)");
    CHECK(SENT(0xBF, 86, 1), "K3 +1 (PAGES)");
    CHECK(SENT(0xBF, 116, 63), "KNOB 1, held at 63");
    /* the buttons by BUTTON MAP: HOME = CC 108; < = 90; KNOB BANK + FADER BANK = 92; FADER BANK alone: bank B */
    nout = 0;
    fm1_in.buttons = 1u << panel.btn[B_HOME], lnp_ctl_input();
    CHECK(SENT(0xBF, 102 + B_HOME, 127), "HOME down");
    fm1_in.buttons = 0, lnp_ctl_input();
    CHECK(SENT(0xBF, 102 + B_HOME, 0), "HOME up");
    fm1_in.buttons = 1u << SMK_BTN_LEFT, lnp_ctl_input();
    CHECK(SENT(0xBF, 90, 127), "< down");
    fm1_in.buttons = 1u << SMK_BTN_KNOB_BANK, lnp_ctl_input();
    fm1_in.buttons |= 1u << SMK_BTN_FADER_BANK, lnp_ctl_input();
    CHECK(SENT(0xBF, 92, 127) && SENT(0xBF, 92, 0), "the pads' mode");
    fm1_in.buttons = 0, lnp_ctl_input();
    CHECK(lnp_ctl_bank == 0, "no bank change after the combo");
    fm1_in.buttons = 1u << SMK_BTN_FADER_BANK, lnp_ctl_input();
    fm1_in.buttons = 0, lnp_ctl_input();
    CHECK(lnp_ctl_bank == 1, "FADER BANK alone: B");
    nout = 0, fm1_in.fader[2] = 77, lnp_ctl_poll();
    CHECK(SENT(0xBF, 47, 77), "fader 3, bank B = CC 47");
    /* the wheels */
    nout = 0, perf_bend = 2 * 4096, perf_modw = 50, fm1_ms += 10, lnp_ctl_poll();
    CHECK(SENT(0xE0, 0x7F, 0x7F) && SENT(0xB0, 1, 50), "bend full up, mod");
    /* the pedal: settled, then down past the threshold */
    fm1_in.pedal = 100, lnp_ctl_poll(), fm1_ms += 30, lnp_ctl_poll();
    nout = 0, fm1_in.pedal = 900, lnp_ctl_poll(), fm1_ms += 30, lnp_ctl_poll();
    CHECK(SENT(0xBF, 23, 127), "pedal = PART+");

    /* no receiver: NO HOST, the pads dim; then its frames */
    ui.force = 1, lnp_ctl_draw();
    CHECK(!strcmp(screen[2], "NO HOST"), "NO HOST shown (%s)", screen[2]);
    lnp_ctl_leds();
    CHECK(pad_rgb[8] != 0 && fm1_led[12] == 0, "dim pads, lights off");
    frame((const uint8_t[]){0x7D, 0x4C, 0x50, 1, 0, 127, 0, 0}, 8);
    frame((const uint8_t[]){0x7D, 0x4C, 0x50, 3, B_HOME, 3}, 6);   /* (HOME is button 12 in the test's map) */
    frame((const uint8_t[]){0x7D, 0x4C, 0x50, 3, B_SAVE, 4}, 6);
    frame((const uint8_t[]){0x7D, 0x4C, 0x50, 5, 0, 'S', 'O', 'N', 'G', ' ', '1'}, 11);
    frame((const uint8_t[]){0x7D, 0x4C, 0x50, 6, 0, 120, 1, 0, 0, 1 | 4, 0, 0}, 12);
    lnp_ctl_leds();
    CHECK(pad_rgb[8] == 0xFE0000u, "pad 1 red (%06x)", pad_rgb[8]);
    CHECK(fm1_led[12] == 1 && fm1_led[13] <= 1, "HOME lit, SAVE blinking, by BUTTON MAP");
    ui.force = 1, lnp_ctl_draw();
    CHECK(!strcmp(screen[2], "SONG 1"), "the song (%s)", screen[2]);
    CHECK(!strcmp(screen[5], "120 BPM  SHOW"), "BPM, SHOW (%s)", screen[5]);
    CHECK(!strcmp(screen[6], "PLAY PCH "), "flags (%s)", screen[6]);
    frame((const uint8_t[]){0x7D, 0x4C, 0x50, 5, 5, 'F', 'I', 'L', 'T', 'E', 'R', ' ', '6', '4'}, 14);
    ui.force = 1, lnp_ctl_draw();
    CHECK(!strcmp(screen[2], "FILTER 64"), "the control touched (%s)", screen[2]);
    fm1_ms += 2100, ui.force = 1, lnp_ctl_draw();
    CHECK(strcmp(screen[2], "FILTER 64") != 0, "gone after 2 s");
    fm1_ms += 5100, ui.force = 1, lnp_ctl_draw();
    CHECK(!strcmp(screen[2], "NO HOST"), "5 s quiet: NO HOST again");
    /* HELLO every 2 s; the receiver's HELLO answered at once */
    nout = 0, lnp_ctl_hello_t = fm1_ms - 2001u, lnp_ctl_poll();
    CHECK(SENT(0xF0, 0x7D, 0x4C, 0x50, 0x07), "HELLO again");
    nout = 0, frame((const uint8_t[]){0x7D, 0x4C, 0x50, 7, 1}, 5);
    CHECK(SENT(0xF0, 0x7D, 0x4C, 0x50, 0x07), "HELLO answered");
    /* bad frames: nothing broken */
    frame((const uint8_t[]){0x7D, 0x4C, 0x50, 1, 40, 1, 1, 1}, 8);
    frame((const uint8_t[]){0x7D, 0x4C, 0x50, 2, 1, 2}, 6);
    frame((const uint8_t[]){0x7D, 0x4C, 0x50, 3, 30, 1}, 6);
    frame((const uint8_t[]){0x7D, 0x4C, 0x50, 5, 9, 'X'}, 6);
    frame((const uint8_t[]){0x7D, 0x4C, 0x50, 5, 1, 'A', 1, 'B'}, 8);
    CHECK(!strcmp(lnp_ctl_txt[1], "A"), "text stops at a control byte");

    /* HOME + SAVE 2 s: SYNTH, kept */
    lnp_ctl_want = 1, touched = 0;
    fm1_in.buttons = 1u << panel.btn[B_HOME] | 1u << panel.btn[B_SAVE], lnp_ctl_input();
    fm1_ms += 1000, lnp_ctl_input();
    CHECK(lnp_ctl, "1 s: still CONTROL");
    fm1_ms += 1100, lnp_ctl_input();
    CHECK(!lnp_ctl && !lnp_ctl_want && touched && !smk_pad_daw && !smk_master_hold && lnp_gd_eat, "SYNTH after 2 s");
    CHECK(lnp_ctl_keys() == 0, "keys back to the synth");

    printf(fails ? "lnp_ctl: %d failures\n" : "lnp_ctl: ok\n", fails);
    return fails != 0;
}
