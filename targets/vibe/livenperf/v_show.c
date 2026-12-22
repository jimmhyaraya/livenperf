/* SPDX-License-Identifier: GPL-3.0-only
 * LIVEnPERF on VIBE (Port A): SHOW's PICK, SHOW's SETLIST and NOT SAVED (before SHOW), after UX Expert's seventh round
 * approved by Jim (2026-12-16 15:47 UTC: ux/n-pick-1x.png, n-showset-1x.png, n-ask-1x.png). Until now the FM-1's
 * picture (census, vibe/censo-pantallas-es.txt). Reads the core as lnp_stage.c's lnp_stage_draw / lnp_show_list_draw
 * do; a touch does what the unit does: a sound picked (lnp_snd_pick, as a white key in PICK), a song cued (lnp_set_go,
 * as a STAGE pad: a second touch loads it at once), the question answered (GLO / EDIT / HOME tapped, lnp_ask_input).
 * Nothing of the core changed. PICK and SETLIST keep SHOW's row of keys (v_stage.c vs_fkey); NOT SAVED has its own. */

static int vw_pick_on(void)                        /* SHOW: SEQ (K6) tapped, PICK: a sound of the song on the track */
{
    return lnp_stage && !(lnp_gd && !lnp_show) && lnp_pick && !lnp_ask;
}
static int vw_list_on(void)                        /* SHOW: Back tapped, the setlist */
{
    return lnp_stage && lnp_show && lnp_show_list && !lnp_pick && !lnp_ask;
}
static int vw_ask_on(void)                         /* RF-11: Back held 3 s with the song not saved: save, discard, cancel */
{
    return lnp_stage && lnp_ask != 0;
}
static int vw_on(void)
{
    return vw_pick_on() || vw_list_on() || vw_ask_on();
}

/* the rows (tables: UX Expert / Jim place them). PICK and SETLIST: SHOW's (VS_SHOW_K, held PUNCH / DROP as v_stage.c) */
static const vs_key VW_ASK_K[6] = {{"SAVE", 0, VA_NONE}, {"DISCARD", 0, VA_NONE}, {"CANCEL", 0, VA_NONE},
                                   {0, 0, VA_NONE}, {0, 0, VA_NONE}, {0, 0, VA_NONE}};   /* (acts: vw_key) */
static const vs_key *vw_keys(void)
{
    return vw_ask_on() ? VW_ASK_K : lnp_show ? VS_SHOW_K : VS_REH_K;
}

/* ---- PICK ---- */
#define VW_PX 6
#define VW_PY 72
#define VW_PW 112
#define VW_PH 46
#define VW_PSX 118
#define VW_PSY 52
static void vw_tag(int x, int y, uint32_t t, int dim)   /* a track's badge: T1 T2 T3 DR in its colour */
{
    char tn[4];
    v_ttag(tn, t);
    vg_rect(x, y, 22, 17, dim ? VS_DIM : v_tcol(t));
    vg_text(tn, x + 11, y + 1, VG_BOLD, 0x000000, VG_CENTER);
}
static void vw_ring(void)                          /* (QA STAGE-11) RETURN held: the 3 s to the other mode, as STAGE */
{
    uint32_t ring = v_home_held();
    if (ring)
        vg_rect(0, 278, (int)(ring * 480u / 1000u), 3, lnp_show ? VS_AM : VS_RE);
}
static void vw_pick_draw(void)
{
    const lnp_song_t *s = lnp_cur != LNP_NONE ? lnp_song(lnp_cur) : 0;
    uint32_t n, drum = is_drum(TSEL), mine = song.sel == TRK_DRUM ? lnp_drum_snd : lnp_tsnd[song.sel % NPART];
    vs_header();
    vg_text(VT("PICK A SOUND FOR", "PICK A PRESET FOR"), 12, 46, VG_BOLD, VS_HI, VG_LEFT);
    vw_tag(448, 45, song.sel, 0);
    vg_rect(0, 68, 480, 1, VS_SEP);
    for (n = 0; n < LNP_SNDS && n < 16u; n++) {
        int x = VW_PX + (int)(n % 4u) * VW_PSX, y = VW_PY + (int)(n / 4u) * VW_PSY;
        uint32_t kd = s ? lnp_snd_kind(s, n) : LNP_SND_EMPTY, h = lnp_snd_trk(n);
        int on = n == mine && kd != LNP_SND_EMPTY, off = kd == LNP_SND_EMPTY || drum != (kd == LNP_SND_DRUM);
        char tag[4], nm[16];
        if (on)
            vg_rect(x, y, VW_PW, VW_PH, vg_mix(0x000000, VS_TCOL[song.sel & 3u], 0.22f));
        vg_frame(x, y, VW_PW, VW_PH, 1, on ? VS_TCOL[song.sel & 3u] : off ? VS_SEP : VS_MID);
        fmt_int(tag, (int32_t)n + 1);
        vg_text(tag, x + 6, y + 3, VG_SMALL, off ? VS_SEP : VS_DIM, VG_LEFT);
        if (kd != LNP_SND_EMPTY) {
            lnp_snd_label(nm, lnp_cur, n);
            while (str_len(nm) > 1u && vg_text_width(nm, VG_MED) > VW_PW - 12)
                nm[str_len(nm) - 1u] = 0;
            vg_text(nm, x + 6, y + 23, VG_MED, off ? VS_DIM : on ? VS_HI : VS_AM, VG_LEFT);
        }
        if (h < NTRK)                              /* (the track that plays it) */
            vw_tag(x + VW_PW - 26, y + 3, h, off);
    }
    vs_keys();
    if (ui.msg_t && !vs_vol && vs_msg_ok()) {                 /* (QA VB-25) over the title, not over the cells' fourth row */
        vg_rect(0, 42, 440, 24, 0xFFFFFF);
        vg_text(ui.msg, 220, 46, VG_BOLD, 0x000000, VG_CENTER);
    }
    vw_ring();
}
static void vw_pick_touch(int x, int y)
{
    int c = (x - VW_PX) / VW_PSX, r = (y - VW_PY) / VW_PSY;
    if (x < VW_PX || y < VW_PY || c > 3 || r > 3 || (x - VW_PX) % VW_PSX >= VW_PW || (y - VW_PY) % VW_PSY >= VW_PH)
        return;
#ifndef lnp_pick                                   /* (2.0: no PICK, the core's lnp_pick is a constant 0) */
    lnp_pick = 0;                                  /* (as a white key, lnp_pick_key: picked, PICK closed) */
#endif
    ui.force = 1;
    if (!lnp_snd_pick((uint32_t)(r * 4 + c)))
        ui_message(VT("NO SUCH SOUND", "NO SUCH PRESET"));
}

