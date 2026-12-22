/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.5: PHASE's bend (DCW) followed the envelope once a block, a step in the wave each 0.73 ms (the Auditor's
 * sound pass, G2 and M7): a tic on a release, on a note repeated over itself and on a voice given up, grain in an attack
 * and a release. Every preset, notes 36 45 48 60; the part's output (track_render), no effects. The numbers at 2ea1cc9d
 * beside each. Exit status: failed checks */
#define main hostsim_main
#include "hostsim.c"
#undef main
#include <math.h>
static int fails;
static void check(int ok, const char *m) { printf("phase25: %-96s %s\n", m, ok ? "ok" : "FAIL"); fails += !ok; }
#define NB 1700u
static int32_t y[NB * CTL];
static uint32_t at;
static track_t *const T = &trk[0];
static uint32_t phs;                                    /* PHASE's number */
static void run(uint32_t n)
{
    while (n-- && at < NB)
        track_render(T, y + CTL * at++, CTL);
}
static void load(uint32_t p)
{
    static int32_t o[2u * CTL];
    uint32_t i;
    memset(T->v, 0, sizeof T->v);
    host_tracks_init();
    host_preset_req(T, phs, p);
    T->p[P_DLY] = T->p[P_REV] = T->p[P_CHOR] = T->p[P_AMODE] = 0;
    T->p[P_VOICE] = V_POLY, T->p[P_GLIDE] = 0;
    song.sel = 0;
    perf_at[0] = 0;
    for (i = 0; i < 12u; i++)
        mix_block(o, CTL);
    at = 0;
}
static double db(double x) { return 20 * log10(x + 1e-9); }
static double rms(uint32_t a, uint32_t b)
{
    double q = 0;
    uint32_t j;
    for (j = a; j < b; j++)
        q += (double)y[j] * y[j];
    return sqrt(q / (b - a));
}
/* the event's first sample against the same voice's without it, dB on the sound's RMS */
enum { EV_OFF, EV_AGAIN, EV_KILL, EV_AT, EV_N };
static double jump(uint32_t p, uint32_t note, uint32_t ev)
{
    static track_t keep;
    int32_t a;
    uint32_t i;
    double r;
    load(p);
    if (ev == EV_AT)
        perf_at[0] = 40, T->p[P_AT] = (int16_t)LNP_AT_PACK(5, LNP_AT_SHAPE, 63);
    trk_note_on(T, note, 100);
    run(344);
    r = rms((at - 138u) * CTL, at * CTL);
    keep = *T;
    run(1);
    a = y[(at - 1u) * CTL];
    *T = keep;
    switch (ev) {
    case EV_OFF: trk_note_off(T, note); break;
    case EV_AGAIN: trk_note_on(T, note, 100); break;
    case EV_AT: perf_at[0] = 50; break;
    default:
        for (i = 0; i < NVOICE; i++)
            if (T->v[i].active)
                voice_kill(&T->v[i]);
    }
    run(1);
    return db(fabs((double)y[(at - 1u) * CTL] - a)) - db(r + 1);
}
/* the second difference at the blocks' edges over the median place inside them, dB (0: no grain) */
static double grain(uint32_t a, uint32_t b)
{
    double q[CTL] = {0}, x;
    uint32_t i, j;
    for (i = a; i < b; i++)
        for (j = 0; j < CTL; j++) {
            const int32_t *s = y + i * CTL + j;
            q[j] += fabs((double)s[0] - 2.0 * s[-1] + s[-2]);
        }
    x = (q[0] + q[1]) / 2;
    for (i = 3; i < CTL; i++)
        for (j = i; j > 2u && q[j] < q[j - 1u]; j--) {
            double t = q[j];
            q[j] = q[j - 1u], q[j - 1u] = t;
        }
    return db((x + 1e-3) / (q[17] + 1e-3));
}
static int32_t most(uint32_t a, uint32_t b, int d)      /* the largest second difference (d) or value, blocks a .. b */
{
    int32_t m = 0, x;
    uint32_t j;
    for (j = a * CTL; j < b * CTL; j++) {
        x = abs(d ? y[j] - 2 * y[j - 1u] + y[j - 2u] : y[j]);
        m = x > m ? x : m;
    }
    return m;
}
int main(void)
{
    static const char *const EV[] = {"let go", "again over itself", "given up", "pressed harder"};
    static const uint8_t NOTE[] = {36, 45, 48, 60};
    char m[160];
    uint32_t p, k, ev, i;
    for (phs = 0; ENGINES[phs] != &ENG_PHASE; phs++)
        ;
    for (p = 0; p < ENG_PHASE.npresets; p++)            /* 2ea1cc9d: up to +7.5, +10.1, +7.4, -9.7 dB; now -21, -23, -67, -38 */
        for (ev = 0; ev < EV_N; ev++) {
            double w = -999;
            for (k = 0; k < sizeof NOTE; k++)
                w = fmax(w, jump(p, NOTE[k], ev));
            snprintf(m, sizeof m, "%s: a note %s: its first sample's jump %.0f dB on the sound", ENG_PHASE.presets[p].name, EV[ev],
                     w < -99 ? -99 : w);
            check(w < -15, m);
        }
    for (p = 0; p < ENG_PHASE.npresets; p++) {          /* (ATK and REL long: the amplitude's own ramp has no corners) */
        double a = -999, r = -999;
        for (k = 0; k < sizeof NOTE; k++) {             /* 2ea1cc9d: 12 .. 34 dB and 14 .. 31 dB */
            load(p);
            T->p[P_ATK] = 60, T->p[P_REL] = 60;
            run(4);
            trk_note_on(T, NOTE[k], 100), run(1000);
            trk_note_off(T, NOTE[k]), run(300);
            a = fmax(a, grain(5, 143)), r = fmax(r, grain(1004, 1200));
        }
        snprintf(m, sizeof m, "%s: the blocks' edges over their inside: attack %.1f dB, release %.1f dB",
                 ENG_PHASE.presets[p].name, a, r);
        check(a < 8 && r < 8, m);
    }
    for (p = 0; p < 8u; p++) {                          /* the bend from none to full and back, in a block: the wave
                                                         * swept, no step (2ea1cc9d: 1.0 .. 2.0 x its peak) */
        int32_t a, b;
        if (p == 3u || p == 5u)                         /* (DSIN: its second sine as short as a sample near DCW 0;
                                                         * RSAW: its window's own edge) */
            continue;
        load(ENG_PHASE.npresets - 1u);                  /* INIT */
        T->p[P_E0] = (int16_t)p, T->p[P_E1] = 0, T->p[P_E2] = 0, T->p[P_E3] = 127, T->p[P_E4] = 0;
        T->p[P_ATK] = 0, T->p[P_SUS] = 0, T->p[P_DEC] = 24, T->p[P_REL] = 30;
        run(4);
        for (i = 0; i < 60u; i++) {
            trk_note_on(T, 45, 100), run(9 + i % 5u);
            if (i & 1u)
                trk_note_off(T, 45), run(5);
        }
        a = most(5, at, 0), b = most(5, at, 1);
        snprintf(m, sizeof m, "%s struck again and again, ENV full: step %d, peak %d", N_PD_WAVE[p], b, a);
        check(a > 5000 && b < a / 2, m);
    }
    for (p = 0; p < ENG_PHASE.npresets; p++) {          /* (QA S25-01) let go 20 ms, then again: the block of the hit not
                                                         * much rougher than the sound just after (PD RESO: a chirp) */
        double w = 0;
        if (ENG_PHASE.presets[p].e[0] < 5)
            continue;
        for (k = 0; k < sizeof NOTE; k++)
            for (i = 0; i < 24u; i++) {
                uint32_t h;
                load(p);
                trk_note_on(T, NOTE[k], 100), run(548u + i), trk_note_off(T, NOTE[k]), run(27);
                h = at, trk_note_on(T, NOTE[k], 100), run(120);
                w = fmax(w, (double)most(h, h + 1u, 1) / (most(h + 2u, h + 120u, 1) + 1));
            }
        snprintf(m, sizeof m, "%s: again 20 ms after: its first block %.2f x the sound's own steps", ENG_PHASE.presets[p].name, w);
        check(w < 3.2, m);                               /* (2ea1cc9d 2.6, the attack itself; b9c31b5c 4.0) */
    }
    {   /* a bend that stands still: bit for bit as before */
        uint32_t h = 2166136261u, j;
        for (p = 0; p < ENG_PHASE.npresets; p++) {
            load(p);
            T->p[P_E3] = 0, T->p[P_ED_FLT] = T->p[P_ED_SHP] = T->p[P_LD_FLT] = T->p[P_LD_SHP] = 0;
            trk_note_on(T, 48, 60), run(300), trk_note_off(T, 48), run(100);
            for (j = 0; j < at * CTL; j++)
                h = (h ^ (uint32_t)y[j]) * 16777619u;
        }
        snprintf(m, sizeof m, "ENV 0, a bend that stands still: the eleven presets as they were (%08x)", h);
        check(h == 0x9AF105FDu, m);                     /* (2.4.1: FOLD BASS / LEAD REL 46; 0xFA1C53BD with the RELs before) */
    }
    {   /* a note on a free voice: nothing of the voice's last bend */
        static int32_t z[40u * CTL];
        static track_t keep;
        uint32_t bad = 0;
        for (p = 0; p < ENG_PHASE.npresets; p++) {
            load(p);
            T->p[P_REL] = 0;
            trk_note_on(T, 72, 127), run(200), trk_note_off(T, 72), run(200);
            keep = *T;
            trk_note_on(T, 48, 100), run(40);
            memcpy(z, y + (at - 40u) * CTL, sizeof z);
            *T = keep;
            bad += T->v[0].active;
            memset(T->v, 0, sizeof T->v);
            trk_note_on(T, 48, 100), run(40);
            bad += memcmp(z, y + (at - 40u) * CTL, sizeof z) != 0;
        }
        snprintf(m, sizeof m, "a note on a free voice as on one never played (%u of 11 differ)", bad);
        check(!bad, m);
    }
    printf("phase25: %d failed\n", fails);
    return fails;
}
