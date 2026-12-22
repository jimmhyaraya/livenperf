/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Physical panel: which matrix button / encoder carries which printed label.
 * The default table can be overridden by HARDWARE CALIBRATION (hold OCT- and
 * OCT+ while powering on), which asks for each label in turn. The learned
 * table lives in .noinit and, with FELUCCA_FLASH, in flash with the settings
 * (project.c). */
#ifndef FM1_NBTN                         /* (host tests with their own input stand-ins: the FM-1's) */
#define FM1_NBTN 14u
#endif
#ifndef FM1_NENC
#define FM1_NENC 7u
#endif
/* (B_SCL: the button printed SEL, the key / scale button between FX and ENV) */
enum { B_FX, B_SCL, B_ENV, B_LFO, B_EDIT, B_GLO, B_HOME, B_SAVE, B_ARP, B_SEQ, B_PLAY, B_REC,
       B_OCTDN, B_OCTUP, NB };
enum { EN_SELECT, EN_ALGO, EN_PRESET, EN_K1, EN_K2, EN_K3, EN_K4, NE };
static const char *const B_NAME[NB] = {"FX", "SEL", "ENV", "LFO", "EDIT", "GLO", "HOME", "SAVE",
                                        "ARP", "SEQ", "PLAY", "REC", "OCT-", "OCT+"};
#if BOARD_SMK37
/* SMK-37: the knobs where the FM-1 has them (Jim 2026-12-08, on the Pro): K1 MASTER (smk_input.h SMK_ENC_MASTER),
 * K4 ALGORITHM, K5-K8 its KNOB 1-4 on the right; 1.0 (Jim 2026-12-09): K2 PRESETS (the levels), K3 SELECT (the pages),
 * the FM-1's two swapped */
static const char *const E_NAME[NE] = {"K3 SELECT", "K4 ALGORITHM", "K2 PRESETS", "K5", "K6", "K7", "K8"};
/* (LIVEnPERF 0.9.3, Jim on the Elite) HARDWARE CALIBRATION asks for each button by the name printed where the factory
 * map has it (PRESS SCALE for SEL), not the FM-1's */
static const char *const B_CAL[NB] = {"FX", "SCALE", "CHORD", "NOTE REPEAT", "BT", "GLOBE", "PATCH", "PARA", "ARP", "SEQ",
                                       "SEQ PLAY", "SEQ REC", "OCTAVE-", "OCTAVE+"};
#define PANEL_MAGIC 0x4C4E5334u          /* "LNS4" (LIVEnPERF, SMK-37): bump when PANEL_DEFAULT changes */
#define PANEL_MAGIC_K23 0x4C4E5333u      /* "LNS3": before 1.0, K2 SELECT and K3 PRESETS (panel_up) */
#else
/* LIVEnPERF 1.4.2 (Jim 2026-12-15, after the SMK-37 and the VIBE port): the FM-1's two swapped as well. The knob printed
 * SELECT goes through the levels (the role PRESETS, the "drill"), the one printed PRESETS turns the pages (the role
 * SELECT): HARDWARE CALIBRATION asks for each role by the knob printed where it is now */
static const char *const E_NAME[NE] = {"PRESETS", "ALGORITHM", "SELECT", "KNOB 1", "KNOB 2",
                                        "KNOB 3", "KNOB 4"};
#define B_CAL B_NAME                     /* (HARDWARE CALIBRATION: the buttons as printed) */
#define PANEL_MAGIC 0x50414E36u          /* "PAN6": bump when PANEL_DEFAULT changes (1.4.2: SELECT / PRESETS swapped) */
#define PANEL_MAGIC_K23 0x50414E35u      /* "PAN5": before 1.4.2 (panel_up) */
#endif

typedef struct {
    uint32_t magic;
    uint8_t btn[NB];             /* matrix button id (0..13) per label */
    uint8_t enc[NE];             /* matrix encoder (0..6) per role */
    int8_t dir[NE];              /* +1 / -1 so that clockwise is + */
} panel_t;
panel_t panel __attribute__((section(".noinit")));

#if BOARD_SMK37
/* SMK-37 (smk_input.h button ids; Jim 2026-12-08, on the Pro): the navigation where the FM-1 has it, the bottom-left
 * pair PATCH = HOME, PARA = SAVE; the others by their printed name: FX, ARP, SEQ as printed, SCALE = SEL, CHORD = ENV,
 * NOTE REPEAT = LFO, GLOBE = GLO, BT = EDIT (no Bluetooth here), SEQ PLAY = PLAY, SEQ REC = REC, OCTAVE- / + as
 * printed. KNOB BANK, FADER BANK, < and > are the SMK's own (ui_input.c). Encoder e is the knob printed K(e + 1), in one
 * row (smk_input.h). HARDWARE CALIBRATION (OCT- + OCT+ at power-on, or GLO > SETUP > SYSTEM) re-teaches all of it. */
