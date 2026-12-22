/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya (LIVEnPERF) */
/* LIVEnPERF Yei Edition: host tests of J-DX7 (FM6, engine 12: eng_fm6.c around fm6_core.c, its Yei patches and presets
 * yei_dx7_patches.h, its panel yei_panels_dx7.c), with the same sources as the firmware (through hostsim.c, as
 * yei_engines_test.c):
 *   1. the engine is in the table with the Yei's voices; the 64 presets, eight banks of eight: each loads as ui.c
 *      apply_preset_to loads it (the defaults, the preset, its patch, LEVEL and extras: eng_fm6.c fm6_track_loaded):
 *      every value in range, the names short, capitalised, different and free of trademarks, its ALG / FB the patch's,
 *      the faders neutral (the patch as written reaches the voices), the header what tools/gen_yei_dx7.py gives;
 *   2. the engine alone (voice.c track_render, no FX): one held note at seven pitches and an 8-key chord, per preset:
 *      sound, no sample past the voice's headroom, DC bounded; the touch: a harder key is never softer; a key played
 *      again over its own tail sounds as the first time (OSC KEY SYNC, the percussive patches);
 *   3. the whole mix (mix_block): a phrase (four notes, a chord, the release, the tail): no sample near full scale, not
 *      silent, every voice free 12 s after the last note-off; the loudness against JUNO's median (LEVELS=1 prints what
 *      each preset's LEVEL should be: tools/yei_dx7_sounds.py level=); mono presets a little under (one voice against
 *      the phrase's chord);
 *   4. the macros: ALGORITHM (all 32 sound and stay in the headroom), FEEDBACK, TIMBRE, MOD RATIO, MOD TIME, VEL SENS,
 *      DETUNE; the faders ATTACK DECAY SUSTAIN RELEASE on the carriers; the operator switches (P_ED_FX, each bit its
 *      operator); the mod wheel's vibrato (+-50 cents, 5.5 Hz) and the LFO's (LFO > SHP: in cents, smooth, the feedback
 *      untouched); velocity (the patch's sensitivity, UNISON's share undone); eight voices and no more;
 *   5. the panel: every knob a real parameter shown as its format allows, the FX page J-106's with LEVEL first, the
 *      pads (OP 1..6 switch their operator and show carrier / modulator / off, MONO UNISON GLIDE CHORUS LFO WAVE TREMOLO
 *      do something and stay in range), SEQ / SEQ PLAY on and off again;
 *   6. CPU: ns per sample per voice of each preset with 8 keys held, against JUNO's heaviest of its first 64 patches
 *      (hostsim.c tracks_cost), at most YEI_CPU_MAX JUNO voices (CPU=0 skips this part).
 *   cc -O1 -w -Ibuild/gen -Ifirmware/src -Itests -o build/host/yei_dx7_test tests/yei_dx7_test.c -lm   (in yei/) */
#define JR_HOST 1                 /* (the Yei build: core.h YEI) */
#define main hostsim_main
#include "hostsim.c"
#undef main

/* the framework's part the panel calls (jr106.c), as tests/yei_panels_test.c has it */
static uint32_t puts_n;
static void yei_put(track_t *t, uint32_t id, int32_t v)
{
    t->p[id] = (int16_t)v;
    puts_n++;
}
static void yei_manual(void) {}
static void yei_put_moment(track_t *t, uint32_t id, int32_t v) { t->p[id] = (int16_t)v; }
static uint8_t ypn_which;
static uint32_t jr_load_gen = 1;
static uint32_t jr_cur(const track_t *t) { (void)t; return 0; }
static char said[64];
static void ui_say(const char *a, const char *b) { snprintf(said, sizeof said, "%s%s", a, b); }
#include "../firmware/src/yei_panel.h"
#include "../firmware/src/yei_panels_dx7.c"

#define YEI_CPU_MAX 1.6           /* a J-DX7 voice: at most this many JUNO voices */
#define LIM_RAW (8 * 32768)       /* one voice into track_render (yei_engines_test.c) */
#define LIM_NEAR 30000
#define LIM_QUIET 250
#define DB_POLY 3.0               /* a preset's loudness: JUNO's median +- this */
#define DB_MONO_LO 6.0            /* a mono preset's (one voice against the phrase's three): from this under .. */
#define DB_MONO_HI 1.0            /* .. to this over */
#define E ENGI_FM6
#define NP (ENG_FM6.npresets)

static int fails;
#define FAIL(...) (printf("FAIL: " __VA_ARGS__), printf("\n"), fails++)
#define CHECK(c, ...) do { if (!(c)) FAIL(__VA_ARGS__); } while (0)

static int kept(uint32_t i)                     /* ui.c param_kept */
{
    return i == P_LEVEL || i == P_PAN || i == P_MUTE || (i >= P_AMODE && i <= P_SGATE) ||
           (i >= P_SLCR && i <= P_SLDEPTH) || i == P_CHRD || i == P_VOIC || i == P_SQNT;
}
/* factory preset pi of engine e into track t, as ui.c apply_preset_to (with the Yei extras) */
static void load(track_t *t, uint32_t e, uint32_t pi)
{
    uint32_t i;
    for (i = 0; i < P_E0; i++)
        if (!kept(i) || i == P_LEVEL)
            t->p[i] = TP[i].def;
    host_preset(t, e, pi);
    yei_preset_x(t->p, e, pi);
}
static uint32_t preset_of(const char *name)
{
    uint32_t pi;
    for (pi = 0; pi < NP; pi++)
        if (!strcmp(ENG_FM6.presets[pi].name, name))
            return pi;
    FAIL("no preset '%s'", name);
    return 0;
}
/* part 1 as at boot with preset pi, the keyboard's octave as written (the basses' RANGE left out) */
static track_t *fresh(uint32_t pi)
{
    track_t *t = &trk[0];
    uint32_t k;
    host_tracks_init();
    for (k = 0; k < NVOICE; k++)
        memset(&t->v[k], 0, sizeof t->v[k]);
    load(t, E, pi);
    t->p[P_TRANS] = 0;
    t->mw = 0;
    return t;
}
/* .. with the init voice (one sine carrier), every macro and the LFO at rest: a pure tone to measure pitch on */
static track_t *fresh_sine(void)
{
    track_t *t = fresh(0);
    uint8_t v[FP_SIZE + 1u];
    uint32_t i;
    fm6_unpack(FM6_INIT, v);
    fm6_set_patch(0, v);
    for (i = 0; i < 7u; i++)
        t->p[P_E0 + i] = (int16_t)ENG_FM6.edit[i].def;
    t->p[P_E0] = 1, t->p[P_E1] = 0, t->p[P_E7] = (int16_t)FM6_OWN;
    fm6_slot[0] = (uint8_t)FM6_OWN;
    t->p[P_LD_SHP] = t->p[P_LD_AMP] = t->p[P_LD_FLT] = t->p[P_LD_PIT] = 0;
    t->p[P_LFADE] = t->p[P_GLIDE] = t->p[P_ED_FX] = 0;
    t->p[P_VOICE] = V_POLY;
    return t;
}

