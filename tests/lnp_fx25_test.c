/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.5: the smaller clicks of the Auditor's sound pass over the effects, each kept out: LOWCUT and OUTPUT MONO
 * switched under a sound, INSERT's LEVEL, DEPTH and FDBK turned, STAGE's (and the pedal's) MUTE, the master FILTER on a
 * hot mix, PUNCH ECHO held while the BPM moves, a PUNCH WOBBLE / FLANGER / OCT UP right after a LOOP held long. As
 * tests/lnp_snd24_test.c: each case fork()ed, at NPH points of the sound's turn; a click = the largest second
 * difference in the window after the change (the sines' own: 2 to 20). The numbers at 2ea1cc9d beside each. argv[1]
 * (any): no bounds, the numbers alone. Exit status: failed checks */
#include "editor_host.c"                               /* (hostsim.c and the rest: SMK links too) */
#include <math.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#define NB 3400u
#define NPH 12u
static int32_t *y;                                      /* the output's left channel (or USB's), shared with the child */
static uint32_t at, ph;
static int fails, usbo;
static void check(int ok, const char *m) { printf("fx25: %-94s %s\n", m, ok ? "ok" : "FAIL"); fails += !ok; }
static void run(uint32_t n)
{
    static int32_t o[2u * CTL];
    uint32_t i;
    while (n-- && at < NB) {
        mix_block(o, CTL);
        for (i = 0; i < CTL; i++)
            y[at * CTL + i] = usbo ? usb_out[2u * i] : o[2u * i];
        at++;
    }
}
static int32_t d2(uint32_t a, uint32_t b)               /* blocks a .. b */
{
    int32_t m = 0;
    uint32_t j;
    for (j = a * CTL; j < b * CTL; j++) {
        int32_t d = y[j] - 2 * y[j - 1u] + y[j - 2u];
        d = d < 0 ? -d : d;
        m = d > m ? d : m;
    }
    return m;
}
static int32_t pk(uint32_t a, uint32_t b)
{
    int32_t m = 0;
    uint32_t j;
    for (j = a * CTL; j < b * CTL; j++)
        m = y[j] > m ? y[j] : -y[j] > m ? -y[j] : m;
    return m;
}
static void sine(track_t *t)
{
    host_preset(t, 0, 5);
    t->p[P_E0] = 3, t->p[P_E1] = t->p[P_E2] = t->p[P_E3] = 0, t->p[P_ED_FX] = 0, t->p[P_E4] = 127;
    t->p[P_E5] = t->p[P_E6] = t->p[P_ED_FLT] = t->p[P_ATK] = 0, t->p[P_SUS] = 127, t->p[P_REL] = 60;
    t->p[P_DIST] = t->p[P_CHOR] = t->p[P_DLY] = t->p[P_REV] = t->p[P_PAN] = 0;
    t->p[P_VOICE] = V_POLY, t->p[P_LEVEL] = 90;
}
#define E 700u                                          /* the change's block */
static int32_t arg[5];
static void c_out(void)                                 /* arg: 0 LOWCUT, 1 MONO, 2 the MUTE; from; to; USB FULL */
{
    volatile uint8_t *v = arg[0] == 0 ? &fx_lowcut : arg[0] == 1 ? &fx_mono : &lnp_mute;
    sine(&trk[0]);
    if (arg[0] == 1)
        trk[0].p[P_PAN] = -40;
    usbo = arg[3], usb_full_now = (uint8_t)arg[3];
    *v = (uint8_t)arg[1];
    trk_note_on(&trk[0], 45, 100);
    run(E - 20u + ph), at = E;
    *v = (uint8_t)arg[2];
    run(120);
}
static void c_ins(void)                                 /* arg: the TYPE, the value, from, to */
{
    track_t *t = &trk[0];
    sine(t);
    t->p[P_ITYPE] = (int16_t)arg[0], t->p[P_IMIX] = 127, t->p[P_IA] = arg[0] < IT_CRUSH ? 0 : 40;
    t->p[P_IB] = arg[0] < IT_CRUSH ? 127 : 96, t->p[P_IC] = arg[0] < IT_CRUSH ? 96 : 60;
    t->p[arg[1]] = (int16_t)arg[2];
    trk_note_on(t, 45, 100);
    run(E - 60u + 5u * ph), at = E;
    t->p[arg[1]] = (int16_t)arg[3];
    run(120);
}
static void c_echo(void)                                /* the BPM a step up, a step a 40 blocks, ECHO held */
{
    uint32_t k;
    sine(&trk[0]);
    song.g[G_BPM] = 120;
    trk_note_on(&trk[0], 45, 100);
    run(E), at = 0;
    punch.req = PX_ECHO;
    run(E - 20u + ph), at = E;
    for (k = 0; k < 6u; k++)
        song.g[G_BPM]++, run(40);
}
/* LOOP 4 (REVERSE: arg[1]) held 1.1 s and more, while a second voice comes and goes (the past is not the present), then
 * at once the effect arg[0]: E = where that starts, the time held swept over the ring's round */
static void c_after(void)
{
    sine(&trk[0]);
    song.g[G_BPM] = 120;
    trk_note_on(&trk[0], 45, 100);
    run(200);
    punch.req = (int8_t)arg[1];
    run(600);
    trk[0].p[P_LEVEL] = 40;                             /* (the span not recorded: louder than what sounds now) */
    run(400u + 14u * ph), at = E;                       /* 72 x 14 blocks: once round the ring */
    punch.req = (int8_t)arg[0];
    run(120);
}
/* the largest d2 over blocks E + a .. E + b, over np phases */
static int32_t worst(void (*f)(void), uint32_t np, uint32_t a, uint32_t b)
{
    int32_t w = 0, d;
    int st;
    for (ph = 0; ph < np; ph++) {
        pid_t p;
        memset(y, 0, NB * CTL * sizeof *y);
        fflush(stdout);
        if (!(p = fork())) {
            at = 0;
            host_tracks_init();
            f();
            _exit(0);
        }
        waitpid(p, &st, 0);
        if (st)
            check(0, "a case ended badly");
        d = d2(E + a, E + b);
        w = d > w ? d : w;
    }
    return w;
}
static int32_t go(void (*f)(void), int32_t a, int32_t b, int32_t c, int32_t d)
{
    arg[0] = a, arg[1] = b, arg[2] = c, arg[3] = d;
    return worst(f, NPH, 1, 100);                       /* (the block after E: the limiter's delay) */
}
/* the master FILTER alone on a sine of peak a and frequency hz at both sides: the output's error against the same at a
 * tenth of it, the largest over a second, in 1/1000 of the peak */
static double filt(int32_t v, double hz, double a)
{
    static int32_t l[CTL], r[CTL], s[400 * CTL];
    uint32_t b, i, k;
    double w = 0;
    for (k = 0; k < 2u; k++) {
        double g = k ? a : a > 100000 ? 100000 : a / 10;
        memset(&djf, 0, sizeof djf);
        song.g[G_FILT] = (int16_t)v;
        for (b = 0; b < 1200u; b++) {
            for (i = 0; i < CTL; i++)
                l[i] = r[i] = (int32_t)lrint(g * sin(6.283185307179586 * hz * (b * CTL + i) / FS));
            djf_process(l, r, CTL);
            for (i = 0; b >= 800u && i < CTL; i++) {
                if (!k)
                    s[(b - 800u) * CTL + i] = l[i];
                else if (fabs(l[i] - s[(b - 800u) * CTL + i] * (a / (a > 100000 ? 100000 : a / 10))) > w)
                    w = fabs(l[i] - s[(b - 800u) * CTL + i] * (a / (a > 100000 ? 100000 : a / 10)));
            }
        }
    }
    return w * 1000 / a;
}
int main(int argc, char **argv)
{
    static const struct { const char *n; int32_t a, b, c, d, was, max; } O[] = {
        {"LOWCUT ON -> OFF", 0, 1, 0, 0, 11761, 40},      {"LOWCUT OFF -> ON", 0, 0, 1, 0, 329, 40},
        {"LOWCUT ON -> OFF, USB FULL", 0, 1, 0, 1, 11761, 40}, {"MONO -> STEREO, PAN -40", 1, 1, 0, 0, 3303, 40},
        {"STEREO -> MONO, PAN -40", 1, 0, 1, 0, 3300, 40}, {"STEREO -> MONO, USB FULL", 1, 0, 1, 1, 3300, 40},
        {"MUTE on", 2, 0, 1, 0, 333, 100},               {"MUTE off", 2, 1, 0, 0, 331, 100},
        {"MUTE on, USB FULL", 2, 0, 1, 1, 333, 100},      {"MUTE off, USB FULL", 2, 1, 0, 1, 331, 100},
    }, I[] = {
        {"SOFT LEVEL 96 -> 106", IT_SOFT, P_IC, 96, 106, 2268, 100}, {"SOFT LEVEL 106 -> 96", IT_SOFT, P_IC, 106, 96, 2268, 100},
        {"FLANG DEPTH 96 -> 106", IT_FLANGER, P_IB, 96, 106, 318, 100}, {"FLANG DEPTH 0 -> 127", IT_FLANGER, P_IB, 0, 127, 4695, 100},
        {"CHOR DEPTH 0 -> 127", IT_CHORUS, P_IB, 0, 127, 6378, 100},
        {"PHASR FDBK 60 -> 70", IT_PHASER, P_IC, 60, 70, 299, 100}, {"FLANG FDBK 60 -> 70", IT_FLANGER, P_IC, 60, 70, 380, 100},
        {"CHOR FDBK 0 -> 127", IT_CHORUS, P_IC, 0, 127, 2001, 100},
    };
    static const int8_t AF[][2] = {{PX_WOBBLE, PX_LOOP4}, {PX_FLANGE, PX_LOOP4}, {PX_OCT, PX_LOOP4},
                                   {PX_WOBBLE, PX_REV}, {PX_FLANGE, PX_REV}};
    int show = argc > 1;
    char m[160];
    uint32_t i;
    int32_t a;
    y = mmap(0, NB * CTL * sizeof *y, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    for (i = 0; i < sizeof O / sizeof O[0]; i++) {
        a = go(c_out, O[i].a, O[i].b, O[i].c, O[i].d);
        snprintf(m, sizeof m, "%s: step %d (was %d), peak %d", O[i].n, a, O[i].was, pk(E, E + 100u));
        check(show || (a < O[i].max && pk(E, E + 100u) > 1000), m);
    }
    for (i = 0; i < sizeof I / sizeof I[0]; i++) {
        a = go(c_ins, I[i].a, I[i].b, I[i].c, I[i].d);
        snprintf(m, sizeof m, "INSERT %s: step %d (was %d), peak %d", I[i].n, a, I[i].was, pk(E, E + 100u));
        check(show || (a < I[i].max && pk(E, E + 100u) > 1000), m);
    }
    {                                                   /* (was: 300 to 734) */
        static const int16_t V[] = {-30, 20};
        static const double A[] = {200000, 400000, 520000};
        uint32_t k;
        for (i = 0; i < 2u; i++)
            for (k = 0; k < 3u; k++) {
                double e = filt(V[i], V[i] < 0 ? 110 : 2000, A[k]);
                snprintf(m, sizeof m, "FILTER %+d on a mix of peak %.0f: %.2f / 1000 off", V[i], A[k], e);
                check(show || e < 4, m);            /* (the rounding's offset: up to 2) */
            }
    }
    arg[0] = 0;
    a = worst(c_echo, NPH, 1, 240);                     /* (was 11665) */
    snprintf(m, sizeof m, "PUNCH ECHO held, the BPM 120 .. 126: step %d, peak %d", a, pk(E, E + 200u));
    check(show || (a < 100 && pk(E, E + 200u) > 1000), m);
    for (i = 0; i < sizeof AF / sizeof AF[0]; i++) {
        arg[0] = AF[i][0], arg[1] = AF[i][1];
        a = worst(c_after, 73, 1, 100);                 /* (was 2798 to 11219; the loop let go alone: 182) */
        snprintf(m, sizeof m, "PUNCH %s then %s, 73 moments: step %d, peak %d", PUNCH_NAME[AF[i][1]], PUNCH_NAME[AF[i][0]],
                 a, pk(E, E + 100u));
        check(show || (a < 300 && pk(E, E + 100u) > 300), m);
    }
    printf("fx25: %d failed\n", fails);
    return fails;
}
