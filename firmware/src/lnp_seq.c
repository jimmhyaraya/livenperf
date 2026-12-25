/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF in the sequencer: the hooks seq.c calls (one line each there), its state in lnp_seq.h. Included at the end
 * of seq.c, so it sees all of seq.c. Moved here from seq.c 2026-12-05, no change (UPSTREAM.txt). */

/* the layers whose hold is off (lnp_ly_off): their buttons left out of layer_buttons */
static uint32_t lnp_ly_mask(void)
{
    uint32_t l, m = 0;
    for (l = LY_FX; l < LY_COUNT; l++)
        if ((lnp_ly_off >> l) & 1u)
            m |= ly_bit[l];
    return m;
}

/* ---------------------------------------------------------- PAT (6.3) --- */
static inline uint32_t pat_dur(uint32_t b) { return b < 0x80u ? 1u : (b & 63u) ? (b & 63u) : 1u; }
static uint32_t arp_psteps(uint32_t ti)              /* the steps PAT ti lasts */
{
    uint32_t i, s = 0;
    for (i = 0; i < arp_plen[ti] && i < ARP_PATN; i++)
        s += pat_dur(arp_pat[ti][i]);
    return s;
}
/* recording (REC on): OCT- a rest, OCT+ a tie, one step more; the same as the last event: that run one step longer */
static int arp_pat_ev(uint32_t kind)
{
    uint32_t ti = (arp_prec - 1u) % NPART, n = arp_plen[ti];
    if (!arp_prec || arp_psteps(ti) >= ARP_PSTEPS)
        return 0;
    if (n && n <= ARP_PATN && (arp_pat[ti][n - 1u] & 0xC0u) == kind && (arp_pat[ti][n - 1u] & 63u) < 63u)
        arp_pat[ti][n - 1u]++;
    else if (n < ARP_PATN)
        arp_pat[ti][arp_plen[ti]++] = (uint8_t)(kind | 1u);
    else
        return 0;
    arp_pgen++;
    return 1;
}

/* arp_list, PAT (a track with PAT notes): its notes as recorded (none yet: the keys, as UP) */
static uint32_t lnp_on_arp_list(const track_t *t, uint32_t *list, uint32_t *cnt)
{
    uint32_t n, len = 0, i, o, ti = trk_index(t);
    for (i = 0; i < arp_plen[ti] && i < ARP_PATN; i++)
        if (arp_pat[ti][i] < 0x80u)
            list[len++] = arp_pat[ti][i];
    if (!len)
        list[len++] = 60u;
    *cnt = n = len;
    for (o = 1; o < (uint32_t)t->p[P_AOCT]; o++)   /* (OCT: the notes again, an octave up each time) */
        for (i = 0; i < n && len < 64u; i++)
            list[len++] = (uint32_t)clamp((int32_t)list[i] + 12 * (int32_t)o, 0, 127);
    return len;
}

/* PAT, one step of the grid: a note starts (held through the ties after it), a tie goes on, a rest ends it. OCT: each
 * pass of the pattern an octave up, as many as OCT */
static const uint8_t *lnp_pat_ev(uint32_t slot, uint32_t *len, uint32_t *nx)   /* (2.0) bank slot's events, 0: none */
{
    const uint8_t *r = lnp_pbank_raw;
    if (!r || slot >= LNP_PCH)
        return 0;
    r += slot * 80u;                                /* (lnp_patrec_t: lnp_song.c checks the layout) */
    if (r[0] != 0x50u || !r[1] || r[1] > ARP_PATN)
        return 0;
    *len = r[1], *nx = r[10];
    return r + 16;
}
static uint32_t lnp_pch_tot(uint32_t ti)               /* the steps PAT ti lasts with its chain (the bank's NEXT) */
{
    uint32_t s = arp_pref[ti], h = arp_psteps(ti), len, nx, j, k, st, n = 0, seen;
    const uint8_t *ev;
    if (lnp_pchn[ti].ok && lnp_pchn[ti].gen == lnp_pbgen && lnp_pchn[ti].pg == arp_pgen && lnp_pchn[ti].pref == s &&
        lnp_pchn[ti].head == h)                     /* (the head's steps counted each time, as before: edits) */
        return lnp_pchn[ti].tot;
    lnp_pchn[ti].head = lnp_pchn[ti].tot = (uint16_t)h;
    if (s && s <= LNP_PCH && lnp_pat_ev(s - 1u, &len, &nx))
        for (seen = 1u << (s - 1u); nx && nx <= LNP_PCH && !(seen >> (nx - 1u) & 1u) && n < LNP_PCH &&
                                    (ev = lnp_pat_ev(nx - 1u, &len, &j)); nx = j) {
            seen |= 1u << (nx - 1u);
            for (k = 0, st = 0; k < len; k++)
                st += pat_dur(ev[k]);
            lnp_pchn[ti].slot[n] = (uint8_t)(nx - 1u), lnp_pchn[ti].st[n++] = (uint8_t)st;
            lnp_pchn[ti].tot = (uint16_t)(lnp_pchn[ti].tot + st);
        }
    lnp_pchn[ti].n = (uint8_t)n, lnp_pchn[ti].pref = (uint8_t)s, lnp_pchn[ti].pg = arp_pgen, lnp_pchn[ti].gen = lnp_pbgen;
    lnp_pchn[ti].ok = 1;
    return lnp_pchn[ti].tot;
}
static void arp_pat_step(track_t *t, uint32_t ti, uint32_t slen)
{
    uint32_t tot = lnp_pch_tot(ti), n = arp_plen[ti] < ARP_PATN ? arp_plen[ti] : ARP_PATN, i, at = 0, s, e, l, k;
    const uint8_t *ev = arp_pat[ti];
    if (!tot)
        return;
    t->arp_idx++;
    s = t->arp_idx % tot;
    if (s >= lnp_pchn[ti].head) {                    /* (2.0) a pattern of the chain */
        s -= lnp_pchn[ti].head;
        for (k = 0; k < lnp_pchn[ti].n && s >= lnp_pchn[ti].st[k]; k++)
            s -= lnp_pchn[ti].st[k];
        ev = k < lnp_pchn[ti].n ? lnp_pat_ev(lnp_pchn[ti].slot[k], &n, &l) : 0;
        if (!ev)
            n = 0;
    }
    for (i = 0; i < n && s >= at + pat_dur(ev[i]); i++)
        at += pat_dur(ev[i]);
    e = i < n ? ev[i] : 0xC1u;
    if ((e & 0xC0u) == 0x80u)
        return;                                     /* a tie: the note goes on */
    arp_end(t);
    if (e >= 0x80u || (uint32_t)(rng() & 127u) > (uint32_t)t->p[P_APROB])
        return;                                     /* a rest (or PROB) */
    for (l = 1, i++; i < n && (ev[i] & 0xC0u) == 0x80u; i++)
        l += pat_dur(ev[i]);                        /* the ties after it: held over them (to its pattern's end) */
    t->arp_note = (uint8_t)clamp((int32_t)e + 12 * (int32_t)((t->arp_idx / tot) % (uint32_t)(t->p[P_AOCT] > 0 ? t->p[P_AOCT] : 1)),
                                 0, 127);
    arp_play(t, t->arp_note);
    t->arp_off = slen * (l - 1u) + slen * (uint32_t)t->p[P_AGATE] / 128u;
}

