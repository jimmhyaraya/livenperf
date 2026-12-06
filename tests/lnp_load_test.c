/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF render load: the audio path (mix_block) timed on the host for the heaviest show the instrument allows,
 * against SLOOP's own reference case, and the cost of a block at a scene change (every track's sound switched at once).
 *
 * The FM-1 is not simulated: the host is many times faster, so the figures are RATIOS between cases timed in the same
 * process (each case in a fresh child, the fastest of several stretches: the host's other load only ever adds). They
 * guard against a change that makes the render heavier; they do not say the FM-1 keeps up. That takes one reading of
 * GLO > SYSTEM > INFO (CPU %) on the FM-1 with the reference case: then CPU % of a case = that reading x its ratio.
 *
 *   ref   SLOOP's reference (tests/hostsim.c): DIGITAL + PHASE + VOICE, 3 + 3 + 2 notes, drums on 16ths
 *   show  three tracks on the heaviest preset each, 8 + 8 + 8 notes asked (the budget keeps 8 voices), every
 *         arpeggiator on, sends, the heaviest INSERT, SLICER and TEXTURE, DUST and DUCK, the drums; playing
 *   lnp   show with LIVEnPERF's audio-side state set (a scene's hushed track, the pedal's MUTE ramp off again):
 *         the layer's own cost in the render
 *   scene show, all three tracks' sounds switched each bar (as lnp_scene_apply): the slowest half buffer (the
 *         audio interrupt's deadline, 5.8 ms)  against the show's mean half
 *
 * Checks: voices within the budget; show / ref, lnp / show and the scene spike under bounds with a margin over
 * today's figures (printed), so a regression fails here before it is heard on stage. */
#include "editor_host.c"
#include <sys/wait.h>

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("lnp_load: FAIL " __VA_ARGS__); printf("\n"); fails++; } } while (0)

typedef struct { uint8_t e[NPART], p[NPART], n[NPART]; uint8_t show, lnp, scene; int8_t ins, slcr, tx; } load_case_t;
typedef struct { double mean, spike, maxhalf; uint32_t voices; } load_res_t;
#define LOAD_NBLK (8u * FS / CTL)
static uint32_t blk_ns[LOAD_NBLK], blk_min[LOAD_NBLK];   /* each block's time (a child's), the least over runs */

static void put_sound(track_t *t, uint32_t e, uint32_t p)
{
    set_engine_of(t, e);
    apply_preset_to(t, p);
    t->engine = t->eng_req;
}

