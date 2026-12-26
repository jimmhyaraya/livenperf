/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF 2.6: J-OBX (shared/engines/je_obx.c, firmware/src/eng_obx.c):
 *  a. the same values give the same samples as the J Edition's engine (OBX_REF: tests/shared_obx_drv.h);
 *  b. every value over its range, and at random while it sounds: bounded; every preset at seven keys and a chord: heard;
 *     no click: a value moved under a held note, SYNC / SLOPE / the waves switched, a key again, a key let go at REL 0;
 *  c. the presets in range; ENV DEST's FLT is EDIT 1's ENV, SHP nothing; the pages; the pads' rows;
 *  d. a USER sound stored and loaded: the same values.
 *   gcc -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o out tests/shared_obx_test.c -lm */
#define RAMP_NO_MAIN
#include "lnp_ramp_test.c"
#define DRV_SWEEP(p, st) ((p)[P_X0] = (int16_t)(st))
#include "shared_obx_drv.h"
static const uint64_t OBX_REF[DRV_N] = {
    0xa3c764b069d348fbull, 0xdeff3cfbc2a91143ull, 0xee3a6839b937161bull, 0xeb0f99f84fd5c7fdull,
    0x274480f4e3671e9full, 0x941d68b65573460bull, 0x90110d4d750ef379ull, 0x2b5e56ab993e598full,
    0x34d157a4508da92dull, 0xde89aedd128e02b1ull, 0xb914dd1c75ab8757ull, 0x65659a7023b462c9ull,
    0x39a67b0b6c310affull, 0xb7fa4fab28cdf32full, 0xfa2071fe2fc48809ull, 0x8e829a44c2d9cd21ull,
    0xafa9f51cb424511dull, 0x7203eaeef71130a5ull, 0x0d49e5c9418e620dull, 0x7df38a7d5ceea6a1ull,
    0xec38dcee4651bd43ull, 0x3bb4c5fa0ff89b21ull, 0x23992c35ccddc455ull, 0x8c7899d616190f77ull,
    0xb550b7008be22ce7ull, 0xb8b920c1df37478full, 0x72235ba532076bd9ull, 0xa1609d82bc9574c7ull,
    0x0d89d9d1b73d85c9ull, 0x60d5c33e5e7f9fe5ull, 0x37475b8a24651bd1ull, 0x6ce054544fec7bc5ull,
    0x06f571f5d43a854bull, 0x4b59a017a33ca59full, 0x2dbcd4e68d6796a7ull, 0x78386d46a26837adull,
    0x3efea13f81daf7b5ull, 0x1231579e3ffe2735ull, 0xdf175bd537fb380bull, 0xbb81b94e3870496full,
    0xeb5b4ce61507d851ull, 0x32446c9c58945d21ull, 0x2833fb7fd68fb5d5ull, 0x33fa80c70a5ed1edull,
    0xcbc5c61faf3bf71bull, 0xe7484fe20050f945ull, 0x6f1d412a96603c65ull, 0x6bbe84d86f3154a9ull,
    0x82bb7b0c12b912b1ull, 0xc40dd81fc7916389ull, 0xc622a826209c0745ull, 0x8ef5be8ad1bc0471ull,
    0xab656da3c9ffee7bull, 0xd0dfe03f07a01667ull, 0x851cb76b2a72243bull, 0x02a8f0d8d1c11ad3ull,
    0x11be1d8230371253ull, 0xe5cb31b5e7ddd563ull, 0x9a48eee7950a8f13ull, 0x572221fe81b12827ull,
    0x05a37796baf8d061ull, 0xd653f01a2d07c2e7ull, 0xf9417a024474b0e9ull, 0xc944f1f2289a81a9ull,
};
static int32_t rmax(track_t *t, uint32_t n)                 /* n blocks of the part alone: its peak */
{
    int32_t o[CTL], pk = 0, a;
    uint32_t i;
    while (n--) {
        engine_block(t);
        track_render(t, o, CTL);
        for (i = 0; i < CTL; i++)
            a = o[i] < 0 ? -o[i] : o[i], pk = a > pk ? a : pk;
    }
    return pk;
}
static void obx_load(uint32_t pi)
{
    host_tracks_init();
    memset(trk[0].v, 0, sizeof trk[0].v);
    host_preset(&trk[0], ENGI_OBX, pi);
}
static const param_desc_t *vd(uint32_t k) { return k < 8u ? &ENG_OBX.edit[k] : &ENG_OBX.xedit[k - 8u]; }
static uint32_t vid(uint32_t k) { return k < 8u ? P_E0 + k : P_X0 + k - 8u; }
static uint32_t rel_pi;
static void rel_run(uint32_t ph, int32_t *v)                 /* REL 0, the key let go after ph blocks; or the key again */
{
    track_t *t = &trk[0];
    uint32_t b, again = ph >> 8;
    host_tracks_init();
    host_preset(t, ENGI_OBX, rel_pi);
    t->p[P_ATK] = 0, t->p[P_SUS] = 127, t->p[P_REL] = again ? 60 : 0;
    t->p[P_DIST] = t->p[P_CHOR] = t->p[P_DLY] = t->p[P_REV] = 0;
    t->p[P_LEVEL] = 90;
    trk_note_on(t, 45, 100);
    for (b = 0; b < 136u + (ph & 255u); b++)
        blk(0);
    for (b = 0; b < 14u; b++)
        blk(b);
    if (again)
        trk_note_on(t, 45, 100);
    else
        trk_note_off(t, 45);
    for (b = 14; b < NB; b++)
        blk(b);
    steps(cap[S_OUTL], 0, NB * CTL, &v[0], &v[1]);
    v[2] = 1;
}
int main(int argc, char **argv)
{
    static const uint8_t NOTE[7] = {24, 36, 48, 60, 72, 84, 96};
    static const uint8_t CH[8] = {48, 52, 55, 59, 60, 64, 67, 71};
    track_t *t = &trk[0];
    uint32_t i, k, r, bad = 0, n;
    int32_t pk, mx = 0, mn = 1 << 30;
    char m[160];
    verbose = argc > 1;
    host_tracks_init();
    for (i = 0; i < DRV_N; i++) {
        bad += obx_drv(i, &pk) != OBX_REF[i];
        mx = pk > mx ? pk : mx;
    }
    snprintf(m, sizeof m, "OBX: %u sounds, sample for sample the J Edition's (%u differ; peak %d)", DRV_N, bad, mx);
    check(!bad, m);

    for (bad = 0, i = 0; i < ENG_OBX.npresets; i++) {        /* the presets */
        obx_load(i);
        for (k = 0; k < 20u; k++)
            bad += t->p[vid(k)] < vd(k)->min || t->p[vid(k)] > vd(k)->max;
        bad += strlen(ENG_OBX.presets[i].name) > 10u;
        for (r = 0; r < 8u; r++) {
            obx_load(i);
            t->p[P_VOICE] = V_POLY, t->p[P_SUS] = 127, t->p[P_TRANS] = 0;
            for (k = 0; k < (r < 7u ? 1u : 8u); k++)
                trk_note_on(t, r < 7u ? NOTE[r] : CH[k], 127);
            pk = rmax(t, FS / CTL);
            if (r < 6u)
                mn = pk < mn ? pk : mn;
            if (pk > (r < 7u ? 8 : 32) * 32768)
                bad++, printf("  %s key %u: %d\n", ENG_OBX.presets[i].name, r, pk);
        }
    }
    snprintf(m, sizeof m, "OBX: %u presets in range, bounded, each key heard (the softest %d)", i, mn);
    check(!bad && mn > 200, m);

    for (bad = 0, mx = 0, k = 0; k < 20u; k++)               /* each value over its range, 8 keys held */
        for (r = 0; r < 2u; r++) {
            obx_load(ENG_OBX.npresets - 1u);
            t->p[P_X5] = (int16_t)r;
            for (i = 0; i < 8u; i++)
                trk_note_on(t, CH[i], 127);
            for (i = 0; i <= 32u; i++) {
                t->p[vid(k)] = (int16_t)(vd(k)->min + (vd(k)->max - vd(k)->min) * (int32_t)i / 32);
                pk = rmax(t, 40), mx = pk > mx ? pk : mx;
            }
        }
    for (drv_s = 77u, n = 0; n < 400u; n++) {                /* .. and at random, keys and all */
        if (!(n % 20u))
            obx_load((uint32_t)drv_r(0, ENG_OBX.npresets - 1));
        drv_vals(t->p, n % 3u != 0u);
        t->p[P_VOICE] = (int16_t)drv_r(0, 3), t->p[P_REL] = (int16_t)drv_r(0, 90), t->p[P_ATK] = (int16_t)drv_r(0, 60);
        k = (uint32_t)drv_r(12, 115);
        trk_note_on(t, k, (uint32_t)drv_r(1, 127));
        pk = rmax(t, 60), mx = pk > mx ? pk : mx;
        if (n & 1u)
            trk_note_off(t, k), rmax(t, 20);
        for (i = 0; i < NVOICE; i++)
            bad += t->v[i].active && ((t->v[i].s[4] & OBX_FE_VAL) > 1 << 24 || t->v[i].s[5] < 0 || t->v[i].s[5] > (127 << 8) + 1);
    }
    snprintf(m, sizeof m, "OBX: every value over its range and 400 settings at random: peak %d (8 voices), states in range", mx);
    check(!bad && mx < 32 * 32768, m);

    en.e = ENGI_OBX;                                         /* no click (lnp_ramp_test.c's measure) */
    for (n = 0; n < 4u; n++) {
        static const char *const PN[4] = {"INIT", "WIND PAD", "OPEN SWEEP", "SPLIT BASS"};
        for (i = 0; i < ENG_OBX.npresets; i++)
            if (str_eq(ENG_OBX.presets[i].name, PN[n]))
                en.pi = i;
        obx_load(en.pi);
        for (k = 0; k < 20u; k++) {
            int x = t->p[vid(k)], to = x - vd(k)->min > vd(k)->max - x ? vd(k)->min : vd(k)->max;
            eng_case(vd(k)->label, vid(k), x, to, 0);
            if (!vd(k)->names)
                eng_case(vd(k)->label, vid(k), x, x + (to - x) / 4, 0);
        }
        eng_case("PITCH LFO", P_LD_PIT, 0, 20, 0);
        eng_case("given back (all at once)", 0, 0, 0, 1);
        rel_pi = en.pi;
        for (r = 0; r < 2u; r++) {
            int32_t e = 0, in = 0, q[3];
            for (k = 0; k < 13u; k++) {
                forked(rel_run, k | r << 8, q);
                e = q[0] > e ? q[0] : e, in = q[1] > in ? q[1] : in;
            }
            snprintf(m, sizeof m, "OBX %s: %s: edge step %d, inside %d", PN[n], r ? "the key again" : "let go at REL 0", e, in);
            check(in > 0 && e <= in + in / 4 + 4, m);
        }
    }
    snprintf(m, sizeof m, "OBX: %d moves under a held note within the bound", eng_ok);
    check(eng_ok > 100, m);

#if LNP_OBX_SIDE
    {   /* the voices' places: in the side channel, each its own; a mono line and DIST: none */
        int32_t o[CTL], l[NVOICE] = {0}, sm;
        const int32_t *sd;
        for (bad = 0, k = 0; k < NVOICE; k++) {
            obx_load(ENG_OBX.npresets - 1u);
            for (i = 0; i < NVOICE; i++)
                trk_note_on(t, 48u + 3u * i, 100);
            for (i = 0; i < NVOICE; i++)
                t->v[i].active &= i == k;
            rmax(t, 40);
            for (sm = pk = 0, n = 0; n < 20u; n++) {
                track_render(t, o, CTL);
                sd = lnp_side_of(t, o);
                for (i = 0; sd && i < CTL; i++)
                    sm += abs(sd[i]) >> 4, pk += abs(o[i]) >> 4;
            }
            l[k] = pk > 0 ? sm * 100 / pk : -1;
            bad += abs(l[k] - abs(OBX_PL[k]) * 100 / 32768) > 1;
        }
        snprintf(m, sizeof m, "OBX: the voices' places, side / middle %%: %d %d %d %d %d %d %d %d", l[0], l[1], l[2], l[3], l[4], l[5], l[6], l[7]);
        check(!bad, m);
        obx_load(ENG_OBX.npresets - 1u);
        t->p[P_VOICE] = V_LEGATO;
        trk_note_on(t, 48, 100), rmax(t, 4);
        bad = lnp_side_of(t, o) != 0;
        obx_load(ENG_OBX.npresets - 1u);
        t->p[P_DIST] = 60;
        trk_note_on(t, 48, 100), rmax(t, 4), lnp_side_of(t, o), rmax(t, 1);
        bad += lnp_side_of(t, o) != 0;
        check(!bad, "OBX: a mono line, or DIST on: in the middle");
    }
#endif
    {   /* the pages */
        int16_t *vp;
        const page_t *pg = 0;
        const param_desc_t *d;
        track_t *s = TSEL;
        uint32_t x = 0, np = 0, pk = 0;
        s->engine = s->eng_req = ENGI_OBX;
        for (i = 0; i < NELEM(PAGES); i++) {
            if (PAGES[i].scope == SC_TRACK && PAGES[i].id[0] == P_ED_FLT)
                pg = &PAGES[i];
            if (PAGES[i].scope == SC_TRACK && PAGES[i].id[0] >= P_X0 && PAGES[i].id[0] < P_VINT)   /* (QA T27-1: VINTAGE is every engine's) */
                np++, x += page_shown(&PAGES[i]) != 0;
            if (PAGES[i].id[0] >= P_PK0 && page_shown(&PAGES[i]))
                pk++;
        }
        d = page_desc(pg, 0, &vp);
        check(pg && vp == &s->p[P_E2] && str_eq(d->label, "FLT"), "OBX: ENV DEST's FLT is EDIT 1's ENV");
        d = page_desc(pg, 2, &vp);
        check(d && d->label[0] == '-' && d->min == d->max, "OBX: ENV DEST's SHP: nothing");
        /* (2.7: the engine's own rows of knobs, the common panel: its EDIT pages give way to them) */
        if (ENGINES[ENGI_OBX]->panel)
            check(np >= 3u && x == 1u && pk * 4u >= ENGINES[ENGI_OBX]->panel->n,
                  "OBX: its rows of knobs shown, all of them; of EDIT 3, EDIT 4 and ENV FLT, ENV FLT alone");
        else
            check(np >= 3u && x == np, "OBX: EDIT 3, EDIT 4 and ENV FLT shown");
    }
    {   /* a USER sound: stored, loaded, the same */
        up_crec_t c;
        int16_t v[P_NALL], w[P_NALL];
        for (bad = 0, n = 0; n < 200u; n++) {
            obx_load(n % ENG_OBX.npresets);
            drv_s = 99u + n * 31u;
            if (n >= ENG_OBX.npresets)
                drv_vals(t->p, 0);
            memcpy(v, t->p, sizeof v);
            up_pack(&c, ENGI_OBX, "X", v, 0);
            up_cvalues(&c, w);
            for (i = 0; i < 20u; i++)
                bad += v[vid(i)] != w[vid(i)];
            for (i = P_ATK; i <= P_LD_AMP; i++)
                bad += v[i] != w[i];
            bad += v[P_VOICE] != w[P_VOICE] || v[P_GLIDE] != w[P_GLIDE] || v[P_TRANS] != w[P_TRANS];
        }
        check(!bad, "OBX: 200 USER sounds stored and loaded: every value the same");
    }
    printf("shared obx: %s\n", fails ? "FAILED" : "ok");
    return fails;
}