/* arp_tick, on its grid: PAT plays its notes, ties and rests (1: done, the arp's own step not taken); (1.2) ENTRY ON
 * THE 1: nothing before its start (lnp_on_arp_new) */
static uint32_t lnp_six(void);
static int lnp_on_arp_tick(track_t *t, uint32_t slen)
{
    uint32_t ti = trk_index(t);
    if (ti < 3u && lnp_arp_at[ti]) {
        if (song.playing && lnp_six() < lnp_arp_at[ti])
            return 1;
        lnp_arp_at[ti] = 0;
    }
    if (t->p[P_AMODE] == AM_PAT && trk_index(t) < NPART && arp_plen[trk_index(t)]) {
        arp_pat_step(t, trk_index(t), slen);
        return 1;
    }
    return 0;
}

/* ------------------------------------------------ the transport's sixteenths (v0.3) --- */
static uint32_t lnp_six(void) { return clk_beat * 4u + clk_pos / (BEAT_U / 4u); }
static void lnp_on_arp_new(const track_t *t)            /* (1.2) a chord's first note, playing: where its arp starts */
{
    uint32_t ti = trk_index(t), s = lnp_six(), p = 2u * (lnp_bar_e ? lnp_bar_e : 8u);
    if (ti >= 3u)
        return;
    lnp_arp_at[ti] = song.playing && ((lnp_arp_bar >> ti) & 1u) && s % p >= LNP_ARP_GRACE ? (s / p + 1u) * p : 0u;
}
static uint32_t lnp_dmask(void)                    /* the drum lanes the steps may play now */
{
    uint32_t s = lnp_six();
    if (lnp_drop)
        return 0u;
    return lnp_fill_s != LNP_S_NONE && s + 4u >= lnp_fill_e && s < lnp_fill_e ? 0x0803u : 0xFFFFu;   /* (the fill's beat:
                                                         * the kicks and the crash only) */
}
/* TAP moved the clock by d units: a move under half a step leaves every track and arp as it is (its next step on its
 * grid, a little early or late: no flam, no gap); a longer one, either way, takes each one onto the clock: the step the
 * clock is in plays now if it is in its first quarter (a tap on the beat: its step), else the next one on its grid
 * (QA C21-1, 1.0.1: not a wait of up to 2 steps after a step back, nor a step replayed 30 ms after it played) */
static void lnp_resync_trk(int32_t d)
{
    uint32_t i, into, slen, abs, ad = (uint32_t)(d < 0 ? -d : d);
    for (i = 0; i < NTRK; i++)
        if (trk[i].seq_abs != SEQ_NONE) {
            abs = trk_grid(&trk[i], &into, &slen);
            if (ad * 2u >= slen)
                trk[i].seq_abs = into * 4u < slen ? abs - 1u : abs;
        }
    for (i = 0; i < NPART; i++) {
        track_t *t = &trk[i];
        uint32_t div = (uint32_t)t->p[P_ARATE] % NDIV_SHORT;
        if (!t->p[P_AMODE] || !t->nheld || t->arp_new)
            continue;
        abs = grid_at(div, swings(div) ? swing_units(t->p[P_ASWING], div_units(div)) : 0u, &into, &slen);
        if (ad * 2u >= slen && div == t->arp_den)
            t->arp_abs = into * 4u < slen ? abs - 1u : abs;
    }
}
/* (1.0.1, Jim 2026-12-10) the background clock. Where the clock is in its bar (the bar from beat 0: QUANT's, lnp_six;
 * the song's bar is lnp_bar_e eighths, two of them whole beats) */
static uint32_t lnp_inbar(void)
{
    uint32_t e = lnp_bar_e ? lnp_bar_e : 8u;
    return ((clk_beat % e) * BEAT_U + clk_pos) % (e * (BEAT_U / 2u));
}
static void lnp_clk_add(int32_t d)                      /* the clock moved by d units (not back past its start) */
{
    int32_t p = (int32_t)clk_pos + d;
    while (p < 0) {
        if (!clk_beat) {
            p = 0;
            break;
        }
        clk_beat--;
        p += (int32_t)BEAT_U;
    }
    while (p >= (int32_t)BEAT_U) {
        p -= (int32_t)BEAT_U;
        clk_beat++;
    }
    clk_pos = (uint32_t)p;
}
/* TAP's ask (lnp_ui.c lnp_tap), on the audio side: 1 the pulse onto the nearest tap of the bar (a tap or two: the 1 and
 * the bars' count stay); 2 the bar onto its phase from the line (a burst of 3 or more: its first tap the 1); 3 that,
 * the clock started when off. The clock moves by the nearest way there (half a bar at most) */
static void lnp_tap_apply(void)
{
    uint32_t q = lnp_tpq, u = lnp_tpu, bar = (lnp_bar_e ? lnp_bar_e : 8u) * (BEAT_U / 2u), m, r;
    int32_t d;
    lnp_tpq = 0;
    if (mclk_on() || !u)
        return;
    if (!song.playing && !lnp_bg) {
        if (q != 3u)
            return;
        clk_beat = lnp_bar_e, clk_pos = 0;              /* (two bars in: room to move back) */
        lnp_bg = 1;
    }
    m = lnp_inbar();
    if (q == 1u) {
        r = m % u;
        d = r >= u / 2u ? (int32_t)(u - r) : -(int32_t)r;
    } else {
        d = (int32_t)(lnp_tph % bar) - (int32_t)m;
        if (d > (int32_t)(bar / 2u))
            d -= (int32_t)bar;
        else if (d <= -(int32_t)(bar / 2u))
            d += (int32_t)bar;
    }
    lnp_clk_add(d);
    lnp_resync_trk(d);
    if (d)
        lnp_pled_hold = 2;                              /* (1.2.3: no stray flash where the clock moved) */
}
/* (1.2.3, Jim on the Elite: the light each UI frame wavered by a frame, +-25 ms; Jim's card "B": three levels, every
 * beat a flash as long, dark between; playing the beats mid, the 1 full; stopped, the background clock, the beats
 * low, the 1 mid; no clock: the UI's) PLAY's
 * light, each audio block, where the beat is heard (the output's latency, as SLOOP's play_led): a beat a quarter of
 * it (the tap's figure); after a TAP's move, no beat till a beat starts */
