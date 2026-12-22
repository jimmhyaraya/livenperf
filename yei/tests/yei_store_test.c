/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya (LIVEnPERF)
 * Yei Edition: the preset store (firmware/src/yei_store.c, editor_yei.c) against a simulated NOR flash, with the real
 * firmware's track code (the hostsim harness, as fm6bank_test.c): save / load / apply / reset / reset all, the order
 * (set, at, pos, subsets, back to natural, kept by reset all), the store full at 128, a long random churn against a
 * model (with reboots), compaction (the most dead first, deletions that still hide something kept, wear), a power cut after every programmed byte and in every erase
 * of many operations (each leaves the state before or after it, and the store goes on working), a sector of another
 * version, a record of another P_COUNT / version, CRC damage, the transport running, the editor's commands 82..89,
 * J-DX7's versions with a voice of their own (PCH entries: saved, loaded, renamed, dropped, full, cut anywhere),
 * and that nothing is ever written outside 0xB1000..0xBAFFF (no page wraps). Prints the cost: erases and bytes a save
 * at most, and the RAM the store keeps. */
#define main hostsim_main
#include "hostsim.c"
#undef main

static int32_t fm1_enc_take(uint32_t e) { (void)e; return 0; }
static void fm1_irq_off(void) {}
static void fm1_irq_on(void) {}
static void lcd_sync(void) {}
static void lcd_power(uint32_t s) { (void)s; }
static void lcd_wake_now(void) {}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p)
{ (void)x; (void)y; (void)w; (void)h; (void)p; }
#define FELUCCA_FLASH 1
#define YEI_STORE_FORCE 1                        /* (the host build is the FM-1's: the store at the SMK's address) */
#include "../firmware/src/gfx.c"
#include "../firmware/src/panel.c"
#include "../firmware/src/ui.c"
#include "../firmware/src/menu_items.c"
static void panel_setup(void) {}

#define AREA_LO 0xB1000u
#define AREA_HI 0xBB000u
static uint8_t nor[0x100000], flash_ok = 1;
static long cut_bytes = -1, cut_erase = -1;      /* the power goes after that many programmed bytes / in that erase */
static int dead;                                 /* .. and stays off */
static int wp;                                   /* write protected: programs and erases "succeed", nothing changes */
static int fail_progs;                           /* the next n programs fail without writing (YEI-G-01) */
static int late_mode, late_skip;                 /* YEI-G-11: after late_skip good programs, one that writes its bytes
                                                  * and returns an error (1: a timeout) or writes nothing and errs (2) */
static uint64_t progs, erases_n;
static uint32_t erases_at[16];                   /* per sector of the area (wear) */
static uint32_t outside, wraps;
static uint32_t ys_rng = 12345u;
static uint32_t rnd(void) { ys_rng ^= ys_rng << 13; ys_rng ^= ys_rng >> 17; ys_rng ^= ys_rng << 5; return ys_rng; }
static int st_read(uint32_t off, void *dst, uint32_t n) { memcpy(dst, nor + off, n); return 0; }
static int st_erase(uint32_t off)
{
    uint32_t i;
    if (off < AREA_LO || off + 4096u > AREA_HI || (off & 0xFFFu))
        outside++;
    if (dead)
        return -8;
    if (wp)
        return 0;
    erases_n++;
    if (off >= AREA_LO && off < AREA_HI)
        erases_at[(off - AREA_LO) >> 12]++;
    if (cut_erase >= 0 && cut_erase-- == 0) {    /* cut during the erase: bits on their way to 1, some there */
        for (i = 0; i < 4096u; i++)
            nor[off + i] |= (uint8_t)(rnd() & (i < 2048u ? 0xFFu : rnd()));
        dead = 1;
        return -8;
    }
    memset(nor + off, 0xFF, 4096);
    return 0;
}
static int st_prog(uint32_t off, const void *src, uint32_t n)
{
    const uint8_t *s = src;
    uint32_t i;
    if ((off & 0xFFu) + n > 256u)
        wraps++;
    if (off < AREA_LO || off + n > AREA_HI)
        outside++;
    if (late_mode && !late_skip--) {
        int m = late_mode;
        late_mode = 0;
        late_skip = 0;
        if (m == 1)
            for (i = 0; i < n; i++)
                nor[off + i] &= s[i];
        return -4;
    }
    if (fail_progs > 0) {                        /* (the driver's fl_enter / WEL failing: -2 / -3, nothing written) */
        fail_progs--;
        return -2;
    }
    for (i = 0; i < n; i++) {
        if (dead || (cut_bytes >= 0 && cut_bytes-- == 0)) {
            if (!dead && (rnd() & 1u))
                nor[off + i] &= s[i] | (uint8_t)rnd();   /* (the byte being programmed: some of its bits) */
            dead = 1;
            return -9;
        }
        if (!wp)
            nor[off + i] &= s[i];
        progs++;
    }
    return 0;
}
static uint32_t irq_save(void) { return 0; }
static void irq_restore(uint32_t f) { (void)f; }
static uint32_t fl_jedec_ram(void) { return 0; }
static void fl_plain_window_init(void) {}
#define FL_FAR(fn) (fn)
#include "../firmware/src/storage.c"
#include "../firmware/src/upreset.c"
#include "../firmware/src/project.c"

static uint8_t rep[1024];                         /* the editor's reply */
static uint32_t rep_n;
static void ed_b(uint32_t v) { if (rep_n < sizeof rep) rep[rep_n++] = (uint8_t)(v & 127u); }
static void ed_v(int32_t v)
{
    uint32_t u = (uint32_t)(clamp(v, -8192, 8191) + 8192);
    ed_b(u);
    ed_b(u >> 7);
}
static void ed_str(const char *s, uint32_t max)
{
    uint32_t i;
    for (i = 0; s && s[i] && i < max; i++)
        ed_b((uint8_t)s[i]);
    ed_b(0);
}
static int ed_flash_stop(void) { return transport_busy(); }
static int32_t ed_rv(const uint8_t *p) { return (int32_t)(p[0] | p[1] << 7) - 8192; }
#include "../firmware/src/editor_yei.c"

static int bad;
static int check(const char *what, int ok)
{
    printf("yei store: %-100s %s\n", what, ok ? "ok" : "FAIL");
    bad += !ok;
    return ok;
}
static uint32_t request(uint32_t cmd, const uint8_t *a, uint32_t n)
{
    rep_n = 0;
    if (!ed_yei_handle(cmd, a, n))
        return 0;
    return rep_n ? rep_n : 1u;
}

static void reboot(void)                          /* power on again: only what the flash holds */
{
    dead = 0;
    cut_bytes = cut_erase = -1;
    ys.ready = 0;
    yei_store_init();
}
static void wipe(void)
{
    memset(nor, 0xFF, sizeof nor);
    reboot();
}

/* ---- the model: what the store must hold ---- */
typedef struct {
    uint8_t has[YEI_PRESET_MAX];
    up_rec_t r[YEI_PRESET_MAX];
    uint8_t pk[YS_PN], pv[YS_PN][UPF_PK];         /* J-DX7's: a voice with it */
    uint16_t ord[YEI_PRESET_MAX], nord;
} model_t;
static model_t M, M2;                             /* the state now; the state after an operation */

static void rand_rec(up_rec_t *r, uint32_t tag)
{
    uint32_t i, n = 1u + rnd() % 12u;
    memset(r, 0, sizeof *r);
    r->used = UP_USED;
    r->ver = UP_VER;
    r->engine = ENGI_JUNO;
    r->np = P_COUNT;
    for (i = 0; i < n; i++)
        r->name[i] = (char)('A' + (tag + i * 7u + rnd()) % 26u);
    for (i = 0; i < P_COUNT; i++)
        up_set_value(r, i, (int16_t)(rnd() % 128u));
    for (i = 0; i < 16u; i++)
        r->note[i] = (uint8_t)(rnd() & 1u ? 36u + i : 0u), r->flags[i] = r->note[i] ? 1u : 0u;
}
static int same_as(const model_t *m)              /* the store (RAM index and flash) = m */
{
    uint32_t p, n = 0, nv = 0;
    up_rec_t r;
    for (p = 0; p < YEI_PRESET_MAX; p++) {
        uint32_t q = p - YS_PBASE;
        uint8_t pk[UPF_PK];
        int v = q < YS_PN && m->has[p] && m->pk[q];
        if (yei_store_edited((uint16_t)p) != m->has[p] || ys_get_pk(p, pk) != v || (v && memcmp(pk, m->pv[q], UPF_PK)))
            return 0;
        nv += (uint32_t)v;
        if (m->has[p]) {
            n++;
            if (!ys_get_rec(p, &r) || memcmp(&r, &m->r[p], sizeof r))
                return 0;
        }
    }
    if (nv != ys.npch)
        return 0;
    if (n != yei_store_count() || yei_order_custom() != (m->nord != 0))
        return 0;
    for (p = 0; p < m->nord; p++)
        if (yei_order_at((uint16_t)p) != m->ord[p])
            return 0;
    return 1;
}
static int order_whole(void)                      /* the order: every preset once, at / pos agree */
{
    static uint8_t seen[YEI_PRESET_MAX];
    uint32_t i;
    memset(seen, 0, sizeof seen);
    for (i = 0; i < yei_order_count(); i++) {
        uint16_t p = yei_order_at((uint16_t)i);
        if (p >= YEI_NPRESETS || seen[p]++ || yei_order_pos(p) != i)
            return 0;
    }
    return 1;
}

