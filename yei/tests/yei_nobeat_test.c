/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya
 * Yei Edition (JJ, 25-Dec): J-BEAT is gone; what was saved with it (eng_drum_gone.c).
 *   N-1  its numbers, 704..767, by the panel, MIDI and the editor: the sound stays, "NO J-BEAT"
 *   N-2  a favourite that holds one: passed over by < / > and PATCH, says "NO J-BEAT", still in its slot after; WRITE
 *        over it asks first
 *   N-3  power-on on its number: J-106
 *   N-4  a project with a J-BEAT track: silent, "NO J-BEAT", its steps and values kept, every screen draws, no button
 *        sticks and the next synth sounds
 *   N-5  SEQ REC / SEQ PLAY go round ten synths and J-FAV
 *   cc -O1 -w -pthread -DFELUCCA_JUNO=1 -Ibuild/gen -Ifirmware/src -Itests -o build/host/yei_nobeat_test tests/yei_nobeat_test.c -lm */
#define YEI_RENDER_LIB 1
#include "yei_render.c"
static int cfails;
#define CK(c, ...) do { int ok_ = !!(c); printf("yei no beat: "); printf(__VA_ARGS__); printf(" %s\n", ok_ ? "ok" : "FAIL"); cfails += !ok_; } while (0)
static int32_t loud(uint32_t n)                             /* the loudest sample of n blocks */
{
    static int32_t o[CTL * 2];
    int32_t top = 0;
    uint32_t i;
    song.master_q12 = MASTER_FULL;
    while (n--) {
        memset(o, 0, sizeof o);
        mix_block(o, CTL);
        host_ticks += CTL * 1000000u / FS;
        for (i = 0; i < CTL * 2u; i++)
            top = o[i] > top ? o[i] : -o[i] > top ? -o[i] : top;
    }
    return top;
}
int main(void)
{
    static project_t q;
    static int16_t p0[P_COUNT];
    static up_rec_t r;
    uint32_t i, k, bad, seen, c;
    char n[17];
    ydir = "/tmp";
    ysetup();
    yload(YEI_GM * 64u);
    (void)loud(100);
    trk_note_on(TSEL, 60, 100);
    CK(loud(400) > 1000, "(the test hears a note)");
    trk_note_off(TSEL, 60);
    yload(YEI_GX * 64u + 3u);
    memcpy(p0, TSEL->p, sizeof p0);
    for (bad = 0, i = 704; i < 768u; i++) {
        ui.msg[0] = 0;
        bad += jr_load_q(i, 0) || strcmp(ui.msg, "NO J-BEAT") || TSEL->eng_req != ENGI_OBX || memcmp(p0, TSEL->p, sizeof p0);
    }
    ui.msg[0] = 0;
    bad += jr_load_q(704, 1) || ui.msg[0];
    CK(!bad, "N-1 its 64 numbers: the sound stays, NO J-BEAT");
    /* a favourite of J-BEAT in slot 3, a J-OBX one in 5 */
    jr_store(4, 0);
    jr_store(2, 0);
    r = *up_rec(2);
    r.engine = ENGI_DRUM;
    up_put(2, &r);
    CK(up_used(2) && up_rec(2)->engine == ENGI_DRUM, "N-2 (a J-BEAT sound is in slot 3)");
    yload(0);
    memcpy(p0, TSEL->p, sizeof p0);
    ui.msg[0] = 0;
    bad = jr_load_q(YEI_GU * 64u + 2u, 0) || strcmp(ui.msg, "NO J-BEAT") || memcmp(p0, TSEL->p, sizeof p0);
    ui.msg[0] = 0;
    bad += !up_load(2) || strcmp(ui.msg, "NO J-BEAT") || memcmp(p0, TSEL->p, sizeof p0) || jr_name_of(YEI_GU * 64u + 2u, n);
    CK(!bad, "N-2 a favourite of it: the sound stays, NO J-BEAT");
    CK(jr_synth_first(JR_LUSER) == YEI_GU * 64u + 4u, "N-2 J-FAV opens on the next one that plays");
    jr_write = 1, jr_ppage = 0, jr_wr_arm = 0;
    jr_pad(8u + 2u);
    CK(up_rec(2)->engine == ENGI_DRUM && strstr(ui.msg, "REPLACE?"), "N-2 WRITE over it asks first ('%s')", ui.msg);
    jr_write = 0, jr_wr_arm = 0;
    jr_last_on = 704;
    jr_boot();
    CK(jr_cur(TSEL) == 0 || TSEL->eng_req == ENGI_JUNO, "N-3 power-on on its number: J-106");
    jr_last_on = YEI_GU * 64u + 2u;
    jr_boot();
    CK(TSEL->eng_req == ENGI_JUNO && up_rec(2)->engine == ENGI_DRUM, "N-3 power-on on that favourite: J-106, the favourite kept");
    /* the project */
    yload(3);
    TSEL->step[0].note[0] = 36, TSEL->step[0].vel = 100;
    project_capture(&q);
    q.t[0].engine = ENGI_DRUM, q.t[0].preset = 5;
    for (i = 0; i < 8u; i++)
        q.t[0].p[P_E0 + i] = (int16_t)(i ? 60 + i : 4);
    q.sum = proj_sum(&q);
    ui.msg[0] = 0;
    i = (uint32_t)project_restore_runtime(&q);
    CK(!i && TSEL->eng_req == ENGI_DRUM && !strcmp(ui.msg, "NO J-BEAT") && TSEL->step[0].note[0] == 36, "N-4 a project with its track loads, NO J-BEAT, its steps kept ('%s')", ui.msg);
    ysettle();
    (void)loud(400);
    for (i = 36; i < 60u; i += 3)
        trk_note_on(TSEL, i, 127);
    CK(loud(400) == 0, "N-4 its track is silent");
    for (i = 36; i < 60u; i += 3)
        trk_note_off(TSEL, i);
    for (i = 0; i < 7u; i++) {
        jr_page = (uint8_t)(i < 3u ? i : 0), jr_pads = i == 3u, jr_patch = i == 4u, jr_plv = i == 5u, jr_arpg = i == 6u;
        ui.force = 1;
        ydraw();
        if (!i)
            yshot("nobeat_track");
    }
    jr_page = jr_pads = jr_patch = jr_plv = jr_arpg = 0;
    for (i = 0; i < 16u; i++)
        jr_pad(i), jr_turn(i & 7u, i & 1 ? 1 : -1), loud(4);
    project_capture(&q);
    CK(q.t[0].engine == ENGI_DRUM && q.t[0].step[0].note[0] == 36, "N-4 saved again it is still a J-BEAT track");
    jr_synth_jump(1);
    (void)loud(100);                                        /* (the load itself, at the next block) */
    trk_note_on(TSEL, 60, 100);
    CK(yei_panel_for(TSEL->eng_req) && loud(400) > 1000, "N-4 SEQ REC: the next synth sounds (%s)", jr_pn()->logo);
    trk_note_off(TSEL, 60);
    yload(0);
    for (seen = c = i = 0; i < 11u; i++) {
        k = jr_list_of(jr_cur(TSEL));
        seen |= 1u << k, c += k == JR_LBEAT;
        jr_synth_jump(1);
    }
    CK(seen == (0xFFFu & ~(1u << JR_LBEAT)) && !c && jr_list_of(jr_cur(TSEL)) == 0, "N-5 the round: ten synths and J-FAV (%03x)", seen);
    printf("yei no beat: %d FAIL\n", cfails);
    return cfails != 0;
}