static void lnp_pled_blk(void)
{
    static uint32_t ph0;
    uint32_t uu = (uint32_t)lnp_tapu * (BEAT_U / 4u), bar = (lnp_bar_e ? lnp_bar_e : 8u) * (BEAT_U / 2u), m, ph, st, b;
    uint8_t *p = lnp_pled_p, *dp = lnp_pled_dp, *bp = lnp_pled_bp;
    if (!((lnp_bg && !song.playing) || (song.playing && !SONG_REC && !FT_ON && !ci_on)) || !uu) {
        lnp_pled = 0;
        return;
    }
    m = (lnp_inbar() + bar - HALF_FRAMES * 3u / 2u * (uint32_t)song.g[G_BPM] % bar) % bar;
    ph = m % uu;
    if (lnp_pled_hold == 2u)
        lnp_pled_hold = 1;
    else if (lnp_pled_hold && ph < uu / 4u && ph0 >= uu / 4u)
        lnp_pled_hold = 0;                              /* (a beat starts) */
    ph0 = ph;
    if (lnp_pled_hold || ph >= uu / 4u)
        st = 1u;
    else if (song.playing)
        st = m < uu ? 4u : 3u;
    else
        st = m < uu ? 3u : 2u;
    lnp_pled = (uint8_t)st;
    if (!p)
        return;
    if (!dp) {                                          /* (the SMK: a value a light) */
        *p = (uint8_t)(st == 4u ? 1u : st == 3u ? 3u : st == 2u ? 2u : 0u);
        return;
    }
    b = lnp_pled_bit;                                   /* (the FM-1: a bit in each layer, lit / glow / backlight) */
    *p = (uint8_t)(st == 4u ? *p | b : *p & ~b);
    *dp = (uint8_t)(st == 3u ? *dp | b : *dp & ~b);
    if (bp)
        *bp = (uint8_t)(st == 2u ? *bp | b : *bp & ~b);
}
/* events_block, first: the clock goes on after STOP (lnp_bg); stopped with it running, PLAY waits for the next 1
 * (WAIT 1, then the transport starts on it), PLAY again or a STOP turns the clock off; a song loaded, or an external
 * clock: off (a PLAY waiting for the 1 then plays at once) */
static void lnp_bg_block(uint32_t n)
{
    uint32_t m;
    if (transport_req == 2u) {
        if (song.playing)
            lnp_bg = (uint8_t)!mclk_on();
        else if (lnp_bg)
            lnp_bg = lnp_w1 = 0, lnp_bgev = 2;          /* (the STOP itself goes on: as ever, stopped) */
    } else if (transport_req == 1u && lnp_bg && !song.playing && !ci_on && !FT_ON) {
        transport_req = 0;
        if (lnp_w1)
            lnp_bg = lnp_w1 = 0, lnp_bgev = 2;
        else
            lnp_w1 = 1, lnp_bgev = 1;
    }
    if ((lnp_bgx || mclk_on()) && lnp_w1 && !song.playing && !transport_req)
        transport_req = 1;                              /* (WAIT 1, another song or a clock in: no 1 to wait for, PLAY now) */
    if (lnp_bgx || mclk_on() || song.playing)
        lnp_w1 = 0;
    if (lnp_bgx || mclk_on()) {
        lnp_bgx = 0;
        if (!song.playing)
            lnp_bg = 0;
    }
    if (lnp_w1 && (m = lnp_inbar()) < n * (uint32_t)song.g[G_BPM]) {
        lnp_w1 = 0;
        seq_reset_tracks(m);                            /* (the 1 just passed: the clock from it, as a PLAY's) */
    }
    lnp_pled_blk();
}

/* ---------------------------------------------------------- the keys --- */
/* input_on, after arm_start (1: the note is done, input_on returns):
 *  - 6.3: recording the PAT notes: added, played straight
 *  - 6.2, HOLD TGL (kh_on, HOLD 2): a key latches its note, the same key again lets it go; the other notes held stay
 *    (latched: 0, and input_on's KBD HOLD is skipped, as it is for HOLD 2) */
static int lnp_on_input(track_t *t, uint32_t note, uint32_t vel)
{
    if (arp_prec && t == &trk[(arp_prec - 1u) % NPART]) {
        uint32_t ti = (arp_prec - 1u) % NPART;
        if (arp_plen[ti] < ARP_PATN && arp_psteps(ti) < ARP_PSTEPS) {
            arp_pat[ti][arp_plen[ti]] = (uint8_t)note;
            arp_plen[ti]++;
            arp_pgen++;
        }
        trk_note_on(t, note, vel);
        return 1;
    }
    if (t->p[P_AMODE] && LNP_AHOLD(t) == 2 && !is_drum(t)) {   /* (1.0, Jim's Pro 2026-12-09: HOLD TGL with the ARP
                                                         * on: a key adds its note to the arpeggio, the same key again
                                                         * takes it out; the others stay. Before, as HOLD ON) */
        uint32_t i, k = 0, ti = trk_index(t), ph = t->arp_phys;
        for (i = 0; i < t->nheld; i++)
            if (t->held[i] != note) {
                held_key[ti][k] = held_key[ti][i];
                held_dt[ti][k] = held_dt[ti][i];
                t->held[k++] = t->held[i];
            }
        if (k < t->nheld) {
            t->nheld = (uint8_t)k;                       /* (held: out) */
        } else {
            t->arp_phys = 1;                             /* (arp_add: not a new chord over the held one) */
            arp_add(t, note);
        }
        t->arp_phys = (uint8_t)(ph + 1u);                /* (the key's up counts it down: arp_remove) */
        return 1;
    }
    if (kh_on(t) && LNP_AHOLD(t) == 2) {
        uint32_t ti = trk_index(t) % NTRK, *m = &kh_set[ti][(note >> 5) & 3u], bit = 1u << (note & 31u);
        if (*m & bit) {
            *m &= ~bit;
            input_off_now(t, note);
            return 1;
        }
        *m |= bit;
    }
    return 0;
}

/* key_down, a note key (in_key still set): 6.4 LINK, the scene's other linked tracks, each its own note for the key
 * (its scale, TRN); an arp running there goes on */
static void lnp_on_key_down(uint32_t k, uint32_t sel)
{
    uint32_t i;
    LNP_T_KEY(k);                                       /* (the hardware tests' build: the key's latency marks) */
    kb_lnk[k] = 0;
    if (sel < NPART && ((lnp_link >> sel) & 1u))
        for (i = 0; i < NPART; i++) {
            uint32_t n2;
            if (i == sel || !((lnp_link >> i) & 1u) || (n2 = kb_map(&trk[i], k)) == KB_SILENT)
                continue;
            kb_lnk[k] |= (uint8_t)(1u << i);
            kb_lnt[k][i] = (uint8_t)n2;
            input_on(&trk[i], n2, 100);
            if (LNP_SEQ_UI || !lnp_pch)                  /* (2.0, QA MIDI 6: the keys on PLAY's channel, the */
                midi_out_note(trk_midi_ch(i), n2, 100u);   /* chosen sound's note only; its LAYER's, not twice) */
        }
}

/* key_up, a note key: 6.4 LINK, the linked tracks' notes too */
static void lnp_on_key_up(uint32_t k)
{
    uint32_t i;
    for (i = 0; i < NPART; i++)
        if ((kb_lnk[k] >> i) & 1u) {
            uint32_t n2 = kb_lnt[k][i];
            input_off(&trk[i], n2);
            if (!LNP_SEQ_UI && lnp_pch) {
                ;                                        /* (2.0: its note never went out, above) */
            } else if (kh_on(&trk[i]) && kh_has(&trk[i], n2)) {
                kh_mo[i][(n2 >> 5) & 3u] |= 1u << (n2 & 31u);
                kh_mc[i] = (uint8_t)trk_midi_ch(i);
            } else {
                midi_out_note(trk_midi_ch(i), n2, 0);
            }
        }
    kb_lnk[k] = 0;
}

