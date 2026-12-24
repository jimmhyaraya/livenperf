/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya (LIVEnPERF)
 * The J- engines' sound versions (editor command 102, both firmwares): a number per engine that goes up by one with
 * every change to how a stored sound plays, so that the editor can ask for an update before it moves a preset to a
 * keyboard whose engine is older. The same number means the same sound in LIVEnPERF and in the Yei Edition: a
 * firmware built from an older copy of shared/engines answers the older number. Engines by name (their numbers
 * differ between the two firmwares). 1: the Yei Edition 0.7.6. */
static const struct { const char *name; uint8_t ver; } JE_SOUND_VER[] = {
    {"J-106", 1}, {"J-MINI", 1}, {"J-PRO", 1}, {"J-FISA", 1}, {"J-C80", 1},
    {"J-CZ1", 1}, {"J-B3", 1},   {"J-8", 1},   {"J-OBX", 1},  {"J-DX7", 1},
};
