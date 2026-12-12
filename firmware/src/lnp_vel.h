/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 1.1 (Jim 2026-12-11) GLO > VELO: one velocity curve for what is played, on both units: the SMK-37's keys
 * and pads (seq.c key_vel, ext_keys_block) and every note that comes in over MIDI (seq.c, the input loop; the FM-1's
 * own keys have no velocity: 100, as before). CURVE: LINEAR, SOFT (up fast, then slow: a light touch plays louder),
 * HARD (slow, then up: loud needs a hard hit), S (soft at both ends), FIXED (every note at MIN). MIN and MAX: the range
 * the curve gives (1..127). As played = LINEAR 1..127. Kept in the settings' side record (ui.c side_rec_t); an SMK-37
 * whose record has none takes its 0.9 KEY VELOCITY from the set (lnp_song.c, smk_vel.h VEL_*) */
#pragma once
#include <stdint.h>

enum { VC_LINEAR, VC_SOFT, VC_HARD, VC_S, VC_FIXED, VC_N };
static const char *const VC_NAME[VC_N] = {"LINEAR", "SOFT", "HARD", "S", "FIXED"};
static uint8_t vel_curve = VC_LINEAR, vel_min = 1u, vel_max = 127u;
static uint8_t vel_side;                           /* the side record gave them (the set's 0.9 value not read) */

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
/* a played velocity (1..127; 0 = a release, kept) -> the one the note gets */
static uint32_t vel_map(uint32_t v)
{
    int32_t lo = vel_min, hi = vel_max, o;
    if (!v)
        return 0;
    if (v > 127u)
        v = 127u;
    if (vel_curve == VC_FIXED)
        return lo < 1 ? 1u : (uint32_t)lo;
    o = lo + ((hi - lo) * (int32_t)vel_shape(vel_curve, v) + (hi >= lo ? 63 : -63)) / 126;
    return o < 1 ? 1u : o > 127 ? 127u : (uint32_t)o;
}
/* the side record's bytes: VEL_MK, then CURVE, MIN, MAX; set: 1 */
#define VEL_MK 0x56u
static int vel_take(const uint8_t *b)
{
    if (b[0] != VEL_MK || b[1] >= VC_N || b[2] < 1u || b[2] > 127u || b[3] < 1u || b[3] > 127u)
        return 0;
    vel_curve = b[1], vel_min = b[2], vel_max = b[3];
    vel_side = 1;
    return 1;
}
static void vel_put(uint8_t *b) { b[0] = VEL_MK, b[1] = vel_curve, b[2] = vel_min, b[3] = vel_max; }