/* ---------------------------------------------------------- the clock --- */
/* seq_tick, a melodic track: no melodic steps (SLOOP's sequencer is out) */
static void lnp_on_mel_tick(track_t *t)
{
    lock_step(t, NSTEP);
    t->rskip_n = 0;
}

/* v0.3: the fill's hits, END, DROP's return, each on its sixteenth (one skipped by a TAP: not played) */
static void lnp_grid_block(void)
{
    uint32_t s = lnp_six();
    while (lnp_fill_s < lnp_fill_e && lnp_fill_s <= s) {
        static const uint8_t FL[4] = {2, 2, 10, 9}, FV[4] = {76, 96, 104, 124};   /* snare, snare, high tom, low tom */
        uint32_t k = (lnp_fill_s + 4u - lnp_fill_e) & 3u;
        if (lnp_fill_s == s && !TDRUM->p[P_MUTE] && !lnp_drop)
            trk_note_on(TDRUM, LANE_NOTE[FL[k]], FV[k]);
        lnp_fill_s++;
    }
    if (lnp_fill_s >= lnp_fill_e)
        lnp_fill_s = LNP_S_NONE;
    if (s >= lnp_drop_s)
        lnp_drop = 0, lnp_drop_s = LNP_S_NONE;
    if (s >= lnp_end_s) {
        lnp_end_s = LNP_S_NONE;
        if (!TDRUM->p[P_MUTE])
            trk_note_on(TDRUM, LANE_NOTE[11], 120), trk_note_on(TDRUM, LANE_NOTE[0], 120);   /* the crash, the kick */
        seq_stop();
    }
}

/* events_block, a count-in running: COUNT IN (v0.3), one bar of the song in eighths, a click every lnp_ci_c of them
 * (2: the beats of 4/4, 3: of 6/8); then the transport starts (STOP or a start some other way ends it) */
static void lnp_count_in(uint32_t n)
{
    uint32_t b;
    if (song.playing) {
        ci_on = 0;
        return;
    }
    ci_u += n * (uint32_t)song.g[G_BPM];
    b = ci_u / (BEAT_U / 2u);
    if (b >= lnp_ci_e) {
        ci_on = 0;
        seq_start();
    } else if (b != ci_beat) {
        ci_beat = (uint8_t)b;
        if (!(b % (lnp_ci_c ? lnp_ci_c : 2u)))
            click_on(0);
    }
}

/* ------------------------------------------------------- MIDI in (events_block) --- */
/* (2.0, QA Web M2) the standard map set slot of track t: CC 7 or CC 10, momentary (lnp_seq.h lnp_ccm_on) */
static void lnp_on_cc_mix(const track_t *t, const int16_t *slot)
{
    uint32_t ti = trk_index(t) % NTRK, b;
    if (slot == &t->p[P_LEVEL] || (ti == TRK_DRUM && slot == &song.g[G_DRLVL]))
        b = 0;
    else if (slot == &t->p[P_PAN])
        b = 1;
    else
        return;
    lnp_ccm_v[ti][b] = *slot;
    lnp_ccm_new |= (uint8_t)(1u << ti);
    lnp_ccm_on |= (uint8_t)(1u << (2u * ti + b));
}
/* a message on the Show channel, for the UI (1: taken, it goes nowhere else) */
static int lnp_on_show_msg(uint32_t st, uint32_t ch, uint32_t d1, uint32_t d2)
{
    uint32_t code, v;
    if (LNP_CTL_ON()) {                                  /* (2.0) the SMK-37 as a controller: nothing played, nothing done; */
        LNP_CTL_MIDI(st, ch, d1, d2);                    /* (2.4) a knob's CC back on channel 16: its value there (ABS) */
        return 1;
    }
    if (lnp_ctlh_msg(st, ch, d1, d2))                    /* (2.0) an SMK-37 controller's channel 16 (lnp_ctlh.c) */
        return 1;
    if (!lnp_mch || ch != lnp_mch - 1u || lnp_rlrn == 1u)   /* (the remote's LEARN waiting: it, first; QA C10-2) */
        return 0;
    code = st == 0xB0u ? d1 : st == 0x90u || st == 0x80u ? 128u + d1 : 0x200u;
    v = st == 0xB0u ? d2 : st == 0x90u && d2 ? 127u : 0u;
    if ((st == 0xC0u && !lnp_mpc_off) ||
        (code < 256u && (lnp_plearn || ((lnp_pmap[code >> 5] >> (code & 31u)) & 1u)))) {
        if (st != 0xC0u && !lnp_plearn) {               /* (the burst filter's times; TAP: the beat is now, any */
            if (lnp_mq_w == lnp_mq_r || fm1_ms - lnp_mlast >= LNP_BURST)  /* value above 0 a press, applied */
                lnp_mfirst = fm1_ms;                                        /* once let through) */
            lnp_mlast = fm1_ms;
            if (code == lnp_ptap && v)
                lnp_tq_ms = fm1_ms;
        }
        if ((uint8_t)(lnp_mq_w - lnp_mq_r) < LNP_MQ) {
            lnp_mq[lnp_mq_w % LNP_MQ] = (st == 0xC0u ? 0x8000u | d1 : code << 7 | v) | (uint32_t)lnp_msrc << 16;
            lnp_mq_w++;
        }
        LNP_T_MARK(1u, st == 0xC0u ? 0x100u | d1 : code);   /* (TEST's marks: CC n, NOTE 128 + n, PC 256 + n) */
        return 1;
    }
    if (st == 0xB0u && !lnp_rshare && !LNP_STDCC(d1) && !((lnp_rmap[d1 >> 5] >> (d1 & 31u)) & 1u)) {
        if (code != lnp_mun_c && fm1_ms - lnp_mun_t < LNP_BURST)   /* a CC the maps do not use: a burst when another */
            lnp_munm = lnp_mlast = fm1_ms;                /* number comes within LNP_BURST (an expression pedal repeats */
        lnp_mun_c = (uint16_t)code, lnp_mun_t = fm1_ms;   /* its one: not one, Auditor B3). Notes, the music's CCs and */
    }                                                     /* the remote's never; none when the Show channel is a */
    return 0;                                             /* keyboard's or CONTROL's too (Jim 2026-12-05) */
}

