/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.7: the groups of switches of a synth's panel (core.h synsw_t) from the list both firmwares read: each
 * JE_SW's lamps and their words, by the group's number. Included inside the braces of the engine's synsw_t table, with
 * JE_PANEL_LIST the list's file (lnp_panel.h reads the same list for the knobs' places) */
#define JE_PANEL(logo, model)
#define JE_PAD(n, name, lab, f)
#define JE_SEQ(name)
#define JE_PAGE(t)
#define JE_DIAL(s, n)
#define JE_KNOB(lab, name, v, show)
#define JE_KNOB_NONE
#if !BOARD_SMK37
#define JE_NO_WHEEL 1
#endif
#if LNP_PANEL_SHORT
#define JE_SW(lab, name, g, n, ...) [g] = {n, 0, 0, g##_LAB, {__VA_ARGS__}},   /* (the engine's file: its short name) */
#else
#define JE_SW(lab, name, g, n, ...) [g] = {n, 0, 0, {__VA_ARGS__}},
#endif
#include JE_PANEL_LIST
#undef JE_PANEL
#undef JE_PAD
#undef JE_SEQ
#undef JE_PAGE
#undef JE_KNOB
#undef JE_SW
#undef JE_DIAL
#undef JE_KNOB_NONE
#undef JE_NO_WHEEL
#undef JE_PANEL_LIST
