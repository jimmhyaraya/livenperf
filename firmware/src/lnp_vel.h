/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 1.1 (Jim 2026-12-11) GLO > VELO: one velocity curve for what is played, on both units: the SMK-37's keys
 * and pads (seq.c key_vel, ext_keys_block) and every note that comes in over MIDI (seq.c, the input loop; the FM-1's
 * own keys have no velocity: 100, as before). CURVE: LINEAR, SOFT (up fast, then slow: a light touch plays louder),
 * HARD (slow, then up: loud needs a hard hit), S (soft at both ends), FIXED (every note at MIN). MIN and MAX: the range
 * the curve gives (1..127). As played = LINEAR 1..127. Kept in the settings' side record (ui.c side_rec_t); an SMK-37
 * whose record has none takes its 0.9 KEY VELOCITY from the set (lnp_song.c, smk_vel.h VEL_*) */
/* 1.2 (Jim 2026-12-12): a curve per engine, and one for the drums. KNOB 4 picks the one the page shows and sets (it
 * opens on the selected track's: lnp_vel_poll); a note takes the one of the engine of the track it goes to
 * (vel_map_t). Factory: LINEAR 1..127 (the SMK-37: HARD, MIN per engine, below), ACID's MAX 99 (its ACCENT from 100
 * played: only a pattern's accented steps);
 * a 1.1 curve that was set becomes every engine's. Kept in the side record (vel_put2 / vel_take2: vel[4] says the
 * first engine's, for a 1.1 going back) */
#pragma once
#include <stdint.h>
#if defined(BOARD_SMK37) && BOARD_SMK37
#define VEL_SMK 1                                   /* (the SMK-37's factory curves, below) */
#else
#define VEL_SMK 0
#endif
struct track;

enum { VC_LINEAR, VC_SOFT, VC_HARD, VC_S, VC_FIXED, VC_N };
static const char *const VC_NAME[VC_N] = {"LINEAR", "SOFT", "HARD", "S", "FIXED"};
#define VEL_NE (NENGINES + 1u)                      /* the engines, then the drums */
#define VEL_DRUMS NENGINES
#define VEL_ACID_MAX 99u                            /* (ENGI_ACID's factory MAX) */
#if VEL_SMK
/* (1.2, Jim 2026-12-12: "por defecto HARD, en un nivel decente para cada engine") the SMK-37's keys: HARD, and a MIN
 * per engine from tools/velocity_engines.py (the SMK's velocity squared): played 32 about 11 dB under the top, 64
 * about 7.5 (LINEAR 1..127 gave 22 and 10). The drums as played. The FM-1 (MIDI IN only): LINEAR 1..127 */
static uint8_t vel_c[VEL_NE] = {[0 ... NENGINES - 1u] = VC_HARD},
               vel_lo[VEL_NE] = {[0 ... NENGINES - 1u] = 55u, [0] = 59u /* ANALOG */, [2] = 52u /* PHASE */,
                                 [3] = 52u /* CHIP */, [5] = 54u /* VOICE */, [7] = 55u /* WHEEL */, [9] = 49u /* FM6 */,
                                 [10] = 57u /* PHYS */, [11] = 53u /* NOISE */, [12] = 63u /* LADDER */,
                                 [13] = 57u /* POLYMOD */, [14] = 52u /* DCO */, [ENGI_ACID] = 87u, [16] = 54u /* STRINGS */,
                                 [17] = 67u /* TINE */, [18] = 43u /* CLAV */, [28] = 63u /* J-OBX: its level only */, [VEL_DRUMS] = 1u},
#else
static uint8_t vel_c[VEL_NE], vel_lo[VEL_NE] = {[0 ... VEL_NE - 1u] = 1u},
#endif
                              vel_hi[VEL_NE] = {[0 ... VEL_NE - 1u] = 127u, [ENGI_ACID] = VEL_ACID_MAX};
static uint8_t vel_ed;                              /* the curve the page shows (an engine, or VEL_DRUMS) */
#define vel_curve vel_c[vel_ed % VEL_NE]            /* (1.1's names: the page's curve) */
#define vel_min vel_lo[vel_ed % VEL_NE]
#define vel_max vel_hi[vel_ed % VEL_NE]
static uint8_t vel_side;                           /* the side record gave them (the set's 0.9 value not read) */
static void vel_all(uint32_t c, uint32_t lo, uint32_t hi)   /* every curve (a 1.1 record, the SMK's 0.9 mode) */
{
    uint32_t e;
    for (e = 0; e < VEL_NE; e++)
        vel_c[e] = (uint8_t)c, vel_lo[e] = (uint8_t)lo, vel_hi[e] = (uint8_t)hi;
}

