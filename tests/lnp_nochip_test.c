/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF 2.7 (Jim 2026-12-23): CHIP retired, with the TRIO it played, for the room the classic synths need; and
 * OPS4 (J-DX7 has that FM): its 11 by name to J-DX7's nearest, a USER sound to J-DX7's first, the same rules.
 *   - each of CHIP's 23 factory sounds, and TRIO's 14 by their old number, becomes the sound named here: a part on
 *     it (lnp_retired, said once) and a song's reference (lnp_fac_live);
 *   - a USER sound of CHIP or TRIO: ANALOG's INIT;
 *   - the bank keeps its length and its order: every entry that was CHIP's is GONE and stands at a listed sound, so a
 *     favourite or a Program Change by that number still lands on a sound;
 *   - CHIP is offered nowhere: not in the engines' order, not by the walk, no pads.
 * cc -O1 -g -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o build/host/lnp_nochip_test tests/lnp_nochip_test.c -lm */
#include "editor_host.c"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("lnp_nochip: FAIL " __VA_ARGS__); printf("\n"); fails++; } \
                           else { printf("lnp_nochip: ok   " __VA_ARGS__); printf("\n"); } } while (0)

static const struct {
    const char *was, *eng, *now;
} W[23] = {
    {"GAME LEAD", "ANALOG", "PWM LEAD"}, {"PULSE BASS", "ANALOG", "PLUGG BASS"}, {"8BIT ARP", "ANALOG", "TRAP PLUCK"},
    {"TRI BASS", "ANALOG", "SUB BASS"}, {"CHIP CHORD", "ANALOG", "SYN BRASS"}, {"1BIT BEEP", "ANALOG", "G-FUNK LD"},
    {"WAVE LEAD", "ANALOG", "FAT LEAD"}, {"CHIP NOISE", "NOISE", "NZ ARCADE"}, {"FAT BASS", "ANALOG", "SAW BASS"},
    {"MIN STAB", "SUPERSAW", "SAW STAB"}, {"MIN7 STAB", "SUPERSAW", "SAW STAB"}, {"RAVE STAB", "SUPERSAW", "SAW STAB"},
    {"DUB CHORD", "SUPERSAW", "SAW STAB"}, {"SAW PAD", "SUPERSAW", "WARM SAWS"}, {"SYNC LEAD", "ANALOG", "HARD SYNC"},
    {"HOOVER", "SUPERSAW", "DETUNE LD"}, {"ACCORDION", "REED", "MASTER ACC"}, {"ENSEMBLE", "SUPERSAW", "HYPER PAD"},
    {"80S POLY", "ANALOG", "SYN BRASS"}, {"SQR LEAD", "ANALOG", "PWM LEAD"}, {"POWER STAB", "SUPERSAW", "SAW STAB"},
    {"PULSE PAD", "ANALOG", "ATMOS PAD"}, {"INIT", "ANALOG", "INIT"},
};

