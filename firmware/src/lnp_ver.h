/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF's version under development: the one place to bump when a version starts (2.2, Auditor L6 of 2.1).
 * A release build takes its own from tools/build.py --release X.Y (LNP_VERSION "X.Y", LNP_REL X * 10 + Y). A
 * development build (no --release; a port that passes neither, as the VIBE) says "X.Y-DEV" (the splash, GLO > INFO)
 * and 100 + X * 10 + Y in INFO's last byte (lnp_bk.c lnp_on_ed_info; 7 bits: up to 127), so it is never taken for a
 * release: 122 while 2.2 is made, a 2.2 release 22 (web/editor/PROTOCOL.txt 1) */
#ifndef LNP_VER_H
#define LNP_VER_H
#define LNP_DEV_VERSION "2.6-DEV"                 /* (a literal: web/emu/build.sh reads it; tests/lnp_bk_test.c: */
#define LNP_DEV_X 2                               /* X and Y the same as its) */
#define LNP_DEV_Y 6
#define LNP_DEV_REL (100u + LNP_DEV_X * 10u + LNP_DEV_Y)
_Static_assert(LNP_DEV_X <= 9 && LNP_DEV_Y <= 9 && LNP_DEV_REL < 128u, "INFO's last byte: 7 bits");
#endif