static const panel_t PANEL_DEFAULT = {
    PANEL_MAGIC,
    {14, 8, 9, 7, 11, 10, 12, 13, 6, 15, 16, 17, 4, 5},   /* (PARA = SAVE, BT = EDIT) */
    {2, 3, 1, 4, 5, 6, 7},                           /* SELECT = K3, ALGORITHM = K4, PRESETS = K2, KNOB 1-4 = K5-K8 */
    {1, 1, 1, 1, 1, 1, 1},
};
#else
static const panel_t PANEL_DEFAULT = {
    PANEL_MAGIC,
    {2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 0, 1},   /* PLAY = 12, REC = 13 */
    {6, 1, 0, 2, 3, 4, 5},                           /* (1.4.2) SELECT = enc 6 (printed PRESETS), ALGORITHM = enc 1,
                                                      * PRESETS = enc 0 (printed SELECT) */
    {1, 1, 1, 1, 1, 1, 1},
};
#endif

UI_SMALL static int panel_up(panel_t *q)                  /* (1.0 SMK, 1.4.2 FM-1) a map from before: SELECT and PRESETS swapped, as taught */
{
    uint8_t e = q->enc[EN_SELECT];
    int8_t d = q->dir[EN_SELECT];
    if (q->magic != PANEL_MAGIC_K23)
        return 0;
    q->enc[EN_SELECT] = q->enc[EN_PRESET], q->dir[EN_SELECT] = q->dir[EN_PRESET];
    q->enc[EN_PRESET] = e, q->dir[EN_PRESET] = d;
    q->magic = PANEL_MAGIC;
    return 1;
}

UI_SMALL static void panel_init(void)                     /* also after a flash load: ids are used as array indexes and shifts */
{
    uint32_t i, ok = (panel_up(&panel), panel.magic == PANEL_MAGIC);
    for (i = 0; ok && i < NB; i++)
        ok = panel.btn[i] < FM1_NBTN;
    for (i = 0; ok && i < NE; i++)
        ok = panel.enc[i] < FM1_NENC && (panel.dir[i] == 1 || panel.dir[i] == -1);
    if (!ok)
        panel = PANEL_DEFAULT;
}

UI_SMALL static uint32_t panel_btn_of(uint32_t matrix_id)        /* label of a matrix button, NB if none */
{
    uint32_t b;
    for (b = 0; b < NB; b++)
        if (panel.btn[b] == matrix_id)
            return b;
    return NB;
}

UI_SMALL static void panel_led(uint32_t label, int on) { fm1_led_key(panel.btn[label], on); }

/* steps of a role, + = clockwise */
static uint32_t ui_input_ms;                    /* the last button, key or knob turn (ui_input.c; autosave) */
/* the knobs (roles, bit per EN_*) not to be read again in this UI pass (ui_input: a layer took them, #102 of
 * Felucca): panel_enc returns 0 and leaves their detents for the next pass */
static uint32_t enc_hold;
UI_SMALL static int32_t panel_enc(uint32_t role)
{
    int32_t s;
    if ((enc_hold >> role) & 1u)
        return 0;
    s = fm1_enc_take(panel.enc[role]) * panel.dir[role] + lnp_on_enc(role);   /* (LIVEnPERF: the MIDI remote) */
    if (s)
        ui_input_ms = fm1_ms, lnp_turned = 1,      /* a knob turning is not idle either: autosave waits (LIVEnPERF 1.4.3: */
        lnp_touched |= (uint8_t)(1u << role);      /* nor is a question armed still asked, QA QF-03; 2.1 N21-01: which) */
    return s;
}

/* user settings that survive a reset */
#define SETTINGS_MAGIC 0x53455433u              /* "SET3" */
struct { uint32_t magic, palette, lowcut, zoom; } settings __attribute__((section(".noinit")));

/* the lights (menu LIGHTS / KEYS / NOTES), for playing in the dark: kept in flash with the settings
 * (project.c persist_t.lights), read at every boot; not in .noinit, so nothing there moves. The same
 * word keeps SYNC and the REC screen's MODE / START (seq.c rec_tempo, rec_count) */
