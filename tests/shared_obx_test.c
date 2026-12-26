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
#define DRV_SWEEP(p, on) ((p)[OBX_SWP] = (int16_t)(on))
#define DRV_F1(p, st) ((p)[OBX_FRQ1] = (int16_t)(st))
#define DRV_SW(p, b) ((p)[OBX_SW] = (int16_t)(OBX_SW_27 | (b)))
#define DRV_TRK(p, on) ((p)[OBX_TRK] = (int16_t)(on))
#define NVD (8u + OBX_NX)
#include "shared_obx_drv.h"
static const uint64_t OBX_REF[DRV_N] = {
    0xd48d0f6cc440ac8full, 0xb635a00913aaaa97ull, 0x9aef1f0e4d316f6bull, 0x19fc2e7f426612e9ull,
    0x4fdb140fd58ed1b1ull, 0xb1423f285c87952bull, 0xf3fb2a6b97276845ull, 0xc0de2d5b1eb51fc3ull,
    0xdcaaa0121dec7b05ull, 0x162735a67118a519ull, 0xe00da096ee53cd2bull, 0x0d2eed78c679eb8full,
    0xfbea7248c2a6f4bbull, 0x84bde173c1c90b1dull, 0x367f2023cb13abb9ull, 0x866258912adda64full,
    0x2a807497b05579e7ull, 0x178341da67ccdf35ull, 0x08a07c6dd5ffbb69ull, 0xcc23bdba134d3065ull,
    0x070e9bc4ccd50015ull, 0x0ff4adb57b7355bdull, 0xebfc34eb6d43b979ull, 0xcb4db00655b1f887ull,
    0xd8b7cc5b83372e99ull, 0x1679c52cd5075125ull, 0x48b7b09bf7f1806full, 0xf56bdbdc0e97e6ebull,
    0x00857a4d6af6ff45ull, 0x1c3eddce2579fe4bull, 0x12ac3d3d4b0487a1ull, 0x95619c8b4676d621ull,
    0x1679c52cd5075125ull, 0xac736d88b2a47491ull, 0xdcb4e97b327aaa95ull, 0x4fa95e66cff9b56dull,
    0xc228860fdd0dddf3ull, 0x0743ed0ddd530e71ull, 0x430ffbb87136dbb5ull, 0x3af865e95087729full,
    0x4b5a7a867ff0fe47ull, 0x1679c52cd5075125ull, 0x5994ab21516bffcfull, 0x216c1b675cb04633ull,
    0xc5215eac4e19c593ull, 0x2b0d4feefa5e4c63ull, 0x166d14583cb241c7ull, 0xad8103bfd500a461ull,
    0xa41d4f9d28c92afdull, 0xb9cf00e99bebf417ull, 0xc67921d007ef656full, 0xbc98656e5dcce669ull,
    0xf0db88aab527b5bfull, 0x63fbff330300e9f3ull, 0xb87d72f1834000e3ull, 0xabcd71fd71e81121ull,
    0xa9c68eef1e071d1full, 0x8039517e761f6725ull, 0xdd36d729ce911a81ull, 0xd611f553520c0fd9ull,
    0xbe43b5059344307full, 0x38ede66ecb1a0383ull, 0x06892108cbda332bull, 0x6bf215de99da091full,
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
        for (k = 0; k < NVD; k++)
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

    for (bad = 0, mx = 0, k = 0; k < NVD; k++)               /* each value over its range, 8 keys held */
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
        for (k = 0; k < NVD; k++) {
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
            for (i = 0; i < NVD; i++)
                bad += v[vid(i)] != w[vid(i)];
            for (i = P_ATK; i <= P_LD_AMP; i++)
                bad += v[i] != w[i];
            bad += v[P_VOICE] != w[P_VOICE] || v[P_GLIDE] != w[P_GLIDE] || v[P_TRANS] != w[P_TRANS];
        }
        check(!bad, "OBX: 200 USER sounds stored and loaded: every value the same");
    }
    {   /* (2.7) a USER sound of 2.6: its MIX, SWEEP, VCO, LFO > PIT and > FLT made the original's controls, once */
        static const struct { int16_t mix, sweep, vco, trk, pit, flt; int16_t sw, to, swp, tk, dep; } O[] = {
            {64, 0, 0, 127, 0, 0, 3, 15, 0, 1, 0},    {0, 0, 0, 0, 5, 0, 1, 15, 0, 0, 7},     {127, 20, 1, 40, -7, 0, 2, 5, 1, 1, 10},
            {25, 0, 2, 20, 0, 30, 1 | 2 | 4 | 8, 8, 0, 0, 45}, {100, 0, 0, 127, 30, 4, 2, 15, 0, 1, 42},
        };
        up_crec_t c;
        int16_t v[P_NALL], w[P_NALL];
        for (bad = 0, n = 0; n < NELEM(O); n++) {
            obx_load(ENG_OBX.npresets - 1u);
            memcpy(v, t->p, sizeof v);
            v[P_E3] = O[n].mix, v[P_X0] = O[n].sweep, v[P_X4] = O[n].vco, v[P_X6] = O[n].trk;
            v[P_LD_PIT] = O[n].pit, v[P_LD_FLT] = O[n].flt, v[P_TRANS] = -12, v[P_X12] = 0;
            up_pack(&c, ENGI_OBX, "OLD", v, 0);          /* (as 2.6 wrote it: P_X12's place, TYPE's value) */
            c.p[P_FTYPE] = (int8_t)(n % 7u);
            up_cvalues(&c, w);
            i = w[P_X12] != (OBX_SW_27 | O[n].sw) || w[P_X4] != O[n].to || w[P_X0] != O[n].swp || w[P_X6] != O[n].tk ||
                w[P_LD_PIT] != O[n].dep || w[P_LD_FLT] || w[P_E3] || w[P_TRANS] != -12 || w[P_FTYPE];
            if (i)
                printf("  2.6's %u: %d %d %d %d %d\n", n, w[P_X12], w[P_X4], w[P_X0], w[P_X6], w[P_LD_PIT]);
            memcpy(v, w, sizeof v);
            up_pack(&c, ENGI_OBX, "NEW", v, 0), up_cvalues(&c, w);
            bad += i + (memcmp(v, w, sizeof v) != 0);
        }
        check(!bad, "OBX: USER sounds of 2.6 made the original's controls, and only once");
    }
    {   /* (2.7) the panel's switches: each its own bit, the mark of 2.7 kept; the waves SAW or PLS */
        for (bad = 0, n = 0, i = 0; i < 32u; i++) {
            const lnp_sw_t *w = lnp_sw_at(ENGI_OBX, i);
            const param_desc_t *d;
            int32_t v;
            if (!w)
                continue;
            n++;
            obx_load(ENG_OBX.npresets - 1u);
            v = t->p[w->id], d = track_desc(t, w->id);
            v = (int32_t)(((uint32_t)(v + w->off) ^ 1u << w->bit) & w->msk) - w->off;
            bad += v < d->min || v > d->max || ((v ^ t->p[w->id]) & ~(1 << w->bit)) || str_len(w->name) > 5u;
        }
        obx_load(ENG_OBX.npresets - 1u);
        bad += track_desc(t, P_E4)->min != 1 || track_desc(t, P_E5)->max != 2;
        t->p[P_E4] = 3, bad += track_desc(t, P_E4)->max != 3;
        check(!bad && n == 11u, "OBX: eleven switches, a bit each; a wave SAW or PLS, one of 2.6's kept until turned");
    }
    {   /* (2.7) the output's two poles, a mono line's too; the volume's attack: the top in the same time, half of it sooner */
        int32_t o[CTL], half = 0, top = 0;
        obx_load(ENG_OBX.npresets - 1u);
        t->p[P_VOICE] = V_LEGATO;
        trk_note_on(t, 48, 100), rmax(t, 8);
        bad = !obx_part(t)->oz[0][1] && !obx_part(t)->oz[0][0];
        obx_load(ENG_OBX.npresets - 1u);
        t->p[P_ATK] = 60;
        trk_note_on(t, 48, 100);
        for (i = 1; i < 4000u && !top; i++) {
            engine_block(t), track_render(t, o, CTL);
            for (k = 0; k < NVOICE && !t->v[k].active; k++)
                ;
            if (!half && t->v[k].env >= 1 << 23)
                half = (int32_t)i;
            if (t->v[k].env >= 1 << 24)
                top = (int32_t)i;
        }
        k = (uint32_t)((1 << 24) / ENV_LIN[60]);
        snprintf(m, sizeof m, "OBX: the output's poles on; ATK 60: half at %d blocks, the top at %d (straight: %u)", half, top, k);
        check(!bad && half * 10 < top * 4 && abs(top - (int32_t)k) < 4, m);
    }
    printf("shared obx: %s\n", fails ? "FAILED" : "ok");
    return fails;
}
