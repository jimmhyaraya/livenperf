/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF 2.0-A A5: the page's model for a port that draws its own screens (the VIBE, 480 x 320), without drawing.
 * The core keeps drawing the FM-1's 240 x 240 picture; while it draws, the hooks below copy what it shows into
 * lnp_view: the title and its k / n, the footer (track, sound, engine), the four columns (label, value, unit, colour,
 * gauge) and the rows of a list (tag, name, colour, selected, current, cued). lnp_view_head() reads the header's
 * state (BPM, transport, bar.beat, SHOW, LATCH ...) and the message from the core's own variables.
 *
 * LNP_VIEW 1 only where a port asks for it (defined before the core is included). LNP_VIEW 0 (the FM-1, the SMK-37):
 * every hook is empty and the build is byte for byte the same.
 *
 * Reading (the port, after ui_draw, on the MAIN side only):
 *   lnp_view.ver           +1 whenever anything captured changed: redraw only then (and when lnp_view_head changed)
 *   lnp_view_cols_now()    the four columns were drawn by the last ui_draw (a page with columns is on screen)
 *   lnp_view_foot_now()    the footer (title, k / n, sound) was drawn by the last ui_draw
 *   lnp_view_rows_now()    the rows belong to the screen shown now (a list is drawn only when it changes, so they
 *                          stay from the frame it was drawn in; they are dropped when the screen is another)
 * Included once, from lnp_ui.h (before ui_draw.c); the functions are in lnp_view.c (from lnp.c). */
#ifndef LNP_VIEW
#define LNP_VIEW 0
#endif
#if LNP_VIEW
#define LNP_VIEW_ROWS 16u                               /* rows kept (a list shows at most 7 on the FM-1's screen) */
typedef struct {
    char lb[10], val[14], un[6];                        /* as draw_column got them (not cut to the FM-1's width) */
    uint16_t vc;                                        /* the value's colour (RGB565 as the core's C_*: C_DIM = off) */
    int16_t ratio;                                      /* the gauge 0..1000, -1 none (an enum, a name) */
    uint8_t bipolar;                                    /* a parameter below and above 0 (PAN, a detune): its ring centred */
} lnp_vcol_t;
typedef struct {
    char tag[8], nm[16];                                /* "B07" / "T1" / "+", the name */
    uint16_t c;                                         /* the name's colour (C_DIM: empty or off) */
    uint8_t sel, cur, cue;                              /* the selected row; the one playing / loaded ("<"); cued (NXT) */
    /* (SOUNDS and BROWSE; "" / 0 / 0xFF elsewhere) */
    char eng[10];                                       /* the sound's engine ("DRUM": the drums) */
    uint8_t fav, user;                                  /* a favourite (BROWSE's FAV rows); a USER sound (not the factory's) */
    uint8_t trk;                                        /* the track playing it (0.., 3 the drums; 0xFF none) */
} lnp_vrow_t;
typedef struct {
    uint32_t ver;                                       /* +1 on any change below */
    uint32_t col_f, foot_f, rows_f;                     /* ui.frame of the last capture of each */
    uint32_t rows_key;                                  /* the screen the rows were drawn on (lnp_view_key) */
    lnp_vcol_t col[4];
    char title[20];                                     /* "ENV DEST", "SOUNDS", "MENU", "ADD TO LIST" (no k / n) */
    uint8_t k, n;                                       /* the page's place in its level: 2 / 3 (0 / 0: none) */
    uint8_t track;                                      /* the selected track, 0.. */
    char sound[16], eng[10];                            /* the footer's sound (a song's, a USER's, a preset's) and engine */
    uint8_t nrows, sel;                                 /* rows captured; the selected one's index (0xFF none) */
    uint16_t total, pos;                                /* the whole list's length and the selected one's place in it
                                                         * (SOUNDS, BROWSE; 0 / 0xFFFF where not known) */
    lnp_vrow_t row[LNP_VIEW_ROWS];
} lnp_view_t;
typedef struct {                                        /* lnp_view_head(): the header and the transport, read now */
    uint16_t bpm;
    uint8_t playing, count_in, show, stage, latch, punch, drop, mute;
    uint16_t bar;                                       /* from 0, while playing */
    uint8_t beat, beats;                                /* the 8th in the bar (0..), the bar's 8ths */
    uint8_t part, part_q;                               /* the part playing; the one waiting (0xFF none) */
    uint8_t song_pos, set_n;                            /* the song's place in the set (0xFF none), the set's length */
    uint8_t cue;                                        /* the song waiting (a slot, 0xFF none) */
    uint8_t unsaved, learn, pat_rec;
    int8_t octave;
    uint8_t punch_fx;                                   /* PUNCH's effect (PUNCH_NAME) */
    char screen[20];                                    /* the screen's name, as STATE's (lnp_state.c lnp_sv_screen) */
    char msg[24];                                       /* the message on screen now ("" none) */
    uint8_t msg_kind;                                   /* 0 none; 1 a notice ("SAVED", "LAST SONG"); 2 a question armed:
                                                         * the same control again confirms ("SAVE AGAIN: REPLACE") */
} lnp_vhead_t;
static lnp_view_t lnp_view;
static void lnp_view_col(uint32_t c, const char *lb, const char *val, const char *un, uint16_t vc, int32_t ratio);
static void lnp_view_foot(const char *ti, const char *sound, const char *eng);
static void lnp_view_row(const char *tag, const char *nm, int sel, uint16_t c, int cur, int cue);
static void lnp_view_rowx(const char *eng, int fav, int user, uint32_t trk, int cur);
static void lnp_view_total(uint32_t total, uint32_t pos);
static void lnp_view_sndx(uint32_t n, uint32_t trk);
static void lnp_view_graph(void);
static uint32_t lnp_view_key(void);
static int lnp_view_cols_now(void);
static int lnp_view_foot_now(void);
static int lnp_view_rows_now(void);
static void lnp_view_head(lnp_vhead_t *h);
/* (2.0 "sounds", contract v20-sonidos/contrato-2.0-sonidos.txt §4) the song's sound list and its drums, read now
 * (not a draw capture: any time, MAIN side). first: the list's first visible row of 4, the chosen one kept on the
 * second row (clamp(sel - 1, 0, n - 4)); 0 with no choice. */
