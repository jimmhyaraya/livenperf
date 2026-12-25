/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* CLAV (LIVEnPERF 1.1, Jim 2026-12-11: the classic engines): the funk keyboard. A struck string read by two pickups:
 * near the neck it is round (a pulse of a third), near the bridge thin (a narrow pulse); both in phase or against each
 * other (B-N: the hollow, quacky sound). A string's brightness fades after the strike (a resonant low-pass closing
 * from TONE, by velocity, at DEC's pace; MUTE the felt damping it), the snap of the hammer (a short noise), the four
 * tone switches (BRIL, TREB, MED, SOFT) and a drive.
 *   PICK  NECK, BRDG, BOTH, B-N;  FILT BRIL, TREB, MED, SOFT
 *   TONE  the brightness at the strike; DEC how fast it fades; SNAP the hammer's click; DRV the drive
 *   VELS  how much velocity brightens it; MUTE the damper (darker and shorter)
 * Voice: ph[0]; s[0], s[1] the filter; s[2] the tone switch; s[3] the DC blocker; s[4] the brightness; s[5] the snap;
 * s[6] the noise's seed. */
static const char *const N_CLAV_PK[] = {"NECK", "BRDG", "BOTH", "B-N"};
static const char *const N_CLAV_F[] = {"BRIL", "TREB", "MED", "SOFT"};

static void clav_note_on(track_t *t, voice_t *v)
{
    if (!v->env && !v->env_out) {
        v->ph[0] = 0;
        v->s[0] = v->s[1] = v->s[2] = v->s[3] = 0;
    }
    v->s[4] = 32767;
    v->s[5] = t->p[P_E4] * (int32_t)v->vel * 2;               /* the snap, Q15 */
    if (!v->s[6])
        v->s[6] = 0x6B43A9B5;
}

static void clav_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    uint32_t i, inc = m->inc, ph = v->ph[0], pk = (uint32_t)p[P_E0] & 3u, fs = (uint32_t)p[P_E1] & 3u;
    int32_t ic1 = v->s[0], ic2 = v->s[1], tl = v->s[2], hp = v->s[3], br = v->s[4], sn = v->s[5], seed = v->s[6];
    int32_t mute = p[P_E7], cut, drv = 4096 + p[P_E5] * 80;
    int32_t dk = 32767 - (60 + mute * 4) * 128 / (8 + p[P_E3]);   /* the brightness, a block: ~25 .. 420 ms */
    tsvf_t c;
    pe_rmp_t rd;                                               /* LIVEnPERF 2.2: DRV moved, a ramp (was a step) */
    uint32_t w1 = pk ? 0x14000000u : 0x55555555u;              /* LIVEnPERF (CPU): NECK, BRDG: only the pickup that is heard */
    pe_rmp(&rd, 4096 + pe_was(t, P_E5) * 80, drv);
    cut = (32 << 8) + (((p[P_E2] + p[P_E6] * (int32_t)v->vel / 127 - mute / 3) * br) >> 7) + m->cutoff +
          ((v->pitch16 - 60 * 16) << 3);
    tsvf_coef(&c, cut, 40);
    for (i = 0; i < n; i++) {
        int32_t s, y;
        if (pk < 2u) {
            s = osc_pulse(ph, inc, w1) << pk;
        } else {
            int32_t nk = osc_pulse(ph, inc, 0x55555555u), bd = osc_pulse(ph, inc, 0x14000000u);
            s = pk == 2u ? (nk + (bd << 1)) >> 1 : nk - (bd << 1);
        }
        ph += inc;
        if (sn) {
            s += mulq15((int32_t)(noise32(&seed) >> 17) - 16384, sn);
            sn -= (sn >> 6) + 1;                               /* (~1.5 ms) */
            if (sn < 0)
                sn = 0;
        }
        y = tsvf_lp(&c, s >> 1, &ic1, &ic2);
        tl += (y - tl) >> (fs == 3 ? 2 : 4);                   /* the tone switches: a one-pole's low part */
        y = fs == 0 ? y - tl + (tl >> 2) : fs == 1 ? y - (tl >> 1) : fs == 2 ? y : tl;
        hp += (y - hp) >> 9;
        y -= hp;
        y = softclip((y * pe_rmp_next(&rd)) >> 12);
        out[i] += mulq15(mulq15(y, amp_at(m, i)), VOICE_FS) * 3;
    }
    v->ph[0] = ph;
    v->s[0] = ic1;
    v->s[1] = ic2;
    v->s[2] = tl;
    v->s[3] = hp;
    v->s[4] = mulq15(br, dk);
    v->s[5] = sn;
    v->s[6] = seed;
}