enum { LIGHTS_OFF, LIGHTS_LOW, LIGHTS_MID, LIGHTS_HIGH, LIGHTS_N };
enum { KEYS_OFF, KEYS_C, KEYS_WHITE, KEYS_ALL, KEYS_N };   /* (ALL: SLOOP 2.4; an older SLOOP reads it as OFF) */
static uint8_t lights_lvl = LIGHTS_LOW, lights_keys;   /* (LIVEnPERF 1.0.1: LOW from the factory, the lights' rule) */
static uint8_t lights_notes;                   /* 1: on a synth track the sounding notes light their keys */
static uint8_t lights_sync;                    /* GLO > SYSTEM > SYNC (G_SYNC), kept here: 0 INT, 1 USB, 2 TRS */
static uint8_t lights_mout;                    /* GLO > SYSTEM > MIDI (G_MIDI): 1 = the sequencer goes to MIDI OUT too */
static uint8_t lights_min;                     /* GLO > SYSTEM > IN (G_ROUTE): 0 NOTES, 1 CLOCK only, 2..17 (2.6) CH 1..16 only */
/* 2.6: GLO > MIDI CH1 CH2 CH3, GLO > DRUMS > CH, GLO > MIDI > OTHER: settings of the FM-1 (kept with the MIDI LEARN map
 * after the SYN kits: project.c midi_part), mirrored in song.g (felucca_init) */
#define MIDI_SET_DEF {1, 2, 3, 10, !LNP_SEQ_UI, 2, 0, 0, 0, 0}   /* CH1 CH2 CH3, drums, OTHER (LIVEnPERF: OFF, lnp_rmt_sync), (2.6) BEND, (2.7) FX CH, DR MAP, REMOTE,
                                                     * CLK OUT */
static uint8_t midi_set[10] = MIDI_SET_DEF;
static uint8_t fxfade;                          /* (2.7.2) FX layer SELECT (FX held): the punch-in FX fade, 0..15 (punch.c);
                                                 * a setting of the FM-1, mirrored in song.g[G_FXFADE], kept in BEND's byte */
static const uint16_t LIGHTS_NS[LIGHTS_N] = {0u, 500u, 1000u, 2000u};   /* the backlight pulse a frame (ns): a lit
                                                * LED ~95 us, the glow (landmarks) 4 us (fm1_input.h) */
static uint8_t usb_serial;                      /* menu USB SERIAL: 1 = the serial console presented (usb.c) */
static uint8_t usb_rate;                        /* menu USB RATE (2.7 beta): 0 AUTO, 1 44.1, 2 48 kHz (usb.c usb_rate_mode, at the next start) */
static uint8_t cpu1_off;                        /* menu 2ND CORE: 1 = OFF, every render unit on core 0 (cpu1.h cpu1_units);
                                                 * 2.7: ON by default (bit 26 set = OFF); core 1 starts at power-on only when ON */
static uint8_t vis_style;                       /* the visualiser's style, 0..11 (ui_vis.c) */
static uint8_t knob_accel_off;                  /* menu KNOB ACCEL (2.7): 1 = OFF, one value a detent however fast (ui_input.c accel) */
static uint8_t step_adv_off;                    /* menu SEQ > STEP ADVANCE (2.7.1): 1 = OFF, the STEP page's cursor stays where it
                                                 * is when the keys are let go (KNOB 1 moves it); kept in the MIDI part */
static uint8_t drum_preview;                    /* menu DRUM PREVIEW (2.7.1): 1 = ON, a drum sound picked with a knob is heard; OFF (the
                                                 * default): silent, for live (ui_studio.c). Kept in the MIDI part (project.c) */
