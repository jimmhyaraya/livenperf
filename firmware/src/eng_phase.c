/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* PHASE, on screen J-CZ1 (LIVEnPERF 2.6): phase distortion, the engine shared with the J Edition
 * (shared/engines/je_cz1.c). Here: where its values are, its pages, its factory sounds, and what a USER sound of the
 * engine before it (a port of CrispyZebra's oscillator, Leo Kuroshita, up to 2.5.1) becomes. The EDIT pages are
 * that engine's */
static const char *const N_PD_WAVE[] = {"SAW", "SQR", "PLS", "DSIN", "SPLS", "RSAW", "RTRI", "RTRP"};
static const char *const N_PD_WAVE2[] = {"OFF", "SAW", "SQR", "PLS", "DSIN", "SPLS", "RSAW", "RTRI", "RTRP"};
static int32_t pd_x[NPART][2][CTL];   /* a scratch pair a part (eng_bbd.c; the parts render on both cores at once) */

#define CZ_W1 P_E0                    /* EDIT 1 */
#define CZ_W2 P_E1
#define CZ_DCW P_E2
#define CZ_ENV P_E3
#define CZ_DTN P_E4                   /* EDIT 2 */
#define CZ_LINE P_E5
#define CZ_SUB P_E6
#define CZ_FOLD P_E7
#define CZ_L2W P_X0                   /* EDIT 3, LINE 2 */
#define CZ_L2P P_X1
#define CZ_L2L P_X2
#define CZ_KFW P_X3
#define CZ_DA P_X8                    /* ENV DCW */
#define CZ_DD P_X9
#define CZ_DS P_X10
#define CZ_DR P_X11
#define CZ_DLINK P_X12                /* on no page */
#define CZ_L1D P_X13
#define CZ_L1L P_X14
#define CZ_L2D P_X15
#define CZ_L2T P_X16
#define CZ_KFA P_X17
#define CZ_PT P_X18
#define CZ_PA P_X19
static uint32_t esync_k[NTRK][3];     /* (voice.c's: the volume's steps this block, ENV SYNC's too; the blocks of PE_DIP) */
static uint8_t pe_dip[NTRK];
#define CZ_MEM(t) ((cz_part_t *)eng_arena_of(t, ENGI_PHASE))
#define CZ_ENVK(t) (esync_k[(uint32_t)((t) - trk) % NTRK])
#define CZ_SYNCED(t) ((t)->p[P_ESYNC] != 0)
#define CZ_FADING(t) (((t)->xf_on && (t)->xf) || pe_dip[(uint32_t)((t) - trk) % NTRK])
#define CZ_SOFT_REL 1
#define CZ_POLY 0                     /* as many as the part has (8), as the engine before */
/* (2.7) the instrument complete (je_cz1.c CZ_FULL), the J Edition's a56674de: a sound whose CZ_HW is 2. Its waves, LINE
 * SELECT, DETUNE and key follows are in the values a sound of the engine before it has for other things; its six
 * envelopes are a tone's (cz_tone_t), which a sound names by a number, TREF. A sound of before (CZ_HW 0, all of 2.6's)
 * plays as it did, sample for sample. No TONE MIX: two sounds at once are LIVEnPERF's LAYER */
#define CZ_FULL 1
#define CZ_TMIX 0
#define CZ_TONE_HOST 1
#define CZ_HW P_X4
#define CF_VODD P_X5                  /* 1: the vibrato's DEPTH is odd (cz_vdepth) */
#define CZ_TREF P_X6                  /* its envelopes: 1 .. 40 the book's, 41 .. the store's, CZ_T_LIVE the ones edited */
#define CZ_T_STORE 41u
#define CZ_T_LIVE 127
#define CZ_ISFULL(p) ((p)[CZ_HW] == 2)
#define CF_W1A P_E0                   /* line 1: FIRST, SECOND */
#define CF_W1B P_E1
#define CF_W2A P_X0                   /* line 2: FIRST 1..8, SECOND 0..8 */
#define CF_W2B P_X8
#define CF_SEL P_X9                   /* LINE SELECT */
/* LIVEnPERF 2.7: NOISE between the lines draws from the part's one generator (cz_part_t.rng), voice after voice: its
 * voices stay on one core (fx.c cv_plan) */
static int cz_one_noise(const int16_t *p) { return CZ_ISFULL(p) && p[CF_SEL] >= 2 && p[CZ_LINE] == 2; }
#define CF_OCT P_X10                  /* DETUNE: -, OCT, NOTE, FINE */
#define CF_NOTE P_X11
#define CF_NEG P_X12
#define CF_FINE P_E4
#define CF_KFW(l) ((l) ? P_X18 : P_X3)
#define CF_KFA(l) ((l) ? P_X19 : P_X17)
#define CZ_TONE(t) cz_tone_of(t)
#include "../../shared/engines/je_cz1.c"

/* ---- a tone's six envelopes ---- */
/* the plain tone's: an organ's gate, DCW open, no pitch envelope */
static void cz_tone_init(cz_tone_t *q)
{
    uint32_t k;
    memset(q, 0, sizeof *q);
    for (k = 0; k < CZ_NENV; k++) {
        q->rate[k][0] = 99;
        q->rate[k][1] = k % 3u == CZE_DCA ? 60 : 50;
        q->level[k][0] = k % 3u == CZE_DCO ? 0 : 99;
        q->sus[k] = k % 3u == CZE_DCO ? 0 : 1;
        q->end[k] = k % 3u == CZE_DCO ? 1 : 2;
    }
    q->sig[0] = 'C', q->sig[1] = 'Z';
}
/* 128 bytes from outside -> *q, every one into its range; bytes that are not a tone's: the plain tone, 1 */
static int cz_tone_read(cz_tone_t *q, const uint8_t *b)
{
    uint32_t k, i;
    if (b[CZ_TONE_LEN - 2u] != 'C' || b[CZ_TONE_LEN - 1u] != 'Z') {
        cz_tone_init(q);
        return 1;
    }
    memcpy(q, b, sizeof *q);
    memset(q->rsv, 0, sizeof q->rsv);
    for (k = 0; k < CZ_NENV; k++) {
        for (i = 0; i < 8u; i++) {
            q->rate[k][i] = q->rate[k][i] > 99u ? 99u : q->rate[k][i];
            q->level[k][i] = q->level[k][i] > 99u ? 99u : q->level[k][i];
        }
        q->end[k] = (uint8_t)clamp(q->end[k], 1, 8);
        q->sus[k] = q->sus[k] >= q->end[k] ? 0u : q->sus[k];
    }
    return 0;
}
/* A part's tones, decoded: two for the sounds it is given (a new one goes where the one still fading out is not), one for
 * the one edited here. The audio reads them; only the main loop writes, a whole tone with the audio off */
static cz_tone_t cz_tb[NPART][3] __attribute__((section(".pool")));
static uint8_t cz_tr[NPART][2];                              /* the first two's numbers, 0: none */
static const cz_tone_t *cz_tone_of(const track_t *t)
{
    uint32_t k = (uint32_t)(t - trk) % NPART;
    int32_t r = t->p[CZ_TREF];
    return &cz_tb[k][r == CZ_T_LIVE ? 2u : r == cz_tr[k][1] ? 1u : 0u];
}
static int (*cz_store)(uint32_t n, cz_tone_t *q);              /* (lnp_czt.c, from the power-on) the store's tone n, 0: there is none */
/* ---- ATK DEC SUS REL (the ENV page, the faders, MIDI) over a complete tone, after the J Edition's ycz_adsr: the volume's
 * envelopes, of both lines. ATK the first step's RATE, DEC those up to SUSTAIN, SUS that step's LEVEL, REL the RATEs after
 * it. The line heard first gives the number, the other moves by as much. v < 0: value i as it is, -1 when it has no such
 * step */
UI_SMALL static int32_t cz_adsr(const int16_t *p, cz_tone_t *q, uint32_t i, int32_t v)
{
    uint32_t l, k, a, b, first = cz_line_of(p, 0);
    int32_t was = -1, d = 0;
    for (l = 0; l < 2u; l++) {
        uint32_t e = 3u * (first ^ l) + CZE_DCA, sus = q->sus[e], end = q->end[e];
        uint8_t *y = i == 2u ? q->level[e] : q->rate[e];
        a = i == 0u ? 0u : i == 1u ? 1u : i == 2u ? (sus ? sus - 1u : 0u) : sus ? sus : end - 1u;
        b = i == 0u ? 1u : i == 1u ? (sus ? sus : end - 1u) : i == 2u ? (sus ? sus : 0u) : end;
        if (a >= b)
            continue;
        if (was < 0) {
            was = i == 2u ? y[a] : 99 - y[a];
            if (v < 0)
                return (was * 127 + 49) / 99;
            d = (v * 99 + 63) / 127 - was;
            d = i == 2u ? d : -d;
        }
        for (k = a; k < b; k++)
            y[k] = (uint8_t)clamp(y[k] + d, 0, 99);
    }
    return was;
}
/* p's four from its envelopes q */
UI_SMALL static void cz_adsr_of(int16_t *p, cz_tone_t *q)
{
    uint32_t i;
    for (i = 0; i < 4u; i++) {
        int32_t v = cz_adsr(p, q, i, -1);
        p[P_ATK + i] = (int16_t)(v < 0 ? 0 : v);
    }
}
/* ---- a sound of the engine before it (values p) as a complete tone: p's new values, its envelopes in *q ----
 * Its two ADSRs and line 2's fade become steps with the nearest RATEs and LEVELs; what the instrument has not (SUB, FOLD,
 * the faders' link) goes. Near, not the same: a LEVEL is 0.6 dB, a RATE 10 %, DCW above its top is cut */
UI_SMALL static uint8_t cz_rate_for(uint32_t k, int32_t st)           /* the RATE of envelope k nearest to a step st a block */
{
    int32_t r = 0;
    while (r < 99 && (cz_slope(cz_rate(k, r), 0) >> 1) + (cz_slope(cz_rate(k, r + 1), 0) >> 1) < st)
        r++;
    return (uint8_t)r;
}
UI_SMALL static uint8_t cz_level_for(int32_t l)                       /* the DCA's LEVEL nearest to l (65536 an octave, CZ_LMAX full) */
{
    l = l <= 0 ? 0 : ((l >> 4) * 127 + (CZ_LMAX >> 5)) / (CZ_LMAX >> 4) - 28;
    return (uint8_t)clamp(l, 0, 99);
}
/* the older sounds' vibrato on the instrument's scales: the nearest RATE, the nearest DEPTH that is not none */
UI_SMALL static void cz_conv_vib(int16_t *p)
{
    int32_t d = p[P_LD_PIT], a = (d < 0 ? -d : d) * 12, i, r = 0, x = 0;      /* (3/16 semitone a step, as 1/64 ones) */
    uint32_t w = LFO_INC[p[P_LRATE] & 127];
    for (i = 1; i < 100; i++) {
        uint32_t v = (uint32_t)cz_vseg(i) * CZ_VRATE_K, u = (uint32_t)cz_vseg(i - 1) * CZ_VRATE_K;
        if (v <= w || (u < w && v - w < w - u))
            r = i;
        if (a && (cz_vseg(i) <= a || cz_vseg(i) - a < a - cz_vseg(i - 1)))
            x = i;
    }
    p[P_LRATE] = (int16_t)((r * 254 + 99) / 198);
    cz_vdepth_set(p, x, d < 0);
}
UI_SMALL static void cz_convert(int16_t *p, cz_tone_t *q)
{
    int32_t w1 = clamp(p[CZ_W1], 0, 7), w2 = clamp(p[CZ_W2], 0, 8), l2w = clamp(p[CZ_L2W], 0, 8), dtn = clamp(p[CZ_DTN], 0, 127);
    int32_t l2p = clamp(p[CZ_L2P], 0, 47), two = (cz_sig(p) - 1) >> 9 & 1, fine = (dtn * 3 + 2) / 5, own = p[CZ_DLINK] < 64;
    int32_t kfw = clamp(p[CZ_KFW], 0, 9), kfa = clamp(p[CZ_KFA], 0, 9), base = clamp(p[CZ_DCW], 0, 127) * 127, top, held, i;
    int32_t at = cz_step((int32_t)((ENV_LIN[p[P_ATK] & 127] * 13u) >> 8), 256);
    int32_t dt = cz_step((int32_t)((ENV_EXP[p[P_DEC] & 127] * 23637u) >> 14), 256);
    int32_t rt = cz_step((int32_t)((ENV_EXP[p[P_REL] & 127] * 23637u) >> 14), 256);
    int32_t wa = (int32_t)ENV_LIN[(own ? p[CZ_DA] : p[P_ATK]) & 127], wd = (int32_t)ENV_LIN[(own ? p[CZ_DD] : p[P_DEC]) & 127];
    int32_t wr = (int32_t)ENV_LIN[(own ? p[CZ_DR] : p[P_REL]) & 127], ws = clamp(own ? p[CZ_DS] : p[P_SUS], 0, 127), env = clamp(p[CZ_ENV], 0, 127);
    int32_t sus = (int32_t)CZ_LOG[clamp(p[P_SUS], 0, 127)] << 4, pa = clamp(p[CZ_PA], 0, 127), pt = (int32_t)ENV_LIN[p[CZ_PT] & 127];
    int32_t lv[2], sh[2], fade = 0;
    if (p[CZ_L2T] < 127)
        fade = (int32_t)(((uint32_t)ENV_EXP[p[CZ_L2T] & 127] * 23637u) >> 14) + 1;
    lv[0] = (int32_t)CZ_LOG[clamp(p[CZ_L1L], 0, 127)] << 4, lv[1] = (int32_t)CZ_LOG[clamp(p[CZ_L2L], 0, 127)] << 4;
    sh[0] = clamp(p[CZ_L1D], 0, 127), sh[1] = clamp(p[CZ_L2D], 0, 127);
    cz_tone_init(q);
#define CZ_ST(k, s, r, l) (q->rate[k][s] = (r), q->level[k][s] = (uint8_t)(l))
#define CZ_AX(st) ((st) * 127 / 13)                       /* the DCA's step on CZ_XTOP's scale */
    top = base + env * 127;
    held = base + env * ws;
    top = top > 16129 ? 16129 : top;
    held = held > 16129 ? 16129 : held;
    for (i = 0; i < 2; i++) {
        uint32_t a = 3u * (uint32_t)i + CZE_DCA, w = a - 1u, o = a - 2u;
        int32_t off = lv[i] - CZ_LMAX, s2 = sus > 0 ? sus + off : 0;
        CZ_ST(a, 0, cz_rate_for(a, CZ_AX(at)), cz_level_for(lv[i]));
        if (i && fade) {                                     /* the fade runs under it from the start */
            int32_t t = (CZ_LMAX - sus) / dt;                /* DEC's time in blocks */
            s2 = s2 - (t < 4000 ? t * fade : CZ_LMAX);
            CZ_ST(a, 1, cz_rate_for(a, CZ_AX(dt + fade)), cz_level_for(s2));
            CZ_ST(a, 2, cz_rate_for(a, CZ_AX(fade)), 0);
            CZ_ST(a, 3, cz_rate_for(a, CZ_AX(rt + fade)), 0);
            q->sus[a] = 3, q->end[a] = 4;
        } else {
            CZ_ST(a, 1, cz_rate_for(a, CZ_AX(dt)), cz_level_for(s2));
            CZ_ST(a, 2, cz_rate_for(a, CZ_AX(rt)), 0);
            q->sus[a] = 2, q->end[a] = 3;
        }
#define CZ_WL(v) (((v) * sh[i] / 127 * 99 + 8064) / 16129)                               /* (127 x 127) -> 0..99 */
#define CZ_WS(st) ((int32_t)(((int64_t)((st) > (1 << 24) / 5 ? (1 << 24) / 5 : (st)) * env * sh[i] * 127) >> 22))
        CZ_ST(w, 0, 99, CZ_WL(base));
        CZ_ST(w, 1, cz_rate_for(w, CZ_WS(wa)), CZ_WL(top));
        CZ_ST(w, 2, cz_rate_for(w, CZ_WS(wd)), CZ_WL(held));
        CZ_ST(w, 3, cz_rate_for(w, CZ_WS(wr)), CZ_WL(base));
        CZ_ST(w, 4, 0, 0);
        q->sus[w] = 3, q->end[w] = 5;
        if (pa) {                                            /* the pitch falling to the note */
            int32_t u = pa <= 64 ? pa : 64 + (pa - 64) * 16; /* (1/16 semitone) */
            u = u < 128 ? (u + 1) / 2 : (u + 16) / 32 + 60;  /* (the LEVEL: 1/8 semitone up to 8, then 2 semitones) */
            CZ_ST(o, 0, 99, u > 99 ? 99 : u);
            CZ_ST(o, 1, cz_rate_for(o, (int32_t)(((int64_t)pt * q->level[o][0] << 16) >> 24)), 0);
            q->end[o] = 2;
        }
    }
    p[CF_SEL] = (int16_t)(two ? 2 : 0);
    p[CF_W1A] = (int16_t)w1, p[CF_W1B] = (int16_t)w2;
    p[CF_W2A] = (int16_t)(l2w ? l2w : w1 + 1), p[CF_W2B] = (int16_t)(l2w ? 0 : w2);
    p[CF_NEG] = 0, p[CF_OCT] = (int16_t)(l2p / 12), p[CF_NOTE] = (int16_t)(l2p % 12);
    if (fine > 60)
        fine = 60;
    p[CF_FINE] = (int16_t)fine;
    for (i = 0; i < 2; i++)
        p[CF_KFW(i)] = (int16_t)kfw, p[CF_KFA(i)] = (int16_t)kfa;
    p[CZ_SUB] = p[CZ_FOLD] = 0;                            
    p[CZ_DCW] = 0, p[CZ_ENV] = 0;
    cz_conv_vib(p);
    p[CZ_HW] = 2, p[CZ_TREF] = CZ_T_LIVE;
    cz_adsr_of(p, q);
}
#include "lnp_cz_book.h"
/* the instrument's own tone n (tools/gen_cz_book.py): its values, its envelopes in *q */
UI_SMALL static void cz_book_load(int16_t *p, cz_tone_t *q, uint32_t n)
{
    static const uint8_t W[4] = {1, 2, 2, 3};                /* VIBRATO's waves: 3 is 2 upside down */
    const uint8_t *b = CZ_BOOK + CZ_BOOK_AT[n];
    uint32_t l, k, i, h = b[0];
    cz_tone_init(q);
    p[CZ_HW] = 2;
    p[CZ_TREF] = (int16_t)(n + 1u);
    p[CF_SEL] = (int16_t)(h & 3u), p[CZ_LINE] = (int16_t)(h >> 2 & 3u), p[CF_NEG] = (int16_t)(h >> 4 & 1u);
    p[P_TRANS] = (int16_t)(12 * ((int32_t)(h >> 5 & 3u) - 1));
    p[CF_OCT] = b[1] >> 4, p[CF_NOTE] = b[1] & 15u, p[CF_FINE] = b[2];
    p[P_LWAVE] = W[(b[3] - 1u) & 3u];
    p[P_LFADE] = (int16_t)((b[4] * 254 + 99) / 198), p[P_LRATE] = (int16_t)((b[5] * 254 + 99) / 198);
    cz_vdepth_set(p, b[6], b[3] == 3u);
    p[CF_W2A] = 1, p[CF_W2B] = 0;
    for (b += 7, l = 0; l < 1u + (h >> 7); l++, b += 2) {
        if (l)
            p[CF_W2A] = b[0] >> 4, p[CF_W2B] = b[0] & 15u;
        else
            p[CF_W1A] = (int16_t)((b[0] >> 4) - 1), p[CF_W1B] = b[0] & 15u;
        p[CF_KFW(l)] = b[1] >> 4, p[CF_KFA(l)] = b[1] & 15u;
        for (k = 3u * l; k < 3u * l + 3u; k++) {
            uint32_t m = b[2] & 15u;
            q->end[k] = (uint8_t)m, q->sus[k] = b[2] >> 4;
            for (i = 0; i < 8u; i++) {
                q->rate[k][i] = i < m ? b[3u + 2u * i] : 0;
                q->level[k][i] = i < m ? b[4u + 2u * i] : 0;
            }
            b += 1u + 2u * m;
        }
    }
    cz_adsr_of(p, q);
}
/* tone n (TREF's) into *q; none there: the plain one */
UI_SMALL static void cz_tone_get(uint32_t n, cz_tone_t *q)
{
    int16_t v[P_NALL];
    if (n - 1u < NELEM(CZ_BOOK_AT))
        cz_book_load(v, q, n - 1u);
    else if (!cz_store || !cz_store(n, q))
        cz_tone_init(q);
}
/* part tr's sound has its envelopes here (a sound into a part, engines.c fm6_track_loaded; and once a pass, whoever wrote
 * the number: cz_poll) */
UI_SMALL static void cz_loaded(const track_t *t)
{
    uint32_t tr = (uint32_t)(t - trk), b, r, old;
    cz_tone_t q;
    if (tr >= NPART || t->eng_req != ENGI_PHASE || !CZ_ISFULL(t->p))
        return;
    r = (uint32_t)t->p[CZ_TREF] & 127u;
    if (r == CZ_T_LIVE || (r && (cz_tr[tr][0] == r || cz_tr[tr][1] == r)))
        return;
    cz_tone_get(r, &q);
    old = t->pold || t->xf_on ? (uint32_t)t->p_old[CZ_TREF] : 0u;
    b = old && old == cz_tr[tr][0] ? 1u : 0u;
    fm1_irq_off();
    cz_tb[tr][r ? b : 2u] = q;
    if (r)
        cz_tr[tr][b] = (uint8_t)r;
    else
        trk[tr].p[CZ_TREF] = CZ_T_LIVE;                      /* (a complete sound that names none: the plain one) */
    fm1_irq_on();
}
static cz_tone_t *cz_own(int16_t *p, int env);
/* part tr's ATK DEC SUS REL as they were the last time, and its sound's envelopes: a change of one of the four with the same
 * envelopes is a turn (a knob, a fader, MIDI) */
static uint8_t cz_4[NPART][5];
UI_SMALL static void cz_4_keep(uint32_t tr)
{
    uint32_t i;
    for (i = 0; i < 4u; i++)
        cz_4[tr][i] = (uint8_t)trk[tr].p[P_ATK + i];
    cz_4[tr][4] = (uint8_t)trk[tr].p[CZ_TREF];
}
UI_SMALL static void cz_poll(void)
{
    uint32_t tr, i;
    for (tr = 0; tr < NPART; tr++) {
        track_t *t = &trk[tr];
        cz_loaded(t);
        if (t->eng_req != ENGI_PHASE || !CZ_ISFULL(t->p)) {
            cz_4[tr][4] = 0;
            continue;
        }
        for (i = 0; i < 4u; i++)
            if (cz_4[tr][4] == t->p[CZ_TREF] && cz_4[tr][i] != t->p[P_ATK + i])
                (void)cz_adsr(t->p, cz_own(t->p, 1), i, t->p[P_ATK + i]), cz_4[tr][4] = CZ_T_LIVE;
        cz_4_keep(tr);
    }
}

static const preset_t PHASE_PRESETS[] = {
    /* name, {WAVE, WAVE2, DCW, ENV, DTN, LINE, SUB, FOLD}, {A D S R}, fenv, mono; the rest: PHASE_X, in this order */
    /* the J Edition's (its 0.6.5), dry but the chorus. 0 .. 9: a song may name them by number, so the sound of the same job
     * as 2.5's there; 10 INIT, as it was; the others after it */
    {"DIGI BASS", {5, 0, 14, 110, 0, 0, 0, 0}, {0, 94, 80, 30}, 0, 1, FX(0, 0, 0, 0), XP(P_TRANS + 1, -12)},
    {"PHASE EP", {0, 0, 16, 84, 2, 0, 0, 0}, {0, 106, 0, 64}, 0, 0, FX(0, 30, 0, 0)},
    {"WIRE PAD", {4, 7, 80, 36, 7, 0, 0, 0}, {56, 96, 105, 84}, 0, 0, FX(0, 30, 0, 0), XP(P_TRANS + 1, 12)},
    {"DIGI HARP", {2, 5, 60, 67, 0, 0, 0, 0}, {0, 102, 0, 88}, 0, 0, FX(0, 0, 0, 0), XP(P_TRANS + 1, 12)},
    {"DIGI BRASS", {0, 0, 49, 78, 12, 0, 0, 0}, {38, 96, 118, 72}, 0, 0, FX(0, 0, 0, 0)},
    {"PHASE LEAD", {4, 0, 96, 26, 8, 0, 0, 0}, {8, 90, 115, 50}, 0, 1, FX(0, 0, 0, 0), XP(P_LD_PIT + 1, 1, P_LRATE + 1, 92, P_LFADE + 1, 96)},
    {"PHASE PAD", {0, 4, 70, 20, 9, 0, 0, 0}, {80, 100, 118, 88}, 0, 0, FX(0, 60, 0, 0), XP(P_TRANS + 1, 12, P_LD_PIT + 1, 1, P_LRATE + 1, 88, P_LFADE + 1, 100)},
    {"ICE BELL", {0, 0, 10, 50, 0, 1, 0, 0}, {0, 110, 0, 100}, 0, 0, FX(0, 0, 0, 0)},
    {"DIGI SUB", {0, 0, 30, 90, 0, 0, 0, 0}, {0, 96, 100, 36}, 0, 1, FX(0, 0, 0, 0), XP(P_TRANS + 1, -12)},
    {"RESO LEAD", {5, 0, 36, 70, 5, 0, 0, 0}, {14, 90, 115, 50}, 0, 1, FX(0, 0, 0, 0), XP(P_LD_PIT + 1, 1, P_LRATE + 1, 92, P_LFADE + 1, 98)},
    {"INIT", {0, 0, 60, 64, 0, 0, 0, 0}, {0, 64, 127, 16}, 0, 0, FX(0, 0, 0, 0)},
    {"DIGI ORGAN", {3, 0, 64, 0, 0, 0, 0, 0}, {0, 127, 127, 24}, 0, 0, FX(0, 45, 0, 0)},
    {"RESO PAD", {5, 0, 16, 100, 7, 0, 0, 0}, {70, 110, 110, 92}, 0, 0, FX(0, 40, 0, 0)},
    {"HOLLOW LD", {1, 0, 100, 20, 6, 0, 0, 0}, {6, 90, 115, 50}, 0, 1, FX(0, 0, 0, 0), XP(P_LD_PIT + 1, 1, P_LRATE + 1, 91, P_LFADE + 1, 98)},
    {"RESO SWEEP", {7, 0, 10, 117, 4, 0, 0, 0}, {0, 112, 70, 84}, 0, 0, FX(0, 0, 0, 0)},
    {"WIRE KEYS", {2, 0, 70, 57, 0, 0, 0, 0}, {0, 88, 0, 30}, 0, 0, FX(0, 0, 0, 0)},
    {"BRITE KEYS", {1, 0, 40, 80, 5, 0, 0, 0}, {0, 100, 50, 60}, 0, 0, FX(0, 30, 0, 0)},
    /* (2.7) the instrument's own forty (lnp_cz_book.h), complete tones: their values and envelopes, phase_xload. No ADSR of
     * their own, no effect: the instrument had none */
#define CZB(n) {n, {0, 0, 0, 0, 0, 0, 0, 0}, {10, 70, 90, 60}, 0, 0, FX(0, 0, 0, 0)}
    CZB("SYNBRASS 1"), CZB("SYNBRASS 2"), CZB("SYNBRASS 3"), CZB("STRINGS 1"),
    CZB("STRINGS 2"), CZB("SYN STRING"), CZB("SOFT ORGAN"), CZB("E.ORGAN 1"),
    CZB("E.ORGAN 2"), CZB("PIPE ORGAN"), CZB("SYN ORGAN"), CZB("PIANO"),
    CZB("FANTA PNO1"), CZB("FANTA PNO2"), CZB("HARPSICHRD"), CZB("FUNKY CLAV"),
    CZB("SYN CLAV 1"), CZB("SYN CLAV 2"), CZB("BELL-LYRA"), CZB("TRUMPET"),
    CZB("SAXOPHONE"), CZB("BLUES HARP"), CZB("CELLO"), CZB("WOOD BASS"),
    CZB("GUITAR"), CZB("E.GUITAR"), CZB("E.BASS"), CZB("SYN BASS 1"),
    CZB("SYN BASS 2"), CZB("SITAR"), CZB("SYNTH KOTO"), CZB("VOICE 1"),
    CZB("VOICE 2"), CZB("MUSIC BOX"), CZB("GLASS"), CZB("STEEL DRUM"),
    CZB("SYNTH HARP"), CZB("GLASS HARM"), CZB("FANTASY"), CZB("70S SYNTH"),
#undef CZB
};
#define PX(w, p, l, k, own, a, d, s, r, l1d, l2d, l2t, kfa, pt, pa) \
    {w, p, l, k, 0, 0, 0, 0, a, d, s, r, (own) ? 0 : 127, l1d, 127, l2d, l2t, kfa, pt, pa}
enum { PHASE_NX = 20 };                 /* how many P_X it has */
static const int8_t PHASE_X[NELEM(PHASE_PRESETS) - NELEM(CZ_BOOK_AT)][PHASE_NX] = {
    /* LINE 2 WAVE PITCH LEVEL KEY; the DCW envelope: its own (1), A D S R; DCW's share of line 1, of line 2; line 2's
     * fade; the DCA's key follow; the pitch envelope: time, height */
    PX(1, 0, 110, 0, 1, 0, 72, 10, 40, 127, 70, 127, 0, 0, 0),        /* DIGI BASS */
    PX(4, 12, 70, 4, 1, 0, 86, 0, 60, 127, 20, 74, 5, 0, 0),          /* PHASE EP */
    PX(0, 0, 127, 3, 1, 66, 100, 60, 84, 127, 127, 127, 0, 0, 0),     /* WIRE PAD */
    PX(0, 12, 60, 4, 1, 0, 80, 0, 70, 127, 127, 90, 5, 0, 0),         /* DIGI HARP */
    PX(0, 0, 127, 1, 1, 60, 100, 28, 80, 127, 127, 127, 0, 0, 0),     /* DIGI BRASS */
    PX(0, 0, 127, 3, 1, 16, 90, 60, 60, 127, 127, 127, 0, 0, 0),      /* PHASE LEAD */
    PX(0, 0, 127, 3, 1, 92, 100, 80, 90, 127, 127, 127, 0, 0, 0),     /* PHASE PAD */
    PX(1, 22, 127, 3, 1, 0, 96, 0, 90, 127, 40, 127, 4, 0, 0),        /* ICE BELL */
    PX(0, 12, 100, 0, 1, 0, 72, 30, 40, 20, 127, 127, 0, 0, 0),       /* DIGI SUB */
    PX(1, 0, 70, 3, 1, 24, 88, 40, 60, 127, 80, 127, 0, 0, 0),        /* RESO LEAD */
    PX(0, 0, 127, 0, 0, 0, 0, 127, 0, 127, 127, 127, 0, 0, 0),        /* INIT */
    PX(4, 7, 60, 0, 0, 0, 0, 127, 0, 127, 20, 127, 0, 0, 0),          /* DIGI ORGAN */
    PX(1, 0, 100, 2, 1, 104, 110, 35, 96, 127, 90, 127, 0, 0, 0),     /* RESO PAD */
    PX(0, 0, 127, 3, 1, 10, 88, 70, 60, 127, 127, 127, 0, 0, 0),      /* HOLLOW LD */
    PX(0, 0, 127, 2, 1, 0, 108, 0, 84, 127, 127, 127, 0, 0, 0),       /* RESO SWEEP */
    PX(5, 0, 100, 3, 1, 0, 70, 30, 30, 127, 127, 127, 4, 0, 0),       /* WIRE KEYS */
    PX(0, 0, 127, 4, 1, 0, 78, 30, 60, 127, 127, 127, 4, 0, 0),       /* BRITE KEYS */
};
#undef PX

#define DP(l, f, a, b, d) {l, f, a, b, d, 0, 0}
static const param_desc_t PHASE_XEDIT[PHASE_NX] = {
    {"WAVE", F_ENUM, 0, 8, 0, N_CZ_L2W, 0}, DP("PITCH", F_SEMI, 0, 48, 0), DP("LEVEL", F_PCT, 0, 127, 127), DP("TRK", F_INT, 0, 9, 0),
    DP("-", F_INT, 0, 2, 0), DP("-", F_INT, 0, 1, 0), DP("-", F_INT, 0, 127, 0), {0},   /* (2.7: CZ_HW, CF_VODD, CZ_TREF) */
    DP("ATK", F_TIME, 0, 127, 0), DP("DEC", F_TIME, 0, 127, 0), DP("SUS", F_PCT, 0, 127, 127), DP("REL", F_TIME, 0, 127, 0),
    DP("ENV=VOL", F_PCT, 0, 127, 127), DP("L1 DCW", F_PCT, 0, 127, 127), DP("L1 LVL", F_PCT, 0, 127, 127),
    DP("L2 DCW", F_PCT, 0, 127, 127), DP("L2 FADE", F_TIME, 0, 127, 127), DP("VOL KEY", F_INT, 0, 9, 0),
    DP("PIT TIM", F_TIME, 0, 127, 0), DP("PIT ENV", F_INT, 0, 127, 0),
};
#undef DP
/* P_X12 .. 19's places in a USER record: P_X4 .. 7's (this engine has none), the level and the pan (a sound never brings
 * them, param_kept), ANALOG's TYPE, LFO > SHP (one with LFO > FLT here); 20 .. 23 (none) ENV > SHP's, the same */
static const uint8_t PHASE_XAT[12] = {P_SDIV, P_SSWING, P_SGATE, P_CHORD, P_LEVEL, P_PAN, P_FTYPE, P_LD_SHP,
                                      P_ED_SHP, P_ED_SHP, P_ED_SHP, P_ED_SHP};
/* the ENV's and the LFO's two ways to DCW (FLT, SHP) are one */
static const param_desc_t *phase_cdesc(const track_t *t, uint32_t id)
{
    static const param_desc_t DCW = {"DCW", F_BIPCT, -64, 63, 0, 0, 0}, NO = {"--", F_INT, 0, 0, 0, 0, 0};
    if (CZ_ISFULL(t->p) && id == P_ED_FLT)
        return &NO;                                      /* (2.7: a complete tone's six are its own, the panel's ENV) */
    return id == P_ED_FLT || id == P_LD_FLT ? &DCW : id == P_ED_SHP || id == P_LD_SHP ? &NO : 0;
}
/* the ENV DCW page: the volume's values while it follows it (shown); a turn of one makes it its own, from there */
static uint32_t phase_xshow(const track_t *t, uint32_t id)
{
    return id >= CZ_DA && id <= CZ_DR && !CZ_ISFULL(t->p) && t->p[CZ_DLINK] >= 64 ? P_ATK + (id - CZ_DA) : id;
}
static const char *phase_touch(track_t *t, uint32_t id)
{
    uint32_t i;
    if (phase_xshow(t, id) == id)
        return 0;
    for (i = 0; i < 4u; i++)
        t->p[CZ_DA + i] = t->p[P_ATK + i];
    t->p[CZ_DLINK] = 0;                                  /* (last: the audio never sees half of it) */
    return "DCW ENV: OWN";
}

/* a USER sound of the engine before (up to 2.5.1): the same waves, bent by as much. That engine's DCW went to 85 % of
 * the bend (SQR PLS 81 %; the resonance to 5 times the note, here 17); DSIN's went the other way, from a sine through
 * two equal ones; both ways to DCW now one; a volume's attack was a line in level, here in dB (it swells late: shorter);
 * a resonant wave was 4 dB under the others */
UI_SMALL static void phase_from25(int16_t *p)
{
    static const uint8_t K[8] = {109, 104, 106, 0, 109, 32, 32, 32};   /* / 128 */
    int32_t w1 = clamp(p[CZ_W1], 0, 7), w2 = clamp(p[CZ_W2], 0, 8), k = K[w1], d = p[CZ_DCW], e = p[CZ_ENV], i;
    if (w2)
        k = !k ? K[w2 - 1] : !K[w2 - 1] ? k : (k + K[w2 - 1]) / 2;
    if (k) {
        d = (d * k + 64) >> 7;
        e = (e * k + 64) >> 7;
    } else {                                             /* DSIN: |1 - 1.28 of it| as held and as struck */
        int32_t hi = clamp(d + e, 0, 127), lo = clamp(d + e * p[P_SUS] / 127, 0, 127);
        hi = 127 - hi * 164 / 128, lo = 127 - lo * 164 / 128;
        hi = hi < 0 ? -hi : hi, lo = lo < 0 ? -lo : lo;
        d = lo, e = hi > lo ? hi - lo : 0;
        k = 109;
    }
    p[CZ_DCW] = (int16_t)clamp(d, 0, 127), p[CZ_ENV] = (int16_t)clamp(e, 0, 127);
    for (i = 0; i < 2; i++) {
        uint32_t f = i ? P_LD_FLT : P_ED_FLT, s = i ? P_LD_SHP : P_ED_SHP;
        p[f] = (int16_t)clamp((p[f] + p[s]) * k / 128, -64, 63), p[s] = 0;
    }
    if (!p[P_ESYNC])
        p[P_ATK] = (int16_t)(p[P_ATK] > 24 ? p[P_ATK] - 12 : p[P_ATK] / 2);
    if (w1 >= 5 || w2 >= 6)
        p[P_ED_FX] = (int16_t)clamp(p[P_ED_FX] - 8, -64, 63);
}

/* (after Clipper 1.2) UNISON (voice.c unison_spread): line 1, line 2 (its interval and DTN above) and SUB (an octave
 * down) moved by r (Q32) of a turn of the note; a line's cycle is half the phase */
static void phase_spread(track_t *t, voice_t *v, uint32_t r)
{
    const int16_t *p = t->p;
    int32_t d = p[CZ_L2P] * 16 + p[CZ_DTN] * 16 / 100;
    if (CZ_ISFULL(p)) {
        d = (p[CF_OCT] * 12 + p[CF_NOTE]) * 16 + p[CF_FINE] * 16 / 60;
        d = p[CF_NEG] ? -d : d;
    }
    v->ph[0] += r >> 1;
    v->ph[1] += uni_turns(r, v->pitch16, d) >> 1;
    v->ph[2] += r >> 1;
}

/* (2.7) the factory's forty complete tones: their values, over what every preset sets; as loud as the others
 * (CZ_BOOK_TRIM: LEVEL's trim, P_ED_FX, 1/2 dB, measured as preset_trim.h) */
#include "lnp_cz_trim.h"
UI_SMALL static void phase_xload(int16_t *v, uint32_t pi)
{
    cz_tone_t q;
    if (pi < NELEM(PHASE_X))
        return;
    pi = (pi - NELEM(PHASE_X)) % NELEM(CZ_BOOK_AT);
    cz_book_load(v, &q, pi);
    v[P_ED_FX] = CZ_BOOK_TRIM[pi];
}
/* a USER record's values packed (lnp_xpack.h): room for a complete tone's */
static const int8_t PHASE_XPK[] = {LNP_XPK_CZ1(LNP_XPK_ROW) - 1};
_Static_assert(0 LNP_XPK_CZ1(LNP_XPK_SUM) <= LNP_XPK_BITS, "J-CZ1's packed values");
/* ---- (2.7) the panel's places, after the J Edition's (yei_panels_cz.c): the instrument's numbers and words over the
 * values that keep them. A sound of the engine before it plays as it did and shows what it would be here (cz_convert);
 * the first turn of the tone's makes it that, in the part only */
enum { CZ_S_PTIME = P_SW0, CZ_S_KEYT, CZ_S_RING, CZ_S_NOISE, CZ_S_VWAVE, CZ_S_VDELAY, CZ_S_VRATE, CZ_S_VDEPTH,
       CZ_S_L1, CZ_S_L2, CZ_S_L12, CZ_S_L11, CZ_S_NEG, CZ_S_OCT, CZ_S_NOTE, CZ_S_FINE,
       CZ_S_W1A, CZ_S_W1B, CZ_S_KW1, CZ_S_KA1, CZ_S_W2A, CZ_S_W2B, CZ_S_KW2, CZ_S_KA2,
       CZ_S_ENV, CZ_S_STEP, CZ_S_RATE, CZ_S_LEVEL, CZ_S_SUS, CZ_S_END, CZ_S_LAST };
_Static_assert(CZ_S_LAST <= P_SW0 + P_SWN, "the places' ids");
static uint8_t cz_ev = CZE_DCA, cz_es;                       /* the envelope shown and its step: 0 .. 5, 0 .. 7 */
static const char *cz_say;                                   /* why a turn did nothing, for the screen (ui_input.c) */
static struct { uint32_t sig; int16_t p[P_NALL]; cz_tone_t q; } cz_old __attribute__((section(".pool")));
UI_SMALL static uint32_t cz_part(const int16_t *p)           /* the part whose values p are, NPART: none */
{
    uint32_t k = 0;
    while (k < NPART && trk[k].p != p)
        k++;
    return k;
}
/* p as a complete tone: itself, or what it would be; its envelopes in *q */
UI_SMALL static const int16_t *cz_shown(const int16_t *p, const cz_tone_t **q)
{
    uint32_t i, h = 2166136261u, k = cz_part(p);
    if (CZ_ISFULL(p)) {
        *q = cz_tone_of(&trk[k % NPART]);
        return p;
    }
    for (i = 0; i < P_NALL; i++)
        h = (h ^ (uint16_t)p[i]) * 16777619u;
    if (h != cz_old.sig) {
        memcpy(cz_old.p, p, sizeof cz_old.p);
        cz_convert(cz_old.p, &cz_old.q);
        cz_old.sig = h;
    }
    *q = &cz_old.q;
    return cz_old.p;
}
/* p a complete tone from here on (once; a sound of before: the notes sounding start their envelopes again), with
 * envelopes of its own when env: a value that is not theirs leaves it those it names */
UI_SMALL static cz_tone_t *cz_own(int16_t *p, int env)
{
    uint32_t i, k = cz_part(p) % NPART;
    const cz_tone_t *q;
    const int16_t *n = cz_shown(p, &q);
    if (n == p && (!env || p[CZ_TREF] == CZ_T_LIVE))
        return &cz_tb[k][2];
    fm1_irq_off();
    cz_tb[k][2] = *q;
    if (n != p) {
        track_t *t = &trk[k];
        for (i = 0; i < NELEM(t->v); i++) {
            cz_vst_t *z = &CZ_MEM(t)->v[i];
            memset(z->ev, 0, sizeof z->ev);
            memset(z->es, 0, sizeof z->es);
            t->v[i].s[6] = -1;
            t->v[i].s[7] = 0;
        }
        memcpy(p, n, sizeof cz_old.p);
    }
    p[CZ_TREF] = CZ_T_LIVE;
    fm1_irq_on();
    return &cz_tb[k][2];
}
#define CZ_TO99(v) (((v) * 198 + 127) / 254)                 /* 0..127 as the instrument's 0..99, and back */
#define CZ_OF99(v) ((int16_t)(((v) * 254 + 99) / 198))
UI_SMALL static int32_t phase_swv1(int16_t *p, uint32_t g, int32_t set, const char **old)
{
    static const char *const EN[6] = {"DCO1", "DCW1", "DCA1", "DCO2", "DCW2", "DCA2"};
    static const char *const KN[12] = {"G", "G#", "A", "A#", "B", "C", "C#", "D", "D#", "E", "F", "F#"};
    static const uint8_t VW[4] = {1, 2, 2, 3};               /* VIBRATO's waves: 3 is 2 upside down */
    /* the values that are one number: the value, its least, its most */
    static const uint8_t N1[][3] = {{CF_OCT, 0, 3}, {CF_NOTE, 0, 11}, {CF_FINE, 0, 60},
        {CF_W1A, 0, 7}, {CF_W1B, 0, 8}, {CF_KFW(0), 0, 9}, {CF_KFA(0), 0, 9},
        {CF_W2A, 1, 8}, {CF_W2B, 0, 8}, {CF_KFW(1), 0, 9}, {CF_KFA(1), 0, 9}};
    const cz_tone_t *q;
    cz_tone_t *w;
    const int16_t *s;
    int32_t v, k;
    uint32_t e = cz_ev, st;
    *old = 0;
    g += P_SW0;
    if (g == CZ_S_PTIME || g == CZ_S_VDELAY) {
        int16_t *x = &p[g == CZ_S_PTIME ? P_GLIDE : P_LFADE];
        if (set >= 0)
            *x = CZ_OF99(set);
        return CZ_TO99(clamp(*x, 0, 127));
    }
    if (g == CZ_S_KEYT) {                                    /* (G .. C .. F#; the rest of the transpose stays: the octave) */
        v = (p[P_TRANS] + 53) % 12;
        k = p[P_TRANS] - v + set;
        if (set >= 0 && k >= -24 && k <= 24)
            p[P_TRANS] = (int16_t)k, v = set;
        *old = KN[v % 12];
        return v;
    }
    if (g == CZ_S_VWAVE) {
        k = p[P_LD_PIT] < 0 ? -p[P_LD_PIT] : p[P_LD_PIT];
        if (set >= 0) {
            set = clamp(set, 1, 4);
            p[P_LWAVE] = VW[set - 1], p[P_LD_PIT] = (int16_t)(set == 3 ? -k : k > 63 ? 63 : k);
        }
        v = p[P_LWAVE];
        *old = v > 3 ? "S&H" : 0;
        return v <= 1 ? 1 : v == 2 ? (p[P_LD_PIT] < 0 ? 3 : 2) : 4;
    }
    s = cz_shown(p, &q);
    if (set > 0 && (g == CZ_S_RING || g == CZ_S_NOISE) && s[CF_SEL] < 2) {
        cz_say = "USE 1+2' OR 1+1'";
        return 0;
    }
    if (set >= 0 && g != CZ_S_ENV && g != CZ_S_STEP)
        (void)cz_own(p, g >= CZ_S_RATE), s = cz_shown(p, &q);
    w = &cz_tb[cz_part(p) % NPART][2];                       /* (written only after cz_own) */
    switch (g) {
    case CZ_S_RING: case CZ_S_NOISE:
        k = g == CZ_S_RING ? 1 : 2;
        if (set >= 0)
            p[CZ_LINE] = (int16_t)(set ? k : 0);
        return s[CF_SEL] >= 2 && s[CZ_LINE] == k;
    case CZ_S_VRATE:
        if (set >= 0)
            p[P_LRATE] = CZ_OF99(set);
        return CZ_TO99(clamp(s[P_LRATE], 0, 127));
    case CZ_S_VDEPTH:
        if (set >= 0) {                                      /* (the falling wave is the sign: 1 is its least) */
            k = p[P_LWAVE] == 2 && p[P_LD_PIT] < 0;
            cz_vdepth_set(p, set < k ? k : set, k);
        }
        return cz_vdepth99(s);
    case CZ_S_L1: case CZ_S_L2: case CZ_S_L12: case CZ_S_L11:   /* (one of the four: off is another's on) */
        if (set > 0)
            p[CF_SEL] = (int16_t)(g - CZ_S_L1);
        return s[CF_SEL] == (int32_t)(g - CZ_S_L1);
    case CZ_S_NEG:
        if (set >= 0)
            p[CF_NEG] = (int16_t)(set != 0);
        return s[CF_NEG] != 0;
    case CZ_S_ENV:
        if (set >= 0)
            cz_ev = (uint8_t)set, cz_es = 0;
        *old = EN[cz_ev];
        return cz_ev;
    default: break;
    }
    if (g >= CZ_S_OCT && g <= CZ_S_KA2) {
        const uint8_t *n = N1[g - CZ_S_OCT];
        int first = g == CZ_S_W1A || g == CZ_S_W2A;
        k = g == CZ_S_W1A || g == CZ_S_W1B;                  /* (line 1's FIRST is kept from 0) */
        if (set >= 0) {
            p[n[0]] = (int16_t)clamp(set - (g == CZ_S_W1A), n[1], n[2]);
            if (first || g == CZ_S_W1B || g == CZ_S_W2B) {   /* (the instrument: one of the two from 6 .. 8, not both) */
                int16_t *a = &p[k ? CF_W1A : CF_W2A], *b = &p[k ? CF_W1B : CF_W2B];
                if (*a + k > 5 && *b > 5)
                    *b = 5;
            }
        }
        v = clamp(s[n[0]], n[1], n[2]) + (g == CZ_S_W1A);
        *old = !v && (g == CZ_S_W1B || g == CZ_S_W2B) ? "OFF" : 0;
        return v;
    }
    st = q->end[e] - 1u;                                     /* the step shown: none past END */
    st = cz_es > st ? st : cz_es;
    switch (g) {
    case CZ_S_STEP:
        if (set >= 0)
            cz_es = (uint8_t)(clamp(set, 1, q->end[e]) - 1), st = cz_es;
        return (int32_t)st + 1;
    case CZ_S_RATE:
        if (set >= 0)
            w->rate[e][st] = (uint8_t)set;
        return q->rate[e][st];
    case CZ_S_LEVEL:
        if (st + 1u >= q->end[e]) {
            if (set >= 0)
                cz_say = "END: LEVEL 0";
            return 0;
        }
        if (set >= 0)
            w->level[e][st] = (uint8_t)set;
        return q->level[e][st];
    case CZ_S_SUS:                                           /* (END is never held) */
        if (set >= 0)
            w->sus[e] = (uint8_t)clamp(set, 0, q->end[e] - 1);
        *old = q->sus[e] ? 0 : "OFF";
        return q->sus[e];
    default:
        if (set >= 0)
            w->end[e] = (uint8_t)clamp(set, q->sus[e] + 1, 8);
        return q->end[e];
    }
}
UI_SMALL static int32_t phase_swv(int16_t *p, uint32_t g, int32_t set, const char **old)
{
    int32_t v = phase_swv1(p, g, set, old);
    uint32_t k = cz_part(p);
    if (set >= 0 && k < NPART && CZ_ISFULL(p) && p[CZ_TREF] == CZ_T_LIVE)     /* (ENV's four as the envelopes are now) */
        cz_adsr_of(p, &cz_tb[k][2]), cz_4_keep(k);
    return v;
}
#define PSW(i) [(i) - P_SW0]
static const synsws_t PHASE_SW = {phase_swv, {
    PSW(CZ_S_PTIME) = {99, P_GLIDE, "TIME"}, PSW(CZ_S_KEYT) = {11, 0, "TRANS"}, PSW(CZ_S_RING) = {1, 0, "RING"},
    PSW(CZ_S_NOISE) = {1, 0, "NOISE"}, PSW(CZ_S_VWAVE) = {4, 0, "WAVE"}, PSW(CZ_S_VDELAY) = {99, P_LFADE, "DELAY"},
    PSW(CZ_S_VRATE) = {99, P_LRATE, "RATE"}, PSW(CZ_S_VDEPTH) = {99, P_LD_PIT, "DEPTH"},
    PSW(CZ_S_L1) = {1, 0, "1"}, PSW(CZ_S_L2) = {1, 0, "2"}, PSW(CZ_S_L12) = {1, 0, "1+2'"}, PSW(CZ_S_L11) = {1, 0, "1+1'"},
    PSW(CZ_S_NEG) = {1, 0, "MINUS"}, PSW(CZ_S_OCT) = {3, 0, "OCT"}, PSW(CZ_S_NOTE) = {11, 0, "NOTE"}, PSW(CZ_S_FINE) = {60, 0, "FINE"},
    PSW(CZ_S_W1A) = {8, 0, "FIRST"}, PSW(CZ_S_W1B) = {8, 0, "SECND"}, PSW(CZ_S_KW1) = {9, 0, "DCW K"}, PSW(CZ_S_KA1) = {9, 0, "DCA K"},
    PSW(CZ_S_W2A) = {8, 0, "FIRST"}, PSW(CZ_S_W2B) = {8, 0, "SECND"}, PSW(CZ_S_KW2) = {9, 0, "DCW K"}, PSW(CZ_S_KA2) = {9, 0, "DCA K"},
    PSW(CZ_S_ENV) = {5, 0, "ENV"}, PSW(CZ_S_STEP) = {8, 0, "STEP"}, PSW(CZ_S_RATE) = {99, 0, "RATE"},
    PSW(CZ_S_LEVEL) = {99, 0, "LEVEL"}, PSW(CZ_S_SUS) = {7, 0, "SUST"}, PSW(CZ_S_END) = {8, 0, "END"},
}};
#undef PSW
/* (2.7) the panel, from the shared list (lnp_panel.h) */
static const synpanel_t PHASE_PANEL = {
#define JE_PANEL_LIST "../../shared/engines/je_cz1_panel.h"
#include "lnp_panel.h"
};
static const engine_t ENG_PHASE = {
    "J-CZ1", {"PHS", "LINE"},
    {
        {"WAVE", F_ENUM, 0, 7, 0, N_PD_WAVE, 0},
        {"WAVE2", F_ENUM, 0, 8, 0, N_PD_WAVE2, 0},
        {"DCW", F_PCT, 0, 127, 60, 0, 0},
        {"ENV", F_PCT, 0, 127, 64, 0, 0},
        {"DTN", F_INT, 0, 127, 0, 0, "ct"},
        {"LINE", F_ENUM, 0, 2, 0, N_CZ_LINE, 0},
        {"SUB", F_PCT, 0, 127, 0, 0, 0},
        {"FOLD", F_PCT, 0, 127, 0, 0, 0},
    },
    PHASE_PRESETS, NELEM(PHASE_PRESETS), 0, cz_note_on, cz_render,
    0x05DF, {P_E2, P_E3, P_E4, P_REL},
    .poly = CZ_POLY, .amp = cz_amp, .spread = phase_spread,
    .xedit = PHASE_XEDIT, .xn = PHASE_NX, .xpre = PHASE_X[0], .from25 = phase_from25, .xtitle = {"LINE 2", 0, "ENV DCW"}, .cdesc = phase_cdesc,
    .xload = phase_xload, .xprn = NELEM(PHASE_X), .xpk = PHASE_XPK,
    .xat = PHASE_XAT, .xshow = phase_xshow, .touch = phase_touch,
    .panel = &PHASE_PANEL, .sw = &PHASE_SW,
};
