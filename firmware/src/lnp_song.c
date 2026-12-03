/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF: songs and the setlist (phase 1).
 *
 * A song is what a live set needs between two tunes: a name, BPM, key, scale, time signature, swing, and up to 8
 * sounds, each with every parameter (the user preset's layout, upreset.c: engine and P_COUNT values). In this phase
 * sounds 1..3 are the three synth parts and sound 4 the drum track, as they are when the song is saved; 5..8 are
 * reserved for the SOUNDS / SCENES pages (UX v0.2, phase 3).
 *
 * Flash: the 80 KiB that SLOOP 2.4 gave the user sample slot USR4 (0xE7000..0xFAFFF, fm1_flash.h FL_USR4), which
 * LIVEnPERF takes for the songs (decided 2026-12-03; USR1..USR3 stay): 10 storage.c objects with their A/B copies,
 * OBJ_SETLIST and 9 song banks of 3 songs (1,280 B each, 3,840 B a bank: exactly ST_PAYLOAD_MAX) = 27 songs. The
 * banks are read where they are (st_xip, as the user presets); a save stages its bank in the project buffer
 * (project.c up_stage) as up_put does, and the tracks are captured straight into it. RAM: the setlist and a few values.
 *
 * UI (SAVE family, after TOOLS): SETLIST (POS, SONG, MOVE, GO), SONG (BPM, KEY, SCALE, SIG), SONGS (SLOT, LOAD,
 * ERASE, SAVE). A song chosen while the music plays waits (CUE) and loads at STOP. */
#ifndef UI_SMALL
#define UI_SMALL
#endif
#define LNP_SND 8u
#define LNP_PER_BANK 3u
#define LNP_BANKS 9u
#define LNP_SONGS (LNP_PER_BANK * LNP_BANKS)
#define LNP_SETMAX 32u
#define LNP_USED 0xA6u
#define LNP_VER 1u
#define LNP_SET_MAGIC 0x3154534Cu               /* "LST1" */
#define LNP_NONE 0xFFu
enum { LNP_SND_EMPTY, LNP_SND_PART, LNP_SND_DRUM };
typedef struct {
    uint8_t kind, engine, preset, user;          /* LNP_SND_*, the engine, its factory preset, user preset + 1 (0 none) */
    char name[8];                                /* (shown; not 0-terminated when 8 long) */
    int16_t p[UP_PMAX];
} lnp_snd_t;
typedef struct {
    uint8_t used, ver, np, root;                 /* LNP_USED, LNP_VER, P_COUNT when stored, key 0..11 */
    uint8_t scale, sig, rsv0[2];                 /* P_SCALE, the time signature (LNP_SIG) */
    int16_t bpm, swing;                          /* G_BPM, G_SWING */
    char name[12];                               /* ASCII 32..126, 0-padded */
    uint8_t rsv1[8];
    lnp_snd_t snd[LNP_SND];
} lnp_song_t;
typedef struct {
    uint32_t magic;
    uint8_t n, rsv[3];
    uint8_t slot[LNP_SETMAX];                    /* the songs in the set, in order */
} lnp_set_t;
_Static_assert(sizeof(lnp_snd_t) == 156u, "song sound layout");
_Static_assert(sizeof(lnp_song_t) == 1280u, "song layout");
_Static_assert(sizeof(lnp_song_t) * LNP_PER_BANK <= ST_PAYLOAD_MAX, "a bank fits one storage object");
_Static_assert(P_COUNT <= UP_PMAX, "song sound: P_COUNT");
_Static_assert(OBJ_SONG0 + LNP_BANKS == OBJ_COUNT, "the song banks: storage.c objects");

static const char *const LNP_SIG[] = {"4/4", "3/4", "2/4", "5/4", "6/8", "7/8", "12/8"};
#define LNP_NSIG (sizeof LNP_SIG / sizeof LNP_SIG[0])

static lnp_set_t lnp_set;
static uint8_t lnp_cur = LNP_NONE;               /* the song loaded (slot), LNP_NONE: none */
static uint8_t lnp_cue = LNP_NONE;               /* a song waiting for STOP */
static uint8_t lnp_sig_now;                      /* the loaded song's time signature (SONG > SIG) */
static uint8_t lnp_pos, lnp_slot;                /* SETLIST: the position under edit; SONGS: the slot */
static uint8_t lnp_set_dirty;
static uint32_t lnp_set_t0, lnp_gen;
static const lnp_song_t *lnp_bank_xip[LNP_BANKS];

/* ------------------------------------------------------------ the flash --- */
UI_SMALL static void lnp_bank_find(uint32_t b)
{
    const void *p = 0;
    uint32_t len = 0;
#if FELUCCA_FLASH
    if (flash_ok)
        p = st_xip(OBJ_SONG0 + b, &len);
#endif
    lnp_bank_xip[b] = p && len == sizeof(lnp_song_t) * LNP_PER_BANK ? (const lnp_song_t *)p : 0;
    lnp_gen++;
}
static const lnp_song_t lnp_song_none;
UI_SMALL static const lnp_song_t *lnp_song(uint32_t k)
{
    const lnp_song_t *bk = k < LNP_SONGS ? lnp_bank_xip[k / LNP_PER_BANK] : 0;
    return bk ? &bk[k % LNP_PER_BANK] : &lnp_song_none;
}
UI_SMALL static int lnp_used(uint32_t k)
{
    const lnp_song_t *s = lnp_song(k);
    return s->used == LNP_USED && s->ver == LNP_VER && s->np >= 8u && s->np <= UP_PMAX && s->name[0];
}
UI_SMALL static void lnp_name(uint32_t k, char *b)        /* b holds 13 */
{
    const lnp_song_t *s = lnp_song(k);
    uint32_t i;
    for (i = 0; i < 12u && s->name[i] >= 32 && s->name[i] < 127; i++)
        b[i] = s->name[i];
    b[i] = 0;
}

static void lnp_capture(lnp_song_t *s, uint32_t k);
/* song k: captured from the tracks (cap 1, its name kept) or erased (cap 0); its bank staged, then saved. 0 ok */
UI_SMALL static int lnp_put(uint32_t k, int cap)
{
    uint32_t b = k / LNP_PER_BANK;
    lnp_song_t *bk = (lnp_song_t *)up_stage();
    int rc = 3;
    if (k >= LNP_SONGS)
        return 1;
    if (lnp_bank_xip[b])
        memcpy(bk, lnp_bank_xip[b], sizeof(lnp_song_t) * LNP_PER_BANK);
    else
        memset(bk, 0, sizeof(lnp_song_t) * LNP_PER_BANK);
    if (cap) {
        lnp_song_t *s = &bk[k % LNP_PER_BANK];
        if (s->used != LNP_USED || s->ver != LNP_VER)
            memset(s, 0, sizeof *s);
        lnp_capture(s, k);
    } else {
        memset(&bk[k % LNP_PER_BANK], 0, sizeof(lnp_song_t));
    }
#if FELUCCA_FLASH
    if (flash_ok)
        rc = st_save(OBJ_SONG0 + b, bk, sizeof(lnp_song_t) * LNP_PER_BANK) ? 2 : 0;
#endif
    lnp_bank_find(b);
    return rc;
}

UI_SMALL static void lnp_set_clean(void)                 /* only songs that exist, each a valid slot */
{
    uint32_t i, n = 0;
    if (lnp_set.n > LNP_SETMAX)
        lnp_set.n = 0;
    for (i = 0; i < lnp_set.n; i++)
        if (lnp_set.slot[i] < LNP_SONGS && lnp_used(lnp_set.slot[i]))
            lnp_set.slot[n++] = lnp_set.slot[i];
    lnp_set.n = (uint8_t)n;
    if (lnp_pos > lnp_set.n)
        lnp_pos = lnp_set.n;
}
UI_SMALL static void lnp_set_save(void)
{
    lnp_set.magic = LNP_SET_MAGIC;
#if FELUCCA_FLASH
    if (flash_ok)
        st_save(OBJ_SETLIST, &lnp_set, sizeof lnp_set);
#endif
    lnp_set_dirty = 0;
}
UI_SMALL static void lnp_set_touch(void) { lnp_set_dirty = 1; lnp_set_t0 = fm1_ms; lnp_gen++; }

/* power-on (felucca_init): the banks and the setlist */
UI_SMALL static void lnp_boot(void)
{
    uint32_t b;
    for (b = 0; b < LNP_BANKS; b++)
        lnp_bank_find(b);
    memset(&lnp_set, 0, sizeof lnp_set);
#if FELUCCA_FLASH
    if (flash_ok && (st_load(OBJ_SETLIST, &lnp_set, sizeof lnp_set) != (int)sizeof lnp_set || lnp_set.magic != LNP_SET_MAGIC))
        memset(&lnp_set, 0, sizeof lnp_set);
#endif
    lnp_set_clean();
    lnp_cur = lnp_cue = LNP_NONE;
}

/* -------------------------------------------------- tracks <-> a song --- */
UI_SMALL static void lnp_capture(lnp_song_t *s, uint32_t k)     /* the tracks as they are now -> s (its name kept) */
{
    uint32_t i, j;
    char nm[13];
    if (!s->name[0]) {
        str_cpy(nm, "SONG ", sizeof nm);
        if (k + 1u < 10u)
            str_cpy(nm + 5, "0", 2);
        fmt_int(nm + str_len(nm), (int32_t)k + 1);
        memset(s->name, 0, sizeof s->name);
        memcpy(s->name, nm, str_len(nm));
    }
    s->used = LNP_USED;
    s->ver = LNP_VER;
    s->np = P_COUNT;
    s->root = (uint8_t)trk[0].p[P_ROOT];
    s->scale = (uint8_t)trk[0].p[P_SCALE];
    s->sig = lnp_sig_now < LNP_NSIG ? lnp_sig_now : 0u;
    s->bpm = song.g[G_BPM];
    s->swing = song.g[G_SWING];
    memset(s->snd, 0, sizeof s->snd);
    for (i = 0; i < NTRK && i < LNP_SND; i++) {
        const track_t *t = &trk[i];
        lnp_snd_t *d = &s->snd[i];
        trk_short_name(i, nm);
        d->kind = is_drum(t) ? LNP_SND_DRUM : LNP_SND_PART;
        d->engine = t->eng_req;
        d->preset = t->preset;
        d->user = t->user;
        for (j = 0; j < 8u && nm[j]; j++)
            d->name[j] = nm[j];
        for (j = 0; j < P_COUNT; j++)
            d->p[j] = t->p[j];
    }
}

/* a song's sound into track t: engine, every value (its pattern parameters stay the track's: the sequencer is not
 * the song's), as up_load_to does it (the old sound fades, the ISR never sees half a sound) */
UI_SMALL static void lnp_sound_to(track_t *t, const lnp_song_t *s, const lnp_snd_t *d)
{
    int16_t v[P_COUNT];
    uint32_t i;
    if (is_drum(t)) {
        if (d->kind != LNP_SND_DRUM)
            return;
        for (i = 0; i < P_COUNT; i++) {
            const param_desc_t *pd = i == P_E0 ? &DRUM_KIT_DESC : i < P_E0 ? &TP[i] : 0;
            v[i] = pd && i < s->np && !param_kept(i) ? (int16_t)clamp(d->p[i], pd->min, pd->max) : t->p[i];
        }
        fm1_irq_off();
        for (i = 0; i < P_COUNT; i++)
            t->p[i] = v[i];
        fm1_irq_on();
        return;
    }
    if (d->kind != LNP_SND_PART || d->engine >= NENGINES)
        return;
    {
        up_rec_t r;                                      /* (up_values: mapped by count and clamped for the engine) */
        memset(&r, 0, sizeof r);
        r.used = UP_USED;
        r.ver = UP_VER;
        r.engine = d->engine;
        r.np = s->np;
        r.name[0] = 'S';
        for (i = 0; i < UP_PMAX; i++)
            r.p[i] = d->p[i];
        up_values(&r, v);
    }
    for (i = 0; i < P_COUNT; i++)
        if (param_kept(i) && i != P_LEVEL && i != P_PAN && i != P_MUTE)
            v[i] = t->p[i];                              /* (the mix is the song's; the pattern stays) */
    sound_change(t);
    panic_req |= (uint8_t)(1u << trk_index(t));
    fm1_irq_off();
    t->eng_req = d->engine;
    for (i = 0; i < P_COUNT; i++)
        t->p[i] = v[i];
    t->preset = d->preset;
    fm1_irq_on();
    fm6_track_loaded(t);
    t->user = d->user <= UP_SLOTS && (!d->user || up_used(d->user - 1u)) ? d->user : 0u;
    if (t == TSEL)
        sync_reload = 1;
}

UI_SMALL static void lnp_load_now(uint32_t k)
{
    const lnp_song_t *s = lnp_song(k);
    uint32_t i;
    char nm[13];
    if (!lnp_used(k))
        return;
    song.g[G_BPM] = (int16_t)clamp(s->bpm, GP[G_BPM].min, GP[G_BPM].max);
    song.g[G_SWING] = (int16_t)clamp(s->swing, GP[G_SWING].min, GP[G_SWING].max);
    for (i = 0; i < NTRK && i < LNP_SND; i++)
        lnp_sound_to(&trk[i], s, &s->snd[i]);
    for (i = 0; i < NPART; i++) {
        trk[i].p[P_ROOT] = (int16_t)(s->root % 12u);
        trk[i].p[P_SCALE] = (int16_t)clamp(s->scale, TP[P_SCALE].min, TP[P_SCALE].max);
    }
    lnp_sig_now = s->sig < LNP_NSIG ? s->sig : 0u;
    lnp_cur = (uint8_t)k;
    lnp_cue = LNP_NONE;
    lnp_gen++;
    ui.force = 1;
    lnp_name(k, nm);
    ui_say("SONG ", nm);
}
/* a song asked for: at once when stopped, else at the next STOP (CUE) */
UI_SMALL static void lnp_go(uint32_t k)
{
    char nm[13];
    if (!lnp_used(k))
        return;
    if (!song.playing) {
        lnp_load_now(k);
        return;
    }
    lnp_cue = (uint8_t)k;
    lnp_gen++;
    lnp_name(k, nm);
    ui_say("NEXT: ", nm);
}
/* main loop, once a frame: a cued song at STOP; the setlist into flash 1.5 s after its last change, stopped */
UI_SMALL static void lnp_poll(void)
{
    if (lnp_cue != LNP_NONE && !song.playing)
        lnp_load_now(lnp_cue);
    if (lnp_set_dirty && !song.playing && fm1_ms - lnp_set_t0 > 1500u)
        lnp_set_save();
}

/* ------------------------------------------------------------ the pages --- */
UI_SMALL static uint32_t lnp_sig(void)                  /* ui_draw.c graph_signature */
{
    return lnp_gen * 2654435761u ^ (uint32_t)lnp_pos * 7919u ^ (uint32_t)lnp_slot * 104729u ^ (uint32_t)lnp_cur * 31u ^
           (uint32_t)lnp_cue * 977u ^ (uint32_t)song.g[G_BPM] * 13u ^ (uint32_t)trk[0].p[P_ROOT] * 65537u ^
           (uint32_t)trk[0].p[P_SCALE] * 257u ^ (uint32_t)lnp_sig_now * 3u;
}

UI_SMALL static void lnp_slot_label(char *b, uint32_t k)    /* "S07" */
{
    b[0] = 'S';
    b[1] = (char)('0' + (k + 1u) / 10u);
    b[2] = (char)('0' + (k + 1u) % 10u);
    b[3] = 0;
}

UI_SMALL static void lnp_row(int32_t y, const char *tag, const char *nm, int sel, uint16_t c, int cur, int cue)
{
    if (sel)
        cv_rect(4, y + 6, 3, 3, C_WHITE);
    cv_text(14, y, &FONT_S, tag, sel ? C_WHITE : C_GRAY);
    cv_text(54, y, &FONT_S, nm, c);
    if (cur)
        cv_text(206, y, &FONT_S, "<", C_WHITE);
    if (cue)
        cv_text(196, y, &FONT_S, "NXT", TE_COL[2]);
}

/* the list over the columns: the setlist (GR_LSET) or the songs (GR_LLIB); SONG (GR_LSONG): the song loaded */
UI_SMALL static void lnp_graph(uint32_t g)
{
    int32_t row;
    char tag[4], nm[13];
    if (g == GR_LSET) {
        int32_t first = clamp((int32_t)lnp_pos - 3, 0, lnp_set.n + 1 > 7 ? (int32_t)lnp_set.n + 1 - 7 : 0);
        for (row = 0; row < 7; row++) {
            uint32_t i = (uint32_t)(first + row);
            int32_t y = 4 + row * 17;
            int sel = i == lnp_pos;
            if (i > lnp_set.n)
                break;
            if (i == lnp_set.n) {
                lnp_row(y, "+", "ADD", sel, sel ? C_WHITE : C_DIM, 0, 0);
                break;
            }
            tag[0] = (char)('0' + (i + 1u) / 10u);
            tag[1] = (char)('0' + (i + 1u) % 10u);
            tag[2] = 0;
            lnp_name(lnp_set.slot[i], nm);
            lnp_row(y, tag, nm, sel, sel ? C_WHITE : C_HI, lnp_set.slot[i] == lnp_cur, lnp_set.slot[i] == lnp_cue);
        }
        if (!lnp_set.n)
            cv_text(14, 40, &FONT_S, "SAVE A SONG IN SONGS", C_DIM);
        return;
    }
    if (g == GR_LLIB) {
        int32_t first = clamp((int32_t)lnp_slot - 3, 0, LNP_SONGS - 7);
        for (row = 0; row < 7; row++) {
            uint32_t k = (uint32_t)(first + row);
            int used = lnp_used(k);
            lnp_slot_label(tag, k);
            if (used)
                lnp_name(k, nm);
            else
                str_cpy(nm, "EMPTY", sizeof nm);
            lnp_row(4 + row * 17, tag, nm, k == lnp_slot, used ? (k == lnp_slot ? C_WHITE : C_HI) : C_DIM, k == lnp_cur,
                    k == lnp_cue);
        }
        return;
    }
    if (g == GR_LSONG) {                                 /* the song loaded, large */
        char b[16];
        if (lnp_cur != LNP_NONE)
            lnp_name(lnp_cur, nm);
        else
            str_cpy(nm, "NO SONG", sizeof nm);
        cv_text(8, 4, &FONT_L, nm, lnp_cur != LNP_NONE ? C_WHITE : C_DIM);
        fmt_int(b, song.g[G_BPM]);
        str_cpy(b + str_len(b), " BPM", 5);
        cv_text(8, 44, &FONT_L, b, TE_COL[0]);
        str_cpy(b, N_NOTE[trk[0].p[P_ROOT] % 12], 4);
        str_cpy(b + str_len(b), " ", 2);
        str_cpy(b + str_len(b), N_SCALE[trk[0].p[P_SCALE] % NELEM(N_SCALE)], 6);
        cv_text(8, 84, &FONT_S, b, TE_COL[1]);
        cv_text(150, 84, &FONT_S, LNP_SIG[lnp_sig_now % LNP_NSIG], TE_COL[3]);
    }
}

UI_SMALL static void lnp_columns(uint32_t g)
{
    char val[16], u[8];
    if (g == GR_LSET) {
        int on = lnp_pos < lnp_set.n;
        uint32_t s = on ? lnp_set.slot[lnp_pos] : LNP_NONE;
        fmt_int(val, (int32_t)lnp_pos + 1);
        str_cpy(u, "/", 8);
        fmt_int(u + 1, (int32_t)lnp_set.n);
        draw_column(0, "POS", on ? val : "ADD", on ? u : "", VAL(0u), -1, ICON_AUTO);
        if (on)
            lnp_slot_label(val, s);
        else
            str_cpy(val, "--", sizeof val);
        draw_column(1, "SONG", val, "", VAL(1u), -1, ICON_AUTO);
        draw_column(2, "MOVE", on ? "<>" : "--", "", on ? C_HI : C_DIM, -1, ICON_AUTO);
        draw_column(3, s == lnp_cue ? "NEXT" : "GO", "--", "", on ? C_HI : C_DIM, -1, ICON_AUTO);
        return;
    }
    if (g == GR_LSONG) {
        fmt_int(val, song.g[G_BPM]);
        draw_column(0, "BPM", val, "", VAL(0u), -1, ICON_AUTO);
        draw_column(1, "KEY", N_NOTE[trk[0].p[P_ROOT] % 12], "", VAL(1u), -1, ICON_AUTO);
        draw_column(2, "SCALE", N_SCALE[trk[0].p[P_SCALE] % NELEM(N_SCALE)], "", VAL(2u), -1, ICON_AUTO);
        draw_column(3, "SIG", LNP_SIG[lnp_sig_now % LNP_NSIG], "", VAL(3u), -1, ICON_AUTO);
        return;
    }
    if (g == GR_LLIB) {
        int used = lnp_used(lnp_slot);
        lnp_slot_label(val, lnp_slot);
        draw_column(0, "SLOT", val, "", VAL(0u), (int32_t)lnp_slot * 1000 / (int32_t)(LNP_SONGS - 1u), ICON_AUTO);
        draw_column(1, "LOAD", "--", "", used ? C_HI : C_DIM, -1, ICON_AUTO);
        draw_column(2, "ERASE", "--", "", used ? C_HI : C_DIM, -1, ICON_AUTO);
        draw_column(3, "SAVE", "--", "", C_HI, -1, ICON_AUTO);
    }
}

/* one detent arms a GO, a second one within ~1.5 s acts (as SAVE > USER) */
UI_SMALL static int lnp_armed(uint32_t id, const char *what)
{
    if (ui.arm != id) {
        ui.arm = (uint8_t)id;
        ui.arm_t = 90;
        ui_say("AGAIN: ", what);
        return 0;
    }
    ui.arm = 0;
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

UI_SMALL static void lnp_knob(uint32_t g, uint32_t slot, int32_t steps)
{
    if (!steps)
        return;
    if (g == GR_LSET) {
        if (slot == 0u) {
            lnp_pos = (uint8_t)clamp((int32_t)lnp_pos + steps, 0, lnp_set.n);
            ui.arm = 0;
        } else if (slot == 1u) {                         /* the song at POS: the next / previous saved one, "--" removes */
            uint32_t n = 0, k, cur, i;
            uint8_t list[LNP_SONGS + 1u];
            for (k = 0; k < LNP_SONGS; k++)
                if (lnp_used(k))
                    list[n++] = (uint8_t)k;
            list[n++] = LNP_NONE;
            cur = lnp_pos < lnp_set.n ? lnp_set.slot[lnp_pos] : LNP_NONE;
            for (i = 0; i < n && list[i] != cur; i++)
                ;
            if (i >= n)
                i = n - 1u;
            k = list[(uint32_t)(((int32_t)i + steps % (int32_t)n + (int32_t)n) % (int32_t)n)];
            if (k == LNP_NONE) {                         /* remove the position */
                if (lnp_pos < lnp_set.n) {
                    for (i = lnp_pos; i + 1u < lnp_set.n; i++)
                        lnp_set.slot[i] = lnp_set.slot[i + 1u];
                    lnp_set.n--;
                }
            } else if (lnp_pos < lnp_set.n) {
                lnp_set.slot[lnp_pos] = (uint8_t)k;
            } else if (lnp_set.n < LNP_SETMAX) {
                lnp_set.slot[lnp_set.n++] = (uint8_t)k;
            }
            lnp_set_touch();
        } else if (slot == 2u && lnp_pos < lnp_set.n) {   /* MOVE: one place up / down */
            int32_t to = clamp((int32_t)lnp_pos + (steps > 0 ? 1 : -1), 0, (int32_t)lnp_set.n - 1);
            uint8_t t = lnp_set.slot[to];
            lnp_set.slot[to] = lnp_set.slot[lnp_pos];
            lnp_set.slot[lnp_pos] = t;
            lnp_pos = (uint8_t)to;
            lnp_set_touch();
        } else if (slot == 3u && steps > 0 && lnp_pos < lnp_set.n) {
            lnp_go(lnp_set.slot[lnp_pos]);
        }
        lnp_gen++;
        return;
    }
    if (g == GR_LSONG) {
        uint32_t i;
        if (slot == 0u) {
            song.g[G_BPM] = (int16_t)clamp(song.g[G_BPM] + accel(EN_K1, steps, GP[G_BPM].max - GP[G_BPM].min), GP[G_BPM].min,
                                           GP[G_BPM].max);
        } else if (slot == 1u) {
            int32_t r = ((int32_t)trk[0].p[P_ROOT] + steps % 12 + 12) % 12;
            for (i = 0; i < NPART; i++)
                trk[i].p[P_ROOT] = (int16_t)r;
        } else if (slot == 2u) {
            int32_t s = clamp(trk[0].p[P_SCALE] + steps, TP[P_SCALE].min, TP[P_SCALE].max);
            for (i = 0; i < NPART; i++)
                trk[i].p[P_SCALE] = (int16_t)s;
        } else if (slot == 3u) {
            lnp_sig_now = (uint8_t)clamp((int32_t)lnp_sig_now + steps, 0, (int32_t)LNP_NSIG - 1);
        }
        lnp_gen++;
        return;
    }
    if (g == GR_LLIB) {
        if (slot == 0u) {
            lnp_slot = (uint8_t)clamp((int32_t)lnp_slot + steps, 0, LNP_SONGS - 1);
            ui.arm = 0;
            return;
        }
        if (steps <= 0)
            return;
        if (slot == 1u && lnp_used(lnp_slot) && lnp_armed(0xD1u, "LOAD")) {
            lnp_go(lnp_slot);
        } else if (slot == 2u && lnp_used(lnp_slot) && lnp_armed(0xD2u, "ERASE")) {
            if (lnp_put(lnp_slot, 0) == 0) {
                if (lnp_cur == lnp_slot)
                    lnp_cur = LNP_NONE;
                if (lnp_cue == lnp_slot)
                    lnp_cue = LNP_NONE;
                lnp_set_clean();
                lnp_set_touch();
                ui_message("SONG ERASED");
            } else {
                ui_message("ERASE FAILED");
            }
        } else if (slot == 3u && lnp_armed(0xD3u, "SAVE")) {
            if (lnp_put(lnp_slot, 1) == 0) {
                lnp_cur = lnp_slot;
                lnp_set_add(lnp_slot);
                ui_message("SONG SAVED");
            } else {
                ui_message("SAVE FAILED");
            }
        }
        lnp_gen++;
    }
}

/* ------------------------------------------------- ESCENARIO (minimal) --- */
/* The stage screen (UX v0.2 6.1, phase 1's minimal version): the song, where it is in the set, BPM large, key and
 * time signature, its sounds, the next song. HOME on SETLIST / SONG / SONGS opens it, HOME again closes it; EDIT /
 * GLO: the previous / next song of the set (cued while the music plays). Drawn only when something on it changed. */
static uint32_t lnp_stage_sig;

/* s in FONT_L at canvas row y, scaled num/den (the splash's way: drawn small at the left, scaled in place from the
 * end); too wide for the screen: unscaled */
UI_SMALL static void lnp_big(uint32_t y, const char *s, uint16_t col, uint32_t num, uint32_t den)
{
    uint32_t w = text_w(&FONT_L, s), h = FONT_L.h, W = w * num / den, H = h * num / den, r, x, off;
    if (W > 236u || y + H > cv_h) {
        W = w;
        H = h;
    }
    if (!w || y + H > cv_h)
        return;
    off = (240u - W) / 2u;
    cv_text(0, (int32_t)y, &FONT_L, s, col);
    for (r = H; r-- > 0;)
        for (x = W; x-- > 0;)
            cv_px[(y + r) * 240u + off + x] = cv_px[(y + r * h / H) * 240u + x * w / W];
    for (r = 0; r < H; r++)
        for (x = 0; x < off; x++)
            cv_px[(y + r) * 240u + x] = swap16(C_BLACK);
}

UI_SMALL static int32_t lnp_set_index(uint32_t k)       /* k's place in the set, -1: not there */
{
    uint32_t i;
    for (i = 0; i < lnp_set.n; i++)
        if (lnp_set.slot[i] == k)
            return (int32_t)i;
    return -1;
}

/* EDIT / GLO on the stage: the previous / next song of the set (from the one waiting, if any) */
UI_SMALL static void lnp_step(int32_t d)
{
    int32_t i = lnp_set_index(lnp_cue != LNP_NONE ? lnp_cue : lnp_cur);
    if (!lnp_set.n)
        return;
    i = i < 0 ? 0 : clamp(i + d, 0, (int32_t)lnp_set.n - 1);
    if (lnp_set.slot[i] == lnp_cur && lnp_cue != LNP_NONE) {
        lnp_cue = LNP_NONE;                              /* (back to the one playing: nothing waits) */
        lnp_gen++;
        return;
    }
    if (lnp_set.slot[i] != lnp_cur)
        lnp_go(lnp_set.slot[i]);
}

UI_SMALL static void lnp_stage_draw(void)
{
    char b[24], nm[13];
    uint32_t sig = lnp_sig() ^ (uint32_t)song.playing * 0x9E3779B9u, i, x;
    int32_t at = lnp_set_index(lnp_cur), nx;
    if (!ui.force && sig == lnp_stage_sig)
        return;
    lnp_stage_sig = sig;
    cv_begin(240, 120, C_BLACK);                         /* the top: where in the set, the name, the sounds */
    str_cpy(b, "SONG ", sizeof b);
    if (at >= 0) {
        fmt_int(b + 5, at + 1);
        str_cpy(b + str_len(b), "/", 2);
        fmt_int(b + str_len(b), (int32_t)lnp_set.n);
    } else {
        str_cpy(b + 5, "--", 3);
    }
    cv_text(4, 2, &FONT_S, b, C_GRAY);
    cv_text(236 - text_w(&FONT_S, song.playing ? "PLAYING" : "STOPPED"), 2, &FONT_S, song.playing ? "PLAYING" : "STOPPED",
            song.playing ? TE_COL[1] : C_DIM);
    if (lnp_cur != LNP_NONE)
        lnp_name(lnp_cur, nm);
    else
        str_cpy(nm, "NO SONG", sizeof nm);
    lnp_big(24, nm, lnp_cur != LNP_NONE ? C_WHITE : C_DIM, 3, 2);
    for (i = 0, x = 4; i < NTRK; i++) {                  /* the sounds, in their tracks' colours */
        trk_short_name(i, nm);
        nm[8] = 0;
        if (x + text_w(&FONT_S, nm) > 236u)
            break;
        x = (uint32_t)cv_text((int32_t)x, 90, &FONT_S, nm, TE_COL[i & 3u]) + 10u;
    }
    cv_blit(0, 0);
    cv_begin(240, 120, C_BLACK);                         /* the bottom: BPM, key and time, the next song */
    fmt_int(b, song.g[G_BPM]);
    lnp_big(0, b, C_WHITE, 2, 1);
    cv_text(196, 44, &FONT_S, "BPM", C_GRAY);
    str_cpy(b, N_NOTE[trk[0].p[P_ROOT] % 12], 4);
    str_cpy(b + str_len(b), " ", 2);
    str_cpy(b + str_len(b), N_SCALE[trk[0].p[P_SCALE] % NELEM(N_SCALE)], 6);
    str_cpy(b + str_len(b), "  ", 3);
    str_cpy(b + str_len(b), LNP_SIG[lnp_sig_now % LNP_NSIG], 5);
    cv_text(120 - (int32_t)text_w(&FONT_L, b) / 2, 66, &FONT_L, b, TE_COL[2]);
    nx = lnp_cue != LNP_NONE ? (int32_t)lnp_cue : at >= 0 && at + 1 < (int32_t)lnp_set.n ? lnp_set.slot[at + 1] : -1;
    if (nx >= 0) {
        str_cpy(b, lnp_cue != LNP_NONE ? "NEXT: " : "THEN: ", sizeof b);
        lnp_name((uint32_t)nx, b + 6);
        cv_text(4, 102, &FONT_S, b, lnp_cue != LNP_NONE ? TE_COL[3] : C_DIM);
    } else if (lnp_set.n) {
        cv_text(4, 102, &FONT_S, "END OF SET", C_DIM);
    }
    cv_blit(0, 120);
}

/* a layer button tapped on the stage: EDIT / GLO walk the set (1: taken); anything else closes it */
UI_SMALL static int lnp_stage_tap(uint32_t layer)
{
    if (layer == LY_ERASE || layer == LY_MIX) {
        lnp_step(layer == LY_MIX ? 1 : -1);
        return 1;
    }
    lnp_stage = 0;
    ui.force = 1;
    return 0;
}
