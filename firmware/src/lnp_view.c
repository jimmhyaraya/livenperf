/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF 2.0-A A5: the page's model for a port (lnp_view.h). Only where LNP_VIEW is 1; included by lnp.c, last. */

UI_SMALL static int lnp_v_cpy(char *d, const char *s, uint32_t max)   /* copied; 1 if it changed */
{
    char t[24];
    str_cpy(t, s ? s : "", max < sizeof t ? max : sizeof t);
    if (str_eq(t, d))
        return 0;
    str_cpy(d, t, max);
    return 1;
}
/* the screen shown now, as a number: a list drawn on another screen is not this one's */
UI_SMALL static uint32_t lnp_view_key(void)
{
    return (uint32_t)ui.page | (uint32_t)ui.home << 8 | (uint32_t)(ui.menu != 0) << 9 | (uint32_t)(lnp_stage != 0) << 10 |
           (uint32_t)(lnp_show != 0) << 11 | (uint32_t)(lnp_pon_src != 0) << 12 | (uint32_t)(lnp_spk != 0) << 13 |
           (uint32_t)(ui.layer != LY_PLAY) << 14;
}
UI_SMALL static int lnp_view_cols_now(void) { return lnp_view.col_f == ui.frame; }
UI_SMALL static int lnp_view_foot_now(void) { return lnp_view.foot_f == ui.frame; }
UI_SMALL static int lnp_view_rows_now(void) { return lnp_view.nrows && lnp_view.rows_key == lnp_view_key(); }

/* ui_draw.c draw_column, every frame a page's columns are drawn */
UI_SMALL static void lnp_view_col(uint32_t c, const char *lb, const char *val, const char *un, uint16_t vc, int32_t ratio)
{
    lnp_vcol_t *v;
    int ch;
    if (c >= 4u)
        return;
    v = &lnp_view.col[c];
    ch = lnp_v_cpy(v->lb, lb, sizeof v->lb);
    ch |= lnp_v_cpy(v->val, val, sizeof v->val);
    ch |= lnp_v_cpy(v->un, un, sizeof v->un);
    {   /* bipolar: the column is a parameter's (its label the description's own), whose range has both signs */
        int16_t *vp;
        const param_desc_t *d = ui.home ? home_param(c, &vp) : page_desc(cur_page(), c, &vp);
        uint8_t bp = (uint8_t)(d && d->label == lb && d->min < 0 && d->max > 0);
        if (!ui.home && on_drum_page()) {               /* (2.0.1, QA VBF-SCR-13: the drums' pages, lnp_ui.c drum_std_cols:
                                                         * KIT's PAN and SOUND's TUNE centred; a column that picks, GRID's
                                                         * SOUND and STEP, KIT's KIT, SOUND's SOUND, no gauge, as STAGE's PUNCH) */
            bp = (uint8_t)((drum_page == 1u && c == 3u) || (drum_page == 2u && c == 1u));
            if (drum_page ? c == 0u : c < 2u)
                ratio = -1;
        }
        if (v->bipolar != bp)
            v->bipolar = bp, ch = 1;
    }
    if (v->vc != vc || v->ratio != (int16_t)ratio)
        v->vc = vc, v->ratio = (int16_t)ratio, ch = 1;
    if (lnp_view.col_f + 1u != ui.frame && lnp_view.col_f != ui.frame)
        ch = 1;                                         /* (columns again after a screen without them) */
    lnp_view.col_f = ui.frame;
    lnp_view.ver += (uint32_t)ch;
}

