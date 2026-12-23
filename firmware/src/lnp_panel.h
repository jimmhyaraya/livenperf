/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.7: a synth's panel from the list both firmwares read (shared/engines/je_<engine>_panel.h), as this
 * firmware keeps it: the pages' titles, each knob's value and its section and the name under it. Included inside a
 * synpanel_t's braces, with JE_PANEL_LIST the list's file; the engine's file has defined the list's values before (those
 * this firmware has no value for: 0xFF, an empty place). The switches (JE_PAD), the three letters and the long names
 * are dropped here: no byte of them is built. */
#define JE_PANEL(logo, model)
#define JE_PAD(n, name, lab, f)
#define JE_SEQ(name)
#define JE_PAGE(t) t,
#define JE_KNOB(lab, name, v, show)
#define JE_DIAL(s, n)
#define JE_KNOB_NONE
{
#include JE_PANEL_LIST
},
#undef JE_PAGE
#undef JE_KNOB
#undef JE_DIAL
#undef JE_KNOB_NONE
#define JE_PAGE(t)
#define JE_KNOB(lab, name, v, show) {(uint8_t)(v), show,
#define JE_DIAL(s, n) s, n},
#define JE_KNOB_NONE {0xFF, 0, 0, 0},
{
#include JE_PANEL_LIST
}
#undef JE_PANEL
#undef JE_PAD
#undef JE_SEQ
#undef JE_PAGE
#undef JE_KNOB
#undef JE_DIAL
#undef JE_KNOB_NONE
#undef JE_PANEL_LIST
