/* LIVEnPERF 1.4.1 (Jim 2026-12-14, "model 2"): a song as the flash keeps it, 274 B, 14 a bank: references and the song's
 * own data only. Its sounds are their USER sound or factory preset as they are now (lnp_parts.c lnp_sound_put: so they
 * were since 1.1; the values 1.4 kept with each were read only when the sound was gone, INIT now); the drums, no
 * reference, keep their values once (one record: another drum place takes it with its own kit, level, pan).
 * Pure (no flash, no globals): the editor's tests compile it (Web Developer, web/editor/test/layout.mjs). It needs,
 * before it: lnp_song3_t (2.0: 1.4's record) / lnp_snd_t / lnp_ref_t, LNP_SP, lnp_su, lnp_su_set, lnp_ru (lnp_song.c), the P_* ids (core.h),
 * memset / memcpy. Format: /mnt/project-files/livenperf/v141/canciones-referencias-formato-v4.txt */
#define LNP_PL_KIND 3u                           /* a place's kind: LNP_SND_EMPTY, LNP_SND_PART, LNP_SND_DRUM */
#define LNP_PL_MUTE 0x80u
#define LNP_LV_OWN 0xFFu                         /* level: the sound's own (places 8..16) */
#define LNP_PAN_OWN (-128)                       /* pan: the sound's own */
#define LNP_LV_DEF 104                           /* (params.c TP[P_LEVEL].def: a level the sound's own, in 1..7) */
#define LNP_AM_PAT 15                            /* (seq.c AM_PAT: the arpeggiator on the song's pattern) */
#define LNP_NARP 8u                              /* P_AMODE .. P_AORDER */
#define LNP_NDR 64u                              /* the drums' values: P_LEVEL .. P_AT (P_AT's low byte) */
typedef struct {
    uint8_t kind;                                /* LNP_PL_KIND bits | LNP_PL_MUTE */
    uint8_t engine;                              /* a sound's engine (the drums: 0) */
    uint8_t preset;                              /* a factory sound's preset; the drums: the kit */
    uint8_t ulo, uhi;                            /* a USER sound: its slot + 1, 16 bits (0: a factory sound) */
    uint8_t level;                               /* 0..127, LNP_LV_OWN */
    int8_t pan;                                  /* -64..63, LNP_PAN_OWN */
} lnp_plc_t;
typedef struct {
    uint8_t used, ver, np, root;                 /* LNP_USED, LNP_VER (4), P_COUNT when stored, key 0..11 */
    uint8_t scale, sig, rsv0[2];                 /* (as lnp_song_t's: rsv0, the entry pages, lnp_entm) */
    int16_t bpm, swing;
    char name[12];
    uint8_t pref[LNP_SND];                       /* places 1..7: the bank pattern, 1 + its slot (0 none) */
    uint8_t drum;                                /* the place whose drums the record keeps, 0xFF none */
    lnp_plc_t plc[LNP_SNDS];                     /* places 1..16 */
    int8_t arp[LNP_SND][LNP_NARP];               /* places 1..7: P_AMODE .. P_AORDER, only when MODE PAT ([0]) */
    uint8_t dkit, dathi;                         /* the drums' record: its kit, P_AT's high byte, */
    int8_t dp[LNP_NDR];                          /* P_LEVEL .. P_AT */
    uint8_t drsv, rsv[7];
} lnp_csong_t;
_Static_assert(sizeof(lnp_plc_t) == 7u && sizeof(lnp_csong_t) == 274u && __builtin_offsetof(lnp_csong_t, plc) == 32u &&
                   __builtin_offsetof(lnp_csong_t, arp) == 144u && __builtin_offsetof(lnp_csong_t, dkit) == 200u &&
                   __builtin_offsetof(lnp_csong_t, pref) == __builtin_offsetof(lnp_song3_t, pref),
               "a song as stored (1.4.1): 274 B, its header as lnp_song3_t's");
_Static_assert(P_AORDER - P_AMODE + 1 == LNP_NARP && P_AT == LNP_NDR - 1u && P_AT < P_E0 && P_LEVEL == 0,
               "lnp_csong_t: the arpeggiator's 8, the drums' P_LEVEL .. P_AT");

/* s (lnp_song3_t, as 1.4 kept it: LNP_VER3, or one lnp_c_unpack made) -> c. dsnd: the place whose drums c keeps (not a
 * drum place: the first one). A song not whole: c empty */