/* ui_draw.c draw_foot: its title as built ("ENV DEST 2/3", "MENU", "ADD TO LIST"), the sound and the engine */
UI_SMALL static void lnp_view_foot(const char *ti, const char *sound, const char *eng)
{
    char t[20];
    uint32_t i, k = 0, n = 0, d = 0;
    int ch;
    str_cpy(t, ti ? ti : "", sizeof t);
    i = str_len(t);
    while (i && t[i - 1u] >= '0' && t[i - 1u] <= '9')    /* " k/n" at the end: taken apart */
        i--, d++;
    if (d && i >= 3u && t[i - 1u] == '/') {
        uint32_t j = i - 1u, e = 0, p;
        while (j && t[j - 1u] >= '0' && t[j - 1u] <= '9')
            j--, e++;
        if (e && (j == 0u || t[j - 1u] == ' ')) {
            for (p = j; p < i - 1u; p++)
                k = k * 10u + (uint32_t)(t[p] - '0');
            for (p = i; t[p]; p++)
                n = n * 10u + (uint32_t)(t[p] - '0');
            t[j ? j - 1u : 0u] = 0;
        }
    }
    ch = lnp_v_cpy(lnp_view.title, t, sizeof lnp_view.title);
    ch |= lnp_v_cpy(lnp_view.sound, sound, sizeof lnp_view.sound);
    ch |= lnp_v_cpy(lnp_view.eng, eng, sizeof lnp_view.eng);
    if (lnp_view.k != (uint8_t)k || lnp_view.n != (uint8_t)n || lnp_view.track != song.sel)
        lnp_view.k = (uint8_t)k, lnp_view.n = (uint8_t)n, lnp_view.track = song.sel, ch = 1;
    if (lnp_view.foot_f + 1u != ui.frame && lnp_view.foot_f != ui.frame)
        ch = 1;
    lnp_view.foot_f = ui.frame;
    lnp_view.ver += (uint32_t)ch;
}

/* ui_draw.c draw_graph, the graph drawn again: no rows until its list draws them (a list emptied by a filter) */
UI_SMALL static void lnp_view_graph(void)
{
    lnp_view.ver += lnp_view.nrows != 0u;
    lnp_view.rows_f = ui.frame, lnp_view.rows_key = lnp_view_key(), lnp_view.nrows = 0, lnp_view.sel = 0xFFu;
    lnp_view.total = 0, lnp_view.pos = 0xFFFFu;
}
/* lnp_pages.c lnp_row: a list's row as drawn; the first of a frame starts the list again */
UI_SMALL static void lnp_view_row(const char *tag, const char *nm, int sel, uint16_t c, int cur, int cue)
{
    lnp_vrow_t *r;
    if (lnp_view.rows_f != ui.frame || lnp_view.rows_key != lnp_view_key())
        lnp_view.rows_f = ui.frame, lnp_view.rows_key = lnp_view_key(), lnp_view.nrows = 0, lnp_view.sel = 0xFFu,
        lnp_view.total = 0, lnp_view.pos = 0xFFFFu;
    if (lnp_view.nrows >= LNP_VIEW_ROWS)
        return;
    r = &lnp_view.row[lnp_view.nrows];
    str_cpy(r->tag, tag ? tag : "", sizeof r->tag);
    str_cpy(r->nm, nm ? nm : "", sizeof r->nm);
    r->c = c, r->sel = (uint8_t)(sel != 0), r->cur = (uint8_t)(cur != 0), r->cue = (uint8_t)(cue != 0);
    r->eng[0] = 0, r->fav = r->user = 0, r->trk = 0xFFu;
    if (sel)
        lnp_view.sel = lnp_view.nrows;
    lnp_view.nrows++;
    lnp_view.ver++;                                     /* (a list is drawn only when it changed) */
}

/* lnp_pages.c, after lnp_row in SOUNDS and BROWSE: the last row's engine, favourite, USER, track; cur: the track's */
UI_SMALL static void lnp_view_rowx(const char *eng, int fav, int user, uint32_t trk, int cur)
{
    lnp_vrow_t *r;
    if (!lnp_view.nrows || lnp_view.rows_f != ui.frame)
        return;
    r = &lnp_view.row[lnp_view.nrows - 1u];
    str_cpy(r->eng, eng ? eng : "", sizeof r->eng);
    r->fav = (uint8_t)(fav != 0), r->user = (uint8_t)(user != 0), r->trk = (uint8_t)(trk < 0xFFu ? trk : 0xFFu);
    r->cur |= (uint8_t)(cur != 0);
}
UI_SMALL static void lnp_view_total(uint32_t total, uint32_t pos)   /* after the rows: the whole list */
{
    if (lnp_view.rows_f != ui.frame)
        return;
    lnp_view.total = (uint16_t)total, lnp_view.pos = (uint16_t)(pos < 0xFFFFu ? pos : 0xFFFFu);
}
/* SOUNDS' row n (lnp_pages.c lnp_graph_snd): the song's sound's engine and whether it is a USER sound */
UI_SMALL static void lnp_view_sndx(uint32_t n, uint32_t trk)
{
    const lnp_song_t *s = lnp_cur == LNP_NONE ? 0 : lnp_song(lnp_cur);
    uint32_t kd = s ? lnp_snd_kind(s, n) : LNP_SND_EMPTY, e = NENGINES, u = 0;
    if (kd == LNP_SND_EMPTY) {
        lnp_view_rowx("", 0, 0, trk, 0);
        return;
    }
    if (kd == LNP_SND_DRUM) {
        lnp_view_rowx("DRUM", 0, 0, trk, 0);
        return;
    }
    {                                                    /* (2.0: the 16 places alike, by reference) */
        const lnp_snd_t *d = &s->snd[n % LNP_SNDS];
        uint32_t su = lnp_su(d), pp = d->preset;
        u = su != 0u;
        e = d->engine;
        if (su && su <= UP_SLOTS && up_used(su - 1u))
            e = up_crec(su - 1u)->engine;
        else if (!su)
            lnp_fac_live(&e, &pp);
    }
    lnp_view_rowx(e < NENGINES ? N_ENGNAME[e] : "", 0, (int)u, trk, 0);
}

