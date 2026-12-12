/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 1.1 GLO > VELO (firmware/src/lnp_vel.h): LINEAR 1..127 is as played; SOFT above, HARD below, S both;
 * FIXED gives MIN; MIN / MAX the range; the side record's bytes back as written, a bad one not taken */
#include <stdio.h>
#include "../firmware/src/lnp_vel.h"
static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("lnp_vel: FAIL " __VA_ARGS__); printf("\n"); fails++; } } while (0)
int main(void)
{
    uint32_t v, ok = 1;
    uint8_t b[4] = {0};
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
    CHECK(vel_take(b) && vel_side && vel_curve == VC_HARD && vel_min == 10 && vel_max == 110, "the side record back");
    b[0] = 0xFF, vel_curve = VC_LINEAR;
    CHECK(!vel_take(b) && vel_curve == VC_LINEAR, "an older record (erased bytes): not taken");
    b[0] = VEL_MK, b[2] = 0;
    CHECK(!vel_take(b), "MIN 0: not taken");
    printf("lnp_vel: %s\n", fails ? "FAIL" : "ok");
    return fails != 0;
}
