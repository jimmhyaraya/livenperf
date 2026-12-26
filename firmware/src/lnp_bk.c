/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF: the setlist and the songs through the editor's backup (editor.c BK_LIST / GET / PUT), for the web editor
 * (Jim 2026-12-05, D1 B; the contract: web/editor/PROTOCOL.txt). Object 40: the setlist object
 * (lnp_setobj_t: the set, every song's parts, the user grooves, the pedal), 41..47: the song banks 1..7 (1.4: 4 songs
 * each, lnp_song_t of 784 B; 41..49 of 3 songs of 1,280 B before: the editor converts). Read where they are stored; written whole, only while stopped, checked as a load would (what is
 * structural refused, the values clamped when loaded as always), then read again as at power-on: the song loaded
 * comes again from what was written. Ids away from SLOOP's 0..11 and 32..35, which grow upstream */
#define LNP_BK_SET 40u
#define LNP_BK_FAV 50u                                   /* the favourites (SLOOP keeps them in the settings' side record, */
#define LNP_BK_PATS 51u                                  /* (0.9) the pattern bank (lnp_song.c lnp_pbank_t, OBJ_PATS) */
#define LNP_BK_UB0 52u                                   /* (1.0) the user presets' banks, 52..: upreset.c up_bank_t (1.4:
                                                          * "UPB3", 42 x up_crec_t of 90 B; 1.0's, 3,840 B, the editor converts) */
#if BOARD_SMK37
#define LNP_BK_UBS , 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63, 64, 65, 66, 67, 68
#else
#define LNP_BK_UBS , 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63, 64
#endif
_Static_assert(LNP_BK_UB0 + UP_NBANK == (BOARD_SMK37 ? 69u : 65u), "the user presets' backup ids (1.4.1: 5 more)");
#define LNP_BK_NAMES 96u                                 /* (1.4.1) GLO > SETUP NAMES: lnp_names.h lnx_put's 4 bytes (an id no
                                                          * song bank ever had: Web Developer; 2.1: BANKS always) */
#define LNP_BK_VELO 97u                                  /* (2.0) GLO > VELO: lnp_vel.h vel_put2's record, every engine's curve
                                                          * and the drums' (VEL2_MK, n, CURVE MIN MAX x n, a sum: 3n + 3 B) */
#define LNP_BK_GLO 98u                                   /* (2.3, QA GLO-M2, Web Developer) GLO's settings that live in the
                                                          * working project (song.g): 'G', 1, n, 0, then n int16 LE: CLICK
                                                          * (G_CLOCK), TUNE, DUCK. 10 B. Its PUT takes only these */
#define LNP_BK_DTW 99u                                   /* (2.5, Product Owner) the banks' tunings, the settings' "DTW2" part,
                                                          * 484 B. Restored after the banks: a write of the settings frees
                                                          * the rows no stored bank names (order: 100, 51, 41.., 99, 40) */
#define LNP_BK_UKT 100u                                  /* (2.5) the user's kits, the "UKT1" part, 968 B; none: 0 B, listed
                                                          * too (the editor knows by it this unit takes them) */
#define LNP_BK_IDS 40, 41, 42, LNP_BK_FAV, LNP_BK_PATS LNP_BK_UBS, LNP_BK_NAMES, LNP_BK_VELO, LNP_BK_GLO, LNP_BK_DTW, LNP_BK_UKT   /* (which its backup leaves
                                                          * out: QA RB-1) */
#define LNP_PROTO 2u                                     /* INFO's LIVEnPERF bytes: this contract's version (2.0: 2, the songs v5:
                                                          * an older editor refuses the unit, never re-encodes a v5 bank), */
#define LNP_SETVER 3u                                    /* the song's (LNP_VER), the setlist object's (with ext[]) */
static void ed_b(uint32_t v);                            /* (editor.c, after this file) */

/* the editor writes the flash (a sector erase: the audio and MIDI stopped ~50 ms) only stopped and out of Show (Auditor
 * B0, B1: editor.c ed_flash_busy, the samples' upload) */
