/* LIVEnPERF: ENGINE, the pads' mode (2.7; Jim and UX 2026-12-25, pads-modo-engine-propuesta: the knobs set how much, the
 * pads turn on and off). Included by lnp_pads.c.
 *   pads 1-8   the chosen sound's engine: its own switches (EG_T). Dark: the engine has not that one
 *   pads 9-16  the same on every engine: FILTER, FILTER ENV, VOL ENV, LFO, GLIDE, MONO, UNISON, RESET
 * On full, off dim. Off keeps the value there was: on again gives it back; one the sound does not use comes on soft.
 * For playing, not for editing: what a pad moves is not an edit (lnp_eg_base: no red mark, not in what a save writes)
 * and goes, the sound as it was, with another preset or bank, at Show's start and end, and with RESET (which does not
 * ask). SAVE held in STAGE keeps it (lnp_eg_keep, then the preset is stored as any edited one). A value a knob, a fader
 * or MIDI turns after the pad is that control's from there.
 * How: a list of the values the pads moved, {parameter, before, as the pad left it}; no list for a pad: it is read from
 * the sound, so a knob or a preset lights it too. */
enum {                                                   /* a pad's kind, the 3 high bits of EG_T's second byte */
    EG_SW,                                               /* 0 off; on: arg, when the sound had none */
    EG_RO,                                               /* one of several: on = arg >> 4; tapped on: arg & 15 (the same
                                                          * value: it stays, a selector) */
    EG_BIT,                                              /* bit arg & 7 of the value + (arg >> 4 & 1); arg & 32: one stays
                                                          * on, & 64: lit when the bit is 0, & 128: 3 counts as both */
    EG_AB,                                               /* bit 0 of the value: arg (J-PRO's wave A) */
    EG_XOR,                                              /* lit from 2 up; tapped: value ^ 3 (J-8's envelope, inverted) */
    EG_PRC,                                              /* the organs' percussion: arg 0 SOFT, 1 FAST, 2 3RD */
    EG_NEG,                                              /* lit under 0; tapped: the other way (J-106's ENV) */
    EG_LIN,                                              /* J-CZ1's lines: arg 0 LINE 1, 1 LINE 2, 2 1+2', 3 1+1' */
    EG_TAB,                                              /* J-FISA's tab arg (eng_drawbar.c ORG_TABS); the last one stays */
};
#define EG_NO 0xFFu                                      /* no pad */
#define SW(i, on) {P_##i, EG_SW, (on)}
#define RO(i, on, off) {P_##i, EG_RO, (uint8_t)((on) << 4 | (off))}
#define ONE(i, v) RO(i, v, v)
#define BIT(i, n, f) {P_##i, EG_BIT, (uint8_t)((n) | (f))}
#define NONE {EG_NO, 0, 0}
#define LIN(n) {P_X2, EG_LIN, (n)}
#define TAB(n) {P_E0, EG_TAB, (n)}
#define EG_P1 16u                                        /* (the value + 1: 1 the first wave, 2 the second, 3 both) */
#define EG_KEEP 32u
#define EG_INV 64u
#define EG_CLV 128u
#define P_NO EG_NO
typedef struct { uint8_t id, k, a; } lnp_egp_t;
typedef struct {
    uint8_t eng, no;                                     /* no: bit k, pad 9 + k is dark */
    uint8_t cut, res, env, trim;                         /* the filter's, its envelope's own (ENV > FLT is every one's),
                                                          * what FILTER open is louder by, 1/2 dB (the middle one of the
                                                          * engine's presets) */
    lnp_egp_t p[8];
} lnp_egt_t;
#define N9 1u
#define N10 2u
#define N11 4u
#define N13 16u
#define N14 32u
#define N15 64u
#define ENGI_ANALOG 0u                                   /* (engines.c ENGINES[]: the ones core.h does not name) */
#define ENGI_FORMANT 5u
_Static_assert(ENGI_DRAWBAR == 7u, "ENGINES[]");
static const lnp_egt_t EG_T[] = {
    {ENGI_LADDER, 0, P_E5, P_E6, P_NO, 11,               /* J-MINI (OSC 1, NOISE: the engine has not those yet) */
     {NONE, SW(E3, 100), SW(E4, 100), NONE, SW(LD_PIT, 4), SW(LD_FLT, 20), BIT(X2, 0, 0), BIT(X2, 1, 0)}},
    {ENGI_POLYMOD, 0, P_E6, P_E7, P_NO, 10,              /* J-PRO */
     {{P_E0, EG_AB, 0}, {P_E0, EG_AB, 1}, BIT(E0, 1, 0), ONE(E1, 0), ONE(E1, 1), ONE(E1, 2), RO(E1, 3, 0), SW(E4, 64)}},
    {ENGI_DCO, 0, P_E5, P_E6, P_NO, 5,                   /* J-106 (PWM by hand and by the LFO add up here) */
     {SW(LD_SHP, 40), BIT(E0, 1, EG_P1), BIT(E0, 0, EG_P1), SW(E2, 90), SW(E3, 40), {P_ED_FLT, EG_NEG, 0}, BIT(E7, 0, 0), BIT(E7, 1, 0)}},
    {ENGI_BLADE, 0, P_E6, P_E7, P_NO, 0,                 /* J-C80: a layer keeps one wave */
     {SW(X3, 64), BIT(E1, 0, EG_P1 | EG_KEEP), BIT(E1, 1, EG_P1 | EG_KEEP), BIT(E2, 0, EG_P1 | EG_KEEP),
      BIT(E2, 1, EG_P1 | EG_KEEP), SW(X2, 90), SW(E5, 64), SW(CHOR, 64)}},
    {ENGI_DRAWBAR, N9 | N10 | N11 | N13 | N15, P_NO, P_NO, P_NO, 0,   /* J-B3 (CHOR: not yet) */
     {SW(E4, 1), {P_E4, EG_PRC, 0}, {P_E4, EG_PRC, 1}, {P_E4, EG_PRC, 2}, NONE, SW(E6, 50), SW(E7, 1), RO(E7, 2, 1)}},
#if LNP_FISA
    {ENGI_FISA, N9 | N10 | N11 | N13 | N15, P_NO, P_NO, P_NO, 0,      /* J-FISA */
     {TAB(0), TAB(1), TAB(2), TAB(3), TAB(4), SW(E4, 1), SW(E7, 1), RO(E7, 2, 1)}},
#endif
    {ENGI_FM6, N9 | N10, P_NO, P_NO, P_NO, 0,            /* J-DX7 */
     {BIT(X12, 0, EG_INV), BIT(X12, 1, EG_INV), BIT(X12, 2, EG_INV), BIT(X12, 3, EG_INV), BIT(X12, 4, EG_INV),
      BIT(X12, 5, EG_INV), SW(E1, 5), RO(LTRIG, 0, 1)}},
    {ENGI_PHASE, N9, P_NO, P_NO, P_E3, 0,                /* J-CZ1: pad 10 the DCW's (TONE MIX, two sounds at once: LAYER's) */
     {LIN(0), LIN(1), LIN(2), LIN(3), RO(E5, 1, 0), RO(E5, 2, 0), NONE, NONE}},
#if LNP_OBX
    {ENGI_OBX, 0, P_E0, P_E1, P_E2, 3,                   /* J-OBX */
     {RO(E4, 1, 2), RO(E4, 2, 1), RO(E5, 1, 2), RO(E5, 2, 1), SW(X1, 1), SW(X3, 40), SW(X5, 1), SW(X6, 1)}},
#endif
#if LNP_JU8
    {ENGI_JU8, 0, P_E0, P_E1, P_E2, 3,                   /* J-8: one selector for SYNC / LO FREQ, one for PW LFO / ENV */
     {RO(X1, 1, 0), RO(X1, 2, 0), SW(X0, 40), RO(X4, 0, 1), RO(X4, 2, 1), SW(X3, 40), SW(X5, 1), {P_X7, EG_XOR, 0}}},
#endif
    {ENGI_ANALOG, 0, P_E4, P_E5, P_NO, 1,
     {ONE(E0, 0), ONE(E0, 1), ONE(E0, 4), ONE(E0, 5), SW(E2, 64), SW(E3, 40), SW(E6, 50), SW(E7, 64)}},
    {ENGI_SUPERSAW, 0, P_E5, P_E6, P_NO, 4,
     {ONE(E2, 0), ONE(E2, 1), ONE(E2, 2), SW(E3, 80), SW(E4, 40), SW(E7, 50), NONE, NONE}},
    {ENGI_ACID, N11 | N15, P_E1, P_E2, P_E3, 9,
     {ONE(E0, 0), ONE(E0, 1), SW(E5, 80), SW(E6, 50), NONE, NONE, NONE, NONE}},
    {ENGI_STRINGS, N9 | N10, P_NO, P_NO, P_NO, 0,
     {SW(E0, 100), SW(E1, 100), SW(E2, 100), SW(E3, 100), SW(E5, 80), SW(E6, 60), NONE, NONE}},
    {ENGI_TINE, N9 | N10 | N11 | N13, P_NO, P_NO, P_NO, 0,
     {ONE(E0, 0), ONE(E0, 1), SW(E1, 64), SW(E2, 64), SW(E4, 64), NONE, NONE, NONE}},
    {ENGI_CLAV, N9 | N10 | N11 | N13, P_NO, P_NO, P_NO, 0,
     {BIT(E0, 0, EG_P1 | EG_KEEP | EG_CLV), BIT(E0, 1, EG_P1 | EG_KEEP | EG_CLV), RO(E0, 3, 2),
      ONE(E1, 0), ONE(E1, 1), ONE(E1, 2), ONE(E1, 3), SW(E7, 90)}},
    {ENGI_REED, 0, P_E6, P_E7, P_NO, 1,
     {ONE(E0, 0), ONE(E0, 1), ONE(E0, 2), ONE(E0, 3), ONE(E0, 4), ONE(E0, 5), ONE(E0, 6), SW(E5, 50)}},
    {ENGI_LA, 0, P_E6, P_E7, P_NO, 1,
     {ONE(E3, 0), ONE(E3, 1), ONE(E3, 2), ONE(E3, 3), SW(E1, 90), SW(E4, 40), SW(E5, 60), NONE}},
    {ENGI_PHYS, N9 | N10 | N11, P_NO, P_NO, P_NO, 0,
     {ONE(E0, 0), ONE(E0, 1), ONE(E0, 2), ONE(E0, 3), SW(E6, 80), NONE, NONE, NONE}},
    {ENGI_FORMANT, N9 | N10, P_NO, P_NO, P_NO, 0,        /* VOICE */
     {SW(E2, 64), SW(E5, 40), SW(E7, 40), NONE, NONE, NONE, NONE, NONE}},
    {ENGI_SAMPLE, 0, P_E4, P_NO, P_NO, 0,
     {SW(E3, 1), SW(E2, 70), SW(E6, 50), NONE, NONE, NONE, NONE, NONE}},
#if FELUCCA_SLICE
    {ENGI_SLICE, N9 | N10 | N11 | N13 | N14 | N15, P_NO, P_NO, P_NO, 0,
     {ONE(E1, 0), ONE(E1, 1), ONE(E1, 2), ONE(E1, 3), ONE(E4, 0), ONE(E4, 1), ONE(E4, 2), SW(E5, 1)}},
#endif
    {ENGI_NOISE, 0, P_E2, P_E3, P_NO, 0,
     {ONE(E0, 0), ONE(E0, 1), ONE(E0, 2), ONE(E0, 3), SW(E6, 50), SW(E4, 127), NONE, NONE}},
};
#undef SW
#undef RO
#undef ONE
#undef BIT
#undef NONE
#undef LIN
#undef TAB
#undef P_NO
enum { EG_FILT = 8, EG_FENV, EG_VENV, EG_LFO, EG_GLIDE, EG_MONO, EG_UNI, EG_RESET };   /* the slots of pads 9-16 */
#define EG_LOG 24u                                       /* the most a sound's pads can move: 8 of the engine's, the common
                                                          * row's 15 */
