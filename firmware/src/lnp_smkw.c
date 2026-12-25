/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF 0.9 on the SMK-37 (Jim 2026-12-08): its printed buttons' names, and the hints that name them (lnp_pages.c
 * includes it; tests/smk_words_test.c too) */
static const char *const LNP_PR[FM1_NBTN] = {"KNOB BNK", "FADR BNK", "<", ">", "OCTAVE-", "OCTAVE+", "ARP", "NOTE REP",
                                              "SCALE", "CHORD", "GLOBE", "BT", "PATCH", "PARA", "FX", "SEQ", "SEQ PLAY",
                                              "SEQ REC"};
/* (0.9, Jim 2026-12-08) a hint names the button printed on the SMK-37 that does it, as BUTTON MAP has it now: "HOLD
 * EDIT FOR SOUNDS" -> "HOLD BT FOR SOUNDS". Only a button's name used as one: after HOLD / PRESS, or before ":" /
 * " 3S" / " TWICE" / " AGAIN" / " =" / " HELD" ("SAVE FAILED", "STOP TO SAVE" stay); 1.0: KNOB n is K(n+4), and SELECT / PRESETS /
 * ALGORITHM before ":" or " >" the K their knob is (K3, K2, K4). In place, b holds cap */
UI_SMALL static int lnp_pre(const char *a, const char *p, uint32_t n)   /* a's first n letters are p's */
{
    while (n && *a && *a == *p)
        a++, p++, n--;
    return !n;
}
UI_SMALL static void lnp_smk_words(char *b, uint32_t cap)
{
    char o[48];
    uint32_t i = 0, n = 0, w, k, j;
    while (b[i] && n + 1u < sizeof o) {
        for (w = i; (b[w] >= 'A' && b[w] <= 'Z') || b[w] == '-' || b[w] == '+'; w++)
            ;
        k = NB;
        if (w == i + 4u && lnp_pre(b + i, "KNOB", 4) && b[w] == ' ' && b[w + 1u] >= '1' && b[w + 1u] <= '4' &&
            n + 7u < sizeof o) {                         /* (1.0) KNOB 1-4: the SMK-37's K5-K8 (K1-K4: MASTER .. ALG) */
            o[n++] = 'K', o[n++] = (char)(b[w + 1u] + 4);
            i = w + 2u;
            if (b[i] == '-' && b[i + 1u] >= '1' && b[i + 1u] <= '4')
                o[n++] = '-', o[n++] = 'K', o[n++] = (char)(b[i + 1u] + 4), i += 2u;
            continue;
        }
        if (w > i && (b[w] == ':' || lnp_pre(b + w, " >", 2)) && n + 3u < sizeof o) {   /* (1.0) a knob by its role: */
            static const char *const KR[3] = {"SELECT", "PRESETS", "ALGORITHM"};       /* the knob BUTTON MAP's */
            static const uint8_t KE[3] = {EN_SELECT, EN_PRESET, EN_ALGO};               /* calibration taught */
            for (j = 0; j < 3u && !(str_len(KR[j]) == w - i && lnp_pre(b + i, KR[j], w - i)); j++)
                ;
            if (j < 3u) {
                o[n++] = 'K', o[n++] = (char)('1' + panel.enc[KE[j]]);
                i = w;
                continue;
            }
        }
        if (w > i && (b[w] == ':' || lnp_pre(b + w, " 3S", 3) || lnp_pre(b + w, " TWICE", 6) ||
                      lnp_pre(b + w, " =", 2) || lnp_pre(b + w, " HELD", 5) ||   /* (1.0: the tips, the GUIDE) */
                      lnp_pre(b + w, " AGAIN", 6) || lnp_pre(b + w, ", HOLD", 6) || (i >= 5u && lnp_pre(b + i - 5u, "HOLD ", 5)) ||
                      (i >= 6u && lnp_pre(b + i - 6u, "PRESS ", 6)) ||
                      b[w] == '=' || lnp_pre(b + w, " ADDS", 5) || lnp_pre(b + w, " REST", 5) ||   /* (2.5, UX S3: SAVE=NEW */
                      lnp_pre(b + w, " TIE", 4) || (i && (b[i - 1u] == '(' || b[i - 1u] == ':')) ||   /* BANK, NEW (SAVE), OCT- */
                      (i >= 2u && !b[w] && w == i + 4u && lnp_pre(b + i - 2u, "> SAVE", 6))))   /* REST, BANKS > SAVE) */
            for (k = 0; k < NB; k++)
                if (str_len(B_NAME[k]) == w - i && lnp_pre(b + i, B_NAME[k], w - i) && panel.btn[k] < FM1_NBTN)
                    break;
        if (k < NB) {
            for (j = 0; LNP_PR[panel.btn[k]][j] && n + 1u < sizeof o; j++)
                o[n++] = LNP_PR[panel.btn[k]][j];
            i = w;
        } else if (w > i) {
            while (i < w && n + 1u < sizeof o)
                o[n++] = b[i++];
        } else {
            o[n++] = b[i++];
        }
    }
    o[n] = 0;
    str_cpy(b, o, cap);
}