/* why the editor may not write the flash now: 6 SHOW (nothing saved there, Jim 2026-12-05), 3 playing, 0 free */
UI_SMALL static uint32_t lnp_flash_rc(void)            /* (2.0, QA VBF-SX-6: PLAY's wait, the count-in or WAIT 1, is */
{                                                        /* playing too: rc 3) */
    return lnp_show ? 6u : lnp_audio_busy() ? 3u : 0u;
}
UI_SMALL static uint32_t lnp_flash_busy(void) { return lnp_flash_rc() != 0u; }
UI_SMALL static int lnp_bk_txt(const char *s, uint32_t n)   /* ASCII 32..126, then only 0s */
{
    uint32_t i = 0;
    while (i < n && s[i] >= 32 && s[i] < 127)
        i++;
    for (; i < n; i++)
        if (s[i])
            return 0;
    return 1;
}
/* (1.4.1) a bank of songs as stored (lnp_song4.h): each empty or whole, its references in range. Values out of range
 * are clamped where they are used (lnp_sound_put). (2.0) A USER reference in any board's range: from a unit with more
 * USER slots (the SMK's 672 on an FM-1's 504), one past this unit's plays as a USER sound gone */
/* (2.0) a v5 record (lnp_song5.h): the Auditor's I2. A layer both ways, between two sounds; an arp slot on a sound on
 * MODE PAT, a place once; a factory engine unknown here: lnp_bk_gone_songs made it PHYS's INIT before */