static const preset_t CLAV_PRESETS[] = {
    /* name, {PICK, FILT, TONE, DEC, SNAP, DRV, VELS, MUTE}, {A D S R}, fenv, mono */
    {"FUNK CLAV", {0, 1, 90, 50, 60, 20, 40, 0}, {0, 86, 40, 14}, 0, 0, FX(0, 0, 0, 0)},
    {"BRDG CLAV", {1, 0, 100, 40, 70, 30, 30, 0}, {0, 80, 30, 12}, 0, 0, FX(0, 0, 0, 0)},
    {"QUACK CLAV", {3, 2, 96, 60, 50, 40, 50, 0}, {0, 84, 40, 14}, 0, 0, FX(0, 20, 0, 0)},
    {"MUTED CLAV", {2, 3, 70, 30, 40, 10, 40, 90}, {0, 60, 0, 8}, 0, 0, FX(0, 0, 0, 0)},
    {"INIT", {0, 1, 90, 50, 60, 20, 40, 0}, {0, 64, 127, 16}, 0, 0, FX(0, 0, 0, 0)},
    /* (LIVEnPERF after 1.2.3, Jim 2026-12-13: more factory sounds; after INIT, so the stored numbers stay) */
    {"WAH CLAV", {0, 0, 100, 50, 60, 30, 60, 0}, {0, 86, 40, 14}, 0, 0, FX(0, 0, 0, 0), XP(P_LD_FLT + 1, 40, P_LRATE + 1, 70)},
    {"SOFT CLAV", {0, 3, 60, 50, 30, 0, 40, 0}, {0, 86, 40, 16}, 0, 0, FX(0, 0, 0, 0)},
    {"DIRTY CLAV", {1, 0, 110, 40, 80, 100, 40, 0}, {0, 80, 30, 12}, 0, 0, FX(30, 0, 0, 0)},
    {"PLUCK CLAV", {2, 1, 80, 40, 70, 10, 40, 20}, {0, 70, 20, 12}, 0, 0, FX(0, 0, 0, 0)},
    {"BRIGHT CLV", {1, 0, 127, 40, 90, 20, 30, 0}, {0, 80, 30, 12}, 0, 0, FX(0, 0, 0, 0)},
    {"PHASE CLAV", {3, 1, 90, 50, 60, 20, 40, 0}, {0, 84, 40, 14}, 0, 0, FX(0, 60, 0, 0)},
    {"CLAV BASS", {0, 2, 70, 40, 50, 30, 40, 30}, {0, 70, 30, 12}, 0, 1, FX(0, 0, 0, 0), XP(P_TRANS + 1, -12)},
};

static const engine_t ENG_CLAV = {
    "CLAV", {"TONE", "STRIKE"},
    {
        {"PICK", F_ENUM, 0, 3, 0, N_CLAV_PK, 0},
        {"FILT", F_ENUM, 0, 3, 1, N_CLAV_F, 0},
        {"TONE", F_PCT, 0, 127, 90, 0, 0},
        {"DEC", F_PCT, 0, 127, 50, 0, 0},
        {"SNAP", F_PCT, 0, 127, 60, 0, 0},
        {"DRV", F_PCT, 0, 127, 20, 0, 0},
        {"VELS", F_PCT, 0, 127, 40, 0, 0},
        {"MUTE", F_PCT, 0, 127, 0, 0, 0},
    },
    CLAV_PRESETS, sizeof(CLAV_PRESETS) / sizeof(CLAV_PRESETS[0]), 0, clav_note_on, clav_render,
    0xFFE0, {P_E2, P_E3, P_E4, P_E7}, 0, 0, 0, 0, 0, 0, 0, 0,
};
