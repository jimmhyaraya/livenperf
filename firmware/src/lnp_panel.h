/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.7: a synth's panel from the list both firmwares read (shared/engines/je_<engine>_panel.h), as this
 * firmware keeps it (core.h synpanel_t): how many knobs, then three bytes a knob: its value, its section, the name
 * under it (the two by their number in shared/engines/je_panel_names.h). Included inside a synpanel_t's braces, with
 * JE_PANEL_LIST the list's file; the engine's file has defined the list's values before (those this firmware has no
 * value for: 0xFF, an empty place). The pages' titles, the switches (JE_PAD), the three letters, the long names and how
 * a value is shown (here: by its kind, lnp_ui.c lnp_panel_val) are dropped: no byte of them is built.
 * JE_SW: a group of switches, its id P_SW0 + the group's number (core.h synsw_t; the words: the engine's file).
 * LNP_PANEL_SHORT (the FM-1, Jim 2026-12-23): two bytes a knob, no name under it kept (core.h). */
#define JE_PANEL(logo, model)
#define JE_PAD(n, name, lab, f)
#define JE_SEQ(name)
#define JE_PAGE(t)
#define JE_DIAL(s, n)
#define JE_KNOB(lab, name, v, show) 1 +
#define JE_SW(lab, name, g, n, ...) 1 +
#define JE_KNOB_NONE 1 +
#if !BOARD_SMK37
#define JE_NO_WHEEL 1                    /* (the FM-1: no wheel, a group of WHEEL-MOD's would turn nothing heard) */
#endif
(uint8_t)(
#include JE_PANEL_LIST
0),
#undef JE_KNOB
#undef JE_SW
#undef JE_DIAL
#undef JE_KNOB_NONE
#define JE_KNOB(lab, name, v, show) {(uint8_t)(v),
#define JE_SW(lab, name, g, n, ...) {(uint8_t)(P_SW0 + (g)),
#if LNP_PANEL_SHORT
#define JE_DIAL(s, n) (uint8_t)(JE_N_##s | JE_NC(JE_N_##n))},
#define JE_KNOB_NONE {0xFF, 0},
#else
#define JE_DIAL(s, n) JE_N_##s, JE_N_##n},
#define JE_KNOB_NONE {0xFF, 0, 0},
#endif
{
#include JE_PANEL_LIST
}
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
