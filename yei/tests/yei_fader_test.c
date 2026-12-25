/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* The faders without a forced screen (main.c smk_faders no longer sets ui.force on the Yei): after every step of a fader, in
 * both banks, in the 11 synths and from every page, what the screen shows must be what a forced drawing shows; and how
 * much of it was sent. Build: cc -O1 -w -Ibuild/gen -Ifirmware/src -Itests -DFELUCCA_JUNO=1 -o X tests/yei_fader_test.c -lm */
#define YEI_RENDER_LIB 1
#include "yei_render.c"
static uint16_t fa[240 * 240];
int main(void)
{
    uint32_t g, k, n = 0, bad = 0, r = 1u, pg;
    unsigned long sent = 0, full = 0;
    ydir = "/tmp";
    ysetup();
    for (g = 0; g < 11u; g++)
        for (pg = 0; pg < 5u; pg++) {
            yload(YG11[g] * 64u + 3u);
            jr_page = (uint8_t)(pg < 3u ? pg % jr_npage(jr_pn()) : 0u);
            jr_pads = pg == 3u, jr_patch = pg == 4u;
            smk_fbank = (uint8_t)(pg & 1u);
            jr_fx_reset();
            ui.force = 1;
            jr_draw();
            for (k = 0; k < 60u; k++) {
                uint32_t i, v, b0;
                r = r * 1664525u + 1013904223u;
                i = r >> 30, v = k < 40u ? (k * 5u) & 127u : r >> 20 & 127u;
                jr_host_fader[i] = (int16_t)v;
                if (smk_fbank)
                    jr_ffx(i, v);
                else
                    jr_fader(i, v);
                b0 = yblits;
                jr_draw();
                sent += yblits - b0;
                memcpy(fa, host_screen, sizeof fa);
                b0 = yblits;
                ui.force = 1;
                jr_draw();
                full += yblits - b0;
                n++;
                if (memcmp(fa, host_screen, sizeof fa)) {
                    if (!bad++)
                        printf("first: synth %u page %u step %u fader %u\n", g, pg, k, i);
                }
            }
            jr_pads = jr_patch = smk_fbank = 0;
        }
    printf("yei_fader: %u steps, %u differ from a forced drawing; blits %lu, forced %lu\n", n, bad, sent, full);
    return bad != 0;
}
