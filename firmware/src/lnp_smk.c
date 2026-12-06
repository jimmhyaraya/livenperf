/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF on the M-Vave SMK-37 Pro (BOARD_SMK37): what its controls do beyond the FM-1's. The hardware layer is
 * Snoop37's (hal/smk_input.h); the keys, knobs and buttons behave as the FM-1's (panel.c). The PO's control map
 * (/smk37/mapa-controles-smk37-en-es.txt, Jim's decisions 2026-12-06):
 *   a  the button LEDs; away from STAGE the pads are the FM-1's 16 white keys F3..G5, lit in the track's colour
 *   b  on STAGE (REH and SHOW) the pads are the stage's: the top row the song's parts 1-8, the bottom row T1 T2 T3 DR,
 *      PUNCH and DROP while held, LATCH, END / the next song (SHOW); the pedal jack: NEXT PART, held 1 s in SHOW the
 *      next song
 * Next: the assignable faders, the pressure (lnp_smk.c grows here). */

/* the screen's track colours (TE_COL), for the pads */
static const uint8_t LNP_SMK_PAL[NTRK][3] = {{40, 124, 255}, {30, 204, 112}, {255, 198, 24}, {255, 98, 26}};
#define LNP_SMK_TOP(p) ((p) < 8u)                        /* hardware pads 0..7: the top row, 8..15 the bottom */
enum { LNP_SP_PUNCH = 12, LNP_SP_DROP, LNP_SP_LATCH, LNP_SP_END };   /* the bottom row after T1 T2 T3 DR */
static uint8_t lnp_smk_stage;                            /* the pads are the stage's now */
static uint16_t lnp_smk_held;                            /* stage pads held (hardware pad bits) */
static uint8_t lnp_smk_muted;                            /* tracks the pads muted in SHOW (given back after it) */

static void lnp_smk_dim(uint32_t p, const uint8_t *c, uint32_t sh)
{
    padled_set(p, (uint8_t)(c[0] >> sh), (uint8_t)(c[1] >> sh), (uint8_t)(c[2] >> sh));
}
static void lnp_smk_565(uint16_t v, uint8_t *c)          /* the screen's RGB565 -> the pads' RGB */
{
    c[0] = (uint8_t)((v >> 11) << 3), c[1] = (uint8_t)(((v >> 5) & 63u) << 2), c[2] = (uint8_t)((v & 31u) << 3);
}

/* the stage pads' lights (lnp_smk_leds, every UI frame) */
UI_SMALL static void lnp_smk_stage_leds(void)
{
    static const uint8_t PUNCH[3] = {255, 60, 0}, DROP[3] = {183, 127, 196}, WHITE[3] = {200, 200, 200},
                         RED[3] = {255, 0, 0}, GREEN[3] = {0, 220, 60};
    uint32_t p, beat = (lnp_six() & 3u) < 2u, n = lnp_cur == LNP_NONE ? 0u : lnp_scn_count();
    uint8_t c[3];
    for (p = 0; p < 8u; p++) {                           /* the parts: playing full, waiting blinks, others dim */
        if (p >= n || p >= LNP_SCN) {
            padled_set(p, 0, 0, 0);
            continue;
        }
        lnp_smk_565(LNP_SCOL[lnp_scn_col(p)], c);
        if (p == lnp_qscn)
            lnp_smk_dim(p, c, beat ? 0u : 4u);
        else
            lnp_smk_dim(p, c, p == lnp_scene ? 0u : 3u);
    }
    for (p = 0; p < NTRK; p++)                           /* the tracks: selected full, muted barely */
        lnp_smk_dim(8u + p, LNP_SMK_PAL[p], trk[p].p[P_MUTE] ? 5u : p == song.sel ? 0u : 2u);
    lnp_smk_dim(LNP_SP_PUNCH, PUNCH, lnp_pon ? 0u : 3u);
    lnp_smk_dim(LNP_SP_DROP, DROP, lnp_drop ? 0u : 3u);
    lnp_smk_dim(LNP_SP_LATCH, WHITE, lnp_latch ? 0u : 4u);
    if (!lnp_show)
        padled_set(LNP_SP_END, 0, 0, 0);
    else if (!song.playing)
        lnp_smk_dim(LNP_SP_END, GREEN, 0u);              /* (after END: the next song) */
    else
        lnp_smk_dim(LNP_SP_END, RED, lnp_end_s != LNP_S_NONE ? (beat ? 0u : 4u) : 3u);
}

/* ui_leds (ui_input.c) hands over its picture: one byte per id, buttons 0..18, the note keys LED_KEY(k) */
UI_SMALL static void lnp_smk_leds(const uint8_t *nl, const uint8_t *dl, const uint8_t *bl)
{
    const uint8_t *col = LNP_SMK_PAL[song.sel % NTRK];
    uint32_t c, w;
    for (c = 0; c < SMK_NLED; c++)                 /* the buttons: on / off (no glow on this panel) */
        fm1_led[c] = nl[c];
    smk_pad_piano = 0, smk_pad_grid = 0, smk_pad_drums = 0, smk_pad_steps = 0, smk_pad_daw = 0;
    if (lnp_smk_stage) {
        lnp_smk_stage_leds();
        return;
    }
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

/* a stage pad down / up (lnp_smk_poll) */
UI_SMALL static void lnp_smk_press(uint32_t p)
{
    uint32_t i, other;
    if (LNP_SMK_TOP(p)) {                                /* a part: as a STAGE-layer key (QUANT: on its bar) */
        if (lnp_cur == LNP_NONE)
            ui_message("NO SONG");
        else if (p < lnp_scn_count())
            lnp_scene_go(p);
        else
            ui_message("NO SUCH PART");
        return;
    }
    i = p - 8u;
    if (i < NTRK) {
        other = lnp_smk_held & 0x0F00u & ~(1u << p);
        if (lnp_show && other) {                         /* SHOW: a track held + this one: its mute */
            trk[i].p[P_MUTE] = (int16_t)!trk[i].p[P_MUTE];
            lnp_smk_muted = (uint8_t)(trk[i].p[P_MUTE] ? lnp_smk_muted | 1u << i : lnp_smk_muted & ~(1u << i));
            ui_message(trk[i].p[P_MUTE] ? "TRACK MUTED" : "TRACK ON");
        } else {
            track_select(i);
        }
        ui.force = 1;
    } else if (p == LNP_SP_PUNCH) {
        lnp_punch_hold(1);
    } else if (p == LNP_SP_DROP) {
        lnp_drop_hold(1);
    } else if (p == LNP_SP_LATCH) {
        lnp_latch_tgl();
    } else if (p == LNP_SP_END && lnp_show) {
        if (song.playing)
            lnp_end_tgl();
        else
            lnp_step(1);                                 /* (stopped: the next song) */
    }
}
UI_SMALL static void lnp_smk_release(uint32_t p)
{
    if (p == LNP_SP_PUNCH && !(lnp_sbtn & 1u))           /* (FX still held in SHOW: its PUNCH goes on) */
        lnp_punch_hold(0);
    else if (p == LNP_SP_DROP && !(lnp_sbtn & 2u))
        lnp_drop_hold(0);
}

/* the pedal jack (fm1_in.pedal, 0..1023): a footswitch, its rest read at power-on, so either polarity. REH: a press
 * steps to the next part. SHOW: let go before 1 s the next part, held 1 s the next song */
#define LNP_SMK_PED_TH 300u                              /* away from the rest by this: down */
#define LNP_SMK_PED_DEB 25u                              /* ms the new state must hold */
static uint16_t lnp_smk_ped0;
static uint8_t lnp_smk_ped_ok, lnp_smk_ped_dn, lnp_smk_ped_long;
static uint32_t lnp_smk_ped_t, lnp_smk_ped_chg;
UI_SMALL static void lnp_smk_pedal(void)
{
    uint32_t v = fm1_in.pedal, dn;
    if (!lnp_smk_ped_ok) {
        if (fm1_ms < 500u)                               /* (the analog cycle settled) */
            return;
        lnp_smk_ped0 = (uint16_t)v, lnp_smk_ped_ok = 1;
        return;
    }
    dn = (v > lnp_smk_ped0 ? v - lnp_smk_ped0 : lnp_smk_ped0 - v) > LNP_SMK_PED_TH;
    if (dn == lnp_smk_ped_dn) {
        lnp_smk_ped_chg = fm1_ms;
        if (dn && lnp_show && !lnp_smk_ped_long && fm1_ms - lnp_smk_ped_t >= 1000u) {
            lnp_smk_ped_long = 1;
            lnp_step(1);                                 /* held 1 s in SHOW: the next song */
        }
        return;
    }
    if (fm1_ms - lnp_smk_ped_chg < LNP_SMK_PED_DEB)
        return;
    lnp_smk_ped_dn = (uint8_t)dn;
    if (dn) {
        lnp_smk_ped_t = fm1_ms, lnp_smk_ped_long = 0;
        if (!lnp_show)
            lnp_scene_step(1);
    } else if (lnp_show && !lnp_smk_ped_long) {
        lnp_scene_step(1);
    }
}

/* the main loop, every frame: the stage pads, the pedal (next: the faders, the pressure) */
UI_SMALL static void lnp_smk_poll(void)
{
    uint32_t st = (lnp_stage || lnp_show) != 0, hits, p, f;
    lnp_smk_pedal();
    if (!lnp_show && lnp_smk_muted) {                    /* SHOW over: the tracks it muted, back */
        for (p = 0; p < NTRK; p++)
            if ((lnp_smk_muted >> p) & 1u)
                trk[p].p[P_MUTE] = 0;
        lnp_smk_muted = 0;
    }
    if (st != lnp_smk_stage) {
        for (p = 0; p < SMK_NPAD; p++)                   /* (what was held lets go) */
            if ((lnp_smk_held >> p) & 1u)
                lnp_smk_release(p);
        lnp_smk_held = 0;
        f = irq_save();
        smk_pad_pick = st ? 0xFFFFu : 0u;
        smk_pick_hits = 0;
        irq_restore(f);
        lnp_smk_stage = (uint8_t)st;
        ui.force = 1;
    }
    if (!st)
        return;
    f = irq_save();
    hits = smk_pick_hits;
    smk_pick_hits = 0;
    irq_restore(f);
    for (p = 0; p < SMK_NPAD; p++) {
        if ((hits >> p) & 1u) {
            lnp_smk_press(p);
            lnp_smk_held |= (uint16_t)(1u << p);
        }
        if (((lnp_smk_held >> p) & 1u) && !(fm1_in.pad_st[p] & 0x80u)) {   /* (a tap within a frame: down, up) */
            lnp_smk_held &= (uint16_t)~(1u << p);
            lnp_smk_release(p);
        }
    }
}
