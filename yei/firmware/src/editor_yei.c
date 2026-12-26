/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya (LIVEnPERF)
 * Yei Edition: the editor's commands for the preset store (yei_store.c; web/EDITOR_PROTOCOL.md, "Yei Edition"):
 * the < / > order (the web editor's drag and drop), the list of edited presets, one user's version read / written,
 * back to factory (one, all). A preset number is two 7-bit bytes, LSB first (0..1023). Large frames: handled in place
 * (editor.c ed_service: every cmd from 11 up). */
enum { ED_YEI_INFO = 82, ED_YEI_ORDER_GET, ED_YEI_ORDER_SET, ED_YEI_LIST, ED_YEI_GET, ED_YEI_PUT, ED_YEI_RESET,
       ED_YEI_RESET_ALL, ED_YEI_LOAD, ED_YEI_STORE, ED_YEI_NOW,   /* (0.7.6, format 2) 90 .. 92: only where jr106.c is built */
       ED_YEI_LOADSTAT,                                             /* (0.7.6) 93: the processor's load, for measuring */
       ED_YEI_VOICE_GET, ED_YEI_VOICE_PUT,                          /* 94, 95: a stored sound's voice, its record's other half */
       ED_SOUND_VER = 103 };                                        /* (0.7.6) the engines' sound versions: LIVEnPERF's too */
#include JE_SRC(je_sound_ver.h)

static uint32_t ed_yei_u14(const uint8_t *a) { return (uint32_t)(a[0] & 127u) | (uint32_t)(a[1] & 127u) << 7; }
static void ed_yei_b14(uint32_t v) { ed_b(v); ed_b(v >> 7); }
static uint32_t ed_yei_rc(int rc)              /* YEI_E* -> the reply's rc: 0 ok, 1 arguments, 2 flash, 3 full, 4 stop */
{
    return rc >= 0 ? 0u : rc == YEI_EARG ? 1u : rc == YEI_EFULL ? 3u : rc == YEI_EBUSY ? 4u : 2u;
}

/* a voice from outside for record r: a complete J-CZ1 sound's must be one (its mark at the end) */
static int ed_yei_vok(const up_rec_t *r, const uint8_t *b)
{
    return !r || !upf_cz_rec(r) || (b[CZ_TONE_LEN - 2u] == 'C' && b[CZ_TONE_LEN - 1u] == 'Z');
}

static int ed_yei_handle(uint32_t cmd, const uint8_t *a, uint32_t na)   /* 1 = handled (reply in ed_out) */
{
    uint32_t i;
    switch (cmd) {
    case ED_YEI_INFO:                                      /* -> format, presets, key space, capacity, edited, custom */
        if (na)
            return 0;
#ifdef JR_ED
        ed_b(2);                                           /* (0.7.6: with 90 .. 92 and 103) */
#else
        ed_b(1);
#endif
        ed_yei_b14(YEI_NPRESETS);
        ed_yei_b14(YEI_PRESET_MAX);
        ed_yei_b14(YEI_STORE_MAX);
        ed_yei_b14(yei_store_count());
        ed_b((uint32_t)yei_order_custom());
        return 1;
    case ED_YEI_ORDER_GET: {                               /* start, count (1..64) -> start, count, total, custom,
                                                            * count x preset */
        uint32_t s0, cnt, n = yei_order_count();
        if (na != 3u)
            return 0;
        s0 = ed_yei_u14(a);
        cnt = a[2] > 64u ? 64u : a[2];
        cnt = s0 >= n ? 0u : s0 + cnt > n ? n - s0 : cnt;
        ed_yei_b14(s0);
        ed_b(cnt);
        ed_yei_b14(n);
        ed_b((uint32_t)yei_order_custom());
        for (i = 0; i < cnt; i++)
            ed_yei_b14(yei_order_at((uint16_t)(s0 + i)));
        return 1;
    }
    case ED_YEI_ORDER_SET: {                               /* total, chunk, count, count x preset -> rc, chunk, in use */
        uint16_t v[96];
        uint32_t total, c, cnt;
        int rc = 0, done = 0;
        if (na < 4u)
            return 0;
        total = ed_yei_u14(a);
        c = a[2];
        cnt = a[3];
        if (cnt > 96u || na != 4u + 2u * cnt) {
            rc = YEI_EARG;
        } else {
            for (i = 0; i < cnt; i++)
                v[i] = (uint16_t)ed_yei_u14(a + 4u + 2u * i);
            if (ed_flash_stop())
                rc = YEI_EBUSY;
            else if (!c && (rc = ys_ord_begin(total)) != 0)
                ;
            else if ((rc = ys_ord_chunk(c, v, cnt)) > 0)
                done = 1;
        }
        ed_b(ed_yei_rc(rc));
        ed_b(c);
        ed_b((uint32_t)done);
        return 1;
    }
    case ED_YEI_LIST: {                                    /* start, count (1..32) -> start, count, total, count x
                                                            * (preset, engine, name): the edited presets in number order */
        uint32_t s0, cnt, total = yei_store_count(), p, k = 0, sent = 0;
        if (na != 3u)
            return 0;
        s0 = ed_yei_u14(a);
        cnt = a[2] > 32u ? 32u : a[2];
        cnt = s0 >= total ? 0u : s0 + cnt > total ? total - s0 : cnt;
        ed_yei_b14(s0);
        ed_b(cnt);                                         /* (total counts the index's entries: cnt are there) */
        ed_yei_b14(total);
        for (p = 0; p < YEI_PRESET_MAX && sent < cnt; p++) {
            up_rec_t r;
            char nm[13] = {0};
            uint32_t j, u;
            if (!ys_in(p) || k++ < s0)                     /* (one this firmware cannot read too: engine 0, */
                                                           /* no name; RESET deletes it) */
                continue;
            u = (uint32_t)ys_get_rec(p, &r);
            for (j = 0; u && j < 12u; j++)
                nm[j] = r.name[j];
            ed_yei_b14(p);
            ed_b(u ? r.engine : 0u);
            ed_str(nm, 12);
            sent++;
        }
        return 1;
    }
    case ED_YEI_GET: {                                     /* preset -> preset, used, engine, name, P_COUNT x v14,
                                                            * 16 x (note, flags), kind [, 16 x hi], category (UP_GET's) */
        up_rec_t r;
        int16_t v[P_COUNT];
        char nm[13] = {0};
        uint32_t p, u;
        if (na != 2u)
            return 0;
        p = ed_yei_u14(a);
        u = (uint32_t)ys_get_rec(p, &r);
        if (u)
            up_values(&r, v);
        for (i = 0; u && i < 12u; i++)
            nm[i] = r.name[i];
        ed_yei_b14(p);
        ed_b(u);
        ed_b(u ? r.engine : 0u);
        ed_str(nm, 12);
        for (i = 0; i < P_COUNT; i++)
            ed_v(u ? v[i] : 0);
        for (i = 0; i < 16u; i++) {
            ed_b(u ? r.note[i] & 0x7Fu : 0u);
            ed_b(u ? r.flags[i] & 0x7Fu : 0u);
        }
        ed_b(u && up_grid(&r));
        for (i = 0; u && up_grid(&r) && i < 16u; i++)
            ed_b((uint32_t)(r.note[i] >> 7) | (uint32_t)(r.flags[i] >> 7) << 1);
        ed_b(u ? up_cat_of(&r) : 0u);
        return 1;
    }
    case ED_YEI_PUT: {                                     /* preset, engine, name, values, pattern [..] (UP_PUT's
                                                            * after its slot byte) -> preset, rc. The record may also
                                                            * be exactly as YEI_GET sends it: kind 0 then the category
                                                            * (no 16 hi bytes); UP_PUT's forms stay accepted */
        up_rec_t r;
        uint8_t q[3u + 12u + 2u * P_COUNT + 32u + 18u];    /* (a kind-0 record with its 16 hi bytes put back) */
        const uint8_t *src = a + 1;
        uint32_t p, slot, rc, nsrc = na - 1u, nm, end;
        if (na < 4u)
            return 0;
        p = ed_yei_u14(a);
        /* up_parse wants a slot byte first: a[1] (the preset's high 7 bits, 0..3 < UP_SLOTS) stands in for it */
        for (nm = 0; 2u + nm < nsrc && src[2u + nm]; nm++)
            ;
        end = 3u + nm + 2u * P_COUNT + 32u;                 /* up_parse's: the kind byte */
        if (nsrc == end + 2u && src[end] == 0u && end + 18u <= sizeof q) {
            memcpy(q, src, end + 1u);                      /* ..kind 0, 16 x hi 0, the category */
            memset(q + end + 1u, 0, 16u);
            q[end + 17u] = src[end + 1u];
            src = q;
            nsrc = end + 18u;
        }
        rc = p < YEI_PRESET_MAX && !up_parse(src, nsrc, &r, &slot) && ys_fits(p, r.engine) ? 0u : 1u;
        if (!rc) {
            int16_t v[P_COUNT];
            up_values(&r, v);                              /* each value inside its range */
            for (i = 0; i < P_COUNT; i++)
                up_set_value(&r, i, v[i]);
            rc = ed_flash_stop() ? 4u : ed_yei_rc(ys_put_rec(p, &r));
        }
        ed_yei_b14(p);
        ed_b(rc);
        return 1;
    }
    case ED_YEI_VOICE_GET: {                               /* preset, or 1024 + a user slot -> it, kind (0 none, 1 a J-DX7
                                                            * voice, 2 a J-CZ1 sound's envelopes) [, its 128 bytes] */
        up_rec_t r;
        uint8_t c[UPF_PK], pk[FM6_PACKED];
        uint32_t p, kind = 0;
        if (na != 2u)
            return 0;
        p = ed_yei_u14(a);
        if (p >= YEI_PRESET_MAX) {
            if (p - YEI_PRESET_MAX < UP_SLOTS && !upf_get(p - YEI_PRESET_MAX, pk))
                kind = upf_fm6(p - YEI_PRESET_MAX) ? 1u : 2u;
        } else if (ys_get_rec(p, &r) && ys_get_pk(p, c)) {
            kind = r.engine == ENGI_FM6 ? 1u : 2u;
            upf_pk_get(c, pk);
        }
        ed_yei_b14(p);
        ed_b(kind);
        for (i = 0; kind && i < FM6_PACKED; i++)
            ed_b(pk[i]);
        return 1;
    }
    case ED_YEI_VOICE_PUT: {                               /* the same number, 128 bytes -> it, rc: after its record's PUT */
        up_rec_t r;
        uint8_t c[UPF_PK], pk[FM6_PACKED];
        uint32_t p, rc = 1;
        int x;
        if (na != 2u + FM6_PACKED)
            return 0;
        p = ed_yei_u14(a);
        if (p >= YEI_PRESET_MAX) {
            if (p - YEI_PRESET_MAX < UP_SLOTS && upf_has(p - YEI_PRESET_MAX) && ed_yei_vok(up_rec(p - YEI_PRESET_MAX), a + 2)) {
                if (ed_flash_stop())
                    rc = 4;
                else {
                    upf_set(p - YEI_PRESET_MAX, a + 2);
                    x = upf_save();
                    rc = x == 2 || x == 3 ? 2u : 0u;
                }
            }
        } else if (ys_get_rec(p, &r) && (r.engine == ENGI_FM6 || upf_cz_rec(&r)) && ed_yei_vok(&r, a + 2)) {
            upf_clean(&r, a + 2, pk);
            upf_pk_put(pk, c);
            rc = ed_flash_stop() ? 4u : ed_yei_rc(ys_put(p, &r, c));
        }
        ed_yei_b14(p);
        ed_b(rc);
        return 1;
    }
    case ED_YEI_RESET: {                                   /* preset -> preset, rc */
        uint32_t p;
        if (na != 2u)
            return 0;
        p = ed_yei_u14(a);
        ed_yei_b14(p);
        ed_b(p >= YEI_PRESET_MAX ? 1u : ed_flash_stop() ? 4u : ed_yei_rc(yei_store_reset((uint16_t)p)));
        return 1;
    }
    case ED_YEI_RESET_ALL:                                 /* -> rc */
        if (na)
            return 0;
        ed_b(ed_flash_stop() ? 4u : ed_yei_rc(yei_store_reset_all()));
        return 1;
#ifdef JR_ED
    case ED_YEI_LOAD: {                                    /* preset -> preset, rc (1: no such preset, an empty J-FAV) */
        uint32_t p;
        if (na != 2u)
            return 0;
        p = ed_yei_u14(a);
        ed_yei_b14(p);
        ed_b(jr_ed_load(p) ? 0u : 1u);
        return 1;
    }
    case ED_YEI_STORE: {                                   /* preset, name\0 ("": the name it has) -> preset, rc: what the
                                                            * selected track plays, as BT saves it (preset: the one it
                                                            * plays, or a J-FAV slot) */
        char n[13];
        uint32_t p;
        if (na < 3u || na > 15u || a[na - 1u])
            return 0;
        p = ed_yei_u14(a);
        for (i = 0; i + 2u < na; i++)
            n[i] = (char)a[i + 2u];
        ed_yei_b14(p);
        ed_b(jr_ed_store(p, n));
        return 1;
    }
    case ED_YEI_NOW: {                                     /* -> preset (16383: none), 1: changed since it was loaded */
        uint32_t d, p;
        if (na)
            return 0;
        p = jr_ed_now(&d);
        ed_yei_b14(p == YEI_NONE ? 16383u : p);
        ed_b(d);
        return 1;
    }
#endif
#ifdef DBG_MAGIC                                           /* (audio.c: not in the host tests without it) */
    case ED_YEI_LOADSTAT: {                                /* reset (0: read, 1: read, then count from zero) -> 1, load %,
                                                            * then 2 bytes each (LSB first, 16383 the most): the longest
                                                            * buffer in us, the buffer's time in us, late buffers, voices
                                                            * shed, voices given up. Measuring only: no sound path */
        uint32_t v[5], k;
#if FELUCCA_CPU2
        if ((na == 2u || na == 3u) && a[0] <= 1u) {        /* (two cores) a second byte: the voices the second core takes of
                                                            * a part, 0 none .. 8, 127 its own share (voice.c c1v_set); a
                                                            * third: 1 the reverb and the delay there too, 0 not (c1fx_on) */
            c1v_set = (int8_t)(a[1] == 127u ? -1 : a[1] > NVOICE ? NVOICE : a[1]);
            if (na == 3u)
                c1fx_on = a[2] != 0u;
            na = 1;
        }
#endif
#if BOARD_SMK37 && YEI
        if (na == 1u && a[0] == 2u) {                      /* the faders: 2 bytes each, the four's lowest and highest reading
                                                            * (0..1023) and value (0..127), the longest between two looks
                                                            * at them in ms, the most steps at once; then from zero */
            ed_b(1);
            for (k = 0; k < 4u; k++) {
                ed_yei_b14(fm1_in.fad_lo[k]);
                ed_yei_b14(fm1_in.fad_hi[k]);
                ed_yei_b14(fm1_in.fader[k]);
                fm1_in.fad_lo[k] = fm1_in.fad_hi[k] = fm1_in.fad_raw[k];
            }
            ed_yei_b14(fad_gap > 16383u ? 16383u : fad_gap);
            ed_yei_b14(fad_jump);
            fad_gap = fad_jump = 0;
            return 1;
        }
#endif
        if (na != 1u || a[0] > 1u)
            return 0;
        v[0] = felucca_dbg.max_us, v[1] = HALF_FRAMES * 1000000u / FS, v[2] = felucca_dbg.late, v[3] = shed_count;
        v[4] = voice_kills;
        ed_b(1);
        ed_b(song.cpu_q8 * 100u / 256u > 127u ? 127u : song.cpu_q8 * 100u / 256u);
        for (k = 0; k < 5u; k++)
            ed_yei_b14(v[k] > 16383u ? 16383u : v[k]);
#if FELUCCA_CPU2                                           /* .. and, two cores: 1 the second core answers, why not (0, 1 a
                                                            * wrong job, 2 a late one, 3 barred until power-off), then 2
                                                            * bytes each: its longest block in us, this core's longest
                                                            * wait for it in us, blocks shared (the low 14 bits), times
                                                            * its voices were given up */
        ed_b(fm1_c1_on != 0);
        ed_b(fm1_c1_gave_up & 127u);
        ed_yei_b14(c1v_job_max / 24u > 16383u ? 16383u : c1v_job_max / 24u);
        ed_yei_b14(c1v_wait_max / 24u > 16383u ? 16383u : c1v_wait_max / 24u);
        ed_yei_b14(c1v_blocks & 16383u);
        ed_yei_b14(c1v_lost > 16383u ? 16383u : c1v_lost);
        for (k = 0; k < sizeof pk_what; k++)                /* .. and what the longest buffer held (audio.c pk_what) */
            ed_b(pk_what[k]);
        if (a[0])
            c1v_job_max = c1v_wait_max = 0, c1v_blocks = 0;
#endif
        if (a[0])
            felucca_dbg.max_us = 0, felucca_dbg.late = 0, shed_count = 0, voice_kills = 0;
        return 1;
    }
#endif
    case ED_SOUND_VER:                                     /* -> 1, n, n x (name\0, version 1..127) */
        if (na)
            return 0;
        ed_b(1);
        ed_b(sizeof JE_SOUND_VER / sizeof JE_SOUND_VER[0]);
        for (i = 0; i < sizeof JE_SOUND_VER / sizeof JE_SOUND_VER[0]; i++) {
            ed_str(JE_SOUND_VER[i].name, 8);
            ed_b(JE_SOUND_VER[i].ver);
        }
        return 1;
    default:
        return 0;
    }
}
