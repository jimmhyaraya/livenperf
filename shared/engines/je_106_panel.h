/* SPDX-License-Identifier: GPL-3.0-only */
/* Shared panels: J-106's. One list per synth, beside its engine, read by both firmwares: which knobs it has, in the
 * order of the original's panel, in pages of eight, and its switches. No types here: each firmware defines the macros
 * below before including the file and builds what it draws from (the J Edition its yei_panel_t; LIVEnPERF a short
 * table, a page of eight shown as two rows of four on the FM-1, which has no pads and drops JE_PAD at no cost).
 *
 *   JE_PANEL(logo, model)            once, first
 *   JE_PAGE(title)                   then its eight:
 *   JE_KNOB(lab, name, VALUE, show)  lab: three letters; show: 0 the value as 0.0 .. 10.0, 1 the engine's names,
 *                                    2 signed, 3 signed in the engine's words
 *   JE_KNOB_NONE                     an empty place
 *   JE_SEC(name, first, last)        after a page's eight, optional: a section's name over its knobs first .. last
 *   JE_PAD(n, name, lab, FUNC)       switch n (1 ..): FUNC a name each firmware resolves to what the pad does and shows
 *   JE_SEQ(name)                     what SEQ does
 *
 * VALUE, as in this folder's contract, is never a place (P_E4, P_X3): it is the shared engine's own name (JUNO_CUTF),
 * a value both firmwares have (P_LRATE, P_GLIDE, P_LEVEL), a value that is more than one place in one of them under a
 * name of its own (J6_PWM, JE_ENV_AMT), or one of the unit's (JE_G_VOLUME, JE_G_TUNE ...). Colours, bands, the logo's
 * drawing and the pads' lights are each firmware's. */
JE_PANEL("J-106", "106")
JE_PAGE("VCF")
JE_KNOB("FRQ", "FREQ", JUNO_CUTF, 0)
JE_KNOB("RES", "RES", JUNO_RES, 0)
JE_KNOB("ENV", "ENV", JE_ENV_AMT, 0)
JE_KNOB("KYB", "KYBD", JUNO_KYBD, 0)
JE_KNOB("LFO", "VCF LFO", P_LD_FLT, 0)
JE_KNOB("HPF", "HPF", JUNO_HPF, 1)
JE_KNOB("RTE", "LFO RATE", P_LRATE, 0)
JE_KNOB("DLY", "LFO DELAY", P_LFADE, 0)
JE_PAGE("DCO")
JE_KNOB("LFO", "DCO LFO", P_LD_PIT, 0)
JE_KNOB("PWM", "PWM", J6_PWM, 0)
JE_KNOB("SUB", "SUB", JUNO_SUB, 0)
JE_KNOB("NOI", "NOISE", JUNO_NOISE, 0)
JE_KNOB("INS", "INSERT", P_ITYPE, 1)
JE_KNOB("POR", "PORTA", P_GLIDE, 0)
JE_KNOB("TUN", "TUNE", JE_G_TUNE, 0)
JE_KNOB_NONE
#include "je_fx_panel.h"
JE_PAD(1, "HPF", "HPF", J6_F_HPF)
JE_PAD(2, "RANGE", "RNG", J6_F_RANGE)
JE_PAD(3, "TOUCH", "TCH", J6_F_TOUCH)
JE_PAD(4, "PULSE", "PULS", J6_F_PULSE)
JE_PAD(5, "SAW", "SAW", J6_F_SAW)
JE_PAD(6, "PWM", "PWM", J6_F_PWM)
JE_PAD(7, "ENV +/-", "ENV +/-", J6_F_ENVPOL)
JE_PAD(8, "VCA", "VCA", J6_F_VCA)
JE_PAD(9, "CHORUS OFF", "CHO OFF", J6_F_CHO0)
JE_PAD(10, "CHORUS I", "CHO I", J6_F_CHO1)
JE_PAD(11, "CHORUS II", "CHO II", J6_F_CHO2)
JE_PAD(12, "CHORUS I+II", "CHO I+II", J6_F_CHO3)
JE_PAD(13, "LFO TRIG", "LFO TRIG", J6_F_LTRIG)
JE_PAD(14, "GLIDE", "GLID", J6_F_GLIDE)
JE_PAD(15, "UNISON", "UNI", J6_F_UNI)
JE_SEQ("VIBRATO")
