/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Felucca user interface. Four columns map to KNOB 1..4. Rendering is lazy:
 * every element remembers what it last drew and is redrawn only on change. */
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION "SLOOP 2.8.5"  /* the beat machine firmware for the FM-1 (based on Felucca) */
#endif
static void project_save(uint32_t slot);
static void arrangement_save(void);
static void panel_setup(void);
static void project_load(uint32_t slot);
static void project_erase(uint32_t slot);        /* SAVE > PROJECT > ERASE (2.6) */
static int project_used(uint32_t slot);
static int up_used(uint32_t k);              /* user presets: upreset.c */
static int up_arp_of(uint32_t k, int16_t *a);   /* (2.7.1) user preset k's arp, MODE … ORDER: upreset.c */
static int up_load(uint32_t k);
static int up_load_to(track_t *t, uint32_t k);
static uint32_t up_count(void);
static uint32_t up_nth(uint32_t n);
static uint32_t up_rank(uint32_t slot);
static void up_name(uint32_t k, char *b);
static void up_slot_label(char *b, uint32_t k);
static void up_ui(uint32_t op, uint32_t k);
UI_SMALL static uint32_t user_of(const track_t *t)    /* user preset slot its sound came from, UP_SLOTS = none */
{
    return t->user && up_used(t->user - 1u) ? t->user - 1u : UP_SLOTS;
}
static uint32_t up_gen;                      /* bumped on every user bank change (redraws) */
static uint8_t sync_reload;                  /* engine / preset / project / user preset loaded: editor RELOAD push */

#define ACC C_HI                   /* amber everywhere; white is the only accent */
#define VAL(c) ((c) == ui.hot_col && ui.hot_t ? C_WHITE : LNP_SEQ_UI ? TE_COL[(c) & 3u] : C_HI)   /* LIVE: one colour per knob
                                                        * (LIVEnPERF: the label and the bar carry it, the value is light amber) */
#define RATIO(d, v) ((d)->max > (d)->min ? ((int32_t)(v) - (d)->min) * 1000 / ((d)->max - (d)->min) : -1)
/* layout: four 60 px columns, 4 px inset */
/* Terminus 8x16 (S) and 16x32 (L) */
#define Y_HEAD 0
#define H_HEAD 20
#define Y_LABEL 26
#define Y_VALUE 44
#define Y_GAUGE 64
#define Y_SEP_END 70
#define Y_GRAPH 74
#define H_GRAPH 124
#define G_OY 24                       /* graphs draw in the lower 100 px; the focus readout sits on top */
#define Y_FOOT 202
#define H_FOOT 38

static struct {
    uint8_t home;
    uint8_t page;                /* index into PAGES */
    uint8_t fam_last[FAM_COUNT]; /* last page used per family */
    uint8_t bank;                /* SEQ: 16-step bank (follows the cursor) */
    uint8_t cursor;              /* SEQ: step being edited (STEP page KNOB 1 moves it) */
    uint8_t entry_open;          /* SEQ: keys held since the first press of this entry */
    uint8_t note_k;              /* (2.7.2) NOTES: the note of the cursor's chord (0..n-1) */
    uint8_t zoom;                /* (2.7.2) NOTES: the steps shown, NV_ZOOM[zoom] (PRESETS) */
    uint8_t sheet;               /* (2.7.2) NOTES / DRUMS grid: the sheet (OCT+ held) open: 1 + its row; 0 closed */
    uint8_t sheet_last;          /* (2.8.1) the sheet row last used (0..5): OCT+ reopens on it (quick MOVE) */
    uint8_t hot_col, hot_t;      /* column whose knob was just turned (drawn white) */
    uint8_t menu;                /* 0 off, 1 list, 2 about (HOME held) */
    uint8_t menu_sel;
    uint32_t menu_sig, home_t0;  /* HOME press time (btn_hold) */
    uint8_t force;               /* full redraw pending */
    uint8_t msg_t;               /* transient message frames */
    uint8_t bpm_t;               /* frames the BPM stays highlighted after a SELECT turn */
    uint8_t arm, arm_t;          /* destructive action armed: param id, frames left to confirm */
    uint32_t rec_t0;             /* REC press time (btn_hold) */
    uint8_t confirm;             /* 1 = "clear the sequence?" (REC held on SEQ / ARP), 2 = "clear track n?" (TRACKS) */
    uint8_t confirm_trk;         /* the track the dialog clears */
    uint16_t uslot;              /* SAVE > USER: the selected user preset slot (LIVEnPERF 1.4: 16 bits) */
    /* layers (ui_layers.c): a function button held, the keys and knobs do something else */
    uint8_t layer;               /* the layer drawn (LY_*), LY_PLAY = none */
    uint8_t layer_btn;           /* its button (B_*), NB = none */
    uint8_t layer_used;          /* a key / knob / OCT was used while it was held: no tap on release */
    uint32_t layer_t0;           /* its press time (ms) */
    uint8_t step_page;           /* SEQ layer: the 16 steps shown (page x 16) */
    uint16_t step_held;          /* SEQ layer: the step keys held (white key index) */
    uint32_t step_sess;          /* SEQ layer: the undo session of this hold */
    uint8_t lock_par;            /* SEQ layer, a step held + KNOB 4: the parameter it locks (the last sound
                                  * parameter a knob changed on a page of the selected track; P_ED_FLT at boot) */
    uint8_t hold_kind;           /* a hold to confirm: 1 = clear the track (REC), 2 = save (SAVE) */
    uint32_t hold_t0;            /* (ms) */
    uint8_t hold_trk;
    uint32_t tap_ms[4];          /* tap tempo: the last taps */
    uint8_t tap_n;
    char msg[24];
    uint32_t enc_t[NE];
    /* drawn-state cache */
    char col[4][32];
    char focus_l[8], focus_v[8], focus_u[8];   /* the touched column, shown large */
    char big_l[4][8], big_v[4][10], big_u[4][8];   /* the four columns, for the big values (2.4: pages without a graph) */
    uint16_t big_c[4];
    uint32_t graph_sig, head_sig, foot_sig, frame;
    uint8_t graph_top;           /* the graph strip's top G_OY rows hold something */
} ui;

UI_SMALL static const page_t *cur_page(void) { return &PAGES[ui.page]; }
static int32_t accel(uint32_t role, int32_t s, int32_t range);   /* ui_input.c */
static void layer_screen_draw(void);                            /* ui_layers.c */
#include "lnp_ui.h"                                              /* LIVEnPERF: its state and hooks in the interface (lnp_ui.c) */
static void hold_screen_draw(void);
static uint8_t layer_shown;

UI_SMALL static uint32_t page_first(uint32_t fam)
{
    uint32_t i;
    for (i = 0; i < NPAGES; i++)                    /* (LIVEnPERF 2.7: the first one the sound has; EDIT starts with the */
        if (PAGES[i].fam == fam && page_shown(&PAGES[i]))   /* synths' panels, which most engines have none of) */
            return i;
    for (i = 0; i < NPAGES; i++)
        if (PAGES[i].fam == fam)
            return i;
    return 0;
}

/* transient message in the top bar: a + b */
UI_SMALL static void ui_say(const char *a, const char *b)
{
    uint32_t n;
    str_cpy(ui.msg, a, sizeof ui.msg);
    n = str_len(ui.msg);
    str_cpy(ui.msg + n, b, sizeof ui.msg - n);
    lnp_on_say(ui.msg);                                /* (LIVEnPERF 0.9: the SMK-37's button names) */
    ui.msg_t = UI_MSG_T;                               /* (LIVEnPERF 1.4.2: 1.5 s, lnp_ui.h) */
}

UI_SMALL static void ui_message(const char *s) { ui_say(s, ""); }

UI_SMALL static void page_entered(void)
{
    const page_t *pg = cur_page();
    lnp_on_page();                               /* (LIVEnPERF 1.4.3: a question armed on the page left, gone) */
    song.seq_mode = !ui.home && pg->fam == FAM_SEQ;
    if (!ui.home && pg->fam == FAM_GLO && pg->id[0] == G_CH1 && song.g[G_ROUTE]) {   /* (2.6) GLO > MIDI while MIDI 2 >
                                                                                   * IN sets the channels aside */
        if (song.g[G_ROUTE] == 1)
            ui_message("IN = CLOCK: NO NOTES");
        else {
            char b[10];
            str_cpy(b, "IN CH ", sizeof b);
            fmt_int(b + 6, song.g[G_ROUTE] - 1);
            ui_say(b, ": SEL TRK ONLY");
        }
    }
    ui.entry_open = 0;
    ui.hot_t = 0;                                /* the white value / focus box was the old page's */
    ui.force = 1;
}

/* (2.6) GLO > MIDI: two tracks never share a channel (it would play the first only, the other silent): a channel
 * turned (a knob, the editor, a backup) onto one another track has goes on to the next free one, the way it was
 * turned, and says whose it was. Every frame (ui_input) */
UI_SMALL static void midi_chan_fix(void)
{
    static const uint8_t ID[4] = {G_CH1, G_CH2, G_CH3, G_DRCH};
    static int16_t was[4] = {-1, -1, -1, -1};
    uint32_t k, j;
    for (k = 0; k < 4u; k++) {
        int32_t v = song.g[ID[k]], dir, owner = -1;
        if (was[k] < 0 || v == was[k] || !v) {
            was[k] = (int16_t)v;
            continue;
        }
        dir = v > was[k] ? 1 : -1;
        for (;;) {
            int32_t o = -1;
            for (j = 0; j < 4u; j++)
                if (j != k && song.g[ID[j]] == v)
                    o = (int32_t)j;
            if (o < 0)
                break;
            if (owner < 0)
                owner = o;
            v += dir;
            if (v < 1) {                                /* (down past 1: OFF, never taken) */
                v = 0;
                break;
            }
            if (v > 16) {                               /* (none free up there: as it was) */
                v = was[k];
                break;
            }
        }
        if (owner >= 0) {
            char b[8];
            str_cpy(b, "CH ", sizeof b);
            fmt_int(b + 3, song.g[ID[k]]);
            ui_say(b, owner == 3 ? " = DRUMS" : owner == 0 ? (LNP_SEQ_UI ? " = TRACK 1" : " = P1") : owner == 1 ? (LNP_SEQ_UI ? " = TRACK 2" : " = P2") : (LNP_SEQ_UI ? " = TRACK 3" : " = P3"));
            /* (LIVEnPERF 2.0, QA QW-V20-E11: GLO's players, not tracks; SLOOP's own UI keeps TRACK n) */
            song.g[ID[k]] = (int16_t)v;
        }
        was[k] = (int16_t)v;
    }
}

UI_SMALL static int step_on(const step_t *st) { return st->time == ST_NOTE && st->n; }
/* LEN (SLOOP 2.6, after Felucca 1.5 by Leo Kuroshita, Discussions #178, #173): a NOTE step's length is the step and
 * the TIE steps after it (inside LEN, no wrap); SEQ > STEP's KNOB 3 on a note sets it (ui_input.c step_edit). Longer:
 * the steps after it become clean TIEs (a REST or an empty step; it stops at the next step holding notes, which stays,
 * and at LEN); shorter: its last TIEs become RESTs (one holding notes keeps them). The steps' locks and nudges stay;
 * the turns on one step are one undo (ui_input.c). Returns the length it got */
UI_SMALL static uint32_t note_len(const track_t *t, uint32_t i)
{
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP), n = 1;
    while (i + n < len && t->step[i + n].time == ST_TIE)
        n++;
    return n;
}
UI_SMALL static uint32_t note_set_len(track_t *t, uint32_t i, uint32_t want)
{
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP), n = note_len(t, i);
    for (; n > want && n > 1u; n--) {
        if (!t->step[i + n - 1u].n)                    /* (a TIE holding notes, from TIME or an older SLOOP, */
            memset(&t->step[i + n - 1u], 0, sizeof(step_t));   /* keeps them, as TIME would) */
        t->step[i + n - 1u].time = ST_REST;
    }
    for (; n < want && i + n < len && !t->step[i + n].n; n++) {
        memset(&t->step[i + n], 0, sizeof(step_t));
        t->step[i + n].time = ST_TIE;
    }
    return n;
}
/* ---- (2.8.3) LEN under later notes ----
 * POLY: a note's LEN runs on under the notes after it: it joins their steps as a note going on (SF_CONT, as a
 * recording over held notes writes it, seq.c rec_hold), 4 notes a step at most; after them, a NOTE of its notes only,
 * all going on, carries it (the others end there). A long bass under a melody, programmed. MONO / LEGATO parts play one
 * note at a time: it stops there and says so. The step format is 2.7's: a project of 2.8.3 opens in 2.7 and later.
 * The work: seq.c span_len / span_set (a free take uses them too); span_why: why it stopped short */
