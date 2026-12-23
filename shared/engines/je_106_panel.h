/* SPDX-License-Identifier: GPL-3.0-only */
/* Shared panels: J-106's. One list per synth, beside its engine, read by both firmwares: which knobs it has, in the
 * order of the original's panel, in pages of eight (two rows of four), the sections' names over them, and its switches.
 * No types here: each firmware defines the macros below before including the file and builds what it draws from (the
 * J Edition its yei_panel_t; LIVEnPERF a short table for the FM-1, which has no pads: there a switch is a knob of the
 * last page, and JE_PAD costs nothing).
 *
 *   JE_PANEL(logo, model)            once, first
 *   JE_PAGE(title)                   then its eight, each a JE_KNOB and its JE_DIAL, or a JE_KNOB_NONE:
 *   JE_KNOB(lab, name, VALUE, show)  lab: three letters (the bars); name: the long one; show: 0 the value as 0.0 .. 10.0,
 *                                    1 the engine's names, 2 signed, 3 signed in the engine's words
 *   JE_DIAL(section, name)           the round knob: its section (knobs side by side with the same one share its name,
 *                                    drawn once over them) and the name under it (a word of up to 7 letters)
 *   JE_KNOB_NONE                     an empty place
 *   JE_PAD(n, name, lab, FUNC)       switch n (1 ..): FUNC a name each firmware resolves to what the pad does and shows
 *   JE_SEQ(name)                     what SEQ does
 * To move a knob is to move its two lines: nothing else names a place.
 *
 * VALUE, as in this folder's contract, is never a place (P_E4, P_X3): it is the shared engine's own name (JUNO_CUTF),
 * a value both firmwares have (P_LRATE, P_GLIDE, P_LEVEL), a value that is more than one place in one of them under a
 * name of its own (J6_RANGE), or one of the unit's (JE_G_TUNE ...). A firmware that has no value for a name leaves the
 * place empty. Colours, bands, the logo's drawing and the pads' lights are each firmware's.
 * The order: UX's (23-Dec, paginas-y-pads-2.7), the original's panel from the left, the switches last and together. */
JE_PANEL("J-106", "106")
JE_PAGE("LFO DCO")
JE_KNOB("RTE", "LFO RATE", P_LRATE, 0) JE_DIAL("LFO", "RATE")
JE_KNOB("DLY", "LFO DELAY", P_LFADE, 0) JE_DIAL("LFO", "DELAY")
JE_KNOB("LFO", "DCO LFO", P_LD_PIT, 0) JE_DIAL("DCO", "LFO")
JE_KNOB("PWM", "PWM", JUNO_PWM, 0) JE_DIAL("DCO", "PWM")
JE_KNOB("PWL", "PWM LFO", J6_PWMLFO, 0) JE_DIAL("DCO", "PWM LFO")
JE_KNOB("SUB", "SUB", JUNO_SUB, 0) JE_DIAL("DCO", "SUB")
JE_KNOB("NOI", "NOISE", JUNO_NOISE, 0) JE_DIAL("DCO", "NOISE")
JE_KNOB("POR", "PORTA", P_GLIDE, 0) JE_DIAL("PORTA", "TIME")
JE_PAGE("VCF VCA")
JE_KNOB("HPF", "HPF", JUNO_HPF, 1) JE_DIAL("HPF", "FREQ")
JE_KNOB("FRQ", "FREQ", JUNO_CUTF, 0) JE_DIAL("VCF", "FREQ")
JE_KNOB("RES", "RES", JUNO_RES, 0) JE_DIAL("VCF", "RESO")
JE_KNOB("ENV", "ENV", P_ED_FLT, 0) JE_DIAL("VCF", "ENV")
JE_KNOB("LFO", "VCF LFO", P_LD_FLT, 0) JE_DIAL("VCF", "LFO")
JE_KNOB("KYB", "KYBD", JUNO_KYBD, 0) JE_DIAL("VCF", "KYBD")
JE_KNOB("LVL", "VCA LEVEL", P_LEVEL, 0) JE_DIAL("VCA", "LEVEL")
JE_KNOB_NONE
JE_PAGE("SWITCH")
JE_KNOB("RNG", "DCO RANGE", J6_RANGE, 1) JE_DIAL("DCO", "RANGE")
JE_KNOB("WAV", "DCO WAVE", JUNO_WAVE, 1) JE_DIAL("DCO", "WAVE")
JE_KNOB("VCA", "VCA MODE", JUNO_VCA, 1) JE_DIAL("VCA", "MODE")
JE_KNOB("CHO", "CHORUS", J6_CHORUS, 1) JE_DIAL("CHORUS", "MODE")
JE_KNOB_NONE
JE_KNOB_NONE
JE_KNOB_NONE
JE_KNOB_NONE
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
