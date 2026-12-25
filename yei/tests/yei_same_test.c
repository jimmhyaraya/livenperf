/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition: one line a case, "synth case hash-of-the-sound's-values hash-of-the-output", to compare two trees sample by
 * sample (tests/yei_same.sh builds this file in both). A case is a factory preset loaded as the panel loads it, then by its
 * number: 0 as it is; 1 the marks an older version left in it (0, 1, 2, 3 or the value's default); 2 its values at random;
 * 3 both. In all: 3 to 8 notes with their releases, a repeated and a stolen one, velocity, the wheel, the bend, pressure,
 * the four voice modes, and in half of them values that move while the notes sound. Each in a process of its own.
 *   yei_same_test <synth 0..11> <first case> <cases>       DUMP=file: the case's samples (int32, left and right) */
#define UI_TEST_NO_MAIN 1
#define JR_HOST 1
#define YEI_STORE_RAM 1
#include "ui_test.c"
#include "yei_files.h"
#include <sys/wait.h>

/* VINTAGE is in one tree and not in the other (yei_same.sh says which): it stays 0 here, takes no draw of the case's
 * random and no place in the hash of the values, so the two trees play the same cases */
#ifdef SAME_VINT
#define SAME_N (P_COUNT - 1u)
#define SAME_ID(i) ((i) + ((i) >= P_VINT))
#else
#define SAME_N P_COUNT
#define SAME_ID(i) (i)
#endif

static uint32_t rs;
static uint32_t rnd(uint32_t n) { rs ^= rs << 13, rs ^= rs >> 17, rs ^= rs << 5; return (rs >> 7) % n; }
static uint64_t hash(uint64_t h, const void *a, size_t n)
{
    const uint8_t *b = a;
    while (n--)
        h = (h ^ *b++) * 0x100000001B3ull;
    return h;
}
static void midi(uint32_t st, uint32_t a, uint32_t b) { midi_in_q[mi_w++ % MQ] = (st >> 4) | st << 8 | a << 16 | b << 24; }
static void blk1(int32_t *o)
{
    static uint32_t nb, tot;
    mix_block(o, CTL);
    host_ticks += CTL * 1000000u / FS;
    tot += CTL;
    fm1_ms = 100000u + (uint32_t)((uint64_t)tot * 1000u / FS);
    if (nb++ % 20u == 0u)
        jr_glide_run();
}
/* one value of the sound: not the sequencers', the sends' types nor the mute's */
static int cast(track_t *t, uint32_t id)
{
    const param_desc_t *d = param_desc_of(t->eng_req, id);
    if ((id >= P_AMODE && id <= P_AORDER) || (id >= P_ROOT && id <= P_SGATE) || id == P_MUTE || id == P_ITYPE || id == P_CHRD ||
        !d || d->max <= d->min)
        return 0;
    switch (rnd(4)) {
    case 0: t->p[id] = d->max; break;
    case 1: t->p[id] = d->min; break;
    default: t->p[id] = (int16_t)(d->min + (int32_t)rnd((uint32_t)(d->max - d->min + 1)));
    }
    return 1;
}
static void one(uint32_t l, uint32_t c)
{
    static const uint8_t MARK[] = {P_FM2_ATK, P_FM4_DEC, P_FM3_LEVEL, P_ED_FX};
    static int32_t o[2 * CTL];
    uint32_t n = jr_list_len(l), idx, b, i, k, kind = n ? c / n % 4u : 0, nn, root, moves, held[8];
    track_t *t = TSEL;
    uint64_t hp = 0xCBF29CE484222325ull, hs = hp;
    FILE *f = getenv("DUMP") ? fopen(getenv("DUMP"), "wb") : 0;
    if (!n)                                             /* (7: J-BEAT, gone) */
        return;
    rs = (l * 1000003u + c) * 2654435761u | 1u;
    for (i = 0; i < 8u; i++)
        rnd(2);
    idx = jr_list_at(l, c % n);
    if (!jr_load_q(idx, 1))
        return;
    for (b = 0; b < 12u; b++)
        blk1(o);
    song.master_q12 = MASTER_FULL;
    if (kind & 1u) {
        static const int16_t V[] = {0, 1, 2, 3, 127};
        for (i = 0; i < NELEM(MARK); i++)
            if (rnd(2))
                t->p[MARK[i]] = V[rnd(5)];
    }
    if (kind & 2u)
        for (i = P_DEC; i < SAME_N; i++)
            if (rnd(SAME_ID(i) < P_E0 ? 4 : 2) == 0)
                cast(t, SAME_ID(i));
    if (kind && rnd(3) == 0)
        t->p[P_VOICE] = (int16_t)rnd(4);
    moves = kind && (c / n / 4u & 1u);
    for (i = 0; i < SAME_N; i++)
        hp = hash(hp, &t->p[SAME_ID(i)], sizeof t->p[0]);
    nn = 3u + rnd(6), root = 24u + rnd(60);
    for (b = 0; b < 330u; b++) {
        if (b % 12u == 0u && (k = b / 12u) < nn)
            midi(0x90, held[k] = l == 7u ? 36u + rnd(16) : k == 3u ? held[0] : (root + rnd(30)) & 127u, 1u + rnd(127));
        if (b >= 170u && b % 8u == 0u && (k = (b - 170u) / 8u) < nn)
            midi(0x80, held[k], 0);
        if (b == 210u || b == 222u)
            midi(0x90, (root + b) % 100u + 12u, 100);
        if (b == 280u)
            for (i = 0; i < 2u; i++)
                midi(0x80, (root + 210u + i * 12u) % 100u + 12u, 0);
        if (kind && b % 40u == 25u)
            switch (rnd(4)) {
            case 0: midi(0xB0, 1, rnd(128)); break;
            case 1: midi(0xE0, rnd(128), rnd(128)); break;
            case 2: midi(0xD0, rnd(128), 0); break;
            default: break;
            }
        if (moves && b % 23u == 11u)
            for (i = 0; i < 20u && !cast(t, SAME_ID(P_DEC + rnd(SAME_N - P_DEC))); i++) {}
        blk1(o);
        hs = hash(hash(hash(hash(hs, o, sizeof o), mix_l, sizeof *mix_l * CTL), mix_r, sizeof *mix_r * CTL), wet, sizeof *wet * CTL);
        if (f)
            for (i = 0; i < CTL; i++) {
                int32_t s[2] = {(int32_t)mix_l[i], (int32_t)mix_r[i]};
                fwrite(s, 4, 2, f);
            }
    }
    if (f)
        fclose(f);
    printf("%s %u kind %u preset %u values %016llx sound %016llx\n", JR_SYN_NAME[l], c, kind, idx, (unsigned long long)hp, (unsigned long long)hs);
}
int main(int argc, char **argv)
{
    uint32_t l = argc > 1 ? (uint32_t)atoi(argv[1]) : 0u, c = argc > 2 ? (uint32_t)atoi(argv[2]) : 0u, n = argc > 3 ? (uint32_t)atoi(argv[3]) : 1u;
    int st;
    ui_power_on();
    fm1_ms = 100000u;
    jr_boot();
    jr_force = 0, jr_patch = jr_write = 0, ui.home = 1;
    fm1_in.notes = fm1_in.buttons = 0;
    for (; n--; c++) {
        fflush(stdout);
        if (fork() == 0) {
            one(l, c);
            fflush(stdout);
            _exit(0);
        }
        wait(&st);
        if (st)
            printf("case %u: status %d\n", c, st);
    }
    return 0;
}
