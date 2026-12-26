/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF: the signed arithmetic Felucca fixed in #265 (1.7.0), ported, built with strict UBSan (no exclusions):
 *   - fx.c dc_block / lowcut1 with negative input and feedback: the same values as floor division in 64 bits
 *   - je_dx7_core.c: the modulated and fed-back phase crossing INT32_MAX wraps as unsigned arithmetic; the sine LFO's
 *     negative half; velocity scaling at sensitivity 7 with a negative product
 *   - PHYS (eng_phys.c): a note renders negative samples without overflow
 * Expected values are computed here from the definitions, not copied from a render. */
#define main hostsim_main
#include "hostsim.c"
#undef main

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("lnp_signed: FAIL " __VA_ARGS__); printf("\n"); fails++; } } while (0)

static int64_t fdiv(int64_t a, int64_t b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }

int main(void)
{
    int32_t x, k;
    for (k = 0; k < 2000; k++) {                         /* dc_block: e = 64x - dc + err, d = floor(e / 4096) */
        int32_t dc = (k * 7919) % 65536 - 32768, err = (k * 31) % 4096, dc0, err0, y;
        int64_t e, d;
        x = (k * 104729) % 65536 - 32768;
        dc0 = dc, err0 = err;
        y = dc_block(x, &dc, &err);
        e = (int64_t)x * 64 - dc0 + err0, d = fdiv(e, 4096);
        CHECK(dc == dc0 + d && err == e - d * 4096 && y == x - (int32_t)fdiv(dc0 + d + 32, 64),
              "dc_block(%d) dc %d err %d", x, dc0, err0);
    }
    for (k = 0; k < 2000; k++) {                         /* lowcut1: d = floor((x - lc + err) / 64) */
        int32_t lc = (k * 7919) % 65536 - 32768, err = (k * 13) % 64, lc0, err0, y;
        int64_t e, d;
        x = (k * 104729) % 65536 - 32768;
        lc0 = lc, err0 = err;
        y = lowcut1(x, &lc, &err);
        e = (int64_t)x - lc0 + err0, d = fdiv(e, 64);
        CHECK(lc == lc0 + d && err == e - d * 64 && y == x - lc, "lowcut1(%d) lc %d err %d", x, lc0, err0);
    }
    {                                                    /* FM6: the phase past INT32_MAX, as the hardware wraps it */
        int32_t out[FM6_N], in[FM6_N], fb[2] = {100000, 100000}, ph = INT32_MAX - 100, fq = 1234;
        uint32_t i;
        for (i = 0; i < FM6_N; i++)
            in[i] = 100000;
        fm6_op_run(out, in, ph, fq, 1 << 15, 1 << 15, 0);
        for (i = 0; i < FM6_N; i++) {
            int32_t p = (int32_t)((uint32_t)ph + i * (uint32_t)fq + 100000u);
            CHECK(out[i] == fm6_sin(p), "FM6 op: sample %u (phase wrapped) %d, want %d", i, out[i], fm6_sin(p));
        }
        fm6_op_fb(out, ph, fq, 1 << 15, 1 << 15, fb, 1, 1, 0);
        fm6_op_fb(out, ph, fq, 1 << 15, 1 << 15, fb, 1, 16, 0);   /* (UBSan: no overflow on the fed-back phase) */
    }
    {
        fm6_lfo_t l;
        memset(&l, 0, sizeof l);
        l.wave = 4, l.phase = 0xC0000000u;
        CHECK(fm6_lfo_sample(&l) == (1 << 23) + fm6_sin((int32_t)(0xC0000000u >> 8)) * 256, "FM6 sine LFO, negative half");
        CHECK(fm6_scale_vel(0, 7) < 0 && fm6_scale_vel(0, 7) % 16 == 0 && fm6_scale_vel(127, 0) == 0,
              "FM6 velocity scaling, negative (%d)", fm6_scale_vel(0, 7));
    }
    {                                                    /* PHYS: negative output, no overflow */
        uint32_t b, i, neg = 0, pos = 0;
        host_tracks_init();
        host_preset(&trk[0], ENGI_PHYS, 0);
        trk_note_on(&trk[0], 60, 100);
        for (b = 0; b < 128u; b++) {
            int32_t out[CTL] = {0};
            track_render(&trk[0], out, CTL);
            for (i = 0; i < CTL; i++)
                neg += out[i] < 0, pos += out[i] > 0;
        }
        CHECK(neg && pos, "PHYS: a note both sides of zero (%u / %u)", neg, pos);
    }
    printf(fails ? "lnp_signed: FAILED\n" : "lnp_signed: ok (dc_block, lowcut1, FM6 phase / LFO / velocity, PHYS)\n");
    return fails != 0;
}