UI_SMALL static uint32_t note_span(const track_t *t, uint32_t i)   /* LEN: the steps step i's notes sound */
{
    uint8_t s[4];
    uint32_t ns;
    if (!step_on(&t->step[i]) || !(ns = span_notes(&t->step[i], s)))
        return note_len(t, i);
    return span_len(t, i, s, ns);
}
UI_SMALL static uint32_t note_span_set(track_t *t, uint32_t i, uint32_t want)
{
    uint8_t s[4];
    uint32_t ns;
    span_why = 3;
    if (!step_on(&t->step[i]) || !(ns = span_notes(&t->step[i], s)))
        return note_set_len(t, i, want);
    return span_set(t, i, s, ns, want);
}

/* a synth step's velocity as it plays (seq.c step_vel: ACC 127, else its VEL, 96 when 0, through its first note's level) */
UI_SMALL static uint32_t step_vel_shown(const step_t *st)
{
    uint32_t base = (st->flags & SF_ACCENT) ? 127u : (st->vel ? st->vel : 96u);
    return lvl_vel(st->lvl & 3u, base);
}
/* step i of track t has something to play (synth: notes, drums: a lane) */
UI_SMALL static int trk_step_on(const track_t *t, uint32_t i)
{
    return is_drum(t) ? dstep_mask(&t->dstep[i % NSTEP]) != 0u : step_on(&t->step[i % NSTEP]);
}

UI_SMALL static void step_clear(step_t *st)
{
    memset(st, 0, sizeof *st);
    st->time = ST_REST;
}

/* undo / redo (EDIT + OCT- / OCT+): the marked pattern and the one now swap places */
UI_SMALL static int undo_swap(int redo)
{
    track_t *t;
    int16_t len;
    if (!undo.valid || (uint32_t)!!redo != undo.undone)
        return 0;
    t = &trk[undo.trk % NTRK];
    fm1_irq_off();
    {
        uint32_t i;
        for (i = 0; i < NSTEP; i++) {
            step_t x = t->step[i];
            int8_t m = t->micro[i];
            t->step[i] = undo.st[i];
            undo.st[i] = x;
            t->micro[i] = undo.micro[i];                 /* (2.7) and its nudge */
            undo.micro[i] = m;
        }
    }
    len = t->p[P_SLEN];
    t->p[P_SLEN] = undo.len;
    undo.len = len;
    undo.undone = (uint8_t)!redo;
    fm1_irq_on();
    sync_reload = 1;
    ui.force = 1;
    return 1;
}

/* SEQ cursor: wraps inside the pattern length, the bank follows, a step entry ends */
UI_SMALL static void cursor_set(int32_t c)
{
    int32_t len = TSEL->p[P_SLEN] > 0 ? TSEL->p[P_SLEN] : 1;
    ui.cursor = (uint8_t)((c % len + len) % len);
    ui.bank = (uint8_t)(ui.cursor / 16u);
    ui.entry_open = 0;
    ui.note_k = 0;
}

UI_SMALL static void cursor_fix(void)                           /* LEN got shorter: onto the last step */
{
    if (ui.cursor >= (uint32_t)TSEL->p[P_SLEN])
        cursor_set(TSEL->p[P_SLEN] - 1);
    if (ui.note_k && ui.note_k >= TSEL->step[ui.cursor].n)
        ui.note_k = (uint8_t)(TSEL->step[ui.cursor].n ? TSEL->step[ui.cursor].n - 1u : 0u);
}

/* ---- SLOOP 2.7.2: SEQ > NOTES, the synth tracks' note editor (after Melodee's NOTES page, keremimo, GPL-3.0: the
 * idea, not its code; SLOOP keeps its steps). The note under edit: step ui.cursor, note ui.note_k of its chord. KNOB 1
 * walks the notes (a chord's one by one) and the empty steps; a note's TIEs are its length, not stops. KNOB 2 its
 * pitch, KNOB 3 its length (note_set_len), KNOB 4 its FORCE, PRESETS the zoom; OCT+ held its sheet (SLIDE, NUDGE,
 * FILL, MOVE, COPY, DELETE). The drum grid (ui_studio.c) has the same sheet for a hit */
static const uint8_t NV_ZOOM[4] = {8, 16, 32, 64};
static const char *const FORCE_N[5] = {"GHOST", "SOFT", "NORM", "HARD", "ACC"};
static const uint8_t F_LVL[4] = {LV_GHOST, LV_SOFT, LV_NORM, LV_HARD};
static const char *const SHEET_N[6] = {"SLIDE", "NUDGE", "FILL", "MOVE", "COPY", "DELETE"};
static const char *const FILL_N[3] = {"NORMAL", "FILL", "NO FILL"};
static const char *const DSHEET_N[6] = {"RATCHET", "NUDGE", "FILL", "MOVE", "COPY", "DELETE"};
UI_SMALL static void note_walk(int32_t dir)
{
    track_t *t = TSEL;
    uint32_t len = trk_len(t), i = ui.cursor % len, guard = len;
    const step_t *st = &t->step[i];
    if (dir > 0 && step_on(st) && ui.note_k + 1u < st->n) {
        ui.note_k++;
        return;
    }
    if (dir < 0 && step_on(st) && ui.note_k) {
        ui.note_k--;
        return;
    }
    do                                                  /* (the TIEs belong to the note before them) */
        i = dir > 0 ? (i + 1u) % len : (i + len - 1u) % len;
    while (--guard && t->step[i].time == ST_TIE);
    cursor_set((int32_t)i);
    if (dir < 0 && step_on(&t->step[i]))
        ui.note_k = (uint8_t)(t->step[i].n - 1u);       /* (back: the chord's last note) */
}
UI_SMALL static uint32_t note_force(const step_t *st, uint32_t k)   /* 0 GHOST .. 3 HARD, 4 ACC (the step's accent) */
{
    uint32_t l = (st->lvl >> (2u * k)) & 3u;
    if (st->flags & SF_ACCENT)
        return 4u;
    return l == LV_GHOST ? 0u : l == LV_SOFT ? 1u : l == LV_HARD ? 3u : 2u;
}
UI_SMALL static void note_force_set(step_t *st, uint32_t k, uint32_t f)
{
    uint32_t sh = 2u * k;
    st->lvl = (uint8_t)((st->lvl & ~(3u << sh)) | (uint32_t)F_LVL[f > 3u ? 3u : f] << sh);
    st->flags = (uint8_t)((st->flags & ~SF_ACCENT) | (f == 4u ? SF_ACCENT : 0u));
}
static uint8_t drop2(uint32_t v, uint32_t k)            /* a 2-bit field per note: note k's taken out */
{
    return (uint8_t)((v & ((1u << (2u * k)) - 1u)) | ((v >> (2u * k + 2u)) << (2u * k)));
}
UI_SMALL static void note_del_one(step_t *st, uint32_t k)   /* note k out of a chord's step */
{
    uint32_t j, c;
    for (j = k; j + 1u < st->n; j++)
        st->note[j] = st->note[j + 1u];
    st->lvl = drop2(st->lvl, k);
    st->rat = drop2(st->rat, k);
    c = (st->flags & SF_CONT_ALL) / SF_CONT0;
    c = (c & ((1u << k) - 1u)) | ((c >> (k + 1u)) << k);
    st->flags = (uint8_t)((st->flags & ~SF_CONT_ALL) | c * SF_CONT0);
    st->n--;
}
UI_SMALL static void note_del(track_t *t, uint32_t i, uint32_t k)   /* one note of a chord; the last one: the step */
{
    step_t *st = &t->step[i];
    uint32_t j, c;
    if (!step_on(st))
        return;
    if (st->n <= 1u) {
        note_span_set(t, i, 1);                         /* (its TIEs: RESTs; 2.8.3: where it went on under others, out) */
        step_clear(st);
        return;
    }
    {   /* (2.8.3) one note of a chord: the chord back to one step, then the others as long again (its going on: gone) */
        uint32_t w = note_span(t, i);
        if (w > 1u && w != note_len(t, i)) {
            note_span_set(t, i, 1);
            note_del_one(st, k);
            note_span_set(t, i, w);
            return;
        }
    }
    for (j = k; j + 1u < st->n; j++)
        st->note[j] = st->note[j + 1u];
    st->lvl = drop2(st->lvl, k);
    st->rat = drop2(st->rat, k);
    c = (st->flags & SF_CONT_ALL) / SF_CONT0;
    c = (c & ((1u << k) - 1u)) | ((c >> (k + 1u)) << k);
    st->flags = (uint8_t)((st->flags & ~SF_CONT_ALL) | c * SF_CONT0);
    st->n--;
}
UI_SMALL static int step_free(const track_t *t, uint32_t i)   /* nothing there: no note, no TIE */
{
    return !step_on(&t->step[i]) && t->step[i].time != ST_TIE;
}
/* a note (its step, TIEs, nudge, fill, locks) one step on or back (copy: to just after it, the original stays);
 * the steps it goes to must be free, inside the pattern. Returns where it is now, or -1 */
UI_SMALL static int32_t note_shift(track_t *t, uint32_t i, int32_t dir, int copy)
{
    uint32_t len = trk_len(t), n = note_len(t, i), j, to;
    if (!step_on(&t->step[i]) || note_span(t, i) != n)
        return -1;                                      /* (2.8.3: one going on under later notes: LEN 1 first) */
    to = copy ? i + n : dir > 0 ? i + 1u : i - 1u;
    if ((!copy && dir < 0 && i == 0u) || to + n > len)
        return -1;
    for (j = 0; j < n; j++)
        if ((to + j < i || to + j >= i + n) && !step_free(t, to + j))
            return -1;
    fm1_irq_off();
    if (copy) {
        for (j = 0; j < n; j++)
            t->step[to + j] = t->step[i + j];
    } else if (dir > 0) {
        for (j = n; j > 0; j--)
            t->step[i + j] = t->step[i + j - 1u];
        step_clear(&t->step[i]);
    } else {
        for (j = 0; j < n; j++)
            t->step[i - 1u + j] = t->step[i + j];
        step_clear(&t->step[i + n - 1u]);
    }
    t->micro[to] = t->micro[i];
    step_fill_set(t, to, step_fill(t, i));
    for (j = 0; j < NLOCK; j++)
        if (t->lock[j].step == i) {
            if (!copy)
                t->lock[j].step = (uint8_t)to;
            else {
                int k = lock_find(t, to, t->lock[j].param, 1);
                if (k >= 0) {
                    t->lock[k].step = (uint8_t)to;
                    t->lock[k].param = t->lock[j].param;
                    t->lock[k].val = t->lock[j].val;
                }
            }
        }
    if (!copy) {
        t->micro[i] = 0;
        step_fill_set(t, i, FC_NORM);
    }
    fm1_irq_on();
    return (int32_t)to;
}
/* (2.7.2) OCT+ on the NOTES page and the drum grid: a tap acts on release (its job until now), a hold (0.4 s) opens the
 * sheet. Returns pressed without OCT+ while it is down; *ev: 1 tapped, 2 held. OCT- pressed meanwhile: OCT+ as before */
static uint8_t octp;
static uint32_t octp_t;
UI_SMALL static uint32_t octp_filter(uint32_t pressed, uint32_t *ev)
{
    uint32_t ub = 1u << panel.btn[B_OCTUP];
    *ev = 0;
    if (pressed & ub) {
        octp = 1;
        octp_t = fm1_ms;
        pressed &= ~ub;
    }
    if (octp == 1u && (fm1_in.buttons & (1u << panel.btn[B_OCTDN]))) {
        octp = 0;
        return pressed | ub;                            /* (both: the octave back to 0, as before) */
    }
    if (octp && !(fm1_in.buttons & ub)) {
        *ev = octp == 1u;
        octp = 0;
    } else if (octp == 1u && fm1_ms - octp_t >= 400u) {
        octp = 2;
        *ev = 2;
    }
    return pressed;
}
/* (2.8.1) the sheet (NOTES, the drum grid) as a strip along the bottom, over the knob area, so the
 * sequencer itself stays fully visible: the row KNOB 1 picks is lit in the middle with its value, the
 * rows before and after it faint on each side, and six dots for the place in the list. OCT+ acts, OCT- closes. */
