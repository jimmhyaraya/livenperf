/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.5 (on the Yei Edition player's report): the SMK-37's volume, an endless knob that started at 724 of 1023 at
 * every power-on, kept with the settings (the side record's last three bytes, ui.c vol_put): written once, when the knob
 * is still and the unit quiet, never in SHOW; a volume turned to nothing is not kept; the other settings as they were;
 * a record of 2.4's: 724. The bank played last with it (every board). -DBOARD_SMK37=1, ASan + UBSan */
#define LNP_NO_CALIB 1
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "editor_host.c"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("lnp_vol25: FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); \
                           printf("\n"); fails++; } } while (0)
static uint32_t gen(void) { st_hdr_t h; memset(&h, 0, sizeof h); return st_current(OBJ_SETTINGS, &h) < 0 ? 0u : h.seq; }
static void turn(int32_t d)
{
    fm1_in.enc_steps[smk_master_enc] = (int16_t)(d * smk_master_dir);
    fm1_adc_read(FM1_ADC_MASTER);
}
static void idle(uint32_t ms)                      /* the main loop's part, as main.c: nothing written in SHOW */
{
    for (; ms >= 20u; ms -= 20u) {
        fm1_ms += 20u;
        if (!lnp_show)
            sections_flush();
    }
}
static void live(uint32_t ms) { for (; ms >= 20u; ms -= 20u) lnp_poll(), idle(20); }
static void off_on(void) { smk_master = 724, vol_kept = 724, bank_last = bank_kept = 0; persist_boot(); }
#define NEAR(a, b) ((a) - (b) < 4 && (b) - (a) < 4)  /* (kept to 4 of 1023) */

int main(void)
{
    uint32_t g, i;
    int32_t v;
    uint8_t fc;
    harness_init();
    lnp_gd = 0;
    song.playing = 0;
    idle(20000);
    CHECK(smk_master == 724, "a new unit: 724 (%d)", (int)smk_master);
    vel_c[2] = VC_N - 1u, vel_lo[2] = 9, vel_hi[2] = 99, fc = vel_c[2];
    g = gen();
    for (i = 0; i < 10; i++)
        turn(-1), idle(200);
    v = smk_master;
    CHECK(v == 724 - 240 && gen() == g, "turning: nothing written yet (%d)", (int)v);
    idle(15000);
    CHECK(gen() == g + 1u, "still and quiet: written once (%u)", gen() - g);
    idle(60000);
    CHECK(gen() == g + 1u, "and not again (%u)", gen() - g);
    vel_c[2] = 0, vel_lo[2] = 1, vel_hi[2] = 127;
    off_on();
    CHECK(NEAR(smk_master, v), "off and on: %d, was %d", (int)smk_master, (int)v);
    CHECK(vel_c[2] == fc && vel_lo[2] == 9 && vel_hi[2] == 99, "the record's VELO curves as they were");
    idle(20000);
    CHECK(gen() == g + 1u, "a power-on writes nothing");
    turn(100), idle(15000), off_on();
    CHECK(smk_master == 1023, "the highest: %d", (int)smk_master);
    g = gen();
    turn(-100), idle(30000);
    CHECK(smk_master == 0 && gen() == g, "turned to nothing: not kept");
    settings.palette ^= 1u, settings_save();
    CHECK(gen() == g + 1u, "another setting written meanwhile");
    off_on();
    CHECK(smk_master == 1023, ".. the last volume that sounds: %d", (int)smk_master);
    {   /* turned to nothing slowly, with rests (QA on the Yei Edition: it came back almost mute) */
        uint32_t r, k;
        for (r = 100; r <= 6000; r *= 2u) {
            smk_master = 820, idle(15000);
            for (k = 0; k < 40; k++)
                turn(-1), idle(r);
            settings.palette ^= 1u, settings_save();
            idle(15000), off_on();
            CHECK(smk_master >= 256, "down to nothing, a rest of %u ms a step: back at %d", r, (int)smk_master);
        }
        smk_master = 200, idle(15000), off_on();
        CHECK(NEAR(smk_master, 256), "20 %%: kept as 25 %% (%d)", (int)smk_master);
        smk_master = 1023, idle(15000), off_on();
    }
    g = gen();
    lnp_show = 1, turn(-5), idle(60000);
    CHECK(gen() == g, "SHOW writes nothing");
    v = smk_master;
    lnp_show = 0, idle(15000);
    CHECK(gen() == g + 1u, "SHOW left: written");
    off_on();
    CHECK(NEAR(smk_master, v), ".. %d", (int)smk_master);
    song.playing = 1, g = gen(), turn(-5), idle(60000);
    CHECK(gen() == g, "not while playing");
    song.playing = 0;
    {   /* (QA) a reset that is not a power-on: the volume as it was left, not the flash's, much louder (SHOW writes nothing) */
        memset(&lnp_rst, 0, sizeof lnp_rst);
        smk_master = 900, idle(15000);
        lnp_show = 1, smk_master = 110;
        lnp_poll();
        CHECK(lnp_rst_ok() && lnp_rst.vol == 110u && lnp_rst.show, "SHOW: the volume in the record (%u)", (unsigned)lnp_rst.vol);
        lnp_show = 1, smk_master = 0, lnp_poll();
        CHECK(lnp_rst_ok() && !lnp_rst.vol, "SHOW: turned to nothing too");
        smk_master = 110, lnp_poll();
        off_on(), lnp_warm = 1, lnp_boot();
        CHECK(smk_master == 110, "a reset: %d", (int)smk_master);
        lnp_show = 1, smk_master = 0, lnp_poll();
        off_on(), lnp_warm = 1, lnp_boot();
        CHECK(smk_master == 0, "a reset in SHOW, turned to nothing: nothing (%d)", (int)smk_master);
        lnp_show = 0, smk_master = 0, lnp_poll();
        off_on(), lnp_warm = 1, lnp_boot();
        CHECK(NEAR(smk_master, 900), "the same out of SHOW (an update's): the flash's (%d)", (int)smk_master);
        off_on(), lnp_warm = 0, lnp_boot();
        CHECK(NEAR(smk_master, 900), "a power-on: the flash's (%d)", (int)smk_master);
        lnp_show = 1, smk_master = 110, lnp_poll();
        lnp_rst.vol = 111u;
        off_on(), lnp_warm = 1, lnp_boot();
        CHECK(NEAR(smk_master, 900), "a record that does not check: the flash's (%d)", (int)smk_master);
        lnp_show = 0, lnp_warm = 0;
    }
    {   /* (Jim 2026-12-22) the bank played last, not the set's first, at a power-on in rehearsal */
        uint32_t a = LNP_NONE, b = LNP_NONE, k;
        lnp_show = 0, lnp_warm = 0, memset(&lnp_rst, 0, sizeof lnp_rst);
        for (k = 0; k < 3u; k++)
            CHECK(lnp_put(k, 1) == 0, "bank %u", k + 1u);
        lnp_set.n = 3, lnp_set.slot[0] = 1, lnp_set.slot[1] = 0, lnp_set.slot[2] = 2, lnp_set_save();
        off_on(), lnp_boot(), live(20000);               /* (the settings an old set brings once: written) */
        off_on(), lnp_boot();
        a = lnp_cur;
        for (k = 0; k < LNP_SONGS; k++)
            if (k != a && lnp_used(k))
                b = k;
        CHECK(a == lnp_set.slot[0] && b != LNP_NONE, "the set's first bank at first (%u), another one (%u)", a, b);
        g = gen();
        live(20000);
        CHECK(gen() == g, "a power-on: nothing written");
        lnp_load_now(b), live(2000), lnp_load_now(a), live(20000);
        CHECK(gen() == g, "a bank passed through: nothing written");
        lnp_load_now(b), live(20000);
        CHECK(gen() == g + 1u, "another bank: written once (%u)", gen() - g);
        live(60000);
        CHECK(gen() == g + 1u, "and not again (%u)", gen() - g);
        off_on(), lnp_boot();
        CHECK(lnp_cur == b && !lnp_show, "off and on: the last bank (%u of %u)", lnp_cur, b);
        CHECK(NEAR(smk_master, 900), ".. the volume with it (%d)", (int)smk_master);
        {   /* (2.6, Jim on the Pro) and its preset: 4 s on it, written once, back at a power-on; one gone: the first */
            lnp_song_t *w;
            uint32_t p0 = lnp_place, p1;
            w = lnp_wget(b);
            for (k = 0; k < 6u; k++)
                w->snd[k] = w->snd[p0], w->snd[k].user = 0, w->snd[k].engine = 0, w->snd[k].preset = (uint8_t)k;
            CHECK(lnp_wput(b) == 0, "six presets in the bank"); lnp_sc_gone();
            off_on(), lnp_boot(), live(20000), g = gen();
            p0 = lnp_place;
            lnp_sound_step(1), live(2000), lnp_sound_step(-1), live(20000);
            CHECK(gen() == g && lnp_place == p0, "a preset passed through: nothing written");
            lnp_play_place(4), p1 = lnp_place, live(20000);
            CHECK(p1 == 4u && gen() == g + 1u, "another preset: written once (%u)", gen() - g);
            live(60000);
            CHECK(gen() == g + 1u, "and not again (%u)", gen() - g);
            off_on(), lnp_boot();
            CHECK(lnp_cur == b && lnp_place == 4u && !lnp_unsaved_said(), "off and on: the last preset (%u), no red mark", lnp_place);
            live(20000);
            CHECK(gen() == g + 1u, "a power-on there: nothing written (%u)", gen() - g);
            w = lnp_wget(b), w->snd[4].kind = LNP_SND_EMPTY;
            CHECK(lnp_wput(b) == 0, "preset 5 taken out"); lnp_sc_gone();
            off_on(), lnp_boot();
            CHECK(lnp_cur == b && lnp_place == p0, "the preset gone: the bank's first (%u)", lnp_place);
            {   /* 2.5's bytes: the bank, no preset; then nothing written by itself */
                uint8_t r[3] = {900u >> 2, (uint8_t)(0xA0u | (b + 1u)), 0};
                r[2] = (uint8_t)~(r[0] + r[1]);
                bank_last = 0, place_kept = 3, vol_take(r, 1);
                CHECK(bank_last == b + 1u && place_kept == 0xFFu && NEAR(smk_master, 900), "2.5's record: read (%u)", bank_last);
                lnp_boot(), g = gen(), live(20000);
                CHECK(lnp_cur == b && lnp_place == p0 && gen() == g, "2.5's record: its bank, the first preset, nothing written");
            }
        }
        g = gen();
        lnp_show = 1, lnp_load_now(a), live(60000);
        CHECK(gen() == g && bank_last == b + 1u, "SHOW: nothing taken, nothing written");
        lnp_show = 0, lnp_load_now(b);
        lnp_set.rsv[0] |= LNP_R0_SHOW, lnp_set_save();
        off_on(), lnp_boot();
        g = gen();
        CHECK(place_last == place_kept, "in SHOW: the last bank's preset as it was");
        CHECK(lnp_show && lnp_cur == lnp_set.slot[0], "switched off in SHOW: SHOW, the set's first bank (%u)", lnp_cur);
        lnp_set.rsv[0] &= (uint8_t)~LNP_R0_SHOW, lnp_set_save();
        off_on(), bank_last = LNP_SONGS + 3u, lnp_boot();
        CHECK(lnp_cur == a, "a bank that is not there: the set's first (%u)", lnp_cur);
        lnp_show = 0, off_on(), lnp_boot(), bank_last = 0;
    }
    {   /* 2.4's record (zeros there), garbage, a sum that does not match */
        side_rec_t r;
        side_fill(&r);
        smk_master = 724, vol_kept = 724;
        memset(r.vel2 + VEL2_LEN - 3u, 0, 3), side_take(&r);
        CHECK(smk_master == 724 && !bank_last, "2.4's record: 724");
        memset(r.vel2 + VEL2_LEN - 3u, 0xFF, 3), side_take(&r);
        CHECK(smk_master == 724, "an erased one: 724");
        vol_put(r.vel2 + VEL2_LEN - 3u, 300), r.vel2[VEL2_LEN - 2u] ^= 4u, side_take(&r);
        CHECK(smk_master == 724 && !bank_last, "a damaged one: 724");
        CHECK(vel_c[2] == fc, "the curves read whatever is there");
    }
    printf("lnp_vol25: %s\n", fails ? "FAIL" : "ok");
    return fails != 0;
}
