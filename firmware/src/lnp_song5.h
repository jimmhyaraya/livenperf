/* LIVEnPERF 2.0 (Jim 2026-12-17: "the song's sounds, no T1 / T2 / T3"): a song as the flash keeps it, version 5, 274 B,
 * 14 a bank, in the banks of v4 (lnp_song4.h): the same objects, the same length, told apart by each RECORD's ver.
 * 16 equal places (a sound by reference + the song's mix, pattern, LAYER partner), up to 7 PAT arpeggiators, the
 * song's own drums. 2.0 reads v4 and v5 and writes v5 only when a song is saved (the Auditor's G1: a unit taken back
 * to 1.4.x keeps every song it did not save on 2.0). The contract: v20-sonidos/contrato-2.0-sonidos.txt, 6.
 * Pure (no flash, no globals), as lnp_song4.h. Needs, before it: lnp_song4.h and what it needs, lnp_song_t (2.0's
 * working record), LNP_VER5, LNP_PL_DRUM, LNP_SNDS, LNP_NPAT */
#define LNP_F5_KIND 3u                           /* place f: bits 0-1 the kind (0 empty, 1 a sound) */
#define LNP_F5_PAT 0x40u                         /* bit 6: its arp on the song's PAT (an arp[] slot holds it) */
#define LNP_F5_MUTE 0x80u                        /* bit 7: muted */
#define LNP_R5_USER 0x8000u                      /* ref bit 15: a USER sound, bits 0-14 its slot + 1; else factory: the
                                                  * engine in bits 8-14, the preset in bits 0-7 */
#define LNP_NARP5 7u                             /* PAT arpeggiators a song keeps (as v4's 7; an 8th: its sound's own) */
#define LNP_LV5_OWN (-1)                         /* (the working record) level: the sound's own (0xFF stored) */
typedef struct {
    uint8_t f, rlo, rhi;                         /* LNP_F5_*, the reference (LNP_R5_USER) */
    uint8_t level;                               /* 0..127, LNP_LV_OWN (0xFF): the sound's own */
    int8_t pan;                                  /* -64..63, LNP_PAN_OWN (-128): the sound's own */
    uint8_t pat;                                 /* the bank pattern it plays, 1..LNP_NPAT (0 none) */
    uint8_t layer;                               /* its LAYER partner, 1 + its place (0 none) */
} lnp_pl5_t;
typedef struct {
    uint8_t used, ver, np, root;                 /* LNP_USED, 5, P_COUNT when stored, key 0..11 */
    uint8_t scale, sig, rsv0[2];                 /* as v4's */
    int16_t bpm, swing;
    char name[12];
    lnp_pl5_t pl[LNP_SNDS];                      /* places 1..16 */
    uint8_t arp[LNP_NARP5][1u + LNP_NARP];       /* [0]: 1 + the place (0 free); P_AMODE .. P_AORDER (MODE PAT) */
    uint8_t rsv[9];                              /* 0 (room for an addition without a v6) */
    uint8_t dkit, dathi;                         /* the drums: their kit, P_AT's high byte, */
    int8_t dp[LNP_NDR];                          /* P_LEVEL .. P_AT (P_MUTE: the drums muted) */
} lnp_c5song_t;
_Static_assert(sizeof(lnp_pl5_t) == 7u && sizeof(lnp_c5song_t) == sizeof(lnp_csong_t) &&
                   __builtin_offsetof(lnp_c5song_t, pl) == 24u && __builtin_offsetof(lnp_c5song_t, arp) == 136u &&
                   __builtin_offsetof(lnp_c5song_t, rsv) == 199u && __builtin_offsetof(lnp_c5song_t, dkit) == 208u &&
                   __builtin_offsetof(lnp_c5song_t, dp) == 210u,
               "a song as stored (2.0): 274 B, as v4");
/* a sound's reference <-> d */
static void lnp_r5_get(lnp_snd_t *d, uint32_t r)
{
    if (r & LNP_R5_USER) {
        d->engine = 0, d->preset = 0;
        lnp_su_set(d, r & 0x7FFFu);
    } else {
        d->user = 0;
        d->engine = (uint8_t)((r >> 8) & 0x7Fu), d->preset = (uint8_t)r;
    }
}
static uint32_t lnp_r5_of(const lnp_snd_t *d)
{
    uint32_t su = lnp_su(d);
    return su ? (LNP_R5_USER | (su & 0x7FFFu)) : ((uint32_t)(d->engine & 0x7Fu) << 8 | d->preset);
}
/* the layers kept only both ways, each between two sounds (no chains, never itself) */
static void lnp_w_layers(lnp_song_t *w)
{
    uint32_t n, m;
    for (n = 0; n < LNP_SNDS; n++) {
        m = w->layer[n] ? w->layer[n] - 1u : LNP_SNDS;
        if (m >= LNP_SNDS || m == n || w->layer[m] != n + 1u || w->snd[n].kind != LNP_SND_PART ||
            w->snd[m].kind != LNP_SND_PART)
            w->layer[n] = 0;
    }
}
/* c (v4, lnp_song4.h) -> w, exactly as 1.4.x plays it (lnp_c_unpack's rules; the Auditor's I1): the places by their
 * index, the drum place empty (its kit, level, pan, mute the song's drums), pref -> each place's pattern. No drums:
 * snd[LNP_PL_DRUM] empty (the drum track keeps the kit it has, as on 1.4.x; a save captures it) */
