/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 1.1 GLO > VELO (firmware/src/lnp_vel.h): LINEAR 1..127 is as played; SOFT above, HARD below, S both;
 * FIXED gives MIN; MIN / MAX the range; the side record's bytes back as written, a bad one not taken.
 * 1.2: a curve per engine and the drums': ACID's MAX 99 from the factory; one set leaves the others; a 1.1 record's
 * curve set becomes every engine's (its default leaves the factory's); the curves' bytes back, a bad sum not taken */
#include <stdio.h>
#include <string.h>
#define NENGINES 23u                                    /* (core.h's: after 1.2.3, OPS4 19 .. SUPERSAW 22) */
#define ENGI_OPS4 19u
#define ENGI_ACID 15u
#define LNP_VEL_ALONE 1
#include "../firmware/src/lnp_vel.h"
static uint32_t vel_eng(const struct track *t) { return t ? 0u : VEL_DRUMS; }   /* (lnp_pages.c's: not here) */
static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("lnp_vel: FAIL " __VA_ARGS__); printf("\n"); fails++; } } while (0)
int main(void)
{
    uint32_t v, ok = 1, e;
    uint8_t b[4] = {0}, b2[VEL2_LEN];
    vel_ed = 0;
#if VEL_SMK
    CHECK(vel_c[0] == VC_HARD && vel_lo[0] == 59u && vel_map_e(0, 64) > 64u && vel_map_e(0, 127) == 127u &&
          vel_map_e(ENGI_ACID, 127) == 99u && vel_c[VEL_DRUMS] == VC_LINEAR && vel_map_e(VEL_DRUMS, 1) == 1u,
          "1.2 SMK factory: HARD with a MIN per engine (ANALOG 59), ACID's MAX 99, the drums as played");
    vel_all(VC_LINEAR, 1, 127), vel_hi[ENGI_ACID] = VEL_ACID_MAX;   /* (the rest: from LINEAR) */
#endif
    CHECK(vel_map_e(ENGI_ACID, 127) == 99u && vel_map_e(ENGI_ACID, 1) == 1u && vel_map_e(0, 127) == 127u &&
          vel_map_e(VEL_DRUMS, 127) == 127u, "1.2 factory: ACID's MAX 99, the others and the drums 1..127");
    for (v = 1; v <= 127u; v++)
        ok &= vel_map(v) == v;
    CHECK(ok && vel_map(0) == 0, "LINEAR 1..127: as played, 0 kept");
    vel_curve = VC_SOFT;
    CHECK(vel_map(64) > 64 && vel_map(1) == 1 && vel_map(127) == 127, "SOFT: above the line (64 -> %u)", vel_map(64));
    vel_curve = VC_HARD;
    CHECK(vel_map(64) < 64 && vel_map(1) == 1 && vel_map(127) == 127, "HARD: under the line (64 -> %u)", vel_map(64));
    vel_curve = VC_S;
    CHECK(vel_map(32) < 32 && vel_map(96) > 96 && vel_map(127) == 127, "S: soft at both ends (32 -> %u, 96 -> %u)",
          vel_map(32), vel_map(96));
    for (ok = 1, v = 2; v <= 127u; v++)
        ok &= vel_map(v) >= vel_map(v - 1u);
    CHECK(ok, "S: never down");
    vel_curve = VC_LINEAR, vel_min = 40, vel_max = 100;
    CHECK(vel_map(1) == 40 && vel_map(127) == 100 && vel_map(64) == 70, "MIN 40 MAX 100 (64 -> %u)", vel_map(64));
    vel_min = 120, vel_max = 20;
    CHECK(vel_map(1) == 120 && vel_map(127) == 20, "MIN over MAX: the other way round");
    vel_curve = VC_FIXED, vel_min = 90;
    CHECK(vel_map(5) == 90 && vel_map(127) == 90 && vel_map(0) == 0, "FIXED: MIN, a release kept");
    vel_curve = VC_HARD, vel_min = 10, vel_max = 110;
    vel_put(b);
    vel_curve = VC_LINEAR, vel_min = 1, vel_max = 127, vel_side = 0;
    CHECK(vel_take(b) && vel_side && (VEL_SMK ? vel_curve == VC_LINEAR : vel_curve == VC_HARD && vel_min == 10 && vel_max == 110),
          "the side record back (1.2, the SMK-37: taken, its curve not used)");
    b[0] = 0xFF, vel_curve = VC_LINEAR;
    CHECK(!vel_take(b) && vel_curve == VC_LINEAR, "an older record (erased bytes): not taken");
    b[0] = VEL_MK, b[2] = 0;
    CHECK(!vel_take(b), "MIN 0: not taken");

    vel_all(VC_LINEAR, 1, 127), vel_hi[ENGI_ACID] = VEL_ACID_MAX;   /* (1.2) the factory's */
    vel_ed = 9, vel_curve = VC_SOFT, vel_min = 20;      /* FM6's */
    CHECK(vel_map_e(9, 1) == 20u && vel_map_e(0, 1) == 1u && vel_map_e(VEL_DRUMS, 64) == 64u,
          "1.2: FM6's curve set, ANALOG's and the drums' as they were");
    vel_put2(b2);
    vel_all(VC_LINEAR, 1, 127);
    CHECK(vel_take2(b2) && vel_c[9] == VC_SOFT && vel_lo[9] == 20u && vel_hi[ENGI_ACID] == VEL_ACID_MAX && vel_c[0] == VC_LINEAR,
          "1.2: the curves per engine back from the side record");
    b2[5] ^= 1u;
    vel_all(VC_LINEAR, 1, 127);
    CHECK(!vel_take2(b2) && vel_c[9] == VC_LINEAR, "1.2: a wrong sum: not taken");
    {                                                   /* (after 1.2.3) 1.2.3's record, 19 engines then the drums */
        uint32_t k, m = 20u;
        b2[0] = VEL2_MK, b2[1] = (uint8_t)m;
        for (k = 0; k < m; k++)
            b2[2u + 3u * k] = VC_LINEAR, b2[3u + 3u * k] = (uint8_t)(10u + k), b2[4u + 3u * k] = 127u;
        b2[2u + 3u * m] = vel_sum(b2, 2u + 3u * m);
        vel_all(VC_HARD, 1, 127);
        CHECK(vel_take2(b2) && vel_lo[18] == 28u && vel_lo[VEL_DRUMS] == 29u && vel_c[ENGI_OPS4] == VC_HARD &&
                  vel_lo[ENGI_OPS4] == 1u,
              "1.2.3's curves: the drums' (its last) to the drums, an engine added since at its factory curve");
    }
    memset(b2, 0xFF, sizeof b2);
    CHECK(!vel_take2(b2), "1.2: erased bytes (a 1.1 record): not taken");
    vel_all(VC_LINEAR, 1, 127), vel_hi[ENGI_ACID] = VEL_ACID_MAX;
    b[0] = VEL_MK, b[1] = VC_LINEAR, b[2] = 1, b[3] = 127;
    CHECK(vel_take(b) && vel_hi[ENGI_ACID] == VEL_ACID_MAX, "1.2: a 1.1 record at its default: the factory's kept");
    b[1] = VC_HARD, b[2] = 10;
    for (ok = vel_take(b), e = 0; e < VEL_NE; e++)
        ok &= VEL_SMK ? vel_lo[e] == 1u : vel_c[e] == VC_HARD && vel_lo[e] == 10u && vel_hi[e] == 127u;
    CHECK(ok, "1.2: a 1.1 curve set: every engine's and the drums' (the SMK-37: its own curves kept)");
    printf("lnp_vel: %s\n", fails ? "FAIL" : "ok");
    return fails != 0;
}