UI_SMALL static void sheet_bar(int32_t y, const char *const *lab, const char *const *val, uint32_t sel, uint16_t acc)
{
    uint32_t prev = (sel + 5u) % 6u, next = (sel + 1u) % 6u, i;
    int32_t x = 6, lw = text_w(&FONT_S, lab[sel]);
    int32_t vw = val[sel] && val[sel][0] ? text_w(&FONT_S, val[sel]) + 6 : 0;
    cv_rect(0, y, 240, 16, C_BLACK);                   /* the strip */
    cv_rect(0, y, 240, 1, C_LINE);
    cv_text(x, y + 2, &FONT_S, lab[prev], C_DIM);      /* the row before (faint) */
    x += text_w(&FONT_S, lab[prev]) + 10;
    cv_rect(x - 3, y + 1, lw + vw + 6, 14, acc);       /* the row under edit, lit */
    cv_text(x, y + 2, &FONT_S, lab[sel], C_WHITE);
    if (vw)
        cv_text(x + lw + 6, y + 2, &FONT_S, val[sel], C_WHITE);
    x += lw + vw + 10;
    cv_text(x, y + 2, &FONT_S, lab[next], C_DIM);      /* the row after (faint) */
    for (i = 0; i < 6u; i++)                            /* the place in the six */
        cv_rect(200 + (int32_t)i * 6, y + 6, 4, 4, i == sel ? acc : C_DIM);
}

UI_SMALL static void note_name(char *b, uint32_t n)
{
    str_cpy(b, N_NOTE[n % 12u], 4);
    fmt_int(b + str_len(b), (int32_t)(n / 12u) - 1);
}

UI_SMALL static void open_family(uint32_t fam)
{
    int st = lnp_on_open_family(fam);                  /* (LIVEnPERF: a page over the stage screen; Jim N6) */
    if (!st && !ui.home && cur_page()->fam == fam) {   /* same button again: next page */
        uint32_t i = ui.page + 1u;
        while (i < NPAGES && PAGES[i].fam == fam && !page_shown(&PAGES[i]))
            i++;                                        /* (not a page of another engine: EDIT > FILTER) */
        if (i >= NPAGES || PAGES[i].fam != fam)
            i = page_first(fam);
        ui.page = (uint8_t)i;
    } else {
        ui.page = ui.fam_last[fam] && PAGES[ui.fam_last[fam]].fam == fam && page_shown(&PAGES[ui.fam_last[fam]])
                      ? ui.fam_last[fam] : (uint8_t)page_first(fam);
    }
    lnp_on_family_opened(fam);                         /* (LIVEnPERF, review C1-5: the drums' first page) */
    ui.fam_last[fam] = ui.page;
    ui.home = 0;
    page_entered();
}

/* SELECT on a page: the previous / next page of its family, as tapping the button again but both ways,
 * stopping at the ends. Not the screens of their own (SONG, DRUMS) nor a family of one page (TRACKS):
 * 0 then, and SELECT is the tempo there */
UI_SMALL static int page_walk(int32_t s)
{
    const page_t *pg = cur_page();
    uint32_t i, fam = pg->fam, n = 0;
    int32_t cur = -1, to;
    uint8_t idx[16];                               /* (2.7: GLO has 9 pages with MIDI 3) */
    if (!LNP_SEQ_UI || lnp_stage)
        return lnp_page_walk(s);                   /* LIVEnPERF: its levels; on STAGE, SELECT is the tempo (lnp_ui.c) */
    if (ui.home || pg->scope == SC_SONG || pg->scope == SC_DRUM)
        return 0;
    for (i = 0; i < NPAGES && n < 16u; i++) {
        if (PAGES[i].fam != fam || PAGES[i].scope == SC_SONG || PAGES[i].scope == SC_DRUM || !page_shown(&PAGES[i]))
            continue;
        if (i == ui.page)
            cur = (int32_t)n;
        idx[n++] = (uint8_t)i;
    }
    if (n < 2u || cur < 0)
        return 0;
    to = clamp(cur + s, 0, (int32_t)n - 1);
    if (to != cur) {
        ui.page = idx[to];
        ui.fam_last[fam] = ui.page;
        page_entered();
    }
    return 1;
}

/* the page shown is one the selected track has (2.6: EDIT > FILTER, ANALOG only): after a track or engine change,
 * from the previous page of the family that it has (a hidden page is never the first one), once a frame */
UI_SMALL static void page_fix(void)
{
    uint32_t i = ui.page, fam = PAGES[i].fam;
    if (ui.home || page_shown(&PAGES[i]))
        return;
    while (i > 0u && PAGES[i - 1u].fam == fam && !page_shown(&PAGES[i - 1u]))
        i--;
    ui.page = (uint8_t)(i > 0u && PAGES[i - 1u].fam == fam ? i - 1u : page_first(fam));
    ui.fam_last[fam] = ui.page;
    page_entered();
}

UI_SMALL static void go_home(void)
{
#if FELUCCA_ARRANGER
    ui.home = 0;
    ui.page = (uint8_t)page_first(FAM_TRK);
#else
    ui.home = 1;
#endif
    ui.entry_open = 0;
    ui.hot_t = 0;
    song.seq_mode = 0;
    ui.force = 1;
}

/* ------------------------------------------------------- track setup --- */
/* LIVE: no factory sequence patterns. Loading a sound (factory or user preset) never
 * writes the sequencer: every pattern is the one the player records or enters. */

/* the parts' sounds at power-on (engine, preset): bass, pad, lead */
static const uint8_t TRK_DEF[NPART][2] = {{0, 0}, {ENGI_TINE, 0}, {ENGI_FM6, 0}};   /* ANALOG 808 BOOM, TINE STAGE EP, FM6
                                * TINE EP (LIVEnPERF 1.1: SAMPLE LOFI FLUTE before: no sets built in; DIGITAL RHODES: retired) */
UI_SMALL static uint32_t trk_def_engine(uint32_t i) { return i < NPART ? TRK_DEF[i][0] : 0u; }

UI_SMALL static int seq_is_empty(const track_t *t) { return track_empty(t); }

UI_SMALL static void track_defaults_steps(track_t *t) { steps_clear(t); }

/* what loading a sound (factory or user preset) leaves alone: the mix (LEVEL, PAN, MUTE:
 * the TRACKS faders, and the track FILTER), the pattern parameters (LEN, DIV, SWING, GATE) and the key the part plays
 * in (ROOT, SCALE, QNT, CHORD: the song's; SEL + key sets the root of every part). The SLICER is
 * part of the sound: a factory preset turns it OFF (its defaults), a user preset brings its own */
UI_SMALL static int param_kept(uint32_t i)
{
    return i == P_LEVEL || i == P_PAN || i == P_MUTE || (i >= P_SLEN && i <= P_SGATE) ||
           (i >= P_ROOT && i <= P_QUANT) || i == P_CHORD || i == P_TFLT || i == P_STRUM || i == P_VLEAD;
}

/* preset pi of the engine the track asked for: the whole sound (not the pattern parameters) */
/* SLOOP 2.7: a sound loaded while the track's arpeggiator runs keeps it: its settings (MODE … ORDER, never written: the
 * audio ISR never sees them change) and the notes it holds (seq.c arp_keep_req: the panic of this track leaves them).
 * With the arp OFF, or the arp the old sound brought (2.7.1), a preset brings its own arp, as before */
UI_SMALL static int arp_param(uint32_t i) { return i >= P_AMODE && i <= P_AORDER; }
/* 2.7.1: is the arp that runs the sound's own, as the sound brought it (8BIT ARP, a user preset with an arp)? Then the
 * next sound replaces it with its own (most often OFF), as up to 2.6: only an arp you turned on or changed goes on.
 * (2.7 kept any running arp: after 8BIT ARP, every sound arpeggiated.) The sound loaded: t->engine (not eng_req,
 * already the new one when the ENGINE changes), t->preset, or user_of(t) */
UI_SMALL static int arp_is_sounds(const track_t *t)
{
    int16_t a[8];
    uint32_t i, k = user_of(t);
    if (k < UP_SLOTS) {
        if (up_arp_of(k, a))
            return 0;
    } else {
        const engine_t *e = ENGINES[t->engine % NENGINES];
        const preset_t *pr;
        if (t->user || !e->npresets)
            return 0;
        pr = &e->presets[t->preset % e->npresets];
        for (i = 0; i < 8u; i++)
            a[i] = (int16_t)(i < 4u && pr->arp[i] ? pr->arp[i] - 1 : TP[P_AMODE + i].def);
    }
    for (i = 0; i < 8u; i++)
        if (t->p[P_AMODE + i] != a[i])
            return 0;
    return 1;
}
UI_SMALL static void apply_preset_to(track_t *t, uint32_t pi)
{
    const engine_t *e = ENGINES[t->eng_req % NENGINES];
    uint32_t i;
    int keep_arp = t->p[P_AMODE] != 0 && !arp_is_sounds(t), kbd_hold = !t->p[P_AMODE] && t->p[P_AHOLD];   /* (2.7: KBD HOLD stays on) */
    if (is_drum(t))
        return;
    if (keep_arp)
        arp_keep_req |= (uint8_t)(1u << trk_index(t));   /* (before the panic below) */
    sound_change(t);                                  /* (2.6: what sounds fades out with the old sound, no click) */
    panic_req |= (uint8_t)(1u << trk_index(t));       /* MONO/POLY may change: release what sounds */
    t->user = 0;
    if (t == TSEL)
        sync_reload = 1;
    if (!e->npresets)
        return;
    pi %= e->npresets;
    t->preset = (uint8_t)pi;
    for (i = 0; i < P_E0; i++)                        /* the rest of the sound to its defaults: a preset */
        if (!param_kept(i) && !(keep_arp && arp_param(i)) && !(kbd_hold && i == P_AHOLD))
            t->p[i] = TP[i].def;                     /* sounds the same after any edit (not the pattern, not the mix) */
    for (i = 0; i < 8u; i++)
        t->p[P_E0 + i] = (int16_t)e->presets[pi].e[i];
    t->p[P_ATK] = e->presets[pi].env[0];
    t->p[P_DEC] = e->presets[pi].env[1];
    t->p[P_SUS] = e->presets[pi].env[2];
    t->p[P_REL] = e->presets[pi].env[3];
    t->p[P_ED_FLT] = e->presets[pi].fenv;
    t->p[P_ED_FX] = preset_trim(t->eng_req % NENGINES, pi);  /* level-matched (tools/level_presets.py) */
    t->p[P_VOICE] = PRESET_VOICE(&e->presets[pi]);   /* mono presets keep the legato feel */
    {   /* the rest of the patch: sends, arpeggiator (never a pattern: LIVE) */
        static const uint8_t FX_DEF[4] = {0, 24, 28, 36};
        const preset_t *pr = &e->presets[pi];
        for (i = 0; i < 4u; i++) {
            t->p[P_DIST + i] = (int16_t)(pr->fx[i] ? pr->fx[i] - 1 : FX_DEF[i]);
            if (!keep_arp)
                t->p[P_AMODE + i] = (int16_t)(pr->arp[i] ? pr->arp[i] - 1 : TP[P_AMODE + i].def);
        }
        preset_extras(t->p, pr);                     /* glide, pitch / LFO modulation, voice mode */
    }
    preset_x(t->p, t->eng_req % NENGINES, pi);       /* (2.6: the engine's own values) */
    fm6_track_loaded(t);                             /* FM6: the preset's patch (its PTCH) */
}

/* the engine's defaults and its first preset. With the audio IRQ off: the ISR sees the old engine with
 * its values or the new one with its own (voice.c engine_block), never one with the other's */
UI_SMALL static void set_engine_of(track_t *t, uint32_t ei)
{
    const engine_t *e;
    uint32_t i;
    if (is_drum(t))
        return;
    ei = eng_live(ei);                                /* (LIVEnPERF 1.1: never a retired engine) */
    e = ENGINES[ei];
    fm1_irq_off();
    locks_restore(t);                                 /* (a lock in force: its base first, then the new sound) */
    sound_change(t);                                  /* (2.6: the sound as it is, before anything new is written) */
    t->eng_req = (uint8_t)(ei % NENGINES);
    for (i = 0; i < 8u; i++)
        t->p[P_E0 + i] = e->edit[i].def;
    preset_x(t->p, t->eng_req, 0xFFFFu);              /* (2.6: the defaults) */
    apply_preset_to(t, 0);
    fm1_irq_on();
}

