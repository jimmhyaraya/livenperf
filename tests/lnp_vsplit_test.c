/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.7: a part's voices on both cores (voice.c cv_go, fx.c cv_plan): the same output, bit for bit, whatever the
 * share. Every engine of CV_ENGINES with each of its presets: an eight-note chord struck, three notes let go and struck
 * again (voices released, stolen and reused), the filter, the wheel and the sends moved, another preset under the
 * sounding notes, the drums and the reverb and the delay beside; with no voice lent, then with 1, 3, 7 and the plan's
 * own share. In every mode of the host double of core 1 (tests/cpu1_host.c: CORES, CHAOS, CPU1_TIMEOUT_AT), and under
 * ThreadSanitizer. Says how many blocks lent a voice: an engine with chords none of whose blocks did is a failure
 * (ACID is monophonic: it never does).
 *   lnp_vsplit_test [QUICK] [engine]      QUICK: two presets an engine, the shares 0, 3 and -1 */
#define SPLIT_LIB 1
#include "mix_split_test.c"

#define VS_BLOCKS 700u
static uint64_t vs_hash;
static uint32_t vs_lent, vs_most;                       /* blocks that lent; the most voices at once */

static void vs_render(uint32_t e, uint32_t pr, int32_t share, uint32_t part)
{
    static const uint8_t NOTE[8] = {36, 43, 48, 52, 55, 60, 64, 67};
    uint32_t b, i, k;
    track_t *t = &trk[part];
    cpu1_host_mode();
    cpu1_units = -1;
    cv_set = share;
    host_tracks_init();
    song.g[G_BPM] = 140;
    song.g[G_DRLVL] = 90;
    song.g[G_DRREV] = 40;
    drums_pattern();
    host_preset(t, e, pr);
    t->p[P_REV] = 70, t->p[P_DLY] = 50;
    transport_req = 1;
    vs_hash = 0xcbf29ce484222325ull;
    for (b = 0; b < VS_BLOCKS; b++) {
        int32_t o[2 * CTL];
        if (b == 4u)
            for (k = 0; k < 8u; k++)
                trk_note_on(t, NOTE[k], 70u + 7u * k);
        if (b == 150u)
            for (k = 0; k < 3u; k++)
                trk_note_off(t, NOTE[2u * k + 1u]);
        if (b == 190u)
            for (k = 0; k < 5u; k++)
                trk_note_on(t, 40u + 5u * k, 100);
        if (b > 200u && b < 260u)
            t->p[P_ED_FLT] = (int16_t)(b - 230u), t->p[P_LD_PIT] = (int16_t)((b - 200u) / 3u);
        if (b == 280u)
            t->bend = 4000;
        if (b == 300u && ENGINES[e]->edit[0].names)     /* its first switch under the notes (PHYS: MODEL, which draws) */
            t->p[P_E0] = (int16_t)(t->p[P_E0] + 1 > ENGINES[e]->edit[0].max ? ENGINES[e]->edit[0].min : t->p[P_E0] + 1);
        if (b == 350u) {                                /* another preset under the notes (ui.c apply_preset_to) */
            sound_change(t);
            panic_req |= (uint8_t)(1u << part);
            host_preset_req(t, e, (pr + 1u) % ENGINES[e]->npresets);
        }
        if (b == 420u)
            for (k = 0; k < 6u; k++)
                trk_note_on(t, NOTE[k] + 2u, 110);
        if (b == 600u)
            for (k = 0; k < 128u; k++)
                trk_note_off(t, k);
        mix_block(o, CTL);
        for (i = k = 0; i < NVOICE; i++)
            k += t->v[i].active != 0;
        vs_most = k > vs_most ? k : vs_most;
        vs_lent += cv.st == CV_RUN && cv.b > cv.a;
        for (i = 0; i < 2u * CTL; i++)
            for (k = 0; k < 4u; k++)
                vs_hash = (vs_hash ^ (((uint32_t)o[i] >> (8u * k)) & 0xFFu)) * 0x100000001B3ull;
    }
}

typedef struct { uint64_t h; uint32_t lent, most; } vs_t;
static int vs_child(uint32_t e, uint32_t pr, int32_t share, uint32_t part, vs_t *r)
{
    int p[2], st = 0;
    pid_t pid;
    ssize_t n;
    if (pipe(p))
        return -1;
    fflush(stdout);
    if (!(pid = fork())) {
        vs_render(e, pr, share, part);
        r->h = vs_hash, r->lent = vs_lent, r->most = vs_most;
        _exit(write(p[1], r, sizeof *r) != (ssize_t)sizeof *r);
    }
    close(p[1]);
    n = read(p[0], r, sizeof *r);
    close(p[0]);
    waitpid(pid, &st, 0);
    return n == (ssize_t)sizeof *r && WIFEXITED(st) && !WEXITSTATUS(st) ? 0 : -1;
}

int main(int argc, char **argv)
{
    static const int32_t FULL[] = {1, 3, 7, -1}, QUICK[] = {3, -1};
    int quick = argc > 1 && !strcmp(argv[1], "QUICK"), only = argc > 1 + quick ? atoi(argv[1 + quick]) : -1;
    const int32_t *sh = quick ? QUICK : FULL;
    uint32_t ns = quick ? 2u : 4u, e, pr, s, fails = 0, engines = 0, renders = 0;
    for (e = 0; e < NENGINES; e++) {
        uint32_t bad = 0, lent = 0, most = 0, done = 0, np = ENGINES[e]->npresets;
        if (!(CV_ENGINES >> e & 1u) || !np || eng_live(e) != e || ENGINES[e] == &ENG_RETIRED || (only >= 0 && e != (uint32_t)only))
            continue;
        for (pr = 0; pr < np; pr += quick ? (np + 1u) / 2u : 1u) {
            vs_t ref, r;
            uint32_t part = pr % NPART;                 /* (each part in turn: the last one is core 1's own otherwise) */
            if (vs_child(e, pr, 0, part, &ref)) {
                bad++;
                continue;
            }
            for (s = 0; s < ns; s++, done++) {
                if (vs_child(e, pr, sh[s], part, &r) || r.h != ref.h) {
                    if (bad++ < 3u)
                        printf("vsplit: %s preset %u, share %d: not the unshared render\n", ENGINES[e]->name, pr, sh[s]);
                    continue;
                }
                lent += r.lent;
                most = r.most > most ? r.most : most;
            }
        }
        engines++, renders += done;
        printf("vsplit: engine %2u %-9s %3u renders, %6u blocks lent, %u differ%s\n", e, ENGINES[e]->name, done, lent, bad,
               bad || (!lent && most > 2u) ? "  FAIL" : "");
        fails += bad || (!lent && most > 2u);
    }
    printf("voices on both cores: %u engines, %u renders, CORES=%d: %s\n", engines, renders, cpu1_host_mode(), fails ? "FAIL" : "PASS");
    return fails != 0;
}
