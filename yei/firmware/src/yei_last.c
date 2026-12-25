/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya (LIVEnPERF Yei Edition) */
/* Yei 0.6.1 (JJ: switched off, the keyboard did not come back on the same sound): the preset playing, kept as soon as it
 * is chosen. The autosave (project.c) erases a sector, which stops the audio ~40 ms, so it waits for 10 s of silence: who
 * chose a sound, played and switched off lost it. Here a preset is 4 bytes written into a sector already erased (no
 * erase: the interrupts off for a page program, 2 ms as a rule, 3 ms at most), at the first silence
 * LAST_MS after it was chosen, so not on a sounding note. Always right after a half of the audio was rendered: the 2.9 ms to
 * the next are the program's. (0.9.5: up to 0.9.4 who played on without a silence got it after 10 s, over the notes: a
 * block of audio late now and then, measured on the Elite. Now it waits: switched off while a note has sounded ever since
 * the choice, the keyboard comes back on the sound before.)
 * A sector: magic and sequence number (8 B, the magic last), then 1022 records: the preset's number and its complement (a
 * record cut short by the power is skipped); the last good one of the newer sector is the preset. From LAST_NEXT records
 * on the other sector is erased and takes over, after 3 s of silence (snd_rest): one erase per ~770 presets. The two sectors are
 * Felucca's project 4 (OBJ_PROJECT0 + 3), which this edition never writes; something else there is not taken for a log.
 * 0.6.2 (JJ: the overall VOLUME was back at 7.1 at every power-on): VOLUME the same way, in the same log: LAST_VOL + the
 * level (0..1023), the last good one of each kind counts (0.6.1 takes a level's record for a bad one). A level under
 * LAST_VMIN is not kept, the one before it stays: faded out and switched off, the keyboard would come back mute.
 * main.c calls last_poll, last_boot before jr106.c jr_boot. */
#if YEI && FELUCCA_FLASH
#define LAST_MAGIC 0x3150594Cu                 /* "LYP1" */
#define LAST_MS 400u                           /* the preset the same this long: browsing writes only where it stops */
#define LAST_RETRY_MS 5000u
#define LAST_N ((ST_SECTOR - 8u) / 4u)
#define LAST_NEXT 768u
#define LAST_VOL 0x8000u
#define LAST_VMIN 103                          /* VOLUME 1.0 */
_Static_assert(YEI_NPRESET <= LAST_VOL, "yei_last.c: a preset's number is not a level");
static struct {
    uint32_t t[2], seq;                        /* [0] the preset, [1] VOLUME (LAST_VOL +): since when it is what it is */
    uint16_t saved[2], seen[2], pos;           /* in flash, on the panel; the next free record */
    uint8_t sec, on, bad;                      /* the sector in use; on: there is one; failed changes of sector */
} last;
static uint8_t last_skip;                      /* main.c: this start follows a crash or a hang: the first preset, not the one
                                                * that was playing (it could be what crashed) */
static uint32_t last_off(uint32_t s) { return st_sector(OBJ_PROJECT0 + 3u, s); }

/* sector s: its last good record of each kind into r (none: left as it is); the first record after everything written */
static uint32_t last_scan(uint32_t s, uint16_t r[2])
{
    uint32_t b[16], i, k, v, pos = 0;
    for (i = 0; i < LAST_N; i += 16u) {
        uint32_t n = LAST_N - i < 16u ? LAST_N - i : 16u;
        if (st_read(last_off(s) + 8u + i * 4u, b, n * 4u))
            return LAST_N;                     /* (unreadable: nothing more is written here) */
        for (k = 0; k < n; k++) {
            if (b[k] == 0xFFFFFFFFu)
                continue;
            pos = i + k + 1u;
            v = b[k] & 0xFFFFu;
            if ((b[k] >> 16) != (~b[k] & 0xFFFFu))
                continue;
            if (v < YEI_NPRESET)
                r[0] = (uint16_t)v;
            else if (v >= LAST_VOL + LAST_VMIN && v <= LAST_VOL + 1023u)
                r[1] = (uint16_t)v;
        }
    }
    return pos;
}

