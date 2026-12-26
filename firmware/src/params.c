/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Parameter descriptors, formatting and the page table. */
static const char *const N_LWAVE[] = {"SIN", "TRI", "SAW", "SQR", "S&H"};
/* SLOOP 2.6, after Felucca 1.4 / 1.5 (Leo Kuroshita) ----------------------------------------------------------------
 * LFO 2. SYNC: OFF (RATE), or one cycle per note value of the tempo, longest first (LSYNC_UNITS: in core.h div_units'
 * units); TRIG: NOTE restarts it at PHS on a fresh phrase (as before), FREE never; POL: BI -1..+1 (as before), UNI 0..+1 */
static const char *const N_LSYNC[] = {"OFF", "4BAR", "2BAR", "1BAR", "1/2", "1/4", "1/8", "8T", "1/16", "16T", "1/32"};
static const char *const N_LTRIG[] = {"NOTE", "FREE"};
static const char *const N_LPOL[] = {"BI", "UNI"};
/* GLO > MIDI (2.6): a synth track's MIDI channel, and the other channels */
static const char *const N_SECT[] = {"A", "B", "C", "D", 0};   /* SAVE > SECTION (2.7): the slot as its section */
static const char *const N_MCH[] = {"OFF", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15", "16"};
static const char *const N_MOTH[] = {"SEL", "OFF"};
/* GLO > TEXTURE (2.6, fx.c texture_*): the bed's sources (the user slots last), its movement's length, when it plays */
static const char *const N_TXSRC[] = {"OFF", "VINYL", "TAPE", "RAIN", "WIND", "RADIO", "ROOM", "USR1", "USR2", "USR3", "USR4"};
static const char *const N_TXRATE[] = {"1BAR", "2BAR", "4BAR", "8BAR", "16BAR"};
static const char *const N_TXWHEN[] = {"PLAY", "ALWAYS"};
/* ANALOG's filter TYPE (eng_analog.c): the SVF's low-pass (as always), band-pass, high-pass output */
static const char *const N_FTYPE[] = {"LP", "BP", "HP"};
/* ENV SYNC (voice.c): ATK DEC REL as note values of the tempo, shortest first. 0..127 split evenly over these 25
 * (param_format's F_INT name list: value v is ESYNC_NAMES[v * 25 / 128]); ESYNC_UNITS: each in 1/384 of a bar of
 * 4/4 (a quarter 96), 0 = the shortest time ATK / DEC / REL 0 has. 0-terminated (param_format) */
#define ESYNC_N 25u
static const char *const ESYNC_NAMES[ESYNC_N + 1u] = {
    "0", "1/64T", "1/64", "1/32T", "1/64D", "1/32", "1/16T", "1/32D", "1/16", "1/8T", "1/16D", "1/8", "1/4T", "1/8D",
    "1/4", "1/2T", "1/4D", "1/2", "1/1T", "1/2D", "1/1", "1/1D", "2BAR", "3BAR", "4BAR", 0};
static const uint16_t ESYNC_UNITS[ESYNC_N] = {0, 4, 6, 8, 9, 12, 16, 18, 24, 32, 36, 48, 64, 72,
                                              96, 128, 144, 192, 256, 288, 384, 576, 768, 1152, 1536};
static uint32_t esync_idx(int32_t v) { return (uint32_t)(v & 127) * ESYNC_N >> 7; }   /* (param_format's split) */
/* the INSERT's types (fx.c IT_*; append-only: stored). Its three values A B C mean what the type says (ins_desc) */
static const char *const N_ITYPE[] = {"OFF", "SOFT", "HARD", "FOLD", "FUZZ", "CRUSH", "PHASER", "FLANGE", "CHORUS"};
/* CRUSH: BITS 1..16 and RATE (the held sample's rate) over the range in 16 even parts (0-terminated) */
static const char *const N_IBITS[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15",
                                      "16", 0};
static const char *const N_IRATE[] = {"689", "919", "1.1k", "1.4k", "1.8k", "2.2k", "2.8k", "3.7k", "4.4k", "5.5k",
                                      "7.4k", "8.8k", "11k", "15k", "22k", "44k", 0};
static const char *const N_AMODE[] = {"OFF", "UP", "DN", "UPDN", "RND", "ORD",   /* (append-only: seq.c AM_*) */
                                       "REPEAT", "DNUP", "UP+8", "CONV", "DIVG", "PINKY", "THUMB", "WALK", "CHORD", "PAT"};
static const char *const N_MOUT[] = {"KEYS", "SEQ"};
static const char *const N_MIN[] = {"NOTES", "CLOCK", "CH 1", "CH 2", "CH 3", "CH 4", "CH 5", "CH 6", "CH 7", "CH 8", "CH 9",
                                     "CH 10", "CH 11", "CH 12", "CH 13", "CH 14", "CH 15", "CH 16"};  /* G_ROUTE: MIDI in, notes and clock, the clock only, or (2.6) one channel only, on the selected track (seq.c) */    /* G_MIDI: what goes to MIDI OUT (seq.c seq_out_on) */
static const char *const N_DIV[] = {"1/4", "1/8", "1/16", "1/32", "8T", "16T"};
static const char *const N_SDIV[] = {"1/4", "1/8", "1/16", "1/32", "8T", "16T", "1/2", "1BAR", "2BAR"};   /* core.h div_units */
static const char *const N_DLY[] = {"1/4", "1/8", "1/16", "1/32", "8T", "16T", "1/8D", "1/16D", "1/4D"};   /* core.h dly_units
                                                                          * (2.6: 1/4D, after Felucca 1.5.1) */
static const char *const N_SCALE[] = {"CHR", "MAJ", "MIN", "DOR", "MIX", "PEN", "MPEN", "HARM",
                                    "PHRY", "LYD", "LOC", "MEL", "BLUES", "WHOLE", "DIMHW", "DIMWH"};
static const char *const N_ONOFF[] = {"OFF", "ON"};
static const char *const N_AHOLD[] = {"OFF", "ON", "TGL"};   /* LIVEnPERF 6.2: TGL, a key latches its note (seq.c input_on) */
static const char *const N_CLKOUT[] = {"OFF", "OUT"};   /* 2.7, GLO > MIDI 3 > CLOCK: OUT, the MIDI clock out */
static const char *const N_DRMAP[] = {"GM", "1-16"};   /* (2.7) GLO > MIDI 3: DR MAP */
static const char *const N_QUANT[] = {"OFF", "SNAP", "WHITE"};   /* seq.c kb_map; 1 = SNAP as the old ON */
static const char *const N_VOICE[] = {"POLY", "MONO", "LEG", "UNI"};   /* V_POLY .. V_UNISON */
static const char *const N_GLMODE[] = {"RATE", "TIME"};
static const char *const N_PRIO[] = {"LAST", "LOW", "HIGH"};
static const char *const N_ALLOC[] = {"ROT", "REUSE"};
static const char *const N_ORDER[] = {"NOTE", "PLAY"};
static const char *const N_CLICK[] = {"OFF", "REC", "ON"};   /* G_CLOCK is the metronome (seq.c click_tick) */
static const char *const N_NOTE[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static const char *const N_DASH[] = {"--"};
static const char *const N_SYNC[] = {"INT", "USB", "TRS"};   /* G_SYNC: the tempo and PLAY / STOP from (seq.c mclk) */
static const char *const N_GO[] = {"--", "GO"};
static const char *const N_SLCR[] = {"OFF", "GATE", "REPT"};   /* SL_OFF .. SL_STUT (slicer.c; LIVEnPERF 2.1, QA M21-17:
                                                                * 5 letters, F_ENUM's most; REPEAT showed REPEA) */
static const char *const N_SLDIV[] = {"1/8", "1/16", "1/32", "8T", "16T", "32T"};   /* SL_DEN */
static const char *const N_CHORD[] = {"OFF", "TRIAD", "7TH", "9TH", "SUS4", "POWER"};   /* seq.c CHORD_DEG */
static const char *const N_ROLL[] = {"1/8", "1/16", "1/32", "32T", "1/64"};   /* seq.c ROLL_DEN */
static const char *const N_ENGNAME[] = {"ANALOG", "-", "J-CZ1", LNP_CHIP ? "CHIP" : "-" /* (2.7: retired) */, "SAMPLE", "VOICE", "-", "J-B3", "-",   /* (LIVEnPERF 1.1:
                                        * DIGITAL, TRIO, GRAIN retired; LOFI + TRIO = CHIP) */
                                        "J-DX7", "PHYS", "NOISE", "J-MINI",   /* (LIVEnPERF 1.1) */
                                        "J-PRO", "J-106", "ACID", "STRINGS", "TINE", "CLAV",
                                        LNP_OPS4 ? "OPS4" : "-",   /* (LIVEnPERF after 1.2.3; 2.7: retired) */
#if FELUCCA_SLICE
                                             "SLICE",
#else
                                             "-",
#endif
                                        LNP_WAVE ? "WAVE" : "-" /* (after 2.7: off the FM-1) */, "SUPERSAW",   /* (after 1.2.3) */
                                        "LA", "REED", "J-C80",   /* (after 1.3) */
#if LNP_CUERPO
                                        "REZO",   /* (2.1 prototype) */
#else
                                        "-",
#endif
                                        "J-8", "J-OBX", "J-FISA",   /* (2.6; Jim 2026-12-23: the J Edition's names) */
};

#define PD(l, f, mn, mx, df) {l, f, mn, mx, df, 0, 0}
#define PE(l, n, df) {l, F_ENUM, 0, (int16_t)(sizeof(n) / sizeof(n[0]) - 1), df, n, 0}

static const param_desc_t TP[P_COUNT] = {
    [P_LEVEL] = PD("LVL", F_DB, 0, 127, 104),
    [P_ATK] = PD("ATK", F_TIME, 0, 127, 10),
    [P_DEC] = PD("DEC", F_TIME, 0, 127, 70),
    [P_SUS] = PD("SUS", F_PCT, 0, 127, 90),
    [P_REL] = PD("REL", F_TIME, 0, 127, 60),
    [P_ED_FLT] = PD("FLT", F_BIPCT, -64, 63, 0),
    [P_ED_PIT] = PD("PIT", F_BIPCT, -64, 63, 0),
    [P_ED_SHP] = PD("SHP", F_BIPCT, -64, 63, 0),
    [P_ED_FX] = PD("TRIM", F_INT, -64, 63, 0),   /* the sound's level trim, 1/2 dB (presets set it) */
    [P_LRATE] = PD("RATE", F_LFOHZ, 0, 127, 60),
    [P_LWAVE] = PE("WAVE", N_LWAVE, 0),
    [P_LPHASE] = PD("PHS", F_INT, 0, 127, 0),
    [P_LFADE] = PD("FADE", F_TIME, 0, 127, 0),
    [P_LD_PIT] = PD("PIT", F_BIPCT, -64, 63, 0),
    [P_LD_FLT] = PD("FLT", F_BIPCT, -64, 63, 0),
    [P_LD_SHP] = PD("SHP", F_BIPCT, -64, 63, 0),
    [P_LD_AMP] = PD("AMP", F_PCT, 0, 127, 0),
    [P_AMODE] = PE("MODE", N_AMODE, 0),
    [P_ARATE] = PE("RATE", N_DIV, 2),
    [P_AOCT] = PD("OCT", F_INT, 1, 4, 1),
    [P_AGATE] = PD("GATE", F_PCT, 1, 127, 64),
    [P_ASWING] = PD("SWG", F_SWING, 0, 100, 0),
    [P_APROB] = PD("PROB", F_PCT, 0, 127, 127),
    [P_AHOLD] = PE("HOLD", N_AHOLD, 0),
    [P_AORDER] = PE("ORD", N_ORDER, 0),
    [P_ROOT] = PD("ROOT", F_NOTE, 0, 11, 0),
    [P_SCALE] = PE("SCL", N_SCALE, 0),
    [P_QUANT] = PE("QNT", N_QUANT, 0),
    [P_TRANS] = PD("TRN", F_SEMI, -24, 24, 0),
    [P_SLEN] = PD("LEN", F_STEPS, 1, NSTEP, 16),
    [P_SDIV] = PE("DIV", N_SDIV, 2),
    [P_SSWING] = PD("SWG", F_SWING, 0, 100, 0),
    [P_SGATE] = PD("GATE", F_PCT, 1, 127, 64),
    /* (LIVEnPERF 0.9, Jim 2026-12-08: the FX pages' labels in words, 6 letters at most; were DST CHO DLY REV, SLCR
     * PAT RATE DEPTH, FILT, INSRT, MIX; GLO's FDBK COLR MIX, DAMP CRT CDP; the INSERT's LPF, RATE, FDBK) */
    [P_DIST] = PD("DRIVE", F_PCT, 0, 127, 0),
    [P_CHOR] = PD("CHORUS", F_PCT, 0, 127, 0),
    [P_DLY] = PD("DELAY", F_PCT, 0, 127, 0),
    [P_REV] = PD("REVERB", F_PCT, 0, 127, 0),
    [P_VOICE] = PE("VCE", N_VOICE, 0),
    [P_GLIDE] = PD("GLD", F_TIME, 0, 127, 0),
    [P_GLMODE] = PE("GLMOD", N_GLMODE, 0),
    [P_PRIO] = PE("PRIO", N_PRIO, 0),
    [P_ALLOC] = PE("ALLOC", N_ALLOC, 0),
    [P_DETUNE] = PD("DTUNE", F_INT, 0, 127, 40),
    [P_PAN] = PD("PAN", F_BIPCT, -64, 63, 0),
    [P_MUTE] = PE("MUTE", N_ONOFF, 0),
    [P_SLCR] = PE("MODE", N_SLCR, 0),
    [P_SLPAT] = PD("RHYTHM", F_INT, 1, 16, 1),        /* SL_PAT[] */
    [P_SLRATE] = PE("STEP", N_SLDIV, 1),
    [P_SLDEPTH] = PD("AMOUNT", F_PCT, 0, 127, 127),
    [P_CHORD] = PE("CHORD", N_CHORD, 0),
    [P_TFLT] = PD("TONE", F_FILT, -64, 63, 0),
    [P_STRUM] = PD("STRUM", F_INT, -60, 60, 0),   /* ms a note: > 0 low to high (down), < 0 high to low */
    [P_VLEAD] = PE("VLEAD", N_ONOFF, 0),
    /* 2.6, after Felucca 1.5 / 1.4. The INSERT (fx.c track_insert): TYPE OFF = as before. A B C as the editor
     * protocol names them; the device shows the type's own labels (ins_desc) */
    [P_ITYPE] = PE("TYPE", N_ITYPE, 0),
    [P_IA] = PD("INS A", F_PCT, 0, 127, 64),
    [P_IB] = PD("INS B", F_PCT, 0, 127, 96),
    [P_IC] = PD("INS C", F_PCT, 0, 127, 96),
    [P_IMIX] = PD("WET", F_PCT, 0, 127, 127),
    [P_FTYPE] = PE("TYPE", N_FTYPE, 0),           /* ANALOG's filter, LP = as before (eng_analog.c) */
    [P_ESYNC] = PE("ESYNC", N_ONOFF, 0),          /* OFF = ATK DEC REL in ms, as before (voice.c) */
    [P_LSYNC] = PE("SYNC", N_LSYNC, 0),           /* LFO 2: OFF = RATE, as before */
    [P_LTRIG] = PE("TRIG", N_LTRIG, 0),
    [P_LPOL] = PE("POL", N_LPOL, 0),
    [P_AT] = PD("AT", F_INT, -8192, 8191, 2085),  /* LIVEnPERF 0.6 AFTERTOUCH, packed (core.h): SENS 5, CUT, +16 (1.0; +32 before) */
};
/* a preset's extra parameters (preset_t.x) into p, each clamped to its range */
static void preset_extras(int16_t *p, const preset_t *pr)
{
    uint32_t i;
    for (i = 0; i + 1u < 8u; i += 2u) {
        int32_t id = pr->x[i] - 1;
        if (id >= 0 && id < P_E0)
            p[id] = (int16_t)clamp(pr->x[i + 1u], TP[id].min, TP[id].max);
    }
}


static const param_desc_t GP[G_COUNT] = {
    [G_BPM] = PD("BPM", F_BPM, 40, 240, 90),
    [G_SWING] = PD("SWING", F_SWING, 0, 100, 0),
    [G_CLOCK] = PE("CLICK", N_CLICK, 0),            /* (the old CLK slot: projects keep their format) */
    [G_TUNE] = PD("TUNE", F_INT, -50, 50, 0),
    [G_DTIME] = PE("TIME", N_DLY, 1),
    [G_DFDBK] = PD("REPEAT", F_PCT, 0, 120, 60),
    [G_DCOLOR] = PD("TONE", F_PCT, 0, 127, 70),
    [G_DMIX] = PD("LEVEL", F_PCT, 0, 127, 90),
    [G_RSIZE] = PD("SIZE", F_PCT, 0, 127, 90),
    [G_RDAMP] = PD("DARK", F_PCT, 0, 127, 60),
    [G_CRATE] = PD("SPEED", F_LFOHZ, 0, 127, 40),
    [G_CDEPTH] = PD("DEPTH", F_PCT, 0, 127, 60),
    [G_MIDI] = PE("OUT", N_MOUT, 0),            /* MIDI OUT: the keys, or the sequencer too (a setting of the FM-1) */
    [G_SYNC] = PE("SYNC", N_SYNC, 0),           /* a setting of the FM-1, not of a project (panel.c lights_sync) */
    [G_ROUTE] = PE("IN", N_MIN, 0),             /* MIDI IN: NOTES (and the clock), CLOCK only, or CH n: that channel only (a setting of the FM-1) */
    [G_INFO] = PD("CPU", F_INT, 0, 0, 0),
    [G_SLOT] = {"SECT", F_INT, 1, 4, 1, N_SECT, 0},     /* (2.7: A..D, the song's sections; "SLOT" 1..4 before) */
    [G_NAME] = PE("NAME", N_DASH, 0),
    [G_LOAD] = PE("LOAD", N_GO, 0),
    [G_SAVE] = PE("SAVE", N_GO, 0),
    [G_ENGSEL] = PE("ENG", N_ENGNAME, 0),
    [G_ENGGO] = PE("SET", N_GO, 0),
    [G_CLRSEQ] = PE("CLRSQ", N_GO, 0),
    [G_INITSND] = PE("INIT", N_GO, 0),
    [G_DRCH] = PE("CH4", N_MCH, 10),                  /* GM drum part (track 4) MIDI channel, 0 = OFF (2.6: as GLO > MIDI's CH1..3) */
    [G_DRLVL] = PD("LVL", F_INT, 0, 127, 100),
    [G_DRREV] = PD("REV", F_INT, 0, 127, 16),
    [G_DUST] = PD("DUST", F_PCT, 0, 127, 0),
    [G_DUCK] = PD("DUCK", F_PCT, 0, 127, 0),
    [G_FILT] = PD("FILT", F_FILT, -64, 63, 0),
    [G_ROLL] = PE("ROLL", N_ROLL, 1),
    [G_NEWPRJ] = PE("NEW", N_GO, 0),
    [G_DRDLY] = PD("DLY", F_INT, 0, 127, 0),
    [G_CH1] = PE("CH1", N_MCH, 1),                /* 2.6, GLO > MIDI: synth track 1's channel, in and out (OFF: */
    [G_CH2] = PE("CH2", N_MCH, 2),                /* no MIDI in; out on its old one) */
    [G_CH3] = PE("CH3", N_MCH, 3),
    [G_CHOTH] = PE("OTHER", N_MOTH, 0),           /* the channels no track has: SEL the selected track, OFF none */
    [G_TXSRC] = PE("SRC", N_TXSRC, 0),            /* 2.6, GLO > TEXTURE: the bed under the mix (OFF: none) */
    [G_TXLVL] = PD("LEVEL", F_PCT, 0, 127, 64),
    [G_TXTONE] = PD("TONE", F_FILT, -64, 63, 0),  /* left a low-pass, right a high-pass, centre open */
    [G_TXMOVE] = PD("MOVE", F_PCT, 0, 127, 40),   /* how much it breathes (level and colour), over RATE */
    [G_TXRATE] = PE("RATE", N_TXRATE, 2),
    [G_TXWHEN] = PE("WHEN", N_TXWHEN, 0),         /* PLAY: while the transport runs (fades in / out); ALWAYS */
    [G_TXDUCK] = PE("DUCK", N_ONOFF, 0),          /* ON: the kick pumps it too (GLO > MASTER > DUCK) */
    [G_FXCH] = PE("FX CH", N_MCH, 0),
    [G_DRMAP] = PE("DRMAP", N_DRMAP, 0),
    [G_CLKOUT] = PE("CLOCK", N_CLKOUT, 0),       /* 2.7, GLO > MIDI 3: MIDI clock and START / STOP out on USB (seq.c) */
    [G_RMCH] = PE("RMT", N_MCH, 0),           /* 2.7, GLO > MIDI 3: the buttons over MIDI (CC 102..115, seq.c remote_cc) */        /* 2.7, GLO > MIDI 3: MIDI notes -> drum sounds (seq.c midi_drum_lane) */            /* 2.7, GLO > MIDI 3: the punch-in FX's channel (seq.c midi_fx) */
    [G_BEND] = PD("BEND", F_SEMI, 1, 12, 2),      /* 2.6, GLO > MIDI 2: MIDI pitch bend's range (a setting of the FM-1) */
    [G_FXFADE] = PD("FADE", F_INT, 0, 15, 0),     /* 2.7.2: the punch-in FX fade (FX layer SELECT), 0 off .. 15 (punch.c) */
};

static const param_desc_t DRUM_KIT_DESC = PE("KIT", DRUM_KIT_NAMES, 0);
/* the INSERT's A B C as its TYPE means them (TP's ranges and defaults): the drives DRIVE TONE LEVEL, CRUSH BITS RATE
 * LPF, the swept ones RATE DEPTH FDBK; OFF TP's own */
#define PU(l, f, df, n, u) {l, f, 0, 127, df, n, u}
static const param_desc_t INS_DESC[3][3] = {
    {PU("DRIVE", F_PCT, 64, 0, 0), PU("TONE", F_CUTOFF, 96, 0, 0), PU("LEVEL", F_DB, 96, 0, 0)},
    {PU("BITS", F_INT, 64, N_IBITS, 0), PU("RATE", F_INT, 96, N_IRATE, "Hz"), PU("TONE", F_CUTOFF, 96, 0, 0)},
    {PU("SPEED", F_LFOHZ, 64, 0, 0), PU("DEPTH", F_PCT, 96, 0, 0), PU("FEEDBK", F_PCT, 96, 0, 0)},
};
#undef PU
static const param_desc_t *ins_desc(int32_t type, uint32_t k)
{
    if (type <= 0 || type >= (int32_t)NELEM(N_ITYPE))
        return &TP[P_IA + k];
    return &INS_DESC[type < 5 ? 0 : type == 5 ? 1 : 2][k % 3u];   /* (SOFT .. FUZZ, CRUSH, the swept ones) */
}
static const param_desc_t ESYNC_DESC[3] = {   /* ATK DEC REL with ENV SYNC on: the range and defaults as ever */
    {"ATK", F_INT, 0, 127, 10, ESYNC_NAMES, 0},
    {"DEC", F_INT, 0, 127, 70, ESYNC_NAMES, 0},
    {"REL", F_INT, 0, 127, 60, ESYNC_NAMES, 0},
};

static const param_desc_t *track_desc(const track_t *t, uint32_t id)
{
    if(is_drum(t) && id==P_E0) return &DRUM_KIT_DESC;
    if (id >= P_IA && id <= P_IC)                     /* the INSERT's values as its TYPE names them */
        return ins_desc(t->p[P_ITYPE], id - P_IA);
    if (t->p[P_ESYNC] && (id == P_ATK || id == P_DEC || id == P_REL))   /* ENV SYNC: note values */
        return &ESYNC_DESC[id == P_ATK ? 0 : id == P_DEC ? 1 : 2];
    if (id < P_E0 && !is_drum(t) && ENGINES[t->eng_req % NENGINES]->cdesc) {   /* (2.6) as this engine means it */
        const param_desc_t *d = ENGINES[t->eng_req % NENGINES]->cdesc(t, id);
        if (d)
            return d;
    }
    if (id >= P_E0 && id <= P_E7) {                   /* the engine asked for (t->engine follows after a fade) */
        const engine_t *e = ENGINES[t->eng_req % NENGINES];
        const param_desc_t *d = e->desc ? e->desc(t, id - P_E0) : 0;   /* a mode-dependent label / names */
        return d ? d : &e->edit[id - P_E0];
    }
    if (id >= P_X0) {                                 /* (2.6) the engine's own values past EDIT's eight */
        return eng_x(ENGINES[t->eng_req % NENGINES], id - P_X0);
    }
    return &TP[id];
}

/* a knob turned `steps` on an F_INT with a 0-terminated name list (ENV SYNC's note values, the INSERT's BITS and
 * RATE): a name a detent, landing on the first value that shows it (2.6, as Felucca 1.5's ENV SYNC) */
static int32_t names_turn(const param_desc_t *d, int32_t v, int32_t steps)
{
    int32_t n = 0, range = d->max - d->min + 1, k;
    while (d->names[n])
        n++;
    k = clamp((clamp(v, d->min, d->max) - d->min) * n / range + steps, 0, n - 1);
    return d->min + (k * range + n - 1) / n;
}

/* value string (<= 5 chars) and unit for a parameter value */
UI_SMALL static void param_format(const param_desc_t *d, int32_t v, char *val, const char **unit)
{
    *unit = "";
    switch (d->fmt) {
    case F_PCT:                                       /* of the range: 0 .. 100 % */
        fmt_int(val, d->max > 0 ? (v * 100 + d->max / 2) / d->max : v);
        *unit = "%";
        break;
    case F_SWING:                                     /* 0 straight .. 100 the most (2.5: it showed MPC's 50..75 %,
                                                       * the share of a step pair the first one gets: confusing) */
        fmt_int(val, clamp(v, 0, 100));
        break;
    case F_FILT:                                      /* LP 1..100 % closed, HP 1..100 % */
        if (!v) {
            str_cpy(val, "OPEN", 6);                 /* (LIVEnPERF 0.9: OPEN, not OFF: Jim) */
        } else {
            str_cpy(val, v < 0 ? "LP" : "HP", 6);
            fmt_int(val + 2, v < 0 ? (-v * 100 + 32) / 64 : (v * 100 + 31) / 63);
            *unit = "%";
        }
        break;
    case F_PW:                                        /* (2.6) */
        v *= d->unit[0] - 50;
        fmt_int(val, clamp(50 + (v * 2 + (v < 0 ? -d->max : d->max)) / (d->max * 2), 4, 96));
        *unit = "%";
        break;
    case F_BIPCT:
        if (!d->min)                                  /* (2.6) 0..127, the middle 0 %: J-DX7's DEC SUS REL */
            v -= 64;
        fmt_int(val, v * 100 / 64);
        if (v > 0) {
            char t[8];
            fmt_int(t, v * 100 / 64);
            val[0] = '+';
            str_cpy(val + 1, t, 6);
        }
        *unit = "%";
        break;
    case F_TIME: {
        uint32_t ms10 = TIME_MS_X10[v & 127];
        if (ms10 < 100u) {
            fmt_fix(val, (int32_t)ms10, 1);
            *unit = "ms";
        } else if (ms10 < 10000u) {
            fmt_int(val, (int32_t)((ms10 + 5u) / 10u));
            *unit = "ms";
        } else {
            fmt_fix(val, (int32_t)(ms10 / 100u), 2);
            if (ms10 >= 100000u)
                fmt_fix(val, (int32_t)(ms10 / 1000u), 1);
            *unit = "s";
        }
        break;
    }
    case F_LFOHZ: {
        uint32_t h = LFO_HZ_X1000[v & 127];     /* (LIVEnPERF, Jim J1: a digit more, every step of the */
        if (h < 1000u)                          /* knob seen: .050 .053 .. 9.48 10.0 .. 40.0) */
            fmt_fix(val, (int32_t)h, 3);
        else if (h < 9995u)
            fmt_fix(val, (int32_t)((h + 5u) / 10u), 2);
        else
            fmt_fix(val, (int32_t)((h + 50u) / 100u), 1);
        *unit = "Hz";
        break;
    }
    case F_CUTOFF: {
        uint32_t h = CUTOFF_HZ[v & 127];
        if (h < 1000u) {
            fmt_int(val, (int32_t)h);
            *unit = "Hz";
        } else if (h < 10000u) {
            fmt_fix(val, (int32_t)(h / 100u), 1);
            *unit = "kHz";
        } else {
            fmt_int(val, (int32_t)((h + 500u) / 1000u));   /* "12 kHz": "12.5" would leave no room for the unit */
            *unit = "kHz";
        }
        break;
    }
    case F_DB:
        if (v <= 0) {
            str_cpy(val, "OFF", 6);
        } else if (LEVEL_DB_X10[v] > -100) {
            fmt_fix(val, LEVEL_DB_X10[v], 1);
            *unit = "dB";
        } else {
            fmt_int(val, (LEVEL_DB_X10[v] - 5) / 10);   /* "-12 dB": five characters leave no room for the unit */
            *unit = "dB";
        }
        break;
    case F_SEMI:
        fmt_int(val, v);
        if (v > 0) {
            char t[8];
            fmt_int(t, v);
            val[0] = '+';
            str_cpy(val + 1, t, 6);
        }
        *unit = "st";
        break;
    case F_ENUM:
        str_cpy(val, d->names[v < d->min ? d->min : v > d->max ? d->max : v], 7);   /* (2.6: 6 letters, J-MINI's
                                                  * SAW-12: it showed SAW-1) */
        if (d->unit)
            *unit = d->unit;
        break;
    case F_BPM:
        fmt_int(val, v);
        *unit = "BPM";
        break;
    case F_NOTE:
        str_cpy(val, N_NOTE[v % 12], 6);
        break;
    case F_ONOFF:
        str_cpy(val, N_ONOFF[v ? 1 : 0], 6);
        break;
    case F_STEPS:
        fmt_int(val, v);
        *unit = "STEP";
        break;
    default:
        if (d->names) {                               /* F_INT with a 0-terminated name list: the range */
            uint32_t k = 0;                           /* split evenly over the names (engine desc hooks) */
            while (d->names[k])
                k++;
            str_cpy(val, d->names[(uint32_t)(clamp(v, d->min, d->max) - d->min) * k / (uint32_t)(d->max - d->min + 1)], 6);
        } else {
            fmt_int(val, v);
        }
        if (d->unit)
            *unit = d->unit;
        break;
    }
}

/* ------------------------------------------------------------ pages --- */
#ifndef LNP_LNGP                                         /* GLO > LANGUAGE and the editor's cmd 102: the FM-1, the SMK-37; */
#if LNP_GH_ALL                                           /* a port (LNP_GH_ALL, lnp_rmt.c) draws its own screens */
#define LNP_LNGP 0
#else
#define LNP_LNGP 1
#endif
#endif
enum { FAM_HOME, FAM_ENV, FAM_LFO, FAM_FX, FAM_SCL, FAM_EDIT, FAM_GLO, FAM_SAVE, FAM_ARP, FAM_SEQ, FAM_TRK,
       FAM_COUNT };
enum { SC_TRACK, SC_GLOBAL, SC_ENGINE, SC_STEP, SC_TRK, SC_SONG, SC_DRUM };
enum { GR_NONE, GR_ADSR, GR_LFO, GR_STEPS, GR_ARP, GR_SCALE, GR_FX, GR_ROLL, GR_BROWSE, GR_SLOTS, GR_USER, GR_TRK,
       GR_SLCR, GR_INS, GR_LSET, GR_LSONG, GR_LLIB, GR_LNAME, GR_LSND, GR_LSCN, GR_LSCN2, GR_LSCNF, GR_LSCN3, GR_LSCNL, GR_LSCNN, GR_LGRV, GR_LPAT, GR_LPED, GR_LMIDI, GR_LPLAY, GR_LRMT, GR_LMCH, GR_LTCH, GR_LSETUP, GR_LFAD, GR_LAT, GR_LMAP, GR_LINFO, GR_LPBK, GR_LSET2, GR_LVEL, GR_LUSB, GR_LLANG };   /* LIVEnPERF: SETLIST, SONG, SONGS, NAME (lnp_song.c) */

typedef struct {
    const char *title;
    uint8_t fam, scope, graph;
    uint8_t id[4];               /* param ids; 0xFF = empty slot */
} page_t;

/* LIVEnPERF 2.7: the words on the synths' panels (core.h JE_N_*), one list for them all */
static const char *const JE_NAMES[] = {
#define JE_NAME(t, s) s,
#define JE_NAME_K(t, s)
#include "../../shared/engines/je_panel_names.h"
#undef JE_NAME
#undef JE_NAME_K
#if !LNP_PANEL_SHORT
#define JE_NAME(t, s)
#define JE_NAME_K(t, s) s,
#include "../../shared/engines/je_panel_names.h"
#undef JE_NAME
#undef JE_NAME_K
#endif
};
static const page_t PAGES[] = {
    {"ENV", FAM_ENV, SC_TRACK, GR_ADSR, {P_ATK, P_DEC, P_SUS, P_REL}},
    {"ENV FLT", FAM_ENV, SC_TRACK, GR_NONE, {P_X8, P_X9, P_X10, P_X11}},   /* (2.6, UX) the filter's own envelope (page_shown) */
    {"ENV DEST", FAM_ENV, SC_TRACK, GR_NONE, {P_ED_FLT, P_ED_PIT, P_ED_SHP, P_ESYNC}},   /* (P_ED_FX: the level trim, no
                                                                       * page); 2.6: ESYNC, ENV's times as note values */
    {"LFO", FAM_LFO, SC_TRACK, GR_LFO, {P_LRATE, P_LWAVE, P_LPHASE, P_LFADE}},
    {"LFO 2", FAM_LFO, SC_TRACK, GR_LFO, {P_LSYNC, P_LTRIG, P_LPOL, 0xFF}},   /* 2.6 (Felucca 1.4): SYNC TRIG POL */
    {"LFO DEST", FAM_LFO, SC_TRACK, GR_NONE, {P_LD_PIT, P_LD_FLT, P_LD_SHP, P_LD_AMP}},
    {"FX", FAM_FX, SC_TRACK, GR_FX, {P_DIST, P_CHOR, P_DLY, P_REV}},
    {"FILTER", FAM_FX, SC_TRACK, GR_NONE, {P_TFLT, 0xFF, 0xFF, 0xFF}},   /* the track's filter (drum track too) */
    {"SLICER", FAM_FX, SC_TRACK, GR_SLCR, {P_SLCR, P_SLPAT, P_SLRATE, P_SLDEPTH}},   /* drum track too */
    {"INSERT", FAM_FX, SC_TRACK, GR_INS, {P_ITYPE, P_IA, P_IB, P_IC}},   /* 2.6 (Felucca 1.5): the track's INSERT (fx.c), */
    {"INSERT 2", FAM_FX, SC_TRACK, GR_INS, {P_IMIX, 0xFF, 0xFF, 0xFF}},  /* .. its dry / wet; the drum track too */
    {"DLY", FAM_FX, SC_GLOBAL, GR_NONE, {G_DTIME, G_DFDBK, G_DCOLOR, G_DMIX}},
    {"REV/CHO", FAM_FX, SC_GLOBAL, GR_NONE, {G_RSIZE, G_RDAMP, G_CRATE, G_CDEPTH}},
    {"SEL", FAM_SCL, SC_TRACK, GR_SCALE, {P_ROOT, P_SCALE, P_QUANT, P_CHORD}},
    {"SEL 2", FAM_SCL, SC_TRACK, GR_SCALE, {P_TRANS, P_STRUM, P_VLEAD, 0xFF}},   /* (2.4: the chords played) */
/* LIVEnPERF 2.7: the rows of a synth's panel (core.h synpanel_t), each a page */
#define PK_ROW(n) {"PANEL", FAM_EDIT, SC_TRACK, GR_NONE, {P_PK0 + 4u * (n), P_PK0 + 4u * (n) + 1u, P_PK0 + 4u * (n) + 2u, P_PK0 + 4u * (n) + 3u}}
#if LNP_SEQ_UI
#define PK_ON 0
#else
#define PK_ON 1
    PK_ROW(0), PK_ROW(1), PK_ROW(2), PK_ROW(3), PK_ROW(4), PK_ROW(5), PK_ROW(6), PK_ROW(7),   /* (2.7) the synth's panel,
                                                                          * a row of four a page (page_id, page_shown) */
    PK_ROW(8), PK_ROW(9), PK_ROW(10), PK_ROW(11),                         /* (twelve rows: P_PKN) */
#endif
    {"EDIT 1", FAM_EDIT, SC_ENGINE, GR_NONE, {P_E0, P_E1, P_E2, P_E3}},
    {"EDIT 2", FAM_EDIT, SC_ENGINE, GR_NONE, {P_E4, P_E5, P_E6, P_E7}},
    {"EDIT 3", FAM_EDIT, SC_TRACK, GR_NONE, {P_X0, P_X1, P_X2, P_X3}},   /* (2.6) an engine's own values (page_shown) */
    {"EDIT 4", FAM_EDIT, SC_TRACK, GR_NONE, {P_X4, P_X5, P_X6, P_X7}},
#if LNP_SEQ_UI
    {"FILTER", FAM_EDIT, SC_TRACK, GR_NONE, {P_FTYPE, P_E4, P_E5, P_E7}},   /* ANALOG only (2.6, Felucca 1.5): TYPE CUT
                                                                          * RES KTR (page_shown) */
#else
    {"FILTER", FAM_EDIT, SC_TRACK, GR_NONE, {P_FTYPE, 0xFF, 0xFF, 0xFF}},   /* (LIVEnPERF, Jim N7: the TYPE only; CUT
                                                                          * RES KTR are EDIT 2's, FLT) */
#endif
    {"VOICE", FAM_EDIT, SC_TRACK, GR_NONE, {P_VOICE, P_GLIDE, P_GLMODE, P_PRIO}},
    {"VOICE 2", FAM_EDIT, SC_TRACK, GR_NONE, {P_ALLOC, P_DETUNE, P_PAN, P_MUTE}},
    {"VINTAGE", FAM_EDIT, SC_TRACK, GR_NONE, {P_VINT, 0xFF, 0xFF, 0xFF}},   /* every engine's (page_shown, voice.c) */
#if BOARD_SMK37
    {"PRESSURE", FAM_EDIT, SC_TRACK, GR_LAT, {0xFF, 0xFF, 0xFF, 0xFF}},   /* LIVEnPERF 0.6: AFTERTOUCH (lnp_smk.c) */
#endif
#if LNP_SEQ_UI
    {"GLOBAL", FAM_GLO, SC_GLOBAL, GR_NONE, {G_BPM, G_SWING, G_CLOCK, G_TUNE}},
    {"MASTER", FAM_GLO, SC_GLOBAL, GR_NONE, {G_DUST, G_DUCK, G_FILT, G_ROLL}},
    {"SYSTEM", FAM_GLO, SC_GLOBAL, GR_NONE, {G_MIDI, G_SYNC, G_ROUTE, G_INFO}},
    {"DRUMS", FAM_GLO, SC_GLOBAL, GR_NONE, {G_DRCH, G_DRLVL, G_DRREV, G_DRDLY}},   /* GM kit on MIDI ch 10 */
    {"MIDI", FAM_GLO, SC_GLOBAL, GR_NONE, {G_CH1, G_CH2, G_CH3, G_DRCH}},   /* 2.6: each track's channel, the drums' too */
    {"MIDI 2", FAM_GLO, SC_GLOBAL, GR_NONE, {G_ROUTE, G_CHOTH, G_MIDI, G_BEND}},   /* 2.6: IN, OTHER, OUT, BEND: every MIDI
                                                                           * setting in these two pages (IN and OUT on
                                                                           * SYSTEM too, the drums' channel on DRUMS) */
    {"MIDI 3", FAM_GLO, SC_GLOBAL, GR_NONE, {G_FXCH, G_DRMAP, G_RMCH, G_CLKOUT}},   /* 2.7: the punch-in FX over MIDI */
    {"TEXTURE", FAM_GLO, SC_GLOBAL, GR_NONE, {G_TXSRC, G_TXLVL, G_TXTONE, G_TXMOVE}},   /* 2.6: the bed under the mix */
    {"TEXTURE 2", FAM_GLO, SC_GLOBAL, GR_NONE, {G_TXRATE, G_TXWHEN, G_TXDUCK, 0xFF}},
#else   /* LIVEnPERF (Jim, 2026-12-04, the GLO review): BPM and SWING the song's; DUST and FILT on the STAGE knobs; the
         * drums' LVL, REV and DLY their sound's (KIT, FX); IN / OUT and the drums' channel once; ROLL, FX CH, RMT and
         * TEXTURE gone; the CPU on SETUP; DR MAP on MIDI 3 */
    {"GLOBAL", FAM_GLO, SC_GLOBAL, GR_NONE, {G_CLOCK, G_TUNE, G_SYNC, G_CLKOUT}},
    {"PLAY", FAM_GLO, SC_GLOBAL, GR_LPLAY, {0xFF, 0xFF, 0xFF, 0xFF}},   /* (v0.3: QUANT, COUNT IN; DUCK, MASTER's) */
    {"VELO", FAM_GLO, SC_GLOBAL, GR_LVEL, {0xFF, 0xFF, 0xFF, 0xFF}},   /* (LIVEnPERF 1.1, Jim) the keys' and MIDI's curve */
    {"MIDI", FAM_GLO, SC_GLOBAL, GR_LMCH, {0xFF, 0xFF, 0xFF, 0xFF}},   /* (0.5, Jim: PLAY, CTRL, PEDAL, MULTI; IN, OTHER */
#endif                                                                     /* set by them, lnp_rmt.c) */
#if LNP_SEQ_UI
    {"MIDI 4", FAM_GLO, SC_GLOBAL, GR_LMIDI, {0xFF, 0xFF, 0xFF, 0xFF}},   /* LIVEnPERF: SHOW CH, PC (lnp_song.c) */
    {"MIDI 5", FAM_GLO, SC_GLOBAL, GR_LPED, {0xFF, 0xFF, 0xFF, 0xFF}},   /* LIVEnPERF 8: the pedal's map (lnp_song.c) */
#else
    {"MIDI 2", FAM_GLO, SC_GLOBAL, GR_LMIDI, {0xFF, 0xFF, 0xFF, 0xFF}},   /* PC, OUT, BEND, DR MAP (lnp_pages.c) */
    {"MIDI 3", FAM_GLO, SC_GLOBAL, GR_LTCH, {0xFF, 0xFF, 0xFF, 0xFF}},   /* the tracks' channels (MULTI) */
    {"PEDALS", FAM_GLO, SC_GLOBAL, GR_LPED, {0xFF, 0xFF, 0xFF, 0xFF}},   /* the pedal's map (lnp_song.c) */
    {"REMOTE", FAM_GLO, SC_GLOBAL, GR_LRMT, {0xFF, 0xFF, 0xFF, 0xFF}},   /* (0.5) the MIDI remote's map (lnp_rmt.c) */
#if LNP_FADERS
    {"FADERS", FAM_GLO, SC_GLOBAL, GR_LFAD, {0xFF, 0xFF, 0xFF, 0xFF}},   /* (0.6) the SMK-37's faders (2.0: lnp_pads.c) */
#endif
#endif
#if !LNP_SEQ_UI
    {"SETUP", FAM_GLO, SC_GLOBAL, GR_LSETUP, {0xFF, 0xFF, 0xFF, 0xFF}},   /* LIVEnPERF: KNOBS, VELO, TIPS; CALIB, RESET */
    {"SETUP 2", FAM_GLO, SC_GLOBAL, GR_LSET2, {0xFF, 0xFF, 0xFF, 0xFF}},   /* LIVEnPERF 1.0: LIGHTS OUTPUT LOWCUT USB (no menu) */
    {"USB", FAM_GLO, SC_GLOBAL, GR_LUSB, {0xFF, 0xFF, 0xFF, 0xFF}},   /* LIVEnPERF 2.7: RATE, what a computer may record at */
#if BOARD_SMK37
    {"BUTTONS", FAM_GLO, SC_GLOBAL, GR_LMAP, {0xFF, 0xFF, 0xFF, 0xFF}},   /* LIVEnPERF 0.6: the SMK-37's button map (lnp_pages.c) */
#endif
    {"INFO", FAM_GLO, SC_GLOBAL, GR_LINFO, {0xFF, 0xFF, 0xFF, 0xFF}},   /* LIVEnPERF 0.6: the version, the model, the credits */
#if LNP_LNGP
    {"LANGUAGE", FAM_GLO, SC_GLOBAL, GR_LLANG, {0xFF, 0xFF, 0xFF, 0xFF}},   /* LIVEnPERF 2.5: English or the loaded one;
                                                          * the last, the PRESETS knob to its end (lnp_lng.c) */
#endif
#endif
    /* LIVEnPERF: the SAVE pages by level (lnp_ui.c lnp_level). 2.1 (Jim 2026-12-18, the presets first): 1 the lists
     * PRESETS, BANKS, BANK LIST in this order; 2 the bank's pages PLACES, BANK, NAME, DRUMS, LAYER (MIX after them);
     * GROOVES (SEQ). SAVE tapped goes a level down, HOME up, the PRESETS knob (SELECT's role) walks a level's pages.
     * LIVEnPERF 2.2 (Jim, 2.1 on the unit): PRESETS is ALL PRESETS, PLACES is BANK PRESETS, BANK LIST is BANK ORDER;
     * the lists are four, in the order of these four rows (the one table of it): BANK PRESETS 1/4, BANKS, ALL
     * PRESETS, BANK ORDER 4/4; the bank's pages BANK 1/5 .. MIX 5/5 */
#if !LNP_SEQ_UI
    {"BANK PRESETS", FAM_SAVE, SC_GLOBAL, GR_LSND, {0xFF, 0xFF, 0xFF, 0xFF}},   /* (SOUNDS) the bank's 16 places (LIVEnPERF 2.2: was PLACES) */
    {"BANKS", FAM_SAVE, SC_GLOBAL, GR_LLIB, {0xFF, 0xFF, 0xFF, 0xFF}},     /* (SONGS) SLOT LOAD ERASE SAVE */
    {"ALL PRESETS", FAM_SAVE, SC_GLOBAL, GR_BROWSE, {0xFF, 0xFF, 0xFF, 0xFF}},   /* LIVEnPERF 1.4.1 BROWSE: every preset (2.2: was PRESETS) */
    {"BANK ORDER", FAM_SAVE, SC_GLOBAL, GR_LSET, {0xFF, 0xFF, 0xFF, 0xFF}},   /* (SETLIST, lnp_song.c) POS MOVE LOAD (2.2: was BANK LIST) */
#else
    {"SETLIST", FAM_SAVE, SC_GLOBAL, GR_LSET, {0xFF, 0xFF, 0xFF, 0xFF}},   /* LIVEnPERF (lnp_song.c): POS SONG MOVE GO */
    {"SONGS", FAM_SAVE, SC_GLOBAL, GR_LLIB, {0xFF, 0xFF, 0xFF, 0xFF}},     /* SLOT LOAD ERASE SAVE */
#endif
#if LNP_SEQ_UI                                          /* (LIVEnPERF: PRESETS and USER beside SOUNDS, below) */
    {"PRESETS", FAM_SAVE, SC_GLOBAL, GR_BROWSE, {0xFF, 0xFF, 0xFF, 0xFF}},   /* browser: PRESETS knob / KNOB 1 */
    {"USER", FAM_SAVE, SC_GLOBAL, GR_USER, {0xFF, 0xFF, 0xFF, 0xFF}},       /* user presets: SLOT LOAD ERASE SAVE */
#endif
#if LNP_SEQ_UI                                          /* (LIVEnPERF, obs. 2: SECTION out of the interface) */
    {"SECTION", FAM_SAVE, SC_GLOBAL, GR_SLOTS, {G_SLOT, 0xFF, G_LOAD, G_SAVE}},   /* ("PROJECT" before 2.7) */   /* (KNOB 2: ERASE, 2.6: ui_input.c) */
#endif
#if LNP_SEQ_UI                                          /* (LIVEnPERF: no TOOLS; INIT is a SOUNDS action) */
    {"TOOLS", FAM_SAVE, SC_GLOBAL, GR_NONE, {G_CLRSEQ, G_INITSND, 0xFF, G_NEWPRJ}},
#endif
#if LNP_SEQ_UI
    {"SONG", FAM_SAVE, SC_GLOBAL, GR_LSONG, {0xFF, 0xFF, 0xFF, 0xFF}},     /* BPM KEY SCALE SIG */
#else
    {"BANK", FAM_SAVE, SC_GLOBAL, GR_LSONG, {0xFF, 0xFF, 0xFF, 0xFF}},     /* (LIVEnPERF 2.1: was SONG) BPM KEY SCALE SIG */
#endif
    {"NAME", FAM_SAVE, SC_GLOBAL, GR_LNAME, {0xFF, 0xFF, 0xFF, 0xFF}},     /* the loaded song's name: POS CHAR DEL SAVE */
    {"PARTS", FAM_SAVE, SC_GLOBAL, GR_LSCN, {0xFF, 0xFF, 0xFF, 0xFF}},    /* SCENE, the sound of tracks 1..3 */
    {"PART DRUMS", FAM_SAVE, SC_GLOBAL, GR_LSCN2, {0xFF, 0xFF, 0xFF, 0xFF}}, /* DRUMS on / off, FX, ERASE */
    {"PART FILL", FAM_SAVE, SC_GLOBAL, GR_LSCNF, {0xFF, 0xFF, 0xFF, 0xFF}}, /* (v0.3) a drum fill into the part */
    {"PART ARP", FAM_SAVE, SC_GLOBAL, GR_LSCN3, {0xFF, 0xFF, 0xFF, 0xFF}}, /* tracks 1..3's arpeggiator */
    {"PART LINK", FAM_SAVE, SC_GLOBAL, GR_LSCNL, {0xFF, 0xFF, 0xFF, 0xFF}}, /* 6.4: tracks 1..3 played together by the keys */
    {"PART NAME", FAM_SAVE, SC_GLOBAL, GR_LSCNN, {0xFF, 0xFF, 0xFF, 0xFF}}, /* the scene's name and colour: POS CHAR COLOR */
#if LNP_SEQ_UI                                          /* (LIVEnPERF 2.1: PLACES and PRESETS above) */
    {"SOUNDS", FAM_SAVE, SC_GLOBAL, GR_LSND, {0xFF, 0xFF, 0xFF, 0xFF}},    /* the song's 8 sounds: SOUND TO-TRK STORE CLEAR */
#endif
    {"GROOVES", FAM_SAVE, SC_GLOBAL, GR_LGRV, {0xFF, 0xFF, 0xFF, 0xFF}},  /* 7.2: GROOVE LOAD SAVE CLEAR (DRUMS > GRID edits) */
    {"ARP", FAM_ARP, SC_TRACK, GR_NONE, {P_AMODE, P_ARATE, P_AOCT, P_AGATE}},   /* (2.7.2: its values large, as ARP 2:
                                                       * GR_ARP was never drawn, the middle stayed empty) */
    {"ARP 2", FAM_ARP, SC_TRACK, GR_NONE, {P_ASWING, P_APROB, P_AHOLD, P_AORDER}},
    {"ARP PAT", FAM_ARP, SC_TRACK, GR_LPAT, {0xFF, 0xFF, 0xFF, 0xFF}},   /* LIVEnPERF 6.3: the PAT notes: REC UNDO CLEAR MODE (lnp_song.c) */
    {"PAT BANK", FAM_ARP, SC_TRACK, GR_LPBK, {0xFF, 0xFF, 0xFF, 0xFF}},  /* LIVEnPERF 0.9: the pattern bank: see, DELETE */
    {"NOTES", FAM_SEQ, SC_STEP, GR_ROLL, {0, 1, 2, 3}},   /* (2.7.2: the NOTES editor; "STEP" before) */
    {"PATTERN", FAM_SEQ, SC_TRACK, GR_STEPS, {P_SLEN, P_SDIV, P_SSWING, P_SGATE}},
    {"SONG", FAM_SEQ, SC_SONG, GR_NONE, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"TRACKS", FAM_TRK, SC_TRK, GR_TRK, {0, 1, 2, 3}},   /* REC button; TRACK LEVEL LEN PAN */
    {"DRUMS", FAM_TRK, SC_DRUM, GR_NONE, {0xFF,0xFF,0xFF,0xFF}},
};
#define NPAGES (sizeof(PAGES) / sizeof(PAGES[0]))

/* the drum track has no sound of its own: it uses the global pages (not the preset
 * pages, nor TOOLS > INIT: page_desc), STEP, PATTERN, SLICER and TRACKS; every other page
 * shows "DRUM TRACK" */
static int page_for_drum(const page_t *pg)
{
    if (pg->scope == SC_STEP)                       /* (2.4) the synth steps' roll: the drums have their grid. Reached */
        return 0;                                   /* by ALGO from a synth track, it drew the drum steps as notes */
    if (pg->scope == SC_GLOBAL)
        return pg->graph != GR_BROWSE && pg->graph != GR_USER;
    return pg->scope != SC_ENGINE && (pg->scope != SC_TRACK || pg->fam == FAM_SEQ || pg->graph == GR_SLCR ||
                                      pg->graph == GR_INS || pg->id[0] == P_TFLT);   /* (2.7.2: FX > FILTER too, the
                                                       * track's filter: the drums have it since 2.4, the page was
                                                       * greyed "DRUM TRACK") */
}
/* a page the buttons and SELECT reach on the selected track: EDIT > FILTER (TYPE) on ANALOG only */
static int lnp_page_hidden(const page_t *pg);       /* LIVEnPERF 2.3: GLO > PLAYER CH only with MULTI (lnp_ui.c) */
/* (2.7) the value a page's place turns: its id, or for a row of the panel the selected track's engine's knob there
 * (0xFF: none) */
/* LIVEnPERF 2.7 (Jim 2026-12-25; UX fm1-interruptores-con-giro): on a board without pads a synth's switch is a place of
 * its panel, one switch a place: turned right it is on, left off (lnp_ui.c lnp_panel_sw). A switch is a bit of a value
 * the sound already has, so a stored sound is what it was: bits = (value + off) & msk. A row here takes the place the
 * engine's list has there (or its empty one); the list itself, the J Edition's too, stays as it is.
 * J-106 (eng_dco.c: WAVE = P_E0 SAW, PLS, S+P, OFF; VCA = P_X1 ENV, GATE; CHORUS = P_E7 OFF, I, II, I+II), its last page:
 * RANGE as it was, then PLS, SAW, the VCA's ENV; CHORUS I and II */
#ifndef LNP_PANEL_SW                 /* (the J-106's: the FM-1; J-OBX's, bits with no other knob: every board) */
#define LNP_PANEL_SW LNP_PANEL_SHORT
#endif
typedef struct { uint8_t eng, place, id, bit, off, msk, sec; char name[6]; } lnp_sw_t;
#if LNP_PANEL_SW || LNP_OBX
static const lnp_sw_t LNP_SW[] = {
#if LNP_PANEL_SW
    {ENGI_DCO, 17, P_E0, 1, 1, 3, JE_N_DCO, "PLS"}, {ENGI_DCO, 18, P_E0, 0, 1, 3, JE_N_DCO, "SAW"},
    {ENGI_DCO, 19, P_X1, 0, 1, 1, JE_N_VCA, "ENV"},
    {ENGI_DCO, 20, P_E7, 0, 0, 3, JE_N_CHORUS, "I"}, {ENGI_DCO, 21, P_E7, 1, 0, 3, JE_N_CHORUS, "II"},
#endif
#if LNP_OBX
    {ENGI_OBX, 17, P_X4, 0, 0, 15, JE_N_LFO, "OSC 1"}, {ENGI_OBX, 18, P_X4, 1, 0, 15, JE_N_LFO, "OSC 2"},
    {ENGI_OBX, 19, P_X12, 3, 0, 31, JE_N_LFO, "FILT"},
    {ENGI_OBX, 20, P_X4, 2, 0, 15, JE_N_LFO, "PWM 1"}, {ENGI_OBX, 21, P_X4, 3, 0, 15, JE_N_LFO, "PWM 2"},
    {ENGI_OBX, 26, P_X12, 0, 0, 31, JE_N_FILTER, "OSC 1"}, {ENGI_OBX, 27, P_X12, 1, 0, 31, JE_N_FILTER, "OSC 2"},
    {ENGI_OBX, 28, P_X12, 2, 0, 31, JE_N_FILTER, "HALF"},
    {ENGI_OBX, 24, P_X1, 0, 0, 1, JE_N_OSC, "SYNC"}, {ENGI_OBX, 25, P_X0, 0, 0, 1, JE_N_OSC, "F-ENV"},
    {ENGI_OBX, 31, P_X6, 0, 0, 1, JE_N_FILTER, "TRACK"},
#endif
};
#endif
static const lnp_sw_t *lnp_sw_at(uint32_t eng, uint32_t place)   /* the switch at a place of the engine's panel, or 0 */
{
#if LNP_PANEL_SW || LNP_OBX
    uint32_t i;
    for (i = 0; i < sizeof LNP_SW / sizeof LNP_SW[0]; i++)
        if (LNP_SW[i].eng == eng && LNP_SW[i].place == place)
            return &LNP_SW[i];
#endif
    (void)eng, (void)place;
    return 0;
}
static uint32_t page_id(const page_t *pg, uint32_t slot)
{
    uint32_t id = pg->id[slot];
    if (pg->scope == SC_TRACK && id >= P_PK0 && id < P_PK0 + P_PKN) {
        const engine_t *e = ENGINES[TSEL->eng_req % NENGINES];
        id -= P_PK0;
        if (is_drum(TSEL))
            return 0xFFu;
        if (e->panel) {
            const lnp_sw_t *w = lnp_sw_at(TSEL->eng_req % NENGINES, id);
            id = w ? w->id : id < e->panel->n ? e->panel->k[id].id : 0xFFu;
            return e->sw && id >= P_SW0 && id < P_SW0 + P_SWN && e->sw->sw[id - P_SW0].ml ? e->sw->sw[id - P_SW0].ml : id;
        }
        return id < 8u && e->edit[id].label && e->edit[id].label[0] != '-' ? P_E0 + id : 0xFFu;   /* (its EDIT 1, EDIT 2) */
    }
    return id;
}
static int page_shown(const page_t *pg)
{
    if (pg->scope == SC_TRACK && pg->id[0] >= P_PK0 && pg->id[0] < P_PK0 + P_PKN)   /* (2.7: a row with a knob) */
        return is_drum(TSEL) ? pg->id[0] < P_PK0 + 8u :   /* (the drums: two pages that say so, as EDIT 1 and EDIT 2 did) */
               (page_id(pg, 0) & page_id(pg, 1) & page_id(pg, 2) & page_id(pg, 3)) != 0xFFu;
    if (PK_ON && (pg->scope == SC_ENGINE || (!is_drum(TSEL) &&
        (ENGINES[TSEL->eng_req % NENGINES]->panel && pg->scope == SC_TRACK && pg->id[0] >= P_X0 && pg->id[0] < P_X0 + 8u))))
        return 0;                                        /* (2.7: the panel's rows are the EDIT pages) */
    if (pg->scope == SC_TRACK && pg->id[0] == CZ_DA && !is_drum(TSEL) && TSEL->eng_req == ENGI_PHASE && CZ_ISFULL(TSEL->p))
        return 0;                                        /* (2.7: ENV DCW: a complete tone's envelopes are on its panel) */
    if (pg->scope == SC_TRACK && pg->id[0] >= P_X0 && pg->id[0] < P_NALL) {   /* (2.6: none of the page's four, no page) */
        const engine_t *e = ENGINES[TSEL->eng_req % NENGINES];
        uint32_t i, n = 0;
        for (i = 0; i < 4u && pg->id[i] != 0xFFu; i++)
            n |= eng_x(e, pg->id[0] - P_X0 + i)->label[0] != '-';
        return !is_drum(TSEL) && n;
    }
    return (pg->id[0] != P_FTYPE || (!is_drum(TSEL) && TSEL->eng_req % NENGINES == 0u)) && !lnp_page_hidden(pg);
}

static const param_desc_t *page_desc(const page_t *pg, uint32_t slot, int16_t **valp)
{
    uint32_t id = page_id(pg, slot);
    if (id == 0xFFu || (is_drum(TSEL) && (!page_for_drum(pg) || (pg->scope == SC_GLOBAL && id == G_INITSND)))) {
        *valp = 0;
        return 0;
    }
    if (pg->scope == SC_STEP || pg->scope == SC_TRK ||
        (pg->scope == SC_TRACK && id >= P_SW0 && id < P_SW0 + P_SWN)) {   /* (2.7: over several values: lnp_ui.c lnp_panel_vp) */
        *valp = 0;
        return 0;
    }
    if (pg->scope == SC_GLOBAL) {
        *valp = &song.g[id];
        return &GP[id];
    }
    {   /* (2.6) ENV DEST's FLT of J-8 and J-OBX is EDIT 1's ENV; a value that follows another shows it */
        const engine_t *e = ENGINES[TSEL->eng_req % NENGINES];
        uint32_t v = id;
        if (!is_drum(TSEL) && id == P_ED_FLT && e->fltv)
            v = e->fltv;
        else if (!is_drum(TSEL) && id >= P_X0 && id != P_VINT && e->xshow)
            v = e->xshow(TSEL, id);
        *valp = &TSEL->p[v];
    }
    return track_desc(TSEL, id);
}
/* (2.6) the player is about to turn value id of t (engine_t.touch): what to say, 0 nothing */
static const char *param_touch(track_t *t, uint32_t id)
{
    const engine_t *e = ENGINES[t->eng_req % NENGINES];
    return id >= P_X0 && id < P_VINT && e->touch && !is_drum(t) ? e->touch(t, id) : 0;
}