/* ---- SETLIST (SHOW) ---- */
#define VW_LY 72
#define VW_LH 37
#define VW_LROWS 4
static uint8_t vw_lfirst;
static int16_t vw_lscroll;                         /* (coordinator D6: A / B move the list in SHOW SETLIST; 0 again when
                                                    * the list opens) */
static uint8_t vw_lwas;
static void vw_list_draw(void)
{
    int32_t at = lnp_at(lnp_cur, lnp_spos), cq = lnp_cue != LNP_NONE ? lnp_at(lnp_cue, lnp_qpos) : -1, f, row;
    char b[24];
    vs_header();
    vg_text(VT("SETLIST", "BANK ORDER"), 12, 46, VG_BOLD, VS_HI, VG_LEFT);
    fmt_int(b, at >= 0 ? at + 1 : 0);
    str_cpy(b + str_len(b), " OF ", 5);
    fmt_int(b + str_len(b), (int32_t)lnp_set.n);
    vg_text(b, 468, 46, VG_SMALL, VS_MID, VG_RIGHT);
    vg_rect(0, 68, 480, 1, VS_SEP);
    if (!vw_lwas)
        vw_lscroll = 0;
    vw_lwas = 2;                                   /* (set back to 0 by the draw when the list is not on) */
    f = clamp(at - 1 + vw_lscroll, 0, lnp_set.n > VW_LROWS ? (int32_t)lnp_set.n - VW_LROWS : 0);
    if (vw_lscroll > 0 && f - (at - 1) < vw_lscroll)   /* (kept within the list; QA VBF-SCR-12: only what was moved, */
        vw_lscroll = (int16_t)(f - (at - 1) > 0 ? f - (at - 1) : 0);   /* never the edge's own trim) */
    else if (vw_lscroll < 0 && f - (at - 1) > vw_lscroll)
        vw_lscroll = (int16_t)(f - (at - 1) < 0 ? f - (at - 1) : 0);
    vw_lfirst = (uint8_t)f;
    if (!lnp_set.n)
        vg_text(VT("THE SET IS EMPTY", "THE BANK ORDER IS EMPTY"), 240, 120, VG_BIG, VS_DIM, VG_CENTER);
    for (row = 0; row < VW_LROWS && f + row < (int32_t)lnp_set.n; row++) {
        uint32_t i = (uint32_t)(f + row);
        int y = VW_LY + row * VW_LH, now = (int32_t)i == at, nx = (int32_t)i == cq;
        uint8_t sl = lnp_set.slot[i];
        char nm[16];
        if (now)
            vg_rect(0, y, 480, VW_LH - 1, VS_AM);
        vg_rect(4, y + 4, 6, VW_LH - 9, vs_565(LNP_SCOL[lnp_song_col(sl)]));
        fmt_int(b, (int32_t)i + 1);
        vg_text(b, 40, y + 11, VG_BOLD, now ? 0x000000 : VS_DIM, VG_RIGHT);
        lnp_name(sl, nm);
        vg_text(nm, 58, y + 5, VG_BIG, now ? 0x000000 : VS_HI, VG_LEFT);
        if (now)
            vg_text("NOW", 468, y + 11, VG_BOLD, 0x000000, VG_RIGHT);
        else if (nx)
            vg_text("NEXT", 468, y + 11, VG_BOLD, ((v_sn_ms / 400u) & 1u) ? VS_GR : VS_DIM, VG_RIGHT);
    }
    vs_knobs(VW_LY + VW_LROWS * VW_LH + 4);        /* (under the rows: STAGE's own place is over the third one) */
    vs_keys();
    vn_msg();
    vw_ring();
}
static void vw_list_touch(int x, int y)           /* a song: cued, as a STAGE pad (QA STAGE-10: a second touch keeps
                                                    * it cued, as the pads; the core loads at once only stopped) */
{
    uint32_t r;
    (void)x;
    if (y < VW_LY || y >= VW_LY + VW_LROWS * VW_LH)
        return;
    r = vw_lfirst + (uint32_t)(y - VW_LY) / VW_LH;
    if (r < lnp_set.n)
        lnp_set_go(r), ui.force = 1;
}

