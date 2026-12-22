/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition 0.6: how loud every factory preset of the 11 synths is, measured as the ear (LUFS, ITU-R BS.1770-4's K
 * weighting) and as the keyboard plays it: loaded by jr_load_q (the panel's load: the preset, its extras, the sends the
 * synth drops), keys by MIDI IN, the whole mix with the preset's own effects.
 *   loudness   the loudest 400 ms of C3, C4, C5 and the chord C4 E4 G4 C5, velocity 100, held 4 s, before MASTER and
 *              the limiter; the mean of the four (J-BEAT: one bar of a beat). 1 LU is 1 dB, 2 steps of LEVEL
 *   the chord  4 keys at velocity 127 in five voicings (C2 .. C6; J-BEAT: 4 hits at once in three), held 4 s, VOLUME at
 *              its top: the highest peak that reaches the limiter (dBFS) and what limiter and soft clip take off it (dB).
 *              A MONO preset plays its one voice, C2 C3 C4 C5 tried too
 * The rule (JJ: every preset as loud, 4 notes at once clean at VOLUME 10): RULE below, a target and a band per synth.
 * tools/yei_levels.py reads it here, works out each preset's LEVEL and writes it into the sources. The checks:
 *   - 4 notes: the limiter takes under LV_GR dB off every preset's chord, at VOLUME 10
 *   - loudness: every preset inside its synth's band; under it only with its chord already at the limiter (a preset of
 *     high peaks: printed, the quiet ones) or its LEVEL at 127
 *   - each synth's median within LV_MED of its target
 *   yei_level_test            the checks, a line per synth and the quiet ones
 *   yei_level_test tsv        the rule and every preset's numbers, tab separated
 * env JOBS: processes (default: the machine's cores); LISTS=0,5: only those synths (jr106.c JR_L106 ..) */
#define UI_TEST_NO_MAIN 1
#define JR_HOST 1
#define YEI_STORE_RAM 1
#include "ui_test.c"
#include "yei_files.h"
#include "yei_lufs.h"
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

/* LUFS, the band in LU. -24: the loudest at which about 9 of 10 presets keep their place with their chord under the
 * limiter (tools/yei_levels.py --curve: -23 holds down half as many again, -25 hardly fewer). J-BEAT's hits are peaks:
 * four at once leave its kits about 3 LU less */
static const struct { double target, band; } RULE[] = {   /* in jr106.c JR_L* order */
    {-24, 3}, {-24, 2}, {-24, 2}, {-24, 2}, {-24, 2}, {-24, 2}, {-24, 2}, {-27, 2}, {-24, 2}, {-24, 2}, {-24, 2}};
_Static_assert(NELEM(RULE) == JR_LUSER, "a rule per synth");
#define LV_PEAK (20.0 * log10(LIM_T / 32768.0))   /* a chord's highest peak, dBFS: where the limiter starts (-5.2) */
#define LV_GR 0.5
#define LV_TOL 0.75                               /* on the band: LEVEL's step, the measurement */
#define LV_MED 1.25

/* ---- one render: keys through MIDI IN, in blocks as the audio ISR's ---- */
#define HOP (FS / 100u)
#define NHOP 1000u
typedef struct { double lufs, peak, gr, dist; } meas_t;
typedef struct { uint16_t ms; uint8_t on, n[4], nn, vel; } ev_t;
static void blk1(int32_t *o)
{
    static uint32_t nb, tot;
    mix_block(o, CTL);
    host_ticks += CTL * 1000000u / FS;
    tot += CTL;
    fm1_ms = 100000u + (uint32_t)((uint64_t)tot * 1000u / FS);
    if (nb++ % 20u == 0u) {
        jr_glide_run();
        ypn_poll();
        midi_pc_poll();
    }
}
static void render(const ev_t *ev, uint32_t nev, uint32_t ms, meas_t *m)
{
    static double hop[NHOP];
    static bq_t kl[2], kr[2];
    double dl = 0, dr = 0, pk = 0, e = 0, best = 0, xy = 0, xx = 0, yy = 0, env = LIM_T;
    uint32_t f, i, k, nh = 0, nf = (uint32_t)((uint64_t)ms * FS / 1000u) / CTL * CTL, j = 0, h = 0;
    k_init(kl), k_init(kr);
    lim_env = LIM_T;
    for (f = 0; f < nf; f += CTL) {
        int32_t o[2 * CTL];
        for (; j < nev && (uint64_t)ev[j].ms * FS <= (uint64_t)f * 1000u; j++)
            for (k = 0; k < ev[j].nn; k++)
                midi_in_q[mi_w++ % MQ] = ev[j].on ? 0x9009u | (uint32_t)ev[j].n[k] << 16 | (uint32_t)ev[j].vel << 24
                                                  : 0x8008u | (uint32_t)ev[j].n[k] << 16;
        blk1(o);
        if (lim_env > env)
            env = lim_env;
        for (i = 0; i < CTL; i++) {                     /* the mix as master_out gets it, MASTER at its top */
            double l = mix_l[i] + (double)wet[i], r = mix_r[i] + (double)wet[i], a, b;
            dl += (l - dl) / 4096.0, dr += (r - dr) / 4096.0;   /* (its DC blocker) */
            a = bq_run(&kl[1], bq_run(&kl[0], l)), b = bq_run(&kr[1], bq_run(&kr[0], r));
            e += a * a + b * b;
            l -= dl, r -= dr;
            pk = fabs(l) > pk ? fabs(l) : pk, pk = fabs(r) > pk ? fabs(r) : pk;
            xx += l * l + r * r, xy += l * o[2 * i] + r * o[2 * i + 1];
            yy += (double)o[2 * i] * o[2 * i] + (double)o[2 * i + 1] * o[2 * i + 1];
            if (++h == HOP) {
                if (nh < NHOP)
                    hop[nh++] = e;
                h = 0, e = 0;
            }
        }
    }
    for (i = 0; i + 40u <= nh; i++) {
        double s = 0;
        for (k = 0; k < 40u; k++)
            s += hop[i + k];
        best = s > best ? s : best;
    }
    m->lufs = db10(best / (40.0 * HOP) / (32768.0 * 32768.0)) - 0.691;
    m->peak = 20.0 * log10((pk > 0.1 ? pk : 0.1) / 32768.0);
    m->gr = 20.0 * log10(env / LIM_T);
    m->dist = xx > 0 && yy > 0 ? db10(1.0 - xy * xy / (xx * yy) + 1e-9) : -90.0;   /* what is not the input, scaled */
}

/* ---- a preset ---- */
#define NCH 11u                                      /* the chords; then four single notes (a mono preset) */
#define NVC (NCH + 4u)
typedef struct { uint16_t idx, pi; int16_t level; uint8_t list, num, mono, ok, eng; char name[17];
                 double lufs, m[4], peak, gr, dist, pv[NVC]; } row_t;
static const uint8_t CH[NCH][4] = {{36, 43, 48, 52}, {48, 52, 55, 60}, {48, 60, 67, 76}, {60, 64, 67, 72}, {72, 76, 79, 84},
    {36, 40, 43, 48}, {84, 88, 91, 96}, {36, 43, 48, 52}, {36, 40, 43, 48}, {36, 40, 43, 48}, {84, 88, 91, 96}};
#define CHL 7u                                        /* (from here one key after the other) */
#define CHA 9u                                        /* (and from here played again over its tail) */
static const uint8_t HIT[3][4] = {{36, 38, 42, 49}, {36, 39, 46, 45}, {36, 38, 41, 56}};
static const char *const VC[NVC] = {"C2", "C3", "C3o", "C4", "C5", "C2c", "C6", "C2l", "C2cl", "C2a", "C6a", "1C2", "1C3", "1C4", "1C5"};
#define HOLD 4000u
#define NEV 64u
static meas_t in_child(const ev_t *ev, uint32_t nev, uint32_t ms)   /* from the state just loaded, nothing left over */
{
    int fd[2];
    meas_t m = {-120, -120, 0, 0};
    pid_t p;
    if (pipe(fd))
        return m;
    if (!(p = fork())) {
        render(ev, nev, ms, &m);
        _exit(write(fd[1], &m, sizeof m) != sizeof m);
    }
    close(fd[1]);
    if (read(fd[0], &m, sizeof m) != sizeof m)
        m.lufs = -999;
    close(fd[0]);
    waitpid(p, 0, 0);
    return m;
}
static meas_t held(const uint8_t *n, uint32_t nn, uint32_t vel)
{
    ev_t e[2] = {{0, 1, {0}, (uint8_t)nn, (uint8_t)vel}, {HOLD, 0, {0}, (uint8_t)nn, 0}};
    memcpy(e[0].n, n, nn), memcpy(e[1].n, n, nn);
    return in_child(e, 2, HOLD + 500u);
}
static meas_t rolled(const uint8_t *n, uint32_t vel)     /* (as fingers do: 0, 7, 15, 22 ms) */
{
    static const uint8_t AT[4] = {0, 7, 15, 22};
    ev_t e[5];
    uint32_t i;
    memset(e, 0, sizeof e);
    for (i = 0; i < 4u; i++)
        e[i].ms = AT[i], e[i].on = 1, e[i].vel = (uint8_t)vel, e[i].nn = 1, e[i].n[0] = n[i];
    e[4].ms = HOLD, e[4].nn = 4;
    memcpy(e[4].n, n, 4);
    return in_child(e, 5, HOLD + 500u);
}
static meas_t again(const uint8_t *n, uint32_t vel)      /* held 1 s, again half a second later, and 4 s later */
{
    static const uint16_t AT[3] = {0, 1500, 6500};
    ev_t e[6];
    uint32_t i;
    memset(e, 0, sizeof e);
    for (i = 0; i < 6u; i++) {
        e[i].ms = (uint16_t)(AT[i / 2u] + (i & 1u) * 1000u), e[i].on = !(i & 1u), e[i].vel = (uint8_t)vel, e[i].nn = 4;
        memcpy(e[i].n, n, 4);
    }
    return in_child(e, 6, 8000u);
}
static meas_t beat(void)                                /* a bar and a half at 120: kick, snare, hats */
{
    ev_t e[NEV];
    uint32_t i, n = 0;
    memset(e, 0, sizeof e);
    for (i = 0; i < 12u; i++) {
        ev_t *a = &e[n++], *b = &e[n++];
        a->ms = (uint16_t)(i * 250u), a->on = 1, a->vel = 100, a->n[a->nn++] = 42;
        if (i % 4u == 0u)
            a->n[a->nn++] = 36;
        if (i % 4u == 2u)
            a->n[a->nn++] = 38;
        *b = *a, b->ms += 60u, b->on = 0;
    }
    return in_child(e, n, 3500u);
}
static void measure(row_t *r)
{
    static const uint8_t ONE[4] = {48, 60, 72, 0};
    uint32_t i, n;
    track_t *t;
    for (i = 0; i < 100u; i++) {
        int32_t o[2 * CTL];
        blk1(o);
    }
    if (!jr_load_q(r->idx, 1))
        return;
    t = TSEL;
    for (i = 0; i < 200u; i++) {
        int32_t o[2 * CTL];
        blk1(o);
    }
    jr_name_of(r->idx, r->name);
    r->eng = t->eng_req, r->pi = t->preset;
    r->level = t->p[P_LEVEL];
    r->mono = t->p[P_VOICE] != V_POLY;
    r->peak = r->dist = -120, r->gr = 0;
    for (i = 0; i < NVC; i++)
        r->pv[i] = -120;
    if (r->eng == ENGI_DRUM) {
        r->lufs = r->m[0] = beat().lufs;
        n = 3;
    } else {
        for (i = 0; i < 4u; i++)
            r->m[i] = (i < 3u ? held(&ONE[i], 1, 100) : held(CH[3], 4, 100)).lufs;
        r->lufs = (r->m[0] + r->m[1] + r->m[2] + r->m[3]) / 4.0;
        n = r->mono ? NVC : NCH;
    }
    for (i = 0; i < n; i++) {
        uint8_t k = (uint8_t)(36u + 12u * (i - NCH));
        meas_t m = r->eng == ENGI_DRUM ? held(HIT[i], 4, 127) : i < CHL ? held(CH[i], 4, 127) : i < CHA ? rolled(CH[i], 127) : i < NCH ? again(CH[i], 127) : held(&k, 1, 127);
        r->pv[i] = m.peak;
        if (m.peak > r->peak)
            r->peak = m.peak;
        r->gr = m.gr > r->gr ? m.gr : r->gr;
        r->dist = m.dist > r->dist ? m.dist : r->dist;
    }
    r->ok = 1;
}

#define MAXROW 1024u
static row_t *rows;
static uint32_t nrow;
static int lists_on(uint32_t l)
{
    const char *e = getenv("LISTS");
    char b[8];
    if (!e || !*e)
        return 1;
    snprintf(b, sizeof b, "%u", l);
    for (; *e; e += strcspn(e, ","), e += *e == ',')
        if (strcspn(e, ",") == strlen(b) && !strncmp(e, b, strlen(b)))
            return 1;
    return 0;
}
static void measure_all(void)
{
    uint32_t l, n, w, nw = getenv("JOBS") ? (uint32_t)atoi(getenv("JOBS")) : (uint32_t)sysconf(_SC_NPROCESSORS_ONLN);
    volatile uint32_t *next;
    nw = nw < 1u ? 1u : nw > 64u ? 64u : nw;
    rows = mmap(0, MAXROW * sizeof *rows + 64, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    next = (volatile uint32_t *)(rows + MAXROW);
    for (l = 0; l < JR_LUSER; l++)
        for (n = 0; lists_on(l) && n < jr_list_len(l) && nrow < MAXROW; n++, nrow++) {
            rows[nrow].idx = (uint16_t)jr_list_at(l, n);
            rows[nrow].list = (uint8_t)l;
            rows[nrow].num = (uint8_t)n;
        }
    fflush(stdout);
    for (w = 0; w < nw; w++)
        if (!fork()) {
            uint32_t i;
            while ((i = __sync_fetch_and_add(next, 1u)) < nrow) {
                pid_t p = fork();                       /* (each from the power-on state) */
                if (!p) {
                    measure(&rows[i]);
                    _exit(0);
                }
                waitpid(p, 0, 0);
            }
            _exit(0);
        }
    while (wait(0) > 0) {}
}

#ifndef YEI_LEVEL_LIB                                  /* (yei_chorus_test.c takes the meter) */
static int fails;
#define FAIL(...) (printf("FAIL: " __VA_ARGS__), printf("\n"), fails++)
int main(int c, char **v)
{
    uint32_t i, k, l;
    ui_power_on();
    song.playing = 0;
    fm1_ms = 100000u;
    jr_boot();
    jr_force = 0;
    jr_patch = jr_write = 0;
    ui.home = 1;
    fm1_in.notes = 0;
    fm1_in.buttons = 0;
    song.g[G_BPM] = 120;
    song.master_q12 = MASTER_FULL;                      /* VOLUME 10 (the knob gives 4088 of 4096) */
    measure_all();
    if (c > 1 && !strcmp(v[1], "tsv")) {
        printf("#limit\t%.2f\n", LV_PEAK);
        for (i = 0; i < JR_LUSER; i++)
            printf("#synth\t%u\t%s\t%g\t%g\n", i, JR_SYN_NAME[i], RULE[i].target, RULE[i].band);
        printf("list\tnum\teng\tpi\tname\tlevel\tmono\tlufs\tC3\tC4\tC5\tch\tpeak\tgr\tdist");
        for (k = 0; k < NVC; k++)
            printf("\tp%s", VC[k]);
        printf("\n");
        for (i = 0; i < nrow; i++) {
            const row_t *r = &rows[i];
            printf("%u\t%u\t%u\t%u\t%s\t%d\t%u\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\t%.1f", r->list, r->num + 1u, r->eng, r->pi,
                   r->name, r->level, r->mono, r->lufs, r->m[0], r->m[1], r->m[2], r->m[3], r->peak, r->gr, r->dist);
            for (k = 0; k < NVC; k++)
                printf("\t%.2f", r->pv[k]);
            printf("\n");
        }
        return 0;
    }
    for (l = 0; l < JR_LUSER; l++) {
        double q[256], gr = 0, dist = -120, lo = 0, hi = -120, med;
        uint32_t n = 0, quiet = 0, f0 = fails;
        for (i = 0; i < nrow; i++) {
            const row_t *r = &rows[i];
            double d = r->lufs - RULE[l].target;
            if (r->list != l)
                continue;
            if (!r->ok || r->lufs < -100) {
                FAIL("%s %u %s: not measured, or silent", JR_SYN_NAME[l], r->num + 1u, r->name);
                continue;
            }
            for (k = n++; k && q[k - 1] > r->lufs; k--)
                q[k] = q[k - 1];
            q[k] = r->lufs;
            lo = r->lufs < lo ? r->lufs : lo, hi = r->lufs > hi ? r->lufs : hi;
            gr = r->gr > gr ? r->gr : gr, dist = r->dist > dist ? r->dist : dist;
            if (r->gr >= LV_GR)
                FAIL("%s %u %s: a chord of 4 at VOLUME 10 reaches the limiter, %.1f dB (peak %.1f dBFS)", JR_SYN_NAME[l],
                     r->num + 1u, r->name, r->gr, r->peak);
            if (d > RULE[l].band + LV_TOL)
                FAIL("%s %u %s: %.1f LUFS, too loud (%.0f +-%.0f)", JR_SYN_NAME[l], r->num + 1u, r->name, r->lufs,
                     RULE[l].target, RULE[l].band);
            if (d < -RULE[l].band - LV_TOL) {
                if (r->peak < LV_PEAK - 1.0 && r->level < 127)
                    FAIL("%s %u %s: %.1f LUFS, too quiet (%.0f +-%.0f), its chord has room", JR_SYN_NAME[l], r->num + 1u,
                         r->name, r->lufs, RULE[l].target, RULE[l].band);
                else
                    printf("%s%s %u (%.1f)", quiet++ ? ", " : "yei level: quieter for their peaks: ", r->name, r->num + 1u,
                           r->lufs);
            }
        }
        if (!n)
            continue;
        if (quiet)
            printf("\n");
        med = (q[n / 2u] + q[(n - 1u) / 2u]) / 2.0;
        if (fabs(med - RULE[l].target) > LV_MED)
            FAIL("%s: median %.1f LUFS (%.0f)", JR_SYN_NAME[l], med, RULE[l].target);
        printf("yei level: %-7s %3u presets, median %.1f LUFS (%.1f .. %.1f), %u quieter; 4 notes at VOLUME 10: limiter "
               "%.2f dB at most, residue %.0f dB: %s\n", JR_SYN_NAME[l], n, med, lo, hi, quiet, gr, dist, fails > f0 ? "FAIL" : "ok");
    }
    printf("yei level: %s (%d FAIL)\n", fails ? "FAIL" : "all ok", fails);
    return fails != 0;
}
#endif
