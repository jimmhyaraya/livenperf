/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* User presets (editor protocol v2, cmds 16-21; the SAVE > USER page). LIVEnPERF 1.0 (Jim 2026-12-09): UP_SLOTS
 * (144 FM-1, 240 SMK-37) in UP_NBANK storage.c objects (OBJ_UB0.., where SLOOP's projects and its two banks were),
 * 24 records of 160 B each (no SLOOP pattern: never loaded), the bank's object nothing else; 0.9's USER 1-32 (SLOOP's
 * UPB1 banks, OBJ_UPRESET0/1, 16 x 192 B) brought over once at power-on (up_boot). LIVEnPERF 1.4 (Jim 2026-12-13):
 * 42 records of 90 B a bank (up_crec_t: 8-bit values, a kind), 252 FM-1 / 420 SMK-37, 1.0's banks converted once
 * at power-on (up_boot); the wide up_rec_t is what the code takes (up_get, up_put). Before: 32
 * slots in two storage.c objects (OBJ_UPRESET0/1, 0xDC000..0xDFFFF), 16
 * records each. sloop-lab: no RAM mirror; the banks are read where they are, in the flash's plain
 * XIP window (storage.c st_xip), as the samples and the FM6 bank already are; a write stages the
 * bank in the project buffer (project.c up_stage) and goes through st_save (6,160 B of RAM back).
 * The host test (UP_HOST) keeps the RAM banks. A record:
 * engine, name, the instrument parameters, a 16-step pattern.
 *
 * A bank whose magic, record size or slot count differ reads as empty; so
 * does a record with another UP_VER. A record keeps np = the P_COUNT it was
 * stored with; when that differs it is mapped by count: its last 8 values
 * are P_E0..P_E7, the first np - 8 are P_LEVEL.. in order, missing ones take
 * their defaults. So common parameters may only be added just before P_E0
 * (else bump UP_VER).
 *
 * With -DUP_HOST (host test) only the part above #ifndef UP_HOST is built;
 * it needs nothing but core.h. */
#ifndef UI_SMALL                 /* (2.7) compiled for size: not the audio path (gfx.c UI_SMALL); the host tests: nothing */
#define UI_SMALL
#endif
#define UP_PMAX 72u                              /* room for P_COUNT to grow */
#define UP_USED 0xA5u
#define UP_VER 3u                                /* (LIVEnPERF 1.4: 90 B, 42 a bank; 2, 1.0's 160 B, 24 a bank; 1, SLOOP's
                                                  * 192 B with a pattern) */
#define UP_BANK1_MAGIC 0x31425055u               /* "UPB1": SLOOP's bank (0.9 and before) */
#define UP_BANK3_MAGIC 0x33425055u               /* "UPB3": 1.4's */
#define UP_ATI 63u                               /* (1.4) the one stored value past 8 bits (P_AT): its high byte apart */
/* (LIVEnPERF 2.6) an engine's own values (P_X0..) of a sound: in the places of the values a USER sound never brings
 * (ui.c param_kept: the key, the scale, the pattern's, CHORD, the track's FILTER, STRUM, VLEAD, MUTE), told by the kind's
 * top bit. A record of an engine without them, or stored before 2.6, has none: they start at its engine's defaults */
#define UP_KIND_X 0x80u
#define UP_KIND_PK 0x40u                          /* (2.7) .. packed by the engine's list (lnp_xpack.h, engine_t.xpk) */
#define UP_KIND_FL (UP_KIND_X | UP_KIND_PK)
static const uint8_t UP_XAT[12] = {P_ROOT, P_SCALE, P_QUANT, P_SLEN, P_SDIV, P_SSWING, P_SGATE, P_CHORD, P_TFLT, P_STRUM,
                                    P_VLEAD, P_MUTE};
#define UP_KIND_KEEP 0xFFu                       /* up_put: the slot's kind as it is */
typedef struct {                                 /* LIVEnPERF 1.4: the record as the code takes it (up_get, up_parse), */
    uint8_t used, ver, engine, np;               /* 1.0's in the flash (ver 2): UP_USED, UP_VER, engine, P_COUNT when stored */
    char name[12];                               /* ASCII 32..126, 0-padded (no 0 when 12 long) */
    int16_t p[UP_PMAX];
} up_rec_t;
/* (LIVEnPERF 1.4, Jim 2026-12-13: more USER sounds) the stored record: every value but UP_ATI's fits 8 bits (the
 * parameters' ranges, tests/lnp_song_test.c), so 90 B, 42 a bank: 252 on the FM-1, 420 on the SMK-37 (1.0: 144, 240) */
