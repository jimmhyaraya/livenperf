/* SPDX-License-Identifier: GPL-3.0-only */
/* J-PRO: the original's laws, as measured on a Prophet-5 rev. 2 a note at a time (the Yei Edition's eng_polymod.c had
 * them; LIVEnPERF and the Yei Edition both sound one of its programs through these). Pure functions and constants: no
 * sound's value is read here. Each firmware keeps its own mark of which sounds follow them (the Yei: PM_LAW 3 with
 * PRO_CUTP set) and defines je_pro.c's hooks (PRO_BFILT, PRO_BPW, PRO_LORATE, PRO_LOMOD, PRO_EXPK, PRO_FATKK, PRO_FENV)
 * with these. Included after ENV_EXP and clamp are there, before je_pro.c */
#ifndef JE_PRO_LAWS_H
#define JE_PRO_LAWS_H
/* B in LO FREQ, its rate from B's FREQUENCY value (3.6 a mark of the knob, 0 .. 43), in the phase's step (97391 a Hz).
 * (0.7.9) Measured on one voice of the video: FREQUENCY 0, 0.53 Hz (Sawtooth Arpeggiator: a saw every 1.9 s); 4,
 * 1.71 Hz (Random Arpeggiator: how often its note shuts); 5.5, 3.6 Hz (Flutes' vibrato). Up to 0.7.8 the points at 3,
 * 4 and 5.5 were read on chords, where the voices' beats add up: 7 times too fast. Between the points a straight
 * line in semitones, and the same slope past 5.5: an estimate there (chosen by ear, JJ) */
static inline uint32_t je_pro_lo(int32_t t)
{
    static const uint16_t st[13] = { 32768, 34716, 36781, 38968, 41285, 43740, 46341, 49097, 52016, 55109, 58386, 61858, 65535 };
    static const int16_t K[5][2] = { {0, 0}, {110, 256}, {140, 326}, {200, 533}, {430, 1327} };   /* (the value x 10, as the sheets store 3, 4 and 5.5: 3.6 a mark; 1/16 semitones over 0.526 Hz) */
    int32_t n, i = 1;
    uint32_t m;
    t = (t < 0 ? 0 : t > 43 ? 43 : t) * 10;
    while (i < 4 && t > K[i][0])
        i++;
    n = K[i - 1][1] + (K[i][1] - K[i - 1][1]) * (t - K[i - 1][0]) / (K[i][0] - K[i - 1][0]);
    m = st[n % 192 / 16] + ((uint32_t)(st[n % 192 / 16 + 1] - st[n % 192 / 16]) * (uint32_t)(n % 16)) / 16u;
    return (uint32_t)(((uint64_t)51227u * m) >> 15) << (n / 192);
}
/* WHEEL-MOD's FREQ B with B in LO FREQ: the LFO moves B's rate r as it moves its pitch. l: 1/16 semitones */
static inline uint32_t je_pro_lomod(uint32_t r, int32_t l)
{
    static const uint16_t st[13] = { 32768, 34716, 36781, 38968, 41285, 43740, 46341, 49097, 52016, 55109, 58386, 61858, 65535 };
    int32_t n = clamp(l, -768, 768) + 768, o = n / 192, s = n % 192;
    uint32_t m = st[s / 16] + ((uint32_t)(st[s / 16 + 1] - st[s / 16]) * (uint32_t)(s % 16)) / 16u;
    uint64_t x = ((uint64_t)r * m) >> 15;
    x = o >= 4 ? x << (o - 4) : x >> (4 - o);
    return x > 0x7FFFFFFFu ? 0x7FFFFFFFu : (uint32_t)x;
}
/* B on the filter (je_pro.c PRO_BFILT's factor): 5.7 octaves at audio rate (Filter Modulation, Echo-Repeat); in LO FREQ
 * 1.8 octaves each way at POLY-MOD OSC B's most (Sawtooth and Random Arpeggiator) and the square of the amount pmb
 * (0 .. 127) under it (Flutes at 2.1 leaves no sideband on the rev. 2; between 2 and 10 an estimate) */
