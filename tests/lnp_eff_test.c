/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF, what is silent is not computed (the buses' effects at rest, the engines' controls at zero): the sound must
 * stay the same bit for bit. Long random scenes, each in its own child from power-on, their output hashed and compared
 * with the hashes the code gave before any of it was skipped (tests/lnp_eff_golden.txt, made from the 2.6.1, 240d9946).
 *   build/host/lnp_eff_test tests/lnp_eff_golden.txt            compare (JOBS=n at once)
 *   GOLDEN_UPDATE=1 ...                                          write it: only from code whose sound is approved
 *   build/host/lnp_eff_test bench E P N D S                      a second of a scene for callgrind (valgrind --tool=callgrind --collect-atstart=no
 *                                                               '--toggle-collect=eff_counted*')
 * The scenes lean on zeros: each value is at 0 more often than not, sends are taken to 0 and back while their tails ring,
 * and the notes stop for seconds, so an effect or a layer comes to rest and is woken in every way (a send, a THROW, FREEZE,
 * DRUM's sends, a preset, a turn of SIZE / DAMP / REPEAT / TIME / DEPTH while at rest). */
#define main hostsim_main
#include "hostsim.c"
#undef main
#include <sys/mman.h>

static uint32_t sd;
static uint32_t rn(uint32_t n) { sd = sd * 1664525u + 1013904223u; return (uint32_t)(((uint64_t)(sd ^ sd >> 15) * n) >> 32); }
static int32_t rrange(int32_t a, int32_t b) { return a + (int32_t)rn((uint32_t)(b - a + 1)); }
static int32_t rval(const param_desc_t *d, uint32_t pz)      /* a value of d: 0 (or its default) pz % of the time, its ends often */
{
    uint32_t k = rn(100);
    if (k < pz)
        return clamp(0, d->min, d->max);
    if (k < pz + 6u)
        return d->max;
    if (k < pz + 10u)
        return d->min;
    return rrange(d->min, d->max);
}
static int eng_ok(uint32_t e) { return e < NENGINES && !ENG_LACK(e) && !ENG_HIDDEN(e) && ENGINES[e]->npresets; }
static uint32_t reng(void) { uint32_t e; do e = rn(NENGINES); while (!eng_ok(e)); return e; }

static void eng_values(track_t *t, uint32_t e, uint32_t part, uint32_t pz)   /* about 1 in part of the engine's own values */
{
    uint32_t i;
    for (i = 0; i < 8u; i++)
        if (!rn(part) && ENGINES[e]->edit[i].label)
            t->p[P_E0 + i] = (int16_t)rval(&ENGINES[e]->edit[i], pz);
    for (i = 0; i < ENGINES[e]->xn; i++)
        if (!rn(part) && ENGINES[e]->xedit[i].label)
            t->p[P_X0 + i] = (int16_t)rval(&ENGINES[e]->xedit[i], pz);
}
static void com_value(track_t *t, uint32_t pz)
{
    static const uint8_t ID[] = {P_LEVEL, P_ATK, P_DEC, P_SUS, P_REL, P_ED_FLT, P_ED_PIT, P_ED_SHP, P_LRATE, P_LWAVE, P_LFADE, P_LD_PIT,
                                 P_LD_FLT, P_LD_SHP, P_LD_AMP, P_DIST, P_CHOR, P_DLY, P_REV, P_CHOR, P_DLY, P_REV, P_VOICE, P_GLIDE, P_PAN, P_MUTE,
                                 P_DETUNE, P_SLCR, P_SLDEPTH, P_TFLT, P_ITYPE, P_IA, P_IB, P_IC, P_IMIX, P_FTYPE, P_LPOL};
    uint32_t id = ID[rn(sizeof ID)];
    t->p[id] = (int16_t)(id == P_LEVEL ? rrange(0, 127) : rval(&TP[id], pz));
}
static void glob_value(uint32_t pz)
{
    static const uint8_t ID[] = {G_DTIME, G_DFDBK, G_DCOLOR, G_DMIX, G_RSIZE, G_RDAMP, G_CRATE, G_CDEPTH, G_BPM, G_DRREV, G_DRDLY, G_DUST, G_FILT, G_DUCK};
    uint32_t id = ID[rn(sizeof ID)];
    song.g[id] = (int16_t)rval(&GP[id], id == G_BPM ? 0u : pz);
}
static uint64_t hash = 0xCBF29CE484222325ull;
static void blk(void)
{
    static int32_t o[2 * CTL];
    uint32_t i;
    mix_block(o, CTL);
    for (i = 0; i < 2u * CTL; i++)
        hash = (hash ^ (uint32_t)o[i]) * 0x100000001B3ull;
}
static void sends0(void)
{
    uint32_t p;
    for (p = 0; p < NTRK; p++)
        trk[p].p[P_CHOR] = trk[p].p[P_DLY] = trk[p].p[P_REV] = 0;
    song.g[G_DRREV] = song.g[G_DRDLY] = 0;
}
static uint8_t on[NPART][8];
static void all_off(void)
{
    uint32_t p, k;
    for (p = 0; p < NPART; p++)
        for (k = 0; k < 8u; k++)
            if (on[p][k])
                trk_note_off(&trk[p], on[p][k]), on[p][k] = 0;
}
static void act(uint32_t pz)
{
    uint32_t p = rn(NPART), k = rn(8);
    track_t *t = &trk[p];
    switch (rn(20)) {
    case 0: case 1: case 2: case 3: case 4: case 5:
        if (on[p][k])
            trk_note_off(t, on[p][k]);
        on[p][k] = (uint8_t)rrange(28, 96);
        trk_note_on(t, on[p][k], (uint32_t)rrange(1, 127));
        break;
    case 6: case 7: case 8:
        if (on[p][k])
            trk_note_off(t, on[p][k]), on[p][k] = 0;
        break;
    case 9: case 10: eng_values(t, t->eng_req, 6, pz); break;
    case 11: case 12: com_value(t, pz); break;
    case 13: glob_value(30); break;
    case 14: { uint32_t vel = (uint32_t)rrange(20, 127); drum_on(36u + rn(12), vel); break; }   /* (rn in one order for every compiler) */
    case 15: sends0(); break;
    case 16: thr_req = (uint8_t)(rn(3) ? 0u : rn(4)); break;
    case 17: punch.req = rn(4) ? -1 : (int8_t)rn(PUNCH_NFX); break;
    case 18: { uint32_t e = reng(); host_preset_req(t, e, rn(ENGINES[e]->npresets)); break; }
    default: t->bend = (int16_t)(rn(2) ? 0 : rrange(-8192, 8191)); break;
    }
}
/* a random scene: secs long; every now and then the notes stop and nothing is sent for up to 4 s */
static void scene(uint32_t seed)
{
    uint32_t p, b, next = 0, quiet = 0, pz = 25u + seed % 4u * 15u, end = 7u * FS / CTL;
    sd = seed * 2654435761u + 12345u;
    host_tracks_init();
    for (p = 0; p < NPART; p++) {
        uint32_t e = seed < 4u * NENGINES && !p && eng_ok(seed % NENGINES) ? seed % NENGINES : reng(), pr = rn(ENGINES[e]->npresets);   /* (each engine alone first) */
        host_preset(&trk[p], e, pr);
        host_example_preset(p, e, pr, 1);
        trk[p].p[P_AMODE] = 0;
        eng_values(&trk[p], e, 3, pz);
        for (b = rn(5); b; b--)
            com_value(&trk[p], pz);
    }
    if (seed & 1u)
        sends0();
    for (b = 0; b < end; b++) {
        if (!quiet && b == next) {
            act(pz);
            next = b + 1u + (rn(3) ? rn(60) : 0u);
            if (!rn(70)) {
                all_off();
                quiet = 200u + rn(5000);
                if (rn(3))
                    punch.req = -1, thr_req = 0;
            }
        } else if (quiet) {
            if (!rn(900))
                glob_value(30);                          /* (turned while at rest) */
            if (!--quiet)
                next = b + 1u;
        }
        blk();
    }
}
/* a sound with its sends up, silence until the buses are at rest, then one thing at a time turned with nothing playing and
 * the rest again: the buses woken by a value or FREEZE alone; in between a note now and then, dry or not */
static void rest_scene(uint32_t seed)
{
    static const uint8_t G[] = {G_RSIZE, G_RDAMP, G_DFDBK, G_DMIX, G_DCOLOR, G_DTIME, G_CDEPTH, G_CRATE};
    uint32_t e, b, k;
    sd = seed * 2654435761u + 999u;
    host_tracks_init();
    e = reng();
    host_preset(&trk[0], e, rn(ENGINES[e]->npresets));
    trk[0].p[P_AMODE] = 0, trk[0].p[P_SUS] = 0, trk[0].p[P_DEC] = 40, trk[0].p[P_REL] = 30;
    song.g[G_RSIZE] = (int16_t)rn(100), song.g[G_DFDBK] = (int16_t)rn(70), song.g[G_DTIME] = (int16_t)rn(4);
    for (k = 0; k < 9u; k++) {
        uint32_t w = rn(12), id = G[rn(sizeof G)];
        int16_t was = song.g[id];
        if (!k || w < 3u) {
            for (b = 0; b < 3u; b++)
                trk[0].p[P_CHOR + b] = (int16_t)(k && rn(2) ? 0 : 40 + rn(88));
            trk_note_on(&trk[0], 60, 110);
        } else if (w < 5u) {
            punch.req = PX_FREEZE;
        } else {
            song.g[id] = (int16_t)rrange(GP[id].min, GP[id].max);
        }
        for (b = 200u + rn(1500); b; b--)
            blk();
        trk_note_off(&trk[0], 60);
        punch.req = -1;
        if (rn(2))
            song.g[id] = was;
        if (song.g[G_DFDBK] > 80)
            song.g[G_DFDBK] = 40;
        for (b = (k ? 500u : 5000u) + rn(4000); b; b--)
            blk();
    }
}
/* ---- the scenes counted under callgrind: parts of {engine, preset, notes}, the sends, the drums */

#pragma GCC push_options
#pragma GCC optimize("no-inline")
static void eff_counted(uint32_t nb, uint32_t dr)
{
    uint32_t k;
    static int32_t o[2 * CTL];
    for (k = 0; k < nb; k++) {
        if (dr && (k * CTL) % (FS / 8u) < CTL)
            drum_on((k * CTL) % (FS / 2u) < CTL ? 36u : ((k * CTL) / (FS / 8u)) % 4u == 2u ? 38u : 42u, 100u);
        mix_block(o, CTL);
    }
}
#pragma GCC pop_options
/* bench ENGINE PRESET NOTES DRUMS SENDS(-1: the preset's) [ID=VALUE]... */
static int bench(int argc, char **argv)
{
    static const uint8_t NOTES[8] = {48, 52, 55, 59, 60, 64, 67, 71};
    uint32_t e = (uint32_t)atoi(argv[2]), nn = (uint32_t)atoi(argv[4]), i, nb = FS / CTL;
    int s = atoi(argv[6]);
    static int32_t o[2 * CTL];
    if (!eng_ok(e) || (uint32_t)atoi(argv[3]) >= ENGINES[e]->npresets)
        return 2;
    host_tracks_init();
    host_preset(&trk[0], e, (uint32_t)atoi(argv[3]));
    host_example_preset(0, e, (uint32_t)atoi(argv[3]), 1);
    trk[0].p[P_SUS] = 127, trk[0].p[P_VOICE] = V_POLY, trk[0].p[P_AMODE] = 0;
    if (s >= 0)
        for (i = 0; i < 3u; i++)
            trk[0].p[P_CHOR + i] = (int16_t)s;
    if (s >= 0)
        song.g[G_DRREV] = song.g[G_DRDLY] = (int16_t)s;
    for (i = 7; i < (uint32_t)argc; i++) {
        int id, v;
        if (sscanf(argv[i], "%d=%d", &id, &v) == 2)
            trk[0].p[id] = (int16_t)v;
    }
    for (i = 0; i < 2u * nb; i++)                       /* (what the power-on leaves in the buses, gone) */
        mix_block(o, CTL);
    for (i = 0; i < nn; i++)
        trk_note_on(&trk[0], NOTES[i], 100);
    for (i = 0; i < nb / 2u; i++)
        mix_block(o, CTL);
    eff_counted(nb, (uint32_t)atoi(argv[5]));
    printf("%s / %s, %u voices\n", ENGINES[e]->name, ENGINES[e]->presets[atoi(argv[3])].name, busy_now());
    return 0;
}

#define NSC 480u
#define RUN(i) ((i) % 6u == 5u && (i) > 4u * NENGINES ? rest_scene(i) : scene(i))
int main(int argc, char **argv)
{
    static uint64_t want[NSC];
    uint32_t i, bad = 0, jobs = getenv("JOBS") ? (uint32_t)atoi(getenv("JOBS")) : 8u, n = getenv("NSC") ? (uint32_t)atoi(getenv("NSC")) : NSC, run = 0;
    int upd = getenv("GOLDEN_UPDATE") != 0;
    uint64_t *got;
    FILE *f;
    if (argc >= 7 && !strcmp(argv[1], "bench"))
        return bench(argc, argv);
    if (argc >= 3 && !strcmp(argv[1], "one")) {
        RUN((uint32_t)atoi(argv[2]));
        printf("%016llx\n", (unsigned long long)hash);
        return 0;
    }
    n = n > 100000u ? 100000u : n;
    got = mmap(0, (n + 1u) * sizeof *got, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANON, -1, 0);
    for (i = 0; i < n || run; ) {
        if (i < n && run < jobs) {
            if (!fork()) {
                RUN(i);
                got[i] = hash;
                _exit(0);
            }
            i++, run++;
            continue;
        }
        wait(0);
        run--;
    }
    if (upd) {
        f = fopen(argv[1], "w");
        for (i = 0; f && i < n; i++)
            fprintf(f, "%u %016llx\n", i, (unsigned long long)got[i]);
        printf("lnp_eff: %u scenes written\n", n);
        return !f || fclose(f);
    }
    if (argc < 2 || !(f = fopen(argv[1], "r")))
        return printf("lnp_eff: no golden file\n"), 1;
    for (i = 0; i < n; i++) {
        unsigned k;
        unsigned long long h;
        if (fscanf(f, "%u %llx", &k, &h) != 2)
            break;
        if (!got[i] || got[i] != h)
            printf("lnp_eff: scene %u differs\n", i), bad++;
    }
    fclose(f);
    printf("lnp_eff: %u scenes, %u differ%s\n", i, bad, i < n ? " (the golden file is short)" : "");
    return bad || i < n;
}
