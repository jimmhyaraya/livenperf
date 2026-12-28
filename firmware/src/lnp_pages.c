/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF: the pages. NAME, a song's sounds stored (SOUNDS STORE / CLEAR), the footers' names, and each LIVEnPERF
 * page's graph (lnp_graph), its four columns (lnp_columns), its SAVE action (lnp_acts) and its knobs (lnp_knob). Was
 * lnp_song.c (split 2026-12-05, no change). */

/* ------------------------------------------------------------- the name --- */
/* NAME: the loaded song's name edited in RAM (lnp_nm, 12 characters, spaces at the end dropped), saved by KNOB 4 */
static const char LNP_CHARS[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-.&'!?/#+";
#define LNP_NCHARS (sizeof LNP_CHARS - 1u)

UI_SMALL static void lnp_nm_sync(void)                   /* the buffer follows the loaded song */
{
    uint32_t i;
    if (lnp_nm_for == lnp_cur)
        return;
    lnp_nm_for = lnp_cur;
    lnp_nm_pos = 0;
    memset(lnp_nm, ' ', 12);
    lnp_nm[12] = 0;
    if (lnp_cur != LNP_NONE)                             /* (as stored: a song not named yet, all spaces) */
        for (i = 0; i < 12u && lnp_song(lnp_cur)->name[i] >= 32 && lnp_song(lnp_cur)->name[i] < 127; i++)
            lnp_nm[i] = lnp_song(lnp_cur)->name[i];
}
UI_SMALL static uint32_t lnp_char_at(char c)
{
    uint32_t i;
    for (i = 0; i < LNP_NCHARS; i++)
        if (LNP_CHARS[i] == c)
            return i;
    return 0;
}
/* the name under edit -> s (spaces at the end dropped; all spaces: not named, one space kept) */
UI_SMALL static void lnp_nm_to(lnp_song_t *s)
{
    uint32_t len = 12;
    while (len && lnp_nm[len - 1u] == ' ')
        len--;
    memset(s->name, 0, 12);
    if (!len)
        s->name[0] = ' ';
    memcpy(s->name, lnp_nm, len);
}
/* SONG and NAME save by themselves (Jim O1, O2): 1.5 s after the last change, stopped, as the parts do. Song k's
 * header (BPM, swing, key, scale, time signature) and name <- now; its sounds untouched. 0 ok */
UI_SMALL static void lnp_hdr_touch(void) { lnp_hdr_t0 = lnp_asoff ? 0u : fm1_ms | 1u; lnp_hdr_man = lnp_asoff; }   /* (2.4, AUTOSAVE OFF: NOT SAVED,
                                                          * SAVE held writes it with the bank) */
UI_SMALL static int lnp_put_hdr(uint32_t k)
{
    lnp_song_t *s;
    int rc, same = 0;
    lnp_hdr_t0 = 0;
    if (k == lnp_cur)
        lnp_hdr_man = 0;
    if (k >= LNP_SONGS || !lnp_used(k))
        return 1;
    if (k == lnp_cur && lnp_load_crc != LNP_CRC_LATER && !LNP_ED_STAGING()) {   /* (2.0, QA QW-V20-E10: a song loaded */
        lnp_cap_nohdr = 1;                               /* not as it stores (from 1.4.x, the editor's): but for its */
        same = lnp_cap_crc() == lnp_load_crc;            /* header as loaded, after this save nothing is unsaved) */
        lnp_cap_nohdr = 0;
    }
    s = lnp_wget(k);
    s->root = (uint8_t)trk[0].p[P_ROOT];
    s->scale = (uint8_t)trk[0].p[P_SCALE];
    s->sig = lnp_sig_now < LNP_NSIG ? lnp_sig_now : 0u;
    s->bpm = song.g[G_BPM];
    s->swing = song.g[G_SWING];
    if (lnp_nm_for == k)
        lnp_nm_to(s);
    rc = lnp_wput(k);
    if (!rc && same)
        lnp_load_crc = lnp_cap_crc();                    /* (the header saved: the rest as loaded) */
    return rc;
}

/* (1.1) user slot u -> a song's sound: its values, named as it, the slot kept as where it came from */
UI_SMALL static void lnp_snd_user(lnp_snd_t *d, uint32_t u)
{
    const up_crec_t *r = up_crec(u);
    int16_t v[P_NALL];
    char nm[16];
    uint32_t j;
    up_cvalues(r, v);
    up_name(u, nm);
    memset(d, 0, sizeof *d);
    d->kind = LNP_SND_PART, d->engine = (uint8_t)up_eng(r);
    lnp_su_set(d, u + 1u);
    for (j = 0; j < 8u && nm[j]; j++)
        d->name[j] = nm[j];
    v[P_MUTE] = 0;
    lnp_sp_put(d, v);
}
/* SOUNDS: the loaded song's sound n <- track t (STORE), or emptied (t = LNP_NONE, CLEAR); saved at once. 0 ok.
 * (1.1, Jim 2026-12-11: TO) song k's, k any song; u < UP_SLOTS: user slot u in place of the track (8..16 refer to it) */
UI_SMALL static int lnp_put_snd_to(uint32_t k, uint32_t n, uint32_t t, uint32_t u)
{
    lnp_song_t *s;
    lnp_pv_end(1);                                       /* (what the track had, not what is heard) */
    if (k >= LNP_SONGS || !lnp_used(k) || n >= LNP_SNDS || (u < UP_SLOTS ? !up_used(u) :
                                                            t < NTRK && is_drum(&trk[t])))
        return 1;                                        /* (2.0: the drums are no place) */
    if (u >= UP_SLOTS)
        lnp_pat_commit(t, k, n);                         /* (0.9: a long PAT into the bank first: the same buffer) */
    s = lnp_wget(k);
    if (u < UP_SLOTS)                                    /* (2.0: the 16 places alike) */
        lnp_snd_user(&s->snd[n], u);
    else if (t < NTRK)
        lnp_snd_from(&s->snd[n], t);
    else
        memset(&s->snd[n], 0, sizeof(lnp_snd_t));
    lnp_pat_from(s, n, u < UP_SLOTS ? LNP_NONE : t);     /* (a user sound: no PAT notes) */
    if (s->snd[n].kind != LNP_SND_PART && s->layer[n]) {   /* (an emptied place: its layer gone, both ways) */
        s->layer[(s->layer[n] - 1u) % LNP_SNDS] = 0;
        s->layer[n] = 0;
    }
    return lnp_wput(k);
}
UI_SMALL static int lnp_put_snd(uint32_t n, uint32_t t) { return lnp_put_snd_to(lnp_cur, n, t, UP_SLOTS); }
static uint8_t lnp_snd_sel, lnp_scn_sel;               /* SOUNDS: the sound under the cursor; SCENES: the scene */
static uint8_t lnp_lbl_n = 8;                            /* (2.0) the letters lnp_snd_label keeps (STAGE's list: 12) */
UI_SMALL static void lnp_snd_label(char *b, uint32_t k, uint32_t n)   /* song k's sound n: its name, "EMPTY" */
{
    const lnp_snd_t *d = &lnp_song(k)->snd[n % (LNP_PL_DRUM + 1u)];   /* (2.0: 16 alike, the drums' after) */
    uint32_t i;
    if (lnp_snd_kind(lnp_song(k), n % (LNP_PL_DRUM + 1u)) == LNP_SND_EMPTY) {   /* (an erased reference too) */
        char nm[13];
        if (d->kind == LNP_SND_PART) {                   /* (2.0, QA QW-V20-E19: its USER sound erased: EMPTY, as */
            str_cpy(b, "EMPTY", 9);                      /* STAGE says, though it plays INIT) */
            return;
        }
        for (i = 0; k == lnp_cur && i < NPART && lnp_tsnd[i] != n % (LNP_PL_DRUM + 1u); i++)
            ;
        str_cpy(b, "--", 9);
        if (k == lnp_cur && i < NPART) {                 /* (an empty sound a track has taken, QA D2: the track's) */
            trk_short_name(i, nm);
            lnp_fitn(nm, 8);
            str_cpy(b, nm, 9);
        }
        return;
    }
    {   /* (1.4.1: a song keeps no names) its USER sound's, its preset's; one gone: INIT (lnp_sound_put) */
        char nm[16];
        uint32_t e = d->engine, p = d->preset, su = lnp_su(d);
        if (d->kind == LNP_SND_DRUM)
            str_cpy(nm, "DRUM", sizeof nm);
        else if (su && su <= UP_SLOTS && up_used(su - 1u))
            up_name(su - 1u, nm);
        else if (!su && (lnp_fac_live(&e, &p), e < NENGINES && p < ENGINES[e]->npresets))
            str_cpy(nm, ENGINES[e]->presets[p].name, sizeof nm);
        else
            str_cpy(nm, "INIT", sizeof nm);
        lnp_fitn(nm, lnp_lbl_n);
        str_cpy(b, nm, lnp_lbl_n + 1u);
    }
}
UI_SMALL static void lnp_snd_label12(char *b, uint32_t s, uint32_t r)   /* (2.0.1, QA P201-01: PUT ON's list and */
{                                                                       /* its messages, 12 letters; b holds 13) */
    lnp_lbl_n = 12;
    lnp_snd_label(b, s, r);
    lnp_lbl_n = 8;
}
/* GLO's pages, what each is for, in the footer in place of the track's sound (Jim, UX Expert 2026-12-05): by the
 * page's place in GLO, 1..11 / 1..13 (the SMK; 2.0 a port with FADERS 1..12) (14 letters at most) */
static const char *const LNP_GLO_TI[] = {"CLICK + SYNC", "LIVE PLAY" /* (2.7, UX: NOTES is no timing; was LIVE TIMING) */, "KEY VELOCITY", "MIDI CHANNELS", "MIDI OPTIONS",
                                         "PLAYER CH", "PEDAL MAP", "REMOTE MAP",
#if LNP_FADERS
                                         "FADERS",                       /* (the SMK-37's; 2.0 a port's, lnp_pads.c) */
#endif
                                         "DEVICE SETUP", "LIGHTS + AUDIO",   /* (1.0: SETUP 2, no menu) */
                                         "USB RECORDING",                /* (2.7) */
#if BOARD_SMK37
                                         "BUTTON MAP",
#endif
                                         "INFO",
#if LNP_LNGP
                                         "LANGUAGE",                     /* (2.5) */
#endif
                                         };
/* QA 9: the footer names a song's sound as the song pages do ("RESO PLU"), not by its SLOOP preset; the drums too */
/* (1.0) track t plays song s's sound n as it was given (its engine and preset, or its user slot; edits kept), not
 * another one browsed onto it */
UI_SMALL static int lnp_snd_is(const track_t *t, const lnp_song_t *s, uint32_t n)
{
    uint32_t u = user_of(t), e, p;
    const lnp_snd_t *d = &s->snd[n % (LNP_PL_DRUM + 1u)];
    if (d->user)                                         /* (an erased slot: the preset's name) */
        return u == lnp_su(d) - 1u;
    e = d->engine, p = d->preset;
    lnp_fac_live(&e, &p);
    return u >= UP_SLOTS && t->eng_req == e && t->preset == p;
}
UI_SMALL static uint32_t lnp_pv_place(const track_t *t)
{
    return lnp_pv.on && t == &trk[lnp_pv.trk % NTRK] && lnp_pv.snd < LNP_SNDS ? lnp_pv.snd : LNP_NONE;
}
static int lnp_place_gone(uint32_t n);
UI_SMALL static int lnp_foot_name(uint32_t t, char *b)
{
    uint32_t n = t == TRK_DRUM ? lnp_drum_snd : t < NPART ? lnp_tsnd[t] : LNP_NONE;
    if (lnp_glo_page()) {                                /* GLO: the page's title, not a sound */
        uint32_t k = lnp_glo_idx(cur_page()->graph, &n, &n);   /* (2.3: by the table, PLAYER CH may be hidden) */
        str_cpy(b, k < NELEM(LNP_GLO_TI) ? LNP_GLO_TI[k] : "", 16);
        return 1;
    }
    if (lnp_kin()) {                                     /* (2.5: a user's kit) */
        str_cpy(b, "MY KIT ", 16);
        str_cpy(b + 7, DRUM_KIT_NAMES[drum_kit()], 9);
        return 1;
    }
    if (!ui.home && (on_drum_page() || cur_page()->graph == GR_LGRV)) {   /* (2.3, coordinator on QA's matrix: the four
                                                          * drum pages are the bank's drums, never a preset's name) */
        str_cpy(b, "BANK DRUMS", 16);
        return 1;
    }
    if (lnp_pv.on && lnp_pv.trk == t)                    /* (SOUNDS browsing: what is heard, Jim 2026-12-04) */
        n = lnp_snd_sel;
    if (lnp_cur == LNP_NONE || n > LNP_PL_DRUM)
        return 0;
    if (t < NPART && !lnp_snd_is(&trk[t], lnp_song(lnp_cur), n) && !(n < LNP_SNDS && lnp_place_gone(n)))
        return 0;                                        /* (1.0, Jim on the Pro: another sound on it, LIBRARY's or
                                                          * PRESETS': its own name, in the footer and into USER;
                                                          * 2.0, QA QW-V20-E19: a USER sound erased, "EMPTY" as its row) */
    lnp_lbl_n = 12;                                      /* (2.0.1, QA BF-F-03: the footer's 12 letters, not 8) */
    lnp_snd_label(b, lnp_cur, n);
    lnp_lbl_n = 8;
    if (n < LNP_SNDS) {                                  /* (the stored 8 letters of a factory sound: its whole name) */
        const lnp_snd_t *d = &lnp_song(lnp_cur)->snd[n];
        const engine_t *e = ENGINES[d->engine % NENGINES];
        uint32_t i = 0;
        if (!d->user && d->preset < e->npresets && str_len(b) == 8u)
            while (i < 8u && e->presets[d->preset].name[i] == b[i])
                i++;
        if (i == 8u)
            str_cpy(b, e->presets[d->preset].name, 16);
    }
    return 1;
}
/* USER SAVE (Jim N8): the sound's name, as the footer shows it (upreset.c up_ui; moved from there 2026-12-05) */
UI_SMALL static const char *lnp_up_name(char *nm)                 /* nm: 16 bytes, the caller's */
{
    const engine_t *e = ENGINES[TSEL->eng_req % NENGINES];
    nm[0] = 0;
    if (!LNP_SEQ_UI && !lnp_foot_name(song.sel, nm)) {
        if (user_of(TSEL) < UP_SLOTS)
            up_name(user_of(TSEL), nm);
        else if (e->npresets)
            str_cpy(nm, e->presets[TSEL->preset % e->npresets].name, 16);
    }
    return nm;
}
/* (1.4.1) a song's sound POLY or UNISON: its USER sound's or preset's VOICE, as they are now (the song keeps none) */
UI_SMALL static int lnp_snd_poly(const lnp_snd_t *d)
{
    uint32_t e = d->engine, p = d->preset, su = lnp_su(d), i;
    int32_t v;
    if (su && su <= UP_SLOTS && up_used(su - 1u)) {
        v = up_crec(su - 1u)->p[P_VOICE];
    } else {
        const preset_t *pr;
        if (su)
            p = eng_init_pi(e);
        else
            lnp_fac_live(&e, &p);
        if (e >= NENGINES || p >= ENGINES[e]->npresets)
            return 0;
        pr = &ENGINES[e]->presets[p];
        v = PRESET_VOICE(pr);
        for (i = 0; i + 1u < 8u; i += 2u)                /* (as apply_preset_to: its extras) */
            if (pr->x[i] - 1 == P_VOICE)
                v = pr->x[i + 1u];
    }
    return v == V_POLY || v == V_UNISON;
}
/* scene n's tracks 1..3 polyphonic sounds (POLY / UNISON): more than 2 share the 8 voices (the ensayo's warning) */
UI_SMALL static uint32_t lnp_scn_poly(uint32_t n)
{
    const lnp_song_t *s = lnp_song(lnp_cur);
    uint32_t t, c = 0;
    for (t = 0; t < 3u; t++) {
        uint32_t w = lnp_scn[n].snd[t];
        if (w < LNP_SNDS && s->snd[w].kind == LNP_SND_PART && lnp_snd_poly(&s->snd[w]))
            c++;
    }
    return c;
}

/* ------------------------------------------------------------ the pages --- */
#define LNP_SCNPG(g) ((g) >= GR_LSCN && (g) <= GR_LSCNN)  /* SCENES, SCENES 2, SCENES 3, SCN LINK, SCN NAME */
static uint8_t lnp_sn_pos;                               /* SCN NAME: the character under edit */
#if LNP_BL
/* (0.9.1, Jim 2026-12-09) the battery log, in the hardware tests' build only: once per model, to calibrate the battery's
 * percent and hours. GLO > INFO KNOB 2 right: the log's sector erased, a point every 2 min (the minutes since the start,
 * the battery's reading; bit 15: a USB host there, so charging), 4 bytes each, written with no erase (a page program,
 * IRQs off well under an audio block); left: stopped. Kept in flash through the power going off; INFO shows it after
 * (the minutes on the battery, 20 readings over them), until the next start. Not after a reboot: started again by hand */
#if BOARD_SMK37
#define LNP_BL_OFF 0xBA000u                              /* (1.0: FL_DATA's last spare, after the user presets' banks) */
#else
#define LNP_BL_OFF 0x9E000u                              /* (the host test's only: a user presets' bank's on the unit) */
#endif
#define LNP_BL_N 1024u                                   /* (34 h) */
static uint8_t lnp_bl_on;
static uint16_t lnp_bl_n;
static uint32_t lnp_bl_t0, lnp_bl_due;
UI_SMALL static void lnp_bl_set(int on)
{
    if (!flash_ok || ST_FOREIGN || (on != 0) == lnp_bl_on)
        return;
    if (on && st_erase(LNP_BL_OFF)) {
        ui_message("LOG: FLASH ERROR");
        return;
    }
    lnp_bl_n = 0, lnp_bl_t0 = lnp_bl_due = fm1_ms;
    lnp_bl_on = (uint8_t)(on != 0);
    ui_message(on ? "BATT LOG ON: USB OUT" : "BATT LOG OFF");
}
static void lnp_bl_poll(void)                            /* (lnp_poll, every frame) */
{
    uint16_t p[2];
    if (!lnp_bl_on || (int32_t)(fm1_ms - lnp_bl_due) < 0 || !song.batt_raw)
        return;
    lnp_bl_due += 120000u;
    p[0] = (uint16_t)((fm1_ms - lnp_bl_t0) / 60000u);
    p[1] = (uint16_t)((uint32_t)song.batt_raw | (usb.config && !usb.suspended ? 0x8000u : 0u));   /* (0.9.2: the cable
                                                          * out leaves config set; suspended says so) */
    if (lnp_bl_n >= LNP_BL_N || st_prog(LNP_BL_OFF + lnp_bl_n * 4u, p, 4u))
        lnp_bl_on = 0;
    else
        lnp_bl_n++;
}
UI_SMALL static uint32_t lnp_bl_at(uint32_t i, uint32_t *raw)   /* point i: its minute (0xFFFF: none), its reading */
{
    uint16_t p[2];
    if (i >= LNP_BL_N || st_read(LNP_BL_OFF + i * 4u, p, 4u))
        return 0xFFFFu;
    *raw = p[1];
    return p[0];
}
UI_SMALL static void lnp_bl_draw(void)                   /* INFO, under the name: the log on the battery */
{
    uint32_t i, n = 0, m, r, k, j = 0, t0 = 0, t1 = 0, y, c;
    char b[28];
    for (i = 0; i < LNP_BL_N && (m = lnp_bl_at(i, &r)) != 0xFFFFu; i++)   /* (0.9.2, Jim's Pro: every point, the USB's
                                                          * too: the cable out kept them marked; start it unplugged) */
        t1 = m, t0 = n++ ? t0 : m;
    if (!n) {
        cv_text(14, 40, &FONT_S, "NO BATTERY POINT", lnp_bl_on ? C_HI : C_GRAY);   /* (0.9.2: one text, FM-1 -test) */
        return;
    }
    fmt_int(b, (int32_t)(t1 - t0));
    str_cpy(b + str_len(b), " MIN ON BATTERY", 16);
    cv_text(14, 40, &FONT_S, b, lnp_bl_on ? C_HI : C_WHITE);
    c = n < 20u ? n : 20u;                               /* (20 readings at most, the first and the last among them) */
    for (i = 0, k = 0; i < LNP_BL_N && k < c && (m = lnp_bl_at(i, &r)) != 0xFFFFu; i++) {
        if (j++ != (c > 1u ? (n - 1u) * k / (c - 1u) : 0u))
            continue;
        r &= 0x7FFFu;
        y = 56u + (k / 5u) * 14u;
        fmt_int(b, (int32_t)r);
        cv_text(14 + (int32_t)(k % 5u) * 44, (int32_t)y, &FONT_S, b, C_GRAY);
        k++;
    }
}
#else
#define lnp_bl_on 0u
#define lnp_bl_n 0u
#endif
UI_SMALL static uint32_t lnp_sig(void)                  /* ui_draw.c graph_signature */
{
    return lnp_gen * 2654435761u ^ (uint32_t)lnp_pos * 7919u ^ (uint32_t)lnp_slot * 104729u ^ (uint32_t)lnp_cur * 31u ^
           (uint32_t)lnp_cue * 977u ^ (uint32_t)lnp_spos * 0x3F1u ^ (uint32_t)lnp_qpos * 0x2E9u ^ (uint32_t)song.g[G_BPM] * 13u ^ (uint32_t)trk[0].p[P_ROOT] * 65537u ^
           (uint32_t)trk[0].p[P_SCALE] * 257u ^ (uint32_t)lnp_sig_now * 3u ^ (uint32_t)lnp_nm_pos * 7u ^
           (uint32_t)lnp_snd_sel * 65537u ^ (uint32_t)lnp_scn_sel * 0x3001u ^ (uint32_t)lnp_scene * 0x101u ^
           (uint32_t)song.sel * 0x7F4A7C15u ^ (uint32_t)arp_pgen * 0x9E3779B1u ^ (uint32_t)arp_prec * 0x51u ^
           (uint32_t)TSEL->p[P_AMODE] * 0x1F1u ^ (uint32_t)lnp_grv_sel * 0x2F9u ^ lnp_dsig * 0x45Du ^ (uint32_t)lnp_gst * 0x1D3u ^ lnp_setobj_len * 3u ^
           (uint32_t)(uintptr_t)lnp_setobj_xip ^ (uint32_t)lnp_pact * 0x6F3u ^ (uint32_t)lnp_plearn * 0x7A1u ^
           (uint32_t)lnp_mute * 0x3Bu ^ lnp_rmt_sig() ^ (uint32_t)arp_pref[song.sel % NPART] * 0x2Du ^
           (!ui.home && cur_page()->graph == GR_LPAT && song.playing ? TSEL->arp_idx * 0x9Du + 1u : 0u) ^   /* (0.9) */
           (lnp_ld_mode + 4u * lnp_play_k) * 0x5E3u ^              /* (2.7: NOTES' three counts) */
           ((uint32_t)lnp_bl_n << 20 ^ (uint32_t)lnp_bl_on << 31) ^ LNP_BT_SIG * 0x3C5u ^
           ((uint32_t)vel_ed << 24 ^ (uint32_t)vel_curve << 16 ^ (uint32_t)vel_min << 8 ^ vel_max) * 0x2545F491u;   /* (1.1.2: VELO's curve drawn
                                                          * again when it changes, Jim on the Elite) */   /* (0.9.1: the battery log, -test only) */   /* (the pedal's and the remote's lists: what they show) */
}

UI_SMALL static void lnp_slot_label(char *b, uint32_t k)    /* "B07" (2.1, Jim: a bank's; was S07) */
{
    b[0] = 'B';
    b[1] = (char)('0' + (k + 1u) / 10u);
    b[2] = (char)('0' + (k + 1u) % 10u);
    b[3] = 0;
}

UI_SMALL static void lnp_row(int32_t y, const char *tag, const char *nm, int sel, uint16_t c, int cur, int cue)
{
    LNP_VIEW_ROW(tag, nm, sel, c, cur, cue);             /* (2.0-A: the list's rows for a port, lnp_view.h) */
    if (sel)                                         /* (identity: the selected row filled, black on amber) */
        lnp_rrect(0, y - 1, 240, 17, C_AMB);
    cv_text(14, y, &FONT_S, tag, sel ? C_BLACK : C_GRAY);
    cv_text(54, y, &FONT_S, nm, sel ? C_BLACK : c);
    if (cur)
        cv_text(206, y, &FONT_S, "<", sel ? C_BLACK : C_WHITE);
    if (cue)
        cv_text(196, y, &FONT_S, "NXT", sel ? C_BLACK : C_AMB);
}
/* (2.3, Jim: the marked row read at 1 m, as STAGE's list) the four lists, BANK PRESETS, BANKS, ALL PRESETS and BANK
 * ORDER (its picker too): 6 rows, the marked one LNP_LBIG px with its texts 20 px tall, the others 17 px as before.
 * lnp_lrow_y: row r's y (its 10 px text's top; the marked row's box from y - 1) when row m is the marked one */
#define LNP_LROWS 6
#define LNP_LBIG 26
#define LNP_LMID 5                                       /* (the marked row's 10 px texts: cv_text at y + 5, its middle) */
UI_SMALL static int32_t lnp_lrow_y(uint32_t r, uint32_t m) { return 4 + (int32_t)r * 17 + (r > m ? LNP_LBIG - 17 : 0); }
/* the marked row's box, its tag 20 px (2 wide, else 1) and its name 20 px tall: 2 wide where it fits before xr (what
 * the row shows at its right), else 1 wide, else 10 px (narrower first, then smaller: never cut, lnp_kfit) */
UI_SMALL static void lnp_lrow_big(int32_t y, const char *tag, const char *nm, int32_t xr)
{
    int32_t x = 14;
    uint32_t k;
    lnp_rrect(0, y - 1, 240, LNP_LBIG, C_AMB);
    if (tag[0]) {
        k = lnp_kfit(tag, 44, 2);
        x = lnp_textk(14, y + 2, tag, C_BLACK, k ? k : 1u, 2) + 8;
        x = x > 54 ? x : 54;
    }
    k = lnp_kfit(nm, xr - 6 - x, 2);
    x = lnp_textk(x, k ? y + 2 : y + LNP_LMID + 2, nm, C_BLACK, k ? k : 1u, k ? 2u : 1u);   /* (capitals y + 2..21) */
    if (x > xr - 2)
        LNP_CUT("row", nm, x, xr);                       /* (the host's check: over what the row shows at its right) */
}
UI_SMALL static void lnp_lrow(int32_t y, const char *tag, const char *nm, int sel, uint16_t c, int cur, int cue, int32_t xr)
{
    if (!sel) {
        lnp_row(y, tag, nm, 0, c, cur, cue);
        return;
    }
    LNP_VIEW_ROW(tag, nm, sel, c, cur, cue);             /* (2.0-A: as lnp_row) */
    lnp_lrow_big(y, tag, nm, cue ? 196 : cur ? 206 : xr);
    if (cur)
        cv_text(206, y + LNP_LMID, &FONT_S, "<", C_BLACK);
    if (cue)
        cv_text(196, y + LNP_LMID, &FONT_S, "NXT", C_BLACK);
}

/* the list over the columns: the setlist (GR_LSET) or the songs (GR_LLIB); SONG (GR_LSONG): the song loaded */
/* (2.3) a groove's name as GROOVE and the GRID say it: "BALAD", "BALAD  EDITED" (the steps changed, not stored) */
UI_SMALL static void lnp_grv_label(char *b, uint32_t g)
{
    lnp_groove_long(g, b, 9u);                         /* (2.4, UX: "U1 ROCK") */
    if (lnp_grv_edited())
        str_cpy(b + str_len(b), "  EDITED", 9);
}
/* (2.3, UX D2) OFF or KEYS: no grid, what to do instead (GROOVE and the GRID, 240 px, two lines) */
UI_SMALL static void lnp_grv_none(int32_t x, int32_t y, uint32_t ix)
{
    cv_text(x, y, &FONT_S, ix ? "KEYS: NO GROOVE PLAYS" : "DRUMS OFF", C_DIM);
    cv_text(x, y + 18, &FONT_S, lnp_bw("KNOB 1 ON GROOVE: PICK ONE"), C_DIM);
}
UI_SMALL static void lnp_graph_grv(void) /* 7.2: the bank's groove, a row a sound (0.9: up to 64 steps, 16 sounds); 2.3:
                                          * as the drum steps have it now, the one heard and edited (UX D1) */
{
    static const uint8_t V_OF[4] = {1, 2, 2, 3};          /* LV_NORM GHOST SOFT HARD -> NORM SOFT SOFT HARD */
    char nm[24];
    uint32_t cell[DRUM_LANES][4], ix = lnp_drum_ix(), g = ix >= 2u ? ix - 1u : 0u, div = (uint32_t)TDRUM->p[P_SDIV],
             len = trk_len(TDRUM), l, i, n = 0, y = 20, rh, w;
    if (!g) {
        cv_text(14, 2, &FONT_S, ix ? "KEYS" : "OFF", C_HI);
        lnp_grv_none(14, 30, ix);
        return;
    }
    lnp_grv_label(nm, g);
    cv_text(14, 2, &FONT_S, nm, g > LNP_NGROOVE ? C_AMB : C_HI);
    memset(cell, 0, sizeof cell);
    for (l = 0; l < DRUM_LANES; l++)
        for (i = 0; i < len && i < NSTEP; i++)
            if (dstep_has(&TDRUM->dstep[i], l))
                cell[l][i >> 4] |= (uint32_t)V_OF[dstep_lvl(&TDRUM->dstep[i], l) & 3u] << 2u * (i & 15u);
    for (l = 0; l < DRUM_LANES; l++)
        n += (cell[l][0] | cell[l][1] | cell[l][2] | cell[l][3]) != 0u;
    if (!n) {
        cv_text(14, 30, &FONT_S, "EMPTY: SEQ OPENS GRID,", C_DIM);
        cv_text(14, 48, &FONT_S, lnp_bw("EDIT IT, THEN HOLD SAVE"), C_DIM);   /* (2.3, UX D8) */
        return;
    }
    fmt_int(nm, (int32_t)len);
    str_cpy(nm + str_len(nm), " x ", 4);
    str_cpy(nm + str_len(nm), N_SDIV[div % NELEM(N_SDIV)], 5);
    if (!lnp_grv_edited())                               /* (the title long: the steps' size left out) */
        cv_text(236 - text_w(&FONT_S, nm), 2, &FONT_S, nm, C_DIM);
    rh = n > 6u ? 80u / n : 13u;                         /* (the rows' height: all the sounds in 80 px) */
    w = 192u / (len > 16u ? (len + 15u) / 16u * 16u : 16u);   /* (the steps across 192 px: 12, 6, 4 or 3) */
    for (l = 0; l < DRUM_LANES; l++) {
        if (!(cell[l][0] | cell[l][1] | cell[l][2] | cell[l][3]))
            continue;
        if (rh >= 9u)                                    /* (2.1, QA M21-19: the grid from x 48, was 46: SNARE's E */
            cv_text(4, (int32_t)y - 3, &FONT_S, LANE_SHORT[l], C_GRAY);   /* touched it; 64 steps end at 239) */
        for (i = 0; i < len; i++) {
            uint32_t v = LNP_CELL(cell, l, i);
            cv_rect(48 + (int32_t)(i * w), (int32_t)y, (int32_t)(w > 3u ? w - 2u : w - 1u), (int32_t)(rh > 9u ? 8u : rh - 1u),
                    v == 3u ? C_WHITE : v == 2u ? TE_COL[1] : v ? TE_COL[3] : (i % 16u) == 0u ? C_GRAY : (i % 4u) ? C_DIM : C_GRAY);
        }
        y += rh;
    }
    return;
}
/* the PAT the track plays: "P05" (a bank pattern; "P05*" edited, not saved yet), "NEW" (recorded, into the bank at the
 * song's save: 1.2.3) */
UI_SMALL static void lnp_pat_name(char *b, uint32_t ti)
{
    const lnp_patrec_t *r = arp_pref[ti] ? lnp_patrec(arp_pref[ti] - 1u) : 0;
    if (!r) {
        str_cpy(b, arp_plen[ti] ? "NEW" : "--", 6);
        return;
    }
    lnp_pat_label(b, arp_pref[ti] - 1u);
    if (r->len != arp_plen[ti] || memcmp(r->ev, arp_pat[ti], r->len))
        b[3] = '*', b[4] = 0;
}
/* 6.3 / 0.9 (Jim 2026-12-08): the selected track's PAT as a piano roll: the steps across (32 a screen, the bars'
 * lines), the notes up; a note a bar at its height, a TIE drawn on, a REST a gap. Above: the events used (of 64), the
 * steps (of 128) and the bars they fill. The screen of 32 holding the last step (REC) or the one playing */
#define LNP_PRW 32u                                      /* (steps a screen, 7 px each) */
UI_SMALL static void lnp_graph_pat(void)
{
    char b[24];
    uint32_t ti = song.sel, i, n, tot, at, lo = 127, hi = 0, w0, rh, y0 = 28, H = 58, play = 0xFFFFu;
    uint16_t col;
    if (is_drum(TSEL) || ti >= NPART) {
        cv_text(14, 40, &FONT_S, "PRESETS ONLY, NOT DRUMS", C_DIM);
        return;
    }
    col = C_AMB;                                         /* (2.0, QA QF-49: the sound's place, not T1-T3) */
    n = arp_plen[ti] <= ARP_PATN ? arp_plen[ti] : ARP_PATN;
    tot = arp_psteps(ti);
    if (lnp_tsnd[ti] < LNP_SNDS)
        fmt_int(b, (int32_t)lnp_tsnd[ti] + 1);
    else
        str_cpy(b, "--", sizeof b);
    cv_text(14, 2, &FONT_S, b, col);
    if (arp_prec)
        str_cpy(b, "REC", sizeof b);
    else
        lnp_pat_name(b, ti);
    cv_text(38, 2, &FONT_S, b, arp_prec ? RGB(255, 70, 70) : C_HI);
    fmt_int(b, (int32_t)n);
    str_cpy(b + str_len(b), "/64 EVENTS", 12);
    cv_text(236 - (int32_t)text_w(&FONT_S, b), 2, &FONT_S, b, n >= ARP_PATN ? RGB(255, 70, 70) : C_GRAY);
    fmt_int(b, (int32_t)tot);
    str_cpy(b + str_len(b), "/128 STEPS", 12);
    cv_text(14, 14, &FONT_S, b, tot >= ARP_PSTEPS ? RGB(255, 70, 70) : C_DIM);
    fmt_int(b, (int32_t)(tot / 16u));                    /* (bars of 4/4 in 1/16, one decimal) */
    i = str_len(b);
    b[i] = '.', b[i + 1u] = (char)('0' + tot % 16u * 10u / 16u), b[i + 2u] = 0;
    str_cpy(b + str_len(b), " BARS", 6);
    cv_text(236 - (int32_t)text_w(&FONT_S, b), 14, &FONT_S, b, C_DIM);
    for (i = 0; i < n; i++)
        if (arp_pat[ti][i] < 0x80u) {
            lo = arp_pat[ti][i] < lo ? arp_pat[ti][i] : lo;
            hi = arp_pat[ti][i] > hi ? arp_pat[ti][i] : hi;
        }
    if (lo > hi)
        lo = hi = 60u;
    rh = H / (hi - lo + 1u);
    rh = rh < 2u ? 2u : rh > 8u ? 8u : rh;
    if (song.playing && tot && TSEL->p[P_AMODE] == AM_PAT)
        play = TSEL->arp_idx % lnp_pch_tot(ti);          /* (2.0: in a pattern of its chain, no cursor here) */
    w0 = !arp_prec && play < tot ? play / LNP_PRW * LNP_PRW : tot ? (tot - 1u) / LNP_PRW * LNP_PRW : 0u;
    for (i = 0; i <= LNP_PRW; i++) {                     /* the beats, the bars */
        int32_t x = 14 + (int32_t)i * 7;
        if ((w0 + i) % 16u == 0u)
            cv_rect(x, y0 - 2, 1, (int32_t)H + 4, C_GRAY);
        else if ((w0 + i) % 4u == 0u)
            cv_rect(x, y0 + (int32_t)H + 1, 1, 2, C_DIM);
    }
    for (i = 0, at = 0; i < n; i++) {
        uint32_t e = arp_pat[ti][i], d = pat_dur(e), j, len = d, y, s0, s1;
        if (e < 0x80u) {
            for (j = i + 1u; j < n && (arp_pat[ti][j] & 0xC0u) == 0x80u; j++)
                len += pat_dur(arp_pat[ti][j]);          /* (the ties after it: one bar) */
            s0 = at > w0 ? at : w0;
            s1 = at + len < w0 + LNP_PRW ? at + len : w0 + LNP_PRW;
            y = y0 + (hi - e) * H / (hi - lo + 1u);
            if (s1 > s0)
                cv_rect(14 + (int32_t)(s0 - w0) * 7 + 1, (int32_t)y, (int32_t)(s1 - s0) * 7 - 1, (int32_t)rh - (rh > 2u),
                        i + 1u == n && arp_prec ? C_WHITE : col);
        }
        at += d;
    }
    if (tot > w0 && tot <= w0 + LNP_PRW)                 /* the pattern's end */
        cv_rect(14 + (int32_t)(tot - w0) * 7, y0 - 2, 2, (int32_t)H + 4, C_AMB);
    if (play >= w0 && play < w0 + LNP_PRW)               /* the step playing */
        cv_rect(14 + (int32_t)(play - w0) * 7 + 3, y0 - 2, 1, (int32_t)H + 4, C_WHITE);
    if (arp_prec)
        cv_text(14, 92, &FONT_S, lnp_bw("OCT- REST  OCT+ TIE"), C_DIM);
    else if (TSEL->p[P_AMODE] != AM_PAT)
        cv_text(14, 92, &FONT_S, lnp_bw("MODE PAT (KNOB 2) PLAYS THEM"), C_DIM);
    else if (!n)
        cv_text(14, 92, &FONT_S, lnp_bw("REC ON (KNOB 1), PLAY NOTES"), C_DIM);
}
/* (0.9, Jim 2026-12-08) PAT BANK: the bank's patterns, a row each: its events, its steps, the sounds that play it */
static uint8_t lnp_pbk_sel;
UI_SMALL static uint32_t lnp_pbk_used(uint32_t slot) { return lnp_pat_refs(slot, LNP_NONE, 0, NPART); }
UI_SMALL static void lnp_graph_pbk(void)
{
    int32_t row, first = clamp((int32_t)lnp_pbk_sel - 2, 0, (int32_t)LNP_NPAT - 6);
    uint32_t i, any = 0;
    for (i = 0; i < LNP_NPAT; i++)
        any |= lnp_patrec(i) != 0;
    if (!any) {
        cv_text(14, 20, &FONT_S, "NO PATTERNS YET", C_HI);
        cv_text(14, 40, &FONT_S, "ARP PAT: REC A PATTERN,", C_DIM);
        cv_text(14, 56, &FONT_S, "SAVE THE BANK: KEPT HERE", C_DIM);
        return;
    }
    for (row = 0; row < 6; row++) {
        uint32_t k = (uint32_t)(first + row), st = 0, j;
        const lnp_patrec_t *r = lnp_patrec(k);
        char tag[4], nm[24];
        lnp_pat_label(tag, k);
        if (r) {
            for (j = 0; j < r->len; j++)
                st += pat_dur(r->ev[j]);
            fmt_int(nm, (int32_t)r->len);
            str_cpy(nm + str_len(nm), " EV ", 5);
            fmt_int(nm + str_len(nm), (int32_t)st);
            str_cpy(nm + str_len(nm), " ST", 4);
            j = lnp_pbk_used(k);
            if (j) {
                str_cpy(nm + str_len(nm), " USED ", 7);
                fmt_int(nm + str_len(nm), (int32_t)j);
            }
        } else {
            str_cpy(nm, "--", sizeof nm);
        }
        lnp_row(4 + row * 17, tag, nm, k == lnp_pbk_sel, r ? (k == lnp_pbk_sel ? C_WHITE : C_HI) : C_DIM, 0, 0);
    }
}
UI_SMALL static void lnp_cols_pbk(void)
{
    char v[8], u[8];
    const lnp_patrec_t *r = lnp_patrec(lnp_pbk_sel);
    lnp_pat_label(v, lnp_pbk_sel);
    draw_column(0, "PAT", v, "", VAL(0u), -1, ICON_NONE);
    fmt_int(u, r ? (int32_t)r->len : 0);
    draw_column(1, "EVENTS", r ? u : "--", "", r ? VAL(1u) : C_DIM, -1, ICON_NONE);
    fmt_int(u, (int32_t)lnp_pbk_used(lnp_pbk_sel));
    draw_column(2, "USED", r ? u : "--", "", r ? VAL(2u) : C_DIM, -1, ICON_NONE);
    lnp_act_cols(3);
}
static int lnp_armed(uint32_t id, const char *what);
UI_SMALL static void lnp_knob_pbk(uint32_t slot, int32_t steps)
{
    uint32_t t, n;
    char b[24];
    if (slot == 0u) {
        lnp_pbk_sel = (uint8_t)clamp((int32_t)lnp_pbk_sel + steps, 0, (int32_t)LNP_NPAT - 1);
        ui.arm = 0;
    } else if (slot == 5u && steps > 0) {            /* DELETE (SAVE twice; its sounds: their own first 16) */
        if (!lnp_patrec(lnp_pbk_sel)) {
            ui_message("EMPTY SLOT");
            return;
        }
        if (lnp_audio_busy()) {                      /* (2.3: COUNT IN, WAIT 1 too) */
            ui_message("STOP TO SAVE");
            return;
        }
        n = lnp_pbk_used(lnp_pbk_sel);                   /* (2.0, QA NV-10: a question as the others, lnp_armed: any */
        if (!lnp_armed(0xD8u, n ? "DEL" : "DELETE"))     /* other control a no, the pattern named, "USED n" kept) */
            return;
        if (lnp_pat_put(lnp_pbk_sel, 0, 0, LNP_NPAT)) {
            ui_message("DELETE FAILED");
            return;
        }
        for (t = 0; t < NPART; t++)
            if (arp_pref[t] == lnp_pbk_sel + 1u)
                arp_pref[t] = 0, arp_plen[t] = 0;    /* (1.2.3: no pattern now, not stored again at the song's save) */
        lnp_pat_label(b, lnp_pbk_sel);
        str_cpy(b + 3, " DELETED", 9);
        ui_message(b);
    }
}
/* (Jim 2026-12-12, the SMK's PHASE page) a page without a graph shows its four values 2 x 2, as the columns above do:
 * once a knob turns, the middle shows that knob alone, large (its name, its value, its place in the range; a wave's
 * shape), until another one turns or the page changes. Before any, the 2 x 2 */
static uint8_t lnp_fk = 0xFFu, lnp_fk_pg = 0xFFu;
UI_SMALL static uint32_t lnp_focus_sig(void)
{
    if (ui.page != lnp_fk_pg || ui.home)
        lnp_fk = 0xFFu, lnp_fk_pg = ui.page;
    if (ui.hot_t && ui.hot_col < 4u && ui.big_l[ui.hot_col][0])
        lnp_fk = ui.hot_col;
    return lnp_fk < 4u ? (lnp_fk + 1u) * 2654435761u ^ (uint32_t)(lnp_big_r[lnp_fk] + 1) * 40503u : 0u;
}
/* a wave's name -> its shape (0: none drawn); y of the shape at phase p (0..255), -30..30 */
UI_SMALL static uint32_t lnp_wave_k(const char *v)
{
    static const char *const W[] = {"SIN", "SINE", "TRI", "RTRI", "SAW", "SAW2", "SAWS", "RSAW", "SQR", "SQ50",
                                    "PLS", "SQ25", "PLSS", "SQ12", "PWM", "NOIS", "DSIN", "S&H"};
    static const uint8_t K[] = {1, 1, 2, 2, 3, 3, 3, 4, 5, 5, 6, 6, 6, 7, 8, 9, 10, 11};
    uint32_t i;
    for (i = 0; i < NELEM(W); i++)
        if (str_eq(v, W[i]))
            return K[i];
    return 0;
}
UI_SMALL static int32_t lnp_wave_y(uint32_t k, uint32_t p)
{
    int32_t t = (int32_t)(p & 127u), q = (int32_t)p;
    uint32_t h = (p >> 5) * 2654435761u;
    switch (k) {
    case 1: return (p < 128u ? 1 : -1) * t * (128 - t) * 30 / 4096;
    case 2: return q < 128 ? -30 + q * 60 / 128 : 30 - (q - 128) * 60 / 128;
    case 3: return 30 - q * 60 / 255;
    case 4: return -30 + q * 60 / 255;
    case 5: return q < 128 ? 26 : -26;
    case 6: return q < 64 ? 26 : -26;
    case 7: return q < 32 ? 26 : -26;
    case 8: return q < 88 ? 26 : -26;
    case 9: return (int32_t)((p * 2654435761u) >> 26) - 30;
    case 10: t = (int32_t)((p * 2u) & 127u); return ((p * 2u) & 128u ? -1 : 1) * t * (128 - t) * 30 / 4096;
    case 11: return (int32_t)(h >> 26) - 30;
    }
    return 0;
}
/* (2.0, Jim 2026-12-17) FM6's algorithm drawn, as the web editor draws it: the carriers filled on the bottom row, each
 * modulator over what it modulates, a line to each, the feedback a bracket; the operators numbered (a 3x5 digit).
 * From je_dx7_core.c's FM6_ALG (bus in / out / add / feedback per operator, the sixth first): an operator reading a bus
 * modulates the operators that wrote it before. ALG = PAT: the patch's own (fm6_patch, the part's). */
static const uint16_t LNP_DIG35[6] = {0x749Au, 0x73E7u, 0x79E7u, 0x49EDu, 0x79CFu, 0x7BCFu};   /* 1..6, 3x5: bit row * 3 + column, top left first */
UI_SMALL static int lnp_alg_on(void)                     /* FM6's page 1 (ALG FB MLVL MRAT) on a synth sound */
{
    const page_t *pg = cur_page();
    return !LNP_SEQ_UI && !ui.home && !is_drum(TSEL) && TSEL->eng_req % NENGINES == ENGI_FM6 && pg->scope == SC_TRACK &&
           page_id(pg, 0) == P_E0 && (uint32_t)(TSEL - trk) < NPART;   /* (2.7: the panel's row with it, KNOB 1) */
}
UI_SMALL static uint32_t lnp_alg_now(uint32_t *pat)       /* the algorithm drawn, 0..31; *pat: ALG = PAT */
{
    int32_t e = TSEL->p[P_E0];
    *pat = !(e >= 1 && e <= 32);
    return *pat ? fm6_patch[TSEL - trk][FP_ALG] & 31u : (uint32_t)e - 1u;
}
UI_SMALL static int lnp_ops_on(void)                     /* (2.6) J-DX7's EDIT 3 (OP, ON/OFF): the six under them */
{
    return !LNP_SEQ_UI && !ui.home && !is_drum(TSEL) && TSEL->eng_req % NENGINES == ENGI_FM6 && cur_page()->scope == SC_TRACK &&
           (page_id(cur_page(), 2) == DX7_X_OP || cur_page()->id[0] == DX7_X_OP) &&   /* (2.7: the panel's row with it) */
           (lnp_panel_row(cur_page()) < 0 || ui.hot_col >= 2u);
}
#ifdef LNP_ALG_TEST
static uint8_t lnp_alg_t_cx[6], lnp_alg_t_dep[6], lnp_alg_t_tg[6];   /* (tests/lnp_alg_test.c: the last layout) */
static int32_t lnp_alg_t_px;
#endif
UI_SMALL static void lnp_alg_draw(uint32_t a, int32_t x0, int32_t y0, int32_t w, int32_t h, uint16_t col)
{
    const uint8_t *al = FM6_ALG[a & 31u];
    uint8_t tg[6], bus[3] = {0, 0, 0}, dep[6], par[6], cx[6], ord[6], st[6], k, j, nd = 0, nl = 0, no = 0, ns = 0, fb = 0;
    int32_t bw, bh, px, py, x = 999, r = -1, i, sc;
    for (k = 0; k < 6u; k++) {                           /* tg[k]: whom operator k modulates (bits, 0 the sixth) */
        uint32_t f = al[k], ib = (f >> 4) & 3u, ob = f & 3u;
        tg[k] = 0;
        if (ib)                                          /* (those that wrote the bus it reads modulate it) */
            for (j = 0; j < k; j++)
                if ((bus[ib] >> j) & 1u)
                    tg[j] |= (uint8_t)(1u << k);
        if (ob)
            bus[ob] = (uint8_t)((f & 4u ? bus[ob] : 0u) | 1u << k);
    }
    for (k = 6; k-- > 0;) {                              /* its row (0: a carrier) and its parent, the lowest it feeds */
        dep[k] = 0, par[k] = 0xFF;
        for (j = 5; j > k; j--)
            if ((tg[k] >> j) & 1u) {
                if (par[k] == 0xFF)
                    par[k] = j;
                if (dep[j] + 1u > dep[k])
                    dep[k] = (uint8_t)(dep[j] + 1u);
            }
        nd = dep[k] > nd ? dep[k] : nd;
    }
    for (k = 0; k < 6u; k++)                             /* the trees depth first, operator 1's on the left */
        if (par[k] == 0xFF)
            st[ns++] = k;                                /* (pushed 6 first: 1 comes out first) */
    while (ns) {
        k = st[--ns];
        ord[no++] = k;
        for (j = 0; j < 6u; j++)                         /* its children, the lowest number out first */
            if (par[j] == k)
                st[ns++] = j;
    }
    for (i = 0; i < no; i++) {                           /* a leaf: the next column (half steps: x2) */
        k = ord[i], cx[k] = 0xFF;
        for (j = 0; j < 6u && par[j] != k; j++)
            ;
        if (j == 6u)
            cx[k] = (uint8_t)(nl++ * 2u);
    }
    for (i = no; i-- > 0;) {                             /* a parent: over the middle of its children */
        uint32_t lo = 99, hi = 0;
        k = ord[i];
        for (j = 0; j < 6u; j++)
            if (par[j] == k)
                lo = cx[j] < lo ? cx[j] : lo, hi = cx[j] > hi ? cx[j] : hi;
        if (lo != 99)
            cx[k] = (uint8_t)((lo + hi) / 2u);
    }
    sc = h > 60 ? 2 : 1;                                 /* (the knob's large view: all twice the size) */
    px = w / nl > 26 * sc ? 26 * sc : w / nl;            /* a column's pitch, a row's; the boxes */
    py = (h - 3) / (nd + 1) > 14 * sc ? 14 * sc : (h - 3) / (nd + 1);
    bw = px - 5 < 15 * sc ? px - 5 : 15 * sc;
    bh = py - 3 < 11 * sc ? py - 3 : 11 * sc;
    x0 += (w - px * nl) / 2 + px / 2;
#define LNP_AX(k) (x0 + cx[k] * px / 2)
#define LNP_AY(k) (y0 + h - 3 - (dep[k] + 1) * py + 3)
    for (k = 0; k < 6u; k++)                             /* the lines first, under the boxes */
        for (j = 0; j < 6u; j++)
            if ((tg[k] >> j) & 1u)
                cv_line(LNP_AX(k), LNP_AY(k) + bh, LNP_AX(j), LNP_AY(j), col);
    for (k = 0; k < 6u; k++)                             /* the output: a line under the carriers */
        if (!dep[k]) {
            i = LNP_AX(k);
            x = i < x ? i : x, r = i > r ? i : r;
            cv_rect(i, y0 + h - 3, 1, 3, col);
        }
    cv_rect(x, y0 + h - 1, r - x + 1, 1, col);
    for (k = 0; k < 6u; k++) {
        int32_t bx = LNP_AX(k) - bw / 2, by = LNP_AY(k), car = !dep[k];
        uint32_t d = LNP_DIG35[5u - k], b;
        uint16_t line = col, col = ((uint32_t)TSEL->p[DX7_OFF] >> (5u - k)) & 1u ? C_DIM : line;   /* (2.6: an operator off, grey) */
        if (lnp_ops_on() && TSEL->p[DX7_X_OP] == (int32_t)(6u - k))
            cv_rect(bx - 2, by - 2, bw + 4, bh + 4, C_WHITE), cv_rect(bx - 1, by - 1, bw + 2, bh + 2, C_BLACK);   /* (KNOB 1's) */
        cv_rect(bx, by, bw, bh, col);
        if (!car)
            cv_rect(bx + 1, by + 1, bw - 2, bh - 2, C_BLACK);
        for (b = 0; b < 15u; b++)                        /* its number (the table's last is operator 1) */
            if ((d >> b) & 1u)
                cv_rect(bx + bw / 2 - (3 * sc) / 2 + (int32_t)(b % 3u) * sc, by + bh / 2 - (5 * sc) / 2 + (int32_t)(b / 3u) * sc,
                        sc, sc, car ? C_BLACK : col);
        if ((al[k] & 0x40u) && !fb++) {                  /* the feedback (FM6_FBIN): a bracket over its right side */
            cv_rect(bx + bw, by + bh / 2, 3, 1, col);
            cv_rect(bx + bw + 2, by - 2, 1, bh / 2 + 3, col);
            cv_rect(bx + bw / 2, by - 2, bw / 2 + 3, 1, col);
        }
    }
#undef LNP_AX
#undef LNP_AY
#ifdef LNP_ALG_TEST
    memcpy(lnp_alg_t_cx, cx, 6), memcpy(lnp_alg_t_dep, dep, 6), memcpy(lnp_alg_t_tg, tg, 6), lnp_alg_t_px = px;
#endif
}
/* the ALG cell of FM6's page 1: its name and the algorithm ("PAT 5": the patch's), the drawing under (graph_big) */
UI_SMALL static int lnp_alg_cell(uint32_t c, int32_t x0, int32_t y0)
{
    char b[12];
    uint32_t pat, a;
    if (c || !lnp_alg_on())
        return 0;
    a = lnp_alg_now(&pat);
    str_cpy(b, pat ? "PAT " : "", sizeof b);
    fmt_int(b + str_len(b), (int32_t)a + 1);
    cv_text(x0 + 112 - (int32_t)text_w(&FONT_S, b), y0 + 2, &FONT_S, b, ui.big_c[0] == C_DIM ? C_DIM : C_HI);
    lnp_alg_draw(a, x0, y0 + 15, 110, 46, TE_COL[0]);
    return 1;
}
UI_SMALL static void lnp_ops_draw(void)                  /* (2.6) J-DX7's EDIT 3: the six under OP and ON/OFF */
{
    uint32_t pat;
    if (lnp_ops_on())
        lnp_alg_draw(lnp_alg_now(&pat), 6, 68, 228, 48, TE_COL[0]);
}
UI_SMALL static int lnp_focus_draw(void)
{
    uint32_t c = lnp_fk, k, x;
    int32_t py = 0, y;
    uint16_t col, vc;
    if (LNP_SEQ_UI || c >= 4u || !ui.big_l[c][0])
        return 0;
    col = TE_COL[c & 3u];
    vc = ui.big_c[c] == C_DIM ? C_DIM : ui.big_c[c] == C_WHITE ? C_WHITE : C_HI;
    cv_text(8, 4, &FONT_S, ui.big_l[c], col);
    k = lnp_wave_k(ui.big_v[c]);
    if (!c && lnp_alg_on()) {                            /* (2.0, Jim) FM6's ALG turned: the algorithm drawn, large */
        uint32_t pat, a = lnp_alg_now(&pat);
        char b[12];
        str_cpy(b, pat ? "ALG " : "", sizeof b);
        fmt_int(b + str_len(b), (int32_t)a + 1);
        cv_text(8, 30, &FONT_L, pat ? "PAT" : b, vc);
        if (pat)
            cv_text(8, 70, &FONT_S, b, C_GRAY);
        lnp_alg_draw(a, 100, 10, 132, 84, col);
    } else if (lnp_ops_on()) {                           /* (2.6) OP, ON/OFF: the six beside it */
        uint32_t pat, a = lnp_alg_now(&pat);
        cv_text(8, 30, &FONT_L, ui.big_v[c], vc);
        lnp_alg_draw(a, 100, 10, 132, 84, col);
    } else if (k) {                                             /* a wave: its name, two cycles of it */
        cv_text(8, 30, &FONT_L, ui.big_v[c], vc);
        cv_rect(112, 52, 120, 1, C_LINE);
        for (x = 0; x < 120u; x++) {
            y = 52 - lnp_wave_y(k, (x * 512u / 120u) & 255u);
            if (x)
                cv_line(111 + (int32_t)x, py, 112 + (int32_t)x, y, col);
            py = y;
        }
    } else {
        lnp_big(24, ui.big_v[c], vc, 3, 2);
        if (ui.big_u[c][0])
            cv_text(120 - (int32_t)text_w(&FONT_S, ui.big_u[c]) / 2, 78, &FONT_S, ui.big_u[c], C_GRAY);
    }
    if (lnp_big_r[c] >= 0) {                             /* its place in the range */
        cv_rect(8, 100, 224, 8, C_LINE);
        cv_rect(8, 100, (int32_t)(224 * (lnp_big_r[c] > 1000 ? 1000 : lnp_big_r[c]) / 1000), 8, col);
    }
    return 1;
}
/* (1.2.2, Jim 2026-12-12) an FX page says whose its values are: the sound's (stored with it), the song's (its
 * track's TONE; the drums': the song's drum track), the unit's (one DELAY, one REVERB) */
UI_SMALL static const char *lnp_fx_whose(void)
{
    const page_t *pg = cur_page();
    return pg->scope == SC_GLOBAL ? "GLOBAL" : pg->id[0] == P_TFLT || is_drum(TSEL) ? "BANK" : "PRESET";
}
UI_SMALL static void lnp_fx_tag(void)
{
    const char *w = lnp_fx_whose();
    int32_t x = cur_page()->graph == GR_FX ? 178 - (int32_t)text_w(&FONT_S, w) / 2 : 236 - (int32_t)text_w(&FONT_S, w);
    cv_text(x, H_GRAPH - 14, &FONT_S, w, C_DIM);         /* (SENDS: between its 3rd and 4th bars) */
}
static int lnp_in_set(uint32_t k);                        /* (lnp_stage.c) */
/* (1.2.1) the picker's songs: the saved ones in slot order (*l), how many; and the cursor's row (0: NEW SONG) */
UI_SMALL static uint32_t lnp_pk_list(uint8_t *l, uint32_t *c)
{
    uint32_t k, n = 0;
    *c = 0;
    for (k = 0; k < LNP_SONGS; k++)
        if (lnp_used(k)) {
            if (k == lnp_addk)
                *c = n + 1u;
            l[n++] = (uint8_t)k;
        }
    return n;
}
UI_SMALL static void lnp_graph_pick(void)
{
    uint8_t l[LNP_SONGS];
    char tag[4], nm[13];
    uint32_t c, n = lnp_pk_list(l, &c), row;
    int32_t first = clamp((int32_t)c - 3, 0, n + 1u > LNP_LROWS ? (int32_t)n + 1 - LNP_LROWS : 0);
    for (row = 0; row < LNP_LROWS && (uint32_t)first + row <= n; row++) {
        uint32_t i = (uint32_t)first + row, k;
        int32_t y = lnp_lrow_y(row, c - (uint32_t)first), xi = 236 - (int32_t)text_w(&FONT_S, "IN LIST");
        if (!i) {
            lnp_lrow(y, "+", "NEW BANK", c == 0u, c == 0u ? C_WHITE : C_DIM, 0, 0, 236);
            continue;
        }
        k = l[i - 1u];
        lnp_slot_label(tag, k);
        lnp_name(k, nm);
        lng_nm = nm;
        lnp_lrow(y, tag, nm, i == c, i == c ? C_WHITE : C_HI, 0, 0, lnp_in_set(k) ? xi : 236);
        lng_nm = 0;
        if (lnp_in_set(k))
            cv_text(xi, i == c ? y + LNP_LMID : y, &FONT_S, "IN LIST", i == c ? C_BLACK : C_DIM);
    }
}
UI_SMALL static void lnp_graph_set(void)
{
    int32_t row;
    char tag[4], nm[13];
    int32_t first = clamp((int32_t)lnp_pos - 3, 0, lnp_set.n + 1 > LNP_LROWS ? (int32_t)lnp_set.n + 1 - LNP_LROWS : 0);
    uint32_t m = (uint32_t)((int32_t)lnp_pos - first);
    if (lnp_spk) {
        lnp_graph_pick();
        return;
    }
    for (row = 0; row < LNP_LROWS; row++) {
        uint32_t i = (uint32_t)(first + row);
        int32_t y = lnp_lrow_y((uint32_t)row, m);
        int sel = i == lnp_pos;
        if (i == lnp_set.n) {                            /* (1.2.1: one row, SAVE picks; obs. 3) */
            lnp_lrow(y, "+", "ADD BANK", sel, sel ? C_WHITE : C_DIM, 0, 0, 236);
            if (row < LNP_LROWS - 1)                     /* (2.1, Jim: what the list is, where a row is free) */
                cv_text(4, lnp_lrow_y(LNP_LROWS - 1u, m), &FONT_S, "THE ORDER OF BANKS FOR A SHOW", C_DIM);
            break;
        }
        tag[0] = (char)('0' + (i + 1u) / 10u);
        tag[1] = (char)('0' + (i + 1u) % 10u);
        tag[2] = 0;
        lnp_name(lnp_set.slot[i], nm);
        lng_nm = nm;                                     /* (2.5, lnp_lang.h: a name, never translated) */
        lnp_lrow(y, tag, nm, sel, sel ? C_WHITE : C_HI, (int32_t)i == lnp_at(lnp_cur, lnp_spos),
                 (int32_t)i == lnp_at(lnp_cue, lnp_qpos), 236);   /* (by place: a song can be there twice) */
        lng_nm = 0;
    }
    return;
}
UI_SMALL static void lnp_graph_lib(void)
{
    int32_t row;
    char tag[4], nm[13];
    int32_t first = clamp((int32_t)lnp_slot - 3, 0, LNP_SONGS - LNP_LROWS);
    for (row = 0; row < LNP_LROWS; row++) {
        uint32_t k = (uint32_t)(first + row);
        int used = lnp_used(k);
        lnp_slot_label(tag, k);
        if (used)
            lnp_name(k, nm);
        else
            str_cpy(nm, "EMPTY", sizeof nm);
        lng_nm = used ? nm : 0;
        lnp_lrow(lnp_lrow_y((uint32_t)row, lnp_slot - (uint32_t)first), tag, nm, k == lnp_slot,
                 used ? (k == lnp_slot ? C_WHITE : C_HI) : C_DIM, k == lnp_cur, k == lnp_cue, 236);
        lng_nm = 0;
    }
    return;
}
UI_SMALL static void lnp_graph_name(void) /* the name, its character under edit marked */
{
    uint32_t i, x = 12;
    lnp_nm_sync();
    if (lnp_cur == LNP_NONE) {
        cv_text(14, 30, &FONT_S, "LOAD OR SAVE A BANK", C_DIM);
        cv_text(14, 48, &FONT_S, "TO NAME IT", C_DIM);
        return;
    }
    for (i = 0; i < 12u; i++) {
        char c[2] = {lnp_nm[i], 0};
        uint32_t w = 18;
        if (i == lnp_nm_pos)
            cv_rect((int32_t)x - 1, 40, (int32_t)w, 3, C_WHITE);
        if (c[0] != ' ')
            cv_text((int32_t)x + ((int32_t)w - (int32_t)text_w(&FONT_L, c)) / 2 - 1, 4, &FONT_L, c,
                    i == lnp_nm_pos ? C_WHITE : C_HI);
        else
            cv_rect((int32_t)x + 5, 34, 6, 2, C_DIM);
        x += w;
    }
    cv_text(14, 60, &FONT_S, "SAVED WITH THE BANK", C_DIM);
    return;
}
UI_SMALL static void lnp_graph_midi(void) /* GLO > MIDI OPTIONS (4/8): what each does */
{
    lnp_glo_draw(GR_LMIDI);                              /* (2.0: its lines in lnp_glo_help, one by knob) */
}
UI_SMALL static void lnp_graph_ped(void) /* 8: the pedal's map, every action */
{
    int32_t row;
    if (!lnp_mch) {                                      /* (PEDAL CH OFF: lnp_glo_help) */
        lnp_glo_draw(GR_LPED);
        return;
    }
    int32_t vi = 0;
    for (row = 0; row < (int)LNP_PA; row++) {            /* (the lists' rule: the picked one a bar) */
        char b[16];
        uint32_t m = lnp_ped[row];
        int32_t x, y, sel = row == lnp_pact;
        if (LNP_PA_HID(row))                             /* (2.4: PART- / PART+ gone, the list closes up) */
            continue;
        x = vi < 8 ? 14 : 124, y = 3 + (vi % 8) * 15;    /* (2.0: 15, 8 rows) */
        vi++;
        if (sel)
            lnp_rrect(x - 12, y - 1, 116, 15, C_AMB);
        str_cpy(b, LNP_PAN[row], sizeof b);
        cv_text(x, y, &FONT_S, b, sel ? C_BLACK : C_HI);
        lnp_code_lbl(b, m);
        cv_text(x + (x < 124 ? 64 : 72), y, &FONT_S, b, sel ? C_BLACK : m == LNP_PED_OFF ? C_DIM : C_HI);   /* (QF-57:
                                                          * DR MUTE, ALL MUTE: the right list's codes a little further;
                                                          * 2.1, QA M21-16: a letter's space after ALL MUTE; 2.5,
                                                          * UX: after DR MUTE too) */
    }
    return;
}
UI_SMALL static uint32_t lnp_snd_trk(uint32_t n)       /* the track that plays song sound n (NTRK: none) */
{
    uint32_t t;
    for (t = 0; t < NPART; t++)
        if (lnp_tsnd[t] == n)
            return t;
    return lnp_drum_snd == n && lnp_snd_kind(lnp_song(lnp_cur), n) == LNP_SND_DRUM ? TRK_DRUM : NTRK;
}
UI_SMALL static void lnp_graph_snd(void) /* the 16 sounds, 7 at a time, the track holding each */
{
    int32_t row, first = clamp((int32_t)lnp_snd_sel - 3, 0, (int32_t)LNP_SNDS - LNP_LROWS);
    char tag[4], nm[13];
    for (row = 0; row < LNP_LROWS; row++) {
        uint32_t n = (uint32_t)(first + row), t, kd = lnp_snd_kind(lnp_song(lnp_cur), n), sl = n == lnp_snd_sel;
        int32_t y = lnp_lrow_y((uint32_t)row, lnp_snd_sel - (uint32_t)first), ym = sl ? y + LNP_LMID : y;
        char hold[4] = {0, 0, 0, 0};
        fmt_int(tag, (int32_t)n + 1);
        lnp_lbl_n = 11;                                  /* (2.0.1, QA BF-F-03: 11 letters, x 54..142, before ENTRY's "1") */
        lnp_snd_label(nm, lnp_cur, n);
        lnp_lbl_n = 8;
        for (t = 0; t < 3u; t++)                         /* (2.0, QA QF-49: no T1-T3: KEY, the chosen one, else ON) */
            if (lnp_tsnd[t] == n && !trk[t].p[P_MUTE])
                hold[0] = t == song.sel ? 'K' : 'O', hold[1] = t == song.sel ? 'E' : 'N', hold[2] = t == song.sel ? 'Y' : 0,
                hold[3] = (char)t;
        if (kd == LNP_SND_DRUM && lnp_drum_snd == n)
            str_cpy(hold, "DR", 4), hold[3] = 3;     /* (the drums only when they play it) */
        lng_nm = kd == LNP_SND_EMPTY ? 0 : nm;
        lnp_lrow(y, tag, nm, (int)sl, kd == LNP_SND_EMPTY ? C_DIM : sl ? C_WHITE : C_HI, 0, 0,   /* (2.0: 16 alike) */
                 kd != LNP_SND_EMPTY && LNP_ENTRY(n) ? 148 : hold[0] ? 160 : 236);
        lng_nm = 0;
#if LNP_VIEW
        lnp_view_sndx(n, hold[0] ? (uint32_t)hold[3] : 0xFFu);   /* (2.0-A: the row's engine, USER, track) */
#endif
        if (kd != LNP_SND_EMPTY && LNP_ENTRY(n))   /* (1.1: ENTRY BAR, on the 1) */
            cv_text(148, ym, &FONT_S, "1", sl ? C_BLACK : C_HI);
        if (hold[0]) {
            uint32_t lv = (uint32_t)((hold[3] & 3) == TRK_DRUM ? song.g[G_DRLVL] : trk[hold[3] & 3].p[P_LEVEL]);
            uint16_t hc = (hold[3] & 3) == TRK_DRUM ? TE_COL[TRK_DRUM] : hold[0] == 'K' ? C_AMB : C_GRAY;
            char hs[4] = {hold[0], hold[1], hold[2], 0};
            const char *ht = lng_on && hs[0] == 'K' ? "KEYS" : hs;   /* (2.5: KEY is also a bank's key, another word) */
            lnp_rrect(198, ym - 1, (int32_t)text_w(&FONT_S, ht) + 5, 17, sl && hc == C_AMB ? C_BLACK : hc);
            cv_text(200, ym, &FONT_S, ht, sl && hc == C_AMB ? C_AMB : C_BLACK);   /* (its badge: KEY, ON, DR) */
            cv_rect(160, ym + 12, 30, 2, sl ? C_BLACK : C_DIM);   /* (its LEVEL, KNOB 3) */
            cv_rect(160, ym + 12, (int32_t)(30u * lv / 127u), 2, sl && hc == C_AMB ? C_BLACK : hc);
        }
    }
    LNP_VIEW_TOTAL(LNP_SNDS, lnp_snd_sel);              /* (2.0-A: the 16, the selected one) */
    return;
}
UI_SMALL static void lnp_graph_scnn(void) /* the scene's name, large, its character under edit marked */
{
    char tag[4];
    uint32_t i, x = 48;
    char c[2] = {0, 0};
    if (lnp_scn_sel >= lnp_scn_count()) {
        cv_text(14, 40, &FONT_S, lnp_bw("PICK A PART (KNOB 1)"), C_DIM);
        return;
    }
    tag[0] = (char)('1' + lnp_scn_sel);
    tag[1] = 0;
    cv_text(14, 14, &FONT_S, tag, LNP_SCOL[lnp_scn_col(lnp_scn_sel)]);
    for (i = 0; i < 6u; i++, x += 24) {
        c[0] = lnp_scn[lnp_scn_sel].name[i];
        if (i == lnp_sn_pos)
            cv_rect((int32_t)x - 1, 40, 22, 3, C_WHITE);
        if (c[0] > ' ' && c[0] < 127)
            cv_text((int32_t)x + (22 - (int32_t)text_w(&FONT_L, c)) / 2, 4, &FONT_L, c,
                    i == lnp_sn_pos ? C_WHITE : LNP_SCOL[lnp_scn_col(lnp_scn_sel)]);
        else
            cv_rect((int32_t)x + 8, 34, 6, 2, C_DIM);
    }
    cv_text(14, 60, &FONT_S, "SAVED WITH THE BANK", C_DIM);
    return;
}
UI_SMALL static void lnp_graph_scn(uint32_t g) /* the scenes: tracks 1..3's sounds, the drums */
{
    int32_t row;
    char tag[4], nm[13];
    uint32_t n = lnp_scn_count(), i, t;
    int32_t first = clamp((int32_t)lnp_scn_sel - 3, 0, (int32_t)n + 1 > 6 ? (int32_t)n + 1 - 6 : 0);
    for (row = 0; row < 6; row++) {                  /* (obs. 1: each value under its knob, in its colour: column 0
                                                      * the scene, its drums, the one playing; 1..3 tracks 1..3) */
        uint32_t sc = (uint32_t)(first + row);
        int32_t y = 4 + row * 17;
        int sel = sc == lnp_scn_sel, fill;
        if (sc > n || sc >= LNP_SCN)
            break;
        fill = sel && sc < n;                        /* (identity: the selected part filled with its colour, black on it;
                                                      * the others with a stripe of it) */
#define LNP_INK(c) (fill ? C_BLACK : (c))
        if (sc < n)
            cv_rect(0, y - 1, fill ? 240 : 3, 17, LNP_SCOL[lnp_scn_col(sc)]);
        else if (sel)
            cv_rect(4, y + 6, 3, 3, C_WHITE);
        tag[0] = (char)('1' + sc);
        tag[1] = 0;
        if (sc == n && !lnp_parts_on)
            break;                                   /* (0.7: the parts hidden, no NEW) */
        if (sc == n) {
            cv_text(8, y, &FONT_S, "+", C_GRAY);
            cv_text(20, y, &FONT_S, sel ? lnp_bw("NEW (SAVE)") : "NEW", sel ? C_WHITE : C_DIM);
            break;
        }
        if (!lnp_parts_on)
            cv_text(8, y, &FONT_S, "BANK", LNP_INK(C_AMB));   /* (0.7: the parts hidden, the song's own) */
        else if (lnp_scn_name(sc, nm))               /* (Jim 2026-12-04: the part's name, not its drums: "DR" read
                                                      * as a name; the drums are on PART DRUMS. Review C6-1: its six
                                                      * letters in the number's place, the number in the footer) */
            cv_text(8, y, &FONT_S, nm, LNP_INK(C_AMB));
        else
            cv_text(8, y, &FONT_S, tag, LNP_INK(C_GRAY));
        if (sc == lnp_scene)                         /* (the part playing: its stripe wider; filled, a black one) */
            cv_rect(fill ? 1 : 3, y - 1, 3, 17, fill ? C_BLACK : LNP_SCOL[lnp_scn_col(sc)]);
        for (t = 0; t < 3u; t++) {                   /* (QA 5: each page shows what its knobs set) */
            const lnp_scn_t *q = &lnp_scn[sc];
            uint32_t w = q->snd[t], a, on = 1;
            const char *v = "--";
            int own;
            if (g == GR_LSCN2) {                     /* DRUMS, FX, (ERASE) */
                if (t == 0u && (a = lnp_scn_groove(q)) != 0u) {
                    lnp_groove_name(a, nm), v = nm;
                    if (nm[4] == ' ')                /* (review C2-2: "USER3" in five letters, not "USER") */
                        nm[4] = nm[5], nm[5] = 0;
                }
                else
                    v = t == 0u ? ((q->drum & 1u) ? "KEYS" : "OFF") : t == 1u && lnp_parts_on ? ((q->dry & 7u) ? "DRY" : "SND") : "";
            } else if (g == GR_LSCNF) {              /* (v0.3) FILL */
                v = t ? "" : (q->col & 0x80u) ? "FILL" : "--", on = t == 0u && (q->col & 0x80u);
            } else if (g == GR_LSCN3) {              /* ARP 1..3 */
                a = q->arp[t];
                v = a ? N_AMODE[(a - 1u) % NELEM(N_AMODE)] : "SND", on = a != 0u;
            } else if (g == GR_LSCNL) {              /* LINK 1..3 */
                on = (q->dry >> (3u + t)) & 1u;
                v = on ? "ON" : "OFF";
            } else if (w < LNP_SNDS) {
                lnp_snd_label(nm, lnp_cur, w), v = nm;
            } else {
                on = 0;
            }
            own = v == nm;
            if (!own)
                str_cpy(nm, v, sizeof nm);
            lng_nm = own ? nm : 0;
            lnp_fitn(nm, 7);                       /* (0.9: 7 letters in the 60 px column) */
            cv_text(64 + 60 * (int32_t)t, y, &FONT_S, nm, LNP_INK(on ? C_HI : C_DIM));
            lng_nm = 0;
        }
#undef LNP_INK
    }
    i = lnp_scn_sel < n ? lnp_scn_poly(lnp_scn_sel) : 0u;
    if (i > 2u && lnp_parts_on)                      /* (2.3, UX D8: the parts' notice; DRUMS 3/5 of a bank, none) */
        cv_text(14, 106, &FONT_S, "8 VOICES FOR 3 POLY PRESETS", RGB(255, 60, 60));
    return;
}
UI_SMALL static void lnp_graph_song(void) /* the song loaded, large */
{
    char nm[13];
    char b[16];
    if (lnp_cur != LNP_NONE)
        lnp_name(lnp_cur, nm), lng_nm = nm;
    else
        str_cpy(nm, "NO BANK", sizeof nm);
    cv_text(8, 4, &FONT_L, nm, lnp_cur != LNP_NONE ? C_WHITE : C_DIM);
    lng_nm = 0;
    fmt_int(b, song.g[G_BPM]);
    str_cpy(b + str_len(b), " BPM", 5);
    cv_text(8, 44, &FONT_L, b, C_HI);
    str_cpy(b, N_NOTE[trk[0].p[P_ROOT] % 12], 4);
    str_cpy(b + str_len(b), " ", 2);
    str_cpy(b + str_len(b), N_SCALE[trk[0].p[P_SCALE] % NELEM(N_SCALE)], 6);
    cv_text(8, 84, &FONT_S, b, C_AMB);
    cv_text(150, 84, &FONT_S, LNP_SIG[lnp_sig_now % LNP_NSIG], C_AMB);
}
/* (1.2, Jim 2026-12-12) GLO > VELO's curves: one per engine (lnp_vel.h), the drums' last */
/* (2.1, QA M21-15) an engine's name in a knob's column: 6 letters at most, as every value there (the 7 and 8 letters
 * reached the next column, "POLYMODPUT IN", or were cut, "SUPERSA"); the whole name stays in the notice and the rows */
UI_SMALL static const char *lnp_eng_col(const char *n)
{
    return str_eq(n, "STRINGS") ? "STRNGS" : str_eq(n, "SUPERSAW") ? "SUPSAW" : n;
}
UI_SMALL static const char *lnp_vel_name(uint32_t e) { return e >= NENGINES ? "DRUMS" : N_ENGNAME[e % NENGINES]; }
UI_SMALL static void lnp_vel_step(int32_t s)            /* KNOB 4: the next engine (not a retired one), then DRUMS */
{
    uint32_t i = vel_ed < NENGINES ? eng_ord(vel_ed) : NORDER;   /* (2.6: engines.c ENG_ORDER, then DRUMS, round) */
    for (; s; s += s < 0 ? 1 : -1)
        i = eng_ord_next(i >= NORDER && s > 0 ? -1 : (int32_t)i, s < 0 ? -1 : 1);
    vel_ed = i < NORDER ? ENG_ORDER[i] : (uint8_t)VEL_DRUMS;
    ui.force = 1;
}
UI_SMALL static void lnp_vel_poll(void)                 /* (lnp_poll) the page opens on the selected track's engine */
{
    static uint8_t was;
    int on = !ui.home && !lnp_stage && !ui.menu && cur_page()->graph == GR_LVEL;
    if (on && !was)
        vel_ed = (uint8_t)vel_eng(TSEL);
    was = (uint8_t)on;
}
/* (1.1, Jim 2026-12-11) GLO > VELO: the curve, played (left to right) -> given (bottom to top), and what it acts on */
UI_SMALL static void lnp_graph_vel(void)
{
    uint32_t v, x0 = 14u, y0 = 106u;
    int32_t px = -1, py = 0;
    cv_rect((int32_t)x0, 4, 1, 103, C_DIM);
    cv_rect((int32_t)x0, (int32_t)y0, 128, 1, C_DIM);
    for (v = 1u; v <= 127u; v += 2u) {
        int32_t x = (int32_t)(x0 + v), y = (int32_t)y0 - (int32_t)(vel_map(v) * 100u / 127u);
        if (px >= 0)
            cv_line(px, py, x, y, C_HI);
        px = x, py = y;
    }
    cv_text(148, 4, &FONT_S, lnp_vel_name(vel_ed), C_HI);   /* (1.2, Jim: the engine this curve is for, on top; 2.1 x 148,
                                                          * as the lines under it, QA M21-19) */
    lnp_glo_draw(GR_LVEL);                               /* (PLAYED -> GIVEN, what it acts on: lnp_glo_help) */
}
UI_SMALL static void lnp_graph(uint32_t g)
{
    if ((g == GR_LSND || LNP_SCNPG(g)) && lnp_cur == LNP_NONE) {
        cv_text(14, 30, &FONT_S, "LOAD OR SAVE A BANK", C_DIM);
        cv_text(14, 48, &FONT_S, g == GR_LSND ? "FOR ITS PRESETS" : "FOR ITS PARTS", C_DIM);
        return;
    }
    if (g == GR_LSCNL && !lnp_parts_on) {            /* (2.0, E7) LAYER */
        lnp_graph_layer();
        return;
    }
    if (LNP_SCNPG(g) && g != GR_LSCNN) {
        lnp_graph_scn(g);
        return;
    }
    switch (g) {
    case GR_LGRV: lnp_graph_grv(); break;
    case GR_LPAT: lnp_graph_pat(); break;
    case GR_LSET: lnp_graph_set(); break;
    case GR_LLIB: lnp_graph_lib(); break;
    case GR_LNAME: lnp_graph_name(); break;
    case GR_LMIDI: lnp_graph_midi(); break;
    case GR_LPLAY:                                       /* (v0.3; 2.0: their lines in lnp_glo_help) */
    case GR_LSETUP:                                      /* (1.0: no menu behind it) KNOB 4's actions */
    case GR_LSET2:                                       /* (1.0, Jim 2026-12-09) what the menu had that matters */
    case GR_LUSB:                                        /* (2.7) the USB recording's rate */
        lnp_glo_draw(g);
#if LNP_LOAD
        if (g == GR_LPLAY && !is_drum(&trk[song.sel % NTRK])) {   /* (2.7, UX) the preset's notes at once in each mode */
            static const uint8_t MO[LNP_LD_N] = {LNP_LD_SAFE, LNP_LD_NORMAL, LNP_LD_MAX}, MX[LNP_LD_N] = {14, 84, 176};
            uint32_t i;
            for (i = 0; i < LNP_LD_N; i++) {
                char b[12];
                str_cpy(b, LNP_LD_NAME[MO[i]], sizeof b);
                str_cpy(b + str_len(b), " ", 2);
                fmt_int(b + str_len(b), (int32_t)lnp_ld_notes(song.sel, MO[i]));
                cv_text(MX[i], 102, &FONT_S, b, MO[i] == lnp_ld_mode ? C_HI : C_GRAY);
            }
        }
#endif
        if (g == GR_LSETUP && lnp_fac_hold)              /* (1.4.3: SAVE held for ERASE ALL, the 3 s as Show's bar) */
            cv_rect(0, H_GRAPH - 6, (int32_t)((lnp_fac_hold < 3000u ? lnp_fac_hold : 3000u) * 240u / 3000u), 4,
                    RGB(255, 60, 60));
        break;
    case GR_LVEL: lnp_graph_vel(); break;               /* (1.1, Jim) GLO > VELO */
    case GR_LPED: lnp_graph_ped(); break;
    case GR_LRMT: lnp_graph_rmt(); break;
    case GR_LINFO: lnp_graph_info(); break;
    case GR_LLANG: lnp_graph_lang(); break;
    case GR_LPBK: lnp_graph_pbk(); break;
#if BOARD_SMK37
    case GR_LMAP: lnp_graph_map(); break;
#endif
#if LNP_FADERS
    case GR_LFAD: lnp_graph_fad(); break;
#endif
#if BOARD_SMK37
    case GR_LAT: lnp_graph_at(); break;
#endif
    case GR_LMCH: lnp_graph_mch(); break;
    case GR_LTCH: lnp_graph_tch(); break;
    case GR_LSND: lnp_graph_snd(); break;
    case GR_LSCNN: lnp_graph_scnn(); break;
    case GR_LSONG: lnp_graph_song(); break;
    default: break;
    }
}

UI_SMALL static void lnp_grid_title(char *b)              /* the GRID's top line (Jim N3): "GRV 3/30 ROCK", the bank's
                                                           * groove (2.3, UX D2: the one in the steps); edited: "ROCK  EDITED"
                                                           * (D3); OFF, KEYS: "GRV --", the grid not drawn (lnp_ui.c) */
{
    uint32_t g = lnp_drum_grv();
    str_cpy(b, "GRV ", 5);
    if (!g) {
        str_cpy(b + 4, "--", 3);
        return;
    }
    if (lnp_grv_edited()) {
        lnp_grv_label(b, g);
        return;
    }
    fmt_int(b + 4, (int32_t)g);
    str_cpy(b + str_len(b), "/", 2);
    fmt_int(b + str_len(b), (int32_t)LNP_NGALL);
    str_cpy(b + str_len(b), " ", 2);
    lnp_groove_long(g, b + str_len(b), 9u);
}
static uint32_t lnp_act_now(void);
UI_SMALL static void lnp_cols_grv(void)    /* (2.3) KNOB 1 the bank's drums (OFF, KEYS, the grooves: loaded at once),
                                           * KNOB 2 the USER for STORE / CLEAR, KNOB 4 the action (none, STORE, CLEAR) */
{
    char val[16], u[8];
    uint32_t ix = lnp_drum_ix(), a = lnp_act_now();
    str_cpy(u, "/", sizeof u);
    fmt_int(u + 1, (int32_t)LNP_NGALL);
    if (ix >= 2u)
        fmt_int(val, (int32_t)ix - 1);                   /* (where in the list: 3/30, Jim 2026-12-04) */
    else
        str_cpy(val, ix ? "KEYS" : "OFF", sizeof val);
    draw_column(0, "GRV", val, ix >= 2u ? u : "", VAL(0u), -1, ICON_AUTO);
    if (a) {                                             /* (STORE, CLEAR: into / of which USER) */
        val[0] = (char)('1' + lnp_gst % LNP_UGR), val[1] = 0;   /* (UX 2.3: "USER 1" + a unit cut to "USER F": the
                                                          * number as the value, FULL / FREE whole) */
        draw_column(1, "USER", val, lnp_ugr(lnp_gst % LNP_UGR) ? "FULL" : lnp_ugr_in(lnp_gst % LNP_UGR, LNP_NONE) ? "USED" : "FREE", VAL(1u), -1, ICON_AUTO);
    } else {
        draw_column(1, "", "", "", C_DIM, -1, ICON_AUTO);
    }
    lnp_pct1(val, song.g[G_DRLVL]);                      /* (2.6, UX: SEQ and KNOB 3, the drums' LEVEL, KIT's and MIX's:
                                                          * with the bank, SAVE held) */
    draw_column(2, "LEVEL", val, "%", VAL(2u), song.g[G_DRLVL] * 1000 / 127, ICON_AUTO);
    lnp_act_cols(3);
    return;
}
UI_SMALL static void lnp_cols_pat(void)
{
    int on = !is_drum(TSEL) && song.sel < NPART, any = on && arp_plen[song.sel % NPART];
    draw_column(0, "REC", !on ? "--" : arp_prec ? "ON" : "OFF", "", on ? (arp_prec ? RGB(255, 70, 70) : VAL(0u)) : C_DIM,
                -1, ICON_AUTO);
    draw_column(1, "MODE", on ? N_AMODE[(uint32_t)TSEL->p[P_AMODE] % NELEM(N_AMODE)] : "--", "", on ? VAL(1u) : C_DIM, -1,
                ICON_AUTO);
    {                                                    /* (0.9) KNOB 3: the bank's patterns, or the sound's own */
        char v[8];
        if (on)
            lnp_pat_name(v, song.sel % NPART);
        draw_column(2, "BANK", on ? v : "--", "", on ? VAL(2u) : C_DIM, -1, ICON_NONE);
    }
    (void)any;
    lnp_act_cols(2);
    return;
}
UI_SMALL static void lnp_cols_set(void)
{
    char val[16], u[8];
    int on = lnp_pos < lnp_set.n;
    if (lnp_spk) {                                      /* (1.2.1) the picker: the song picked, SAVE adds (NEW makes one) */
        uint8_t l[LNP_SONGS];
        uint32_t c;
        lnp_pk_list(l, &c);
        if (c)
            lnp_slot_label(val, l[c - 1u]);
        else
            str_cpy(val, "NEW", sizeof val);
        draw_column(0, "POS", val, "", VAL(0u), -1, ICON_AUTO);
        draw_column(1, "BANK", "", "", C_DIM, -1, ICON_AUTO);
        draw_column(2, "MOVE", "", "", C_DIM, -1, ICON_AUTO);
        draw_column(3, lnp_bname(B_SAVE), c ? "ADD" : "NEW", "", VAL(3u), -1, ICON_AUTO);
        return;
    }
    fmt_int(val, (int32_t)lnp_pos + 1);
    str_cpy(u, "/", 8);
    fmt_int(u + 1, (int32_t)lnp_set.n);
    draw_column(0, "POS", on ? val : "ADD", on ? u : "", VAL(0u), -1, ICON_AUTO);
    if (on)
        lnp_slot_label(val, lnp_set.slot[lnp_pos]);
    else
        val[0] = 0;
    draw_column(1, "BANK", val, "", on ? C_HI : C_DIM, -1, ICON_AUTO);   /* (1.2.1: shown; KNOB 2 picks nothing) */
    draw_column(2, "MOVE", on ? "<>" : "", "", on ? C_HI : C_DIM, -1, ICON_AUTO);
    if (on)
        lnp_act_cols(3);
    else
        draw_column(3, lnp_bname(B_SAVE), "ADD", "", VAL(3u), -1, ICON_AUTO);
    return;
}
UI_SMALL static void lnp_cols_song(void)
{
    char val[16];
    fmt_int(val, song.g[G_BPM]);
    draw_column(0, "BPM", val, "", VAL(0u), -1, ICON_AUTO);
    {
        const char *u;
        param_format(&GP[G_SWING], song.g[G_SWING], val, &u);
        draw_column(1, "SWING", val, u, VAL(1u), -1, ICON_AUTO);   /* (the song's groove, Jim 2026-12-04) */
    }
    draw_column(2, "KEY", N_NOTE[trk[0].p[P_ROOT] % 12], "", VAL(2u), -1, ICON_AUTO);
    draw_column(3, "SCALE", N_SCALE[trk[0].p[P_SCALE] % NELEM(N_SCALE)], "", VAL(3u), -1, ICON_AUTO);
    return;
}
UI_SMALL static void lnp_cols_name(void)
{
    char val[16];
    int on = lnp_cur != LNP_NONE;
    char c[4] = {0, 0, 0, 0};
    lnp_nm_sync();
    draw_column(0, "SIG", LNP_SIG[lnp_sig_now % LNP_NSIG], "", VAL(0u), -1, ICON_AUTO);
    fmt_int(val, (int32_t)lnp_nm_pos + 1);
    draw_column(1, "POS", on ? val : "--", on ? "/12" : "", on ? VAL(1u) : C_DIM, -1, ICON_AUTO);
    c[0] = lnp_nm[lnp_nm_pos];
    if (c[0] == ' ')
        str_cpy(c, "SPC", sizeof c);
    draw_column(2, "CHAR", on ? c : "--", "", on ? VAL(2u) : C_DIM, -1, ICON_AUTO);
    lnp_act_cols(3);
    return;
}
static uint32_t lnp_mix_val(uint32_t n, int32_t *pan);   /* (lnp_play.c) */
UI_SMALL static void lnp_cols_snd(void)
{
    char val[16], u[8];
    int on = lnp_cur != LNP_NONE, full = on && lnp_snd_kind(lnp_song(lnp_cur), lnp_snd_sel) != LNP_SND_EMPTY;
    fmt_int(val, (int32_t)lnp_snd_sel + 1);
    draw_column(0, "PLACE", on ? val : "--", on ? "/16" : "", on ? VAL(0u) : C_DIM,
                -1, ICON_AUTO);                          /* (0.7: 8..16 a preset as it is: PRESET) */
    {                                                /* (1.4.1, Jim) ON: the track that plays it (TO: PUT ON) */
        uint32_t h = on ? lnp_snd_trk(lnp_snd_sel) : NTRK;
        str_cpy(u, h == song.sel ? "KEYS" : "YES", sizeof u);   /* (2.0, QA QF-49: no T1-T3) */
        if (h == TRK_DRUM)
            str_cpy(u, "DR", sizeof u);
        else if (h >= NPART)
            str_cpy(u, "--", sizeof u);
        draw_column(1, "ON", u, "", h < NTRK ? C_WHITE : C_DIM, -1, ICON_NONE);   /* (2.0.1, QA BF-F-04: read only, KNOB 2
                                                          * nothing: no knob's icon) */
    }
    {                                                /* LEVEL: the sound's, where a track plays it */
        uint32_t h = on ? lnp_snd_trk(lnp_snd_sel) : NTRK;
        const char *un = "";
        if (h == TRK_DRUM)
            param_format(&GP[G_DRLVL], song.g[G_DRLVL], val, &un);   /* (the drums': GLO > DRUMS LVL) */
        else if (h < NTRK)
            param_format(&TP[P_LEVEL], trk[h].p[P_LEVEL], val, &un);
        else if (full && lnp_snd_sel < LNP_SNDS && lnp_snd_kind(lnp_song(lnp_cur), lnp_snd_sel) == LNP_SND_PART) {
            int32_t pn;                              /* (2.0, QA VIBE D9: on no player, its level all the same: KNOB 3) */
            param_format(&TP[P_LEVEL], (int32_t)lnp_mix_val(lnp_snd_sel, &pn), val, &un);
            h = 0;
        } else
            str_cpy(val, "--", sizeof val);
        draw_column(2, "LEVEL", val, un, h < NTRK ? VAL(2u) : C_DIM, -1, ICON_AUTO);
    }
    (void)full;
    lnp_act_cols(3);
    return;
}
UI_SMALL static void lnp_cols_scn(uint32_t g)
{
    char val[16];
    int on = lnp_cur != LNP_NONE, ex = on && lnp_scn_sel < lnp_scn_count();
    uint32_t t;
    if (lnp_scn_sel >= LNP_SCN || (lnp_scn_sel > lnp_scn_count()))
        lnp_scn_sel = (uint8_t)(lnp_scn_count() < LNP_SCN ? lnp_scn_count() : LNP_SCN - 1u);
    {                                                /* (Jim 2026-12-04: which part these pages edit, by its name:
                                                      * "PART 2" over "VERSE"; unnamed, its number) */
        char lb[8];
        int nmd = ex && lnp_scn_name(lnp_scn_sel, val);
        str_cpy(lb, "PART ", sizeof lb);
        fmt_int(lb + 5, (int32_t)lnp_scn_sel + 1);
        if (!nmd)
            fmt_int(val, (int32_t)lnp_scn_sel + 1);
        if (!lnp_parts_on && g == GR_LSCNL)
            ;                                        /* (QA QF-62: LAYER's column 0 its SOUND, drawn once, below) */
        else if (!lnp_parts_on)                      /* (0.7: the parts hidden, the song's: no part to pick) */
            draw_column(0, "", "", "", C_DIM, -1, ICON_AUTO);
        else
            draw_column(0, nmd ? lb : "PART", !on ? "--" : ex ? val : "NEW", "", on ? VAL(0u) : C_DIM, -1, ICON_AUTO);
    }
    if (g == GR_LSCN2) {
        uint32_t gq = ex ? lnp_scn_groove(&lnp_scn[lnp_scn_sel]) : 0u;
        if (gq)
            lnp_groove_name(gq, val);
        draw_column(1, "DRUMS", !ex ? "--" : gq ? val : (lnp_scn[lnp_scn_sel].drum & 1u) ? "KEYS" : "OFF", "",
                    ex ? VAL(1u) : C_DIM, -1,
                    ICON_AUTO);
        if (!lnp_parts_on) {                         /* (0.7: the parts hidden, the sends the sound's; no part to erase) */
            draw_column(2, "COLOR", ex ? LNP_SCOLN[lnp_scn_col(0)] : "--", "", ex ? LNP_SCOL[lnp_scn_col(0)] : C_DIM, -1,
                        ICON_AUTO);                  /* (1.1, Jim: the song's colour, STAGE's band; PART 1's kept) */
            lnp_act_cols(3);                             /* (QA NV-03: KNOB 4 ENTER shown, as on the other pages) */
            return;
        }
        draw_column(2, "FX", !ex ? "--" : (lnp_scn[lnp_scn_sel].dry & 7u) ? "DRY" : "SND", "", ex ? VAL(2u) : C_DIM, -1,
                    ICON_AUTO);
        lnp_act_cols(3);
        return;
    }
    if (g == GR_LSCNF) {                             /* (v0.3) a drum fill leads into the part (QUANT on, drums playing) */
        int f = ex && (lnp_scn[lnp_scn_sel].col & 0x80u);
        draw_column(1, "FILL", !ex ? "--" : f ? "ON" : "OFF", "", ex ? VAL(1u) : C_DIM, -1, ICON_AUTO);
        draw_column(2, "QUANT", LNP_QN[lnp_quant & 3u], "", C_DIM, -1, ICON_AUTO);   /* (GLO 2/7's, shown) */
        draw_column(3, "", "", "", C_DIM, -1, ICON_AUTO);
        return;
    }
    if (g == GR_LSCN3) {
        for (t = 0; t < 3u; t++) {
            static const char *const AL[3] = {"ARP 1", "ARP 2", "ARP 3"};
            uint32_t a = ex ? lnp_scn[lnp_scn_sel].arp[t] : 0u;
            draw_column(t + 1u, AL[t], !ex ? "--" : a ? N_AMODE[(a - 1u) % NELEM(N_AMODE)] : "SND", "",
                        ex ? VAL(t + 1u) : C_DIM, -1, ICON_AUTO);
        }
        return;
    }
    if (g == GR_LSCNL && !lnp_parts_on) {            /* (2.0, E7) LAYER: the chosen sound, the one played with it */
        uint32_t l = lnp_place_layer(lnp_place);
        if (lnp_place < LNP_SNDS)
            fmt_int(val, (int32_t)lnp_place + 1);
        draw_column(0, "PRESET", lnp_place < LNP_SNDS ? val : "--", "", on ? VAL(0u) : C_DIM, -1, ICON_AUTO);
        if (l < LNP_SNDS)
            fmt_int(val, (int32_t)l + 1);
        draw_column(1, "LAYER", l < LNP_SNDS ? val : "OFF", "", lnp_place < LNP_SNDS ? VAL(1u) : C_DIM, -1, ICON_AUTO);
        draw_column(2, "", "", "", C_DIM, -1, ICON_AUTO);
        draw_column(3, "", "", "", C_DIM, -1, ICON_AUTO);
        return;
    }
    if (g == GR_LSCNL) {                             /* 6.4: LINK 1..3 */
        for (t = 0; t < 3u; t++) {
            static const char *const KL[3] = {"LNK 1", "LNK 2", "LNK 3"};
            int on = ex && ((lnp_scn[lnp_scn_sel].dry >> (3u + t)) & 1u);
            draw_column(t + 1u, KL[t], !ex ? "--" : on ? "ON" : "OFF", "",
                        !ex ? C_DIM : on && (lnp_scn_link(&lnp_scn[lnp_scn_sel]) >> t & 1u) ? TE_COL[t] : VAL(t + 1u),
                        -1, ICON_AUTO);
        }
        return;
    }
    if (g == GR_LSCNN) {
        char c[4] = {0, 0, 0, 0};
        fmt_int(val, (int32_t)lnp_sn_pos + 1);
        draw_column(1, "POS", ex ? val : "--", ex ? "/6" : "", ex ? VAL(1u) : C_DIM, -1, ICON_AUTO);
        c[0] = ex ? lnp_scn[lnp_scn_sel].name[lnp_sn_pos] : 0;
        if (c[0] <= ' ' || c[0] >= 127)
            str_cpy(c, "SPC", sizeof c);
        draw_column(2, "CHAR", ex ? c : "--", "", ex ? VAL(2u) : C_DIM, -1, ICON_AUTO);
        draw_column(3, "COLOR", ex ? LNP_SCOLN[lnp_scn_col(lnp_scn_sel)] : "--", "",
                    ex ? LNP_SCOL[lnp_scn_col(lnp_scn_sel)] : C_DIM, -1, ICON_AUTO);
        return;
    }
    for (t = 0; t < 3u; t++) {
        static const char *const TL[3] = {"TRK 1", "TRK 2", "TRK 3"};
        uint32_t w = ex ? lnp_scn[lnp_scn_sel].snd[t] : LNP_NONE;
        if (w < LNP_SNDS)
            fmt_int(val, (int32_t)w + 1);
        else
            str_cpy(val, "--", sizeof val);
        draw_column(t + 1u, TL[t], val, "", on ? VAL(t + 1u) : C_DIM, -1, ICON_AUTO);
    }
    return;
}
UI_SMALL static void lnp_cols_midi(void)                 /* PC, OUT, BEND, DRMAP */
{
    char val[16];
    const char *u = "";
    draw_column(0, "PC", lnp_mpc_off ? "OFF" : "BANK", "", lnp_mch ? VAL(0u) : C_DIM, -1, ICON_AUTO);
    draw_column(1, "OUT", N_MOUT[song.g[G_MIDI] & 1], "", VAL(1u), -1, ICON_AUTO);
    param_format(&GP[G_BEND], song.g[G_BEND], val, &u);
    draw_column(2, "BEND", val, u, VAL(2u), -1, ICON_AUTO);
    draw_column(3, "DRMAP", N_DRMAP[song.g[G_DRMAP] & 1], "", VAL(3u), -1, ICON_AUTO);
    return;
}
/* a code of the pedal map or the remote: OFF, C0..C127, N1..N127 as one knob (UX Expert 2026-12-05: CODE) */
UI_SMALL static uint32_t lnp_code_step(uint32_t c, int32_t steps)
{
    int32_t k = c == LNP_PED_OFF ? 0 : c < 128u ? (int32_t)c + 1 : (int32_t)c;   /* (a NOTE n is 128 + n: itself) */
    k = clamp(k + steps, 0, 255);
    return k == 0 ? LNP_PED_OFF : k <= 128 ? (uint32_t)k - 1u : (uint32_t)k;
}
/* the same, a step at a time, past the codes busy() says are taken (QA C10-1: as LEARN, "a code already used is
 * refused"); none free that way: where it was */
UI_SMALL static uint32_t lnp_code_walk(uint32_t c, int32_t steps, int (*busy)(uint32_t))
{
    int32_t d = steps < 0 ? -1 : 1, n = steps < 0 ? -steps : steps;
    while (n--) {
        uint32_t k = c, t = 0;
        do
            k = lnp_code_step(k, d);
        while (k != LNP_PED_OFF && busy(k) && ++t < 256u);
        if (k != LNP_PED_OFF && busy(k))
            break;
        if (k == c)
            break;
        c = k;
    }
    return c;
}
UI_SMALL static void lnp_code_lbl(char *b, uint32_t c)  /* "C102", "N36", "OFF" */
{
    if (c == LNP_PED_OFF || c == 128u) {
        str_cpy(b, "OFF", 4);
        return;
    }
    b[0] = c < 128u ? 'C' : 'N';
    fmt_int(b + 1, (int32_t)(c & 0x7Fu));
}
UI_SMALL static void lnp_cols_ped(void)
{
    char val[16];
    uint32_t m = lnp_ped[lnp_pact];
    draw_column(0, "ACT", lnp_pact == LNP_PA_MUTE ? "DRMUTE" : lnp_pact == LNP_PA_MALL ? "ALLMUT" : LNP_PAN[lnp_pact], "",
                VAL(0u), -1, ICON_AUTO);                 /* (2.1, QA M21-16: whole in 6 letters, not "DR MUT", "ALL MU";
                                                          * the list says them whole) */
    lnp_code_lbl(val, m);
    draw_column(1, "CODE", val, "", VAL(1u), -1, ICON_AUTO);
    draw_column(2, "TAP", LNP_TAP8() ? "8THS" : "BEAT", "", VAL(2u), -1, ICON_AUTO);   /* (1.0.1: 6/8, 12/8 by */
    lnp_act_cols(3);                                                                    /* eighths; REC's too) */
    return;
}
UI_SMALL static void lnp_cols_lib(void)
{
    char val[16];
    int used = lnp_used(lnp_slot);
    lnp_slot_label(val, lnp_slot);
    draw_column(0, "BANK", val, "", VAL(0u), (int32_t)lnp_slot * 1000 / (int32_t)(LNP_SONGS - 1u), ICON_SAVE);   /* (2.1,
                                                         * UX: BANK B01, was SLOT; SLOT's icon kept) */
    (void)used;
    lnp_act_cols(1);
}
UI_SMALL static void lnp_columns(uint32_t g)
{
    if (!LNP_SEQ_UI && lnp_pon_on()) {                   /* (1.4.1) PUT ON: KNOB 1 the track */
        lnp_pon_cols();
        return;
    }
    if (LNP_SCNPG(g)) {
        lnp_cols_scn(g);
        return;
    }
    switch (g) {
    case GR_LGRV: lnp_cols_grv(); break;
    case GR_LPAT: lnp_cols_pat(); break;
    case GR_LPBK: lnp_cols_pbk(); break;
    case GR_LSET: lnp_cols_set(); break;
    case GR_LSONG: lnp_cols_song(); break;
    case GR_LNAME: lnp_cols_name(); break;
    case GR_LSND: lnp_cols_snd(); break;
    case GR_LMIDI: lnp_cols_midi(); break;
    case GR_LPLAY: {                                     /* (v0.3) QUANT, COUNT IN; DUCK (MASTER's, a setting of the unit) */
        char v[8];
        draw_column(0, "QUANT", LNP_QN[lnp_quant & 3u], "", VAL(0u), -1, ICON_AUTO);
        draw_column(1, "COUNT", lnp_cin ? "1 BAR" : "OFF", "", VAL(1u), -1, ICON_AUTO);
        if (LNP_PARTS_KEEP)                          /* (1.1, Jim 2026-12-11: no parts; their tests keep them) */
            draw_column(2, "PARTS", lnp_parts_on ? "ON" : "OFF", "", VAL(2u), -1, ICON_AUTO);
#if LNP_LOAD
        else
            draw_column(2, "NOTES", LNP_LD_NAME[lnp_ld_mode], "", VAL(2u), -1, ICON_AUTO);   /* (2.7) lnp_load.h */
#else
        else
            draw_column(2, "", "", "", C_DIM, -1, ICON_AUTO);
#endif
        lnp_pct1(v, song.g[G_DUCK]);   /* (a decimal: every step seen, Jim J1) */
        draw_column(3, "DUCK", v, "%", VAL(3u), song.g[G_DUCK] * 1000 / 127, ICON_AUTO);
        break;
    }
    case GR_LSETUP: {
        static const char *const MD[3] = {"ABS", "REL64", "REL2C"};
        draw_column(0, "KNOBS", MD[lnp_rmode % 3u], "", VAL(0u), -1, ICON_AUTO);   /* (the remote's, UX Expert) */
        draw_column(1, "SAVING", lnp_asoff ? "MANUAL" : "AUTO", "", VAL(1u), -1, ICON_AUTO);   /* (2.4, Jim; 1.1-2.0: NAMES) */
        lnp_act_cols(3);                                 /* (KNOB 4: CALIB, WHEELS, FACTORY) */
        draw_column(2, "TIPS", lnp_tips ? "ON" : "OFF", "", VAL(2u), -1, ICON_AUTO);   /* (1.0: STAGE's tips) */
    }
        break;
    case GR_LVEL: {                                      /* (1.1, Jim) CURVE, MIN, MAX (lnp_vel.h) */
        char a[8], b[8];
        fmt_int(a, vel_min), fmt_int(b, vel_max);
        draw_column(0, "CURVE", VC_NAME[vel_curve % VC_N], "", VAL(0u), -1, ICON_AUTO);
        draw_column(1, vel_curve == VC_FIXED ? "VALUE" : "MIN", a, "", VAL(1u), vel_min * 1000 / 127, ICON_AUTO);
        draw_column(2, "MAX", b, "", vel_curve == VC_FIXED ? C_DIM : VAL(2u), vel_max * 1000 / 127, ICON_AUTO);
        draw_column(3, "ENGINE", lnp_eng_col(lnp_vel_name(vel_ed)), "", VAL(3u), -1, ICON_AUTO);   /* (1.2, Jim) */
        break;
    }
    case GR_LSET2: {                                     /* (1.0) LIGHTS, OUTPUT, LOWCUT, USB AUDIO */
        static const char *const LN[LIGHTS_N] = {"OFF", "LOW", "MID", "HIGH"};
        draw_column(0, "LIGHTS", LN[lights_lvl % LIGHTS_N], "", VAL(0u), -1, ICON_AUTO);
        draw_column(1, "OUTPUT", fx_mono ? "MONO" : "STEREO", "", VAL(1u), -1, ICON_AUTO);
        draw_column(2, "LOWCUT", settings.lowcut ? "ON" : "OFF", "", VAL(2u), -1, ICON_AUTO);
        draw_column(3, "USB", usb_full ? "FULL" : "MASTER", "", VAL(3u), -1, ICON_AUTO);
        break;
    }
    case GR_LUSB: {                                      /* (2.7) KNOB 1: 44.1, 48, AUTO */
        static const char *const UR[3] = {"AUTO", "44.1", "48"};
        draw_column(0, "RATE", UR[usb_rate % 3u], "", VAL(0u), -1, ICON_AUTO);
        draw_column(1, "", "", "", C_DIM, -1, ICON_AUTO);
        draw_column(2, "", "", "", C_DIM, -1, ICON_AUTO);
        draw_column(3, "", "", "", C_DIM, -1, ICON_AUTO);
        break;
    }
    case GR_LPED: lnp_cols_ped(); break;
    case GR_LRMT: lnp_cols_rmt(g); break;
    case GR_LINFO:
    case GR_LMAP: {
        uint32_t c, done = BOARD_SMK37 ? 8u : 0u;        /* (1.0, Jim on the Pro: each column drawn once, no blank first:
                                                          * INFO blinked. KNOB 4: the SMK-37 only, lnp_act_cols) */
        lnp_act_cols(3);                                 /* (BUTTON MAP: KNOB 4 LEARN, INIT; INFO: GUIDE, the SMK-37) */
#if BOARD_SMK37
        if (g == GR_LMAP) {                              /* (0.9.1) what < > do (lnp_smk_poll) */
            static const char *const LR[4] = {"AUTO", "BANKS", "PAGES", "OFF"};
            draw_column(0, "< >", LR[LNP_R0_LR(lnp_set.rsv[0])], "", VAL(0u), -1, ICON_NONE);
            draw_column(1, "MODE", lnp_ctl_want ? "CONTROL" : "SYNTH", "", VAL(1u), -1, ICON_NONE);   /* (2.0, lnp_ctl.c) */
            draw_column(2, "KNOBS", lnp_ctl_abs ? "ABS" : "REL", "", VAL(2u), -1, ICON_NONE);   /* (2.4: CONTROL's knobs, REL
                                                          * for a LIVEnPERF, ABS for a DAW: lnp_ctl.c) */
            done |= 7u;
        }
#endif
        if (g == GR_LINFO) {                             /* (the GLO review: the CPU; no USB host: its state. 1.0: here,
                                                          * SETUP's KNOB 3 is TIPS) */
            char v[8];
            if (usb.config)
                fmt_int(v, (int32_t)(song.cpu_q8 * 100u / 256u));
            else
                str_cpy(v, !usb.up ? "OFF" : usb.setups ? "ENUM" : usb.sof_seen ? "BUS" : "WAIT", sizeof v);
            draw_column(2, usb.config ? "CPU" : "USB", v, usb.config ? "%" : "", C_HI, -1, ICON_AUTO);
            fmt_int(v, song.batt_raw);                  /* (1.0, Jim 2026-12-09: the discharge test, as read: the
                                                          * battery's ADC, smoothed; the minutes since power-on) */
#if LNP_BT_N && !LNP_TEST
            {                                            /* (1.0: measured, the percent and the time left instead) */
                int32_t pc = lnp_bt_text(v);
                draw_column(1, "LEFT", pc < 0 ? "--" : v, "", C_HI, -1, ICON_NONE);
                fmt_int(v, pc < 0 ? 0 : pc);
                draw_column(0, "BATT", pc < 0 ? "USB" : v, pc < 0 ? "" : "%", C_HI, -1, ICON_NONE);
            }
#else
            draw_column(0, "BATT", v, "", C_HI, -1, ICON_NONE);
#endif
#if LNP_BL
            draw_column(1, "LOG", lnp_bl_on ? "ON" : "OFF", "", lnp_bl_on ? C_HI : C_DIM, -1, ICON_NONE);   /* (0.9.1) */
#elif LNP_BT_N && !LNP_TEST
#else
            fmt_int(v, (int32_t)(fm1_ms / 60000u));
            draw_column(1, "ON", v, "MIN", C_HI, -1, ICON_NONE);
#endif
            done |= 7u;
        }
        for (c = 0; c < 4u; c++)
            if (!((done >> c) & 1u))
                draw_column(c, "", "", "", C_DIM, -1, ICON_AUTO);
        break;
    }
#if LNP_FADERS
    case GR_LFAD: lnp_cols_fad(); break;
#endif
#if BOARD_SMK37
    case GR_LAT: lnp_cols_at(); break;
#endif
    case GR_LLANG: lnp_cols_lang(); break;
    case GR_LMCH: lnp_cols_mch(); break;
    case GR_LTCH: lnp_cols_tch(); break;
    case GR_LLIB: lnp_cols_lib(); break;
    default: break;
    }
}

/* one detent arms a GO, a second one within ~1.5 s acts (as SAVE > USER) */
/* (1.4.3, QA navigation NV-01, A1-A3, decided by the coordinator) a question armed: where (lnp_arm_where) and on what
 * row (lnp_arm_row) it was asked; anything else and it is gone (lnp_arm_poll), its timeout too (lnp_on_arm_out) */
static uint32_t lnp_arm_where(void);
static uint32_t lnp_arm_row(void);
static void lnp_arm_obj(char *b);
UI_SMALL static int lnp_armed(uint32_t id, const char *what)
{
    if (lnp_audio_busy() && id >= 0xD0u && ((0xCDCu >> (id - 0xD0u)) & 1u)) {   /* (robustness 2: ERASE, SAVE, SAVE NAME,
                                                          * STORE, CLEAR, SAVE / CLEAR GROOVE write the flash, whose
                                                          * erase silences the sound ~50 ms: stopped only) */
        ui.arm = 0;
        ui_message("STOP TO SAVE");
        return 0;
    }
    if (ui.arm != id) {
        char m[48], o[12];
        uint32_t n;
        ui.arm = (uint8_t)id;
        ui.arm_t = UI_ARM_T;
        lnp_arm_obj(o);                                  /* (A3: the question names what it does it to) */
        str_cpy(m, LNP_AGAIN, sizeof m);
        n = str_len(m);
        str_cpy(m + n, what, sizeof m - n);
        if (o[0])
            n = str_len(m), str_cpy(m + n, " ", sizeof m - n), n++, str_cpy(m + n, o, sizeof m - n);
        ui_say(str_len(m) < sizeof ui.msg || memcmp(m, "SAVE ", 5) ? m : m + 5, "");   /* (too long: "AGAIN: ERASE ..."
                                                         * without SAVE; Auditor N2: only where it starts so) */
        lnp_arm_at = lnp_arm_where(), lnp_arm_ob = lnp_arm_row();
        return 0;
    }
    ui.arm = 0;
    return 1;
}
/* (1.4.3, QA QW-E2 / E3) a question armed and the page left (HOME, another page, the same one entered again): not
 * armed any more, its message gone with it; KNOB 4 on the page's first action (lnp_acts) */
UI_SMALL static void lnp_disarm(void)
{
    if (ui.arm)
        ui.arm = 0, ui.arm_t = 0, ui.msg_t = 0;
}
static uint32_t lnp_arm_out_t;                          /* (2.4, QA 12) when a KNOB 4 question ran out ((ms | 1), 0: none) */
UI_SMALL static void lnp_on_page(void)
{
    lnp_act_pg = 0xFFu, lnp_play_k = 0;
    lnp_arm_out_t = 0;                                   /* (2.5, Auditor L-5: that page's question, not this one's) */
    lnp_disarm();
}
UI_SMALL static void lnp_on_arm_out(uint32_t id)         /* (ui_draw.c ui_timers) the question not answered in time */
{
    if ((id & 0xF0u) == 0xD0u)                           /* (A2: KNOB 4 on the page's first action again, as after */
        lnp_act = 0, ui.force = 1, lnp_arm_out_t = fm1_ms | 1u;   /* leaving; not SLOOP's knob arms, 0xE0..) */
    lnp_fac_hold = 0;
}

/* SAVE is the one "do it" (Jim, 2026-12-04): the knobs only pick. Where a page has something to do, KNOB 4 is ACTION
 * (ENTER first where there is a level below) and SAVE runs it; then ACTION is the first again. What erases or
 * overwrites asks for SAVE twice (lnp_armed). Each action: its name << 3 | the knob code that does it (0: ENTER) */
enum { LA_ENTER, LA_GO, LA_REMOVE, LA_LOAD, LA_SAVE, LA_ERASE, LA_TO, LA_STORE, LA_CLEAR, LA_UNDO, LA_LEARN, LA_INIT,
       LA_CLRPAT, LA_NEW, LA_DEL, LA_CHANGE, LA_CALIB, LA_FACTORY, LA_GUIDE, LA_EDIT, LA_NAME, LA_ENTRY, LA_SEND, LA_USE, LA_FAV, LA_PUT, LA_WHEELS,
       LA_NONE };
static const char *const LNP_AN[] = {"ENTER", "GO", "REMOVE", "LOAD", "STORE", "ERASE", "TO", "STORE", "CLEAR", "UNDO",
                                     "LEARN", "INIT", "CLR PAT", "NEW", "DEL", "CHANGE", "CALIB", "FACTORY", "GUIDE", "EDIT",
                                     "NAME", "ENTRY", "SEND", "PUT IN", "FAV", "PUT", "WHEELS", ""};   /* (2.1, UX: PRESETS' USE is
                                                         * PUT IN, it opens PUT IN BANK) */
#define LA(n, s) ((uint8_t)((n) << 3 | (s)))
#define GR_TOOLS 0xFEu                                   /* (SLOOP's TOOLS has no graph of its own) */
#define GR_UNAME 0xFDu                                   /* (1.0) USER's NAME: the slot's name under edit */
#define GR_USEND 0xFCu                                   /* (1.4) USER's SEND TO: where its sound goes */
#define GR_UNEW 0xFBu                                    /* (1.4) USER's NEW: the new sound's engine */
#define GR_BRWF 0xFAu                                    /* (1.4.1) BROWSE on a factory sound */
#define GR_BRWU 0xF9u                                    /*         on an own (user) sound */
#define GR_BRWN 0xF8u                                    /*         on the NEW row */
#define GR_BRWP 0xF7u                                    /*         on the NEW row, a NEW sound edited not saved yet */
#define GR_BRW0 0xF6u                                    /*         no row (no table entry: no action) */
#define GR_PON 0xF5u                                     /* (1.4.1) PUT ON: the track that plays the sound */
typedef struct {
    uint8_t g, dead, n, a[6];                            /* dead: bit c, KNOB c+1 did an action (now nothing) */
} lnp_acts_t;
static const lnp_acts_t LNP_ACTS[] = {
    {GR_LSET, 0, 2, {LA(LA_LOAD, 0), LA(LA_REMOVE, 4)}},   /* (1.2.1: no CHANGE, the picker adds; 2.1, Jim: SAVE is LOAD,
                                                         * lnp_level_down, the list stays; no ENTER, no GO) */
    {GR_LLIB, 6, 4, {LA(LA_ENTER, 0), LA(LA_LOAD, 1), LA(LA_SAVE, 3), LA(LA_ERASE, 2)}},
    {GR_LNAME, 0, 2, {LA(LA_ENTER, 0), LA(LA_DEL, 5)}},
    {GR_LSND, 0, 6, {LA(LA_ENTER, 0), LA(LA_TO, 1), LA(LA_STORE, 5), LA(LA_CLEAR, 3), LA(LA_INIT, 6), LA(LA_ENTRY, 4)}},
                                                         /* (1.1, Jim: ENTRY, the sound's NOW or BAR) */
    {GR_LSCN2, 0, 2, {LA(LA_ENTER, 0), LA(LA_ERASE, 3)}},
    {GR_LGRV, 0, 3, {LA(LA_NONE, 0), LA(LA_SAVE, 2), LA(LA_CLEAR, 3)}},   /* (2.3, UX D5: no ENTER, no LOAD; none
                                                         * first: SAVE tapped says HOLD SAVE TO SAVE) */
    {GR_LPAT, 0, 2, {LA(LA_UNDO, 4), LA(LA_CLEAR, 5)}},
    {GR_LPBK, 0, 1, {LA(LA_DEL, 5)}},
    {GR_LPED, 0, 1, {LA(LA_LEARN, 3)}},
    {GR_LRMT, 0, 2, {LA(LA_LEARN, 3), LA(LA_INIT, 2)}},
    {GR_BRWF, 0, 2, {LA(LA_USE, 0), LA(LA_FAV, 0)}},  /* (1.4.1, Jim: BROWSE, LIBRARY and USER as one) */
    {GR_BRWU, 0, 6, {LA(LA_USE, 0), LA(LA_FAV, 0), LA(LA_EDIT, 0), LA(LA_SAVE, 0), LA(LA_NAME, 0), LA(LA_ERASE, 0)}},
    {GR_BRWN, 0, 1, {LA(LA_NEW, 0)}},
    {GR_BRWP, 0, 2, {LA(LA_SAVE, 0), LA(LA_NEW, 0)}},
    {GR_UNAME, 0, 2, {LA(LA_SAVE, 0), LA(LA_DEL, 0)}},
    {GR_USEND, 0, 1, {LA(LA_SEND, 0)}},
    {GR_PON, 0, 1, {LA(LA_PUT, 0)}},
    {GR_UNEW, 0, 1, {LA(LA_NEW, 0)}},
#if BOARD_SMK37
    {GR_LSETUP, 0, 3, {LA(LA_CALIB, 4), LA(LA_WHEELS, 6), LA(LA_FACTORY, 5)}},   /* (2.4, Jim: the wheels alone) */
#else
    {GR_LSETUP, 0, 2, {LA(LA_CALIB, 4), LA(LA_FACTORY, 5)}},
#endif
#if BOARD_SMK37
    {GR_LMAP, 0, 2, {LA(LA_LEARN, 4), LA(LA_INIT, 5)}},
    {GR_LINFO, 0, 1, {LA(LA_GUIDE, 4)}},
#endif
};
static char lnp_char_step(char ch, int32_t steps);
/* (1.0, Jim 2026-12-09) USER > NAME: the slot's name edited as a song's (KNOB 2 the letter's place, KNOB 3 the letter,
 * KNOB 4 SAVE or DEL); SAVE writes it, HOME leaves it as it was. Only while BROWSE is the page shown (1.4.1) */
UI_SMALL static int lnp_urn_on(void)
{
    if (lnp_urn && (ui.page != lnp_urn_pg || ui.home || ui.menu || lnp_stage || cur_page()->graph != GR_BROWSE))
        lnp_urn = 0;
    return lnp_urn != 0;
}
UI_SMALL static uint32_t lnp_usub_on(void)              /* (1.4) SEND TO (1) or NEW (2), while BROWSE is shown */
{
    if (lnp_usub && (ui.page != lnp_usub_pg || ui.home || ui.menu || lnp_stage || cur_page()->graph != GR_BROWSE))
        lnp_usub = 0;
    return lnp_usub;
}
UI_SMALL static uint32_t lnp_ufree(void);
UI_SMALL static const char *lnp_u_kind(uint32_t kind)          /* a kind's tag: 0 "----" (not known), 1 + BK_* */
{
    return kind && kind <= 8u ? BANK_KIND[kind - 1u] : "----";
}
static void lnp_u_new(uint32_t k, uint32_t e);
static void lnp_bun_tried(void);
UI_SMALL static int lnp_ldst_txt(char *v);
UI_SMALL static void lnp_new_step(int32_t s)            /* (1.1) NEW SOUND's engine (1.4: KNOB 1 on its screen) */
{
    uint32_t i = eng_ord(lnp_new_eng());             /* (2.6: engines.c ENG_ORDER, round) */
    for (; s; s += s < 0 ? 1 : -1)
        if ((i = eng_ord_next((int32_t)i, s < 0 ? -1 : 1)) >= NORDER)
            i = eng_ord_next(s < 0 ? (int32_t)NORDER : -1, s < 0 ? -1 : 1);
    lnp_new_e = ENG_ORDER[i];
}
UI_SMALL static void lnp_u_new(uint32_t k, uint32_t e)  /* (1.1) NEW SOUND in slot k: engine e's INIT, then EDIT */
{
    lnp_bun_tried();
    set_engine_of(TSEL, e);
    apply_preset_to(TSEL, eng_init_pi(e));
    lnp_uedit = (uint16_t)(k + 1u), open_family(FAM_EDIT);
    ui_say("NEW PRESET ", ENGINES[e]->name);
}
UI_SMALL static void lnp_urn_start(uint32_t k)
{
    uint32_t i;
    if (!up_used(k)) {
        ui_message("EMPTY SLOT");
        return;
    }
    memset(lnp_urn_nm, ' ', 12);
    lnp_urn_nm[12] = 0;
    up_name(k, lnp_urn_nm);
    for (i = 0; i < 12u; i++)                            /* (a letter the knob has not: a space) */
        if (!lnp_urn_nm[i] || LNP_CHARS[lnp_char_at(lnp_urn_nm[i])] != lnp_urn_nm[i])
            lnp_urn_nm[i] = ' ';
    lnp_urn = (uint16_t)(k + 1u), lnp_urn_pg = (uint8_t)ui.page, lnp_urn_pos = 0, lnp_act = 0;
    lnp_urn_k = (uint8_t)up_kind(k);                     /* (1.4: its kind, KNOB 1) */
}
UI_SMALL static void lnp_urn_save(void)
{
    up_crec_t r;
    uint32_t k = lnp_urn - 1u, n = 12;
    while (n && lnp_urn_nm[n - 1u] == ' ')
        n--;
    if (!n) {
        ui_message("NAME IS EMPTY");
        return;
    }
    if (lnp_audio_busy()) {                              /* (2.3: COUNT IN, WAIT 1 too) */
        ui_message("STOP TO SAVE");
        return;
    }
    r = *up_crec(k);
    memset(r.name, 0, sizeof r.name);
    memcpy(r.name, lnp_urn_nm, n);
    r.kind = (uint8_t)(lnp_urn_k | (r.kind & UP_KIND_FL));   /* (1.4: and its kind; 2.6.1, QA S27-08: the record's marks
                                                          * stays: without it a J- engine's own values read as 2.5's) */
    lnp_urn = 0, lnp_act = 0;
    ui_message(up_putc(k, &r) ? "SAVE FAILED" : "NAME SAVED");
}
UI_SMALL static void lnp_urn_knob(uint32_t slot, int32_t steps)
{
    if (slot == 0u)                                      /* (1.4, Jim) KNOB 1: its kind, ---- (not known), BASS .. FX */
        lnp_urn_k = (uint8_t)(((int32_t)lnp_urn_k + steps % 9 + 9) % 9);
    else if (slot == 1u)
        lnp_urn_pos = (uint8_t)clamp((int32_t)lnp_urn_pos + steps, 0, 11);
    else if (slot == 2u)
        lnp_urn_nm[lnp_urn_pos] = lnp_char_step(lnp_urn_nm[lnp_urn_pos], steps);
    ui.force = 1;
}
UI_SMALL static void lnp_urn_graph(void);
UI_SMALL static void lnp_urn_graph(void)                 /* the name, as NAME draws a song's */
{
    char t[5];
    uint32_t i, x = 12;
    for (i = 0; i < 12u; i++, x += 18u) {
        char c[2] = {lnp_urn_nm[i], 0};
        if (i == lnp_urn_pos)
            cv_rect((int32_t)x - 1, 40, 18, 3, C_WHITE);
        if (c[0] != ' ')
            cv_text((int32_t)x + (18 - (int32_t)text_w(&FONT_L, c)) / 2 - 1, 4, &FONT_L, c, i == lnp_urn_pos ? C_WHITE : C_HI);
        else
            cv_rect((int32_t)x + 5, 34, 6, 2, C_DIM);
    }
    up_slot_label(t, lnp_urn - 1u);
    cv_text(14, 60, &FONT_S, "NAME OF", C_DIM);
    cv_text(70, 60, &FONT_S, t, C_HI);
}
UI_SMALL static void lnp_urn_cols(void)
{
    char v[4], c[4] = {lnp_urn_nm[lnp_urn_pos], 0, 0, 0};
    draw_column(0, "TYPE", lnp_u_kind(lnp_urn_k), "", VAL(0u), -1, ICON_AUTO);   /* (1.4) */
    fmt_int(v, (int32_t)lnp_urn_pos + 1);
    draw_column(1, "POS", v, "/12", VAL(1u), -1, ICON_AUTO);
    if (c[0] == ' ')
        str_cpy(c, "SPC", sizeof c);
    draw_column(2, "CHAR", c, "", VAL(2u), -1, ICON_AUTO);
}
static void lnp_open_graph(uint32_t g);
UI_SMALL static const lnp_acts_t *lnp_acts(void);
UI_SMALL static void lnp_urn_cols(void);
/* (1.4.1, Jim 2026-12-13; UX Expert's BROWSE) LIBRARY and USER as one page: the favourites first, then the user's own
 * sounds, then the factory's. KNOB 1 walks it, the row heard at once on the track (no audition apart); KNOB 2 TYPE (ALL,
 * FAV, USER, BASS .. FX, ---- the own ones of no kind), KNOB 3 the engine, both at once; KNOB 4 what SAVE does with the
 * row: USE (SEND TO), FAV, and on an own sound EDIT SAVE NAME ERASE. A row is its place v: 0 the NEW row (TYPE USER),
 * 1 + n favourite n, LNP_BO + k user slot k, LNP_BF + p the factory list's place p (ui.c bank_list) */
#define LNP_BO (1u + FAV_N)
#define LNP_BF (LNP_BO + UP_SLOTS)
#define LNP_BN (LNP_BF + NBANK)
#define LNP_BNONE 0xFFFFu
static uint16_t lnp_bsel = LNP_BN, lnp_bnew;             /* the row selected; a NEW sound edited, not saved: its slot + 1 */
static uint8_t lnp_bkeep;                                /* BROWSE opened back from EDIT: placed already */
static uint16_t lnp_bfb[FAV_N];                          /* the favourites as fav_list has them: 0x8000 | user slot, or */
static uint32_t lnp_bnf;                                 /* the factory list's place */
UI_SMALL static void lnp_bprep(void)
{
    uint32_t i, f;
    if (!bank_ready)
        bank_resolve();
    for (i = lnp_bnf = 0; i < FAV_N; i++) {
        f = fav[i];
        if (f == FAV_NONE)
            continue;
        if (f & FAV_USER) {
            if (up_used(f & 0x7FFFu))
                lnp_bfb[lnp_bnf++] = (uint16_t)(0x8000u | (f & 0x7FFFu));
        } else if (f < NBANK && bank_pos[f] != BANK_NONE) {
            lnp_bfb[lnp_bnf++] = bank_pos[f];
        }
    }
}
UI_SMALL static uint32_t lnp_bsid(uint32_t v)            /* row v's sound: 0x8000 | slot, the factory place; NEW: none */
{
    return !v || v >= LNP_BN ? LNP_BNONE : v < LNP_BO ? lnp_bfb[(v - 1u) % FAV_N] : v < LNP_BF ? 0x8000u | (v - LNP_BO)
                                                                                               : v - LNP_BF;
}
UI_SMALL static uint32_t lnp_beng(uint32_t s)
{
    return s & 0x8000u ? up_eng(up_crec(s & 0x7FFFu)) : BANK[bank_list[s % NBANK]].e;
}
UI_SMALL static int lnp_bok(uint32_t v)                  /* row v shown (TYPE, ENGINE) */
{
    uint32_t t = lnp_btype, kd;
    if (!v)
        return t == 2u;
    if (v < LNP_BO) {
        if (t > 1u || v - 1u >= lnp_bnf)
            return 0;
    } else if (v < LNP_BF) {
        if (t == 1u || !up_used(v - LNP_BO))
            return 0;
        kd = up_kind(v - LNP_BO);                        /* (2.6.1: without the record's mark) */
        if (t >= 3u && kd != (t == 11u ? 0u : t - 2u))
            return 0;
    } else if (v >= LNP_BN || v - LNP_BF >= bank_n || (t && (t < 3u || t > 10u || BANK[bank_list[v - LNP_BF]].kind != t - 3u))) {
        return 0;
    }
    return !lnp_lib_eng || lnp_beng(lnp_bsid(v)) == lnp_lib_eng - 1u;
}
UI_SMALL static uint32_t lnp_bnext(int32_t v, int32_t d) /* the next row shown after v, d +-1 (v -1: the first); LNP_BN none */
{
    for (v += d; v >= 0 && v < (int32_t)LNP_BN; v += d)
        if (lnp_bok((uint32_t)v))
            return (uint32_t)v;
    return LNP_BN;
}
UI_SMALL static uint32_t lnp_bcount(uint32_t *rank)      /* the rows shown; *rank: the selected one's place */
{
    uint32_t v, n = 0;
    *rank = 0;
    for (v = 0; v < LNP_BN; v++)
        if (lnp_bok(v))
            *rank += v < lnp_bsel, n++;
    return n;
}
UI_SMALL static uint32_t lnp_btsid(void)                 /* the track's sound, as lnp_bsid; none: the drum track */
{
    uint32_t i, u = user_of(TSEL), s = LNP_BNONE;
    if (is_drum(TSEL))
        return s;
    if (u < UP_SLOTS)
        return 0x8000u | u;
    for (i = 0; i < bank_n; i++)                         /* (as base_pos) */
        if (BANK[bank_list[i]].e == TSEL->eng_req && bank_pi[bank_list[i]] == TSEL->preset)
            s = i;
    return s;
}
UI_SMALL static uint32_t lnp_btv(void)                   /* the row of the track's sound shown (the favourite it came from
                                                          * first); LNP_BN: none */
{
    uint32_t s = lnp_btsid(), v, n;
    if (s == LNP_BNONE)
        return LNP_BN;
    if (fav_at >= 0 && (uint32_t)fav_at < lnp_bnf && lnp_bfb[fav_at] == s && lnp_bok(1u + (uint32_t)fav_at))
        return 1u + (uint32_t)fav_at;
    v = s & 0x8000u ? LNP_BO + (s & 0x7FFFu) : LNP_BF + s;
    for (n = 0; !lnp_bok(v) && n < lnp_bnf; n++)
        if (lnp_bfb[n] == s)
            v = 1u + n;
    return lnp_bok(v) ? v : LNP_BN;
}
/* (2.2, Jim on the Elite) a row of another engine heard on ALL PRESETS: the base's "ENGINE <name>" notice (select_engine)
 * not said, the ENGINE column beside the row names it; a notice already up stays */
UI_SMALL static void lnp_bgo_quiet(uint32_t n)
{
    char m[sizeof ui.msg];
    uint8_t mt = ui.msg_t;
    str_cpy(m, ui.msg, sizeof m);
    preset_go(n);
    if (ui.msg_t && !str_eq(ui.msg, m) && !memcmp(ui.msg, "ENGINE ", 7))
        str_cpy(ui.msg, m, sizeof ui.msg), ui.msg_t = mt;
}
UI_SMALL static void lnp_bgo(uint32_t v, int load)       /* row v selected; heard (load), if the track has not it already */
{
    const lnp_acts_t *t;
    lnp_bsel = (uint16_t)v;
    if (load && v && v < LNP_BN && !is_drum(TSEL) && ((lnp_smp_sub >> song.sel) & 1u))
        lnp_smp_unsub(song.sel);                         /* (2.2, QA L21-01's edge: a row heard over a SAMPLE sound
                                                         * played as TINE EP is the track's sound now, FM6's TINE EP itself
                                                         * too (the track has it: nothing loaded), and the notice goes with
                                                         * the old row; a SAMPLE row without its set: said again,
                                                         * lnp_smp_fb) */
    if (load && v && v < LNP_BN && !is_drum(TSEL) && lnp_btsid() != lnp_bsid(v)) {
        lnp_bun_tried();
        if (v < LNP_BO) {
            lnp_bgo_quiet(v - 1u);
        } else if (v < LNP_BF) {
            fav_at = -1;
            up_load(v - LNP_BO);
        } else {
            lnp_bgo_quiet(lnp_bnf + v - LNP_BF);
        }
    } else if (v && v < LNP_BN) {
        fav_at = (int8_t)(v < LNP_BO ? (int32_t)v - 1 : -1);
    }
    lnp_lib_pos = (uint16_t)(v + 1u), lnp_lib_trk = (uint8_t)song.sel, lnp_lib_song = (uint8_t)lnp_cur;   /* (back on
                                                          * BROWSE: here again, lnp_brw_poll) */
    ui.arm = 0;
    ui.force = 1;
    if ((t = lnp_acts()) != 0 && lnp_act >= t->n)        /* (another kind of row: its first action) */
        lnp_act = 0;
}
UI_SMALL static uint32_t lnp_user_in(uint32_t k, uint32_t skip)   /* (1.4.1) how many songs have USER slot k in a place
                                                          * (2.1: but song skip, STORE's question) */
{
    uint32_t i, n, c = 0;
    for (i = 0; i < LNP_SONGS; i++) {
        const lnp_csong_t *s = lnp_csong(i);
        const lnp_pl5_t *q = ((const lnp_c5song_t *)s)->pl;   /* (2.0: v5 by record, as stored) */
        for (n = 0; i != skip && lnp_used(i) && n < LNP_SNDS; n++)
            if (s->ver == LNP_VER5 ? (q[n].f & LNP_F5_KIND) == 1u && (q[n].rhi & 0x80u) &&
                                         ((uint32_t)q[n].rlo | (q[n].rhi & 0x7Fu) << 8) == k + 1u
                                   : (s->plc[n].kind & LNP_PL_KIND) == LNP_SND_PART &&
                                         s->plc[n].ulo + 256u * s->plc[n].uhi == k + 1u) {
                c++;
                break;
            }
    }
    return c;
}
UI_SMALL static uint32_t lnp_user_songs(uint32_t k) { return lnp_user_in(k, LNP_SONGS); }
UI_SMALL static void lnp_bfix(int first)                 /* the row selected no longer shown (a filter, ERASE, NAME's kind,
                                                          * FAV): the first one (a filter) or the nearest, heard */
{
    uint32_t v = lnp_bsel;
    if (v < LNP_BN && lnp_bok(v))
        return;
    if (first && (v = lnp_btv()) < LNP_BN) {             /* (a filter: the track's sound, when shown; UX Expert 1.4.1) */
        lnp_bgo(v, 0);
        return;
    }
    if (first || lnp_bsel >= LNP_BN)
        v = lnp_bnext(-1, 1);
    else if ((v = lnp_bnext((int32_t)lnp_bsel, 1)) >= LNP_BN)
        v = lnp_bnext((int32_t)lnp_bsel, -1);
    if (v < LNP_BN)
        lnp_bgo(v, 1);
    else
        lnp_bsel = LNP_BN;
}
/* (1.4.3, QA QW-E4, decided by the coordinator) BROWSE tries its rows on the track; HOME takes back the sound the track
 * had when BROWSE was entered (its values, edits too; the favourite it came from), so the song is as it was. USE / SAVE
 * (PUT ON, SEND TO, a SAVE into USER) keep the one tried: what is kept then is the one HOME goes back to */
static struct {
    uint8_t on, t, eng, preset;
    uint8_t cur;                                         /* (2.1, QA fuzz) the bank it was taken in */
    uint8_t tried;                                       /* (2.4, QA Web G-1) a row loaded over it since */
    uint8_t dirty;                                       /* (2.5, QA Web S-8) the bank's sounds were unsaved then */
    uint16_t user;
    int8_t fav;
    int16_t p[P_NALL];
} lnp_bun;
UI_SMALL static void lnp_bun_take(void)
{
    const track_t *t = TSEL;
    lnp_bun.on = (uint8_t)!is_drum(t), lnp_bun.tried = 0;
    lnp_bun.t = (uint8_t)song.sel, lnp_bun.eng = t->eng_req, lnp_bun.preset = t->preset, lnp_bun.user = t->user;
    lnp_bun.fav = fav_at;
    lnp_bun.cur = lnp_cur;
    memcpy(lnp_bun.p, t->p, sizeof lnp_bun.p);
}
UI_SMALL static void lnp_bun_back(void)
{
    track_t *t = &trk[lnp_bun.t % NTRK];
    uint32_t u = lnp_bun.user;
    if (!lnp_bun.on || is_drum(t))
        return;
    lnp_bun.on = 0;
    if (lnp_bun.cur != lnp_cur)                          /* (2.1, QA fuzz: taken in the bank before, an edit too: gone
                                                         * with it, not given to this one's players) */
        return;
    if (t->eng_req != lnp_bun.eng || t->preset != lnp_bun.preset || t->user != u) {
        if (!u || up_load_to(t, u - 1u)) {               /* (its USER sound erased since: the engine's preset) */
            if (t->eng_req != lnp_bun.eng)
                set_engine_of(t, lnp_bun.eng);
            apply_preset_to(t, lnp_bun.preset);
            u = 0;
        }
    }
    fm1_irq_off();                                       /* (the audio ISR never sees half a sound) */
    memcpy(t->p, lnp_bun.p, sizeof t->p);
    fm1_irq_on();
    t->user = (uint16_t)u;
    fm6_track_loaded(t);
    if (lnp_bun.t == song.sel)
        fav_at = lnp_bun.fav, sync_reload = 1;
    ui.force = 1;
}
/* (2.1, QA fuzz, the coordinator) a bank asked for while PRESETS only tries a row (the pedal's BANK- / BANK+ and
 * PART#, a PC, the remote's BANK- / BANK+: lnp_nsv_hold): the preset tried given back first, as HOME and HOME held do,
 * so it is not "NOT SAVED"; PRESETS goes on trying from the sound given back (what HOME gives back) */
UI_SMALL static void lnp_bun_brw_back(void)
{
    if (!lnp_bun.on || lnp_show || lnp_stage || ui.home || ui.menu || cur_page()->graph != GR_BROWSE)
        return;
    lnp_bun_back();
    lnp_bun_take();
}
static void lnp_bun_tried(void)                          /* (before the row is loaded: the bank's own sounds still there) */
{
    if (!lnp_bun.tried) {                                /* (QA S25-03: the first since the bank was opened or stored) */
        lnp_cap_nohdr = lnp_load_crc != LNP_CRC_LATER;   /* (SONG / NAME, saved by themselves: lnp_unsaved_said) */
        lnp_bun.dirty = (uint8_t)(lnp_unsaved_snd() || lnp_any_snd_edited());
        lnp_cap_nohdr = 0;
    }
    lnp_bun.tried = 1;
}
/* (2.5, QA Web S-8, UX: listening is not editing) a preset only heard on ALL PRESETS: the bank's sounds count as they were
 * before it. What is not saved, as the header's red mark and CONTROL's notice say it */
UI_SMALL static int lnp_unsaved_said(void)
{
    if (lnp_bun.on && lnp_bun.tried && lnp_bun.cur == lnp_cur && !lnp_show && !lnp_stage && !ui.home && !ui.menu &&
        cur_page()->graph == GR_BROWSE)
        return lnp_bun.dirty || lnp_hdr_t0 || lnp_unsaved_own();
    return lnp_unsaved() || lnp_any_snd_edited();
}
/* (2.4, QA Web G-1: SAVE held on ALL PRESETS stored the preset only heard there, over the bank's and its edit) the bank
 * about to be stored: the preset tried given back first, the list on the bank's own row again. 1: it was another one */
UI_SMALL static int lnp_bun_save(void)
{
    uint32_t v;
    if (!lnp_bun.on || !lnp_bun.tried || lnp_bun.cur != lnp_cur || lnp_show || lnp_stage || ui.home || ui.menu ||
        cur_page()->graph != GR_BROWSE)
        return 0;
    lnp_pon_src = 0, lnp_usub = 0, lnp_act = 0;          /* (PUT IN BANK's places, SEND: closed with it) */
    lnp_bun_brw_back();
    if ((v = lnp_btv()) >= LNP_BN)
        lnp_btype = 0, lnp_lib_eng = 0, v = lnp_btv();   /* (its row not shown by the filters: every preset) */
    if (v < LNP_BN)
        lnp_bgo(v, 0);
    return 1;
}
UI_SMALL static int lnp_bun_new(void)
{
    return lnp_bun.on && lnp_bnew && !lnp_bsel && !lnp_show && !lnp_stage && !ui.home && !ui.menu &&
           cur_page()->graph == GR_BROWSE;
}
/* the track lent to a USER preset opened with EDIT, or a NEW one, from ALL PRESETS (lnp_uedit), not the bank's: that bank
 * place is stored as it was (lnp_capture), SAVE held on its pages stores the USER preset alone. NTRK: none */
UI_SMALL static uint32_t lnp_bun_lent(void)
{
    uint32_t t = lnp_bun.t % NTRK, u;
    if (!lnp_uedit || !lnp_bun.on || !lnp_bun.tried || lnp_bun.cur != lnp_cur || lnp_bun.user == lnp_uedit)
        return NTRK;
    u = user_of(&trk[t]);
    return u + 1u == lnp_uedit || (u >= UP_SLOTS && !up_used(lnp_uedit - 1u)) ? t : NTRK;
}
static uint32_t lnp_arm_where(void)                      /* the page, the mode: STAGE, Show, HOME, the menu */
{
    return (uint32_t)ui.page | (uint32_t)lnp_stage << 8 | (uint32_t)lnp_show << 9 | (uint32_t)ui.home << 10 |
           (uint32_t)ui.menu << 11;
}
static uint32_t lnp_arm_row(void)                        /* the rows and the track a question can be about */
{
    return (((((uint32_t)lnp_pos * 31u + lnp_slot) * 31u + lnp_snd_sel) * 31u + lnp_scn_sel) * 31u + lnp_grv_sel * 9u + lnp_gst) *
               31u + lnp_bsel * 7u + song.sel;
}
static void lnp_arm_obj(char *b)                         /* what the question on this page is about: "B02", "PLACE 3" */
{
    uint32_t g = lnp_stage || ui.home || ui.menu ? GR_NONE : cur_page()->graph;
    b[0] = 0;
    if (g == GR_LSET && lnp_pos < lnp_set.n) {
        lnp_slot_label(b, lnp_set.slot[lnp_pos]);
    } else if (g == GR_LLIB) {
        lnp_slot_label(b, lnp_slot);
    } else if (g == GR_LSND) {                           /* (STORE, CLEAR, INIT: the row's place; 2.1, QA F21-03: INIT
                                                          * too, was the track's) */
        str_cpy(b, "PLACE ", 12);                       /* (2.1: the page's 16 PLACES) */
        fmt_int(b + 6, (int32_t)lnp_snd_sel + 1);
    } else if (g == GR_LSND || g == GR_LPAT) {
        str_cpy(b, is_drum(TSEL) ? "DRUMS" : "PRESET ", 12);   /* (2.0, QA QF-49: the chosen sound, not T1-T3) */
        if (!is_drum(TSEL) && lnp_tsnd[song.sel % NPART] < LNP_SNDS)
            fmt_int(b + 7, (int32_t)lnp_tsnd[song.sel % NPART] + 1);
        else if (!is_drum(TSEL))
            b[6] = 0;
    } else if (g == GR_LPBK) {
        lnp_pat_label(b, lnp_pbk_sel);                   /* (2.0, QA NV-10: "SAVE AGAIN: DELETE P01", "AGAIN: DEL P01 */
        if (lnp_pbk_used(lnp_pbk_sel))                   /* USED 3") */
            str_cpy(b + 3, " USED ", 7), fmt_int(b + 9, (int32_t)lnp_pbk_used(lnp_pbk_sel));
    } else if (g == GR_LGRV) {                           /* (2.3: STORE, CLEAR: the USER on KNOB 2) */
        str_cpy(b, "USER ", 12);
        b[5] = (char)('1' + lnp_gst % LNP_UGR), b[6] = 0;
    } else if (g >= GR_LSCN && g <= GR_LSCNN) {
        str_cpy(b, "PART ", 12);
        fmt_int(b + 5, (int32_t)lnp_scn_sel + 1);
    }
}
UI_SMALL static void lnp_arm_poll(void)                  /* (lnp_poll) a question armed: still where it was asked? */
{
    static uint32_t asked;                               /* (2.0, QA NV-11) the question's text while it is armed */
    uint32_t turned = lnp_turned;
    lnp_turned = 0;
    if (turned)                                          /* (2.4, QA 12: a knob turned after a question ran out: a */
        lnp_arm_out_t = 0;                               /* choice made again, its SAVE runs) */
    if (!ui.arm) {                                       /* (not armed now, no answer said: a knob, a button made it a */
        if (asked && ui.msg_t && str_hash(2166136261u, ui.msg) == asked)   /* no; "SAVE AGAIN: ..." off the screen) */
            ui.msg_t = 0, ui.force = 1;
        asked = 0;
        return;
    }
    asked = ui.msg_t ? str_hash(2166136261u, ui.msg) : 0u;
    if ((ui.arm & 0xF0u) != 0xD0u)
        return;
    if (turned) {                                        /* (QA QF-03, the coordinator: any knob turned is a no; */
        lnp_disarm();                                    /* KNOB 4 where it was put) */
        lnp_fac_hold = 0;
        return;
    }
    if (lnp_arm_where() != lnp_arm_at) {                 /* (A1, NV-01: STAGE, Show, another page: no, KNOB 4 on */
        lnp_disarm();                                    /* ENTER) */
        lnp_act = 0, lnp_act_pg = 0xFFu, lnp_fac_hold = 0;
    } else if (lnp_arm_row() != lnp_arm_ob) {            /* (another row, another track: asked again, as SONGS did) */
        lnp_disarm();
        lnp_fac_hold = 0;
    }
}
/* (2.1, UX on a6de79f: "ENGINE PHASE" from PRESETS stayed over BANKS' footer, "NOT PUT IN BANK" reached STAGE) a notice
 * belongs to the page it was said on: the page or the level changed since (STAGE, Show, HOME, the menu, a drums' page)
 * with no notice said in the same pass: gone. A question armed keeps its own rules (lnp_arm_poll) */
/* (2.2, UX) a notice of a step not taken (PUT IN BANK's places left by HOME: lnp_msg_once, its text) goes with the
 * next control too (a knob, a button, a key; lnp_touched of a later pass), as a question does */
static const char *lnp_msg_once;
static uint8_t lnp_msg_once_new;                         /* (said this pass: the touch that said it is not the next) */
UI_SMALL static void lnp_msg_poll(void)
{
    static uint32_t where;
    static uint8_t said;
    uint32_t w = lnp_arm_where() | (uint32_t)on_drum_page() << 12 | (uint32_t)drum_page << 13;
    if (w != where && said == lnp_say_n && ui.msg_t && !ui.arm) {
        ui.msg_t = 0;
        ui.force = 1;
    }
    if (lnp_msg_once && (!ui.msg_t || !str_eq(ui.msg, lnp_msg_once))) {
        lnp_msg_once = 0;                                /* (gone, or another said over it) */
    } else if (lnp_msg_once_new) {
        lnp_msg_once_new = 0;
    } else if (lnp_msg_once && lnp_touched) {
        lnp_msg_once = 0;
        ui.msg_t = 0;
        ui.force = 1;
    }
    where = w, said = lnp_say_n;
}
UI_SMALL static void lnp_brw_poll(void)                  /* (lnp_poll) BROWSE entered: where it was left for this track and
                                                          * song (heard again), else on the track's sound */
{
    static uint8_t was, wtrk;
    uint32_t in = !ui.home && !ui.menu && !lnp_stage && cur_page()->graph == GR_BROWSE, v;
    if (in) {
        lnp_bprep();
        if ((!was || wtrk != song.sel) && !lnp_bkeep) {
            lnp_bun_take();                              /* (1.4.3: what HOME gives back) */
            lnp_bnew = 0;
            lnp_ldest = 0xFFFFu;                         /* (1.2.3, Jim 2026-12-12: TO on the song's sound) */
            v = lnp_lib_pos - 1u;                        /* (the NEW row: not again, the track's sound) */
            if (lnp_lib_pos < 2u || lnp_lib_trk != song.sel || lnp_lib_song != lnp_cur || v >= LNP_BN || !lnp_bok(v)) {
                if ((v = lnp_btv()) >= LNP_BN && !is_drum(TSEL)) {
                    lnp_btype = 0, lnp_lib_eng = 0;      /* (the track's sound not shown: every sound) */
                    v = lnp_btv();
                }
            }
            if (v < LNP_BN)
                lnp_bgo(v, 1);
            else
                lnp_bsel = (uint16_t)lnp_bnext(-1, 1);   /* (a sound the list has not, the drum track: nothing heard) */
        }
        lnp_bkeep = 0;
        lnp_bfix(0);                                     /* (STAGE's line to it: gone in lnp_poll, 2.3) */
    } else if (was && !lnp_uedit) {                          /* (2.1, QA N21-02, the coordinator: PRESETS left by any way */
        lnp_bun_back();                                  /* but its SAVE (PUT IN BANK, SEND, STORE keep theirs: taken; a
                                                         * USER preset's EDIT: lnp_uedit, back on its row): the preset
                                                         * tried given back, as HOME and the pages' wheel do. EDIT, ENV,
                                                         * FX, SEQ, GLO .. too, the bank as it was */
    }
    was = (uint8_t)in, wtrk = (uint8_t)song.sel;
}
UI_SMALL static void lnp_brw_back(uint32_t k)            /* (HOME from EDIT, opened by BROWSE) back on its row, KNOB 4 on
                                                          * SAVE; a NEW sound not saved yet: the NEW row, SAVE puts it in k */
{
    lnp_open_graph(GR_BROWSE);
    lnp_bprep();
    lnp_bkeep = 1;
    lnp_act_pg = (uint8_t)ui.page;
    if (up_used(k)) {
        if (!lnp_bok(LNP_BO + k))
            lnp_btype = 0, lnp_lib_eng = 0;
        lnp_bgo(LNP_BO + k, 0);
        lnp_act = 3;
    } else {
        lnp_btype = 2, lnp_bnew = (uint16_t)(k + 1u);
        lnp_bgo(0, 0);
        lnp_act = 0;
    }
}
UI_SMALL static void lnp_brw_new(void)                   /* NEW: in the first free slot, the engine filter's (else its
                                                          * screen, KNOB 1 the engine); its INIT, then EDIT */
{
    uint32_t k = lnp_ufree();
    if (is_drum(TSEL)) {
        ui_message("DRUMS: NO PRESET");
    } else if (k >= UP_SLOTS) {
        ui_message("USER FULL");
    } else {
        lnp_bnew = 0;
        if (lnp_lib_eng)
            lnp_u_new(k, lnp_lib_eng - 1u);
        else
            lnp_new_e = 0xFFu, ui.uslot = (uint16_t)k, lnp_usub = 2, lnp_usub_pg = (uint8_t)ui.page, lnp_act = 0;
    }
}
UI_SMALL static void lnp_brw_act(uint32_t a)             /* SAVE on BROWSE: KNOB 4's action on the row */
{
    uint32_t s = lnp_bsid(lnp_bsel), k = s & 0x7FFFu, v;
    char b[16];
    if (a == LA_USE) {                                   /* the track's sound (the row's): PUT ON (1.4.1; no song: SEND TO) */
        if (lnp_smp_subbed(song.sel))                    /* (2.0.1, QA VIBE VBF-SCR-17: the row's samples not installed, */
            ui_message("SAMPLES NOT INSTALLED");         /* TINE EP in its place: not that one into the song) */
        else if (lnp_cur == LNP_NONE || is_drum(TSEL))
            lnp_usub = 1, lnp_usub_pg = (uint8_t)ui.page, lnp_lconf = 0, lnp_act = 0;
        else
            lnp_pon_open(LNP_PON_BRW);
    } else if (a == LA_FAV) {
        fav_toggle(!fav_has(fav_key()));
        lnp_bprep();                                     /* (the favourites moved: the row of the sound, or the nearest) */
        if ((v = lnp_btv()) >= LNP_BN && !lnp_bok(v = lnp_bsel) && (v = lnp_bnext((int32_t)lnp_bsel, -1)) >= LNP_BN)
            v = lnp_bnext(-1, 1);
        if (v < LNP_BN)
            lnp_bgo(v, 1);
    } else if (a == LA_NEW) {
        lnp_brw_new();
    } else if (a == LA_SAVE && !lnp_bsel) {              /* the NEW sound edited: into its slot (free: once) */
        k = lnp_bnew - 1u;
        if (!lnp_bnew || (up_used(k) && (k = lnp_ufree()) >= UP_SLOTS)) {
            ui_message(lnp_bnew ? "USER FULL" : "NOTHING TO SAVE");
            return;
        }
        up_ui(2u, k);
        if (up_used(k)) {
            lnp_bun_tried();                             /* (2.5, QA Web G-2: its row only heard, as any other: HOME gives
                                                          * the bank's preset back; 1.4.3 kept it, NOT SAVED on STAGE) */
            TSEL->user = (uint16_t)(k + 1u);             /* (1.4.4, QA VB-16) the track plays it now: its row marked */
            lnp_bnew = 0, lnp_btype = 2;
            if (!lnp_bok(LNP_BO + k))
                lnp_lib_eng = 0;
            lnp_bgo(LNP_BO + k, 0);
            lnp_act = 0;
        }
    } else if (!(s & 0x8000u) || s == LNP_BNONE) {
        return;
    } else if (a == LA_EDIT) {                           /* (0.9.2, Jim) the sound's EDIT pages; HOME back here, on SAVE */
        if (is_drum(TSEL))
            ui_message("DRUMS: NO PRESET");
        else if (user_of(TSEL) == k || !up_load(k))
            lnp_uedit = (uint16_t)(k + 1u), open_family(FAM_EDIT);
    } else if (a == LA_NAME) {
        lnp_urn_start(k);
    } else {                                             /* SAVE (the track's sound over it), ERASE: SAVE twice */
        uint32_t n = a == LA_ERASE ? lnp_user_songs(k) : 0u;
        str_cpy(b, a == LA_SAVE ? "STORE " : "ERASE ", sizeof b);   /* (QA NV-05) */
        up_slot_label(b + str_len(b), k);
        if (lnp_armed(a == LA_SAVE ? 0xDDu : 0xD5u, b)) {
            up_ui(a == LA_SAVE ? 2u : 1u, k);
            lnp_act = 0;
            if (a == LA_SAVE)
                lnp_bun_take();                          /* (1.4.3: saved, kept) */
        } else if (n && ui.arm == 0xD5u) {               /* (1.4.1) in songs: said (they play INIT then, lnp_parts.c) */
            str_cpy(b, "IN ", sizeof b);
            fmt_int(b + 3, (int32_t)n);
            str_cpy(b + str_len(b), n > 1u ? " BANKS: " : " BANK: ", sizeof b - str_len(b));
            ui_say(b, LNP_SEQ_UI ? "AGAIN" : "SAVE AGAIN");
        }
    }
}
UI_SMALL static void lnp_brw_knob(uint32_t k, int32_t s)  /* (lnp_ui.c lnp_on_knob) */
{
    uint32_t v, m;
    int32_t d = s > 0 ? 1 : -1;
    if (k == 3u) {
        lnp_act_knob(3, s);
    } else if (lnp_urn_on()) {
        lnp_urn_knob(k, s);
    } else if (lnp_usub_on()) {                          /* SEND TO: KNOB 1 where; NEW: KNOB 1 the engine */
        if (k == 0u && s)
            lnp_usub == 1u ? lnp_ldst_knob(s) : lnp_new_step(s);
    } else if (k == 0u && s && lnp_bsel < LNP_BN) {      /* the rows shown, the one it lands on heard */
        for (v = lnp_bsel, s = accel(EN_K1, s, 300); s; s -= d) {
            if ((m = lnp_bnext((int32_t)v, d)) >= LNP_BN)
                break;
            v = m;
        }
        if (v != lnp_bsel)
            lnp_bgo(v, 1);
    } else if (k == 1u && s) {                           /* TYPE: ALL USER BASS .. FX ---- FAV (2.1, UX, the coordinator:
                                                          * FAV last, not the first turn's dead end with none yet; the
                                                          * values stay: 0 ALL, 1 FAV, 2 USER, 3 + BK_*, 11 ----). (2.2,
                                                          * UX) no wrap: ALL and FAV are its ends, a turn back from ALL
                                                          * does not land on an empty FAV */
        static const uint8_t ORD[12] = {0, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 1};
        uint32_t i = 0, u, none = 1;
        int32_t n = s < 0 ? -s : s, j;
        for (u = 0; u < UP_SLOTS && none; u++)           /* (2.1, QA F21-04: ---- is a USER preset with no type; */
            none = !up_used(u) || up_kind(u) != 0u;   /* with none, not a stop of its own: 0/0 there said nothing) */
        while (i < 11u && ORD[i] != lnp_btype)
            i++;
        for (; n > 0; n--) {
            j = (int32_t)i + d;
            if (j >= 0 && j < 12 && ORD[j] == 11u && none)
                j += d;
            if (j < 0 || j >= 12)
                break;
            i = (uint32_t)j;
        }
        lnp_btype = ORD[i];
        if (lnp_lib_eng && lnp_bnext(-1, 1) >= LNP_BN)
            lnp_lib_eng = 0;                             /* (2.6, UX: that engine has none of this type: every engine) */
        lnp_bfix(1);
    } else if (k == 2u && s) {                           /* the engine: ALL, then ENG_ORDER's with a row of this TYPE; two */
        int32_t i = lnp_lib_eng ? (int32_t)eng_ord(lnp_lib_eng - 1u) : -1, j = i;   /* ends, no wrap (2.6, UX) */
        for (; s && i + d >= -1; s -= d) {
            uint8_t was = lnp_lib_eng;
            do {
                j = i + d < 0 ? -1 : (int32_t)eng_ord_next(i, d);
                if (j >= (int32_t)NORDER && d < 0)
                    j = -1;
                i = j;
                lnp_lib_eng = j < 0 || j >= (int32_t)NORDER ? 0u : (uint8_t)(ENG_ORDER[j] + 1u);
            } while (lnp_lib_eng && lnp_bnext(-1, 1) >= LNP_BN);
            if (j >= (int32_t)NORDER) {                  /* (none after it) */
                lnp_lib_eng = was;
                break;
            }
        }
        lnp_bfix(1);
    }
    ui.force = 1;
}
UI_SMALL static uint32_t lnp_brw_g(void)                 /* BROWSE's actions (lnp_acts): the row's kind, or its screens */
{
    uint32_t s = lnp_bsid(lnp_bsel);
    if (lnp_urn_on())
        return GR_UNAME;
    if (lnp_usub_on())
        return lnp_usub == 1u ? GR_USEND : GR_UNEW;
    if (!lnp_bsel)
        return lnp_bnew ? GR_BRWP : GR_BRWN;
    if (lnp_bsel >= LNP_BN || !lnp_bok(lnp_bsel))
        return GR_BRW0;                                  /* (no row: no action, SAVE nothing; UX Expert 1.4.1) */
    return s != LNP_BNONE && (s & 0x8000u) ? GR_BRWU : GR_BRWF;
}
static void lnp_graph_browse(void)                       /* the rows: the kind (FAV), the name, the engine at the right;
                                                          * own ones bright, the factory's amber; the track's marked */
{
    uint32_t r, m, v, i, first, row, ts = lnp_btsid();
    if (lnp_urn_on()) {
        lnp_urn_graph();
        return;
    }
    if (lnp_usub_on() == 2u) {                           /* NEW: the engine, KNOB 1 */
        char t[5];
        up_slot_label(t, ui.uslot);
        cv_text(14, 6, &FONT_S, "NEW PRESET IN", C_DIM);
        cv_text(130, 6, &FONT_S, t, C_HI);
        lnp_big(36, ENGINES[lnp_new_eng()]->name, C_WHITE, 1, 1);
        cv_text(120 - (int32_t)text_w(&FONT_S, "SAVE: NEW   HOME: BACK") / 2, 96, &FONT_S, lnp_bw("SAVE: NEW   HOME: BACK"),
                C_GRAY);
        return;
    }
    lnp_bprep();
    m = lnp_bcount(&r);
    if (lnp_bsel >= LNP_BN || !lnp_bok(lnp_bsel)) {
        cv_text(14, 55, &FONT_S, lnp_btype == 1u && !lnp_bnf ? "NO FAVOURITES YET" : "NO PRESETS OF THESE", C_DIM);
        return;
    }
    first = r > 3u ? r - 3u : 0u;
    if (m > LNP_LROWS && first > m - LNP_LROWS)
        first = m - LNP_LROWS;
    for (v = lnp_bsel, i = r; i > first; i--)
        v = lnp_bnext((int32_t)v, -1);
    for (row = 0; row < LNP_LROWS && v < LNP_BN; row++, v = lnp_bnext((int32_t)v, 1)) {
        int32_t y = lnp_lrow_y(row, r - first), ym;
        uint32_t s = lnp_bsid(v), sel = v == lnp_bsel, b;
        char tag[5], nm[16];
        const char *en;
        ym = sel ? y + LNP_LMID : y;
        if (!v) {
            const char *t = lnp_bnew ? "+ NEW PRESET, EDITED" : "+ NEW PRESET";
            if (sel) {                                   /* (2.3: 20 px tall, centred, 2 wide where it fits) */
                uint32_t k = lnp_kfit(t, 228, 2);
                lnp_rrect(0, y - 1, 240, LNP_LBIG, C_AMB);
                lnp_textk(120 - (int32_t)text_w(&FONT_S, t) * (int32_t)(k ? k : 1u) / 2, k ? y + 2 : ym + 2, t, C_BLACK,
                          k ? k : 1u, k ? 2u : 1u);
            } else
                cv_text(120 - (int32_t)text_w(&FONT_S, t) / 2, y, &FONT_S, t, C_HI);
            LNP_VIEW_ROW("+", t, (int)sel, C_HI, 0, 0);
            continue;
        }
        if (s & 0x8000u) {
            up_name(s & 0x7FFFu, nm);
            str_cpy(tag, lnp_u_kind(up_kind(s & 0x7FFFu)), sizeof tag);
        } else {
            b = bank_list[s % NBANK];
            str_cpy(nm, ENGINES[BANK[b].e]->presets[bank_pi[b]].name, 13);
            str_cpy(tag, BANK_KIND[BANK[b].kind], sizeof tag);
        }
        if (v < LNP_BO)
            str_cpy(tag, "FAV", sizeof tag);
        en = N_ENGNAME[lnp_beng(s) % NENGINES];
        lng_nm = nm;
        lnp_lrow(y, tag, nm, (int)sel, s & 0x8000u ? C_HI : C_AMB, 0, 0, 236 - (int32_t)text_w(&FONT_S, en));
        lng_nm = 0;
        LNP_VIEW_ROWX(en, v < LNP_BO, (s & 0x8000u) != 0u, 0xFFu, s == ts);   /* (2.0-A, lnp_view.h) */
        cv_text(236 - (int32_t)text_w(&FONT_S, en), ym, &FONT_S, en, sel ? C_BLACK : C_DIM);
        if (s == ts)                                     /* (the track's sound) */
            cv_rect(5, ym + 6, 3, 3, sel ? C_BLACK : C_WHITE);
    }
    LNP_VIEW_TOTAL(m, r);                                /* (2.0-A: the list's length, the selected one's place) */
}
UI_SMALL static void lnp_brw_cols(void)                  /* KNOB 1 the row (OF n; k/n filtered), 2 TYPE, 3 ENGINE, 4 its action */
{
    static const char *const TY[3] = {"ALL", "FAV", "USER"};
    char v[8], lb[12];
    uint32_t r, m, s;
    lnp_act_cols(3);
    if (lnp_urn_on()) {
        lnp_urn_cols();
        return;
    }
    if (lnp_usub_on()) {
        if (lnp_usub == 1u) {
            lnp_lib_col();
        } else {
            const char *en = ENGINES[lnp_new_eng()]->name;
            draw_column(0, "ENGINE", lnp_eng_col(en), "", VAL(0u), -1, engine_icon(en));
        }
        draw_column(1, "", "", "", C_DIM, -1, ICON_AUTO);
        draw_column(2, "", "", "", C_DIM, -1, ICON_AUTO);
        return;
    }
    lnp_bprep();
    m = lnp_bcount(&r);
    s = lnp_bsid(lnp_bsel);
    if (!lnp_acts())                                     /* (no row: KNOB 4 blank) */
        draw_column(3, "", "", "", C_DIM, -1, ICON_AUTO);
    if (lnp_btype || lnp_lib_eng) {
        fmt_int(lb, (int32_t)(m ? r + 1u : 0u));
        str_cpy(lb + str_len(lb), "/", 2);
        fmt_int(lb + str_len(lb), (int32_t)m);
    } else {
        str_cpy(lb, "OF ", sizeof lb);                   /* (0.9: "157 /158" did not fit: "OF 158" over it) */
        fmt_int(lb + 3, (int32_t)m);
    }
    if (!m)
        str_cpy(v, "--", sizeof v);
    else if (!lnp_bsel)
        str_cpy(v, "NEW", sizeof v);
    else if (s != LNP_BNONE && (s & 0x8000u))
        up_slot_label(v, s & 0x7FFFu);
    else
        fmt_int(v, (int32_t)r + 1);
    draw_column(0, lb, v, "", VAL(0u), m > 1u ? (int32_t)(r * 1000u / (m - 1u)) : -1, ICON_NONE);
    draw_column(1, "TYPE", lnp_btype < 3u ? TY[lnp_btype] : lnp_btype == 11u ? "----" : BANK_KIND[lnp_btype - 3u], "",
                lnp_btype ? VAL(1u) : C_DIM, -1, ICON_AUTO);
    draw_column(2, "ENGINE", lnp_lib_eng ? lnp_eng_col(ENGINES[lnp_lib_eng - 1u]->name) : "ALL", "",
                lnp_lib_eng ? VAL(2u) : C_DIM, -1,
                lnp_lib_eng ? engine_icon(ENGINES[lnp_lib_eng - 1u]->name) : ICON_AUTO);
}
UI_SMALL static const lnp_acts_t *lnp_acts(void)          /* the page's actions (0: none) */
{
    const page_t *pg = cur_page();
    uint32_t g = lnp_pon_on() ? GR_PON : pg->fam == FAM_SAVE && pg->graph == GR_NONE ? GR_TOOLS
               : pg->graph == GR_BROWSE ? lnp_brw_g() : pg->graph, i;
    if (LNP_SEQ_UI || ui.home || lnp_stage || ui.menu)
        return 0;
    if (lnp_act_pg != ui.page)                           /* (another page: its first action) */
        lnp_act_pg = ui.page, lnp_act = 0;
    if (g == GR_LSCN2 && !lnp_parts_on) {                /* (QA NV-03: the parts hidden, no part to erase: ENTER alone, */
        static const lnp_acts_t DR = {GR_LSCN2, 0, 1, {LA(LA_ENTER, 0)}};   /* in its column) */
        return &DR;
    }
    for (i = 0; i < NELEM(LNP_ACTS); i++)
        if (LNP_ACTS[i].g == g)
            return &LNP_ACTS[i];
    return 0;
}
/* ui_input.c edit_param: 1 the knob was the action's (KNOB 4: which one; a knob that acted before: nothing now) */
UI_SMALL static int lnp_act_knob(uint32_t slot, int32_t steps)
{
    const lnp_acts_t *t = lnp_act_run ? 0 : lnp_acts();
    if (!t)
        return 0;
    if (slot == 3u) {
        lnp_act = (uint8_t)clamp((int32_t)(lnp_act % t->n) + steps, 0, (int32_t)t->n - 1);   /* (2.3, QA MU-04: the list
                                                          * stops at its ends, as the other knobs: a detent left of the first
                                                          * is never ERASE / CLEAR; 2.0's VIBE D12 went round) */
        ui.arm = 0;
        lnp_lconf = 0;                                   /* (1.1: USER's TO asked, another action: not asked) */
        lnp_gen++;
        return 1;
    }
    return (t->dead >> slot) & 1u;
}
UI_SMALL static const char *lnp_act_name(const lnp_acts_t *t)   /* KNOB 4's action as said (a VIBE's port too) */
{
    uint32_t a = t->a[lnp_act % t->n] >> 3;
    return t->g == GR_UNAME && a == LA_SAVE ? "DONE"     /* (QA NV-05: no action is called SAVE; LA_SAVE reads STORE, */
         : t->g == GR_LLIB && a == LA_ENTER ? "OPEN"     /* the name's DONE; 2.1, UX: BANKS' ENTER opens the bank) */
         : t->g == GR_LNAME && a == LA_ENTER ? "DONE"    /* (2.3.1, QA L231-4: NAME's ENTER is done with it, the
                                                          * letters turned on KNOB 2 and 3) */
         : LNP_AN[a];
}
UI_SMALL static uint32_t lnp_act_now(void)              /* (2.3) GROOVE's action: 0 none, 1 STORE, 2 CLEAR */
{
    const lnp_acts_t *t = lnp_acts();
    uint32_t a = t && t->g == GR_LGRV ? t->a[lnp_act % t->n] >> 3 : LA_NONE;
    return a == LA_SAVE ? 1u : a == LA_CLEAR ? 2u : 0u;
}
UI_SMALL static void lnp_act_cols(uint32_t from)        /* KNOB 4: ACTION; the knobs from "from" up that acted: blank */
{
    const lnp_acts_t *t = lnp_acts();
    uint32_t c;
    if (!t)
        return;
    for (c = from; c < 3u; c++)
        if ((t->dead >> c) & 1u)
            draw_column(c, "", "", "", C_DIM, -1, ICON_AUTO);
    draw_column(3, lnp_bname(B_SAVE), LNP_SEQ_UI ? "" : t->g == GR_LPED && lnp_plearn ? "PRESS" : lnp_act_name(t), "",
                VAL(3u), -1, ICON_AUTO);         /* (2.1, UX: the button that does it, as printed: the SMK's PARA) */
}
/* GLO > INFO (Jim 2026-12-08): the version, the model, who made it, what it stands on; (2.7, Jim
 * 2026-12-25) BETA: until the release he announces, an update may not keep what older ones saved */
UI_SMALL static void lnp_graph_info(void)
{
#if BOARD_SMK37
    static const char MODEL[] = SMK_MODEL;
#else
    static const char MODEL[] = "FM-1";
#endif
    char m[16];
    uint32_t i;
    for (i = 0; MODEL[i] && i + 1u < sizeof m; i++)
        m[i] = (char)(MODEL[i] >= 'a' && MODEL[i] <= 'z' ? MODEL[i] - 32 : MODEL[i]);
    m[i] = 0;
    cv_text(cv_text(14, 4, &FONT_S, "LIVEnPERF", C_WHITE) + 8, 4, &FONT_S, lnp_version(), C_HI);
    cv_text(14, 22, &FONT_S, m, C_GRAY);
    cv_text(226 - text_w(&FONT_S, "GPL-3.0"), 22, &FONT_S, "GPL-3.0", C_DIM);
#if LNP_BL
    lnp_bl_draw();                                       /* (0.9.1: the battery log, in place of the credits) */
    return;
#endif
    for (i = 0; i < 6u; i++) {                           /* (2.0: the credits in lnp_glo_help, a port's INFO too) */
        lnp_gh_t h;
        const char *c = lnp_glo_help(GR_LINFO, i, &h);
        cv_text(h.x, h.y, &FONT_S, c, pal[h.tone]);
    }
}
#if BOARD_SMK37
#include "lnp_smkw.c"                                   /* (0.9) the SMK-37's button names in the hints */
/* GLO > BUTTON MAP (Jim 2026-12-08, the SMK-37 only): which printed button does each function, as panel.c has it now;
 * LEARN (SAVE) teaches them again (HARDWARE CALIBRATION), INIT (SAVE twice) the factory map. Stopped, out of Show */
UI_SMALL static void lnp_graph_map(void)
{
    static const uint8_t ORD[12] = {B_HOME, B_SAVE, B_FX, B_SCL, B_ENV, B_LFO, B_EDIT, B_GLO, B_ARP, B_SEQ, B_PLAY, B_REC};
    uint32_t i;
    for (i = 0; i < 12u; i++) {
        int32_t x = i < 6u ? 14 : 124, y = 4 + (int32_t)(i % 6u) * 18;
        uint32_t b = ORD[i], id = panel.btn[b];
        lng_nm = B_NAME[b];                              /* (2.5: both as printed) */
        x = cv_text(x, y, &FONT_S, B_NAME[b], C_GRAY) + 6;
        lng_nm = id < FM1_NBTN ? LNP_PR[id] : "-";
        cv_text(x, y, &FONT_S, lng_nm, C_HI);
        lng_nm = 0;
    }
}
UI_SMALL static void lnp_knob_map(uint32_t slot)
{
    if (!lnp_act_run)
        return;
    if (song.playing || transport_req || lnp_show) {
        ui_message("STOP FIRST");
    } else if (slot == 4u && lnp_armed(0xD4u, "LEARN")) {   /* (2.5, UX S5: as K8 says it; 2.3, UX's GLO review 5.2: SAVE twice, as DEVICE
                                                          * SETUP's CALIB; was at the first SAVE) */
        panel_setup();                                   /* (the screens it draws, then this page again) */
        settings_later = 1;                              /* (2.4: kept when quiet) */
    } else if (slot == 5u && lnp_armed(0xD7u, "FACTORY MAP")) {   /* (2.3, UX 5.5: one word for the maps' reset, as
                                                          * REMOTE MAP's; was INIT MAP) */
        panel = PANEL_DEFAULT;
        layers_init();
        ui_message("FACTORY MAP");
    }
}
#endif
static void edit_param(uint32_t slot, int32_t steps);
static void lnp_level_down(uint32_t g);
static void lnp_open_graph(uint32_t g);
/* SAVE tapped on a page with actions: the one KNOB 4 shows (1: the page has some) */
UI_SMALL static int lnp_act_do(void)
{
    const lnp_acts_t *t = lnp_acts();
    uint32_t a, k;
    if (!t)
        return 0;
    if (lnp_arm_out_t && fm1_ms - lnp_arm_out_t < 2000u) {   /* (2.4, QA 12: REMOVE's question ran out, KNOB 4 on LOAD */
        lnp_arm_out_t = 0;                               /* again: a late second SAVE does nothing, it says so) */
        ui_message("TIMED OUT: PICK AGAIN");
        return 1;
    }
    lnp_arm_out_t = 0;
    a = t->a[lnp_act % t->n];
    k = a & 7u;
    if ((a >> 3) == LA_NONE) {                           /* (2.3, UX D5: GROOVE with no action, as GRID, KIT, DRUM) */
        ui_message("HOLD SAVE TO SAVE");
        return 1;
    }
    if ((a >> 3) == LA_ENTER || (t->g == GR_LSET && ((a >> 3) == LA_LOAD || lnp_pos >= lnp_set.n))) {   /* (the ADD row:
                                                         * SAVE adds; 2.1: BANK LIST's LOAD) */
        lnp_level_down(cur_page()->graph);
        return 1;
    }
    if (t->g == GR_UNAME) {                              /* (1.0) USER > NAME: SAVE writes it, DEL takes a letter out */
        if ((a >> 3) == LA_SAVE) {
            lnp_urn_save();
        } else {
            for (k = lnp_urn_pos; k < 11u; k++)
                lnp_urn_nm[k] = lnp_urn_nm[k + 1u];
            lnp_urn_nm[11] = ' ';
        }
        ui.force = 1;
        return 1;
    }
    if (t->g >= GR_BRWP && t->g <= GR_BRWF) {           /* (1.4.1) BROWSE: lnp_brw_act */
        lnp_brw_act(a >> 3);
        ui.force = 1;
        return 1;
    }
    if (t->g == GR_PON) {                                /* (1.4.1) PUT ON: SAVE puts it on the track */
        lnp_pon_save();
        ui.force = 1;
        return 1;
    }
    if (t->g == GR_USEND) {                              /* (1.4) SEND TO: SAVE sends; to a taken place, SAVE again */
        char v[8];
        int taken = lnp_ldst_txt(v);
        if (!taken)
            lnp_lconf = 1;
        if (lnp_lib_store())
            lnp_usub = 0, lnp_act = 0, lnp_bun_take();   /* (1.4.3: sent, kept) */
        else if (!taken)
            lnp_lconf = 0;
        ui.force = 1;
        return 1;
    }
#if BOARD_SMK37
    if (t->g == GR_LMAP && ui.arm == 0xDDu) {            /* (2.3) BUTTON MAP: MODE CONTROL asked by KNOB 2, SAVE: done */
        lnp_act_run = 1;
        lnp_knob(GR_LMAP, 1, 1);
        lnp_act_run = 0;
        ui.force = 1;
        return 1;
    }
#endif
    if (t->g == GR_UNEW) {                               /* (1.4) NEW: SAVE starts it */
        lnp_usub = 0, lnp_act = 0;
        lnp_u_new(ui.uslot, lnp_new_eng());
        return 1;
    }
    lnp_act_run = 1;
    if (LNP_PAGE(cur_page()))
        lnp_knob(cur_page()->graph, k, 1);
    else
        edit_param(k, 1);                                /* (SLOOP's USER, TOOLS: their GO knobs) */
    lnp_act_run = 0;
    if (!ui.arm && t->g != GR_LNAME)                     /* (done, not waiting for the second SAVE; NAME's DEL stays, */
        lnp_act = 0;                                     /* letter after letter, as USER's NAME: QA NV-07) */
    ui.force = 1;
    return 1;
}

UI_SMALL static void lnp_set_add(uint32_t k)            /* a saved song not in the set yet: at its end */
{
    uint32_t i;
    for (i = 0; i < lnp_set.n; i++)
        if (lnp_set.slot[i] == k)
            return;
    if (lnp_set.n < LNP_SETMAX) {
        lnp_set.slot[lnp_set.n++] = (uint8_t)k;
        lnp_set_touch();
    }
}

/* a name's character turned: A..Z first after the space, wrapping (song NAME, SCN NAME) */
UI_SMALL static char lnp_char_step(char ch, int32_t steps)
{
    const int32_t n = (int32_t)LNP_NCHARS;
    return LNP_CHARS[((int32_t)lnp_char_at(ch) + steps % n + n) % n];
}
/* (2.3, UX D4) the GRID edited, not stored, and its groove about to change (GROOVE's KNOB 1, DRUMS 3/5's KNOB 2):
 * "NOT SAVED: AGAIN TO GO", as a bank's (lnp_nsv_ask: any other control is a no, lnp_nsv_touch). The turn that asked
 * never answers it: a detent after the knob rested LNP_DQ_REST, within the 2 s, does. 1: held */
#define LNP_DQ_REST 400u
static uint32_t lnp_dq_t;
UI_SMALL static int lnp_drum_held(uint32_t role)
{
    uint32_t now = fm1_ms, rest = now - lnp_dq_t >= LNP_DQ_REST, key = LNP_NS_KNOB(role) << 16 | 0x3F00u;
    lnp_dq_t = now;
    if (lnp_show || !lnp_grv_edited())
        return 0;
    if (lnp_nsv_shown() && lnp_nsv_key == key) {
        if (!rest)
            return 1;                                    /* (the turn that asked: not its answer) */
        lnp_nsv = 0, lnp_nsv_key = 0;
        if (lnp_nsv_said())
            ui.msg_t = 0;
        return 0;
    }
    lnp_nsv_ask(key);
    return 1;
}
/* (2.3, UX D1) the bank's drums, one list in both places (GROOVE's KNOB 1, DRUMS 3/5's KNOB 2): OFF, KEYS, the 30
 * grooves; chosen is loaded, at once: the scene's drums (bit 0 on, groove << 1), the steps, the drums' mute; kept with
 * the bank as any choice of it (lnp_set_touch) */
UI_SMALL static void lnp_drum_pick(uint32_t sc, int32_t steps, uint32_t role)
{
    int32_t ix, nx;
    if (lnp_cur == LNP_NONE || sc >= LNP_SCN) {
        ui_message("NO BANK: BANKS > SAVE");
        return;
    }
    ix = (lnp_scn[sc].drum & 1u) ? 1 + (int32_t)lnp_scn_groove(&lnp_scn[sc]) : 0;
    nx = clamp(ix + steps, 0, (int32_t)LNP_NGALL + 1);
    if (nx == ix || (sc == lnp_dscn() && lnp_drum_held(role)))
        return;
    lnp_scn[sc].drum = (uint8_t)(nx ? ((uint32_t)(nx - 1) << 1) | 1u : 0u);
    lnp_scn[sc].used = LNP_SCN_USED;
    lnp_scene_apply(sc, 0);
    lnp_set_touch();
    if (sc == lnp_dscn())
        lnp_grv_sel = (uint8_t)(nx >= 2 ? nx - 1 : 0);
    ui.arm = 0;
    lnp_gen++;
}
/* (2.3) the drum steps into USER slot + 1, the bank on it then (what is heard and shown is that USER, nothing
 * EDITED). lnp_ugr_save's rc */
UI_SMALL static int lnp_grv_store(uint32_t slot)
{
    uint32_t g = LNP_NGROOVE + 1u + slot;
    int rc = lnp_ugr_save(slot, 0);
    if (rc)
        return rc;
    lnp_groove_now = (uint8_t)g;                         /* (the steps are it: not written again) */
    lnp_dsig = lnp_drum_hash();
    if (lnp_cur != LNP_NONE) {
        lnp_scn[lnp_dscn()].drum = (uint8_t)(g << 1 | 1u);   /* (no scene applied: the GRID stays the keys') */
        TDRUM->p[P_MUTE] = (int16_t)lnp_drmute;
        lnp_set_touch();
    }
    lnp_grv_sel = (uint8_t)g;
    return 0;
}
/* (2.3, UX D3) SAVE held, the GRID edited: the groove into a USER first (a factory one: the first free USER; a USER:
 * itself), the bank on it, then the bank saved as ever (lnp_stage.c). 0: stored, *u its number; else what to say,
 * the groove not stored (the steps as they are, nothing lost) */
UI_SMALL static int lnp_grid_hits(void)                  /* the GRID has a hit (2.4) */
{
    uint32_t l, i, len = trk_len(TDRUM);
    for (l = 0; l < DRUM_LANES; l++)
        for (i = 0; i < len && i < NSTEP; i++)
            if (dstep_has(&TDRUM->dstep[i], l))
                return 1;
    return 0;
}
static uint32_t lnp_ga_x;                               /* (2.4: lnp_grv_auto's: the GRID it could not save) */
static uint8_t lnp_ga_reuse;                            /* (2.4: lnp_grv_auto's, lnp_ugw: lnp_song.c) */
UI_SMALL static int lnp_ugr_part(uint32_t s)            /* (2.4, Auditor B-P) another part of the loaded bank on USER s */
{
    uint32_t j;
    for (j = 0; j < LNP_SCN; j++)
        if (j != lnp_dscn() && lnp_scn[j].used == LNP_SCN_USED && (lnp_scn[j].drum & 1u) &&
            lnp_scn_groove(&lnp_scn[j]) == LNP_NGROOVE + 1u + s)
            return 1;
    return 0;
}
UI_SMALL static const char *lnp_grv_keep(uint32_t *u)
{
    uint32_t g = lnp_drum_grv(), s;
    int rc;
    if (!lnp_grid_hits())                                /* (2.4, QA B-5: emptied, no USER needed; every USER full */
        return "NO DRUM HITS";                           /* said NO FREE USER GROOVE and stopped there) */
    if (g > LNP_NGROOVE) {
        s = g - LNP_NGROOVE - 1u;
    } else {
        for (s = 0; lnp_ga_reuse && lnp_cur < LNP_SONGS && s < LNP_UGR &&
                    (lnp_ugw[s] != lnp_cur + 1u || lnp_ugr_hash(s) != lnp_ugh[s] || lnp_ugr_in(s, lnp_cur) || lnp_ugr_part(s)); s++)
            ;                                            /* (the autosave: the USER this bank's autosave wrote, not kept
                                                          * by a SAVE held since, no other bank on it, no other part of
                                                          * this one: Auditor B-P, PARTS ON) */
        if (!lnp_ga_reuse || s >= LNP_UGR)
            for (s = 0; s < LNP_UGR && (lnp_ugr(s) || lnp_ugr_in(s, LNP_NONE)); s++)
                ;                                        /* (2.4, Auditor M4: a USER cleared that a bank still names: not free) */
        if (s >= LNP_UGR)
            return "NO FREE USER GROOVE";
    }
    rc = lnp_grv_store(s);
    if (!rc && g <= LNP_NGROOVE && lnp_ga_reuse && lnp_cur < LNP_SONGS) {
        lnp_ugw[s] = (uint8_t)(lnp_cur + 1u);            /* (a factory groove's first autosave: a draft this bank may take
                                                          * again; written any other way: the player's, lnp_ugr_save) */
        lnp_ugh[s] = lnp_ugr_hash(s);
        lnp_set_touch();
    }
    *u = s + 1u;
    return rc == 1 ? "NO DRUM HITS" : rc == 4 ? "GROOVES FULL: CLEAR ONE" : rc ? "GROOVE NOT SAVED" : 0;
}
UI_SMALL static int lnp_grv_noroom(const char *gm)    /* (2.3.1) lnp_grv_keep's no room: nothing saved with it */
{
    return str_eq(gm, "NO FREE USER GROOVE") || str_eq(gm, "GROOVES FULL: CLEAR ONE");
}
UI_SMALL static void lnp_grv_qn(const char *w, uint32_t us)   /* USER us's question, how many banks play it in all */
{
    char q[24];
    uint32_t n = lnp_ugr_in(us, LNP_NONE);
    str_cpy(q, w, sizeof q);
    fmt_int(q + str_len(q), (int32_t)n);
    str_cpy(q + str_len(q), n == 1u ? " BANK" : " BANKS", sizeof q - str_len(q));
    ui_message(q);
    ui.msg_t = UI_ARM_T;
}
UI_SMALL static void lnp_knob_grv(uint32_t slot, int32_t steps) /* (2.3) GROOVE: KNOB 1 the bank's drums (loaded), KNOB 2
                                                                  * the USER, STORE into it, CLEAR it (SAVE twice) */
{
    int rc;
    uint32_t us = lnp_gst % LNP_UGR;
    char m[24];
    lnp_gen++;
    if (slot == 0u) {
        lnp_drum_pick(lnp_dscn(), steps, EN_K1);
        return;
    }
    if (slot == 1u) {
        lnp_gst = (uint8_t)clamp((int32_t)lnp_gst + steps, 0, (int32_t)LNP_UGR - 1);
        ui.arm = 0;
        return;
    }
    if (slot == 2u && !lnp_act_run) {                /* (2.6, UX) KNOB 3: the drums' LEVEL (KIT's KNOB 2, MIX's) */
        song.g[G_DRLVL] = (int16_t)clamp(song.g[G_DRLVL] + accel(EN_K1 + 2u, steps, 127), 0, 127);
        ui.arm = 0;
        return;
    }
    if (steps <= 0)
        return;
    if (lnp_audio_busy() || lnp_show) {              /* (2.3, Auditor B2: STORE, CLEAR write the flash: stopped only,
                                                      * as any save; nothing done, nothing armed) */
        ui.arm = 0;
        ui_message(slot == 2u ? "STOP TO STORE" : "STOP TO CLEAR");
        return;
    }
    if (slot == 2u) {                                /* STORE: the drum steps into this USER (full: SAVE twice) */
        uint32_t o = lnp_ugr_in(us, lnp_cur);            /* (2.5, QA Web S-1, S-2: other banks on it, cleared or not) */
        if ((lnp_ugr(us) || o) && !lnp_armed(0xDAu, "STORE")) {   /* (the USER named after it: 23 letters) */
            if (o && ui.arm == 0xDAu)
                lnp_grv_qn("AGAIN: STORE, ", us);
            return;
        }
        rc = lnp_grv_store(us);
        if (!rc && lnp_cur < LNP_SONGS) {                /* (2.5, QA Web S-5: the bank on it too, before it is said: cut */
            lnp_set_save();                              /* right after, the bank came back on its old groove) */
            if (!lnp_setobj_xip || lnp_setobj_xip->scn[lnp_cur][lnp_dscn()].drum != lnp_scn[lnp_dscn()].drum)
                rc = 2, lnp_set_touch();                 /* (not written: said, tried again by itself) */
        }
        str_cpy(m, "STORED IN USER ", sizeof m);
        m[15] = (char)('1' + us), m[16] = 0;
        ui_message(rc == 1 ? "NO DRUM HITS" : rc == 4 ? "GROOVES FULL: CLEAR ONE" : rc ? "SAVE FAILED" : m);
    } else if (slot == 3u) {
        if (!lnp_ugr(us)) {
            ui_message("EMPTY GROOVE");
        } else if (lnp_armed(0xDBu, "CLEAR")) {
            rc = lnp_ugr_save(us, 1);
            if (!rc && lnp_drum_grv() == LNP_NGROOVE + 1u + us)
                lnp_groove_put(LNP_NGROOVE + 1u + us);   /* (the bank's: what is heard and shown, emptied too) */
            if (!rc)
                lnp_ga_x = 0;                            /* (QA N-1: an autosave that found no USER: tried again) */
            ui_message(rc ? "CLEAR FAILED" : "GROOVE CLEARED");
        } else if (ui.arm == 0xDBu && lnp_ugr_in(us, lnp_cur)) {
            lnp_grv_qn("AGAIN: CLEAR, ", us);            /* (QA N-2: other banks play it: how many in all; the same
                                                          * second SAVE; UX: "AGAIN: CLEAR, 2 BANKS") */
        }
    }
    return;
}
UI_SMALL static void lnp_knob_pat(uint32_t slot, int32_t steps) /* REC on / off, UNDO the last note, CLEAR (twice), MODE PAT / OFF */
{
    uint32_t ti = song.sel;
    if (is_drum(TSEL) || ti >= NPART)
        return;
    if (slot == 0u) {
        arp_prec = steps > 0 ? (uint8_t)(ti + 1u) : 0u;
        if (steps > 0 && (arp_plen[ti] >= ARP_PATN || arp_psteps(ti) >= ARP_PSTEPS))
            ui_message("PAT FULL: UNDO / CLEAR");
    } else if (slot == 4u && steps > 0 && arp_plen[ti]) {   /* UNDO: the last note, or a run one step shorter */
        uint8_t *e = &arp_pat[ti][arp_plen[ti] - 1u];
        if (*e >= 0x80u && pat_dur(*e) > 1u)
            (*e)--;
        else
            arp_plen[ti]--;
    } else if (slot == 5u && steps > 0 && arp_plen[ti] && lnp_armed(0xD8u, "CLEAR PAT")) {
        arp_plen[ti] = 0;
        ui_message("PAT CLEARED");
    } else if ((slot == 4u || slot == 5u) && steps > 0 && !arp_plen[ti]) {
        ui_message("PAT EMPTY");                     /* (said, not silent: Jim J4; 2.3.1, the coordinator: not "NOTHING
                                                      * TO UNDO", SAVE's undo not named) */
    } else if (slot == 1u) {                         /* MODE: PAT / OFF (KNOB 2; KNOB 4 is ACTION) */
        TSEL->p[P_AMODE] = (int16_t)(steps > 0 ? AM_PAT : AM_OFF);
    } else if (slot == 2u) {                         /* (0.9, Jim) BANK: none (1.2.3; was OWN), P01.. the bank's, heard */
        int32_t at = arp_pref[ti] && lnp_patrec(arp_pref[ti] - 1u) ? (int32_t)arp_pref[ti] : 0, d = steps > 0 ? 1 : -1;
        const lnp_patrec_t *r = 0;
        for (at += d; at > 0 && at <= (int32_t)LNP_NPAT && !(r = lnp_patrec((uint32_t)at - 1u)); at += d)
            ;
        arp_prec = 0;
        if (r) {
            lnp_pat_load(ti, r->ev, r->len, (uint32_t)at);
        } else if (at <= 0 && arp_pref[ti]) {        /* (1.2.3) before P01: no pattern (one recorded, not banked yet,
                                                          * stays: BANK only leaves a bank's) */
            lnp_pat_load(ti, 0, 0u, 0u);
        }
    }
    arp_pgen++;
    return;
}
UI_SMALL static void lnp_knob_set(uint32_t slot, int32_t steps)
{
    if (slot == 0u && lnp_spk) {                        /* (1.2.1) the picker: NEW SONG, then the saved songs */
        uint8_t l[LNP_SONGS];
        uint32_t c, n = lnp_pk_list(l, &c);
        c = (uint32_t)clamp((int32_t)c + steps, 0, (int32_t)n);
        lnp_addk = c ? l[c - 1u] : 0xFFu;
        ui.arm = 0;
    } else if (slot == 0u) {
        lnp_pos = (uint8_t)clamp((int32_t)lnp_pos + steps, 0, lnp_set.n);
        ui.arm = 0;
    } else if (slot == 2u && lnp_pos < lnp_set.n) {   /* MOVE: one place up / down */
        int32_t to = clamp((int32_t)lnp_pos + (steps > 0 ? 1 : -1), 0, (int32_t)lnp_set.n - 1);
        uint8_t t = lnp_set.slot[to];
        lnp_set.slot[to] = lnp_set.slot[lnp_pos];
        lnp_set.slot[lnp_pos] = t;
        lnp_pos = (uint8_t)to;
        lnp_set_touch();
    } else if (slot == 3u && steps > 0 && lnp_pos < lnp_set.n) {
        static uint32_t t4;                              /* (2.2, Auditor L4 of 2.1: KNOB 4's last detent; asked by */
        static uint8_t ask4;                             /* it: the answer a detent after a rest, as the bank wheel's
                                                          * LNP_BW_REST, so a fast turn never answers its own question) */
        uint32_t now = fm1_ms;
        int rest = now - t4 >= 400u;
        t4 = now;
        if (ask4 && !rest && lnp_nsv) {
            lnp_gen++;
            return;
        }
        ask4 = 0;
        lnp_nsv_src = LNP_NS_KNOB(EN_K1 + 3u);          /* (2.1, S21-10: KNOB 4 again, on the same row) */
        if (!lnp_nsv_hold(lnp_pos))                      /* (1.4.4, QF-04: rehearsal, NOT SAVED: again goes) */
            lnp_go(lnp_set.slot[lnp_pos]);
        else
            ask4 = 1;                                    /* (asked now) */
    } else if (slot == 4u && lnp_pos < lnp_set.n && lnp_armed(0xDCu, "REMOVE")) {   /* (the song stays in SONGS) */
        uint32_t i;
        for (i = lnp_pos; i + 1u < lnp_set.n; i++)
            lnp_set.slot[i] = lnp_set.slot[i + 1u];
        lnp_set.n--;
        lnp_set_touch();
        ui_message("REMOVED FROM THE LIST");
    }
    lnp_gen++;
    return;
}
UI_SMALL static void lnp_knob_song(uint32_t slot, int32_t steps)
{
    uint32_t i;
    if (slot == 0u) {
        song.g[G_BPM] = (int16_t)clamp(song.g[G_BPM] + accel(EN_K1, steps, GP[G_BPM].max - GP[G_BPM].min), GP[G_BPM].min,
                                       GP[G_BPM].max);
    } else if (slot == 1u) {
        song.g[G_SWING] = (int16_t)clamp(song.g[G_SWING] + steps, GP[G_SWING].min, GP[G_SWING].max);
    } else if (slot == 2u) {
        int32_t r = ((int32_t)trk[0].p[P_ROOT] + steps % 12 + 12) % 12;
        for (i = 0; i < NPART; i++)
            trk[i].p[P_ROOT] = (int16_t)r;
    } else if (slot == 3u) {
        int32_t s = clamp(trk[0].p[P_SCALE] + steps, TP[P_SCALE].min, TP[P_SCALE].max);
        for (i = 0; i < NPART; i++)
            trk[i].p[P_SCALE] = (int16_t)s;
    }
    if (slot < 4u && lnp_cur != LNP_NONE)
        lnp_hdr_touch();                             /* (saved by itself, Jim O1) */
    lnp_gen++;
    return;
}
UI_SMALL static void lnp_knob_name(uint32_t slot, int32_t steps)
{
    uint32_t i;
    lnp_nm_sync();
    if (lnp_cur == LNP_NONE)
        return;
    if (slot == 1u) {                                /* (Jim O2: as PART NAME, KNOB 2 the position, KNOB 3 the letter) */
        lnp_nm_pos = (uint8_t)clamp((int32_t)lnp_nm_pos + steps, 0, 11);
    } else if (slot == 2u) {                         /* the character: A..Z first after the space, wrapping */
        lnp_nm[lnp_nm_pos] = lnp_char_step(lnp_nm[lnp_nm_pos], steps);
        lnp_hdr_touch();
    } else if (slot == 0u) {                         /* SIG: the song's time signature (MIX gone, Jim 2026-12-04) */
        lnp_sig_now = (uint8_t)clamp((int32_t)lnp_sig_now + steps, 0, (int32_t)LNP_NSIG - 1);
        lnp_hdr_touch();
    } else if (slot == 5u && steps > 0) {            /* DEL: the character out, the rest moves left */
        for (i = lnp_nm_pos; i < 11u; i++)
            lnp_nm[i] = lnp_nm[i + 1u];
        lnp_nm[11] = ' ';
        lnp_hdr_touch();
    }
    lnp_gen++;
    return;
}
/* SOUNDS, KNOB 1: the keys play the track that sounds (a drum sound: DR; a synth sound with DR selected: T1) for a
 * while; the track selected before (lnp_pv_osel - 1) given back on an empty sound, on leaving, before STORE / CLEAR */
UI_SMALL static void lnp_pv_keys(uint32_t kind)
{
    uint32_t orig = lnp_pv_osel ? lnp_pv_osel - 1u : song.sel;
    uint32_t want = kind == LNP_SND_DRUM ? TRK_DRUM : kind == LNP_SND_EMPTY ? orig : orig < NPART ? orig : 0u;
    if (want != orig) {
        if (!lnp_pv_osel)
            lnp_pv_osel = (uint8_t)(orig + 1u);
        track_select(want);
    } else if (lnp_pv_osel) {
        track_select(orig);
        lnp_pv_osel = 0;
    }
}
/* SOUNDS, KNOB 1: sound n heard on a track that can take it (a drum sound: the drums; else the selected synth track) */
UI_SMALL static void lnp_pv_hear(uint32_t n)
{
    const lnp_song_t *s = lnp_song(lnp_cur);
    uint32_t ti, i;
    track_t *t;
    if (lnp_snd_kind(s, n) == LNP_SND_EMPTY)
        return;
    ti = lnp_snd_kind(s, n) == LNP_SND_DRUM ? TRK_DRUM : song.sel < NPART ? song.sel : 0u;
    if (lnp_pv.on && (lnp_pv.trk != ti || lnp_pv.cur != lnp_cur || lnp_pv.scn != lnp_scene))
        lnp_pv_end(1);
    t = &trk[ti];
    if (!lnp_pv.on) {
        lnp_pv.on = 1, lnp_pv.trk = (uint8_t)ti, lnp_pv.cur = lnp_cur, lnp_pv.scn = (uint8_t)lnp_scene;
        if (ti == TRK_DRUM)
            lnp_drlink();
        for (i = 0; i < P_NALL; i++)
            lnp_pv.p[i] = t->p[i];
        lnp_pv.eng = t->eng_req, lnp_pv.preset = t->preset, lnp_pv.user = t->user;
        lnp_pv.tsnd = ti == TRK_DRUM ? lnp_drum_snd : lnp_tsnd[ti];
        if (ti < NPART && lnp_pv.tsnd < LNP_SNDS)        /* (2.0, QA VIBE: the sound the player held keeps its level and
                                                          * pan while another is heard there, as MIX's rows: K3 then K1
                                                          * lost it) */
            lnp_mix_put(lnp_pv.tsnd, t->p[P_LEVEL], t->p[P_PAN]);
        if (ti < NPART) {
            memcpy(lnp_pv.pat, arp_pat[ti], ARP_PATN);
            lnp_pv.plen = arp_plen[ti];
            lnp_pv.pref = arp_pref[ti];
            lnp_pv.hush = lnp_hush;
        }
    }
    lnp_snd_to(t, s, n, 0);
    if (ti < NPART && n < LNP_SNDS && lnp_mix_k == lnp_cur + 1u && ((lnp_mix_has >> n) & 1u))
        t->p[P_LEVEL] = lnp_mix_lv[n], t->p[P_PAN] = lnp_mix_pn[n];   /* (heard as it was left: E30) */
    lnp_pv.snd = (uint8_t)n;
    if (ti < NPART) {
        t->p[P_MUTE] = 0;
        lnp_hush &= (uint8_t)~(1u << ti);
    }
}
/* PRESETS, SAVE twice: the selected track's sound into the song's sound SOUNDS has on its cursor, then SOUNDS */
/* STORE done (SOUNDS, LIBRARY): track t holds sound n now (as TO: the part's own until the song is saved), and another
 * track playing n takes what was stored: it played the sound's old values under its name (QA C15-1) */
UI_SMALL static void lnp_snd_stored(uint32_t n, uint32_t t)
{
    const lnp_song_t *s = lnp_song(lnp_cur);
    uint32_t i;
    if (is_drum(&trk[t]))
        return;                                          /* (2.0: the drums are no place) */
    lnp_tsnd[t] = (uint8_t)n;
    for (i = 0; i < NPART; i++)
        if (i != t && lnp_tsnd[i] == n)
            lnp_snd_to(&trk[i], s, n, 0);
}
/* LIBRARY (0.7, Jim 2026-12-08: play at once): KNOB 4 where SAVE stores the sound on the track (the song's sound
 * it plays, another of the 16, or a free user slot), SAVE a question over the page, SAVE again stores, HOME does not */
UI_SMALL static uint32_t lnp_ufree(void)
{
    uint32_t k;
    for (k = 0; k < UP_SLOTS && up_used(k); k++)
        ;
    return k;
}
UI_SMALL static uint32_t lnp_ldst(void)
{
    uint32_t n;
    if (lnp_ldest < LNP_LDST_END && (lnp_ldest >= LNP_LDST_USER || lnp_used(lnp_ldest / LNP_SNDS)))
        return lnp_ldest;
    if (lnp_cur == LNP_NONE)                             /* (no song: the first free user slot) */
        return LNP_LDST_USER + (lnp_ufree() % UP_SLOTS);
    n = is_drum(TSEL) ? lnp_drum_snd : lnp_tsnd[song.sel % 3u];
    return (uint32_t)lnp_cur * LNP_SNDS + (n < LNP_SNDS ? n : lnp_snd_sel < LNP_SNDS ? lnp_snd_sel : 0u);
}
/* (1.1) "MYAT03": the song's name, its first four letters without spaces, and the sound; "U07"; 1: taken */
UI_SMALL static int lnp_ldst_txt(char *v)
{
    uint32_t n = lnp_ldst(), i, j;
    char nm[13];
    if (n >= LNP_LDST_USER) {
        up_slot_label(v, n - LNP_LDST_USER);
        return up_used(n - LNP_LDST_USER);
    }
    lnp_name(n / LNP_SNDS, nm);
    for (i = j = 0; nm[i] && j < 4u; i++)
        if (nm[i] != ' ')
            v[j++] = nm[i] >= 'a' && nm[i] <= 'z' ? (char)(nm[i] - 32) : nm[i];
    v[j++] = (char)('0' + (n % LNP_SNDS + 1u) / 10u);
    v[j++] = (char)('0' + (n % LNP_SNDS + 1u) % 10u);
    v[j] = 0;
    return lnp_snd_kind(lnp_song(n / LNP_SNDS), n % LNP_SNDS) != LNP_SND_EMPTY;
}
UI_SMALL static void lnp_lib_col(void)
{
    char v[8];
    int on = lnp_ldst_txt(v);                            /* (1.1: taken bright, free dim) */
    draw_column(0, "TO", v, "", on ? VAL(0u) : C_DIM, -1, ICON_AUTO);   /* (1.4: SEND TO's KNOB 1) */
}
UI_SMALL static void lnp_ldst_knob(int32_t s)
{
    uint32_t was = lnp_ldst(), k = lnp_ufree(), g;
    int32_t n = (int32_t)was, d = s > 0 ? 1 : -1, a = accel(EN_K1, s, 1000);
    if (a != s && n < (int32_t)LNP_LDST_USER + (d < 0)) {   /* (1.2.3, Jim 2026-12-12) turned fast: a song at a time (its
                                                         * sound 1), then USER; in USER, the turn's speed */
        g = (uint32_t)n / LNP_SNDS;
        if (d > 0) {
            for (g++; g < LNP_SONGS && !lnp_used(g); g++)
                ;
            n = g < LNP_SONGS ? (int32_t)(g * LNP_SNDS) : (int32_t)LNP_LDST_USER;
        } else if (n == (int32_t)LNP_LDST_USER || n % (int32_t)LNP_SNDS == 0) {
            for (g = n == (int32_t)LNP_LDST_USER ? LNP_SONGS : g; g-- && !lnp_used(g);)
                ;
            n = g < LNP_SONGS ? (int32_t)(g * LNP_SNDS) : n;
        } else {
            n -= n % (int32_t)LNP_SNDS;
        }
        s = 0;
    } else if (a != s && n >= (int32_t)LNP_LDST_USER) {
        s = a;
    }
    for (; s; s -= d) {                                  /* (1.1: the songs there, in order, then U01..) */
        int32_t m = n + d;
        while (m >= 0 && m < (int32_t)LNP_LDST_USER && !lnp_used((uint32_t)m / LNP_SNDS))   /* (a song not there: */
            m = d > 0 ? (m / (int32_t)LNP_SNDS + 1) * (int32_t)LNP_SNDS : m / (int32_t)LNP_SNDS * (int32_t)LNP_SNDS - 1;   /* past it) */
        if (m < 0 || m >= (int32_t)LNP_LDST_END)
            break;
        n = m;
    }
    lnp_ldest = (uint16_t)n;
    if (was < LNP_LDST_USER && lnp_ldest >= LNP_LDST_USER)   /* (0.9, Jim: into USER on the first free; KNOB 4 on */
        lnp_ldest = (uint16_t)(LNP_LDST_USER + (k < UP_SLOTS ? k : 0u));   /* through U01..U144, a used one: REPLACE) */
    if (lnp_lconf)
        lnp_lconf = 0, ui.force = 1;
}
UI_SMALL static int lnp_lib_box(void)                    /* the question, over BROWSE's graph (SEND TO) */
{
    static uint32_t last;
    char nm[16], v[8], to[20], old[20];
    uint32_t h, n = lnp_ldst(), rp = lnp_ldst_txt(v);
    const char *ask = lnp_bw(lnp_usub_on() == 1u ? (lnp_lconf ? "SAVE AGAIN: REPLACE" : rp ? "SAVE: REPLACE  HOME: BACK"
                                                                                          : "SAVE: SEND   HOME: BACK")
                                                 : rp ? "SAVE: REPLACE   HOME: NO" : "SAVE: STORE   HOME: NO");
    lnp_up_name(nm);
    str_cpy(to, rp ? "REPLACE " : n >= LNP_LDST_USER ? "TO USER " : "TO ", 20);
    str_cpy(to + str_len(to), v, 8);
    old[0] = 0;
    if (rp) {                                            /* (0.9: what is there now, replaced) */
        str_cpy(old, "NOW: ", 20);
        if (n >= LNP_LDST_USER)
            up_name(n - LNP_LDST_USER, old + 5);
        else
            lnp_snd_label12(old + 5, n / LNP_SNDS, n % LNP_SNDS);
    }
    h = str_hash(str_hash(str_hash(str_hash(2166136261u, nm), to), old), ask);
    if (!ui.force && h == last)
        return 1;
    last = h;
    cv_begin(240, H_GRAPH, C_BLACK);
    cv_oy = 0;
    lng_nm = nm;
    lnp_big(12, nm, C_WHITE, 1, 1);
    lng_nm = 0;
    lnp_big(48, to, C_AMB, 1, 1);
    cv_rect(2, 2, 236, 2, C_AMB), cv_rect(2, H_GRAPH - 4, 236, 2, C_AMB);   /* (0.9: the frame after the big */
    cv_rect(2, 2, 2, H_GRAPH - 4, C_AMB), cv_rect(236, 2, 2, H_GRAPH - 4, C_AMB);   /* texts: lnp_big moved its edge) */
    if (old[0])
        cv_text(120 - (int32_t)text_w(&FONT_S, old) / 2, 76, &FONT_S, old, C_DIM);
    cv_text(120 - (int32_t)text_w(&FONT_S, ask) / 2, 96, &FONT_S, ask, C_GRAY);
    cv_blit_from(0, Y_GRAPH, 0);
    ui.graph_top = 1;
    return 1;
}
/* SEND TO (BROWSE's USE, 1.4.1: the track's sound): asked, then stored where TO says */
UI_SMALL static int lnp_lib_store(void)                  /* 1: stored (1.4) */
{
    uint32_t n = lnp_ldst(), t = song.sel, k, m, u = UP_SLOTS;
    char nm[16], b[24];
    if (u < UP_SLOTS && !up_used(u)) {
        ui_message("EMPTY SLOT");
        return 0;
    }
    if (lnp_audio_busy()) {                              /* (a flash write: stopped only; 2.3: not counting in) */
        lnp_lconf = 0, ui.force = 1;
        ui_message("STOP TO SAVE");
        return 0;
    }
    if (u >= UP_SLOTS && is_drum(TSEL)) {               /* (2.0: the drums are the song's own, no place, no USER sound) */
        ui_message("THE DRUMS: KIT PAGE");
        return 0;
    }
    if (u < UP_SLOTS && n == LNP_LDST_USER + u) {
        ui_message("THE SAME SLOT");
        return 0;
    }
    if (!lnp_lconf) {
        lnp_lconf = 1, ui.force = 1;
        return 0;
    }
    lnp_lconf = 0, ui.force = 1;
    if (n >= LNP_LDST_USER) {
        k = n - LNP_LDST_USER;
        str_cpy(b, up_used(k) ? "REPLACED " : "SAVED AS ", 24);
        if (u < UP_SLOTS ? up_putc(k, up_crec(u)) != 0 : up_store(k, lnp_up_name(nm)) != 0) {
            ui_message("SAVE FAILED");
            return 0;
        }
        up_slot_label(b + 9, k);
        ui_message(b);
        return 1;
    }
    k = n / LNP_SNDS, m = n % LNP_SNDS;
    if (lnp_put_snd_to(k, m, t, u) != 0) {
        ui_message("STORE FAILED");
        return 0;
    }
    if (k != lnp_cur || u < UP_SLOTS) {                  /* (1.1: another song, or a user slot: said, the page stays) */
        uint32_t i;
        for (i = 0; k == lnp_cur && i < NPART; i++)      /* (1.4, QA C15-1: a track playing that sound takes the one sent,
                                                          * a song SAVE keeps it) */
            if (lnp_tsnd[i] == m)
                lnp_snd_to(&trk[i], lnp_song(k), m, 0);
        lnp_ldst_txt(nm);
        str_cpy(b, "STORED IN ", 24);
        str_cpy(b + 10, nm, 12);
        ui_message(b);
        return 1;
    }
    lnp_snd_stored(m, t);
    lnp_snd_sel = (uint8_t)m;
    lnp_open_graph(GR_LSND);
    ui_message("PRESET STORED");
    return 1;
}
/* (2.0, coordinator and UX 2026-12-17) PUT ON: BROWSE's USE puts the sound heard into the song: a place 1-16 (the one
 * that holds it already: ALREADY HERE, SAVE does nothing there; else the first free, else the chosen sound's), no player
 * to pick. A place taken by another sound: SAVE asks once (SAVE AGAIN: REPLACE). Then that place is the chosen sound. Rows past the 16: OTHER SONG...,
 * USER... (SEND TO, on it). (1.4.1's rows T1 T2 T3: gone, as the tracks) */
UI_SMALL static uint32_t lnp_pon_on(void)                /* 0 off; LNP_PON_BRW */
{
    if (lnp_pon_src && (ui.page != lnp_pon_pg || ui.home || ui.menu || lnp_stage || lnp_cur == LNP_NONE))
        lnp_pon_src = 0;
    return lnp_pon_src;
}
UI_SMALL static uint32_t lnp_pon_rows(void) { return LNP_PON_NPL + 2u; }
UI_SMALL static uint32_t lnp_pon_same(void)              /* the place that holds the sound heard already, else LNP_NONE */
{
    const lnp_song_t *s = lnp_song(lnp_cur);
    uint32_t m, u = TSEL->user, e, p;
    for (m = 0; m < LNP_SNDS; m++) {
        e = s->snd[m].engine, p = s->snd[m].preset;
        lnp_fac_live(&e, &p);                            /* (2.6: as it is now) */
        if (lnp_snd_kind(s, m) == LNP_SND_PART && (u ? lnp_su(&s->snd[m]) == u
                                                     : !lnp_su(&s->snd[m]) && e == TSEL->eng_req && p == TSEL->preset))
            return m;
    }
    return LNP_NONE;
}
UI_SMALL static int lnp_pon_taken(uint32_t r)            /* (the VIBE's grid too) place r holds another sound */
{
    return r < LNP_PON_NPL && r != lnp_pon_same() && lnp_snd_kind(lnp_song(lnp_cur), r) != LNP_SND_EMPTY;
}
UI_SMALL static void lnp_pon_open(uint32_t src)          /* src: LNP_PON_BRW */
{
    uint32_t m;
    (void)src;
    lnp_pon_src = LNP_PON_BRW, lnp_pon_pg = (uint8_t)ui.page;
    lnp_pon_cf = 0, lnp_act = 0;
    if ((m = lnp_pon_same()) == LNP_NONE)
        for (m = 0; m < LNP_SNDS && lnp_snd_kind(lnp_song(lnp_cur), m) != LNP_SND_EMPTY; m++)
            ;
    lnp_pon_row = (uint8_t)(m < LNP_SNDS ? m : lnp_place < LNP_SNDS ? lnp_place : 0u);
    ui.arm = 0, ui.force = 1;
}
UI_SMALL static void lnp_pon_label(char *b, uint32_t r)  /* row r: what place r holds (b holds 16) */
{
    if (r < LNP_PON_NPL)
        lnp_snd_label12(b, lnp_cur, r);
    else
        b[0] = 0;
}
static const char *const LNP_PON_T[2] = {"OTHER BANK...", "USER..."};
UI_SMALL static const char *lnp_pon_tag(uint32_t r)
{
    static char t[4];
    if (r >= LNP_PON_NPL)
        return LNP_PON_T[(r - LNP_PON_NPL) & 1u];
    t[0] = r >= 9u ? '1' : (char)('1' + r), t[1] = r >= 9u ? (char)('0' + r - 9u) : 0, t[2] = 0;
    return t;
}
UI_SMALL static void lnp_pon_cols(void)
{
    lnp_act_cols(3);
    draw_column(0, "ON", lnp_pon_row < LNP_PON_NPL ? lnp_pon_tag(lnp_pon_row) : lnp_pon_row == LNP_PON_NPL ? "BANK" : "USER",
                "", VAL(0u), -1, ICON_AUTO);
    draw_column(1, "", "", "", C_DIM, -1, ICON_AUTO);
    draw_column(2, "", "", "", C_DIM, -1, ICON_AUTO);
}
UI_SMALL static int lnp_pon_box(void)                    /* the rows, over the page's graph (4 seen, the cursor's) */
{
    static uint32_t last;
    char nm[16], b[16];
    uint32_t r, n = lnp_pon_rows(), h, f;
    const char *ask;
    lnp_up_name(nm);
    ask = lnp_bw(lnp_pon_row >= LNP_PON_NPL ? "SAVE: SEND TO  HOME: BACK"
                 : lnp_pon_row == lnp_pon_same() ? "ALREADY HERE   HOME: BACK"
                 : lnp_pon_taken(lnp_pon_row) ? "SAVE: REPLACE  HOME: BACK" : "SAVE: PUT HERE  HOME: BACK");
    h = str_hash(str_hash(2166136261u, nm), ask) ^ (lnp_pon_row << 8) ^ n ^ (uint32_t)lnp_gen << 12;
    if (!ui.force && h == last)
        return 1;
    last = h;
    f = (uint32_t)clamp((int32_t)lnp_pon_row - 1, 0, (int32_t)n - 4);
    cv_begin(240, H_GRAPH, C_BLACK);
    cv_oy = 0;
    cv_text(120 - (int32_t)text_w(&FONT_S, "PUT IN BANK?") / 2, 4, &FONT_S, "PUT IN BANK?", C_WHITE);   /* (2.1, Jim; 2.5, UX
                                                          * I3: the preset under it, a title every language has) */
    lng_nm = nm;
    cv_text(120 - (int32_t)text_w(&FONT_S, nm) / 2, 20, &FONT_S, nm, C_HI);
    lng_nm = 0;
    for (r = f; r < n && r < f + 4u; r++) {
        int32_t y = 39 + (int32_t)(r - f) * 17;
        lnp_pon_label(b, r);
        lng_nm = r < LNP_PON_NPL && lnp_snd_kind(lnp_song(lnp_cur), r) != LNP_SND_EMPTY ? b : 0;
        lnp_row(y, r < LNP_PON_NPL ? lnp_pon_tag(r) : "", r < LNP_PON_NPL ? b : lnp_pon_tag(r), r == lnp_pon_row,
                r < LNP_PON_NPL ? C_HI : C_GRAY, 0, 0);
        lng_nm = 0;
    }
    cv_text(120 - (int32_t)text_w(&FONT_S, ask) / 2, 108, &FONT_S, ask, C_GRAY);
    cv_blit_from(0, Y_GRAPH, 0);
    ui.graph_top = 1;
    return 1;
}
UI_SMALL static void lnp_pon_knob(int32_t s)
{
    lnp_pon_row = (uint8_t)clamp((int32_t)lnp_pon_row + s, 0, (int32_t)lnp_pon_rows() - 1);
    lnp_pon_cf = 0, ui.force = 1;
}
UI_SMALL static void lnp_pon_save(void)
{
    uint32_t r = lnp_pon_row, t = song.sel;
    char b[24];
    if (r >= LNP_PON_NPL) {                              /* OTHER SONG..., USER...: SEND TO, on it */
        lnp_pon_src = 0, lnp_usub = 1, lnp_usub_pg = (uint8_t)ui.page, lnp_lconf = 0;
        lnp_ldest = (uint16_t)(r == LNP_PON_NPL ? 0xFFFFu : LNP_LDST_USER + lnp_ufree() % UP_SLOTS);
        return;
    }
    if (lnp_audio_busy()) {                              /* (a flash write: stopped only; 2.3: not counting in) */
        ui_message("STOP TO SAVE");
        return;
    }
    if (r == lnp_pon_same()) {                           /* (UX: no copy by accident; the VIBE's ALREADY HERE) */
        ui_message("ALREADY HERE");
        return;
    }
    if (lnp_pon_taken(r)) {                              /* (2.0, QA VB-40: a question armed, as the others: "AGAIN:
                                                          * REPLACE 3" in the bar, a knob turned or HOME is a no) */
        str_cpy(b, "REPLACE ", sizeof b);
        str_cpy(b + 8, lnp_pon_tag(r), sizeof b - 8u);
        if (!lnp_armed(0xD6u, b))
            return;
    }
    if (t >= NPART || lnp_put_snd_to(lnp_cur, r, t, UP_SLOTS) != 0) {
        ui_message("STORE FAILED");
        return;
    }
    lnp_snd_stored(r, t);                                /* (the player heard: place r now, the chosen sound) */
    trk[t].p[P_MUTE] = 0;
    lnp_bun_take();                                      /* (1.4.3: put on, kept) */
    lnp_place = (uint8_t)r;
    lnp_scn[lnp_parts_on ? lnp_scene % LNP_SCN : 0u].snd[lnp_parts_on ? t : 0u] = (uint8_t)r;
    lnp_set_touch();
    lnp_gen++;
    str_cpy(b, lnp_pon_tag(r), sizeof b);
    str_cpy(b + str_len(b), ": ", sizeof b - str_len(b));
    lnp_snd_label12(b + str_len(b), lnp_cur, r);
    lnp_pon_src = 0;
    ui_message(b);
}
/* (2.1, risks R1) PLACES > STORE asked over the edited USER sound the player has (STORE writes it there, every place
 * that plays it changes): other banks play it too, so the question names it and the banks, "STORE U12: IN 3 BANKS"
 * (this one counted; ERASE's count, lnp_user_in). Only here: the question as it was. The sound asked about is the
 * track's own, the one heard given back first (as STORE does) */
UI_SMALL static void lnp_store_qtxt(char *b, const char *l, uint32_t o)   /* "STORE U12: IN 3 BANKS": b holds 28 */
{
    char c[4];
    fmt_int(c, (int32_t)o + 1);
    str_cpy(b, "STORE ", 28);
    str_cpy(b + str_len(b), l, 28 - str_len(b));
    if (6u + str_len(l) + 5u + str_len(c) + 6u < sizeof ui.msg)   /* (the colon where it fits: "STORE U714 IN 27 BANKS") */
        str_cpy(b + str_len(b), ":", 28 - str_len(b));
    str_cpy(b + str_len(b), " IN ", 28 - str_len(b));
    str_cpy(b + str_len(b), c, 28 - str_len(b));
    str_cpy(b + str_len(b), " BANKS", 28 - str_len(b));
}
UI_SMALL static void lnp_store_q(uint32_t t)
{
    char b[28], l[5];
    uint32_t k, o;
    if (ui.arm != 0xD6u)
        return;
    lnp_pv_end(1);
    if (!lnp_snd_edited(t) || (k = user_of(TSEL)) >= UP_SLOTS || !(o = lnp_user_in(k, lnp_cur)))
        return;
    up_slot_label(l, k);
    lnp_store_qtxt(b, l, o);
    ui_message(b);
}
/* (2.1, QA fuzz B) STORE put the player on place n: the bank's chosen place now, as PUT IN BANK records it (loaded
 * again, that place plays); the same one already: nothing to write. 2.0's places only: with the parts (T1-T3,
 * LNP_PARTS_KEEP) STORE stores into a sound, the parts' sounds stay as their SCENES page made them */
UI_SMALL static void lnp_store_chosen(uint32_t n, uint32_t t)
{
    if (lnp_parts_on || is_drum(&trk[t % NTRK]) || n >= LNP_SNDS)
        return;
    lnp_place = (uint8_t)n;
    if (lnp_scn[0].snd[0] != n) {
        lnp_scn[0].snd[0] = (uint8_t)n;
        lnp_set_touch();
    }
}
/* (2.3, QA MU-01 / smk-fm1 G1 on 2.2) BANK PRESETS' KNOB 1 (and the presets' wheel there, its steps: lnp_lists_wheel)
 * heard row n over the preset its player holds, edited and not stored: as a bank change, "NOT SAVED: AGAIN TO GO" first
 * (lnp_nsv_ask: any other control a no, lnp_nsv_touch); the turn that asked never answers it, a detent after
 * LNP_DQ_REST within the 2 s does (as GROOVE's, lnp_drum_held). A row already heard over it (lnp_pv): asked before. 1:
 * held */
static int lnp_leave_held(uint32_t to);
UI_SMALL static int lnp_pv_held(uint32_t n)
{
    const lnp_song_t *s = lnp_song(lnp_cur);
    uint32_t o, ti;
    if (lnp_show || n >= LNP_SNDS || lnp_snd_kind(s, n) != LNP_SND_PART)
        return 0;                                    /* (an empty place heard nowhere; the drums: no preset's edit) */
    o = lnp_pv_osel ? lnp_pv_osel - 1u : song.sel;
    ti = o < NPART ? o : 0u;
    if ((lnp_pv.on && lnp_pv.trk == ti) || !lnp_snd_edited(ti))
        return 0;
    return lnp_leave_held(n);                        /* (2.7.x: one question for every way to another preset) */
}
/* (2.3.1) STORE: track t's sound into place n (BANK PRESETS' KNOB 4 STORE; SAVE held on a preset's pages, UX's
 * guardado-2.3.1 B): edited, into its own USER sound or, a factory preset, the first free one, which place n then
 * plays; *ko the USER slot written (UP_SLOTS: none, the place only). The failures said here; USER FULL by the caller */
enum { LNP_STO_OK, LNP_STO_NOPLACE, LNP_STO_FULL, LNP_STO_FAIL };
UI_SMALL static int lnp_store_do(uint32_t n, uint32_t t, uint32_t *ko)
{
    char nm[16], b[24];
    uint32_t k = UP_SLOTS, u0 = TSEL->user;
    int mine = user_of(TSEL) < UP_SLOTS, own = 0;   /* its own USER sound; own: place n on it already (written
                                                     * first) */
    lnp_pv_end(1);                               /* (the track's own sound, not one heard) */
    if (lnp_snd_edited(t)) {                     /* (2.1, the coordinator: a place is a preset or USER sound by
                                                  * reference, an edit is kept in a USER sound: its own, or a new
                                                  * one for a factory preset, which the place then plays; as the
                                                  * VIBE's STORE, VB-01) */
        k = mine ? user_of(TSEL) : lnp_ufree();
        if (k >= UP_SLOTS)
            return LNP_STO_FULL;
        own = mine && lnp_su(&lnp_song(lnp_cur)->snd[n]) == k + 1u;
        if (own && lnp_put_snd(n, t) != 0) {     /* (risks R1: its own USER sound on place n already: the place
                                                  * first, as it plays it, so a write that fails leaves both as
                                                  * they were; 2.2, Auditor L1 of 2.1: onto another place, the USER
                                                  * sound first, that place's old sound is not lost to a USER write
                                                  * that fails) */
            ui_message("STORE FAILED");
            lnp_gen++;
            return LNP_STO_FAIL;
        }
        if (up_store(k, lnp_up_name(nm)) != 0 || !up_used(k)) {
            if (own) {                           /* (the place written, on it as before; the edit still not
                                                  * stored) */
                lnp_snd_stored(n, t);
                lnp_store_chosen(n, t);
                str_cpy(b, "STORE FAILED: ", sizeof b), up_slot_label(b + 14, k);
                ui_message(b);
            } else {                             /* (nothing written) */
                ui_message("STORE FAILED");
            }
            lnp_gen++;
            return LNP_STO_FAIL;
        }
        TSEL->user = (uint16_t)(k + 1u);         /* (its values as stored: not edited, no NOT SAVED) */
    }
    if (own || lnp_put_snd(n, t) == 0) {
        lnp_snd_stored(n, t);
        lnp_store_chosen(n, t);
        *ko = k;
        return LNP_STO_OK;
    } else if (k < UP_SLOTS && mine) {           /* (2.2, L1: its own USER sound, stored, place n as it was) */
        *ko = k;
        return LNP_STO_NOPLACE;
    } else if (k < UP_SLOTS) {                   /* (risks R1: the new USER sound no place plays: gone again, the
                                                  * player on its preset as before, the edit still there; 2.2, L1:
                                                  * an erase that fails too leaves it, said, to be erased) */
        TSEL->user = u0;
        if (up_put(k, 0, 0) != 0) {
            str_cpy(b, "STORE FAILED: ", sizeof b), up_slot_label(b + 14, k);
            str_cpy(b + str_len(b), " LEFT", sizeof b - str_len(b));
            ui_message(b);
        } else {
            ui_message("STORE FAILED");
        }
    } else {
        ui_message("STORE FAILED");
    }
    return LNP_STO_FAIL;
}
/* (2.3.1, Jim; UX guardado-2.3.1 B) SAVE held on a preset's own pages (ENV, LFO, the track's FX, SEL, EDIT, ARP and
 * ARP 2), its sound edited: STORE as BANK PRESETS' (a factory preset into the first free USER sound, the place on it;
 * its own USER sound written over), then the bank. A USER sound other banks play: asked first ("STORE U01: IN 3
 * BANKS"), SAVE again does it (0xC9). No USER free: said, nothing saved, the edit kept. 0: not this case (the bank's
 * save as ever: another page, the drums, nothing edited) */
#define LNP_ARM_PSAVE 0xC9u
UI_SMALL static int lnp_on_preset_page(void)
{
    const page_t *pg = cur_page();
    if (lnp_stage || ui.home || ui.menu || song.sel >= NPART || is_drum(TSEL))
        return 0;
    return pg->fam == FAM_ENV || pg->fam == FAM_LFO || (pg->fam == FAM_FX && pg->scope == SC_TRACK) ||
           pg->fam == FAM_SCL || pg->fam == FAM_EDIT || (pg->fam == FAM_ARP && pg->graph == GR_NONE);
}
/* (2.3.1, Auditor L1) SAVE held's store question (LNP_ARM_PSAVE, lnp_stage.c's LNP_ARM_GSAVE) answered only where it
 * was asked: the bank, the track, the page, the row; elsewhere SAVE is SAVE again, not a yes to another USER sound */
static uint32_t lnp_sarm_at;
UI_SMALL static uint32_t lnp_sarm_ctx(void)
{
    return (lnp_cur & 0xFFu) << 24 | (song.sel & 0xFu) << 20 | (uint32_t)ui.page << 12 | (lnp_snd_sel & 0x3Fu) << 4 |
           (uint32_t)(lnp_stage != 0) << 2 | (uint32_t)(ui.home != 0) << 1 | (uint32_t)(ui.menu != 0);
}
UI_SMALL static void lnp_sarm(uint32_t id)              /* the question armed, here */
{
    ui.arm = (uint8_t)id, ui.arm_t = UI_ARM_T;
    lnp_sarm_at = lnp_sarm_ctx();
}
UI_SMALL static int lnp_sarm_is(uint32_t id)            /* armed, and still where it was asked */
{
    return ui.arm == id && lnp_sarm_at == lnp_sarm_ctx();
}
UI_SMALL static int lnp_preset_save_do(int st)          /* st: STAGE, with ENGINE's pads' moves (below) */
{
    uint32_t t = song.sel, n, k, o, ko = UP_SLOTS;
    char b[28], l[5];
    int mine, rc, was, bk = st, pg = lnp_on_preset_page(), lsnd = lnp_cur != LNP_NONE && !lnp_stage && !ui.home && !ui.menu && cur_page()->graph == GR_LSND;
    if (lnp_cur == LNP_NONE || (!lsnd && !st && !pg))
        return 0;
    if (pg && (cur_fam() == FAM_SCL ? lnp_hdr_t0 || lnp_unsaved() : cur_fam() == FAM_ARP && lnp_snd_arp_pat(t) && lnp_unsaved()))
        bk = 1;                                          /* (2.7.x: ROOT, SCALE and the PAT's arp are the bank's: with it) */
    if (!lnp_snd_edited(t) && (!pg || bk))
        return 0;
    if (lsnd && (t >= NPART || lnp_pv_osel || (lnp_pv.on && lnp_pv.trk == t) || lnp_tsnd[t % 3u] != lnp_snd_sel))
        return 0;                                        /* (2.3.1, the coordinator: BANK PRESETS, the row marked the
                                                          * edited preset the track plays, not one heard: it as well) */
    n = lnp_tsnd[t % 3u];
    if (lnp_bun_lent() != t && (n >= LNP_SNDS || lnp_snd_kind(lnp_song(lnp_cur), n) != LNP_SND_PART))
        return 0;
    was = lnp_unsaved_snd();
    if (!lnp_snd_edited(t)) {                            /* (2.7.x, Jim: a preset's page never saves the bank: its LEVEL, PAN */
        const lnp_snd_t *d = &lnp_song(lnp_cur)->snd[n % LNP_SNDS];   /* into its place; nothing turned: said) */
        if (lnp_bun_lent() == t ||
            (TSEL->p[P_LEVEL] == (LNP_SP(d, P_LEVEL) == LNP_LV5_OWN ? LNP_LV_DEF : LNP_SP(d, P_LEVEL) & 127) &&
             TSEL->p[P_PAN] == (LNP_SP(d, P_PAN) == LNP_PAN_OWN ? 0 : LNP_SP(d, P_PAN)))) {
            ui_message("NO CHANGES TO SAVE");
            return 1;
        }
        if (lnp_store_do(n, t, &ko) == LNP_STO_OK)
            lnp_set_save(), ui_message("PRESET STORED");
        return 1;
    }
    k = user_of(TSEL);
    mine = k < UP_SLOTS;
    if (mine && (o = lnp_user_in(k, lnp_cur)) != 0u && !lnp_sarm_is(LNP_ARM_PSAVE)) {
        up_slot_label(l, k);
        lnp_store_qtxt(b, l, o);
        lnp_sarm(LNP_ARM_PSAVE);
        lnp_say_saved(b);
        ui.msg_t = UI_ARM_T;
        return 1;
    }
    ui.arm = 0, ui.arm_t = 0;
    if (lnp_bun_lent() == t) {                           /* (2.4, QA Web G-1: opened from ALL PRESETS: it alone) */
        char nm[16];
        k = lnp_uedit - 1u;
        up_slot_label(l, k);
        str_cpy(b, "PRESET ", sizeof b);
        str_cpy(b + 7, l, sizeof b - 7);
        str_cpy(b + str_len(b), " SAVED", sizeof b - str_len(b));
        if (up_store(k, lnp_up_name(nm)) != 0 || !up_used(k))
            str_cpy(b, "STORE FAILED", sizeof b);
        else
            TSEL->user = (uint16_t)(k + 1u);
        lnp_say_saved(b);
        lnp_gen++;
        return 1;
    }
    rc = lnp_store_do(n, t, &ko);
    if (rc == LNP_STO_FULL) {
        lnp_say2("NO FREE USER PRESET", "FREE ONE IN ALL PRESETS");
        return 1;
    }
    if (rc == LNP_STO_FAIL)
        return 1;
    if (lnp_bun.on && lnp_bun.t == t)                    /* (2.5, QA Web: a USER opened from ALL PRESETS, this place's own: */
        lnp_bun_take();                                  /* HOME gave back its sound before the store, NOT SAVED) */
    up_slot_label(l, ko < UP_SLOTS ? ko : k);
    if (!bk && !was && !LNP_ED_STAGING())
        lnp_load_crc = lnp_cap_crc();                    /* (2.7.x: the preset alone; nothing else changed since the load) */
    if (bk && lnp_grv_edited()) {                              /* (the GRID edited too: with the bank, as SAVE held anywhere; */
        uint32_t u = 0;                                  /* 2.3.1, the coordinator: no room for its groove, the bank */
        const char *gm = lnp_grv_keep(&u);               /* not saved, the preset stored) */
        if (gm && lnp_grv_noroom(gm)) {
            str_cpy(b, "PRESET ", sizeof b);
            str_cpy(b + 7, l, sizeof b - 7);
            str_cpy(b + str_len(b), " SAVED", sizeof b - str_len(b));
            lnp_say2(b, gm);
            return 1;
        }
    }
    if (bk && lnp_put(lnp_cur, 1) != 0) {
        ui_message("SAVE FAILED");
        return 1;
    }
    lnp_set_save();
    if (mine) {
        str_cpy(b, "PRESET ", sizeof b);
        str_cpy(b + 7, l, sizeof b - 7);
        str_cpy(b + str_len(b), " SAVED", sizeof b - str_len(b));
    } else {
        str_cpy(b, "PRESET SAVED AS ", sizeof b);
        str_cpy(b + 16, l, sizeof b - 16);
    }
    if (bk)
        lnp_say2(b, "BANK SAVED");
    else
        lnp_say_saved(b);                                /* (2.7.x, Jim: the preset, not the bank; its place on it, above) */
    return 1;
}
UI_SMALL static int lnp_preset_save(void)
{
#if LNP_PADS                                             /* (2.7, UX: what ENGINE's pads moved is heard: stored with the */
    uint32_t t = song.sel;                               /* preset, on STAGE too; asked or failed: still the pads') */
    int r;
    lnp_eg_save(1);
    r = lnp_preset_save_do(lnp_stage && !lnp_show && lnp_eg_on() && t < NPART);
    if (r && !lnp_snd_edited(t))
        lnp_eg_keep();
    lnp_eg_save(0);
    return r;
#else
    return lnp_preset_save_do(0);
#endif
}
/* (2.3.1, UX guardado-2.3.1 C2) how many banks but skip play USER groove s (their stored parts' drums on it) */
UI_SMALL static uint32_t lnp_ugr_in(uint32_t s, uint32_t skip)
{
    uint32_t i, j, c = 0, g = LNP_NGROOVE + 1u + s;
    for (i = 0; i < LNP_SONGS; i++) {
        const lnp_scn_t *sc = i != skip && lnp_used(i) ? lnp_scn_of(i) : 0;
        for (j = 0; sc && j < LNP_SCN; j++)
            if (sc[j].used == LNP_SCN_USED && (sc[j].drum & 1u) && lnp_scn_groove(&sc[j]) == g) {
                c++;
                break;
            }
    }
    return c;
}
UI_SMALL static void lnp_knob_snd(uint32_t slot, int32_t steps)
{
    const lnp_song_t *s = lnp_song(lnp_cur);
    uint32_t n = lnp_snd_sel, t = song.sel, drum = is_drum(TSEL);
    if (lnp_cur == LNP_NONE)
        return;
    if (slot == 0u) {
        uint32_t to = (uint32_t)clamp((int32_t)lnp_snd_sel + steps, 0, LNP_SNDS - 1), h;
        if (to == lnp_snd_sel || lnp_pv_held(to))    /* (2.3, QA MU-01: the end stop nothing; over an edit, asked) */
            return;
        lnp_snd_sel = (uint8_t)to;
        ui.arm = 0;
        lnp_pv_keys(lnp_snd_kind(s, lnp_snd_sel));   /* (the keys play the track that sounds) */
        h = song.sel < NPART ? song.sel : 0u;
        if (lnp_pv.on && lnp_pv.trk == h && lnp_pv.tsnd == to && lnp_snd_kind(s, to) == LNP_SND_PART)
            lnp_pv_end(1);                           /* (2.3, QA MU-01: its own row again, its sound as it was there,
                                                      * the edit with it) */
        else
            lnp_pv_hear(lnp_snd_sel);                /* (heard as it is picked, given back on leaving) */
    } else if (slot == 2u) {                         /* LEVEL: the sound's, on the track that plays it (MIX gone) */
        uint32_t h = lnp_snd_trk(n);
        if (h >= NTRK) {                             /* (2.0, QA VIBE D9, the coordinator: a sound on no player, its
                                                      * level all the same, kept as MIX's rows: until SAVE, E30) */
            if (n >= LNP_SNDS || lnp_snd_kind(s, n) != LNP_SND_PART) {
                ui_message("EMPTY PLACE");
            } else {
                int32_t pn;
                int16_t v = (int16_t)clamp((int32_t)lnp_mix_val(n, &pn) + steps, TP[P_LEVEL].min, TP[P_LEVEL].max);
                lnp_mix_put(n, v, pn);
                if (lnp_pv.on && lnp_pv.snd == n && lnp_pv.trk < NPART)
                    trk[lnp_pv.trk].p[P_LEVEL] = v;      /* (heard: at that level) */
            }
        } else {
            int16_t v;
            if (h == TRK_DRUM)
                lnp_drlink();
            v = (int16_t)clamp(trk[h].p[P_LEVEL] + steps, TP[P_LEVEL].min, TP[P_LEVEL].max);
            trk[h].p[P_LEVEL] = v;
            if (h == TRK_DRUM)
                lnp_drlink();
            if (lnp_pv.on && lnp_pv.trk == h)
                lnp_pv.p[P_LEVEL] = v;               /* (browsing on it: kept when it is given back) */
        }
    } else if (slot == 1u && !lnp_act_run) {         /* (1.4.1, Jim: KNOB 2 neither puts the sound on a track nor selects
                                                     * one, ALGORITHM does: its column says where the sound plays) */
        return;
    } else if (steps <= 0) {
        return;
    } else if (lnp_pv_osel) {                        /* (a track lent to the keys: TO loads into it, kept; */
        if (slot != 1u)                              /* STORE / CLEAR: the track selected before, first) */
            lnp_pv_keys(LNP_SND_EMPTY);
        lnp_pv_osel = 0;
        lnp_knob_snd(slot, steps);
        return;
    } else if (slot == 1u) {                         /* TO (2.0): the sound chosen (it is in the song already) */
        if (lnp_snd_kind(s, n) == LNP_SND_EMPTY) {
            ui_message("EMPTY PLACE");
        } else if (!lnp_leave_held(n)) {
            if (lnp_pv.on && lnp_pv.snd == n && lnp_pv.trk < NPART)
                lnp_pv_keep();
            else
                lnp_pv_end(1);
            lnp_play_place(n);
            {                                        /* (QA NV-13: said, as PUT ON says it, "3: HOUSEORG") */
                char m[24];
                fmt_int(m, (int32_t)n + 1);
                str_cpy(m + str_len(m), ": ", sizeof m - str_len(m));
                lnp_snd_label12(m + str_len(m), lnp_cur, n);
                ui_message(m);
            }
        }
    } else if (slot == 4u && lnp_act_run) {          /* ENTRY (1.1, Jim 2026-12-11): NOW, or BAR (on the 1) */
        if (lnp_snd_kind(s, n) == LNP_SND_EMPTY) {
            ui_message("EMPTY PLACE");
        } else {
            lnp_entm ^= (uint16_t)(1u << n);         /* (the song's: saved with it, lnp_capture) */
            ui_message(LNP_ENTRY(n) ? "ENTRY: ARP ON THE 1" : "ENTRY: NOW");   /* (1.2: the arp waits, not the sound) */
            ui.msg_t = LNP_MSG_STAGE;                               /* (1.1.1: long enough to be read, Jim on the Elite) */
        }
    } else if (slot == 6u && lnp_snd_kind(s, n) != LNP_SND_PART) {   /* (2.1, QA F21-03: INIT is the row's, as STORE and
                                                      * CLEAR: no question on an empty place, nor on the drums) */
        ui_message(lnp_snd_kind(s, n) == LNP_SND_EMPTY ? "EMPTY PLACE" : "NOT ON DRUMS");
    } else if (slot == 6u && !lnp_pv.on && lnp_leave_held(n)) {   /* (2.7.x: INIT of another place: the edit said first) */
    } else if (slot == 6u && lnp_armed(0xDFu, "INIT")) {   /* INIT: place n's preset from its engine's start (2.1, QA
                                                      * F21-03: the row highlighted, was the KEY's; the keys on it, as TO) */
        lnp_pv_end(1);
        if (lnp_place_trk(n) != t)
            lnp_play_place(n);
        t = lnp_place_trk(n);
        if (t >= NPART) {
            ui_message("EMPTY PLACE");
        } else {
            track_select(t);
            sound_init(&trk[t]);                     /* (1.1: the engine's INIT preset) */
            ui_message("PRESET INIT");
        }
    } else if (slot == 5u && drum) {
        ui_message("THE DRUMS: KIT PAGE");              /* (2.0: the drums are no place) */
    } else if (slot == 5u && !lnp_armed(0xD6u, "STORE")) {
        lnp_store_q(t);                              /* (2.1, risks R1: a USER sound other banks play too, named) */
    } else if (slot == 5u) {                         /* STORE: the selected track's sound into sound n */
        char b[24];
        uint32_t k = UP_SLOTS;
        int rc = lnp_store_do(n, t, &k);
        if (rc == LNP_STO_OK) {
            str_cpy(b, "PRESET STORED", sizeof b);
            if (k < UP_SLOTS)
                str_cpy(b + 13, " IN ", sizeof b - 13), up_slot_label(b + 17, k);
            lnp_say_saved(b);                        /* (2.3.1, QA L231-1: a USER's number, 2.5 s) */
        } else if (rc == LNP_STO_NOPLACE) {          /* (2.2, L1: its own USER sound, stored (the player on it, its
                                                      * place plays it), place n as it was: said) */
            up_slot_label(b, k), str_cpy(b + str_len(b), " STORED, NOT PLACED", sizeof b - str_len(b));
            lnp_say_saved(b);
        } else if (rc == LNP_STO_FULL) {
            ui_message("USER FULL");
            lnp_gen++;
        }
    } else if (slot == 3u && lnp_snd_kind(s, n) != LNP_SND_EMPTY && lnp_armed(0xD7u, "CLEAR")) {
        uint32_t i, j;
        lnp_pv_end(1);
        if (lnp_tsnd[0] == n || lnp_tsnd[1] == n || lnp_tsnd[2] == n || lnp_drum_snd == n) {
            ui_message("IN USE: PLAYING NOW");   /* (2.0, QA QW-V20-E11) */
        } else if (lnp_put_snd(n, LNP_NONE) == 0) {
            for (i = 0; i < LNP_SCN; i++)            /* (the scenes playing it: that track silent) */
                for (j = 0; j < 3u; j++)
                    if (lnp_scn[i].snd[j] == n)
                        lnp_scn[i].snd[j] = LNP_NONE;
            lnp_set_touch();
            ui_message("PLACE CLEARED");
        } else {
            ui_message("CLEAR FAILED");
        }
    }
    lnp_gen++;
    return;
}
UI_SMALL static void lnp_knob_scn(uint32_t g, uint32_t slot, int32_t steps)
{
    const lnp_song_t *s = lnp_song(lnp_cur);
    uint32_t n = lnp_scn_count(), sc = lnp_scn_sel;
    if (lnp_cur == LNP_NONE)
        return;
    if (!lnp_parts_on && g == GR_LSCN2 && slot == 2u && lnp_scn_count()) {   /* (1.1, Jim) the song's COLOR */
        lnp_scn[0].col = (uint8_t)((lnp_scn[0].col & 0x80u) | (1u + (lnp_scn_col(0) + 8u + (uint32_t)(steps % 8)) % 8u));
        lnp_set_touch();
        return;
    }
    if (!lnp_parts_on && g == GR_LSCNL) {            /* (2.0, coordinator on QA QW-V20-E7: LINK is LAYER, by sound) */
        lnp_knob_layer(slot, steps);
        return;
    }
    if (!lnp_parts_on && (slot == 0u || (g == GR_LSCN2 && slot >= 2u)))
        return;                                      /* (0.7: the parts hidden, PART 1 only; its sends the sound's) */
    if (slot == 0u) {
        lnp_scn_sel = (uint8_t)clamp((int32_t)lnp_scn_sel + steps, 0, (int32_t)(n < LNP_SCN ? n : LNP_SCN - 1u));
        if (lnp_scn_sel < n)
            lnp_scene_apply(lnp_scn_sel, 0);         /* (heard as it is picked) */
        ui.arm = 0;
        lnp_gen++;
        return;
    }
    if (sc >= n) {                                   /* NEW: SAVE makes it (lnp_level_down), no knob does */
        ui_message("SAVE ADDS A PART");
        return;
    }
    if (g == GR_LSCN) {                              /* TRK 1..3: "--" or one of the song's synth sounds */
        uint8_t list[LNP_SNDS + 1u];
        uint32_t c = 0, i, at = 0, w = lnp_scn[sc].snd[slot - 1u];
        list[c++] = LNP_NONE;
        for (i = 0; i < LNP_SNDS; i++)
            if (lnp_snd_kind(s, i) == LNP_SND_PART)
                list[c++] = (uint8_t)i;
        for (i = 0; i < c; i++)
            if (list[i] == w)
                at = i;
        lnp_scn[sc].snd[slot - 1u] = list[(uint32_t)clamp((int32_t)at + steps, 0, (int32_t)c - 1)];
        if (song.sel != slot - 1u)
            track_select(slot - 1u);                 /* (the keys play the track just changed) */
    } else if (g == GR_LSCNL) {                      /* 6.4: LINK 1..3 on / off */
        if (slot < 1u || slot > 3u)
            return;
        if (steps > 0)
            lnp_scn[sc].dry |= (uint8_t)(1u << (2u + slot));
        else
            lnp_scn[sc].dry &= (uint8_t)~(1u << (2u + slot));
    } else if (g == GR_LSCNF) {                      /* (v0.3) FILL on / off */
        if (slot != 1u)
            return;
        lnp_scn[sc].col = (uint8_t)((lnp_scn[sc].col & 15u) | (steps > 0 ? 0x80u : 0u));
    } else if (g == GR_LSCN3) {                      /* ARP 1..3: SND (the sound's own), OFF, UP, .. */
        lnp_scn[sc].arp[slot - 1u] = (uint8_t)clamp((int32_t)lnp_scn[sc].arp[slot - 1u] + steps, 0,
                                                     TP[P_AMODE].max + 1);
    } else if (g == GR_LSCNN) {                      /* the name: saved with the setlist (no SAVE) */
        char *nm = lnp_scn[sc].name;
        uint32_t i;
        if (slot == 1u) {
            lnp_sn_pos = (uint8_t)clamp((int32_t)lnp_sn_pos + steps, 0, 5);
            lnp_gen++;
            return;
        }
        if (slot == 3u) {                            /* COLOR: the next / previous of the eight */
            lnp_scn[sc].col = (uint8_t)((lnp_scn[sc].col & 0x80u) | (1u + (lnp_scn_col(sc) + 8u + (uint32_t)(steps % 8)) % 8u));
            lnp_set_touch();
            return;
        }
        for (i = 0; i < 6u; i++)
            if (nm[i] < 32 || nm[i] > 126)
                nm[i] = ' ';
        if (slot == 2u) {
            nm[lnp_sn_pos] = lnp_char_step(nm[lnp_sn_pos], steps);
        } else {
            return;
        }
        for (i = 6u; i > 0u && nm[i - 1u] == ' '; i--)
            nm[i - 1u] = 0;                          /* (0-padded, as stored) */
        lnp_set_touch();
        lnp_gen++;
        return;
    } else if (slot == 1u) {                         /* OFF, KEYS, the grooves: GROOVE's KNOB 1's list (2.3, UX D1, D4) */
        lnp_drum_pick(sc, steps, EN_K2);
        return;
    } else if (slot == 2u) {
        lnp_scn[sc].dry = (uint8_t)((lnp_scn[sc].dry & ~7u) | (steps > 0 ? 7u : 0u));
    } else if (slot == 3u && steps > 0) {
        uint32_t i;
        if (!sc) {
            ui_message("PART 1 STAYS");
            return;
        }
        if (!lnp_armed(0xD8u, "ERASE PART"))
            return;
        for (i = sc; i + 1u < LNP_SCN; i++)
            lnp_scn[i] = lnp_scn[i + 1u];
        memset(&lnp_scn[LNP_SCN - 1u], 0, sizeof(lnp_scn_t));
        n--;
        if (lnp_scn_sel >= n)
            lnp_scn_sel = (uint8_t)(n - 1u);
        lnp_scene_apply(lnp_scn_sel, 0);
        lnp_set_touch();
        ui_message("PART ERASED");
        return;
    } else {
        return;
    }
    lnp_scn[sc].used = LNP_SCN_USED;
    lnp_scene_apply(sc, 0);
    lnp_set_touch();
    return;
}
UI_SMALL static void lnp_knob_ped(uint32_t slot, int32_t steps) /* 8: ACTION, TYPE, NUMBER, LEARN (kept with the setlist) */
{
    if (slot == 0u) {
        int32_t a = lnp_pact, d = steps > 0 ? 1 : -1, n = steps > 0 ? steps : -steps;
        while (n--) {                                    /* (2.4: PART- / PART+ hidden: stepped over) */
            int32_t b = a + d;
            while (b >= 0 && b < (int32_t)LNP_PA && LNP_PA_HID(b))
                b += d;
            if (b < 0 || b >= (int32_t)LNP_PA)
                break;
            a = b;
        }
        lnp_pact = (uint8_t)a;
        if (lnp_plearn)
            ui_message("LEARN OFF");                     /* (2.3, UX's GLO review 5.7: "PRESS A PEDAL" stayed) */
        lnp_plearn = 0, lnp_ppend = 0;
        return;
    }
    if (slot == 3u) {                                /* right: the next press on the Show channel; left: not */
        if (lnp_act_run && lnp_ppend) {              /* (2.0, QA MIDI M7: a standard code, SAVE again: taken) */
            lnp_ped_take(lnp_ppend & 0xFFu, 1);
            return;
        }
        lnp_ppend = 0;
        lnp_plearn = (uint8_t)(lnp_act_run ? !lnp_plearn && lnp_mch : steps > 0 && lnp_mch);   /* (SAVE: on / off) */
        {
            char m[28];                                  /* (2.3: "GLO k/n" by the table, lnp_glo_ref) */
            lnp_glo_ref(m, sizeof m, "PEDAL CH: ", GR_LMCH, "");
            ui_message(!lnp_mch ? m : lnp_plearn ? "PRESS A PEDAL" : "LEARN OFF");
        }
        return;
    }
    if (slot == 2u) {                                /* (1.0.1, Jim 2026-12-10) TAP in 6/8, 12/8: the dotted beat or */
        lnp_set.rsv[0] = (uint8_t)((LNP_R0_UP(lnp_set.rsv[0]) & ~LNP_R0_TAP8) | (steps > 0 ? LNP_R0_TAP8 : 0u));
        lnp_set_touch();                             /* the eighth (the count-in's clicks too) */
        return;
    }
    if (slot != 1u)
        return;
    if (lnp_ped[lnp_pact] == LNP_PED_OFF && steps > 0)   /* (from OFF: its factory CC first, 20.., DROP 85) */
        lnp_ped[lnp_pact] = (uint8_t)(lnp_pact == LNP_PA_DROP ? 85u : lnp_pact == LNP_PA_STOP ? LNP_PED_STOP0 : 20u + lnp_pact);
    else
        lnp_ped[lnp_pact] = (uint8_t)lnp_code_walk(lnp_ped[lnp_pact], accel(EN_K1 + 1u, steps, 255), lnp_ped_busy);
    lnp_ped_sync();
    lnp_set_touch();
    return;
}
UI_SMALL static void lnp_knob_midi(uint32_t slot, int32_t steps) /* kept with the setlist */
{
    if (slot == 1u) {                                    /* (OUT, BEND, DRMAP: settings of the unit, SLOOP's autosave) */
        song.g[G_MIDI] = (int16_t)(steps > 0);
        return;
    } else if (slot == 2u) {
        song.g[G_BEND] = (int16_t)clamp(song.g[G_BEND] + steps, GP[G_BEND].min, GP[G_BEND].max);
        return;
    } else if (slot == 3u) {
        song.g[G_DRMAP] = (int16_t)(steps > 0);
        return;
    }
    lnp_mpc_off = steps < 0;                             /* PC: kept with the set (rmt[54] bit 1, OFF by default, 0.5) */
    lnp_set_touch();
    return;
}
UI_SMALL static void lnp_knob_lib(uint32_t slot, int32_t steps)
{
    if (slot == 0u) {
        lnp_slot = (uint8_t)clamp((int32_t)lnp_slot + steps, 0, LNP_SONGS - 1);
        ui.arm = 0;
        return;
    }
    if (steps <= 0)
        return;
    if (slot == 1u && lnp_used(lnp_slot) && lnp_armed(0xD1u, "LOAD")) {
        lnp_go(lnp_slot);
    } else if (slot == 2u && lnp_used(lnp_slot) && lnp_armed(0xD2u, lnp_slot == lnp_cur ? "ERASE LOADED" : "ERASE")) {
                                                     /* (2.3, QA M4 on 2.2: the bank loaded named so, "AGAIN: ERASE
                                                      * LOADED B01", 23; playing: STOP TO SAVE, lnp_armed) */
        if (lnp_put(lnp_slot, 0) == 0) {
            if (lnp_cur == lnp_slot)
                lnp_cur = LNP_NONE;
            if (lnp_cue == lnp_slot)
                lnp_cue = LNP_NONE;
            lnp_set_clean();
            lnp_set_touch();
            lnp_ga_x = 0;                                /* (2.5, QA Web S-3: its USER may be free now, as CLEAR) */
            ui_message("BANK ERASED");
        } else {
            ui_message("ERASE FAILED");
        }
    } else if (slot == 3u && lnp_armed(0xD3u, "STORE")) {
        if (lnp_put(lnp_slot, 1) == 0) {
            lnp_cur = lnp_slot;
            lnp_set_add(lnp_slot);
            lnp_set_save();                          /* (its scenes with it, at once) */
            ui_message(lnp_saved_msg());             /* (1.4.3: a sound's edit not with it, said) */
        } else {
            ui_message("SAVE FAILED");
        }
    }
    lnp_gen++;
}
/* a knob turned on one of LIVEnPERF's pages (g: its graph), slot 0..3, steps (0: nothing) */
UI_SMALL static void lnp_knob(uint32_t g, uint32_t slot, int32_t steps)
{
    if (!steps)
        return;
    if (LNP_SCNPG(g)) {
        lnp_knob_scn(g, slot, steps);
        return;
    }
    switch (g) {
    case GR_LGRV: lnp_knob_grv(slot, steps); break;
    case GR_LPAT: lnp_knob_pat(slot, steps); break;
    case GR_LPBK: lnp_knob_pbk(slot, steps); break;
    case GR_LSET: lnp_knob_set(slot, steps); break;
    case GR_LSONG: lnp_knob_song(slot, steps); break;
    case GR_LNAME: lnp_knob_name(slot, steps); break;
    case GR_LSND: lnp_knob_snd(slot, steps); break;
    case GR_LPED: lnp_knob_ped(slot, steps); break;
    case GR_LRMT: lnp_knob_rmt(g, slot, steps); break;
#if LNP_FADERS
    case GR_LFAD: lnp_knob_fad(slot, steps); break;
#endif
#if BOARD_SMK37
    case GR_LAT: lnp_knob_at(slot, steps); break;
#endif
    case GR_LMCH: lnp_knob_mch(slot, steps); break;
#if BOARD_SMK37
    case GR_LMAP:
        if (slot == 0u) {                                /* (0.9.1) < > : AUTO (STAGE songs, else pages), SONGS, PAGES, OFF */
            lnp_set.rsv[0] = (uint8_t)((LNP_R0_UP(lnp_set.rsv[0]) & ~0x18u) |
                                       (uint32_t)clamp((int32_t)LNP_R0_LR(lnp_set.rsv[0]) + (steps > 0 ? 1 : -1), 0, 3) << 3);
            lnp_set_touch();
        } else if (slot == 1u && (steps > 0) != (lnp_ctl_want != 0u)) {   /* (2.0) MODE: SYNTH / CONTROL (lnp_ctl.c) */
            if (song.playing || transport_req) {
                ui_message("STOP FIRST");
            } else if (steps <= 0) {
                lnp_ctl_want = 0, lnp_set_touch();
            } else if (!lnp_act_run) {                   /* (2.3, UX's GLO review 5.2: CONTROL, no sound, never at a
                                                          * turn: the knob asks, SAVE (PARA) does it, lnp_act_do; any
                                                          * other control or the page left is a no, as every question) */
                if (ui.arm != 0xDDu)
                    lnp_armed(0xDDu, "");
                ui.arm_t = UI_ARM_T, lnp_turned = 0;     /* (the turn that asked is not its no: lnp_arm_poll) */
                ui_message("SAVE: CONTROL, NO SOUND");   /* (23 letters, ui.msg) */
            } else if (lnp_armed(0xDDu, "")) {
                lnp_ctl_want = 1, lnp_set_touch();
            }
        } else if (slot == 2u && (steps > 0) != (lnp_ctl_abs != 0u)) {   /* (2.4) KNOBS: REL (a LIVEnPERF) / ABS (a DAW) */
            lnp_ctl_abs = steps > 0;
            lnp_set_touch();
        }
        lnp_knob_map(slot);
        break;
#endif
    case GR_LLANG:                                       /* (2.5) */
        if (slot == 0u)
            lnp_lang_set(steps > 0);
        break;
    case GR_LINFO:                                       /* (1.0) GUIDE (SAVE): the first power-on's screens again */
#if BOARD_SMK37
        if (slot == 4u && lnp_act_run)
            lnp_gd = 1;
#endif
#if LNP_BL
        if (slot == 1u)
            lnp_bl_set(steps > 0);                       /* (0.9.1) the battery log */
#endif
        break;
    case GR_LVEL:                                        /* (1.1, Jim) kept in the settings' side record */
        if (slot == 0u)
            vel_curve = (uint8_t)clamp((int32_t)vel_curve + (steps > 0 ? 1 : -1), 0, VC_N - 1);
        else if (slot == 1u)
            vel_min = (uint8_t)clamp((int32_t)vel_min + accel(EN_K1 + 1u, steps, 127), 1, 127);
        else if (slot == 2u && vel_curve != VC_FIXED)
            vel_max = (uint8_t)clamp((int32_t)vel_max + accel(EN_K1 + 2u, steps, 127), 1, 127);
        else if (slot == 3u) {                           /* (1.2, Jim) the engine whose curve it is: nothing kept */
            lnp_vel_step(steps);
            break;
        } else
            break;
        fav_dirty = 1, settings_later = 1;               /* (the side record, saved when quiet) */
        break;
    case GR_LSET2:                                       /* (1.0) kept with the settings, saved when quiet (project.c) */
        if (slot == 0u)
            lights_lvl = (uint8_t)clamp((int32_t)lights_lvl + (steps > 0 ? 1 : -1), 0, LIGHTS_N - 1);
        else if (slot == 1u)
            fx_mono = steps > 0;                         /* (with the set: lnp_midi.c) */
        else if (slot == 2u)
            fx_lowcut = (uint8_t)(settings.lowcut = steps > 0);
        else if (slot == 3u)
            usb_full = steps > 0;
        settings_later = 1;
        break;
    case GR_LUSB:                                        /* (2.7) 44.1, 48, AUTO, stops at the ends; at the next start */
        if (slot == 0u) {
            uint32_t was = usb_rate;
            usb_rate = (uint8_t)(steps > 0 ? (was == 1u ? 2u : 0u) : was ? 1u : 2u);
            if (usb_rate != was)
                settings_later = 1;
            if (usb_rate != usb_rate_now())
                ui_message("TURN OFF AND ON");
        }
        break;
    case GR_LSETUP:                                      /* KNOB 1: the remote's knobs (ABS, REL 64, REL 2C) */
        if (slot == 0u) {
            lnp_rmode = (uint8_t)clamp((int32_t)lnp_rmode + steps, 0, 2);
            lnp_set_touch();
        } else if (slot == 1u && !lnp_act_run) {        /* KNOB 2: AUTOSAVE (2.4, Jim: the bank's SONG / NAME and GRID by */
            lnp_asoff = steps < 0;                       /* themselves, "AUTO SAVED"; OFF: only SAVE held, NOT SAVED) */
            if (lnp_asoff && lnp_hdr_t0)                 /* (a change waiting: as the new rule has it, NOT SAVED when */
                lnp_hdr_man = 1, lnp_hdr_t0 = 0;         /* MANUAL, saved by itself when AUTO; QA G-2) */
            else if (!lnp_asoff && lnp_hdr_man)
                lnp_hdr_man = 0, lnp_hdr_t0 = fm1_ms | 1u;
            lnp_set_touch();
        } else if (slot == 2u && !lnp_act_run) {        /* KNOB 3: TIPS (1.0) */
            lnp_tips = steps > 0;
            lnp_set.rsv[0] = (uint8_t)((LNP_R0_UP(lnp_set.rsv[0]) & ~LNP_R0_TIPOFF) | (lnp_tips ? 0u : LNP_R0_TIPOFF));
            lnp_set_touch();
        } else if (slot == 4u && lnp_act_run) {          /* CALIB (1.0): HARDWARE CALIBRATION, stopped, out of Show */
            if (song.playing || transport_req || ci_on || lnp_show)   /* (2.4, Auditor M11: COUNT IN too) */
                ui_message("STOP FIRST");
#ifdef LNP_NO_CALIB
            else
                ui_message("NOT IN EMULATOR");           /* (the web emulator: its loop would wait on keys forever) */
#else
            else if (lnp_armed(0xD4u, "CALIB")) {        /* (SAVE twice, QA C20-1: one SAVE on the page is not enough) */
                panel_setup();                           /* (its screens, then this page again) */
                settings_later = 1;                      /* (2.4: kept when quiet; was in RAM until another setting) */
            }
#endif
#if BOARD_SMK37
        } else if (slot == 6u && lnp_act_run) {          /* WHEELS (2.4, Jim): their ends and rest alone, SAVE once */
            if (song.playing || transport_req || ci_on || lnp_show)   /* (2.4, Auditor M11: COUNT IN too) */
                ui_message("STOP FIRST");
#ifdef LNP_NO_CALIB
            else
                ui_message("NOT IN EMULATOR");
#else
            else
                lnp_wheels_only();
#endif
#endif
        } else if (slot == 5u && lnp_act_run) {          /* FACTORY (SAVE twice): stopped, out of Show */
            if (song.playing || transport_req || ci_on || lnp_show)   /* (2.4, Auditor M11: COUNT IN too) */
                ui_message("STOP FIRST");
#if FELUCCA_FLASH
            else if (!flash_ok)
                ui_message(LNP_NOFL);                    /* (nothing is written on a part not known) */
#endif
            else if (ui.arm != 0xDEu) {                  /* (1.4.3, QA A7: armed by SAVE, done by SAVE held 3 s, */
                lnp_armed(0xDEu, "");                    /* lnp_hold; a tap again does not do it) */
                ui_message("HOLD SAVE 3S: ERASE ALL");
                lnp_fac_ms = fm1_ms;
            } else {
                ui.arm_t = UI_ARM_T;
                ui_message("HOLD SAVE 3S: ERASE ALL");
            }
        }
        break;
    case GR_LTCH: lnp_knob_tch(slot, steps); break;
    case GR_LMIDI: lnp_knob_midi(slot, steps); break;
    case GR_LPLAY:                                       /* (v0.3) kept with the setlist; DUCK by SLOOP's autosave */
        lnp_play_k = (uint8_t)slot;                      /* (2.7, UX: its help line lit) */
        if (slot == 3u) {
            song.g[G_DUCK] = (int16_t)clamp(song.g[G_DUCK] + accel(EN_K1 + 3u, steps, 127), 0, 127);
            break;
        }
#if LNP_LOAD
        if (slot == 2u && !LNP_PARTS_KEEP) {             /* (2.7) NOTES: SAFE, NORMAL, MAX; the unit's, from the next note */
            uint32_t m = (uint32_t)clamp((lnp_ld_mode == LNP_LD_SAFE ? 0 : lnp_ld_mode == LNP_LD_MAX ? 2 : 1) + steps, 0, 2);
            m = m == 1u ? LNP_LD_NORMAL : m ? LNP_LD_MAX : LNP_LD_SAFE;
            if (m == lnp_ld_mode)
                break;
            lnp_ld_mode = (uint8_t)m, settings_later = 1;
            if (m == LNP_LD_MAX)
                ui_message("MAX MAY CUT NOTES");
            break;
        }
#endif
        if (slot == 0u)
            lnp_quant = (uint8_t)clamp((int32_t)lnp_quant + steps, 0, 3);
        else if (slot == 1u)
            lnp_cin = steps > 0;
        else if (slot == 2u && (LNP_PARTS_KEEP || lnp_parts_on)) {       /* (0.7) the parts shown or hidden; hidden: PART 1 at once; 1.1:
                                                      * hidden, no knob shows them (the code stays, Core measures) */
            if (lnp_parts_on == (steps > 0))
                break;
            lnp_parts_on = steps > 0;
            if (!lnp_parts_on) {
                lnp_qscn = LNP_NONE;
                lnp_scn_sel = 0;
                if (lnp_scene)
                    lnp_scene_apply(0, 0);
            }
            ui_message(lnp_parts_on ? "PARTS SHOWN" : "PARTS HIDDEN");
        } else
            break;
        lnp_set_touch();
        break;
    case GR_LLIB: lnp_knob_lib(slot, steps); break;
    default: break;
    }
}