typedef struct { double rms, bright; int32_t pk; } stat_t;
/* n samples of part 1 (whole blocks) into w (0: not kept) */
static stat_t run(track_t *t, uint32_t n, int32_t *w)
{
    stat_t s = {0, 0, 0};
    double ss = 0, sd = 0, prev = 0;
    uint32_t b, i, m = 0;
    for (b = 0; b < n / CTL; b++) {
        int32_t o[CTL];
        engine_block(t);
        track_render(t, o, CTL);
        for (i = 0; i < CTL; i++) {
            int32_t a = o[i] < 0 ? -o[i] : o[i];
            double x = o[i];
            s.pk = a > s.pk ? a : s.pk;
            ss += x * x;
            sd += (x - prev) * (x - prev);
            prev = x;
            if (w)
                w[m] = o[i];
            m++;
        }
    }
    s.rms = m ? sqrt(ss / m) : 0;
    s.bright = ss > 0 ? sqrt(sd / ss) * FS / 6.2831853 : 0;   /* the RMS frequency: how bright */
    return s;
}
static double db(double a, double b) { return 20.0 * log10((a + 1e-9) / (b + 1e-9)); }

/* the pitch of a tone, cycle by cycle (rising zero crossings, interpolated): cents peak to peak around its mean, how
 * often it swings (Hz) and the largest step from one cycle to the next (cents) */
static void pitch_track(const int32_t *w, uint32_t n, double *pp, double *rate, double *step)
{
    static double f[8192];
    uint32_t i, nf = 0, sw = 0;
    double last = -1, lo = 1e9, hi = 0, mean = 0, mxs = 0;
    for (i = 1; i < n && nf < 8192u; i++)
        if (w[i - 1] < 0 && w[i] >= 0) {
            double x = (double)(i - 1) + (double)-w[i - 1] / ((double)w[i] - w[i - 1]);
            if (last >= 0)
                f[nf++] = FS / (x - last);
            last = x;
        }
    for (i = 2; i + 2 < nf; i++) {                  /* (the first and last cycles: the envelope's edges) */
        lo = f[i] < lo ? f[i] : lo;
        hi = f[i] > hi ? f[i] : hi;
        mean += f[i];
        if (i > 2) {
            double d = 1200.0 * fabs(log2(f[i] / f[i - 1]));
            mxs = d > mxs ? d : mxs;
        }
    }
    mean /= nf > 4u ? nf - 4u : 1u;
    for (i = 3; i + 2 < nf; i++)
        sw += (f[i - 1] < mean) != (f[i] < mean);
    *pp = nf > 4u ? 1200.0 * log2(hi / lo) : 0;
    *rate = nf > 4u ? sw / 2.0 / ((double)n / FS) : 0;
    *step = mxs;
}

/* every check that renders a whole preset in a child of a process that never rendered (yei_engines_test.c) */
typedef struct { int fails; double db; uint32_t dc; } cres_t;
static int child_quiet;
static cres_t child(void (*fn)(uint32_t, uint32_t, cres_t *), uint32_t e, uint32_t pi)
{
    int fd[2];
    pid_t pid;
    cres_t r = {1, 0, 0};
    if (pipe(fd))
        return r;
    fflush(stdout);
    if (!(pid = fork())) {
        cres_t c = {0, 0, 0};
        if (child_quiet && !freopen("/dev/null", "w", stdout))
            _exit(1);
        fails = 0;
        fn(e, pi, &c);
        c.fails = fails;
        fflush(stdout);
        if (write(fd[1], &c, sizeof c) != sizeof c)
            _exit(1);
        _exit(0);
    }
    close(fd[1]);
    if (read(fd[0], &r, sizeof r) != sizeof r)
        r.fails = 1, printf("FAIL: engine %u preset %u: the check crashed\n", e, pi);
    close(fd[0]);
    waitpid(pid, 0, 0);
    return r;
}

/* ---- 1: the presets as loaded ---- */
static void check_load(uint32_t e, uint32_t pi, cres_t *res)
{
    static const char *const TM[] = {"DX", "YAMAHA", "ROLAND", "JUPITER", "JUNO", "OBERHEIM", "CASIO", "KORG", "MOOG",
                                     "PROPHET", "SEQUENTIAL", "HAMMOND", "LESLIE", "RHODES", "FENDER", "WURLI", "HOHNER",
                                     "CLAVINET", "DYNO", "MELLOTRON", "FARFISA", "VOX", "SYNCLAV", "FAIRLIGHT", "LATELY"};
    const preset_t *ps = &ENG_FM6.presets[pi];
    const char *nm = ps->name;
    track_t *t = &trk[0];
    uint8_t v[FP_SIZE + 1u], car;
    char up[24];
    uint32_t i, k;
    (void)e;
    (void)res;
    host_tracks_init();
    load(t, E, pi);
    if (strlen(nm) > 12u || !nm[0])
        FAIL("%u %s: name over 12 characters (or none)", pi + 1u, nm);
    for (i = 0, k = 0; nm[i]; i++)
        k += nm[i] >= 'a' && nm[i] <= 'z';
    if (nm[0] < 'A' || nm[0] > 'Z' || !k)
        FAIL("%u %s: not capitalised as the Yei's other presets", pi + 1u, nm);
    for (i = 0; nm[i] && i < 23u; i++)
        up[i] = (char)(nm[i] >= 'a' && nm[i] <= 'z' ? nm[i] - 32 : nm[i]);
    up[i] = 0;
    for (k = 0; k < NELEM(TM); k++)
        if (strstr(up, TM[k]))
            FAIL("%u %s: a trademark in the name", pi + 1u, nm);
    for (k = 0; k < pi; k++)
        if (!strcmp(ENG_FM6.presets[k].name, nm))
            FAIL("%u %s: preset %u has the same name", pi + 1u, nm, k + 1u);
    for (i = 0; i < P_E0; i++)
        if (t->p[i] < TP[i].min || t->p[i] > TP[i].max)
            FAIL("%u %s: parameter %u = %d out of %d..%d", pi + 1u, nm, i, t->p[i], TP[i].min, TP[i].max);
    for (i = 0; i < 8u; i++)
        if (t->p[P_E0 + i] < ENG_FM6.edit[i].min || t->p[P_E0 + i] > ENG_FM6.edit[i].max)
            FAIL("%u %s: E%u = %d out of %d..%d", pi + 1u, nm, i, t->p[P_E0 + i], ENG_FM6.edit[i].min, ENG_FM6.edit[i].max);
    /* the preset is its patch: SLOT its number, ALG and FB the patch's own, the faders neutral */
    fm6_unpack(FM6_FACTORY[pi], v);
    if (t->p[P_E7] != (int32_t)pi || memcmp(v, fm6_patch[0], FP_SIZE))
        FAIL("%u %s: SLOT %d, or the track's patch is not factory patch %u", pi + 1u, nm, t->p[P_E7], pi + 1u);
    if (t->p[P_E0] != v[FP_ALG] + 1 || t->p[P_E1] != v[FP_FB])
        FAIL("%u %s: ALG %d FB %d, the patch's %u %u", pi + 1u, nm, t->p[P_E0], t->p[P_E1], v[FP_ALG] + 1u, v[FP_FB]);
    if (t->p[P_E2] || t->p[P_E3] || t->p[P_E4] || t->p[P_E5])
        FAIL("%u %s: TIMBRE / MOD RATIO / MOD TIME / VEL SENS not 0 (the patch is the sound)", pi + 1u, nm);
    if (t->p[P_ATK] != 0 || t->p[P_DEC] != 64 || t->p[P_SUS] != 64 || t->p[P_REL] != 64)
        FAIL("%u %s: the faders %d %d %d %d (0 64 64 64: the patch's envelopes)", pi + 1u, nm, t->p[P_ATK], t->p[P_DEC],
             t->p[P_SUS], t->p[P_REL]);
    if (t->p[P_LEVEL] != DX7_LV[pi])
        FAIL("%u %s: LEVEL %d, DX7_LV %u", pi + 1u, nm, t->p[P_LEVEL], DX7_LV[pi]);
    for (i = 0; i < 8u; i += 2u)
        if (DX7_X[pi].x[i] && t->p[DX7_X[pi].x[i] - 1] != DX7_X[pi].x[i + 1u])
            FAIL("%u %s: its extra parameter %d is %d, not %d", pi + 1u, nm, DX7_X[pi].x[i] - 1, t->p[DX7_X[pi].x[i] - 1],
                 DX7_X[pi].x[i + 1u]);
    if (t->p[P_REV] || t->p[P_DLY] || t->p[P_DIST] || t->p[P_ED_FX])
        FAIL("%u %s: reverb / delay / drive sends or an operator off", pi + 1u, nm);
    /* through the macros at rest the patch reaches the voices as written (but ALG / FB, the same values) */
    t->p[P_TRANS] = 0;
    trk_note_on(t, 60, 100);
    engine_block(t);
    if (memcmp(fm6_eff[0].p, fm6_patch[0], FP_SIZE) || fm6_eff[0].alg != v[FP_ALG] || fm6_eff[0].fb != v[FP_FB])
        FAIL("%u %s: the macros at rest change the patch", pi + 1u, nm);
    for (i = 0; i < 6u; i++)
        if (fm6_eff[0].dt[i] && !t->p[P_E6])
            FAIL("%u %s: DETUNE 0 moves operator %u", pi + 1u, nm, 6u - i);
    /* at least one carrier sounds, every byte of the packed record is 7 bits and unpacks to itself */
    car = (uint8_t)fm6_carriers(v[FP_ALG]);
    for (i = 0, k = 0; i < 6u; i++)
        k += ((car >> i) & 1u) && v[i * FP_OP + FP_OL] >= 60u;
    if (!k)
        FAIL("%u %s: no carrier of algorithm %u has a level", pi + 1u, nm, v[FP_ALG] + 1u);
    {
        uint8_t pk[FM6_PACKED];
        fm6_pack(v, pk);
        if (memcmp(pk, FM6_FACTORY[pi], FM6_PACKED))
            FAIL("%u %s: its packed record does not unpack and pack to itself", pi + 1u, nm);
    }
}