typedef struct {
    uint8_t used, ver, engine, np;               /* UP_USED, UP_VER, engine, P_COUNT when stored (today's always) */
    char name[12];
    uint8_t kind;                                /* PRESETS' kind (ui.c BK_*) + 1, 0 none (UNKNOWN) */
    int8_t athi;                                 /* value UP_ATI's high byte (its low one in p[]) */
    int8_t p[UP_PMAX];
} up_crec_t;
typedef struct {
    uint32_t magic;                              /* UP_BANK3_MAGIC (1.0's bank, 3,840 B, had none) */
    up_crec_t r[UP_PER_BANK];
} up_bank_t;
typedef struct {                                 /* 1.0 .. 1.3's bank, read once (up_boot) */
    up_rec_t r[24];
} up_bank2_t;
typedef struct {                                 /* SLOOP's record and bank, read once (up_boot) */
    up_rec_t r;                                  /* (ver 1) */
    uint8_t note[16], flags[16];
} up_rec1_t;
typedef struct {
    uint32_t magic;
    uint16_t rsize, nslot;
    up_rec1_t r[16];
} up_bank1_t;
_Static_assert(sizeof(up_rec_t) == 160 && sizeof(up_crec_t) == 90 && sizeof(up_bank_t) == 3784 &&
               sizeof(up_bank_t) <= ST_PAYLOAD_MAX && sizeof(up_bank2_t) == 3840 && sizeof(up_bank1_t) == 3080,
               "user preset layout");
_Static_assert((UP_NBANK - 1u) * UP_PER_BANK == UP_SLOTS && UP_SLOTS < 0x7FFFu, "user presets: whole banks, 15 bits");
_Static_assert(P_COUNT <= UP_PMAX && P_COUNT < 128 && P_AT == UP_ATI && P_E0 > UP_ATI, "user preset record: P_COUNT");
#ifdef UP_HOST
static up_bank_t up_bank[UP_NBANK];
UI_SMALL static up_crec_t *up_crec(uint32_t k) { return &up_bank[(k / UP_PER_BANK) % UP_NBANK].r[k % UP_PER_BANK]; }
#else
static const up_bank_t *up_bank_xip[UP_NBANK];                 /* each bank's current copy in the window, 0 = none */
static const up_crec_t up_crec_none;                            /* an empty slot (up_used says no) */
UI_SMALL static const up_crec_t *up_crec(uint32_t k)            /* slot k as stored */
{
    const up_bank_t *bk = up_bank_xip[(k / UP_PER_BANK) % NELEM(up_bank_xip)];
    return bk ? &bk->r[k % UP_PER_BANK] : &up_crec_none;
}
static void *up_stage(void);                                    /* project.c: the project buffer (main loop) */
#endif

UI_SMALL static int up_valid(const up_rec_t *r, uint32_t ver)  /* an old record (1.0's 2, SLOOP's 1), whole */
{
    return r->used == UP_USED && r->ver == ver && r->engine < NENGINES && r->np >= 8u && r->np <= UP_PMAX &&
           r->name[0];
}
UI_SMALL static int up_cvalid(const up_crec_t *r)
{
    return r->used == UP_USED && r->ver == UP_VER && r->engine < NENGINES && r->np >= UP_ATI + 9u &&
           r->np <= UP_PMAX && r->name[0] && (r->kind & ~UP_KIND_FL) <= 8u && (r->kind & UP_KIND_FL) != UP_KIND_PK;   /* (packed is 2.6's mark too) */
}

UI_SMALL static int up_used(uint32_t k) { return k < UP_SLOTS && up_cvalid(up_crec(k)); }
#define up_used_at(k) up_cvalid(up_crec(k))       /* (2.7: the last bank's places too, lnp_czt.c) */

UI_SMALL static int up_bank_ok(const up_bank_t *bk, int len)   /* a bank of this layout, whole */
{
    return len == (int)sizeof *bk && bk->magic == UP_BANK3_MAGIC;
}
#ifdef UP_HOST
UI_SMALL static void up_bank_check(uint32_t b, int len)  /* after loading bank b (len bytes, -1 = none): wrong shape -> empty */
{
    up_bank_t *bk = &up_bank[b];
    if (!up_bank_ok(bk, len))
        memset(bk, 0, sizeof *bk);
}
#else
UI_SMALL static void up_bank_find(uint32_t b)            /* bank b's current copy in the XIP window, or none (after a save too) */
{
    const void *p = 0;
    uint32_t len = 0;
#if FELUCCA_FLASH
    p = flash_ok ? st_xip(OBJ_UB0 + b, &len) : 0;
#endif
    up_bank_xip[b % NELEM(up_bank_xip)] = p && up_bank_ok((const up_bank_t *)p, (int)len) ? (const up_bank_t *)p : 0;
}
#endif

