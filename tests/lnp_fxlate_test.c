/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.7: what comes after the mix (the buses, DUST, the PUNCH-IN, the master) on the second core, a block late
 * (fx.c LNP_FXLATE). Built twice, LNP_FXLATE=0 and 1; each build writes the output of every block of the scenes of
 * tests/mix_split_test.c and of a chord under each PUNCH in turn, then one compares the two files: every block with 1 is
 * the block before's with 0, bit for bit (REV and ECHO THROW, FREEZE, the BPM, the effects' values, DUST, FILTER, MASTER
 * and MUTE moved while it sounds): only the time moves. CORES=2: with the job on a thread
 *   build/host/lnp_fxlate0 FILE0; build/host/lnp_fxlate1 FILE1; build/host/lnp_fxlate1 CMP FILE0 FILE1 */
#define SPLIT_LIB
#include "mix_split_test.c"

#define NS2 (NSCENE + 1u)                                /* (the last: a chord, reverb full, every PUNCH) */
typedef struct { int32_t o[2 * CTL]; int32_t frz; } rec_t;

static void turn(uint32_t b)                             /* the effects' values turned while they sound */
{
    if (b == 300u) song.g[G_DFDBK] = 110;
    if (b == 400u) song.g[G_RSIZE] = 120, song.g[G_RDAMP] = 5;
    if (b == 500u) song.g[G_CDEPTH] = 120, song.g[G_CRATE] = 90;
    if (b == 600u) song.g[G_BPM] = 97;
    if (b == 700u) song.g[G_DMIX] = 30, song.g[G_DCOLOR] = 10;
    if (b == 800u) song.g[G_DTIME] = (int16_t)(song.g[G_DTIME] ? 0 : 3);
    if (b == 900u) song.g[G_RSIZE] = 20;
    if (b == 350u || b == 950u) song.g[G_DUST] = (int16_t)(b == 350u ? 60 : 0);
    if (b == 450u || b == 850u) song.g[G_FILT] = (int16_t)(b == 450u ? -30 : 0);
    if (b == 550u || b == 650u) lnp_mute = b == 550u;
    if (b == 750u) song.master_q12 = song.master_q12 / 2u;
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
            turn(b);
            punch.req = (int8_t)(b % 40u < 28u ? (b / 40u + 1u) % (PX_FADE + 1u) : -1);
            if (b % 200u == 0)
                trk_note_on(&trk[0], 60, 110);
        }
        mix_block(r.o, CTL);
        r.frz = rev_frz;
        fwrite(&r, sizeof r, 1, f);
    }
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
                bad += memcmp(a[b - 1u].o, c[b].o, sizeof a[0].o) != 0;
                loud += a[b].o[11] != 0;
                frz += a[b].frz != 0;
            }
            printf("fxlate: %-9s %u of %u blocks not the block before's (%u with sound, %u frozen)%s\n",
                   s < NSCENE ? SCENE_NAME[s] : "punch", bad, BLOCKS - 1u, loud, frz, bad || !loud ? "  FAIL" : "");
            fails += bad || !loud;
        }
    }
    printf("what comes after the mix a block late: %s\n", fails ? "FAIL" : "PASS");
    return fails != 0;
}