UI_SMALL static void apply_preset(uint32_t pi) { apply_preset_to(TSEL, pi); }
UI_SMALL static void set_engine(uint32_t ei) { set_engine_of(TSEL, ei); }
/* (LIVEnPERF 1.1, Jim 2026-12-11) SOUND INIT: the engine's INIT preset (2.6: wherever its table has it), else its first */
UI_SMALL static uint32_t eng_init_pi(uint32_t ei)
{
    const engine_t *e = ENGINES[eng_live(ei) % NENGINES];
    uint32_t i = e->npresets;
    while (i && !str_eq(e->presets[i - 1u].name, "INIT"))
        i--;
    return i ? i - 1u : 0u;
}
UI_SMALL static void sound_init(track_t *t)
{
    set_engine_of(t, t->eng_req);
    apply_preset_to(t, eng_init_pi(t->eng_req));
}

UI_SMALL static void track_defaults(track_t *t)
{
    uint32_t i;
    for (i = 0; i < P_E0; i++)
        t->p[i] = TP[i].def;
    track_defaults_steps(t);
}

/* switch engine (its defaults + first preset) and say so */
UI_SMALL static void select_engine(uint32_t e)
{
    if (is_drum(TSEL))
        return;
    set_engine(e);
    ui_say("ENGINE ", ENGINES[TSEL->eng_req]->name);
    ui.force = 1;
}

/* the factory presets as one list by kind (basses, keys, organs, pads, leads, plucks and bells, stabs,
 * the rest), then the used user presets: the PRESETS knob and the PRESETS page browse it. By name: an
 * engine's preset table may change order; tests/ui_pages_test.c checks every preset is here once */
