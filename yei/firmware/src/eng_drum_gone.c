/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* The Yei without J-BEAT (JJ, 25-Dec): the electronic drums leave the keyboard. ENGINES keeps the place, 10, empty: a
 * sound or a project saved with J-BEAT is silent and says "NO J-BEAT", it never plays as another synth. Below, what
 * Felucca's drum grid takes from eng_drum.c, so its code compiles; drum_track is always 0 here, so the compiler leaves
 * that code out */
YEI_GONE(ENG_DRUM);
enum { DV_KICK, DV_SNARE, DV_CLAP, DV_HATC, DV_HATO, DV_TOM, DV_RIM, DV_BELL };
static const uint8_t DRUM_LANE_NOTE[NLANE] = {36, 38, 39, 42, 46, 45, 37, 56};
static uint8_t drum_mute[NPART];
static const char *drum_lane_name(const track_t *t, uint32_t l) { (void)t; (void)l; return "-"; }
static const char *drum_lane_abbr(const track_t *t, uint32_t l) { (void)t; (void)l; return "-"; }
static uint32_t drum_lane(uint32_t note) { (void)note; return 0; }
static uint32_t step_lanes(const step_t *s) { return s->hit; }
static uint32_t step_accents(const step_t *s) { return s->acc & s->hit; }
static void step_to_grid(step_t *s) { (void)s; }           /* (an older project's drum steps stay as they were saved) */
