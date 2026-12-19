/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF 2.0: the SMK-37 as a MIDI controller (firmware/src/lnp_ctl.c) alone, on stand-ins for the SMK's HAL and the
 * rest of the firmware: what each control sends (vibe/contrato-smk-controlador-core-es.txt), the receiver's SysEx taken
 * (lights, text, state), NO HOST, HELLO every 2 s, HOME + SAVE held 2 s back to SYNTH.
 *   cc -O2 -Wall -Ifirmware/src -o lnp_ctl_test tests/lnp_ctl_test.c && ./lnp_ctl_test */
#include "lnp_ctl_stub.h"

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

    song.playing = 1, trk[0].sounding = trk[3].sounding = 1;
    lnp_ctl_set(1);
    CHECK(lnp_ctl && smk_pad_daw && smk_master_hold, "CONTROL on");
    CHECK(!trk[0].sounding && !trk[3].sounding && transport_req == 2u && latch_offs == 1,
          "CONTROL on: what sounded here ended, the transport stopped, LATCH off (Auditor M2)");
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
    CHECK(!strcmp(screen[6], "HOLD PATCH+PARA: SYNTH"), "NO HOST: the way out said (%s)", screen[6]);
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
    CHECK(!strcmp(screen[6], "HOLD PATCH+PARA: SYNTH"), "touched: the way out said (%s)", screen[6]);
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

    /* HOME + SAVE 2 s: SYNTH, kept; what it held let go at the receiver (Auditor M2) */
    fm1_in.key_vel[SMK_KEY_F3] = 90, fm1_in.notes = 1, lnp_ctl_keys();
    extq[extw++] = (int32_t)(SMK_EXT_DAW + 8u) << 8 | 100;
    lnp_ctl_keys();
    fm1_in.pedal = 900, fm1_ms += 30, lnp_ctl_poll();
    nout = 0;
    lnp_ctl_want = 1, touched = 0;
    fm1_in.buttons = 1u << panel.btn[B_HOME] | 1u << panel.btn[B_SAVE], lnp_ctl_input();
    fm1_ms += 1000, lnp_ctl_input();
    CHECK(lnp_ctl, "1 s: still CONTROL");
    fm1_ms += 1100, lnp_ctl_input();
    CHECK(!lnp_ctl && !lnp_ctl_want && touched && !smk_pad_daw && !smk_master_hold && lnp_gd_eat, "SYNTH after 2 s");
    CHECK(SENT(0x80, 53, 0) && SENT(0x8F, 36, 0), "SYNTH: the key and the pad it held, their note-offs");
    CHECK(SENT(0xBF, 23, 0), "SYNTH: the pedal up");
    CHECK(SENT(0xBF, 102 + B_HOME, 0) && SENT(0xBF, 102 + B_SAVE, 0), "SYNTH: HOME and SAVE up at the receiver");
    CHECK(SENT(0xE0, 0x00, 0x40) && SENT(0xB0, 1, 0), "SYNTH: the wheels back");
    CHECK(lnp_ctl_keys() == 0, "keys back to the synth");

    printf(fails ? "lnp_ctl: %d failures\n" : "lnp_ctl: ok\n", fails);
    return fails != 0;
}