/* the header's state and the transport, read from the core now (the same values as STATE, lnp_state.c) */
UI_SMALL static void lnp_view_head(lnp_vhead_t *h)
{
    uint32_t bar = 2u * LNP_SIGE[lnp_sig_now % LNP_NSIG], six = song.playing ? lnp_six() : 0u, b;
    memset(h, 0, sizeof *h);
    h->bpm = (uint16_t)song.g[G_BPM];
    h->playing = song.playing != 0, h->count_in = ci_on || lnp_w1;
    h->show = lnp_show != 0, h->stage = lnp_stage != 0, h->latch = lnp_latch != 0, h->punch = lnp_pon != 0;
    h->drop = lnp_drop != 0, h->mute = lnp_mute != 0;
    h->bar = (uint16_t)(six / bar), h->beat = (uint8_t)(six % bar), h->beats = (uint8_t)bar;
    h->part = lnp_scene, h->part_q = lnp_qscn;
    b = (uint32_t)lnp_at(lnp_cur, lnp_spos);
    h->song_pos = b < lnp_set.n ? (uint8_t)b : 0xFFu, h->set_n = lnp_set.n;
    h->cue = lnp_cue < LNP_SONGS ? lnp_cue : 0xFFu;
    h->unsaved = (uint8_t)lnp_dirty(), h->learn = mlu.on || lnp_plearn || lnp_rlrn, h->pat_rec = arp_prec != 0;
    h->octave = (int8_t)song.octave, h->punch_fx = lnp_pfx;
    str_cpy(h->screen, lnp_sv_screen(), sizeof h->screen);
    str_cpy(h->msg, ui.msg_t ? ui.msg : "", sizeof h->msg);
    h->msg_kind = !ui.msg_t ? 0u : ui.arm && ui.arm_t ? 2u : 1u;
}

/* (2.0 "sounds") the song's sound list and its drums, read now (contract §4) */
UI_SMALL static void lnp_view_sounds(lnp_vsounds_t *v)
{
    uint32_t i, n = lnp_nsounds(), p, t;
    memset(v, 0, sizeof *v);
    v->sel = 0xFFu;
    n = n < 16u ? n : 16u;
    for (i = 0; i < n; i++) {
        lnp_vsnd_t *d = &v->s[v->n];
        if ((p = lnp_place_of(i)) >= 16u || !(d->kind = (uint8_t)lnp_place_info(p, d->nm, d->eng)))
            continue;
        d->place = (uint8_t)p;
        d->ring = (uint8_t)(lnp_place_ringing(p) != 0);
        d->layer = (uint8_t)((t = lnp_place_layer(p)) < 16u ? t : 0xFFu);
        d->trk = (uint8_t)((t = lnp_place_trk(p)) < NTRK ? t : 0xFFu);
        if (p == lnp_place)
            v->sel = v->n;
        v->n++;
    }
    if (v->sel != 0xFFu && v->n > 4u)
        v->first = (uint8_t)clamp((int32_t)v->sel - 1, 0, (int32_t)v->n - 4);
    lnp_drum_what(v->groove);
    v->groove[sizeof v->groove - 1] = 0;
    v->kit = (uint8_t)clamp(TDRUM->p[P_E0], 0, DRUM_KITS - 1);
    str_cpy(v->kitnm, DRUM_KIT_NAMES[drum_kit()], sizeof v->kitnm);
    v->muted = (uint8_t)(lnp_drums_muted() != 0);
    v->level = (uint8_t)clamp(TDRUM->p[P_LEVEL], 0, 127);
}
