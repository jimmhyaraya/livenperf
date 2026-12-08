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
static struct { uint8_t btn[NB]; } panel = {{14, 8, 9, 7, 11, 10, 12, 13, 6, 15, 16, 17, 4, 5}};   /* panel.c's SMK map */
static uint32_t str_len(const char *s) { return (uint32_t)strlen(s); }
static void str_cpy(char *d, const char *s, uint32_t n) { strncpy(d, s, n - 1); d[n - 1] = 0; }
#include "../firmware/src/lnp_smkw.c"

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
    t("HOLD SAVE: SAVE SONG", "HOLD PARA: SAVE SONG", 24);
    t("HOLD SAVE TO SAVE", "HOLD PARA TO SAVE", 24);
    t("SAVE:SETLIST  HOME 3S:SHOW", "PARA:SETLIST  PATCH 3S:SHOW", 48);
    t("SAVE: NEW SONG", "PARA: NEW SONG", 24);
    t("SAVE: STORE   HOME: NO", "PARA: STORE   PATCH: NO", 48);
    t("SAVE: REPLACE   HOME: NO", "PARA: REPLACE   PATCH: NO", 48);
    t("SAVE TWICE: CHANGE", "PARA TWICE: CHANGE", 24);
    t("SAVE AGAIN: STORE", "PARA AGAIN: STORE", 24);
    t("SAVE: OPEN THE SETUP", "PARA: OPEN THE SETUP", 48);
    t("NEW PART: PRESS SAVE", "NEW PART: PRESS PARA", 24);
    t("SAVE FAILED", "SAVE FAILED", 24);
    t("STOP TO SAVE", "STOP TO SAVE", 24);
    t("SONG SAVED", "SONG SAVED", 24);
    t("SOUND STORED", "SOUND STORED", 24);
    t("SELECT T1, T2 OR T3", "SELECT T1, T2 OR T3", 24);
    t("HOLD 3 S: SHOW", "HOLD 3 S: SHOW", 24);
    printf("smk words: %s\n", bad ? "FAILED" : "ok");
    return bad != 0;
}
