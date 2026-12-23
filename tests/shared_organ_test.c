/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF 2.6: the organ both firmwares share (shared/engines/je_organ.c), J-B3 (7) and J-FISA (29).
 *  a. the same values give the J Edition's samples (0.6.5, fb9549ee): the tonewheels' one generator, the combo's eight; and
 *     as built for the J Edition (-D'ORG_LAW(t)=(t)->p[P_LPHASE]') its sounds saved before too, 24 registrations. PERC,
 *     CLICK, DRIVE on and off, ROTR to FAST and its brake, a retrigger, a key on another's voice, LEGATO, UNISON; the
 *     engine alone, by hand (block, note on, render), against hashes of the J Edition's own eng_wheel.c. To write them
 *     again: this file built in its tree, -DORGAN_OF_YEI='"hostsim.c"' > shared_organ_yei.h
 *  b. every value over its range: the peak bounded, no click from a knob or a retrigger
 *  c. what was stored before 2.6 (engine 7 had the 24 registrations): factory references, USER sounds, the last session,
 *     the editor's; not marked as edited, stored as 2.5 reads it
 *   cc -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o build/host/shared_organ_test tests/shared_organ_test.c -lm */
#define main hostsim_main
#ifdef ORGAN_OF_YEI
#include ORGAN_OF_YEI
#define BLOCK wheel_block
#define NOTE_ON wheel_note_on
#define RENDER wheel_render
#define P_LAW P_FM2_ATK                                  /* its TONE_LAW */
#else
#include "editor_host.c"
#define BLOCK organ_block
#define NOTE_ON organ_note_on
#define RENDER organ_render
#define P_LAW P_LPHASE                                   /* (a value the organ does not read) */
#endif
#undef main
static int fails;
#define CHECK(c, ...) do { if (!(c)) fails++, printf("shared_organ: FAIL "), printf(__VA_ARGS__), printf("\n"); } while (0)
static track_t *T0;
static uint32_t h;
static void eng_zero(void)
{
    memset(T0->v, 0, sizeof T0->v);
#ifdef ORGAN_OF_YEI
    memset(drw_t, 0, sizeof drw_t), memset(drw_v, 0, sizeof drw_v);
#else
    eng_arena_own[0] = 0;
#endif
}
static void on(uint32_t i, uint32_t note)
{
    voice_t *v = &T0->v[i];
    v->note = (uint8_t)(note > 124u ? 124u : note), v->gate = 1, v->stage = 0;
    NOTE_ON(T0, v);
    v->active = 1;
}
static void blocks(uint32_t nb)          /* the notes on at 0.8 of full; a note's first block opens, its last (gate 0) closes */
{
    int32_t o[CTL];
    uint32_t i, k;
    for (; nb; nb--) {
        memset(o, 0, sizeof o);
        BLOCK(T0);
        for (i = 0; i < NVOICE; i++) {
            voice_t *v = &T0->v[i];
            vmod_t m;
            if (!v->active)
                continue;
            memset(&m, 0, sizeof m);
            m.pitch16 = v->note * 16;
            m.inc = pitch_inc((uint32_t)m.pitch16);
            m.amp0 = v->env_out;
            m.amp1 = v->env_out = v->env = clamp(v->env_out + (v->gate ? 6000 : -300), 0, 26000);
            m.envq15 = m.amp1;
            RENDER(T0, v, o, CTL, &m);
            v->active = v->gate || v->env_out;
        }
        for (k = 0; k < CTL; k++)
            h = (h ^ (uint32_t)o[k]) * 16777619u;
    }
}
/* how: 0 a sound saved before 0.6.5, the 24 registrations; 1 one generator, the 16; 2 the combo's 8 */
static void reg(uint32_t how, uint32_t r)
{
#ifdef ORGAN_OF_YEI
    T0->engine = T0->eng_req = how == 1u ? ENGI_TONE : ENGI_WHEEL;
    T0->p[P_E0] = (int16_t)(how == 2u ? 16u + r % 8u : r);
#else
    T0->engine = T0->eng_req = how == 2u && LNP_FISA ? ENGI_FISA : ENGI_DRAWBAR;
    T0->p[P_E0] = (int16_t)(how == 2u ? r % 8u + (LNP_FISA ? 0u : 16u) : r);
#endif
    T0->p[P_LAW] = how == 1u;
}
static uint32_t one(uint32_t how, uint32_t c)
{
    static const uint8_t NR[3] = {24, 16, 8};
    int16_t *p = T0->p;
    uint32_t i, n0 = how == 1u ? 20u + 2u * c : 36u + c;    /* (1: the pedals .. the foldback at the top) */
    h = 2166136261u;
    eng_zero();
    T0->preset = 0, T0->user = 0;
    memset(p, 0, sizeof T0->p);
    reg(how, c % NR[how]);
    p[P_E1] = (int16_t)(c % 5u) - 2, p[P_E2] = (int16_t)(c % 7u) - 3, p[P_E3] = (int16_t)(c % 4u) - 1;
    p[P_E4] = (int16_t)(c % 7u), p[P_E5] = (int16_t)(c * 37u % 128u), p[P_E6] = (int16_t)(c & 1u ? c * 29u % 128u : 0u);
    p[P_E7] = (int16_t)(c % 3u);
    if (how == 1u)
        blocks(c * 5u);                                     /* (the percussion's capacitor: from empty to full) */
    for (i = 0; i < 4u; i++) {
        on(i, n0 + (how == 1u && c & 1u ? 12u : 5u) * i);
        if (how == 1u)
            blocks(i * 7u);
    }
    blocks(60);
    p[P_E7] = 2, p[P_E6] = p[P_E6] ? 0 : 90;                /* the rotary up, the drive on or off under the chord */
    blocks(700);
    on(0, how == 1u ? n0 + 24u : 72);                       /* a voice that sounds, taken again */
    p[P_E7] = 0;                                            /* the brake */
    blocks(900);
    T0->v[1].gate = 0, T0->v[2].gate = 0;
    reg(how, (c + 5u) % NR[how]);
    blocks(120);
    p[P_E7] = 2, blocks(300);
    if (how == 1u) {
        T0->v[0].note += 3;                                 /* LEGATO: another note, no note on */
        blocks(40);
        for (i = 4; i < 8u; i++)                            /* UNISON's: the same key, detuned; two alike */
            T0->v[i].fine = (int16_t)(i > 5u ? 20 : 7 * i), on(i, n0 + 12u);
        blocks(80);
        for (i = 0; i < NVOICE; i++)
            T0->v[i].gate = 0;
        blocks(30), p[P_E4] = (int16_t)((c + 1u) % 7u);     /* all keys up, short of silence; again */
        on(1, n0 + 7u), on(5, n0 + 19u), blocks(200);
    }
    if (how) {                                              /* DRIVE turned under held keys; UNISON's mode */
        static const uint8_t D[6] = {30, 127, 60, 61, 1, 0};
        for (i = 0; i < 6u; i++)
            p[P_E6] = D[i], blocks(1u + (c + i) % 20u);
        p[P_VOICE] = V_UNISON, blocks(20), p[P_VOICE] = V_POLY, blocks(20);
    }
    T0->preset = 3, p[P_E7] = 0;                            /* another sound without it: out at once */
    blocks(200);
    return h;
}
#define NC 48u
#ifdef ORGAN_OF_YEI
int main(void)
{
    uint32_t c, how;
    T0 = &trk[0];
    for (how = 0; how < 3u; how++) {
        printf("{");
        for (c = 0; c < NC; c++)
            printf("0x%08xu,%s", one(how, c), c % 6u == 5u ? "\n" : " ");
        printf("},\n");
    }
    return 0;
}
#else
static const uint32_t YEI_H[3][NC] = {
#include "shared_organ_yei.h"
};
/* b: the largest second difference through the mix, 4 notes held */
static double peak;
static double bend(uint32_t nb)
{
    static double a1, a2;
    int32_t o[2 * CTL];
    double w = 0;
    uint32_t i;
    for (; nb; nb--) {
        mix_block(o, CTL);
        for (i = 0; i < CTL; i++) {
            double x = o[2 * i], d = fabs(x - 2 * a1 + a2);
            a2 = a1, a1 = x;
            w = d > w ? d : w;
            peak = fabs(x) > peak ? fabs(x) : peak;
        }
    }
    return w;
}
static void chord(uint32_t e, uint32_t pi)
{
    uint32_t i;
    host_tracks_init();
    host_preset(T0, e, pi);
#ifdef ORG_LAW
    T0->p[P_LAW] = 1;                                        /* (as the J Edition marks its presets) */
#endif
    memset(T0->v, 0, sizeof T0->v);
    eng_arena_own[0] = 0;
    song.sel = 0, song.master_q12 = 600;
    T0->p[P_REV] = T0->p[P_DLY] = T0->p[P_CHOR] = T0->p[P_DIST] = 0, T0->p[P_VOICE] = V_POLY;
    for (i = 0; i < 4u; i++)
        trk_note_on(T0, 48u + 5u * i, 100);
    bend(400);
}
static int32_t rmsv(uint32_t nb)
{
    int32_t o[2 * CTL];
    double s = 0;
    uint32_t n = nb * CTL, i;
    for (; nb; nb--) {
        mix_block(o, CTL);
        for (i = 0; i < CTL; i++)
            s += (double)o[2 * i] * o[2 * i];
    }
    return (int32_t)sqrt(s / n);
}
/* DRIVE turned under held keys, the engine alone: the bend it adds to the sound's own, % of the peak (the J Edition 0.6.4:
 * 29 at 1 to 127, 8 at 20 to 40, in a single 8' bar) */