/* stored value j of a record: a wide one's (w, its p[]), else the compact c's */
UI_SMALL static int32_t up_at(const int16_t *w, const up_crec_t *c, uint32_t j)
{
    return w ? w[j] : j == UP_ATI ? (int32_t)c->athi * 256 + (uint8_t)c->p[j] : c->p[j];
}
/* a record's np values in today's P_* order (mapped by count, see above); def = the defaults */
UI_SMALL static void up_map(uint32_t np, const int16_t *w, const up_crec_t *c, int16_t *out, const int16_t *def)
{
    uint32_t i, nc = np - 8u;
    for (i = 0; i < P_E0; i++)
        out[i] = (int16_t)(i < nc ? up_at(w, c, i) : def[i]);
    for (i = 0; i < 8u; i++)
        out[P_E0 + i] = (int16_t)up_at(w, c, nc + i);
}
#define up_params(r, out, def) up_map((r)->np, (r)->p, 0, out, def)
#define up_cparams(c, out, def) up_map((c)->np, 0, c, out, def)

/* (2.6) a stored record's engine as it is now: engine 7 with a combo registration is J-FISA's (eng_drawbar.c), which
 * up_pack stores so again: 2.5 plays it as it did */
#ifndef UP_HOST
UI_SMALL static uint32_t up_eng(const up_crec_t *c)
{
    return c->np >= 8u && c->np <= UP_PMAX && org_reg_live(c->engine, c->p[c->np - 8u]) ? ENGI_FISA : c->engine;
}
#endif
/* (1.4) the stored record: engine e, the name (12, 0-padded), today's values v (each in its range: 8 bits but UP_ATI's) */
#ifndef UP_HOST
static uint32_t up_xn(uint32_t e) { return !ENGINES[e]->xedit ? 0u : ENGINES[e]->xat ? NPX : 12u; }
static uint32_t up_xat(uint32_t e, uint32_t i) { return i < 12u ? UP_XAT[i] : ENGINES[e]->xat[i - 12u]; }
/* (2.7) the packed way (lnp_xpack.h): the 15 places, a value's bits there (get: v < 0; put: v its bits) */
static const uint8_t UP_PKAT[15] = {P_ROOT, P_SCALE, P_QUANT, P_SLEN, P_SDIV, P_SSWING, P_SGATE, P_CHORD, P_TFLT, P_STRUM,
                                    P_VLEAD, P_MUTE, P_LEVEL, P_PAN, P_FTYPE};
_Static_assert(sizeof UP_PKAT * 8u == LNP_XPK_BITS, "the packed values' places");
UI_SMALL static uint32_t up_pk_bits(int8_t *p, uint32_t at, uint32_t n, int32_t v)
{
    uint32_t r = 0, i;
    for (i = 0; i < n; i++, at++) {
        uint8_t *b = (uint8_t *)&p[UP_PKAT[at >> 3]], m = (uint8_t)(1u << (at & 7u));
        if (v >= 0)
            *b = (uint8_t)((uint32_t)v >> i & 1u ? *b | m : *b & ~m);
        r |= (uint32_t)(*b & m ? 1u : 0u) << i;
    }
    return r;
}
#endif
UI_SMALL static void up_pack(up_crec_t *c, uint32_t e, const char *name, const int16_t *v, uint32_t kind)
{
    uint32_t i;
    memset(c, 0, sizeof *c);
    kind &= ~UP_KIND_FL;
    c->used = UP_USED, c->ver = UP_VER, c->engine = (uint8_t)e, c->np = P_COUNT, c->kind = (uint8_t)(kind <= 8u ? kind : 0u);
    for (i = 0; i < 12u && name[i]; i++)
        c->name[i] = name[i];
    for (i = 0; i < P_COUNT; i++)
        c->p[i] = (int8_t)(v[i] < -128 ? -128 : v[i] > 127 ? 127 : v[i]);
    c->p[UP_ATI] = (int8_t)(uint8_t)v[UP_ATI];
    c->athi = (int8_t)((int32_t)v[UP_ATI] >> 8);
#ifndef UP_HOST
    c->p[P_PRIO] = (int8_t)(v[P_PRIO] - 4 * v[P_VINT]);   /* (up_vint) */
    if (LNP_FISA && e == ENGI_FISA)                  /* (2.6: as 2.5 kept it, up_eng) */
        c->engine = ENGI_DRAWBAR, c->p[P_E0] = (int8_t)(v[P_E0] + 16);
    if (e < NENGINES && ENGINES[e]->xedit) {         /* (2.6) */
        const int8_t *k = ENGINES[e]->xpk;
        if (k) {                                     /* (2.7) packed */
            uint32_t at = 0;
            for (i = 0; i < sizeof UP_PKAT; i++)
                c->p[UP_PKAT[i]] = 0;
            for (; k[0] >= 0; at += (uint32_t)k[1], k += 3) {
                int32_t x = v[P_X0 + k[0]] - k[2];
                if (LNP_XPK_ISOVER(k[2]))            /* (a value and what another adds past its 127: one number) */
                    x = clamp(v[P_X0 + k[0]], 0, 127), x += x == 127 ? clamp(v[P_X0 + k[2] + 128], 0, 127) : 0;
                up_pk_bits(c->p, at, (uint32_t)k[1], clamp(x, 0, (1 << k[1]) - 1));
            }
            c->kind |= UP_KIND_PK;
        } else
        for (i = 0; i < up_xn(e); i++)
            c->p[up_xat(e, i)] = (int8_t)clamp(v[P_X0 + i], -128, 127);
        c->kind |= UP_KIND_X;
    }
#endif
}

