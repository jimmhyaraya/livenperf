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
static void daw_k1(void) { lnp_ctl_midi(0xB0, 15, 89, 100); }   /* (a DAW's CC back, from the audio side: Auditor L-4) */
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
    CHECK(lnp_ctl_tk == 0xFFu, "(2.4) the wheels' first send, going in: not a move (%u)", lnp_ctl_tk);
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
    CHECK(!nout, "HOME down: waits for SAVE (2.5, UX S7)");
    fm1_ms += 101, lnp_ctl_input();
    CHECK(SENT(0xBF, 102 + B_HOME, 127), "HOME down, 0.1 s later");
    fm1_in.buttons = 0, lnp_ctl_input();
    CHECK(SENT(0xBF, 102 + B_HOME, 0), "HOME up");
    nout = 0, fm1_in.buttons = 1u << panel.btn[B_SAVE], lnp_ctl_input(), fm1_ms += 30;
    fm1_in.buttons = 0, lnp_ctl_input();
    CHECK(nout == 6u && SENT(0xBF, 102 + B_SAVE, 127, 0xBF, 102 + B_SAVE, 0), "SAVE tapped in 30 ms: down and up");
    nout = 0, fm1_in.buttons = 1u << panel.btn[B_HOME], lnp_ctl_input(), fm1_ms += 50;
    fm1_in.buttons |= 1u << panel.btn[B_SAVE], lnp_ctl_input(), fm1_ms += 500, lnp_ctl_input();
    fm1_in.buttons = 1u << panel.btn[B_SAVE], lnp_ctl_input(), fm1_ms += 500, lnp_ctl_input();
    fm1_in.buttons = 0, lnp_ctl_input();
    CHECK(!nout, "both, let go before 2 s: nothing at the receiver (UX S7) (%u)", nout);
    fm1_in.buttons = 1u << panel.btn[B_HOME], lnp_ctl_input(), fm1_ms += 101, lnp_ctl_input();
    CHECK(SENT(0xBF, 102 + B_HOME, 127), "HOME alone after them: as before");
    fm1_in.buttons = 0, lnp_ctl_input();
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
    ui.force = 1, lnp_ctl_draw();                          /* (2.4) the control moved, shown ~2 s */
    CHECK(!strcmp(screen[1], "MOD") && !strcmp(screen[2], "39%") && !strcmp(screen[6], "CC 1  CH 1"),
          "the mod wheel shown (%s / %s / %s)", screen[1], screen[2], screen[6]);
    /* the pedal: settled, then down past the threshold */
    fm1_in.pedal = 100, lnp_ctl_poll(), fm1_ms += 30, lnp_ctl_poll();
    nout = 0, fm1_in.pedal = 900, lnp_ctl_poll(), fm1_ms += 30, lnp_ctl_poll();
    CHECK(SENT(0xBF, 23, 127), "pedal = PART+");

    /* no receiver: NO HOST, the pads dim; then its frames (2.4: once the control's view, 2 s, is over) */
    fm1_ms += 2100, ui.force = 1, lnp_ctl_draw();
    CHECK(!strcmp(screen[2], "CONTROL STATE") && !strcmp(screen[4], "MOVE ANY CONTROL"),
          "no receiver: CONTROL STATE (2.4, Jim; was NO HOST) (%s / %s)", screen[2], screen[4]);
    CHECK(!screen[6][0] && !strcmp(screen[0], "LIVEnPERF Controls"), "the title; the way out not shown (2.4, Jim) (%s / %s)",
          screen[0], screen[6]);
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
    CHECK(!screen[6][0], "touched: the way out not shown (2.4) (%s)", screen[6]);
    fm1_ms += 2100, ui.force = 1, lnp_ctl_draw();
    CHECK(strcmp(screen[2], "FILTER 64") != 0, "gone after 2 s");
    fm1_ms += 5100, ui.force = 1, lnp_ctl_draw();
    CHECK(!strcmp(screen[2], "CONTROL STATE"), "5 s quiet: CONTROL STATE again");
    /* HELLO every 2 s; the receiver's HELLO answered at once */
    nout = 0, lnp_ctl_hello_t = fm1_ms - 2001u, lnp_ctl_poll();
    CHECK(SENT(0xF0, 0x7D, 0x4C, 0x50, 0x07), "HELLO again");
    nout = 0, frame((const uint8_t[]){0x7D, 0x4C, 0x50, 7, 1}, 5);
    CHECK(!SENT(0xF0, 0x7D, 0x4C, 0x50, 0x07), "HELLO within 1 s of ours: not answered (2.4, QA M3: no HELLO loop)");
    fm1_ms += 1000, nout = 0, frame((const uint8_t[]){0x7D, 0x4C, 0x50, 7, 1}, 5);
    CHECK(SENT(0xF0, 0x7D, 0x4C, 0x50, 0x07), "HELLO answered");
    /* bad frames: nothing broken */
    frame((const uint8_t[]){0x7D, 0x4C, 0x50, 1, 40, 1, 1, 1}, 8);
    frame((const uint8_t[]){0x7D, 0x4C, 0x50, 2, 1, 2}, 6);
    frame((const uint8_t[]){0x7D, 0x4C, 0x50, 3, 30, 1}, 6);
    frame((const uint8_t[]){0x7D, 0x4C, 0x50, 5, 9, 'X'}, 6);
    frame((const uint8_t[]){0x7D, 0x4C, 0x50, 5, 1, 'A', 1, 'B'}, 8);
    CHECK(!strcmp(lnp_ctl_txt[1], "A"), "text stops at a control byte");

    /* (2.4, Jim 2026-12-21) the control moved, ~2 s: its name, its value, the bar's ends, its CC */
    fm1_ms += 2100, nout = 0, fm1_in.fader[2] = 127, lnp_ctl_poll();
    ui.force = 1, lnp_ctl_draw();
    CHECK(!strcmp(screen[1], "FADER B3") && !strcmp(screen[2], "100%") && !strcmp(screen[4], "100%") &&
          !strcmp(screen[6], "CC 47  CH 16"), "fader B3 shown (%s / %s / %s / %s)", screen[1], screen[2], screen[4], screen[6]);
    fm1_ms += 10, perf_bend = -2 * 4096, lnp_ctl_poll();
    ui.force = 1, lnp_ctl_draw();
    CHECK(!strcmp(screen[1], "PITCH") && !strcmp(screen[2], "-100%") && !strcmp(screen[4], "+100%") &&
          !strcmp(screen[6], "PITCH BEND  CH 1"), "the pitch wheel, both ways (%s / %s / %s)", screen[1], screen[2], screen[6]);
    perf_bend = 2 * 4096, fm1_ms += 10, lnp_ctl_poll();   /* (up again: SYNTH sends it back, below) */
    /* a knob, REL: no value of its own; the receiver's VALUE (2.4, 0A) gives it a name, a text and a range */
    nout = 0, enc_steps[4] = 1, lnp_ctl_input();
    CHECK(SENT(0xBF, 116, 1), "KNOB 1 +1");
    ui.force = 1, lnp_ctl_draw();
    CHECK(!strcmp(screen[1], "KNOB 1") && !strcmp(screen[2], "REL") && !strcmp(screen[6], "CC 116  CH 16"),
          "KNOB 1, REL (%s / %s / %s)", screen[1], screen[2], screen[6]);
    frame((const uint8_t[]){0x7D, 0x4C, 0x50, 10, 4, 96, 1, 'C', 'U', 'T', 'O', 'F', 'F', '|', '1', '.', '2', ' ', 'K', 'H', 'Z'}, 21);
    ui.force = 1, lnp_ctl_draw();
    CHECK(!strcmp(screen[1], "CUTOFF") && !strcmp(screen[2], "1.2 KHZ") && !strcmp(screen[4], "+100%"),
          "the receiver's VALUE (%s / %s / %s)", screen[1], screen[2], screen[4]);
    frame((const uint8_t[]){0x7D, 0x4C, 0x50, 10, 4, 127, 0, 'D', 'R', 'I', 'V', 'E'}, 12);
    ui.force = 1, lnp_ctl_draw();
    CHECK(!strcmp(screen[1], "DRIVE") && !strcmp(screen[2], "100%") && !strcmp(screen[4], "100%"),
          "VALUE, a name alone: its % (%s / %s)", screen[1], screen[2]);
    frame((const uint8_t[]){0x7D, 0x4C, 0x50, 10, 3, 0, 0, 'X'}, 8);
    ui.force = 1, lnp_ctl_draw();
    CHECK(!strcmp(screen[1], "DRIVE") && lnp_ctl_vid == 4u, "VALUE of a control not moved: not taken (%s)", screen[1]);
    frame((const uint8_t[]){0x7D, 0x4C, 0x50, 10, 40, 0, 0}, 7);
    CHECK(lnp_ctl_vid == 4u, "VALUE: an id past the controls not taken");
    fm1_ms += 2100, ui.force = 1, lnp_ctl_draw();
    CHECK(!strcmp(screen[2], "SONG 1"), "2 s after: the receiver's view again (%s)", screen[2]);
    /* ABS (BUTTON MAP > KNOBS, for a DAW): the knob's own value from the middle, the DAW's back on channel 16 */
    lnp_ctl_abs = 1, nout = 0, enc_steps[0] = 5, lnp_ctl_input();
    CHECK(SENT(0xBF, 89, 69), "ABS: K1 64 + 5");
    ui.force = 1, lnp_ctl_draw();
    CHECK(!strcmp(screen[1], "MASTER") && !strcmp(screen[2], "54%") && !strcmp(screen[6], "CC 89  CH 16  ABS"),
          "ABS: K1 shown (%s / %s / %s)", screen[1], screen[2], screen[6]);
    lnp_ctl_midi(0xB0, 15, 89, 10), lnp_ctl_midi(0xB0, 0, 116, 99);
    CHECK(lnp_ctl_kv[0] == 10u && lnp_ctl_kv[4] == 64u, "ABS: the DAW's value back, channel 16 only");
    nout = 0, enc_steps[0] = -63, lnp_ctl_input();
    CHECK(SENT(0xBF, 89, 0), "ABS: held at 0");
    frame((const uint8_t[]){0x7D, 0x4C, 0x50, 7, 1, 0, 1}, 7);   /* (2.4, Auditor M-4: a receiver that wants them relative) */
    nout = 0, enc_steps[4] = 1, lnp_ctl_input();
    CHECK(SENT(0xBF, 116, 1), "ABS on, HELLO asks relative: KNOB 1 +1 (M-4)");
    frame((const uint8_t[]){0x7D, 0x4C, 0x50, 7, 1}, 5);
    nout = 0, enc_steps[4] = 1, lnp_ctl_input();
    CHECK(SENT(0xBF, 116, 65), "ABS on, HELLO without flags: KNOB 1 64 + 1");
    lnp_ctl_abs = 0;
    frame((const uint8_t[]){0x7D, 0x4C, 0x50, 7, 1}, 5);
    {   /* (2.4) SysEx 09, the wheels' calibration: stopped only, once in 10 s (Auditor M-2); after it, input (M-1) */
        uint32_t w = wheels_only;
        transport_req = 0;                               /* (CONTROL's stop taken by the sequencer) */
        frame((const uint8_t[]){0x7D, 0x4C, 0x50, 6, 0, 120, 1, 0, 0, 0, 0, 0}, 12);
        frame((const uint8_t[]){0x7D, 0x4C, 0x50, 9}, 4), fm1_ms += 10, lnp_ctl_poll();
        CHECK(wheels_only == w, "09 with the host in SHOW: not taken (QA M4)");
        frame((const uint8_t[]){0x7D, 0x4C, 0x50, 6, 0, 120, 0, 0, 0, 1, 0, 0}, 12);
        frame((const uint8_t[]){0x7D, 0x4C, 0x50, 9}, 4), fm1_ms += 10, lnp_ctl_poll();
        CHECK(wheels_only == w, "09 with the host playing: not taken (QA M4)");
        frame((const uint8_t[]){0x7D, 0x4C, 0x50, 6, 0, 120, 0, 0, 0, 0, 0, 0}, 12);   /* (stopped, REH) */
        song.playing = 1, frame((const uint8_t[]){0x7D, 0x4C, 0x50, 9}, 4), fm1_ms += 10, lnp_ctl_poll();
        CHECK(wheels_only == w, "09 while playing: not taken");
        song.playing = 0, lnp_show = 1, frame((const uint8_t[]){0x7D, 0x4C, 0x50, 9}, 4), fm1_ms += 10, lnp_ctl_poll();
        CHECK(wheels_only == w, "09 in SHOW: not taken");
        lnp_show = 0, ui_input_ms = 0, frame((const uint8_t[]){0x7D, 0x4C, 0x50, 9}, 4), fm1_ms += 10, lnp_ctl_poll();
        CHECK(wheels_only == w + 1u && ui_input_ms == fm1_ms, "09 stopped: the calibration, then input (M-1)");
        frame((const uint8_t[]){0x7D, 0x4C, 0x50, 9}, 4), fm1_ms += 10, lnp_ctl_poll();
        CHECK(wheels_only == w + 1u, "09 again within 10 s: not taken");
        fm1_ms += 10000, frame((const uint8_t[]){0x7D, 0x4C, 0x50, 9}, 4), fm1_ms += 10, lnp_ctl_poll();
        CHECK(wheels_only == w + 2u, "09 10 s later: taken");
    }
    /* a fader's VALUE (a DAW's volume, say): its text over the % */
    fm1_ms += 10, fm1_in.fader[0] = 64, lnp_ctl_poll();
    frame((const uint8_t[]){0x7D, 0x4C, 0x50, 10, 12, 100, 0, 'V', 'O', 'L', '|', '-', '6', ' ', 'D', 'B'}, 16);
    ui.force = 1, lnp_ctl_draw();
    CHECK(!strcmp(screen[1], "VOL") && !strcmp(screen[2], "-6 DB") && !strcmp(screen[6], "CC 45  CH 16"),
          "a fader's VALUE (%s / %s / %s)", screen[1], screen[2], screen[6]);
    /* NAME (2.4, 0C): another firmware's title */
    frame((const uint8_t[]){0x7D, 0x4C, 0x50, 12, 'M', 'Y', ' ', 'B', 'O', 'X'}, 10);
    fm1_ms += 2100, ui.force = 1, lnp_ctl_draw();
    CHECK(!strcmp(screen[0], "MY BOX Controls"), "NAME: the title (%s)", screen[0]);
    frame((const uint8_t[]){0x7D, 0x4C, 0x50, 12, 'L', 'I', 'V', 'E', 'n', 'P', 'E', 'R', 'F'}, 13);
    /* COLOR (2.4, 0B): one control, or all (127); 0 0 0 = the kind's */
    frame((const uint8_t[]){0x7D, 0x4C, 0x50, 11, 127, 127, 0, 0}, 8);
    CHECK(lnp_ctl_col[0] == RGB(254, 0, 0) && lnp_ctl_col[17] == RGB(254, 0, 0), "COLOR: all red");
    frame((const uint8_t[]){0x7D, 0x4C, 0x50, 11, 9, 0, 0, 0}, 8);
    CHECK(lnp_ctl_col[9] == 0 && lnp_ctl_col[8] == RGB(254, 0, 0), "COLOR: fader A2 back to its kind's");
    frame((const uint8_t[]){0x7D, 0x4C, 0x50, 11, 30, 0, 127, 0}, 8);
    CHECK(lnp_ctl_col[8] == RGB(254, 0, 0), "COLOR: an id past the controls not taken");

    /* the Auditor's minor findings of 2.4 */
    /* L-1: VALUE's text, up to 12 letters (PROTOCOL.md 4.3) */
    enc_steps[4] = 1, lnp_ctl_input();
    frame((const uint8_t[]){0x7D, 0x4C, 0x50, 10, 4, 64, 0, 'C', '|', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'A', 'B', 'C'}, 21);
    ui.force = 1, lnp_ctl_draw();
    CHECK(!strcmp(screen[2], "123456789ABC"), "L-1: VALUE's text, 12 letters (%s)", screen[2]);
    /* L-2: VALUE for the control moved last, over 2 s ago: not kept for its next move */
    fm1_ms += 2100;
    frame((const uint8_t[]){0x7D, 0x4C, 0x50, 10, 4, 10, 0, 'O', 'L', 'D'}, 10);
    fm1_ms += 100, enc_steps[4] = 1, lnp_ctl_input();
    ui.force = 1, lnp_ctl_draw();
    CHECK(!strcmp(screen[1], "KNOB 1") && !strcmp(screen[2], "REL"), "L-2: a VALUE of before its move (%s / %s)", screen[1], screen[2]);
    frame((const uint8_t[]){0x7D, 0x4C, 0x50, 10, 4, 10, 0, 'N', 'E', 'W'}, 10);
    ui.force = 1, lnp_ctl_draw();
    CHECK(!strcmp(screen[1], "NEW"), "L-2: VALUE while it is shown: taken (%s)", screen[1]);
    /* L-4: the DAW's CC back as the knob turns: the turn goes on from it; a data byte is 7 bits */
    frame((const uint8_t[]){0x7D, 0x4C, 0x50, 7, 1}, 5);
    lnp_ctl_abs = 1, lnp_ctl_kv[0] = 10, irq_hook = daw_k1;
    nout = 0, enc_steps[0] = 1, lnp_ctl_input();
    CHECK(SENT(0xBF, 89, 101) && lnp_ctl_kv[0] == 101u && !irq_hook, "L-4: the DAW's 100, then +1 (%u)", lnp_ctl_kv[0]);
    CHECK(irq_depth == 0, "L-4: the interrupts back on (%d)", irq_depth);
    irq_hook = 0, lnp_ctl_midi(0xB0, 15, 89, 0x85);
    CHECK(lnp_ctl_kv[0] == 5u, "L-4: 7 bits (%u)", lnp_ctl_kv[0]);
    /* L-5: a COLOR too dark for 5-6-5 bits is not the kind's own; 0 0 0 is */
    frame((const uint8_t[]){0x7D, 0x4C, 0x50, 11, 8, 1, 0, 1}, 8);
    CHECK(lnp_ctl_col[8] != 0 && lnp_ctl_col[8] <= RGB(0, 0, 8), "L-5: nearly black (%04x)", lnp_ctl_col[8]);
    frame((const uint8_t[]){0x7D, 0x4C, 0x50, 11, 8, 0, 0, 0}, 8);
    CHECK(lnp_ctl_col[8] == 0, "L-5: 0 0 0, the kind's");
    /* L-6: NAME without data: LIVEnPERF again; one that is not letters: nothing */
    frame((const uint8_t[]){0x7D, 0x4C, 0x50, 12, 'M', 'Y', ' ', 'B', 'O', 'X'}, 10);
    frame((const uint8_t[]){0x7D, 0x4C, 0x50, 12, 1}, 5);
    ui.force = 1, lnp_ctl_draw();
    CHECK(!strcmp(screen[0], "MY BOX Controls"), "L-6: NAME of no letters: not taken (%s)", screen[0]);
    frame((const uint8_t[]){0x7D, 0x4C, 0x50, 12}, 4);
    ui.force = 1, lnp_ctl_draw();
    CHECK(!strcmp(screen[0], "LIVEnPERF Controls"), "L-6: NAME without data: the default (%s)", screen[0]);
    /* L-B: a host that asked for relative knobs: while it is there, whatever it sends; gone 5 s, ABS again */
    frame((const uint8_t[]){0x7D, 0x4C, 0x50, 7, 1, 0, 1}, 7);
    for (i = 0; i < 8u; i++)                             /* (24 s of its refresh, no HELLO in it) */
        fm1_ms += 3000, frame((const uint8_t[]){0x7D, 0x4C, 0x50, 3, 0, 0}, 6), lnp_ctl_poll();
    nout = 0, enc_steps[4] = 1, lnp_ctl_input();
    CHECK(SENT(0xBF, 116, 1), "L-B: the host still there: relative");
    lnp_ctl_kv[4] = 64, fm1_ms += 5100, lnp_ctl_poll();
    nout = 0, enc_steps[4] = 1, lnp_ctl_input();
    CHECK(SENT(0xBF, 116, 65), "L-B: the host gone: ABS");
    ui.force = 1, lnp_ctl_draw();
    CHECK(!strcmp(screen[2], "51%") && !strcmp(screen[6], "CC 116  CH 16  ABS"), "L-B: shown as ABS (%s / %s)", screen[2], screen[6]);
    frame((const uint8_t[]){0x7D, 0x4C, 0x50, 3, 0, 0}, 6), lnp_ctl_poll();
    nout = 0, enc_steps[4] = 1, lnp_ctl_input();
    CHECK(SENT(0xBF, 116, 1), "L-B: the same host after 5 s held up, no new HELLO: relative");
    ui.force = 1, lnp_ctl_draw();
    CHECK(!strcmp(screen[6], "CC 116  CH 16"), "L-B: not shown as ABS then (%s)", screen[6]);
    fm1_ms += 10100, lnp_ctl_poll();
    frame((const uint8_t[]){0x7D, 0x4C, 0x50, 3, 0, 0}, 6), lnp_ctl_poll();
    lnp_ctl_kv[4] = 64, nout = 0, enc_steps[4] = 1, lnp_ctl_input();
    CHECK(SENT(0xBF, 116, 65), "L-B: another host, 10 s after: the first one's wish dropped");
    /* L-B: the wheels' calibration, long: the host is not gone for it */
    frame((const uint8_t[]){0x7D, 0x4C, 0x50, 7, 1, 0, 1}, 7);
    wheels_ms = 20000, lnp_ctl_wc = 1, lnp_ctl_poll(), wheels_ms = 0;
    nout = 0, enc_steps[4] = 1, lnp_ctl_input();
    CHECK(lnp_ctl_hosted() && SENT(0xBF, 116, 1), "L-B: after the calibration: the host there, relative");
    lnp_ctl_abs = 0;

    /* (2.5, Port) NOT SAVED: STATE's flags bit 5, a red mark at the end of the bank's name; the rest as it was */
    {
        static const uint8_t S0[] = {0x7D, 0x4C, 0x50, 6, 0, 120, 0, 0, 0, 1 | 16, 0, 0}, S1[] = {0x7D, 0x4C, 0x50, 6, 0, 120, 0, 0, 0, 1 | 16 | 32, 0, 0};
        char s5[32], s6[32], tx[sizeof lnp_ctl_txt];
        frame((const uint8_t[]){0x7D, 0x4C, 0x50, 5, 0, 'S', 'O', 'N', 'G', ' ', '1'}, 11);
        frame((const uint8_t[]){0x7D, 0x4C, 0x50, 5, 5}, 5);
        fm1_ms += 2200, frame(S0, sizeof S0), ui.force = 0, lnp_ctl_draw();   /* (a host before 2.5: the bit never set) */
        CHECK(mark_x() < 0 && !strcmp(screen[2], "SONG 1"), "saved, or an older host: no mark (%d)", mark_x());
        strcpy(s5, screen[5]), strcpy(s6, screen[6]);
        frame(S1, sizeof S1), ui.force = 0, lnp_ctl_draw();
        CHECK(mark_x() == 120 + 6 * 16 / 2, "NOT SAVED: the mark after the name's end (%d)", mark_x());
        CHECK(!strcmp(screen[2], "SONG 1") && !strcmp(screen[5], s5) && !strcmp(screen[6], s6) && !strcmp(s6, "PLAY LAT"),
              "NOT SAVED: the lines as before (%s / %s / %s)", screen[2], screen[5], screen[6]);
        frame((const uint8_t[]){0x7D, 0x4C, 0x50, 5, 0, 'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L', 'M', 'N', 'O', 'P'}, 21);
        ui.force = 0, lnp_ctl_draw();
        CHECK(mark_x() == 230, "a wide name: the mark still on the screen (%d)", mark_x());
        ui.force = 0, frame(S0, sizeof S0), ui.force = 0, lnp_ctl_draw();
        CHECK(mark_x() < 0, "saved: gone (%d)", mark_x());
        frame(S1, sizeof S1), lnp_ctl_draw();
        enc_steps[4] = 1, lnp_ctl_input(), ui.force = 0, lnp_ctl_draw();
        CHECK(mark_x() < 0, "a control moved: its own view, no mark (%d)", mark_x());
        fm1_ms += 2100, ui.force = 0, lnp_ctl_draw();
        CHECK(mark_x() == 230, "then back (%d)", mark_x());
        fm1_ms += 5100, ui.force = 0, lnp_ctl_draw();
        CHECK(mark_x() < 0 && !strcmp(screen[2], "CONTROL STATE"), "no host: no mark (%d)", mark_x());
        /* a 2.5 host's TEXT 6 (the bank cued): not a field here, nothing changed */
        memcpy(tx, lnp_ctl_txt, sizeof tx);
        frame((const uint8_t[]){0x7D, 0x4C, 0x50, 5, 6, 'N', 'E', 'X', 'T'}, 9);
        frame((const uint8_t[]){0x7D, 0x4C, 0x50, 5, 6}, 5);
        CHECK(!memcmp(tx, lnp_ctl_txt, sizeof tx), "TEXT 6: ignored");
        frame((const uint8_t[]){0x7D, 0x4C, 0x50, 7, 1, 0, 3}, 7);   /* (its HELLO: bit 1, CC 49..56 taken) */
        lnp_ctl_abs = 1, nout = 0, enc_steps[4] = 1, lnp_ctl_input(), lnp_ctl_abs = 0;
        CHECK(SENT(0xBF, 116, 1), "HELLO flags 3: relative knobs, as 1");
    }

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
    CHECK(!SENT(0xBF, 102 + B_HOME) && !SENT(0xBF, 102 + B_SAVE), "SYNTH: the way out never at the receiver as HOME, SAVE (UX S7)");
    CHECK(SENT(0xE0, 0x00, 0x40) && SENT(0xB0, 1, 0), "SYNTH: the wheels back");
    CHECK(lnp_ctl_keys() == 0, "keys back to the synth");
    /* L-3: CONTROL again with MASTER at 0: the knobs' values kept */
    lnp_ctl_kv[0] = 0, lnp_ctl_kv[4] = 99;
    lnp_ctl_set(1);
    CHECK(lnp_ctl_kv[0] == 0u && lnp_ctl_kv[4] == 99u, "L-3: MASTER at 0, CONTROL again: kept (%u %u)", lnp_ctl_kv[0], lnp_ctl_kv[4]);
    /* 2.5: the pitch wheel all the way down (0 sent): SYNTH sends the centre too (Web); the cable back: the receiver lets
     * go of all, the wheels said again as they stand (QA M-10) */
    fm1_in.notes = 0, fm1_in.buttons = 0, perf_modw = 0;
    for (perf_bend = -65536; lnp_ctl_pb; perf_bend *= 2)
        fm1_ms += 10, lnp_ctl_poll();
    nout = 0, lnp_ctl_set(0);
    CHECK(SENT(0xE0, 0x00, 0x40), "2.5: the wheel at its lowest: SYNTH sends the centre");
    perf_bend = 0, lnp_ctl_set(1), fm1_ms += 10, lnp_ctl_poll();
    fm1_ms += 10, nout = 0, lnp_ctl_poll();
    CHECK(!SENT(0xB0, 123, 0), "2.5: nothing by itself");
    usb.config = 0, fm1_ms += 10, lnp_ctl_poll();
    perf_modw = 30, usb.config = 1, usb.resets++, fm1_ms += 10, nout = 0, lnp_ctl_poll();
    CHECK(SENT(0xB0, 123, 0) && SENT(0xB0, 121, 0) && SENT(0xE0, 0x00, 0x40) && SENT(0xB0, 1, 30), "2.5: the cable back: all let go, the wheels again");
    usb.resets++, fm1_ms += 10, nout = 0, lnp_ctl_poll();
    CHECK(SENT(0xB0, 123, 0), "2.5: a reset seen only by its count too");
    /* UX S1: what was let go while the cable was out (FX, a pad, <, the pedal) let go at the receiver; what is still down, not */
    fm1_in.pedal = 100, lnp_ctl_poll(), fm1_ms += 30, lnp_ctl_poll();
    fm1_in.pedal = 900, lnp_ctl_poll(), fm1_ms += 30, lnp_ctl_poll();
    extq[extw++] = (int32_t)(SMK_EXT_DAW + 8u) << 8 | 100, extq[extw++] = (int32_t)(SMK_EXT_DAW + 9u) << 8 | 100;
    lnp_ctl_keys();
    fm1_in.buttons = 1u << panel.btn[B_FX] | 1u << panel.btn[B_SCL] | 1u << SMK_BTN_LEFT, lnp_ctl_input();
    usb.config = 0, fm1_ms += 10, lnp_ctl_poll();
    fm1_in.buttons = 1u << panel.btn[B_SCL], lnp_ctl_input();
    extq[extw++] = (int32_t)(SMK_EXT_DAW + 8u) << 8, lnp_ctl_keys();
    fm1_in.pedal = 100, lnp_ctl_poll(), fm1_ms += 30, lnp_ctl_poll();
    usb.config = 1, usb.resets++, fm1_ms += 10, nout = 0, lnp_ctl_poll();
    CHECK(SENT(0xBF, 102 + B_FX, 0) && SENT(0xBF, 90, 0) && SENT(0xBF, 23, 0) && SENT(0x8F, 36, 0), "S1: let go meanwhile: said again");
    CHECK(!SENT(0xBF, 102 + B_SCL, 0) && !SENT(0x8F, 37, 0), "S1: SEL, pad 2 still down: not let go");
    fm1_in.buttons = 0, lnp_ctl_input(), extq[extw++] = (int32_t)(SMK_EXT_DAW + 9u) << 8, lnp_ctl_keys();
    lnp_ctl_set(0);
    /* UX: a message of SYNTH's still up (STAGE's tip at power-on): not CONTROL's */
    ui_message("PARA: BANK PRESETS"), lnp_ctl_set(1), ui.force = 1, lnp_ctl_draw();
    CHECK(!ui.msg_t && strcmp(screen[7], "PARA: BANK PRESETS"), "CONTROL: STAGE's tip gone (%s)", screen[7]);
    lnp_ctl_set(0);
    /* UX S2: something not saved here, going in: said 2 s on the last line, a red dot by the title while it is so */
    kit_edited = 1, lnp_ctl_set(1), ui.force = 1, lnp_ctl_draw();
    CHECK(!strcmp(screen[7], "KIT NOT SAVED") && ui.msg_t == 2000u / UI_TICK_MS && dot, "S2: said (%s), the dot %d", screen[7], dot);
    CHECK(!screen[6][0], "the way out not shown but at power-on (%s)", screen[6]);
    ui.msg_t = 0, ui.force = 0, lnp_ctl_draw();
    CHECK(!strncmp(screen[7], "FADERS", 6) && dot, "S2: 2 s: the faders' line again (%s), the dot stays", screen[7]);
    kit_edited = 0, lnp_ctl_draw();
    CHECK(!dot, "S2: saved: no dot");
    /* CONTROL at power-on: the way out said 5 s */
    lnp_ctl_set(0), fm1_ms = 300, lnp_ctl_set(1), lnp_ctl_draw();
    CHECK(!strcmp(screen[6], "PATCH + PARA: SYNTH"), "power-on: the way out (%s)", screen[6]);
    fm1_ms += 5000, lnp_ctl_draw();
    CHECK(!screen[6][0], "5 s: gone (%s)", screen[6]);
    lnp_ctl_set(0);

    printf(fails ? "lnp_ctl: %d failures\n" : "lnp_ctl: ok\n", fails);
    return fails != 0;
}