static struct {
    uint8_t n, t, show, scn, eng, pre, snd, sav;         /* how many; the player, Show, the part, its sound; a save */
    uint16_t cur, user;                                  /* the bank */
    struct { uint8_t id; int16_t was, now; } m[EG_LOG];
} lnp_eg;
UI_SMALL static track_t *lnp_eg_trk(void)                /* the chosen sound's player, 0: the drums */
{
    track_t *t = &trk[song.sel % NTRK];
    return is_drum(t) ? 0 : t;
}
UI_SMALL static const lnp_egt_t *lnp_eg_of(const track_t *t)
{
    uint32_t i;
    for (i = 0; t && i < NELEM(EG_T); i++)
        if (EG_T[i].eng == t->eng_req)
            return &EG_T[i];
    return 0;
}
/* what a pad moved of player t's value id: x as it was before (lnp_parts.c: an edit is what the pads did not do) */
UI_SMALL static int32_t lnp_eg_base(uint32_t t, uint32_t id, int32_t x)
{
    uint32_t i;
    for (i = 0; !lnp_eg.sav && t == lnp_eg.t && i < lnp_eg.n; i++)
        if (lnp_eg.m[i].id == id && lnp_eg.m[i].now == x)
            return lnp_eg.m[i].was;
    return x;
}
UI_SMALL static int lnp_eg_on(void) { return lnp_eg.n != 0; }   /* STAGE's mark beside the name; SAVE held stores the preset */
UI_SMALL static void lnp_eg_keep(void) { lnp_eg.n = 0; }        /* the values stay, the sound's edit from here */
UI_SMALL static void lnp_eg_save(int on) { lnp_eg.sav = (uint8_t)on; }   /* 1: the values as heard count (lnp_preset_save) */
UI_SMALL static int lnp_eg_same(void)                    /* the player still on the sound the pads moved */
{
    const track_t *t = &trk[lnp_eg.t % NTRK];
    return lnp_tsnd[lnp_eg.t % NPART] == lnp_eg.snd && t->eng_req == lnp_eg.eng && t->preset == lnp_eg.pre && t->user == lnp_eg.user;
}
/* value id is about to change: under sounding voices over 23 ms (voice.c pad_glide), but what is a choice, not an amount */
UI_SMALL static void lnp_eg_go(const track_t *t, uint32_t id)
{
    const param_desc_t *d = track_desc(t, id);
    if (d && !d->names && d->max - d->min > 9 && !(id == P_X12 && t->eng_req == ENGI_FM6) && !(id == P_E0 && t->eng_req == ENGI_FISA))
        pad_glide(t, id);
}
UI_SMALL static void lnp_eg_back(void)                   /* the values as they were (Show's end calls it: lnp_stage.c) */
{
    track_t *t = &trk[lnp_eg.t % NTRK];
    uint32_t i;
    if (!lnp_eg.n)
        return;
    if (lnp_eg_same()) {
        fm1_irq_off();
        for (i = 0; i < lnp_eg.n; i++)
            if (t->p[lnp_eg.m[i].id] == lnp_eg.m[i].now)
                lnp_eg_go(t, lnp_eg.m[i].id), t->p[lnp_eg.m[i].id] = lnp_eg.m[i].was;
        fm1_irq_on();
    }
    lnp_eg.n = 0;
    ui.force = 1;
}
UI_SMALL static void lnp_eg_poll(void)                   /* every frame, and before a tap */
{
    const track_t *t = &trk[lnp_eg.t % NTRK];
    uint32_t i;
    if (!lnp_eg.n)
        return;
    if ((lnp_show != 0) != lnp_eg.show || lnp_cur != lnp_eg.cur || (lnp_show && lnp_scene != lnp_eg.scn) ||
        (song.sel < NPART && song.sel != lnp_eg.t) || !lnp_eg_same()) {
        lnp_eg_back();
        return;
    }
    for (i = 0; i < lnp_eg.n; i++)                       /* (turned since by a knob, a fader, MIDI: that one's) */
        if (t->p[lnp_eg.m[i].id] != lnp_eg.m[i].now)
            lnp_eg.m[i--] = lnp_eg.m[--lnp_eg.n];
}
UI_SMALL static int32_t lnp_eg_was(const track_t *t, uint32_t id) { return lnp_eg_base((uint32_t)(t - trk), id, t->p[id]); }
UI_SMALL static void lnp_eg_set(track_t *t, uint32_t id, int32_t v)
{
    const param_desc_t *d = track_desc(t, id);
    uint32_t i;
    if (d && d->max > d->min && !(id == P_E0 && t->eng_req == ENGI_FISA))   /* (its tabs: past REG's knob) */
        v = clamp(v, d->min, d->max);
    if (t->p[id] == v)
        return;
    if (!lnp_eg.n) {
        lnp_eg.t = (uint8_t)(t - trk), lnp_eg.show = lnp_show != 0, lnp_eg.scn = lnp_scene, lnp_eg.cur = (uint16_t)lnp_cur;
        lnp_eg.snd = lnp_tsnd[lnp_eg.t % NPART], lnp_eg.eng = t->eng_req, lnp_eg.pre = t->preset, lnp_eg.user = t->user;
    }
    for (i = 0; i < lnp_eg.n && lnp_eg.m[i].id != id; i++)
        ;
    if (i >= EG_LOG)
        return;
    if (i == lnp_eg.n)
        lnp_eg.m[i].id = (uint8_t)id, lnp_eg.m[i].was = t->p[id], lnp_eg.n++;
    lnp_eg.m[i].now = (int16_t)v;
    lnp_eg_go(t, id);
    t->p[id] = (int16_t)v;
    if (lnp_eg.m[i].was == v)                            /* (as it was: nothing of the pads') */
        lnp_eg.m[i] = lnp_eg.m[--lnp_eg.n];
}
/* the common row's: the values each turns off (id, off) and one of them on when the sound had none (id, soft) */
typedef struct { uint8_t id; int8_t off; } lnp_ego_t;
static const lnp_ego_t EG_VENVV[] = {{P_ATK, 0}, {P_DEC, 0}, {P_SUS, 127}, {P_REL, 10}};
static const lnp_ego_t EG_LFOV[] = {{P_LD_PIT, 0}, {P_LD_FLT, 0}, {P_LD_SHP, 0}, {P_LD_AMP, 0}};
/* pad p's values -> o (at most 4), how many; soft: the one that comes on by itself, its value */
UI_SMALL static uint32_t lnp_eg_vals(const lnp_egt_t *g, uint32_t p, lnp_ego_t *o, lnp_ego_t *soft)
{
    uint32_t n = 0;
    switch (p) {
    case EG_FILT:
        o[n].id = g->cut, o[n++].off = 127;
        if (g->res != EG_NO)
            o[n].id = g->res, o[n++].off = 0;
        soft->id = g->cut, soft->off = 80;
        break;
    case EG_FENV:
        o[n].id = P_ED_FLT, o[n++].off = 0;
        if (g->env != EG_NO)
            o[n].id = g->env, o[n++].off = 0;
        soft->id = o[n - 1u].id, soft->off = 30;
        break;
    case EG_VENV:
        memcpy(o, EG_VENVV, sizeof EG_VENVV), n = 4;
        soft->id = P_SUS, soft->off = 64;
        break;
    case EG_LFO:
        memcpy(o, EG_LFOV, sizeof EG_LFOV), n = 4;
        soft->id = g->eng == ENGI_FM6 ? P_LD_SHP : P_LD_PIT, soft->off = 4;   /* (J-DX7: VIB, fm6_cdesc) */
        break;
    default:
        o[n].id = P_GLIDE, o[n++].off = 0;
        soft->id = P_GLIDE, soft->off = 40;
        break;
    }
    return n;
}
/* J-FISA's tabs as they are: a registration's nearest ones (FLUTE, 8 4 2, STRING, REED, FULL, BASS, MIX, SOFT) */
static const uint8_t EG_TABS[8] = {1, 17, 8, 2, 31, 1, 5, 17};
#define EG_TABM(v) ((v) > 7 ? ((uint32_t)(v) - 7u) & 31u : EG_TABS[(v) & 7])
/* J-CZ1's lines as they sound now (eng_phase.c: line 2 plays when it has something of its own), 0..3 as EG_LIN's */
UI_SMALL static uint32_t lnp_eg_line(const track_t *t)
{
    const int16_t *v = t->p;
    if (CZ_ISFULL(v))                                    /* (a complete tone: its LINE SELECT) */
        return (uint32_t)v[CF_SEL] & 3u;
    if (v[P_X2] <= 0 || (!v[P_E4] && !v[P_E5] && !v[P_X0] && !v[P_X1]))
        return 0;
    return v[P_X14] <= 0 ? 1u : v[P_X0] || v[P_X1] ? 2u : 3u;
}
UI_SMALL static void lnp_eg_line_set(track_t *t, uint32_t n)   /* the sound's own values where they do; else 127, SQR, 12 ct */
{
    int32_t l1 = lnp_eg_was(t, P_X14), l2 = lnp_eg_was(t, P_X2), w = lnp_eg_was(t, P_X0), h = lnp_eg_was(t, P_X1);
    int32_t c = lnp_eg_was(t, P_E4);
    if (CZ_ISFULL(t->p)) {
        lnp_eg_set(t, CF_SEL, (int32_t)n);
        return;
    }
    lnp_eg_set(t, P_X14, n == 1u ? 0 : l1 > 0 ? l1 : 127);
    lnp_eg_set(t, P_X2, n == 0u ? 0 : l2 <= 0 ? 127 : n == 1u && l2 < l1 ? l1 : l2);   /* (alone: as loud as line 1) */
    if (n == 1u)
        lnp_eg_set(t, P_E5, 0);                          /* (RING, NOISE: line 1's too) */
    else
        lnp_eg_set(t, P_E5, lnp_eg_was(t, P_E5));
    lnp_eg_set(t, P_X0, n == 3u ? 0 : n && !w && !h ? 2 : w);
    lnp_eg_set(t, P_X1, n == 3u ? 0 : h);
    lnp_eg_set(t, P_E4, n == 3u && !c ? 12 : c);
}
/* the J-106's ENV inverted by its pad: FREQ up by what ENV adds at its top (juno_cut_mod: 2 steps a step), so the sweep
 * is the same one, backwards; without it most sounds would be silent. 126: 127 is FILTER open */
