/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* J-OBX driven by hand, the same in every host (tests/shared_obx_test.c: LIVEnPERF's; the J Edition's: this file after
 * its hostsim.c with main renamed, printing obx_drv's hashes: how OBX_REF was made, from yei/firmware/src/eng_obx.c in
 * b1a27a7a). -DDRV_FADE: SLOPE moved
 * under a sound, which LIVEnPERF's voice.c brings down first). Everything voice.c gives the engine is made here, so
 * only the engine is compared.
 * (2.7) The original's own controls (OBX_MAN; the J Edition's OBX_HW 3, its 0.9.7, b1a27a7a). The values by the engine's
 * own names; those a host keeps its own way through DRV_F1, DRV_SW, DRV_TRK, DRV_SWEEP (the J Edition's as they are here) */
#ifndef OBX_LFO_PIT
#define OBX_LFO_PIT(l, d) ((((l) * (d) * 3) >> 15) * 256)
#endif
#ifndef DRV_SWEEP
#define DRV_SWEEP(p, on) ((p)[OBX_PENV] = (int16_t)((on) ? 42 : 0))
#define DRV_F1(p, st) ((p)[OBX_FRQ1] = (int16_t)((st) + 60))
#define DRV_SW(p, b) ((p)[OBX_SW] = (int16_t)(b))
#define DRV_TRK(p, on) ((p)[OBX_TRK] = (int16_t)((on) ? 127 : 0))
#endif
#define DRV_N 64u
#ifndef DRV_HW
#define DRV_HW 3
#endif
static uint32_t drv_s;
static int32_t drv_r(int32_t lo, int32_t hi)
{
    drv_s ^= drv_s << 13, drv_s ^= drv_s >> 17, drv_s ^= drv_s << 5;
    return lo + (int32_t)((drv_s >> 3) % (uint32_t)(hi - lo + 1));
}
static void drv_vals(int16_t *p, uint32_t one)               /* one: a single value moves */
{
    uint32_t k = one ? (uint32_t)drv_r(0, 27) : 99u;
#define V(n, id, lo, hi) if (!one || k == (n)) p[id] = (int16_t)drv_r(lo, hi)
    V(0, OBX_WAV1, 0, 3); V(1, OBX_WAV2, 0, 3); V(2, OBX_FRQ2, -24, 36); V(3, OBX_DET, 0, 60);
    V(4, OBX_CUT, 0, 127); V(5, OBX_RES, 0, 127); V(7, OBX_FENV, -64, 63);
    V(8, OBX_FATK, 0, 90); V(9, OBX_FDEC, 0, 127); V(10, OBX_FSUS, 0, 127); V(11, OBX_FREL, 0, 127);
    V(13, OBX_SYNC, 0, 1); V(14, OBX_PW, -64, 63); V(15, OBX_LDST, 0, 15);
    V(16, OBX_DRIFT, 0, 127); V(17, OBX_POLE, 0, 1);
    if (!one || k == 18u) p[OBX_NOISE] = (int16_t)(drv_r(0, 1) ? drv_r(0, 127) : 0);
    if (!one || k == 19u) DRV_SWEEP(p, drv_r(0, 1));
    if (!one || k == 6u) DRV_SW(p, drv_r(0, 15));
    if (!one || k == 12u) DRV_TRK(p, drv_r(0, 1));
    if (!one || k == 25u) DRV_F1(p, drv_r(-24, 36));
    V(20, P_LD_PIT, 0, 63); V(22, P_LD_SHP, -64, 63); V(23, P_LWAVE, 0, 4);
    V(24, P_LPOL, 0, 1);
#undef V
}
static uint64_t obx_drv(uint32_t sc, int32_t *peak)          /* scenario sc: 3 voices, 300 blocks */
{
    track_t *t = &trk[0];
    int32_t out[CTL], env[3], lfo = 0;
    uint64_t h = 14695981039346656037ull;
    uint32_t b, i, j;
    drv_s = 0x1234567u + sc * 7919u;
    memset(t->v, 0, sizeof t->v);
    for (i = 0; i < P_E0; i++)
        t->p[i] = TP[i].def;
    t->engine = t->eng_req = ENGI_OBX;
    memset(obx_part(t), 0, sizeof(obx_part_t));
    drv_vals(t->p, 0);
    t->p[P_VOICE] = sc % 5u == 4u ? V_UNISON : V_POLY;
#ifdef OBX_HW
    t->p[OBX_HW] = DRV_HW;
#endif
    t->lfo_val = 0, t->lfo_fade = 32767;
    for (i = 0; i < 3u; i++) {
        voice_t *v = &t->v[i];
        v->active = v->gate = 1, v->stage = 1, v->vel = 100;
        v->pitch16 = v->pitch_cur = drv_r(24, 96) * 16;
        obx_note_on(t, v);
        env[i] = 0;
    }
    *peak = 0;
    for (b = 0; b < 300u; b++) {
        int32_t lf = mulq15(t->lfo_val, t->lfo_fade), d;
        if (b % 40u == 39u) {
            int32_t pole = t->p[OBX_POLE];
            drv_vals(t->p, 1);
#ifndef DRV_FADE
            for (i = 0; i < 3u && pole != t->p[OBX_POLE]; i++)
                t->v[i].env_out = 0;                     /* (as after LIVEnPERF's PE_DIP) */
#endif
        }
        d = OBX_LFO_PIT(lf, t->p[P_LD_PIT]);
        lfo += 900;
        t->lfo_val = t->p[P_LWAVE] == 3 ? ((lfo >> 14) & 1 ? 32767 : -32767) : (lfo & 0xFFFF) - 32768;
        if (t->p[P_LPOL])
            t->lfo_val = (t->lfo_val + 32768) >> 1;
        obx_block(t);
        memset(out, 0, sizeof out);
#ifdef DRV_LEFT
        memset(DRV_LEFT(t), 0, sizeof out);
#endif
        for (i = 0; i < 3u; i++) {
            voice_t *v = &t->v[i];
            vmod_t m;
            int32_t a;
            memset(&m, 0, sizeof m);
            if (b == 200u + i * 20u)
                v->gate = 0, v->stage = 3;
            if (b == 280u && !i)                         /* played again */
                v->gate = 1, v->stage = 1, v->active = 1, obx_note_on(t, v);
            env[i] += v->gate ? (32767 - env[i]) / 4 : -(env[i] / 16);
            a = obx_amp(t, v, env[i]);
            m.amp0 = v->env_out, m.amp1 = v->env_out = mulq15(a, 100 * 258);
            m.pitch16 = clamp(v->pitch_cur + (d >> 8), 0, 2047);
            m.fine = (int32_t)i * 7 - 7 + (((d & 255) * 3792) >> 16);
            m.cutoff = (lf * t->p[P_LD_FLT]) >> 7;
            m.shape = (64 << 8) + ((lf * t->p[P_LD_SHP]) >> 7);
            obx_render(t, v, out, CTL, &m);
        }
        for (j = 0; j < CTL; j++) {
            int32_t a = out[j] < 0 ? -out[j] : out[j];
            *peak = a > *peak ? a : *peak;
            h = (h ^ (uint32_t)out[j]) * 1099511628211ull;
#ifdef DRV_LEFT
            h = (h ^ (uint32_t)DRV_LEFT(t)[j]) * 1099511628211ull;
#endif
        }
    }
    return h;
}