UI_SMALL static int up_name_ok(const uint8_t *s, uint32_t n)   /* 1..12 printable ASCII */
{
    uint32_t i;
    if (!n || n > 12u)
        return 0;
    for (i = 0; i < n; i++)
        if (s[i] < 32u || s[i] > 126u)
            return 0;
    return 1;
}

UI_SMALL static void up_name(uint32_t k, char *b)       /* upper case, 0-terminated: b holds 13 */
{
    const up_crec_t *r = up_crec(k);
    uint32_t i;
    for (i = 0; i < 12u && r->name[i]; i++)
        b[i] = r->name[i] >= 'a' && r->name[i] <= 'z' ? (char)(r->name[i] - 32) : r->name[i];
    b[i] = 0;
}

/* UP_PUT arguments: slot, engine, name, P_COUNT x v14, 16 x (note, flags) -> *r (values not yet
 * clamped); 0 ok, 1 bad arguments. *slot gets the slot byte when there is one. */
UI_SMALL static int up_parse(const uint8_t *a, uint32_t na, up_rec_t *r, uint32_t *slot)
{
    uint32_t i, n, k;
    if (na < 3u)
        return 1;
    *slot = a[0];
    for (n = 0; 2u + n < na && a[2 + n]; n++)
        ;
    k = 3u + n;                                  /* after the name's 0 */
    if (a[0] >= UP_SLOTS || a[1] >= NENGINES || 2u + n >= na || !up_name_ok(a + 2, n) ||
        na < k + 2u * P_COUNT + 32u)
        return 1;
    memset(r, 0, sizeof *r);
    r->used = UP_USED;
    r->ver = UP_VER;
    r->engine = a[1];
    r->np = P_COUNT;
    for (i = 0; i < n; i++)
        r->name[i] = (char)a[2 + i];
    for (i = 0; i < P_COUNT; i++, k += 2u)
        r->p[i] = (int16_t)((int32_t)((a[k] & 127u) | (a[k + 1] & 127u) << 7) - 8192);
    return 0;                                    /* (the 16 steps after them: not kept, LIVEnPERF 1.0) */
}

#ifndef UP_HOST
UI_SMALL static const param_desc_t *up_desc(uint32_t e, uint32_t i)
{
    if (i >= P_X0)                                   /* (2.6) */
        return eng_x(ENGINES[e], i - P_X0);
    return i >= P_E0 ? &ENGINES[e]->edit[i - P_E0] : &TP[i];
}

UI_SMALL static int up_arp_of(uint32_t k, int16_t *a)   /* (2.7.1) its arp, MODE … ORDER, as up_values: 1 = no preset */
{
    const up_crec_t *r;
    uint32_t i, nc;
    if (!up_used(k))
        return 1;
    r = up_crec(k);
    nc = r->np - 8u;
    for (i = 0; i < 8u; i++) {
        uint32_t id = P_AMODE + i;
        const param_desc_t *d = up_desc(r->engine, id);
        a[i] = (int16_t)clamp(id < nc ? up_at(0, r, id) : d->def, d->min, d->max);
    }
    return 0;
}

UI_SMALL static void up_clampv(uint32_t e, int16_t *v)        /* each value inside its range for engine e */
{
    uint32_t i;
    for (i = 0; i < P_NALL; i++)
        if (ENGINES[e] != &ENG_RETIRED || i < P_E0 || i >= P_E0 + 8u)   /* (2.7: a retired engine's own eight as they
                                                          * were stored: its place has no ranges, they all read 0, and
                                                          * the web editor makes the sound of them, a J-DX7 voice of an
                                                          * OPS4's) */
            v[i] = (int16_t)clamp(v[i], up_desc(e, i)->min, up_desc(e, i)->max);
}
UI_SMALL static void up_defs(uint32_t e, int16_t *def)
{
    uint32_t i;
    for (i = 0; i < P_NALL; i++)
        def[i] = up_desc(e, i)->def;
}
/* VINTAGE (P_VINT, 0..10) in PRIO's place, the format and its size as they were: PRIO (0..2) - 4 x VINTAGE. A sound stored
 * before has 0; a firmware before it reads any other as PRIO LAST, and the rest of the sound as it is */
