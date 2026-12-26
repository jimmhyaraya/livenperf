/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition 0.3: the mod wheel is vibrato on every synth (voice.c track_render: J-MINI J-PRO J-FISA J-C80 a 5.5 Hz
 * sine of their own, +-50 cents at 127; J-106 its LFO, as before), through the real mix (mix_block) as
 * tests/yei_click_test.c builds it: a note (A3) held on each synth (J-MINI and J-PRO INIT, J-C80 SINE LEAD: a
 * pitch the tracker reads; J-106 and J-FISA their first), the FX sends off, the preset's own
 * LFO -> pitch off, the part's mod wheel (mw: CC1 and the SMK wheel set it) at 127 or 0; the pitch tracked by
 * autocorrelation over 46 ms windows, its swing peak to peak over a second:
 *   VIB-1  wheel 127: J-MINI .. J-C80 swing 4 .. 7.5 % (+-50 cents is 5.9 %; the window averages a little), J-106 > 1 %
 *   VIB-2  wheel 0: steady (under 0.5 %). The wheel at 0 skips the code: the goldens (tests/regress.c, yei_*_test)
 *          hold the sound as before
 *   cc -O2 -w -Ibuild/gen -Ifirmware/src -o build/host/yei_vib_test tests/yei_vib_test.c -lm */
#define JR_HOST 1                                       /* (YEI 1: core.h) */
#define main hostsim_main
#include "hostsim.c"
#undef main
#include <math.h>

static int fails;
#define CHK(ok, ...) do { printf("yei vib: "); printf(__VA_ARGS__); printf(" %s\n", (ok) ? "ok" : "FAIL"); \
                          fails += !(ok); } while (0)

static const struct { const char *name, *preset; uint32_t e; } SYN[5] = {   /* ("": the first) */
    {"J-106", "", ENGI_JUNO}, {"J-MINI", "Init", ENGI_LADDER}, {"J-PRO", "Init", ENGI_POLYMOD},
    {"J-FISA", "", ENGI_WHEEL}, {"J-C80", "Sine Lead", ENGI_DUAL},
};
static uint32_t preset_of(uint32_t e, const char *name)
{
    uint32_t i;
    for (i = 0; *name && i < ENGINES[e]->npresets; i++)
        if (!strcmp(ENGINES[e]->presets[i].name, name))
            return i;
    return 0;
}

#define NS (FS * 3 / 2)
static float buf[NS];
static int32_t o[2 * CTL];
static int busy_any(void)
{
    uint32_t p, i;
    for (p = 0; p < NPART; p++)
        for (i = 0; i < NVOICE; i++)
            if (trk[p].v[i].active)
                return 1;
    return 0;
}

/* the period (samples) of x[0..w) near p0 (0.75 .. 1.33 of it): the normalised autocorrelation's peak, interpolated */
static double yperiod(const float *x, uint32_t w, double p0)
{
    uint32_t lo = (uint32_t)(p0 * 0.75), hi = (uint32_t)(p0 * 1.33) + 1u, l, i, best = lo;
    static double c[4096];
    double bc = -1e30;
    for (l = lo - 1u; l <= hi + 1u; l++) {
        double s = 0, e = 1e-9;
        for (i = 0; i + l < w; i++) {
            s += (double)x[i] * x[i + l];
            e += (double)x[i + l] * x[i + l] + (double)x[i] * x[i];
        }
        c[l] = 2 * s / e;
        if (l >= lo && l <= hi && c[l] > bc) {
            bc = c[l];
            best = l;
        }
    }
    {
        double a = c[best - 1], b = c[best], d = c[best + 1], den = a - 2 * b + d;
        return best + (fabs(den) > 1e-12 ? fmax(-1, fmin(1, 0.5 * (a - d) / den)) : 0);
    }
}

/* synth s holding A3 with the wheel at mw: the pitch's swing (fraction, peak to peak) after 0.3 s; -1 silent */
static double yswing(uint32_t s, uint32_t mw)
{
    track_t *t = &trk[0];
    double p0 = FS / 220.0, lo = 1e9, hi = 0, en = 0;
    uint32_t i, b, k;
    for (k = 0; k < 128u; k++)
        trk_note_off(t, k);
    for (i = 0; i < 40000u && busy_any(); i++)
        mix_block(o, CTL);
    host_tracks_init();
    for (i = 0; i < NTRK; i++)
        tr_on[i] = 0;
    mg_q8 = -1;
    host_preset(t, SYN[s].e, preset_of(SYN[s].e, SYN[s].preset));
    yei_preset_x(t->p, SYN[s].e, preset_of(SYN[s].e, SYN[s].preset));
    t->p[P_DLY] = t->p[P_REV] = t->p[P_DIST] = t->p[P_CHOR] = 0;
    t->p[P_PAN] = t->p[P_LD_PIT] = 0;
    if (SYN[s].e == ENGI_WHEEL)
        t->p[FS_TAB] = 4, t->p[FS_TAB2] = t->p[FS_VIB] = 0;                               /* (J-FISA: one flute, its VIBRATO off) */
    if (SYN[s].e == ENGI_POLYMOD)
        t->p[P_E0 + 3] = 0;                             /* (J-PRO: MIXB 0, no fifth for the tracker to read) */
    t->mw = (uint8_t)mw;
    trk_note_on(t, 57, 100);
    for (b = 0; b < NS / CTL; b++) {
        mix_block(o, CTL);
        for (i = 0; i < CTL; i++)
            buf[b * CTL + i] = (float)o[2 * i] + (float)o[2 * i + 1];
    }
    for (i = 0; i < NS; i++)
        en += (double)buf[i] * buf[i];
    t->mw = 0;
    if (en < 1.0)
        return -1;
    for (i = (uint32_t)(FS * 3 / 10); i + 2048u + 600u < NS; i += 256u) {
        double p = yperiod(buf + i, 2048u, p0);
        lo = p < lo ? p : lo;
        hi = p > hi ? p : hi;
    }
    return (hi - lo) / ((hi + lo) / 2);
}

int main(void)
{
    uint32_t s;
    host_tracks_init();
    for (s = 0; s < 5u; s++) {
        double on = yswing(s, 127), off = yswing(s, 0);
        int has = !strcmp(SYN[s].name, "J-FISA") ? on < 0.01     /* (JJ: the original has no wheel, */
                : s ? on > 0.04 && on < 0.075 : on > 0.01;         /* voice.c VO_ROT_WHEEL: no vibrato from it) */
        CHK(has, "VIB-1 %-7s the wheel at 127: the pitch swings %.2f %% peak to peak", SYN[s].name, on * 100);
        CHK(off >= 0 && off < 0.005, "VIB-2 %-7s the wheel at 0: steady (%.2f %%)", SYN[s].name, off * 100);
    }
    printf("yei vib: %s (%d FAIL)\n", fails ? "FAILED" : "all ok", fails);
    return fails != 0;
}
