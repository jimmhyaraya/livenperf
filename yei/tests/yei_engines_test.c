/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition: host tests of the engines J-MINI (LADDER, 14), J-PRO (POLYMOD, 15), J-FISA (WHEEL's COMBO sounds, 7)
 * and J-C80 (DUAL, 16),
 * with the same sources as the firmware (through hostsim.c, as regress.c):
 *   1. every factory preset of the three loads as ui.c apply_preset_to loads it (the defaults, the preset, the
 *      engines.c yei_preset_x extras): every value in its range, the names short and free of trademarks;
 *   2. the engine alone (voice.c track_render, no FX): one held note at seven pitches and an 8-key chord, per preset:
 *      sound (not silent), no sample past the voice's headroom (an overflow / wrap), DC bounded;
 *   3. the whole mix (mix_block): a phrase (four notes, a chord, the release, the tail): no sample near full scale,
 *      not silent, every voice free 12 s after the last note-off; the phrase's loudness (LUFS) printed with
 *      LEVELS=1 next to JUNO's (the trims of the presets: eng_ladder.c LADDER_X ..);
 *   4. CPU: ns per sample per voice of each preset with 8 keys held (the engine's voice cap), against JUNO's heaviest
 *      of its first 64 patches (hostsim.c tracks_cost: the fastest of four 2 s stretches, idle subtracted). The ratio
 *      is checked against YEI_CPU_MAX x JUNO, J-C80's against YEI_CPU_MAX80 (its eight voices) (CPU=0 skips this part).
 *   build/host/yei_engines_test      (tests/run_tests.sh builds and runs it) */
#define JR_HOST 1                 /* (the Yei build: core.h YEI, fx.c the rotary stereo) */
#define main hostsim_main
#include "hostsim.c"
#undef main
#include "yei_lufs.h"

#define YEI_CPU_MAX 1.6           /* a J-MINI / J-PRO / J-FISA voice: at most this many JUNO voices */
#define YEI_CPU_MAX80 1.0         /* a J-C80 voice: at most one JUNO voice (eight of them, the JUNO six) */
/* a block of the engine alone; J-FISA's organ is one for all its keys, after the voices (fx.c) */
#define ENG_BLOCK(t, o) (track_render(t, o, CTL), (t)->engine == ENGI_WHEEL ? fisa_amp(t, o, CTL) : (void)0)
#define LIM_RAW (8 * 32768)       /* one voice into track_render: at most 8x full scale (a Q15 voice is out << 1 of VOICE_FS;
                                   * the ladder's resonance and the mixer drive go past it by design, as in LIVEnPERF);
                                   * past this, a sum of eight could wrap int32 in fx.c */
#define LIM_NEAR 30000
#define LV_MED 3.0                /* LU: a synth's median from J-106's (0.6: was +-6 dB a preset, RMS, against a J-106 measured
                                   * 11 dB too loud) */
#define LV_OVER 4.0               /* .. and the most one preset may be over it */
#define LIM_QUIET 250

/* the engines, their group's first preset */
#define NYE 6u
static const struct { uint32_t e, p0; const char *panel; double cpu; } YE[NYE] = {
    {ENGI_LADDER, 0, "J-MINI", YEI_CPU_MAX}, {ENGI_POLYMOD, 0, "J-PRO", YEI_CPU_MAX},
    {ENGI_WHEEL, WHEEL_COMBO_P0, "J-FISA", YEI_CPU_MAX}, {ENGI_DUAL, 0, "J-C80", YEI_CPU_MAX80},
    {ENGI_PHASE, 0, "J-CZ1", YEI_CPU_MAX}, {ENGI_TONE, 0, "J-B3", YEI_CPU_MAX},   /* (0.4) */

};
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
    if (e == ENGI_JUNO)                         /* (0.6, QA: this line was missing: the J-106 measured at LEVEL 104, 11 dB
                                                 * over its own, and every other synth's trims set to that) */
        juno_patch_x(t, pi);
    yei_preset_x(t->p, e, pi);
}