#define JE_PRO_BFILT_AUDIO 160
static inline int32_t je_pro_bfilt_lo(int32_t pmb) { return 50 * pmb * pmb / 16129; }
/* B on A's pulse width (PRO_BPW), per unit of B's wave at POLY-MOD OSC B's most. B's triangle: the pulse gets narrow and
 * never closes (Pulse-Width Mod on the rev. 2: 0.5 to ~0.1 and back, 0.4 of a turn). B's saw: 1.66 turns over its ramp
 * (Sawtooth Arpeggiator, a voice followed by its harmonics' nulls: the width 1/2 at the saw's start, 1/3 0.18 s on, 1/4,
 * 1/5, 1/7, shut 0.6 s on and silent the 1.3 s left of the 1.9 s). 0.7.2 took the triangle's for both, from the whole
 * chord's level, which never falls: its voices take turns. B's pulse: not measured, the triangle's */
#define JE_PRO_BPW 57
#define JE_PRO_BPW_SAW (-214)            /* (it narrows: the width goes through 1/2 just after the saw starts) */
/* FILT ENV on A's pulse width (PRO_EPWX), in 16ths of a whole turn at the envelope's most, for POLY-MOD's amount a
 * (0 .. 127). Measured on the original's Delayed Harmonic (amount 5): A's pulse stays shut for 0.52 s of the filter's
 * decay and then opens, which takes 16 turns there; at Trumpet's amount (2.4) the pulse never shuts, so one turn there
 * (measured: with more its third harmonic comes out 4 to 8 dB too loud). Between and beyond those two: ESTIMATED (an
 * eighth power through both) */
static inline int32_t je_pro_epwx(int32_t a)
{
    uint32_t q = (uint32_t)(a * a);
    q = q * q >> 12;                    /* (a / 64) ^ 4, 4096 = 1 */
    q = q * q >> 12;                    /* (a / 64) ^ 8 */
    return 16 + (int32_t)(q * 240u >> 12);
}
/* DECAY and RELEASE: the value's 0 .. 127 are 165 steps of ENV_EXP; past the table's end the same curve 16 times slower
 * (38 steps back, one block in 16: tick the part's block counter; 0: no step this block) */
static inline uint32_t je_pro_envk(uint32_t v, uint32_t tick)
{
    uint32_t i = (v & 127u) * 165u / 127u;
    return i <= 127u ? ENV_EXP[i] : tick & 15u ? 0u : ENV_EXP[i - 38u];
}
/* the filter envelope's ATTACK, x 0 .. 154 (the knob's 8.4 .. 10 past 127): the same curve 16 times slower, 39 steps back */
static inline uint32_t je_pro_fatk(int32_t x, uint32_t tick)
{
    if (x <= 127)
        return 1u + ((ENV_EXP[x & 127] * 21u) >> 6);
    return tick & 15u ? 0u : 1u + ((ENV_EXP[(x > 154 ? 154 : x) - 39] * 21u) >> 6);
}
/* the filter envelope's reach: 11.2 octaves at full, 1.12 a mark of ENV AMT (e the envelope, amt the amount in q8) */
#define JE_PRO_FENV(e, amt) ((int32_t)(((int64_t)(e) * (amt) * 191) >> 22))
/* a tick of the volume's attack: env (Q24) on its way up, step the straight attack's (2^24 / the ticks it lasts). The
 * original's envelope chip (the CEM3310's sheet) charges towards 1.3 of the top and stops at the top, as the filter's
 * envelope does here (je_pro.c PRO_FE_TOP): the same time to the top, half way in a third of it. 375 / 256: ln(1.3 / 0.3) */
static inline int32_t je_pro_atk(int32_t env, uint32_t step)
{
    if (step >= 11444224u)                      /* (under two ticks) */
        return 1 << 24;
    return env + (int32_t)(((uint64_t)(uint32_t)(21810381 - env) * (step * 375u)) >> 32);
}
#endif
