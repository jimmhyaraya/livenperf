/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ARAMAR SpA */
/* LIVEnPERF 2.5: the user's kits on the screen (lnp_kit.c; UX kits-usuario-pantallas, Product Owner's specification 4,
 * criteria 7, 13 to 18, 24, 27, 28): copied, edited, dropped, saved, named, deleted; the questions; the writes that fail
 * half way. FM-1 and SMK-37 (-DBOARD_SMK37=1), ASan + UBSan. With a folder as its argument: the screens as PPM */
#define LNP_ATUN 1
#define LNP_NO_CALIB 1
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include "editor_host.c"

#if BOARD_SMK37
static void frames(uint32_t n) { while (n--) { ui_frame(); lnp_smk_poll(); lnp_poll(); } }
static void bdown(uint32_t b) { fm1_in.buttons |= 1u << panel.btn[b]; fm1_in.pressed |= 1u << panel.btn[b]; fm1_press_ms = fm1_ms; }
static void bup(uint32_t b) { fm1_in.buttons &= ~(1u << panel.btn[b]); fm1_in.released |= 1u << panel.btn[b]; }
#define ENC_ADD(e, s) (fm1_in.enc_steps[panel.enc[e]] = (int16_t)(fm1_in.enc_steps[panel.enc[e]] + (s)))
#else
static void frames(uint32_t n) { while (n--) { ui_frame(); lnp_poll(); } }
static void bdown(uint32_t b) { fm1_in.buttons |= 1u << panel.btn[b]; edges_btn |= 1u << panel.btn[b]; }
static void bup(uint32_t b) { fm1_in.buttons &= ~(1u << panel.btn[b]); }
#define ENC_ADD(e, s) (encs[panel.enc[e]] += (s))
#endif
static void press(uint32_t b) { bdown(b); frames(3); bup(b); frames(3); }
static void hold(uint32_t b) { bdown(b); frames(90); bup(b); frames(3); }   /* (1.4 s: SAVE held) */
static void knob(uint32_t e, int32_t s) { ENC_ADD(e, s); frames(3); fm1_ms += 500; frames(2); }
static void knob_now(uint32_t e, int32_t s) { ENC_ADD(e, s); frames(1); }   /* (a turn: no rest after) */
static void stage(void) { lnp_stage = 1; ui.home = 0; ui.force = 1; frames(4); ui.msg_t = 0; }
static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); \
                           fails++; } } while (0)
#define FORK(...) do { int st_; fflush(stdout); pid_t p_ = fork(); if (!p_) { fails = 0; __VA_ARGS__; fflush(stdout); \
                       _exit(fails ? 1 : 0); } waitpid(p_, &st_, 0); if (!WIFEXITED(st_) || WEXITSTATUS(st_)) fails++; } while (0)

static int msg_is(const char *m) { return ui.msg_t && !strcmp(ui.msg, m); }
static const char *dir;
static void shot(const char *n)
{
    char p[300];
    uint32_t i;
    FILE *f;
    ui.force = 1, frames(1);
    if (!dir)
        return;
    snprintf(p, sizeof p, "%s/%s%s.ppm", dir, BOARD_SMK37 ? "smk-" : "fm1-", n);
    if (!(f = fopen(p, "wb")))
        return;
    fprintf(f, "P6 240 240 255\n");
    for (i = 0; i < 240u * 240u; i++) {
        uint16_t c = swap16(screen[i]);
        fputc((c >> 11) * 255 / 31, f), fputc((c >> 5 & 63) * 255 / 63, f), fputc((c & 31) * 255 / 31, f);
    }
    fclose(f);
}
static void kit34(void)                              /* KIT 3/4 */
{
    lnp_stage = 0, ui.home = 0, ui.menu = 0;
    lnp_drums_open(2);
    frames(3), ui.msg_t = 0;
}
static void setkit(uint32_t k) { TDRUM->p[P_E0] = (int16_t)k; frames(3); }
static void clean(void) { frames(260); ui.msg_t = 0; }   /* (every notice gone) */
static void grid_edit(void)                          /* the GRID, the hit under the cursor turned over */
{
    lnp_drums_open(1), frames(3);
    knob(EN_K3, dstep_has(&TDRUM->dstep[drum_cursor], drum_lane) ? -1 : 1);
}
static uint8_t *dr(uint32_t k, uint32_t l) { return lnp_ukt[k] + LNP_UKT_DR + 3u * l; }
static void copy_of(uint32_t kit)                    /* from KIT 3/4: SAVE, SAVE */
{
    kit34(), setkit(kit);
    press(B_SAVE);
    CHECK(lnp_kq == LNP_KQ_COPY, "SAVE on a factory kit asks (%u, %s)", lnp_kq, ui.msg);
    press(B_SAVE);
}
static uint32_t song_sum(uint32_t k) { return st_crc32(lnp_csong(k), sizeof(lnp_c5song_t)); }
static void out(void) { uint32_t n; for (n = 0; n < 4u && lnp_kin(); n++) press(B_HOME), frames(26); clean(); }
static uint32_t mkbank(uint32_t i, uint32_t kit, int tune)   /* bank i stored with this kit, tuned or not */
{
    lnp_load_now(i % 3u), frames(3);
    if (!lnp_used(i))
        CHECK(!lnp_put(i, 1), "bank %u made", i);
    lnp_load_now(i), frames(3);
    setkit(kit);
    memset(drum_tune, 0, sizeof drum_tune), memset(drum_dec, 0, sizeof drum_dec);
    if (tune)
        drum_tune[i % 16u] = 3, drum_dec[2] = -2;
    frames(2);
    CHECK(!lnp_put(i, 1), "bank %u saved", i);
    return i;
}
static uint32_t bank_kit(uint32_t i) { return ((const lnp_c5song_t *)lnp_csong(i))->dkit; }
static void reboot(void)                             /* the flash as it stands, read again */
{
    uint32_t b;
    fl_fail_from = fl_fail_at = -1;
    lnp_uke = 0, lnp_kpg = 0, lnp_kq = 0, settings_later = 0;
    memset(lnp_ukt, 0, sizeof lnp_ukt), memset(lnp_dtw_kit, 0, sizeof lnp_dtw_kit), memset(lnp_dtw_v, 0, sizeof lnp_dtw_v);
    for (b = 0; b < LNP_BANKS; b++)
        lnp_bank_find(b);
    persist_boot();
    lnp_dtw_load = 0, lnp_dtw_sane();
}

