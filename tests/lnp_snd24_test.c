/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.4: the clicks of the Auditor's sound pass (every preset, every change), each kept out: a note into a voice
 * still sounding, a preset change's tails (the DCO's chorus, the STRINGS' ensemble, DRIVE, INSERT, FILTER), INSERT CHOR
 * coming on or back from MUTE, PUNCH's LOOP / STUTTER keyed just before a division, REWIND held 3 s, ECHO, FREEZE over a
 * reverb, the reverb's input past 32 bits. Each case fork()ed; a click = the largest second difference in the window
 * after the change over the sound's own before it. The numbers at 839c4ade beside each. Exit status: failed checks */
#define main hostsim_main
#include "hostsim.c"
#undef main
#include <math.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#define NB 6000u
static int32_t *y;                                      /* the output's left channel, shared with the child */
static uint32_t at;
static int fails;
static void check(int ok, const char *m) { printf("snd24: %-92s %s\n", m, ok ? "ok" : "FAIL"); fails += !ok; }
static void run(uint32_t n)
{
    static int32_t o[2u * CTL];
    uint32_t i;
    while (n-- && at < NB) {
        mix_block(o, CTL);
        for (i = 0; i < CTL; i++)
            y[at * CTL + i] = o[2u * i];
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
static int preset_by(track_t *t, const char *name, void (*f)(track_t *, uint32_t, uint32_t))
{
    uint32_t e, p;
    for (e = 0; e < NENGINES; e++)
        for (p = 0; p < ENGINES[e]->npresets; p++)
            if (!strcmp(ENGINES[e]->presets[p].name, name)) {
                f(t, e, p);
                t->p[P_AMODE] = 0;
                return 1;
            }
    _exit(9);
}
static void preset(track_t *t, const char *name) { preset_by(t, name, host_preset); }
static void change(track_t *t, const char *name)        /* as a preset loaded (ui.c) */
{
    sound_change(t);
    preset_by(t, name, host_preset_req);
}
static void sine(track_t *t)
{
    host_preset(t, 0, 5);
    t->p[P_E0] = 3, t->p[P_E1] = t->p[P_E2] = t->p[P_E3] = 0, t->p[P_ED_FX] = 0, t->p[P_E4] = 127;
    t->p[P_E5] = t->p[P_E6] = t->p[P_ED_FLT] = t->p[P_ATK] = 0, t->p[P_SUS] = 127, t->p[P_REL] = 60;
    t->p[P_DIST] = t->p[P_CHOR] = t->p[P_DLY] = t->p[P_REV] = t->p[P_PAN] = 0;
    t->p[P_VOICE] = V_POLY, t->p[P_LEVEL] = 90;
}
static void chord(track_t *t) { trk_note_on(t, 48, 100), trk_note_on(t, 55, 100), trk_note_on(t, 60, 100); }
/* the case k: the change at block E of the capture */
#define E 1500u
static uint32_t arg;
static const char *nm;
static void c_retrig(void)                              /* the same note again over itself */
{
    preset(&trk[0], nm);
    trk[0].p[P_VOICE] = V_POLY, trk[0].p[P_DLY] = trk[0].p[P_REV] = trk[0].p[P_CHOR] = 0;
    run(E - 340u);
    trk_note_on(&trk[0], 48, 100);
    run(340);
    trk_note_on(&trk[0], 48, 100);
    run(200);
}
static void c_change(void)
{
    track_t *t = &trk[0];
    preset(t, nm);
    t->p[P_DLY] = t->p[P_REV] = t->p[P_CHOR] = 0;
    if (arg == 1u)
        t->p[P_TFLT] = 40;
    run(400), chord(t), run(E - 400u);
    change(t, "INIT");
    t->p[P_DLY] = t->p[P_REV] = t->p[P_CHOR] = t->p[P_TFLT] = 0;
    run(300);
}
static void c_insert(void)                              /* arg: 0 CHOR on, 1 FLANG on, 2 MUTE off with CHOR */
{
    track_t *t = &trk[0];
    sine(t);
    t->p[P_ITYPE] = arg == 2u ? 8 : 0;
    trk_note_on(t, 45, 100);
    run(E - 400u);
    t->p[P_MUTE] = arg == 2u;
    run(400);
    if (arg == 2u)
        t->p[P_MUTE] = 0;
    else
        t->p[P_ITYPE] = arg ? 7 : 8;
    run(100);
}
static void c_punch(void)                               /* arg: the effect | blocks held << 8 | on the grid << 31 */
{
    track_t *t = &trk[0];
    uint32_t fx = arg & 0xFFu, n = (arg >> 8) & 0xFFFFu;
    if (nm)
        preset(t, nm), t->p[P_REV] = 100;
    else
        sine(t);
    song.g[G_BPM] = 120;
    if (arg >> 31)
        transport_req = 1;
    run(600);
    nm ? chord(t) : trk_note_on(t, 45, 100);
    run(E - 640u);
    if (arg >> 31) {                                    /* 1000 samples before the loop's next division */
        static const uint8_t DIV[5] = {1, 2, 4, 8, 6};
        uint32_t len = beat_samples() / (fx <= PX_STUT ? DIV[fx] : 3u);
        while (at < E + 800u && len - clk_samples() % len > 1000u)
            run(1);
    }
    y[NB * CTL] = (int32_t)at;
    punch.req = (int8_t)fx;
    run(n);
    punch.req = -1;
    run(100);
}
/* 2.6 (the sound review of 2.5): one effect held arg & 0xFF, let go, the next 0.15 s later (arg >> 8 & 0xFF).
 * The next one's start is the mark */
static void c_pair(void)
{
    track_t *t = &trk[0];
    sine(t);
    song.g[G_BPM] = 120;
    run(600), trk_note_on(t, 45, 100), run(200);
    punch.req = (int8_t)(arg & 0xFFu), run(1300), punch.req = -1, run(200);
    y[NB * CTL] = (int32_t)at;
    punch.req = (int8_t)(arg >> 8 & 0xFFu), run(1100), punch.req = -1, run(100);
}
static void c_edit(void)                                /* EDIT's knob arg & 0xFF from arg >> 8 to arg >> 16 in a block */
{
    track_t *t = &trk[0];
    preset(t, nm), t->p[P_DLY] = t->p[P_REV] = t->p[P_CHOR] = 0;
    t->p[arg & 0xFFu] = (int16_t)(arg >> 8 & 0xFFu);
    run(400), trk_note_on(t, 36, 100), run(E - 400u);
    t->p[arg & 0xFFu] = (int16_t)(arg >> 16), run(200);
}
static double tone_note(void)                           /* TONE turned down in silence: the first note over its next, dB */
{
    double *r = mmap(0, 4096, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0), v;
    if (!fork()) {
        uint32_t i, e, j;
        double p[2] = {1, 1};
        at = 0, host_tracks_init(), sine(&trk[0]);
        trk_note_on(&trk[0], 84, 100), run(300), trk_note_off(&trk[0], 84), run(1500);
        trk[0].p[P_TFLT] = -60, run(300);
        for (i = 0; i < 2u; i++) {
            e = at, trk_note_on(&trk[0], 84, 100), run(20);
            for (j = e * CTL; j < at * CTL; j++)
                p[i] += (double)y[j] * y[j];
            trk_note_off(&trk[0], 84), run(1400);
        }
        r[0] = 10 * log10(p[0] / p[1]);
        _exit(0);
    }
    wait(0), v = r[0], munmap(r, 4096);
    return v;
}
static int go(void (*f)(void), const char *name, uint32_t a)
{
    pid_t p;
    int st;
    memset(y, 0, (NB * CTL + 4u) * sizeof *y);
    y[NB * CTL] = (int32_t)E;
    fflush(stdout);
    if (!(p = fork())) {
        nm = name, arg = a, at = 0;
        host_tracks_init();
        f();
        _exit(0);
    }
    waitpid(p, &st, 0);
    if (st)
        check(0, "a case ended badly");
    return (int)y[NB * CTL];
}
static void rev_in(void)                                /* the reverb's bus alone, arg / 1000 of its top */
{
    static int32_t z[CTL], in[CTL], wl[CTL], wr[CTL];
    uint32_t b, i;
    for (b = 0; b < 400u; b++) {
        for (i = 0; i < CTL; i++)
            in[i] = (int32_t)(arg * sin(6.283185307 * 110.0 * (b * CTL + i) / FS));
        fx_buses(z, z, in, wl, wr, CTL);
        for (i = 0; i < CTL; i++)
            y[b * CTL + i] = wl[i];
    }
}
static void c_drive(void)                               /* DRIVE turned down fast under a chord: ten steps, 12 ms each */
{
    track_t *t = &trk[0];
    int32_t d;
    preset(t, nm), t->p[P_DIST] = 120;
    t->p[P_DLY] = t->p[P_REV] = 0;
    run(400), chord(t), run(E - 400u);
    for (d = 110; d >= 30; d -= 10)
        t->p[P_DIST] = (int16_t)d, run(16);
    run(100);
}
static double first_note(const char *a, const char *b)  /* b's first note after a rang out, over the same one later: dB in 15 ms */
{
    double *r = mmap(0, 4096, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0), v;
    if (!fork()) {
        uint32_t i;
        double p[2];
        at = 0, host_tracks_init();
        preset(&trk[0], a);
        trk_note_on(&trk[0], 48, 100), run(300), trk_note_off(&trk[0], 48), run(2500);
        change(&trk[0], b);
        run(200);
        for (i = 0; i < 2u; i++) {
            uint32_t e = at, j;
            p[i] = 1;
            trk_note_on(&trk[0], 48, 100), run(20);
            for (j = e * CTL; j < at * CTL; j++)
                p[i] += (double)y[j] * y[j];
            trk_note_off(&trk[0], 48), run(1400);
        }
        r[0] = 10 * log10(p[0] / p[1]);
        _exit(0);
    }
    wait(0);
    v = r[0];
    munmap(r, 4096);
    return v;
}
/* (Auditor) ACID, a note held at velocity v: dB of what is on its harmonics (4 bins each side of 16384) over all the rest */
#define FN 16384u
static double acid_clean(const char *name, uint32_t note, uint32_t v)
{
    static double re[FN], im[FN];
    static int32_t o[2u * CTL];
    double f0, in = 0, out = 1;
    uint32_t i, j, k, n = 0, len;
    host_tracks_init();
    preset(&trk[0], name);
    trk[0].p[P_DIST] = trk[0].p[P_CHOR] = trk[0].p[P_DLY] = trk[0].p[P_REV] = 0;
    song.master_q12 = 1024;                              /* (no limiter) */
    trk_note_on(&trk[0], note, v);
    while (n < FN) {
        mix_block(o, CTL);
        for (i = 0; i < CTL && n < FN; i++, n++)
            re[n] = o[2u * i] * (0.5 - 0.5 * cos(2 * M_PI * n / FN)), im[n] = 0;
    }
    trk_note_off(&trk[0], note);
    for (i = 0; i < 3000u; i++)                          /* gone before the next one */
        mix_block(o, CTL);
    for (i = 1, j = 0; i < FN; i++) {                    /* a plain FFT */
        for (k = FN >> 1; j & k; k >>= 1) j ^= k;
        j ^= k;
        if (i < j) { double t = re[i]; re[i] = re[j], re[j] = t; }
    }
    for (len = 2; len <= FN; len <<= 1)
        for (i = 0; i < FN; i += len)
            for (j = 0; j < len / 2u; j++) {
                double c = cos(2 * M_PI * j / len), q = -sin(2 * M_PI * j / len);
                uint32_t p = i + j, r = p + len / 2u;
                double tr = re[r] * c - im[r] * q, ti = re[r] * q + im[r] * c;
                re[r] = re[p] - tr, im[r] = im[p] - ti, re[p] += tr, im[p] += ti;
            }
    f0 = 440.0 * pow(2, ((int)note + trk[0].p[P_TRANS] - 69) / 12.0) * FN / FS;
    for (i = 4; i < FN / 2u; i++) {
        double d = fabs(i - f0 * floor(i / f0 + 0.5)), e = re[i] * re[i] + im[i] * im[i];
        *(d <= 4 ? &in : &out) += e;
    }
    return 10 * log10(in / out);
}
int main(void)
{
    static const char *const RT[] = {"BELL MOD", "QUACK BASS", "70S STRING", "STR MACH", LNP_OPS4 ? "FM MARIMBA" : "WOOD BARS" /* (2.7: OPS4 retired, J-DX7's nearest) */, "SOFT REED",
                                     "BARK EP", "BELL HAZE", "MUSETTE"};
    static const char *const CH[] = {"PULSE HAZE", "PALE AIR", "HARD STAB", "STR MACH", "DIRTY B3", "ROCK ORGAN", "DIRTY CLAV"};
    char m[160];
    uint32_t i, e;
    int32_t a, b, c;
    y = mmap(0, (NB * CTL + 4u) * sizeof *y, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    for (i = 0; i < sizeof RT / sizeof RT[0]; i++) {    /* the first two samples after the note: the step of a filter
                                                         * cleared (839c4ade: up to the sound's whole peak) */
        go(c_retrig, RT[i], 0);
        a = abs(y[(E + 1u) * CTL] - 2 * y[(E + 1u) * CTL - 1u] + y[(E + 1u) * CTL - 2u]);
        b = d2(E - 100u, E), c = d2(E, E + 1u);
        for (e = E; e < E + 2u; e++) {                  /* (the output is a block late: lim_block) */
            uint32_t j = e * CTL;
            int32_t d = abs(y[j] - 2 * y[j - 1u] + y[j - 2u]);
            a = d > a ? d : a;
        }
        snprintf(m, sizeof m, "%s: the note again over itself: step %d, its own %d", RT[i], a, b);
        check(pk(E - 100u, E) > 300 && a <= 2 * b + 40, m);
        (void)c;
    }
    for (i = 0; i < sizeof CH / sizeof CH[0]; i++) {    /* past the voices' fade (8 blocks): the tail cut (839c4ade: DCO
                                                         * PAD 34 x its own, DIRTY B3 16 % of the peak) */
        go(c_change, CH[i], 0);
        b = d2(E - 100u, E), a = d2(E + 8u, E + 200u);
        snprintf(m, sizeof m, "%s -> INIT under a chord: step after the fade %d, its own %d", CH[i], a, b);
        check(pk(E - 100u, E) > 1000 && a <= b + b / 4 + 40, m);
    }
    go(c_change, "SOUL ORGAN", 1);
    a = d2(E + 8u, E + 200u), b = d2(E - 100u, E);
    snprintf(m, sizeof m, "SOUL ORGAN, FILTER +40 -> INIT: step after the fade %d, its own %d", a, b);
    check(a <= b + b / 4 + 40, m);
    for (i = 0; i < 3u; i++) {                          /* (839c4ade: 4168, 594, 2923; now 45, 45, 37) */
        go(c_insert, 0, i);
        a = d2(E, E + 40u);
        snprintf(m, sizeof m, "INSERT %s: step %d", i == 2u ? "CHOR, MUTE off" : i ? "FLANG on" : "CHOR on", a);
        check(pk(E, E + 90u) > 1000 && a < 120, m);
    }
    {
        static const uint8_t L[] = {PX_LOOP4, PX_LOOP8, PX_LOOP16, PX_LOOP32, PX_STUT, PX_LOOP8T};
        for (i = 0; i < sizeof L; i++) {                /* (839c4ade: 10451, a hole from full to 0) */
            e = (uint32_t)go(c_punch, 0, L[i] | 60u << 8 | 1u << 31);
            a = d2(e, e + 40u);
            snprintf(m, sizeof m, "PUNCH %s 23 ms before the beat: step %d", PUNCH_NAME[L[i]], a);
            check(pk(e - 40u, e) > 1000 && a < 400, m);
        }
    }
    e = (uint32_t)go(c_punch, 0, PX_RWD | 4134u << 8);  /* 3 s (839c4ade: back at full 2 s in, step 18567) */
    a = pk(e + 1500u, e + 4100u), b = d2(e, e + 4100u);
    snprintf(m, sizeof m, "PUNCH REWIND held 3 s: silent once heard (peak %d), step %d", a, b);
    check(a < 9 && b < 120, m);
    e = (uint32_t)go(c_punch, 0, PX_ECHO | 1200u << 8); /* (839c4ade: 3179 at the first echo) */
    a = d2(e, e + 1200u);
    snprintf(m, sizeof m, "PUNCH ECHO held: step %d", a);
    check(a < 200, m);
    e = (uint32_t)go(c_punch, "WARM PAD", PX_FREEZE | 1200u << 8);   /* (839c4ade: 4809) */
    a = d2(e, e + 40u), b = d2(e - 200u, e);
    snprintf(m, sizeof m, "PUNCH FREEZE over a reverb: step %d, its own %d", a, b);
    check(a <= 2 * b + 40, m);
    {   /* (2.6; at 9e21016c 15592, 8563, 312, 2383) */
        static const uint8_t P[][2] = {{PX_LOOP8, PX_REV}, {PX_LOOP8, PX_ECHO}, {PX_LOOP8, PX_LOOP4}, {PX_ECHO, PX_REV}};
        for (i = 0; i < sizeof P / sizeof P[0]; i++) {
            e = (uint32_t)go(c_pair, 0, P[i][0] | (uint32_t)P[i][1] << 8);
            a = d2(e, e + 1100u), b = d2(700, 800);
            snprintf(m, sizeof m, "PUNCH %s, then %s: step %d, its own %d", PUNCH_NAME[P[i][0]], PUNCH_NAME[P[i][1]], a, b);
            check(a < 400, m);
        }
        e = (uint32_t)go(c_punch, 0, PX_WOBBLE | 1200u << 8), a = d2(e + 100u, e + 1100u);   /* (187) */
        snprintf(m, sizeof m, "PUNCH WOBBLE on a sine: step %d", a);
        check(a < 80, m);
        go(c_edit, "SUB BASS", P_E2 | 0u << 8 | 127u << 16), a = d2(E, E + 60u), b = d2(E + 100u, E + 190u), c = d2(E - 200u, E);
        snprintf(m, sizeof m, "ANALOG, MIX 0 to 127 at once: step %d, its own %d, %d", a, c, b);   /* (5130) */
        check(a < 500, m);
        {
            double w = tone_note();             /* (9e21016c: 24.8) */
            snprintf(m, sizeof m, "TONE turned in silence: the first note %.1f dB over its next one", w);
            check(fabs(w) < 1.5, m);
        }
    }
    go(rev_in, 0, 165000), a = d2(10, 400), b = pk(0, 400);
    go(rev_in, 0, 400000), c = d2(10, 400);
    snprintf(m, sizeof m, "the reverb's input at 2.4 x its room: step %d, peak %d (at its room %d, %d)", c, pk(0, 400), a, b);
    check(c < 4 * a && pk(0, 400) < 2 * b, m);
    {   /* (839c4ade .. da0e144d: the filter sang by itself, -41 dB in ACID LEAD and -57 in ACID HARD) */
        uint32_t e2, p2, v;
        for (e2 = 0; ENGINES[e2] != &ENG_ACID; e2++)
            ;
        for (p2 = 0; p2 < ENG_ACID.npresets; p2++) {
            double w = 99;
            for (v = 100; v < 128u; v += 27u) {
                double x = acid_clean(ENG_ACID.presets[p2].name, 60, v), z = acid_clean(ENG_ACID.presets[p2].name, 65, v);
                w = x < w ? x : w, w = z < w ? z : w;
            }
            snprintf(m, sizeof m, "%s, notes 60 65 at 100 127: %.0f dB on the note over all else", ENG_ACID.presets[p2].name, w);
            check(w > 9, m);
        }
    }
    {   /* (QA; 839c4ade .. 0637d4ec: TINE EP 1266 for 258, WARM PAD 1016 for 250; 3.5 dB here, up to 14) */
        static const char *const D[3] = {"TINE EP", "WARM PAD", "SUPERSAW"};
        static const char *const N[3][2] = {{"ACID DEEP", "ACID HARD"}, {"ACID HARD", "ACID DEEP"}, {"SUB BASS", "WARM PAD"}};
        for (i = 0; i < 3u; i++) {
            e = (uint32_t)go(c_drive, D[i], 0), a = d2(e, e + 160u), b = d2(e - 200u, e);
            snprintf(m, sizeof m, "%s, DRIVE turned down fast: step %d, its own %d", D[i], a, b);
            check(a <= 2 * b + 40, m);
        }
        for (i = 0; i < 3u; i++) {
            double w = first_note(N[i][0], N[i][1]);
            snprintf(m, sizeof m, "%s's first note after %s: %.1f dB over its next one", N[i][1], N[i][0], w);
            check(fabs(w) < 1.5, m);
        }
    }
    printf("snd24: %d failed\n", fails);
    return fails;
}
