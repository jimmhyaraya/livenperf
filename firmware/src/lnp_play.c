/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF 2.0 (Jim 2026-12-17, UX Expert's design A): the song's SOUNDS, no T1 / T2 / T3 in sight. The common
 * contract, /mnt/project-files/livenperf/v20-sonidos/contrato-2.0-sonidos.txt.
 *
 * A song has 16 places (0..15), each empty or a sound; the list is the places with a sound, in order. One is chosen
 * (lnp_place): the keys play it, the edit buttons open it. The engine still has 3 synth players (tracks 0..2) and the
 * drums: choosing a sound puts it on a player (the one holding it already, else a free one, else the one chosen
 * longest ago), song.sel is that player. A sound left sounding on its own (LATCH, held notes, its arp) "rings" (the
 * screen's ▶) until STOP. The drums are not a place: every song has its own (kit, values, groove), muted or not.
 * MAIN side only. Included from lnp.c after lnp_stage.c; declared in lnp_ui.h (lnp_ui.c and the boards call them). */

static uint8_t lnp_mix_dr;                              /* MIX: its cursor on the DRUMS row (lnp_mix_*; a sound chosen: off) */


/* place n holds a synth sound (not the drums, not empty). (2.0, coordinator on QA QW-V20-E9) a reference whose USER
 * sound was erased, or whose preset is gone, stays in the list as "EMPTY": a place that vanished confuses; chosen,
 * it plays its engine's INIT (lnp_sound_put, as 1.4) */
UI_SMALL static int lnp_place_ok(uint32_t n)
{
    return lnp_cur != LNP_NONE && n < LNP_SNDS && lnp_song(lnp_cur)->snd[n].kind == LNP_SND_PART;
}
UI_SMALL static int lnp_place_gone(uint32_t n)    /* listed, its sound gone (lnp_snd_kind: empty) */
{
    return lnp_place_ok(n) && lnp_snd_kind(lnp_song(lnp_cur), n) != LNP_SND_PART;
}
UI_SMALL static uint32_t lnp_nsounds(void)
{
    uint32_t n, c = 0;
    for (n = 0; n < LNP_SNDS; n++)
        c += (uint32_t)lnp_place_ok(n);
    return c;
}
UI_SMALL static uint32_t lnp_place_of(uint32_t i)
{
    uint32_t n;
    for (n = 0; n < LNP_SNDS; n++)
        if (lnp_place_ok(n) && !i--)
            return n;
    return LNP_NONE;
}
UI_SMALL static uint32_t lnp_list_pos(uint32_t place)
{
    uint32_t n, c = 0;
    if (!lnp_place_ok(place))
        return LNP_NONE;
    for (n = 0; n < place; n++)
        c += (uint32_t)lnp_place_ok(n);
    return c;
}
UI_SMALL static uint32_t lnp_place_trk(uint32_t place)
{
    uint32_t t;
    for (t = 0; place < LNP_SNDS && t < NPART; t++)
        if (lnp_tsnd[t] == place && !trk[t].p[P_MUTE])
            return t;
    return LNP_NONE;
}
UI_SMALL static int lnp_trk_held(uint32_t t)     /* a voice of player t held (attack, decay, sustain), not let go */
{
    uint32_t i;
    for (i = 0; i < NVOICE; i++)
        if (trk[t].v[i].active && trk[t].v[i].stage && trk[t].v[i].stage < 3u)
            return 1;
    return 0;
}
/* player t sounds on its own: LATCH on it, a note held, its arp running; a note let go, in its release, is not
 * (QA QF-39, QF-40: the contract's "rings", and a player free for the next sound) */
UI_SMALL static int lnp_trk_rings(uint32_t t)
{
    track_t *p = &trk[t % NTRK];
    return (lnp_latch && (((lnp_latch >> 8) & 3u) == t || ((lnp_lat_lnk >> t) & 1u))) || lnp_trk_held(t % NTRK) ||
           (p->p[P_AMODE] && p->nheld);
}
UI_SMALL static int lnp_place_ringing(uint32_t place)   /* (QA QF-41: not the chosen one's LAYER partner, played with it) */
{
    uint32_t t = lnp_place_trk(place);
    return t != LNP_NONE && t != song.sel && !((lnp_link >> t) & 1u) && lnp_trk_rings(t);
}
UI_SMALL static uint32_t lnp_place_layer(uint32_t place)
{
    uint32_t l = place < LNP_SNDS && lnp_cur != LNP_NONE ? lnp_lay_k == lnp_cur + 1u ? lnp_lay_new[place]   /* (E7: made, */
                                                          : lnp_song(lnp_cur)->layer[place] : 0u;   /* not saved yet; the song's, mutual) */
    return l && lnp_place_ok(l - 1u) ? l - 1u : LNP_NONE;
}
/* the player a sound goes on, keeping "keep" (the chosen one, when a layer is put beside it): the one holding it
 * already, else a free one, else the one chosen longest ago */
UI_SMALL static uint32_t lnp_player_for(uint32_t place, uint32_t keep)
{
    uint32_t t, best = LNP_NONE;
    if ((t = lnp_place_trk(place)) != LNP_NONE)
        return t;
    if (song.sel < NPART && song.sel != keep && !lnp_trk_rings(song.sel) && !lnp_snd_edited(song.sel))
        return song.sel;                                 /* (the chosen sound's player, silent: it changes sound) */
    for (t = 0; t < NPART; t++)                          /* (2.0.1, QA VBF-SCR-3: a sound edited, not STOREd, keeps */
        if (t != keep && !lnp_trk_rings(t) && !lnp_snd_edited(t) &&   /* its player while another is free: back on */
            (best == LNP_NONE || lnp_puse[t] < lnp_puse[best]))       /* it, the edit is there) */
            best = t;
    if (best != LNP_NONE)
        return best;
    for (t = 0; t < NPART; t++)
        if (t != keep && !lnp_trk_rings(t) && (best == LNP_NONE || lnp_puse[t] < lnp_puse[best]))
            best = t;
    if (best != LNP_NONE)
        return best;
    for (t = 0; t < NPART; t++)
        if (t != keep && (best == LNP_NONE || lnp_puse[t] < lnp_puse[best]))
            best = t;
    return best;
}
UI_SMALL static void lnp_player_cut(uint32_t t)  /* player t's notes, its LATCH and its arp ended */
{
    if (lnp_latch && ((lnp_latch >> 8) & 3u) == t)
        lnp_latch_off();
    kh_release(&trk[t]);
    fm1_irq_off();
    trk_all_off(&trk[t]);
    fm1_irq_on();
}
/* (2.7.x, Jim 2026-12-27: "it is when you change that it must say so, not going into Show") rehearsal, the preset that
 * plays edited, not stored, and another one asked for (the wheel, a pad, a pedal, SELECT, SAVE on BANK PRESETS): the first
 * step says it and changes nothing; the next one, LNP_DQ_REST after the last (a turn does not answer itself) and while
 * the text is up, changes, and the edit is lost. Never in Show. Its LAYER partner asked for: it still plays, not left.
 * 1: held */
UI_SMALL static int lnp_leave_held(uint32_t to)
{
    static uint32_t t0 __attribute__((section(".bss.lnp_tail")));
    uint32_t rest = fm1_ms - t0 >= LNP_DQ_REST;
    t0 = fm1_ms;
    if (lnp_show || to == lnp_place || (to < LNP_SNDS && lnp_place_layer(to) == lnp_place) ||
        !(lnp_parts_on ? song.sel < NPART && lnp_snd_edited(song.sel) : lnp_any_snd_edited()))
        return 0;
    if (ui.msg_t && str_eq(ui.msg, LNP_LEAVE_TXT)) {
        if (rest)
            ui.msg_t = 0, ui.force = 1;
        return !rest;
    }
    ui_message(LNP_LEAVE_TXT);
    lnp_lv_by = lnp_lv_id;                               /* (any other control: a no, lnp_lv_touch) */
    ui.msg_t = (uint8_t)(LNP_NSV_MS / UI_TICK_MS);
    ui.force = 1;
    return 1;
}
/* (2.7.x) the edits of the presets left: gone, their sound as stored (lnp_snd_forget), once their player is silent: a
 * note, LATCH or an arp that goes on keeps its sound (lnp_poll, every 300 ms) */
UI_SMALL static void lnp_left_drop(void)
{
    static uint32_t c __attribute__((section(".bss.lnp_tail")));
    uint32_t t, i;
    if (fm1_ms - c < 300u || lnp_cur == LNP_NONE || lnp_pv.on || lnp_bun.on || LNP_ED_STAGING())
        return;
    c = fm1_ms;
    for (t = 0; t < NPART; t++) {
        for (i = 0; i < NVOICE && !trk[t].v[i].active; i++)
            ;
        if (i == NVOICE && !lnp_snd_now(t) && !lnp_trk_rings(t) && lnp_snd_edited(t))
            lnp_snd_forget(t);
    }
}
UI_SMALL static void lnp_play_place(uint32_t place)
{
    uint32_t t, l, tl, brw;
    if (!lnp_place_ok(place))
        return;
    brw = lnp_bun.on && place != lnp_place && !ui.home && !ui.menu && !lnp_stage && cur_page()->graph == GR_BROWSE;
    if (brw)                                             /* (2.1, QA S21-01: a place picked on PRESETS, a pad, while a */
        lnp_bun_back();                                  /* preset is tried: the one tried given back first, so no place
                                                         * holds it; PRESETS tries again on the new place's player) */
    t = lnp_player_for(place, LNP_NONE);
    if (t == LNP_NONE)
        return;
    if (lnp_tsnd[t] != place) {
        lnp_player_cut(t);                               /* (an edit on it: left before, said then, lnp_leave_held) */
        lnp_snd_on(t, place);
    } else if (!lnp_snd_now(t) && !lnp_trk_rings(t) && lnp_snd_edited(t)) {
        lnp_snd_forget(t);                               /* (2.7.x: back before lnp_left_drop: as stored too) */
    }
    trk[t].p[P_MUTE] = 0;
    lnp_puse[t] = ++lnp_pclk;
    lnp_link = 0;
    if ((l = lnp_place_layer(place)) != LNP_NONE && (tl = lnp_player_for(l, t)) != LNP_NONE) {
        if (lnp_tsnd[tl] != l) {                         /* (its LAYER: on another player, the keys play both) */
            lnp_player_cut(tl);
            lnp_snd_on(tl, l);
        }
        trk[tl].p[P_MUTE] = 0;
        lnp_puse[tl] = lnp_pclk;
        lnp_link = (uint8_t)(1u << t | 1u << tl);
    }
    track_select(t);
    lnp_place = (uint8_t)place;
    lnp_mix_dr = 0;
    lnp_gen++;
    ui.force = 1;
    if (brw)
        lnp_bun_take();                                  /* (S21-01: what HOME gives back now, the new place's) */
}
UI_SMALL static void lnp_sound_step(int32_t d)
{
    uint32_t i = lnp_list_pos(lnp_place), n = lnp_nsounds();
    if (!n)
        return;
    if (i == LNP_NONE)
        i = d > 0 ? 0u : n - 1u;
    else if ((d < 0 && !i) || (d > 0 && i + 1u >= n)) {
        ui_message(d < 0 ? "FIRST PRESET" : "LAST PRESET");
        return;
    } else                                               /* (2.0, QA VIBE D3, the coordinator: a turn's detents all
                                                          * counted, up to the list's ends) */
        i = (uint32_t)clamp((int32_t)i + d, 0, (int32_t)n - 1);
    if (lnp_leave_held(lnp_place_of(i)))
        return;
    lnp_play_place(lnp_place_of(i));
}
/* (2.0.1, Jim 2026-12-18) STAGE shows the chosen sound big; the list of four only while searching. (2.2, Jim
 * 2026-12-18) each of the first three detents in a row changes the preset and the big view stays; the fourth (within
 * LNP_SNDL_MS of the one before; several in one frame count each) shows the list, until LNP_SNDL_MS after the last.
 * The knobs only (SELECT, PRESETS in Show): pads, pedal, MIDI keep it big */
#define LNP_SNDL_MS 1000u
#define LNP_SNDL_N 4u                                    /* (the detent in a row that shows the list; 2.0.1: 2) */
static uint32_t lnp_sndl_t, lnp_sndl_until;              /* the last detent's time; the list shown until (0: big) */
static uint8_t lnp_sndl_n;                               /* (2.2) the detents in a row so far */
UI_SMALL static int lnp_snd_listing(void)                /* 1: STAGE shows the list (the ports too) */
{
    if (lnp_sndl_until && (int32_t)(fm1_ms - lnp_sndl_until) >= 0)
        lnp_sndl_until = 0;
    return lnp_sndl_until != 0u;
}
UI_SMALL static void lnp_sound_knob(int32_t d)
{
    uint32_t now = fm1_ms | 1u, a = (uint32_t)(d < 0 ? -d : d);   /* (odd, as kept: an even ms gave now - t = -1, QA
                                                          * AMP-S-02) */
    if (!(lnp_sndl_t && now - lnp_sndl_t < LNP_SNDL_MS))
        lnp_sndl_n = 0;                                  /* (a rest: counted from this one) */
    lnp_sndl_n = (uint8_t)(lnp_sndl_n + a < LNP_SNDL_N ? lnp_sndl_n + a : LNP_SNDL_N);
    if (lnp_snd_listing() || lnp_sndl_n >= LNP_SNDL_N)
        lnp_sndl_until = (now + LNP_SNDL_MS) | 1u;
    lnp_sndl_t = now;
    lnp_sound_step(d);
}
UI_SMALL static void lnp_sound_look(void)                /* (2.7, QA CT-1) the list shown, nothing chosen */
{
    lnp_sndl_until = (fm1_ms + LNP_SNDL_MS) | 1u;
}
UI_SMALL static void lnp_ring_stop(void)         /* STOP ▶: every sound still ringing, not the chosen one, not the drums */
{
    uint32_t t, any = 0;
    for (t = 0; t < NPART; t++)
        if (t != song.sel && !((lnp_link >> t) & 1u) && lnp_trk_rings(t))
            lnp_player_cut(t), any = 1;
    ui_message(any ? "STOPPED" : "NOTHING RINGING");
}
UI_SMALL static int lnp_drums_muted(void) { return TDRUM->p[P_MUTE] != 0; }
/* (2.6, UX's rule: a gesture of playing is not an edit) rehearsal: till the next bank, nothing unsaved, SAVE held writes it
 * on GROOVE only (lnp_song.c lnp_put); a bank whose drums are OFF: on for now, the bank as it was. Show: until the next song */
UI_SMALL static void lnp_drums_mute(int on)
{
    if (!lnp_show)
        lnp_drmute = (uint8_t)(on != 0 && (lnp_scn[0].drum & 1u));
    TDRUM->p[P_MUTE] = (int16_t)(on != 0);              /* (Show: the song's own back on the next one, lnp_load_now) */
    ui_message(on ? "DRUMS MUTED" : "DRUMS ON");
    lnp_gen++;
    ui.force = 1;
}
UI_SMALL static void lnp_drums_mute_toggle(void) { lnp_drums_mute(!lnp_drums_muted()); }
UI_SMALL static void lnp_tempo_step(int32_t d)
{
    song.g[G_BPM] = (int16_t)clamp(song.g[G_BPM] + d, GP[G_BPM].min, GP[G_BPM].max);
    lnp_bpm_mom = song.g[G_BPM];                        /* (E28: momentary, as a tempo tapped) */
    ui.bpm_t = 40;
    ui.force = 1;
}
/* the drums' four pages: 0 GROOVE, 1 GRID, 2 KIT, 3 DRUM (its sounds' TUNE, DECAY); the keys play the drums on the
 * last three (the player chosen before, back when they are left: lnp_grid_sel) */
UI_SMALL static void lnp_drums_open(uint32_t page)
{
    if (!page) {
        uint32_t g = lnp_drum_grv(), u;                  /* (QA BF-F-01: on the song's groove, as SONG's PART DRUMS; 2.3: */
        lnp_grv_sel = (uint8_t)g;                        /* OFF, KEYS too, no cursor of its own, UX D1) */
        for (u = 0; u < LNP_UGR && lnp_ugr(u); u++)      /* (STORE's USER: the bank's if a USER, else the first free) */
            ;
        lnp_gst = (uint8_t)(g > LNP_NGROOVE ? g - LNP_NGROOVE - 1u : u < LNP_UGR ? u : 0u);
        lnp_open_graph(GR_LGRV);
        return;
    }
    if (!is_drum(TSEL))
        lnp_grid_sel = (uint8_t)(song.sel + 1u);
    track_select(TRK_DRUM);
    lnp_stage = 0;
    studio_open(SC_DRUM);
    drum_page = (uint8_t)(page == 1u ? 0u : page == 2u ? 1u : 2u);
    ui.force = 1;
}
UI_SMALL static void lnp_drums_take(void)                /* (2.7: FX pressed on GROOVE, lnp_ui.c lnp_on_open_family) */
{
    if (!is_drum(TSEL))
        lnp_grid_sel = (uint8_t)(song.sel + 1u);
    track_select(TRK_DRUM);
}
/* off the drums' pages to a sound's (EDIT, ENV, LFO there): the keys back on the chosen sound's player */
UI_SMALL static void lnp_drums_back(void)
{
    uint32_t t = lnp_grid_sel ? lnp_grid_sel - 1u : lnp_place_trk(lnp_place);
    lnp_grid_sel = 0;
    if (t >= NPART && lnp_place_ok(lnp_place)) {         /* (on no player: put on one, as choosing it does) */
        lnp_play_place(lnp_place);
        t = lnp_place_trk(lnp_place);
    }
    track_select(t < NPART ? t : 0u);
}
/* the chosen sound, from the players (a song loaded, a part, the editor): the player the keys play */
UI_SMALL static void lnp_play_sync(void)
{
    uint32_t n = song.sel < NPART ? lnp_tsnd[song.sel] : LNP_NONE;
    if (song.sel < NPART && n != lnp_place)
        lnp_place = (uint8_t)(lnp_place_ok(n) ? n : LNP_NONE);
}
/* a place's sound for a port (lnp_view_sounds): kind 0 empty, 1 factory, 2 USER; its name and engine */
UI_SMALL static uint32_t lnp_place_info(uint32_t place, char *nm, char *eng)
{
    const lnp_snd_t *d;
    uint32_t e, su;
    nm[0] = eng[0] = 0;
    if (!lnp_place_ok(place))
        return 0;
    d = &lnp_song(lnp_cur)->snd[place];
    su = lnp_su(d);
    if (lnp_place_gone(place)) {
        str_cpy(nm, "EMPTY", 6);
        return su ? 2u : 1u;
    }
    lnp_snd_label(nm, lnp_cur, place);
    e = d->engine;
    if (su && su <= UP_SLOTS && up_used(su - 1u))
        e = up_eng(up_crec(su - 1u));
    else if (!su) {
        uint32_t p = d->preset;
        lnp_fac_live(&e, &p);                            /* (1.1: a retired engine's: the one it is now) */
    }
    str_cpy(eng, ENGINES[e % NENGINES]->name, 10);
    return su ? 2u : 1u;
}
/* the song's drums now: its groove ("ROCK", "USER 3"), KEYS (played on the keys) or OFF; b holds 8 */
UI_SMALL static void lnp_drum_what(char *b)
{
    uint32_t gq = lnp_scene < LNP_SCN ? lnp_scn_groove(&lnp_scn[lnp_scene]) : 0u;
    if (gq)
        lnp_groove_long(gq, b, 7u);                  /* (2.4, UX: "U1 ROCK", the name cut to 7 letters) */
    else
        str_cpy(b, lnp_scene < LNP_SCN && ((lnp_scn[lnp_scene].drum & 1u) || !lnp_drums_muted()) ? "KEYS" : "OFF", 8);
                                                     /* (2.5, UX: no groove, turned on in Show by SEQ: KEYS, it sounds) */
}

/* (2.0, UX Expert: MIX a row per sound + DRUMS) the song's level's MIX page (SLOOP's TRACKS, ui_studio.c): the song's
 * sounds in order, then its drums. KNOB 1 walks the rows (a sound: chosen and heard, as SELECT on STAGE; DRUMS: their
 * level and pan, the keys keep the sound), 2 LEVEL, 3 SWING, 4 PAN. No MUTE per sound (the Auditor's Q1: choosing a
 * sound plays it; the drums' mute is their own, pad / SEQ in Show / pedal). The values the players' (lnp_capture
 * keeps them with the song); a sound on no player shows the song's (its own: the defaults). (QA QF-61) In the pages'
 * frame, as its siblings SONG .. LAYER: the header with the pick, the four columns, five rows in the graph, the
 * footer "MIX 5/5" with the chosen sound */
#define LNP_MX_ROWS 5u
#define LNP_MX_H 24
UI_SMALL static int lnp_mix_on_dr(void)          /* MIX's cursor on DRUMS (or no sound chosen) */
{
    return lnp_mix_dr || lnp_list_pos(lnp_place) == LNP_NONE;
}
UI_SMALL static uint32_t lnp_mix_val(uint32_t n, int32_t *pan)   /* place n's level and pan (LNP_PL_DRUM: the drums') */
{
    uint32_t t;
    const lnp_snd_t *d;
    if (n >= LNP_SNDS) {
        *pan = TDRUM->p[P_PAN];
        return (uint32_t)song.g[G_DRLVL] & 127u;
    }
    for (t = 0; t < NPART; t++)
        if (lnp_tsnd[t] == n && !(lnp_pv.on && lnp_pv.trk == t)) {   /* (a player lent to SOUNDS' browsing: its own
                                                         * sound's level kept apart, lnp_pv_hear) */
            *pan = trk[t].p[P_PAN];
            return (uint32_t)trk[t].p[P_LEVEL] & 127u;
        }
    if (lnp_mix_k == lnp_cur + 1u && ((lnp_mix_has >> n) & 1u)) {   /* (E30: changed, not saved yet) */
        *pan = lnp_mix_pn[n];
        return (uint32_t)lnp_mix_lv[n] & 127u;
    }
    d = &lnp_song(lnp_cur)->snd[n];                    /* (the sound's own: the defaults, as lnp_sound_put gives them) */
    *pan = LNP_SP(d, P_PAN) == LNP_PAN_OWN ? 0 : LNP_SP(d, P_PAN);
    return LNP_SP(d, P_LEVEL) == LNP_LV5_OWN ? LNP_LV_DEF : (uint32_t)LNP_SP(d, P_LEVEL) & 127u;
}
UI_SMALL static void lnp_mix_pan(char *b, int32_t p)   /* "C", "L12", "R5" */
{
    b[0] = p < 0 ? 'L' : p > 0 ? 'R' : 'C';
    b[1] = 0;
    if (p)
        fmt_int(b + 1, p < 0 ? -p : p);
}
UI_SMALL static void lnp_mix_walk(int32_t d)
{
    uint32_t n = lnp_nsounds(), i = lnp_list_pos(lnp_place);
    if (lnp_mix_on_dr()) {
        if (d < 0 && n && lnp_leave_held(lnp_place_of(n - 1u)))
            ;
        else if (d < 0 && n)
            lnp_play_place(lnp_place_of(n - 1u));        /* (lnp_play_place: the cursor back on the sounds) */
        else
            ui_message(n ? "THE DRUMS: LAST" : "NO PRESETS YET");
    } else if (d > 0 && i + 1u >= n) {
        lnp_mix_dr = 1;
    } else {
        lnp_sound_step(d > 0 ? 1 : -1);
    }
    ui.force = 1;
}
/* MIX's knobs (lnp_on_tracks_knob): 1 the row, the drums' LEVEL and PAN here; 1: done, 0: SLOOP's (TSEL, swing) */
UI_SMALL static int lnp_mix_knob(uint32_t slot, int32_t steps)
{
    int16_t *vp;
    const param_desc_t *d;
    if (lnp_cur == LNP_NONE)
        return 0;
    if (!slot) {
        lnp_mix_walk(steps);
        return 1;
    }
    if (slot == 2u || !lnp_mix_on_dr())
        return 0;
    vp = slot == 1u ? &song.g[G_DRLVL] : &TDRUM->p[P_PAN];
    d = slot == 1u ? &GP[G_DRLVL] : &TP[P_PAN];
    *vp = (int16_t)clamp(*vp + accel(EN_K1 + slot, steps, d->max - d->min), d->min, d->max);
    return 1;
}
UI_SMALL static int lnp_on_tracks_draw(void)     /* 1: MIX drawn (a song loaded), not SLOOP's four tracks */
{
    static uint32_t rows;
    static char v[4][8];
    static const char *const lab[4] = {"PRESET", "LEVEL", "SWING", "PAN"};
    int32_t ratio[4], pn;
    uint32_t n, tot, cur, first, r, h, lv;
    char nm[16], eng[10], pb[6], un0[6];
    if (LNP_SEQ_UI || lnp_cur == LNP_NONE)
        return 0;
    if (ui.force) {
        draw_frame();
        lcd_fill(0, Y_GRAPH + LNP_MX_ROWS * LNP_MX_H, 240, H_GRAPH - LNP_MX_ROWS * LNP_MX_H, C_BLACK);
    }
    draw_head();
    n = lnp_nsounds();
    tot = n + 1u;
    cur = lnp_mix_on_dr() ? n : lnp_list_pos(lnp_place);
    first = tot > LNP_MX_ROWS ? (uint32_t)clamp((int32_t)cur - 2, 0, (int32_t)(tot - LNP_MX_ROWS)) : 0u;
    h = 2166136261u ^ cur << 8 ^ n << 16 ^ (uint32_t)lnp_gen << 20 ^ (uint32_t)lnp_drums_muted();
    for (r = first; r < tot && r < first + LNP_MX_ROWS; r++) {
        h = h * 16777619u ^ lnp_mix_val(r < n ? lnp_place_of(r) : LNP_PL_DRUM, &pn);
        h = h * 16777619u ^ (uint32_t)(pn + 200);
    }
    if (ui.force || h != rows) {
        rows = h;
        for (r = first; r < first + LNP_MX_ROWS; r++) {  /* (a row a canvas: the canvas holds 120 rows at most) */
            uint32_t p = r < n ? lnp_place_of(r) : LNP_PL_DRUM, on = r == cur;
            int32_t x;
            uint16_t tc = on ? C_BLACK : C_HI;
            cv_begin(240, LNP_MX_H, C_BLACK);
            if (r < tot) {
                lv = lnp_mix_val(p, &pn);
                if (on)
                    lnp_rrect(0, 1, 234, LNP_MX_H - 2, C_AMB);
                if (p < LNP_SNDS) {
                    char num[4];
                    lnp_lbl_n = 10;                      /* (the list's names: 10 letters, nm holds 16) */
                    lnp_place_info(p, nm, eng);
                    lnp_lbl_n = 8;
                    lnp_fitn(nm, 10);
                    fmt_int(num, (int32_t)p + 1);
                    cv_text(6, 4, &FONT_S, num, on ? C_BLACK : C_DIM);
                    lng_nm = nm;
                    cv_text(30, 4, &FONT_S, nm, tc);
                    lng_nm = 0;
                } else {
                    x = cv_text(30, 4, &FONT_S, "DRUMS", on ? C_BLACK : RGB(255, 60, 60));
                    if (lnp_drums_muted())
                        cv_text(x + 8, 4, &FONT_S, "MUTED", on ? C_BLACK : RGB(255, 60, 60));
                }
                cv_rect(132, 10, 52, 5, on ? C_BLACK : C_LINE);   /* the level, a bar */
                if (lv)
                    cv_rect(132, 10, (int32_t)lv * 52 / 127, 5, on ? C_WHITE : C_GRAY);
                lnp_mix_pan(pb, pn);
                cv_text(228 - text_w(&FONT_S, pb), 4, &FONT_S, pb, tc);
            }
            if (tot > LNP_MX_ROWS) {                     /* where the six are in the list, at the right */
                int32_t H = (int32_t)(LNP_MX_ROWS * LNP_MX_H), bh = H * (int32_t)LNP_MX_ROWS / (int32_t)tot,
                        y0 = (H - bh) * (int32_t)first / (int32_t)(tot - LNP_MX_ROWS), o = (int32_t)(r - first) * LNP_MX_H;
                cv_rect(237, 0, 2, LNP_MX_H, C_LINE);
                if (y0 + bh > o && y0 < o + LNP_MX_H)
                    cv_rect(237, y0 - o, 2, bh, C_GRAY);
            }
            cv_blit(0, Y_GRAPH + (r - first) * (uint32_t)LNP_MX_H);
        }
    }
    lv = lnp_mix_val(cur < n ? lnp_place_of(cur) : LNP_PL_DRUM, &pn);
    un0[0] = 0;                                          /* (2.1, UX on a6de79f: the name squeezed, "TINEEP": its */
    if (cur < n) {                                       /* place in the list instead, as PLACES' "1/16"; the name is */
        fmt_int(v[0], (int32_t)cur + 1);                 /* on its row and in the footer) */
        un0[0] = '/';
        fmt_int(un0 + 1, (int32_t)n);
    } else
        str_cpy(v[0], "DR", sizeof v[0]);
    {                                                    /* (2.0, QA QW-V20-E31: in dB, as SOUNDS and EDIT show it) */
        const char *un = "";
        char lb[12];
        param_format(cur < n ? &TP[P_LEVEL] : &GP[G_DRLVL], (int32_t)lv, lb, &un);
        if (str_len(lb) + str_len(un) < sizeof v[1])
            str_cpy(lb + str_len(lb), un, sizeof lb - str_len(lb));
        str_cpy(v[1], lb, sizeof v[1]);
    }
    fmt_int(v[2], clamp(song.g[G_SWING], 0, 100));
    lnp_mix_pan(v[3], pn);
    ratio[0] = tot > 1u ? (int32_t)(cur * 1000u / (tot - 1u)) : 500;
    ratio[1] = (int32_t)lv * 1000 / 127;
    ratio[2] = song.g[G_SWING] * 10;
    ratio[3] = (clamp(pn, -64, 63) + 64) * 1000 / 127;
    for (r = 0; r < 4u; r++)
        draw_column(r, lab[r], v[r], r ? "" : un0, VAL(r), ratio[r], ICON_AUTO);
    draw_foot();
    return 1;
}

/* (2.0, coordinator on QA QW-V20-E7: 1.x's LINK by track is the places' LAYER) SONG's LAYER page: KNOB 1 the sound
 * (as SELECT), KNOB 2 the one the keys play with it, OFF or another sound of the song (not an empty place, not the
 * drums); mutual, no chains (a pair it breaks undone both ways), heard at once, unsaved until SAVE (lnp_lay_apply).
 * Not in Show */
UI_SMALL static void lnp_lay_pair(uint32_t place, uint32_t with)   /* the pending table only (lnp_lay_apply) */
{
    uint32_t o;
    if (lnp_lay_k != lnp_cur + 1u) {
        memcpy(lnp_lay_new, lnp_song(lnp_cur)->layer, sizeof lnp_lay_new);
        lnp_lay_k = (uint8_t)(lnp_cur + 1u);
    }
    if ((o = lnp_lay_new[place]) != 0u)
        lnp_lay_new[(o - 1u) % LNP_SNDS] = 0;
    lnp_lay_new[place] = 0;
    if (with != LNP_NONE) {
        if ((o = lnp_lay_new[with]) != 0u)
            lnp_lay_new[(o - 1u) % LNP_SNDS] = 0;
        lnp_lay_new[with] = (uint8_t)(place + 1u), lnp_lay_new[place] = (uint8_t)(with + 1u);
    }
}
UI_SMALL static void lnp_layer_set(uint32_t place, uint32_t with)
{
    if (lnp_show || !lnp_place_ok(place) || (with != LNP_NONE && (with == place || !lnp_place_ok(with))))
        return;
    lnp_lay_pair(place, with);
    lnp_play_place(place);
}
/* (QA QW-V20-E21) KNOB 2 walks the sounds: each step from the pairs as they were when the walk began on this sound, so
 * a sound passed over keeps its partner; only the one KNOB 2 stops on leaves its own. Another sound chosen, a song
 * loaded, a backup sent: a new walk (lnp_lay_cp) */
UI_SMALL static void lnp_knob_layer(uint32_t slot, int32_t steps)
{
    uint32_t n = lnp_nsounds(), i, c = 0, at = 0, l;
    uint8_t list[LNP_SNDS + 1u];
    if (lnp_place >= LNP_SNDS || !n) {
        ui_message("CHOOSE A PRESET");
        return;
    }
    if (slot == 0u) {
        i = lnp_list_pos(lnp_place);
        i = lnp_place_of((uint32_t)clamp((int32_t)(i < n ? i : 0u) + steps, 0, (int32_t)n - 1));
        if (!lnp_leave_held(i))
            lnp_play_place(i);
        return;
    }
    if (slot != 1u)
        return;
    if (lnp_show) {
        ui_message("NOT IN SHOW");
        return;
    }
    l = lnp_place_layer(lnp_place);
    list[c++] = LNP_NONE;
    for (i = 0; i < n; i++)
        if (lnp_place_of(i) != lnp_place && !lnp_place_gone(lnp_place_of(i)))   /* (UX: no empty one) */
            list[c++] = (uint8_t)lnp_place_of(i);
    for (i = 0; i < c; i++)
        if (list[i] == l)
            at = i;
    i = (uint32_t)clamp((int32_t)at + steps, 0, (int32_t)c - 1);
    if (i != at) {
        if (l < LNP_SNDS && lnp_place_trk(l) < NPART && lnp_snd_edited(lnp_place_trk(l)) && lnp_leave_held(LNP_NONE))
            return;                                      /* (2.7.x: the LAYER let go is edited: said first, as leaving it) */
        if (lnp_lay_cp != lnp_place) {
            memcpy(lnp_lay_snap, lnp_lay_k == lnp_cur + 1u ? lnp_lay_new : lnp_song(lnp_cur)->layer, sizeof lnp_lay_snap);
            lnp_lay_cp = lnp_place;
        }
        memcpy(lnp_lay_new, lnp_lay_snap, sizeof lnp_lay_new);
        lnp_lay_k = (uint8_t)(lnp_cur + 1u);
        lnp_layer_set(lnp_place, list[i]);
    }
}
UI_SMALL static void lnp_graph_layer(void)
{
    char nm[16], eng[12], num[4];
    uint32_t l = lnp_place_layer(lnp_place), r;
    for (r = 0; r < 2u; r++) {
        uint32_t p = r ? l : lnp_place;
        int32_t y = 8 + (int32_t)r * 24;
        cv_text(8, y, &FONT_S, r ? "+ LAYER" : "PRESET", r ? RGB(190, 120, 255) : C_AMB);
        if (p < LNP_SNDS) {
            fmt_int(num, (int32_t)p + 1);
            cv_text(84, y, &FONT_S, num, C_DIM);
            lnp_lbl_n = 12;
            lnp_place_info(p, nm, eng);
            lnp_lbl_n = 8;
            lnp_fitn(nm, 12);
            lng_nm = nm;
            cv_text(108, y, &FONT_S, nm, C_HI);
            lng_nm = 0;
        } else {
            cv_text(84, y, &FONT_S, r ? "OFF" : "--", C_DIM);
        }
    }
    if (l < LNP_SNDS && lnp_place < LNP_SNDS) {        /* (UX: what to do to hear both) */
        char h[28];
        str_cpy(h, "CHOOSE ", sizeof h);
        fmt_int(h + 7, (int32_t)lnp_place + 1);
        str_cpy(h + str_len(h), ": KEYS PLAY BOTH", sizeof h - str_len(h));
        cv_text(8, 64, &FONT_S, h, C_DIM);
    } else {
        cv_text(8, 64, &FONT_S, lnp_bw("KNOB 2: ADD A PRESET"), C_DIM);
        cv_text(8, 80, &FONT_S, "TO PLAY WITH IT", C_DIM);
    }
}