UI_SMALL static uint32_t lights_word(void)
{
    return (uint32_t)lights_lvl | (uint32_t)lights_keys << 4 | (uint32_t)(lights_notes != 0u) << 8 |
           (uint32_t)(rec_tempo != 0u) << 9 | (uint32_t)(rec_count != 0u) << 10 | (uint32_t)(usb_full != 0u) << 11 |
           (uint32_t)(lights_sync % 3u) << 12 | (uint32_t)(lights_mout != 0u) << 14 | (uint32_t)(lights_min == 1u) << 15 |
           (uint32_t)(usb_serial != 0u) << 16 | (uint32_t)(vis_style % 12u) << 17 |
           (uint32_t)(lights_min >= 2u && lights_min <= 17u ? lights_min - 1u : 0u) << 21 |   /* 2.6: CH n (n 1..16; 0 none) */
           (uint32_t)(cpu1_off != 0u) << 26 |          /* 2ND CORE OFF (2.7: ON by default; 2.6 took 21..25) */
           (uint32_t)(knob_accel_off != 0u) << 27 |    /* KNOB ACCEL OFF (2.7; 0 = ON, as before 2.7) */
#if LNP_HQ
           (uint32_t)(lnp_hq ? 3u : usb_rate % 3u) << 28 |   /* GLO > AUDIO SOUND: HQ is USB RATE's unused 3 (no USB RATE on
                                                * these units; an FM-1 that gets these settings reads AUTO) */
#else
           (uint32_t)(usb_rate % 3u) << 28 |           /* USB RATE (2.7 beta; 0 = AUTO, as before) */
#endif
           (uint32_t)(theme_on != 0u) << 30 |
           (uint32_t)(rec_quant_off != 0u) << 31;      /* REC screen QUANT OFF (2.7, seq.c; 0 = ON, as before) */           /* COLOR on your theme (2.7; gfx.c; an older SLOOP shows palette) */
}
UI_SMALL static void lights_from_word(uint32_t w)
{
    lights_lvl = (uint8_t)((w & 15u) < LIGHTS_N ? (w & 15u) : LIGHTS_OFF);
    lights_keys = (uint8_t)(((w >> 4) & 15u) < KEYS_N ? ((w >> 4) & 15u) : KEYS_OFF);
    lights_notes = (uint8_t)((w >> 8) & 1u);
    rec_tempo = (uint8_t)((w >> 9) & 1u);       /* the REC screen: MODE, START (seq.c) */
    rec_count = (uint8_t)((w >> 10) & 1u);
    usb_full = (uint8_t)((w >> 11) & 1u);       /* menu USB AUDIO (fx.c) */
    lights_sync = (uint8_t)(((w >> 12) & 3u) % 3u);
    lights_mout = (uint8_t)((w >> 14) & 1u);    /* GLO > SYSTEM > MIDI (seq.c) */
    lights_min = (uint8_t)((w >> 15) & 1u);     /* GLO > SYSTEM > IN (seq.c) */
    if (((w >> 21) & 31u) >= 1u && ((w >> 21) & 31u) <= 16u)
        lights_min = (uint8_t)(((w >> 21) & 31u) + 1u);   /* 2.6: CH n (an older SLOOP reads NOTES) */
    usb_serial = (uint8_t)((w >> 16) & 1u);
    vis_style = (uint8_t)(((w >> 17) & 15u) % 12u);   /* the visualiser (ui_vis.c); 0 in 2.3 = OSCILLOSCOPE */     /* menu USB SERIAL (usb.c usb_cdc_on, at the next start); 0 in 2.3 = OFF */
    cpu1_off = (uint8_t)((w >> 26) & 1u);       /* menu 2ND CORE (ui_menu.c); 2.7: bit 26 set = OFF, so any older settings
                                                 * word (2.6 and before: 0) reads as ON, the two-core SLOOP (an early 2.7 beta
                                                 * set it for ON: that FM-1 reads OFF once) */
    cpu1_units = cpu1_off ? 0 : -1;
    knob_accel_off = (uint8_t)((w >> 27) & 1u);  /* menu KNOB ACCEL (2.7): an older word reads ON */
    usb_rate = (uint8_t)(((w >> 28) & 3u) % 3u); /* menu USB RATE (2.7 beta): an older word reads AUTO */
#if LNP_HQ
    HQ_SET(((w >> 28) & 3u) == 3u);              /* SOUND: an older word, or an FM-1's, reads ORIGINAL */
#endif
    theme_on = (uint8_t)((w >> 30) & 1u);
    rec_quant_off = (uint8_t)((w >> 31) & 1u);  /* REC screen QUANT (2.7): an older word reads ON */        /* menu COLOR on your theme (2.7, gfx.c): shown once it is there */
}

static void settings_save(void);              /* project.c: flash copy (FELUCCA_FLASH) */
static uint8_t settings_later;                 /* changed while playing: saved once stopped (project.c) */

UI_SMALL static void settings_init(void)
{
    if (settings.magic != SETTINGS_MAGIC || settings.palette >= NPALETTES) {
        settings.magic = SETTINGS_MAGIC;
        settings.palette = LNP_SEQ_UI ? 4u : 1u;   /* MONO (SLOOP's default); LIVEnPERF: AMBER (its identity) */
        settings.lowcut = 0;
        settings.zoom = 0;                     /* large readout of the touched value: off */
    }
    palette_set(settings.palette);
    fx_lowcut = (uint8_t)(settings.lowcut != 0);
}