/* the curve's height at a played velocity v (1..127), 0..126 */
static uint32_t vel_shape(uint32_t c, uint32_t v)
{
    uint32_t q = v - 1u, r = 126u - q;
    switch (c) {
    case VC_SOFT: return 126u - r * r / 126u;
    case VC_HARD: return q * q / 126u;
    case VC_S: return (3u * 126u * q * q - 2u * q * q * q) / (126u * 126u);   /* (3x^2 - 2x^3) */
    default: return q;
    }
}
/* a played velocity (1..127; 0 = a release, kept) -> the one the note gets, by curve e's */
static uint32_t vel_map_e(uint32_t e, uint32_t v)
{
    int32_t lo, hi, o;
    e %= VEL_NE, lo = vel_lo[e], hi = vel_hi[e];
    if (!v)
        return 0;
    if (v > 127u)
        v = 127u;
    if (vel_c[e] == VC_FIXED)
        return lo < 1 ? 1u : (uint32_t)lo;
    o = lo + ((hi - lo) * (int32_t)vel_shape(vel_c[e], v) + (hi >= lo ? 63 : -63)) / 126;
    return o < 1 ? 1u : o > 127 ? 127u : (uint32_t)o;
}
#define vel_map(v) vel_map_e(vel_ed, v)             /* (the page's graph) */
/* the curve of the engine a track plays (the one asked for: a sound just picked), the drums' on the drum track
 * (after core.h and engines.c; tests/lnp_vel_test.c, alone, has its own) */
#ifndef LNP_VEL_ALONE
static uint32_t vel_eng(const struct track *t) { return is_drum(t) ? VEL_DRUMS : eng_live(t->eng_req) % NENGINES; }
#else
static uint32_t vel_eng(const struct track *t);
#endif
static uint32_t vel_map_t(const struct track *t, uint32_t v) { return vel_map_e(vel_eng(t), v); }
/* the side record's bytes: VEL_MK, then CURVE, MIN, MAX; set: 1 */
#define VEL_MK 0x56u
static int vel_take(const uint8_t *b)
{
    if (b[0] != VEL_MK || b[1] >= VC_N || b[2] < 1u || b[2] > 127u || b[3] < 1u || b[3] > 127u)
        return 0;
    /* (1.2) a 1.1 curve set: every engine's; the SMK-37 starts from its factory curves (1.1 was a beta there) */
    if (!VEL_SMK && (b[1] != VC_LINEAR || b[2] != 1u || b[3] != 127u))
        vel_all(b[1], b[2], b[3]);
    vel_side = 1;
    return 1;
}
static void vel_put(uint8_t *b) { b[0] = VEL_MK, b[1] = vel_c[0], b[2] = vel_lo[0], b[3] = vel_hi[0]; }
/* (1.2) the curves per engine: VEL2_MK, their count, CURVE MIN MAX each, a sum; a record without them (1.1's, or
 * older: whatever the flash held there) leaves vel_take's */
#define VEL2_MK 0x76u
#define VEL2_LEN 104u                               /* (1.2: 68; after 1.2.3: 104, room for 32 engines; the side record 192 B) */
#define VEL2_VOL (VEL2_LEN - 3u)                    /* (2.5) its last 3: the SMK-37's volume, the last bank (vol_put); 32 engines end before */
_Static_assert(3u * VEL_NE + 3u <= VEL2_VOL, "lnp_vel.h: the curves per engine fit the side record");
static uint8_t vel_sum(const uint8_t *b, uint32_t n)
{
    uint32_t s = 0x5Au, i;
    for (i = 0; i < n; i++)
        s = (s * 31u + b[i]) & 0xFFu;
    return (uint8_t)s;
}
static void vel_put2(uint8_t *b)
{
    uint32_t e;
    b[0] = VEL2_MK, b[1] = (uint8_t)VEL_NE;
    for (e = 0; e < VEL_NE; e++)
        b[2u + 3u * e] = vel_c[e], b[3u + 3u * e] = vel_lo[e], b[4u + 3u * e] = vel_hi[e];
    b[2u + 3u * VEL_NE] = vel_sum(b, 2u + 3u * VEL_NE);
}
static int vel_take2(const uint8_t *b)
{
    uint32_t n = b[1], e;
    if (b[0] != VEL2_MK || !n || 3u * n + 3u > VEL2_LEN || b[2u + 3u * n] != vel_sum(b, 2u + 3u * n))
        return 0;
    for (e = 0; e < n; e++)
        if (b[2u + 3u * e] >= VC_N || b[3u + 3u * e] < 1u || b[3u + 3u * e] > 127u || b[4u + 3u * e] < 1u || b[4u + 3u * e] > 127u)
            return 0;
    for (e = 0; e < n; e++) {                       /* (an engine added since: its factory curve; the record's last
                                                      * one is the drums' wherever the engines end, after 1.2.3) */
        uint32_t d = e + 1u == n ? VEL_DRUMS : e;
        if (d == VEL_DRUMS || d < NENGINES)
            vel_c[d] = b[2u + 3u * e], vel_lo[d] = b[3u + 3u * e], vel_hi[d] = b[4u + 3u * e];
    }
    vel_side = 1;
    return 1;
}