UI_SMALL static void lnp_eg_inv(track_t *t, const lnp_egt_t *g)
{
    int32_t c, e = t->p[P_ED_FLT];
    if (g->eng == ENGI_DCO && t->p[g->cut] != 127)
        c = lnp_eg_was(t, g->cut), lnp_eg_set(t, g->cut, e < 0 && lnp_eg_was(t, P_ED_FLT) >= 0 && c < 126 ? clamp(c - 2 * e, 0, 126) : c);
}
UI_SMALL static int lnp_eg_lit(const track_t *t, const lnp_egt_t *g, uint32_t p)   /* 1 on, 0 off, -1 dark */
{
    const param_desc_t *d;
    lnp_ego_t o[4], s;
    uint32_t i, n;
    int32_t v, a;
    if (p == EG_RESET)
        return lnp_eg_on();
    if (p >= 8u) {
        if ((g->no >> (p - 8u)) & 1u || ((p == EG_FENV || p == EG_VENV) && g->eng == ENGI_PHASE && CZ_ISFULL(t->p)))
            return -1;                                   /* (a complete J-CZ1 tone: its envelopes are its six) */
        v = t->p[P_VOICE];
        if (p == EG_MONO)
            return v == V_MONO || v == V_LEGATO;
        if (p == EG_UNI)
            return v == V_UNISON;
        for (i = 0, n = lnp_eg_vals(g, p, o, &s); i < n; i++)
            if (o[i].id == P_REL ? t->p[P_REL] > o[i].off : t->p[o[i].id] != o[i].off)
                return 1;
        return 0;
    }
    if (g->p[p].id == EG_NO || !(d = track_desc(t, g->p[p].id)) || d->max <= d->min)
        return -1;                                       /* (or not this sound's: J-B3 on a combo registration) */
    v = t->p[g->p[p].id], a = g->p[p].a;
    switch (g->p[p].k) {
    case EG_RO:
        return v == a >> 4;
    case EG_BIT:
        if ((a & (int32_t)EG_CLV) && v == 3)
            v = 2;
        return (int)((((uint32_t)v + ((uint32_t)a >> 4 & 1u)) >> (a & 7)) & 1u) ^ ((a & (int32_t)EG_INV) != 0);
    case EG_AB: return (v & 1) == a;
    case EG_XOR: return v >= 2;
    case EG_PRC:                                         /* OFF, then 2ND 3RD, each plain, SOFT, SLOW */
        if (v <= 0)
            return -1;
        return a == 2 ? !(v & 1) : a ? v < 5 : v == 3 || v == 4;
    case EG_NEG: return v < 0;
    case EG_TAB: return (int)((EG_TABM(v) >> a) & 1u);
    case EG_LIN: return lnp_eg_line(t) == (uint32_t)a;
    default: return v != 0;
    }
}
/* the loudness: FILTER open and VOL ENV flat are louder, by what they changed; the sound's trim (1/2 dB) gives it back.
 * Measured on the 347 factory presets (the loudest 100 ms, BS.1770's weighting) */
