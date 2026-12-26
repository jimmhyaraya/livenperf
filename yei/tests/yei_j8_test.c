/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition: host tests of J-8 (JU8, engine 20: firmware/src/eng_ju8.c, the voice of Mini-Ju08 by Stephane Schmitz;
 * its panel, firmware/src/yei_panels_j8.c), with the same sources as the firmware (through hostsim.c, as
 * yei_engines_test.c):
 *   1. every factory preset loads as ui.c apply_preset_to loads it (the defaults, the preset, engines.c yei_preset_x:
 *      ju8_preset_x): every value in its range, the names short, different and free of trademarks; 64 of them;
 *   2. the engine alone (voice.c track_render, no FX), per preset: one held note at seven pitches and an 8-key chord:
 *      sound (not silent), no sample past the voice's headroom (an overflow / wrap), no DC (the mean against the
 *      level); then every switch value a CC could leave (0..127 in each of the engine's slots, at random) and the
 *      extremes (the resonance, the cross modulation, the sync and both filters wide open or shut, the lowest and
 *      highest keys): the same headroom, nothing stuck;
 *   3. the whole mix (mix_block): a phrase (four notes, a chord, the release, the tail): no sample near full scale, not
 *      silent, every voice free after the last note-off (how loud each preset is: tests/yei_level_test.c);
 *   4. the panel: every knob a real parameter, none twice, labels short, no trademark; every pad pressed on every
 *      preset changes a parameter within its range and its LED follows; SEQ / SEQ PLAY switch on and off again;
 *   5. ENV-2's attack (ju8_amp: the RC's curve over the track's straight line) rises without a step, also retriggered;
 *   6. no clicks (tests/yei_click_test.c's measure): CUT, RES, MIX, HPF, PW jumped between two blocks on a held
 *      note, the SLOPE switch, a MONO retrigger, a preset loaded on a sounding note: the output's largest step stays
 *      within 1.5 x the sound's own;
 *   7. CPU: ns per sample per voice of each preset with 8 keys held (hostsim.c tracks_cost's method, idle
 *      subtracted, here with the presets' extras and the fastest of 64 stretches of 1/8 s, twice: a busy host's
 *      clock is noisy), against JUNO's heaviest of its first 64 patches (yei_engines_test.c's reference): the
 *      heaviest and the mean printed, the heaviest checked against J8_CPU_MAX (an optimized build only; CPU=0 skips
 *      this part, VERBOSE=1 prints every preset).
 *   build/host/yei_j8_test      (cc -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o build/host/yei_j8_test
 *                                tests/yei_j8_test.c -lm; FELUCCA_JUNO=1 in the environment of the generators) */
#define JR_HOST 1                 /* (the Yei build: core.h YEI) */
#define main hostsim_main
#include "hostsim.c"
#undef main
#ifndef ENGI_JU8
#error "J-8 is not in this build: core.h ENGI_JU8 and engines.c ENGINES[ENGI_JU8] = &ENG_JU8 (the shared edits)"
#endif

/* the framework's helpers the panel calls, stubbed (as tests/yei_panels_test.c) */
static uint32_t puts_n;
static void yei_put(track_t *t, uint32_t id, int32_t v)
{
    t->p[id] = (int16_t)v;
    puts_n++;
}
static void yei_put_moment(track_t *t, uint32_t id, int32_t v) { t->p[id] = (int16_t)v; }
static uint8_t ypn_which;
static uint32_t jr_load_gen = 1;
static uint32_t pair_mode_;       /* (yei_panels_j8pair.c, tests/yei_pair_test.c) */
static void ui_message(const char *a) { (void)a; }
static int jr_name_of(uint32_t i, char *b) { (void)i; b[0] = 0; return 1; }
static uint32_t jr_cur(const track_t *t) { (void)t; return 0; }
static char said[64];
static void ui_say(const char *a, const char *b) { snprintf(said, sizeof said, "%s%s", a, b); }
#define UI_DIM 2
#define UI_LIT 3
static void ui_two(const char *pre, const char *a, const char *b, int second) { snprintf(said, sizeof said, "%s%s / %s: %s", pre, a, b, second ? b : a); }
static void jr_fmt10(char *b, int32_t v, int32_t lo, int32_t hi) { sprintf(b, "%.1f", (v - lo) * 10.0 / (hi - lo)); }
static int32_t jr_target(const track_t *t, uint32_t id) { return t->p[id]; }
#include "../firmware/src/yei_panel.h"
#include "../firmware/src/yei_panels_j8.c"
static uint32_t pair_mode(void) { return pair_mode_; }
static void pair_press(uint32_t m) { pair_mode_ = m; }
static void pair_porta(uint32_t up) { if (!up) yei_put(TSEL, J8_SW, TSEL->p[J8_SW] ^ 8); }
static void pair_show(uint32_t k) { (void)k; }
static void pair_put(uint32_t id, int32_t v) { yei_put(TSEL, id, v); }

#define J8_CPU_MAX 1.6            /* a J-8 voice: at most this many JUNO voices (JUNO's heaviest patch) */
#define LIM_RAW (8 * 32768)       /* one voice into track_render: at most 8x full scale (yei_engines_test.c) */
#define LIM_NEAR 30000
#define LIM_QUIET 250
#define E ENGI_JU8

static int fails;
#define FAIL(...) (printf("FAIL: " __VA_ARGS__), printf("\n"), fails++)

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
static const param_desc_t *desc_of(uint32_t e, uint32_t id)
{
    return id >= P_E0 && id < P_COUNT ? &ENGINES[e]->edit[id - P_E0] : &TP[id];
}
static int in_range(const track_t *t, const char *what)
{
    uint32_t i;
    for (i = 0; i < P_COUNT; i++) {
        const param_desc_t *d = desc_of(E, i);
        if (t->p[i] < d->min || t->p[i] > d->max) {
            FAIL("%s: parameter %u = %d out of %d..%d", what, i, t->p[i], d->min, d->max);
            return 0;
        }
    }
    return 1;
}
static int tm(const char *s)
{
    static const char *const TM[] = {"JUNO", "MOOG", "MINIMOOG", "PROPHET", "FARFISA", "VOX", "HAMMOND", "ROLAND", "LESLIE",
                                     "SEQUENTIAL", "OBERHEIM", "KORG", "YAMAHA", "CASIO", "JUPITER", "JP-8", "JP8", "DX7",
                                     "CS-80", "CS80"};
    char up[64];
    uint32_t k;
    for (k = 0; s[k] && k < sizeof up - 1u; k++)
        up[k] = (char)(s[k] >= 'a' && s[k] <= 'z' ? s[k] - 32 : s[k]);
    up[k] = 0;
    for (k = 0; k < NELEM(TM); k++)
        if (strstr(up, TM[k]))
            return 1;
    return 0;
}

/* every check in a child of a process that never rendered (regress.c does the same): all state as at boot */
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

/* 1 */
static void check_load(uint32_t e, uint32_t pi, cres_t *res)
{
    const engine_t *en = ENGINES[e];
    const char *nm = en->presets[pi].name;
    track_t *t = &trk[0];
    uint32_t k;
    (void)res;
    host_tracks_init();
    load(t, e, pi);
    if (strlen(nm) > 12u || !nm[0])
        FAIL("%s/%u %s: name over 12 characters (or none)", en->name, pi, nm);
    if (nm[0] < 'A' && !(nm[0] >= '0' && nm[0] <= '9'))
        FAIL("%s/%u %s: the name does not start with a capital or a digit", en->name, pi, nm);
    if (tm(nm))
        FAIL("%s/%u %s: a trademark in the name", en->name, pi, nm);
    for (k = 0; k < pi; k++)
        if (!strcmp(en->presets[k].name, nm))
            FAIL("%s/%u %s: the name of preset %u too", en->name, pi, nm, k);
    in_range(t, nm);
    if (t->p[P_VOICE] != V_POLY && t->p[P_VOICE] != V_MONO && t->p[P_VOICE] != V_UNISON)
        FAIL("%s/%u %s: VOICE %d", en->name, pi, nm, t->p[P_VOICE]);
    if ((t->p[P_VOICE] == V_MONO) != (en->presets[pi].mono != 0))
        FAIL("%s/%u %s: preset_t.mono and its VOICE differ", en->name, pi, nm);
}

/* a second of track t's engine alone: the peak; the sum and the sum of magnitudes */
static int32_t raw_run(track_t *t, uint32_t blocks, int64_t *sum, int64_t *ab)
{
    int32_t o[CTL], pk = 0;
    uint32_t b, i;
    for (b = 0; b < blocks; b++) {
        engine_block(t);
        track_render(t, o, CTL);
        for (i = 0; i < CTL; i++) {
            int32_t a = o[i] < 0 ? -o[i] : o[i];
            pk = a > pk ? a : pk;
            if (sum)
                *sum += o[i];
            if (ab)
                *ab += a;
        }
    }
    return pk;
}
static void raw_begin(track_t *t, uint32_t e, uint32_t pi)
{
    uint32_t k;
    host_tracks_init();
    for (k = 0; k < NVOICE; k++)
        memset(&t->v[k], 0, sizeof t->v[k]);
    load(t, e, pi);
    t->p[P_VOICE] = V_POLY;
    t->p[P_SUS] = 127;
}

/* 2: the engine alone */
static void check_raw(uint32_t e, uint32_t pi, cres_t *res)
{
    static const uint8_t NOTE[7] = {24, 36, 48, 60, 72, 84, 96};
    static const uint8_t CH[8] = {48, 52, 55, 59, 60, 64, 67, 71};
    const engine_t *en = ENGINES[e];
    const char *nm = en->presets[pi].name;
    track_t *t = &trk[0];
    uint32_t r, k;
    for (r = 0; r < 8u; r++) {                  /* 0..6 one note, 7 the chord */
        int64_t sum = 0, ab = 0;
        int32_t pk;
        raw_begin(t, e, pi);
        t->p[P_TRANS] = 0;
        if (r < 7u)
            trk_note_on(t, NOTE[r], 127);
        else
            for (k = 0; k < 8u; k++)
                trk_note_on(t, CH[k], 127);
        pk = raw_run(t, FS / CTL, &sum, &ab);   /* 1 s */
        if (pk > (r < 7u ? LIM_RAW : 8 * LIM_RAW))
            FAIL("%s/%u %s: engine output %d past its headroom (%s)", en->name, pi, nm, pk, r < 7u ? "one note" : "chord");
        if (pk < 200 && NOTE[r % 7u] <= 84u)    /* (a dark patch may be all but silent at the very top) */
            FAIL("%s/%u %s: engine silent at note %u (peak %d)", en->name, pi, nm, r < 7u ? NOTE[r] : 0u, pk);
        if (ab && (sum < 0 ? -sum : sum) * 8 > ab) {   /* the mean over an eighth of the mean level: DC */
            FAIL("%s/%u %s: DC at %s (mean %lld of a mean level %lld)", en->name, pi, nm, r < 7u ? "one note" : "the chord",
                 (long long)(sum / (FS / CTL * CTL)), (long long)(ab / (FS / CTL * CTL)));
            res->dc |= 1u << r;
        }
    }
    /* the release ends: the keys let go, the voices free (ENV-2's release at most 10 s) */
    raw_begin(t, e, pi);
    for (k = 0; k < 8u; k++)
        trk_note_on(t, CH[k], 127);
    raw_run(t, FS / 2u / CTL, 0, 0);
    for (k = 0; k < 8u; k++)
        trk_note_off(t, CH[k]);
    raw_run(t, 12u * FS / CTL, 0, 0);
    for (k = 0; k < NVOICE; k++)
        if (t->v[k].active)
            FAIL("%s/%u %s: voice %u still sounding 12 s after its key", en->name, pi, nm, k);
}

/* 2 (the rest): what no preset holds. pi: the round */
static uint32_t rnd_s = 12345u;
static uint32_t rnd(void) { return rnd_s = rnd_s * 1664525u + 1013904223u; }
static void check_wild(uint32_t e, uint32_t pi, cres_t *res)
{
    static const uint8_t CH[8] = {24, 36, 47, 59, 60, 72, 96, 108};
    track_t *t = &trk[0];
    uint32_t k, i;
    int32_t pk;
    (void)res;
    rnd_s = 777u + pi * 7919u;
    raw_begin(t, e, rnd() % ENGINES[e]->npresets);
    if (pi < 8u) {                              /* the extremes, each with everything else as the preset has it */
        static const int16_t X[8][6] = {
            /* CUT RES XMOD HPF V2MD MIX */
            {127, 127, 0, 0, 0, 64}, {0, 127, 0, 0, 0, 64}, {127, 127, 127, 0, 1, 64}, {127, 0, 127, 0, 2, 0},
            {60, 127, 127, 127, 1, 127}, {127, 127, 127, 127, 0, 64}, {0, 0, 0, 127, 0, 64}, {100, 127, 64, 0, 2, 127}};
        t->p[J8_CUT] = X[pi][0], t->p[J8_RES] = X[pi][1], t->p[J8_XMOD] = X[pi][2], t->p[J8_HPF] = X[pi][3];
        t->p[J8_V2MD] = X[pi][4], t->p[J8_MIX] = X[pi][5];
        t->p[J8_FENV] = t->p[J8_FLFO] = t->p[J8_VLFO] = t->p[J8_VENV] = (int16_t)(pi & 1u ? 127 : 0);
        t->p[J8_TUN2] = (int16_t)(pi & 2u ? 24 : -24);
        t->p[J8_FINE] = (int16_t)(pi & 4u ? 50 : -50);
        t->p[P_LRATE] = 127;
    } else {                                    /* any value a CC, a motion or an old sound could leave */
        for (i = P_FM1_ATK; i <= P_FM4_LEVEL; i++)
            t->p[i] = (int16_t)(rnd() >> 8 & 127u);
        for (i = 0; i < 8u; i++) {
            const param_desc_t *d = &ENGINES[e]->edit[i];
            t->p[P_E0 + i] = (int16_t)(d->min + (int32_t)(rnd() >> 8) % (d->max - d->min + 1));
        }
        t->p[P_LRATE] = (int16_t)(rnd() >> 8 & 127u);
        t->p[P_LWAVE] = (int16_t)((rnd() >> 8) % 5u);
        t->p[P_LD_PIT] = t->p[P_LD_FLT] = t->p[P_LD_SHP] = (int16_t)(rnd() >> 8 & 127u);
        t->p[P_ED_FLT] = (int16_t)((int32_t)(rnd() >> 8 & 127u) - 64);
        t->p[P_ED_PIT] = (int16_t)((int32_t)(rnd() >> 8 & 127u) - 64);
        t->p[P_TRANS] = (int16_t)((int32_t)((rnd() >> 8) % 49u) - 24);
        t->p[P_GLIDE] = (int16_t)(rnd() >> 8 & 127u);
        t->mw = (uint8_t)(rnd() >> 8 & 127u);
    }
    t->p[P_SUS] = 127;
    for (k = 0; k < 8u; k++)
        trk_note_on(t, CH[k], 127);
    pk = raw_run(t, FS / CTL, 0, 0);
    if (pk > 8 * LIM_RAW)
        FAIL("J-8 round %u: engine output %d past its headroom (8 keys)", pi, pk);
    for (k = 0; k < 8u; k++)                    /* retriggered while sounding, then let go */
        trk_note_on(t, CH[k], 100);
    pk = raw_run(t, FS / 4u / CTL, 0, 0);
    if (pk > 8 * LIM_RAW)
        FAIL("J-8 round %u: engine output %d past its headroom (retriggered)", pi, pk);
    for (k = 0; k < 8u; k++)
        trk_note_off(t, CH[k]);
    t->p[P_REL] = 40;
    raw_run(t, 2u * FS / CTL, 0, 0);
    for (k = 0; k < NVOICE; k++)
        if (t->v[k].active)
            FAIL("J-8 round %u: voice %u still sounding 2 s after its key (REL 4.0)", pi, k);
}

/* 3: the mix; res->db: the loudness of the phrase, the loudest 100 ms (RMS, dB, full scale 0), measured again with the
 * master 18 dB down (the limiter out of the way): yei_engines_test.c's measure */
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

/* 4: the panel */
static void check_panel(uint32_t e, uint32_t pi0, cres_t *res)
{
    const yei_panel_t *pn = &YEI_PJ8;
    const engine_t *en = ENGINES[e];
    track_t *t = &trk[0];
    uint8_t seen[P_COUNT] = {0};
    uint32_t g, k, pi, n;
    int p;
    (void)pi0, (void)res;
    if (pn->engi != E || strcmp(pn->logo, "J-8") || tm(pn->logo) || tm(pn->model))
        FAIL("panel: engine %u, logo %s, model %s", pn->engi, pn->logo, pn->model);
    host_tracks_init();
    for (g = 0; g < 5u; g++) {
        if (!pn->pg[g].name || tm(pn->pg[g].name))
            FAIL("panel: page %u's name", g);
        for (k = 0; k < 8u; k++) {
            const yei_knob_t *kn = &pn->pg[g].k[k];
            if (kn->param == YEI_K_NONE) {
                if (pn->kdial[g][k])
                    FAIL("panel: page %u knob %u: a name and no function", g, k + 1u);
                continue;
            }
            if (!kn->lab || !kn->lab[0] || strlen(kn->lab) > 3u || !kn->name || strlen(kn->name) > 22u || tm(kn->name) || !pn->kdial[g][k])
                FAIL("panel: page %u knob %u: label / name", g, k + 1u);
            if (kn->param < P_COUNT) {
                const param_desc_t *d = desc_of(E, kn->param);
                if (seen[kn->param]++ && kn->param != P_LEVEL)          /* (the VCA's LEVEL: FX's too) */
                    FAIL("panel: page %u knob %u: parameter %u twice", g, k + 1u, kn->param);
                if (d->max <= d->min || !d->label || !d->label[0])
                    FAIL("panel: page %u knob %u: parameter %u has no range", g, k + 1u, kn->param);
                if ((kn->show >= 2u) != (d->min < 0))
                    FAIL("panel: page %u knob %u: signed shown unsigned (or the reverse)", g, k + 1u);
            } else if (YEI_IS_OWN(kn->param)) {                         /* its own: from end to end and back, always in range */
                char v[24], w[24];
                int a, z;
                load(t, E, 0);
                pair_mode_ = 1;
                for (n = 0; n < 200u; n++)
                    pn->kturn(t, kn->param, -1);
                a = pn->kshow(t, kn->param, v);
                for (n = 0; n < 200u; n++)
                    pn->kturn(t, kn->param, 1);
                z = pn->kshow(t, kn->param, w);
                if (a != 0 || z != 100 || !strcmp(v, w))
                    FAIL("panel: page %u knob %u: from %d (%s) to %d (%s)", g, k + 1u, a, v, z, w);
                pair_mode_ = 0;
                in_range(t, kn->name);
            } else if (kn->param < 0xF0u || g != 4u) {
                FAIL("panel: page %u knob %u: no parameter", g, k + 1u);
            }
        }
    }
    if (strcmp(pn->pg[4].name, "FX") || pn->pg[4].k[1].param != YEI_K_REVTIME || pn->pg[4].k[2].param != P_REV ||
        pn->pg[4].k[5].param != YEI_K_DLYREP || pn->pg[4].k[6].param != P_DLY)  /* (JJ: the tape echo's four, K4..K7) */
        FAIL("panel: the last page is not the FX page (REV TIME K2, REV K3, REPEAT K6, ECHO K7)");
    if (pn->pad[15].name || pn->npad2 != 16u || pn->seq_btn)
        FAIL("panel: PADS 1's 16 (the framework's), PADS 2's 16, SEQ (none)");
    host_tracks_init();
    host_preset(t, E, 0);
    song.sel = 0;
    for (pi = 0; pi < en->npresets; pi++)
        for (p = 0; p < 32; p++) {
            /* one of several (1), or a switch (0) */
            const yei_pad_t *pd = p < 16 ? &pn->pad[p] : &pn->pad2[p - 16];
            int one = p < 6 || (p >= 16 && p < 20), l0;
            int16_t was[P_COUNT];
            int32_t o[CTL];
            if (!pd->name || (p >= YJ8_PUP && p <= YJ8_PUPP))              /* (KEY MODE, PANEL: tests/yei_pair_test.c) */
                continue;
            if (!pi && (strlen(pd->name) > 10u || tm(pd->name) || !pd->col))
                FAIL("panel: pad %d: name / colour", p + 1);
            load(t, E, pi);
            jr_load_gen++;
            memcpy(was, t->p, sizeof was);
            l0 = pn->pad_lit(p);
            trk_note_on(t, 48, 100);
            trk_note_on(t, 67, 100);
            for (k = 0; k < 2u; k++) {
                puts_n = 0, said[0] = 0;
                pn->pad_press(p);
                if (!puts_n || !said[0])
                    FAIL("panel: pad %d on %s: nothing (%u writes, says \"%s\")", p + 1, en->presets[pi].name, puts_n, said);
                if (!in_range(t, pd->name))
                    break;
                if (p == YJ8_LOW || p == YJ8_24 || p == YJ8_FE || p == YJ8_INV) {   /* (two names: always lit, neither said OFF) */
                    if (!pn->pad_lit(p) || (k ? pn->pad_lit(p) != l0 : pn->pad_lit(p) == l0) || strstr(said, "OFF"))
                        FAIL("panel: pad %d (%s): its light %d, says \"%s\"", p + 1, pd->name, pn->pad_lit(p), said);
                } else if (pn->pad_lit(p) != (one ? 1 : k ? l0 : !l0))
                    FAIL("panel: pad %d (%s) on %s, press %u: its light %d", p + 1, pd->name, en->presets[pi].name, k + 1u, pn->pad_lit(p));
                engine_block(t);
                track_render(t, o, CTL);
            }
            if (!one && memcmp(was, t->p, sizeof was))
                FAIL("panel: pad %d (%s) on %s twice: not as before", p + 1, pd->name, en->presets[pi].name);
            for (g = 0, k = 0; k < 6u; k++)
                g += (uint32_t)pn->pad_lit((int)k);
            for (k = 16; k < 20u; k++)
                g += (uint32_t)pn->pad_lit((int)k);
            if (g != 3u)
                FAIL("panel: pad %d (%s) on %s: %u lit of FREQ MOD, PWM and ASSIGN", p + 1, pd->name, en->presets[pi].name, g);
            trk_note_off(t, 48);
            trk_note_off(t, 67);
        }
}

/* 5: ENV-2's attack: no step in the voice's level (the track's amplitude ramps between ju8_amp's values: the largest
 * rise of one block against the whole), from silence and retriggered half way up */
static void check_attack(uint32_t e, uint32_t pi, cres_t *res)
{
    track_t *t = &trk[0];
    voice_t *v = 0;
    uint32_t b, k, pass;
    (void)pi, (void)res;
    yei_vhi[8] = 127;                           /* (its keys at the top) */
    for (pass = 0; pass < 2u; pass++) {
        int32_t last = 0, big = 0, top = 0;
        raw_begin(t, e, 8);
        t->p[P_ATK] = 70;                       /* 45 ms .. */
        trk_note_on(t, 60, 127);
        for (k = 0; k < NVOICE; k++)
            if (t->v[k].active)
                v = &t->v[k];
        if (!v) {
            FAIL("attack: no voice");
            return;
        }
        for (b = 0; b < 600u; b++) {
            int32_t o[CTL];
            if (pass && b == 30u)               /* retriggered on the way up */
                trk_note_on(t, 60, 127);
            engine_block(t);
            track_render(t, o, CTL);
            if (v->env_out < last - 64 && v->stage == 1u)
                FAIL("attack: the level falls during the attack (block %u: %d after %d)", b, v->env_out, last);
            big = v->env_out - last > big ? v->env_out - last : big;
            last = v->env_out;
            top = last > top ? last : top;
        }
        if (top < 30000 || big > top / 8)
            FAIL("attack (%s): the level reaches %d, its largest step %d", pass ? "retriggered" : "from silence", top, big);
    }
}

/* 6: the clicks an implementation makes, not the sound (tests/yei_click_test.c's measure, for J-8): a note held through
 * the mix (the sends off), a change between two blocks, the largest sample-to-sample step of the 130 blocks after it
 * against the sound's own steepest (the 100 settled blocks before and after): within 1.5 x. (CROSS MOD is not in the
 * list: its own steepest step wanders, VCO-2 beating against VCO-1.) */
static int32_t ck_last[2];
static int ck_have;
static int32_t ck_run(uint32_t nb)
{
    int32_t m = 0, o[2 * CTL];
    uint32_t b, i, c;
    for (b = 0; b < nb; b++) {
        mix_block(o, CTL);
        for (i = 0; i < CTL; i++) {
            for (c = 0; c < 2u; c++) {
                int32_t d = abs(o[2 * i + c] - ck_last[c]);
                m = ck_have && d > m ? d : m;
                ck_last[c] = o[2 * i + c];
            }
            ck_have = 1;
        }
    }
    return m;
}
static void ck_load(track_t *t, uint32_t e, uint32_t pi, int req)
{
    if (req)
        host_preset_req(t, e, pi);               /* (as ui.c: the values now, the audio takes the rest: load_req) */
    else
        load(t, e, pi);
    yei_preset_x(t->p, e, pi);
    t->p[P_DLY] = t->p[P_REV] = t->p[P_DIST] = t->p[P_CHOR] = 0;
    t->p[P_PAN] = 0;
    t->p[P_LD_PIT] = t->p[P_LD_AMP] = 0;
}
#define CK_NJUMP 9u
#define CK_N (CK_NJUMP + 4u)
static void check_click(uint32_t e, uint32_t pi, cres_t *res)
{
    /* the preset, the key, a parameter from a to b (a CC: any distance between two blocks), another one set first */
    static const struct { const char *what; uint8_t pre, note, id; int16_t a, b; uint8_t xid; int16_t xv; } J[CK_NJUMP] = {
        {"CUT 30 -> 100, RES 110", 1, 40, J8_CUT, 30, 100, J8_RES, 110},
        {"CUT 100 -> 30, RES 110", 1, 40, J8_CUT, 100, 30, J8_RES, 110},
        {"RES 0 -> 127, CUT 60", 1, 40, J8_RES, 0, 127, J8_CUT, 60}, {"RES 127 -> 0, CUT 60", 1, 40, J8_RES, 127, 0, J8_CUT, 60},
        {"MIX 0 -> 127", 1, 40, J8_MIX, 0, 127, 0, 0}, {"HPF 0 -> 100", 1, 40, J8_HPF, 0, 100, 0, 0},
        {"PW 0 -> 127", 9, 52, J8_PW, 0, 127, 0, 0},
        {"SLOPE 24 -> 12 dB", 1, 40, J8_SLOPE, 127, 0, 0, 0}, {"SLOPE 12 -> 24 dB", 1, 40, J8_SLOPE, 0, 127, 0, 0}};
    static const char *const W[4] = {"a MONO retrigger, ATK 20", "a MONO retrigger of a pad", "a preset loaded on a sounding note",
                                     "the same, to a resonant one"};
    static const uint8_t PRE[4] = {1, 8, 8, 1}, TO[4] = {0, 0, 16, 3};
    track_t *t = &trk[0];
    const char *what;
    int32_t before, ev, a, own, extra = 0, lo;
    uint32_t k = pi - CK_NJUMP;
    (void)res;
    host_tracks_init();
    if (pi < CK_NJUMP) {
        what = J[pi].what;
        ck_load(t, e, J[pi].pre, 0);
        if (J[pi].xid)
            t->p[J[pi].xid] = J[pi].xv;
        t->p[J[pi].id] = J[pi].a;
        trk_note_on(t, J[pi].note, 110);
    } else {
        what = W[k];
        ck_load(t, e, PRE[k], 0);
        if (k < 2u) {                               /* the sound's own: also the second key's attack from silence */
            t->p[P_VOICE] = V_MONO;
            if (!k)
                t->p[P_ATK] = 20;
            ck_run(10);
            trk_note_on(t, 52, 110);
            extra = ck_run(30);
            trk_note_off(t, 52);
            t->p[P_REL] = 0;
            ck_run(400);
            host_tracks_init();
            ck_load(t, e, PRE[k], 0);
            t->p[P_VOICE] = V_MONO;
            if (!k)
                t->p[P_ATK] = 20;
        }
        trk_note_on(t, k < 2u ? 40 : 45, 110);
    }
    ck_run(150);
    before = ck_run(100);
    if (pi < CK_NJUMP) {
        t->p[J[pi].id] = J[pi].b;
    } else if (k < 2u) {
        trk_note_on(t, 52, 110);
    } else {
        ck_load(t, e, TO[k], 1);
        load_req |= 1u;
    }
    ev = ck_run(30);
    a = ck_run(k == 2u || k == 3u ? 400 : 100);
    ev = a > ev ? a : ev;
    a = ck_run(100);
    own = a > before ? a : before;
    own = extra > own ? extra : own;
    lo = own < 32 ? 32 : own;
    if (ev > lo + lo / 2 + 8)
        FAIL("a click: %s: a step of %d, the sound's own steepest %d (x%.2f)", what, ev, own, (double)ev / lo);
    if (getenv("VERBOSE"))
        printf("j8:   %-40s step %6d, the sound's own %6d (x%.2f)\n", what, ev, own, (double)ev / lo);
}

/* 7: ns per sample per voice: 8 keys held on part 1, less the idle mix (hostsim.c tracks_cost, with the presets'
 * extras: yei_preset_x; JUNO as yei_engines_test.c measures it, its reference) */
static double cost(uint32_t e, uint32_t pi, uint32_t keys, int extras, uint32_t *busy_max)
{
    int fd[2];
    pid_t pid;
    double r[2] = {-1, 0};
    if (pipe(fd))
        return -1;
    fflush(stdout);
    if (!(pid = fork())) {
        static const uint8_t NOTES[8] = {48, 52, 55, 59, 60, 64, 67, 71};
        uint64_t ns = 0, best = ~0ull, k, nblk = 8u * FS / CTL, seg = nblk / 64u;   /* the fastest of 64 x 1/8 s
                                                                                     * (short: a busy host) */
        uint32_t p, i, bm = 0;
        int32_t o[2 * CTL];
        host_tracks_init();
        for (p = 0; p < NPART; p++) {
            host_preset(&trk[p], e, p ? 0 : pi);
            if (extras)
                yei_preset_x(trk[p].p, e, p ? 0 : pi);
            trk[p].p[P_VOICE] = V_POLY;
            trk[p].p[P_SUS] = 127;                  /* held notes keep sounding */
            trk[p].p[P_AMODE] = 0;
        }
        for (i = 0; i < keys; i++)
            trk_note_on(&trk[0], NOTES[i], 100);
        for (k = 0; k < 2u * FS / CTL + nblk; k++) {   /* 2 s to settle (attacks), then measure */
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
    if (busy_max)
        *busy_max = (uint32_t)r[1];
    return r[0];
}

int main(void)
{
    const engine_t *en = ENGINES[E];
    int cpu = !getenv("CPU") || atoi(getenv("CPU")) != 0, verbose = getenv("VERBOSE") != 0;
    double lo = 1e9, hi = -1e9;
    uint32_t pi, f0;
    cres_t r;

    if (en != &ENG_JU8 || en->npresets != 64u || en->poly < 1u || en->poly > 8u || strcmp(en->name, "J-8"))
        FAIL("J-8: engine %u is %s with %u presets, %u voices", E, en->name, en->npresets, en->poly);
    if (sizeof(ju8_part_t) > ENG_MEM_PART || en->mem != sizeof(ju8_part_t))
        FAIL("J-8: its state (%u bytes) and the part's memory", (unsigned)sizeof(ju8_part_t));
    for (pi = 0; pi < en->npresets; pi++) {
        r = child(check_load, E, pi);
        fails += r.fails;
        r = child(check_raw, E, pi);
        fails += r.fails;
    }
    printf("j8: %u presets loaded (every value in range, names ok), the engine alone: sound, headroom, no DC, the "
           "release ends: %s\n", en->npresets, fails ? "FAIL" : "ok");
    f0 = fails;
    for (pi = 0; pi < 40u; pi++) {
        r = child(check_wild, E, pi);
        fails += r.fails;
    }
    printf("j8: the extremes and 32 rounds of any value in every slot, 8 keys: headroom, the voices end: %s\n",
           fails > f0 ? "FAIL" : "ok");

    /* the mix (the loudness itself, against the other synths': tests/yei_level_test.c) */
    f0 = fails;
    for (pi = 0; pi < en->npresets; pi++) {
        r = child(check_mix, E, pi);
        fails += r.fails;
        lo = r.db < lo ? r.db : lo;
        hi = r.db > hi ? r.db : hi;
    }
    printf("j8: mix renders of every preset: no sample near full scale, not silent, voices free (the phrase %.1f .. %.1f "
           "dB): %s\n", lo, hi, fails > f0 ? "FAIL" : "ok");

    f0 = fails;
    r = child(check_panel, E, 0);
    fails += r.fails;
    printf("j8: the panel: 28 knobs and the FX page; 23 pads on 64 presets: %s\n",
           fails > f0 ? "FAIL" : "ok");
    f0 = fails;
    r = child(check_attack, E, 0);
    fails += r.fails;
    printf("j8: ENV-2's attack rises without a step, retriggered too: %s\n", fails > f0 ? "FAIL" : "ok");
    f0 = fails;
    for (pi = 0; pi < CK_N; pi++) {
        r = child(check_click, E, pi);
        fails += r.fails;
    }
    printf("j8: no clicks: CUT / RES / MIX / HPF / PW jumped between two blocks, the SLOPE switch, a MONO retrigger, a "
           "preset loaded on a sounding note: %s\n", fails > f0 ? "FAIL" : "ok");

    if (!cpu)
        return fails != 0;
    {
        double idle = 1e30, juno_v = 0, juno_sum = 0, worst = 0, sum = 0, v, jv[64], v8[64];
        const char *juno_worst = "", *wn = "";
        uint32_t nv = 0, opt = 0, pass, jn[64], n8[64];
#if defined(__OPTIMIZE__) && !defined(__SANITIZE_ADDRESS__)
        opt = 1;
#endif
#if defined(__has_feature)
#if __has_feature(address_sanitizer)
        opt = 0;
#endif
#endif
        for (pi = 0; pi < 64u; pi++)
            jv[pi] = v8[pi] = 1e30;
        /* two passes, the faster of each kept (the host's own noise only ever adds, and comes in stretches longer
         * than one measure: a single one has given JUNO's heaviest half as much again) */
        for (pass = 0; pass < 2u; pass++) {
            v = cost(E, 0, 0, 1, 0);
            idle = v < idle ? v : idle;
            for (pi = 0; pi < 64u; pi++) {      /* JUNO: its first 64 patches */
                v = cost(ENGI_JUNO, pi, 8, 0, &nv);
                jv[pi] = v < jv[pi] ? v : jv[pi];
                jn[pi] = nv ? nv : 1u;
            }
            for (pi = 0; pi < en->npresets; pi++) {
                v = cost(E, pi, 8, 1, &nv);
                v8[pi] = v < v8[pi] ? v : v8[pi];
                n8[pi] = nv ? nv : 1u;
                if (nv != en->poly)
                    FAIL("J-8 %s: %u voices for 8 keys (its cap %u)", en->presets[pi].name, nv, en->poly);
            }
        }
        for (pi = 0; pi < 64u; pi++) {
            v = (jv[pi] - idle) / jn[pi];
            juno_sum += v;
            if (v > juno_v) {
                juno_v = v;
                juno_worst = ENG_JUNO.presets[pi].name;
            }
        }
        printf("j8: CPU, ns per sample per voice (host, idle %.1f ns subtracted); JUNO (%u voices) mean %.1f, heaviest "
               "%.1f (%s)\n", idle, jn[0], juno_sum / 64.0, juno_v, juno_worst);
        for (pi = 0; pi < en->npresets; pi++) {
            v = (v8[pi] - idle) / n8[pi];
            sum += v;
            if (v > worst) {
                worst = v;
                wn = en->presets[pi].name;
            }
            if (verbose)
                printf("cpu %2u %-12s %6.1f ns/voice (%u voices) %.2f x JUNO's heaviest\n", pi, en->presets[pi].name, v,
                       n8[pi], v / juno_v);
        }
        printf("j8: J-8, %u voices: mean %.1f ns/voice (%.2f x JUNO's heaviest, %.2f x JUNO's mean), heaviest %.1f (%s): "
               "%.2f x JUNO's heaviest (at most %.1f): %s\n", (unsigned)en->poly, sum / en->npresets,
               sum / en->npresets / juno_v, sum / en->npresets / (juno_sum / 64.0), worst, wn, worst / juno_v, J8_CPU_MAX,
               !opt ? "not checked (not an optimized build)" : worst <= J8_CPU_MAX * juno_v ? "ok" : "FAIL");
        if (opt && worst > J8_CPU_MAX * juno_v)
            fails++;
    }
    return fails != 0;
}