/* ns per sample (the fastest of 4 stretches of 2 s, after 2 s to settle) and the slowest block over the mean */
static load_res_t load_run(const load_case_t *c)
{
    int fd[2];
    pid_t pid;
    load_res_t r = {-1, 0, 0, 0};
    if (pipe(fd))
        return r;
    fflush(stdout);
    if (!(pid = fork())) {
        static const uint8_t NOTES[8] = {48, 52, 55, 59, 60, 64, 67, 71};
        const uint64_t settle = 2u * FS / CTL, nblk = LOAD_NBLK, seg = nblk / 4u, bar = 2u * FS / CTL;
        uint64_t ns = 0, best = ~0ull, k, worst = 0, sum = 0;
        uint32_t p, i;
        int32_t o[2 * CTL];
        harness_init();
        song.g[G_BPM] = 120;
        for (p = 0; p < NPART; p++) {
            track_t *t = &trk[p];
            put_sound(t, c->e[p], c->p[p]);
            t->p[P_VOICE] = V_POLY;
            t->p[P_SUS] = 127;                                   /* held notes keep sounding */
            t->p[P_AMODE] = c->show ? 1 : 0;                     /* (UP: the arpeggiator re-strikes all the time) */
            if (c->show) {
                t->p[P_DIST] = 40, t->p[P_CHOR] = 90, t->p[P_DLY] = 90, t->p[P_REV] = 90;
                t->p[P_ITYPE] = c->ins, t->p[P_SLCR] = c->slcr;
            }
        }
        if (c->show) {
            song.g[G_TXSRC] = c->tx;
            song.g[G_TXLVL] = 100;
            song.g[G_DUST] = 60, song.g[G_DUCK] = 60;
            TDRUM->p[P_ITYPE] = c->ins, TDRUM->p[P_SLCR] = c->slcr;
        }
        for (k = 0; k < FS / 4u / CTL; k++)
            mix_block(o, CTL);                                   /* (the sound's fade in done: notes start now) */
        for (p = 0; p < NPART; p++)
            for (i = 0; i < c->n[p]; i++)
                trk_note_on(&trk[p], NOTES[i] + 12u * p, 100);
        if (c->show)
            transport_req = 1;
        if (c->lnp) {
            lnp_hush = 0;                                       /* (the paths taken, not their sound) */
            lnp_mute = 1;
        }
        for (k = 0; k < settle + nblk; k++) {
            uint64_t t0, d;
            if ((k * CTL) % (FS / 8u) < CTL)                       /* 16ths at 120 BPM */
                drum_on((k * CTL) % (FS / 2u) < CTL ? 36u : ((k * CTL) / (FS / 8u)) % 4u == 2u ? 38u : 42u, 100u);
            if (c->lnp && k == settle / 2u)
                lnp_mute = 0;                                    /* (MUTE let go: the ramp back up) */
            if (c->scene && k >= settle && (k - settle) % bar == 0u)
                for (p = 0; p < NPART; p++) {                    /* a scene: every track's sound changed at once */
                    uint32_t e = (c->e[p] + 1u + (uint32_t)((k - settle) / bar) % 2u) % NENGINES;
                    set_engine_of(&trk[p], e);                   /* (as lnp_sound_to: the render switches it) */
                }
            t0 = now_ns();
            mix_block(o, CTL);
            d = now_ns() - t0;
            if (k >= settle) {
                blk_ns[k - settle] = (uint32_t)d;
                ns += d;
                sum += d;
                if (d > worst)
                    worst = d;
                if ((k - settle) % seg == seg - 1u) {
                    best = ns < best ? ns : best;
                    ns = 0;
                }
            }
            if (busy_now() > r.voices)
                r.voices = busy_now();
        }
        r.mean = (double)best / (double)(seg * CTL);
        r.spike = (double)worst / ((double)sum / (double)nblk);
        if (write(fd[1], &r, sizeof r) != sizeof r)
            _exit(1);
        {
            const uint8_t *q = (const uint8_t *)blk_ns;
            size_t n = sizeof blk_ns;
            while (n) {
                ssize_t w = write(fd[1], q, n);
                if (w <= 0)
                    _exit(1);
                q += w, n -= (size_t)w;
            }
        }
        _exit(0);
    }
    close(fd[1]);
    if (read(fd[0], &r, sizeof r) != sizeof r)
        r.mean = -1;
    {
        uint8_t *q = (uint8_t *)blk_ns;
        size_t n = sizeof blk_ns;
        while (n) {
            ssize_t g = read(fd[0], q, n);
            if (g <= 0) {
                r.mean = -1;
                break;
            }
            q += g, n -= (size_t)g;
        }
    }
    close(fd[0]);
    waitpid(pid, 0, 0);
    return r;
}

/* the fastest of n runs (noise only adds). The slowest half buffer: each block's least time over the runs (the same work
 * every run: a block slow in one run only was the host), its largest against their mean */
static load_res_t load_best(const load_case_t *c, uint32_t n)
{
    load_res_t b = load_run(c), r;
    uint32_t i, mx = 0;
    double sum = 0;
    memcpy(blk_min, blk_ns, sizeof blk_min);
    while (--n) {
        r = load_run(c);
        if (r.mean > 0 && r.mean < b.mean)
            b.mean = r.mean;
        if (r.voices > b.voices)
            b.voices = r.voices;
        for (i = 0; i < LOAD_NBLK; i++)
            if (blk_ns[i] < blk_min[i])
                blk_min[i] = blk_ns[i];
    }
    for (i = 0; i < LOAD_NBLK; i += HALF_FRAMES / CTL) {     /* by halves: the deadline is a half (5.8 ms) */
        uint32_t j, h = 0;
        for (j = 0; j < HALF_FRAMES / CTL && i + j < LOAD_NBLK; j++)   /* (LOAD_NBLK not a whole number of halves: */
            h += blk_min[i + j];                         /* the last one short, Auditor C1) */
        sum += h;
        if (h > mx)
            mx = h;
    }
    b.spike = mx / (sum / (LOAD_NBLK / (HALF_FRAMES / CTL)));
    b.maxhalf = mx;
    return b;
}