enum { BK_BASS, BK_KEYS, BK_ORGAN, BK_PAD, BK_LEAD, BK_PLUCK, BK_STAB, BK_FX, BK_INIT, BK_GONE };
/* (2.7: CHIP retired) a CHIP entry and what it is now: the nearest sound of another engine (lnp_parts.c LNP_NEAR_CHIP) */
#if LNP_WAVE                      /* (after 2.7: WAVE off the FM-1: the nearest there, lnp_parts.c LNP_NEAR_WAVE) */
#define BKW(k, n, e2, n2) {k, ENGI_WAVE, n}
#else
#define BKW(k, n, e2, n2) {BK_GONE, e2, n2}
#endif
#if LNP_OPS4                      /* (2.7: OPS4 retired: J-DX7's nearest) */
#define BKO(k, n, n2) {k, ENGI_OPS4, n}
#else
#define BKO(k, n, n2) {BK_GONE, ENGI_FM6, n2}
#endif
#if LNP_CHIP
#define BKC(k, n, e2, n2) {k, ENGI_CHIP, n}
#else
#define BKC(k, n, e2, n2) {BK_GONE, e2, n2}
#endif
static const char *const BANK_KIND[] = {"BASS", "KEYS", "ORGN", "PAD", "LEAD", "PLCK", "STAB", "FX", "INIT", ""};
static const struct { uint8_t kind, e; const char *name; } BANK[] = {
    /* LIVEnPERF 1.1 (2026-12-12): this table numbers the favourites (and Program Change), kept in the settings: its
     * order is 1.0.1's, append-only. A retired engine's entry (DIGITAL, GRAIN) is BK_GONE: the nearest sound now,
     * never listed (a favourite or a PC of it gets that sound); TRIO's and LOFI's are CHIP's. The list's order:
     * bank_resolve (by kind, the INITs last) */
    {BK_BASS, 0, "808 BOOM"}, {BK_BASS, 0, "808 DIRTY"}, {BK_BASS, 0, "808 SLIDE"}, {BK_BASS, 0, "SUB BASS"},
    {BK_BASS, 0, "PLUGG BASS"}, {BK_BASS, 0, "REESE"}, {BK_BASS, 0, "WOBBLE"}, {BK_BASS, 0, "ACID SAW"},
    {BK_GONE, ENGI_FM6, "ROUND BASS"}, {BK_BASS, 2, "DIGI BASS"}, BKC(BK_BASS, "FAT BASS", 0, "SAW BASS"),
    {BK_BASS, 0, "FUNK BASS"}, {BK_BASS, 5, "WOW BASS"}, BKC(BK_BASS, "PULSE BASS", 0, "PLUGG BASS"), {BK_BASS, 4, "UP BASS"},
    {BK_BASS, 4, "DEEP BASS"}, {BK_BASS, ENGI_FM6, "ROUND BASS"}, {BK_GONE, ENGI_PHYS, "PLUCK BASS"},
    {BK_BASS, 0, "MONO BASS"}, {BK_BASS, ENGI_PHYS, "PLUCK BASS"}, BKC(BK_BASS, "TRI BASS", 0, "SUB BASS"),
    {BK_BASS, 0, "SAW BASS"}, {BK_BASS, 0, "SUB SAW"}, {BK_BASS, 2, "DIGI SUB"}, {BK_GONE, ENGI_TINE, "STAGE EP"},
    {BK_GONE, ENGI_FM6, "TINE EP"}, {BK_GONE, ENGI_TINE, "REED EP"}, {BK_GONE, ENGI_TINE, "BELL EP"},
    {BK_GONE, ENGI_TINE, "SUITCASE"}, {BK_KEYS, 4, "GRAND PNO"}, {BK_KEYS, 4, "DUSTY PNO"}, {BK_KEYS, 4, "LOFI KEYS"},
    {BK_KEYS, 2, "PHASE EP"}, {BK_GONE, ENGI_CLAV, "FUNK CLAV"}, {BK_KEYS, ENGI_FM6, "TINE EP"},
    {BK_GONE, ENGI_FM6, "TINE EP"}, {BK_ORGAN, 7, "SOUL ORGAN"}, {BK_ORGAN, 7, "GOSPEL"}, {BK_ORGAN, 7, "JAZZ ORGAN"},
    {BK_ORGAN, 7, "DIRTY B3"}, {BK_ORGAN, 7, "HOUSE ORGN"}, {BK_ORGAN, ENGI_FM6, "DRAWBARS"},
    BKC(BK_ORGAN, "ACCORDION", ENGI_REED, "MASTER ACC"), {BK_ORGAN, 7, "ROCK ORGAN"}, {BK_ORGAN, 7, "CHAPEL"},
    {BK_ORGAN, 7, "REGGAE ORG"}, {BK_PAD, 0, "WARM PAD"}, BKC(BK_PAD, "SAW PAD", ENGI_SUPERSAW, "WARM SAWS"),
    {BK_GONE, ENGI_FM6, "SOFT PAD"}, {BK_PAD, 0, "DARK STR"}, {BK_PAD, 2, "WIRE PAD"}, {BK_PAD, 0, "ATMOS PAD"},
    {BK_GONE, ENGI_SAMPLE, "LOFI KEYS"}, {BK_GONE, ENGI_PHYS, "VIBRA BAR"}, {BK_PAD, 5, "CHOIR AAH"},
    {BK_PAD, 5, "SOUL OOH"}, {BK_PAD, ENGI_FM6, "SOFT PAD"}, BKC(BK_PAD, "ENSEMBLE", ENGI_SUPERSAW, "HYPER PAD"),
    {BK_GONE, ENGI_STRINGS, "BIG STRING"}, {BK_GONE, ENGI_DCO, "PULSE HAZE"}, {BK_GONE, ENGI_PHYS, "TANPURA"},
    {BK_PAD, ENGI_PHYS, "BOWED MTL"}, {BK_PAD, ENGI_NOISE, "WIND"}, {BK_PAD, ENGI_PHYS, "CELLO BOW"},
    {BK_PAD, ENGI_PHYS, "GLASS BOWL"}, {BK_PAD, ENGI_NOISE, "OCEAN"}, {BK_PAD, 2, "PHASE PAD"}, {BK_PAD, 5, "VOX PAD"},
    {BK_GONE, ENGI_SAMPLE, "GRAND PNO"}, {BK_GONE, ENGI_SAMPLE, "HORN STAB"}, {BK_PAD, 0, "SINE PAD"},
    BKC(BK_PAD, "PULSE PAD", 0, "ATMOS PAD"), {BK_LEAD, 0, "SUPERSAW"}, {BK_LEAD, 0, "G-FUNK LD"},
    BKC(BK_LEAD, "SYNC LEAD", 0, "HARD SYNC"), BKC(BK_LEAD, "HOOVER", ENGI_SUPERSAW, "DETUNE LD"), {BK_LEAD, 5, "TALKBOX"},
    BKC(BK_LEAD, "GAME LEAD", 0, "PWM LEAD"), {BK_LEAD, 4, "LOFI FLUTE"}, {BK_GONE, ENGI_SAMPLE, "LOFI FLUTE"},
    {BK_LEAD, 0, "FAT LEAD"}, {BK_LEAD, 0, "PAN FLUTE"}, {BK_LEAD, 5, "HARMONICA"},
    {BK_LEAD, ENGI_NOISE, "NZ ARCADE"}, BKC(BK_LEAD, "WAVE LEAD", 0, "FAT LEAD"), {BK_LEAD, 2, "PHASE LEAD"},
    {BK_LEAD, 5, "ROBOT"}, {BK_LEAD, 0, "PWM LEAD"}, BKC(BK_LEAD, "SQR LEAD", 0, "PWM LEAD"), {BK_LEAD, 0, "HARD SYNC"},
    {BK_LEAD, 2, "RESO LEAD"}, {BK_PLUCK, 0, "TRAP PLUCK"}, {BK_PLUCK, 2, "DIGI HARP"},
    {BK_GONE, ENGI_FM6, "GLASS BELL"}, {BK_GONE, ENGI_FM6, "GLASS BELL"}, {BK_GONE, ENGI_FM6, "GLASS BELL"},
    {BK_GONE, ENGI_PHYS, "THUMB PNO"}, {BK_GONE, ENGI_PHYS, "MODAL BAR"}, {BK_PLUCK, 4, "VIBES"},
    BKC(BK_PLUCK, "8BIT ARP", 0, "TRAP PLUCK"), {BK_PLUCK, ENGI_FM6, "GLASS BELL"}, {BK_PLUCK, ENGI_FM6, "WOOD BARS"},
    {BK_PLUCK, ENGI_FM6, "NYLON PICK"}, {BK_GONE, ENGI_PHYS, "PHYS HARP"}, {BK_GONE, ENGI_PHYS, "STEEL PAN"},
    {BK_GONE, ENGI_PHYS, "VIBRA BAR"}, {BK_GONE, ENGI_FM6, "GLASS BELL"}, {BK_GONE, ENGI_FM6, "WOOD BARS"},
    {BK_PLUCK, ENGI_PHYS, "STR PLUCK"}, {BK_PLUCK, ENGI_PHYS, "SITAR"}, {BK_PLUCK, ENGI_PHYS, "PHYS HARP"},
    {BK_PLUCK, ENGI_PHYS, "BELL TREE"}, {BK_PLUCK, ENGI_PHYS, "MODAL BAR"}, {BK_PLUCK, ENGI_PHYS, "THUMB PNO"},
    {BK_PLUCK, ENGI_PHYS, "NYLON GTR"}, {BK_PLUCK, ENGI_PHYS, "STEEL GTR"}, {BK_PLUCK, ENGI_PHYS, "MUTED GTR"},
    {BK_PLUCK, ENGI_PHYS, "KOTO"}, {BK_PLUCK, ENGI_PHYS, "BANJO"}, {BK_PLUCK, ENGI_PHYS, "TANPURA"},
    {BK_PLUCK, ENGI_PHYS, "CHIMES"}, {BK_PLUCK, ENGI_PHYS, "BIG BELL"}, {BK_PLUCK, ENGI_PHYS, "VIBRA BAR"},
    {BK_PLUCK, ENGI_PHYS, "STEEL PAN"}, {BK_PLUCK, ENGI_PHYS, "WOOD BLOCK"}, BKC(BK_PLUCK, "1BIT BEEP", 0, "G-FUNK LD"),
    {BK_PLUCK, 2, "ICE BELL"}, {BK_GONE, ENGI_PHYS, "CHIMES"}, {BK_GONE, ENGI_FM6, "NYLON PICK"},
    BKC(BK_STAB, "MIN STAB", ENGI_SUPERSAW, "SAW STAB"), BKC(BK_STAB, "MIN7 STAB", ENGI_SUPERSAW, "SAW STAB"), BKC(BK_STAB, "RAVE STAB", ENGI_SUPERSAW, "SAW STAB"),
    BKC(BK_STAB, "DUB CHORD", ENGI_SUPERSAW, "SAW STAB"), {BK_STAB, 0, "SYN BRASS"}, {BK_STAB, 2, "DIGI BRASS"}, {BK_STAB, 4, "HORN STAB"},
    {BK_STAB, 4, "STRING STB"}, {BK_STAB, ENGI_FM6, "BRASS SECT"}, BKC(BK_STAB, "80S POLY", 0, "SYN BRASS"),
    BKC(BK_STAB, "CHIP CHORD", 0, "SYN BRASS"), BKC(BK_STAB, "POWER STAB", ENGI_SUPERSAW, "SAW STAB"), {BK_FX, 4, "SCRATCH"},
    {BK_FX, 4, "GM KIT"}, {BK_FX, ENGI_PHYS, "HAND DRUM"}, {BK_FX, ENGI_PHYS, "MEMB TOMS"},
    {BK_FX, ENGI_NOISE, "RAIN"}, {BK_FX, ENGI_NOISE, "NZ METAL"}, {BK_FX, ENGI_PHYS, "TABLA"},
    {BK_FX, ENGI_PHYS, "CONGA"}, {BK_FX, ENGI_PHYS, "TIMPANI"}, {BK_FX, ENGI_NOISE, "VINYL"},
    {BK_FX, ENGI_NOISE, "HISS"}, {BK_FX, ENGI_NOISE, "RISER"}, {BK_FX, ENGI_NOISE, "NZ SNARE"},
    {BK_FX, ENGI_NOISE, "BITCRUSH"}, {BK_FX, ENGI_NOISE, "RADIO"}, BKC(BK_FX, "CHIP NOISE", ENGI_NOISE, "NZ ARCADE"),
    /* (LIVEnPERF 1.1: the classic engines) */
    {BK_BASS, ENGI_LADDER, "THICK BASS"}, {BK_LEAD, ENGI_LADDER, "FIFTH LEAD"}, {BK_GONE, ENGI_LADDER, "FAT STAB"},
    {BK_LEAD, ENGI_POLYMOD, "SYNC SWEEP"}, {BK_STAB, ENGI_POLYMOD, "POLY BRASS"},
    {BK_KEYS, ENGI_POLYMOD, "BELL MOD"}, {BK_PAD, ENGI_POLYMOD, "CHOIR PAD"}, {BK_PAD, ENGI_DCO, "PULSE HAZE"},
    {BK_BASS, ENGI_DCO, "NASAL BASS"}, {BK_GONE, ENGI_DCO, "PULSE HAZE"}, {BK_STAB, ENGI_DCO, "HARD STAB"},
    {BK_KEYS, ENGI_DCO, "REED KEYS"}, {BK_BASS, ENGI_ACID, "ACID LINE"}, {BK_BASS, ENGI_ACID, "ACID SQR"},
    {BK_BASS, ENGI_ACID, "SQUELCH"}, {BK_PAD, ENGI_STRINGS, "STR MACH"}, {BK_PAD, ENGI_STRINGS, "BIG STRING"},
    {BK_PAD, ENGI_STRINGS, "VIOLINS 8"}, {BK_PAD, ENGI_STRINGS, "CELLO BASS"}, {BK_KEYS, ENGI_TINE, "STAGE EP"},
    {BK_KEYS, ENGI_TINE, "SUITCASE"}, {BK_KEYS, ENGI_TINE, "BARK EP"}, {BK_KEYS, ENGI_TINE, "BELL EP"},
    {BK_KEYS, ENGI_TINE, "REED EP"}, {BK_KEYS, ENGI_CLAV, "FUNK CLAV"}, {BK_KEYS, ENGI_CLAV, "BRDG CLAV"},
    {BK_KEYS, ENGI_CLAV, "QUACK CLAV"}, {BK_KEYS, ENGI_CLAV, "MUTED CLAV"},
    /* (LIVEnPERF 1.1, Jim 2026-12-11) each engine's INIT (the engine as it starts), last; FM6 has none (its slots
     * are numbered) */
    {BK_INIT, 0, "INIT"}, {BK_INIT, 2, "INIT"}, BKC(BK_INIT, "INIT", 0, "INIT"), {BK_INIT, ENGI_SAMPLE, "INIT"},
    {BK_INIT, 5, "INIT"}, {BK_INIT, 7, "INIT"}, {BK_INIT, ENGI_PHYS, "INIT"}, {BK_INIT, ENGI_NOISE, "INIT"},
    {BK_INIT, ENGI_LADDER, "INIT"}, {BK_INIT, ENGI_POLYMOD, "INIT"}, {BK_INIT, ENGI_DCO, "INIT"},
    {BK_INIT, ENGI_ACID, "INIT"}, {BK_INIT, ENGI_STRINGS, "INIT"}, {BK_INIT, ENGI_TINE, "INIT"},
    {BK_INIT, ENGI_CLAV, "INIT"},
    /* (LIVEnPERF after 1.2.3, Jim 2026-12-13: new engines, more factory sounds) appended after 1.2.3's 200; on
     * Program Change from LNP_PC_NEW, in this order (the INITs not) */
    BKO(BK_BASS, "HOUSE BASS", "ROUND BASS"), BKO(BK_BASS, "FM BASS", "ROUND BASS"), BKO(BK_BASS, "SLAP BASS", "FM SLAP"),
    BKO(BK_KEYS, "FM EP", "TINE EP"), BKO(BK_KEYS, "HOUSE PNO", "CRYSTAL EP"), BKO(BK_KEYS, "AFRO KEYS", "FM VIBES"),
    BKO(BK_STAB, "FM BRASS", "BRASS SECT"), BKO(BK_PLUCK, "TUBE BELL", "GLASS BELL"), BKO(BK_PLUCK, "MUSIC BOX", "GLASS BELL"),
    BKO(BK_PLUCK, "FM MARIMBA", "WOOD BARS"), BKO(BK_INIT, "INIT", "TINE EP"),
    /* (after 1.2.3) the classic engines' new sounds */
    {BK_BASS, ENGI_LADDER, "ACID BASS"}, {BK_BASS, ENGI_LADDER, "SNAP FUNK"}, {BK_GONE, ENGI_LADDER, "THICK BASS"},
    {BK_LEAD, ENGI_LADDER, "PROG LEAD"}, {BK_LEAD, ENGI_LADDER, "TRI LEAD"}, {BK_LEAD, ENGI_LADDER, "WHISTLE"},
    {BK_PAD, ENGI_LADDER, "SWEEP PAD"}, {BK_STAB, ENGI_LADDER, "FAT STAB"}, {BK_PAD, ENGI_POLYMOD, "POLY PAD"},
    {BK_PAD, ENGI_POLYMOD, "PWM STRING"}, {BK_PAD, ENGI_POLYMOD, "BELL HAZE"}, {BK_STAB, ENGI_POLYMOD, "SYNC BRASS"},
    {BK_BASS, ENGI_POLYMOD, "GROWL BASS"}, {BK_KEYS, ENGI_POLYMOD, "SNAP KEYS"},
    {BK_LEAD, ENGI_POLYMOD, "SWEEP LEAD"}, {BK_GONE, ENGI_DCO, "PULSE HAZE"}, {BK_PAD, ENGI_DCO, "LOW MIST"},
    {BK_GONE, ENGI_DCO, "HARD STAB"}, {BK_LEAD, ENGI_DCO, "SONG LEAD"}, {BK_GONE, ENGI_DCO, "WOOD KEYS"},
    {BK_GONE, ENGI_DCO, "NASAL BASS"}, {BK_BASS, ENGI_ACID, "ACID DEEP"}, {BK_BASS, ENGI_ACID, "ACID HARD"},
    {BK_BASS, ENGI_ACID, "ACID SOFT"}, {BK_LEAD, ENGI_ACID, "ACID LEAD"}, {BK_BASS, ENGI_ACID, "RUBBER SQR"},
    {BK_BASS, ENGI_ACID, "DUB ACID"}, {BK_PLUCK, ENGI_ACID, "ACID PLUCK"}, {BK_BASS, ENGI_ACID, "TECHNO BAS"},
    {BK_PAD, ENGI_STRINGS, "SLOW STR"}, {BK_PAD, ENGI_STRINGS, "DISCO STR"}, {BK_PAD, ENGI_STRINGS, "SOFT STR"},
    {BK_PAD, ENGI_STRINGS, "70S STRING"}, {BK_PAD, ENGI_STRINGS, "LOW STRING"}, {BK_PAD, ENGI_STRINGS, "SWELL STR"},
    {BK_PAD, ENGI_STRINGS, "BRIGHT STR"}, {BK_KEYS, ENGI_TINE, "DARK EP"}, {BK_KEYS, ENGI_TINE, "TREM EP"},
    {BK_KEYS, ENGI_TINE, "BALLAD EP"}, {BK_KEYS, ENGI_TINE, "CHORUS EP"}, {BK_KEYS, ENGI_TINE, "FUNKY REED"},
    {BK_KEYS, ENGI_TINE, "SOFT REED"}, {BK_KEYS, ENGI_CLAV, "WAH CLAV"}, {BK_KEYS, ENGI_CLAV, "SOFT CLAV"},
    {BK_KEYS, ENGI_CLAV, "DIRTY CLAV"}, {BK_PLUCK, ENGI_CLAV, "PLUCK CLAV"}, {BK_KEYS, ENGI_CLAV, "BRIGHT CLV"},
    {BK_KEYS, ENGI_CLAV, "PHASE CLAV"}, {BK_BASS, ENGI_CLAV, "CLAV BASS"},
#if FELUCCA_SLICE
    {BK_FX, ENGI_SLICE, "BREAK 16"}, {BK_FX, ENGI_SLICE, "CHOP 8"}, {BK_FX, ENGI_SLICE, "REVERSE"},
    {BK_FX, ENGI_SLICE, "USR SLICE"}, {BK_FX, ENGI_SLICE, "BREAK KIT"}, {BK_FX, ENGI_SLICE, "HALF TIME"},
    {BK_FX, ENGI_SLICE, "JUNGLE"}, {BK_FX, ENGI_SLICE, "STUTTER"}, {BK_FX, ENGI_SLICE, "LOFI BREAK"},
    {BK_FX, ENGI_SLICE, "DUB BREAK"}, {BK_INIT, ENGI_SLICE, "INIT"},
#endif
#if LNP_FISA                                         /* (2.6: J-FISA's, at their places: the favourites and Program Change keep them) */
    {BK_ORGAN, ENGI_FISA, "COMBO ORG"}, {BK_ORGAN, ENGI_FISA, "GARAGE ORG"}, {BK_ORGAN, ENGI_FISA, "SKA ORGAN"},
    {BK_ORGAN, ENGI_FISA, "SURF ORGAN"}, {BK_ORGAN, ENGI_FISA, "PSYCH ORG"}, {BK_ORGAN, ENGI_FISA, "60S COMBO"}, {BK_BASS, ENGI_FISA, "COMBO BASS"},
#else
    {BK_ORGAN, 7, "COMBO ORG"}, {BK_ORGAN, 7, "GARAGE ORG"}, {BK_ORGAN, 7, "SKA ORGAN"},
    {BK_ORGAN, 7, "SURF ORGAN"}, {BK_ORGAN, 7, "PSYCH ORG"}, {BK_ORGAN, 7, "60S COMBO"}, {BK_BASS, 7, "COMBO BASS"},
#endif
    BKW(BK_PAD, "WAVE PAD", 2, "PHASE PAD"), BKW(BK_PLUCK, "DIGI BELL", ENGI_LA, "DREAM BELL"), BKW(BK_LEAD, "SYNC WAVE", 2, "RESO LEAD"),
    BKW(BK_PAD, "CHOIR WAVE", ENGI_LA, "VOX PAD"), BKW(BK_PAD, "VECTOR PAD", 2, "RESO PAD"), BKW(BK_BASS, "RESO BASS", 2, "DIGI BASS"),
    BKW(BK_KEYS, "DIGI KEYS", ENGI_LA, "GLASS KEYS"), BKW(BK_PAD, "SLOW PWM", ENGI_DCO, "SLOW DAWN"), BKW(BK_PLUCK, "GLASS WAVE", 2, "ICE BELL"),
    BKW(BK_INIT, "INIT", 2, "INIT"),
    {BK_LEAD, ENGI_SUPERSAW, "TRANCE LD"}, {BK_PLUCK, ENGI_SUPERSAW, "EDM PLUCK"}, {BK_PAD, ENGI_SUPERSAW, "HYPER PAD"},
    {BK_LEAD, ENGI_SUPERSAW, "ANTHEM"}, {BK_STAB, ENGI_SUPERSAW, "SAW STAB"}, {BK_BASS, ENGI_SUPERSAW, "SUPER BASS"},
    {BK_LEAD, ENGI_SUPERSAW, "DETUNE LD"}, {BK_PAD, ENGI_SUPERSAW, "WARM SAWS"}, {BK_INIT, ENGI_SUPERSAW, "INIT"},
    /* (after 1.3, Jim 2026-12-13: lot B) */
    {BK_PAD, ENGI_LA, "DREAM BELL"}, {BK_PAD, ENGI_LA, "BELL PAD"}, {BK_PAD, ENGI_LA, "BREATH PAD"},
    {BK_PLUCK, ENGI_LA, "MALLET KEY"}, {BK_PLUCK, ENGI_LA, "PICK STRNG"}, {BK_KEYS, ENGI_LA, "DIGI PIANO"},
    {BK_BASS, ENGI_LA, "THUMB BASS"}, {BK_PAD, ENGI_LA, "BOW STRING"}, {BK_PAD, ENGI_LA, "VOX PAD"},
    {BK_KEYS, ENGI_LA, "GLASS KEYS"}, {BK_INIT, ENGI_LA, "INIT"},
    {BK_KEYS, ENGI_REED, "CUMBIA ACC"}, {BK_KEYS, ENGI_REED, "MUSETTE"}, {BK_KEYS, ENGI_REED, "MASTER ACC"},
    {BK_KEYS, ENGI_REED, "BANDONEON"}, {BK_KEYS, ENGI_REED, "TANGO BAND"}, {BK_LEAD, ENGI_REED, "BLUES HARP"},
    {BK_LEAD, ENGI_REED, "FOLK HARP"}, {BK_LEAD, ENGI_REED, "CLARINET"}, {BK_BASS, ENGI_REED, "BASSOON"},
    {BK_KEYS, ENGI_REED, "SHAKE ACC"}, {BK_ORGAN, ENGI_REED, "REED ORGAN"}, {BK_INIT, ENGI_REED, "INIT"},
    {BK_STAB, ENGI_BLADE, "DUAL BRASS"}, {BK_PAD, ENGI_BLADE, "DARK SWEEP"}, {BK_PAD, ENGI_BLADE, "BRASS RISE"},
    {BK_PAD, ENGI_BLADE, "DUAL STRNG"}, {BK_GONE, ENGI_BLADE, "DUAL BRASS"}, {BK_PAD, ENGI_BLADE, "GLASS PAD"},
    {BK_LEAD, ENGI_BLADE, "TOUCH LEAD"}, {BK_GONE, ENGI_BLADE, "DUAL BRASS"}, {BK_INIT, ENGI_BLADE, "INIT"},
    /* (2.6) J-B3's and J-FISA's from the J Edition */
    {BK_ORGAN, 7, "FULL ORGAN"}, {BK_ORGAN, 7, "SOFT FLUTE"}, {BK_ORGAN, 7, "SLOW PERC"}, {BK_BASS, 7, "ORGAN BASS"},
    {BK_ORGAN, 7, "GRIT ORGAN"},
#if LNP_FISA
    {BK_ORGAN, ENGI_FISA, "MELLOW TAB"}, {BK_ORGAN, ENGI_FISA, "FULL COMBO"}, {BK_LEAD, ENGI_FISA, "SOLO REED"},
    {BK_ORGAN, ENGI_FISA, "TREM ORGAN"}, {BK_ORGAN, ENGI_FISA, "FUZZ ORGAN"}, {BK_ORGAN, ENGI_FISA, "SPY THEME"},
    {BK_ORGAN, ENGI_FISA, "TEX MEX"}, {BK_ORGAN, ENGI_FISA, "CARNIVAL"}, {BK_INIT, ENGI_FISA, "INIT"},
#endif
    /* (2.6) J-106's new ones */
    {BK_FX, ENGI_DCO, "STATIC SEA"},
#if LNP_JU8                                          /* (2.6) */
    {BK_PAD, ENGI_JU8, "STRINGS"}, {BK_LEAD, ENGI_JU8, "SAW LEAD"}, {BK_KEYS, ENGI_JU8, "E-PIANO"},
    {BK_STAB, ENGI_JU8, "STAB BRASS"}, {BK_BASS, ENGI_JU8, "SYNC BASS"}, {BK_ORGAN, ENGI_JU8, "ORGAN"},
    {BK_BASS, ENGI_JU8, "XMOD BASS"}, {BK_PLUCK, ENGI_JU8, "PIZZICATO"}, {BK_PAD, ENGI_JU8, "SLOW SWEEP"},
    {BK_PLUCK, ENGI_JU8, "MALLETS"}, {BK_LEAD, ENGI_JU8, "RESO TOP"}, {BK_LEAD, ENGI_JU8, "SQUARE LD"},
    {BK_PLUCK, ENGI_JU8, "TUBULAR"}, {BK_KEYS, ENGI_JU8, "HARPSI"}, {BK_KEYS, ENGI_JU8, "SOFT KEYS"},
    {BK_PAD, ENGI_JU8, "VELVET PAD"}, {BK_INIT, ENGI_JU8, "INIT"},
#endif
#if LNP_CUERPO                                       /* (2.1 prototype) REZO, last: the entries before keep their places */
    {BK_PLUCK, ENGI_CUERPO, "SHORT HARP"}, {BK_PLUCK, ENGI_CUERPO, "PSALTERY"}, {BK_PAD, ENGI_CUERPO, "BOWED STR"},
    {BK_PAD, ENGI_CUERPO, "AEOLIAN"}, {BK_PLUCK, ENGI_CUERPO, "MARIMBA LO"}, {BK_LEAD, ENGI_CUERPO, "QUENA"},
    {BK_LEAD, ENGI_CUERPO, "REED PIPE"}, {BK_PLUCK, ENGI_CUERPO, "HARP BELL"}, {BK_KEYS, ENGI_CUERPO, "VIBES"},
    {BK_PLUCK, ENGI_CUERPO, "BELL"}, {BK_PLUCK, ENGI_CUERPO, "WOOD BAR"}, {BK_FX, ENGI_CUERPO, "SAW BLADE"},
    {BK_PAD, ENGI_CUERPO, "GLASS HARM"}, {BK_PLUCK, ENGI_CUERPO, "SLIT DRUM"}, {BK_BASS, ENGI_CUERPO, "BOX BASS"},
    {BK_INIT, ENGI_CUERPO, "INIT"},
#endif
#if LNP_OBX                                          /* (2.6) J-OBX */
    {BK_STAB, ENGI_OBX, "ARENA BRS"}, {BK_PAD, ENGI_OBX, "POLY STRGS"}, {BK_BASS, ENGI_OBX, "PICK BASS"},
    {BK_PAD, ENGI_OBX, "OPEN SWEEP"}, {BK_BASS, ENGI_OBX, "SPLIT BASS"}, {BK_PLUCK, ENGI_OBX, "BELL TONES"},
    {BK_LEAD, ENGI_OBX, "LOW SQUARE"}, {BK_KEYS, ENGI_OBX, "MELLOW KEY"}, {BK_PAD, ENGI_OBX, "SHINE PAD"},
    {BK_PAD, ENGI_OBX, "WIND PAD"}, {BK_LEAD, ENGI_OBX, "SYNC CUT"}, {BK_FX, ENGI_OBX, "RANDOM"},
    {BK_ORGAN, ENGI_OBX, "ORGAN TONE"}, {BK_BASS, ENGI_OBX, "BIG BASS"}, {BK_STAB, ENGI_OBX, "ARENA STAB"},
    {BK_LEAD, ENGI_OBX, "UNI LEAD"}, {BK_INIT, ENGI_OBX, "INIT"},
#endif
    /* (2.6) J-PRO, from the J Edition */
    {BK_LEAD, ENGI_POLYMOD, "SCREAM"},
    {BK_PLUCK, ENGI_POLYMOD, "SHARD BELL"},
    /* (2.6) J-C80's new ones */
    {BK_PLUCK, ENGI_BLADE, "SOFT BELLS"}, {BK_PLUCK, ENGI_BLADE, "PLUCK HARP"},
    {BK_FX, ENGI_BLADE, "RISE TIDE"},
    /* (2.6) the J Edition's sounds */
    /* 2.6: J-CZ1's from the J Edition */
    {BK_KEYS, 2, "WIRE KEYS"}, {BK_ORGAN, 2, "DIGI ORGAN"}, {BK_LEAD, 2, "HOLLOW LD"},
    {BK_FX, 2, "RESO SWEEP"},
    /* 2.6: J-DX7's new ones */
    {BK_KEYS, ENGI_FM6, "CRYSTAL EP"}, {BK_BASS, ENGI_FM6, "FM SLAP"}, {BK_BASS, ENGI_FM6, "FRETLESS"},
    {BK_PLUCK, ENGI_FM6, "FM VIBES"}, {BK_PLUCK, ENGI_FM6, "STEEL DRUM"}, {BK_LEAD, ENGI_FM6, "FLUTE"},
    {BK_LEAD, ENGI_FM6, "FM HARP"}, {BK_PAD, ENGI_FM6, "FM CHOIR"},
    /* (2.6) DCO, the list of 96 */
    {BK_LEAD, ENGI_DCO, "OWL LEAD"},
    /* (2.6) PHASE, the list of 96 */
    {BK_PAD, 2, "RESO PAD"}, {BK_KEYS, 2, "BRITE KEYS"},
    /* (2.6) POLYMOD, the list of 96 */
    {BK_LEAD, ENGI_POLYMOD, "80S SYNC"},
    /* (2.6) BLADE, the list of 96 */
    {BK_KEYS, ENGI_BLADE, "CHIME KEYS"}, {BK_LEAD, ENGI_BLADE, "SINE LEAD"},
    /* (2.6) Jim's list of 104 */
    {BK_BASS, ENGI_POLYMOD, "QUACK BASS"}, {BK_STAB, ENGI_POLYMOD, "WAH CHORD"}, {BK_ORGAN, ENGI_DCO, "PIPE TONE"},
    {BK_BASS, ENGI_BLADE, "FILM BASS"}, {BK_PAD, ENGI_BLADE, "AIR CHOIR"},
    {BK_PLUCK, ENGI_LADDER, "TINE BELL"}, {BK_KEYS, ENGI_DCO, "WOOD KEYS"},   /* (their places give a sound */
    {BK_PAD, ENGI_LADDER, "HOLLOW PAD"}, {BK_PAD, ENGI_DCO, "PALE AIR"}, {BK_PAD, ENGI_DCO, "SLOW DAWN"},   /* of 2.5's kind there) */
    {BK_PLUCK, ENGI_DCO, "RAIN PLUCK"}, {BK_KEYS, ENGI_BLADE, "DUAL PIANO"}, {BK_PAD, ENGI_BLADE, "PWM ENS"},
    {BK_PLUCK, ENGI_DCO, "DRY PLUCK"},                  /* (its place is 2.5's PLUCK KEYS: a KEYS sound) */
    /* (2.7) J-CZ1's forty of the instrument's own */
    {BK_STAB, 2, "SYNBRASS 1"}, {BK_STAB, 2, "SYNBRASS 2"}, {BK_STAB, 2, "SYNBRASS 3"}, {BK_PAD, 2, "STRINGS 1"},
    {BK_PAD, 2, "STRINGS 2"}, {BK_PAD, 2, "SYN STRING"}, {BK_PAD, 2, "CELLO"}, {BK_PAD, 2, "VOICE 1"},
    {BK_PAD, 2, "VOICE 2"}, {BK_PAD, 2, "GLASS HARM"}, {BK_PAD, 2, "FANTASY"}, {BK_ORGAN, 2, "SOFT ORGAN"},
    {BK_ORGAN, 2, "E.ORGAN 1"}, {BK_ORGAN, 2, "E.ORGAN 2"}, {BK_ORGAN, 2, "PIPE ORGAN"}, {BK_ORGAN, 2, "SYN ORGAN"},
    {BK_KEYS, 2, "PIANO"}, {BK_KEYS, 2, "FANTA PNO1"}, {BK_KEYS, 2, "FANTA PNO2"}, {BK_KEYS, 2, "HARPSICHRD"},
    {BK_KEYS, 2, "FUNKY CLAV"}, {BK_KEYS, 2, "SYN CLAV 1"}, {BK_KEYS, 2, "SYN CLAV 2"}, {BK_LEAD, 2, "TRUMPET"},
    {BK_LEAD, 2, "SAXOPHONE"}, {BK_LEAD, 2, "BLUES HARP"}, {BK_LEAD, 2, "70S SYNTH"}, {BK_BASS, 2, "WOOD BASS"},
    {BK_BASS, 2, "E.BASS"}, {BK_BASS, 2, "SYN BASS 1"}, {BK_BASS, 2, "SYN BASS 2"}, {BK_PLUCK, 2, "BELL-LYRA"},
    {BK_PLUCK, 2, "GUITAR"}, {BK_PLUCK, 2, "E.GUITAR"}, {BK_PLUCK, 2, "SITAR"}, {BK_PLUCK, 2, "SYNTH KOTO"},
    {BK_PLUCK, 2, "MUSIC BOX"}, {BK_PLUCK, 2, "GLASS"}, {BK_PLUCK, 2, "STEEL DRUM"}, {BK_PLUCK, 2, "SYNTH HARP"},
};
#define NBANK (sizeof BANK / sizeof BANK[0])
#define NINIT 15u                                    /* (LIVEnPERF 1.1) the INIT entries at the end of 1.2.3's BANK */
#define NOLD 200u                                    /* (after 1.2.3) 1.2.3's BANK: Program Change 0 .. NBASE - 1 */
#define NBASE (NOLD - NINIT)
#define LNP_PC_NEW 512u                              /* (after 1.2.3) Program Change of the entries after NOLD: bank 4 */
#define BANK_NONE 0xFFFFu
_Static_assert(NBANK < BANK_NONE && NBANK >= NOLD, "BANK: a 16-bit index");
static uint8_t bank_pi[NBANK];                       /* the preset index of each entry in its engine */
static uint16_t bank_list[NBANK];                    /* (LIVEnPERF 1.1) the list's order: BANK indices */
static uint16_t bank_pos[NBANK];                     /* BANK index -> list place (a GONE one: its sound's) */
static uint16_t bank_n;                              /* the list's length */
static uint8_t bank_ready;
UI_SMALL static void bank_resolve(void)
{
    uint32_t i, k, j;
    for (i = 0; i < NBANK; i++) {
        const engine_t *e = ENGINES[BANK[i].e % NENGINES];
        bank_pi[i] = 0xFF;
        bank_pos[i] = BANK_NONE;
        for (k = 0; k < e->npresets; k++)
            if (str_eq(e->presets[k].name, BANK[i].name))
                bank_pi[i] = (uint8_t)k;
    }
    bank_n = 0;                                      /* by kind, the INITs last (Jim 2026-12-23; 1.1: first); in a kind, */
    for (j = 0; j <= BK_INIT; j++)                   /* by engine (engines.c ENG_ORDER), each one's in BANK's order */
        for (k = 0; k < NORDER; k++)
            for (i = 0; i < NBANK; i++)
                if (BANK[i].kind == j && BANK[i].e == ENG_ORDER[k] && bank_pi[i] != 0xFF)
                    bank_pos[i] = bank_n, bank_list[bank_n++] = (uint16_t)i;
    for (i = 0; i < NBANK; i++)                      /* a GONE entry: the listed one of its sound */
        if (BANK[i].kind == BK_GONE)
            for (j = 0; j < NBANK; j++)
                if (BANK[j].kind != BK_GONE && BANK[j].e == BANK[i].e && bank_pi[j] == bank_pi[i])
                    bank_pos[i] = bank_pos[j];
    bank_ready = 1;
}
UI_SMALL static uint32_t base_pos(uint32_t *total)            /* list index of the selected track's preset (no favourites) */
{
    uint32_t i, cur = 0;
    if (!bank_ready)
        bank_resolve();
    for (i = bank_n; i--;)                               /* (2.6) one not listed (eight sounds of 2.5's, kept for */
        if (BANK[bank_list[i]].e == TSEL->eng_req)       /* the banks that have them): its engine's first */
            cur = i;
    for (i = 0; i < bank_n; i++)
        if (BANK[bank_list[i]].e == TSEL->eng_req && bank_pi[bank_list[i]] == TSEL->preset)
            cur = i;
    if (user_of(TSEL) < UP_SLOTS)
        cur = bank_n + up_rank(user_of(TSEL));
    *total = bank_n + up_count();
    return cur;
}

