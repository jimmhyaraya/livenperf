/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya (LIVEnPERF)
 * The J- engines' sound versions (editor command 103, both firmwares): a number per engine that goes up by one with
 * every change to how a stored sound plays, so that the editor can ask for an update before it moves a preset to a
 * keyboard whose engine is older. The same number means the same sound in LIVEnPERF and in the Yei Edition: a
 * firmware built from an older copy of shared/engines answers the older number. Engines by name (their numbers
 * differ between the two firmwares). 1: the Yei Edition 0.7.6. J-PRO 2 (the Yei Edition 0.7.7): FILT ENV on A's pulse
 * width (je_pro_laws.h je_pro_epwx). J-PRO 3 (the Yei Edition 0.7.9): OSC B in LO FREQ runs on, each voice at
 * its own point (PRO_LOPH), and B's saw shuts A's pulse (JE_PRO_BPW_SAW). J-PRO 4: the filter
 * bends only its feedback, as the Rev 3's (je_pro.c PRO_BACK) and the volume's attack
 * is its envelope chip's curve (je_pro_laws.h je_pro_atk: a firmware calls it from its own envelope). B on the
 * filter reaches as far in LO FREQ as at audio rate, and FILT ENV on A's pulse width goes in proportion. "GLIDE": not an engine, the firmware's glide law (je_glide.h), which every
 * engine's stored GLIDE plays with; 1: the Yei Edition 0.7.6's. */
static const struct { const char *name; uint8_t ver; } JE_SOUND_VER[] = {
    {"J-106", 1}, {"J-MINI", 1}, {"J-PRO", 4}, {"J-FISA", 1}, {"J-C80", 1},
    {"J-CZ1", 1}, {"J-B3", 1},   {"J-8", 1},   {"J-OBX", 1},  {"J-DX7", 1},
    {"GLIDE", 1},
};
