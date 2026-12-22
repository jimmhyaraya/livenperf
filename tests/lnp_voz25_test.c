/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.5: the small faults of the Auditor's sound pass inside the engines, each kept out: OPS4's INDEX falling in
 * whole steps (a buzz at the block's rate), POLYMOD's DC (a synced wave), WHEEL's key-release click in a voice given up,
 * VOICE's pop when TALK goes to 0 or VOWL jumps. Each case fork()ed; the part alone (track_render), in 2.4's numbers and
 * 2.5's beside each. Exit status: failed checks */
#include "editor_host.c"                               /* (hostsim.c and the rest: the SMK-37 links with it) */
#include <math.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#define NB 2000u
#define E 700u                                          /* the change's block */
static int32_t *y;                                      /* the part, shared with the child */
static uint32_t at;
static int fails;
static void check(int ok, const char *m) { printf("voz25: %-92s %s\n", m, ok ? "ok" : "FAIL"); fails += !ok; }
static void run(uint32_t n)
{
    for (; n-- && at < NB; at++)
        track_render(&trk[0], y + at * CTL, CTL);
}
static int32_t d2at(uint32_t j) { return abs(y[j] - 2 * y[j - 1u] + y[j - 2u]); }
static int32_t d2(uint32_t a, uint32_t b)               /* the largest second difference, blocks a .. b */
{
    int32_t m = 0;
    uint32_t j;
    for (j = a * CTL; j < b * CTL; j++)
        m = d2at(j) > m ? d2at(j) : m;
    return m;
}
static double rms(uint32_t a, uint32_t b, double *dc)
{
    double q = 0, s = 0;
    uint32_t j, n = (b - a) * CTL;
    for (j = a * CTL; j < b * CTL; j++)
        q += (double)y[j] * y[j], s += y[j];
    *dc = fabs(s / n);
    return sqrt(q / n);
}
static void go(const engine_t *e, const char *name, uint32_t note, void (*f)(track_t *, uint32_t, int), int a)
{
    pid_t p;
    int st;
    memset(y, 0, NB * CTL * sizeof *y);
    fflush(stdout);
    if (!(p = fork())) {
        uint32_t i, k;
        track_t *t = &trk[0];
        host_tracks_init();
        for (i = 0; ENGINES[i] != e; i++)
            ;
        for (k = 0; strcmp(e->presets[k].name, name); k++)
            ;
        host_preset(t, i, k);
        t->p[P_AMODE] = 0;
        at = 4;
        f(t, note, a);
        _exit(0);
    }
    waitpid(p, &st, 0);
    if (st)
        check(0, "a case ended badly");
}
static void c_hold(track_t *t, uint32_t note, int a) { (void)a; trk_note_on(t, note, 100), run(E + 600u); }
static void c_press(track_t *t, uint32_t note, int a)   /* AFTERTOUCH 40 -> 50 */
{
#if LNP_AT
    perf_at[0] = 40;
    trk_note_on(t, note, 100), run(E - 4u);
    perf_at[0] = 50 - 10 * !a;
    run(100);
#endif
}
static void c_end(track_t *t, uint32_t note, int a)     /* a: 0 nothing, 1 the voice given up, 2 the key let go */
{
    trk_note_on(t, note, 100), run(E - 4u);
    if (a == 1)
        voice_kill(&t->v[0].active ? &t->v[0] : &t->v[1]);
    else if (a == 2)
        trk_note_off(t, note);
    run(100);
}
static void c_set(track_t *t, uint32_t note, int a)     /* the parameter a >> 8 to a & 255, a chord held */
{
    static const uint8_t C[4] = {0, 7, 12, 16};
    uint32_t i, k = (uint32_t)a >> 8;
    t->p[P_VOICE] = V_POLY;
    if (k == P_E2)
        t->p[k] = 1;                                    /* (TALK: its last step, 1 -> 0) */
    for (i = 0; i < 4u; i++)
        trk_note_on(t, note + C[i], 100);
    run(E - 4u);
    t->p[k] = (int16_t)(a & 255);
    run(300);
}
int main(void)
{
    static const char *const OP[] = {"FM BASS", "FM MARIMBA", "INIT"}, *const PM[] = {"GROWL BASS", "SWEEP LEAD", "SYNC BRASS"};
    static const char *const WH[] = {"SOUL ORGAN", "GOSPEL", "JAZZ ORGAN", "HOUSE ORGN", "INIT"};
    char m[160];
    uint32_t i, j;
    y = mmap(0, NB * CTL * sizeof *y, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    for (i = 0; i < 3u; i++) {                          /* the first 100 ms: the bend at the blocks' edges over inside them
                                                         * (2.4: 32, 12, 18 dB; now 5, 0, 1) */
        double q[2] = {0, 0}, r;
        go(&ENG_OPS4, OP[i], 45, c_hold, 0);
        for (j = 5u * CTL; j < 142u * CTL; j++)
            q[j % CTL < 2u] += d2at(j);
        r = 20 * log10((q[1] / 2 + 1) / (q[0] / (CTL - 2u) + 1));
        snprintf(m, sizeof m, "OPS4 %s: a block's edge over its inside as it decays, %.1f dB", OP[i], r);
        check(r < 8, m);
    }
#if LNP_AT
    {   /* (Auditor M3: the ramp of the INDEX is enough, the pressure itself is as it was) */
        int32_t a;
        go(&ENG_OPS4, "INIT", 48, c_press, 0), a = y[E * CTL];
        go(&ENG_OPS4, "INIT", 48, c_press, 1), a = abs(y[E * CTL] - a);
        snprintf(m, sizeof m, "OPS4 INIT, AFTERTOUCH 40 -> 50: its first sample %d off", a);
        check(a < 100, m);
    }
#endif
    for (i = 0; i < 3u; i++) {                          /* (2.4: -4, -10, -18 dB) */
        double dc, r;
        go(&ENG_POLYMOD, PM[i], 45, c_hold, 0);
        r = rms(E, E + 600u, &dc);
        snprintf(m, sizeof m, "POLYMOD %s: its DC %.0f in %.0f RMS", PM[i], dc, r);
        check(r > 1000 && dc < r / 30, m);
    }
    for (i = 0; i < 5u; i++) {
        int32_t a, b, c;
        go(&ENG_DRAWBAR, WH[i], 48, c_end, 0), b = d2(E, E + 8u);
        go(&ENG_DRAWBAR, WH[i], 48, c_end, 1), a = d2(E, E + 8u);
        go(&ENG_DRAWBAR, WH[i], 48, c_end, 2), c = d2(E, E + 8u);
        snprintf(m, sizeof m, "WHEEL %s given up: step %d, held %d, the key let go %d (its click)", WH[i], a, b, c);
        check(a < 3 * b && c > 5 * b, m);
    }
    {   /* five chords, the worst: a formant's energy let go at once (2.4: 12 to 17 times its own) */
        static const struct { const char *n; int a; } V[] = {{"TALKBOX", P_E2 << 8}, {"CHOIR AAH", P_E0 << 8 | 50},
                                                             {"SOUL OOH", P_E0 << 8 | 40}, {"INIT", P_E0 << 8 | 50}};
        for (i = 0; i < 4u; i++) {
            double w = 0;
            for (j = 43; j < 63u; j += 4u) {
                int32_t a, b, c;
                go(&ENG_FORMANT, V[i].n, j, c_set, V[i].a);
                a = d2(E, E + 60u), b = d2(E - 137u, E), c = d2(E + 60u, E + 200u);
                b = c > b ? c : b;
                w = (double)a / (b + 1) > w ? (double)a / (b + 1) : w;
            }
            snprintf(m, sizeof m, "VOICE %s, %s to %d under a chord: step %.1f times its own", V[i].n,
                     V[i].a >> 8 == P_E2 ? "TALK" : "VOWL", V[i].a & 255, w);
            check(w < 2, m);
        }
    }
    printf("voz25: %d failed\n", fails);
    return fails;
}
