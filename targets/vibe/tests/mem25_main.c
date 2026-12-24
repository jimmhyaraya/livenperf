/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF on VIBE: a whole memory filled by one version and told, as text, by it and by a later one (mem25.sh,
 * mem25.mjs): every USER place, the 27 banks, favourites, velocities. The firmware as shipped plus these exports. */
#include "../livenperf/livenperf.c"
#define MX(n) __attribute__((export_name(#n)))
static char m_o[600000];
static uint32_t m_n;
static void m_c(char c) { if (m_n < sizeof m_o) m_o[m_n++] = c; }
static void m_s(const char *s) { while (*s) m_c(*s++); }
static void m_i(int32_t v) { char b[16]; fmt_int(b, v); m_s(b); m_c(' '); }
static void m_h(const uint8_t *p, uint32_t n) { while (n--) m_c("0123456789abcdef"[*p >> 4]), m_c("0123456789abcdef"[*p & 15u]), p++; }
static uint32_t m_r = 1;
static uint32_t m_rnd(uint32_t n) { m_r = m_r * 1664525u + 1013904223u; return (m_r >> 8) % n; }
MX(m_ptr) uint32_t m_ptr(void) { return (uint32_t)(uintptr_t)m_o; }
/* USER: every factory sound of every engine, then again, some values moved in their range; what could not be stored */
MX(m_fill_user) uint32_t m_fill_user(void)
{
    uint32_t e, p, k = 0, i, bad = 0, pass;
    song.sel = 0;
    for (pass = 0; pass < 4u && k < UP_SLOTS; pass++)
        for (e = 0; e < NENGINES && k < UP_SLOTS; e++)
            for (p = 0; ENGINES[e] && p < ENGINES[e]->npresets && k < UP_SLOTS; p++, k++) {
                char nm[13];
                set_engine_of(&trk[0], e);
                apply_preset_to(&trk[0], p);
                for (i = 0; pass && i < 6u; i++) {
                    uint32_t id = i < 4u ? P_E0 + m_rnd(8) : i == 4u ? P_ATK + m_rnd(4) : P_LD_PIT + m_rnd(4);
                    const param_desc_t *d = id >= P_E0 ? &ENGINES[e]->edit[id - P_E0] : &TP[id];
                    trk[0].p[id] = (int16_t)(d->min + (int32_t)m_rnd((uint32_t)(d->max - d->min) + 1u));
                }
                str_cpy(nm, "M", 13), fmt_int(nm + 1, (int32_t)(k * 7u + 10000u));
                bad += up_store(k, nm) != 0;
            }
    return k << 16 | bad;
}
/* the 27 banks: 16 places each, factory sounds one after another and USER ones, levels, pans, layers, the drums */
MX(m_fill_banks) uint32_t m_fill_banks(void)
{
    static uint8_t raw[LNP_BANK_LEN];
    uint32_t b, k, i, bad = 0, u = 0, e = 0, p = 0;
    for (b = 0; b * LNP_PER_BANK < LNP_SONGS; b++) {
        lnp_c5song_t *s = (lnp_c5song_t *)raw;
        memset(raw, 0, sizeof raw);
        for (k = 0; k < LNP_PER_BANK && b * LNP_PER_BANK + k < LNP_SONGS; k++, s++) {
            s->used = LNP_USED, s->ver = LNP_VER5, s->np = P_COUNT, s->root = (uint8_t)m_rnd(12);
            s->bpm = (int16_t)(song.g[G_BPM] + (int32_t)k), s->swing = song.g[G_SWING];
            str_cpy(s->name, "BANK ", 12), fmt_int(s->name + 5, (int32_t)(b * LNP_PER_BANK + k + 1u));
            for (i = 0; i < LNP_SNDS; i++) {
                uint32_t r;
                while (!ENGINES[e] || p >= ENGINES[e]->npresets)
                    p = 0, e = (e + 1u) % NENGINES;
                if (i % 4u == 3u)
                    r = LNP_R5_USER | (u + 1u), u = (u + 5u) % UP_SLOTS;
                else
                    r = e << 8 | p, p++;
                s->pl[i].f = (uint8_t)(1u | (m_rnd(8) ? 0u : LNP_F5_MUTE));
                s->pl[i].rlo = (uint8_t)r, s->pl[i].rhi = (uint8_t)(r >> 8);
                s->pl[i].level = (uint8_t)(m_rnd(4) ? 40u + m_rnd(88) : LNP_LV_OWN), s->pl[i].pan = (int8_t)(m_rnd(100) - 50);
            }
            s->pl[1].layer = 4, s->pl[3].layer = 2;
            s->dkit = (uint8_t)(k % 8u);
            for (i = 0; i < LNP_NDR; i++)
                s->dp[i] = (int8_t)trk[TRK_DRUM].p[i];
        }
        bad += lnp_on_bk_commit(LNP_BK_SET + 1u + b, raw, LNP_BANK_LEN) != 0;
    }
    return bad;
}
/* the favourites (factory and USER) and a velocity curve an engine */
MX(m_fill_rest) uint32_t m_fill_rest(void)
{
    uint32_t i;
    for (i = 0; i < FAV_N; i++)
        fav[i] = (uint16_t)(i & 1u ? FAV_USER | m_rnd(UP_SLOTS) : m_rnd(NBANK));
    for (i = 0; i < VEL_NE; i++)
        vel_c[i] = (uint8_t)(i % 3u), vel_lo[i] = (uint8_t)(1u + i), vel_hi[i] = (uint8_t)(127u - i);
    fav_dirty = 1;
    settings_save();
    return fav_dirty;
}
MX(m_tell) uint32_t m_tell(void)
{
    uint32_t k, i, len;
    m_n = 0;
    for (k = 0; k < UP_SLOTS; k++) {
        int16_t v[256];
        up_rec_t r;
        if (!up_used(k)) {
            m_s("U "), m_i((int32_t)k), m_s("empty\n");
            continue;
        }
        up_get(k, &r);
        up_cvalues(up_crec(k), v);
        m_s("U "), m_i((int32_t)k), m_h((const uint8_t *)up_crec(k), sizeof(up_crec_t)), m_c(' '), m_i(r.engine);
        for (i = 0; i < 12u && r.name[i]; i++)
            m_c(r.name[i]);
        m_s(" | ");
        for (i = 0; i < P_COUNT; i++)
            m_i(v[i]);
        m_c('\n');
    }
    for (k = 0; k < LNP_SONGS; k++) {
        const lnp_csong_t *s = lnp_csong(k);
        m_s("B "), m_i((int32_t)k);
        if (s)
            m_h((const uint8_t *)s, sizeof *s);
        m_c('\n');
    }
    m_s("FAV ");
    for (i = 0; i < FAV_N; i++)
        m_i(fav[i]);
    m_s("\nVEL ");
    for (i = 0; i < NENGINES; i++)
        m_i((int32_t)i), m_i(vel_c[i]), m_i(vel_lo[i]), m_i(vel_hi[i]);
    m_s("\nVELD "), m_i(vel_c[NENGINES]), m_i(vel_lo[NENGINES]), m_i(vel_hi[NENGINES]);
    m_s("\nSET "), m_h(lnp_on_bk_obj(LNP_BK_SET, &len), 64);
    m_c('\n');
    return m_n;
}
/* the name a place's sound has: bank k, place n, loaded into track 0 as a player does; its name, engine, preset */
MX(m_place) uint32_t m_place(uint32_t k, uint32_t n)
{
    const lnp_c5song_t *s = (const lnp_c5song_t *)lnp_csong(k);
    uint32_t r = s ? (uint32_t)s->pl[n].rlo | (uint32_t)s->pl[n].rhi << 8 : 0, e = r >> 8, p = r & 255u;
    m_n = 0;
    if (r & LNP_R5_USER) {
        char b[14];
        up_name((r & 0x7FFFu) - 1u, b);
        m_s("USER "), m_s(up_used((r & 0x7FFFu) - 1u) ? b : "GONE");
        return m_n;
    }
    lnp_fac_live(&e, &p);
    m_i((int32_t)e), m_i((int32_t)p);
    if (e < NENGINES && ENGINES[e])
        m_s(ENGINES[e]->name), m_c('/'), m_s(p < ENGINES[e]->npresets ? ENGINES[e]->presets[p].name : "GONE");
    else
        m_s("GONE");
    return m_n;
}
MX(m_users) uint32_t m_users(void) { return UP_SLOTS; }
MX(m_load) uint32_t m_load(uint32_t k) { song.sel = 0; ui.force = 1; return (uint32_t)up_load_to(&trk[0], k); }
MX(m_store) uint32_t m_store(uint32_t k) { return (uint32_t)up_store(k, "STORED NOW"); }
MX(m_open_bank) uint32_t m_open_bank(uint32_t k) { lnp_go(k); return lnp_cur; }
/* (ctlr_engines.py) the 27 banks all of engine e's sounds, the first of the set loaded; what track 0 plays */
MX(m_engine) uint32_t m_engine(uint32_t e)
{
    static uint8_t raw[LNP_BANK_LEN];
    uint32_t i, k, b, rc = 0;
    for (b = 0; b * LNP_PER_BANK < LNP_SONGS; b++) {
        lnp_c5song_t *s = (lnp_c5song_t *)raw;
        memset(raw, 0, sizeof raw);
        for (k = 0; k < LNP_PER_BANK && b * LNP_PER_BANK + k < LNP_SONGS; k++, s++) {
            s->used = LNP_USED, s->ver = LNP_VER5, s->np = P_COUNT, s->bpm = song.g[G_BPM], s->swing = song.g[G_SWING];
            str_cpy(s->name, ENGINES[e]->name, 12);
            for (i = 0; i < LNP_SNDS && i < ENGINES[e]->npresets; i++)
                s->pl[i].f = 1, s->pl[i].rhi = (uint8_t)e, s->pl[i].rlo = (uint8_t)i, s->pl[i].level = 100;
            for (i = 0; i < LNP_NDR; i++)
                s->dp[i] = (int8_t)trk[TRK_DRUM].p[i];
        }
        rc |= lnp_on_bk_commit(LNP_BK_SET + 1u + b, raw, LNP_BANK_LEN);
    }
    lnp_go(lnp_set.n ? lnp_set.slot[0] : 0u);
    return rc << 8 | TSEL->eng_req;
}
MX(m_kept) uint32_t m_kept(uint32_t i) { return i < P_COUNT && param_kept(i); }   /* the bank's, not the sound's */
MX(m_save) uint32_t m_save(uint32_t lv) { trk[TRK_DRUM].p[P_LEVEL] = (int16_t)lv; lnp_save_bank(); return lnp_dirty(); }
MX(m_busy) uint32_t m_busy(void) { return lnp_flash_rc() | (uint32_t)flash_ok << 8; }
/* (panel27.mjs) track t's level */
MX(m_level) uint32_t m_level(uint32_t t) { return (uint32_t)trk[t % NTRK].p[P_LEVEL]; }
/* the row of the synth's panel on the screen, or -1 (panel27.mjs) */
#ifdef UP_KIND_FL                                        /* (2.7; a tree before it has no panels) */
MX(m_prow) int m_prow(void) { return vp_prow(cur_page()); }
#endif
/* (pro27.mjs) value i of the track heard; the values a USER record gives are m_uval's */
MX(m_val) int32_t m_val(uint32_t i) { return i < P_NALL ? TSEL->p[i] : 0; }
MX(m_nval) uint32_t m_nval(void) { return P_NALL; }
MX(m_uval) int32_t m_uval(uint32_t k, uint32_t i) { static int16_t v[256]; if (!i) up_cvalues(up_crec(k), v); return v[i]; }
/* (rename27.mjs) USER > NAME on sound k, its TYPE set too, SAVE; 0: written */
MX(m_rename) uint32_t m_rename(uint32_t k, uint32_t kind)
{
    lnp_urn_start(k), lnp_urn_nm[0] = 'X', lnp_urn_k = (uint8_t)kind, lnp_urn_save();
    return up_kind(k) != kind;
}
