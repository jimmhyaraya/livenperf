/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition: host tests of J-OBX (OBX, eng_obx.c, engine 19), with the same sources as the firmware (through
 * hostsim.c, as yei_engines_test.c):
 *   1. the presets: 32..64 in banks of 8, as ui.c apply_preset_to loads them (the defaults, the preset, engines.c
 *      yei_preset_x -> obx_preset_x): every value in its range, the names short, their own, free of trademarks;
 *   2. the cutoff's coefficient (obx_g) against tan(pi fc / FS) over the whole range;
 *   3. the engine alone (voice.c track_render): every preset at seven pitches and an 8-key chord: sound, headroom;
 *   4. what the engine is: the oscillators in tune (1/16 semitone table and the fine part), the 12 dB and 24 dB
 *      slopes, the resonance of both (bounded: no self-oscillation), the keyboard tracking 1 : 1, the filter envelope
 *      (to the cutoff, both signs, and to oscillator 2's pitch: +12 / +36 semitones), SYNC (oscillator 2 takes
 *      oscillator 1's period), the LFO's routing (to one oscillator: the other plays as with no LFO, sample for
 *      sample; the pulse width the same), the vibrato's fine steps, DRIFT (voices apart, within +-15 cents), UNISON
 *      and SPREAD (several voices a key, left and right differ), eight voices;
 *      By the service manual (OBX_HW, 0.6.4; the sounds of before: tests/yei_keep_test.c): the filter envelope's and
 *      the volume's curves, the 2-pole's peaks and the 4-pole's low end by RES, the one-sided square LFO, pink noise;
 *   5. no clicks (tests/yei_click_test.c's measure, through mix_block): a held note and CUT, RES, MIX, FENV, the waves,
 *      4 POLE, SYNC, NOISE, TRACK, PW jumped between two blocks, a retrigger, another preset: the largest sample step
 *      after it within 1.5x the sound's own;
 *   6. the whole mix: a phrase per preset: nothing near full scale, every voice free after the note-offs (how loud each
 *      preset is: tests/yei_level_test.c);
 *   6b. any sound: random values of every sound parameter, changed while sounding: bounded (FUZZ=n: n of them);
 *   7. CPU: ns per sample per voice, 8 keys held, every preset (loaded whole, the extras too), against JUNO's heaviest
 *      of its first 64 patches (as yei_engines_test.c): at most OBX_CPU_MAX (CPU=0 skips this part).
 *   cc -O1 -w -Ibuild/gen -Ifirmware/src -Itests -o build/host/yei_obx_test tests/yei_obx_test.c -lm
 * Without ENGI_OBX in core.h (the branch alone, before the integrator's shared edits) it says so and passes. */
#define JR_HOST 1
#define main hostsim_main
#include "hostsim.c"
#undef main

#ifndef ENGI_OBX
int main(void)
{
    printf("yei obx: skipped: core.h has no ENGI_OBX (the shared edits are not in: obx-shared.patch)\n");
    return 0;
}
#else
#include <stdarg.h>

#define OBX_CPU_MAX 1.6           /* a J-OBX voice: at most this many JUNO voices (the brief's target) */
#define LIM_RAW (8 * 32768)       /* one voice into track_render (yei_engines_test.c) */
#define LIM_NEAR 30000
#define LIM_QUIET 250

static int fails;
#define FAIL(...) (printf("FAIL: " __VA_ARGS__), printf("\n"), fails++)
static char mbuf[256];
static const char *msg_(const char *f, ...)
{
    va_list a;
    va_start(a, f);
    vsnprintf(mbuf, sizeof mbuf, f, a);
    va_end(a);
    return mbuf;
}
#define CHK(ok, ...) do { int ok_ = (ok); printf("yei obx: %-100s %s\n", msg_(__VA_ARGS__), ok_ ? "ok" : "FAIL"); fails += !ok_; } while (0)

static int kept(uint32_t i)                     /* ui.c param_kept */
{
    return i == P_LEVEL || i == P_PAN || i == P_MUTE || (i >= P_AMODE && i <= P_SGATE) ||
           (i >= P_SLCR && i <= P_SLDEPTH) || i == P_CHRD || i == P_VOIC || i == P_SQNT;
}
/* factory preset pi into track t, as ui.c apply_preset_to (with the extras) */
static void load(track_t *t, uint32_t pi)
{
    uint32_t i;
    for (i = 0; i < P_E0; i++)
        if (!kept(i) || i == P_LEVEL)
            t->p[i] = TP[i].def;
    host_preset(t, ENGI_OBX, pi);
    yei_preset_x(t->p, ENGI_OBX, pi);
}
static uint32_t preset_of(const char *name)
{
    uint32_t i;
    for (i = 0; i < ENG_OBX.npresets; i++)
        if (!strcmp(ENG_OBX.presets[i].name, name))
            return i;
    FAIL("no preset %s", name);
    return 0;
}
/* a plain sound to measure on: Init, one saw (oscillator 1), the filter open and still, nothing moving */
static track_t *plain(void)
{
    track_t *t = &trk[0];
    uint32_t k;
    host_tracks_init();
    for (k = 0; k < NVOICE; k++)
        memset(&t->v[k], 0, sizeof t->v[k]);
    load(t, preset_of("Init"));
    t->p[P_VOICE] = V_POLY;
    t->p[P_E0] = 1, t->p[P_E1] = 1, t->p[P_E2] = 0, t->p[P_E3] = 0;
    t->p[P_E4] = 127, t->p[P_E5] = 0, t->p[P_E7] = 0;
    t->p[OBX_SW] = 1, t->p[OBX_LDST] = 15;      /* oscillator 1 alone; the LFO to both, the PWM too */
    t->p[OBX_TRK] = 0, t->p[OBX_DRIFT] = 0, t->p[OBX_POLE] = 0;
    t->p[P_ATK] = 0, t->p[P_SUS] = 127, t->p[P_REL] = 0;
    t->p[P_LD_PIT] = t->p[P_LD_FLT] = t->p[P_LD_SHP] = 0;
    t->p[P_TRANS] = 0;
    t->rr = 0;                                  /* (the same voices each time: their numbers set their phases) */
    return t;
}

/* every check in a child of a process that never rendered (regress.c does the same): all state as at boot */
typedef struct { int fails; double db; } cres_t;
static int child_quiet;
static cres_t child(void (*fn)(uint32_t, cres_t *), uint32_t pi)
{
    int fd[2];
    pid_t pid;
    cres_t r = {1, 0};
    if (pipe(fd))
        return r;
    fflush(stdout);
    if (!(pid = fork())) {
        cres_t c = {0, 0};
        if (child_quiet && !freopen("/dev/null", "w", stdout))
            _exit(1);
        fails = 0;
        fn(pi, &c);
        c.fails = fails;
        fflush(stdout);
        if (write(fd[1], &c, sizeof c) != sizeof c)
            _exit(1);
        _exit(0);
    }
    close(fd[1]);
    if (read(fd[0], &r, sizeof r) != sizeof r)
        r.fails = 1, printf("FAIL: preset %u: the check crashed\n", pi);
    close(fd[0]);
    waitpid(pid, 0, 0);
    return r;
}

/* ---- 1 ---- */
static void check_load(uint32_t pi, cres_t *res)
{
    static const char *const TM[] = {"JUNO", "MOOG", "MINIMOOG", "PROPHET", "FARFISA", "VOX", "HAMMOND", "ROLAND",
                                     "SEQUENTIAL", "OBERHEIM", "KORG", "YAMAHA", "LESLIE", "CONTINENTAL", "CS-80", "CS80",
                                     "VANGELIS", "BLADE", "RUNNER", "CHARIOTS", "OB-", "OBX", "JUPITER", "CASIO", "DX7",
                                     "MATRIX", "JUMP", "HALEN", "XPANDER"};
    const char *nm = ENG_OBX.presets[pi].name;
    track_t *t = &trk[0];
    char up[32];
    uint32_t i, k;
    (void)res;
    host_tracks_init();
    load(t, pi);
    if (strlen(nm) > 12u || !nm[0])
        FAIL("%u %s: name empty or over 12 characters", pi, nm);
    if (!(nm[0] >= 'A' && nm[0] <= 'Z'))
        FAIL("%u %s: the name starts with no capital", pi, nm);
    for (i = 0; i < sizeof up - 1u && nm[i]; i++)
        up[i] = (char)toupper((unsigned char)nm[i]);
    up[i] = 0;
    for (k = 0; k < NELEM(TM); k++)
        if (strstr(up, TM[k]))
            FAIL("%u %s: a trademark in the name", pi, nm);
    for (k = 0; k < pi; k++)
        if (!strcmp(ENG_OBX.presets[k].name, nm))
            FAIL("%u %s: the name of preset %u too", pi, nm, k);
    for (i = 0; i < P_E0; i++)
        if (t->p[i] < TP[i].min || t->p[i] > TP[i].max)
            FAIL("%u %s: parameter %u = %d out of %d..%d", pi, nm, i, t->p[i], TP[i].min, TP[i].max);
    for (i = 0; i < 8u; i++)
        if (t->p[P_E0 + i] < ENG_OBX.edit[i].min || t->p[P_E0 + i] > ENG_OBX.edit[i].max)
            FAIL("%u %s: E%u = %d out of %d..%d", pi, nm, i, t->p[P_E0 + i], ENG_OBX.edit[i].min, ENG_OBX.edit[i].max);
    if (t->p[OBX_FDEC] != OBX_X[pi].fd || t->p[OBX_DRIFT] != OBX_X[pi].drift || t->p[P_LEVEL] != OBX_X[pi].level)
        FAIL("%u %s: the extras not loaded (engines.c yei_preset_x must call obx_preset_x)", pi, nm);
    if (t->p[OBX_LDST] > 15 || t->p[OBX_SW] > 15 || !(t->p[OBX_SW] & 3) || t->p[P_TRANS] || t->p[P_LD_FLT] ||
        (t->p[OBX_PENV] && t->p[OBX_PENV] != 42) ||  t->p[OBX_SYNC] > 1 || t->p[OBX_POLE] > 1 || t->p[P_ED_FLT] || t->p[P_ED_SHP] ||
        t->p[P_ED_PIT])
        FAIL("%u %s: a switch out of range, or the track's ENV depths not 0", pi, nm);
    if (t->p[P_LWAVE] != 0 && t->p[P_LWAVE] != 3 && t->p[P_LWAVE] != 4)
        FAIL("%u %s: LFO WAVE %d: not SINE, SQUARE or S&H (the panel's three)", pi, nm, t->p[P_LWAVE]);
}

/* ---- 3: the engine alone ---- */
static void check_raw(uint32_t pi, cres_t *res)
{
    static const uint8_t NOTE[7] = {24, 36, 48, 60, 72, 84, 96};
    static const uint8_t CH[8] = {48, 52, 55, 59, 60, 64, 67, 71};
    track_t *t = &trk[0];
    int32_t o[CTL];
    uint32_t r, k, b, i;
    (void)res;
    for (r = 0; r < 8u; r++) {                  /* 0..6 one note, 7 the chord */
        int32_t pk = 0;
        host_tracks_init();
        for (k = 0; k < NVOICE; k++)
            memset(&t->v[k], 0, sizeof t->v[k]);
        load(t, pi);
        t->p[P_VOICE] = V_POLY;
        t->p[P_SUS] = 127;
        t->p[P_TRANS] = 0;
        if (r < 7u)
            trk_note_on(t, NOTE[r], 127);
        else
            for (k = 0; k < 8u; k++)
                trk_note_on(t, CH[k], 127);
        for (b = 0; b < FS / CTL; b++) {        /* 1 s */
            engine_block(t);
            track_render(t, o, CTL);
            for (i = 0; i < CTL; i++) {
                int32_t a = o[i] < 0 ? -o[i] : o[i];
                pk = a > pk ? a : pk;
            }
        }
        if (pk > (r < 7u ? LIM_RAW : 8 * LIM_RAW))
            FAIL("%u %s: engine output %d past its headroom (%s)", pi, ENG_OBX.presets[pi].name, pk,
                 r < 7u ? "one note" : "chord");
        if (pk < 200 && NOTE[r % 7u] <= 84u)    /* (a dark patch may be all but silent at the very top) */
            FAIL("%u %s: engine silent at note %u (peak %d)", pi, ENG_OBX.presets[pi].name, r < 7u ? NOTE[r] : 0u, pk);
    }
}

/* ---- 4: what the engine is ---- */
#define NBUF (2u * FS)
static double buf[NBUF], buf2[NBUF];
/* n samples of track t alone into x (the note already on) */
static void render(track_t *t, double *x, uint32_t n)
{
    int32_t o[CTL];
    uint32_t f, i;
    for (f = 0; f < n; f += CTL) {
        engine_block(t);
        track_render(t, o, CTL);
        for (i = 0; i < CTL && f + i < n; i++)
            x[f + i] = o[i];
    }
}
/* the level (dB) of x at f Hz: a Hann-windowed Fourier sum */
static double level(const double *x, uint32_t n, double f)
{
    double re = 0, im = 0, w = 2.0 * M_PI * f / FS;
    uint32_t i;
    for (i = 0; i < n; i++) {
        double h = 0.5 - 0.5 * cos(2.0 * M_PI * i / n);
        re += x[i] * h * cos(w * i);
        im -= x[i] * h * sin(w * i);
    }
    return 10.0 * log10((re * re + im * im) / ((double)n * n / 16.0) + 1e-9);
}
/* the fundamental of x (Hz): the strongest line within 6 % of f0, to 1/50 Hz (the filter leaves the harmonics lower) */
static double pitch_of(const double *x, uint32_t n, double f0)
{
    double best = -1e9, bf = 0, f, st = f0 * 0.004;
    int pass;
    for (pass = 0, bf = f0; pass < 4; pass++, st /= 8.0) {
        double c = bf;
        for (f = c - 15.0 * st; f <= c + 15.0 * st; f += st) {
            double l = level(x, n, f);
            if (l > best)
                best = l, bf = f;
        }
    }
    return bf;
}
static double cents(double f, double ref) { return 1200.0 * log2(f / ref); }
static double note_hz(double note) { return 440.0 * pow(2.0, (note - 69.0) / 12.0); }
/* the "brightness" of x: the RMS of its first difference over its RMS */
static double bright(const double *x, uint32_t n)
{
    double d = 0, s = 0;
    uint32_t i;
    for (i = 1; i < n; i++)
        d += (x[i] - x[i - 1]) * (x[i] - x[i - 1]), s += x[i] * x[i];
    return s > 0 ? sqrt(d / s) : 0;
}

static void check_tune(uint32_t u, cres_t *res)
{
    track_t *t;
    double f, e1, e2, e3, e4;
    (void)u, (void)res;
    t = plain();                                /* oscillator 1 alone */
    trk_note_on(t, 69, 100);
    render(t, buf, FS);
    f = pitch_of(buf, FS, 440.0);
    e1 = cents(f, 440.0);
    t = plain();                                /* oscillator 2 alone, an octave and 7 semitones up, 25 cents sharp */
    t->p[OBX_SW] = 2, t->p[P_E2] = 19, t->p[P_E3] = 25;
    trk_note_on(t, 45, 100);
    render(t, buf, FS);
    e2 = cents(pitch_of(buf, FS, note_hz(64.25)), note_hz(64.25));
    t = plain();                                /* the pulse (two saws): in tune too */
    t->p[P_E0] = 2;
    trk_note_on(t, 33, 100);
    render(t, buf, FS);
    e3 = cents(pitch_of(buf, FS, 55.0), 55.0);
    t = plain();                                /* the triangle */
    t->p[P_E0] = 0;
    trk_note_on(t, 81, 100);
    render(t, buf, FS);
    e4 = cents(pitch_of(buf, FS, 880.0), 880.0);
    CHK(fabs(e1) < 1.0 && fabs(e2) < 1.0 && fabs(e3) < 1.0 && fabs(e4) < 1.0,
        "in tune: saw A4 %+.2f ct, oscillator 2 at +19 st +25 ct %+.2f ct, pulse A1 %+.2f ct, triangle A5 %+.2f ct", e1, e2,
        e3, e4);
}

/* the filter's response with a saw at C1 (32.7 Hz) under it: harmonic h's level less the saw's own 1 / h */
static double harm(const double *x, uint32_t h) { return level(x, FS, note_hz(24) * h) + 20.0 * log10((double)h); }
static void check_filter(uint32_t u, cres_t *res)
{
    track_t *t;
    double s12, s24, p12, p24, pk12, pk24, lo12, lo24, ref;
    int32_t o[CTL];
    uint32_t pole, b, i;
    (void)u, (void)res;
    for (pole = 0; pole < 2u; pole++) {
        double a, bq, c;
        int32_t pk = 0;
        t = plain();
        t->p[P_E4] = 64, t->p[OBX_POLE] = (int16_t)pole;    /* 710 Hz */
        trk_note_on(t, 24, 100);
        render(t, buf, FS / 2u);
        render(t, buf, FS);
        ref = harm(buf, 2);
        a = harm(buf, 87) - ref;                            /* 2845 Hz: two octaves over the cutoff */
        bq = harm(buf, 174) - ref;                          /* 5690 Hz: three */
        if (pole)
            s24 = a - bq, lo24 = a;
        else
            s12 = a - bq, lo12 = a;
        t = plain();                                        /* the resonance full */
        t->p[P_E4] = 64, t->p[P_E5] = 127, t->p[OBX_POLE] = (int16_t)pole;
        trk_note_on(t, 24, 127);
        for (b = 0; b < FS / 2u / CTL; b++) {
            engine_block(t);
            track_render(t, o, CTL);
        }
        render(t, buf2, FS);
        c = -1e9;
        for (i = 20; i <= 24u; i++)                         /* the harmonics around 710 Hz */
            c = harm(buf2, i) - harm(buf2, 2) > c ? harm(buf2, i) - harm(buf2, 2) : c;
        for (i = 0; i < FS; i++)
            pk = fabs(buf2[i]) > pk ? (int32_t)fabs(buf2[i]) : pk;
        if (pole)
            p24 = c, pk24 = pk;
        else
            p12 = c, pk12 = pk;
    }
    CHK(s12 > 10.5 && s12 < 13.5 && s24 > 22.0 && s24 < 28.0,
        "the slopes two to three octaves over the cutoff: 2-pole %.1f dB / octave, 4-pole %.1f (+2: the top's warp)", s12, s24);
    CHK(lo12 < -20.0 && lo12 > -28.0 && lo24 < -40.0 && lo24 > -54.0,
        "two octaves over the cutoff: 2-pole %.1f dB (-24 a plain 12 dB filter's), 4-pole %.1f (-48)", lo12, lo24);
    CHK(p12 > 22.0 && p12 < 34.0 && p24 > 10.0 && p24 < 28.0 && pk12 < LIM_RAW && pk24 < LIM_RAW,
        "RES full: the peak at the cutoff: 2-pole %+.1f dB, 4-pole %+.1f dB; bounded (peaks %.0f, %.0f)", p12, p24, pk12,
        pk24);
    {   /* no self-oscillation: RES full, the note ended, the filter rings out (the amplifier left open by hand) */
        double e0 = 0, e1 = 0;
        for (pole = 0; pole < 2u; pole++) {
            voice_t v;
            vmod_t m;
            int32_t ob[CTL];
            double a0 = 0, a1 = 0;
            t = plain();
            t->p[P_E4] = 64, t->p[P_E5] = 127, t->p[OBX_POLE] = (int16_t)pole, t->p[P_E6] = 0;
            memset(&v, 0, sizeof v);
            memset(&m, 0, sizeof m);
            t->v[0] = v;
            obx_note_on(t, &t->v[0]);
            t->v[0].gate = 1, t->v[0].vel = 100, t->v[0].pitch_cur = 24 * 16;
            m.pitch16 = 24 * 16, m.inc = pitch_inc(24 * 16), m.amp0 = m.amp1 = 32767, m.shape = 64 << 8;
            for (b = 0; b < 3000u; b++) {
                if (b == 1000u)                             /* the oscillators off: MIX's gains to 0 by hand */
                    obx_part(t)->gb[0] = obx_part(t)->gb[1] = 0;
                for (i = 0; i < CTL; i++)
                    ob[i] = 0;
                obx_block(t);
                if (b >= 1000u)
                    obx_part(t)->ga[0] = obx_part(t)->ga[1] = obx_part(t)->gb[0] = obx_part(t)->gb[1] = 0;
                obx_render(t, &t->v[0], ob, CTL, &m);
                for (i = 0; i < CTL; i++) {
                    if (b >= 900u && b < 1000u)
                        a0 += (double)ob[i] * ob[i];
                    if (b >= 2900u)
                        a1 += (double)ob[i] * ob[i];
                }
            }
            if (pole)
                e1 = 10.0 * log10((a1 + 1.0) / (a0 + 1.0));
            else
                e0 = 10.0 * log10((a1 + 1.0) / (a0 + 1.0));
        }
        CHK(e0 < -60.0 && e1 < -60.0, "no self-oscillation: RES full, 1.4 s after the oscillators stop: 2-pole %.0f dB, 4-pole %.0f dB",
            e0, e1);
    }
}

/* ---- 4b: the laws of the service manual (OBX_HW; plain() is Init, which has them) ---- */
static voice_t *sounding(track_t *t)
{
    uint32_t i;
    for (i = 0; i < NVOICE; i++)
        if (t->v[i].active)
            return &t->v[i];
    return 0;
}
/* noise alone, nb blocks of it after 200, into buf (the oscillators' gains to 0 by hand) */
static void noise_take(track_t *t, uint32_t nb)
{
    int32_t ob[CTL];
    vmod_t m;
    uint32_t b, i;
    memset(&m, 0, sizeof m);
    memset(&t->v[0], 0, sizeof t->v[0]);
    obx_note_on(t, &t->v[0]);
    t->v[0].gate = 1, t->v[0].vel = 100, t->v[0].pitch_cur = 60 * 16;
    m.pitch16 = 60 * 16, m.inc = pitch_inc(60 * 16), m.amp0 = m.amp1 = 32767, m.shape = 64 << 8;
    for (b = 0; b < nb + 200u; b++) {
        memset(ob, 0, sizeof ob);
        obx_block(t);
        obx_part(t)->ga[0] = obx_part(t)->ga[1] = obx_part(t)->gb[0] = obx_part(t)->gb[1] = 0;
        obx_render(t, &t->v[0], ob, CTL, &m);
        for (i = 0; i < CTL && b >= 200u; i++)
            buf[(b - 200u) * CTL + i] = ob[i];
    }
}
static void check_manual(uint32_t u, cres_t *res)
{
    track_t *t;
    int32_t o[CTL];
    double c[4], v[4], pk[5], lo[4], a, l0 = 0, ref = 0;
    uint32_t i, k, b, h;
    (void)u, (void)res;
    for (k = 0, i = 1; i < ENG_OBX.npresets; i++) {
        track_t *q = &trk[0];
        load(q, i);
        k += q->p[OBX_HW] != 4;
    }
    CHK(!k && !TP[OBX_HW].def, "every preset has the original's controls (OBX_HW 4); a sound without the mark has 0.6.3's laws");
    /* the filter envelope: tanh(2 e) / tanh(2), read off the voice's cutoff at the sustain */
    for (k = 0; k < 4u; k++) {
        static const uint8_t S[4] = {32, 64, 95, 127};
        t = plain();
        t->p[P_E4] = 20, t->p[P_E7] = 60, t->p[OBX_FATK] = t->p[OBX_FDEC] = 0, t->p[OBX_FSUS] = S[k];
        trk_note_on(t, 60, 100);
        render(t, buf, FS / 5u);
        c[k] = (sounding(t)->s[5] - 1 - (20 << 8)) / (60.0 * 1.5 * 256.0) * 100.0;
    }
    CHK(fabs(c[0] - 48.0) < 1.5 && fabs(c[1] - 79.0) < 1.5 && fabs(c[2] - 94.0) < 1.5 && fabs(c[3] - 100.0) < 0.5,
        "the filter envelope at 25 50 75 100 %%: open %.0f %.0f %.0f %.0f %% (the original's 48 79 94 100)", c[0], c[1], c[2], c[3]);
    /* the volume: REL 60, dB at 1.1 1.6 2.1 time constants; the voice free soon after */
    t = plain();
    t->p[P_REL] = 60;
    trk_note_on(t, 60, 127);
    render(t, buf, FS / 5u);
    trk_note_off(t, 60);
    a = 65536.0 / ENV_EXP[60];                          /* a time constant, in blocks */
    a = -1.0 / log(1.0 - 1.0 / a);
    l0 = sounding(t)->env_out;
    for (b = 1, k = 0; b < 40000u && sounding(t); b++) {
        static const double T[3] = {1.1, 1.6, 2.1};
        engine_block(t);
        track_render(t, o, CTL);
        if (k < 3u && b + 0.5 >= T[k] * a)
            v[k++] = 20.0 * log10((sounding(t) ? sounding(t)->env_out : 0) / l0 + 1e-6);
    }
    CHK(k == 3u && fabs(v[0] + 12.0) < 1.5 && fabs(v[1] + 20.0) < 2.0 && fabs(v[2] + 33.0) < 4.0 && b / a < 3.0,
        "the volume's fall at 1.1 1.6 2.1 time constants: %.1f %.1f %.1f dB (the original's -12 -20 -33), free at %.1f", v[0], v[1],
        v[2], b / a);
    /* RES, a saw at C1, CUT 72 (1 kHz): the 2-pole's peak, the 4-pole's low end against the 2-pole's at RES 0 */
    for (k = 0; k < 9u; k++) {
        static const uint8_t R[5] = {0, 32, 64, 95, 127};
        double p = -1e9;
        t = plain();
        t->p[P_E4] = 72, t->p[P_E5] = R[k < 5u ? k : k - 5u], t->p[OBX_POLE] = k >= 5u;
        if (k == 8u)
            t->p[P_E5] = 127;
        trk_note_on(t, 24, 127);
        render(t, buf, FS / 2u);
        render(t, buf, FS);
        if (!k)
            ref = harm(buf, 1);
        for (h = 1; h <= 48u && k < 5u; h++)
            p = harm(buf, h) - ref > p ? harm(buf, h) - ref : p;
        if (k < 5u)
            pk[k] = p;
        else
            lo[k - 5u] = harm(buf, 1) - ref;
    }
    CHK(fabs(pk[0]) < 0.5 && fabs(pk[1]) < 0.5 && fabs(pk[2] - 1.0) < 0.7 && fabs(pk[3] - 7.0) < 1.0 && pk[4] > 23.0 && pk[4] < 34.0,
        "the 2-pole's peak at RES 0 25 50 75 100 %%: %.1f %.1f %.1f %.1f %.1f dB (the original's 0 0 1 7 34)", pk[0], pk[1], pk[2],
        pk[3], pk[4]);
    CHK(fabs(lo[0] - 3.7) < 1.0 && fabs(lo[1] + 1.0) < 1.0 && fabs(lo[2] + 4.0) < 1.0 && fabs(lo[3] + 7.0) < 1.0,
        "the 4-pole's low end at RES 0 25 50 100 %%: %.1f %.1f %.1f %.1f dB of the 2-pole's (the original's 3.7 -1 -4 -7)", lo[0],
        lo[1], lo[2], lo[3]);
    {   /* the square LFO: the filter from the knob up, oscillator 1 from the note down (DEPTH 32: 1.6 semitones, 15 steps of the cutoff) */
        int32_t cl = 1 << 30, ch = -1;
        double pl = 1e9, ph = -1e9;
        t = plain();
        t->p[P_E4] = 60, t->p[OBX_SW] = 9, t->p[P_LD_PIT] = 32, t->p[P_LWAVE] = 3, t->p[P_LRATE] = 90;
        trk_note_on(t, 69, 100);
        for (b = 0; b < 3000u; b++) {
            voice_t *q = sounding(t);
            uint32_t p0 = q->ph[0];
            double f;
            engine_block(t);
            track_render(t, o, CTL);
            f = cents((double)(uint32_t)(q->ph[0] - p0) / CTL / 4294967296.0 * FS, 440.0);
            pl = f < pl ? f : pl, ph = f > ph ? f : ph;
            cl = q->s[5] - 1 < cl ? q->s[5] - 1 : cl, ch = q->s[5] - 1 > ch ? q->s[5] - 1 : ch;
        }
        CHK(cl == 60 << 8 && ch > 74 << 8 && ch < 76 << 8 && ph > -2.0 && ph < 2.0 && pl < -150.0 && pl > -170.0,
            "LFO SQUARE: the cutoff between CUT %.1f and %.1f (set 60), the pitch between %+.0f and %+.0f cents: one side", cl / 256.0,
            ch / 256.0, pl, ph);
    }
    {   /* the noise: thirds of an octave, 100 Hz .. 6.4 kHz, against -3 dB an octave (equal power in each) */
        double q[7], mean = 0, dev = 0;
        t = plain();
        t->p[OBX_NOISE] = 100;
        noise_take(t, NBUF / CTL - 200u);
        for (k = 0; k < 7u; k++) {
            double s = 0, f0 = 100.0 * (1u << k), f;
            for (h = 0; h < 48u; h++) {
                f = f0 * pow(2.0, (h / 48.0 - 0.5) / 3.0);
                s += pow(10.0, level(buf, 65536u, f) / 10.0);
            }
            q[k] = 10.0 * log10(s) + 3.01 * k;
            mean += q[k] / 7.0;
        }
        for (k = 0; k < 7u; k++)
            dev = fabs(q[k] - mean) > dev ? fabs(q[k] - mean) : dev;
        CHK(dev < 3.0, "NOISE pink: 100 Hz .. 6.4 kHz within %.1f dB of -3 dB an octave (white: 9)", dev);
    }
}

static void check_track(uint32_t u, cres_t *res)
{
    double d[2][2];
    uint32_t trk_on, k;
    (void)u, (void)res;
    for (trk_on = 0; trk_on < 2u; trk_on++)
        for (k = 0; k < 2u; k++) {
            track_t *t = plain();
            double f0 = note_hz(k ? 72 : 36);
            t->p[P_E4] = 56, t->p[OBX_TRK] = trk_on ? 127 : 0;
            trk_note_on(t, k ? 72 : 36, 100);
            render(t, buf, FS / 2u);
            render(t, buf, FS);
            d[trk_on][k] = (level(buf, FS, f0 * 8.0) + 20.0 * log10(8.0)) - level(buf, FS, f0);
        }
    CHK(fabs(d[1][0] - d[1][1]) < 1.5 && d[0][0] - d[0][1] > 12.0,
        "TRACK: harmonic 8 against the fundamental, C2 and C5: on %.1f / %.1f dB (1 : 1), off %.1f / %.1f dB", d[1][0],
        d[1][1], d[0][0], d[0][1]);
}

static void check_fenv(uint32_t u, cres_t *res)
{
    track_t *t;
    double b0, b1, c0, c1, f12, f36, f0;
    (void)u, (void)res;
    t = plain();                                /* FENV up: bright at the start, dark at the sustain */
    t->p[P_E4] = 30, t->p[P_E7] = 63, t->p[OBX_FATK] = 0, t->p[OBX_FDEC] = 64, t->p[OBX_FSUS] = 0;
    trk_note_on(t, 48, 100);
    render(t, buf, FS / 50u);
    b0 = bright(buf, FS / 50u);
    render(t, buf, FS);
    render(t, buf, FS / 5u);
    b1 = bright(buf, FS / 5u);
    t = plain();                                /* FENV down: the other way */
    t->p[P_E4] = 100, t->p[P_E7] = -64, t->p[OBX_FATK] = 0, t->p[OBX_FDEC] = 64, t->p[OBX_FSUS] = 0;
    trk_note_on(t, 48, 100);
    render(t, buf, FS / 50u);
    c0 = bright(buf, FS / 50u);
    render(t, buf, FS);
    render(t, buf, FS / 5u);
    c1 = bright(buf, FS / 5u);
    CHK(b0 > 2.0 * b1 && c1 > 2.0 * c0, "the filter envelope: FENV +: the attack %.1fx brighter than the sustain, FENV -: %.1fx darker",
        b0 / b1, c1 / c0);
    t = plain();                                /* F-ENV to oscillator 2's pitch: the envelope at 1 (sustain full) */
    t->p[OBX_SW] = 2, t->p[OBX_PENV] = 42, t->p[OBX_FSUS] = 127;
    trk_note_on(t, 45, 100);
    render(t, buf, FS / 4u);
    render(t, buf, FS);
    f12 = cents(pitch_of(buf, FS, 220.0), 220.0);
    t = plain();
    t->p[OBX_SW] = 2, t->p[OBX_PENV] = 126, t->p[OBX_FSUS] = 127;
    trk_note_on(t, 33, 100);
    render(t, buf, FS / 4u);
    render(t, buf, FS);
    f36 = cents(pitch_of(buf, FS, 440.0), 440.0);
    t = plain();                                /* .. and oscillator 1 stays */
    t->p[P_E6] = 0, t->p[OBX_PENV] = 126, t->p[OBX_FSUS] = 127;
    trk_note_on(t, 57, 100);
    render(t, buf, FS / 4u);
    render(t, buf, FS);
    f0 = cents(pitch_of(buf, FS, 220.0), 220.0);
    CHK(fabs(f12) < 3.0 && fabs(f36) < 3.0 && fabs(f0) < 1.0,
        "F-ENV > oscillator 2: 42 = +12 st (%+.1f ct off), 126 = +36 st (%+.1f ct); oscillator 1 unmoved (%+.2f ct)", f12, f36,
        f0);
}

static void check_sync(uint32_t u, cres_t *res)
{
    track_t *t;
    double on1, on2, off1, off2, al;
    uint32_t i;
    (void)u, (void)res;
    /* oscillator 2 alone, a fifth over oscillator 1 (A3 220 Hz -> 329.6 Hz): free, its own line; synced, the
     * master's 220 Hz and its harmonics, nothing at 329.6 (not a multiple of 220) */
    t = plain();
    t->p[OBX_SW] = 2, t->p[P_E2] = 7;
    trk_note_on(t, 57, 100);
    render(t, buf, FS);
    off1 = level(buf, FS, 220.0), off2 = level(buf, FS, note_hz(64));
    t = plain();
    t->p[OBX_SW] = 2, t->p[P_E2] = 7, t->p[OBX_SYNC] = 1;
    trk_note_on(t, 57, 100);
    render(t, buf, FS);
    on1 = level(buf, FS, 220.0), on2 = level(buf, FS, note_hz(64));
    CHK(on1 > off1 + 30.0 && on2 < off2 - 30.0,
        "SYNC: oscillator 2 a fifth up: free %.0f dB at 220 Hz, %.0f at 330; synced %.0f at 220, %.0f at 330", off1, off2, on1,
        on2);
    /* the restart is band-limited: a high note, oscillator 2 at +10 (not a multiple): the strongest line that is
     * no harmonic of the master (an alias), under the fundamental */
    t = plain();
    t->p[OBX_SW] = 2, t->p[P_E2] = 10, t->p[OBX_SYNC] = 1;
    trk_note_on(t, 84, 100);
    render(t, buf, FS);
    al = -1e9;
    for (i = 1; i < 2000u; i++) {
        double f = 20.0 + 10.0 * i, r = f / note_hz(84), l;
        if (fabs(r - floor(r + 0.5)) * note_hz(84) < 30.0)
            continue;
        l = level(buf, FS, f);
        al = l > al ? l : al;
    }
    al -= level(buf, FS, note_hz(84));
    CHK(al < -36.0, "SYNC at C6 (1047 Hz), oscillator 2 at +10: the strongest alias %.1f dB under the fundamental", -al);
}

/* two renders the same, sample for sample? -> the largest difference */
static double same(const double *a, const double *b, uint32_t n)
{
    double d = 0;
    uint32_t i;
    for (i = 0; i < n; i++)
        d = fabs(a[i] - b[i]) > d ? fabs(a[i] - b[i]) : d;
    return d;
}
static void lfo_take(track_t *t, double *x)     /* two phrases (the second restarts the LFO's DELAY), 0.4 s each */
{
    trk_note_on(t, 57, 100);
    render(t, x, FS * 4u / 10u);
    trk_note_off(t, 57);
    render(t, x + FS * 4u / 10u, FS / 10u);
    trk_note_on(t, 60, 100);
    render(t, x + FS / 2u, FS * 4u / 10u);
}
static void check_lfo(uint32_t u, cres_t *res)
{
    track_t *t;
    double d1, d2, d3, d4, d5, lo, hi, f;
    uint32_t i, k;
    (void)u, (void)res;
    for (k = 0; k < 5u; k++) {
        /* 0: oscillator 2 heard, the vibrato on oscillator 1 alone; 1: oscillator 1 heard, on 2 alone; 2: the PWM
         * the same (1 heard, on 2); 3 and 4: on both: not the same */
        for (i = 0; i < 2u; i++) {
            t = plain();
            t->p[P_E0] = t->p[P_E1] = k >= 2u && k != 3u ? 2 : 1;
            t->p[OBX_SW] = k == 0u ? 2 : 1;
            t->p[OBX_LDST] = k == 0u ? 1 | 12 : k == 1u ? 2 | 12 : k == 2u ? 3 | 8 : 15;
            t->p[P_LRATE] = 100, t->p[P_LFADE] = 30;
            if (i)
                t->p[k == 2u || k == 4u ? P_LD_SHP : P_LD_PIT] = 40;
            lfo_take(t, i ? buf2 : buf);
        }
        f = same(buf, buf2, FS * 9u / 10u);
        if (k == 0u) d1 = f; else if (k == 1u) d2 = f; else if (k == 2u) d3 = f; else if (k == 3u) d4 = f; else d5 = f;
    }
    CHK(d1 == 0.0 && d2 == 0.0 && d3 == 0.0 && d4 > 1000.0 && d5 > 1000.0,
        "LFO OSC: the oscillator it does not reach plays as with no LFO (differences %.0f %.0f, PWM %.0f; on both: %.0f, %.0f)",
        d1, d2, d3, d4, d5);
    /* the vibrato's depth: LFO > PITCH 8, a slow sine: the pitch between -10 and +10 cents (8^2 / 63^2 of
     * 6.2 semitones), in fine steps: over 20 different pitches seen (1/16 semitone steps would give 7) */
    t = plain();
    t->p[P_LD_PIT] = 8, t->p[P_LRATE] = 40, t->p[P_LTRIG] = 1;
    trk_note_on(t, 69, 100);
    lo = 1e9, hi = -1e9;
    {
        static double seen[512];
        uint32_t ns = 0, j;
        for (i = 0; i < 12000u; i++) {
            const voice_t *v = &t->v[0];
            int32_t o[CTL];
            uint32_t ph;
            double c;
            for (j = 0; j < NVOICE; j++)
                if (t->v[j].active)
                    v = &t->v[j];
            ph = v->ph[0];
            engine_block(t);
            track_render(t, o, CTL);
            c = cents((double)(uint32_t)(v->ph[0] - ph) / CTL / 4294967296.0 * FS, 440.0);   /* oscillator 1's step */
            lo = c < lo ? c : lo, hi = c > hi ? c : hi;
            for (j = 0; j < ns && seen[j] != c; j++)
                ;
            if (j == ns && ns < 512u)
                seen[ns++] = c;
        }
        CHK(lo < -9.0 && lo > -11.0 && hi > 8.5 && hi < 11.0 && ns > 20u,
            "the vibrato: LFO > PITCH 8: %.1f .. %+.1f cents, %u steps of it seen (fine: no 1/16 semitone stairs)", lo, hi, ns);
    }
    /* .. heard: the same note's line spreads over that range */
    render(t, buf, FS);
    f = pitch_of(buf, FS, 440.0);
    CHK(fabs(cents(f, 440.0)) < 25.0, "the vibrato heard: the strongest line %+.1f cents from A4", cents(f, 440.0));
    /* the modulation panel (service manual [54]), read off the oscillators' steps, block by block */
    {
        static const struct { const char *n; int16_t mw, sw, dep, bend; double lo1, hi1, lo2, hi2, hz; } M[] = {
            {"the lever half way", 64, 12, 0, 0, -442, 442, -442, 442, 5.55},
            {"the lever up", 127, 12, 0, 0, -878, 878, -878, 878, 5.55},
            {".. OSC 1 alone", 127, 4, 0, 0, -878, 878, 0, 0, 5.55},
            {".. a saw: up, twice the rate", 127, 13, 0, 0, 46, 873, 46, 873, 11.1},
            {"DEPTH up, the lever down, PULL ON off", 0, 12, 127, 0, 0, 0, 0, 0, 0},
            {".. PULL ON", 0, 14, 127, 0, -184, 184, -184, 184, 5.55},
            {"the bender up: an octave", 0, 12, 0, 3072, 1200, 1200, 1200, 1200, 0},
            {".. down, NARROW: two semitones", 0, 12 | 32, 0, -3072, -200, -200, -200, -200, 0},
            {".. OSC 2 ONLY", 0, 12 | 16, 0, 3072, 0, 0, 1200, 1200, 0}};
        uint32_t m, k, b, cr;
        for (m = 0; m < NELEM(M); m++) {
            double l[2] = {9e9, 9e9}, h[2] = {-9e9, -9e9}, last = 0, c;
            voice_t *v = 0;
            t = plain();
            t->p[OBX_DRIFT] = t->p[OBX_DET] = t->p[P_LD_PIT] = 0, t->p[OBX_FRQ1] = 60, t->p[OBX_FRQ2] = 0;
            t->p[OBX_MSW] = M[m].sw, t->p[OBX_MDEP] = M[m].dep, t->p[OBX_MRATE] = 42;
            t->mw = (uint8_t)M[m].mw;
            midi_bend_target[t - trk] = midi_bend_q8[t - trk] = M[m].bend;
            trk_note_on(t, 57, 100);
            for (k = 0; k < NVOICE; k++)
                v = t->v[k].active ? &t->v[k] : v;
            render(t, buf, CTL * 4u);
            for (b = cr = 0; b < 4u * FS / CTL; b++) {
                uint32_t p0 = v->ph[0], p1 = v->ph[1];
                render(t, buf, CTL);
                for (k = 0; k < 2u; k++) {
                    c = 1200.0 * log2((uint32_t)(v->ph[k] - (k ? p1 : p0)) / (double)CTL / 4294967296.0 * FS / 220.0);
                    l[k] = c < l[k] ? c : l[k], h[k] = c > h[k] ? c : h[k];
                    if (!k)
                        cr += b && last <= 100 && c > 100, last = c;
                }
            }
            midi_bend_target[t - trk] = midi_bend_q8[t - trk] = 0;
            CHK(fabs(l[0] - M[m].lo1) < 12 && fabs(h[0] - M[m].hi1) < 12 && fabs(l[1] - M[m].lo2) < 12 && fabs(h[1] - M[m].hi2) < 12 &&
                fabs(cr / 4.0 - M[m].hz) < 0.4, "%s: OSC 1 %+.0f .. %+.0f, OSC 2 %+.0f .. %+.0f cents, %.2f Hz", M[m].n, l[0], h[0], l[1], h[1], cr / 4.0);
        }
    }
}

static void check_voices(uint32_t u, cres_t *res)
{
    static const uint8_t CH[9] = {48, 52, 55, 59, 60, 64, 67, 71, 74};
    track_t *t;
    uint32_t i, n8, n9, nu, f;
    double sd = 0, sl = 0, lo = 1e9, hi = -1e9;
    (void)u, (void)res;
    t = plain();
    for (i = 0; i < 8u; i++)
        trk_note_on(t, CH[i], 100);
    render(t, buf, FS / 10u);
    for (n8 = 0, i = 0; i < NVOICE; i++)
        n8 += t->v[i].active != 0;
    trk_note_on(t, CH[8], 100);
    render(t, buf, FS / 10u);
    for (n9 = 0, i = 0; i < NVOICE; i++)
        n9 += t->v[i].active != 0;
    CHK(n8 == 8u && n9 == 8u && ENG_OBX.poly == 8u, "eight voices: 8 keys %u voices, a ninth key takes one (%u)", n8, n9);
    /* DRIFT: each voice a little off: the same key on each of the eight voices in turn */
    for (i = 0; i < NVOICE; i++) {
        voice_t *v;
        double c;
        t = plain();
        t->p[OBX_DRIFT] = 127;
        trk_note_on(t, 69, 100);
        for (v = 0, f = 0; f < NVOICE; f++)
            if (t->v[f].active)
                v = &t->v[f];
        if (v && v != &t->v[i]) {               /* the same voice, at slot i (its number picks its offsets) */
            t->v[i] = *v;
            memset(v, 0, sizeof *v);
            obx_note_on(t, &t->v[i]);
        }
        render(t, buf, FS);
        c = cents(pitch_of(buf, FS, 440.0), 440.0);
        lo = c < lo ? c : lo, hi = c > hi ? c : hi;
    }
    CHK(hi - lo > 6.0 && lo > -15.0 && hi < 15.0, "DRIFT full: the eight voices' oscillator 1 from %+.1f to %+.1f cents", lo, hi);
    /* UNISON and SPREAD (the mix: left and right) */
    host_tracks_init();
    t = &trk[0];
    load(t, preset_of("Uni Lead"));
    t->p[P_REV] = t->p[P_DLY] = t->p[P_CHOR] = 0;
    trk_note_on(t, 57, 100);
    for (nu = 0, f = 0; f < FS; f += CTL) {
        int32_t o[2 * CTL];
        mix_block(o, CTL);
        for (i = 0; i < CTL; i++) {
            double l = o[2 * i], r = o[2 * i + 1];
            sd += (l - r) * (l - r);
            sl += l * l + r * r;
        }
    }
    for (i = 0; i < NVOICE; i++)
        nu += t->v[i].active != 0;
    CHK(t->p[P_VOICE] == V_UNISON && nu >= 2u && sl > 0 && sqrt(sd / sl) > 0.05,
        "UNISON (Uni Lead): one key, %u voices; SPREAD: left and right differ (%.2f)", nu, sl > 0 ? sqrt(sd / sl) : 0.0);
}

/* (OBX_HW 2) each voice at its own place: the two sides' sum the same as with 1's law, note after note, and over the
 * eight as wide within 1 dB; the places all differ and no note stands further out than 1.25 times 1's */
static void check_place(uint32_t u, cres_t *res)
{
    track_t *t;
    uint32_t i, f;
    static int32_t mono[2][8 * 512];
    double w[2][8], q[2] = {0, 0}, mx = 0, bal = 0;
    uint32_t h, k, same = 0, eq = 0;
    (void)u, (void)res;
    for (h = 0; h < 2u; h++) {
        host_tracks_init();
        t = &trk[0];
        load(t, preset_of("Arena Brass"));
        t->p[P_REV] = t->p[P_DLY] = t->p[P_CHOR] = 0;
        t->p[OBX_HW] = (int16_t)(h + 1u);
        *obx_part(t) = (obx_part_t){0};                 /* (the drift's clock from the same time) */
        for (k = 0; k < 8u; k++) {
            double m2 = 0, sm = 0;
            trk_note_on(t, 60, 100);
            for (f = 0; f < 512u; f += CTL) {
                int32_t o[2 * CTL];
                mix_block(o, CTL);
                for (i = 0; i < CTL; i++) {
                    double l = mix_l[i], r = mix_r[i];
                    mono[h][k * 512u + f + i] = mix_l[i] + mix_r[i];
                    m2 += (l + r) * (l + r), sm += (r - l) * (l + r);
                }
            }
            trk_note_off(t, 60);
            for (f = 0; f < 2u * FS; f += CTL) {
                int32_t o[2 * CTL];
                mix_block(o, CTL);
            }
            w[h][k] = sm / m2;
            q[h] += w[h][k] * w[h][k];
        }
    }
    for (i = 0; i < NELEM(mono[0]); i++)
        same += abs(mono[0][i] - mono[1][i]) > 2;
    for (k = 0; k < 8u; k++) {
        mx = fabs(w[1][k]) > mx ? fabs(w[1][k]) : mx;
        bal += w[1][k];
        for (i = 0; i < k; i++)
            eq += fabs(w[1][k] - w[1][i]) < 0.004;
    }
    CHK(!same && !eq && fabs(10.0 * log10(q[1] / q[0])) < 1.0 && mx < 1.25 * sqrt(q[0] / 8.0) && fabs(bal) < 0.01,
        "each voice's own place: the sum as before, the eight %+.2f dB against by turns, the furthest %.2fx, balance %.3f",
        10.0 * log10(q[1] / q[0]), mx / sqrt(q[0] / 8.0), bal);
}

/* any sound at all: every sound parameter anywhere in its range (the panel's, a CC's or a stored one's reach), changed
 * again while the notes sound, keys anywhere: the output bounded, the state sane (the ASan / UBSan build: no overflow) */
static uint32_t fz;
static uint32_t fz_r(uint32_t n) { fz = fz * 1664525u + 1013904223u; return (fz >> 8) % n; }
static void fz_params(track_t *t)
{
    static const uint8_t ID[] = {OBX_FATK, OBX_FDEC, OBX_FSUS, OBX_FREL, OBX_TRK, OBX_SYNC, OBX_NOISE, OBX_PENV, OBX_LDST,
                                 OBX_DRIFT, OBX_POLE, P_ED_FX, P_LD_PIT, P_LD_FLT, P_LD_SHP, P_LRATE, P_LWAVE, P_LFADE,
                                 P_LTRIG, P_GLIDE, P_DETUNE, P_SPRD, P_ATK, P_DEC, P_SUS, P_REL, P_TRANS, P_VOICE};
    uint32_t i;
    for (i = 0; i < NELEM(ID); i++)
        if (fz_r(3u))
            t->p[ID[i]] = (int16_t)(TP[ID[i]].min + (int32_t)fz_r((uint32_t)(TP[ID[i]].max - TP[ID[i]].min + 1)));
    for (i = 0; i < 8u; i++)
        if (fz_r(3u))
            t->p[P_E0 + i] = (int16_t)(ENG_OBX.edit[i].min + (int32_t)fz_r((uint32_t)(ENG_OBX.edit[i].max - ENG_OBX.edit[i].min + 1)));
}
static void check_fuzz(uint32_t u, cres_t *res)
{
    track_t *t = &trk[0];
    int32_t o[CTL], pk = 0;
    uint32_t it, b, i, bad = 0, n = getenv("FUZZ") ? (uint32_t)atoi(getenv("FUZZ")) : 400u;
    (void)u, (void)res;
    fz = 12345u;
    host_tracks_init();
    load(t, 0);
    for (it = 0; it < n; it++) {
        if (!fz_r(8u))
            load(t, fz_r(ENG_OBX.npresets));
        fz_params(t);
        t->mw = (uint8_t)(fz_r(4u) ? 0u : fz_r(128u));
        for (i = 0; i < 1u + fz_r(4u); i++)
            trk_note_on(t, fz_r(128u), 1u + fz_r(127u));
        for (b = 0; b < 40u; b++) {
            if (b == 20u && fz_r(2u))
                fz_params(t);
            if (b == 30u)
                for (i = 0; i < 128u; i++)
                    if (fz_r(2u))
                        trk_note_off(t, i);
            engine_block(t);
            track_render(t, o, CTL);
            for (i = 0; i < CTL; i++) {
                int32_t a = o[i] < 0 ? -o[i] : o[i];
                pk = a > pk ? a : pk;
            }
        }
        for (i = 0; i < NVOICE; i++)
            bad |= t->v[i].active && ((t->v[i].s[4] & OBX_FE_VAL) > (1 << 24) || t->v[i].s[5] < 0 || t->v[i].s[5] > (127 << 8) + 1);
    }
    CHK(pk < 8 * LIM_RAW && !bad, "any sound: %u random ones (every parameter in its range, changed while sounding): peak %d of %d, the state sane",
        n, pk, 8 * LIM_RAW);
}

/* ---- 2 ---- */
static void check_g(void)
{
    double worst = 0;
    int32_t c, last = 0, mono = 1;
    for (c = 0; c <= 127 << 8; c += 3) {
        double fc = 30.0 * pow(16000.0 / 30.0, c / 256.0 / 127.0), g = tan(M_PI * fc / FS) * 16777216.0;
        int32_t q = obx_g(c);
        double e = fabs(q / g - 1.0);
        worst = e > worst ? e : worst;
        mono &= q >= last;
        last = q;
    }
    CHK(worst < 0.001 && mono, "the cutoff's coefficient: within %.2f %% of tan(pi fc / FS), 30 Hz .. 16 kHz, never falling", worst * 100.0);
}

/* ---- 5: clicks (tests/yei_click_test.c) ---- */
static int32_t co[2 * CTL], last_l, last_r;
static int have_last;
static int32_t run(uint32_t nb)                 /* nb blocks: the largest |x[i] - x[i-1]| of either channel */
{
    int32_t m = 0;
    uint32_t b, i;
    for (b = 0; b < nb; b++) {
        mix_block(co, CTL);
        for (i = 0; i < CTL; i++) {
            int32_t l = co[2 * i], r = co[2 * i + 1];
            if (have_last) {
                int32_t a = abs(l - last_l), c = abs(r - last_r);
                m = a > m ? a : m;
                m = c > m ? c : m;
            }
            last_l = l, last_r = r, have_last = 1;
        }
    }
    return m;
}
static void cload(uint32_t pi, int req)
{
    track_t *t = &trk[0];
    if (req)
        host_preset_req(t, ENGI_OBX, pi);
    else
        host_preset(t, ENGI_OBX, pi);
    yei_preset_x(t->p, ENGI_OBX, pi);
    t->p[P_DLY] = t->p[P_REV] = t->p[P_DIST] = t->p[P_CHOR] = 0;
    t->p[P_PAN] = 0;
    t->p[P_LD_PIT] = t->p[P_LD_AMP] = t->p[P_LD_FLT] = t->p[P_LD_SHP] = 0;
    t->p[OBX_DRIFT] = 0;
    t->p[P_SPRD] = 0;
}
static void fresh(const char *name)
{
    uint32_t i;
    host_tracks_init();
    for (i = 0; i < NTRK; i++)
        tr_on[i] = 0;
    mg_q8 = -1;
    cload(preset_of(name), 0);
    have_last = 0;
}
typedef struct { int32_t ev, own; } res_t;
static res_t measure(void (*change)(void), uint32_t after_settle)
{
    res_t r;
    int32_t b, a;
    run(150);
    b = run(100);
    change();
    r.ev = run(30);
    a = run(after_settle);
    r.ev = a > r.ev ? a : r.ev;
    a = run(100);
    r.own = a > b ? a : b;
    return r;
}
static void report(const char *what, res_t r)
{
    int32_t lo = r.own < 32 ? 32 : r.own;
    CHK(r.ev <= lo + lo / 2 + 8, "no click: %-44s jump %6d, the sound's own %6d (x%.2f)", what, (int)r.ev, (int)r.own,
        (double)r.ev / lo);
}
static uint32_t c_id;
static int16_t c_to;
static void c_param(void) { trk[0].p[c_id] = c_to; }
static void c_retrig(void) { trk_note_on(&trk[0], 52, 110); }
static uint32_t pl_pi;
static void c_preset(void)
{
    cload(pl_pi, 1);
    load_req |= 1u;
}
static void pjump(const char *what, const char *pre, uint32_t note, uint32_t id, int a, int b, uint32_t x_id, int x_v)
{
    fresh(pre);
    if (x_id)
        trk[0].p[x_id] = (int16_t)x_v;
    trk[0].p[id] = (int16_t)a;
    trk[0].p[P_SUS] = 127;
    trk_note_on(&trk[0], note, 110);
    c_id = id, c_to = (int16_t)b;
    report(what, measure(c_param, 100));
}
static void check_clicks(uint32_t u, cres_t *res)
{
    res_t r;
    int32_t a;
    (void)u, (void)res;
    pjump("CUT 30 -> 110 (a CC's jump), 2-pole", "Warm Pad", 45, P_E4, 30, 110, P_E7, 0);
    pjump("CUT 110 -> 30, 2-pole", "Warm Pad", 45, P_E4, 110, 30, P_E7, 0);
    pjump("CUT 30 -> 110, 4-pole", "Dark Pad", 45, P_E4, 30, 110, P_E7, 0);
    pjump("CUT 110 -> 20, 4-pole, RES 100", "Dark Pad", 45, P_E4, 110, 20, P_E5, 100);
    pjump("RES 0 -> 127, 2-pole", "Warm Pad", 45, P_E5, 0, 127, 0, 0);
    pjump("RES 127 -> 0, 4-pole", "Dark Pad", 45, P_E5, 127, 0, 0, 0);
    pjump("MIX 0 -> 127", "Warm Pad", 45, P_E6, 0, 127, P_E2, 7);
    pjump("MIX 127 -> 64", "Warm Pad", 45, P_E6, 127, 64, 0, 0);
    fresh("Warm Pad");                          /* FENV 0 -> 63, the filter envelope still (at its sustain at once) */
    trk[0].p[OBX_FATK] = trk[0].p[OBX_FDEC] = 0;
    trk[0].p[P_E7] = 0;
    trk[0].p[P_SUS] = 127;
    trk_note_on(&trk[0], 45, 110);
    c_id = P_E7, c_to = 63;
    report("FENV 0 -> 63 (held at the sustain)", measure(c_param, 100));
    pjump("WAV1 SAW -> PULSE (pad 1 SAW / 1 PULSE)", "Warm Pad", 45, P_E0, 1, 2, P_E6, 0);
    pjump("WAV1 SAW -> TRI", "Warm Pad", 45, P_E0, 1, 0, P_E6, 0);
    pjump("WAV1 TRI -> S+P", "Warm Pad", 45, P_E0, 0, 3, P_E6, 0);
    pjump("WAV2 PULSE -> SAW", "Warm Pad", 45, P_E1, 2, 1, P_E6, 127);
    pjump("4 POLE on (a dark held note)", "Warm Pad", 45, OBX_POLE, 0, 1, P_E4, 40);
    pjump("4 POLE off", "Warm Pad", 45, OBX_POLE, 1, 0, P_E4, 40);
    pjump("4 POLE on, RES 100", "Warm Pad", 45, OBX_POLE, 0, 1, P_E5, 100);
    pjump("SYNC on", "Warm Pad", 45, OBX_SYNC, 0, 1, P_E2, 7);
    pjump("SYNC off", "Warm Pad", 45, OBX_SYNC, 1, 0, P_E2, 7);
    pjump("NOISE on", "Warm Pad", 45, OBX_NOISE, 0, 64, 0, 0);
    pjump("TRACK off", "Warm Pad", 69, OBX_TRK, 127, 0, 0, 0);
    pjump("PW 0 -> 60", "PWM Pad", 45, P_ED_FX, 0, 60, 0, 0);
    pjump("F-ENV > OSC 2 off (42 -> 0), SYNC", "Sync Lead", 45, OBX_PENV, 42, 0, 0, 0);
    /* a retrigger (MONO, the envelope with an attack: from the sustain back up, so louder and brighter for a while than
     * the same note from silence). The change: its first 30 blocks; the sound's own: the rest of the same attack. 8
     * times: the free-running saws' edges fall together now and then */
    r.ev = r.own = 0;
    {
        uint32_t w;
        for (w = 0; w < 8u; w++) {
            fresh("Poly Brass");
            trk[0].p[P_VOICE] = V_MONO;
            trk[0].p[P_ATK] = 30;
            trk_note_on(&trk[0], 40, 110);
            run(250 + 37 * w);
            c_retrig();
            a = run(30);
            r.ev = a > r.ev ? a : r.ev;
            a = run(200);
            r.own = a > r.own ? a : r.own;
        }
    }
    report("a retrigger (MONO, ATK 30), Poly Brass", r);
    /* the same key again in POLY (the voice taken while it sounds: the filter and the phases go on) */
    fresh("Warm Pad");
    trk[0].p[P_VOICE] = V_LEGATO;
    trk_note_on(&trk[0], 52, 110);
    r = measure(c_retrig, 100);
    report("the same key again (LEGATO), Warm Pad", r);
    /* another preset while a note sounds (ui.c: the values, then load_req: voice.c fades the old sound out) */
    fresh("Warm Pad");
    trk_note_on(&trk[0], 45, 110);
    pl_pi = preset_of("Sync Lead");
    report("Warm Pad -> Sync Lead with a note held", measure(c_preset, 400));
    fresh("Power Stab");
    trk[0].p[P_SUS] = 127;
    trk_note_on(&trk[0], 45, 110);
    pl_pi = preset_of("Poly Strings");
    report("Power Stab (4-pole) -> Poly Strings (2-pole)", measure(c_preset, 400));
}

/* ---- 6: the mix; res->db: the loudness of the phrase, the loudest 100 ms (RMS, dB, full scale 0), measured again
 * with the master 18 dB down (the limiter out of the way) ---- */
static void check_mix(uint32_t pi, cres_t *res)
{
    static const uint8_t MEL[4] = {60, 63, 67, 70}, CH[3] = {60, 64, 67};
    const engine_t *en = &ENG_OBX;
    track_t *t = &trk[0];
    uint32_t f, end = 0, i, near = 0, frames = 0, freed = 0, pass;
    int32_t pk = 0;
    double ss = 0, best = 0;
    for (pass = 0; pass < 2u; pass++) {
        host_tracks_init();
        load(t, pi);
        t->p[P_REV] = t->p[P_DLY] = t->p[P_DIST] = 0;   /* (as the panel loads it: jr106.c jr_apply, dry) */
        if (pass)
            song.master_q12 = 512;
        end = freed = frames = 0;
        ss = 0;
        for (f = 0; f < 16u * FS; f += CTL) {
            uint32_t ms = f * 1000u / FS;
            int32_t o[2 * CTL];
            if (ms < 1600u && f % (FS * 4u / 10u) < CTL) {      /* four notes, 0.4 s each */
                uint32_t k = f / (FS * 4u / 10u);
                if (k)
                    trk_note_off(t, MEL[k - 1u]);
                trk_note_on(t, MEL[k], 100);
            }
            if (ms >= 1600u && f - CTL < FS * 16u / 10u && f >= FS * 16u / 10u) {
                trk_note_off(t, MEL[3]);
                for (i = 0; i < 3u; i++)
                    trk_note_on(t, CH[i], 100);
            }
            if (f >= FS * 26u / 10u && f - CTL < FS * 26u / 10u) {
                for (i = 0; i < 3u; i++)
                    trk_note_off(t, CH[i]);
                end = f;
            }
            mix_block(o, CTL);
            for (i = 0; i < CTL; i++) {
                int32_t a = o[2 * i] < 0 ? -o[2 * i] : o[2 * i];
                if (!pass) {
                    pk = a > pk ? a : pk;
                    near += a >= LIM_NEAR;
                }
                ss += (double)o[2 * i] * o[2 * i];
                if (++frames == FS / 10u) {                    /* 100 ms windows */
                    best = ss / frames > best ? ss / frames : best;
                    ss = 0;
                    frames = 0;
                }
            }
            if (end && !freed && busy_now() == 0)
                freed = f;
            if (freed && f > freed + FS)
                break;
        }
        if (!pass && !freed)
            FAIL("%s/%u %s: voices not free 12 s after the note-offs", en->name, pi, en->presets[pi].name);
        if (!pass)
            best = 0;
    }
    if (near)
        FAIL("%s/%u %s: %u samples near full scale (peak %d)", en->name, pi, en->presets[pi].name, near, pk);
    if (pk < LIM_QUIET)
        FAIL("%s/%u %s: silent (peak %d)", en->name, pi, en->presets[pi].name, pk);
    res->db = 10.0 * log10(best / (32768.0 * 32768.0) + 1e-12) + 18.06;   /* (the master's -18 dB back) */
}

/* ---- 7: ns per sample of the whole mix with J-OBX preset pi on part 1 (loaded whole), 8 keys held; as hostsim.c
 * tracks_cost: 2 s to settle, the fastest of four 2 s stretches, in a child. -> the voices sounding in *busy ---- */
#define OBX_WORST 0xFFFFu          /* no preset: the costliest sound the panel can make (S+P both, SYNC, 4 POLE, NOISE,
                                   * the LFO sweeping the filter fast: the coefficients four times a block) */
static double obx_cost(uint32_t pi, uint32_t *busy)
{
    int fd[2];
    pid_t pid;
    double r[2] = {-1, 0};
    if (pipe(fd))
        return -1;
    fflush(stdout);
    if (!(pid = fork())) {
        static const uint8_t NOTES[8] = {48, 52, 55, 59, 60, 64, 67, 71};
        uint64_t ns = 0, best = ~0ull, k, nblk = 8u * FS / CTL, seg = nblk / 4u;
        uint32_t i, bm = 0;
        int32_t o[2 * CTL];
        host_tracks_init();
        for (i = 1; i < NPART; i++)
            host_preset(&trk[i], ENGI_OBX, 0);
        load(&trk[0], pi == OBX_WORST ? preset_of("Screamer") : pi);
        if (pi == OBX_WORST) {                      /* everything on, the cutoff never still */
            int16_t *p = trk[0].p;
            p[P_E0] = p[P_E1] = 3, p[P_E2] = 19, p[P_E6] = 64, p[P_E5] = 100, p[P_E4] = 80;
            p[OBX_SYNC] = 1, p[OBX_POLE] = 1, p[OBX_NOISE] = 64, p[OBX_DRIFT] = 127, p[OBX_PENV] = 60;
            p[P_LRATE] = 104, p[P_LWAVE] = 0, p[P_LFADE] = 0, p[P_LD_FLT] = 30, p[P_LD_SHP] = 30, p[P_LD_PIT] = 6;
        }
        trk[0].p[P_VOICE] = V_POLY;
        trk[0].p[P_SUS] = 127;
        trk[0].p[P_AMODE] = 0;
        trk[0].p[P_TRANS] = 0;
        for (i = 0; i < 8u; i++)
            trk_note_on(&trk[0], NOTES[i], 100);
        for (k = 0; k < 2u * FS / CTL + nblk; k++) {
            uint64_t t0 = now_ns();
            mix_block(o, CTL);
            if (k >= 2u * FS / CTL) {
                ns += now_ns() - t0;
                if ((k - 2u * FS / CTL) % seg == seg - 1u) {
                    best = ns < best ? ns : best;
                    ns = 0;
                }
            }
            if (busy_now() > bm)
                bm = busy_now();
        }
        r[0] = (double)best / (double)(seg * CTL);
        r[1] = bm;
        if (write(fd[1], r, sizeof r) != sizeof r)
            _exit(1);
        _exit(0);
    }
    close(fd[1]);
    if (read(fd[0], r, sizeof r) != sizeof r)
        r[0] = -1;
    close(fd[0]);
    waitpid(pid, 0, 0);
    *busy = (uint32_t)r[1];
    return r[0];
}

int main(void)
{
    const uint32_t np = ENG_OBX.npresets;
    int cpu = !getenv("CPU") || atoi(getenv("CPU")) != 0;
    double lo = 1e9, hi = -1e9;
    uint32_t pi, i, f0;
    cres_t r;

    /* 1, 3 */
    CHK(ENGINES[ENGI_OBX] == &ENG_OBX && NENGINES > ENGI_OBX && eng_ok(ENGI_OBX) && !strcmp(ENG_OBX.name, "OBX") &&
        ENG_OBX.mem == sizeof(obx_part_t) && sizeof(obx_part_t) <= 160u,
        "engine %u is OBX, selectable; its part state %u bytes of the part's engine memory", (unsigned)ENGI_OBX,
        (unsigned)sizeof(obx_part_t));
    CHK(np >= 32u && np <= 64u && np % 8u == 0u && NELEM(OBX_X) == np, "%u presets (32..64, banks of 8), an extras row each", np);
    f0 = fails;
    for (pi = 0; pi < np; pi++) {
        fails += child(check_load, pi).fails;
        fails += child(check_raw, pi).fails;
    }
    CHK(fails == (int)f0, "the presets load (every value in range, names ok); the engine alone: sound, headroom");
    CHK(!strcmp(ENG_OBX.presets[np - 1u].name, "Init"), "the last preset is Init");
    /* 2, 4, 5 */
    check_g();
    fails += child(check_tune, 0).fails;
    fails += child(check_filter, 0).fails;
    fails += child(check_manual, 0).fails;
    fails += child(check_track, 0).fails;
    fails += child(check_fenv, 0).fails;
    fails += child(check_sync, 0).fails;
    fails += child(check_lfo, 0).fails;
    fails += child(check_voices, 0).fails;
    fails += child(check_place, 0).fails;
    fails += child(check_clicks, 0).fails;
    fails += child(check_fuzz, 0).fails;
    /* 6: the mix (the loudness itself, against the other synths': tests/yei_level_test.c) */
    f0 = fails;
    for (pi = 0; pi < np; pi++) {
        r = child(check_mix, pi);
        fails += r.fails;
        lo = r.db < lo ? r.db : lo, hi = r.db > hi ? r.db : hi;
    }
    CHK(fails == (int)f0, "the mix: no preset near full scale, voices free (the phrase %.1f .. %.1f dB)", lo, hi);
    /* 7 */
    if (cpu) {
        uint8_t parts[NPART][3] = {{0}};
        uint32_t busy = 0, nv, worst_pi = 0;
        double idle, juno_v = 0, v, worst = 0, sum = 0;
        const char *jw = "";
        for (i = 0; i < NPART; i++)
            parts[i][0] = ENGI_JUNO;
        idle = tracks_cost((const uint8_t (*)[3])parts, &busy);
        parts[0][2] = 8;
        for (pi = 0; pi < 64u; pi++) {
            double ns;
            parts[0][1] = (uint8_t)pi;
            ns = tracks_cost((const uint8_t (*)[3])parts, &busy);
            v = busy ? (ns - idle) / busy : 0;
            if (v > juno_v)
                juno_v = v, jw = ENG_JUNO.presets[pi].name;
        }
        for (pi = 0; pi < np; pi++) {
            double ns = obx_cost(pi, &nv);
            v = nv ? (ns - idle) / nv : 0;
            sum += v;
            if (nv != 8u)
                FAIL("%u %s: %u voices with 8 keys held", pi, ENG_OBX.presets[pi].name, nv);
            if (v > worst)
                worst = v, worst_pi = pi;
            if (getenv("VERBOSE"))
                printf("  %2u %-12s %5.1f ns a voice (%.2f x JUNO's heaviest)\n", pi, ENG_OBX.presets[pi].name, v, v / juno_v);
        }
        CHK(juno_v > 0 && worst <= OBX_CPU_MAX * juno_v,
            "CPU, ns a sample a voice: JUNO's heaviest %.1f (%s); J-OBX mean %.1f (%.2fx), heaviest %.1f (%s): %.2fx (max %.1f)",
            juno_v, jw, sum / np, sum / np / juno_v, worst, ENG_OBX.presets[worst_pi].name, worst / juno_v, OBX_CPU_MAX);
        v = obx_cost(OBX_WORST, &nv);
        v = nv ? (v - idle) / nv : 0;
        CHK(nv == 8u && v <= OBX_CPU_MAX * juno_v, "CPU, the costliest sound of the panel (S+P x2, SYNC, 4 POLE, NOISE, the LFO on the filter): %.1f ns, %.2fx",
            v, v / juno_v);
    }
    printf("yei obx: %s\n", fails ? "FAILED" : "all ok");
    return fails != 0;
}
#endif