int main(void)
{
    uint32_t k, e, p, i, n, bad;
    char b[40];
    CHECK(!LNP_CHIP && ENG_HIDDEN(ENGI_CHIP) && ENG_HIDDEN(ENGI_TRIO) && !strcmp(ENGINES[ENGI_CHIP]->name, "-") &&
          !strcmp(ENGINES[ENGI_TRIO]->name, "-"), "CHIP and TRIO: their places empty, never offered");
    for (k = 0; k < 23u + 14u; k++) {                    /* (23 as CHIP's, then TRIO's 14 by their own number) */
        uint32_t w = k < 23u ? k : k - 23u + 8u;
        const preset_t *pr;
        host_tracks_init();
        ui.msg[0] = 0;
        trk[0].eng_req = (uint8_t)(k < 23u ? ENGI_CHIP : ENGI_TRIO), trk[0].preset = (uint8_t)(k < 23u ? k : k - 23u);
        trk[0].user = 0;
        lnp_retired();
        e = trk[0].eng_req, pr = &ENGINES[e]->presets[trk[0].preset % ENGINES[e]->npresets];
        snprintf(b, sizeof b, "%s (WAS CHIP)", W[w].now);
        CHECK(!ENG_HIDDEN(e) && !strcmp(ENGINES[e]->name, W[w].eng) && !strcmp(pr->name, W[w].now) && !strcmp(ui.msg, b) &&
              strlen(b) <= 23u,
              "%s %s: a part on it plays %s %s, said (%s %s, %s)", k < 23u ? "CHIP" : "TRIO", W[w].was, W[w].eng, W[w].now,
              ENGINES[e]->name, pr->name, ui.msg);
        e = k < 23u ? ENGI_CHIP : ENGI_TRIO, p = k < 23u ? k : k - 23u;
        CHECK(lnp_fac_live(&e, &p) && !strcmp(ENGINES[e]->name, W[w].eng) && !strcmp(ENGINES[e]->presets[p].name, W[w].now),
              ".. and a song's reference to it");
    }
    for (k = 0; k < 2u; k++) {
        host_tracks_init();
        trk[0].eng_req = (uint8_t)(k ? ENGI_TRIO : ENGI_CHIP), trk[0].preset = 5, trk[0].user = 3;
        lnp_retired();
        e = trk[0].eng_req;
        CHECK(e == 0u && !strcmp(ENGINES[0]->presets[trk[0].preset].name, "INIT"), "a USER sound of %s: ANALOG's INIT (%s)",
              k ? "TRIO" : "CHIP", ENGINES[e]->presets[trk[0].preset % ENGINES[e]->npresets].name);
    }
    {   /* OPS4 */
        static const char *const O[11][2] = {
            {"HOUSE BASS", "ROUND BASS"}, {"FM BASS", "ROUND BASS"}, {"SLAP BASS", "FM SLAP"}, {"FM EP", "TINE EP"},
            {"HOUSE PNO", "CRYSTAL EP"}, {"AFRO KEYS", "FM VIBES"}, {"FM BRASS", "BRASS SECT"}, {"TUBE BELL", "GLASS BELL"},
            {"MUSIC BOX", "GLASS BELL"}, {"FM MARIMBA", "WOOD BARS"}, {"INIT", "TINE EP"},
        };
        CHECK(!LNP_OPS4 && ENG_HIDDEN(ENGI_OPS4) && !strcmp(ENGINES[ENGI_OPS4]->name, "-") && eng_live(ENGI_OPS4) == ENGI_FM6,
              "OPS4: its place empty, never offered, its sounds J-DX7's");
        for (k = 0; k < 11u; k++) {
            const preset_t *pr;
            host_tracks_init();
            ui.msg[0] = 0;
            trk[0].eng_req = ENGI_OPS4, trk[0].preset = (uint8_t)k, trk[0].user = 0;
            lnp_retired();
            e = trk[0].eng_req, pr = &ENGINES[e]->presets[trk[0].preset % ENGINES[e]->npresets];
            snprintf(b, sizeof b, "%s (WAS OPS4)", O[k][1]);
            CHECK(e == ENGI_FM6 && !strcmp(pr->name, O[k][1]) && !strcmp(ui.msg, b) && strlen(b) <= 23u,
                  "OPS4 %s: a part on it plays J-DX7 %s, said (%s, %s)", O[k][0], O[k][1], pr->name, ui.msg);
            e = ENGI_OPS4, p = k;
            CHECK(lnp_fac_live(&e, &p) && e == ENGI_FM6 && !strcmp(ENGINES[e]->presets[p].name, O[k][1]), ".. and a song's reference to it");
        }
        host_tracks_init();
        trk[0].eng_req = ENGI_OPS4, trk[0].preset = 5, trk[0].user = 3;
        lnp_retired();
        CHECK(trk[0].eng_req == ENGI_FM6 && trk[0].preset == 0, "a USER sound of OPS4: J-DX7's first sound");
    }
#if !LNP_WAVE
    {   /* (after 2.7, Jim 2026-12-24) WAVE off the FM-1: its 10 by name to the nearest there is, a USER sound to J-CZ1's
         * INIT, the same rules; with -DLNP_WAVE=1 (the SMK-37) it is there as it was: the golden renders */
        static const char *const W[10][2] = {
            {"WAVE PAD", "PHASE PAD"}, {"DIGI BELL", "DREAM BELL"}, {"SYNC WAVE", "RESO LEAD"}, {"CHOIR WAVE", "VOX PAD"},
            {"VECTOR PAD", "RESO PAD"}, {"RESO BASS", "DIGI BASS"}, {"DIGI KEYS", "GLASS KEYS"}, {"SLOW PWM", "SLOW DAWN"},
            {"GLASS WAVE", "ICE BELL"}, {"INIT", "INIT"},
        };
        static const uint8_t WE[10] = {2, ENGI_LA, 2, ENGI_LA, 2, 2, ENGI_LA, ENGI_DCO, 2, 2};
        int16_t v[P_NALL];
        CHECK(ENG_HIDDEN(ENGI_WAVE) && !strcmp(ENGINES[ENGI_WAVE]->name, "-") && eng_live(ENGI_WAVE) == 2u && !strcmp(N_ENGNAME[ENGI_WAVE], "-"),
              "WAVE: its place empty, never offered, its sounds J-CZ1's");
        for (k = 0, bad = 0; k < NORDER; k++)
            bad += ENG_ORDER[k] == ENGI_WAVE;
        for (i = 0; i < NBANK; i++)
            bad += BANK[i].e == ENGI_WAVE;
        CHECK(!bad, "WAVE in no list: the engines' order, the bank");
        for (k = 0; k < 10u; k++) {
            const preset_t *pr;
            host_tracks_init();
            ui.msg[0] = 0;
            trk[0].eng_req = ENGI_WAVE, trk[0].preset = (uint8_t)k, trk[0].user = 0;
            lnp_retired();
            e = trk[0].eng_req, pr = &ENGINES[e]->presets[trk[0].preset % ENGINES[e]->npresets];
            snprintf(b, sizeof b, "%s (WAS WAVE)", W[k][1]);
            CHECK(e == WE[k] && !strcmp(pr->name, W[k][1]) && !strcmp(ui.msg, b) && strlen(b) <= 23u,
                  "WAVE %s: a part on it plays %s %s, said (%s, %s)", W[k][0], ENGINES[WE[k]]->name, W[k][1], pr->name, ui.msg);
            e = ENGI_WAVE, p = k;
            CHECK(lnp_fac_live(&e, &p) && e == WE[k] && !strcmp(ENGINES[e]->presets[p].name, W[k][1]), ".. and a song's reference to it");
        }
        host_tracks_init();
        trk[0].eng_req = ENGI_WAVE, trk[0].preset = 5, trk[0].user = 3;
        lnp_retired();
        CHECK(trk[0].eng_req == 2u && !strcmp(ENGINES[2]->presets[trk[0].preset].name, "INIT"), "a USER sound of WAVE: J-CZ1's INIT (%s)",
              ENGINES[2]->presets[trk[0].preset % ENGINES[2]->npresets].name);
        memset(v, 0, sizeof v);                         /* what is stored stays as stored: the SMK-37 plays it again */
        for (i = 0; i < 8u; i++) v[P_E0 + i] = (int16_t)(10 + i * 7);
        up_clampv(ENGI_WAVE, v);
        for (i = 0, bad = 0; i < 8u; i++) bad += v[P_E0 + i] != (int16_t)(10 + i * 7);
        CHECK(!bad, "a stored sound of WAVE read: its eight values kept (%u lost)", bad);
    }
#endif
    e = ENGI_CHIP, p = 200;
    CHECK(lnp_fac_live(&e, &p) && !ENG_HIDDEN(e) && p < ENGINES[e]->npresets, "a CHIP number past its sounds: a sound all the same");
    /* the bank: the same length, CHIP's 23 entries GONE, each at a listed sound */
    bank_resolve();
    for (i = 0, n = 0, bad = 0; i < NBANK; i++) {
        bad += BANK[i].e == ENGI_CHIP || BANK[i].e == ENGI_TRIO || BANK[i].e == ENGI_OPS4 || ENG_HIDDEN(BANK[i].e);
        if (BANK[i].kind == BK_GONE) {
            n++;
            if (bank_pi[i] == 0xFF || bank_pos[i] == BANK_NONE || bank_pos[i] >= bank_n)
                bad++, printf("  entry %u (%s): nowhere\n", i, BANK[i].name);
        }
    }
    CHECK(!bad, "the bank: no entry names CHIP, every GONE one stands at a listed sound (%u GONE of %u)", n, (unsigned)NBANK);
    for (k = 0, bad = 0; k < NORDER; k++)
        bad += ENG_ORDER[k] == ENGI_CHIP || ENG_ORDER[k] == ENGI_TRIO || ENG_ORDER[k] == ENGI_OPS4;
    for (i = 0; i < bank_n; i++)
        bad += ENG_HIDDEN(BANK[bank_list[i]].e);
    CHECK(!bad && !strcmp(N_ENGNAME[ENGI_CHIP], "-") && !strcmp(N_ENGNAME[ENGI_TRIO], "-") && !strcmp(N_ENGNAME[ENGI_OPS4], "-"),
          "CHIP and OPS4 in no list: the engines' order, ALL PRESETS, the names");
    for (e = 0, bad = 0; e < NENGINES; e++)
        bad += ENG_HIDDEN(eng_live(e));
    CHECK(!bad && eng_live(ENGI_CHIP) == 0u && eng_live(ENGI_TRIO) == 0u, "eng_live: CHIP's and TRIO's go to ANALOG");
    /* (2.7) a stored sound of a retired engine read back (the editor's USER read, up_cvalues): its own eight values as
     * stored, not 0 by the empty place's ranges; the common ones inside their ranges as ever; a live engine's clamped */
    { int16_t v[P_NALL];
      static const uint8_t RET[3] = {ENGI_OPS4, ENGI_CHIP, ENGI_TRIO};
      for (k = 0; k < 3u; k++) {
          memset(v, 0, sizeof v);
          for (i = 0; i < 8u; i++) v[P_E0 + i] = (int16_t)(10 + i * 7);
          v[P_ATK] = 999;
          up_clampv(RET[k], v);
          for (i = 0, bad = 0; i < 8u; i++) bad += v[P_E0 + i] != (int16_t)(10 + i * 7);
          CHECK(!bad && v[P_ATK] <= 127, "a stored sound of retired engine %u: its eight values kept (%u lost), ATK in range (%d)", RET[k], bad, v[P_ATK]);
      }
      memset(v, 0, sizeof v); v[P_E0] = 999; up_clampv(0, v);
      CHECK(v[P_E0] == ENGINES[0]->edit[0].max, "a live engine: clamped (%d)", v[P_E0]); }
    printf("lnp_nochip: %s\n", fails ? "FAILED" : "ok");
    return fails != 0;
}
