/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF Yei Edition 0.2: VELOCITY per synth (MENU > AUDIO > VELO SYNTH / VELO CURVE, ui_menu.c / menu_items.c).
 * How hard a key (or a MIDI note, a step, the ARP: everything reaches voice.c trk_note_on) plays on each of the five
 * synths: OFF every note at one level (127, as the Juno-106: J-106's default), SOFT (a light touch plays louder), NORMAL
 * (the velocity as it comes: the other four's default, their level up to 0.1.1), HARD (it takes a harder touch). The
 * curve gives the voice its velocity (voice_start: v->vel), so it reaches what velocity already reached on that engine
 * (the level; the accent's filter opening over 110, voice.c), after the matrix (mod_note: its VEL source keeps the key's).
 * A keyboard setting, not the preset's: kept with the settings (settings_persist.c), in favorites.factory[1][24..28] (row
 * 1 is DIGITAL's, the retired engine: only its byte 0 holds favourites, FM4_NPRESETS 8), one byte a synth, 0 = the
 * synth's default (every older setting), else the curve + 1; anything else reads as 0 */
#ifndef YEI_VELO_H
#define YEI_VELO_H
#define VELO_NSYN 5u
enum { VELO_OFF, VELO_SOFT, VELO_NORMAL, VELO_HARD, VELO_N };
#define VELO_ROW 1u                                     /* favorites.factory[VELO_ROW][VELO_AT + synth] */
#define VELO_AT 24u
static uint8_t yei_velo[VELO_NSYN];                     /* the settings' bytes, as saved */
static const uint8_t VELO_ENG[VELO_NSYN] = {ENGI_JUNO, ENGI_LADDER, ENGI_POLYMOD, ENGI_WHEEL, ENGI_DUAL};
static uint32_t velo_syn(uint32_t e)                    /* the engine's synth, VELO_NSYN: none */
{
    uint32_t s = 0;
    while (s < VELO_NSYN && VELO_ENG[s] != e)
        s++;
    return s;
}
static uint32_t velo_get(uint32_t s)                    /* synth s's curve */
{
    uint32_t c = yei_velo[s % VELO_NSYN] - 1u;
    return c < VELO_N ? c : s ? VELO_NORMAL : VELO_OFF;
}
static void velo_set(uint32_t s, uint32_t c)
{
    if (s < VELO_NSYN)
        yei_velo[s] = (uint8_t)(c < VELO_N ? c + 1u : 0u);
}
/* velocity v (1..127) through curve c: SOFT / HARD bend it by 3/4 v (127 - v) / 127 up / down (64 -> 87 / 41), the ends
 * kept; both never fall as v grows (the bend's step is under 1) */
static uint32_t velo_map(uint32_t c, uint32_t v)
{
    uint32_t b;
    if (c == VELO_OFF)
        return 127u;
    if (c == VELO_NORMAL || v - 1u >= 127u)
        return v;
    b = 3u * v * (127u - v) / 508u;
    return c == VELO_SOFT ? v + b : v - b;
}
static uint32_t velo_apply(uint32_t e, uint32_t v)
{
    uint32_t s = velo_syn(e);
    return s < VELO_NSYN ? velo_map(velo_get(s), v) : v;
}
static void velo_import(const uint8_t *row)              /* (settings_import: p's row VELO_ROW) */
{
    uint32_t s;
    for (s = 0; s < VELO_NSYN; s++)
        yei_velo[s] = row[VELO_AT + s] <= VELO_N ? row[VELO_AT + s] : 0u;
}
#endif
