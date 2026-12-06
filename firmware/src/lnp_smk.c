/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF on the M-Vave SMK-37 Pro (BOARD_SMK37): what its controls do beyond the FM-1's. The hardware layer is
 * Snoop37's (hal/smk_input.h); the keys, knobs and buttons behave as the FM-1's (panel.c). Step a of the PO's plan
 * (2026-12-06): the button LEDs, and the pads as the FM-1's 16 white keys F3..G5 with the keys' lights in the selected
 * track's colour. Next: the STAGE pads, the pedal, the assignable faders, the pressure (lnp_smk.c grows here). */

/* the screen's track colours (TE_COL), for the pads */
static const uint8_t LNP_SMK_PAL[NTRK][3] = {{40, 124, 255}, {30, 204, 112}, {255, 198, 24}, {255, 98, 26}};

/* ui_leds (ui_input.c) hands over its picture: one byte per id, buttons 0..18, the note keys LED_KEY(k) */
UI_SMALL static void lnp_smk_leds(const uint8_t *nl, const uint8_t *dl, const uint8_t *bl)
{
    const uint8_t *col = LNP_SMK_PAL[song.sel % NTRK];
    uint32_t c, w;
    for (c = 0; c < SMK_NLED; c++)                 /* the buttons: on / off (no glow on this panel) */
        fm1_led[c] = nl[c];
    smk_pad_piano = 0, smk_pad_grid = 0, smk_pad_drums = 0, smk_pad_steps = 0, smk_pad_daw = 0, smk_pad_pick = 0;
    for (w = 0; w < SMK_NPAD; w++) {               /* the pads: the white keys, lit / glowing / backlit as the FM-1's */
        uint32_t id = LED_KEY(SMK_WHITE_NOTE[w]), p = SMK_PAD_OF_WHITE(w);
        if (nl[id])
            padled_set(p, col[0], col[1], col[2]);
        else if (dl[id])
            padled_set(p, (uint8_t)(col[0] >> 3), (uint8_t)(col[1] >> 3), (uint8_t)(col[2] >> 3));
        else if (bl[id])
            padled_set(p, 10, 10, 10);
        else
            padled_set(p, 0, 0, 0);
    }
}

/* the main loop, every frame: the faders and the pedal (next steps) */
UI_SMALL static void lnp_smk_poll(void)
{
}
