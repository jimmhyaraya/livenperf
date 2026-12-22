/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 0.9 (Jim 2026-12-08): on the SMK-37 a hint names the button printed on it (firmware/src/lnp_smkw.c), by
 * BUTTON MAP's factory map; "SAVE FAILED" and "STOP TO SAVE" stay words. Every result fits its line. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define UI_SMALL
#define FM1_NBTN 18u
enum { B_FX, B_SCL, B_ENV, B_LFO, B_EDIT, B_GLO, B_HOME, B_SAVE, B_ARP, B_SEQ, B_PLAY, B_REC, B_OCTDN, B_OCTUP, NB };
static const char *const B_NAME[NB] = {"FX", "SEL", "ENV", "LFO", "EDIT", "GLO", "HOME", "SAVE",
                                       "ARP", "SEQ", "PLAY", "REC", "OCT-", "OCT+"};
enum { EN_SELECT, EN_ALGO, EN_PRESET, EN_K1, EN_K2, EN_K3, EN_K4, NE };
static struct { uint8_t btn[NB], enc[NE]; } panel = {{14, 8, 9, 7, 11, 10, 12, 13, 6, 15, 16, 17, 4, 5},
                                                     {2, 3, 1, 4, 5, 6, 7}};   /* panel.c's SMK map (1.0: K2 PRESETS) */
static uint32_t str_len(const char *s) { return (uint32_t)strlen(s); }
static void str_cpy(char *d, const char *s, uint32_t n) { strncpy(d, s, n - 1); d[n - 1] = 0; }
#include "../firmware/src/lnp_smkw.c"
#define BOARD_SMK37 1
#include "../firmware/src/lnp_tips.h"

