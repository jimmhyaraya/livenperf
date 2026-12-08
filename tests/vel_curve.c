/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 0.9 (Jim 2026-12-08, the SMK-37: "two velocities, soft or loud"): every factory preset plays one note
 * (C2 for a bass, C4 else) for 0.45 s at a ladder of velocities, through the whole mix; per velocity the level (RMS,
 * dB from the one at 127) and the brightness (the share of the energy above ~2 kHz: a one-pole high-pass, dB).
 * A step: what changes from one velocity to the next one up beyond what the ladder's other steps do (voice.c's
 * accent above 110 opens the filter: brightness jumps between 110 and 111).
 *   vel_curve [all]     (all: every preset's row; else the summary and the presets with a step)
 *   cc -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal tests/vel_curve.c -lm -o build/host/vel_curve */
#define main hostsim_main
#include "hostsim.c"
#undef main
#include <math.h>
#ifndef LNP_VEL_SMK
#define LNP_VEL_SMK 0
#endif

static const uint8_t VL[] = {20, 40, 64, 80, 96, 104, 108, 110, 111, 114, 120, 127};
#define NV (sizeof VL / sizeof VL[0])
#define I110 7u

static int is_bass(const char *n)
{
    return strstr(n, "BASS") || strstr(n, "808") || strstr(n, "ACID") || strstr(n, "REESE") || strstr(n, "WOBBLE") ||
           strstr(n, "SUB") || strstr(n, "BOOM");
}

static void render(uint32_t e, uint32_t pi, uint32_t vel, double *rms, double *hf)
{
    int32_t o[2 * CTL];
    uint32_t b, i, nb = (FS * 45u / 100u) / CTL, note = is_bass(ENGINES[e]->presets[pi].name) ? 36u : 60u;
    double lp = 0, et = 0, eh = 0, a = exp(-2.0 * M_PI * 2000.0 / FS);
    host_tracks_init();
    song.g[G_BPM] = 100;
    host_preset(&trk[0], e, pi);
    if (getenv("VC_MASTER"))                             /* (the MASTER knob: Q12, 4096 all the way up) */
        song.master_q12 = atoi(getenv("VC_MASTER"));
    if (getenv("VC_LVL"))                                /* (a lower LEVEL: under the master limiter) */
        trk[0].p[P_LEVEL] = (int16_t)atoi(getenv("VC_LVL"));
    song.sel = 0;
    for (b = 0; b < FS / CTL; b++)                       /* (the last one's tails die out) */
        mix_block(o, CTL);
    trk_note_on(&trk[0], note, vel);
    for (b = 0; b < nb; b++) {
        mix_block(o, CTL);
        for (i = 0; i < CTL; i++) {
            double x = (o[2 * i] + o[2 * i + 1]) * 0.5, h;
            lp = a * lp + (1 - a) * x;
            h = x - lp;
            et += x * x, eh += h * h;
        }
    }
    trk_note_off(&trk[0], note);
    memset(trk[0].v, 0, sizeof trk[0].v);                /* (the next preset may be another engine: no voice left) */
    *rms = 10 * log10(et / (nb * CTL) + 1e-9);
    *hf = 10 * log10(eh / (et + 1e-9) + 1e-12);
}

int main(int argc, char **argv)
{
    int all = argc > 1 && !strcmp(argv[1], "all");
    uint32_t e, pi, k, np = 0, nstep = 0, nlin = 0, nsil = 0;
    double sumr64 = 0, sumb_in = 0, sumb_jump = 0;
    for (e = 0; e < NENGINES; e++)
        for (pi = 0; pi < ENGINES[e]->npresets; pi++) {
            double r[NV], h[NV], jump, other = 0;
            for (k = 0; k < NV; k++)
                render(e, pi, VL[k], &r[k], &h[k]);
            np++;
            if (getenv("VC_ONE") && !strcmp(getenv("VC_ONE"), ENGINES[e]->presets[pi].name))   /* (one preset's ladder) */
                for (k = 0; k < NV; k++)
                    printf("  vel %3u: level %+5.1f dB, brightness %+5.1f dB (from 127's)\n", VL[k], r[k] - r[NV - 1],
                           h[k] - h[NV - 1]);
            if (r[NV - 1] < 20) {                        /* (silent at this note: a riser, a texture that waits) */
                nsil++;
                continue;
            }
            jump = h[I110 + 1] - h[I110];                /* brightness 110 -> 111 */
            for (k = 0; k + 1 < NV; k++)                 /* the largest other step of the ladder (per step) */
                if (k != I110 && fabs(h[k + 1] - h[k]) > other)
                    other = fabs(h[k + 1] - h[k]);
            sumr64 += r[NV - 1] - r[2];
            sumb_in += h[I110] - h[2];
            sumb_jump += jump;
            if (jump > 0.5 && jump > 2 * other)
                nstep++;
            if (fabs(h[NV - 1] - h[2]) < 0.5)
                nlin++;
            if (all || (jump > 0.5 && jump > 2 * other)) {
                printf("%-3u %-11s lvl(127-64) %+5.1f dB  bright 64..110 %+5.1f dB, 110->111 %+5.1f dB (other steps max %.1f)  "
                       "lvl 110->111 %+4.1f\n", e, ENGINES[e]->presets[pi].name, r[NV - 1] - r[2], h[I110] - h[2], jump,
                       other, r[I110 + 1] - r[I110]);
            }
        }
    printf("vel_curve: %u presets (%u silent on one note); a brightness step at 110->111 in %u; level 64 -> 127 "
           "%+.1f dB on average; brightness 64 -> 110 %+.1f dB, 110 -> 111 %+.1f dB on average; "
           "brightness the same 64 -> 127 in %u\n", np, nsil, nstep, sumr64 / (np - nsil), sumb_in / (np - nsil),
           sumb_jump / (np - nsil), nlin);
#if LNP_VEL_SMK
    return nstep ? 1 : 0;                                /* (the SMK-37's: no step left) */
#else
    return 0;
#endif
}