/* ---- 2: the engine alone ---- */
static void check_raw(uint32_t e, uint32_t pi, cres_t *res)
{
    static const uint8_t NOTE[7] = {24, 36, 48, 60, 72, 84, 96};
    static const uint8_t CH[8] = {48, 52, 55, 59, 60, 64, 67, 71};
    const char *nm = ENG_FM6.presets[pi].name;
    uint32_t r, k, b, i;
    (void)e;
    for (r = 0; r < 8u; r++) {                  /* 0..6 one note, 7 the chord */
        track_t *t = fresh(pi);
        int64_t sum = 0, ab = 0;
        int32_t pk = 0, o[CTL];
        t->p[P_VOICE] = V_POLY;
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
                sum += o[i];
                ab += a;
            }
        }
        if (pk > (r < 7u ? LIM_RAW : 8 * LIM_RAW))
            FAIL("%u %s: engine output %d past its headroom (%s)", pi + 1u, nm, pk, r < 7u ? "one note" : "chord");
        if (pk < 200)
            FAIL("%u %s: engine silent at note %u (peak %d)", pi + 1u, nm, r < 7u ? NOTE[r] : 0u, pk);
        if (ab && (sum < 0 ? -sum : sum) * 2 > ab)
            res->dc |= 1u << r;
    }
}

/* the level of the next n samples of part 1, dB, through a 600 Hz high-pass (about how the ear weighs it) */
static double a_level(track_t *t, uint32_t n)
{
    double sa = 0, lp = 0, c = 1.0 - exp(-6.2831853 * 600.0 / FS);
    uint32_t b, i;
    for (b = 0; b < n / CTL; b++) {
        int32_t o[CTL];
        engine_block(t);
        track_render(t, o, CTL);
        for (i = 0; i < CTL; i++) {
            double x = o[i], h;
            lp += c * (x - lp);
            h = x - lp;
            sa += h * h;
        }
    }
    return 10.0 * log10(sa / (n ? n : 1u) + 1e-9);
}
/* the touch. Harder is never softer: the level of the note's start (0.4 s; 1.5 s of a slow attack) at six velocities
 * (the carriers of a patch start together: what the modulators add never takes the sum down). A patch with OSC KEY
 * SYNC: the key again over its own tail (the same voice, voice.c voice_alloc) starts as the first time, wherever the
 * detuned operators had drifted to */
static void check_touch(uint32_t e, uint32_t pi, cres_t *res)
{
    static const uint8_t V[6] = {1, 64, 85, 100, 115, 127};
    static const uint16_t GAP[5] = {130, 170, 230, 290, 370};
    const char *nm = ENG_FM6.presets[pi].name;
    int sync = (FM6_FACTORY[pi][111] >> 3) & 1;
    double lv[6], first = 0;
    uint32_t k, j, bad = 0;
    track_t *t;
    (void)e;
    (void)res;
    for (k = 0; k < 6u; k++) {
        t = fresh(pi);
        t->p[P_VOICE] = V_POLY;
        trk_note_on(t, 60, V[k]);
        lv[k] = a_level(t, sync ? FS * 4u / 10u : FS * 3u / 2u);
        for (j = 0; j < k; j++)
            bad += lv[j] > lv[k] + 1.5;
    }
    if (bad)
        FAIL("%u %s: a harder key is softer: velocity 1 64 85 100 115 127 give %.1f %.1f %.1f %.1f %.1f %.1f dB", pi + 1u, nm,
             lv[0], lv[1], lv[2], lv[3], lv[4], lv[5]);
    if (!sync)
        return;
    t = fresh(pi);
    t->p[P_VOICE] = V_POLY;
    t->p[P_LD_AMP] = t->p[P_LD_SHP] = t->p[P_LD_FLT] = 0;      /* (the LFO would move the level from note to note) */
    for (k = 0; k < 5u; k++) {
        double l;
        trk_note_on(t, 60, 100);
        l = a_level(t, FS / 10u);
        trk_note_off(t, 60);
        run(t, FS / 1000u * GAP[k], 0);
        if (!k)
            first = l;
        else if (fabs(l - first) > 0.5)
            FAIL("%u %s: the key again (%u): %.1f dB, the first time %.1f", pi + 1u, nm, k + 1u, l, first);
    }
}

/* ---- 3: the mix; res->db: the loudness of the phrase, the loudest 100 ms (RMS, dB, full scale 0), measured again
 * with the master 18 dB down (the limiter out of the way) (yei_engines_test.c check_mix) ---- */
