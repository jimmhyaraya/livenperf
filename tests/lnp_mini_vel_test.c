/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.7.2 (2026-12-28): J-MINI on the SMK-37, a harder key by one step is never a jump of the tone. eng_ladder.c
 * tested LNP_VEL_SMK before voice.c defined it, so it took off the FM-1's accent (all over 110) where voice.c adds the
 * SMK-37's (by degrees from 64): brighter to 110, dull at 111. Its factory sounds */
#define LNP_ATUN 1
#define LNP_VIEW 1
#define LNP_NO_CALIB 1
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "editor_host.c"
#define ENG ENGI_LADDER
#ifndef LIM
#define LIM 0.25                                        /* octaves */
#endif
static double bright(uint32_t vel)                      /* the note's first 0.3 s: its slope against its level, in Hz */
{
    static int32_t o[2 * CTL];
    double e = 1, d = 0, was = 0;
    uint32_t i, k;

    input_on(TSEL, 45, vel);
    for (k = 0; k < 13000u / CTL; k++)
        for (mix_block(o, CTL), i = 0; i < CTL; i++) {
            double x = o[2 * i];
            e += x * x, d += (x - was) * (x - was), was = x;
        }
    input_off(TSEL, 45);
    for (k = 0; k < 2u * 44100u / CTL; k++)
        mix_block(o, CTL);
    return sqrt(d / e) * 44100 / 6.2832;
}
int main(void)
{
    uint32_t k, v, i, bad = 0, n;
    double most = 0;
    harness_init();
    for (i = 0; i < 10u; i++)
        ui_frame();
    n = ENGINES[ENG]->npresets;
    for (k = 0; k < n; k++) {
        double a = 0;
        set_engine_of(TSEL, ENG);
        for (i = 0; i < 4u; i++)
            ui_frame();
        apply_preset_to(TSEL, k);
        TSEL->p[P_REV] = TSEL->p[P_DLY] = 0, TSEL->p[P_LEVEL] = 60, TSEL->p[P_VINT] = 0;
        for (i = 0; i < 4u; i++)
            ui_frame();
        for (v = 0; v < 10u; v++)                       /* (the oscillators and the LFO run free: ten keys each side of */
            a -= log2(bright(101u + v)) / 10, a += log2(bright(111u + v)) / 10;   /* 110, in turns) */
        if (fabs(a) > most)
            most = fabs(a);
        if (fabs(a) > LIM)
            bad++, printf("lnp_mini_vel: FAIL sound %u, %+.2f octaves over velocity 110\n", k, a);
    }
    printf("lnp_mini_vel: %u sounds, the largest %.3f octaves%s\n", n, most, bad ? ": FAILED" : ", all ok");
    return bad != 0;
}