UI_SMALL static int16_t up_vint(int32_t prio) { return (int16_t)(prio < 0 ? (3 - prio) / 4 : 0); }
/* (2.6) the engine's own values: the record's (x: its kind says so), or the defaults, a sound of before made the engine's */
UI_SMALL static void up_xvals(uint32_t e, const up_crec_t *c, const int16_t *x, int16_t *v, const int16_t *def)
{
    uint32_t i;
    v[P_VINT] = c ? up_vint(v[P_PRIO]) : x ? x[P_VINT - P_X0] : 0;
    if (c)
        v[P_PRIO] = (int16_t)(v[P_PRIO] + 4 * v[P_VINT]);
    if (c && (c->kind & UP_KIND_FL) == UP_KIND_FL) {               /* (2.7) packed: the listed ones from their bits, the rest and the
                                                      * places at their defaults; an engine without a list: all of them */
        const int8_t *k = ENGINES[e]->xpk;
        uint32_t at = 0;
        for (i = 0; i < NPX; i++)
            v[P_X0 + i] = def[P_X0 + i];
        for (; k && k[0] >= 0; at += (uint32_t)k[1], k += 3) {
            int32_t x = (int32_t)up_pk_bits((int8_t *)c->p, at, (uint32_t)k[1], -1);   /* (-1: read only) */
            if (LNP_XPK_ISOVER(k[2]))
                v[P_X0 + k[2] + 128] = (int16_t)(x > 127 ? x - 127 : 0), x = x > 127 ? 127 : x;
            else
                x += k[2];
            v[P_X0 + k[0]] = (int16_t)x;
        }
        for (i = 0; i < sizeof UP_PKAT; i++)
            v[UP_PKAT[i]] = def[UP_PKAT[i]];
    } else {
    for (i = 0; i < NPX; i++)
        v[P_X0 + i] = c && (c->kind & UP_KIND_X) && i < up_xn(e) ? c->p[up_xat(e, i)] : x ? x[i] : def[P_X0 + i];
    if (c && e == ENGI_PHASE && (c->kind & UP_KIND_X))   /* (its P_X4 .. 7 were not: their places held P_X12 .. 15) */
        for (i = 4; i < 8u; i++)
            v[P_X0 + i] = def[P_X0 + i];
    if (c && (c->kind & UP_KIND_X))
        for (i = 0; i < up_xn(e); i++)               /* (their places: nothing of the sound's) */
            v[up_xat(e, i)] = def[up_xat(e, i)];
    else if (!x && ENGINES[e]->from25)
        ENGINES[e]->from25(v);
    }
    if (ENGINES[e]->older)                           /* (2.7) */
        ENGINES[e]->older(v);
    if (e == ENGI_FM6)                               /* (its bank voice may be another since it was stored) */
        fm6_relink(v);
    if (e == ENGI_POLYMOD)                           /* (LIVEnPERF after 2.7: a J-PRO of before, the original's kind) */
        pro_sw_new(v);
}
UI_SMALL static uint32_t up_weng(const up_rec_t *r)   /* (2.6) up_eng, of a wide record */
{
    return r->np >= 8u && r->np <= UP_PMAX && org_reg_live(r->engine, r->p[r->np - 8u]) ? ENGI_FISA : r->engine;
}
UI_SMALL static void up_valuesx(const up_rec_t *r, const int16_t *x, int16_t *v)   /* mapped and clamped for its engine */
{
    int16_t def[P_NALL];
    uint32_t e = up_weng(r);
    up_defs(e, def);
    up_params(r, v, def);
    if (e != r->engine)
        v[P_E0] -= 16;
    up_xvals(e, 0, x, v, def);
    up_clampv(e, v);
}
#define up_values(r, v) up_valuesx(r, 0, v)
UI_SMALL static void up_cvalues(const up_crec_t *r, int16_t *v) /* (1.4) the same, of a stored record */
{
    int16_t def[P_NALL];
    uint32_t e = up_eng(r);
    up_defs(e, def);
    up_cparams(r, v, def);
    if (e != r->engine)
        v[P_E0] -= 16;
    up_xvals(e, r, 0, v, def);
    up_clampv(e, v);
}
UI_SMALL static void up_get(uint32_t k, up_rec_t *r)           /* (1.4) slot k in the wide record (used: up_used) */
{
    const up_crec_t *c = up_crec(k);
    uint32_t i;
    memset(r, 0, sizeof *r);
    r->used = c->used, r->ver = c->ver, r->engine = c->engine, r->np = c->np;
    memcpy(r->name, c->name, sizeof r->name);
    for (i = 0; i < c->np && i < UP_PMAX; i++)
        r->p[i] = (int16_t)up_at(0, c, i);
}
UI_SMALL static uint32_t up_kind(uint32_t k) { return up_used(k) ? up_crec(k)->kind & ~UP_KIND_FL : 0u; }   /* (1.4) 0: UNKNOWN */
UI_SMALL static uint32_t up_kind_of(uint32_t e, uint32_t pi)   /* (1.4) a factory sound's kind, as PRESETS lists it */
{
    uint32_t i;
    if (!bank_ready)
        bank_resolve();
    for (i = 0; i < NBANK; i++)
        if (BANK[i].e == e && bank_pi[i] == pi && BANK[i].kind < BK_INIT)
            return BANK[i].kind + 1u;
    return 0;
}
UI_SMALL static uint32_t up_kind_name(uint32_t e, const char *nm)   /* (1.4) a factory sound's name on engine e: its kind */
{
    const engine_t *en = ENGINES[e % NENGINES];
    uint32_t p, i;
    for (p = 0; p < en->npresets; p++) {
        for (i = 0; i < 12u && en->presets[p].name[i] && (nm[i] == en->presets[p].name[i] ||
                                                          nm[i] == en->presets[p].name[i] + 32); i++)
            ;
        if (!en->presets[p].name[i] && (i == 12u || !nm[i]))
            return up_kind_of(e, p);
    }
    return 0;
}
UI_SMALL static void up_enc(up_crec_t *c, const up_rec_t *r, const int16_t *x, uint32_t kind)   /* a wide record, stored as today's */
{
    int16_t v[P_NALL];
    char nm[13] = {0};
    up_valuesx(r, x, v);
    memcpy(nm, r->name, 12);
    up_pack(c, up_weng(r), nm, v, kind);
}