/* ---- NOT SAVED ---- */
#define VW_AY 190
#define VW_AH 80
static void vw_ask_draw(void)
{
    static const char *const T[3] = {"SAVE", "DISCARD", "CANCEL"}, *const S[3] = {"THEN SHOW", "THEN SHOW", "STAY HERE"},
                             *const B[3] = {"SAVE", "EDIT", "HOME"};   /* (2.5, UX) a Launchkey: its buttons, no keys below */
    const uint32_t C[3] = {VS_GR, VS_RE, VS_AM};
    char nm[16], b[32];
    int i;
    vs_header();
    vg_rect(0, 38, 480, 30, VS_BG2);
    vg_text("GOING TO SHOW", 240, 46, VG_BOLD, VS_MID, VG_CENTER);
    vg_rect(0, 68, 480, 1, VS_SEP);
    vg_text("NOT SAVED", 240, 78, VG_BIG | VG_X2, VS_RE, VG_CENTER);
    if (lnp_cur != LNP_NONE)
        lnp_name(lnp_cur, nm);
    else
        str_cpy(nm, VT("THE SONG", "THE BANK"), sizeof nm);
    str_cpy(b, nm, sizeof b);
    str_cpy(b + str_len(b), " HAS CHANGES", sizeof b - str_len(b));
    if (lnp_any_snd_edited() || lnp_kit_dirty()) { /* (2.5, UX) a preset, a kit edited too: SAVE is the bank's */
        int pe = lnp_any_snd_edited(), ke = lnp_kit_dirty();
        vg_text(pe && ke ? "BANK+PRESET+KIT" : ke ? "BANK + KIT" : "BANK + PRESET", 240, 140, VG_BOLD, VS_HI, VG_CENTER);
        vg_text("SAVE KEEPS THE BANK ONLY", 240, 160, VG_BOLD, VS_AM, VG_CENTER);
    } else {
        vg_text(b, 240, 140, VG_BOLD, VS_HI, VG_CENTER);
        vg_text("SHOW NEVER SAVES. CHOOSE FIRST:", 240, 160, VG_BOLD, VS_AM, VG_CENTER);
    }
    for (i = 0; i < 3; i++) {
        int x = 10 + i * 155;
        vg_frame(x, VW_AY, 149, VW_AH, 1, C[i]);
        vg_text(T[i], x + 74, VW_AY + 14, VG_BIG, C[i], VG_CENTER);
        vg_text(v_lk() ? VR(B[i]) : S[i], x + 74, VW_AY + 50, VG_BOLD, VS_DIM, VG_CENTER);
    }
    if (!v_lk())
        vn_keys_draw(VW_ASK_K, (const char *const[6]){0, 0, 0, 0, 0, 0}, 0u);
    vn_msg();
}
static void vw_ask_do(int i)                       /* SAVE then SHOW / DISCARD then SHOW / CANCEL: GLO / EDIT / HOME tapped */
{
    if (i == 0)
        vq_put(VQ_TAP, B_GLO, 80, 0);
    else if (i == 1)
        vq_put(VQ_TAP, B_EDIT, 80, 0);
    else if (i == 2)
        vq_put(VQ_TAP, B_HOME, 80, 0);
}

/* ---- the hooks (livenperf.c / v_stage.c, the lead's) ---- */
static void vw_draw(void)
{
    if (vw_ask_on())
        vw_ask_draw();
    else if (vw_list_on())
        vw_list_draw();
    else
        vw_pick_draw();
}
static void vw_key(int i)                          /* F1-F6 on NOT SAVED (PICK / SETLIST: SHOW's keys, v_stage.c) */
{
    if (vw_ask_on() && i >= 0 && i < 3)
        vw_ask_do(i);
}
static void vw_touch(int x, int y)                 /* a DOWN */
{
    if (vw_ask_on()) {
        if (y >= VW_AY && y < VW_AY + VW_AH && x >= 10 && x < 10 + 3 * 155 && (x - 10) % 155 < 149)
            vw_ask_do((x - 10) / 155);
        else if (y >= 282 && !v_lk())
            vw_key(x / 80);
    } else if (vw_list_on()) {
        vw_list_touch(x, y);
    } else if (vw_pick_on()) {
        vw_pick_touch(x, y);
    }
}
