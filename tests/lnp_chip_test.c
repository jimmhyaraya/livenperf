/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF 1.1 (Jim 2026-12-11): LOFI + TRIO = CHIP, DIGITAL and GRAIN retired.
 *   - every TRIO preset played by CHIP (CHIP_TRIO0 + k, SID modes) renders sample for sample as TRIO did;
 *   - a part left on TRIO (a song, a USER sound, the last session) becomes CHIP with its values in CHIP's order
 *     (lnp_parts.c lnp_retired), and sounds the same;
 *   - every DIGITAL and GRAIN factory sound has its nearest sound (a name that exists), a part on DIGITAL or GRAIN
 *     gets it; a factory reference of a song resolves through it (lnp_fac_live);
 *   - no retired engine is offered: KNOB 2's engine walk never stops on one. */
#include "editor_host.c"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("lnp_chip: FAIL " __VA_ARGS__); printf("\n"); fails++; } \
                           else { printf("lnp_chip: ok   " __VA_ARGS__); printf("\n"); } } while (0)

static void render_note(track_t *t, const engine_t *e, int32_t *buf, uint32_t blocks)
{
    voice_t *v = &t->v[0];
    vmod_t m;
    uint32_t k;
    memset(&m, 0, sizeof m);
    m.pitch16 = 52 * 16;
    m.inc = pitch_inc(52 * 16);
    m.amp0 = m.amp1 = m.envq15 = 32767;
    m.shape = 64 << 8;
    memset(v, 0, sizeof *v);
    v->age = 7;
    voice_start(t, v, 52, 100, 0);
    v->s[2] = 0x2468ACE;                                 /* (TRIO's noise seed takes the voice's age: the same here) */
    for (k = 0; k < blocks; k++) {
        memset(buf + k * CTL, 0, CTL * sizeof *buf);
        e->render(t, v, buf + k * CTL, CTL, &m);
    }
}

#define NB 400u
static int32_t ra[NB * CTL], rb[NB * CTL];

static void trio_in_chip(void)
{
    uint32_t k, bad = 0, i;
    for (k = 0; k < ENG_TRIO.npresets; k++) {
        host_tracks_init();
        host_preset(&trk[0], ENGI_TRIO, k);
        render_note(&trk[0], &ENG_TRIO, ra, NB);
        host_tracks_init();
        host_preset(&trk[0], ENGI_CHIP, CHIP_TRIO0 + k);
        render_note(&trk[0], &ENG_CHIP, rb, NB);
        for (i = 0; i < NB * CTL && ra[i] == rb[i]; i++)
            ;
        if (i < NB * CTL || strcmp(ENG_TRIO.presets[k].name, ENG_CHIP.presets[CHIP_TRIO0 + k].name)) {
            printf("lnp_chip: %s differs at sample %u\n", ENG_TRIO.presets[k].name, i);
            bad++;
        }
    }
    CHECK(!bad, "every TRIO preset (%u) played by CHIP: the same samples", ENG_TRIO.npresets);
}

static void trio_part_migrates(void)
{
    uint32_t k, bad = 0, i;
    for (k = 0; k < ENG_TRIO.npresets; k++) {
        host_tracks_init();
        host_preset(&trk[1], ENGI_TRIO, k);
        trk[1].p[P_E3] = (int16_t)(trk[1].p[P_E3] - 1);   /* an edited one: the values go over as they are */
        render_note(&trk[1], &ENG_TRIO, ra, 100);
        lnp_retired();
        if (trk[1].eng_req != ENGI_CHIP || trk[1].preset != CHIP_TRIO0 + k) {
            printf("lnp_chip: %s: engine %u preset %u\n", ENG_TRIO.presets[k].name, trk[1].eng_req, trk[1].preset);
            bad++;
            continue;
        }
        trk[1].engine = trk[1].eng_req;
        render_note(&trk[1], &ENG_CHIP, rb, 100);
        for (i = 0; i < 100u * CTL && ra[i] == rb[i]; i++)
            ;
        bad += i < 100u * CTL;
    }
    CHECK(!bad, "a part on TRIO becomes CHIP, edited values kept, the same sound");
}

static void nearest(void)
{
    uint32_t e, p, k, bad = 0;
    static const uint8_t OLD[2] = {ENGI_DIGITAL, ENGI_GRAIN};
    static const uint32_t N[2] = {22u, 8u};
    for (e = 0; e < 2u; e++)
        for (k = 0; k < N[e]; k++) {
            const lnp_near_t *m = e ? &LNP_NEAR_GRN[k] : &LNP_NEAR_DIG[k];
            uint32_t ee = OLD[e];
            p = k;
            if (!lnp_fac_live(&ee, &p) || ENG_HIDDEN(ee) || p >= ENGINES[ee]->npresets ||
                strcmp(ENGINES[ee]->presets[p].name, m->n)) {
                printf("lnp_chip: engine %u preset %u -> %s not found\n", OLD[e], k, m->n);
                bad++;
            }
        }
    CHECK(!bad && NELEM(LNP_NEAR_DIG) == 22u && NELEM(LNP_NEAR_GRN) == 8u,
          "each of DIGITAL's 22 and GRAIN's 8 factory sounds has its nearest sound");
    host_tracks_init();
    trk[0].eng_req = ENGI_DIGITAL, trk[0].preset = 0, trk[0].user = 0;   /* RHODES */
    trk[2].eng_req = ENGI_GRAIN, trk[2].preset = 3, trk[2].user = 0;     /* STR CLOUD */
    lnp_retired();
    CHECK(trk[0].eng_req == ENGI_TINE && !strcmp(ENGINES[ENGI_TINE]->presets[trk[0].preset].name, "STAGE EP") &&
          trk[2].eng_req == ENGI_STRINGS && !strcmp(ENGINES[ENGI_STRINGS]->presets[trk[2].preset].name, "BIG STRING"),
          "a part on DIGITAL RHODES plays TINE STAGE EP, one on GRAIN STR CLOUD STRINGS BIG STRING");
    host_tracks_init();
    trk[0].eng_req = ENGI_DIGITAL, trk[0].preset = 0, trk[0].user = 0;
    lnp_retired();
    CHECK(!strcmp(ui.msg, "STAGE EP (WAS DIGITAL)"), "said: the sound now, the engine it was (%s)", ui.msg);
    host_tracks_init();
    trk[0].eng_req = ENGI_DIGITAL, trk[0].preset = 5, trk[0].user = 3;   /* a USER sound of DIGITAL */
    lnp_retired();
    CHECK(trk[0].eng_req == ENGI_FM6 && trk[0].preset == 0, "a USER sound of DIGITAL: FM6's first sound");
}

static void never_offered(void)
{
    uint32_t e, k, bad = 0;
    for (e = 0; e < NENGINES; e++) {
        uint32_t x = e;
        for (k = 0; k < NENGINES; k++) {
            do
                x = (x + 1u) % NENGINES;
            while (ENG_HIDDEN(x));
            bad += ENG_HIDDEN(x);
        }
        bad += ENG_HIDDEN(eng_live(e));
    }
    CHECK(!bad && !strcmp(N_ENGNAME[ENGI_CHIP], "CHIP") && !strcmp(N_ENGNAME[ENGI_DIGITAL], "-"),
          "no retired engine offered (the walk, eng_live, the names)");
}

int main(void)
{
    trio_in_chip();
    trio_part_migrates();
    nearest();
    never_offered();
    printf("lnp_chip: %s\n", fails ? "FAILED" : "ok");
    return fails != 0;
}