UI_SMALL static int lnp_bk_ok5(const lnp_c5song_t *s)
{
    uint32_t i, j, seen = 0;
    if (s->used != LNP_USED || s->np != P_COUNT || !lnp_bk_txt(s->name, sizeof s->name))
        return 0;
    for (i = 0; i < LNP_SNDS; i++) {
        const lnp_pl5_t *p = &s->pl[i];
        uint32_t r = (uint32_t)p->rlo | (uint32_t)p->rhi << 8, kd = p->f & LNP_F5_KIND, m = p->layer;
        if ((p->f & ~(LNP_F5_KIND | LNP_F5_PAT | LNP_F5_MUTE)) || kd > 1u)
            return 0;
        if (!kd) {
            if (m)
                return 0;
            continue;
        }
        if ((r & LNP_R5_USER) ? !(r & 0x7FFFu) || (r & 0x7FFFu) > UP_SLOTS_ANY : ((r >> 8) & 0x7Fu) >= NENGINES)
            return 0;
        if ((p->level > 127u && p->level != LNP_LV_OWN) || (p->pan != LNP_PAN_OWN && (p->pan < -64 || p->pan > 63)) ||
            p->pat > LNP_NPAT)
            return 0;
        if (m && (m > LNP_SNDS || m == i + 1u || (s->pl[m - 1u].f & LNP_F5_KIND) != 1u || s->pl[m - 1u].layer != i + 1u))
            return 0;
    }
    for (j = 0; j < LNP_NARP5; j++) {
        uint32_t pn = s->arp[j][0];
        if (!pn)
            continue;
        if (pn > LNP_SNDS || ((seen >> pn) & 1u) || (s->pl[pn - 1u].f & LNP_F5_KIND) != 1u ||
            (int8_t)s->arp[j][1] != LNP_AM_PAT)
            return 0;
        seen |= 1u << pn;
    }
    return 1;
}
UI_SMALL static int lnp_bk_bank_ok(const lnp_csong_t *s, uint32_t n)
{
    uint32_t k, i;
    if (n != LNP_BANK_LEN)
        return 0;
    for (k = 0; k < LNP_PER_BANK; k++, s++) {
        if (!s->used)
            continue;                                    /* (an empty slot) */
        if (s->ver == LNP_VER5) {                        /* (2.0: v4 or v5, by record; the Auditor's I3) */
            if (!lnp_bk_ok5((const lnp_c5song_t *)s))
                return 0;
            continue;
        }
        if (s->used != LNP_USED || s->ver != LNP_VER || s->np != P_COUNT || !lnp_bk_txt(s->name, sizeof s->name) ||
            (s->drum != 0xFFu && (s->drum >= LNP_SND || (s->plc[s->drum].kind & LNP_PL_KIND) != LNP_SND_DRUM)))
            return 0;
        for (i = 0; i < LNP_SNDS; i++) {
            const lnp_plc_t *p = &s->plc[i];
            uint32_t kd = p->kind & LNP_PL_KIND, su = (uint32_t)p->ulo | (uint32_t)p->uhi << 8;
            if ((p->kind & ~(LNP_PL_KIND | LNP_PL_MUTE)) || kd > LNP_SND_DRUM || (kd == LNP_SND_DRUM && i >= LNP_SND) ||
                (kd == LNP_SND_PART && (p->engine >= NENGINES || su > UP_SLOTS_ANY)) || (i < LNP_SND && s->pref[i] > LNP_NPAT) ||
                (p->level > 127u && p->level != LNP_LV_OWN) || (p->pan != LNP_PAN_OWN && (p->pan < -64 || p->pan > 63)))
                return 0;
        }
    }
    return 1;
}
UI_SMALL static int lnp_bk_set_ok(const lnp_setobj_t *o, uint32_t n)
{
    uint32_t i, k, t;
    if ((n != sizeof *o && n != LNP_SETOBJ_V5 && n != LNP_SETOBJ_V4) || o->set.magic != LNP_SET_MAGIC || o->set.n > LNP_SETMAX || o->set.rsv[1] > 16u ||
        o->ped[LNP_PA0] != LNP_PED_OK || o->ext[0] != LNP_EXT_OK || o->ext[1] > 3u || o->ext[2] > 1u)
        return 0;
    for (i = 0; i < o->set.n; i++)
        if (o->set.slot[i] >= LNP_SONGS)
            return 0;
    for (k = 0; k < LNP_SONGS; k++)
        for (i = 0; i < LNP_SCN; i++) {
            const lnp_scn_t *c = &o->scn[k][i];
            if (c->used != LNP_SCN_USED)
                continue;                                /* (not in use: not read) */
            for (t = 0; t < 3u; t++)
                if (c->snd[t] >= LNP_SNDS && c->snd[t] != LNP_NONE)
                    return 0;
            if (!lnp_bk_txt(c->name, sizeof c->name) || (c->col & 0x70u) || (c->col & 15u) > 8u)
                return 0;
        }
    for (i = 0; i < LNP_UGR; i++)
        if (o->ugr[i].len >= 1u && o->ugr[i].len <= 16u && o->ugr[i].div >= NDIV_STEP)
            return 0;
    if (n >= LNP_SETOBJ_V5) {                            /* (0.5: the MIDI remote's map; 54: bit 0 MULTI, 1 PC, 2 (2.0) the
                                                          * SMK-37 as a controller, read on the SMK only: lnp_rmt.c; 3 (2.0.1)
                                                          * STOP >'s NOTE 64..127, refused here until 2.4; 4 (2.4) the
                                                          * controller's knobs absolute; 6 (2.5) the language) */
        if (o->rmt[0] != LNP_RMT_OK || o->rmt[1] > 17u || o->rmt[2] > 2u || o->rmt[53] > 17u || o->rmt[54] > 127u ||
            o->rmt[55] > 18u)
            return 0;
        for (i = 0; i < LNP_RC; i++)
            if (o->rmt[3u + LNP_RC + i] > 16u)
                return 0;
    }
    if (n == sizeof *o)                                  /* (0.6: the faders; any code, a SOUND PARAM's parameter one */
        for (i = 0; i < 8u; i++)                         /* a fader may drive) */
            if (LNP_FD_CODE(o->fad, i) >= LNP_FD_CPRM && !LNP_FD_POK(LNP_FD_ARG(o->fad, i)))
                return 0;
    return 1;
}

/* BK_LIST, before its snapshot: what waits to be saved (the setlist, SONG / NAME), so the editor reads what the unit
 * shows; stopped and out of Show only (in Show nothing is saved: what is stored is read) */
