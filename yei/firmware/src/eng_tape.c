/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition 0.5 (Jim 2026-12-20): TAPE, J-TAPE's engine, a tape-replay keyboard in the spirit of the 60s / 70s ones.
 * The engine is in the firmware; the tapes are not. They are the user's sample slots USR1 + USR2 (eng_sample.c: the
 * flash at 0xC2000..0xE9FFF the Yei never used), loaded from the Yei editor (TAPES page, the SAMPLE upload commands
 * of editor.c) one set at a time: FLUTE, STRINGS or CHOIR (tools/gen_tapes.py builds them from mellodron's tapes,
 * github.com/eduskii/mellodron; recordings by Bernie Kornowicz / Leisureland: freeware with credit, NOT GPL, so they
 * are never in the firmware or the repository: a separate download with its TAPES-LICENSE.txt). No tapes loaded: a
 * sine at the note's pitch and "NO TAPES" (ui_input.c sample_notice), as SAMPLE does with an empty slot.
 *
 * A note plays the narrowest zone of either slot that holds it (a tape per few keys, 11025 Hz IMA ADPCM, looped past
 * its 8 s as mellodron's), at its pitch through the same 2-point interpolation as SAMPLE, then the tape's ways:
 *   P_E0 WOW      slow pitch drift (~0.55 Hz, up to +-30 cents)
 *   P_E1 FLUTTER  fast pitch wobble (13 x WOW's rate, ~7 Hz, up to +-8 cents)
 *   P_E2 TONE     a one-pole low-pass (127 open); the filter envelope / LFO move it as SAMPLE's CUT
 *   P_E3 DRIVE    the playback amp's saturation
 *   P_E4 HISS     tape noise under the note (it follows the note's envelope: a key's tape only runs while held)
 *   P_E5 TUNE     +-12 semitones
 *   P_E6 DRIFT    each key's own tuning (a hash of the note: up to +-20 cents, the same every time)
 *   P_E7 -
 * A set's own level: its slot header's rsv byte (tools/gen_tapes.py: so FLUTE, STRINGS and CHOIR play as loud as each
 * other and as the other synths), Q6, 0 = 1.0 (any other upload), at most 2.0 (a sample stays under 2^16: mulq15).
 * voice: ph[0] position, ph[1] fraction Q16, ph[2] WOW / FLUTTER phase; s[0] predictor, s[1] step index, s[2] / s[3]
 * the interpolated samples, s[4] zone (0x8000 | slot << 5 | zone, as SAMPLE's), s[5] noise state, s[6] 0 playing,
 * 1 ended, 2 no tapes (the sine; ph[0] its phase), s[7] the low-pass state */

static const char *const TAPE_NAMES[1] = {"TAPES"};   /* (snd_missing: the name it says is missing) */

static uint8_t tape_lv[2];                        /* the slots' levels, Q6 (read at each note-on: an upload changes them) */

static int tape_missing(void)                     /* neither tape slot holds a usable tape */
{
    return !usr_nz[0] && !usr_nz[1 % SMP_USER_SLOTS];
}

/* the zone a note plays: the narrowest of either slot that holds it, else (a key past the tapes' range) the nearest;
 * 0xFFFF none */
static uint32_t tape_pick(uint32_t note)
{
    uint32_t k, i, zi = 0xFFFFu, width = 128u;
    for (k = 0; k < 2u; k++)
        for (i = 0; i < usr_nz[k]; i++) {
            const smp_zone_t *z = &usr_zone[k][i];
            if (note >= z->lo && note <= z->hi && (uint32_t)(z->hi - z->lo) <= width) {
                zi = 0x8000u | k << 5 | i;
                width = (uint32_t)(z->hi - z->lo);
            }
        }
    if (zi == 0xFFFFu && !tape_missing()) {
        int32_t best = 1000, d;
        for (k = 0; k < 2u; k++)
            for (i = 0; i < usr_nz[k]; i++) {
                const smp_zone_t *z = &usr_zone[k][i];
                d = (int32_t)note < z->lo ? z->lo - (int32_t)note : (int32_t)note - z->hi;
                if (d < best) {
                    best = d;
                    zi = 0x8000u | k << 5 | i;
                }
            }
    }
    return zi;
}

/* (0.5 QA JA-03/04) s[4] packs the zone (low 16 bits) and the note it was picked for (bits 16..23): LEGATO moves
 * v->note without a note-on, and the render picks the new note's tape. s[6] packs the flag (low 8 bits: 0 playing,
 * 1 ended, 2 no tapes) and the tail (x 256): what the voice was outputting when its tape restarted (retrigger, steal,
 * legato to another tape), faded out over ~10 ms on top of the new tape, so the waveform never jumps */
#define TAPE_ZI(v) ((uint32_t)(v)->s[4] & 0xFFFFu)
#define TAPE_FL(v) ((v)->s[6] & 255)
#define TAPE_TAIL(v) (((v)->s[6] - TAPE_FL(v)) / 256)
#define TAPE_SET6(v, fl, tail) ((v)->s[6] = (int32_t)(fl) + (int32_t)(tail) * 256)

static void tape_start(voice_t *v, uint32_t zi, int32_t tail)   /* the tape zi from its start */
{
    v->s[4] = (int32_t)((zi == 0xFFFFu ? 0x8000u : zi) | (uint32_t)v->note << 16);
    if (zi != 0xFFFFu) {
        uint32_t g = ((const smp_user_hdr_t *)smp_user_xip((zi >> 5) & 1u))->rsv;
        tape_lv[(zi >> 5) & 1u] = (uint8_t)(g && g <= 128u ? g : 64u);
    }
    v->ph[0] = 0;
    v->ph[1] = 0;
    v->s[0] = v->s[1] = v->s[2] = v->s[3] = 0;
    v->s[7] = 0;
    TAPE_SET6(v, zi == 0xFFFFu, clamp(tail, -32767, 32767));
}

/* (0.5 QA ED-01) a load cut short or a bad file leaves half a set: one slot only, or the two from different sets
 * (FLUTE1 + STRINGS2). The tapes still play (the nearest), but the screen says so: "HALF SET - SEE EDITOR", HALF SET */
static int tape_half(void)
{
    const smp_user_hdr_t *a, *b;
    uint32_t i;
    if (tape_missing())
        return 0;
    if (!usr_nz[0] || !usr_nz[1 % SMP_USER_SLOTS])
        return 1;
    a = (const smp_user_hdr_t *)smp_user_xip(0);
    b = (const smp_user_hdr_t *)smp_user_xip(1);
    for (i = 0; i < 8u && !(a->name[i] >= '0' && a->name[i] <= '9') && a->name[i]; i++)
        if (a->name[i] != b->name[i])
            return 1;
    return i < 8u && b->name[i] != a->name[i] && !(b->name[i] >= '0' && b->name[i] <= '9');
}

static void tape_note_on(track_t *t, voice_t *v)
{
    int32_t tail = TAPE_FL(v) == 0 ? v->s[7] + TAPE_TAIL(v) : 0;   /* a sounding tape: where its output was */
    (void)t;
    v->ph[2] = (uint32_t)v->note * 2654435761u;   /* each key's wobble starts elsewhere */
    v->s[5] = (int32_t)(0x9E3779B9u ^ (v->age * 747796405u)) | 1;
    if (tape_missing()) {                         /* the sine: its phase and filter go on (no jump) */
        if (TAPE_FL(v) != 2) {
            v->ph[0] = 0;
            v->s[7] = 0;
        }
        v->s[4] = (int32_t)(0x8000u | (uint32_t)v->note << 16);
        TAPE_SET6(v, 2, 0);
        return;
    }
    if (!v->stage || v->env_out == 0)             /* (a silent voice: nothing to carry over) */
        tail = 0;
    tape_start(v, tape_pick(v->note), tail);
}

#define TAPE_WOW_INC 53560u      /* 0.55 Hz at 44100 (2^32 * 0.55 / 44100) per sample */

/* the zone's ADPCM bytes as a real pointer into its slot (usr_zone keeps offsets rebased onto SMP_DATA, which the
 * lean build stubs to 4 bytes: indexing it is out of bounds even where the address works out) */
static const uint8_t *tape_data(uint32_t zi, const smp_zone_t *z)
{
    const uint8_t *b = smp_user_xip((zi >> 5) & 1u) + SMP_USER_DATA;
    return b + (z->off - ((uint32_t)(uintptr_t)b - (uint32_t)(uintptr_t)SMP_DATA));
}

/* sample_next() over tape_data(): one IMA ADPCM step, looping */
static inline int32_t tape_next(const uint8_t *d, const smp_zone_t *z, voice_t *v)
{
    uint32_t pos = v->ph[0], b = d[pos >> 1];
    uint32_t code = (pos & 1u) ? (b >> 4) : (b & 15u);
    int32_t step = IMA_STEP[(uint32_t)v->s[1] <= 88u ? v->s[1] : 88], vd = step >> 3;
    if (code & 4u)
        vd += step;
    if (code & 2u)
        vd += step >> 1;
    if (code & 1u)
        vd += step >> 2;
    v->s[0] = clamp(v->s[0] + ((code & 8u) ? -vd : vd), -32768, 32767);
    v->s[1] = clamp(v->s[1] + IMA_IDX[code & 7u], 0, 88);
    pos++;
    if (pos > z->le && z->looped) {
        pos = z->ls;
        v->s[0] = z->pred;
        v->s[1] = z->idx;
    }
    v->ph[0] = pos;
    return v->s[0];
}

static void tape_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    const int16_t *p = t->p;
    const smp_zone_t *z;
    uint32_t i, frac = v->ph[1], hs = (uint32_t)v->note * 2246822519u;
    /* pitch in 1/1024 semitone: WOW 127 +-0.3 st, FLUTTER 127 +-0.08 st, DRIFT 127 +-0.2 st (finer than pow2_q16's
     * 1/16 st, so a slow wow glides instead of stepping: the rest by a linear correction, 2^(x/12) ~ 1 + 0.0578 x) */
    int32_t w1024 = (sine_i(v->ph[2]) * p[P_E0] >> 15) * 307 / 127 + (sine_i(v->ph[2] * 13u) * p[P_E1] >> 15) * 82 / 127
                    + ((int32_t)(hs >> 24) - 128) * p[P_E6] / 80;
    int32_t c1024, lv, tail;
    if (TAPE_FL(v) != 2 && ((uint32_t)v->s[4] >> 16 & 255u) != v->note) {   /* LEGATO moved the note: its own tape */
        uint32_t zi = tape_pick(v->note);
        if (zi != TAPE_ZI(v))
        {
            tape_start(v, zi, TAPE_FL(v) == 0 ? v->s[7] + TAPE_TAIL(v) : 0);
            frac = 0;
        } else
            v->s[4] = (int32_t)(TAPE_ZI(v) | (uint32_t)v->note << 16);
    }
    z = smp_zone(TAPE_ZI(v));
    lv = tape_lv[(TAPE_ZI(v) >> 5) & 1u];
    tail = TAPE_TAIL(v);
    c1024 = (m->pitch16 + p[P_E5] * 16 - z->root16) * 64 + w1024;
    int32_t d16 = c1024 >> 6, rem = c1024 & 63;
    uint32_t r, stepq;
    const uint8_t *d;
    int32_t lp = 1500 + ((clamp((p[P_E2] << 8) + m->cutoff, 0, 127 << 8) * 31000) >> 15);
    int32_t drv = p[P_E3], hiss = p[P_E4];
    if (d16 < -1536 || d16 >= 576) {               /* <= 3 octaves up: bounded decode load (as SAMPLE) */
        d16 = clamp(d16, -1536, 576);
        rem = 0;
    }
    r = pow2_q16(d16);
    r += (r * (uint32_t)((rem * 237) >> 6)) >> 16;  /* (r < 2^19, x 233 at most: no overflow) */
    stepq = (uint32_t)(((uint64_t)r * z->rate) >> 16);   /* (QA JA-02: exact, no 1/256 steps) */
    v->ph[2] += TAPE_WOW_INC * n;
    if (TAPE_FL(v) == 2) {                           /* no tapes: the sine at the note's pitch + TUNE */
        smp_sine(out, n, m, p[P_E5] * 16, lp, &v->ph[0], &v->s[7]);
        return;
    }
    if (TAPE_FL(v) || !z->n) {
        v->active = 0;
        return;
    }
    d = tape_data(TAPE_ZI(v), z);
    if (v->ph[0] == 0 && v->ph[1] == 0 && v->s[3] == 0)
        v->s[3] = tape_next(d, z, v);             /* prime the interpolator */
    for (i = 0; i < n; i++) {
        int32_t s;
        frac += stepq;
        while (frac >= 65536u) {
            frac -= 65536u;
            v->s[2] = v->s[3];
            if (v->ph[0] >= z->n) {               /* (a tape without a loop: it ran out) */
                TAPE_SET6(v, 1, tail);
                v->s[3] = 0;
                frac &= 65535u;
                break;
            }
            v->s[3] = tape_next(d, z, v);
        }
        s = v->s[2] + (((v->s[3] - v->s[2]) * (int32_t)(frac >> 1)) >> 15);
        s = (s * lv) >> 6;
        if (hiss)
            s += ((int32_t)noise32(&v->s[5]) >> 20) * hiss >> 8;   /* (+-2048 x HISS / 256: 127 ~ -30 dB) */
        if (drv)
            s = softclip(s + (((s >> 2) * (drv * 150)) >> 11));
        v->s[7] += mulq15(s - v->s[7], lp);
        s = v->s[7];
        if (tail) {                               /* the restarted tape's old output, fading (~1.5 ms time constant) */
            s = clamp(s + tail, -32767, 32767);
            tail = tail * 63 / 64;
        }
        out[i] += voice_amp(s, m, i) * 2;
        if (TAPE_FL(v))
            break;
    }
    TAPE_SET6(v, TAPE_FL(v), tail);
    v->ph[1] = frac;
}

/* the presets: each a way of playing the loaded tapes (the set itself is whatever the editor loaded); INIT last */
static const preset_t TAPE_PRESETS[] = {
    /* name, {WOW, FLUTTER, TONE, DRIVE, HISS, TUNE, DRIFT, -}, {A D S R}, fenv, mono */
    {"Tape Classic", {30, 25, 100, 10, 12, 0, 40, 0}, {4, 127, 127, 40}, 0, 0, FX(0, 0, 10, 35)},
    {"Clean Tape", {0, 0, 127, 0, 0, 0, 0, 0}, {2, 127, 127, 35}, 0, 0, FX(0, 0, 0, 25)},
    {"Worn Tape", {70, 55, 80, 25, 35, 0, 80, 0}, {6, 127, 127, 45}, 0, 0, FX(0, 0, 10, 40)},
    {"Warped", {127, 60, 75, 30, 30, 0, 110, 0}, {8, 127, 127, 50}, 0, 0, FX(0, 0, 15, 45)},
    {"Dusty Shelf", {45, 40, 60, 20, 60, 0, 60, 0}, {6, 127, 127, 45}, 0, 0, FX(0, 0, 0, 30)},
    {"Bright Tape", {20, 15, 127, 15, 8, 0, 30, 0}, {2, 127, 127, 35}, 0, 0, FX(0, 0, 10, 30)},
    {"Dark Room", {30, 20, 50, 10, 15, 0, 40, 0}, {10, 127, 127, 60}, 0, 0, FX(0, 0, 10, 70)},
    {"Hall Tape", {25, 20, 95, 5, 10, 0, 35, 0}, {12, 127, 127, 70}, 0, 0, FX(0, 0, 20, 90)},
    {"Slow Swell", {30, 20, 90, 5, 10, 0, 40, 0}, {70, 127, 127, 75}, 0, 0, FX(0, 0, 15, 60)},
    {"Soft Pad", {25, 15, 70, 0, 8, 0, 30, 0}, {45, 127, 127, 80}, 0, 0, FX(0, 20, 10, 60)},
    {"Echo Tape", {35, 30, 90, 10, 12, 0, 40, 0}, {4, 127, 127, 45}, 0, 0, FX(0, 0, 55, 35)},
    {"Space Echo", {40, 30, 85, 15, 15, 0, 45, 0}, {6, 127, 127, 55}, 0, 0, FX(0, 15, 70, 60)},
    {"Chorus Tape", {25, 20, 100, 5, 8, 0, 35, 0}, {4, 127, 127, 45}, 0, 0, FX(0, 70, 10, 40)},
    {"Driven Amp", {30, 25, 95, 80, 15, 0, 40, 0}, {3, 127, 127, 40}, 0, 0, FX(0, 0, 10, 30)},
    {"Overdrive", {35, 30, 90, 127, 20, 0, 45, 0}, {3, 127, 127, 40}, 0, 0, FX(20, 0, 10, 30)},
    {"Short Notes", {25, 20, 100, 10, 10, 0, 35, 0}, {2, 92, 0, 30}, 0, 0, FX(0, 0, 15, 30)},
    {"Staccato", {20, 15, 110, 15, 8, 0, 30, 0}, {0, 84, 0, 20}, 0, 0, FX(0, 0, 10, 25)},
    {"Lead Tape", {30, 35, 110, 20, 10, 0, 30, 0}, {3, 127, 127, 35}, 0, 1, FX(0, 0, 25, 35)},
    {"Octave Up", {30, 25, 100, 10, 12, 12, 40, 0}, {4, 127, 127, 40}, 0, 0, FX(0, 0, 10, 40)},
    {"Octave Down", {30, 25, 85, 15, 12, -12, 40, 0}, {6, 127, 127, 45}, 0, 0, FX(0, 0, 10, 40)},
    {"Fifth Down", {25, 20, 90, 10, 10, -7, 35, 0}, {6, 127, 127, 45}, 0, 0, FX(0, 0, 10, 45)},
    {"Lo-Fi Radio", {40, 50, 35, 60, 45, 0, 60, 0}, {4, 127, 127, 40}, 0, 0, FX(15, 0, 0, 20)},
    {"Haunted", {127, 127, 55, 20, 40, 0, 127, 0}, {30, 127, 127, 90}, 0, 0, FX(0, 30, 40, 90)},
    {"Init", {0, 0, 127, 0, 0, 0, 0, 0}, {0, 127, 127, 30}, 0, 0, FX(0, 0, 0, 0)},
};

static const engine_t ENG_TAPE = {
    .name = "TAPE",
    .page_title = {"TAPE", "PLAY"},
    .edit = {
        {"WOW", F_PCT, 0, 127, 30, 0, 0},
        {"FLUTTER", F_PCT, 0, 127, 25, 0, 0},
        {"TONE", F_PCT, 0, 127, 100, 0, 0},
        {"DRIVE", F_PCT, 0, 127, 10, 0, 0},
        {"HISS", F_PCT, 0, 127, 12, 0, 0},
        {"TUNE", F_SEMI, -12, 12, 0, 0, 0},
        {"DRIFT", F_PCT, 0, 127, 40, 0, 0},
        {"-", F_INT, 0, 0, 0, 0, 0},
    },
    .presets = TAPE_PRESETS,
    .npresets = NELEM(TAPE_PRESETS),
    .note_on = tape_note_on,
    .render = tape_render,
    .knob = {P_E0, P_E2, P_E4, P_REL},
    .sampled = 1,
};