static void check_mix(uint32_t e, uint32_t pi, cres_t *res)
{
    static const uint8_t MEL[4] = {60, 63, 67, 70}, CH[3] = {60, 64, 67};
    const engine_t *en = ENGINES[e];
    track_t *t = &trk[0];
    uint32_t f, end = 0, i, near = 0, frames = 0, freed = 0, pass;
    int32_t pk = 0;
    double ss = 0, best = 0;
    for (pass = 0; pass < 2u; pass++) {
        host_tracks_init();
        load(t, e, pi);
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
            FAIL("%s/%u %s: voices not free 12 s after the note-offs", en->name, pi + 1u, en->presets[pi].name);
        if (!pass)
            best = 0;
    }
    if (near)
        FAIL("%s/%u %s: %u samples near full scale (peak %d)", en->name, pi + 1u, en->presets[pi].name, near, pk);
    if (pk < LIM_QUIET)
        FAIL("%s/%u %s: silent (peak %d)", en->name, pi + 1u, en->presets[pi].name, pk);
    res->db = 10.0 * log10(best / (32768.0 * 32768.0) + 1e-12) + 18.06;   /* (the master's -18 dB back) */
}

/* ---- 4: the macros ---- */
static void check_macros(void)
{
    static int32_t w[2 * FS];
    const uint32_t tine = preset_of("Tine Piano"), organ = preset_of("Full Organ"), brass = preset_of("Brass Sect"),
                   strg = preset_of("Strings");
    track_t *t;
    stat_t a, b, c;
    uint32_t k, n;
    int f0 = fails;

    /* ALGORITHM: every one of the 32 sounds and stays in the headroom, on a patch with all six operators up */
    for (k = 1; k <= 32u; k++) {
        t = fresh(brass);
        t->p[P_E0] = (int16_t)k;
        trk_note_on(t, 60, 127);
        a = run(t, FS / 4u, 0);
        CHECK(a.pk >= 200 && a.pk <= LIM_RAW, "ALGORITHM %u: peak %d (silent, or past the headroom)", k, a.pk);
        CHECK(fm6_eff[0].alg == k - 1u, "ALGORITHM %u: the voices play algorithm %u", k, fm6_eff[0].alg + 1u);
    }
    t = fresh(tine);                            /* (5: three pairs) against 32 (six carriers): louder, duller */
    trk_note_on(t, 60, 100);
    a = run(t, FS / 4u, 0);
    t = fresh(tine);
    t->p[P_E0] = 32;
    trk_note_on(t, 60, 100);
    b = run(t, FS / 4u, 0);
    CHECK(b.rms > a.rms * 1.1 && b.bright < a.bright, "ALGORITHM 32 on Tine Piano: not louder and duller than its 5 (%.0f %.0f Hz -> "
          "%.0f %.0f Hz)", a.rms, a.bright, b.rms, b.bright);

    /* FEEDBACK: 0 .. 7 on a patch whose feedback operator is up: brighter */
    t = fresh(strg);
    t->p[P_E1] = 0;
    trk_note_on(t, 48, 100);
    run(t, FS / 2u, 0);
    a = run(t, FS / 2u, 0);
    t = fresh(strg);
    t->p[P_E1] = 7;
    trk_note_on(t, 48, 100);
    run(t, FS / 2u, 0);
    b = run(t, FS / 2u, 0);
    CHECK(b.bright > a.bright * 1.2, "FEEDBACK 7 on Strings: not brighter than 0 (%.0f -> %.0f Hz)", a.bright, b.bright);
    CHECK(fm6_eff[0].fb == 7u, "FEEDBACK 7: the voices have %u", fm6_eff[0].fb);

    /* TIMBRE: down, the patch's, up: brighter each time; the level about the same (carriers untouched) */
    {
        stat_t s[3];
        static const int8_t V[3] = {-24, 0, 24};
        for (k = 0; k < 3u; k++) {
            t = fresh(brass);
            t->p[P_E2] = V[k];
            trk_note_on(t, 48, 100);
            run(t, FS / 2u, 0);
            s[k] = run(t, FS / 2u, 0);
        }
        CHECK(s[0].bright * 1.15 < s[1].bright && s[1].bright * 1.15 < s[2].bright,
              "TIMBRE -24 / 0 / +24 on Brass Sect: %.0f %.0f %.0f Hz (each brighter)", s[0].bright, s[1].bright, s[2].bright);
        CHECK(fabs(db(s[0].rms, s[1].rms)) < 6.0 && fabs(db(s[2].rms, s[1].rms)) < 6.0,
              "TIMBRE moves the level: %.1f / %.1f dB", db(s[0].rms, s[1].rms), db(s[2].rms, s[1].rms));
    }

    /* MOD RATIO: +1 another family of partials (a different sound, as loud); a fixed-frequency operator is left */
    t = fresh(tine);
    trk_note_on(t, 60, 100);
    a = run(t, FS / 4u, 0);
    t = fresh(tine);
    t->p[P_E3] = 1;
    trk_note_on(t, 60, 100);
    b = run(t, FS / 4u, 0);
    CHECK(fabs(b.bright - a.bright) > a.bright * 0.05 && fabs(db(b.rms, a.rms)) < 4.0,
          "MOD RATIO +1 on Tine Piano: %.0f Hz %.0f -> %.0f Hz %.0f", a.bright, a.rms, b.bright, b.rms);
    {
        uint8_t v[FP_SIZE + 1u];
        fm6_unpack(FM6_FACTORY[tine], v);       /* (algorithm 5: OP2 4 6 modulate; the patch's sixth operator first) */
        for (k = 0; k < 6u; k++) {
            int mod = !((fm6_carriers(4) >> k) & 1u);
            CHECK(fm6_eff[0].p[k * FP_OP + FP_FC] == v[k * FP_OP + FP_FC] + (mod ? 1 : 0),
                  "MOD RATIO +1: operator %u's ratio %u (the patch's %u, %s)", 6u - k, fm6_eff[0].p[k * FP_OP + FP_FC],
                  v[k * FP_OP + FP_FC], mod ? "a modulator" : "a carrier");
        }
    }

    /* MOD TIME: longer: the brightness lasts (brighter half a second in), shorter: gone sooner */
    {
        stat_t s[3];
        static const int8_t V[3] = {-40, 0, 40};
        for (k = 0; k < 3u; k++) {
            t = fresh(tine);
            t->p[P_E4] = V[k];
            trk_note_on(t, 48, 110);
            run(t, FS * 4u / 10u, 0);
            s[k] = run(t, FS * 2u / 10u, 0);
        }
        CHECK(s[0].bright < s[1].bright && s[1].bright < s[2].bright, "MOD TIME -40 / 0 / +40 on Tine Piano, 0.4 s in: %.0f %.0f "
              "%.0f Hz (each brighter)", s[0].bright, s[1].bright, s[2].bright);
    }

    /* VEL SENS: more of it: a soft note softer and duller, a hard one no softer; less: soft and hard nearer */
    {
        double lv[3][2];
        static const int8_t V[3] = {-7, 0, 7};
        uint32_t vl;
        for (k = 0; k < 3u; k++)
            for (vl = 0; vl < 2u; vl++) {
                t = fresh(tine);
                t->p[P_E5] = V[k];
                trk_note_on(t, 60, vl ? 127 : 50);
                lv[k][vl] = run(t, FS / 5u, 0).rms;
            }
        CHECK(db(lv[2][1], lv[2][0]) > db(lv[1][1], lv[1][0]) + 3.0 && db(lv[1][1], lv[1][0]) > db(lv[0][1], lv[0][0]) + 1.0,
              "VEL SENS -7 / 0 / +7 on Tine Piano: velocity 127 over 50 by %.1f / %.1f / %.1f dB (each more)",
              db(lv[0][1], lv[0][0]), db(lv[1][1], lv[1][0]), db(lv[2][1], lv[2][0]));
        CHECK(db(lv[1][1], lv[1][0]) > 2.0, "Tine Piano: velocity 127 only %.1f dB over 50", db(lv[1][1], lv[1][0]));
    }

    /* DETUNE: the carriers apart (up to 12 cents from one to the next): two sines of one pitch beat */
    {
        double lo[2] = {1e12, 1e12}, hi[2] = {0, 0};
        for (k = 0; k < 2u; k++) {
            uint8_t v[FP_SIZE + 1u];
            t = fresh_sine();
            fm6_unpack(FM6_INIT, v);
            v[4u * FP_OP + FP_OL] = 99;         /* OP2 as OP1; algorithm 32: both carriers */
            fm6_set_patch(0, v);
            t->p[P_E0] = 32;
            t->p[P_E6] = k ? 127 : 0;
            trk_note_on(t, 60, 100);
            run(t, FS / 2u, 0);
            for (n = 0; n < 40u; n++) {         /* 2 s in 50 ms windows */
                double r = run(t, FS / 20u, 0).rms;
                lo[k] = r < lo[k] ? r : lo[k];
                hi[k] = r > hi[k] ? r : hi[k];
            }
        }
        CHECK(db(hi[0], lo[0]) < 0.5 && db(hi[1], lo[1]) > 12.0, "DETUNE 0 / 127 on two sine carriers: the level moves %.1f / "
              "%.1f dB (still / beating)", db(hi[0], lo[0]), db(hi[1], lo[1]));
    }

    /* the faders on the carriers. ATTACK: slower */
    t = fresh(organ);
    trk_note_on(t, 60, 100);
    a = run(t, FS / 20u, 0);
    t = fresh(organ);
    t->p[P_ATK] = 100;
    trk_note_on(t, 60, 100);
    b = run(t, FS / 20u, 0);
    run(t, FS * 3u, 0);
    c = run(t, FS / 20u, 0);
    CHECK(db(a.rms, b.rms) > 20.0 && db(c.rms, a.rms) > -3.0, "ATTACK 100 on Full Organ: the first 50 ms %.1f dB under the "
          "patch's, 3 s on %.1f dB", db(a.rms, b.rms), db(c.rms, a.rms));
    /* DECAY: shorter / longer (a piano, 1 s in) */
    {
        double lv[3];
        static const uint8_t V[3] = {0, 64, 127};
        for (k = 0; k < 3u; k++) {
            t = fresh(tine);
            t->p[P_DEC] = V[k];
            trk_note_on(t, 60, 100);
            run(t, FS, 0);
            lv[k] = run(t, FS / 10u, 0).rms;
        }
        CHECK(db(lv[1], lv[0]) > 10.0 && db(lv[2], lv[1]) > 3.0, "DECAY 0 / 64 / 127 on Tine Piano, 1 s in: %.1f dB, %.1f dB "
              "(each louder)", db(lv[1], lv[0]), db(lv[2], lv[1]));
    }
    /* SUSTAIN: down: an organ dies under the key (half way: clearly softer, not gone); up: a piano holds */
    {
        double lv[4];
        static const uint8_t V[3] = {64, 32, 0};
        for (k = 0; k < 3u; k++) {
            t = fresh(organ);
            t->p[P_SUS] = V[k];
            trk_note_on(t, 60, 100);
            run(t, FS * 2u, 0);
            lv[k] = run(t, FS / 10u, 0).rms;
        }
        CHECK(db(lv[0], lv[1]) > 10.0 && db(lv[0], lv[1]) < 35.0 && lv[2] < 4.0, "SUSTAIN 64 / 32 / 0 on Full Organ, 2 s in: "
              "32 is %.1f dB under, 0 leaves %.1f (silence)", db(lv[0], lv[1]), lv[2]);
        for (k = 0; k < 2u; k++) {
            t = fresh(tine);
            t->p[P_SUS] = k ? 127 : 64;
            trk_note_on(t, 60, 100);
            run(t, FS * 4u, 0);
            lv[k] = run(t, FS / 10u, 0).rms;
        }
        CHECK(db(lv[1], lv[0]) > 15.0, "SUSTAIN 127 on Tine Piano, 4 s in: %.1f dB over the patch's", db(lv[1], lv[0]));
    }
    /* RELEASE: shorter / longer, and a voice always ends */
    {
        double lv[3];
        static const uint8_t V[3] = {0, 64, 127};
        for (k = 0; k < 3u; k++) {
            t = fresh(strg);
            t->p[P_REL] = V[k];
            trk_note_on(t, 60, 100);
            run(t, FS, 0);
            trk_note_off(t, 60);
            run(t, FS * 3u / 10u, 0);
            lv[k] = run(t, FS / 10u, 0).rms;
            if (k == 2u) {
                for (n = 0; n < 40u && busy_now(); n++)
                    run(t, FS, 0);
                CHECK(n < 40u, "RELEASE 127 on Strings: the voice still sounds %u s after the key", n);
            }
        }
        CHECK(db(lv[1], lv[0]) > 10.0 && db(lv[2], lv[1]) > 3.0, "RELEASE 0 / 64 / 127 on Strings, 0.3 s after the key: %.1f dB, "
              "%.1f dB (each louder)", db(lv[1], lv[0]), db(lv[2], lv[1]));
    }

    /* the operator switches: Full Organ is six carriers (ratios 0.5 1 1.5 2 3 4): one left on plays its ratio, all
     * off is silence, none off the patch */
    {
        static const double R[6] = {0.5, 1.0, 1.5, 2.0, 3.0, 4.0};
        double pp, rate, step, f0n = 440.0 * pow(2.0, (60 - 69) / 12.0);
        for (k = 0; k < 6u; k++) {
            uint32_t i, z = 0;
            t = fresh(organ);
            t->p[P_ED_FX] = (int16_t)(63 ^ (1 << k));
            t->p[P_E1] = 0;
            trk_note_on(t, 60, 100);
            run(t, FS / 10u, 0);
            a = run(t, FS / 2u, w);
            for (i = 1; i < FS / 2u; i++)
                z += w[i - 1] < 0 && w[i] >= 0;
            CHECK(a.pk > 200 && fabs(z * 2.0 / (R[k] * f0n) - 1.0) < 0.02, "only OP %u on (Full Organ): %.1f Hz, its ratio %.1f "
                  "gives %.1f", k + 1u, z * 2.0, R[k], R[k] * f0n);
        }
        (void)pp, (void)rate, (void)step;
        t = fresh(organ);
        t->p[P_ED_FX] = 63;
        trk_note_on(t, 60, 100);
        a = run(t, FS / 4u, 0);
        run(t, FS, 0);
        CHECK(a.pk < 4 && busy_now() == 1u, "every operator off: peak %d, %u voices (silent, the held key keeps its voice)",
              a.pk, busy_now());
        t->p[P_ED_FX] = 0;                      /* .. and on again under the held key: it sounds at once */
        b = run(t, FS / 4u, 0);
        CHECK(b.pk > 2000, "the operators on again under the held key: peak %d", b.pk);
        t->p[P_ED_FX] = 63;                     /* off, the key released: the voice ends */
        run(t, FS / 10u, 0);
        trk_note_off(t, 60);
        run(t, FS, 0);
        CHECK(busy_now() == 0u, "every operator off and the key released: %u voices still sound", busy_now());
        t = fresh(tine);                        /* a modulator off: duller, about as loud */
        trk_note_on(t, 48, 110);
        a = run(t, FS / 5u, 0);
        t = fresh(tine);
        t->p[P_ED_FX] = 2 | 8 | 32;             /* OP 2 4 6: algorithm 5's modulators */
        trk_note_on(t, 48, 110);
        b = run(t, FS / 5u, 0);
        CHECK(b.bright < a.bright * 0.8 && b.bright < 1.1 * 130.8 && fabs(db(b.rms, a.rms)) < 6.0,
              "Tine Piano's modulators off: %.0f Hz -> %.0f Hz (three sines at 131 Hz), %.1f dB", a.bright, b.bright,
              db(b.rms, a.rms));
    }

    /* the mod wheel: vibrato, +-50 cents at 5.5 Hz; at rest the pitch is still */
    {
        double pp, rate, step;
        t = fresh_sine();
        trk_note_on(t, 69, 100);
        run(t, FS / 10u, 0);
        run(t, FS, w);
        pitch_track(w, FS, &pp, &rate, &step);
        CHECK(pp < 0.5, "the init voice at rest: its pitch moves %.2f cents", pp);
        t = fresh_sine();
        t->mw = 127;
        trk_note_on(t, 69, 100);
        run(t, FS / 10u, 0);
        run(t, 2u * FS, w);
        pitch_track(w, 2u * FS, &pp, &rate, &step);
        CHECK(pp > 92.0 && pp < 106.0 && fabs(rate - 5.5) < 0.6, "mod wheel 127: %.1f cents peak to peak at %.2f Hz (99, 5.5)",
              pp, rate);
        t = fresh_sine();
        t->mw = 32;
        trk_note_on(t, 69, 100);
        run(t, FS / 10u, 0);
        run(t, FS, w);
        pitch_track(w, FS, &pp, &rate, &step);
        CHECK(pp > 21.0 && pp < 29.0, "mod wheel 32: %.1f cents peak to peak (25)", pp);
    }
    /* VIBRATO (LFO > SHP): v * v / 4 + v cents each way, smooth (voice.c's LFO > PIT has 6.25 cent steps), the
     * feedback as set */
    {
        static const uint8_t V[4] = {1, 4, 12, 40};
        double pp, rate, step;
        for (k = 0; k < 4u; k++) {
            double want = 2.0 * (V[k] * V[k] / 4.0 + V[k]);
            t = fresh_sine();
            t->p[P_LD_SHP] = V[k];
            t->p[P_LRATE] = 92;                 /* 6.3 Hz */
            t->p[P_E1] = 3;
            trk_note_on(t, 69, 100);
            run(t, FS / 10u, 0);
            run(t, FS, w);
            pitch_track(w, FS, &pp, &rate, &step);
            CHECK(fabs(pp - want) < want * 0.12 + 0.3 && fabs(rate - 6.3) < 0.8, "VIBRATO %u: %.2f cents peak to peak at %.2f Hz "
                  "(%.2f at 6.3)", V[k], pp, rate, want);
            CHECK(step < want * 0.2 + 0.1, "VIBRATO %u: a step of %.2f cents from one cycle to the next (smooth)", V[k], step);
            CHECK(fm6_eff[0].fb == 3u, "VIBRATO: the feedback moved (%u)", fm6_eff[0].fb);
        }
    }
    /* LFO > TIMBRE: the brightness swings with the LFO */
    {
        double lo = 1e12, hi = 0;
        t = fresh(brass);
        t->p[P_LD_FLT] = 40;
        t->p[P_LRATE] = 80;
        trk_note_on(t, 48, 100);
        run(t, FS / 2u, 0);
        for (n = 0; n < 40u; n++) {
            double r = run(t, FS / 40u, 0).bright;
            lo = r < lo ? r : lo;
            hi = r > hi ? r : hi;
        }
        CHECK(hi > lo * 1.5, "LFO > TIMBRE 40 on Brass Sect: the brightness %.0f .. %.0f Hz", lo, hi);
    }

    /* velocity: the voice's (through the synth's curve), into the patch's sensitivities; UNISON's share undone: the
     * same note as bright in UNISON as in POLY, and about as loud as one voice */
    {
        stat_t s[2];
        for (k = 0; k < 2u; k++) {
            t = fresh(tine);
            t->p[P_VOICE] = (int16_t)(k ? V_UNISON : V_POLY);
            trk_note_on(t, 60, 100);
            s[k] = run(t, FS / 5u, 0);
        }
        CHECK(fabs(s[1].bright / s[0].bright - 1.0) < 0.15, "UNISON: velocity 100 is %.0f Hz bright, POLY %.0f (the same key)",
              s[1].bright, s[0].bright);
        for (k = 0; k < 2u; k++) {              /* the eight voices spread (DETUNE as loaded): about one voice's level */
            t = fresh(organ);
            t->p[P_VOICE] = (int16_t)(k ? V_UNISON : V_POLY);
            trk_note_on(t, 60, 100);
            run(t, FS / 10u, 0);
            s[k] = run(t, FS, 0);
        }
        CHECK(fabs(db(s[1].rms, s[0].rms)) < 5.0 && s[1].pk <= LIM_RAW, "UNISON: %.1f dB against one voice (peak %d)",
              db(s[1].rms, s[0].rms), s[1].pk);
    }

    /* eight voices, and no more */
    {
        uint32_t act = 0;
        t = fresh(organ);
        for (k = 0; k < 12u; k++)
            trk_note_on(t, 48 + k * 2u, 100);
        run(t, FS / 10u, 0);
        for (k = 0; k < NVOICE; k++)
            act += t->v[k].active != 0;
        CHECK(act == 8u && ENG_FM6.poly == 8u && busy_now() == 8u, "12 keys held: %u voices (8)", act);
    }
    printf("yei dx7: macros (ALGORITHM FEEDBACK TIMBRE MOD RATIO MOD TIME VEL SENS DETUNE), faders (A D S R on the carriers), "
           "operator switches, vibrato (wheel, LFO), LFO > TIMBRE, velocity / UNISON, 8 voices: %s\n", fails > f0 ? "FAIL" : "ok");
}

