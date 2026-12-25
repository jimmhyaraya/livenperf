/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya (LIVEnPERF) */
/* The same notes through J-DX7 in either host (LIVEnPERF: tests/shared_dx7_test.c; the J Edition's own source: the same
 * loop with SC_OFF P_ED_FX, after its hostsim.c): engine calls only (note_on, block, done,
 * render), voice.c left out. A hash a case: the samples of 3 voices, macros, envelopes, operators off, the vibrato, a key
 * let go and struck again, random patches and factory ones */
#define SC_N 48u
static uint32_t sc_seed;
static uint32_t sc_rnd(uint32_t n) { sc_seed = sc_seed * 1664525u + 1013904223u; return (sc_seed >> 8) % n; }
static uint32_t shared_case(uint32_t c)
{
    static int32_t out[CTL];
    track_t *t = &trk[0];
    uint8_t v[FP_SIZE + 1u];
    uint32_t h = 2166136261u, i, b, k;
    sc_seed = 0x1234567u + c * 7919u;
    fm6_unpack(FM6_INIT, v), v[FP_LPMS] = 0;            /* (the hosts' init voices differ in it) */
    for (i = 0; i < FP_NAME; i++)                       /* half: near the init voice; half: anything */
        if (c & 1u || !sc_rnd(4))
            v[i] = (uint8_t)sc_rnd(fm6_max(i) + 1u);
    for (k = 0; k < 6u; k++)
        v[k * FP_OP + FP_OL] = (uint8_t)(60u + sc_rnd(40));
    memset(t->v, 0, sizeof t->v);
    memset(fm6_eff, 0, sizeof fm6_eff);
    memset(fm6_lfo, 0, sizeof fm6_lfo);
    memset(fm6_off, 0, sizeof fm6_off), memset(fm6_off_t, 0, sizeof fm6_off_t);
    SC_CLEAR(t);
    t->p[P_VOICE] = V_POLY;
    t->p[P_E0] = (int16_t)(1 + sc_rnd(32)), t->p[P_E1] = (int16_t)sc_rnd(8);
    t->p[P_E2] = (int16_t)((int32_t)sc_rnd(60) - 30), t->p[P_E3] = (int16_t)((int32_t)sc_rnd(9) - 4);
    t->p[P_E4] = (int16_t)((int32_t)sc_rnd(128) - 64), t->p[P_E5] = (int16_t)((int32_t)sc_rnd(15) - 7);
    t->p[P_E6] = (int16_t)sc_rnd(128);
    t->p[P_ATK] = (int16_t)(c % 3u ? 0 : sc_rnd(128));
    t->p[P_DEC] = (int16_t)(c % 3u ? 64 : sc_rnd(128)), t->p[P_SUS] = (int16_t)(c % 3u ? 64 : sc_rnd(128));
    t->p[P_REL] = (int16_t)(c % 3u ? 64 : sc_rnd(128));
    t->p[P_LD_SHP] = (int16_t)(c % 4u ? 0 : (int32_t)sc_rnd(128) - 64);
    t->p[SC_OFF] = 0;
    fm6_set_patch(0, v);
    for (b = 0; b < 500u; b++) {
        if (b == 0u || b == 10u || b == 20u || b == 300u) {
            voice_t *w = &t->v[(b / 10u) % 3u];
            w->note = (uint8_t)(36u + sc_rnd(48)), w->vel = (uint8_t)(1u + sc_rnd(127));
            w->pitch16 = w->pitch_cur = w->note * 16;
            w->gate = w->active = 1;
            fm6_note_on(t, w);
        }
        if (b == 150u)
            t->v[1].gate = 0;
        if (b == 350u)
            t->v[0].gate = t->v[2].gate = 0;
        if (b == 60u)
            t->p[SC_OFF] = (int16_t)sc_rnd(64);
        if (b == 100u)
            t->p[SC_OFF] = 0;
        fm6_block(t);
        memset(out, 0, sizeof out);
        for (i = 0; i < 3u; i++) {
            voice_t *w = &t->v[i];
            vmod_t m;
            if (!w->active)
                continue;
            if (fm6_done(t, w)) {
                w->active = w->gate = 0, w->env = w->env_out = 0;
                h = (h ^ b) * 16777619u;
                continue;
            }
            memset(&m, 0, sizeof m);
            w->env = 1 << 24;
            m.pitch16 = w->pitch16, m.fine = (int32_t)(b & 7u);
            m.amp0 = w->env_out, m.amp1 = w->env_out = 32767;
            m.shape = (64 << 8) + (((int32_t)((b * 37u) % 256u) - 128) * t->p[P_LD_SHP]);
            m.cutoff = c % 5u ? 0 : (int32_t)(b % 64u) << 7;
            fm6_render(t, w, out, CTL, &m);
        }
        for (i = 0; i < CTL; i++)
            h = (h ^ (uint32_t)out[i]) * 16777619u;
    }
    return h;
}