UI_SMALL static void lnp_on_bk_list(void)
{
    lnp_bk_rd = fm1_ms;                                  /* (the snapshot taken now: kept while the editor reads) */
    if (lnp_audio_busy() || lnp_show)                    /* (2.3, Auditor L1 of 2.2: COUNT IN, WAIT 1 too) */
        return;
    if (lnp_hdr_t0 && lnp_cur != LNP_NONE)
        lnp_put_hdr(lnp_cur);
    if (lnp_set_dirty || !lnp_setobj_xip || lnp_setobj_len != sizeof(lnp_setobj_t))
        lnp_set_save();                                  /* (an older or missing object: the editor gets the whole one) */
}
UI_SMALL static void lnp_on_bk_get(void) { lnp_bk_rd = fm1_ms; }   /* BK_GET: the editor still reads */
UI_SMALL static int lnp_on_bk_id(uint32_t id)
{
    return (id >= LNP_BK_SET && id <= LNP_BK_SET + LNP_BANKS) || id == LNP_BK_FAV || id == LNP_BK_PATS ||
           (id >= LNP_BK_UB0 && id < LNP_BK_UB0 + UP_NBANK) || id == LNP_BK_NAMES || id == LNP_BK_VELO || id == LNP_BK_GLO ||
           id == LNP_BK_DTW || id == LNP_BK_UKT;
}
static const uint8_t LNP_BK_GLO_G[3] = {G_CLOCK, G_TUNE, G_DUCK};   /* (98: CLICK, TUNE, DUCK, in this order) */
UI_SMALL static int lnp_bk_pats_ok(const lnp_pbank_t *b, uint32_t n)   /* (0.9) each pattern empty or well formed */
{
    uint32_t i, j, st;
    if (n != sizeof *b)
        return 0;
    for (i = 0; i < LNP_NPAT; i++) {
        const lnp_patrec_t *r = &b->p[i];
        if (!r->used)
            continue;
        if (r->used != LNP_PAT_USED || !r->len || r->len > ARP_PATN)
            return 0;
        for (j = 0, st = 0; j < r->len; j++) {
            if (r->ev[j] > 127u && !(r->ev[j] & 63u))
                return 0;
            st += pat_dur(r->ev[j]);
        }
        if (st > ARP_PSTEPS)
            return 0;
    }
    for (i = 0, st = 0; i < LNP_UGR; i++) {             /* the grooves: their headers, their rows in the pool */
        const lnp_lgrh_t *h = &b->gh[i];
        if (h->ok != LNP_LGR_OK) {
            if (h->ok && h->ok != LNP_LGR_CLR)
                return 0;
            continue;
        }
        if (!h->len || h->len > NSTEP || h->div >= NDIV_STEP || !h->nl || h->nl > DRUM_LANES || st + h->nl > LNP_LGR_ROWS)
            return 0;
        for (j = 0; j < h->nl; j++)
            if (b->pool[(st + j) * LNP_LGR_ROW] >= DRUM_LANES)
                return 0;
        st += h->nl;
    }
    return 1;
}
UI_SMALL static const uint8_t *lnp_on_bk_obj(uint32_t id, uint32_t *len)   /* 0: not ours */
{
    if (id == LNP_BK_FAV) {                              /* 50: 16 entries, 16 bits LE each (ui.c fav[]: FAV_NONE, a */
        *len = sizeof fav;                               /* factory sound's BANK index, FAV_USER | a user slot) */
        return (const uint8_t *)fav;
    }
    if (id == LNP_BK_NAMES) {                            /* (1.4.1) 96: NAMES, SONGS or BANKS (2.1: BANKS) */
        static uint8_t lnx[4];
        lnx_put(lnx);
        *len = sizeof lnx;
        return lnx;
    }
    if (id == LNP_BK_GLO) {                              /* (2.3) 98: GLO's settings in song.g */
        static uint8_t gb[4u + 2u * sizeof LNP_BK_GLO_G];
        uint32_t i;
        gb[0] = 'G', gb[1] = 1u, gb[2] = (uint8_t)sizeof LNP_BK_GLO_G, gb[3] = 0;
        for (i = 0; i < sizeof LNP_BK_GLO_G; i++) {
            uint16_t v = (uint16_t)song.g[LNP_BK_GLO_G[i]];
            if (LNP_BK_GLO_G[i] == G_CLOCK && v == 1u)   /* (2.3.1) CLICK's REC (SLOOP's; an older project, the scope 1
                                                          * SET): it sounds as OFF here, sent so (a PUT takes 0 or 2) */
                v = 0;
            gb[4u + 2u * i] = (uint8_t)v, gb[5u + 2u * i] = (uint8_t)(v >> 8);
        }
        *len = sizeof gb;
        return gb;
    }
    if (id == LNP_BK_DTW) {                              /* (2.5) 99 */
        *len = LNP_DTW_BLK;
        return lnp_dtw_put(lnp_set_tail);
    }
    if (id == LNP_BK_UKT) {                              /* (2.5) 100 */
        *len = lnp_ukt_any() ? LNP_UKT_BLK : 0u;
        return lnp_ukt_part();
    }
    if (id == LNP_BK_VELO) {                             /* (2.0) 97: VELO, this unit's engines and the drums */
        static uint8_t v[VEL2_LEN];
        vel_put2(v);
        *len = 3u * VEL_NE + 3u;
        return v;
    }
    if (id == LNP_BK_PATS) {                             /* (0.9) 51: the pattern bank (none: 0 bytes) */
        *len = lnp_pbank_xip ? (uint32_t)sizeof(lnp_pbank_t) : 0u;
        return lnp_pbank_xip ? (const uint8_t *)lnp_pbank_xip : (const uint8_t *)&lnp_song_none;
    }
    if (id >= LNP_BK_UB0 && id < LNP_BK_UB0 + UP_NBANK) {   /* (1.0) a user presets' bank (none: 0 bytes) */
        const up_bank_t *bk = up_bank_xip[id - LNP_BK_UB0];
        *len = bk ? (uint32_t)sizeof *bk : 0u;
        return bk ? (const uint8_t *)bk : (const uint8_t *)&lnp_song_none;
    }
    if (id == LNP_BK_SET) {
        *len = lnp_setobj_len;
        return lnp_setobj_xip ? (const uint8_t *)lnp_setobj_xip : (const uint8_t *)&lnp_song_none;
    }
    if (lnp_on_bk_id(id)) {
        const lnp_csong_t *bk = lnp_bank_xip[id - LNP_BK_SET - 1u];
        *len = bk ? LNP_BANK_LEN : 0u;
        return bk ? (const uint8_t *)bk : (const uint8_t *)&lnp_song_none;
    }
    return 0;
}
/* after a write: the song loaded again from what is stored (scene 1; none left: the set's first, else none) */
UI_SMALL static void lnp_bk_reload(void)
{
    uint32_t k = lnp_cur;
    lnp_pv_end(0);
    lnp_cue = LNP_NONE;
    lnp_cur = LNP_NONE;
    if (k < LNP_SONGS && lnp_used(k))
        lnp_load_now(k);
    else if (lnp_set.n)
        lnp_load_now(lnp_set.slot[0]);
    else {
        lnp_scn_default(lnp_scn);
        lnp_scene = 0;
    }
    lnp_gen++;
    ui.force = 1;
}
/* BK_PUT's commit of 40..49 (raw: the staging RAM, n bytes, its CRC checked): editor.c's rc (0 ok, 1 not ours, 2 not
 * valid, 3 playing, 4 flash, 6 SHOW) */