static double drive_bend(uint32_t reg, int32_t from, int32_t to, uint32_t at, double *pk)   /* the turn's 24 blocks */
{
    double w = 0;
    int32_t o[CTL], z1 = 0, z2 = 0;
    uint32_t b, i, k;
    eng_zero(), memset(T0->p, 0, sizeof T0->p);
    T0->p[P_E0] = (int16_t)reg, T0->p[P_E6] = (int16_t)from;
    on(0, 60), on(1, 67);
    for (b = 0; b < 400u; b++) {
        if (b == 300u + at)
            T0->p[P_E6] = (int16_t)to;
        memset(o, 0, sizeof o);
        BLOCK(T0);
        for (i = 0; i < 2u; i++) {
            voice_t *v = &T0->v[i];
            vmod_t m;
            memset(&m, 0, sizeof m);
            m.pitch16 = v->note * 16, m.inc = pitch_inc((uint32_t)m.pitch16);
            m.amp0 = m.amp1 = v->env = v->env_out = 26000;
            RENDER(T0, v, o, CTL, &m);
        }
        for (k = 0; k < CTL; k++) {
            double d = fabs((double)o[k] - 2.0 * z1 + z2);
            z2 = z1, z1 = o[k];
            if (b >= 300u + at && b < 324u + at)
                w = d > w ? d : w, *pk = fabs(o[k]) > *pk ? fabs(o[k]) : *pk;
        }
    }
    return w;
}
static double drive_turn(uint32_t reg, int32_t from, int32_t to, uint32_t at)
{
    double pk = 1, w = drive_bend(reg, from, to, at, &pk), a = drive_bend(reg, from, from, at, &pk), b = drive_bend(reg, to, to, at, &pk);
    return 100 * (w - (a > b ? a : b)) / pk;             /* (over the same bars at either value: their beats are the sound's) */
}
/* LFO > PITCH 3 on one 8' bar: +- cents, through track_render */
static double vib(uint32_t e, uint32_t reg)
{
    static double z[16];
    double lo = 1e9, hi = 0, p = 0;
    int32_t o[CTL];
    uint32_t b, i, n = 0;
    host_tracks_init(), host_preset(T0, e, 0), eng_zero();
    for (i = 0; i < 8u; i++)
        T0->p[P_E0 + i] = 0;
    T0->p[P_E0] = (int16_t)reg, T0->p[P_LD_PIT] = 3, T0->p[P_LRATE] = 94;
    trk_note_on(T0, 84, 127);
    for (b = 0; b < 3000u; b++) {
        engine_block(T0), track_render(T0, o, CTL);
        for (i = 0; i < CTL; p = o[i++])
            if (p < 0 && o[i] >= 0) {
                double x = b * CTL + i + p / (p - o[i]), f = 8 / (x - z[n % 8u]);
                z[n++ % 8u] = x;
                if (b > 700u)
                    lo = f < lo ? f : lo, hi = f > hi ? f : hi;
            }
    }
    return 600 * log2(hi / lo);
}
int main(void)
{
    uint32_t c, e, i, k, bad = 0;
    host_tracks_init();
    T0 = &trk[0];
    /* a */
#ifdef ORG_LAW
    k = 0;
#else
    k = 1;
#endif
    for (; k < 3u; k++) {
        for (bad = 0, c = 0; c < NC; c++)
            bad += one(k, c) != YEI_H[k][c];
        CHECK(!bad, "%s: %u of %u renders are not the J Edition's", k == 1u ? "one generator" : k ? "the combo's" : "saved before", bad, NC);
        printf("shared_organ: %s, %u renders\n", k == 1u ? "one generator" : k ? "the combo's" : "saved before", NC);
    }
    T0->engine = T0->eng_req = ENGI_DRAWBAR;
    {
        static const uint8_t D[7][2] = {{0, 1}, {0, 127}, {127, 0}, {1, 127}, {127, 1}, {20, 40}, {40, 44}};
        double w = 0;
        for (c = 0; c < 24u; c++)
            for (k = 0; k < 7u; k++)
                for (i = 0; i < 16u; i += 5u) {
                    double x = drive_turn(c, D[k][0], D[k][1], i);
                    w = x > w ? x : w;
                }
        printf("shared_organ: DRIVE turned under held keys: %.2f %% of the peak at most\n", w);
        CHECK(w < 4, "DRIVE turned under held keys: %.1f %% of the peak", w);
    }
    {
        double a = vib(ENGI_DRAWBAR, 0), b = LNP_FISA ? vib(ENGI_FISA, 0) : 56;
        printf("shared_organ: LFO > PITCH 3: J-B3 +-%.1f cents (the scanner's V3, 26), J-FISA +-%.1f\n", a, b);
        CHECK(fabs(a - 26) < 2 && fabs(b - 56) < 5, "the vibrato");
        host_tracks_init();
    }
#if LNP_FISA
    for (bad = 0, c = 16; c < 24u; c++) {                /* J-FISA's REG 0..7: 16..23 */
        uint32_t a, b;
        T0->engine = ENGI_DRAWBAR, eng_zero(), h = 1, memset(T0->p, 0, sizeof T0->p), T0->p[P_E0] = (int16_t)c, on(0, 60), blocks(50), a = h;
        T0->engine = ENGI_FISA, eng_zero(), h = 1, T0->p[P_E0] = (int16_t)(c - 16u), on(0, 60), blocks(50), b = h;
        bad += a != b;
    }
    CHECK(!bad, "J-FISA's registrations");
#endif
    /* b */
    for (e = ENGI_DRAWBAR;; e = ENGI_FISA) {
        const engine_t *en = ENGINES[e];
        double worst = 0, wr = 0;
        for (i = 0; i < 8u; i++)
            for (k = 0; k < 4u; k++) {                   /* each knob from one end to the other and to its middle, both ways */
                int32_t mn = en->edit[i].min, mx = en->edit[i].max, md = (mn + mx) / 2;
                double b0, b1, b2;
                chord(e, 1);
                T0->p[P_E5] = 0;
                T0->p[P_E0 + i] = (int16_t)(k == 0 ? mn : k == 1 ? mx : md), b0 = bend(500);
                T0->p[P_E0 + i] = (int16_t)(k == 0 ? mx : k == 1 ? mn : k == 2 ? mx : mn), b1 = bend(40), b2 = bend(500);
                b0 = b2 > b0 ? b2 : b0;
                worst = b1 / (b0 + 1) > worst ? b1 / (b0 + 1) : worst;
                if (b1 > (en->edit[i].names ? 4 : 2) * b0 + 8)   /* (a list: voice.c PE_DIP, the part out for 3 blocks) */
                    CHECK(0, "%s %s turned (%u): a click, %.0f against %.0f", en->name, en->edit[i].label, k, b1, b0);
            }
        chord(e, 1), T0->p[P_E5] = 0, T0->p[P_E4] = 0;
        {
            double b0 = bend(600), b1;
            trk_note_on(T0, 48, 100), b1 = bend(60);
            wr = b1 / (b0 + 1);
            CHECK(b1 < 1.8 * b0 + 8, "%s: the same key again, %.0f against %.0f", en->name, b1, b0);
        }
        peak = 0;
        for (k = 0; k < 24u; k++) {                      /* everything up, every registration and percussion: bounded */
            chord(e, 0), song.master_q12 = 1024;
            for (i = 0; i < 8u; i++)
                T0->p[P_E0 + i] = (int16_t)(i ? en->edit[i].max : (int32_t)k % (en->edit[0].max + 1));
            T0->p[P_E4] = (int16_t)(k % 7u), T0->p[P_ED_FX] = 0;
            bend(300);
        }
        CHECK(peak < 32767, "%s: the peak %.0f", en->name, peak);
        for (k = 0; k < en->npresets; k++) {
            chord(e, k), i = (uint32_t)rmsv(300);
            if (!(k == 7u && e == ENGI_DRAWBAR) && !(T0->p[P_SUS] < 60))
                CHECK(i > 60u, "%s %s: silent (%u)", en->name, en->presets[k].name, i);
        }
        printf("shared_organ: %s, a knob's step %.2f of the sound's own, the same key's %.2f, the peak %.0f\n", en->name, worst, wr, peak);
        if (e == ENGI_FISA || !LNP_FISA)
            break;
    }
#if LNP_FISA
    /* c */
    {
        static const char *const N[7] = {"COMBO ORG", "GARAGE ORG", "SKA ORGAN", "SURF ORGAN", "PSYCH ORG", "60S COMBO", "COMBO BASS"};
        const engine_t *f = ENGINES[ENGI_FISA];
        int16_t v[P_NALL], w[P_NALL];
        up_crec_t r, q;
        for (k = 0; k < 7u; k++) {
            uint32_t ee = ENGI_DRAWBAR, p = 9u + k;
            lnp_snd_t d;
            CHECK(!strcmp(ENGINES[7]->presets[9u + k].name, N[k]) && lnp_fac_live(&ee, &p) && ee == ENGI_FISA && p == k &&
                      !strcmp(f->presets[p].name, N[k]) && ENGINES[7]->presets[9u + k].e[0] == f->presets[k].e[0] + 16,
                  "engine 7's preset %u, %s", 9u + k, N[k]);
            CHECK(!lnp_fac_live(&ee, &p) && ee == ENGI_FISA && p == k, "read twice: the same");
            memset(&d, 0, sizeof d), d.kind = LNP_SND_PART, d.engine = 7, d.preset = (uint8_t)(9u + k);   /* as 2.5 stored it */
            d.p[P_LEVEL] = LNP_LV5_OWN, d.p[P_PAN] = LNP_PAN_OWN;
            CHECK(lnp_sound_put(&trk[0], P_COUNT, &d, 0) && trk[0].eng_req == ENGI_FISA && trk[0].preset == k && !trk[0].user,
                  "a bank's %s on J-FISA", N[k]);
            CHECK(lnp_snd_same(&d, &trk[0]) && !lnp_snd_edited(0), "%s: not marked as edited", N[k]);
            lnp_snd_from(&d, 0);
            CHECK(d.engine == 7u && d.preset == 9u + k, "%s saved again: as 2.5 has it (%u.%u)", N[k], d.engine, d.preset);
            memset(&d, 0, sizeof d), lnp_snd_from(&d, 0);
            CHECK(d.engine == 7u && d.preset == 9u + k, "%s chosen now and saved: as 2.5 has it (%u.%u)", N[k], d.engine, d.preset);
        }
        apply_preset_to(&trk[0], 8);
        {
            lnp_snd_t d;
            memset(&d, 0, sizeof d), lnp_snd_from(&d, 0);
            CHECK(d.engine == ENGI_FISA && d.preset == 8u, "a new one of J-FISA's keeps its number (%u.%u)", d.engine, d.preset);
        }
        for (i = 0; i < NBANK; i++)                      /* the favourites and Program Change name BANK's entries */
            if (!strcmp(BANK[i].name, "GARAGE ORG"))
                CHECK(BANK[i].e == ENGI_FISA, "BANK: GARAGE ORG");
        /* a USER sound of 2.5's with each combo registration */
        for (c = 16; c < 24u; c++) {
            up_defs(7, v);
            v[P_E0] = 0, v[P_E1] = 3, v[P_E2] = -2, v[P_E3] = 5, v[P_E4] = 6, v[P_E5] = 77, v[P_E6] = 33, v[P_E7] = 2, v[P_REL] = 44;
            up_pack(&r, 7, "MY COMBO", v, 3);
            r.p[P_E0] = (int8_t)c;                       /* (as 2.5 wrote it) */
            CHECK(up_eng(&r) == ENGI_FISA, "USER, REG %u: J-FISA", c);
            up_cvalues(&r, w);
            CHECK(w[P_E0] == (int16_t)c - 16 && w[P_E1] == 3 && w[P_E2] == -2 && w[P_E3] == 5 && w[P_E4] == 6 && w[P_E5] == 77 && w[P_E6] == 33 &&
                      w[P_E7] == 2 && w[P_REL] == 44, "USER, REG %u: its values", c);
            up_pack(&q, ENGI_FISA, "MY COMBO", w, 3);
            CHECK(!memcmp(&q, &r, sizeof q), "USER, REG %u: stored again, the same record", c);
            {   /* a wide record (the editor's UP_PUT, a slot copied), of 7 and of J-FISA */
                up_rec_t x;
                memset(&x, 0, sizeof x), x.used = UP_USED, x.ver = UP_VER, x.engine = 7, x.np = P_COUNT, memcpy(x.name, "MY COMBO", 8);
                for (i = 0; i < P_COUNT; i++)
                    x.p[i] = w[i];
                x.p[P_E0] = (int16_t)c, up_enc(&q, &x, 0, 3);
                CHECK(!memcmp(&q, &r, sizeof q), "UP_PUT of 7, REG %u", c);
                x.engine = ENGI_FISA, x.p[P_E0] = (int16_t)(c - 16u), up_enc(&q, &x, 0, 3);
                CHECK(!memcmp(&q, &r, sizeof q), "UP_PUT of 29, REG %u", c - 16u);
            }
        }
        for (c = 0; c < 16u; c++) {                      /* a tonewheel one: engine 7's, as it is */
            up_defs(7, v), v[P_E0] = (int16_t)c, up_pack(&r, 7, "WHEELS", v, 3), up_cvalues(&r, w);
            CHECK(up_eng(&r) == 7u && w[P_E0] == (int16_t)c && r.engine == 7u, "USER, REG %u: J-B3", c);
        }
        /* a part left on engine 7 with one (however it came): the same sound, J-FISA's */
        host_preset(&trk[1], 7, 12), trk[1].user = 0;
        for (i = 0; i < P_NALL; i++)
            v[i] = trk[1].p[i];
        lnp_retired();
        CHECK(trk[1].eng_req == ENGI_FISA && trk[1].preset == 3u && trk[1].p[P_E0] == v[P_E0] - 16 && !memcmp(&trk[1].p[P_E1], &v[P_E1], 14), "lnp_retired");
        /* the last session */
        {
            static project_t pj;
            proj_capture(&pj);
            pj.t[2].engine = 7, pj.t[2].preset = 10, pt_set(&pj.t[2], P_E0, 20);
            proj_apply(&pj, 1);
            CHECK(trk[2].eng_req == ENGI_FISA && trk[2].preset == 1u && trk[2].p[P_E0] == 4, "the last session (%u.%u REG %d)",
                  trk[2].eng_req, trk[2].preset, trk[2].p[P_E0]);
        }
    }
#endif
    CHECK(sizeof(organ_part_t) <= sizeof(eng_arena_t) && sizeof(organ_part_t) < sizeof(bbd_t), "the arena as it was (%u)", (unsigned)sizeof(organ_part_t));
    printf("shared_organ: %s\n", fails ? "FAIL" : "ok");
    return fails != 0;
}
#endif
