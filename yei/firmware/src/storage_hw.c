/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* The firmware side of storage.c (FELUCCA_FLASH): flash reads in short IRQ-off windows so the
 * audio keeps up, erases and writes only inside the storage areas, the output ducked (quiet.c: when something sounds)
 * and the audio buffer silenced first. The host tests (storage_test.c) provide their own st_* on a simulated NOR. */
static uint8_t flash_ok;                 /* JEDEC id matched at boot (persist_boot) */
static int st_read(uint32_t off, void *dst, uint32_t n)   /* 256-byte IRQ-off windows: audio keeps up */
{
    uint8_t *d = dst;
    while (n) {
        uint32_t k = n > 256u ? 256u : n, f = irq_save();
        int rc = FL_FAR(fl_read_ram)(off, d, k);
        irq_restore(f);
        if (rc)
            return rc;
        off += k;
        d += k;
        n -= k;
    }
    return 0;
}
static void audio_silence(void)                 /* IRQs off: the DMA would loop stale audio (buzz) */
{
    uint32_t i;
    for (i = 0; i < sizeof abuf / sizeof abuf[0]; i++)
        abuf[i] = 0;
}
#if BOARD_SMK37
static void st_stock_release(void);             /* storage.c: the stock mapping's end marker */
static int st_in_usrflash(uint32_t off);
#endif
/* (quiet.c) the output down, when there is a sound, and out of the DMA's buffer: 1 = snd_unhush brings it back; 0 =
 * nothing sounds, or it is down already (nested), or no audio yet (power-on), or an automatic write (st_erase) */
static uint32_t snd_hush(void)
{
    uint32_t t0 = fm1_ticks(), i;
    if (st_soft || hush_req || !snd_run || snd_since(30u))
        return 0;
    hush_zero = 0;
    hush_req = 1;
    for (i = 0; hush_zero < HUSH_ZERO && i < 1u << 20 && fm1_ticks() - t0 < 40000u * FM1_TICKS_PER_US; i++)
        fm1_wdt_feed();                         /* (~14 ms; the bounds: the ISR stopped) */
    return 1;
}
static void snd_unhush(uint32_t on)
{
    if (on)
        hush_req = 0;
}
#define ST_HUSH() snd_hush()                    /* (storage.c, yei_store.c: around a whole save) */
#define ST_UNHUSH(h) snd_unhush(h)
static int st_erase(uint32_t off)
{
    uint32_t took, f, h;
    int rc;
#if BOARD_SMK37
    if (!FL_STORE_OK(off, 0x1000u) && !FL_STOCKTAG_OK(off, 0x1000u))
        return -8;
    if (st_in_usrflash(off))
        st_stock_release();                     /* before the first erase in USRFLASH: see storage.c */
#else
    if (!FL_STORE_OK(off, 0x1000u))
        return -8;
#endif
    if (st_soft && !snd_since(30u))
        return ST_ELATER;                       /* (an automatic write, and a sound came in: nothing touched) */
    h = snd_hush();
    f = irq_save();
    audio_silence();
#if !BOARD_SMK37                                /* (the SMK-37's LEDs are latched, no scan) */
    fm1__led_lines(0);                          /* (#236) the erase stops the LED scan for ~17 ms (the IRQs are off and its code */
#endif
    rc = FL_FAR(fl_erase4k_ram)(off, &took);    /* is in the flash): one column would stay lit at full duty and the rest dark, a */
    irq_restore(f);                             /* flash of the whole panel. Dark rows: the panel just drops out; the tick lights */
    snd_unhush(h);                              /* the rows again at its next pass */
    return rc;
}
static int st_prog(uint32_t off, const void *src, uint32_t n)
{
    if (!FL_STORE_OK(off, n))                   /* only inside the storage areas */
        return -8;
    return fl_write(off, src, n);
}
