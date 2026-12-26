/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF Yei Edition 0.2: VELOCITY per synth (MENU > AUDIO > VELO SYNTH / VELO CURVE, ui_menu.c / menu_items.c).
 * How hard a key (or a MIDI note, a step, the ARP: everything reaches voice.c trk_note_on) plays on each of the synths
 * (VELO_ENG): OFF every note at one level (127, as the Juno-106: J-106's default; its pad 3, TOUCH, switches it), SOFT (a light touch plays louder), NORMAL
 * (the velocity as it comes: the other four's default, their level up to 0.1.1), HARD (it takes a harder touch). The
 * curve gives the voice its velocity (voice_start: v->vel), so it reaches what velocity already reached on that engine
 * (the level; the accent's filter opening over 110, voice.c), after the matrix (mod_note: its VEL source keeps the key's).
 * A keyboard setting, not the preset's: kept with the settings (settings_persist.c), in favorites.factory[1][24..28] (row
 * 1 is DIGITAL's, the retired engine: only its byte 0 holds favourites, FM4_NPRESETS 8), one byte a synth, 0 = the
 * synth's default (every older setting), else the curve + 1; anything else reads as 0 */
#ifndef YEI_VELO_H
#define YEI_VELO_H
/* 0.3 (JJ: "the curves don't match the keyboard's real sensitivity; the box with the minimum and the maximum, as
 * LIVEnPERF's"): each synth also has MIN and MAX, the range the curve gives (LIVEnPERF's GLO > VELO, lnp_vel.h, same
 * shapes): LINEAR (0.2's NORMAL), SOFT (up fast, then slow), HARD (slow, then up), S (soft at both ends), OFF (every note
 * at MAX). Factory, as LIVEnPERF's on the SMK-37 (tools/velocity_engines.py: the SMK's keys give low values): HARD with a
 * MIN per engine, MAX 127; J-106 OFF (the Juno-106's). MIN / MAX kept in favorites.factory[1][8..12] / [13..17], 0 = the
 * synth's default (every older setting; with a curve set in 0.2: MIN 1) */
#define VELO_NSYN 11u                                    /* (0.4: + J-CZ1, J-B3; 0.5: + J-BEAT; 0.5's J-TAPE left in 0.6) */
enum { VELO_OFF, VELO_SOFT, VELO_NORMAL, VELO_HARD, VELO_S, VELO_XSOFT, VELO_XHARD, VELO_N };   /* (the saved codes:
                                                         * append only; 0.4, JJ: EXTRA SOFT, EXTRA HARD) */
#define VELO_ROW 1u                                     /* favorites.factory[VELO_ROW][VELO_AT + synth] */
#define VELO_AT 24u
#define VELO_LO_AT 8u
#define VELO_HI_AT 13u
static uint8_t yei_velo[VELO_NSYN], yei_vlo[VELO_NSYN], yei_vhi[VELO_NSYN];   /* the settings' bytes, as saved */
static const uint8_t VELO_ENG[VELO_NSYN] = {ENGI_JUNO, ENGI_LADDER, ENGI_POLYMOD, ENGI_WHEEL, ENGI_DUAL, ENGI_PHASE, ENGI_TONE, 0xFFu /* J-BEAT, gone */, ENGI_JU8, ENGI_FM6, ENGI_OBX};   /* (0.6: J-8, J-DX7, J-OBX) */
static const uint8_t VELO_LO_DEF[VELO_NSYN] = {52u, 63u, 57u, 55u, 55u, 55u, 55u, 40u, 57u, 55u, 57u};   /* (0.5: J-BEAT 40, the hits' dynamics) */   /* (0.4: J-CZ1, J-B3 as J-FISA) */   /* (lnp_vel.h: DCO LADDER POLYMOD WHEEL; DUAL as WHEEL) */
static uint32_t velo_syn(uint32_t e)                    /* the engine's synth, VELO_NSYN: none */
{
    uint32_t s = 0;
    while (s < VELO_NSYN && VELO_ENG[s] != e)
        s++;
    return s;
}
/* (JJ, 26-Dec) the originals whose keys feel no velocity, OFF from the factory: all but J-C80 and J-DX7. Every note then at
 * VELO_FIX, the velocity their sounds' levels are set and were approved at (yei_level_test.c; over it the accent opens the
 * filter), J-106's at 127 as it always was */
#define VELO_NONE (1u << 0 | 1u << 1 | 1u << 2 | 1u << 3 | 1u << 5 | 1u << 6 | 1u << 8 | 1u << 10)
#define VELO_FIX 100u
static uint32_t velo_get(uint32_t s)                    /* synth s's curve */
{
    uint32_t c = yei_velo[s % VELO_NSYN] - 1u;
    return c < VELO_N ? c : VELO_NONE >> s % VELO_NSYN & 1u ? VELO_OFF : VELO_HARD;
}
static uint32_t velo_lo(uint32_t s);
static void velo_set(uint32_t s, uint32_t c)
{
    if (s < VELO_NSYN) {
        if (!yei_vlo[s])                                /* (the MIN in force kept: the factory's, not 0.2's 1) */
            yei_vlo[s] = (uint8_t)velo_lo(s);
        yei_velo[s] = (uint8_t)(c < VELO_N ? c + 1u : 0u);
    }
}
static uint32_t velo_lo(uint32_t s)                     /* MIN, 1..127 */
{
    uint32_t v = yei_vlo[s % VELO_NSYN];
    if (v >= 1u && v <= 127u)
        return v;
    return yei_velo[s % VELO_NSYN] ? 1u : VELO_LO_DEF[s % VELO_NSYN];   /* (QA V-02: a curve chosen in 0.2, no MIN
                                                         * saved: its full range, as it played; MENU's CURVE writes MIN) */
}
static uint32_t velo_hi(uint32_t s)                     /* MAX, 1..127 */
{
    uint32_t v = yei_vhi[s % VELO_NSYN];
    s %= VELO_NSYN;
    return v >= 1u && v <= 127u ? v : s && (VELO_NONE >> s & 1u) && velo_get(s) == VELO_OFF ? VELO_FIX : 127u;
}
static void velo_set_lo(uint32_t s, uint32_t v) { if (s < VELO_NSYN) yei_vlo[s] = (uint8_t)(v >= 1u && v <= 127u ? v : 0u); }
static void velo_set_hi(uint32_t s, uint32_t v) { if (s < VELO_NSYN) yei_vhi[s] = (uint8_t)(v >= 1u && v <= 127u ? v : 0u); }
/* the curve's height at v (1..127), 0..126 (lnp_vel.h vel_shape) */
static uint32_t velo_shape(uint32_t c, uint32_t v)
{
    uint32_t q = v - 1u, r = 126u - q;
    switch (c) {
    case VELO_SOFT: return 126u - r * r / 126u;
    case VELO_HARD: return q * q / 126u;
    case VELO_S: return (3u * 126u * q * q - 2u * q * q * q) / (126u * 126u);
    case VELO_XSOFT: return 126u - r * r * r / (126u * 126u);   /* (0.4) cubed: softer than SOFT, harder than HARD */
    case VELO_XHARD: return q * q * q / (126u * 126u);
    default: return q;
    }
}
/* velocity v (1..127) through curve c from lo to hi (OFF: hi); never falls as v grows */
static uint32_t velo_map_r(uint32_t c, uint32_t v, uint32_t lo, uint32_t hi)
{
    int32_t o;
    if (c == VELO_OFF)
        return hi;
    if (v - 1u >= 127u)
        return v;
    if (lo > hi)
        lo = hi;
    o = (int32_t)lo + ((int32_t)(hi - lo) * (int32_t)velo_shape(c, v) + 63) / 126;
    return o < 1 ? 1u : o > 127 ? 127u : (uint32_t)o;
}
static uint32_t velo_map(uint32_t c, uint32_t v) { return velo_map_r(c, v, 1u, 127u); }   /* (the full range) */
static uint32_t velo_apply(uint32_t e, uint32_t v)
{
    uint32_t s = velo_syn(e);
    if (e == ENGI_TONE && velo_get(s) == VELO_OFF)      /* (an organ's level never heeds it; how fast a key's nine contacts */
        return velo_map_r(VELO_HARD, v, VELO_LO_DEF[6], 127u);      /* close does, as on the original: je_b3.c) */
    return s < VELO_NSYN ? velo_map_r(velo_get(s), v, velo_lo(s), velo_hi(s)) : v;
}
/* where synth s's bytes are, as an index into rows VELO_ROW (0..31) and VELO_ROW2 (32..63): the first five as 0.3
 * (MIN 8.., MAX 13.., CURVE 24..); 0.4's two in bytes no one used (MIN 18 19, MAX 20 21, CURVE 29 30) */
/* (0.5) J-BEAT (synth 7) in the last three free bytes: MIN 22, MAX 23, CURVE 31; its BEND has no byte (the drums
 * take no bend: voice.c), BEND_DEF always. Row VELO_ROW2's bytes 8..11 held 0.5's J-TAPE (synth 8, left in 0.6):
 * left alone (a 0.5 keyboard may hold J-TAPE's there). (0.6) J-8, J-DX7, J-OBX (synths 8 9 10): four bytes each from
 * 12: MIN, MAX, CURVE, BEND. (FM6's favourites are its bytes 0..7, the retired DIGITAL's stars at each import too:
 * settings_persist.c) */
#define VELO_ROW2 12u                                   /* (ENGI_FM6's row) */
static uint32_t velo_at_lo(uint32_t s) { return s < 5u ? VELO_LO_AT + s : s < 7u ? 18u + s - 5u : s == 7u ? 22u : 44u + 4u * (s - 8u); }
static uint32_t velo_at_hi(uint32_t s) { return s < 5u ? VELO_HI_AT + s : s < 7u ? 20u + s - 5u : s == 7u ? 23u : 45u + 4u * (s - 8u); }
static uint32_t velo_at_crv(uint32_t s) { return s < 5u ? VELO_AT + s : s < 7u ? 29u + s - 5u : s == 7u ? 31u : 46u + 4u * (s - 8u); }
static uint32_t velo_at_bend(uint32_t s) { return s < 7u ? 1u + s : s == 9u ? 51u : 0u; }   /* 0: none (J-BEAT; J-8, J-OBX: in their sounds) */
#define VELO_BEND_AT 1u
#define BEND_DEF 2u
static uint8_t yei_bend[VELO_NSYN];
static uint32_t bend_get(uint32_t s)
{
    uint32_t v = yei_bend[s % VELO_NSYN];
    return v >= 1u && v <= 12u ? v : BEND_DEF;
}
static void bend_set(uint32_t s, uint32_t v) { if (s < VELO_NSYN && velo_at_bend(s)) yei_bend[s] = (uint8_t)(v >= 1u && v <= 12u ? v : 0u); }
static uint32_t bend_semis(uint32_t e, uint32_t def)    /* engine e's range (another engine: def, the channel's) */
{
    uint32_t s = velo_syn(e);
    return e == ENGI_JU8 || e == ENGI_OBX ? 12u : s < VELO_NSYN ? bend_get(s) : def;   /* (J-8's: the sound's own, eng_ju8.c J8_BVCO; J-OBX's: NARROW) */
}
#define VELO_B(f, i) (f)[(i) < 32u ? VELO_ROW : VELO_ROW2][(i) & 31u]
static void velo_import(const uint8_t (*f)[32])          /* (settings_import: p's favourites rows) */
{
    uint32_t s, bi;
    for (s = 0; s < VELO_NSYN; s++) {
        bi = velo_at_bend(s);
        yei_bend[s] = bi && VELO_B(f, bi) <= 12u ? VELO_B(f, bi) : 0u;
        yei_velo[s] = VELO_B(f, velo_at_crv(s)) <= VELO_N ? VELO_B(f, velo_at_crv(s)) : 0u;
        yei_vlo[s] = VELO_B(f, velo_at_lo(s)) <= 127u ? VELO_B(f, velo_at_lo(s)) : 0u;
        yei_vhi[s] = VELO_B(f, velo_at_hi(s)) <= 127u ? VELO_B(f, velo_at_hi(s)) : 0u;
    }
}
static void velo_export(uint8_t (*f)[32])                /* (the settings' bytes for the save) */
{
    uint32_t s;
    for (s = 0; s < VELO_NSYN; s++) {
        VELO_B(f, velo_at_crv(s)) = yei_velo[s];
        VELO_B(f, velo_at_lo(s)) = yei_vlo[s];
        VELO_B(f, velo_at_hi(s)) = yei_vhi[s];
        if (velo_at_bend(s))
            VELO_B(f, velo_at_bend(s)) = yei_bend[s];
    }
}
#endif