/* one random operation, applied to the store and (when it succeeds) to M; kinds: 0 save, 1 reset, 2 reset all,
 * 3 order, 4 save of an edited one */
static int op_kind, op_p, op_rc;
static up_rec_t op_r;
static uint16_t op_ord[YEI_PRESET_MAX], op_nord;
static uint32_t op_resets;                        /* 1: many resets and reset alls */
static uint32_t op_voices;                        /* 1: half the presets J-DX7's, two saves in three of those with a voice */
static uint8_t op_v, op_pk[UPF_PK];
static void op_pick(uint32_t full_bias)
{
    uint32_t x = rnd() % 1000u, i;
    op_kind = op_resets ? (x < 450u ? 0 : x < 550u ? 4 : x < 940u ? 1 : x < 970u ? 2 : 3)
                        : (x < 600u ? 0 : x < 800u ? 4 : x < 960u ? 1 : x < 965u ? 2 : 3);
    op_p = (int)(rnd() % (full_bias ? 140u : YEI_PRESET_MAX));
    if (op_voices && (op_p & 1))
        op_p = (int)(YS_PBASE + ((uint32_t)op_p >> 1) % YS_PN);
    if (op_kind == 4 || op_kind == 1) {          /* an edited one, if any */
        for (i = 0; i < YEI_PRESET_MAX; i++)
            if (M.has[(op_p + i) % YEI_PRESET_MAX]) {
                op_p = (int)((op_p + i) % YEI_PRESET_MAX);
                break;
            }
        if (op_kind == 4)
            op_kind = 0;
    }
    rand_rec(&op_r, (uint32_t)op_p);
    op_v = op_voices && (uint32_t)op_p - YS_PBASE < YS_PN && rnd() % 3u;
    for (i = 0; op_v && i < UPF_PK; i++)
        op_pk[i] = (uint8_t)rnd();
    if (op_kind == 3) {
        op_nord = (uint16_t)(rnd() % 5u == 0u ? 0u : 1u + rnd() % YEI_NPRESETS);
        for (i = 0; i < YEI_NPRESETS; i++)
            op_ord[i] = (uint16_t)i;
        for (i = YEI_NPRESETS - 1u; i; i--) {
            uint32_t j = rnd() % (i + 1u);
            uint16_t t = op_ord[i]; op_ord[i] = op_ord[j]; op_ord[j] = t;
        }
    }
}
static void op_model(model_t *m)                  /* the state after a successful op */
{
    uint32_t i;
    if (op_kind == 0 && op_rc == 0) {
        m->has[op_p] = 1;
        m->r[op_p] = op_r;
        if ((uint32_t)op_p - YS_PBASE < YS_PN) {
            m->pk[(uint32_t)op_p - YS_PBASE] = op_v;
            memcpy(m->pv[(uint32_t)op_p - YS_PBASE], op_pk, UPF_PK);
        }
    } else if (op_kind == 1) {
        m->has[op_p] = 0;
    } else if (op_kind == 2) {
        memset(m->has, 0, sizeof m->has);
    } else if (op_kind == 3) {
        m->nord = op_nord;
        for (i = 0; i < op_nord; i++)
            m->ord[i] = op_ord[i];
    }
}
static int op_run(void)
{
    if (op_kind == 0)
        return op_rc = ys_put((uint32_t)op_p, &op_r, op_v ? op_pk : 0);
    if (op_kind == 1)
        return op_rc = yei_store_reset((uint16_t)op_p);
    if (op_kind == 2)
        return op_rc = yei_store_reset_all();
    return op_rc = yei_order_set(op_ord, op_nord);
}
static uint32_t model_count(const model_t *m)
{
    uint32_t p, n = 0;
    for (p = 0; p < YEI_PRESET_MAX; p++)
        n += m->has[p] + (p - YS_PBASE < YS_PN && m->has[p] && m->pk[p - YS_PBASE]);
    return n;
}
static int op_full(const model_t *m)              /* the save picked does not fit (128 versions and voices) */
{
    uint32_t q = (uint32_t)op_p - YS_PBASE;
    return op_kind == 0 && model_count(m) - m->has[op_p] - (q < YS_PN && m->has[op_p] && m->pk[q]) + 1u + op_v > YEI_STORE_MAX;
}

static uint8_t snap[AREA_HI - AREA_LO], snap2[AREA_HI - AREA_LO];