/* the MIDI remote (lnp_seq.h), after the Show channel: 1 the message was the remote's (or LEARN's) */
/* panel.c panel_enc, a knob read: the remote's steps for it, taken */
static int32_t lnp_on_enc(uint32_t role)
{
    int32_t s;
    if (role < 8u)
        lnp_enc_raw &= (uint8_t)~(1u << role);
    if (role >= 7u || !lnp_rsteps[role])
        return 0;
    fm1_irq_off();
    s = lnp_rsteps[role];
    lnp_rsteps[role] = 0;
    if ((lnp_rraw >> role) & 1u)
        lnp_enc_raw |= (uint8_t)(1u << role);            /* (a MIDI knob's: one value a step, QA MIDI M3) */
    fm1_irq_on();
    return s;
}
/* a remote's button i (the FM-1's, B_* order) at v: held while 64 and up; (2.0) the SMK-37 controller's too (lnp_ctlh.c) */
static void lnp_rmt_btn(uint32_t i, uint32_t v)
{
    if (v >= 64u && !((remote_lbl >> i) & 1u)) {
        lnp_rbt[i] = fm1_ms | 1u;
        lnp_rtrs = (uint16_t)(lnp_msrc ? lnp_rtrs | 1u << i : lnp_rtrs & ~(1u << i));   /* (its origin: P2) */
        if (i == 6u)
            lnp_rhup = 0;                                 /* (HOME, panel.c B_HOME: its hold timed here, lnp_home_poll) */
    } else if (v < 64u) {
        lnp_rtrs &= (uint16_t)~(1u << i);
        if (i == 6u && ((remote_lbl >> i) & 1u))
            lnp_rhup = fm1_ms | 1u;
    }
    remote_cc(i, v);
}
/* a remote's knob, role r (panel.c EN_*): n steps more for lnp_on_enc */
static void lnp_rmt_steps(uint32_t r, int32_t n)
{
    n += lnp_rsteps[r];                                   /* (a page that never reads that knob: held at +-512) */
    lnp_rsteps[r] = (int16_t)(n > 512 ? 512 : n < -512 ? -512 : n);
}
/* (2.0) an SMK-37 controller's channel 16 (lnp_ctlh.c, its header), the audio side (events_block, lnp_on_show_msg's
 * first): 1 the controller's */
/* (2.5, as the SMK's own, smk_input.h smk__pad_fn) one press of a function pad = one hit: a second one of the same pad
 * within LNP_PAD_LOCK of the last, or LNP_PAD_GAP of its release, is a bounce of the board's or the controller's: 1.
 * 2.5.1 (QA S25-07): the GRID's steps too, on every board */
#define LNP_PAD_LOCK 91u
#define LNP_PAD_GAP 30u
typedef struct { uint32_t on, off; uint8_t hv; } lnp_bnc_t;   /* hv: the last hit's velocity: a bounce as it is let go is much
                                                              * softer; notes end to end (a DAW's, QA S25-04) are not */
static int lnp_bounce(lnp_bnc_t *b, uint32_t v)
{
    if (b->on && fm1_ms - (b->on & ~1u) < LNP_PAD_LOCK)
        return 1;
    if (b->off && v * 2u < b->hv && fm1_ms - (b->off & ~1u) < LNP_PAD_GAP) {
        b->hv = (uint8_t)(b->hv * 3u / 4u);              /* (soft notes after a loud one: soon heard) */
        return 1;
    }
    b->on = fm1_ms | 1u, b->hv = (uint8_t)(v > 127u ? 127u : v);
    return 0;
}
static void lnp_ctlh_pad(uint32_t n, uint32_t v)
{
    static lnp_bnc_t bn[16];
    static uint8_t dn[16];                               /* (2.5) the key each pad pressed: let go the same, */
                                                         /* whatever the page is by then */
    uint32_t k = v ? LNP_CH_WHITE[(kb_grid ? n ^ 8u : n) & 15u] : dn[n & 15u];   /* (2.5, Port: the GRID's steps in */
                                                         /* reading order, the top row 1-8, as an SMK's own pads) */
    lnp_ctlh_pd = (uint16_t)(v ? lnp_ctlh_pd | 1u << (n & 15u) : lnp_ctlh_pd & ~(1u << (n & 15u)));
#if LNP_PADS
    if (lnp_pad_in(n, v))
        return;
#endif
    if (!v)
        bn[n & 15u].off = fm1_ms | 1u;
    else if (kb_grid && lnp_bounce(&bn[n & 15u], v))
        return;                                          /* (its release: its key is up already) */
    if (v) {
#if BOARD_SMK37
        fm1_in.key_vel[SMK_KEY_F3 + k] = (uint8_t)v;     /* (seq.c key_vel: its velocity) */
#endif
        dn[n & 15u] = (uint8_t)k;
        lnp_ctlh_kb |= 1u << k, lnp_ctlh_hit |= 1u << k;
    } else {
        lnp_ctlh_kb &= ~(1u << k);
    }
}
/* a controller's fader n (0..7) at v: lnp_ctlh.c, the main loop, where the board has the faders' table; elsewhere (the
 * FM-1) the table as it comes: PRESET LEVEL, DRUMS LEVEL, REV, DLY (the standard CCs 7, 91, 94), FILTER, SPACE, DUST
 * (the remote's), PUNCH how much */
static void lnp_ctlh_fader(uint32_t n, uint32_t v)
{
#if LNP_FADERS
    lnp_ctlh_fad[n] = (uint8_t)(0x80u | v);
#else
    static const uint8_t C[4] = {7, 7, 91, 94};
    if (n < 4u)
        midi_cc(n == 1u ? TDRUM : TSEL, C[n], v);
    else if (n < 7u)
        lnp_rdv[n - 4u] = (uint8_t)(0x80u | v);
    else
        lnp_pwet = lnp_pdepth = (uint8_t)v;              /* (what punch.c mixes; no PUNCH pad here) */
#endif
}
/* any controller's 16 pads and 8 faders (Jim 25-12: "ready for any control surface"), no HELLO, nothing to set here: on
 * channel 16, as an SMK-37 in CONTROL sends them: notes 36..51 (pad 0 bottom left), their pressure An, CC 41..48. The
 * keys, on PLAY's channel, keep every note. Not where channel 16 is somebody's already: PLAY, CONTROL, PEDAL, a track's
 * (GLO > MIDI), LEARN waiting, a CC learned */