/* .. and more for the factory presets the rule leaves 3 dB or more louder (UX: no pad may): {engine, preset, pad 9's,
 * pad 11's}, 1/2 dB */
static const uint8_t EG_LOUD[][4] = {
    {ENGI_LADDER, 4, 7, 0}, {ENGI_DCO, 12, 4, 14}, {ENGI_DCO, 15, 4, 0}, {ENGI_POLYMOD, 16, 4, 4}, {ENGI_BLADE, 9, 0, 6},
    {ENGI_BLADE, 11, 0, 9}, {ENGI_PHASE, 15, 0, 6}, {ENGI_LA, 3, 0, 4}, {ENGI_LA, 7, 4, 0}, {ENGI_LA, 8, 4, 0},
    {ENGI_DRAWBAR, 7, 0, 21}, {ENGI_NOISE, 8, 5, 15}, {ENGI_SUPERSAW, 1, 0, 23}, {ENGI_SUPERSAW, 4, 0, 22},
    {ENGI_CLAV, 3, 0, 9},
#if LNP_JU8
    {ENGI_JU8, 4, 9, 0}, {ENGI_JU8, 9, 0, 4}, {ENGI_JU8, 15, 11, 0},
#endif
#if LNP_FISA
    {ENGI_FISA, 2, 0, 6},
#endif
};
UI_SMALL static void lnp_eg_trim(track_t *t, const lnp_egt_t *g)
{
    int32_t x = lnp_eg_was(t, P_ED_FX), f = 0, v = 0;
    uint32_t i;
    for (i = 0; i < NELEM(EG_LOUD); i++)
        if (EG_LOUD[i][0] == g->eng && EG_LOUD[i][1] == t->preset)
            f = EG_LOUD[i][2], v = EG_LOUD[i][3];
    if (g->cut != EG_NO && lnp_eg_was(t, g->cut) != t->p[g->cut] && t->p[g->cut] == 127)
        x -= g->trim + f;
    if (lnp_eg_was(t, P_SUS) != t->p[P_SUS] && t->p[P_SUS] == 127)
        x -= v + (((127 - lnp_eg_was(t, P_SUS)) * (12 + ((127 - lnp_eg_was(t, P_DEC)) * 24 >> 7)) +
                   clamp(lnp_eg_was(t, P_ATK) - 64, 0, 63) * 72) >> 8);
    lnp_eg_set(t, P_ED_FX, x);
}
UI_SMALL static void lnp_eg_leds(void)
{
    static const uint8_t COL[3][3] = {{255, 140, 0}, {200, 200, 200}, {150, 60, 255}};   /* the engine's, common, RESET */
    const track_t *t = lnp_eg_trk();
    const lnp_egt_t *g = lnp_eg_of(t);
    uint32_t p;
    for (p = 0; p < LNP_NPAD; p++) {
        int k = g ? lnp_eg_lit(t, g, p) : -1;
        if (k < 0)
            lnp_pad_led(p, 0, 0, 0);
        else
            lnp_smk_dim(p, COL[p == EG_RESET ? 2 : p >= 8u], k ? 0u : 3u);
    }
}
UI_SMALL static void lnp_eg_tap(uint32_t p)
{
    static const char C[8][11] = {"FILTER", "FILTER ENV", "VOL ENV", "LFO", "GLIDE", "MONO", "UNISON", "RESET"};
    static const char T[5][10] = {"FLUTE 8", "OBOE 8", "TRUMPET 8", "STRING 8", "FLUTE 4"};
    static const char L[4][10] = {"LINE 1", "LINE 2", "LINE 1+2'", "LINE 1+1'"};
    track_t *t = lnp_eg_trk();
    const lnp_egt_t *g = lnp_eg_of(t);
    const param_desc_t *d;
    lnp_ego_t o[4], s;
    char b[24], val[8];
    const char *u = "";
    uint32_t i, n, id;
    int32_t v, a, k, w = 0;
    ui.force = 1;
    if (!g) {
        ui_message("NO ENGINE");
        return;
    }
    lnp_eg_poll();
    if (p == EG_RESET) {                                 /* (what a knob edited stays: nothing to ask) */
        lnp_eg_back();
        ui_message(C[7]);
        return;
    }
    k = lnp_eg_lit(t, g, p);
    if (k < 0)
        return;
    fm1_irq_off();                                       /* (the mix never plays half of it) */
    if (p == EG_MONO || p == EG_UNI) {
        v = lnp_eg_was(t, P_VOICE);
        if (k)                                           /* (off: what the sound has, else POLY) */
            v = (v == V_UNISON) == (p == EG_UNI) ? V_POLY : v;
        else
            v = p == EG_UNI ? V_UNISON : v == V_LEGATO ? v : V_MONO;
        lnp_eg_set(t, P_VOICE, v);
    } else if (p >= 8u) {
        n = lnp_eg_vals(g, p, o, &s);
        for (i = 0; i < n; i++)                          /* (w: the sound has it) */
            w |= o[i].id == P_REL ? lnp_eg_was(t, P_REL) > o[i].off : lnp_eg_was(t, o[i].id) != o[i].off;
        for (i = 0; i < n; i++)
            lnp_eg_set(t, o[i].id, k && w ? o[i].off : lnp_eg_was(t, o[i].id));
        if (!k && !w) {
            lnp_eg_set(t, s.id, s.off);
            if (p == EG_VENV)
                lnp_eg_set(t, P_DEC, 64), lnp_eg_set(t, P_REL, 40);
        }
        if (p == EG_FILT || p == EG_VENV)
            lnp_eg_trim(t, g);
        if (p == EG_FILT || p == EG_FENV)
            lnp_eg_inv(t, g);
    } else {
        id = g->p[p].id, a = g->p[p].a, v = t->p[id], w = lnp_eg_was(t, id);
        switch (g->p[p].k) {
        case EG_RO: v = !k ? a >> 4 : w != a >> 4 && (a >> 4) != (a & 15) ? w : a & 15; break;
        case EG_AB: v = (v & ~1) | a; break;
        case EG_XOR: v ^= 3; break;
        case EG_BIT:
            n = (uint32_t)a >> 4 & 1u;
            if ((a & (int32_t)EG_CLV) && v == 3)
                v = 2;
            i = (uint32_t)v + n;
            if (n && !(a & (int32_t)EG_KEEP))
                i &= 3u;                                 /* (J-106: none is OFF, its 4th) */
            i ^= 1u << (a & 7);
            if ((a & (int32_t)EG_KEEP) && !i)
                break;                                   /* (the last one stays) */
            v = i >= n ? (int32_t)(i - n) : 3;
            if ((a & (int32_t)EG_CLV) && v == 2 && w == 3)
                v = 3;                                   /* (both again: in PHASE, as the sound has them) */
            break;
        case EG_PRC:                                     /* (v - 1: bit 0 the 3rd; >> 1: plain, SOFT, SLOW) */
            i = (uint32_t)v - 1u, n = i >> 1;
            v = (int32_t)(1u + (a == 2 ? i ^ 1u : (i & 1u) | (n == (a ? 2u : 1u) ? 0u : a ? 2u : 1u) << 1));
            break;
        case EG_NEG: v = k ? (w > 0 ? w : -w) : w < 0 ? w : w ? -w : -30; break;
        case EG_TAB:
            i = EG_TABM(v) ^ 1u << a;
            if (i)                                       /* (the sound's own again: as it has it) */
                v = i == EG_TABM(w) ? w : (int32_t)i + 7;
            break;
        case EG_LIN:
            lnp_eg_line_set(t, (uint32_t)a);
            v = t->p[id];
            break;
        default: v = k ? 0 : w ? w : a; break;
        }
        lnp_eg_set(t, id, v);
        if (id == P_ED_FLT)
            lnp_eg_inv(t, g);
    }
    fm1_irq_on();
    if (p >= 8u) {
        str_cpy(b, C[p - 8u], sizeof b);
        str_cpy(b + str_len(b), k ? " OFF" : " ON", 5);
    } else {
        d = track_desc(t, id = g->p[p].id);
        str_cpy(b, g->p[p].k == EG_TAB ? T[g->p[p].a % 5u] : g->p[p].k == EG_LIN ? L[g->p[p].a & 3u] : id == P_LD_PIT ? "OSC MOD" : id == P_LD_FLT ? "FLT MOD" :
                   id == P_LD_SHP ? "PWM LFO" : id == P_ED_FLT ? "ENV INV" : id == P_X12 ? "OP" : d ? d->label : "", 10);
        if (id == P_X12)
            fmt_int(b + str_len(b), (int32_t)p + 1);
        str_cpy(b + str_len(b), " ", 2);
        if (d && d->names && g->p[p].k != EG_TAB)
            param_format(d, t->p[id], val, &u);
        else
            str_cpy(val, g->p[p].k == EG_LIN ? "" : g->p[p].k == EG_TAB ? (lnp_eg_lit(t, g, p) ? "ON" : "OFF") : k ? "OFF" : "ON", 4);
        str_cpy(b + str_len(b), val, 8);
    }
    ui_message(b);
}
