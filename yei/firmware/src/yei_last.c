/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya (LIVEnPERF Yei Edition) */
/* Yei 0.6.1 (JJ: switched off, the keyboard did not come back on the same sound): the preset playing, kept as soon as it
 * is chosen. The autosave (project.c) erases a sector, which stops the audio ~40 ms, so it waits for 10 s of silence: who
 * chose a sound, played and switched off lost it. Here a preset is 4 bytes written into a sector already erased (no
 * erase: the interrupts off for a page program, 2 ms as a rule, 3 ms at most), at the first silence
 * LAST_MS after it was chosen, so not on a sounding note. Who plays on without one gets it after LAST_PLAY_MS, right after a half
 * of the audio was rendered: the 2.9 ms to the next are the program's.
 * A sector: magic and sequence number (8 B, the magic last), then 1022 records: the preset's number and its complement (a
 * record cut short by the power is skipped); the last good one of the newer sector is the preset. From LAST_NEXT records
 * on the other sector is erased and takes over, after 3 s of silence (snd_rest): one erase per ~770 presets. The two sectors are
 * Felucca's project 4 (OBJ_PROJECT0 + 3), which this edition never writes; something else there is not taken for a log.
 * main.c calls last_poll, last_boot before jr106.c jr_boot. */
#if YEI && FELUCCA_FLASH
#define LAST_MAGIC 0x3150594Cu                 /* "LYP1" */
#define LAST_MS 400u                           /* the preset the same this long: browsing writes only where it stops */
#define LAST_PLAY_MS 10000u
#define LAST_RETRY_MS 5000u
#define LAST_N ((ST_SECTOR - 8u) / 4u)
#define LAST_NEXT 768u
static struct {
    uint32_t t, seq;
    uint16_t saved, seen, pos;                 /* the preset in flash, on the panel; the next free record */
    uint8_t sec, on, bad;                      /* the sector in use; on: there is one; failed changes of sector */
} last;
static uint8_t last_skip;                      /* main.c: this start follows a crash or a hang: the first preset, not the one
                                                * that was playing (it could be what crashed) */
static uint32_t last_off(uint32_t s) { return st_sector(OBJ_PROJECT0 + 3u, s); }

/* sector s: its last good record (YEI_NONE: none), *pos the first record after everything written */
static uint32_t last_scan(uint32_t s, uint32_t *pos)
{
    uint32_t b[16], i, k, r = YEI_NONE;
    *pos = 0;
    for (i = 0; i < LAST_N; i += 16u) {
        uint32_t n = LAST_N - i < 16u ? LAST_N - i : 16u;
        if (st_read(last_off(s) + 8u + i * 4u, b, n * 4u)) {
            *pos = LAST_N;                     /* (unreadable: nothing more is written here) */
            return r;
        }
        for (k = 0; k < n; k++) {
            if (b[k] == 0xFFFFFFFFu)
                continue;
            *pos = i + k + 1u;
            if ((b[k] >> 16) == (~b[k] & 0xFFFFu) && (b[k] & 0xFFFFu) < YEI_NPRESET)
                r = b[k] & 0xFFFFu;
        }
    }
    return r;
}

/* power-on: the preset that was playing, YEI_NONE when there is no record (the first start of this version) */
static uint32_t last_boot(void)
{
    uint32_t h[2][2], s, p, r = YEI_NONE;
    int ok[2];
    last.on = 0;
    last.saved = last.seen = (uint16_t)YEI_NONE;
    last.t = fm1_ms;
    if (!flash_ok)
        return r;
    for (s = 0; s < 2u; s++)
        ok[s] = !st_read(last_off(s), h[s], 8u) && h[s][0] == LAST_MAGIC;
    if (!ok[0] && !ok[1])
        return r;
    s = !ok[0] || (ok[1] && h[1][1] - h[0][1] < 0x80000000u);
    r = last_scan(s, &p);
    last.on = 1;
    last.sec = (uint8_t)s;
    last.seq = h[s][1];
    last.pos = (uint16_t)p;
    if (r == YEI_NONE && ok[s ^ 1u])            /* (the power went between the new sector and its first record) */
        r = last_scan(s ^ 1u, &p);
    else
        last.saved = (uint16_t)r;
    return last_skip ? YEI_NONE : r;
}

/* the other sector takes over (an erase: only in silence, st_soft); 0 ok */
static int last_next(void)
{
    uint32_t s = last.on ? last.sec ^ 1u : 0u, w[2];
    int rc;
    w[0] = LAST_MAGIC;
    w[1] = last.on ? last.seq + 1u : 1u;
    st_soft = 1;
    rc = st_erase(last_off(s));
    st_soft = 0;
    if (rc || (rc = st_prog(last_off(s) + 4u, &w[1], 4u)) != 0 || (rc = st_prog(last_off(s), &w[0], 4u)) != 0)
        return rc;
    last.on = 1;
    last.sec = (uint8_t)s;
    last.seq = w[1];
    last.pos = 0;
    last.saved = (uint16_t)YEI_NONE;            /* (its first record: the preset now) */
    return 0;
}

/* the main loop, every pass */
static void last_poll(void)
{
    uint32_t c = jr_cur(&trk[0]), w;
    if (!flash_ok || c >= YEI_NPRESET)
        return;
    if (st_p4) {                                /* (a project 4 restored from the editor: what is left of the log) */
        st_p4 = 0;
        (void)last_boot();
        return;
    }
    if (c != last.seen) {
        last.seen = (uint16_t)c;
        last.t = fm1_ms;
        return;
    }
    if ((int32_t)(fm1_ms - last.t) < (int32_t)LAST_MS)
        return;
    if ((!last.on || last.pos >= LAST_NEXT) && last.bad < 3u && autosave_quiet() && snd_rest() && last_next()) {
        last.bad++;                             /* (a flash that fails: three times, then not again) */
        last.t = fm1_ms + LAST_RETRY_MS;
        return;
    }
    if (c == last.saved || !last.on || last.pos >= LAST_N)
        return;
    if (!autosave_quiet()) {
        uint32_t h = audio_halves, i;
        if (fm1_ms - last.t < LAST_PLAY_MS)
            return;
        for (i = 0; audio_halves == h && i < 200000u; i++)   /* (the ISR has just run; the bound: it stopped) */
            fm1_wdt_feed();
    }
    w = c | (~c & 0xFFFFu) << 16;
    if (st_prog(last_off(last.sec) + 8u + last.pos * 4u, &w, 4u))
        last.t = fm1_ms + LAST_RETRY_MS;
    else
        last.saved = (uint16_t)c;
    last.pos++;                                 /* (a failed one is skipped, never written over) */
}
#else
static uint32_t last_boot(void) { return YEI_NONE; }
static void last_poll(void) {}
#endif