int main(int argc, char **argv)
{
    uint32_t i, n, k, c;
    dir = argc > 1 ? argv[1] : 0;
    {
        char d[8];                                       /* (QA Web QW-25-14) FROM: the kits' 7-letter names whole */
        fit(d, DRUM_KIT_NAMES[DRUM_SAMPLED + 4u], &FONT_S, 56);
        CHECK(!strcmp(d, "VINTAGE"), "FROM: VINTAGE whole (%s)", d);
    }
    harness_init();
    frames(40);
    lnp_gd = 0;
    song.playing = 0;
    lnp_stage = 0;
    clean();
    n = DRUM_SAMPLED + 1u;                           /* (909) */

    FORK(   /* 1-2 a copy: asked, HOME no, SAVE yes: into K1, written, the bank on it, NOT SAVED, in */
        kit34(), setkit(n), shot("kit34");
        press(B_SAVE), shot("copy");
        CHECK(lnp_kq == LNP_KQ_COPY && !lnp_ukt_any(), "asked, nothing done");
        press(B_HOME);
        CHECK(!lnp_kq && !lnp_kin() && !lnp_ukt_any() && drum_kit() == n && on_drum_page() && drum_page == 1u, "HOME: no, KIT 3/4");
        copy_of(n);
        CHECK(lnp_kin() == LNP_KP_SOUND && drum_kit() == DRUM_UKT && lnp_ukt[0][0] == LNP_UKT_USED && lnp_ukt[0][1] == 1u &&
                  !strcmp(lnp_kit_nm(DRUM_UKT), "K1 909"), "copied into K1 (%s), in", lnp_kit_nm(DRUM_UKT));
        CHECK(!lnp_kit_dirty() && lnp_unsaved(), "the kit written, the bank NOT SAVED");
        shot("sound");
        hold(B_SAVE), clean();
        CHECK(lnp_kin() && !lnp_unsaved() && lnp_kit_bank() == DRUM_UKT, "SAVE held: the bank on it");
        reboot();
        CHECK(lnp_ukt[0][0] == LNP_UKT_USED && bank_kit(lnp_cur) == DRUM_UKT, "after a power-off too"));

    FORK(   /* 13 edited and dropped: as it was; edited and saved: written; the messages */
        uint8_t u0[LNP_UKT_SZ];
        uint32_t s1;
        copy_of(n), hold(B_SAVE), clean();
        memcpy(u0, lnp_ukt[0], sizeof u0);
        knob(EN_K1, 3);
        CHECK(drum_lane == 3u, "KNOB 1 the drum");
        knob(EN_K2, 1), knob(EN_K3, 4), knob(EN_K4, -2);
        CHECK(lnp_kit_dirty() && !memcmp(u0, lnp_ukt[0], sizeof u0) && lnp_ukw[LNP_UKT_DR + 9u] != 1u &&
                  lnp_ukt_at(0) == lnp_ukw, "edited in RAM, the one that sounds; the stored one as it was");
        CHECK(!lnp_unsaved() && (frames(20), lnp_dirty()), "the kit's edit is not the bank's; the red mark on");
        knob(EN_PRESET, 1);
        shot("more");
        CHECK(lnp_kin() == LNP_KP_MORE, "SELECT: MORE");
        knob(EN_K2, -4);
        CHECK((int8_t)lnp_ukw[LNP_UKT_DR + 11u] == -4, "LEVEL -4 (%d)", (int8_t)lnp_ukw[LNP_UKT_DR + 11u]);
        shot("level");
        knob(EN_PRESET, -1);
        shot("edited");
        press(B_HOME);
        CHECK(lnp_kin() && msg_is("KIT NOT SAVED: AGAIN"), "HOME asks (%s)", ui.msg);
        shot("home-asks");
        knob(EN_K1, 1);
        CHECK(!ui.msg_t || strcmp(ui.msg, "KIT NOT SAVED: AGAIN"), "another control: a no");
        press(B_HOME);
        CHECK(lnp_kin() && msg_is("KIT NOT SAVED: AGAIN"), "asked again");
        frames(30), press(B_HOME);
        CHECK(!lnp_kin() && !lnp_uke && on_drum_page() && msg_is("KIT EDIT NOT KEPT"), "HOME twice: out, dropped (%s)", ui.msg);
        CHECK(!memcmp(u0, lnp_ukt[0], sizeof u0) && lnp_ukt_at(0) == lnp_ukt[0], "13: dropped: as it was");
        clean();
        press(B_SAVE);
        CHECK(lnp_kin() == LNP_KP_SOUND && !lnp_kq, "SAVE on a K: in at once");
        s1 = song_sum(lnp_cur);
        knob(EN_K3, 5);
        bdown(B_SAVE), frames(80);
        CHECK(msg_is("KIT SAVED: K1 909"), "SAVE held: the kit first (%s)", ui.msg);
        bup(B_SAVE), frames(3);
        for (i = 0; i < 400u && !msg_is("BANK SAVED"); i++)
            frames(1);
        CHECK(msg_is("BANK SAVED") && !lnp_kit_dirty() && LNP_KTUNE(dr(0, drum_lane)[1]) == 5, "then the bank (%s)", ui.msg);
        CHECK(song_sum(lnp_cur) == s1, "the bank's record untouched by a kit's edit");
        reboot();
        CHECK(LNP_KTUNE(dr(0, drum_lane)[1]) == 5, "kept after a power-off"));

    FORK(   /* 13 the banks that use it, and only them; 14 the autosaves leave it; a bank loaded drops it */
        copy_of(n), hold(B_SAVE), out();
        c = lnp_cur;
        mkbank(4, DRUM_UKT, 0), mkbank(5, n, 0);
        CHECK(lnp_kit_banks(DRUM_UKT, &k) == 2u && k == (1u << c | 1u << 4), "two banks use it (%x)", k);
        lnp_load_now(4), kit34(), press(B_SAVE);
        CHECK(lnp_kused == 2u, "USED IN %u", lnp_kused);
        knob(EN_K3, 2);
        settings_save();
        fm1_ms += 60000, frames(400), clean();
        CHECK(lnp_kit_dirty() && !dr(0, drum_lane)[1], "14: no autosave writes a kit's edit");
        lnp_nsv_src = 0;
        CHECK(lnp_nsv_lost(), "a bank change asks for it");
        lnp_load_now(5), frames(3);
        CHECK(!lnp_uke && !dr(0, drum_lane)[1], "another bank: the edit gone"));

    FORK(   /* 15 the 16 full: said, nothing changed */
        for (i = 0; i < 16u; i++) {
            out(), copy_of(DRUM_SAMPLED + i);
            CHECK(drum_kit() == DRUM_UKT + i, "copy %u in K%u", i, drum_kit() - DRUM_UKT + 1u);
        }
        out(), kit34(), setkit(n), c = lnp_ukt_sum();
        press(B_SAVE);
        CHECK(lnp_kq == LNP_KQ_FULL, "16 KITS FULL");
        shot("full");
        press(B_SAVE);
        CHECK(lnp_kq == LNP_KQ_FULL && lnp_ukt_sum() == c && drum_kit() == n, "SAVE: nothing");
        press(B_HOME);
        CHECK(!lnp_kq && on_drum_page(), "HOME: back");
        setkit(DRUM_UKT + 15u), press(B_SAVE), knob(EN_PRESET, 1), knob(EN_K4, 1), press(B_SAVE);
        CHECK(lnp_kq == LNP_KQ_FULL, "MORE's COPY too"));

    FORK(   /* 28 the first K no stored bank names */
        mkbank(4, DRUM_UKT, 0);                      /* (K1 EMPTY, a bank on it) */
        lnp_load_now(0), copy_of(n);
        CHECK(drum_kit() == DRUM_UKT + 1u, "28: into K2 (%s)", lnp_kit_nm(drum_kit()));
        for (i = 2; i < 16u; i++)
            out(), copy_of(n);
        out(), copy_of(n);
        CHECK(drum_kit() == DRUM_UKT, "the last free, K1, at the end (%s)", lnp_kit_nm(drum_kit())));

    FORK(   /* 5 NAME: POS, CHAR, DONE; HOME leaves it; empty: said; COPY in MORE takes what sounds */
        copy_of(n);
        knob(EN_PRESET, 1), press(B_SAVE);
        CHECK(lnp_kin() == LNP_KP_NAME, "NAME");
        knob(EN_K2, 3), knob(EN_K3, 1);
        CHECK(lnp_kpos == 3u && lnp_knb[3] == 'A', "the 4th letter: %c", lnp_knb[3]);
        shot("name");
        press(B_HOME);
        CHECK(lnp_kin() == LNP_KP_MORE && !lnp_kit_dirty(), "HOME: as it was");
        press(B_SAVE), knob(EN_K2, 3), knob(EN_K3, 2), press(B_SAVE);
        CHECK(lnp_kin() == LNP_KP_MORE && !strcmp(lnp_kit_nm(DRUM_UKT), "K1 909B"), "named %s", lnp_kit_nm(DRUM_UKT));
        knob(EN_K2, 2);
        knob(EN_K4, 1), press(B_SAVE), shot("copy-of-k");
        CHECK(lnp_kq == LNP_KQ_COPY, "COPY asks");
        press(B_SAVE);
        CHECK(drum_kit() == DRUM_UKT + 1u && !strcmp(lnp_kit_nm(DRUM_UKT + 1u), "K2 909B") && (int8_t)dr(1, drum_lane)[2] == 2 &&
                  !dr(0, drum_lane)[2] && !strcmp(lnp_kit_nm(DRUM_UKT), "K1 909"), "K2 what sounded, K1 as saved (%s)", lnp_kit_nm(DRUM_UKT));
        knob(EN_PRESET, 1), press(B_SAVE), memset(lnp_knb, ' ', 8), press(B_SAVE);
        CHECK(lnp_kin() == LNP_KP_NAME && msg_is("NAME IS EMPTY"), "an empty name (%s)", ui.msg));

    FORK(   /* 9 a copy in a tuned bank keeps the tuning */
        kit34(), setkit(n);
        drum_tune[4] = 3, drum_dec[4] = -1, frames(2);
        copy_of(n);
        frames(5);
        CHECK(drum_kit() == DRUM_UKT && drum_tune[4] == 3 && drum_dec[4] == -1 && lnp_dtw_tuned(DRUM_UKT), "9: tuned as before");
        drum_lane = 4, shot("bank-adds");
        hold(B_SAVE), clean(), lnp_load_now(lnp_cur), frames(3);
        CHECK(drum_tune[4] == 3 && drum_dec[4] == -1, "and saved so"));

    FORK(   /* 16 deleted: the banks of both groups on the origin, their tuning kept; 27 another kit there: none of it */
        copy_of(n), hold(B_SAVE), out();
        c = lnp_cur;
        mkbank(4, DRUM_UKT, 1), mkbank(11, DRUM_UKT, 1), mkbank(12, DRUM_UKT, 0), mkbank(13, n, 1);
        lnp_load_now(11), kit34(), press(B_SAVE), knob(EN_PRESET, 1), knob(EN_K4, 2), press(B_SAVE);
        CHECK(lnp_kq == LNP_KQ_DEL, "asked");
        shot("delete");
        press(B_HOME);
        CHECK(!lnp_kq && lnp_kin() == LNP_KP_MORE && lnp_ukt_any() == 1u, "HOME: no");
        knob(EN_K2, 1), press(B_SAVE), shot("delete-changed");
        press(B_SAVE);
        CHECK(!lnp_ukt_any() && !lnp_kin() && drum_kit() == n && on_drum_page(), "gone, KIT 3/4 on the origin");
        CHECK(msg_is("KIT DELETED"), "said (%s)", ui.msg);
        for (i = 0; i < 400u && !msg_is("BANKS PLAY 909"); i++)
            frames(1);
        CHECK(msg_is("BANKS PLAY 909"), "and what they play (%s)", ui.msg);
        CHECK(!lnp_unsaved() && drum_tune[11] == 3, "the bank loaded saved so, tuned");
        for (i = 0; i < 3u; i++) {
            static const uint8_t B[3] = {4, 11, 12};
            lnp_load_now(B[i]), frames(3);
            CHECK(bank_kit(B[i]) == n && drum_kit() == n && drum_tune[B[i]] == (B[i] == 12u ? 0 : 3), "16: bank %u (%d)", B[i], drum_tune[B[i]]);
        }
        CHECK(bank_kit(c) == n, "16: the first one");
        copy_of(n + 1u);
        CHECK(drum_kit() == DRUM_UKT, "K1 again");
        for (i = 0; i < 16u; i++)
            CHECK(!drum_tune[i] && !drum_dec[i], "27: none of the old tuning (%u)", i));

    FORK(   /* Auditor K-1: 909 tuned, stored; then K1 (from 909) chosen, stored: the 909's row at rest. K1 deleted: the
             * bank plays as it did, loaded or not, no NOT SAVED; a row of a third kit stays at rest */
        copy_of(n), hold(B_SAVE), out();
        for (i = 0; i < 3u; i++) {
            static const uint8_t B[3] = {4, 5, 12};
            mkbank(B[i], i == 2u ? n + 1u : n, 1);
            CHECK(((const lnp_c5song_t *)lnp_csong(B[i]))->rsv[0], "K-1: bank %u tuned", B[i]);
            setkit(DRUM_UKT);
            CHECK(!lnp_put(B[i], 1) && !drum_tune[B[i]], "K-1: on K1, not tuned");
        }
        lnp_load_now(5), frames(3), kit34(), press(B_SAVE), lnp_kit_del(), frames(5);
        CHECK(drum_kit() == n && !drum_tune[5] && !drum_dec[2] && !lnp_unsaved(), "K-1: the bank loaded: as it sounded, saved");
        for (i = 0; i < 2u; i++) {
            lnp_load_now(4u + i), frames(3);
            CHECK(drum_kit() == n && !drum_tune[4u + i] && !drum_dec[2] && !lnp_unsaved(), "K-1: bank %u loaded again: untuned", 4u + i);
        }
        lnp_load_now(12), frames(3);
        CHECK(drum_kit() == n && !drum_tune[12] && ((const lnp_c5song_t *)lnp_csong(12))->rsv[0], "K-1: another kit's row at rest");
        setkit(n + 1u);
        CHECK(drum_tune[12] == 3, "K-1: and it wakes with its kit"));

    FORK(   /* 17 the power cut at each write of a delete: no bank on an empty K, none untuned; again: done */
        uint32_t w;
        uint32_t bad = 0;
        uint32_t wr = 0;
        copy_of(n), hold(B_SAVE), out();
        mkbank(4, DRUM_UKT, 1), mkbank(11, DRUM_UKT, 1), mkbank(20, DRUM_UKT, 1);
        lnp_kit_put();
        kit34(), lnp_kit_enter(0);
        for (w = 1; w < 400u; w++) {
            int st;
            pid_t p;
            fflush(stdout);
            p = fork();
            if (!p) {
                int cut;
                fails = 0;
                fl_fail_from = (int)w;
                lnp_kit_del();
                cut = fl_fail_from == 1;
                reboot();
                for (i = 0; i < LNP_SONGS; i++)
                    if (lnp_used(i) && bank_kit(i) >= DRUM_UKT)
                        CHECK(lnp_ukt[bank_kit(i) - DRUM_UKT][0] == LNP_UKT_USED, "17: cut at %u: bank %u on an empty K", w, i);
                for (i = 0; i < 3u; i++) {
                    static const uint8_t B[3] = {4, 11, 20};
                    lnp_load_now(B[i]), frames(3);
                    CHECK(drum_tune[B[i] % 16u] == 3 && drum_dec[2] == -2, "17: cut at %u: bank %u untuned (kit %u)", w, B[i], bank_kit(B[i]));
                }
                if (lnp_ukt[0][0] == LNP_UKT_USED) {
                    setkit(DRUM_UKT), kit34(), lnp_kit_enter(0), lnp_kit_del();
                    CHECK(!lnp_ukt_any() && bank_kit(4) == n && bank_kit(20) == n, "17: again: done");
                }
                fflush(stdout);
                _exit(fails ? 2 : cut ? 1 : 0);
            }
            waitpid(p, &st, 0);
            if (!WIFEXITED(st) || WEXITSTATUS(st) == 2)
                bad++;
            else if (WEXITSTATUS(st))
                wr++;
            else
                break;
        }
        CHECK(!bad && wr > 10u && w < 400u, "17: %u cuts, %u bad", wr, bad));

    FORK(   /* 18 playing: said, nothing written; SHOW: said once, in at the second; no edit there */
        copy_of(n), hold(B_SAVE), out(), c = fl_progs;
        song.playing = 1;
        kit34(), setkit(n), press(B_SAVE);
        CHECK(!lnp_kq && msg_is("STOP TO COPY"), "%s", ui.msg);
        setkit(DRUM_UKT), press(B_SAVE), knob(EN_PRESET, 1), knob(EN_K4, 2), press(B_SAVE);
        CHECK(!lnp_kq && msg_is("STOP TO DELETE"), "%s", ui.msg);
        knob(EN_K2, 1), hold(B_SAVE);
        CHECK(msg_is("STOP TO SAVE") && lnp_kit_dirty() && fl_progs == c, "%s", ui.msg);
        song.playing = 0, clean();
        hold(B_SAVE), clean();
        CHECK(!lnp_kit_dirty(), "stopped: saved");
        knob(EN_K2, 1), frames(20);
        bdown(B_HOME), frames(200);
        CHECK(!lnp_show && msg_is("KIT NOT SAVED: AGAIN"), "SHOW: said (%s)", ui.msg);
        bup(B_HOME), frames(3), bdown(B_HOME), frames(200), bup(B_HOME), frames(3);
        CHECK(lnp_show && lnp_kit_dirty() && !lnp_kin(), "18: the second time in, the edit still sounding");
        lnp_load_now(lnp_cur == 0 ? 1 : 0);
        CHECK(!lnp_uke && msg_is("KIT EDIT NOT KEPT"), "SHOW: another bank: said (%s)", ui.msg));

    FORK(   /* RF-11 with a kit edited too */
        copy_of(n), knob(EN_K3, 1);
        bdown(B_HOME), frames(200), bup(B_HOME), frames(3);
        CHECK(lnp_ask && !lnp_show, "asked");
        shot("rf11");
        press(B_GLO);
        CHECK(lnp_show && lnp_kit_dirty() && msg_is("SAVED - SHOW") && lnp_kit_bank() == DRUM_UKT, "KEEP: the bank (%s)", ui.msg);
        for (i = 0; i < 400u && !msg_is("KIT NOT SAVED"); i++)
            frames(1);
        CHECK(msg_is("KIT NOT SAVED"), "the kit not (%s)", ui.msg));

    /* UX's seven on the provisional emulator: a K named in the question's title, a bank change with only a kit edited,
     * the groove's question before anything is written, SEQ in the kit, NAME without 1/1, another K's edit said */
    FORK(
        copy_of(n), hold(B_SAVE), clean();
        CHECK(lnp_kin() == LNP_KP_SOUND, "in");
        press(B_SEQ);
        CHECK(lnp_kin() == LNP_KP_MORE, "UX: SEQ: MORE (%u)", lnp_kin());
        press(B_SEQ);
        CHECK(lnp_kin() == LNP_KP_SOUND, "UX: SEQ: SOUND (%u)", lnp_kin());
        knob(EN_PRESET, 1), press(B_SAVE);
        {
            char ti[20] = "";
            uint32_t tk = 1, tn = 1;
            lnp_foot_title(cur_page(), ti, &tk, &tn);
            CHECK(lnp_kin() == LNP_KP_NAME && !strcmp(ti, "NAME") && tk == 3u && tn == 3u,   /* (2.7, UX: in the sequence) */
                  "UX: NAME 3/3 (%s %u/%u)", ti, tk, tn);
        }
        press(B_SEQ);
        CHECK(lnp_kin() == LNP_KP_NAME, "UX: SEQ in NAME: nothing"));
    FORK(
        copy_of(n), hold(B_SAVE), clean(), knob(EN_K3, 2), c = lnp_cur;
        CHECK(lnp_kit_dirty() && !lnp_unsaved() && lnp_nsv_lost() == 2, "only the kit edited");
        press(B_GLO), press(B_HOME), fm1_ms += 600, knob_now(EN_PRESET, 1), frames(2);   /* (STAGE, by a button) */
        CHECK(lnp_cur == c && msg_is("KIT NOT SAVED: AGAIN"), "UX: the bank asks for the kit (%u, %s)", lnp_cur, ui.msg);
        shot("bank-kit");
        fm1_ms += 600, knob_now(EN_PRESET, 1), frames(2);
        CHECK(lnp_cur != c && !lnp_uke && msg_is("KIT EDIT NOT KEPT"), "UX: again: gone, said (%u, %s)", lnp_cur, ui.msg));
    FORK(   /* two things not saved: the question of always */
        copy_of(n), knob(EN_K3, 2), c = lnp_cur;
        CHECK(lnp_unsaved() && lnp_nsv_lost() == 1, "the bank too");
        press(B_GLO), press(B_HOME), fm1_ms += 600, knob_now(EN_PRESET, 1), frames(2);   /* (STAGE, by a button) */
        CHECK(lnp_cur == c && msg_is("NOT SAVED: AGAIN TO GO"), "UX: both: as ever (%s)", ui.msg));
    FORK(   /* another K entered, or a factory kit copied, with K1's edit pending */
        copy_of(n), out(), copy_of(n + 1u), hold(B_SAVE), out(), clean();
        kit34(), setkit(DRUM_UKT), press(B_SAVE), knob(EN_K3, 2);
        press(B_GLO), press(B_GLO), kit34(), setkit(DRUM_UKT + 1u);
        CHECK(lnp_kit_dirty() && !lnp_kin(), "K1's edit left by a button");
        press(B_SAVE);
        CHECK(!lnp_kin() && msg_is("KIT NOT SAVED: AGAIN"), "K2: asked (%s)", ui.msg);
        frames(30), press(B_SAVE);
        CHECK(lnp_kin() && lnp_uke == 2u && msg_is("KIT EDIT NOT KEPT"), "K2: in, said (%s)", ui.msg);
        clean(), knob(EN_K3, 2), press(B_GLO), press(B_GLO), kit34(), setkit(n), press(B_SAVE);
        CHECK(!lnp_kq && msg_is("KIT NOT SAVED: AGAIN"), "a copy: asked first (%s)", ui.msg);
        frames(30), press(B_SAVE);
        CHECK(lnp_kq == LNP_KQ_COPY, "then its own question");
        press(B_SAVE);
        CHECK(lnp_kin() && lnp_uke == 3u && msg_is("KIT EDIT NOT KEPT") && !dr(1, drum_lane)[1], "K3: said (%s)", ui.msg));
    FORK(   /* SAVE held with a kit and a groove edited; a USER groove other banks play: its question first */
        uint8_t u0[LNP_UKT_SZ];
        copy_of(n), hold(B_SAVE), out();
                memcpy(u0, lnp_ukt[0], sizeof u0);
        kit34(), press(B_SAVE), knob(EN_K3, 3);
        grid_edit();
        CHECK(lnp_grv_edited() && lnp_kit_dirty(), "both edited");
        hold(B_SAVE);
        CHECK(msg_is("KIT + GROOVE SAVED") && !lnp_kit_dirty() && !lnp_grv_edited(), "UX: %s", ui.msg);
        for (i = 0; i < 400u && !msg_is("BANK SAVED"); i++)
            frames(1);
        CHECK(msg_is("BANK SAVED") && !lnp_unsaved(), "UX: then %s", ui.msg);
        c = lnp_cur, clean();
        lnp_load_now(c == 0 ? 1 : 0), frames(3);     /* (another bank on USER 1) */
        lnp_scn[0].drum = (uint8_t)((LNP_NGROOVE + 1u) << 1 | 1u), lnp_scene_apply(0, 1), frames(2);
        lnp_stage = 1, ui.home = 0, ui.menu = 0, frames(2);   /* (2.7.x, Jim: the bank saved off a preset's page) */
        hold(B_SAVE), clean(), lnp_load_now(c), frames(3);
        memcpy(u0, lnp_ukt[0], sizeof u0);
        kit34(), press(B_SAVE), knob(EN_K3, 3);
        grid_edit();
        i = fl_progs, hold(B_SAVE);
        CHECK(ui.arm && msg_is("STORE USER 1 IN 2 BANKS") && lnp_kit_dirty() && !memcmp(u0, lnp_ukt[0], sizeof u0) && fl_progs == i,
              "UX: asked before anything is written (%s)", ui.msg);
        press(B_SAVE);
        CHECK(!ui.arm && !lnp_kit_dirty() && !lnp_grv_edited() && msg_is("KIT + GROOVE SAVED"), "UX: yes: all (%s)", ui.msg));

    for (k = 0; k < 32u && ((LNP_KIT_SHOWN >> k) & 1u); k++)
        ;
    k += DRUM_SAMPLED;
    FORK(   /* 7 a bank of a hidden kit saved with another one: asked; its own copy: not; back on it: no mark */
        kit34(), setkit(k); CHECK(!lnp_put(lnp_cur, 1), "saved"); lnp_load_now(lnp_cur), clean();
        kit34(), shot("hidden");
        CHECK(!lnp_unsaved(), "as stored");
        knob(EN_K1, 1), shot("hidden-was");
        CHECK(drum_kit() != k && lnp_unsaved(), "another");
        hold(B_SAVE);
        CHECK(lnp_kq == LNP_KQ_LEAVE && bank_kit(lnp_cur) == k, "7: LEAVES?");
        shot("leaves");
        press(B_HOME);
        CHECK(!lnp_kq && lnp_unsaved() && bank_kit(lnp_cur) == k, "HOME: not saved");
        knob(EN_K1, -1);
        CHECK(drum_kit() == k && !lnp_unsaved(), "back: no mark");
        knob(EN_K1, 1), i = drum_kit();
        hold(B_SAVE), press(B_SAVE);
        CHECK(!lnp_kq && !lnp_unsaved() && bank_kit(lnp_cur) == i && msg_is("BANK SAVED"), "SAVE: saved (%s)", ui.msg);
        setkit(k); CHECK(!lnp_put(lnp_cur, 1), "saved"); lnp_load_now(lnp_cur), clean();
        copy_of(k), hold(B_SAVE);
        CHECK(!lnp_kq && bank_kit(lnp_cur) == DRUM_UKT, "its copy: not asked"));
    FORK(   /* LEAVES? in RF-11 */
        setkit(k); CHECK(!lnp_put(lnp_cur, 1), "saved"); lnp_load_now(lnp_cur), clean();
        setkit(n), stage();
        bdown(B_HOME), frames(200), bup(B_HOME), frames(3);
        CHECK(lnp_ask, "RF-11");
        press(B_GLO);
        CHECK(lnp_kq == LNP_KQ_LEAVE && lnp_ask && !lnp_show, "LEAVES? over it");
        press(B_HOME);
        CHECK(!lnp_kq && lnp_ask, "HOME: RF-11 again");
        press(B_GLO), press(B_SAVE);
        CHECK(lnp_show && bank_kit(lnp_cur) == n, "SAVE: in"));

    FORK(   /* USR, SYN, an empty K: no copy; the writes that fail: said, nothing lost */
        uint8_t u0[LNP_UKT_SZ];
        kit34(), setkit(DRUM_USR), press(B_SAVE);
        CHECK(!lnp_kq && msg_is("SAMPLES: NOT YET"), "%s", ui.msg);
        setkit(DRUM_SYN), press(B_SAVE);
        CHECK(!lnp_kq && msg_is("SYN: NO COPY"), "%s", ui.msg);
        setkit(DRUM_UKT + 4u), press(B_SAVE), shot("empty");
        CHECK(!lnp_kq && !lnp_kin() && msg_is("NO KIT HERE"), "%s", ui.msg);
        setkit(n), press(B_SAVE), fl_fail_from = 1, press(B_SAVE), fl_fail_from = -1;
        CHECK(!lnp_ukt_any() && drum_kit() == n && msg_is("COPY FAILED") && !lnp_kin(), "%s", ui.msg);
        copy_of(n), hold(B_SAVE), clean(), memcpy(u0, lnp_ukt[0], sizeof u0);
        knob(EN_K3, 2), fl_fail_from = 1, hold(B_SAVE), fl_fail_from = -1;
        CHECK(msg_is("KIT SAVE FAILED") && lnp_kit_dirty() && !memcmp(u0, lnp_ukt[0], sizeof u0), "%s", ui.msg);
        clean(), hold(B_SAVE);
        CHECK(!lnp_kit_dirty(), "again: saved"));

    FORK(   /* UX K2: the name written: SAVE held takes it and saves it; any other way out says it was not */
        static const uint8_t W[7] = {B_EDIT, B_FX, B_SCL, B_ENV, B_LFO, B_ARP, B_GLO};
        copy_of(n), hold(B_SAVE), clean();
        ENC_ADD(EN_PRESET, 1), frames(3), press(B_SAVE);
        CHECK(lnp_kin() == LNP_KP_NAME, "NAME");
        press(B_HOME);
        CHECK(lnp_kin() == LNP_KP_MORE && !msg_is("NAME NOT SAVED"), "nothing written: HOME says nothing (%s)", ui.msg);
        clean(), press(B_SAVE), knob(EN_K3, 3);
        CHECK(lnp_kit_nm_dirty(), "a letter turned");
        press(B_HOME);
        CHECK(lnp_kin() == LNP_KP_MORE && msg_is("NAME NOT SAVED") && !lnp_kit_dirty(), "HOME: said (%s)", ui.msg);
        clean(), press(B_SAVE), knob(EN_K3, 3), hold(B_SAVE);
        CHECK(!memcmp(lnp_ukt[0] + LNP_UKT_NAME, lnp_knb, 1) && lnp_ukt[0][LNP_UKT_NAME] != '9' && !lnp_kit_dirty() &&
                  !memcmp(ui.msg, "KIT SAVED: K1 ", 14) && strcmp(ui.msg, "KIT SAVED: K1 909"), "SAVE held: the name written (%s)", ui.msg);
        for (i = 0; i < NELEM(W); i++) {
            uint32_t q, ok = 0;
            out(), kit34(), setkit(DRUM_UKT), press(B_SAVE), ENC_ADD(EN_PRESET, 1), frames(3), clean(), press(B_SAVE), knob(EN_K3, 2);
            CHECK(lnp_kin() == LNP_KP_NAME && lnp_kit_nm_dirty(), "NAME again (%u)", lnp_kin());
            press(W[i]);
            for (q = 0; q < 260u && !ok; q++)
                ok = msg_is("NAME NOT SAVED"), frames(1);
            CHECK(ok && !lnp_kin(), "button %u: said (%u, %s)", W[i], lnp_kin(), ui.msg);
        }
        {
            uint32_t q, ok = 0;
            out(), kit34(), setkit(DRUM_UKT), press(B_SAVE), ENC_ADD(EN_PRESET, 1), frames(3), clean(), press(B_SAVE), knob(EN_K3, 2);
            bdown(B_HOME), frames(200), bup(B_HOME), frames(3);
            CHECK(lnp_show, "HOME 3 s: SHOW");
            for (q = 0; q < 400u && !ok; q++)
                ok = msg_is("NAME NOT SAVED"), frames(1);
            CHECK(ok, "said there (%s)", ui.msg);
        });
    FORK(   /* UX K3: HOME three times quick: asked, still asked, the edit whole; after a rest its yes. HOME's no to STORE
             * USER 1 IN 2 BANKS is not a way out */
        copy_of(n), hold(B_SAVE), clean(), knob(EN_K3, 2);
        press(B_HOME), press(B_HOME), press(B_HOME);
        CHECK(lnp_kin() && lnp_kit_dirty() && msg_is(LNP_KIT_TXT), "three quick: still asked (%s)", ui.msg);
        frames(30), press(B_HOME);
        CHECK(!lnp_kin() && msg_is("KIT EDIT NOT KEPT"), "after a rest: yes (%s)", ui.msg);
        clean(), kit34(), press(B_SAVE), clean(), knob(EN_K3, 2);
        lnp_sarm(LNP_ARM_GSAVE), ui_message("STORE USER 1 IN 2 BANKS"), ui.msg_t = UI_ARM_T;
        press(B_HOME);
        CHECK(!ui.arm && !ui.msg_t && lnp_kin() && lnp_kit_dirty(), "STORE's no, no more (%s)", ui.msg);
        frames(30), press(B_HOME);
        CHECK(lnp_kin() && msg_is(LNP_KIT_TXT), "then HOME asks (%s)", ui.msg));
    FORK(   /* UX K4: a K copied with edits: they go with it, said; K1 as stored */
        uint8_t u0[LNP_UKT_SZ];
        copy_of(n), hold(B_SAVE), clean(), memcpy(u0, lnp_ukt[0], sizeof u0), knob(EN_K3, 2);
        ENC_ADD(EN_PRESET, 1), frames(3), knob(EN_K4, 1), press(B_SAVE), shot("copy-edited");
        CHECK(lnp_kq == LNP_KQ_COPY, "asked");
        press(B_SAVE);
        CHECK(!memcmp(u0, lnp_ukt[0], sizeof u0) && memcmp(u0 + LNP_UKT_DR, lnp_ukt[1] + LNP_UKT_DR, 48) && lnp_uke == 2u, "K1 as stored, K2 edited"));
#if BOARD_SMK37
    FORK(   /* UX K1: < > (and any bank change) under a kit's question: nothing. S6: KNOB BANK + FADER BANK in the kit too */
        uint32_t cur0 = lnp_cur;
        setkit(k); CHECK(!lnp_put(lnp_cur, 1), "saved"); lnp_load_now(lnp_cur), clean();
        setkit(n), stage();
        bdown(B_HOME), frames(200), bup(B_HOME), frames(3), press(B_GLO);
        CHECK(lnp_kq == LNP_KQ_LEAVE && lnp_ask, "LEAVES? over RF-11");
        for (i = 0; i < 4u; i++)
            fm1_in.buttons |= 1u << SMK_BTN_RIGHT, frames(3), fm1_in.buttons &= ~(1u << SMK_BTN_RIGHT), frames(3);
        CHECK(lnp_cur == cur0 && lnp_cue == LNP_NONE && lnp_kq == LNP_KQ_LEAVE && drum_kit() == n, "> > > >: nothing");
        lnp_nsv_src = LNP_NS_PC;
        CHECK(lnp_nsv_hold(1) == 1, "a PC neither");
        press(B_HOME), press(B_HOME), clean(), copy_of(n), i = lnp_smk_play;
        lnp_pads_mode_next();
        CHECK(lnp_kin() && lnp_smk_play == i && !ui.msg_t, "in the kit: the pads' mode stays");
        shot("smk-in-kit"));
#endif

    {   /* every message on the screen whole (23), every question's lines within the glass */
        static const char *const M[] = {"KIT NOT SAVED: AGAIN", "KIT EDIT NOT KEPT", "KIT SAVE FAILED", "SHOW: KIT NOT SAVED",
                                        "KIT SAVED: K16 WWWWWWWW", "BANKS PLAY BOOMBAP", "STOP TO DELETE"};
        for (i = 0; i < NELEM(M); i++)
            CHECK(strlen(M[i]) <= 23u && text_w(&FONT_S, M[i]) <= 236, "%s", M[i]);
        CHECK(text_w(&FONT_S, "NOT SAVED: BANK+PRESET+KIT") <= 230, "RF-11's first line");
    }
#if BOARD_SMK37
    FORK(   /* the pads: the 16 drums in the kit, any mode; the one hit chosen; the mode back when left */
        i = 0, lnp_smk_play = 3;
        copy_of(n), frames(3);
        CHECK(lnp_pad_play && !lnp_pad_pick, "PADS: BANKS, in the kit: its drums");
        lnp_on_ext_pad(SMK_EXT_DAW + 8u + 5u, 100), lnp_on_ext_pad(SMK_EXT_DAW + 8u + 5u, 0), frames(2);
        CHECK(drum_lane == LNP_PP_DEG(13u), "the pad hit chosen (%u)", drum_lane);
        out(), frames(3);
        CHECK(!lnp_kin() && lnp_pad_play == (lnp_pad_scr == LNP_PS_DRUM), "out: the screen's (%u)", lnp_pad_scr);
        while (!lnp_stage && i++ < 8u)
            press(B_HOME);
        CHECK(lnp_stage && !lnp_pad_play && lnp_pad_pick && lnp_smk_stage == 3u, "STAGE: PADS: BANKS again (%u)", lnp_smk_stage));
#endif
    printf("lnp_ukui: %s (%d failed)\n", fails ? "FAILED" : "ok", fails);
    return fails != 0;
}
