/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition: J-8's KEY MODE (and J-OBX's KEYBOARD, the same with its own names), the panel's side (0.9.8; JJ's yes of 26-Dec: the original's DUAL and SPLIT). What plays and
 * what is stored: eng_ju8.c J8_KEYM ..; the notes: voice.c trk_note_on, seq.c pair_block.
 *   UPPER is track 1, the sound chosen, and LOWER track 2. PADS 2's PANEL picks the layer the knobs, the faders, PADS 1, a
 * sound change, WRITE and SAVE are for: the selected track, so everything that reads TSEL follows. The keys, MIDI IN, the
 * wheels and the arpeggio are the pair's whatever it shows (seq.c KB_SEL).
 *   The pair is UPPER's sound's: saved with it, back with it. A pair made by hand (Dual, Spl) stays while UPPER goes
 * through other sounds that have none of their own; one that came with a sound leaves with it. Another synth ends it. */
#ifndef YEI_PANELS_J8PAIR_C
#define YEI_PANELS_J8PAIR_C
#ifdef JU8_SVC

static struct {
    uint8_t eng;                    /* the synth: J-8's DUAL and SPLIT, J-OBX's DOUBLE and SPLIT */
    uint8_t mode;                   /* 0 WHOLE, 1 DUAL, 2 SPLIT, as the panel has it */
    uint8_t hand;                   /* made by hand since the last sound with a pair of its own */
    uint8_t arp;                    /* the arpeggio was on, the pass before */
    uint16_t low;                   /* 1 + LOWER's last preset, for the next pair; 0 none */
    struct { uint8_t dirty; uint16_t of; } lay[2];      /* each layer's asterisk (jr_dirty) while the other is shown */
    int16_t kept[5];                /* UPPER's pair, over a load */
} pair;

static uint32_t pair_mode(void) { return pair.mode; }

/* a value of UPPER's, whichever layer is shown */
static void pair_put(uint32_t id, int32_t v)
{
    if (song.sel == 0u) {
        yei_put(&trk[0], id, v);
        return;
    }
    if (trk[0].p[id] == v)
        return;
    trk[0].p[id] = (int16_t)v;
    pair.lay[0].dirty = 1;
    pair.lay[0].of = (uint16_t)jr_cur(&trk[0]);
    ui.force = 1;
}

/* the layer shown: 0 UPPER, 1 LOWER, each with its asterisk; the faders take their values again */
static void pair_show(uint32_t k)
{
    uint32_t c;
    if (song.sel == k)
        return;
    jr_glide_flush(TSEL);
    ypn_drop();
    jr_seq_cancel_all();
    pair.lay[song.sel & 1u].dirty = jr_dirty;
    pair.lay[song.sel & 1u].of = jr_dirty_of;
    song.sel = (uint8_t)k;
    jr_dirty = pair.lay[k].dirty;
    jr_dirty_of = pair.lay[k].of;
    jr_load_gen++;
    jr_save_of = 0;
    c = jr_cur(TSEL);
    jr_plist = (uint8_t)jr_list_cur(TSEL);
    jr_ppage = (uint8_t)(c == YEI_NONE ? 0u : jr_lin(c) / 8u);
    ui.force = 1;
}

#define PAIR_ENG(e) ((e) == ENGI_JU8 || (e) == ENGI_OBX)
/* preset idx is a sound of the pair's synth */
static int pair_is(uint32_t idx)
{
    char n[17];
    uint32_t g = idx / YEI_GSIZE;
    if (idx >= YEI_NPRESET || !jr_name_of(idx, n))
        return 0;
    return (g == YEI_GU ? jr_user_engi(idx % YEI_GSIZE) : YEI_GROUPS[g].engi) == pair.eng;
}

static const uint8_t PAIR_FX[4] = {P_REV, P_DLY, P_VINT, P_PAN};
static void pair_same(uint32_t from)                    /* the arpeggio's values and the FX page's: one for both layers */
{
    uint32_t i;
    for (i = P_AMODE; i <= P_SGATE; i++)
        if (param_kept(i))
            trk[from ^ 1u].p[i] = trk[from].p[i];
    for (i = 0; i < 4u; i++)
        if (from)
            pair_put(PAIR_FX[i], trk[1].p[PAIR_FX[i]]);
        else
            trk[1].p[PAIR_FX[i]] = trk[0].p[PAIR_FX[i]];
}

/* LOWER's sound, whatever the panel shows. 0: there is no such sound of that synth */
static int pair_low(uint32_t idx)
{
    track_t *t = &trk[1];
    uint8_t sel = song.sel;
    int ok = 1;
    if (!pair_is(idx))
        return 0;
    snd_hold(t);
    undo_depth++;                                       /* (SAVE held brings UPPER's last sound back, not this) */
    song.sel = 1;
    if (idx / YEI_GSIZE != YEI_GU)
        jr_apply(idx);
    else if ((ok = up_load(idx % YEI_GSIZE) == 0) != 0)
        t->user = (uint8_t)(idx % YEI_GSIZE + 1u);
    song.sel = sel;
    undo_depth--;
    pair_same(0);
    snd_free(t);
    pair.lay[1].dirty = 0;
    pair.low = (uint16_t)(idx + 1u);
    return ok;
}

static void pair_set(uint32_t m)                        /* to the audio ISR */
{
    pair.mode = (uint8_t)m;
    trk[1].p[P_MUTE] = m == 0u;
    ju8_pair_rq = (uint8_t)(8u | m);
}
static void pair_off(void)
{
    if (!pair.mode)
        return;
    pair_show(0);
    pair_set(0);
    pair.hand = 0;
}

