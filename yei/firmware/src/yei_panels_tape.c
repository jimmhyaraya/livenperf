/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition 0.5 (Jim 2026-12-20): J-TAPE's panel, a tape-replay keyboard in the spirit of the 60s / 70s ones (TAPE,
 * eng_tape.c, engine 18), on the panel framework (yei_panel.h). The tapes are not in the firmware: the Yei editor
 * loads one set (FLUTE, STRINGS or CHOIR) into the user sample slots; without them J-TAPE plays a sine and says
 * "NO TAPES - SEE EDITOR". The status bar names the set loaded.
 *   K1..K8   TAPE: WOW, FLUTTER, TONE, DRIVE, HISS, DRIFT (each key's own tuning), TUNE (+-12 st), LEVEL
 *            PLAY: ATTACK, DECAY, SUSTAIN, RELEASE, VIB DEPTH, LFO RATE, CHORUS, SPREAD
 *            FX:   J-106's
 *   PADS     KNOBS RANGE (TAP: the framework's) | OCT - / OCT 0 / OCT + (TUNE -12 / 0 / +12) | WOW FLUTTER HISS DRIVE
 *            (switches: off keeps the amount) | DARK (TONE 20, again: back) | MONO | GLIDE | SWELL (ATTACK 95) | LONG
 *            (RELEASE 100) | (SYNTH)
 *   SEQ      a switch (0.5, as every synth's): WARP, WOW to the top; off: the preset's own back
 *   SEQ PLAY a switch: vibrato (LFO > PITCH at least 3) */
#include "yei_panels_common.h"

/* one hue per synth (P2 LIVEnPERF, as the others): indigo, each page a shade of it */
#define YT_COL0 0x9C5Cu   /* #9a8ae0 */
#define YT_COL1 0xB55Du   /* #b4a9ea */
#define YT_COLFX 0x7B7Au   /* #7f6cd2 */
#define YT_PA 0x7A5CFFu          /* the synth's pads full, the shaping light */
#define YT_PL 0xC8BEFFu
#define YT_PC 0x9A82FFu

static ypn_keep_t yt_k[4];               /* WOW FLUTTER HISS DRIVE: the amount a switch put off keeps */
static ypn_keep_t yt_dark, yt_swell, yt_long;
static const uint8_t YT_SW_ID[4] = {P_E0, P_E1, P_E4, P_E3};
static const int16_t YT_SW_DEF[4] = {60, 50, 40, 80};
static const char *const YT_SW_SAY[4] = {"WOW ", "FLUTTER ", "HISS ", "DRIVE "};

/* a pad that puts a knob at a set value and back: on (id at v, or past it towards v's side) keeps what it was */
static int yt_at(const track_t *t, uint32_t id, int32_t v, int below)
{
    return below ? t->p[id] <= v : t->p[id] >= v;
}
static void yt_flip(track_t *t, uint32_t id, int32_t v, int below, ypn_keep_t *k, int16_t def, const char *say)
{
    if (yt_at(t, id, v, below)) {
        yei_put(t, id, ypn_kept(k, def));
        ui_say(say, "OFF");
    } else {
        ypn_keep(k, t->p[id]);
        yei_put(t, id, v);
        ui_say(say, "ON");
    }
}

static void ytape_press(int p)
{
    track_t *t = TSEL;
    if (ypn_common_pad(t, p, -1))
        return;
    if (p >= 3 && p <= 5) {                     /* OCT - / 0 / +: the tape an octave down, as it is, up */
        static const char *const O[3] = {"-1", "0", "+1"};
        yei_put(t, P_E5, (p - 4) * 12);
        ui_say("OCTAVE ", O[p - 3]);
    } else if (p >= 6 && p <= 9) {
        ypn_release(t, YT_SW_ID[p - 6]);        /* (QA JT-01: WARP on, pad WOW: the preset's WOW, not WARP's) */
        ypn_switch(t, YT_SW_ID[p - 6], &yt_k[p - 6], YT_SW_DEF[p - 6], YT_SW_SAY[p - 6]);
    } else if (p == 10) {
        yt_flip(t, P_E2, 20, 1, &yt_dark, 110, "DARK ");
    } else if (p == 11) {
        yei_put(t, P_VOICE, t->p[P_VOICE] == V_POLY ? V_MONO : V_POLY);
        ui_say("MONO ", t->p[P_VOICE] == V_POLY ? "OFF" : "ON");
    } else if (p == 12) {
        ypn_glide(t);
    } else if (p == 13) {
        yt_flip(t, P_ATK, 95, 0, &yt_swell, 4, "SWELL ");
    } else if (p == 14) {
        yt_flip(t, P_REL, 100, 0, &yt_long, 40, "LONG ");
    }
}

static int ytape_lit(int p)
{
    const track_t *t = TSEL;
    int c = ypn_common_lit(t, p, -1);
    if (c >= 0)
        return c;
    if (p >= 3 && p <= 5)
        return t->p[P_E5] == (p - 4) * 12;
    if (p >= 6 && p <= 9)
        return t->p[YT_SW_ID[p - 6]] != 0;
    if (p == 10)
        return yt_at(t, P_E2, 20, 1);
    if (p == 11)
        return t->p[P_VOICE] != V_POLY;
    if (p == 12)
        return t->p[P_GLIDE] != 0;
    if (p == 13)
        return yt_at(t, P_ATK, 95, 0);
    if (p == 14)
        return yt_at(t, P_REL, 100, 0);
    return 0;
}

static ypn_hold_t yt_sw[2];
static void ytape_seq(int which, int held)
{
    track_t *t = TSEL;
    if (which == 0)
        ypn_momentary(&yt_sw[0], t, P_E0, 127, held, "WARP ");
    else
        ypn_momentary(&yt_sw[1], t, P_LD_PIT, ypn_more(t->p[P_LD_PIT], 3), held, "VIBRATO ");
}

/* the status bar: the set the slots hold (the first slot's name without its number: "FLUTE1" -> FLUTE), or NO TAPES */
static const char *ytape_status(void)
{
    static char b[8];
    uint32_t i, k;
    if (tape_missing())
        return "NO TAPES";
    if (tape_half())
        return "HALF SET";
    k = usr_nz[0] ? 0u : 1u;
    {
        const smp_user_hdr_t *h = (const smp_user_hdr_t *)smp_user_xip(k);
        for (i = 0; i < 7u && h->name[i] >= ' ' && h->name[i] <= 'z' && !(h->name[i] >= '0' && h->name[i] <= '9'); i++)
            b[i] = h->name[i];
    }
    b[i] = 0;
    return i ? b : "TAPES";
}

const yei_panel_t YEI_PTAPE = {
    .engi = ENGI_TAPE,
    .logo = "J-TAPE",
    .model = "TAPE",
    .band = 0x5A71u,   /* #5a4c8f */
    .band2 = 0x1083u,   /* #13101f: the band at 22 % */
    .seg = 0x9C5Cu,   /* #9a8ae0: the preset number, the bars' colour */
    .pg = {
        {"TAPE", YT_COL0, {{"WOW", "WOW", P_E0, 0, 0}, {"FLT", "FLUTTER", P_E1, 0, 0},
                            {"TON", "TONE", P_E2, 0, 0}, {"DRV", "DRIVE", P_E3, 0, 0},
                            {"HIS", "HISS", P_E4, 0, 0}, {"DRF", "DRIFT", P_E6, 0, 0},
                            {"TUN", "TUNE", P_E5, 3, 0}, {"VOL", "LEVEL", P_LEVEL, 0, 0}}, YT_PA},
        {"PLAY", YT_COL1, {{"ATK", "ATTACK", P_ATK, 0, 0}, {"DEC", "DECAY", P_DEC, 0, 0},
                            {"SUS", "SUSTAIN", P_SUS, 0, 0}, {"REL", "RELEASE", P_REL, 0, 0},
                            {"VIB", "VIB DEPTH", P_LD_PIT, 0, 0}, {"RTE", "LFO RATE", P_LRATE, 0, YEI_C_LFO},
                            {"CHO", "CHORUS", P_CHOR, 0, 0}, {"SPR", "SPREAD", P_SPRD, 0, 0}}, YT_PL},
        YEI_FX_PAGE_C(YT_COLFX, YT_PC),
    },
    .pad = {
        {"KNOBS", YEI_PAD_PERF, "KNOB"}, {"RANGE", YEI_PAD_PERF, "RNG"}, YEI_PAD_FREE, {"OCT -", YT_PL, "OCT -"},
        {"OCT 0", YT_PL, "OCT 0"}, {"OCT +", YT_PL, "OCT +"}, {"WOW", YT_PA}, {"FLUTTER", YT_PA, "FLT"},
        {"HISS", YT_PA, "HISS"}, {"DRIVE", YT_PA, "DRV"}, {"DARK", YT_PA, "DRK"}, {"MONO", YT_PL, "MON"}, {"GLIDE", YT_PL, "GLD"},
        {"SWELL", YT_PL, "SWL"}, {"LONG", YT_PL}, YEI_PAD_FREE,
    },
    .pad_press = ytape_press,
    .pad_lit = ytape_lit,
    .seq_btn = ytape_seq,
    .status = ytape_status,
    .seq_name = {"WARP", "VIBRATO"},
};