#define LNP_VIEW_SOUNDS 1
typedef struct {
    uint8_t place, kind;                                /* place 0..15; kind 1 factory, 2 USER (the list holds no empty) */
    uint8_t ring, layer, trk;                           /* ring: still sounds while another is chosen ("▶"); layer: the
                                                         * LAYER partner's place, 0xFF; trk: its player 0..2, 0xFF */
    char nm[16], eng[10];
} lnp_vsnd_t;
typedef struct {
    uint8_t n, sel, first;                              /* sel: list position of the chosen one, 0xFF none */
    lnp_vsnd_t s[16];
    char groove[8];                                     /* the groove's name, "KEYS" or "OFF" (lnp_drum_what) */
    uint8_t kit, muted, level;                          /* kit: GROOVE KIT's number; level: the drum track's LEVEL */
    char kitnm[13];                          /* (2.5: a user kit's, "K16 " + 8) */
} lnp_vsounds_t;
static void lnp_view_sounds(lnp_vsounds_t *v);
#define LNP_VIEW_COL(c, lb, val, un, vc, r) lnp_view_col((c), (lb), (val), (un), (vc), (r))
#define LNP_VIEW_FOOT(ti, snd, eng) lnp_view_foot((ti), (snd), (eng))
#define LNP_VIEW_ROW(tag, nm, sel, c, cur, cue) lnp_view_row((tag), (nm), (sel), (c), (cur), (cue))
#define LNP_VIEW_ROWX(eng, fav, user, trk, cur) lnp_view_rowx((eng), (fav), (user), (trk), (cur))
#define LNP_VIEW_TOTAL(total, pos) lnp_view_total((total), (pos))
#define LNP_VIEW_GRAPH() lnp_view_graph()
#else
#define LNP_VIEW_COL(c, lb, val, un, vc, r)             /* (nothing: the FM-1 and the SMK-37 as before) */
#define LNP_VIEW_FOOT(ti, snd, eng)
#define LNP_VIEW_ROW(tag, nm, sel, c, cur, cue)
#define LNP_VIEW_ROWX(eng, fav, user, trk, cur)
#define LNP_VIEW_TOTAL(total, pos)
#define LNP_VIEW_GRAPH()
#endif