/* list index n (< total) -> engine, *k its preset; NENGINES = user preset, *k its slot (no favourites) */
UI_SMALL static uint32_t base_at(uint32_t n, uint32_t *k)
{
    if (!bank_ready)
        bank_resolve();
    if (n >= bank_n) {
        *k = up_nth(n - bank_n);
        return NENGINES;
    }
    n = bank_list[n];
    *k = bank_pi[n];
    return BANK[n].e;
}
UI_SMALL static const char *base_kind(uint32_t n) { return n < bank_n ? BANK_KIND[BANK[bank_list[n]].kind] : "USER"; }

/* SLOOP 2.7: favourites (PRESETS page, KNOB 4): up to 16 sounds at the top of the PRESETS list, kept in the FM-1's
 * settings (project.c, the settings' side record). An entry: a factory sound, its BANK index; a user preset, FAV_USER |
 * its slot (an erased one is left out of the list). Program Change keeps the list without them (pc_poll) */
#define FAV_N 16u
#define FAV_NONE 0xFFFFu
#define FAV_USER 0x8000u
static uint16_t fav[FAV_N] = {FAV_NONE, FAV_NONE, FAV_NONE, FAV_NONE, FAV_NONE, FAV_NONE, FAV_NONE, FAV_NONE,
                              FAV_NONE, FAV_NONE, FAV_NONE, FAV_NONE, FAV_NONE, FAV_NONE, FAV_NONE, FAV_NONE};