static int lnp_ctlh_any(uint32_t st, uint32_t d1, uint32_t d2)
{
    uint32_t i;
    if (lnp_pch == LNP_CH_CH + 1u || lnp_cch == LNP_CH_CH + 1u || lnp_mch == LNP_CH_CH + 1u || lnp_rlrn == 1u || LNP_SEQ_UI ||
        LNP_DR_IN(0x90u, LNP_CH_CH) || (!song.g[G_ROUTE] && midi_track(LNP_CH_CH))) {
        if (d1 < 36u || d1 >= 52u || (st != 0x80u && (st != 0x90u || d2)) || !((lnp_ctlh_pd >> (d1 - 36u)) & 1u))
            return 0;
        lnp_ctlh_pad(d1 - 36u, 0);                       /* (QA PT-2: pressed before the channel was given: let go) */
        return 1;
    }
    if (st == 0xB0u) {
        if (d1 == 120u || d1 == 123u) {                  /* (a panic: its pads let go) */
            for (i = 0; i < 16u; i++)
                if ((lnp_ctlh_pd >> i) & 1u)
                    lnp_ctlh_pad(i, 0);
        } else if (d1 >= 41u && d1 < 49u && (song.g[G_ROUTE] || !midi_learned(d1, d2))) {
            lnp_ctlh_fader(d1 - 41u, d2);
        } else {
            return 0;
        }
        return 1;
    }
    if (d1 < 36u || d1 >= 52u || (st != 0x90u && st != 0x80u && st != 0xA0u))
        return 0;
    if (st != 0xA0u)
        lnp_ctlh_pad(d1 - 36u, st == 0x90u ? d2 : 0u);
#if LNP_PADS
    else
        lnp_pad_press(d1 - 36u, d2);
#endif
    return 1;
}
static int lnp_ctlh_msg(uint32_t st, uint32_t ch, uint32_t d1, uint32_t d2)
{
    if (ch == LNP_CH_CH && !lnp_ctlh_on)
        return lnp_ctlh_any(st, d1, d2);
    if (ch != LNP_CH_CH || !lnp_ctlh_on || (lnp_msrc != 0u) != (lnp_ctlh_on == 2u))   /* (lnp_ctlh_input: hosted now, */
                                                                                     /* by the input it came by) */
        return 0;
    if (st == 0x90u || st == 0x80u) {
        if (d1 >= 36u && d1 < 52u)
            lnp_ctlh_pad(d1 - 36u, st == 0x90u ? d2 : 0u);
    } else if (st == 0xA0u) {
#if LNP_PADS
        if (d1 >= 36u && d1 < 52u)
            lnp_pad_press(d1 - 36u, d2);
#endif
    } else if (st == 0xB0u) {
        static const uint8_t KR[3] = {0, 2, 1};          /* CC 86 PAGES, 87 LEVELS, 88 ALGORITHM: panel.c EN_SELECT, */
        if (d1 >= 102u && d1 < 116u) {                   /* EN_PRESET, EN_ALGO */
            lnp_ctlh_bt = (uint16_t)(d2 >= 64u ? lnp_ctlh_bt | 1u << (d1 - 102u) : lnp_ctlh_bt & ~(1u << (d1 - 102u)));
            lnp_rmt_btn(d1 - 102u, d2);
        } else if ((d1 >= 116u && d1 < 120u) || (d1 >= 86u && d1 <= 88u)) {
            uint32_t r = d1 >= 116u ? 3u + d1 - 116u : KR[d1 - 86u];   /* (KNOB 1-4: EN_K1..) */
            lnp_rraw &= (uint8_t)~(1u << r);              /* (an SMK's encoder: accel() as its own) */
            lnp_rmt_steps(r, LNP_CH_REL(d2));
            lnp_ctlh_touch = ((fm1_ms | 1u) & 0xFFFFFFu) | r << 24;
        } else if (d1 == 89u) {
            lnp_ctlh_mst = (int16_t)clamp(lnp_ctlh_mst + LNP_CH_REL(d2), -512, 512);
        } else if (d1 >= 90u && d1 <= 92u) {
            if (d2 >= 64u)
                lnp_ctlh_ev |= (uint8_t)(1u << (d1 - 90u));
        } else if (d1 >= 41u && d1 < 49u) {
            lnp_ctlh_fader(d1 - 41u, d2);
#if LNP_FADERS
        } else if (d1 >= 49u && d1 < 57u) {              /* (2.5, Port) the same slots, relative: an endless knob */
            lnp_ctlh_frl[d1 - 49u] = (int16_t)clamp(lnp_ctlh_frl[d1 - 49u] + LNP_CH_REL(d2), -512, 512);
#endif
        } else if (d1 == 23u) {
            lnp_ctlh_ev |= (uint8_t)(d2 >= 64u ? 8u : 16u);
        }
    }
    return 1;                                            /* (the rest of channel 16: nobody's) */
}

#if LNP_TEST
static int lnp_rmt_msg1(uint32_t st, uint32_t ch, uint32_t d1, uint32_t d2);
static int lnp_on_rmt_msg(uint32_t st, uint32_t ch, uint32_t d1, uint32_t d2)
{
    int r = lnp_rmt_msg1(st, ch, d1, d2);
    if (r && st != 0xC0u)
        LNP_T_MARK(1u, st == 0xB0u ? d1 : 128u + d1);                              /* (TEST's marks: the remote's message taken) */
    return r;
}
#define lnp_on_rmt_msg lnp_rmt_msg1
#endif
static int lnp_rmt_msg0(uint32_t st, uint32_t ch, uint32_t d1, uint32_t d2)
{
    uint32_t code, v, i, r;
    if (st == 0xC0u)                                      /* (a Program Change not the PEDAL channel's: nothing, as */
        return !LNP_SEQ_UI;                               /* every other channel, Jim 2026-12-05) */
    if (st != 0xB0u && st != 0x90u && st != 0x80u)
        return 0;
    code = st == 0xB0u ? d1 : 128u + d1;
    v = st == 0x80u ? 0u : d2;
    if (lnp_rlrn == 1u && (st == 0xB0u || v) && code != 128u) {   /* LEARN: this one (its let-go: the next, after) */
        lnp_rlrn = (uint16_t)(0x8000u | ch << 8 | code);
        return 1;
    }
    if (!lnp_ron)
        return 0;
    if (st != 0xB0u && (v ? !((lnp_rmap[code >> 5] >> (code & 31u)) & 1u) && ch + 1u == lnp_pch &&
                                (lnp_kb_pick || (kb_grid && is_drum(TSEL)))
                          : (lnp_rkey[d1 >> 5] >> (d1 & 31u)) & 1u)) {
        static const int8_t WC[12] = {0, -1, 1, -1, 2, 3, -1, 4, -1, 5, -1, 6};   /* the white keys from C; the */
        static const int8_t BC[12] = {-1, 0, -1, 1, -1, -1, 2, -1, 3, -1, 4, -1}; /* black ones */
        for (r = d1; r < 60u; r += 12u)                   /* the keys the FM-1's own are buttons for now (the STAGE's */
            ;                                             /* pick, the drums' GRID): by the place from C (design D: */
        while (r > 86u)                                   /* C4 = the first white key, part 1; C4..D6 as the FM-1's */
            r -= 12u;                                     /* 16 white + 11 black, the rest folded in by octaves); its */
        r -= 60u;                                         /* note-off follows its note-on, not the mode of then (a */
        r = WC[r % 12u] >= 0 ? punch_key_of_fx(r / 12u * 7u + (uint32_t)WC[r % 12u])   /* note played as music stops */
                             : PUNCH_BLACK[r / 12u * 5u + (uint32_t)BC[r % 12u]];      /* as music) */
        if (v)
            lnp_rkey[d1 >> 5] |= 1u << (d1 & 31u);
        else
            lnp_rkey[d1 >> 5] &= ~(1u << (d1 & 31u));
        lk_push(KB_GRID, r, v != 0u);
        return 1;
    }
    if (st != 0xB0u && v)                                 /* (a note-on as music: its note-off, music) */
        lnp_rkey[d1 >> 5] &= ~(1u << (d1 & 31u));
    if (!((lnp_rmap[code >> 5] >> (code & 31u)) & 1u))
        return 0;
    for (i = 0; i < LNP_RC; i++)
        if (lnp_rc[i] == code && ch + 1u == (lnp_rch[i] ? lnp_rch[i] : lnp_cch))
            break;
    if (i == LNP_RC)
        return 0;
    if (st != 0xB0u) {                                    /* (1.4.4, QA fuzz: a note mapped since its note-on went to */
        static uint32_t non[4];                           /* music: its note-off goes to music too, not the remote) */
        uint32_t b = 1u << (d1 & 31u), *w = &non[d1 >> 5];
        if (v)
            *w |= b;
        else if (!(*w & b))
            return 0;
        else
            *w &= ~b;
    }
    if (i < 14u) {                                        /* a button: held while 64 and up (a NOTE: while down) */
        static uint8_t kv[14];                            /* (2.0, coordinator, QA MIDI M1: a knob on a button's CC */
        static uint32_t kt[14];                           /* presses nothing; lnp_midi_poll's rule) */
        static uint16_t kn;
        if (st == 0xB0u) {
            if (!kt[i] || fm1_ms - kt[i] >= LNP_KNOB_MS)
                kn &= (uint16_t)~(1u << i);
            if (v && v < 127u) {
                if (kt[i] && fm1_ms - kt[i] < LNP_KNOB_MS && kv[i] != v)
                    kn |= (uint16_t)(1u << i);
                kv[i] = (uint8_t)v, kt[i] = fm1_ms | 1u;
            }
            if ((kn >> i) & 1u)
                v = 0;                                    /* (a knob: let go, never pressed) */
        }
        lnp_rmt_btn(i, st == 0xB0u ? v : v ? 127u : 0u);
    } else if (i < LNP_RC_FLT) {                          /* a knob: steps, by panel.c's role (EN_*: SELECT 0, ALGORITHM */
        static const uint8_t ROLE[7] = {3, 4, 5, 6, 0, 2, 1};   /* 1, PRESETS 2, KNOB 1..4 3..6) */
        r = ROLE[i - LNP_RC_K1];
        int32_t n = 0;
        if (lnp_rmode == 1u)
            n = (int32_t)v - 64;
        else if (lnp_rmode == 2u)
            n = v < 64u ? (int32_t)v : (int32_t)v - 128;
        else {                                            /* ABS: the move since the last value (after 1 s still, or */
            if (fm1_ms - lnp_rlast_t[r] < 1000u)          /* the first: where it is, no jump) */
                n = (int32_t)v - lnp_rlast[r];
            lnp_rlast[r] = (uint8_t)v, lnp_rlast_t[r] = fm1_ms;
        }
        lnp_rraw |= (uint8_t)(1u << r);                   /* (2.0, QA MIDI M3: one value a step) */
        lnp_rmt_steps(r, n);
    } else {
        lnp_rdv[i - LNP_RC_FLT] = (uint8_t)(0x80u | v);
    }
    return 1;
}
/* (1.4.4, QA fuzz seed 1019) a note the remote takes now (LEARN, a mapping made while it sounded): what a note-on of that
 * channel and note started as music before ends here, its note-off being the remote's now (seq.c midi_sel_again's way) */