/* every check in a child of a process that never rendered (regress.c does the same): all state as at boot */
typedef struct { int fails; double db; uint32_t dc; } cres_t;
static int child_quiet;                         /* 1: the child's own lines unprinted (JUNO's reference renders) */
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
    static const char *const TM[] = {"JUNO", "MOOG", "MINIMOOG", "PROPHET", "FARFISA", "VOX", "HAMMOND", "ROLAND",
                                     "SEQUENTIAL", "OBERHEIM", "KORG", "YAMAHA", "LESLIE", "CONTINENTAL", "CS-80", "CS80",
                                     "VANGELIS", "BLADE", "RUNNER", "CHARIOTS"};
    track_t *t = &trk[0];
    uint32_t i, k;
    (void)res;
    host_tracks_init();
    load(t, e, pi);
    if (strlen(nm) > 12u)
        FAIL("%s/%u %s: name over 12 characters", en->name, pi, nm);
    for (k = 0; k < NELEM(TM); k++)
        if (strstr(nm, TM[k]))
            FAIL("%s/%u %s: a trademark in the name", en->name, pi, nm);
    for (i = 0; i < P_E0; i++)                          /* (the synth's own range where it has one, param_desc_of) */
        if (t->p[i] < param_desc_of(e, i)->min || t->p[i] > param_desc_of(e, i)->max)
            FAIL("%s/%u %s: parameter %u = %d out of %d..%d", en->name, pi, nm, i, t->p[i], TP[i].min, TP[i].max);
    for (i = 0; i < 8u; i++)
        if (t->p[P_E0 + i] < en->edit[i].min || t->p[P_E0 + i] > en->edit[i].max)
            FAIL("%s/%u %s: E%u = %d out of %d..%d", en->name, pi, nm, i, t->p[P_E0 + i], en->edit[i].min,
                 en->edit[i].max);
}

/* 2: the engine alone */
static void check_raw(uint32_t e, uint32_t pi, cres_t *res)
{
    static const uint8_t NOTE[7] = {24, 36, 48, 60, 72, 84, 96};
    static const uint8_t CH[8] = {48, 52, 55, 59, 60, 64, 67, 71};
    const engine_t *en = ENGINES[e];
    track_t *t = &trk[0];
    int32_t o[CTL];
    uint32_t r, k, b, i;
    for (r = 0; r < 8u; r++) {                  /* 0..6 one note, 7 the chord */
        int64_t sum = 0, ab = 0;
        int32_t pk = 0;
        uint32_t nn = 0;
        host_tracks_init();
        for (k = 0; k < NVOICE; k++)
            memset(&t->v[k], 0, sizeof t->v[k]);
        load(t, e, pi);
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
            ENG_BLOCK(t, o);
            for (i = 0; i < CTL; i++) {
                int32_t a = o[i] < 0 ? -o[i] : o[i];
                pk = a > pk ? a : pk;
                sum += o[i];
                ab += a;
                nn++;
            }
        }
        if (pk < 200 && e == ENGI_POLYMOD && (t->p[P_E1] & 3) == 3)     /* (0.7.9) J-PRO with B in LO FREQ: B may hold
                                                 * A's pulse shut for most of a ramp (Sawtooth Arpeggiator: 1.3 of
                                                 * 1.9 s, as the original): a whole slow cycle more before "silent" */
            for (b = 0; b < 2u * FS / CTL; b++) {
                engine_block(t);
                ENG_BLOCK(t, o);
                for (i = 0; i < CTL; i++) {
                    int32_t a = o[i] < 0 ? -o[i] : o[i];
                    pk = a > pk ? a : pk;
                }
            }
        if (pk > (r < 7u ? LIM_RAW : 8 * LIM_RAW))
            FAIL("%s/%u %s: engine output %d past its headroom (%s)", en->name, pi, en->presets[pi].name, pk,
                 r < 7u ? "one note" : "chord");
        if (pk < 200 && NOTE[r % 7u] <= 84u &&  /* (a dark patch may be all but silent at the very top; J-PRO's original
                                                 * programs without KEYBOARD, as the original: from 84) */
            !(e == ENGI_POLYMOD && t->p[P_FM2_ATK] == 3 && t->p[P_FM2_DEC] == 1 && NOTE[r % 7u] >= 84u))
            FAIL("%s/%u %s: engine silent at note %u (peak %d)", en->name, pi, en->presets[pi].name,
                 r < 7u ? NOTE[r] : 0u, pk);
        if (ab && (sum < 0 ? -sum : sum) * 2 > ab)   /* the mean over half the mean level: mostly DC (the master's DC
                                                    * blocker takes it out: only counted, LIVEnPERF's sync sounds have it) */
            res->dc |= 1u << r;
    }
}