/* power-on: the preset that was playing, YEI_NONE when there is no record (the first start of this version); VOLUME set */
static uint32_t last_boot(void)
{
    uint32_t h[2][2], s;
    uint16_t r[2] = {YEI_NONE, YEI_NONE};
    int ok[2];
    last.on = 0;
    for (s = 0; s < 2u; s++) {
        last.saved[s] = last.seen[s] = (uint16_t)YEI_NONE;
        last.t[s] = fm1_ms;
    }
    if (!flash_ok)
        return YEI_NONE;
    for (s = 0; s < 2u; s++)
        ok[s] = !st_read(last_off(s), h[s], 8u) && h[s][0] == LAST_MAGIC;
    if (!ok[0] && !ok[1])
        return YEI_NONE;
    s = !ok[0] || (ok[1] && h[1][1] - h[0][1] < 0x80000000u);
    last.on = 1;
    last.sec = (uint8_t)s;
    last.seq = h[s][1];
    last.pos = (uint16_t)last_scan(s, last.saved);
    if (ok[s ^ 1u])                             /* (the power went between the new sector and its first records: the old */
        last_scan(s ^ 1u, r);                   /* one's; .saved stays none, so they are written here) */
    r[0] = last.saved[0] != YEI_NONE ? last.saved[0] : r[0];
    r[1] = last.saved[1] != YEI_NONE ? last.saved[1] : r[1];
    if (r[1] != YEI_NONE)
        smk_master = r[1] - (int32_t)LAST_VOL;  /* (main.c master_poll takes it under the splash) */
    return last_skip ? YEI_NONE : r[0];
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
    last.saved[0] = last.saved[1] = (uint16_t)YEI_NONE;   /* (its first records: what they are now) */
    return 0;
}

/* the main loop, every pass: at most one record */
static void last_poll(void)
{
    uint32_t c = jr_cur(&trk[0]), i, k, w;
    if (!flash_ok)
        return;
    if (st_p4) {                                /* (a project 4 restored from the editor: what is left of the log) */
        int32_t v = smk_master;                 /* (VOLUME stays where it is) */
        st_p4 = 0;
        (void)last_boot();
        smk_master = v;
        return;
    }
    if (c < YEI_NPRESET && c != last.seen[0]) {
        last.seen[0] = (uint16_t)c;
        last.t[0] = fm1_ms;
    }
    if (smk_master >= LAST_VMIN && LAST_VOL + (uint32_t)smk_master != last.seen[1]) {
        last.seen[1] = (uint16_t)(LAST_VOL + (uint32_t)smk_master);
        last.t[1] = fm1_ms;
    }
    if (smk_master < LAST_VMIN && last.saved[1] != YEI_NONE)
        last.seen[1] = last.saved[1];           /* (faded out: the levels on the way down are not the one to keep) */
#define LAST_DUE(i) (last.seen[i] != last.saved[i])
    for (i = 0, k = 2; i < 2u; i++)             /* the one to write: settled; not in the flash first, then the longer */
        if (last.seen[i] != YEI_NONE && (LAST_DUE(i) || last.pos >= LAST_NEXT) &&
            (int32_t)(fm1_ms - last.t[i]) >= (int32_t)LAST_MS &&
            (k == 2u || (LAST_DUE(i) != LAST_DUE(k) ? LAST_DUE(i) : (int32_t)(last.t[i] - last.t[k]) < 0)))
            k = i;
#undef LAST_DUE
    if (k == 2u)
        return;
    if ((!last.on || last.pos >= LAST_NEXT) && last.bad < 3u && autosave_quiet() && snd_rest() && last_next()) {
        last.bad++;                             /* (a flash that fails: three times, then not again) */
        last.t[0] = last.t[1] = fm1_ms + LAST_RETRY_MS;
        return;
    }
    if (last.seen[k] == last.saved[k] || !last.on || last.pos >= LAST_N)
        return;
    if (!autosave_quiet())
        return;
    {   /* in silence too: anywhere in the half, a program near its longest left the audio a block late now and then (a
         * sound chosen and a chord right after it) */
        uint32_t h = audio_halves;
        for (i = 0; audio_halves == h && i < 200000u; i++)   /* (the ISR has just run; the bound: it stopped) */
            fm1_wdt_feed();
    }
    w = last.seen[k] | (~(uint32_t)last.seen[k] & 0xFFFFu) << 16;
    if (st_prog(last_off(last.sec) + 8u + last.pos * 4u, &w, 4u))
        last.t[k] = fm1_ms + LAST_RETRY_MS;
    else
        last.saved[k] = last.seen[k];
    last.pos++;                                 /* (a failed one is skipped, never written over) */
}
#else
static uint32_t last_boot(void) { return YEI_NONE; }
static void last_poll(void) {}
#endif