static void lnp_c4_w(lnp_song_t *w, const lnp_csong_t *c)
{
    uint32_t n, j;
    memset(w, 0, sizeof *w);
    if (c->used != LNP_USED || c->ver != 4u)
        return;
    memcpy(w, c, __builtin_offsetof(lnp_csong_t, pref));
    w->ver = LNP_VER5, w->from4 = 1u;
    for (n = 0; n < LNP_SNDS; n++) {
        const lnp_plc_t *p = &c->plc[n];
        lnp_snd_t *s = &w->snd[n];
        uint32_t k = p->kind & LNP_PL_KIND, su = (uint32_t)p->ulo | (uint32_t)p->uhi << 8;
        if (k == LNP_SND_DRUM && n < LNP_SND) {
            if (c->drum == n) {                          /* (the drums: their values, then the place's mix over them) */
                lnp_snd_t *d = &w->snd[LNP_PL_DRUM];
                d->kind = LNP_SND_DRUM;
                memcpy(d->p, c->dp, sizeof c->dp);
                d->athi = c->dathi;
                d->p[P_E0] = (int8_t)p->preset;
                if (p->level != LNP_LV_OWN)
                    d->p[P_LEVEL] = (int8_t)(p->level & 127u);
                if (p->pan != LNP_PAN_OWN)
                    d->p[P_PAN] = p->pan;
                d->p[P_MUTE] = (int8_t)!!(p->kind & LNP_PL_MUTE);
            }
            continue;                                    /* (a second drum place: empty, its kit lost already in v4) */
        }
        if (k != LNP_SND_PART)
            continue;
        s->kind = LNP_SND_PART;
        if (su)
            lnp_su_set(s, su);
        else
            s->engine = p->engine, s->preset = p->preset;
        s->p[P_LEVEL] = (int8_t)(p->level != LNP_LV_OWN ? (int32_t)(p->level & 127u) : n < LNP_SND ? LNP_LV_DEF : LNP_LV5_OWN);
        s->p[P_PAN] = p->pan;                            /* (LNP_PAN_OWN: the sound's own) */
        if (n < LNP_SND && p->pan == LNP_PAN_OWN)
            s->p[P_PAN] = 0;                             /* (1.4.x: places 1..7 own pan = 0, lnp_c_unpack) */
        s->p[P_MUTE] = (int8_t)!!(p->kind & LNP_PL_MUTE);
        if (n < LNP_SND) {
            w->pref[n] = c->pref[n] <= LNP_NPAT ? c->pref[n] : 0u;
            if (c->arp[n][0] == LNP_AM_PAT)
                for (j = 0; j < LNP_NARP; j++)
                    s->p[P_AMODE + j] = c->arp[n][j];
        }
    }
}
/* c (v5) -> w (a record not whole: w empty). A layer / arp slot not sane: left out (the Auditor's I2) */
static void lnp_c5_w(lnp_song_t *w, const lnp_c5song_t *c)
{
    uint32_t n, j;
    memset(w, 0, sizeof *w);
    if (c->used != LNP_USED || c->ver != LNP_VER5)
        return;
    memcpy(w, c, __builtin_offsetof(lnp_c5song_t, pl));
    for (n = 0; n < LNP_SNDS; n++) {
        const lnp_pl5_t *p = &c->pl[n];
        lnp_snd_t *s = &w->snd[n];
        if ((p->f & LNP_F5_KIND) != 1u)
            continue;
        s->kind = LNP_SND_PART;
        lnp_r5_get(s, (uint32_t)p->rlo | (uint32_t)p->rhi << 8);
        s->p[P_LEVEL] = (int8_t)(p->level <= 127u ? (int32_t)p->level : LNP_LV5_OWN);
        s->p[P_PAN] = p->pan >= -64 ? p->pan : (int8_t)LNP_PAN_OWN;
        s->p[P_MUTE] = (int8_t)!!(p->f & LNP_F5_MUTE);
        w->pref[n] = p->pat <= LNP_NPAT ? p->pat : 0u;
        w->layer[n] = p->layer <= LNP_SNDS ? p->layer : 0u;
    }
    for (j = 0; j < LNP_NARP5; j++) {
        uint32_t i, pn = c->arp[j][0];
        lnp_snd_t *s;
        if (!pn || pn > LNP_SNDS || (int8_t)c->arp[j][1] != LNP_AM_PAT)
            continue;
        s = &w->snd[pn - 1u];
        if (s->kind != LNP_SND_PART || LNP_SP(s, P_AMODE) == LNP_AM_PAT)
            continue;                                    /* (an empty place, a place twice: the first) */
        for (i = 0; i < LNP_NARP; i++)
            s->p[P_AMODE + i] = (int8_t)c->arp[j][1u + i];
    }
    lnp_w_layers(w);
    {
        lnp_snd_t *d = &w->snd[LNP_PL_DRUM];
        d->kind = LNP_SND_DRUM;
        memcpy(d->p, c->dp, sizeof c->dp);
        d->athi = c->dathi;
        d->p[P_E0] = (int8_t)c->dkit;
    }
    w->rsv1[0] = c->rsv[0], w->rsv1[1] = c->rsv[1];      /* (2.4) the drums' tuning, its row + 1, its signature (lnp_dtw.c) */
}
/* w -> c (v5; a song not whole: c empty) */
static void lnp_w_c5(lnp_c5song_t *c, const lnp_song_t *w)
{
    uint32_t n, j, a = 0;
    memset(c, 0, sizeof *c);
    if (w->used != LNP_USED || w->np != P_COUNT || !w->name[0])
        return;
    memcpy(c, w, __builtin_offsetof(lnp_c5song_t, pl));
    c->ver = LNP_VER5;
    c->rsv[0] = w->rsv1[0], c->rsv[1] = w->rsv1[1];      /* (2.4) the drums' tuning, its row + 1, its signature (lnp_dtw.c) */
    for (n = 0; n < LNP_SNDS; n++) {
        const lnp_snd_t *s = &w->snd[n];
        lnp_pl5_t *p = &c->pl[n];
        uint32_t r, m;
        int32_t lv = LNP_SP(s, P_LEVEL), pn = LNP_SP(s, P_PAN);
        if (s->kind != LNP_SND_PART)
            continue;
        r = lnp_r5_of(s);
        p->f = (uint8_t)(1u | (LNP_SP(s, P_MUTE) ? LNP_F5_MUTE : 0u));
        p->rlo = (uint8_t)r, p->rhi = (uint8_t)(r >> 8);
        p->level = (uint8_t)(lv >= 0 && lv <= 127 ? lv : LNP_LV_OWN);
        p->pan = (int8_t)(pn >= -64 && pn <= 63 ? pn : LNP_PAN_OWN);
        p->pat = w->pref[n] <= LNP_NPAT ? w->pref[n] : 0u;
        m = w->layer[n] ? w->layer[n] - 1u : LNP_SNDS;
        p->layer = (uint8_t)(m < LNP_SNDS && m != n && w->layer[m] == n + 1u && w->snd[m].kind == LNP_SND_PART ? m + 1u
                                                                                                               : 0u);
        if (LNP_SP(s, P_AMODE) == LNP_AM_PAT && a < LNP_NARP5) {
            p->f |= LNP_F5_PAT;
            c->arp[a][0] = (uint8_t)(n + 1u);
            for (j = 0; j < LNP_NARP; j++)
                c->arp[a][1u + j] = (uint8_t)s->p[P_AMODE + j];
            a++;
        }
    }
    {
        const lnp_snd_t *d = &w->snd[LNP_PL_DRUM];
        if (d->kind == LNP_SND_DRUM) {
            c->dkit = (uint8_t)d->p[P_E0];
            c->dathi = d->athi;
            memcpy(c->dp, d->p, sizeof c->dp);
        } else {
            c->dkit = 0;                                 /* (no drums of its own: the factory kit, default values) */
            for (j = 0; j < LNP_NDR; j++)
                c->dp[j] = (int8_t)(j < P_E0 ? TP[j].def : 0);
            c->dp[P_AT] = (int8_t)(uint8_t)TP[P_AT].def;   /* (P_AT: its low byte here, its high byte in dathi; the
                                                          * Auditor's B1) */
            c->dathi = (uint8_t)((uint32_t)(int32_t)TP[P_AT].def >> 8);
        }
    }
}
/* any stored record -> w (v4 or v5; another: w empty) */
static void lnp_cx_w(lnp_song_t *w, const lnp_csong_t *c)
{
    if (c->ver == LNP_VER5)
        lnp_c5_w(w, (const lnp_c5song_t *)c);
    else
        lnp_c4_w(w, c);
}
