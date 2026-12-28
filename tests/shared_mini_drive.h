/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* J-MINI's voices for the same-samples tests (shared_mini_test.c, shared_mini_old_test.c, shared_mini_ref.c): values all over
 * their ranges, block by block. The includer names the values (MINI_*), SETO3 SETTRK SETLAW, DRIVE_ON, DRIVE_RENDER */
#define NCASE 72u
#if BOARD_SMK37                                          /* (no accent, as the reference's: the FM-1's from 111, the SMK-37's from 65) */
#define DRIVE_VEL 64
#else
#define DRIVE_VEL 100
#endif
static uint32_t rs;
static int32_t rnd(int32_t lo, int32_t hi)               /* lo .. hi */
{
    rs = rs * 1664525u + 1013904223u;
    return lo + (int32_t)((rs >> 8) % (uint32_t)(hi - lo + 1));
}
/* law 0: before 0.6.4, 1: 0.6.4's, 2: the mark turned under the note, off and on again */
static uint32_t voice_hash(uint32_t k, uint32_t law)
{
    static track_t tt;
    track_t *t = &trk[0];
    voice_t *v = &t->v[0];
    vmod_t m;
    int32_t o[CTL], env = 0, x;
    uint32_t b, i, h = 2166136261u;
    rs = k * 7919u + 12345u;
    *t = tt;
    for (i = 0; i < 8u; i++)
        t->p[P_E0 + i] = (int16_t)rnd(0, i == 0u ? 3 : i == 1u ? 23 : 127);
    x = rnd(0, 15) - (law ? 0 : (int32_t)(k & 1u) * 16);   /* (under 0: "as before") */
    SETO3(t->p, x);
    x = rnd(0, 3) - (law ? 0 : (int32_t)(k & 2u) * 2);
    SETTRK(t->p, x);
    SETLAW(t->p, law != 0u);
    t->p[MINI_PW] = (int16_t)(law ? rnd(0, 63) : rnd(-63, 63));
    t->p[MINI_FATK] = (int16_t)(rnd(0, 1) ? rnd(0, 90) : 0), t->p[MINI_FDEC] = (int16_t)rnd(0, 110);
    t->p[MINI_FSUS] = (int16_t)rnd(0, 127), t->p[P_ED_FLT] = (int16_t)rnd(-64, 63);
    t->p[P_GLIDE] = (int16_t)(k & 1u ? 40 : 0);
    if (!law && k % 3u == 0u)
        t->p[MINI_FATK] = t->p[MINI_FDEC] = 0, t->p[MINI_FSUS] = 127;   /* (the volume's contour) */
    if (k == 0u)
        for (i = 2; i < 8u; i++)
            t->p[P_E0 + i] = 127;                         /* everything at its top */
    v->age = k + 1u, v->vel = DRIVE_VEL, v->gate = 1, v->active = 1, v->pitch16 = rnd(28, 96) * 16;
    v->pitch_cur = v->pitch16 - (int32_t)(k & 1u) * 100;
    DRIVE_ON(t, v);
    memset(&m, 0, sizeof m);
    for (b = 0; b < 400u; b++) {
        if (b == 120u)
            DRIVE_ON(t, v);
        if (b == 160u)
            t->p[MINI_CUT] = (int16_t)rnd(0, 127), t->p[MINI_EMPH] = (int16_t)rnd(0, 127);
        if (law == 2u && (b == 60u || b == 200u))
            SETLAW(t->p, b == 200u);
        if (b == 300u)
            v->gate = 0;
        env += v->gate ? (32767 - env) >> 4 : -(env >> 5);
        v->env = env << 9;
        m.envq15 = env;
        m.pitch16 = v->pitch16 + (int32_t)(b & 7u);
        m.inc = pitch_inc((uint32_t)m.pitch16);
        m.fine = (int32_t)(b % 13u) - 6;
        m.inc += (uint32_t)((int32_t)(m.inc >> 12) * m.fine);
        m.cutoff = ((env * t->p[P_ED_FLT]) >> 7) + (int32_t)(b % 50u) * 16;
        m.shape = (64 << 8) + (int32_t)(b % 40u) * 100;
        m.amp0 = m.amp1, m.amp1 = env, v->env_out = env;
#ifndef DRIVE_YEI
        m.cut0 = m.cutoff, m.shp0 = m.shape;
        for (i = 0; i < 8u; i++)
            pe_last[0][i] = t->p[P_E0 + i];               /* (as voice.c leaves them, no ramp: the J Edition has none) */
#endif
        memset(o, 0, sizeof o);
        DRIVE_RENDER(t, v, o, CTL, &m);
        for (i = 0; i < CTL; i++)
            h = (h ^ (uint32_t)o[i]) * 16777619u;
    }
    return h;
}
