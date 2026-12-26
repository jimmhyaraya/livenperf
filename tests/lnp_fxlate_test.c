/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.7: the buses on the second core, a block late (fx.c LNP_FXLATE). Built twice, LNP_FXLATE=0 and 1; each build
 * writes what the scenes of tests/mix_split_test.c give (the wet of every block, whether FREEZE held it, the mix's
 * output), then one compares the two files:
 *   1. every block's wet with LNP_FXLATE=1 is the block before's with 0, bit for bit, in every scene (REV and ECHO THROW,
 *      a FREEZE, the BPM, REPEAT, SIZE, DAMP and DEPTH moved while it sounds): only the time moves
 *   2. a FREEZE keyed and let go over a held chord has no step the chord alone or 0 has not (punch.c fpend)
 *   build/host/lnp_fxlate0 FILE0; build/host/lnp_fxlate1 FILE1; build/host/lnp_fxlate1 CMP FILE0 FILE1 */
#define SPLIT_LIB
#include "mix_split_test.c"

#define NS2 (NSCENE + 1u)                                /* (the last: a chord, reverb full, FREEZE twice) */
typedef struct { int32_t l[CTL], r[CTL], o[2 * CTL]; int32_t frz; } rec_t;

static void turn(uint32_t b)                             /* the effects' values turned while they sound */
{
    if (b == 300u) song.g[G_DFDBK] = 110;
    if (b == 400u) song.g[G_RSIZE] = 120, song.g[G_RDAMP] = 5;
    if (b == 500u) song.g[G_CDEPTH] = 120, song.g[G_CRATE] = 90;
    if (b == 600u) song.g[G_BPM] = 97;
    if (b == 700u) song.g[G_DMIX] = 30, song.g[G_DCOLOR] = 10;
    if (b == 800u) song.g[G_DTIME] = (int16_t)(song.g[G_DTIME] ? 0 : 3);
    if (b == 900u) song.g[G_RSIZE] = 20;
}
static void dump(uint32_t s, FILE *f)
{
    uint32_t b, k;
    cpu1_host_mode();
    cpu1_units = -1;
    scene_setup(s < NSCENE ? s : 3u);
    if (s == NSCENE) {
        for (k = 0; k < 16u; k++)
            put_step(TDRUM, k, 0, 0, ST_REST, 0);
        host_preset(&trk[0], 0, 4);
        trk[0].p[P_REV] = 127, trk[1].p[P_MUTE] = trk[2].p[P_MUTE] = 1;
        song.g[G_RSIZE] = 100;
    }
    for (b = 0; b < BLOCKS; b++) {
        static rec_t r;
        if (s < NSCENE) {
            scene_block(s, b);
            turn(b);
        } else {
            if (!b)
                trk_note_on(&trk[0], 48, 100), trk_note_on(&trk[0], 55, 100), trk_note_on(&trk[0], 64, 100);
            punch.req = (int8_t)((b >= 400u && b < 700u) || (b >= 760u && b < 1000u) ? PX_FREEZE : -1);
        }
        mix_block(r.o, CTL);
        memcpy(r.l, wet_l, sizeof r.l), memcpy(r.r, wet_r, sizeof r.r);
        r.frz = rev_frz;
        fwrite(&r, sizeof r, 1, f);
    }
}
static double step_max(const rec_t *r, uint32_t a, uint32_t b)   /* the largest second difference of the left output */
{
    double m = 0;
    uint32_t i;
    for (i = a * CTL + 2u; i < b * CTL; i++) {
#define O(j) ((double)r[(j) / CTL].o[2u * ((j) % CTL)])
        double d = fabs(O(i) - 2 * O(i - 1u) + O(i - 2u));
        if (d > m) m = d;
    }
    return m;
}
int main(int argc, char **argv)
{
    uint32_t s, b, fails = 0;
    if (argc == 2) {
        FILE *f = fopen(argv[1], "wb");
        if (!f) return 1;
        for (s = 0; s < NS2; s++) {                      /* (each scene in a fresh process, one after another) */
            int st = 1;
            pid_t p;
            fflush(f);
            if (!(p = fork())) { dump(s, f); fclose(f); _exit(0); }
            waitpid(p, &st, 0);
            if (st) return 1;
            fseek(f, 0, SEEK_END);
        }
        return fclose(f);
    }
    if (argc != 4) return 1;
    {
        FILE *f0 = fopen(argv[2], "rb"), *f1 = fopen(argv[3], "rb");
        static rec_t a[BLOCKS], c[BLOCKS];
        for (s = 0; s < NS2; s++) {
            uint32_t bad = 0, loud = 0, frz = 0;
            if (fread(a, sizeof a, 1, f0) != 1 || fread(c, sizeof c, 1, f1) != 1) { printf("a short file\n"); return 1; }
            for (b = 1; b < BLOCKS; b++) {
                bad += memcmp(a[b - 1u].l, c[b].l, sizeof a[0].l) || memcmp(a[b - 1u].r, c[b].r, sizeof a[0].r);
                loud += a[b].l[5] != 0;
                frz += a[b].frz != 0;
            }
            printf("fxlate: %-9s %u of %u blocks' wet not the block before's (%u with sound, %u frozen)%s\n",
                   s < NSCENE ? SCENE_NAME[s] : "freeze2", bad, BLOCKS - 1u, loud, frz, bad || (s >= 3u && !loud) ? "  FAIL" : "");
            fails += bad || (s >= 3u && !loud);
        }
        for (b = 0; b < 4u; b++) {                      /* (a wet a block late comes back in another phase: the level of a
                                                         * held chord is not the same, its smoothness is) */
            static const uint16_t AT[4] = {400, 700, 760, 1000};
            double s0 = step_max(a, AT[b], AT[b] + 40u), s1 = step_max(c, AT[b], AT[b] + 40u),
                   own = step_max(c, AT[b] - 100u, AT[b]);
            int bad = s1 > (s0 > own ? s0 : own) * 1.5;
            printf("fxlate: FREEZE at %u: largest step %.0f (%.0f before it, %.0f not late)%s\n", AT[b], s1, own, s0, bad ? "  FAIL" : "");
            fails += bad;
        }
    }
    printf("the buses a block late: %s\n", fails ? "FAIL" : "PASS");
    return fails != 0;
}