static void lnp_rmt_mus_off(uint32_t ch, uint32_t n)
{
    uint32_t w = midi_sel_get(ch, n), q = (n >> 5) & 3u, b = 1u << (n & 31u);
    track_t *o = w ? &trk[(w - 1u) % NTRK] : midi_own(ch);
    if (w)
        midi_sel_set(ch, n, 0);
    if (!o || !(mi_trk_held[trk_index(o) % NTRK][q] & b))
        return;
    mi_trk_held[trk_index(o) % NTRK][q] &= ~b;
    input_off(o, n);
}
static int lnp_on_rmt_msg(uint32_t st, uint32_t ch, uint32_t d1, uint32_t d2)
{
    int r = lnp_rmt_msg0(st, ch, d1, d2);
    if (r && st == 0x90u && d2)
        lnp_rmt_mus_off(ch, d1);
    else if (!r && st == 0x90u && d2 && (LNP_DR_IN(st, ch) || (song.g[G_ROUTE] >= 2 ? ch + 2u == (uint32_t)song.g[G_ROUTE] :
                                                                  !song.g[G_ROUTE] && midi_track(ch) != 0)))
        lnp_mnote = 1;                                   /* (2.2, QA NF-02: a note the unit plays, as events_block routes
                                                          * it, not a pedal's or the remote's: lnp_poll's no to NOT SAVED,
                                                          * as a key of its own) */
    return r;
}
#if LNP_TEST
#undef lnp_on_rmt_msg
#endif

#if BOARD_SMK37 || LNP_PADS || LNP_FADERS
/* MIDI out asked by the UI (the SMK-37's faders' CC, its pads' pressure; 2.0: a port's): midi_out_event is the audio side's (its ring
 * has one producer), so the UI's packets wait here and lnp_on_ui_req sends them, in order */
#define LNP_UMQ 64u                                     /* (2.0: 64, the controller's bursts; a power of 2) */
static volatile uint32_t lnp_umq[LNP_UMQ];
static volatile uint8_t lnp_umq_w, lnp_umq_r;
static void lnp_ui_midi(uint32_t pkt)                    /* the UI side: whole or dropped */
{
    uint8_t w = lnp_umq_w;
    if ((uint8_t)(w - lnp_umq_r) >= LNP_UMQ)
        return;
    lnp_umq[w % LNP_UMQ] = pkt;
    RING_PUBLISH();
    lnp_umq_w = (uint8_t)(w + 1u);
}
#endif
/* (2.3 QA M23-01; 2.3.1 the Auditor, Jim) CC 120 ALL SOUND OFF / 123 ALL NOTES OFF, a DAW's panic, on channel ch, one
 * the unit plays (seq.c events_block): what that channel plays, no other channel's. The tracks it plays: its own (GLO >
 * MIDI, the drums' CH), else the selected one (OTHER = SEL, IN = CH n), and each track one of its notes went to (seq.c
 * midi_sel_on). The notes it holds end (123: the sustain keeps them, MIDI 1.0; an own channel's: not one another
 * channel holds there). 120 also: the sustain let go, KBD HOLD and the arpeggio ended (HOLD's chord too: it played
 * again a step later), the voices cut (a 1.5 ms fade: no click; 2.4: the drums' ringing hits too, their channel's or
 * PLAY's when the drums are the track it plays), what those tracks sent to MIDI OUT ended; LATCH on one
 * of them, or PLAY's channel, off, its LAYER's partner with it (lnp_pan_lat: the main loop's LATCH, lnp_midi.c). The
 * sequencer plays on */