/* (LIVEnPERF 1.4) slot s as 1.0 .. 1.3 kept it (24 a bank), or 0.9 (SLOOP's UPB1, slots 0..31, while 1.0's bank of
 * it was never written): 0 none */
UI_SMALL static const up_rec_t *up_old(uint32_t s)
{
    const up_rec_t *r = 0;
#if FELUCCA_FLASH
    uint32_t len = 0;
    const up_bank2_t *o = s < UP_NBANK2 * 24u ? (const up_bank2_t *)st_xip(OBJ_UB0 + s / 24u, &len) : 0;   /* (LIVEnPERF
                                                     * 1.4.1: 1.0 .. 1.3's banks only; past them songs were, 3,840 B) */
    if (o && len == sizeof *o)
        return up_valid(&o->r[s % 24u], 2u) ? &o->r[s % 24u] : 0;
    if (s < 32u) {
        const up_bank1_t *o1 = (const up_bank1_t *)st_xip(OBJ_UPRESET0 + s / 16u, &len);
        r = o1 && len == sizeof *o1 && o1->magic == UP_BANK1_MAGIC && o1->rsize == sizeof(up_rec1_t) &&
                    o1->nslot == 16u && up_valid(&o1->r[s % 16u].r, 1u) ? &o1->r[s % 16u].r : 0;
    }
#else
    (void)s;
#endif
    return r;
}

/* persist_boot: the banks, where they are in the flash. (LIVEnPERF 1.4) 1.0 .. 1.3's banks of 24 into 1.4's of 42,
 * once: slot k stays slot k (the songs, the favourites, the tracks name them so). Bank b in turn, from b = 0, while it
 * is not 1.4's: it reads the old banks k / 24 of its slots, b's own and later ones only (42 b / 24 >= b), so a cut
 * leaves it old, as the ones after it: the next power-on goes on. Its kind: a factory sound's name, its kind */
UI_SMALL static int czt_get(uint32_t n, cz_tone_t *q);
UI_SMALL static void up_boot(void)
{
    uint32_t b, k, n;
    for (b = 0; b < UP_NBANK; b++)
        up_bank_find(b);
    cz_store = czt_get;
    for (k = 0; k < UP_PER_BANK; k++)                    /* (2.7: sounds of a version before in the last bank: kept, not listed) */
        if (up_used_at(UP_SLOTS + k))
            cz_say = BOARD_SMK37 ? "USER 673-714 NOT LISTED" : "USER 505-546 NOT LISTED";
#if FELUCCA_FLASH
    if (!flash_ok)
        return;
    for (b = 0; b < UP_NBANK; b++) {
        up_bank_t *nb = (up_bank_t *)up_stage();
        if (up_bank_xip[b])
            continue;
        memset(nb, 0, sizeof *nb);
        nb->magic = UP_BANK3_MAGIC;
        for (k = n = 0; k < UP_PER_BANK; k++) {
            const up_rec_t *r = up_old(b * UP_PER_BANK + k);
            if (r) {
                char nm[13] = {0};
                memcpy(nm, r->name, 12);
                up_enc(&nb->r[k], r, 0, up_kind_name(up_weng(r), nm));
                n++;
            }
        }
        if (n && st_save(OBJ_UB0 + b, nb, sizeof *nb) == 0)
            up_bank_find(b);
    }
#endif
}

/* slot k = *c (0: erase), then the bank to flash: 0 ok, 2 flash error, 3 no flash (nothing kept: there is no RAM
 * mirror). The bank is staged in the project buffer: its current copy, or an empty one, with the record put */