static uint8_t fav_dirty;                            /* changed since the settings were written */
static int8_t fav_at = -1;                           /* the favourite the selected track's sound was loaded from */
UI_SMALL static uint32_t fav_list(uint32_t *b)                /* the favourites as base list indices, in order */
{
    uint32_t i, n = 0;
    if (!bank_ready)
        bank_resolve();
    for (i = 0; i < FAV_N; i++) {
        uint32_t f = fav[i];
        if (f == FAV_NONE)
            continue;
        if (f & FAV_USER) {
            if (!up_used(f & 0x7FFFu))                     /* (LIVEnPERF 1.4.1: slots past 255) */
                continue;
            b[n++] = bank_n + up_rank(f & 0x7FFFu);
        } else if (f < NBANK && bank_pos[f] != BANK_NONE) {   /* (1.1: a GONE one, its sound now) */
            b[n++] = bank_pos[f];
        }
    }
    return n;
}
UI_SMALL static uint32_t fav_key(void)                        /* the selected track's sound as a favourite entry */
{
    uint32_t i;
    if (!bank_ready)
        bank_resolve();
    if (user_of(TSEL) < UP_SLOTS)
        return FAV_USER | user_of(TSEL);
    for (i = 0; i < NBANK; i++)
        if (BANK[i].kind != BK_GONE && BANK[i].e == TSEL->eng_req && bank_pi[i] == TSEL->preset)
            return i;
    return FAV_NONE;
}
UI_SMALL static int fav_same(uint32_t f, uint32_t key)       /* (1.1: a GONE entry is its sound's) */
{
    return f == key || (f < NBANK && key < NBANK && bank_pos[f] != BANK_NONE && bank_pos[f] == bank_pos[key]);
}
UI_SMALL static int fav_has(uint32_t key)
{
    uint32_t i;
    for (i = 0; i < FAV_N; i++)
        if (key != FAV_NONE && fav_same(fav[i], key))
            return 1;
    return 0;
}
UI_SMALL static void fav_toggle(int add)                      /* KNOB 4 on the PRESETS page: right adds, left removes */
{
    uint32_t key = fav_key(), i;
    if (key == FAV_NONE || is_drum(TSEL))
        return;
    if (add) {
        if (fav_has(key)) {
            ui_message("FAV: ALREADY");
            return;
        }
        for (i = 0; i < FAV_N && fav[i] != FAV_NONE; i++)
            ;
        if (i == FAV_N) {
            ui_message("FAVS FULL (16)");
            return;
        }
        fav[i] = (uint16_t)key;
        ui_message("FAV ADDED");
    } else {
        for (i = 0; i < FAV_N && !fav_same(fav[i], key); i++)
            ;
        if (i == FAV_N)
            return;
        for (; i + 1u < FAV_N; i++)                  /* (the order kept) */
            fav[i] = fav[i + 1u];
        fav[FAV_N - 1u] = FAV_NONE;
        fav_at = -1;
        ui_message("FAV REMOVED");
    }
    fav_dirty = 1;
    ui.force = 1;
}
/* (2.7) the settings' side record: the theme (40 bytes, zero: none), then the favourites (ui.c fav) with a magic and a
 * CRC. A 2.7 beta wrote the theme alone (the rest erased: no favourites); an older SLOOP never reads it */
#define FAVS_MAGIC 0x31564146u                      /* "FAV1" */
typedef struct {
    theme_t th;
    uint32_t fmagic;
    uint16_t fav[FAV_N];
    uint32_t fcrc;
    uint8_t vel[4];                                  /* (LIVEnPERF 1.1) GLO > VELO (lnp_vel.h vel_put) */
    uint8_t lnx[4];                                  /* (LIVEnPERF 1.1) GLO > SETUP NAMES (lnp_names.h lnx_put) */
    uint8_t vel2[VEL2_LEN];                          /* (LIVEnPERF 1.2) VELO's curve per engine (lnp_vel.h vel_put2) */
} side_rec_t;
/* (LIVEnPERF 2.5, the player's report) the side record's last three bytes (lnp_vel.h VEL2_VOL): the SMK-37's volume / 4,
 * 0xA0 | the last bank + 1 (0 none), their sum's complement. 2.4 and before do not read them, and write zeros there: the
 * volume at 724, the set's first bank, as they start.
 * The volume: the knob is endless, it started at 724 of 1023 at every power-on. Never a unit that starts mute: under 10 %
 * it is not kept (turned down before the power-off), and under 25 % (-24 dB) it is kept as 25 %, so a slow turn down that
 * rests on its way leaves no whisper either.
 * The bank (Jim 2026-12-22): a power-on in rehearsal comes back to the bank played last, not the set's first (lnp_song.c
 * lnp_boot; taken 4 s after it is loaded, lnp_midi.c). SHOW writes nothing: it starts on the set's first, as before */
#define VOL_MK 0xA0u                                     /* (2.5's: no place, its check the whole third byte) */
#define VOL_MK2 0xC0u                                    /* (2.6, Jim 2026-12-22: the preset too: its place in the bank, */
#define VOL_CK(b) (((b)[0] + (b)[1] + ((b)[0] >> 4) + ((b)[1] >> 4) + 3u * ((b)[2] >> 4) + 5u) & 15u)   /* the third's
                                                          * high half; the check its low one) */
#define VOL_MIN 102
#define VOL_LOW 256
static int16_t vol_kept = 724;                           /* as the flash has it (to 4) */
static uint8_t bank_last, bank_kept;                     /* the last bank + 1; as the flash has it */
static uint8_t place_last, place_kept = 0xFFu;           /* the preset's place there, 0..15; as the flash has it (0xFF: none) */
#if BOARD_SMK37
#define VOL_NOW smk_master
#else
#define VOL_NOW 724
#endif
UI_SMALL static void vol_put(uint8_t *b, int32_t v)
{
    v = v < VOL_MIN ? vol_kept : v < VOL_LOW ? VOL_LOW : v;
    b[0] = (uint8_t)(v >> 2), b[1] = (uint8_t)(VOL_MK2 | (bank_last & 31u)), b[2] = (uint8_t)(place_last << 4);
    b[2] |= (uint8_t)VOL_CK(b);
}
UI_SMALL static void vol_take(const uint8_t *b, uint32_t boot)   /* boot: read back at power-on; else just written */
{
    int32_t v = b[0] << 2 | b[0] >> 6;
    int old = (b[1] & 0xE0u) == VOL_MK && b[2] == (uint8_t)~(b[0] + b[1]);
    if ((!old && ((b[1] & 0xE0u) != VOL_MK2 || (b[2] & 15u) != VOL_CK(b))) || v < VOL_LOW)
        return;
    vol_kept = (int16_t)v, bank_kept = b[1] & 31u, place_kept = old ? 0xFFu : b[2] >> 4;
    if (!boot)
        return;
    bank_last = bank_kept;
#if BOARD_SMK37
    smk_master = v;
#endif
}
/* the volume turned, and still for 1.5 s, or another bank: written with the settings when quiet (project.c
 * sections_flush) */
