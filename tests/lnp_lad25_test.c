/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ARAMAR SpA */
/* LIVEnPERF 2.5 (QA): the ladder's resonance never sings by itself as CUT opens. Every factory preset of the engines on it
 * (LADDER, POLYMOD, ACID, WAVE, SUPERSAW, LA), CUT at 86 .. 127 and its own, C2 held at velocity 110: the strongest bin
 * over 4.6 kHz holds under 8 % of the sound's energy (the whistle, 5..11 kHz at full level, held up to 99 %). With an
 * argument: every figure */
#include "editor_host.c"
#include <math.h>
#include <sys/wait.h>
#define N 4096u
static int32_t y[N];
static double whistle(uint32_t e, uint32_t k, uint32_t cp, int32_t cut, uint32_t *hz)
{
    track_t *t = &trk[0];
    double all = 1, best = 0;
    uint32_t i, b;
    host_tracks_init();
    host_preset(t, e, k);
    t->p[P_AMODE] = 0;
    if (cut >= 0)
        t->p[cp] = (int16_t)cut;
    trk_note_on(t, 36 + (t->p[P_TRANS] < 0 ? 12 : 0), 110);
    for (i = 0; i < 24000u / CTL; i++) {
        int32_t o[CTL] = {0};
        track_render(t, o, CTL);
    }
    memset(y, 0, sizeof y);
    for (i = 0; i + CTL <= N; i += CTL)
        track_render(t, y + i, CTL);
    for (i = 0; i < N; i++)
        all += (double)y[i] * y[i];
    for (b = N * 4600u / 44100u; b < N * 21000u / 44100u; b++) {
        double c = 2 * cos(2 * M_PI * b / N), s1 = 0, s2 = 0, s0, p;
        for (i = 0; i < N; i++)
            s0 = y[i] * (1 - cos(2 * M_PI * i / N)) + c * s1 - s2, s2 = s1, s1 = s0;
        p = (s1 * s1 + s2 * s2 - c * s1 * s2) * 4 / N / 3;
        if (p > best)
            best = p, *hz = b * 44100u / N;
    }
    return best / all;
}
int main(int argc, char **argv)
{
    static const struct { uint8_t e, cut; const char *n; } E[] = {
        {ENGI_LADDER, P_E5, "LADDER"}, {ENGI_POLYMOD, P_E6, "POLYMOD"}, {ENGI_ACID, P_E1, "ACID"},
        {ENGI_WAVE, P_E6, "WAVE"}, {ENGI_SUPERSAW, P_E5, "SUPERSAW"}, {ENGI_LA, P_E6, "LA"}};
    static const int8_t C[] = {-1, 86, 94, 102, 110, 127};
    uint32_t i, k, c, hz = 0;
    int fails = 0;
    (void)argv;
    for (i = 0; i < NELEM(E); i++) {
        double w = 0;
        uint32_t wk = 0, wh = 0;
        int wc = 0;
        for (k = 0; k < ENGINES[E[i].e]->npresets; k++)
            for (c = 0; c < NELEM(C); c++) {
                double v = whistle(E[i].e, k, E[i].cut, C[c], &hz);
                if (argc > 1 && v > 0.05)
                    printf("  %-8s %-10s CUT %4d: %2.0f %% at %u Hz\n", E[i].n, ENGINES[E[i].e]->presets[k].name, C[c], v * 100, hz);
                if (v > w)
                    w = v, wk = k, wc = C[c], wh = hz;
            }
        printf("lnp_lad25: %-8s worst %4.1f %% (%s, CUT %d, %u Hz) %s\n", E[i].n, w * 100, ENGINES[E[i].e]->presets[wk].name, wc, wh,
               w < 0.08 ? "ok" : "FAIL");
        fails += w >= 0.08;
    }
    return fails;
}