static uint8_t up_hi;                                           /* (LIVEnPERF 1.4.1: banks UP_NBANK3.. taken from the songs,
                                                                 * lnp_song.c lnp_boot: written only once the songs moved) */
UI_SMALL static int up_putc(uint32_t k, const up_crec_t *c)
{
    uint32_t b = (k / UP_PER_BANK) % NELEM(up_bank_xip), i;
    up_bank_t *bk;
    int rc = 3;
    if (b >= UP_NBANK3 && !up_hi)
        return 2;
    bk = (up_bank_t *)up_stage();
    if (up_bank_xip[b]) {
        memcpy(bk, up_bank_xip[b], sizeof *bk);
    } else {
        memset(bk, 0, sizeof *bk);
        bk->magic = UP_BANK3_MAGIC;
    }
    if (c)
        bk->r[k % UP_PER_BANK] = *c;
    else
        memset(&bk->r[k % UP_PER_BANK], 0, sizeof(up_crec_t));
    if (!c)
        for (i = 0; i < NTRK; i++)
            if (trk[i].user == k + 1u)
                trk[i].user = 0;
    up_gen++;
#if FELUCCA_FLASH
    if (flash_ok)
        rc = st_save(OBJ_UB0 + b, bk, sizeof *bk) ? 2 : 0;
#endif
    up_bank_find(b);
    return rc;
}
#include "lnp_czt.c"             /* (LIVEnPERF 2.7) J-CZ1's envelopes edited, in the last bank */
static uint32_t up_tref;                         /* (2.7) .. the TREF the last record written got, 0: it needed none */
/* slot k = *r (0: erase), its kind (UP_KIND_KEEP: the slot's) */
UI_SMALL static int up_putx(uint32_t k, const up_rec_t *r, const int16_t *x, uint32_t kind)   /* x: P_X0.., 0: a record of before 2.6 */
{
    up_crec_t c;
    if (!r)
        return up_putc(k, 0);
    up_tref = 0;
    if (r->engine == ENGI_PHASE && x && x[CZ_HW - P_X0] == 2 && x[CZ_TREF - P_X0] == CZ_T_LIVE) {   /* (2.7) its envelopes first */
        int16_t y[NPX + 1u];
        int32_t n = is_drum(TSEL) ? 0 : czt_put(k, &cz_tb[(uint32_t)(TSEL - trk) % NPART][2]);
        if (n <= 0)
            return 4;
        memcpy(y, x, sizeof y);
        y[CZ_TREF - P_X0] = (int16_t)n, up_tref = (uint32_t)n;
        up_enc(&c, r, y, kind == UP_KIND_KEEP ? up_kind(k) : kind);
    } else
    up_enc(&c, r, x, kind == UP_KIND_KEEP ? up_kind(k) : kind);
    return up_putc(k, &c);
}

UI_SMALL static int up_put(uint32_t k, const up_rec_t *r, uint32_t kind) { return up_putx(k, r, 0, kind); }
UI_SMALL static void up_slot_label(char *b, uint32_t k)  /* "U07", "U144" (LIVEnPERF 1.0): b holds 5 */
{
    b[0] = 'U';
    if (k + 1u < 100u) {
        b[1] = (char)('0' + (k + 1u) / 10u);
        b[2] = (char)('0' + (k + 1u) % 10u);
        b[3] = 0;
    } else {
        fmt_int(b + 1, (int32_t)k + 1);
    }
}

/* the selected part's sound -> slot k; name 0 or "": engine name + slot number ("ANALOG 07").
 * 1 = the drum track is selected (it has no sound to store) */
UI_SMALL static int up_store(uint32_t k, const char *name)
{
    up_rec_t r;
    uint32_t i;
    if (is_drum(TSEL))
        return 1;
    memset(&r, 0, sizeof r);
    r.used = UP_USED;
    r.ver = UP_VER;
    r.engine = TSEL->eng_req;
    r.np = P_COUNT;
    if (name && name[0]) {
        for (i = 0; i < 12u && name[i]; i++)
            r.name[i] = name[i];
    } else {
        char b[16], l[5];
        str_cpy(b, ENGINES[TSEL->eng_req]->name, 9);
        up_slot_label(l, k);
        str_cpy(b + str_len(b), " ", 2);
        str_cpy(b + str_len(b), l + 1, 4);
        for (i = 0; i < 12u && b[i]; i++)
            r.name[i] = b[i];
    }
    for (i = 0; i < P_COUNT; i++)
        r.p[i] = TSEL->p[i];
    i = (uint32_t)up_putx(k, &r, &TSEL->p[P_X0], user_of(TSEL) < UP_SLOTS ? up_kind(user_of(TSEL)) : up_kind_of(TSEL->eng_req, TSEL->preset));
    if (!i && up_tref)
        czt_live(TSEL, up_tref);
    return (int)i;
}                                                        /* (1.4: the kind of what it came from) */