static void lnp_c_pack(lnp_csong_t *c, const lnp_song3_t *s, uint32_t dsnd)
{
    uint32_t n, j, dk = 0xFFu;
    memset(c, 0, sizeof *c);
    if (s->used != LNP_USED || (s->ver != 3u && s->ver != 4u) || s->np != P_COUNT || !s->name[0])
        return;
    memcpy(c, s, __builtin_offsetof(lnp_csong_t, pref));
    c->ver = 4u;
    memcpy(c->pref, s->pref, sizeof c->pref);
    for (n = 0; n < LNP_SND; n++) {
        const lnp_snd_t *d = &s->snd[n];
        lnp_plc_t *p = &c->plc[n];
        uint32_t su;
        if (d->kind != LNP_SND_PART && d->kind != LNP_SND_DRUM)
            continue;
        p->kind = (uint8_t)(d->kind | (LNP_SP(d, P_MUTE) ? LNP_PL_MUTE : 0u));
        p->level = (uint8_t)d->p[P_LEVEL];
        p->pan = d->p[P_PAN];
        if (d->kind == LNP_SND_DRUM) {
            p->preset = (uint8_t)d->p[P_E0];             /* (the kit) */
            if (dk == 0xFFu || n == dsnd)
                dk = n;
            continue;
        }
        p->engine = d->engine;
        if ((su = lnp_su(d)) != 0u)
            p->ulo = (uint8_t)su, p->uhi = (uint8_t)(su >> 8);
        else
            p->preset = d->preset;
        if (LNP_SP(d, P_AMODE) == LNP_AM_PAT)
            for (j = 0; j < LNP_NARP; j++)
                c->arp[n][j] = d->p[P_AMODE + j];
    }
    if (dk < LNP_SND) {
        const lnp_snd_t *d = &s->snd[dk];
        c->drum = (uint8_t)dk;
        c->dkit = (uint8_t)d->p[P_E0];
        c->dathi = d->athi;
        memcpy(c->dp, d->p, sizeof c->dp);
    } else {
        c->drum = 0xFFu;
    }
    for (n = 0; n < LNP_NREF; n++) {
        const lnp_ref_t *r = &s->ref[n];
        lnp_plc_t *p = &c->plc[LNP_SND + n];
        uint32_t su = lnp_ru(r) + 1u;
        if (r->kind != LNP_REF_FAC && r->kind != LNP_REF_USR)
            continue;
        p->kind = LNP_SND_PART, p->level = LNP_LV_OWN, p->pan = LNP_PAN_OWN;
        if (r->kind == LNP_REF_USR)
            p->ulo = (uint8_t)su, p->uhi = (uint8_t)(su >> 8);
        else
            p->engine = r->a, p->preset = r->b;
    }
}
/* c -> d, 1.4.x's working record (lnp_song3_t, LNP_VER; 2.0 reads v4 with lnp_song5.h lnp_c4_w): the references, the mix, the PAT arpeggiators, the drums' values.
 * Names and a sound's other values are not there (the sound's own, lnp_pages.c lnp_snd_label, lnp_parts.c) */
static __attribute__((unused)) void lnp_c_unpack(lnp_song3_t *d, const lnp_csong_t *c)
{
    uint32_t n, j;
    memset(d, 0, sizeof *d);
    if (c->used != LNP_USED || c->ver != 4u)
        return;
    memcpy(d, c, __builtin_offsetof(lnp_csong_t, pref));
    memcpy(d->pref, c->pref, sizeof d->pref);
    for (n = 0; n < LNP_SND; n++) {
        const lnp_plc_t *p = &c->plc[n];
        lnp_snd_t *s = &d->snd[n];
        uint32_t k = p->kind & LNP_PL_KIND;
        if (k != LNP_SND_PART && k != LNP_SND_DRUM)
            continue;
        s->kind = (uint8_t)k;
        if (k == LNP_SND_DRUM && c->drum < LNP_SND) {
            memcpy(s->p, c->dp, sizeof c->dp);
            s->athi = c->dathi;
        }
        if (k == LNP_SND_DRUM) {
            s->p[P_E0] = (int8_t)p->preset;
        } else {
            s->engine = p->engine;
            if (p->ulo | p->uhi)
                lnp_su_set(s, (uint32_t)p->ulo | (uint32_t)p->uhi << 8);
            else
                s->preset = p->preset;
            if (c->arp[n][0] == LNP_AM_PAT)
                for (j = 0; j < LNP_NARP; j++)
                    s->p[P_AMODE + j] = c->arp[n][j];
        }
        if (p->level != LNP_LV_OWN)
            s->p[P_LEVEL] = (int8_t)(p->level & 127u);
        else if (k == LNP_SND_PART)
            s->p[P_LEVEL] = LNP_LV_DEF;
        if (p->pan != LNP_PAN_OWN)
            s->p[P_PAN] = p->pan;
        s->p[P_MUTE] = (int8_t)!!(p->kind & LNP_PL_MUTE);
    }
    for (n = 0; n < LNP_NREF; n++) {
        const lnp_plc_t *p = &c->plc[LNP_SND + n];
        lnp_ref_t *r = &d->ref[n];
        uint32_t su = (uint32_t)p->ulo | (uint32_t)p->uhi << 8;
        if ((p->kind & LNP_PL_KIND) != LNP_SND_PART)
            continue;
        if (su)
            r->kind = LNP_REF_USR, r->a = (uint8_t)(su - 1u), r->b = (uint8_t)((su - 1u) >> 8);
        else
            r->kind = LNP_REF_FAC, r->a = p->engine, r->b = p->preset;
    }
}