/* 3: the mix; res->db: the loudness of the phrase, its loudest 400 ms (LUFS), measured again with the master 18 dB down
 * (the limiter out of the way) and the sends as the panel plays the synth */
static void check_mix(uint32_t e, uint32_t pi, cres_t *res)
{
    static const uint8_t MEL[4] = {60, 63, 67, 70}, CH[3] = {60, 64, 67};
    const engine_t *en = ENGINES[e];
    track_t *t = &trk[0];
    uint32_t f, end = 0, i, near = 0, frames = 0, freed = 0, pass;
    int32_t pk = 0;
    double ss = 0, best = 0, w4[4] = {0};
    uint32_t nw = 0;
    bq_t kl[2], kr[2];
    for (pass = 0; pass < 2u; pass++) {
    k_init(kl), k_init(kr);
    host_tracks_init();
    load(t, e, pi);
    if (pass) {
        song.master_q12 = 512;
        if (e != ENGI_DRUM)                             /* (as the panel plays them, dry: jr106.c jr_apply) */
            t->p[P_REV] = t->p[P_DLY] = t->p[P_DIST] = 0;
    }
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
            {
                double l = bq_run(&kl[1], bq_run(&kl[0], o[2 * i])), r = bq_run(&kr[1], bq_run(&kr[0], o[2 * i + 1]));
                ss += l * l + r * r;
            }
            if (++frames == FS / 10u) {                    /* 400 ms windows, each 100 ms (BS.1770's momentary) */
                double m;
                w4[nw++ % 4u] = ss / frames;
                m = (w4[0] + w4[1] + w4[2] + w4[3]) / 4.0;
                best = m > best ? m : best;
                ss = 0;
                frames = 0;
            }
        }
        if (end && !freed && busy_now() == 0)
            freed = f;
        if (freed && f > freed + FS)
            break;
    }
    /* (0.7: J-PRO's original programs, PM_LAW 2, have the original's releases, up to some 20 s) */
    if (!pass && !freed && !(e == ENGI_POLYMOD && t->p[P_FM2_ATK] >= 2))
        FAIL("%s/%u %s: voices not free 12 s after the note-offs", en->name, pi, en->presets[pi].name);
    if (!pass)
        best = w4[0] = w4[1] = w4[2] = w4[3] = 0;
    }
    if (near)
        FAIL("%s/%u %s: %u samples near full scale (peak %d)", en->name, pi, en->presets[pi].name, near, pk);
    if (pk < LIM_QUIET)
        FAIL("%s/%u %s: silent (peak %d)", en->name, pi, en->presets[pi].name, pk);
    res->db = 10.0 * log10(best / (32768.0 * 32768.0) + 1e-12) - 0.691 + 18.06;   /* (the master's -18 dB back) */
}


/* 5 (0.5, JJ): the rotary is stereo: J-B3 (TONE; J-FISA, WHEEL, has none) with ROTR on, a chord held: left and right differ
 * (the rotors' pan), ROTR off: the same (mono as before); no FX so the difference is the rotary's alone */
