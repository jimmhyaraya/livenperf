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


UI_SMALL static int lnp_place_ok(uint32_t n)      /* place n holds a synth sound (not the drums, not empty) */
{
    return lnp_cur != LNP_NONE && n < LNP_SNDS && lnp_snd_kind(lnp_song(lnp_cur), n) == LNP_SND_PART;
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
UI_SMALL static int lnp_trk_rings(uint32_t t)    /* player t sounds on its own: LATCH on it, a voice, its arp running */
{
    track_t *p = &trk[t % NTRK];
    return (lnp_latch && ((lnp_latch >> 8) & 3u) == t) || lnp_ringing(t) || (p->p[P_AMODE] && p->nheld);
}
UI_SMALL static int lnp_place_ringing(uint32_t place)
{
    uint32_t t = lnp_place_trk(place);
    return t != LNP_NONE && t != song.sel && lnp_trk_rings(t);
}
UI_SMALL static uint32_t lnp_place_layer(uint32_t place)
{
    uint32_t l = place < LNP_SNDS && lnp_cur != LNP_NONE ? lnp_song(lnp_cur)->layer[place] : 0u;   /* (the song's, mutual) */
    return l && lnp_place_ok(l - 1u) ? l - 1u : LNP_NONE;
}
/* the player a sound goes on, keeping "keep" (the chosen one, when a layer is put beside it): the one holding it
 * already, else a free one, else the one chosen longest ago */
UI_SMALL static uint32_t lnp_player_for(uint32_t place, uint32_t keep)
{
    uint32_t t, best = LNP_NONE;
    if ((t = lnp_place_trk(place)) != LNP_NONE)
        return t;
    if (song.sel < NPART && song.sel != keep && !lnp_trk_rings(song.sel))
        return song.sel;                                 /* (the chosen sound's player, silent: it changes sound) */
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
UI_SMALL static void lnp_play_place(uint32_t place)
{
    uint32_t t, l, tl;
    if (!lnp_place_ok(place))
        return;
    t = lnp_player_for(place, LNP_NONE);
    if (t == LNP_NONE)
        return;
    if (lnp_tsnd[t] != place) {
        lnp_player_cut(t);
        lnp_snd_on(t, place);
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
    lnp_gen++;
    ui.force = 1;
}
UI_SMALL static void lnp_sound_step(int32_t d)
{
    uint32_t i = lnp_list_pos(lnp_place), n = lnp_nsounds();
    if (!n)
        return;
    if (i == LNP_NONE)
        i = d > 0 ? 0u : n - 1u;
    else if ((d < 0 && !i) || (d > 0 && i + 1u >= n)) {
        ui_message(d < 0 ? "FIRST SOUND" : "LAST SOUND");
        return;
    } else
        i = (uint32_t)((int32_t)i + (d < 0 ? -1 : 1));
    lnp_play_place(lnp_place_of(i));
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
UI_SMALL static void lnp_drums_mute(int on)      /* rehearsal: the song's (saved with it); Show: until the next song */
{
    if (!lnp_show) {
        lnp_drmute = (uint8_t)(on != 0);                 /* (the song's drums record keeps it: lnp_capture) */
        if (!on && lnp_cur != LNP_NONE && !(lnp_scn[0].drum & 1u)) {
            lnp_scn[0].drum |= 1u;                       /* (PART 1's drums OFF: on, played on the keys, no groove) */
            lnp_set_touch();
        }
    }
    TDRUM->p[P_MUTE] = (int16_t)(on != 0);              /* (Show: the song's own back on the next one, lnp_load_now) */
    ui_message(on ? "DRUMS MUTED" : "DRUMS ON");
    lnp_gen++;
    ui.force = 1;
}
UI_SMALL static void lnp_drums_mute_toggle(void) { lnp_drums_mute(!lnp_drums_muted()); }
UI_SMALL static void lnp_tempo_step(int32_t d)
{
    song.g[G_BPM] = (int16_t)clamp(song.g[G_BPM] + d, GP[G_BPM].min, GP[G_BPM].max);
    ui.bpm_t = 40;
    ui.force = 1;
}
/* the drums' four pages: 0 GROOVE, 1 GRID, 2 KIT, 3 DRUM (its sounds' TUNE, DECAY); the keys play the drums on the
 * last three (the player chosen before, back when they are left: lnp_grid_sel) */
UI_SMALL static void lnp_drums_open(uint32_t page)
{
    if (!page) {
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
    lnp_snd_label(nm, lnp_cur, place);
    su = lnp_su(d);
    e = d->engine;
    if (su && su <= UP_SLOTS && up_used(su - 1u))
        e = up_crec(su - 1u)->engine;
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
        lnp_groove_name(gq, b);
    else
        str_cpy(b, lnp_scene < LNP_SCN && (lnp_scn[lnp_scene].drum & 1u) ? "KEYS" : "OFF", 8);
}