/* (jr106.c jr_load_q) preset idx is about to load on the layer shown */
static void pair_before(uint32_t idx)
{
    uint32_t i;
    if (pair.mode && !pair_is(idx))
        pair_off();
    for (i = 0; i < 5u; i++)
        pair.kept[i] = trk[0].p[J8_KEYM + i];
}
/* .. and has: LOWER's is noted in UPPER's pair; UPPER's own pair, or the one made by hand, or none */
static void pair_after(void)
{
    int16_t *p = trk[0].p;
    uint32_t i, m;
    if (song.sel) {
        pair_same(0);
        return;
    }
    m = eng_idx(trk[0].eng_req);
    if (!PAIR_ENG(m))
        return;
    if (!pair.mode && pair.eng != m)
        pair.low = 0, pair.eng = (uint8_t)m;
    m = (uint32_t)ju8_keym(p) & 3u;
    if (m == 1u || m == 2u) {
        pair.hand = 0;
        if (pair_low((uint32_t)(p[J8_LOWL] & 127) | (uint32_t)(p[J8_LOWH] & 7) << 7)) {
            pair_set(m);
            return;
        }
        p[J8_KEYM] = 127;
        pair_off();
        ui_message("LOWER EMPTY");
        return;
    }
    if (pair.mode && pair.hand) {
        for (i = 0; i < 5u; i++)
            p[J8_KEYM + i] = pair.kept[i];
        yei_touch(&trk[0]);
        return;
    }
    pair_off();
}

/* PADS 2: Dual, Spl, Whl */
static void pair_press(uint32_t m)
{
    int16_t *p = trk[0].p;
    int32_t up = ju8_keym(p) & 4;
    uint32_t e = eng_idx(trk[0].eng_req);
    if (!PAIR_ENG(e))
        return;
    if (!pair.mode && pair.eng != e)
        pair.low = 0, pair.eng = (uint8_t)e;
    if (m && !pair.mode) {
        uint32_t c = jr_cur(&trk[0]);
        if (!(p[J8_KEYM] <= 7 && (p[J8_KEYM] & 3)))     /* (its first: BALANCE and the split point in the middle) */
            yei_put(&trk[0], J8_BAL, 64), yei_put(&trk[0], J8_SPLT, 60);
        if (!(pair.low && pair_low(pair.low - 1u)) && !pair_low(c != YEI_NONE ? c : (e == ENGI_OBX ? YEI_GX : YEI_GJ) * YEI_GSIZE))
            return;
        c = jr_cur(&trk[1]);
        yei_put(&trk[0], J8_LOWL, (int32_t)(c & 127u));
        yei_put(&trk[0], J8_LOWH, (int32_t)(c >> 7));
    }
    pair.hand = m != 0u;
    pair_put(J8_KEYM, m | (uint32_t)up ? (int32_t)m | up : 127);
    if (m)
        pair_set(m);
    else
        pair_off();
}
/* PORTAMENTO: On (up 0), Upp (1); the one that is lit goes off */
static void pair_porta(uint32_t up)
{
    int16_t *p = trk[0].p;
    int32_t k = ju8_keym(p), on = p[J8_SW] >> 3 & 1, u = k >> 2 & 1;
    if (up)
        u = !u, on = 0;
    else
        on = !on || u, u = 0;
    pair_put(J8_SW, (p[J8_SW] & ~8) | on << 3);
    k = (k & 3) | u << 2;
    pair_put(J8_KEYM, k ? k : 127);
}

/* the main loop, once a pass (jr_poll) */
static void pair_poll(int spl)                          /* spl: pad Spl is down */
{
    uint32_t c, on = trk[song.sel & 1u].p[P_AMODE] != 0;
    ju8_learn = (uint8_t)(spl && pair.mode == 2u);
    if (ju8_learned) {
        char b[8];
        c = ju8_learned - 1u;
        ju8_learned = 0;
        pair_put(J8_SPLT, (int32_t)c);
        note_name(b, c);
        ui_say("SPLIT ", b);
    }
    if (eng_idx(trk[0].eng_req) == ENGI_JU8 && on && !pair.arp)     /* the ARP switched on: POLY 2, as the original */
        for (c = 0; c < (pair.mode ? 2u : 1u); c++) {
            track_t *t = &trk[c];
            if ((pair.mode == 2u && c == 0u) || eng_idx(t->eng_req) != ENGI_JU8)
                continue;                               /* (a SPLIT arpeggiates LOWER) */
            t->p[J8_SW] |= 4;
            t->p[P_VOICE] = V_POLY;
            ui.force = 1;
        }
    pair.arp = (uint8_t)on;
    if (!pair.mode) {                                   /* LOWER, once its last note has died away: no sends (they kept the */
        track_t *t = &trk[1];                           /* echo and the reverb at work under a sound that has none) */
        for (c = 0; c < NVOICE && !t->v[c].active; c++)
            ;
        if (c == NVOICE && !ju8_pair_rq && !ju8_pair)
            t->p[P_REV] = t->p[P_DLY] = 0;
        return;
    }
    pair_same(song.sel & 1u);
    c = jr_cur(&trk[1]);                                /* LOWER changed (a load, WRITE to another place): UPPER's pair says so */
    if (c != YEI_NONE && c + 1u != pair.low) {
        pair.low = (uint16_t)(c + 1u);
        pair_put(J8_LOWL, (int32_t)(c & 127u));
        pair_put(J8_LOWH, (int32_t)(c >> 7));
    }
}
#endif /* JU8_SVC */
#endif