static int bad;
static void t(const char *in, const char *want, uint32_t cap)
{
    char b[48];
    str_cpy(b, in, cap);
    lnp_smk_words(b, cap);
    printf("smk words: %-28s -> %-28s %s\n", in, b, strcmp(b, want) ? "FAIL" : "ok");
    bad += strcmp(b, want) != 0;
}
int main(void)
{
    t("HOLD EDIT FOR SOUNDS", "HOLD BT FOR SOUNDS", 24);
    t(LNP_TIP_ALLS, "PARA: BANK PRESETS", 30);   /* (1.2.3: a unit as new; 2.1 SAVE: ALL PRESETS; 2.2 BANK PRESETS) */
    t("PRESETS: DRILL DOWN", "K2: DRILL DOWN", 24);                       /* (1.0, Jim 2026-12-09: K2 the levels; 1.2.3 DRILL) */
    t("SELECT >: NEXT PAGE", "K3 >: NEXT PAGE", 24);
    t("ALGORITHM: PICK TRACK", "K4: PICK TRACK", 24);
    t("SELECT T1, T2 OR T3", "SELECT T1, T2 OR T3", 24);
    t("HOLD SAVE: SAVE SONG", "HOLD PARA: SAVE SONG", 24);
    t("HOLD SAVE TO SAVE", "HOLD PARA TO SAVE", 24);
    t("SAVE:BANK ORDER  HOME 3S:SHOW", "PARA:BANK ORDER  PATCH 3S:SHOW", 48);   /* (2.1 names; 2.2: BANK ORDER) */
    t(LNP_HINT_ORDER, "PATCH: BANK ORDER", 18);          /* (2.2: Show's line, left, the pads' mode right of it: 136 px) */
    t("SAVE: NEW BANK", "PARA: NEW BANK", 24);
    t("SAVE: STORE   HOME: NO", "PARA: STORE   PATCH: NO", 48);
    t("SAVE: REPLACE   HOME: NO", "PARA: REPLACE   PATCH: NO", 48);
    t("SAVE TWICE: CHANGE", "PARA TWICE: CHANGE", 24);
    t("SAVE AGAIN: STORE", "PARA AGAIN: STORE", 24);
    t("SAVE: OPEN THE SETUP", "PARA: OPEN THE SETUP", 48);
    t("NEW PART: PRESS SAVE", "NEW PART: PRESS PARA", 24);
    t("SAVE FAILED", "SAVE FAILED", 24);
    t("STOP TO SAVE", "STOP TO SAVE", 24);
    t("BANK SAVED", "BANK SAVED", 24);
    t("PRESET STORED", "PRESET STORED", 24);
    t("PADS: PRESETS", "PADS: PRESETS", 24);              /* (2.1: PRESETS a word, not the knob, with no ":") */
    t("NO BANK: BANKS > SAVE", "NO BANK: BANKS > PARA", 24);   /* (2.5, UX: the button's name) */
    t("SELECT T1, T2 OR T3", "SELECT T1, T2 OR T3", 24);
    t("HOLD 3 S: SHOW", "HOLD 3 S: SHOW", 24);
    t("REC ON (KNOB 1), PLAY NOTES", "REC ON (K5), PLAY NOTES", 48);   /* (1.0, Jim: K1 is MASTER on the SMK-37) */
    t("MODE PAT (KNOB 2) PLAYS THEM", "MODE PAT (K6) PLAYS THEM", 48);
    t("PICK A SONG: KNOB 2", "PICK A SONG: K6", 24);
    t("KNOB 1-4: FILTER", "K5-K8: FILTER", 24);
    t("KNOBS: FILTER", "KNOBS: FILTER", 24);
    t("HOME = BACK, SAVE = ENTER", "PATCH = BACK, PARA = ENTER", 48);
    t("SEL HELD IN SHOW: DROP DRUMS", "SCALE HELD IN SHOW: DROP DRUMS", 48);
    t("TAP REC TWICE: TAP TEMPO", "TAP SEQ REC TWICE: TAP TEMPO", 48);
    t("HOLD HOME 3S: SHOW MODE", "HOLD PATCH 3S: SHOW MODE", 48);
    t("HOLD SAVE 1 S: SAVE THE BANK", "HOLD PARA 1 S: SAVE THE BANK", 48);
    t(LNP_TIP_KNOBS, "K3: PRESET  K2: BANK", 48);         /* (2.1, UX: the two wheels, the presets' and the banks') */
    t("K4: BPM", "K4: BPM", 24);
    t("SEQ: THE DRUMS", "SEQ: THE DRUMS", 24);
    t("SHOW, SEL HELD: NO DRUMS", "SHOW, SCALE HELD: NO DRUMS", 48);   /* (2.1, UX: the SMK's tips, 26 letters) */
    t("REC TWICE: TAP TEMPO", "SEQ REC TWICE: TAP TEMPO", 48);
    t("HOLD SAVE 1 S: SAVE BANK", "HOLD PARA 1 S: SAVE BANK", 48);
    {   /* (1.0) the tips and the GUIDE's lines fit, as the SMK-37 says them: 30 small letters, 15 big ones. (2.1, UX:
         * the SMK's tips were read cut) a tip as the SMK-37 says it fits STAGE's tip band whole, never moving: 26
         * letters, the band's 208 px (lnp_stage.c; lnp_stage_strip_test.c checks the pixels on each board) */
        uint32_t i, k;
        for (i = 0; i < sizeof LNP_TIPS / sizeof LNP_TIPS[0]; i++) {
            char b[48];
            str_cpy(b, LNP_TIPS[i], sizeof b);
            lnp_smk_words(b, sizeof b);
            if (strlen(LNP_TIPS[i]) > 30u || strlen(b) > 26u)
                printf("smk words: tip %u does not fit the band (26 letters): %s FAIL\n", i + 1u, b), bad++;
        }
        for (i = 0; i < 2u * LNP_GD_N; i++) {
            const char *s = i < LNP_GD_N ? LNP_GD_BIG[i] : LNP_GD_SMALL[i - LNP_GD_N];
            uint32_t cap = i < LNP_GD_N ? 15u : 30u;
            while (*s) {
                char b[48];
                for (k = 0; s[k] && s[k] != '\n'; k++)
                    b[k] = s[k];
                b[k] = 0;
                s += k + (s[k] == '\n');
                lnp_smk_words(b, sizeof b);
                if (strlen(b) > cap)
                    printf("smk words: GUIDE %u: %s does not fit FAIL\n", i % LNP_GD_N + 1u, b), bad++;
            }
        }
        printf("smk words: %u tips, the GUIDE's 8 screens fit\n", (unsigned)(sizeof LNP_TIPS / sizeof LNP_TIPS[0]));
    }
    printf("smk words: %s\n", bad ? "FAILED" : "ok");
    return bad != 0;
}
