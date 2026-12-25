/* SPDX-License-Identifier: GPL-3.0-only */
/* LADDER's oscillator 2 interval (1.4.1, Jim 2026-12-14): WAV2's bits above the wave set oscillator 2 at 0, +7, +12,
 * -12, +19, +24 semitones from oscillator 1 (DTN 0: in tune with it); 0..3 as before (the wave alone, no interval).
 * Measured as the phase advance of oscillators 1 and 2 over one block (ladder_render). Exit status: failed checks. */
#define main hostsim_main
#include "hostsim.c"
#undef main
static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("ladder_iv: FAIL " __VA_ARGS__); printf("\n"); fails++; } } while (0)
int main(void)
{
    static const int8_t IV[6] = {0, 7, 12, -12, 19, 24};
    static int32_t out[64];
    track_t t;
    voice_t v;
    vmod_t m;
    uint32_t w, k;
    memset(&t, 0, sizeof t);
    t.p[P_E3] = 100;                                     /* OSC2 on, DTN 0 */
    t.p[P_E5] = 100;
    for (k = 0; k < 6u; k++)
        for (w = 0; w < 4u; w++) {
            double r, want = pow(2.0, IV[k] / 12.0);
            memset(&v, 0, sizeof v);
            memset(&m, 0, sizeof m);
            m.pitch16 = 60 * 16;
            m.inc = pitch_inc((uint32_t)m.pitch16);
            m.shape = 64 << 8;
            t.p[P_E1] = (int16_t)(w + 4u * k);
            ladder_note_on(&t, &v);
            v.ph[1] = v.ph[0] = 0;
            ladder_render(&t, &v, out, 8, &m);              /* (8 samples: the phase never wraps) */
            r = (double)v.ph[1] / (double)v.ph[0];
            CHECK(fabs(1200.0 * log2(r / want)) < 2.0, "WAV2 %u (%s): oscillator 2 %+d semitones (ratio %.4f, want %.4f)",
                  (unsigned)(w + 4u * k), ENG_LADDER.edit[1].names[w + 4u * k], IV[k], r, want);
        }
    CHECK(ENG_LADDER.edit[1].max == 23 && !strcmp(ENG_LADDER.edit[1].names[3], "PLS") &&
              !strcmp(ENG_LADDER.edit[1].names[8], "SAW+12"), "WAV2: 0..23, 0..3 the waves as before");
    printf("ladder_iv: %s (%d failures)\n", fails ? "FAIL" : "ok", fails);
    return fails != 0;
}
