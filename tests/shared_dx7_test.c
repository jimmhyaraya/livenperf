/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya (LIVEnPERF) */
/* J-DX7, the engine shared with the J Edition (shared/engines/je_dx7.c), in LIVEnPERF's firmware (the editor's harness):
 *   a. the J Edition's samples: shared_dx7_cases.h's 48 cases, their hashes from its own source (2026-12-22's
 *      eng_fm6.c, fm6_core.c), the host's extras (the velocity's minimum, the restart's smoothing) off;
 *   b. every preset, and every value over its range: bounded, no step of the output when a value moves or a key is struck
 *      again (KEY SYNC on and off), every voice ends; the operators off and on; AFTERTOUCH > SHAPE the feedback, the LFO's
 *      the vibrato;
 *   c. sounds of before 2.6 (engine_t.from25): the eight presets and 2000 others: in range, audible, ALG and FB what 2.5 played;
 *   d. a USER sound stored and loaded: the same values; its bank voice replaced: ALG and FB follow unless changed;
 *   e. PTCH: F1..F8, B1..B27 where they were; ALG and FB come with it; the editor's patch; EDIT 3's OP and ON/OFF. */
static int t_kvs, t_dk;
#define DX7_KVS_MIN t_kvs
#define DX7_DECLICK t_dk
#define LNP_ATUN 1
#define LNP_VIEW 1
#define LNP_NO_CALIB 1
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "editor_host.c"
#define SC_OFF DX7_OFF
#define SC_CLEAR(t) memset(DX7_MEM(t), 0, sizeof(fm6_part_t))
#include "shared_dx7_cases.h"
#define KVS (BOARD_SMK37 ? 5 : 3)
static const uint32_t WANT[SC_N] = {
    0x4096C375u, 0x8E50DAB2u, 0x7064FD02u, 0x46F8F463u, 0x7AB1AB69u, 0xFF26F0A2u, 0xD8C37D98u, 0x5F687971u,
    0x8C7B4DCEu, 0xC6EAA38Au, 0x16072EAEu, 0x57A286E5u, 0x75EACD1Du, 0xEEDDE8CEu, 0x04FEABADu, 0x516E77DFu,
    0x282E2B56u, 0xF6B2946Eu, 0x91DF6389u, 0xC6DD73B6u, 0xA23ED5EAu, 0x9DFC13F8u, 0x57B0BDABu, 0x6A0ABFBAu,
    0xA165F2ABu, 0x5A6ED4BEu, 0x6600599Du, 0xB3E3CD15u, 0xEEB0442Au, 0x3188F7C5u, 0x5096F595u, 0x8B126985u,
    0x1B672F0Eu, 0x84443B87u, 0x57B6B347u, 0xBE5776D4u, 0x0E1D913Eu, 0x0BC47ED2u, 0xB89EAE3Du, 0x4E39DF76u,
    0x7544651Fu, 0xA4576BDDu, 0x096343D9u, 0xECE74F8Cu, 0xD8297978u, 0xBB7D5389u, 0xB92703C9u, 0xDE800BC8u,
};
static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("shared_dx7: FAIL %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)
#define T (&trk[0])
static int32_t blk[CTL];
static double pk, s1, s2, worst, first;   /* first: the second difference where the last block began */                         /* the peak; the last two samples; the largest bend of the wave */
static void run(uint32_t n)
{
    while (n--) {
        uint32_t i;
        fm6_poll();
        engine_block(T);
        track_render(T, blk, CTL);
        for (i = 0; i < CTL; i++) {
            double x = blk[i], d = fabs(x - 2 * s1 + s2);
            first = !i || (i == 1u && d > first) ? d : first;
            pk = fabs(x) > pk ? fabs(x) : pk, worst = d > worst ? d : worst;
            s2 = s1, s1 = x;
        }
    }
}
static double over(uint32_t n) { worst = 0, run(n); return worst; }
static void quiet(void) { memset(T->v, 0, sizeof T->v), T->pold = T->xf_on = 0, s1 = s2 = pk = worst = 0; }
static void preset(uint32_t pi) { quiet(), T->eng_req = T->engine = ENGI_FM6, apply_preset_to(T, pi), run(4), quiet(); }

int main(void)
{
    uint32_t i, k, n;
    harness_init();
    song.playing = 0, lnp_stage = 1, ui.home = 0;
    song.sel = 0;
    /* a */
    T->eng_req = T->engine = ENGI_FM6;
    for (i = n = 0; i < SC_N; i++)
        if (shared_case(i) == WANT[i])
            n++;
        else
            printf("shared_dx7: case %u differs\n", i);
    CHECK(n == SC_N, "a: %u of %u cases as the J Edition's", n, SC_N);
    printf("shared_dx7: a. %u of %u cases: the J Edition's samples\n", n, SC_N);
    t_kvs = KVS, t_dk = 1;
    /* b */
    for (i = 0; i < ENG_FM6.npresets; i++) {
        const preset_t *pr = &FM6_PRESETS[i];
        uint8_t pkd[FM6_PACKED];
        double tone, at;
        fm6_slot_get((uint32_t)pr->e[7], pkd);
        CHECK(pr->e[0] == (pkd[110] & 31) + 1 && pr->e[1] == (pkd[111] & 7), "%s: its ALG %d FB %d, the patch's %d %d", pr->name,
              pr->e[0], pr->e[1], (pkd[110] & 31) + 1, pkd[111] & 7);
        preset(i);
        CHECK(!lnp_snd_edited(0) || T->user, "%s: loaded, not edited", pr->name);
        trk_note_on(T, 60, 127), tone = over(200);
        CHECK(pk > 800 && pk < 2.0 * VOICE_FS, "%s: peak %.0f", pr->name, pk);
        for (k = 0; k < 6u; k++) {                       /* struck again, softer, harder, let go or not */
            if (k & 1u)
                trk_note_off(T, 60), run(6);
            trk_note_on(T, 60, 40 + 15 * k), at = over(1);
            CHECK(at <= tone * 1.25 + 500, "%s: struck again: a step of %.0f, the tone's %.0f", pr->name, at, tone);
            run(40);
        }
        for (k = 0; k < NVOICE; k++)
            trk_note_on(T, 40 + 5 * k, 127);
        run(300);
        CHECK(pk < 6.0 * 2 * VOICE_FS, "%s: eight keys, peak %.0f", pr->name, pk);
        for (k = 0; k < NVOICE; k++)
            trk_note_off(T, 40 + 5 * k);
        trk_note_off(T, 60), run(FS * 11u / CTL);
        for (k = n = 0; k < NVOICE; k++)
            n += T->v[k].active;
        CHECK(!n, "%s: %u voices left", pr->name, n);
    }
    {   /* every value over its range under a held note */
        static const uint8_t ID[] = {P_E0, P_E1, P_E2, P_E3, P_E4, P_E5, P_E6, P_ATK, P_DEC, P_SUS, P_REL, P_LD_SHP, P_LD_FLT, P_X12, P_X1};
        static const uint8_t PR[3] = {0, 6, 13};
        uint32_t q;
        for (q = 0; q < 3u; q++)
            for (i = 0; i < sizeof ID; i++) {
                const param_desc_t *d;
                double tone = 0, at;
                int32_t v;
                preset(PR[q]);
                d = track_desc(T, ID[i]);
                for (v = d->min; v <= d->max; v += 1 + (d->max - d->min) / 40) {   /* (each setting's own wave) */
                    preset(PR[q]), T->p[ID[i]] = (int16_t)v;
                    trk_note_on(T, 57, 110), run(50), at = over(60), tone = at > tone ? at : tone;
                }
                preset(PR[q]);
                trk_note_on(T, 57, 110), run(50);
                worst = pk = 0;
                for (k = 0; k < 60u; k++)
                    T->p[ID[i]] = (int16_t)(k & 1u ? d->max : d->min), run(5);
                at = worst;
                CHECK(pk < 2.5 * VOICE_FS, "%s %s: peak %.0f", FM6_PRESETS[PR[q]].name, d->label, pk);
                CHECK(at <= tone * (ID[i] == P_LD_SHP ? 12 : 2) + 700, "%s %s: end to end: a step of %.0f, the tones' %.0f", FM6_PRESETS[PR[q]].name,
                      d->label, at, tone);
            }
    }
    for (i = n = 0; i < ENG_FM6.npresets; i++) {         /* FEEDBACK turned with keys held, every preset, step by step and end to
                                                      * end: no step where the new one begins. The same with the ramp of
                                                      * fm6_op_fb left out (penv.fb) steps: this test hears one */
        double step[2] = {0, 0};
        uint32_t q, ramp;
        for (ramp = 0; ramp < 2u; ramp++) {
            double was;
            preset(i);
            trk_note_on(T, 48, 100), trk_note_on(T, 60, 100), trk_note_on(T, 67, 100);
            run(100), was = over(12);
            for (q = 0; q < 24u; q++) {
                double at, tone;
                T->p[P_E1] = (int16_t)(q < 8u ? q : (q & 1u) * 7u);
                for (k = 0; k < DX7_POLY && !ramp; k++)
                    DX7_MEM(T)->note[k].penv.fb = 255;
                worst = 0, run(1), at = first;
                tone = over(12);
                at -= tone > was ? tone : was, was = tone;
                step[ramp] = at > step[ramp] ? at : step[ramp];
            }
        }
        n += step[0] > 300;
        CHECK(step[1] < 100, "%s: FEEDBACK turned: a step of %.0f over the tone's (%.0f with no ramp)", FM6_PRESETS[i].name, step[1], step[0]);
    }
    CHECK(n, "b: this test hears no step at all");
    printf("shared_dx7: b. FEEDBACK turned: no step; %u of the presets would without the ramp\n", n);
    {   /* AFTERTOUCH > SHAPE and the LFO */
        vmod_t m;
        static int32_t a[CTL], b[CTL], c[CTL];
        voice_t *w = &T->v[0];
        for (k = 0; k < 3u; k++) {
            int32_t *o = k == 0 ? a : k == 1u ? b : c;
            preset(0), memset(fm6_lfo, 0, sizeof fm6_lfo), fm6_lfo_reset(&fm6_lfo[0], fm6_eff[0].p);   /* (its phase goes on) */
            trk_note_on(T, 60, 100), run(20);
            for (w = T->v; !w->active; w++)
                ;
            T->p[P_LD_SHP] = k == 2u ? 20 : 0;
            memset(&m, 0, sizeof m), m.pitch16 = 960, m.amp0 = m.amp1 = 32767, m.shape = 64 << 8;
            if (k == 1u)
                m.at_shp = 8000, m.shape += 8000;
            memset(o, 0, sizeof a), fm6_render(T, w, o, CTL, &m);
        }
        CHECK(memcmp(a, b, sizeof a), "AFTERTOUCH > SHAPE does nothing");
        CHECK(!memcmp(a, c, sizeof a), "AFTERTOUCH > SHAPE moves the feedback; the LFO at 0 nothing");
    }
    printf("shared_dx7: b. %u presets, 15 values end to end\n", ENG_FM6.npresets);
    /* c */
    for (i = n = 0; i < 2008u; i++) {
        up_rec_t r;
        int16_t v[P_NALL];
        uint8_t pkd[FM6_PACKED];
        int32_t alg, fb;
        memset(&r, 0, sizeof r);
        r.used = UP_USED, r.ver = UP_VER, r.engine = ENGI_FM6, r.np = P_COUNT, r.name[0] = 'A';
        for (k = 0; k < P_E0; k++)
            r.p[k] = TP[k].def;
        r.p[P_ATK] = 0, r.p[P_DEC] = 0, r.p[P_SUS] = 127, r.p[P_REL] = 0;
        r.p[P_E7] = (int16_t)(i < 8u ? i : sc_rnd(8));
        if (i >= 8u)
            r.p[P_E0] = (int16_t)sc_rnd(33), r.p[P_E1] = (int16_t)((int32_t)sc_rnd(15) - 7), r.p[P_E2] = (int16_t)((int32_t)sc_rnd(128) - 64),
            r.p[P_E3] = (int16_t)((int32_t)sc_rnd(33) - 16), r.p[P_E4] = (int16_t)((int32_t)sc_rnd(128) - 64),
            r.p[P_E6] = (int16_t)sc_rnd(128), r.p[P_LD_SHP] = (int16_t)sc_rnd(60);
        up_values(&r, v);
        fm6_slot_get((uint32_t)r.p[P_E7], pkd);
        alg = r.p[P_E0] ? r.p[P_E0] : (pkd[110] & 31) + 1, fb = clamp((pkd[111] & 7) + r.p[P_E1], 0, 7);
        CHECK(v[P_E0] == alg && v[P_E1] == fb, "c: %u: ALG %d FB %d, want %d %d", i, v[P_E0], v[P_E1], alg, fb);
        CHECK(!v[P_ATK] && v[P_DEC] == 64 && v[P_SUS] == 64 && v[P_REL] == 64 && !v[P_LD_SHP] && !v[DX7_OFF], "c: %u: the rest", i);
        for (k = 0; k < P_NALL; k++)
            CHECK(v[k] >= up_desc(ENGI_FM6, k)->min && v[k] <= up_desc(ENGI_FM6, k)->max, "c: %u: value %u %d", i, k, v[k]);
        if (i < 108u) {
            preset(0), memcpy(T->p, v, sizeof T->p), fm6_track_loaded(T), run(1), quiet();
            trk_note_on(T, 60, 100), run(100);
            CHECK(pk > 100 && pk < 2.5 * VOICE_FS, "c: %u: peak %.0f", i, pk);
        }
    }
    printf("shared_dx7: c. sounds of before 2.6\n");
    /* d */
    {
        uint8_t pkd[FM6_PACKED];
        int16_t v[P_NALL];
        memcpy(pkd, FM6_FACTORY[6], sizeof pkd);         /* DRAWBARS into B3: ALG 32, FB 0 */
        flash_ok = 1;
        CHECK(!fm6_bank_put(2, pkd), "d: B3 stored");
        preset(0);
        T->p[P_E7] = 10, run(3);
        CHECK(T->p[P_E0] == 32 && T->p[P_E1] == 0 && fm6_patch[0][FP_ALG] == 31, "d: PTCH B3: ALG %d FB %d", T->p[P_E0], T->p[P_E1]);
        T->p[DX7_OFF] = 0x15, T->p[P_SUS] = 90, T->p[P_LD_SHP] = 7, T->p[P_E1] = 6;
        CHECK(!up_store(5, "MINE"), "d: stored");
        up_cvalues(up_crec(5), v);
        for (k = 0; k < P_NALL; k++)
            if (!param_kept(k) && !fm6_view(T, k))
                CHECK(v[k] == T->p[k], "d: value %u: %d, stored %d", k, v[k], T->p[k]);
        memcpy(pkd, FM6_FACTORY[3], sizeof pkd);         /* BRASS SECT over it: ALG 5, FB 5 */
        CHECK(!fm6_bank_put(2, pkd), "d: B3 again");
        run(2);
        CHECK(T->p[P_E0] == 5 && T->p[P_E1] == 6, "d: the part on B3 hears it: ALG %d, its own FB %d", T->p[P_E0], T->p[P_E1]);
        CHECK(!up_load_to(T, 5), "d: loaded");
        run(20);
        CHECK(T->p[P_E0] == 5 && T->p[P_E1] == 6 && T->p[DX7_OFF] == 0x15 && T->p[P_SUS] == 90, "d: ALG %d FB %d OFF %d", T->p[P_E0],
              T->p[P_E1], T->p[DX7_OFF]);
        CHECK(!lnp_snd_edited(0), "d: as stored: not edited");
        T->p[DX7_X_OP] = 4, run(2);
        CHECK(T->p[DX7_X_ON] == 1 && !lnp_snd_edited(0), "e: OP 4: on, no edit");
        T->p[DX7_X_OP] = 5, run(2);
        CHECK(T->p[DX7_X_ON] == 0 && !lnp_snd_edited(0), "e: OP 5: off, no edit");
        T->p[DX7_X_ON] = 1, run(2);
        CHECK(T->p[DX7_OFF] == 0x05 && lnp_snd_edited(0), "e: OP 5 on: %d, an edit", T->p[DX7_OFF]);
        T->p[DX7_OFF] = 0x15, run(2);                   /* (QW-26-11: OFF itself written, the editor's TRACK_PARAM) */
        CHECK(T->p[DX7_OFF] == 0x15 && T->p[DX7_X_ON] == 0, "e: OFF written: %d, ON %d", T->p[DX7_OFF], T->p[DX7_X_ON]);
        T->p[DX7_OFF] = 0x05, run(2);
        CHECK(T->p[DX7_OFF] == 0x05 && T->p[DX7_X_ON] == 1, "e: OFF back: %d, ON %d", T->p[DX7_OFF], T->p[DX7_X_ON]);
        fm6_bank_put(2, 0), up_put(5, 0, 0);
    }
    /* e */
    CHECK(!strcmp(N_FM6_PATCH[7], "F8") && !strcmp(N_FM6_PATCH[8], "B1") && !strcmp(N_FM6_PATCH[34], "B27") &&
          !strcmp(N_FM6_PATCH[35], "F9"), "e: PTCH's numbers");
    for (i = 0; i < FM6_NSLOT; i++) {
        preset(1), T->p[P_E7] = (int16_t)i, run(2);
        CHECK(T->p[P_E0] == fm6_patch[0][FP_ALG] + 1 && T->p[P_E1] == fm6_patch[0][FP_FB], "e: PTCH %s: its ALG and FB", N_FM6_PATCH[i]);
    }
    printf(fails ? "shared_dx7: %d FAILED\n" : "shared_dx7: OK\n", fails);
    return fails != 0;
}