static void check_rot(uint32_t e, uint32_t pi, cres_t *res)
{
    static const uint8_t CH[3] = {60, 64, 67};
    track_t *t = &trk[0];
    uint32_t r, f, i;
    double d[3];
    for (r = 0; r < 3u; r++) {
        double sd = 0, sl = 0;
        host_tracks_init();
        load(t, e, pi);
        t->p[P_E7] = (int16_t)r;                        /* OFF, SLOW, FAST */
        t->p[P_REV] = t->p[P_DLY] = 0;
        t->p[P_CHOR] = 0;
        for (i = 0; i < 3u; i++)
            trk_note_on(t, CH[i], 100);
        for (f = 0; f < 2u * FS; f += CTL) {
            int32_t o[2 * CTL];
            mix_block(o, CTL);
            if (f < FS / 2u)
                continue;
            for (i = 0; i < CTL; i++) {
                double l = o[2 * i], rr = o[2 * i + 1];
                sd += (l - rr) * (l - rr);
                sl += l * l + rr * rr;
            }
        }
        d[r] = sl > 0 ? sqrt(sd / sl) : 0;
    }
    if (d[0] > 0.01)
        FAIL("%s/%u: ROTR OFF, left and right differ (%.3f)", ENGINES[e]->name, pi, d[0]);
    if (e == ENGI_WHEEL && (d[1] > 0.01 || d[2] > 0.01))    /* (JJ, 26-Dec: J-FISA has no rotary, as its original) */
        FAIL("%s/%u: it moves from side to side (%.3f slow, %.3f fast)", ENGINES[e]->name, pi, d[1], d[2]);
    if (e != ENGI_WHEEL && (d[1] < 0.05 || d[2] < 0.05))
        FAIL("%s/%u: ROTR on, mono (L-R / L+R %.3f slow, %.3f fast)", ENGINES[e]->name, pi, d[1], d[2]);
    res->db = d[2];
}

/* 4: ns per sample per voice: 8 keys held on part 1 (the cap applies), less the idle mix */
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

static double median(double *v, uint32_t n)
{
    uint32_t i, j;
    for (i = 0; i < n; i++)
        for (j = i + 1u; j < n; j++)
            if (v[j] < v[i]) {
                double d = v[i];
                v[i] = v[j];
                v[j] = d;
            }
    return n ? v[n / 2u] : 0;
}

