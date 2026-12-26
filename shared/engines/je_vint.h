/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* VINTAGE (Jim, 2026-12-24): the small differences between the voices of an analog instrument, 0..10 per sound, the same
 * in LIVEnPERF and the J Edition. 0 is not called: the sound as it was, to the sample.
 *   fixed    each voice of each part has its own tuning, cutoff and envelope speed, always the same (its circuit)
 *   a note   each note lands a little away from the last one (its age, the hosts' own count: the same in every run)
 *   drift    the tuning and the cutoff wander, each voice at its own pace, a turn in 7 to 16 s (its temperature)
 * An engine with a generator a key and not a voice (tines, strings, reeds, an organ's oscillators) takes its fixed
 * tuning by the key: the same key is always as far off. The numbers sum 0 over the eight voices: a chord is neither
 * sharper nor brighter with it.
 * Worked out once a voice a block, by the core that prepares the voices, before any is lent to the other core. It reads
 * the voice and writes nothing: no state but the hosts' block count of the part. */
#define JE_VINT_MAX 10
#define JE_VINT_KEYS 1u          /* the fixed tuning by the key */
#define JE_VINT_NOTES 2u         /* .. by the note's name: twelve oscillators, the octaves divided from them */
#define JE_VINT_STEP 4u          /* the engine reads m->pitch16 only: no drift (it would jump), whole 1/16 semitones */
#define JE_VINT_GEARS 8u         /* tonewheels: a quarter of the tuning, no drift */
/* at 10 (by ear, Jaime): cents fixed, a note's, the drift's; cutoff in 1/10 steps, the same three; envelope, % */
#ifndef JE_VINT_CENTS
#define JE_VINT_CENTS 9
#define JE_VINT_CENTS_NOTE 2
#define JE_VINT_CENTS_DRIFT 3
#define JE_VINT_CUT 45
#define JE_VINT_CUT_NOTE 12
#define JE_VINT_CUT_DRIFT 10
#define JE_VINT_ENV 20
#endif
static const int8_t JE_VINT_T[3][8] = {
    {-10, 42, -58, 26, 64, -34, 12, -42},                /* tuning, 1/64 (voice 1, a mono sound's: near true) */
    {18, -52, 36, 64, -26, -64, 44, -20},                /* cutoff */
    {-14, 48, -40, 20, -64, 60, 30, -40}                 /* envelope speed */
};
static int32_t je_vint_tri(uint32_t ph)                  /* a slow triangle, +-128 */
{
    int32_t x = (int32_t)(ph >> 23);                     /* 0..511 */
    return (x < 256 ? x : 511 - x) - 128;
}
/* voice vi of part: *q its tuning in 1/4096 semitone, *cut its cutoff in 1/256 steps (0..127 the whole range). clk: the
 * part's blocks so far (~1378 a second) */
static void je_vint(int32_t amt, uint32_t how, uint32_t part, uint32_t vi, uint32_t note, uint32_t age, uint32_t clk,
                    int32_t *q, int32_t *cut)
{
    uint32_t h = age * 0x9E3779B1u, ph = clk * (240000u + 28000u * (vi & 7u)) + vi * 0x35A7C1D3u + part * 0x5B1E9F47u;
    uint32_t kt = how & JE_VINT_KEYS ? note * 5u + note / 12u * 3u : how & JE_VINT_NOTES ? note % 12u * 5u : vi + 3u * part;
    int32_t f = JE_VINT_T[0][kt & 7u] * JE_VINT_CENTS * 2, r = how & (JE_VINT_KEYS | JE_VINT_NOTES) ? 0 : (int8_t)(h >> 24);
    int32_t d = how & (JE_VINT_STEP | JE_VINT_GEARS) ? 0 : je_vint_tri(ph);
    f = amt * (f + r * JE_VINT_CENTS_NOTE + d * JE_VINT_CENTS_DRIFT) >> 5;   /* (amt / 10 x cents x 41 / 128) */
    if (how & JE_VINT_GEARS)
        f >>= 2;
    if (how & JE_VINT_STEP)
        f = (f + 128) >> 8 << 8;
    *q = f;
    *cut = (amt * (JE_VINT_T[1][(vi + 5u * part) & 7u] * JE_VINT_CUT * 2 + (int8_t)(h >> 16) * JE_VINT_CUT_NOTE +
                   je_vint_tri(clk * (200000u + 23000u * ((vi ^ 5u) & 7u)) + vi * 0x6C1F3A55u + part * 0x2D4B9E31u) * JE_VINT_CUT_DRIFT) * 5) >> 8;   /* (/ 10 / 10 x 256 / 128) */
}
/* an envelope's step or coefficient k (Q16; ATK's step, Q24) as voice vi's circuit has it, below top */
static uint32_t je_vint_env(int32_t amt, uint32_t part, uint32_t vi, uint32_t k, uint32_t top)
{
    int32_t x = 1024 + amt * JE_VINT_T[2][(vi + 7u * part) & 7u] * JE_VINT_ENV * 16 / 1000;   /* / 10 / 64 / 100 x 1024 */
    uint32_t y = (uint32_t)(((uint64_t)k * (uint32_t)x) >> 10);
    return y > top ? top : y < 1u ? 1u : y;
}