UI_SMALL static uint32_t vol_poll(void)
{
#if BOARD_SMK37
    static int32_t at = -1;
    static uint32_t t0;
    if (smk_master != at)
        at = smk_master, t0 = fm1_ms;
    if (at >= VOL_MIN && (at < VOL_LOW ? VOL_LOW : at) >> 2 != vol_kept >> 2 && fm1_ms - t0 >= 1500u)
        return 1;
#endif
    return bank_last != bank_kept || (bank_last && place_last != place_kept);
}
UI_SMALL static void side_fill(side_rec_t *r)                /* what the settings' side record holds now */
{
    memset(r, 0, sizeof *r);
    if (theme_valid)
        r->th = theme;
    r->fmagic = FAVS_MAGIC;
    memcpy(r->fav, fav, sizeof fav);
    r->fcrc = st_crc32(&r->fmagic, 4u + sizeof r->fav);
    vel_put(r->vel);
    lnx_put(r->lnx);
    vel_put2(r->vel2);
    vol_put(r->vel2 + VEL2_VOL, VOL_NOW);            /* (LIVEnPERF 2.5: with the last bank) */
}
UI_SMALL static void side_take(side_rec_t *r)                /* a side record read back: what checks out (theme, favourites) */
{
    if (theme_check(&r->th)) {
        theme = r->th;
        theme_valid = 1;
    }
    if (r->fmagic == FAVS_MAGIC && r->fcrc == st_crc32(&r->fmagic, 4u + sizeof r->fav))
        memcpy(fav, r->fav, sizeof fav);
    (void)vel_take(r->vel);                          /* (LIVEnPERF 1.1: an older record has none) */
    lnx_take(r->lnx);
    (void)vel_take2(r->vel2);                        /* (LIVEnPERF 1.2: the curves per engine, over 1.1's one) */
    vol_take(r->vel2 + VEL2_VOL, 1);                 /* (LIVEnPERF 2.5) */
}
/* the PRESETS list: the favourites, then every factory sound by kind, then the user presets */
UI_SMALL static uint32_t preset_pos(uint32_t *total)
{
    uint32_t b[FAV_N], nf = fav_list(b), cur = base_pos(total);
    *total += nf;
    if (fav_at >= 0 && (uint32_t)fav_at < nf && b[fav_at] == cur)
        return (uint32_t)fav_at;
    return nf + cur;
}
UI_SMALL static uint32_t preset_at(uint32_t n, uint32_t *k)
{
    uint32_t b[FAV_N], nf = fav_list(b);
    return base_at(n < nf ? b[n] : n - nf, k);
}
UI_SMALL static const char *preset_kind(uint32_t n)
{
    uint32_t b[FAV_N], nf = fav_list(b);
    return n < nf ? "FAV" : base_kind(n - nf);
}

/* list index n into track t (2.6: MIDI Program Change, any track); 0 done, 1 no such sound */
UI_SMALL static int preset_go_to(track_t *t, uint32_t n)
{
    uint32_t k, total, e;
    if (is_drum(t))
        return 1;
    if (!bank_ready)
        bank_resolve();
    total = NBASE + up_count();                      /* (LIVEnPERF 1.1: the INITs are not on Program Change) */
    if (n >= LNP_PC_NEW) {                           /* (after 1.2.3) the entries after 1.2.3's, the INITs left out */
        for (k = NOLD; k < NBANK; k++)
            if (BANK[k].kind != BK_INIT && n-- == LNP_PC_NEW)
                break;
        if (k >= NBANK || bank_pi[k] == 0xFF)
            return 1;
        n = k;
        e = BANK[n].e, k = bank_pi[n];
        goto load;
    }
    if (n >= total)
        return 1;
    if (n < NBASE) {                                 /* (1.1) a factory sound: BANK's number, 1.0.1's (GONE: its sound) */
        if (bank_pi[n] == 0xFF)
            return 1;
        e = BANK[n].e, k = bank_pi[n];
    } else {
        e = NENGINES, k = up_nth(n - NBASE);
    }
load:
    if (e == NENGINES)
        return up_load_to(t, k);
    if (e != t->eng_req)
        set_engine_of(t, e);
    apply_preset_to(t, k);
    ui.force = 1;
    return 0;
}
/* MIDI Program Change (2.6, after Felucca 1.5.1, PR #179 by @renebohne): seq.c queues it per track (the track its
 * channel plays, GLO > MIDI); here, in the main loop (a flash read, a sound loaded): a synth track takes the n-th sound
 * of the PRESETS list (0 the first factory sound, the user presets after the factory ones), the drum track kit n. A
 * number past the end does nothing (no wrap).
 * (2.7.2) a Program Change is only 7 bits (0..127), too few for the whole list (the factory sounds plus the user
 * presets). Bank Select (CC 0) before it extends the reach: bank 0 the sounds 0..127, bank 1 the sounds 128..255 (the
 * rest of the factory list, then the user presets), and PC_USER_BANK the user presets straight (PC n = user preset n).
 * Bank 0 and no CC 0 are the old behaviour. The drum track ignores the bank (one GM kit). */
#define PC_USER_BANK 8u
UI_SMALL static void pc_poll(void)
{
    uint32_t i;
    for (i = 0; i < NTRK; i++) {
        uint32_t r = pc_req[i], n, bank = pc_bank[i];
        char b[12];
        if (!r)
            continue;
        pc_req[i] = 0;
        n = r - 1u;
        if (is_drum(&trk[i])) {
            if (n >= DRUM_KITS || LNP_KIT_OFF(n) || (n >= DRUM_UKT && !lnp_ukt_at(n - DRUM_UKT)))   /* (LIVEnPERF 2.5) */
                continue;
            trk[i].p[P_E0] = (int16_t)n;
            if (&trk[i] == TSEL)
                sync_reload = 1;
        } else if (bank == PC_USER_BANK) {           /* (2.7.2) user presets straight: PC n = user slot n (0..31) */
            if (up_load_to(&trk[i], n))              /* (an empty slot or past the end: nothing; after 2.8.3: it
                                                      * read the result the wrong way round: "PROG n" for an empty
                                                      * slot, no message for a preset loaded) */
                continue;
        } else {                                     /* (2.7.2) linear: bank 0 the sounds 0..127, bank 1 128..255 */
            n = bank * 128u + (r - 1u);
            if (preset_go_to(&trk[i], n))
                continue;
        }
        str_cpy(b, "T1 PROG ", sizeof b);
        b[1] = (char)('1' + i);
        fmt_int(b + 8, (int32_t)n);
        ui_message(b);
        ui.force = 1;
    }
}
UI_SMALL static void preset_go(uint32_t n)                    /* load list index n into the selected track */
{
    uint32_t k, e = preset_at(n, &k), b[FAV_N];
    if (is_drum(TSEL))
        return;                                      /* one GM kit: nothing to browse */
    fav_at = (int8_t)(n < fav_list(b) ? (int32_t)n : -1);
    if (e == NENGINES) {
        up_load(k);
        return;
    }
    if (e != TSEL->eng_req)
        select_engine(e);
    apply_preset(k);
    ui.force = 1;
}

/* HOME: what KNOB k edits: the engine's four main parameters; on the drum track
 * LEVEL and REV (GLO > DRUMS), PAN and LEN */
UI_SMALL static const param_desc_t *home_param(uint32_t k, int16_t **vp)
{
    static const uint8_t DRUM_HOME[4][2] = {{1, G_DRLVL}, {1, G_DRREV}, {0, P_PAN}, {0, P_SLEN}};
    uint32_t id;
    if (is_drum(TSEL)) {
        id = DRUM_HOME[k & 3u][1];
        if (DRUM_HOME[k & 3u][0]) {
            *vp = &song.g[id];
            return &GP[id];
        }
        *vp = &TSEL->p[id];
        return &TP[id];
    }
    id = ENGINES[TSEL->eng_req % NENGINES]->macro[k & 3u];
    *vp = &TSEL->p[id];
    return track_desc(TSEL, id);
}

/* select track i (KNOB 1 on TRACKS, the editor): its sound, pages and pattern from now on */
UI_SMALL static void track_select(uint32_t i)
{
    if (i >= NTRK || i == song.sel)
        return;
    song.sel = (uint8_t)i;
    rec_follow(i);                                   /* LIVE: recording follows the selected track */
    ui.entry_open = 0;
    ui.cursor = 0;
    ui.bank = 0;
    sync_reload = 1;
    ui.force = 1;
}

/* ------------------------------------------------------- MIDI LEARN --- */
/* MIDI LEARN (SLOOP 2.6, after Felucca 1.5 by Leo Kuroshita, Discussion #170; the map: seq.c ml_tab). GLO held +
 * the black key F#3 turns it on and off. On: a knob turned on a track's page (the sound's pages, HOME, TRACKS' LEVEL
 * and PAN) picks its parameter on the selected track as it edits it; the next CC that comes (any channel IN hears) is
 * set to it, and stays until something else is learned on it or HOME > SYSTEM > LEARN CLEAR. Then turn the next knob.
 * One CC sets one parameter, a parameter has one CC: learning one again replaces both. The settings keep the map */
static struct { uint8_t on, pick, trk, id; } mlu;
UI_SMALL static uint32_t ml_code(uint32_t id) { return id >= P_E0 ? ML_E0 + id - P_E0 : id + 1u; }
UI_SMALL static void ml_put(uint32_t i, uint32_t e)       /* (the ISR reads the entry: never half of one) */
{
    fm1_irq_off();
    ml_tab[i % ML_N] = (uint16_t)e;
    fm1_irq_on();
}
UI_SMALL static uint32_t ml_count(void)
{
    uint32_t i, n = 0;
    for (i = 0; i < ML_N; i++)
        n += (ml_tab[i] >> 9) != 0u;
    return n;
}
/* cc -> parameter id of track k, in place of what either had; 0 = no room, 2 = a CC that is never learned */
UI_SMALL static uint32_t ml_learn(uint32_t cc, uint32_t k, uint32_t id)
{
    uint32_t i, e;
    if (!ml_free_cc(cc) || k >= NTRK || id >= P_COUNT)
        return 2;
    for (i = 0; i < ML_N; i++)
        if ((e = ml_tab[i]) >> 9 && ((e & 127u) == cc || ((e >> 9) == ml_code(id) && ((e >> 7) & 3u) == k)))
            ml_put(i, 0);
    for (i = 0; i < ML_N; i++)
        if (!(ml_tab[i] >> 9)) {
            ml_put(i, cc | k << 7 | ml_code(id) << 9);
            return 1;
        }
    return 0;
}
UI_SMALL static int ml_clear_all(void)                    /* HOME > SYSTEM > LEARN CLEAR; 1 = there were */
{
    uint32_t i, n = ml_count();
    for (i = 0; i < ML_N; i++)
        ml_put(i, 0);
    if (n)
        settings_later = 1;                      /* (saved when quiet) */
    return n != 0u;
}
UI_SMALL static void ml_toggle(void)                      /* GLO + F#3 */
{
    mlu.on = (uint8_t)!mlu.on;
    mlu.pick = 0;
    ml_arm = 0;
    ml_heard = 0;
    ui_message(mlu.on ? "LEARN: TURN A KNOB" : "LEARN DONE");
    ui.force = 1;
}
/* a knob turned parameter id of track t: picked while learning (ui_input.c) */
UI_SMALL static void ml_knob(const track_t *t, uint32_t id)
{
    char b[16];
    if (!mlu.on || id >= P_COUNT)
        return;
    if (!mlu.pick || mlu.id != id || mlu.trk != (uint8_t)trk_index(t)) {
        mlu.trk = (uint8_t)trk_index(t);
        mlu.id = (uint8_t)id;
        b[0] = LNP_SEQ_UI ? 'T' : 'P';                   /* (LIVEnPERF 2.0: P1-P3, GLO's PLAYERS; no T1-T3) */
        b[1] = (char)('1' + mlu.trk);
        b[2] = ' ';
        str_cpy(b + 3, track_desc(t, id)->label, 9);
        ui_say(b, ": SEND A CC");
    }
    mlu.pick = 1;
    ml_heard = 0;
    ml_arm = 1;
}
/* each frame: a CC heard for the picked parameter is learned */
UI_SMALL static void ml_poll(void)
{
    uint32_t cc = ml_heard, r;
    char a[16], b[16];
    if (!cc)
        return;
    ml_heard = 0;
    if (!mlu.on || !mlu.pick)
        return;
    cc--;
    r = ml_learn(cc, mlu.trk, mlu.id);
    if (r != 1u) {
        ui_message(r ? "CC NOT LEARNABLE" : "LEARN FULL");
        return;
    }
    str_cpy(a, "CC", 4);
    fmt_int(a + 2, (int32_t)cc);
    str_cpy(a + str_len(a), " = T", 5);
    b[0] = (char)('1' + mlu.trk);
    b[1] = ' ';
    str_cpy(b + 2, track_desc(&trk[mlu.trk % NTRK], mlu.id)->label, 9);
    ui_say(a, b);
    mlu.pick = 0;
    ml_arm = 0;
    settings_later = 1;                          /* (saved when quiet) */
}