/* ---- 5: the panel ---- */
static const param_desc_t *desc_of(uint32_t id)
{
    return id >= P_E0 && id < P_COUNT ? &ENG_FM6.edit[id - P_E0] : &TP[id];
}
static int in_range(const track_t *t, const char *what)
{
    uint32_t i;
    for (i = 0; i < P_COUNT; i++) {
        const param_desc_t *d = desc_of(i);
        if (t->p[i] < d->min || t->p[i] > d->max) {
            FAIL("%s: parameter %u = %d out of %d..%d", what, i, t->p[i], d->min, d->max);
            return 0;
        }
    }
    return 1;
}
static void check_panel(void)
{
    static const yei_page_t FXP = YEI_FX_PAGE;
    const yei_panel_t *P = &YEI_PDX7;
    track_t *t = &trk[0];
    uint32_t g, k, pi, seen[256] = {0};
    int f0 = fails;
    CHECK(P->engi == E && !strcmp(P->logo, "J-DX7") && P->pad_press && P->pad_lit && P->seq_btn && P->seq_name[0] &&
          P->seq_name[1], "the panel: engine %u, logo %s", P->engi, P->logo);
    for (g = 0; g < 3u; g++)
        for (k = 0; k < 8u; k++) {
            const yei_knob_t *K = &P->pg[g].k[k];
            uint32_t id = K->param;
            const param_desc_t *d;
            if (!K->lab || !K->lab[0] || strlen(K->lab) > 3u || !K->name || strlen(K->name) > 12u) {
                FAIL("%s K%u: label / name", P->pg[g].name, k + 1u);
                continue;
            }
            if (g == 2u) {
                if ((id != FXP.k[k].param || K->show != FXP.k[k].show) && !(k == 0u && id == P_LEVEL))
                    FAIL("FX K%u: not J-106's (LEVEL first)", k + 1u);
                continue;
            }
            if (id >= P_COUNT) {
                FAIL("%s K%u (%s): parameter %u is none", P->pg[g].name, k + 1u, K->name, id);
                continue;
            }
            d = desc_of(id);
            if (d->max <= d->min)
                FAIL("%s K%u (%s): parameter %u does nothing here", P->pg[g].name, k + 1u, K->name, id);
            if ((K->show == 1u || K->show == 3u) && d->fmt != F_ENUM && d->fmt != F_INT)
                FAIL("%s K%u (%s): shown in the engine's words, format %u", P->pg[g].name, k + 1u, K->name, d->fmt);
            if (K->show >= 2u && d->min >= 0)
                FAIL("%s K%u (%s): signed, but %d..%d", P->pg[g].name, k + 1u, K->name, d->min, d->max);
            if (seen[id]++)
                FAIL("%s K%u (%s): parameter %u on two knobs", P->pg[g].name, k + 1u, K->name, id);
        }
    CHECK(seen[P_E0] && seen[P_E1] && seen[P_E2] && seen[P_E3] && seen[P_E4] && seen[P_E5] && seen[P_E6] && !seen[P_E7],
          "the FM page: the seven macros, and not SLOT");
    for (k = 0; k < 16u; k++)
        if (k == 2u || k == 15u ? P->pad[k].name || P->pad[k].col || P->pad[k].lab :
                       !P->pad[k].name || strlen(P->pad[k].name) > 9u || !P->pad[k].col || P->pad[k].col > 0xFFFFFFu ||
                       (P->pad[k].lab && strlen(P->pad[k].lab) > 9u))
            FAIL("pad %u: name / label / colour (pads 3 and 16: free)", k + 1u);
    CHECK(P->pad[0].col == YEI_PAD_PERF && P->pad[1].col == YEI_PAD_PERF, "KNOBS / RANGE not white");
    /* each pad on each preset: it does something, in range, its LED follows; pressed again: as before */
    for (pi = 0; pi < NP; pi++)
        for (k = 1; k < 16u; k++) {
            int16_t before[P_COUNT];
            uint32_t n0;
            int l0, l1;
            if (k == 2u || k == 15u)
                continue;
            host_tracks_init();
            load(t, E, pi);
            jr_load_gen++;
            memcpy(before, t->p, sizeof before);
            l0 = P->pad_lit((int)k);
            n0 = puts_n;
            said[0] = 0;
            P->pad_press((int)k);
            l1 = P->pad_lit((int)k);
            if (puts_n == n0 || !memcmp(before, t->p, sizeof before) || !said[0])
                FAIL("%s pad %u (%s): nothing changed, or nothing said", ENG_FM6.presets[pi].name, k + 1u, P->pad[k].name);
            in_range(t, P->pad[k].name);
            if (l0 == l1 && k != 1u && k != 13u)   /* (RANGE and LFO WAVE: brightness by position, may repeat) */
                FAIL("%s pad %u (%s): its LED stays %d", ENG_FM6.presets[pi].name, k + 1u, P->pad[k].name, l0);
            if (k >= 3u && k <= 12u && k != 11u) { /* the switches: again, as before (GLIDE: its kept time) */
                P->pad_press((int)k);
                if (memcmp(before, t->p, sizeof before) && k != 12u && k != 9u && k != 10u)
                    FAIL("%s pad %u (%s): pressed twice, not as before", ENG_FM6.presets[pi].name, k + 1u, P->pad[k].name);
                if (P->pad_lit((int)k) != l0 && !(k == 9u || k == 10u))
                    FAIL("%s pad %u (%s): pressed twice, its LED differs", ENG_FM6.presets[pi].name, k + 1u, P->pad[k].name);
            }
        }
    /* OP 1..6: pad n + 3 is P_ED_FX's bit n; bright a carrier, half a modulator, dark off (Tine Piano: algorithm 5) */
    host_tracks_init();
    load(t, E, preset_of("Tine Piano"));
    for (k = 0; k < 6u; k++) {
        int want = k % 2u ? 45 : 1;             /* OP 1 3 5 carry, 2 4 6 modulate */
        CHECK(P->pad_lit((int)k + 3) == want, "OP %u's pad on algorithm 5: lit %d (%d)", k + 1u, P->pad_lit((int)k + 3), want);
        P->pad_press((int)k + 3);
        CHECK(t->p[P_ED_FX] == (1 << k) && !P->pad_lit((int)k + 3), "OP %u off: P_ED_FX %d, lit %d", k + 1u, t->p[P_ED_FX],
              P->pad_lit((int)k + 3));
        P->pad_press((int)k + 3);
    }
    t->p[P_E0] = 32;
    for (k = 0; k < 6u; k++)
        CHECK(P->pad_lit((int)k + 3) == 1, "algorithm 32: OP %u's pad not a carrier's", k + 1u);
    /* 2000 random presses over random presets leave every parameter in range */
    {
        uint32_t s = 12345u, n;
        for (n = 0; n < 2000u; n++) {
            s = s * 1664525u + 1013904223u;
            if (!(n % 20u)) {
                host_tracks_init();
                load(t, E, (s >> 8) % NP);
                jr_load_gen++;
            }
            k = (s >> 16) % 16u;
            if (k && k != 2u && k != 15u)
                P->pad_press((int)k);
            if (!in_range(t, "random presses"))
                break;
        }
    }
    /* SEQ / SEQ PLAY: on, then off again: as before */
    for (k = 0; k < 2u; k++) {
        int16_t before[P_COUNT];
        host_tracks_init();
        load(t, E, preset_of("Strings"));
        jr_load_gen++;
        memcpy(before, t->p, sizeof before);
        ypn_which = (uint8_t)k;
        P->seq_btn((int)k, 1);
        P->seq_btn((int)k, 0);
        fm1_ms += 200u;
        ypn_poll();                             /* (BRIGHT glides there) */
        fm1_ms += 200u;
        ypn_poll();
        CHECK(memcmp(before, t->p, sizeof before) && in_range(t, "SEQ on"), "%s: on, nothing changed", P->seq_name[k]);
        CHECK(k ? t->p[P_LD_SHP] == YDX_VIB : t->p[P_E2] == YDX_BRIGHT, "%s on: VIBRATO %d, TIMBRE %d", P->seq_name[k],
              t->p[P_LD_SHP], t->p[P_E2]);
        P->seq_btn((int)k, 1);
        P->seq_btn((int)k, 0);
        fm1_ms += 200u;
        ypn_poll();
        fm1_ms += 200u;
        ypn_poll();
        CHECK(!memcmp(before, t->p, sizeof before), "%s: off again, not as before", P->seq_name[k]);
    }
    printf("yei dx7: the panel (24 knobs, 12 pads on %u presets, SEQ / SEQ PLAY): %s\n", NP, fails > f0 ? "FAIL" : "ok");
}

