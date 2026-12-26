/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF 2.6: J-PRO, the engine shared with the J Edition (shared/engines/je_pro.c).
 *   the same samples as the J Edition's own source, 200 random sounds (their hashes: tests/shared_pro_drive.h);
 *   the original's figures, from the J Edition's yei_pro_test.c: the resonance in tune, KEY TRACK, POLY MOD's reach, the
 *   pulse's width, the filter's envelope on its own; no DC;
 *   every value over its range: bounded; a value turned, or a note again over itself: no click;
 *   a sound of before 2.6 (from25): every one in range and heard, the factory's as loud as they were (+-2.5 dB);
 *   a USER sound stored and read: the same values.
 *   -DPRO_TEST_OLD: the engine with JE_OLD_LAW 1 (the J Edition's build), the sounds of before 0.6.4 too.
 *   gcc -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o out tests/shared_pro_test.c -lm */
#define PRO_TEST_ROUT 1                 /* (after 2.7) LIVEnPERF plays no sound of PRO_ROUT's kind and builds je_pro.c
                                        * without it (PRO_NO_ROUT); here the file whole, against the J Edition's samples */
#include "editor_host.c"
#include <math.h>
#include "shared_pro_drive.h"
static int fails;
#define CHK(ok, ...) do { int ok_ = (ok); printf("pro: "); printf(__VA_ARGS__); printf("  %s\n", ok_ ? "ok" : "FAIL"); fails += !ok_; } while (0)
static const uint32_t YEI[200] = {
    0x4CCE80A1u, 0x18B0CEC1u, 0x967F9C91u, 0xA4B5BBBFu, 0x7665206Fu, 0xA6436347u, 0x865741ABu, 0xD17CC315u,
    0xFA39CDADu, 0x0663CDEFu, 0xE345711Bu, 0xFBFB5363u, 0xC7874787u, 0x38A06201u, 0xA039020Bu, 0x7356197Fu,
    0x8BE0AFBBu, 0xFE57169Bu, 0x974B34BDu, 0xEDB112ADu, 0x8DF9F0D3u, 0x0AAFA0F1u, 0x9D743E27u, 0x5B39440Bu,
    0xDA8EB0D5u, 0x2C20A46Fu, 0x82A0A769u, 0xC7C20401u, 0x7E88011Bu, 0x27633A89u, 0x8C6464B1u, 0xE8AA1675u,
    0xD9C514C7u, 0x2887F1E7u, 0x1C56D115u, 0x2EDC9BE9u, 0xD78DAA63u, 0xFF04DBAFu, 0xE7FAFD4Fu, 0xA614F45Du,
    0x3C586DDFu, 0xA5B99493u, 0x76DE3FC3u, 0xE19339F1u, 0x7A568EADu, 0x48B58D23u, 0x05694D9Fu, 0xF44B7F9Du,
    0x30C48E03u, 0x8796B363u, 0xFD96AA9Du, 0x9972FD5Bu, 0xE0C62683u, 0xBE9E2EC3u, 0xC4F6B3C7u, 0x27A4D447u,
    0x55B21259u, 0x5D6C0DA3u, 0xD86ACBE3u, 0xD93D80C9u, 0x275A66EFu, 0xD3127283u, 0x086C6927u, 0x3998980Fu,
    0x50FE4059u, 0xEFE4A561u, 0x0FF49D63u, 0x1FC61879u, 0x31901CBFu, 0xB635B9C7u, 0x9067CF4Fu, 0xC579433Fu,
    0x37E3CEBBu, 0x13120673u, 0xA859D157u, 0x5B0B3DD9u, 0xC148C78Du, 0x130AD171u, 0x20CF9971u, 0xA5474271u,
    0x568150ADu, 0x82327DFDu, 0x0C5B541Du, 0x10071E8Du, 0x625BB577u, 0x16393535u, 0x4AD41199u, 0x1919F6D3u,
    0xEF80A11Du, 0x17A855A1u, 0x47C520E9u, 0xA0BF818Bu, 0xA90CFCC3u, 0x7C60D50Du, 0xA48AF001u, 0xC725F17Bu,
    0xE72C1E37u, 0x982E6C01u, 0x6F901CFFu, 0x6EA36F33u, 0x0285B0B5u, 0xA14B8FF3u, 0x57037AEDu, 0x6F01BABFu,
    0x452B4B0Du, 0x7AF832BFu, 0x1E1E3805u, 0x7378C39Bu, 0xF959477Bu, 0xE6630B25u, 0x34FA50F5u, 0x99D92313u,
    0xB3ADCD05u, 0xBADC3B3Bu, 0x1F34C5ABu, 0x23004DD9u, 0x35EBE509u, 0x27AD410Fu, 0xD758180Fu, 0x45A54BC3u,
    0x5194C841u, 0xCDBF1F11u, 0x7E7D8EABu, 0x75794A41u, 0x38C54A25u, 0x4DE4222Du, 0x3F34558Bu, 0x7B3C99BFu,
    0xC5C98993u, 0x6D71BA01u, 0xF6E3501Fu, 0x7D3C8E65u, 0xCFB9F137u, 0x9AB38331u, 0x39722487u, 0xAF5E2B91u,
    0x6A3380E7u, 0xB584D50Fu, 0xCFB5537Bu, 0xA3A52D2Fu, 0xD447B1F7u, 0xF60A5A85u, 0xAD7DF5EBu, 0xCAF9F2E1u,
    0xAF39EDB9u, 0xE88F7695u, 0x2B4B6BE3u, 0x8640A5DDu, 0xD22E21CBu, 0xBD9ED361u, 0x84CCA94Bu, 0xA5D0B59Du,
    0xEF75B353u, 0xC22F5AE5u, 0x1CB32353u, 0xCE020177u, 0x3A295101u, 0xFA6B3387u, 0x61BEC17Bu, 0xB161EB69u,
    0xE5E76B3Fu, 0x3666089Bu, 0xC9605AB1u, 0xB95CC297u, 0xD3679BDFu, 0x444B333Fu, 0x499F8C0Bu, 0x4CE051F1u,
    0x017EF9D5u, 0x5CAA8C5Bu, 0x1B59D157u, 0x5002F8AFu, 0xE9657487u, 0xC5A31C83u, 0xC4A3028Du, 0x72CD38CDu,
    0x6A7A0CB9u, 0xF68C52D1u, 0xCEA7D8CBu, 0xCEF696BFu, 0xE0FCD139u, 0x39675611u, 0xC379A9EBu, 0x420B06EBu,
    0xC9139D35u, 0x76B54305u, 0xDA588927u, 0x4C8A7FC3u, 0x5299E91Fu, 0x7103C2F5u, 0xE89B25EFu, 0xE89C6B95u,
    0x873079F9u, 0x727CEC3Fu, 0x79AE1E8Bu, 0x9899D6FFu, 0x9343EAF1u, 0x4C25F11Bu, 0x86255A95u, 0x4C6F22E9u,
};
#ifdef PRO_TEST_OLD
static const uint32_t YEI0[120] = {                     /* (the sounds saved before 0.6.4) */
    0x8073E8FFu, 0xB8A80EDFu, 0x1D76186Du, 0x8F898CCBu, 0x8E303E09u, 0xEF5DC3C9u, 0x77775F11u, 0x797D5E17u,
    0x962D4363u, 0x71E0EA2Bu, 0xB87C4659u, 0xE51FD111u, 0xED680077u, 0x68E7904Bu, 0x4241F591u, 0x449CED15u,
    0xEF745827u, 0x0AB771B7u, 0xF3CCCE99u, 0x39B572A7u, 0xEE844663u, 0x2F418CE9u, 0x89058977u, 0x873A48D7u,
    0x97608463u, 0x825A1EB9u, 0x72B8EF9Fu, 0x38DB374Fu, 0x18FC3E1Du, 0x45F90E59u, 0x1FC2E813u, 0xEC03D9B7u,
    0xF5D7A04Fu, 0xBFE3AD01u, 0x5277F12Bu, 0x77DFD939u, 0xF817244Fu, 0x7DE0593Fu, 0x0F493B8Fu, 0x0C913D8Fu,
    0x7A15C04Fu, 0x93E41CD9u, 0xA4330241u, 0xABCAEC9Fu, 0x275E6ADFu, 0x8D262F4Fu, 0xE96088DBu, 0x2C613035u,
    0xBC17901Bu, 0x1B4A2B43u, 0xE1A6FCB3u, 0x50F07C17u, 0x687CBF87u, 0xE196FEE7u, 0xEBEAEDD3u, 0x4C05B39Bu,
    0xBB956F29u, 0xB0401943u, 0x58A65E39u, 0xFA519F83u, 0x201D61B1u, 0xE0335D2Fu, 0x03405071u, 0x1170CE5Du,
    0xC03A76C9u, 0x0F32A3E1u, 0xFC2FCF1Bu, 0x8E503BF7u, 0x0E493C2Fu, 0xB00371A9u, 0xCB56FFBFu, 0x668F2E1Bu,
    0x6607761Bu, 0x6946AA8Du, 0x271DDF97u, 0x6EA18029u, 0xF11F9905u, 0xD2212F27u, 0x8851E1DDu, 0xA14CA65Du,
    0xF0E00D0Bu, 0xBD068215u, 0x9300F1CDu, 0x412160A7u, 0xF959C891u, 0x58635843u, 0x026DB45Du, 0x0657AD1Bu,
    0x430F3CAFu, 0xA84729FDu, 0xBCD6E5DBu, 0x79C8915Bu, 0x5248C5DFu, 0xE8551CBFu, 0x17F9A44Fu, 0xA964F971u,
    0x71D01F07u, 0x91B1FF2Du, 0xF281111Du, 0xCEC3B9A5u, 0xF8A8BBEFu, 0x8D58B4F1u, 0x8C04AD8Du, 0x3FF29BADu,
    0x6043349Du, 0x913C2B6Bu, 0x5E169C43u, 0x5B2CDB03u, 0xE8DA2407u, 0x457F1AD9u, 0x0AD6BC37u, 0xE75CCC4Du,
    0xDF0A6F1Fu, 0x9F4F66C9u, 0x5FF9A88Fu, 0x2BDB7953u, 0x2DFF5D87u, 0x0E714BBFu, 0xDB154BB1u, 0x68F4AD9Fu,
};
#endif
static void same(void)
{
    uint32_t c, bad = 0;
    int32_t pk, mx = 0;
#ifdef PRO_TEST_OLD
    host_tracks_init();
    for (pd_law = 0, c = 0; c < 120u; c++)
        bad += pd_case(c, &pk) != YEI0[c];
    CHK(!bad, "JE_OLD_LAW 1, 120 sounds saved before 0.6.4: %u differ", (unsigned)bad);
    pd_law = 1, bad = 0;
#endif
    host_tracks_init();
    for (c = 0; c < 200u; c++) {
        bad += pd_case(c, &pk) != YEI[c];
        mx = pk > mx ? pk : mx;
    }
    CHK(!bad && mx > 5000 && mx < 100000, "200 sounds (80 by the original's laws), sample by sample the J Edition's: %u differ (peak %d)", (unsigned)bad, mx);
}
static double buf[FS];
static void load(track_t *t, uint32_t pi)
{
    host_tracks_init();
    memset(t->v, 0, sizeof t->v);
    host_preset(t, ENGI_POLYMOD, pi);
    t->p[P_AMODE] = 0;
}
static track_t *plain(void)                             /* INIT, A alone, the filter open and still */
{
    track_t *t = &trk[0];
    load(t, 4);
    t->p[P_E0] = t->p[P_E1] = t->p[P_E2] = t->p[P_E3] = t->p[P_E4] = t->p[P_E7] = 0;
    t->p[P_E6] = 127;
    t->p[P_ATK] = 0, t->p[P_SUS] = 127, t->p[P_REL] = 0, t->p[P_ED_FLT] = 0;
    t->p[P_X8] = 0, t->p[P_X9] = 0, t->p[P_X10] = 127, t->p[P_X11] = 0;
    return t;
}
static voice_t *vo(track_t *t)
{
    uint32_t i;
    for (i = 0; i < NVOICE && !t->v[i].active; i++)
        ;
    return &t->v[i % NVOICE];
}
static void render(track_t *t, double *x, uint32_t n)
{
    int32_t o[CTL];
    uint32_t f, i;
    for (f = 0; f < n; f += CTL) {
        track_render(t, o, CTL);
        for (i = 0; x && i < CTL && f + i < n; i++)
            x[f + i] = o[i];
    }
}
static double rms(const double *x, uint32_t n, double *dc)
{
    double s = 0, q = 0;
    uint32_t i;
    for (i = 0; i < n; i++)
        s += x[i], q += x[i] * x[i];
    *dc = s / n;
    return sqrt(q / n);
}
/* the filter struck, then left: does it sing, at what pitch */
static double ring(int32_t cut, int32_t res, double *hz)
{
    int32_t st[4] = {0}, i, y, py = 0;
    pro_coef_t q;
    double pk = 0, first = 0, last = 0;
    uint32_t n = 0;
    pro_coef(&q, cut, (uint32_t)res * 312682u / 1000u);
    for (i = 0; i < 3 * (int32_t)FS; i++) {
        y = pro_filter(i < 400 ? 16000 : 0, st, &q);
        if (i > 2 * (int32_t)FS) {
            pk = abs(y) > pk ? abs(y) : pk;
            if (py < 0 && y >= 0) {
                double at = i - (double)y / (y - py);
                if (!n++)
                    first = at;
                last = at;
            }
        }
        py = y;
    }
    *hz = n > 2 ? (n - 1) * FS / (last - first) : 0;
    return pk;
}
static double cut_of(const voice_t *v) { return ((int32_t)((uint32_t)v->s[5] >> 15) - 32513) / 256.0 * 9.0588 / 127.0; }   /* octaves */
static void figures(void)
{
    static const uint8_t C[] = {8, 40, 80, 112};
    static const double W[3] = {0, 0.214, 1};
    uint32_t i, k, was;
    for (i = 0; i < NELEM(C); i++) {
        double f0 = 30.0 * pow(16000.0 / 30.0, C[i] / 127.0), hz, h, pk = ring(C[i] << 8, 127, &hz), ct = hz > 0 ? 1200 * log2(hz / f0) : 999;
        CHK(pk > 3000 && fabs(ct) < 12 && ring(C[i] << 8, 100, &h) < 1500, "the filter at %5.0f Hz sings at RES 127 (%+.1f cents), not at 100", f0, ct);
    }
    for (k = 0; k < 3u; k++) {
        double c[2];
        for (i = 0; i < 2u; i++) {
            track_t *t = plain();
            t->p[P_E6] = 60, t->p[P_X1] = (int16_t)k;
            trk_note_on(t, 48 + 24 * i, 100);
            render(t, 0, 640);
            c[i] = cut_of(vo(t));
        }
        CHK(fabs((c[1] - c[0]) / 2 - W[k]) < 0.005, "TRK %s: %.3f octaves an octave", N_PM_TK[k], (c[1] - c[0]) / 2);
    }
    for (k = 64; k < 128u; k += 63u) {                  /* the envelope on A's pitch: 32.6, 48 semitones */
        track_t *t = plain();
        double s[2] = {0, 0};
        uint32_t j;
        for (j = 0; j < 2u; j++) {
            t = plain();
            t->p[P_E4] = j ? (int16_t)k : 0, t->p[P_X5] = 9;   /* (after 2.7: the sound the original's kind, FREQ A lit) */
            trk_note_on(t, 24, 100);
            render(t, 0, 640);
            for (i = 0, was = vo(t)->ph[0]; i < 1000u; i++)
                render(t, 0, CTL), s[j] += (uint32_t)(vo(t)->ph[0] - was), was = vo(t)->ph[0];
        }
        s[0] = 12 * log2(s[1] / s[0]);
        CHK(fabs(s[0] - (k == 64u ? 32.6 : 48)) < 0.7, "PMOD %u, E>A: %+.1f semitones", (unsigned)k, s[0]);
    }
    for (k = 0; k < 3u; k++) {                          /* PW: 4 .. 96 % */
        static const int8_t P[3] = {-64, 0, 63};
        static const double D[3] = {96, 50, 4};
        track_t *t = plain();
        double lo = 1e9, hi = -1e9, dc, r;
        uint32_t n = 0;
        t->p[P_E0] = 1, t->p[P_X0] = P[k];
        trk_note_on(t, 36, 100);
        render(t, 0, FS / 2);
        render(t, buf, FS / 2);
        for (i = 0; i < FS / 2u; i++)
            lo = fmin(lo, buf[i]), hi = fmax(hi, buf[i]);
        for (i = 0; i < FS / 2u; i++)
            n += buf[i] > (lo + hi) / 2;
        r = 100.0 * n / (FS / 2u);
        CHK(fabs(r - D[k]) < 1.5 || fabs(100 - r - D[k]) < 1.5, "PW %d: %.1f %% wide", P[k], r);
        r = rms(buf, FS / 2, &dc);
        CHK(fabs(dc) < r / 15, "PW %d: DC %.0f in %.0f RMS", P[k], dc, r);
    }
    {
        track_t *t = plain();
        double c0, c1;
        t->p[P_E6] = 40, t->p[P_ED_FLT] = 32, t->p[P_X9] = 90, t->p[P_X10] = 0;
        trk_note_on(t, 60, 64);                         /* (no accent, the SMK-37's from 64) */
        render(t, 0, CTL);
        c0 = cut_of(vo(t));
        render(t, 0, 2 * FS);
        c1 = cut_of(vo(t));
        CHK(fabs(c0 - c1 - 4.5) < 0.1 && vo(t)->env_out > 3000, "ENV FLT: %.2f octaves, over while the volume is held", c0 - c1);
    }
}
static const uint8_t KN[] = {P_E0, P_E1, P_E2, P_E3, P_E4, P_E5, P_E6, P_E7, P_X0, P_X1, P_X8, P_X9, P_X10, P_X11, P_ED_FLT, P_ED_SHP, P_ED_PIT,
                             P_LRATE, P_LWAVE, P_LD_PIT, P_LD_FLT, P_LD_SHP, P_LD_AMP, P_ATK, P_DEC, P_SUS, P_REL, P_DETUNE, P_GLIDE};
static uint32_t rs = 12345;
static uint32_t rnd(uint32_t n) { return ((rs = rs * 1664525u + 1013904223u) >> 12) % n; }
static void ranges(void)
{
    track_t *t = &trk[0];
    double pk = 0;
    uint32_t i, j, q, bad = 0;
    int32_t o[CTL];
    load(t, 0);
    t->p[P_VOICE] = V_POLY;
    for (i = 0; i < 6000u; i++) {
        uint32_t n = 24u + rnd(84);
        for (j = 0; j < 4u; j++) {
            uint32_t id = KN[rnd(sizeof KN)], r = rnd(4);
            const param_desc_t *d = up_desc(ENGI_POLYMOD, id);
            t->p[id] = r ? (int16_t)(d->min + (int32_t)rnd((uint32_t)(d->max - d->min + 1))) : rnd(2) ? d->min : d->max;
        }
        trk_note_on(t, n, 1u + rnd(127));
        for (j = 0; j < 24u; j++) {
            track_render(t, o, CTL);
            for (q = 0; q < CTL; q++)
                pk = fmax(pk, abs(o[q]));
        }
        for (q = 0; q < NVOICE; q++)
            bad += abs(t->v[q].s[0]) > 1 << 27 || abs(t->v[q].s[3]) > 1 << 27 || abs(t->v[q].s[4] >> 8) > 131072;
        if (rnd(3))
            trk_note_off(t, n);
    }
    CHK(!bad && pk > 1000 && pk < 8 * 48000, "6000 random sounds and notes: the peak of eight voices %.0f, the states in range", pk);
}
/* a value turned at once under a held note: the largest step from a sample to the next in the blocks after it, over the
 * largest of the sound's own: before, once it is there, and in those same blocks with the value there from the start (an
 * envelope still falls) */
static double step(uint32_t pi, uint32_t k, uint32_t id, int32_t from, int32_t to, int32_t rt)
{
    track_t *t = &trk[0];
    double own = 200, w = 0;
    uint32_t i, r;
    for (r = 0; r < 2u; r++) {
        load(t, pi);
        t->p[P_SUS] = 127, t->p[id] = (int16_t)(r ? to : from);
        if (rt >= 0)
            t->p[P_E5] = (int16_t)rt;
        trk_note_on(t, 48 - t->p[P_TRANS], 100);
        render(t, 0, (400u + 7u * k) * CTL);
        render(t, buf, 4096u);
        t->p[id] = (int16_t)to;
        render(t, buf + 4096, 16384u);
        for (i = 1; i < 20480u; i++) {
            double d = fabs(buf[i] - buf[i - 1u]);
            if (r || i < 4096u || i >= 12288u)
                own = fmax(own, d);
            else if (i < 4096u + 512u)
                w = fmax(w, d);
        }
    }
    return w / own;
}
static void clicks(void)
{
    static const struct { uint8_t id; int8_t rt; } K[] = {{P_E3, -1}, {P_E4, PRO_R_EPW}, {P_E4, PRO_R_BPW}, {P_E4, PRO_R_BFL}, {P_E4, PRO_R_ALL},
                                                    {P_E6, -1}, {P_E7, -1}, {P_X0, -1}, {P_X1, -1}, {P_ED_FLT, -1}, {P_ED_SHP, -1}};
    uint32_t i, k, d, pi;
    for (i = 0; i < NELEM(K); i++) {
        const param_desc_t *q = up_desc(ENGI_POLYMOD, K[i].id);
        double w = 0, a;
        uint32_t at = 0;
        for (pi = 0; pi < NELEM(POLYMOD_PRESETS); pi++) {
            for (k = 0; k < 6u; k++)
                for (d = 0; d < 2u; d++) {
                    a = step(pi, k, K[i].id, d ? q->max : q->min, d ? q->min : q->max, K[i].rt);
                    if (a > w)
                        w = a, at = pi;
                }
        }
        CHK(w < 1.6, "%s%s%s over its whole range at once under a held note: its largest step %.2f of the sound's own (%s)",
            q->label, K[i].rt < 0 ? "" : " ", K[i].rt < 0 ? "" : N_PM_RT[K[i].rt], w, POLYMOD_PRESETS[at].name);
    }
    {   /* a note again over itself (MONO): no step over the sound's own */
        double w = 0;
        uint32_t at = 0;
        for (pi = 0; pi < NELEM(POLYMOD_PRESETS); pi++)
            for (k = 0; k < 8u; k++) {
                track_t *t = &trk[0];
                double own = 1, r = 0;
                uint32_t n;
                load(t, pi);
                t->p[P_VOICE] = V_MONO, n = (uint32_t)(48 - t->p[P_TRANS]);
                trk_note_on(t, n, 100);
                render(t, buf, (300u + 7u * k) * CTL);
                for (i = 4000; i < (300u + 7u * k) * CTL; i++)
                    own = fmax(own, fabs(buf[i] - buf[i - 1]));
                d = i - 1u, buf[0] = buf[d];
                trk_note_on(t, n, 100);
                render(t, buf + 1, 8u);
                for (i = 1; i < 9u; i++)
                    r = fmax(r, fabs(buf[i] - buf[i - 1]));
                if (r / own > w)
                    w = r / own, at = pi;
            }
        CHK(w < 1.5, "a note again over itself: its largest step %.2f of the sound's own (%s)", w, POLYMOD_PRESETS[at].name);
    }
}
/* POLYMOD's factory sounds of 2.5.1: e, ADSR, FILTER ENV, trim; each as loud as it was there (RMS of C3 0.2 .. 1 s, dB) */
static const struct { int8_t e[8]; uint8_t env[4]; int8_t f, trim; double db; } OLD[12] = {
    {{2, 0, 7, 0, 90, 0, 84, 30}, {0, 90, 90, 30}, 20, 11, 77.8},   /* SYNC SWEEP */
    {{0, 0, 7, 70, 0, 0, 52, 26}, {18, 80, 100, 40}, 44, 0, 74.3},   /* POLY BRASS */
    {{1, 1, 19, 60, 70, 3, 80, 20}, {0, 70, 56, 60}, 10, 20, 79.4},   /* BELL MOD */
    {{0, 3, 12, 0, 18, 3, 60, 18}, {60, 90, 110, 80}, 16, 3, 76.8},   /* WARM POLY */
    {{0, 0, 7, 60, 0, 0, 70, 20}, {0, 64, 127, 16}, 0, -6, 73.6},   /* INIT */
    {{0, 0, 12, 50, 0, 0, 56, 10}, {70, 90, 115, 80}, 20, -5, 73.8},   /* POLY PAD */
    {{1, 3, 0, 0, 40, 3, 64, 10}, {50, 90, 120, 70}, 10, -4, 74.1},   /* PWM STRING */
    {{0, 1, 19, 40, 50, 4, 66, 20}, {40, 90, 100, 90}, 10, 0, 75.0},   /* BELL PAD */
    {{2, 0, 5, 0, 40, 0, 60, 20}, {10, 80, 100, 40}, 40, 4, 75.7},   /* SYNC BRASS */
    {{2, 0, 7, 40, 60, 1, 76, 40}, {0, 70, 90, 20}, 50, 21, 81.3},   /* GROWL BASS */
    {{1, 1, 24, 40, 80, 3, 70, 20}, {0, 70, 40, 50}, 20, 18, 74.5},   /* METAL KEYS */
    {{2, 2, 12, 0, 100, 0, 70, 30}, {2, 80, 110, 36}, 30, 11, 77.9},   /* SWEEP LEAD */
};
/* (after 2.7) LIVEnPERF makes every sound of PRO_ROUT's kind the original's as it loads it (pro_sw_new) and plays none
 * (PRO_NO_ROUT): here, with the engine whole, the two are the same samples, every route but ALL (the original has no
 * such thing) and every wave of B */
static void made_new(void)
{
    static double x[2][4800];
    uint32_t rt, wb, k, i, bad = 0;
    for (rt = 0; rt < 5u; rt++)
        for (wb = 0; wb < 4u; wb++) {
            for (k = 0; k < 4u; k++) {                  /* (each twice: the first, after another sound's values) */
                track_t *t = plain();
                memset(t->v, 0, sizeof t->v);
                t->p[P_E0] = (int16_t)(rt & 3u), t->p[P_E1] = (int16_t)wb, t->p[P_E2] = 7, t->p[P_E3] = 60, t->p[P_E4] = 70;
                t->p[P_E5] = (int16_t)rt, t->p[P_E6] = 70, t->p[P_X5] = 0, t->p[P_X6] = 0;
                if (k >= 2u)
                    pro_sw_new(t->p);
                trk_note_on(t, 57, 100);
                render(t, x[k / 2u], 4800);
            }
            for (i = 0; i < 4800u && x[0][i] == x[1][i]; i++)
                ;
            bad += i < 4800u || !trk[0].p[P_X5];
        }
    CHK(!bad, "a sound of before made the original's kind: the same samples (%u of 20 differ)", bad);
}
static void old_sounds(void)
{
    uint32_t i, j, n = 0, quiet = 0, bad = 0;
    double w = 0, dc;
    int16_t v[P_NALL], c[P_NALL];
    for (i = 0; i < 2000u; i++) {
        up_defs(ENGI_POLYMOD, v);
        if (i < 12u) {
            for (j = 0; j < 8u; j++)
                v[P_E0 + j] = OLD[i].e[j];
            for (j = 0; j < 4u; j++)
                v[P_ATK + j] = OLD[i].env[j];
            v[P_ED_FLT] = OLD[i].f, v[P_ED_FX] = OLD[i].trim;
        } else {
            for (j = 0; j < sizeof KN; j++)
                if (KN[j] < P_X0) {
                    const param_desc_t *d = up_desc(ENGI_POLYMOD, KN[j]);
                    v[KN[j]] = (int16_t)(d->min + (int32_t)rnd((uint32_t)(d->max - d->min + 1)));
                }
            v[P_AT] = (int16_t)(rnd(16384) - 8192);
        }
        polymod_from25(v);
        memcpy(c, v, sizeof c);
        up_clampv(ENGI_POLYMOD, c);
        bad += memcmp(c, v, sizeof c) != 0;
        if (i < 12u) {
            track_t *t = &trk[0];
            double r;
            load(t, 4);
            memcpy(t->p, v, sizeof v);
            t->p[P_AMODE] = 0, t->p[P_VOICE] = V_POLY;
            trk_note_on(t, 48, 100);
            render(t, 0, 8832);
            render(t, buf, FS * 4 / 5);
            r = 20 * log10(rms(buf, FS * 4 / 5, &dc) + 1e-9) + v[P_ED_FX] / 2.0;
            quiet += r < 60;
            if (!LNP_VEL_SMK)                           /* (measured on the FM-1: the SMK-37's velocity is another) */
                w = fmax(w, fabs(r - OLD[i].db));
            n++;
        }
    }
    CHK(!bad, "2000 sounds of before 2.6 made this engine's: %u out of range", (unsigned)bad);
    CHK(!quiet && w < 2.5, ".. the %u factory ones, all heard, as loud as they were within %.1f dB", (unsigned)n, w);
}
/* eight keys held: eight voices, every one of them heard (the J Edition plays five; stored chords of six and more) */
static void chord(void)
{
    static const uint8_t N[8] = {48, 52, 55, 59, 62, 66, 69, 73};
    uint32_t i, j, pi, bad = 0;
    double pk = 0;
    for (pi = 0; pi < NELEM(POLYMOD_PRESETS); pi++) {
        track_t *t = &trk[0];
        uint32_t on = 0;
        load(t, pi);
        t->p[P_VOICE] = V_POLY, t->p[P_SUS] = 127;
        for (i = 0; i < 8u; i++)
            trk_note_on(t, N[i] - t->p[P_TRANS], 100);
        render(t, buf, 22016);
        for (i = 0; i < 8u; i++)
            for (j = 0; j < NVOICE; j++)
                if (t->v[j].active && t->v[j].gate && t->v[j].note == N[i] - t->p[P_TRANS] && t->v[j].env_out > 1000) {
                    on++;
                    break;
                }
        bad += on != 8u;
        for (i = 0; i < 22016u; i++)
            pk = fmax(pk, fabs(buf[i]));
    }
    CHK(!bad && !ENG_POLYMOD.poly, "a chord of eight notes, every factory sound: all eight sound (peak %.0f; %u without)", pk, (unsigned)bad);
}
static void store(void)
{
    uint32_t i, j, bad = 0, oldbad = 0;
    for (i = 0; i < 300u; i++) {
        int16_t v[P_NALL], r[P_NALL];
        up_crec_t c;
        for (j = 0; j < P_NALL; j++) {
            const param_desc_t *d = up_desc(ENGI_POLYMOD, j);
            v[j] = (int16_t)(d->min + (int32_t)rnd((uint32_t)(d->max - d->min + 1)));
        }
        pro_sw_new(v);                                  /* (after 2.7: read, a sound is never the kind of before) */
        up_pack(&c, ENGI_POLYMOD, "TEST", v, 1);
        up_cvalues(&c, r);
        for (j = 0; j < sizeof KN; j++)
            bad += r[KN[j]] != v[KN[j]];
        bad += !r[P_X5];
        c.kind &= (uint8_t)~UP_KIND_X;                  /* (as one of before: through from25) */
        up_cvalues(&c, r);
        oldbad += r[P_X8] != v[P_ATK] || r[P_X11] != v[P_REL] || r[P_ED_FLT] != v[P_ED_FLT] / 2;
    }
    CHK(!bad, "300 USER sounds stored and read: %u values changed", (unsigned)bad);
    {   /* (after 2.7) one stored as the kind of before, B on A's pitch: read, the original's kind, B's amount its own */
        int16_t v[P_NALL], r[P_NALL];
        up_crec_t c;
        up_defs(ENGI_POLYMOD, v);
        v[P_E4] = 70, v[P_E5] = PRO_R_BA, v[P_X5] = 0, v[P_X6] = 0;
        up_pack(&c, ENGI_POLYMOD, "TEST", v, 1);
        up_cvalues(&c, r);
        CHK(r[P_X5] == 9 && r[P_X6] == 70 && !r[P_E4], "a USER sound of the kind of before, read: the original's (%d %d %d)", r[P_X5], r[P_X6], r[P_E4]);
    }
    CHK(!oldbad, ".. and the same records without 2.6's mark: made this engine's (%u not)", (unsigned)oldbad);
}
static void factory(void)
{
    uint32_t i, j, bad = 0;
    for (i = 0; i < NELEM(POLYMOD_PRESETS); i++) {
        int16_t c[P_NALL];
        load(&trk[0], i);
        memcpy(c, trk[0].p, sizeof c);
        up_clampv(ENGI_POLYMOD, c);
        for (j = 0; j < P_NALL; j++)
            bad += c[j] != trk[0].p[j];
    }
    CHK(!bad && i <= 17u, "%u factory sounds (16 and INIT at most), every value in range", (unsigned)i);
}
int main(void)
{
    same();
#ifdef PRO_TEST_OLD                                     /* (the rest: LIVEnPERF's own, without the mark) */
    printf("pro: %s (%d FAIL)\n", fails ? "FAILED" : "all ok", fails);
    return fails != 0;
#endif
    figures();
    factory();
    ranges();
    clicks();
    made_new();
    old_sounds();
    chord();
    store();
    printf("pro: %s (%d FAIL)\n", fails ? "FAILED" : "all ok", fails);
    return fails != 0;
}