/* slot k -> the selected part's sound: engine and every parameter except its mix (LEVEL,
 * PAN, MUTE: the TRACKS faders) and its pattern parameters (param_kept). LIVE: the pattern
 * stored in the record is not loaded: changing the sound never changes the sequence.
 * 0 ok, 1 empty (or the drum track is selected) */
UI_SMALL static int up_load_to(track_t *t, uint32_t k)       /* user preset k into track t (2.6: any track, MIDI PC) */
{
    const up_crec_t *r;
    int16_t v[P_NALL];
    uint32_t i;
    int keep_arp;
    if (!up_used(k) || is_drum(t))
        return 1;
    keep_arp = t->p[P_AMODE] && !arp_is_sounds(t);     /* (2.7.1: not the arp the old sound brought) */
    r = up_crec(k);
    up_cvalues(r, v);
    for (i = 0; i < P_COUNT; i++)                       /* (LEN etc. of a kept pattern changed too, and */
        if (param_kept(i) || (keep_arp && i >= P_AMODE && i <= P_AORDER) ||   /* a preset pattern then counted as */
            (i == P_AHOLD && !t->p[P_AMODE] && t->p[P_AHOLD]))   /* (2.7: KBD HOLD stays on) */
            v[i] = t->p[i];                             /* edited; 2.7: the arp that runs goes on, ui.c apply_preset_to) */
    if (!v[P_AMODE] && !t->p[P_AMODE])
        v[P_AHOLD] = t->p[P_AHOLD];                     /* (2.7) KBD HOLD (HOLD with the arp OFF) is the track's, not the
                                                         * preset's: as it was (a 2.6 preset's HOLD meant nothing there) */
    sound_change(t);                                    /* (2.6: what sounds fades out with the old sound, no click) */
    if (keep_arp)
        arp_keep_req |= (uint8_t)(1u << trk_index(t));  /* (2.7: its notes too) */
    panic_req |= (uint8_t)(1u << trk_index(t));
    fm1_irq_off();                                      /* the audio ISR must not see half a sound */
    t->eng_req = (uint8_t)up_eng(r);
    for (i = 0; i < P_NALL; i++)
        t->p[i] = v[i];
    t->preset = 0;
    fm1_irq_on();
    fm6_track_loaded(t);                                /* FM6: a user preset holds the PTCH and the macros */
    t->user = (uint16_t)(k + 1u);
    if (t == TSEL)
        sync_reload = 1;
    ui.force = 1;
    return 0;
}
UI_SMALL static int up_load(uint32_t k) { return up_load_to(TSEL, k); }   /* into the selected track */

UI_SMALL static uint32_t up_count(void)                 /* used slots */
{
    uint32_t k, n = 0;
    for (k = 0; k < UP_SLOTS; k++)
        n += (uint32_t)up_used(k);
    return n;
}

UI_SMALL static uint32_t up_nth(uint32_t n)             /* slot of the n-th used one (n < up_count()) */
{
    uint32_t k;
    for (k = 0; k < UP_SLOTS; k++)
        if (up_used(k) && !n--)
            return k;
    return 0;
}

UI_SMALL static uint32_t up_rank(uint32_t slot)         /* used slots before it */
{
    uint32_t k, n = 0;
    for (k = 0; k < slot && k < UP_SLOTS; k++)
        n += (uint32_t)up_used(k);
    return n;
}

/* SAVE > USER page actions, with the message in the top bar */
UI_SMALL static void up_ui(uint32_t op, uint32_t k)     /* 0 load, 1 erase, 2 save */
{
    char l[5];
    int rc;
    up_slot_label(l, k);
    if (op != 1u && is_drum(TSEL)) {
        ui_message("DRUMS: NO PRESET");                  /* (LIVEnPERF 2.1: PRESET, the unit's word) */
        return;
    }
    if (op < 2u && !up_used(k)) {
        ui_message("EMPTY SLOT");
        return;
    }
    if (op == 0u) {
        up_load(k);
        ui_say("LOADED ", l);
        return;
    }
    if (song.playing || transport_req) {               /* a flash erase stops the audio ~50 ms */
        ui_message("STOP BEFORE SAVE");
        return;
    }
    {
        char nm[16];
        rc = op == 1u ? up_put(k, 0, 0) : up_store(k, lnp_up_name(nm));   /* (LIVEnPERF, Jim N8: the sound's name; lnp_pages.c) */
    }
    if (rc == 3)
        ui_message("NO FLASH");                        /* (no RAM mirror to keep it in) */
    else if (rc)
        ui_message(op == 1u ? "ERASE ERROR" : "SAVE ERROR");
    else
        ui_say(op == 1u ? "ERASED " : "SAVED ", l);
    ui.force = 1;
}
#endif
