/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF 2.5: WHEEL's rotary (shared/engines/je_organ.c organ_block, organ_side) through the mix: left and right swing,
 * a mono sum as without the swing, no click as ROTR moves; OFF from FAST and SLOW is a brake: the swing slows down and
 * goes (it stopped at once), and OFF at rest is mono. cc -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal */
#define main hostsim_main
#include "hostsim.c"
#undef main
static int fails;
#define CHECK(c, ...) do { if (!(c)) fails++, printf("lnp_rotary25: FAIL "), printf(__VA_ARGS__), printf("\n"); } while (0)
#define BLK_S ((double)CTL / FS)
static track_t *T0;
static void start(uint32_t rot)
{
    uint32_t i;
    host_tracks_init();
    T0 = &trk[0];
    host_preset(T0, ENGI_DRAWBAR, 1);                    /* GOSPEL */
    memset(T0->v, 0, sizeof T0->v);
    song.sel = 0, song.master_q12 = 600;
    T0->p[P_REV] = T0->p[P_DLY] = T0->p[P_CHOR] = 0;
    T0->p[P_E7] = (int16_t)rot;
    for (i = 0; i < 3u; i++)
        trk_note_on(T0, 60u + 4u * i, 90);
}
/* a second at a time: the widest L / R, dB, in 10 ms windows; jump: the largest second difference */
static double swing(double sec, double *jump)
{
    static int32_t a1, a2;
    int32_t o[2 * CTL];
    uint32_t b, i, c = 0;
    double w = 0, l2 = 1, r2 = 1;
    for (b = 0; b < (uint32_t)(sec / BLK_S); b++) {
        mix_block(o, CTL);
        for (i = 0; i < CTL; i++) {
            double l = o[2 * i], r = o[2 * i + 1], d = fabs(l - 2.0 * a1 + a2);
            a2 = a1, a1 = o[2 * i];
            if (jump && d > *jump) *jump = d;
            l2 += l * l, r2 += r * r;
            if (++c == 441u) {
                double q = fabs(10 * log10(l2 / r2));
                w = q > w ? q : w;
                l2 = r2 = 1, c = 0;
            }
        }
    }
    return w;
}
int main(void)
{
    uint32_t from;
    double s, j0 = 0, j1 = 0, d[8];
    start(0);
    swing(1, 0);
    s = swing(1, 0);
    CHECK(s < 0.01, "OFF: mono (%.2f dB)", s);
    for (from = 1; from < 3u; from++) {
        uint32_t k;
        start(from);
        swing(1, 0);
        j0 = j1 = 0;
        swing(7, &j0);                                   /* (as long as the 7.4 s after it: the chord's tones drift) */
        s = swing(2, &j0);
        CHECK(s > 2 && s < 9, "ROTR %u: left and right (%.1f dB)", from, s);
        T0->p[P_E7] = 0;
        for (k = 0; k < 8u; k++)
            d[k] = swing(k ? 1 : 0.4, &j1);
        printf("lnp_rotary25: ROTR %u, L / R %.1f dB; OFF: %.1f %.1f %.1f %.1f %.1f %.1f %.2f %.2f\n", from, s, d[0], d[1], d[2], d[3], d[4],
               d[5], d[6], d[7]);
        CHECK(d[0] > s / 2, "OFF from %u: still turning in the first 0.4 s (%.1f of %.1f dB)", from, d[0], s);
        CHECK(d[2] < s && d[7] < 0.3, "OFF from %u: gone (%.1f, %.2f dB)", from, d[2], d[7]);
        CHECK(j1 < j0 * 1.3, "OFF from %u: no click (%.0f, turning %.0f)", from, j1, j0);
        swing(6, 0);
        s = swing(1, &j0);                               /* (the signal's own bend, stopped too: louder than at SLOW's back) */
        CHECK(s < 0.01, "OFF from %u: stopped, mono (%.2f dB)", from, s);
        j1 = 0;
        T0->p[P_E7] = (int16_t)from;
        swing(3, &j1);
        /* (ROTR is a list: voice.c PE_DIP takes the part out for 3 blocks, 49 before 2.6 too; without it 23) */
        CHECK(j1 < j0 * 2.4, "on again: no click (%.0f, turning %.0f)", j1, j0);
    }
    start(2), swing(4, 0);                               /* another sound without it: gone at once, not over it for 6 s */
    host_preset(T0, ENGI_DRAWBAR, 4), T0->p[P_REV] = T0->p[P_DLY] = T0->p[P_CHOR] = 0;
    swing(0.3, 0), s = swing(1, 0);
    CHECK(s < 0.05, "HOUSE ORGN after GOSPEL: mono (%.2f dB)", s);
    start(2), swing(4, 0), T0->p[P_E7] = 0, swing(0.1, 0), T0->p[P_E1] = 3, s = swing(0.4, 0);
    CHECK(s > 1.5, "SUB turned in the brake: it goes on (%.1f dB)", s);
    {   /* another engine under the same FILTER as it sounds: the side goes to 0 over a block, not at once (Auditor L1: 549, now 44) */
        int32_t o[2 * CTL];
        uint32_t b, i, k;
        double worst = 0, step, l0;
        for (k = 0; k < 12u; k++) {
            start(2), T0->p[P_TFLT] = -30, swing(2 + k * 0.013, 0);
            mix_block(o, CTL), l0 = o[2 * CTL - 2] - o[2 * CTL - 1];
            host_preset(T0, ENGI_FM6, 0), T0->p[P_TFLT] = -30, T0->p[P_REV] = T0->p[P_DLY] = T0->p[P_CHOR] = 0;
            for (b = 0; b < 3u; b++) {
                mix_block(o, CTL);
                for (i = 0; i < CTL; i++)
                    step = fabs((o[2 * i] - o[2 * i + 1]) - l0), worst = step > worst ? step : worst, l0 = o[2 * i] - o[2 * i + 1];
            }
        }
        printf("lnp_rotary25: WHEEL to FM6, FILTER on: the side's largest step %.0f\n", worst);
        CHECK(worst < 80, "WHEEL to FM6: the side's step %.0f", worst);
    }
    CHECK(sizeof(organ_part_t) <= sizeof(eng_arena_t) && sizeof(organ_part_t) < sizeof(bbd_t), "the arena as it was (%u)", (unsigned)sizeof(organ_part_t));
    printf("lnp_rotary25: %s\n", fails ? "FAIL" : "ok");
    return fails != 0;
}