int main(void)
{
    uint32_t y, pi, nv;
    int levels = getenv("LEVELS") != 0, cpu = !getenv("CPU") || atoi(getenv("CPU")) != 0;
    double juno_db[256], jmed, juno_v = 0, juno_sum = 0, worst[NYE] = {0};
    const char *juno_worst = "";
    uint32_t nj = 0, i, n, np[NYE] = {0};
    for (y = 0; y < NYE; y++) {
        const engine_t *en = ENGINES[YE[y].e];
        np[y] = en->npresets - YE[y].p0;
        /* (J-PRO: its own 24 and 35 of the original's programs, J-CZ1's 24 and 40; a group holds 64, and no bank is shown since 0.3) */
        if (np[y] < 16u || np[y] > (YE[y].e == ENGI_POLYMOD || YE[y].e == ENGI_PHASE ? 64u : 32u) || (np[y] % 8u && YE[y].e != ENGI_POLYMOD))
            FAIL("%s: %u presets in its group (2..4 banks of 8)", YE[y].panel, np[y]);
        for (pi = YE[y].p0; pi < en->npresets; pi++) {
            cres_t r = child(check_load, YE[y].e, pi);
            fails += r.fails;
            r = child(check_raw, YE[y].e, pi);
            fails += r.fails;
            if (r.dc && getenv("VERBOSE"))
                printf("note: %s/%u %s: mostly DC at %s (the sync's slave reset every cycle of its master)\n", en->name, pi,
                       en->presets[pi].name, r.dc == 0xFFu ? "every pitch" : "some pitches");
        }
    }
    printf("yei: %u + %u + %u + %u presets loaded (every value in range, names ok), engines alone: sound, headroom, DC: %s\n",
           np[0], np[1], np[2], np[3], fails ? "FAIL" : "ok");
    /* the loudness: each synth's median next to J-106's (each preset's own place, and a chord's clean peaks:
     * tests/yei_level_test.c; its LEVEL: tools/yei_levels.py) */
    for (pi = 0; pi < 256u; pi += levels ? 1u : 4u) {
        cres_t r;
        child_quiet = 1;                        /* (JUNO's own findings, if any: not this test's) */
        r = child(check_mix, ENGI_JUNO, pi);
        child_quiet = 0;
        juno_db[nj++] = r.db;
    }
    jmed = median(juno_db, nj);
    for (y = 0; y < NYE; y++) {
        const engine_t *en = ENGINES[YE[y].e];
        double q[64], med;
        for (n = 0, pi = YE[y].p0; pi < en->npresets && n < 64u; pi++) {
            cres_t r = child(check_mix, YE[y].e, pi);
            fails += r.fails;
            q[n++] = r.db;
            if (levels)
                printf("level %-8s %2u %-12s %6.1f LUFS (J-106's median %6.1f)\n", en->name, pi, en->presets[pi].name, r.db,
                       jmed);
            if (r.db > jmed + LV_OVER)
                FAIL("%s/%u %s: %.1f LUFS, over %.0f more than J-106's median %.1f", en->name, pi, en->presets[pi].name, r.db,
                     LV_OVER, jmed);
        }
        med = median(q, n) + (YE[y].e == ENGI_DRUM ? 3.0 : 0.0);   /* (J-BEAT: 3 LU less by rule, yei_level_test.c) */
        if (fabs(med - jmed) > LV_MED)
            FAIL("%s: median %.1f LUFS, J-106's %.1f (+-%.0f)", YE[y].panel, med, jmed, LV_MED);
    }
    printf("yei: mix renders of every preset: no sample near full scale, not silent, voices free; each synth's median "
           "loudness within %.0f LU of J-106's (%.1f LUFS), no preset over %.0f more: %s\n", LV_MED, jmed, LV_OVER, fails ? "FAIL" : "ok");
    {
        static const uint32_t RE[2] = {ENGI_WHEEL, ENGI_TONE}, RP[2] = {WHEEL_COMBO_P0, 0};
        int f0 = fails;
        double w = 0;
        for (i = 0; i < 2u; i++) {
            cres_t r = child(check_rot, RE[i], RP[i]);
            fails += r.fails;
            w = i ? r.db : w;
            if (!i)
                w = r.db;
            printf("yei: rotary stereo, %s: ROTR FAST L-R / L+R %.3f\n", ENGINES[RE[i]]->name, r.db);
        }
        printf("yei: rotary: J-B3 stereo with ROTR on, mono off; J-FISA always in the middle: %s\n", fails > f0 ? "FAIL" : "ok");
        f0 = fails;
        for (i = 0; i < 3u; i++) {                      /* (QA Y992-1) a J-FISA sound of before, of each law */
            int16_t p[P_COUNT] = {0};
            p[P_CHOR] = p[P_SPRD] = p[P_GLIDE] = p[P_LD_AMP] = 60, p[TONE_LAW] = (int16_t)i;
            fisa_up(p);
            if (p[P_CHOR] || p[P_SPRD] || p[P_GLIDE] || p[P_LD_AMP] || p[TONE_LAW] != 3)
                FAIL("J-FISA: a sound of law %u keeps what has no knob", i);
        }
        printf("yei: a J-FISA sound of before loses its chorus, spread, glide and tremolo: %s\n", fails > f0 ? "FAIL" : "ok");
    }
    if (!cpu)
        return fails != 0;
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
    printf("yei: CPU, ns per sample per voice (host, idle %.1f ns subtracted); JUNO mean %.1f, heaviest %.1f (%s)\n",
           idle_ns, juno_sum / 64.0, juno_v, juno_worst);
    for (y = 0; y < NYE; y++) {
        const engine_t *en = ENGINES[YE[y].e];
        double sum = 0;
        const char *wn = "";
        for (pi = YE[y].p0; pi < en->npresets; pi++) {
            double v = cpu_voice(YE[y].e, pi, &nv);
            sum += v;
            if (v > worst[y]) {
                worst[y] = v;
                wn = en->presets[pi].name;
            }
            if (getenv("VERBOSE"))
                printf("cpu %-8s %2u %-12s %6.1f ns/voice (%u voices) %.2f x JUNO\n", en->name, pi, en->presets[pi].name,
                       v, nv, v / juno_v);
        }
        printf("yei: %-7s (%s) mean %6.1f, heaviest %6.1f ns/voice (%s): %.2f x JUNO's heaviest %s\n", YE[y].panel,
               en->name, sum / np[y], worst[y], wn, worst[y] / juno_v, worst[y] <= YE[y].cpu * juno_v ? "ok" : "FAIL");
        if (worst[y] > YE[y].cpu * juno_v)
            fails++;
    }
    return fails != 0;
}