UI_SMALL static void lnp_midi_panic(uint32_t ch, uint32_t cc)
{
    uint32_t m = 0, own = 0xFFu, n, w, ti, c, v;
    track_t *t;
    ch &= 15u;
    if (song.g[G_ROUTE] >= 2 ? LNP_DR_IN(0x90u, ch) : (t = midi_own(ch)) != 0)
        own = song.g[G_ROUTE] >= 2 ? TRK_DRUM : trk_index(t) % NTRK;
    if (own < NTRK)
        m = 1u << own;
    else if (song.g[G_ROUTE] >= 2 || !LNP_CHOTH(ch))
        m = 1u << (song.sel % NTRK);
    for (n = 0; n < 128u; n++) {
        if ((w = midi_sel_get(ch, n)) != 0) {
            ti = (w - 1u) % NTRK;
            midi_sel_set(ch, n, 0);
            m |= 1u << ti;
        } else if (own < NTRK) {
            ti = own;
            for (c = 0; c < 16u; c++)            /* (another channel's note there: that one's) */
                if (c != ch && midi_sel_get(c, n) == own + 1u)
                    break;
            if (c < 16u)
                continue;
        } else {
            continue;
        }
        if (!((mi_trk_held[ti][n >> 5] >> (n & 31u)) & 1u))
            continue;
        mi_trk_held[ti][n >> 5] &= ~(1u << (n & 31u));
        mi_pen[n >> 5] &= ~(1u << (n & 31u));
        input_off(&trk[ti], n);
    }
    if (cc != 120u)
        return;
    if (lnp_lat_p && (((m >> (trk_index(lnp_lat_p) % NTRK)) & 1u) || (m & lnp_lat_lnk) ||
                      (!LNP_SEQ_UI && ch + 1u == lnp_pch))) {   /* (PLAY's: LATCH's, another track selected since too) */
        m |= 1u << (trk_index(lnp_lat_p) % NTRK) | lnp_lat_lnk;
        lnp_pan_lat = 1;
    }
    if (ch_sus[ch] && ((m >> ((ch_sus[ch] - 1u) % NTRK)) & 1u))
        ch_sus[ch] = 0;
    for (ti = 0; ti < NTRK; ti++) {
        if (!((m >> ti) & 1u))
            continue;
        t = &trk[ti];
        sus_set(t, 0);
        kh_release(t);
        if (ti < NPART) {
            t->nheld = 0;
            t->arp_phys = 0;
            arp_end(t);                          /* (its notes' MIDI OUT too) */
        }
        trk_all_off(t);
        for (v = 0; v < NVOICE; v++)
            if (t->v[v].active)
                voice_kill(&t->v[v]);
        seq_out_track_off(t);
    }
    if ((m >> TRK_DRUM) & 1u)                            /* (2.4, Jim's list) the drums' hits ringing: cut, their last */
        for (v = 0; v < NDRUM; v++)                      /* value faded (drums.c's choke, the tail) */
            if (drums.v[v].active)
                drums.v[v].active = 0, drums.tail += drums.v[v].s[7];
}
/* what the UI asked of the audio side (phase 8), before the tracks tick: TAP's (the clock's pulse or bar), the pedal's
 * latch (a key held or let go) */
static void lnp_on_ui_req(void)
{
#if BOARD_SMK37 || LNP_PADS || LNP_FADERS
    while (lnp_umq_r != lnp_umq_w) {
        midi_out_event(lnp_umq[lnp_umq_r % LNP_UMQ]);
        lnp_umq_r = (uint8_t)(lnp_umq_r + 1u);
    }
#endif
    if (lnp_tpq)
        lnp_tap_apply();
    if (lnp_lat_rel) {                                   /* (1.4.2) LATCH off: what it held ends (the track's own HOLD
                                                         * ON keeps nothing of it either; 2.0: its LAYER's too) */
        uint32_t m = 1u << ((lnp_lat_rel - 1u) % NPART) | lnp_lat_relm, i;
        lnp_lat_rel = 0, lnp_lat_relm = 0;
        for (i = 0; i < NPART; i++) {
            track_t *t = &trk[i];
            if (!((m >> i) & 1u))
                continue;
            if (t->p[P_AMODE]) {
                if (!t->arp_phys) {
                    t->nheld = 0;
                    arp_end(t);
                }
            } else if (kh_any(t)) {
                kh_release(t);
            }
        }
    }
    if (lnp_lreq) {
        uint32_t r = lnp_lreq, lt = (r >> 8) & 3u;
        lnp_lreq = 0;
        if (lt < NPART) {
            if ((r >> 14) & 1u)
                input_on(&trk[lt], r & 0x7Fu, 100u);
            else
                input_off(&trk[lt], r & 0x7Fu);
        }
    }
}

#if LNP_AT
#if LNP_PADS                                             /* (2.0, QA MIDI M6) a board with pads: theirs and the keyboard's, */
static volatile uint8_t lnp_at_ext[NTRK];                /* the harder (lnp_pads.c lnp_smk_pressure) */
#define LNP_AT_SET(ti, a) (lnp_at_ext[ti] = (uint8_t)(a))
#else
#define LNP_AT_SET(ti, a) (perf_at[ti] = (uint8_t)(a))
#endif
/* (2.0-A, Port Developer 2026-12-16; 2.0 every board, QA MIDI M6) a MIDI keyboard's pressure: channel
 * pressure (Dn) or poly pressure (An, the note's) to the track that channel plays (IN = CH n: the selected track's),
 * for its sound's AFTERTOUCH (P_AT, voice.c); the drum track takes none. The audio side, as the notes */
static int lnp_on_at_msg(uint32_t st, uint32_t ch, uint32_t d1, uint32_t d2)
{
    track_t *t;
    if (st != 0xD0u && st != 0xA0u)
        return 0;
    if (song.g[G_ROUTE] >= 2)
        t = ch == (uint32_t)song.g[G_ROUTE] - 2u ? TSEL : 0;
    else
        t = song.g[G_ROUTE] ? 0 : midi_track(ch);
    if (t && !is_drum(t))
        LNP_AT_SET(trk_index(t) % NTRK, st == 0xD0u ? d1 : d2);
    return 1;
}
#endif
/* (QA PT-1) CC 1 on channel ch, now track t's: another track that wheel moved before (the one chosen then) has it down,
 * or its vibrato would stay with no wheel to end it; the bend's way (ch_bend) */
static void lnp_on_wheel(uint32_t ch, const track_t *t, uint32_t cc)
{
    static uint8_t last[16];
    uint32_t k = trk_index(t) % NTRK, b = last[ch & 15u];
    if (cc != 1u)
        return;
    if (b && b - 1u != k)
        lnp_modw[(b - 1u) % NTRK] = 0;
    last[ch & 15u] = (uint8_t)(k + 1u);
}
/* (2.4) CC 121 RESET ALL CONTROLLERS on a channel the unit plays, as MIDI 1.0 asks: the track it plays (the one its
 * notes and wheels go to) back to no bend, the sustain let go, no pressure; seq.c midi_cc then EXPRESSION full. Its
 * notes keep sounding; the sustain let go ends the ones it held only */
static void lnp_midi_rac(uint32_t ch)
{
    track_t *t;
    uint32_t b;
    ch &= 15u;
    if (song.g[G_ROUTE] >= 2)
        t = ch == (uint32_t)song.g[G_ROUTE] - 2u ? TSEL : 0;
    else
        t = song.g[G_ROUTE] ? 0 : midi_track(ch);
    if ((b = ch_bend[ch]) != 0u)                         /* (the track its wheel bent last: that one) */
        trk[(b - 1u) % NTRK].bend = 0, ch_bend[ch] = 0;
    if (!t)
        return;
    midi_pedal(ch, t, 0);
    sus_set(t, 0);                                       /* (QA M-1 on 28abc69f: the pedal's notes let go too, not only
                                                          * the channel's pedal forgotten: no note left hanging) */
#if LNP_AT
    if (!is_drum(t))
        LNP_AT_SET(trk_index(t) % NTRK, 0u);
#endif
    lnp_on_wheel(ch, t, 1u);
    lnp_modw[trk_index(t) % NTRK] = 0;                   /* (CC 1: the wheel down) */
}