/* ---- 6: ns per sample per voice: 8 keys held on part 1, less the idle mix ---- */
static double idle_ns;
static double cpu_voice(uint32_t e, uint32_t pi, uint32_t *nv)
{
    uint8_t parts[NPART][3] = {{0}};
    uint32_t busy = 0;
    double ns;
    parts[0][0] = (uint8_t)e, parts[0][1] = (uint8_t)pi, parts[0][2] = 8;
    parts[1][0] = parts[2][0] = parts[3][0] = (uint8_t)e;
    ns = tracks_cost((const uint8_t (*)[3])parts, &busy);
    *nv = busy;
    return busy ? (ns - idle_ns) / busy : 0;
}

int main(void)
{
    int levels = getenv("LEVELS") != 0, cpu = !getenv("CPU") || atoi(getenv("CPU")) != 0, f0;
    double juno_db[256], jmed, juno_v = 0, juno_sum = 0, worst = 0, sum = 0;
    const char *juno_worst = "", *wn = "";
    uint32_t nj = 0, i, j, pi, nv, k;

    /* 1 */
    if (NENGINES <= E || ENGINES[E] != &ENG_FM6) {
        printf("FAIL: FM6 is not engine %u of this build: engines.c ENGINES[%u] must be &ENG_FM6 (the integration's shared edits)\n",
               (unsigned)E, (unsigned)E);
        return 1;
    }
    for (i = 0, k = 0; i < NENG_SHOWN; i++)
        k += ENGINE_ORDER[i] == E;
    CHECK(k == 1u, "FM6 is %u times in ENGINE_ORDER", k);
    CHECK(NP == 64u && NP == FM6_NFACTORY && NP % 8u == 0u, "%u presets, %u factory patches (64: eight banks of eight)", NP,
          (unsigned)FM6_NFACTORY);
    CHECK(ENG_FM6.poly == 8u && ENG_FM6.poly <= NVOICE && ENG_FM6.mem <= ENG_MEM_PART && ENG_FM6.ownenv,
          "FM6: %u voices, %u bytes of the part's memory", ENG_FM6.poly, (unsigned)ENG_FM6.mem);
    if (!access("tools/gen_yei_dx7.py", R_OK) && !access("firmware/src/yei_dx7_patches.h", R_OK)) {
        int rc = system("python3 tools/gen_yei_dx7.py --check");
        CHECK(rc == 0, "firmware/src/yei_dx7_patches.h is not what tools/gen_yei_dx7.py gives (run it again)");
    }
    for (pi = 0; pi < NP; pi++) {
        cres_t r = child(check_load, E, pi);
        fails += r.fails;
    }
    printf("yei dx7: %u presets loaded (every value in range, names ok, each its patch, the macros at rest): %s\n", NP,
           fails ? "FAIL" : "ok");
    /* 2 */
    f0 = fails;
    for (pi = 0; pi < NP; pi++) {
        cres_t r = child(check_raw, E, pi);
        fails += r.fails;
        if (r.dc)
            FAIL("%u %s: mostly DC at %s", pi + 1u, ENG_FM6.presets[pi].name, r.dc == 0xFFu ? "every pitch" : "some pitches");
        r = child(check_touch, E, pi);
        fails += r.fails;
    }
    printf("yei dx7: the engine alone, 7 pitches and a chord per preset: sound, headroom, DC; a harder key never softer, "
           "a key again as the first time: %s\n", fails > f0 ? "FAIL" : "ok");
    /* 3: the loudness reference: JUNO's 256 patches, their median (every 8th; LEVELS=1: all) */
    f0 = fails;
    for (pi = 0; pi < 256u; pi += levels ? 1u : 8u) {
        cres_t r;
        child_quiet = 1;
        r = child(check_mix, ENGI_JUNO, pi);
        child_quiet = 0;
        juno_db[nj++] = r.db;
    }
    for (i = 0; i < nj; i++)
        for (j = i + 1u; j < nj; j++)
            if (juno_db[j] < juno_db[i]) {
                double d = juno_db[i];
                juno_db[i] = juno_db[j];
                juno_db[j] = d;
            }
    jmed = juno_db[nj / 2u];
    for (pi = 0; pi < NP; pi++) {
        cres_t r = child(check_mix, E, pi);
        int mono = ENG_FM6.presets[pi].mono != 0;
        double want = jmed - (mono ? (DB_MONO_LO - DB_MONO_HI) / 2.0 : 0.0);
        fails += r.fails;
        if (levels)
            printf("level %2u %-12s %6.1f dB (JUNO median %6.1f%s): level=%d -> %d\n", pi + 1u, ENG_FM6.presets[pi].name, r.db,
                   jmed, mono ? ", mono" : "", DX7_LV[pi], DX7_LV[pi] + (int)lround(2.0 * (want - r.db)));
        if (mono ? r.db < jmed - DB_MONO_LO || r.db > jmed + DB_MONO_HI : fabs(r.db - jmed) > DB_POLY)
            FAIL("%u %s: %.1f dB, JUNO's median %.1f (%s)", pi + 1u, ENG_FM6.presets[pi].name, r.db, jmed,
                 mono ? "mono: -6 .. +1" : "+-3");
    }
    printf("yei dx7: mix renders of every preset: no sample near full scale, not silent, voices free, loudness within %.0f dB "
           "of JUNO's median (%.1f dB; mono presets -%.0f .. +%.0f): %s\n", DB_POLY, jmed, DB_MONO_LO, DB_MONO_HI,
           fails > f0 ? "FAIL" : "ok");
    /* 4, 5 */
    check_macros();
    check_panel();
    if (!cpu) {
        printf("yei dx7: %s\n", fails ? "FAILED" : "all ok (CPU part skipped)");
        return fails != 0;
    }
    /* 6 */
    {
        uint8_t z[NPART][3] = {{0}};
        idle_ns = tracks_cost((const uint8_t (*)[3])z, 0);
    }
    for (pi = 0; pi < 64u; pi++) {              /* JUNO: the heaviest voice of its first 64 patches */
        double v = cpu_voice(ENGI_JUNO, pi, &nv);
        juno_sum += v;
        if (v > juno_v) {
            juno_v = v;
            juno_worst = ENG_JUNO.presets[pi].name;
        }
    }
    printf("yei dx7: CPU, ns per sample per voice (host, idle %.1f ns subtracted); JUNO mean %.1f, heaviest %.1f (%s)\n",
           idle_ns, juno_sum / 64.0, juno_v, juno_worst);
    for (pi = 0; pi < NP; pi++) {
        double v = cpu_voice(E, pi, &nv);
        sum += v;
        if (v > worst) {
            worst = v;
            wn = ENG_FM6.presets[pi].name;
        }
        if (nv != 8u)
            FAIL("%u %s: %u voices with 8 keys held", pi + 1u, ENG_FM6.presets[pi].name, nv);
        if (getenv("VERBOSE"))
            printf("cpu %2u %-12s %6.1f ns/voice (%u voices) %.2f x JUNO\n", pi + 1u, ENG_FM6.presets[pi].name, v, nv,
                   v / juno_v);
    }
    printf("yei dx7: J-DX7 (FM6) mean %.1f (%.2f x JUNO's mean), heaviest %.1f ns/voice (%s): %.2f x JUNO's heaviest %s\n",
           sum / NP, sum / NP / (juno_sum / 64.0), worst, wn, worst / juno_v, worst <= YEI_CPU_MAX * juno_v ? "ok" : "FAIL");
    if (worst > YEI_CPU_MAX * juno_v)
        fails++;
    printf("yei dx7: %s\n", fails ? "FAILED" : "all ok");
    return fails != 0;
}
