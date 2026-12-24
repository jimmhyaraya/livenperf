/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF's version under development: the one place to bump when a version starts (2.2, Auditor L6 of 2.1).
 * A release build takes its own from tools/build.py --release X.Y (LNP_VERSION "X.Y", LNP_REL X * 10 + Y). A
 * development build (no --release; a port that passes neither, as the VIBE) says "X.Y-DEV" (the splash, GLO > INFO)
 * and X * 10 + Y in INFO's last byte, as the release will (lnp_bk.c lnp_on_ed_info; 7 bits). Until 2.7 it said 100 +
 * X * 10 + Y, 122 while 2.2 was made: 2.8 would be 128, past the byte, and nothing read the mark (the web app takes
 * the byte % 100, the installer goes by the identity): what tells a development build is its "-DEV" on the screen */
#ifndef LNP_VER_H
#define LNP_VER_H
#define LNP_DEV_VERSION "2.8-DEV"                 /* (a literal: web/emu/build.sh reads it; tests/lnp_bk_test.c: */
#define LNP_DEV_X 2                               /* X and Y the same as its) */
#define LNP_DEV_Y 8
#define LNP_DEV_REL (LNP_DEV_X * 10u + LNP_DEV_Y)
_Static_assert(LNP_DEV_X <= 9 && LNP_DEV_Y <= 9 && LNP_DEV_REL < 128u, "INFO's last byte: 7 bits");
#endif
