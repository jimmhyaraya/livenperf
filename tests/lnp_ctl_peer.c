/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF 2.0: the SMK-37 controller's end of tests/lnp_ctl_e2e_test.c. firmware/src/lnp_ctl.c on the stand-ins of
 * tests/lnp_ctl_stub.h, driven line by line on stdin; what it sends goes out on stdout as hex. A process of its own: the
 * controller and the receiver are two firmwares, their globals (fm1_in, panel, ui...) the same names.
 *   commands (one a line)          reply
 *   m ON          CONTROL (1) / SYNTH (0), as BUTTON MAP's MODE
 *   k MASK        the 27 keys down (fm1_in.notes, F3 = bit 0); v KEY VEL their velocity (KEY = the keybed's)
 *   b MASK        the buttons down (by hardware id)
 *   e ENC STEPS   an encoder turned (hardware id)
 *   f I V         fader I at V;  w BEND MOD the wheels;  d V the pedal's ADC
 *   p PAD VEL     a pad hit (hardware pad, VEL 0 = let go), as smk_extkey_take gives it;  r PAD V its pressure
 *   x HEX         a frame from the receiver (F0 / F7 left out) to lnp_ctl_frame
 *   t N           N frames of 16 ms (the keys, the buttons and knobs, the poll, the lights, the screen)   o HEX... then .
 *   q             the state                                                                              s ... (below)
 * cc -O2 -Wall -Wno-unused-function -Ifirmware/src -o lnp_ctl_peer tests/lnp_ctl_peer.c */
#include "lnp_ctl_stub.h"
#include <stdlib.h>

static void hexout(void)
{
    uint32_t i;
    printf("o");
    for (i = 0; i < nout; i++)
        printf(" %02x", out[i]);
    printf("\n.\n");
    nout = 0;
}
static void state(void)
{
    uint32_t i;
    printf("s ctl=%u hosted=%u oct=%d bank=%u ", lnp_ctl, lnp_ctl_hosted(), lnp_ctl_oct, lnp_ctl_bank);
    printf("rgb=");
    for (i = 0; i < SMK_NPAD; i++)                       /* (by pad number, 0 bottom left: as the receiver sent them) */
        printf("%02x%02x%02x", lnp_ctl_rgb[i][0], lnp_ctl_rgb[i][1], lnp_ctl_rgb[i][2]);
    printf(" padled=");
    for (i = 0; i < SMK_NPAD; i++)                       /* (by hardware pad: what is lit) */
        printf("%06x", pad_rgb[i]);
    printf(" lvl=");
    for (i = 0; i < LNP_CTL_NL; i++)
        printf("%u", lnp_ctl_lvl[i]);
    printf(" led=");
    for (i = 0; i < SMK_NLED; i++)
        printf("%u", fm1_led[i]);
    printf(" st=");
    for (i = 0; i < 8u; i++)
        printf("%02x", lnp_ctl_st[i]);
    printf(" mark=%d", mark_x());                        /* (2.5: NOT SAVED's mark on its screen, -1 none) */
    for (i = 0; i < 6u; i++)                             /* (the texts and the screen's lines last: they hold spaces) */
        printf("\ntxt%u=%s", i, lnp_ctl_txt[i]);
    for (i = 0; i < 8u; i++)
        printf("\nscr%u=%s", i, screen[i]);
    printf("\n.\n");
}

int main(void)
{
    char line[1024];
    uint32_t i;
    for (i = 0; i < NB; i++)                             /* (a BUTTON MAP: FX on hardware button 6 ... REC on 17) */
        panel.btn[i] = (uint8_t)(i + 6u);
    panel.btn[B_OCTDN] = FM1_BTN_OCT_DOWN, panel.btn[B_OCTUP] = FM1_BTN_OCT_UP;
    for (i = 0; i < 7u; i++)
        panel.enc[i] = (uint8_t)(i + 1u), panel.dir[i] = 1;
    panel.enc[0] = 2, panel.enc[1] = 3, panel.enc[2] = 1;                  /* (the SMK's: K2 LEVELS = PRESETS' role, K3 PAGES) */
    setvbuf(stdout, NULL, _IOFBF, 1 << 16);
    while (fgets(line, sizeof line, stdin)) {
        unsigned a = 0, b = 0;
        int sa = 0, sb = 0;
        switch (line[0]) {
        case 'm':
            sscanf(line + 1, "%u", &a);
            lnp_ctl_want = (uint8_t)(a != 0);
            lnp_ctl_set(a);
            break;
        case 'u':                                        /* (2.5) the cable: 1 in (a reset with it), 0 out */
            sscanf(line + 1, "%u", &a);
            usb.config = (uint8_t)(a != 0), usb.resets += a != 0;
            break;
        case 'k':
            sscanf(line + 1, "%x", &a);
            fm1_in.notes = a;
            break;
        case 'v':
            sscanf(line + 1, "%u %u", &a, &b);
            if (a < FM1_NKEY)
                fm1_in.key_vel[a] = (uint8_t)b;
            break;
        case 'b':
            sscanf(line + 1, "%x", &a);
            fm1_in.buttons = a;
            break;
        case 'e':
            sscanf(line + 1, "%u %d", &a, &sa);
            if (a < FM1_NENC)
                enc_steps[a] += sa;
            break;
        case 'f':
            sscanf(line + 1, "%u %u", &a, &b);
            if (a < 4u)
                fm1_in.fader[a] = (uint8_t)b;
            break;
        case 'w':
            sscanf(line + 1, "%d %d", &sa, &sb);
            perf_bend = sa, perf_modw = sb;
            break;
        case 'd':
            sscanf(line + 1, "%u", &a);
            fm1_in.pedal = (uint16_t)a;
            break;
        case 'p':
            sscanf(line + 1, "%u %u", &a, &b);
            if (extw < sizeof extq / sizeof extq[0])
                extq[extw++] = (int32_t)((SMK_EXT_DAW + a) << 8 | b);
            break;
        case 'r':
            sscanf(line + 1, "%u %u", &a, &b);
            if (a < SMK_NPAD)
                lnp_pp_v[a] = (uint8_t)b;
            break;
        case 'x': {
            uint8_t f[512];
            uint32_t n = 0;
            char *s = line + 1, *e;
            for (;;) {
                unsigned long v = strtoul(s, &e, 16);
                if (e == s || n >= sizeof f)
                    break;
                f[n++] = (uint8_t)v, s = e;
            }
            lnp_ctl_frame(f, n);
            break;
        }
        case 't':
            sscanf(line + 1, "%u", &a);
            while (a--) {
                fm1_ms += 16u;
                lnp_ctl_keys();                          /* (keyboard_block: the audio side's first) */
                if (extr == extw)
                    extr = extw = 0;
                lnp_ctl_input();                         /* (ui_input) */
                if (lnp_ctl)
                    lnp_ctl_poll(), lnp_ctl_leds(), lnp_ctl_draw();   /* (lnp_smk_poll, ui_leds, lnp_on_draw) */
            }
            hexout();
            break;
        case 'q':
            state();
            break;
        default:
            break;
        }
        fflush(stdout);
    }
    return 0;
}
