/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* J-106 with JE_OLD_LAW 1 (shared/engines/je_106.c as the J Edition builds it): the laws its stored sounds keep, by their mark
 * (P_ED_FX: bit 0 a Juno-60 patch, bit 1 the service manual's law, 0.6.4), against the J Edition's own eng_juno.c, sample
 * for sample: voices of values all over their ranges (note, again, values moved, let go), the native envelope and LFO, the
 * chorus in both laws; a hash each. The table is that source's (0.6.5, 4d823bf6):
 *   in its tree (yei/):  gcc -O2 -w -DSHARED_REF -DJR_HOST=1 -Ibuild/gen -Ifirmware/src -Itests -o ref a/copy/of/this.c -lm && ./ref
 *   here:  gcc -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o out tests/shared_106_old_test.c -lm */
#define main hostsim_main
#include "hostsim.c"
#undef main
#define JO_CUTF P_E4                                  /* (the J Edition's places) */
#define JO_RES P_E5
#ifdef SHARED_REF
#define cho_t juno_chorus_t
#define CHO(c, m, hw, b, l, r) (juno_chorus(c, m, hw, b, (c)->l, (c)->r, CTL), memcpy(l, (c)->l, sizeof (c)->l), memcpy(r, (c)->r, sizeof (c)->r))
#define cut_mod(p, lfo, env) ((((env) * (p)[P_ED_FLT]) >> 6) + (((lfo) * (p)[P_LD_FLT]) >> ((p)[P_ED_FX] & 2 ? 8 : 9)))
#else
/* the engine again, under other names, with the old laws */
#undef JE_OLD_LAW
#define JE_OLD_LAW 1
#undef JE_106_TABLES_H
#undef JE_106_CHORUS_H
#undef JUNO_WAVE
#undef JUNO_PWM
#undef JUNO_SUB
#undef JUNO_NOISE
#undef JUNO_HPF
#undef JUNO_CUTF
#undef JUNO_RES
#undef JUNO_KYBD
#undef JUNO_VCA
#undef JUNO_MEM
#undef JUNO_MODEL
#undef JUNO_PWM_SUM
#undef JUNO_KT
#undef JUNO_PULLT
#undef JUNO_CUT_AT
#define JUNO_WAVE P_E0
#define JUNO_PWM P_E1
#define JUNO_SUB P_E2
#define JUNO_NOISE P_E3
#define JUNO_CUTF JO_CUTF
#define JUNO_RES JO_RES
#define JUNO_HPF P_E6
#define JUNO_KYBD P_E7
#define JUNO_VCA P_FTYPE
#define JUNO_MODEL(p) ((p)[P_ED_FX])
#define JUNO_MEM(t) (&jo_mem)
#define JENV_ATK1 jo_JENV_ATK1
#define JENV_DR3 jo_JENV_DR3
#define JENV_K jo_JENV_K
#define JLFO_PASS3 jo_JLFO_PASS3
#define JLFO_RAMP jo_JLFO_RAMP
#define JUNO_ATK60 jo_JUNO_ATK60
#define JUNO_CUT jo_JUNO_CUT
#define JUNO_CUT_V jo_JUNO_CUT_V
#define JUNO_GQH jo_JUNO_GQH
#define JUNO_GQL jo_JUNO_GQL
#define JUNO_K106 jo_JUNO_K106
#define JUNO_K60 jo_JUNO_K60
#define JUNO_NZG jo_JUNO_NZG
#define JUNO_PULL106 jo_JUNO_PULL106
#define JUNO_PULL106_V jo_JUNO_PULL106_V
#define JUNO_PULL60 jo_JUNO_PULL60
#define JUNO_PULL60_V jo_JUNO_PULL60_V
#define JUNO_SUBG jo_JUNO_SUBG
#define JUNO_VCA106 jo_JUNO_VCA106
#define JUNO_VCA60 jo_JUNO_VCA60
#define jch_feed jo_jch_feed
#define jch_line jo_jch_line
#define jch_tap jo_jch_tap
#define jch_out jo_jch_out
#define jch_taps jo_jch_taps
#define jenv_atk jo_jenv_atk
#define jenv_dr jo_jenv_dr
#define jlfo_pass jo_jlfo_pass
#define juno_amp jo_juno_amp
#define juno_chorus jo_juno_chorus
#define juno_chorus_t jo_juno_chorus_t
#define juno_cut_mod jo_juno_cut_mod
#define juno_div24 jo_juno_div24
#define juno_drain jo_juno_drain
#define juno_sub_edge jo_juno_sub_edge
#define juno_edge jo_juno_edge
#define juno_ba jo_juno_ba
#define juno_vcf_t jo_juno_vcf_t
#define juno_vcf jo_juno_vcf
#define juno_vcf_lo jo_juno_vcf_lo
#define juno_vcf_hi jo_juno_vcf_hi
#define juno_hpf jo_juno_hpf
#define juno_run jo_juno_run
#define juno_env jo_juno_env
#define juno_env_step jo_juno_env_step
#define juno_gq jo_juno_gq
#define juno_lfo_fade jo_juno_lfo_fade
#define juno_lfo_inc jo_juno_lfo_inc
#define juno_lfo_rest jo_juno_lfo_rest
#define juno_lfo_smooth jo_juno_lfo_smooth
#define juno_loop_adv jo_juno_loop_adv
#define juno_loop_t jo_juno_loop_t
#define juno_mul jo_juno_mul
#define juno_note_on jo_juno_note_on
#define juno_part_t jo_juno_part_t
#define juno_render jo_juno_render
#define juno_vib jo_juno_vib
static uint32_t jo_mem_[16384];
#define jo_mem jo_mem_
#include "../shared/engines/je_106.c"
#define cho_t juno_chorus_t
#define CHO(c, m, hw, b, l, r) juno_chorus(c, m, hw, b, l, r, CTL)
#define cut_mod juno_cut_mod
#endif
#define NCASE 96u
static uint32_t rs;
static int32_t rnd(int32_t lo, int32_t hi)
{
    rs = rs * 1664525u + 1013904223u;
    return lo + (int32_t)((rs >> 8) % (uint32_t)(hi - lo + 1));
}
static uint32_t fnv(uint32_t h, const int32_t *o) { uint32_t i; for (i = 0; i < CTL; i++) h = (h ^ (uint32_t)o[i]) * 16777619u; return h; }
static void values(int16_t *p, uint32_t k)
{
    uint32_t i;
    for (i = 0; i < 8u; i++)
        p[P_E0 + i] = (int16_t)rnd(0, i == 0u || i == 6u ? 3 : 127);
    if (k % 8u == 7u)
        p[JO_RES] = 127;
    p[P_ATK] = (int16_t)(rnd(0, 1) ? rnd(0, 127) : 0), p[P_DEC] = (int16_t)rnd(0, 127), p[P_SUS] = (int16_t)rnd(0, 127), p[P_REL] = (int16_t)rnd(0, 127);
    p[P_ED_FLT] = (int16_t)rnd(-64, 64), p[P_LD_FLT] = (int16_t)rnd(-64, 64), p[P_LD_SHP] = (int16_t)(rnd(0, 1) ? rnd(0, 64) : 0);
    p[P_ED_SHP] = (int16_t)(rnd(0, 1) ? rnd(0, 64) : 0), p[P_LRATE] = (int16_t)rnd(0, 127), p[P_LFADE] = (int16_t)rnd(0, 127), p[P_LD_PIT] = (int16_t)rnd(-64, 64);
    p[P_FTYPE] = (int16_t)(rnd(0, 3) == 0), p[P_GLIDE] = (int16_t)(k & 4u ? 40 : 0), p[P_TRANS] = (int16_t)rnd(-12, 12);
}
static uint32_t voice_hash(uint32_t k)
{
    static track_t tt;
    track_t *t = &trk[0];
    voice_t *v = &t->v[0];
    vmod_t m;
    int32_t o[CTL], common = 0, a = 0;
    uint32_t b, h = 2166136261u;
    *t = tt;
    rs = k * 7919u + 4321u;
    values(t->p, k);
    t->p[P_ED_FX] = (int16_t)(k & 3u);
    v->age = k + 1u, v->vel = 100, v->gate = 1, v->active = 1, v->stage = 1, v->pitch16 = rnd(28, 96) * 16, v->pitch_cur = v->pitch16 - 50;
    juno_lfo_rest(t);
    juno_note_on(t, v);
    memset(&m, 0, sizeof m);
    for (b = 0; b < 500u; b++) {
        int native = (k & 3u) == 2u;
        int32_t env, lfo;
        if (b == 200u)
            v->gate = 1, v->stage = 1, juno_note_on(t, v), h = h * 31u + (uint32_t)juno_drain(t, v);
        if (b == 250u) {
            t->p[JO_CUTF] = (int16_t)rnd(0, 127), t->p[JO_RES] = (int16_t)rnd(0, 127), t->p[P_E6] = (int16_t)rnd(0, 3);
        }
        if (b == 150u || b == 350u)
            v->gate = 0, v->stage = 3;
        juno_loop_adv(t);
        t->lfo_ph += juno_lfo_inc(t) >> 3;
        t->lfo_val = (int32_t)(t->lfo_ph >> 16) - 32768;
        juno_lfo_smooth(t);
        juno_lfo_fade(t);
        lfo = mulq15(t->lfo_val, t->lfo_fade);
        h = h * 31u + (uint32_t)juno_vib(lfo, t->p[P_LD_PIT]);
        if (native) {
            v->active = 1;
            env = juno_env(t, v);
        } else {                                        /* (a common ADSR's: the host's) */
            common += v->gate ? v->stage == 1u ? (34000 - common) >> 5 : (t->p[P_SUS] * 258 - common) >> 6 : -(common >> 6) - 1;
            if (common > 32767) common = 32767, v->stage = 2;
            common = common < 0 ? 0 : common;
            env = common, v->env = env << 9;
        }
        m.envq15 = env;
        a = juno_amp(t, v, env);
        a = a < 0 ? 0 : a;
        m.pitch16 = v->pitch16 + (int32_t)(b & 7u);
        m.inc = pitch_inc((uint32_t)m.pitch16);
        m.cutoff = cut_mod(t->p, lfo, env);
        m.shape = (64 << 8) + ((lfo * t->p[P_LD_SHP]) >> 7) + ((env * t->p[P_ED_SHP]) >> 7);
        m.amp0 = m.amp1, m.amp1 = a, v->env_out = a;
        memset(o, 0, sizeof o);
        juno_render(t, v, o, CTL, &m);
        h = fnv(h, o);
    }
    return h;
}
static uint32_t chorus_hash(uint32_t hw)
{
    static cho_t c;
    int32_t in[CTL], l[CTL], r[CTL];
    uint32_t b, i, h = 2166136261u, ph = 0, md = 0;
    memset(&c, 0, sizeof c);
    rs = 99u + hw;
    for (b = 0; b < 4000u; b++) {
        if (!(b % 160u))
            md = (uint32_t)rnd(0, 3);
        for (i = 0; i < CTL; i++)
            in[i] = (int32_t)((ph += 5000000u + b * 9000u) >> 14) - 131072;
        CHO(&c, md, hw, in, l, r);
        h = fnv(fnv(h, l), r);
    }
    return h;
}
#ifndef SHARED_REF
static const uint32_t REF[NCASE + 2u] = {
    0xFC03BBEFu, 0x57CEAA94u, 0xCBBD30A6u, 0xC483B117u, 0x123E576Cu, 0xEB05F281u, 0x519C7405u, 0x2D5D452Du,
    0x9778005Eu, 0x02B7C7B5u, 0x95E3C8EAu, 0x59D86045u, 0xB8B1D24Au, 0x0499E0A7u, 0x97055596u, 0xA0D0E20Fu,
    0xB557205Du, 0x7CA176E7u, 0x0FAF62A7u, 0x2A41B301u, 0x7FE3BBCCu, 0x3DB0E3CAu, 0xE10017F0u, 0x3FFDC23Fu,
    0xB6BE8F52u, 0x60BD8C48u, 0xFF25175Au, 0x78A29131u, 0xEC8141FAu, 0xCCFCD9FCu, 0x040DE1B9u, 0xA8F155AFu,
    0xA74C450Au, 0xDB05493Fu, 0xD937F9CEu, 0xDA226AE4u, 0xA4A55697u, 0x8BF28B16u, 0xBE9BA512u, 0xB94637F9u,
    0xD9AA06ACu, 0x6ECB20E4u, 0x759DDE6Fu, 0xC370A4C7u, 0xEF2751A6u, 0xBED14FA0u, 0x278AB242u, 0xC3876947u,
    0xD1A032D6u, 0x664B00CFu, 0x21CC70E0u, 0x5EB0CE3Du, 0x1035A9FAu, 0x847EA257u, 0x6CAF8254u, 0x2DDDCCB9u,
    0xC7AD286Cu, 0xD24D1CE0u, 0x1DE02E01u, 0x2DC93C45u, 0xADCD5C16u, 0x317FF1E2u, 0xEAAEEC2Cu, 0x9CBD0947u,
    0x035C8C50u, 0x5DCD6D71u, 0x0750AC71u, 0x07C99F17u, 0x18EA0E84u, 0xA5F0D15Au, 0x22C67075u, 0xF8D9BE9Du,
    0x367CCF60u, 0x7CF5EB4Eu, 0xE938B954u, 0x7E5D315Cu, 0xD84B8E81u, 0xFE116869u, 0x956ADDD5u, 0x368596A5u,
    0x5385637Eu, 0xAEAB1821u, 0xC544DFF9u, 0x8A049389u, 0x73C80C68u, 0xCCC2F879u, 0xDD3E858Fu, 0x9F9BD15Cu,
    0xA1CB3CD9u, 0x4E5A7675u, 0x43D2B475u, 0xBD651571u, 0x17CA9904u, 0xA7F57A18u, 0xDE1BCD9Fu, 0xD7D8157Fu,
    0x8387F09Fu, 0x47B1BB96u,
};
#endif
int main(void)
{
    uint32_t k, h, bad = 0;
    for (k = 0; k < NCASE + 2u; k++) {
        h = k < NCASE ? voice_hash(k) : chorus_hash(k == NCASE ? 0u : 2u);
#ifdef SHARED_REF
        printf("%s0x%08Xu,%s", k % 8u ? " " : "    ", h, k % 8u == 7u || k == NCASE + 1u ? "\n" : "");
#else
        if (h != REF[k])
            bad++, printf("shared 106, old laws: FAIL case %u (mark %u): not the J Edition's samples\n", k, k < NCASE ? k & 3u : k == NCASE ? 0u : 2u);
#endif
    }
#ifndef SHARED_REF
    printf("shared 106, old laws: %u of %u the J Edition's samples\n", k - bad, k);
#endif
    return (int)bad;
}