/* (2.0, coordinator 2026-12-16) a backup from a unit with an engine this build lacks (REZO, 26, while LNP_CUERPO is 0
 * here; any later one): its sounds become PHYS (a song's: PHYS's INIT, its level and pan kept; a USER sound: PHYS's
 * defaults, its name kept), said once stored. Before the checks: the rest of the bank goes in as it is */
static uint8_t lnp_bk_gone, lnp_bk_gone_e;
UI_SMALL static void lnp_bk_gone_eng(uint8_t *e)
{
    if (!ENG_LACK(*e))
        return;
    lnp_bk_gone_e = *e, *e = (uint8_t)ENGI_PHYS;
    lnp_bk_gone += lnp_bk_gone < 255u;
}
UI_SMALL static void lnp_bk_gone_songs(lnp_csong_t *s, uint32_t n)
{
    uint32_t k, i;
    for (k = 0; n == LNP_BANK_LEN && k < LNP_PER_BANK; k++, s++)
        for (i = 0; s->used == LNP_USED && i < LNP_SNDS; i++) {
            if (s->ver == LNP_VER5) {                    /* (2.0) a factory reference's engine: bits 8-14 */
                lnp_pl5_t *p = &((lnp_c5song_t *)s)->pl[i];
                uint8_t e = (uint8_t)(p->rhi & 0x7Fu);
                if ((p->f & LNP_F5_KIND) == 1u && !(p->rhi & 0x80u) && ENG_LACK(e)) {
                    lnp_bk_gone_eng(&e);
                    p->rhi = e, p->rlo = (uint8_t)eng_init_pi(ENGI_PHYS);
                }
                continue;
            }
            if ((s->plc[i].kind & LNP_PL_KIND) == LNP_SND_PART && ENG_LACK(s->plc[i].engine)) {
                lnp_bk_gone_eng(&s->plc[i].engine);
                s->plc[i].preset = (uint8_t)eng_init_pi(ENGI_PHYS);
            }
        }
}
UI_SMALL static void lnp_bk_gone_user(up_bank_t *ub, uint32_t n)
{
    uint32_t k;
    int16_t v[P_NALL];
    char nm[13];
    for (k = 0; n == sizeof *ub && k < UP_PER_BANK; k++) {
        up_crec_t *r = &ub->r[k];
        if (r->used != UP_USED || r->ver != UP_VER || !ENG_LACK(r->engine))
            continue;
        memcpy(nm, r->name, 12), nm[12] = 0;
        lnp_bk_gone_eng(&r->engine);
        up_defs(ENGI_PHYS, v);
        up_pack(r, ENGI_PHYS, nm, v, r->kind);
    }
}
UI_SMALL static void lnp_bk_gone_say(void)
{
    char b[24];
    if (!lnp_bk_gone)
        return;
    str_cpy(b, lnp_bk_gone_e == ENGI_CUERPO ? "REZO -> PHYS: " : "NEW ENGINE -> PHYS: ", sizeof b);
    fmt_int(b + str_len(b), (int32_t)lnp_bk_gone);
    ui_message(b);
    ui.msg_t = 150;
    lnp_bk_gone = 0;
}
UI_SMALL static uint32_t lnp_on_bk_commit(uint32_t id, const uint8_t *raw, uint32_t n)
{
    uint32_t set = id == LNP_BK_SET, sn, k0;
    if (!lnp_on_bk_id(id))
        return 1;
    if (lnp_flash_busy())
        return lnp_flash_rc();
    if (id == LNP_BK_FAV) {                              /* the favourites: kept with the settings (settings_save) */
        uint16_t f[FAV_N];
        if (n != sizeof f)
            return 2;
        memcpy(f, raw, sizeof f);
        for (sn = 0; sn < FAV_N; sn++)
            if (f[sn] != FAV_NONE && !(f[sn] & FAV_USER ? (f[sn] & 0x7FFFu) < UP_SLOTS_ANY : f[sn] < NBANK))
                return 2;
        memcpy(fav, f, sizeof f);
        fav_dirty = 1;
        fav_at = -1;
        settings_save();
        ui.force = 1;
        return fav_dirty ? 4u : 0u;                      /* (settings_save clears it once written) */
    }
    if (id == LNP_BK_NAMES) {                            /* (1.4.1) NAMES; 2.1: no option, an older backup's checked */
        if (n != 4u || raw[0] != LNX_MK || raw[1] > 1u)  /* and taken as it is (lnp_names.h: the words are BANKS') */
            return 2;
        lnx_take(raw);
        return 0;
    }
    if (id == LNP_BK_GLO) {                              /* (2.3) GLO's settings in song.g: each checked against its range
                                                          * (2.3.1: CLICK 0 OFF or 2 ON, what GLO offers), taken at once
                                                          * and (2.3.1, the Auditor) written with the working project
                                                          * before the answer: rc 0 once stored, 4 not written. A newer
                                                          * record's extra values: left out */
        uint32_t i, k;
        if (n < 4u || raw[0] != 'G' || raw[1] != 1u || n != 4u + 2u * raw[2] || raw[2] < sizeof LNP_BK_GLO_G)
            return 2;
        for (i = 0; i < sizeof LNP_BK_GLO_G; i++) {
            int32_t v = (int16_t)((uint16_t)raw[4u + 2u * i] | (uint16_t)raw[5u + 2u * i] << 8);
            k = LNP_BK_GLO_G[i];
            if (v < GP[k].min || v > GP[k].max || (k == G_CLOCK && v == 1))
                return 2;
        }
        for (i = 0; i < sizeof LNP_BK_GLO_G; i++)
            song.g[LNP_BK_GLO_G[i]] = (int16_t)((uint16_t)raw[4u + 2u * i] | (uint16_t)raw[5u + 2u * i] << 8);
        ui.force = 1;
#if FELUCCA_FLASH
        if (!flash_ok)
            return 4;
        proj_capture(&autosave_buf);                     /* (project.c autosave_tick's write, now) */
        if (autosave_buf.sum != autosave_hash) {
            if (lnp_st_save(OBJ_AUTOSAVE, &autosave_buf, sizeof autosave_buf)) {
                lnp_glo_sv = LNP_GLO_SIG();              /* (2.3.2, Auditor L3: tried again at the autosave's pace) */
                return 4;
            }
            autosave_hash = autosave_buf.sum;
            autosave_ms = fm1_ms;
        }
        lnp_glo_sv = LNP_GLO_SIG();
#endif
        return 0;
    }
#if FELUCCA_FLASH
    if (id == LNP_BK_DTW || id == LNP_BK_UKT) {          /* (2.5) the tunings, the user's kits: the whole table, its values
                                                          * mended, written with the settings; the bank loaded again */
        persist_t p;
        if (id == LNP_BK_DTW ? n != LNP_DTW_BLK || !lnp_dtw_take(raw) : n && (n != LNP_UKT_BLK || !lnp_ukt_ok(raw)))
            return 2;
        if (id == LNP_BK_DTW)
            lnp_dtw_sane(), lnp_dtw_row = 0;
        else
            (void)lnp_kit_drop(), lnp_ukt_take(n ? raw : 0);
        persist_fill(&p);
        k0 = !flash_ok || settings_write(&p);
        if (!k0)
            persist_saved = p;
        lnp_bk_reload();
        return k0 ? 4u : 0u;
    }
#endif
    if (id == LNP_BK_VELO) {                             /* (2.0) VELO: checked as at power-on (vel_take2: the marker, the
                                                          * sum, each CURVE < 5 and MIN / MAX 1..127), taken at once (the
                                                          * next note plays it), kept with the settings. Another unit's
                                                          * count of engines: as a record of an older firmware (its last
                                                          * curve the drums', an engine this one lacks left out) */
        if (n < 6u || n > VEL2_LEN || n != 3u * raw[1] + 3u || !vel_take2(raw))
            return 2;
        fav_dirty = 1;
        settings_save();
        ui.force = 1;
        return fav_dirty ? 4u : 0u;
    }
    if (id >= LNP_BK_UB0 && id < LNP_BK_UB0 + UP_NBANK) {   /* (1.0) a user presets' bank: each record empty or whole */
        const up_bank_t *ub = (const up_bank_t *)raw;
        const up_crec_t *r = ub->r;
        uint32_t k, b = id - LNP_BK_UB0, t;
        if (!up_bank_ok(ub, (int)n))
            return 2;
        lnp_bk_gone = 0;
        lnp_bk_gone_user((up_bank_t *)(uintptr_t)raw, n);
        if (b >= UP_NBANK3 && !up_hi)                    /* (1.4.1, Auditor M1: 1.4's songs still there, conv4 not done) */
            return 4;
        for (k = 0; k < UP_PER_BANK; k++, r++)
            if (r->used && !(b == UP_NBANK - 1u && r->used == CZT_USED) &&   /* (2.7: J-CZ1's envelopes) */
                (!up_cvalid(r) || !lnp_bk_txt(r->name, sizeof r->name)))
                return 2;
#if FELUCCA_FLASH
        if (!flash_ok || st_save(OBJ_UB0 + b, raw, n))
            return 4;
#endif
        up_bank_find(b);
        if (b == UP_NBANK - 1u)
            czt_fresh();
        for (t = 0; t < NTRK; t++)                       /* (a track's slot now empty: none) */
            if (trk[t].user && (trk[t].user - 1u) / UP_PER_BANK == b && !up_used(trk[t].user - 1u))
                trk[t].user = 0;
        if (lnp_cur != LNP_NONE && lnp_song(lnp_cur))    /* (1.1, W-5) the loaded song plays a sound of this bank: */
            for (k = 0; k <= LNP_PL_DRUM; k++) {         /* loaded again, the sound as it is now (the editor may send */
                uint32_t u = lnp_su(&lnp_song(lnp_cur)->snd[k]);   /* the song first, then the USER sound it plays) */
                if (u && u <= UP_SLOTS && (u - 1u) / UP_PER_BANK == b) {
                    lnp_bk_reload();
                    break;
                }
            }
        up_gen++;
        ui.force = 1;
        lnp_bk_gone_say();
        return 0;
    }
    if (id == LNP_BK_PATS) {                             /* (0.9) the pattern bank */
        if (!lnp_bk_pats_ok((const lnp_pbank_t *)raw, n))
            return 2;
#if FELUCCA_FLASH
        if (!flash_ok || lnp_st_save(OBJ_PATS, raw, n))
            return 4;
#endif
        lnp_pbank_find();
        lnp_bk_reload();
        return 0;
    }
    lnp_bk_gone = 0;
    if (!set)
        lnp_bk_gone_songs((lnp_csong_t *)(uintptr_t)raw, n);
    if (set ? !lnp_bk_set_ok((const lnp_setobj_t *)raw, n) : !lnp_bk_bank_ok((const lnp_csong_t *)raw, n))
        return 2;
    if (!set && !up_hi)                                  /* (1.4.1, Auditor M1: the songs not converted, a flash error) */
        return 4;
    lnp_hdr_t0 = 0, lnp_lay_k = 0, lnp_lay_cp = LNP_NONE, lnp_mix_k = 0;                       /* (SONG / NAME, a LAYER not saved yet: what was sent wins) */
    if (set && n == LNP_SETOBJ_V4)                       /* (an editor before 0.5: the unit's remote map kept) */
        lnp_rmt_put(((lnp_setobj_t *)(uintptr_t)raw)->rmt);
    if (set && n < sizeof(lnp_setobj_t)) {               /* (before 0.6: the unit's faders kept) */
        memcpy(((lnp_setobj_t *)(uintptr_t)raw)->fad, lnp_fad, sizeof lnp_fad);
        n = sizeof(lnp_setobj_t);
    }
#if FELUCCA_FLASH
    if (!flash_ok || lnp_st_save(set ? OBJ_SETLIST : OBJ_SONG0 + id - LNP_BK_SET - 1u, raw, n))
        return 4;
#endif
    if (set) {
        lnp_set_dirty = 0;                               /* (the parts not saved yet: the same) */
        lnp_set_read();
    } else {
        uint32_t i, j;
        for (i = j = 0; i < lnp_scn_pn; i++)             /* (2.3, Auditor L4 of 2.2: what was sent wins: the scenes of */
            if ((lnp_scn_pk[i] / LNP_PER_BANK) % LNP_BANKS != id - LNP_BK_SET - 1u) {   /* its songs left while */
                if (i != j)                              /* playing wait no more; the set's save after STOP would */
                    memcpy(lnp_scn_pd[j], lnp_scn_pd[i], sizeof lnp_scn_pd[0]);   /* put them on the songs sent) */
                lnp_scn_pk[j++] = lnp_scn_pk[i];
            }
        lnp_scn_pn = (uint8_t)j;
        lnp_bank_find(id - LNP_BK_SET - 1u);
        sn = lnp_set.n;
        lnp_set_clean();                                 /* (a song gone leaves the set) */
        if (lnp_set.n != sn)
            lnp_set_touch();
    }
    lnp_bk_reload();
    lnp_bk_gone_say();                                   /* (after the song's own message) */
    return 0;
}
/* INFO, after SLOOP's protocol byte: this is LIVEnPERF, the contract's version, the song's, the setlist object's */
#ifndef LNP_REL                                         /* (2.1) INFO's last byte, major * 10 + minor (7 bits); a release */
#include "lnp_ver.h"                                    /* build's from its --release X.Y (tools/build.py, risks R6); 2.2, */
#define LNP_REL LNP_DEV_REL                             /* Auditor L6 of 2.1: a development build's 100 + X * 10 + Y */
#endif
UI_SMALL static void lnp_on_ed_info(void)
{
    ed_b(LNP_PROTO);
    ed_b(lnp_bank_xip[0] && lnp_bank_xip[1] ? LNP_VER5 : LNP_VER3);   /* (1.4.1: 4 once both banks are 1.4.1's; 2.0:
                                                         * 5, the banks holding v4 and v5 records, by record) */
    ed_b(LNP_SETVER);
#if defined(LNP_BOARD_ID)                               /* (2.0-A) a port's own: 2 the VIBE (targets/vibe) */
    ed_b(LNP_BOARD_ID);
#elif defined(BOARD_SMK37) && BOARD_SMK37                /* (0.6) the board: 0 the FM-1, 1 the SMK-37 Pro */
    ed_b(1);
#else
    ed_b(0);
#endif
    ed_b(LNP_REL);                                       /* (2.1, App Developer) LIVEnPERF's version, major * 10 + minor:
                                                         * the editor and the app tell a 2.1 unit by it (on every port;
                                                         * the USB identity is the FM-1's and SMK's only); 100 + it: a
                                                         * development build (lnp_ver.h) */
}