int main(int argc, char **argv)
{
    load_case_t c;
    load_res_t ref, show, lnp, scene, one;
    uint32_t e, p, heavy_e[NPART] = {0}, heavy_p[NPART] = {0};
    double heavy[NPART] = {0}, x, eng_cost[NENGINES] = {0};
    uint32_t eng_pre[NENGINES] = {0};
    int32_t v, bv;
    const int quick = argc > 1 && argv[1][0] == 'q';
    /* the heaviest preset of each engine alone, 8 notes (one run each); the three heaviest engines */
    for (e = 0; e < NENGINES; e++)
        for (p = 0; p < ENGINES[e]->npresets; p += quick ? 4u : 1u) {
            memset(&c, 0, sizeof c);
            c.e[0] = (uint8_t)e, c.p[0] = (uint8_t)p, c.n[0] = 8;
            one = load_run(&c);
            if (one.mean > eng_cost[e])
                eng_cost[e] = one.mean, eng_pre[e] = p;
        }
    for (p = 0; p < NPART; p++) {
        uint32_t m = 0;
        for (e = 1; e < NENGINES; e++)
            if (eng_cost[e] > eng_cost[m])
                m = e;
        heavy[p] = eng_cost[m], heavy_e[p] = m, heavy_p[p] = eng_pre[m];
        eng_cost[m] = -1;
    }
    printf("lnp_load: heaviest presets:");
    for (p = 0; p < NPART; p++)
        printf(" %s %s %.1f ns%s", ENGINES[heavy_e[p]]->name, ENGINES[heavy_e[p]]->presets[heavy_p[p]].name, heavy[p],
               p + 1u < NPART ? "," : "\n");

    memset(&c, 0, sizeof c);                                     /* SLOOP's reference */
    c.e[0] = 1, c.e[1] = 2, c.e[2] = 5, c.n[0] = 3, c.n[1] = 3, c.n[2] = 2;
    ref = load_best(&c, 3);

    memset(&c, 0, sizeof c);                                     /* the show: the heaviest of each effect, greedily */
    for (p = 0; p < NPART; p++)
        c.e[p] = (uint8_t)heavy_e[p], c.p[p] = (uint8_t)heavy_p[p], c.n[p] = 8;
    c.show = 1;
    for (bv = 0, x = 0, v = 0; v < (int32_t)(sizeof N_ITYPE / sizeof *N_ITYPE); v++) {
        c.ins = (int8_t)v;
        one = load_run(&c);
        if (one.mean > x)
            x = one.mean, bv = v;
    }
    c.ins = (int8_t)bv;
    for (bv = 0, x = 0, v = 0; v < (int32_t)(sizeof N_SLCR / sizeof *N_SLCR); v++) {
        c.slcr = (int8_t)v;
        one = load_run(&c);
        if (one.mean > x)
            x = one.mean, bv = v;
    }
    c.slcr = (int8_t)bv;
    for (bv = 0, x = 0, v = 0; v < 7; v++) {                       /* (the built-in beds: USR1..4 need user samples) */
        c.tx = (int8_t)v;
        one = load_run(&c);
        if (one.mean > x)
            x = one.mean, bv = v;
    }
    c.tx = (int8_t)bv;
    show = load_best(&c, 5);
    c.lnp = 1;
    lnp = load_best(&c, 5);
    c.lnp = 0;
    one = load_best(&c, 5);                                      /* (the show again: the host's drift, either way) */
    if (one.mean < show.mean)
        show.mean = one.mean;
    c.scene = 1;
    scene = load_best(&c, 5);

    printf("lnp_load: reference (SLOOP: DIGITAL + PHASE + VOICE, 3 + 3 + 2 notes, drums): %.1f ns/sample, %u voices\n",
           ref.mean, ref.voices);
    printf("lnp_load: show (3 x 8 notes asked, arps, sends, INSERT %s, SLICER %s, TEXTURE %s, drums): %.1f ns/sample = "
           "%.2f x the reference, %u voices\n", N_ITYPE[c.ins], N_SLCR[c.slcr], N_TXSRC[c.tx], show.mean,
           show.mean / ref.mean, show.voices);
    printf("lnp_load: LIVEnPERF's audio-side state on: %.2f x the show\n", lnp.mean / show.mean);
    x = scene.maxhalf / (show.mean * HALF_FRAMES);
    printf("lnp_load: the slowest half buffer: %.2f x the show's mean with a scene change each bar (3 sounds switched), "
           "%.2f x without\n", x, show.maxhalf / (show.mean * HALF_FRAMES));
    printf("lnp_load: on the FM-1, CPU %% of the show = (INFO's CPU %% with the reference) x %.2f; its slowest half at a "
           "scene change x %.2f more\n", show.mean / ref.mean, x);

    CHECK(ref.voices <= NVOICE && show.voices <= NVOICE && scene.voices <= NVOICE, "voices over the budget (%u %u %u)",
          ref.voices, show.voices, scene.voices);
    /* bounds: today's figures plus a margin (the host's timing wanders, the reference most: some 25 %): a large regression, not noise */
    CHECK(show.mean / ref.mean < 3.5, "the show costs %.2f x the reference (bound 3.5)", show.mean / ref.mean);
    CHECK(lnp.mean / show.mean < 1.15, "LIVEnPERF's state costs %.2f x the show (bound 1.15)", lnp.mean / show.mean);
    CHECK(x < 1.6, "a scene change's half buffer %.2f x the show's mean (bound 1.6)", x);
    printf("lnp_load: %s\n", fails ? "FAILED" : "ok");
    return fails != 0;
}