int main(void)
{
    uint32_t i, p;
    int rc;
    track_t *t;
    char nm[16];
    preset_t pr;

    printf("yei store: area %#x..%#x (%u sectors x %u entries of %u B), RAM: index %u B + order bitmaps %u B + state %u B\n",
           YS_BASE, YS_BASE + YS_NSEC * YS_SEC - 1u, (unsigned)YS_NSEC, (unsigned)YS_NSL, (unsigned)YS_ESZ,
           (unsigned)sizeof ys_idx, (unsigned)(sizeof ys_obm + sizeof ys_pbm), (unsigned)sizeof ys);
    song.sel = 0;
    t = TSEL;
    set_engine_of(t, ENGI_JUNO);
    {   /* before yei_store_init (or with no flash found): the zeroed index is not read */
        up_rec_t r;
        rand_rec(&r, 1);
        memset(nor, 0xFF, sizeof nor);
        check("before init: every preset factory, the natural order, saves refused (YEI_EFLASH), nothing written",
              !yei_store_edited(0) && yei_order_at(3) == 3 && yei_store_count() == 0 && yei_store_load(0, &pr, nm) == 0 &&
              yei_store_apply(0) == 1 && yei_store_save(0) == YEI_EFLASH && ys_put_rec(0, &r) == YEI_EFLASH &&
              yei_store_reset(0) == 0 && yei_order_set(0, 0) == YEI_EFLASH && progs == 0 && erases_n == 0);
        flash_ok = 0;
        yei_store_init();
        check("init with no flash found (flash_ok 0): still factory, not ready; a later init scans", !ys.ready &&
              !yei_store_edited(0) && (flash_ok = 1, yei_store_init(), ys.ready && ys.ok));
    }
    wipe();
    check("an empty (erased) area: no user's versions, the natural order 0..N-1", yei_store_count() == 0 &&
          !yei_store_edited(0) && yei_order_count() == YEI_NPRESETS && yei_order_at(0) == 0 &&
          yei_order_at(YEI_NPRESETS - 1u) == YEI_NPRESETS - 1u && !yei_order_custom() && order_whole());
    check("... and nothing written by the boot", progs == 0 && erases_n == 0);

    /* ---- the selected track's sound: save, apply, load ---- */
    {
        int16_t want[P_COUNT];
        apply_preset_to(t, 5);
        t->p[P_E4] = 17; t->p[P_E5] = 99; t->p[P_ATK] = 33; t->p[P_LRATE] = 77; t->p[P_DIST] = 12;
        for (i = 0; i < P_COUNT; i++)
            want[i] = motion_base_value(t, i);
        rc = yei_store_save(5);
        check("save: preset 5 (the track's sound) -> edited, one in the store", rc == 0 && yei_store_edited(5) &&
              yei_store_count() == 1 && !yei_store_edited(4));
        reboot();
        apply_preset_to(t, 9);                       /* another sound on the track */
        t->preset = 9;
        rc = yei_store_apply(5);
        {
            int same = 1;
            for (i = 0; i < P_COUNT; i++)
                if (!param_kept(i) && t->p[i] != want[i])
                    same = 0;
            check("after a reboot, apply(5): every parameter as saved (the track's own kept), engine JUNO, t->preset and "
                  "t->user left to the panel", rc == 0 && same && t->eng_req == ENGI_JUNO && t->preset == 9 && t->user == 0);
        }
        memset(nm, 'x', sizeof nm);
        rc = yei_store_load(5, &pr, nm);
        check("load(5): 1, name \"PRESET 005\", preset_t from the record (E5, ENV, fx + 1)", rc == 1 &&
              !strcmp(nm, "PRESET 005") && pr.name == nm && pr.e[4] == 17 && pr.e[5] == 99 && pr.env[0] == 33 &&
              pr.fx[0] == 13);
        check("load / apply of a preset with no user's version: 0 / 1, nothing touched", yei_store_load(6, &pr, nm) == 0 &&
              yei_store_apply(6) == 1 && t->p[P_E4] == 17);
        rc = yei_store_save_named(7, "MY PAD");
        check("save_named(7, \"MY PAD\"), then save(7) keeps the name", rc == 0 && yei_store_load(7, 0, nm) &&
              !strcmp(nm, "MY PAD") && yei_store_save(7) == 0 && yei_store_load(7, 0, nm) && !strcmp(nm, "MY PAD"));
        check("save_named: a name of 13 or one with a control character refused (nothing written)",
              yei_store_save_named(8, "THIRTEEN CHRS") == YEI_EARG && yei_store_save_named(8, "A\tB") == YEI_EARG &&
              !yei_store_edited(8));
        check("preset numbers past the last (YEI_PRESET_MAX - 1) refused", yei_store_save(YEI_PRESET_MAX) == YEI_EARG &&
              yei_store_reset(YEI_PRESET_MAX + 68u) == YEI_EARG && !yei_store_edited(YEI_PRESET_MAX) &&
              yei_store_load(9999, &pr, nm) == 0);
        song.playing = 1;
        {
            uint64_t p0 = progs;
            check("the transport running: save / reset / reset all / order refused (YEI_EBUSY), nothing written",
                  yei_store_save(9) == YEI_EBUSY && yei_store_reset(5) == YEI_EBUSY && yei_store_reset_all() == YEI_EBUSY &&
                  yei_order_set(0, 0) == YEI_EBUSY && progs == p0 && yei_store_edited(5) && !yei_store_edited(9));
        }
        song.playing = 0;
        rc = yei_store_reset(5);
        reboot();
        check("reset(5): back to factory, after a reboot too; 7 kept", rc == 0 && !yei_store_edited(5) &&
              yei_store_edited(7) && yei_store_count() == 1);
        check("reset of a preset with no user's version: 0, nothing written", ({ uint64_t p0 = progs; yei_store_reset(5) == 0 && progs == p0; }));
    }

    /* ---- the order ---- */
    {
        static uint16_t l[YEI_PRESET_MAX];
        for (i = 0; i < YEI_NPRESETS; i++)
            l[i] = (uint16_t)(YEI_NPRESETS - 1u - i);
        rc = yei_order_set(l, YEI_NPRESETS);
        reboot();
        check("order: every preset reversed (3 chunks), after a reboot: at / pos / count", rc == 0 && yei_order_custom() &&
              yei_order_at(0) == YEI_NPRESETS - 1u && yei_order_at(YEI_NPRESETS - 1u) == 0 &&
              yei_order_pos(0) == YEI_NPRESETS - 1u && order_whole());
        l[0] = 10; l[1] = 3; l[2] = 200;
        rc = yei_order_set(l, 3);
        check("order of 3 (10 3 200): those first, the rest after them in natural order", rc == 0 &&
              yei_order_at(0) == 10 && yei_order_at(1) == 3 && yei_order_at(2) == 200 && yei_order_at(3) == 0 &&
              yei_order_at(4) == 1 && yei_order_at(5) == 2 && yei_order_at(6) == 4 && yei_order_pos(4) == 6 &&
              yei_order_pos(200) == 2 && order_whole());
        l[2] = 3;
        check("order with a duplicate or a preset >= YEI_NPRESETS refused, the order in use kept",
              yei_order_set(l, 3) == YEI_EARG && (l[2] = YEI_NPRESETS, yei_order_set(l, 3) == YEI_EARG) &&
              yei_order_at(2) == 200 && yei_order_set(l, YEI_NPRESETS + 1u) == YEI_EARG);
        rc = yei_store_reset_all();
        reboot();
        check("reset all: every preset factory, the order kept", rc == 0 && yei_store_count() == 0 &&
              !yei_store_edited(7) && yei_order_at(0) == 10 && yei_order_custom());
        rc = yei_order_set(0, 0);
        reboot();
        check("order_set(0, 0): the natural order again (after a reboot)", rc == 0 && !yei_order_custom() &&
              yei_order_at(10) == 10 && order_whole());
    }

    /* ---- 2nd audit Y-M2: uploads of the order cut short never lose the order in use after a reboot ---- */
    {
        static uint16_t l[YEI_PRESET_MAX], d[YS_OPC];
        uint32_t round, ok = 1, ok2 = 1;
        up_rec_t r;
        wipe();
        for (i = 0; i < 200u; i++)
            l[i] = (uint16_t)(199u - i);
        rc = yei_order_set(l, 200);                  /* 3 chunks */
        for (i = 0; i < YS_OPC; i++)
            d[i] = 5;                                /* (duplicates: a chunk refused) */
        for (round = 0; round < 12u; round++) {      /* the auditor's case: 8 and more, chunk 1 refused */
            ok &= ys_ord_begin(200) == 0 && ys_ord_chunk(0, l, YS_OPC) == 0 && ys_ord_chunk(1, d, YS_OPC) == YEI_EARG;
            ok &= yei_order_custom() && yei_order_at(0) == 199;
        }
        reboot();
        check("Y-M2: 12 uploads abandoned at chunk 1 (refused) after a whole one: after a reboot the whole one in use",
              rc == 0 && ok && yei_order_custom() && yei_order_at(0) == 199 && yei_order_at(199) == 0 && order_whole());
        for (round = 0; round < 12u; round++)        /* the last chunk never sent (the editor closed, USB unplugged) */
            ok &= ys_ord_begin(200) == 0 && ys_ord_chunk(0, l, YS_OPC) == 0 && ys_ord_chunk(1, l + YS_OPC, YS_OPC) == 0;
        reboot();
        check("Y-M2: 12 more without their last chunk: after a reboot the same order", ok && yei_order_custom() &&
              yei_order_at(0) == 199 && yei_order_at(199) == 0 && order_whole());
        for (round = 0; round < 40u; round++) {      /* a power cut in chunk 0, 1 or 2 of a new upload */
            uint32_t c, lim = round % 3u;
            ok2 &= ys_ord_begin(200) == 0;
            for (c = 0; c < lim; c++)
                ok2 &= ys_ord_chunk(c, l + c * YS_OPC, YS_OPC) == 0;
            cut_bytes = (long)(rnd() % 208u);
            (void)ys_ord_chunk(lim, l + lim * YS_OPC, lim == 2u ? 8u : YS_OPC);
            reboot();
            ok2 &= yei_order_custom() && yei_order_at(0) == 199 && order_whole();
            if (round % 4u == 3u) {                  /* saves in between: compactions move the chunks in use */
                for (c = 0; c < 30u; c++) {
                    rand_rec(&r, round * 100u + c);
                    (void)ys_put_rec(rnd() % 140u, &r);
                }
                reboot();
                ok2 &= yei_order_custom() && yei_order_at(0) == 199 && order_whole();
            }
        }
        check("Y-M2: 40 power cuts mid-upload (chunk 0 / 1 / 2), with saves and compactions in between: the whole "
              "order in use after every reboot", ok2);
        l[0] = 7; l[1] = 199;
        for (i = 2; i < 200u; i++)
            l[i] = (uint16_t)(i - 2u < 7u ? i - 2u : i - 1u);   /* (0..198 but 7) */
        rc = yei_order_set(l, 200);
        reboot();
        check("Y-M2: then a whole upload: the new order in use after a reboot", rc == 0 && yei_order_at(0) == 7 &&
              yei_order_at(1) == 199 && yei_order_at(2) == 0 && order_whole());
        wipe();
    }

    /* ---- full ---- */
    {
        up_rec_t r;
        uint64_t e0 = erases_n;
        wipe();
        memset(&M, 0, sizeof M);
        for (p = 0, rc = 0; p < YEI_STORE_MAX && !rc; p++) {
            rand_rec(&r, p);
            rc = ys_put_rec(p * 3u, &r);
            M.has[p * 3u] = 1;
            M.r[p * 3u] = r;
        }
        rand_rec(&r, 999);
        check("128 user's versions stored; the 129th refused (YEI_EFULL), nothing lost", rc == 0 &&
              yei_store_count() == YEI_STORE_MAX && ys_put_rec(1, &r) == YEI_EFULL && !yei_store_edited(1) && same_as(&M));
        for (i = 0, rc = 0; i < 400u && !rc; i++) {   /* full: every one saved again, many times */
            p = (rnd() % YEI_STORE_MAX) * 3u;
            rand_rec(&r, p);
            rc = ys_put_rec(p, &r);
            M.r[p] = r;
        }
        reboot();
        check("full store: 400 more saves of stored ones (compaction), after a reboot all 128 as saved", rc == 0 &&
              same_as(&M));
        check("... reset one, then a new one fits", yei_store_reset(0) == 0 && (M.has[0] = 0, ys_put_rec(1, &r) == 0) &&
              (M.has[1] = 1, M.r[1] = r, same_as(&M)));
        printf("yei store: (filling 128 and 400 saves: %llu erases)\n", (unsigned long long)(erases_n - e0));
    }

    /* ---- churn against the model, reboots, cost (twice: the second with J-DX7's voices) ---- */
    for (op_voices = 0; op_voices < 2u; op_voices++) {
        uint32_t max_er = 0, max_by = 0, nop = 0, copies = 0, ok = 1, ord_ok = 1;
        uint32_t wmin = ~0u, wmax = 0, fulls = 0;
        uint64_t era0 = erases_n;
        wipe();
        memset(erases_at, 0, sizeof erases_at);
        memset(&M, 0, sizeof M);
        for (i = 0; i < 20000u && ok; i++) {
            uint64_t e0 = erases_n, p0 = progs;
            uint32_t seq0[YS_NSEC], k;
            memcpy(seq0, ys.sseq, sizeof seq0);
            op_pick(i > 10000u);
            op_run();
            if ((op_rc == YEI_EFULL) != op_full(&M))
                ok = 0;
            else if (op_rc == YEI_EFULL)
                fulls++;                             /* (full: right) */
            else if (op_rc < 0)
                ok = 0;
            else
                op_model(&M);
            for (k = 0; k < YS_NSEC; k++) {
                if (seq0[k] && !ys.sseq[k])
                    copies++;
            }
            if ((uint32_t)(erases_n - e0) > max_er)
                max_er = (uint32_t)(erases_n - e0);
            if ((uint32_t)(progs - p0) > max_by)
                max_by = (uint32_t)(progs - p0);
            if (i % 97u == 0u) {
                reboot();
                ok &= same_as(&M);
                ord_ok &= order_whole();
            }
            nop++;
        }
        reboot();
        ok &= same_as(&M);
        for (i = 0; i < YS_NSEC; i++) {
            wmin = erases_at[i] < wmin ? erases_at[i] : wmin;
            wmax = erases_at[i] > wmax ? erases_at[i] : wmax;
        }
        check(op_voices ? "the same with J-DX7's voices (half the presets J-DX7's): always the model, full at 128 versions "
                          "and voices together"
                        : "20000 random saves / resets / reset alls / orders (half of them on a full store), a reboot every "
                          "97: always the model", ok && nop == 20000u && fulls);
        check("... the order always every preset once (at / pos agree)", ord_ok && order_whole());
        check("... compaction: sectors copied and retired", copies > 0);
        check("... at most 2 erases in one operation (a user preset save: 1 every time)", max_er <= 2u);
        printf("yei store: churn: %u ops, %llu erases (%.3f an op), %u sectors retired; at most %u erases and "
               "%u bytes programmed in one op\n", nop, (unsigned long long)(erases_n - era0),
               (double)(erases_n - era0) / nop, copies,
               max_er, max_by);
        printf("yei store: churn wear: %u .. %u erases a sector\n", wmin, wmax);
        check("... wear spread over the ten sectors (the most worn at most twice the least + 4)", wmax <= 2u * wmin + 4u);
    }
    op_voices = 0;

    /* ---- cold presets and one hot one: the sectors with dead entries compacted, not the oldest (all live) ---- */
    {
        up_rec_t r;
        uint32_t max_er = 0, ok = 1;
        uint64_t e0 = erases_n, ee;
        wipe();
        memset(&M, 0, sizeof M);
        for (p = 0; p < YEI_STORE_MAX - 1u; p++) {
            rand_rec(&r, p);
            ok &= ys_put_rec(p, &r) == 0;
            M.has[p] = 1;
            M.r[p] = r;
        }
        for (i = 0; i < 3000u; i++) {            /* the same preset saved again and again */
            ee = erases_n;
            rand_rec(&r, i);
            ok &= ys_put_rec(400, &r) == 0;
            M.has[400] = 1;
            M.r[400] = r;
            if ((uint32_t)(erases_n - ee) > max_er)
                max_er = (uint32_t)(erases_n - ee);
            if (i % 500u == 0u) {
                reboot();
                ok &= same_as(&M);
            }
        }
        reboot();
        check("127 cold presets and one saved 3000 times: always the model, at most 1 erase a save, about one in 10 saves",
              ok && same_as(&M) && max_er <= 1u && erases_n - e0 <= 3000u / 8u + 20u);
        printf("yei store: hot preset: 3000 saves, %llu erases, at most %u in a save\n", (unsigned long long)(erases_n - e0),
               max_er);
    }

    /* ---- a power cut after every programmed byte / in every erase ---- */
    for (uint32_t run = 0; run < 3u; run++) {
        uint32_t ops = 0, cuts = 0, okc = 1, okafter = 1, exhaustive = 0, n_er = 0, heavy_ops = 0, longruns = 0,
                 longrun_bad = 0;
        op_resets = run == 1u;
        op_voices = run == 2u;
        wipe();
        memset(&M, 0, sizeof M);
        for (i = 0; i < 1400u; i++) {            /* a store near full first, its sectors in all states */
            op_pick(1);
            op_run();
            if (op_rc == 0)
                op_model(&M);
        }
        reboot();
        check(op_voices ? "power cut set-up (with J-DX7's voices): the store as the model"
                        : op_resets ? "power cut set-up (many resets / reset alls): the store as the model"
                        : "power cut set-up (saves mostly): the store as the model", same_as(&M));
        for (i = 0; i < (op_voices ? 150u : 400u); i++) {
            uint64_t p0, e0;
            uint32_t nb, ne, step, k;
            int heavy;
            memcpy(snap, nor + AREA_LO, sizeof snap);
            op_pick(1);
            if (i % 13u == 5u)
                op_kind = 3;                         /* (orders: several chunks) */
            M2 = M;
            p0 = progs;
            e0 = erases_n;
            op_run();                                /* the dry run: how many bytes, how many erases */
            nb = (uint32_t)(progs - p0);
            ne = (uint32_t)(erases_n - e0);
            if (op_rc == YEI_EFULL)
                continue;
            if (op_rc < 0)
                okc = 0, printf("op %u kind %d: rc %d\n", i, op_kind, op_rc);
            op_model(&M2);
            memcpy(snap2, nor + AREA_LO, sizeof snap2);
            heavy = nb > 420u || ne;
            heavy_ops += heavy;
            exhaustive += heavy && exhaustive < 16u;
            step = heavy && exhaustive < 16u ? 1u : nb > 64u ? nb / 48u : 1u;
            for (k = 0; k < nb + ne; k += k < nb ? step : 1u) {
                memcpy(nor + AREA_LO, snap, sizeof snap);
                reboot();
                if (k < nb)
                    cut_bytes = (long)k;
                else
                    cut_erase = (long)(k - nb);
                op_run();
                reboot();                            /* the power comes back */
                if (!same_as(&M) && !same_as(&M2))
                    okc = 0, printf("cut %u/%u+%u of op %u kind %d: neither state\n", k, nb, ne, i, op_kind);
                {
                    int was_new = same_as(&M2);
                    op_run();                        /* do it again: the new state, and it keeps working */
                    if ((op_rc < 0 && !(op_rc == YEI_EFULL)) || !same_as(&M2))
                        okafter = 0, printf("cut %u of op %u kind %d: no recovery (rc %d, was new %d)\n", k, i, op_kind,
                                            op_rc, was_new);
                }
                cuts++;
                n_er += k >= nb;
                if (rnd() % 97u == 0u || (heavy && rnd() % 7u == 0u)) {   /* on from here for a while */
                    static model_t Mk;
                    uint32_t j, okj = 1;
                    static uint16_t ko[YEI_PRESET_MAX];
                    int kk = op_kind, kp = op_p;
                    uint16_t kn = op_nord;
                    up_rec_t kr = op_r;
                    uint8_t kv = op_v, kpk[UPF_PK];
                    memcpy(kpk, op_pk, UPF_PK);
                    memcpy(ko, op_ord, sizeof ko);
                    Mk = M2;
                    { model_t keep = M; M = Mk;
                      for (j = 0; j < 150u && okj; j++) {
                          op_pick(1);
                          op_run();
                          if (op_rc == YEI_EFULL && op_full(&M))
                              continue;
                          if (op_rc < 0)
                              okj = 0;
                          else
                              op_model(&M);
                          if (j % 50u == 49u) {
                              reboot();
                              okj &= same_as(&M);
                          }
                      }
                      reboot();
                      okj &= same_as(&M);
                      M = keep; }
                    op_kind = kk; op_p = kp; op_nord = kn; op_r = kr; op_v = kv;
                    memcpy(op_pk, kpk, UPF_PK);
                    memcpy(op_ord, ko, sizeof ko);
                    if (!okj)
                        longrun_bad++, printf("cut %u of op %u: the store fails later (rc %d)\n", k, i, op_rc);
                    longruns++;
                }
            }
            memcpy(nor + AREA_LO, snap2, sizeof snap2);   /* on from the state after it */
            reboot();
            M = M2;
            okafter &= same_as(&M);
            ops++;
        }
        check("power cut in every write of 400 operations (150 with voices; 16 with a sector erase or a compaction: after every byte; the "
              "others after every byte up to 64, else at 48 points; in every erase): the state before or after", okc);
        check("... and the operation done again gives the state after it; the store goes on as the model", okafter);
        check("... from some of the cut states (every 7th of those with an erase or a compaction): 150 more operations, "
              "the model", longrun_bad == 0 && longruns > 20u);
        printf("yei store: power cuts: %u operations (%u with an erase or a compaction), %u cuts (%u of them in an erase), "
               "%u runs on\n", ops, heavy_ops, cuts, n_er, longruns);
    }
    op_resets = op_voices = 0;

    /* ---- J-DX7: a version of a preset with a voice of its own ---- */
    {
        const uint16_t Q = YS_PBASE + 3u;
        uint8_t v[FP_SIZE + 1u], w[UPF_PK], z[UPF_PK];
        up_rec_t r;
        uint32_t k, s, seen;
        int ok;
        wipe();
        t->preset = 3;
        set_engine_of(t, ENGI_FM6);
        apply_preset_to(t, 3);
        rc = yei_store_save(Q);
        check("J-DX7: a factory preset saved: one entry, no voice", rc == 0 && yei_store_count() == 1 && ys.npch == 0 &&
              !ys_get_pk(Q, w));
        memcpy(v, fm6_patch[0], FP_SIZE);
        v[5 * FP_OP + FP_FC] = 7;
        v[FP_ALG] = 20;
        fm6_set_patch(0, v);                         /* as editor_fm6.c's PUT to a track */
        fm6_adopt(0);
        t->p[P_E0] = 21;
        memcpy(v, fm6_patch[0], FP_SIZE);
        rc = yei_store_save(Q);
        reboot();
        apply_preset_to(t, 9);
        fm6_poll();
        ok = memcmp(v, fm6_patch[0], FP_SIZE) != 0 && ys.npch == 1;
        apply_preset_to(t, 3);                       /* (jr106.c jr_apply) */
        ok &= yei_store_apply(Q) == 0;
        fm6_poll();
        check("J-DX7: a voice sent over it, saved, a power-on, another preset, back: that voice, SLOT OWN, its algorithm",
              rc == 0 && ok && !memcmp(v, fm6_patch[0], FP_SIZE) && t->p[P_E7] == FM6_OWN && t->p[P_E0] == 21);
        ys_get_rec(Q, &r);
        ys_get_pk(Q, w);
        memcpy(r.name, "RENAMED\0\0\0\0", 12);
        ok = ys_put_rec(Q, &r) == 0;                 /* (87 YEI_PUT) */
        reboot();
        check("J-DX7: the editor renames it (YEI_PUT, only the name changed): the voice stays", ok && ys_get_pk(Q, z) &&
              !memcmp(w, z, UPF_PK) && ys.npch == 1);
        up_set_value(&r, P_ATK, 77);
        ok = ys_put_rec(Q, &r) == 0;
        reboot();
        check("J-DX7: .. another sound from the editor: no voice with it (its frame has none)", ok && !ys_get_pk(Q, z) &&
              ys.npch == 0 && yei_store_count() == 1);
        ok = ys_put(Q, &r, w) == 0 && ys_put(Q + 1u, &r, w) == 0 && yei_store_reset(Q) == 0;
        reboot();
        ok &= ys.npch == 1 && !ys_get_pk(Q, z) && ys_get_pk(Q + 1u, z);
        ok &= yei_store_reset_all() == 0;
        reboot();
        check("J-DX7: BACK TO FACTORY and RESTORE ALL drop the voices with their versions", ok && ys.npch == 0 &&
              yei_store_count() == 0 && !ys_get_pk(Q + 1u, z));
        ys_put(Q, &r, w);                            /* an older firmware's save over it: gen 0 */
        {
            ys_ent_t e;
            memset(&e, 0, sizeof e);
            e.key = YS_KEY(YK_REC, Q);
            memcpy(e.d, &r, sizeof e.d);
            ok = ys_append(&e) >= 0;
        }
        reboot();
        check("J-DX7: a version saved by an older firmware over one with a voice: none with it, the rest loads", ok &&
              yei_store_edited(Q) && !ys_get_pk(Q, z) && ys.npch == 0 && yei_store_apply(Q) == 0);
        wipe();
        for (k = 0, ok = 1; k < 3u; k++) {           /* saved over a sound: they wait in RAM (yq), then the flash */
            w[1] = (uint8_t)k;
            ok &= yq_add(Q + k, &r, k == 1u ? 0 : w) == YEI_LATER;
        }
        w[1] = 9;
        ok &= yq_add(Q, &r, w) == YEI_LATER && ys_get_pk(Q, z) && z[1] == 9 && !ys_get_pk(Q + 1u, z) &&
              ys_get_pk(Q + 2u, z) && z[1] == 2 && ys_others(Q) == 3u && ys.npch == 0 && yq_flush() == 0;
        reboot();
        check("J-DX7: versions that wait for silence: their voices read back at once, and from the flash after it", ok &&
              ys_get_pk(Q, z) && z[1] == 9 && !ys_get_pk(Q + 1u, z) && ys_get_pk(Q + 2u, z) && z[1] == 2 && ys.npch == 2);
        wipe();
        for (k = 0, ok = 1; k < 60u; k++)            /* 60 with voices: 120, 8 more: 128 */
            ok &= ys_put(YS_PBASE + k, &r, w) == 0;
        for (k = 0; k < 8u; k++)
            ok &= ys_put(k, &r, 0) == 0;
        ok &= ys_put(9, &r, 0) == YEI_EFULL && ys_put(YS_PBASE + 61u, &r, w) == YEI_EFULL && ys_put(YS_PBASE, &r, w) == 0 &&
              ys_put(YS_PBASE, &r, 0) == 0 && ys_put(9, &r, 0) == 0 && ys_put(YS_PBASE, &r, w) == YEI_EFULL &&
              ys_get_rec(YS_PBASE, &r) && !ys_get_pk(YS_PBASE, z);
        reboot();
        check("J-DX7: full at 128 versions and voices together; what does not fit leaves the version before", ok &&
              yei_store_count() == 69 && ys.npch == 59);
        for (k = 0, ok = 1; k < 2000u && ok; k++) {  /* the same voice again and again on the full store */
            w[0] = (uint8_t)k;
            ok = ys_put(YS_PBASE + 5u, &r, w) == 0;
        }
        reboot();
        for (s = seen = 0; s < YS_PN; s++)
            seen += (uint32_t)ys_get_pk(YS_PBASE + s, z);
        check("J-DX7: .. 2000 saves of one with its voice on the full store: every voice there after a power-on", ok &&
              ys_get_pk(YS_PBASE + 5u, z) && !memcmp(w, z, UPF_PK) && seen == 59 && yei_store_count() == 69);
        wipe();
        t->preset = 0;
        set_engine_of(t, ENGI_JUNO);
    }

    /* ---- version mismatch, CRC damage ---- */
    {
        up_rec_t r, g;
        uint32_t s, off;
        wipe();
        rand_rec(&r, 1);
        ys_put_rec(40, &r);
        nor[YS_BASE + (uint32_t)ys_head() * YS_SEC + 4u] = 2;   /* the sector's version: 2 */
        reboot();
        check("a sector of another layout version: not read (nothing edited), a save erases and reuses the area",
              yei_store_count() == 0 && ys_put_rec(41, &r) == 0 && (reboot(), yei_store_edited(41) && !yei_store_edited(40)));
        wipe();
        rand_rec(&r, 2);
        r.np = P_COUNT - 4u;                         /* a record of an older P_COUNT (4 fewer before P_E0) */
        for (i = 0; i < 8u; i++)
            up_set_value(&r, r.np - 8u + i, (int16_t)(40 + i));
        up_set_value(&r, P_ATK, 5);                  /* (a value before P_E0 at its own place: P_ATK < the 4 missing) */
        ys_put_rec(42, &r);
        reboot();
        apply_preset_to(t, 0);
        rc = yei_store_apply(42);
        check("a record of another P_COUNT: mapped by count (E1..E8 its last 8), the missing ones at their defaults",
              rc == 0 && t->p[P_E4] == 44 && t->p[P_E5] == 45 && t->p[P_E7] == 47 && t->p[P_ATK] == 5);
        {   /* a record of a layout this firmware does not know (version 9): written as a newer firmware would */
            ys_ent_t e;
            int sl;
            memset(&e, 0, sizeof e);
            e.key = YS_KEY(YK_REC, 43);
            r.ver = 9;
            memcpy(e.d, &r, sizeof e.d);
            r.ver = UP_VER;
            check("(ys_put_rec refuses a record up_valid does not take)", ys_put_rec(44, (up_rec_t *)e.d) == YEI_EARG);
            sl = ys_append(&e);
            check("(the entry appended as a newer firmware would)", sl >= 0);
            reboot();
        }
        check("YEI-G-08: a record of an unknown version: kept (counted, in the index) but not EDITED, factory plays",
              !yei_store_edited(43) && ys_in(43) && yei_store_count() == 2u && yei_store_load(43, &pr, nm) == 0 &&
              yei_store_apply(43) == 1);
        {
            uint8_t a3[3] = {0, 0, 32};
            request(ED_YEI_LIST, a3, 3);
            check("YEI-G-08: 85 YEI_LIST still lists it (engine 0, no name) for the editor to reset",
                  rep_n > 5u && rep[2] == 2u && ed_yei_u14(rep + 3) == 2u);
        }
        check("YEI-G-08: BACK TO FACTORY deletes it", yei_store_reset(43) == 0 && !ys_in(43) && yei_store_count() == 1u);
        reboot();
        check("YEI-G-08: .. and it stays deleted after a reboot", !ys_in(43) && yei_store_count() == 1u);
        wipe();
        rand_rec(&r, 3);
        ys_put_rec(50, &r);
        rand_rec(&g, 4);
        ys_put_rec(50, &g);
        s = ys_idx[50];
        nor[ys_addr(s) + 100] ^= 0x10;               /* one bit of the newer version */
        reboot();
        check("CRC damage in the newest version: that entry skipped, the version before it loads",
              ys_get_rec(50, &g) && !memcmp(&g, &r, sizeof r));
        nor[ys_addr(ys_idx[50]) + 20] ^= 0x01;
        reboot();
        check("... and with that one damaged too: factory", !yei_store_edited(50));
        ys_put_rec(51, &r);
        off = YS_BASE + (uint32_t)ys_head() * YS_SEC;
        nor[off + 1] ^= 0x01;                        /* the sector header's magic */
        reboot();
        check("a damaged sector header: the sector not read", !yei_store_edited(51));
        wipe();
        {
            static uint16_t l[YEI_NPRESETS];
            for (i = 0; i < YEI_NPRESETS; i++)
                l[i] = (uint16_t)((i * 7u) % YEI_NPRESETS);
            yei_order_set(l, YEI_NPRESETS);
            l[0] = 1; l[1] = 0;
            yei_order_set(l, 2);
            nor[ys_addr(ys.ord_slot[0]) + 30] ^= 0x04;
            reboot();
            check("CRC damage in the order's chunk: the order before it in use", yei_order_custom() &&
                  yei_order_at(1) == 7 && order_whole());
        }
    }

    /* ---- a reset all in a sector with many dead entries: kept while older sectors hold what it hides ---- */
    {
        up_rec_t r;
        static uint16_t l[YEI_NPRESETS];
        uint32_t ok = 1;
        wipe();
        for (i = 0; i < YEI_NPRESETS; i++)
            l[i] = (uint16_t)(YEI_NPRESETS - 1u - i);
        ok &= yei_order_set(l, YEI_NPRESETS) == 0;   /* 3 chunks (live across the reset all) */
        for (p = 0; p < 16u; p++) {                  /* .. and 16 records: the first sector */
            rand_rec(&r, p);
            ok &= ys_put_rec(p, &r) == 0;
        }
        ok &= yei_store_reset_all() == 0;            /* the second: the reset all and 18 saves of one preset */
        for (i = 0; i < 18u; i++) {
            rand_rec(&r, i);
            ok &= ys_put_rec(400, &r) == 0;
        }
        for (p = 100; p < 214u; p++) {              /* six sectors of presets that stay */
            rand_rec(&r, p);
            ok &= ys_put_rec(p, &r) == 0;
        }
        for (i = 0; i < 19u + 3u; i++) {             /* the ninth: one preset again and again; then a compaction */
            rand_rec(&r, i);
            ok &= ys_put_rec(401, &r) == 0;
        }
        reboot();
        for (p = 0; p < 16u; p++)
            ok &= !yei_store_edited((uint16_t)p);
        check("a reset all in a sector with more dead entries than the oldest: the oldest compacted first, nothing "
              "the reset all hides comes back", ok && yei_store_count() == 116u && yei_order_at(0) == YEI_NPRESETS - 1u);
    }

    /* ---- a flash that does not take writes ---- */
    {
        up_rec_t r;
        wipe();
        rand_rec(&r, 5);
        ys_put_rec(60, &r);
        wp = 1;
        rand_rec(&r, 6);
        rc = ys_put_rec(61, &r);
        check("write protected: save -> YEI_EFLASH (read back), the RAM index unchanged", rc == YEI_EFLASH &&
              !yei_store_edited(61) && yei_store_edited(60) && yei_store_count() == 1);
        check("... reset / order too", yei_store_reset(60) == YEI_EFLASH && yei_store_edited(60) &&
              yei_order_set(0, 0) == YEI_EFLASH);
        wp = 0;
        reboot();
        check("... and after it a reboot finds the store as it was; saves work again", yei_store_edited(60) &&
              !yei_store_edited(61) && ys_put_rec(61, &r) == 0 && (reboot(), yei_store_edited(61)));
    }

    /* ---- YEI-G-01: a program that fails without writing, then saves without a reboot ---- */
    {
        up_rec_t r;
        int ok = 1;
        uint32_t p;
        wipe();
        rand_rec(&r, 7);
        ys_put_rec(20, &r);                          /* (the sector open) */
        fail_progs = 1;
        rand_rec(&r, 8);
        rc = ys_put_rec(21, &r);
        check("YEI-G-01: a program that writes nothing: YEI_EFLASH, not edited", rc == YEI_EFLASH && !yei_store_edited(21));
        for (p = 21; p < 27u; p++) {
            rand_rec(&r, p);
            ok &= ys_put_rec(p, &r) == 0;
        }
        reboot();
        for (p = 20; p < 27u; p++)
            ok &= yei_store_edited((uint16_t)p);
        check("YEI-G-01: .. the saves after it (no reboot between) all there after a reboot", ok && yei_store_count() == 7u);
        ok = 1;
        for (p = 27; p < 60u; p++) {                 /* and the store goes on (into new sectors) */
            rand_rec(&r, p);
            ok &= ys_put_rec(p, &r) == 0;
        }
        reboot();
        check("YEI-G-01: .. and later saves too, every one there after a reboot", ok && yei_store_count() == 40u);
        /* a hole a firmware before the fix left (a blank slot before used ones): the entries after it are read */
        wipe();
        rand_rec(&r, 9);
        ys_put_rec(30, &r);
        ys_put_rec(31, &r);
        ys_put_rec(32, &r);
        memset(nor + ys_addr(ys_idx[31]), 0xFF, YS_ESZ);   /* (slot 1 blank again, as never written) */
        reboot();
        check("YEI-G-01: a blank slot inside a sector (an old hole): the entries after it read, the next save after them",
              yei_store_edited(30) && !yei_store_edited(31) && yei_store_edited(32) && ys_put_rec(33, &r) == 0 &&
              (reboot(), yei_store_edited(32) && yei_store_edited(33)));
        fail_progs = 0;
    }

    /* ---- YEI-G-11: a driver error after the entry was written: the result is what a power-on reads ---- */
    {
        up_rec_t r1, r2, g;
        wipe();
        rand_rec(&r1, 41);
        ys_put_rec(81, &r1);
        while (ys_addr(ys_head() * YS_NSL + ys.sfill[ys_head()]) / 256u ==
               (ys_addr(ys_head() * YS_NSL + ys.sfill[ys_head()]) + YS_ESZ - 1u) / 256u)
            ys_put_rec(82, &r1);                     /* (the next entry crosses a page: two programs) */
        rand_rec(&r2, 42);
        late_skip = 1, late_mode = 1;                /* the first page fine, the last one written, then -4 */
        rc = ys_put_rec(81, &r2);
        check("YEI-G-11: a timeout after a page was written, the rest written too: SAVED (rc 0), RAM = flash",
              rc == 0 && ys_get_rec(81, &g) && !memcmp(&g, &r2, sizeof g) &&
              (reboot(), ys_get_rec(81, &g) && !memcmp(&g, &r2, sizeof g)));
        while (ys_addr(ys_head() * YS_NSL + ys.sfill[ys_head()]) / 256u ==
               (ys_addr(ys_head() * YS_NSL + ys.sfill[ys_head()]) + YS_ESZ - 1u) / 256u)
            ys_put_rec(82, &r1);
        late_skip = 1, late_mode = 2;                /* the first page written, the second not, -4: a cut entry */
        rand_rec(&r1, 43);
        rc = ys_put_rec(81, &r1);
        check("YEI-G-11: an entry written in part: FAILED, the old version stays in RAM and after a power-on",
              rc == YEI_EFLASH && ys_get_rec(81, &g) && !memcmp(&g, &r2, sizeof g) &&
              (reboot(), ys_get_rec(81, &g) && !memcmp(&g, &r2, sizeof g)) && ys_put_rec(83, &r1) == 0 &&
              (reboot(), yei_store_edited(83) && ys_get_rec(81, &g) && !memcmp(&g, &r2, sizeof g)));
        late_skip = 0, late_mode = 1;                /* back to factory: the DEL's first page written, then -4 */
        rc = yei_store_reset(81);
        check("YEI-G-11: BACK TO FACTORY written but the driver errs: done (rc 0), factory now and after a power-on",
              rc == 0 && !yei_store_edited(81) && (reboot(), !yei_store_edited(81) && yei_store_edited(83)));
        late_mode = 0;
    }

    /* ---- YEI-G-05: the erases a save needs are done ahead, at idle time ---- */
    {
        up_rec_t r;
        uint32_t n, idle_er = 0, save_er = 0, k;
        uint64_t e0;
        int ok = 1;
        wipe();
        memset(&M, 0, sizeof M);
        for (n = 0; n < 600u; n++) {
            uint32_t p = rnd() % 120u;
            rand_rec(&r, n);
            e0 = erases_n;
            if (ys_put_rec(p, &r) == 0) {
                M.has[p] = 1;
                M.r[p] = r;
            } else {
                ok = 0;
            }
            save_er += (uint32_t)(erases_n - e0);
            e0 = erases_n;
            for (k = 0; k < 20u && yei_store_idle(); k++)
                ;
            idle_er += (uint32_t)(erases_n - e0);
        }
        check("YEI-G-05: 600 saves (store over 128 sectors' worth), idle between them: no save erases, idle does",
              ok && save_er == 0 && idle_er > 20u && same_as(&M) && (reboot(), same_as(&M)));
        printf("yei store: G-05: %u erases at idle, %u in saves (ok %d same %d)\n", idle_er, save_er, ok, same_as(&M));
        /* a power cut in an idle erase: the store as it was, and it goes on */
        for (n = 0; n < 40u; n++) {
            uint32_t p = rnd() % 120u;
            rand_rec(&r, 1000u + n);
            if (ys_put_rec(p, &r) == 0)
                M.has[p] = 1, M.r[p] = r;
            cut_erase = 0;
            if (yei_store_idle()) {
                reboot();
                ok &= same_as(&M);
            }
            cut_erase = -1;
            dead = 0;
        }
        check("YEI-G-05: a power cut in each idle erase: the store as before it, saves go on", ok && same_as(&M) &&
              (reboot(), same_as(&M)));
        check("YEI-G-05: nothing to do once every free sector is erased (no erase, no scan)",
              ({ while (yei_store_idle()) ; e0 = erases_n; !yei_store_idle() && erases_n == e0; }));
    }

    /* ---- the editor's commands ---- */
    {
        uint8_t a[700];
        uint32_t n, k;
        static uint16_t l[YEI_NPRESETS];
        wipe();
        n = request(ED_YEI_INFO, a, 0);
        check("82 YEI_INFO: format 1, YEI_NPRESETS, 832, 128, 0 edited, no order", n == 10 && rep[0] == 1 &&
              ed_yei_u14(rep + 1) == YEI_NPRESETS && ed_yei_u14(rep + 3) == YEI_PRESET_MAX && ed_yei_u14(rep + 5) == 128 &&
              ed_yei_u14(rep + 7) == 0 && rep[9] == 0);
        for (i = 0; i < YEI_NPRESETS; i++)
            l[i] = (uint16_t)((i * 37u + 11u) % YEI_NPRESETS);
        for (k = 0, rc = 1; k * 96u < YEI_NPRESETS; k++) {
            uint32_t cnt = YEI_NPRESETS - k * 96u > 96u ? 96u : YEI_NPRESETS - k * 96u;
            a[0] = YEI_NPRESETS & 127u; a[1] = YEI_NPRESETS >> 7; a[2] = (uint8_t)k; a[3] = (uint8_t)cnt;
            for (i = 0; i < cnt; i++) {
                a[4 + 2 * i] = l[k * 96u + i] & 127u;
                a[5 + 2 * i] = (uint8_t)(l[k * 96u + i] >> 7);
            }
            request(ED_YEI_ORDER_SET, a, 4u + 2u * cnt);
            rc &= rep[0] == 0 && rep[1] == k && rep[2] == ((k + 1u) * 96u >= YEI_NPRESETS);
        }
        reboot();
        {
            int same = 1;
            for (k = 0; k < YEI_NPRESETS; k += 64u) {
                a[0] = k & 127u; a[1] = (uint8_t)(k >> 7); a[2] = 64;
                n = request(ED_YEI_ORDER_GET, a, 3);
                same &= n == 6u + 128u && rep[2] == 64 && ed_yei_u14(rep) == k && ed_yei_u14(rep + 3) == YEI_NPRESETS &&
                        rep[5] == 1;
                for (i = 0; same && i < 64u; i++)
                    same &= ed_yei_u14(rep + 6 + 2 * i) == l[k + i];
            }
            a[0] = (YEI_NPRESETS - 1u) & 127u; a[1] = (YEI_NPRESETS - 1u) >> 7; a[2] = 64;
            n = request(ED_YEI_ORDER_GET, a, 3);
            same &= rep[2] == 1 && ed_yei_u14(rep + 6) == l[YEI_NPRESETS - 1u];
            check("84 YEI_ORDER_SET (3 frames) then 83 YEI_ORDER_GET (pages of 64, the last one short): the order as sent, "
                  "after a reboot", rc && same);
        }
        a[0] = YEI_NPRESETS & 127u; a[1] = YEI_NPRESETS >> 7; a[2] = 1; a[3] = 1; a[4] = 5; a[5] = 0;
        request(ED_YEI_ORDER_SET, a, 6);
        check("... a chunk out of turn: rc 1, the order kept", rep[0] == 1 && yei_order_at(0) == l[0]);
        a[2] = 0; a[3] = 2; a[4] = 5; a[5] = 0; a[6] = 5; a[7] = 0;
        request(ED_YEI_ORDER_SET, a, 8);
        check("... a duplicate: rc 1; a count that does not match the frame: rc 1", rep[0] == 1 &&
              (request(ED_YEI_ORDER_SET, a, 7), rep[0] == 1) && yei_order_at(0) == l[0]);
        a[0] = 0; a[1] = 0; a[2] = 0; a[3] = 0;
        request(ED_YEI_ORDER_SET, a, 4);
        check("... total 0: the natural order (rc 0, in use 1)", rep[0] == 0 && rep[2] == 1 && !yei_order_custom());
        {   /* PUT / GET as UP_PUT / UP_GET, with a two-byte preset */
            uint32_t m = 0;
            a[m++] = 300 & 127; a[m++] = 300 >> 7; a[m++] = ENGI_JUNO;
            memcpy(a + m, "YEI PUT", 8); m += 8;
            for (i = 0; i < P_COUNT; i++) {
                uint32_t u = (uint32_t)((i == P_E4 ? 42 : param_desc_of(ENGI_JUNO, i)->def) + 8192);
                a[m + 2u * i] = u & 127;
                a[m + 2u * i + 1u] = (uint8_t)(u >> 7);
            }
            for (i = 0; i < 32u; i++)
                a[m + 2u * P_COUNT + i] = 0;
            n = m + 2u * P_COUNT + 32u;
            request(ED_YEI_PUT, a, n);
            check("87 YEI_PUT preset 300: rc 0, edited", rep_n == 3 && ed_yei_u14(rep) == 300 && rep[2] == 0 &&
                  yei_store_edited(300));
            a[0] = 300 & 127; a[1] = 300 >> 7;
            n = request(ED_YEI_GET, a, 2);
            check("86 YEI_GET 300: used, JUNO, its name and values (E5 = 42)", ed_yei_u14(rep) == 300 && rep[2] == 1 &&
                  rep[3] == ENGI_JUNO && !strcmp((char *)rep + 4, "YEI PUT") &&
                  ed_rv(rep + 4 + 8 + 2 * P_E4) == 42);
            {   /* YEI_PUT takes a record exactly as YEI_GET sent it (kind 0, the category: no 16 hi bytes), and still
                 * UP_PUT's form (kind 0, 16 x 0, the category) */
                static uint8_t g[1024], b[1100];
                uint32_t gn = n, k, ok = 1;
                memcpy(g, rep, gn);
                ok &= gn > 4u + 8u + 2u * P_COUNT + 32u && g[gn - 2u] == 0u;   /* (kind 0, then the category) */
                b[0] = 302 & 127; b[1] = 302 >> 7;
                memcpy(b + 2, g + 3, gn - 3u);
                request(ED_YEI_PUT, b, gn - 1u);
                ok &= rep_n == 3 && ed_yei_u14(rep) == 302 && rep[2] == 0;
                b[0] = 302 & 127;
                n = request(ED_YEI_GET, b, 2);
                ok &= n == gn && !memcmp(rep + 2, g + 2, gn - 2u);
                /* UP_PUT's: 16 zero hi bytes before the category */
                b[0] = 303 & 127; b[1] = 303 >> 7;
                memcpy(b + 2, g + 3, gn - 4u);
                k = 2u + gn - 4u;
                memset(b + k, 0, 16u);
                b[k + 16u] = g[gn - 1u];
                request(ED_YEI_PUT, b, k + 17u);
                ok &= rep_n == 3 && rep[2] == 0;
                n = request(ED_YEI_GET, b, 2);
                ok &= n == gn && !memcmp(rep + 2, g + 2, gn - 2u);
                b[0] = 302 & 127; b[1] = 302 >> 7;           /* a kind 1 with no hi bytes: refused */
                memcpy(b + 2, g + 3, gn - 3u);
                b[2u + gn - 3u - 2u] = 1;
                request(ED_YEI_PUT, b, gn - 1u);
                ok &= rep[2] == 1;
                check("87 YEI_PUT of a record as 86 YEI_GET sent it (kind 0, category) and as UP_PUT's (16 hi bytes): "
                      "both stored, read back the same; kind 1 without its hi bytes refused", ok);
                b[0] = 302 & 127; request(ED_YEI_RESET, b, 2);
                b[0] = 303 & 127; request(ED_YEI_RESET, b, 2);
                a[0] = 300 & 127; a[1] = 300 >> 7;
            }
            a[0] = 301 & 127;
            n = request(ED_YEI_GET, a, 2);
            check("86 YEI_GET 301 (factory): used 0", rep[2] == 0);
            a[0] = 0; a[1] = 0; a[2] = 32;
            n = request(ED_YEI_LIST, a, 3);
            check("85 YEI_LIST: 1 edited: 300, JUNO, \"YEI PUT\"", rep[2] == 1 && ed_yei_u14(rep + 3) == 1 &&
                  ed_yei_u14(rep + 5) == 300 && rep[7] == ENGI_JUNO && !strcmp((char *)rep + 8, "YEI PUT"));
            a[0] = 300 & 127; a[1] = 300 >> 7; a[2] = ENGI_JUNO; a[3] = 0;
            request(ED_YEI_PUT, a, 4 + 2u * P_COUNT + 32u);
            check("87 YEI_PUT with an empty name: rc 1, the stored one kept", rep[2] == 1 && yei_store_edited(300) &&
                  (yei_store_load(300, 0, nm), !strcmp(nm, "YEI PUT")));
            a[0] = YEI_PRESET_MAX & 127u; a[1] = YEI_PRESET_MAX >> 7;   /* 832: past the key space */
            request(ED_YEI_RESET, a, 2);
            check("88 YEI_RESET 832: rc 1", rep[2] == 1);
            a[0] = 300 & 127; a[1] = 300 >> 7;
            song.playing = 1;
            request(ED_YEI_RESET, a, 2);
            check("88 YEI_RESET while playing (the transport does not stop): rc 4, kept", rep[2] == 4 && yei_store_edited(300));
            song.playing = 0;
            request(ED_YEI_RESET, a, 2);
            check("88 YEI_RESET 300: rc 0, factory", rep[2] == 0 && !yei_store_edited(300));
            ys_put_rec(1, &M.r[0]);
            for (i = 0, rc = 1; i < 200u; i++) {
                up_rec_t r;
                rand_rec(&r, i);
                if (i < YEI_STORE_MAX - 1u)
                    rc &= ys_put_rec(2u + i, &r) == 0;
            }
            request(ED_YEI_RESET_ALL, a, 0);
            check("89 YEI_RESET_ALL: rc 0, every preset factory", rc && rep[0] == 0 && yei_store_count() == 0 &&
                  (reboot(), yei_store_count() == 0));
            check("unknown lengths: no reply (82 with an argument, 83 / 85 without 3, 86 / 88 without 2)",
                  !request(ED_YEI_INFO, a, 1) && !request(ED_YEI_ORDER_GET, a, 2) && !request(ED_YEI_LIST, a, 0) &&
                  !request(ED_YEI_GET, a, 3) && !request(ED_YEI_RESET, a, 1) && !request(ED_YEI_RESET_ALL, a, 1));
        }
    }

    /* ---- random editor frames: whatever they say, RAM and flash agree ---- */
    {
        uint8_t a[700];
        static uint8_t ed1[YEI_PRESET_MAX];
        static uint16_t o1[YEI_NPRESETS];
        uint32_t it, ok = 1, n;
        wipe();
        for (it = 0; it < 30000u && ok; it++) {
            uint32_t cmd = ED_YEI_INFO + rnd() % 8u, k;
            n = rnd() % 3u == 0u ? rnd() % 700u : rnd() % 12u;
            if (cmd == ED_YEI_PUT && rnd() % 2u)
                n = 3u + 9u + 2u * P_COUNT + 32u + rnd() % 3u * 17u;
            if (cmd == ED_YEI_ORDER_SET && rnd() % 2u)
                n = 4u + 2u * (rnd() % 97u);
            for (k = 0; k < n; k++)
                a[k] = (uint8_t)(rnd() & 127u);
            if (cmd == ED_YEI_PUT && n > 12u) {      /* (often a valid record) */
                a[1] &= 3u; a[2] = ENGI_JUNO;
                for (k = 3; k < 11u; k++) a[k] = (uint8_t)('A' + rnd() % 26u);
                a[11] = 0;
                for (k = 12; k + 1u < 12u + 2u * P_COUNT && k + 1u < n; k += 2u) { a[k] = (uint8_t)(rnd() % 100u); a[k + 1] = 64; }
            }
            if (cmd == ED_YEI_ORDER_SET && n >= 4u) {
                a[1] &= 3u; a[2] = (uint8_t)(rnd() % 4u); a[3] = (uint8_t)((n - 4u) / 2u);
                for (k = 4; k + 1u < n; k += 2u) a[k + 1] &= 1u;
            }
            if (cmd == ED_YEI_RESET_ALL && rnd() % 50u)
                continue;
            request(cmd, a, n);
            if (it % 1000u == 999u) {
                for (k = 0; k < YEI_PRESET_MAX; k++)
                    ed1[k] = (uint8_t)yei_store_edited((uint16_t)k);
                for (k = 0; k < YEI_NPRESETS; k++)
                    o1[k] = yei_order_at((uint16_t)k);
                reboot();
                for (k = 0; k < YEI_PRESET_MAX; k++)
                    ok &= ed1[k] == yei_store_edited((uint16_t)k);
                for (k = 0; k < YEI_NPRESETS; k++)
                    ok &= o1[k] == yei_order_at((uint16_t)k);
                ok &= order_whole();
            }
        }
        check("30000 random editor frames (cmds 82..89, any length, often valid records / chunks): after each 1000 a "
              "reboot finds what RAM had", ok && yei_store_count() > 0);
    }

    check("nothing ever written outside 0xB1000..0xBAFFF; no program across a page", outside == 0 && wraps == 0);
    printf("%s\n", bad ? "YEI STORE TEST FAILED" : "yei store test passed");
    return bad != 0;
}
