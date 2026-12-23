/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* J-BEAT's numbers (je_beat.c): the designed sound of every drum and of the model kits, from Felucca's drum_voice.c as the
 * J Edition has it. BEAT_OWN, BEAT_K80 .. : what the host takes (je_beat.c) */
#if BEAT_OWN
/* designed sound per type: pitch (p16 = 16 x MIDI note) and its range, the main decay's tau at DECAY 0
 * (0.1 ms) and its span (octaves x 16 over DECAY 0..127), the designed DECAY TONE extra, the output gain
 * (Q12, evens the voices out by RMS) */
static const struct {
    int16_t p16, lo, hi;
    uint16_t tau0;
    uint8_t oct16, def[3];
    uint16_t gain;
} DV_DEF[DVT_COUNT] = {
    {502, 403, 664, 100, 75, {64, 64, 32}, 3225},        /* PUNCH  50 Hz (35..90), tau 10..250 ms */
    {533, 403, 664, 200, 69, {64, 64, 56}, 3222},        /* ROUND  56 Hz, tau 20..400 ms */
    {856, 744, 958, 300, 37, {64, 64, 80}, 4080},        /* SNARE  180 Hz (120..260), noise tau 30..150 ms */
    {1358, 1233, 1523, 200, 53, {64, 64, 64}, 8000},     /* CLAP   band 1.1 kHz (0.7..2), tail tau 20..200 ms */
    {893, 701, 1085, 60, 45, {64, 64, 64}, 9015},       /* HAT CL metal 205 Hz (103..410), tau 6..42 ms */
    {893, 701, 1085, 250, 63, {64, 64, 64}, 14040},      /* HAT OP tau 25..380 ms */
    {720, 502, 1190, 600, 53, {64, 64, 40}, 2384},       /* TOM    110 Hz (50..400 with the variants' range),
                                                          * tau 60..600 ms */
    {998, 806, 1190, 300, 53, {64, 64, 40}, 2638},       /* CONGA  300 Hz (150..600), tau 30..300 ms */
    {1139, 947, 1331, 20, 32, {64, 64, 64}, 5215},       /* RIM    500 Hz (250..1000), tau 2..8 ms */
    {1585, 1382, 1715, 30, 32, {64, 64, 64}, 5608},      /* CLAVE  2.5 kHz (1.2..4), tau 3..12 ms */
    {1161, 969, 1353, 300, 59, {64, 64, 64}, 2785},      /* BELL   540 Hz (270..1080), tail tau 30..400 ms */
    {1078, 886, 1270, 3000, 53, {64, 64, 64}, 7583},     /* CYM    metal 400 Hz, ring tau 0.3..3 s */
};
#endif
/* the metal source's ratios (Q12). Hats: the six-square cluster of the classic analog hats (205.3, 304.4,
 * 369.6, 522.7, 540, 800 Hz over 205.3); the cymbal: inharmonic, picked by ear */
static const uint16_t DV_METAL_R[7][6] = {
    {4096, 6073, 7374, 10428, 10774, 15961},
    {4096, 5800, 6560, 7530, 8810, 10650},
    /* the model kits' (a ratio 0: that square stands still, a constant the band-passes take away) */
    {4096, 5989, 10562, 14799, 0, 0},                    /* 10: four squares, 318 465 820 1149 Hz */
    {4096, 4203, 4368, 4836, 6059, 7486},                /* 55 hats: a high cluster, 8.0 .. 14.7 kHz */
    {4096, 12254, 17607, 21692, 25765, 43372},           /* 55 bell: 720 Hz .. 7.6 kHz, wide apart */
    {4096, 4695, 5646, 10855, 13031, 15117},             /* 77: two triads of pulses, 3.7 .. 13.5 kHz */
    {0, 0, 0, 0, 0, 0},                                  /* 66: none (its metal is noise through a narrow band) */
};

/* The model kits (80 10 66 55 77): every lane a kit's own voice, built on the runs above
 * with its own numbers. Per lane: the run, the designed pitch (p16; TUNE +-1 octave), the main decay's tau at
 * DECAY 0 (0.1 ms) and its span (octaves x 16 over DECAY 0..127), the output gain (Q12), then the run's own
 * numbers, v[] (p16 pitches and offsets, gains Q15, taus in 0.1 ms unless noted):
 *   KICK   v0 the sweep (p16, x TONE / 64, TONE above 64 adds up to 4 semitones), v1 its tau, v2 an attack
 *          sweep above it (tau 1.5 ms), v3 v4 the 2nd and 3rd harmonics, v5 the click's pitch (0: none), v6 its
 *          level, v7 the drive (Q12, x (SNAP + 64) / 128, at least x1), v8 a rise (tau; 0: none), v9 a hold (blocks)
 *   SNARE  v0 the 2nd shell sine's ratio - 1 (x 256), v1 the glide (p16), v2 its tau, v3 the shell's tau
 *          (x 1/64 of the noise's), v4 the 2nd sine's level, v5 the shell's level, v6 the noise band (p16, TONE
 *          +-8 semitones), v7 its damping (Q12), v8 the spike's tau, v9 the spike, v10 the noise (x SNAP / 64),
 *          v11 high-passed noise on the spike, v12 its corner (p16)
 *   CLAP   v1 the band's damping (its centre: the pitch, TONE +-8 semitones), v2 the bright noise's corner, v3 its
 *          level (x TONE / 64), v4 the tail, v5 the teeth, v6 a tooth's tau, v7 the teeth's spacing (samples,
 *          x 0.5 .. 1.5 with SNAP), v8 how many
 *   HATS   v0 the band (p16, TONE +-8 semitones), v1 its damping, v2 the high-pass (p16, TONE +-12 semitones), v3
 *          the sizzle's corner,
 *          v4 the sizzle (Q12, x SNAP / 64; SNAP above 64 adds up to x1), v5 the metal source's level, v6 white
 *          noise's, v7 the rise, v8 the source's ratios (DV_METAL_R)
 *   CYM    v0 v1 the high band and its damping, v2 v3 the low band, v4 the high band's share (x TONE / 64), v5 the
 *          strike (x SNAP / 64), v6 its tau (ms), v7 v8 the metal source's and noise's levels, v9 the ratios
 *   TOM    v0 the bend (p16, x SNAP / 64; SNAP above 64 adds up to 4 semitones), v1 the stick's tau, v2 its
 *          low-pass (p16), v3 the stick (low noise), v4 the slap (high noise), both x TONE / 64, v5 a soft clip
 *          (Q12, 0: none; TONE above 64 drives it up to x1 more)
 *   RIM    v0 the 2nd sine (p16 from the 1st), v1 v2 their levels (the 2nd x TONE / 64), v3 the drive (Q12, as
 *          the kick's)
 *   BELL   v0 the 2nd square (p16 from the 1st), v1 the band (p16 from the 1st, TONE +-8 semitones), v2 its
 *          damping, v3 the strike (Q14, x SNAP / 64), v4 its tau, v5 the squares themselves (x TONE / 64) */
typedef struct {
    uint8_t run, oct16;
    int16_t p16;
    uint16_t tau0, gain;
    int16_t v[13];
} dv_kit_t;
/* the model kits this host has, and each one's accent: + (x / 16384) per accent step (75: +4 dB at full, as Felucca's own) */
static const uint8_t DV_KIT_ACC[DV_NKIT] = {
#if BEAT_K80
    120,  /* 80 */
#endif
#if BEAT_K10
    45,   /* 10 */
#endif
#if BEAT_K66
    100,  /* 66 */
#endif
#if BEAT_K55
    40,   /* 55 */
#endif
#if BEAT_K77
    40,   /* 77 */
#endif
#if BEAT_KMIX
    80,   /* DEEP */
#endif
#if BEAT_KMIX
    60,   /* TIGHT */
#endif
#if BEAT_KMIX
    70,   /* PERC */
#endif
};
static const dv_kit_t DV_KIT[DV_NKIT][DV_NLANE] = {
#if BEAT_K80
    {   /* 80 */
        /* deep sine, a small drop, long decay */
        {DVT_PUNCH, 64, 499, 198, 3124, {26, 150, 0, 300, 0, 0, 0, 4096, 12, 0, 0, 0, 0}},
        /* shells 173 / 336 Hz, noise 2.7 .. 7 kHz, tau 30 ms */
        {DVT_SNARE, 40, 845, 125, 5690, {241, 0, 100, 53, 32767, 11000, 1678, 6827, 30, 0, 28000, 0, 1828}},
        /* band 1 kHz, 3 teeth 10 ms, tail 90 ms */
        {DVT_CLAP, 48, 1331, 316, 13485, {0, 4096, 1678, 0, 2000, 30000, 35, 441, 3, 0, 0, 0, 0}},
        /* six squares, band 7.1 kHz, tau 16 ms */
        {DVT_HATC, 45, 893, 60, 9017, {1874, 5120, 2020, 2042, 7209, 32767, 0, 3, 0, 0, 0, 0, 0}},
        /* tau 75 ms */
        {DVT_HATO, 63, 893, 253, 13955, {1874, 5120, 1934, 2042, 1147, 32767, 0, 3, 0, 0, 0, 0, 0}},
        /* mid tom 139 Hz, tau 58 ms, a little bend */
        {DVT_TOM, 53, 785, 182, 4055, {8, 100, 1302, 1200, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
        /* 455 + 1667 Hz into a hard clip */
        {DVT_RIM, 32, 1113, 12, 4599, {360, 12000, 30000, 32000, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
        /* squares 540 / 800 Hz, band 860 Hz */
        {DVT_BELL, 50, 1161, 252, 2697, {109, 129, 3413, 30000, 45, 0, 0, 0, 0, 0, 0, 0, 0}},
    },
#endif
#if BEAT_K10
    {   /* 10 */
        /* 62 Hz swept from 90, tau 190 ms */
        {DVT_PUNCH, 60, 561, 464, 2239, {103, 180, 0, 0, 0, 1233, 2600, 4096, 0, 0, 0, 0, 0}},
        /* one shell 185 Hz swept from 280, noise tau 100 ms */
        {DVT_SNARE, 40, 864, 418, 3710, {0, 115, 160, 77, 0, 9000, 1828, 8192, 30, 0, 32767, 0, 1828}},
        /* 3 claps 28 ms apart, a 0.7 s tail */
        {DVT_CLAP, 30, 1678, 3636, 2932, {0, 9102, 1715, 8000, 17000, 30000, 100, 1235, 3, 0, 0, 0, 0}},
        /* four squares, band 7.2 kHz, tau 80 ms */
        {DVT_HATC, 45, 1014, 300, 6315, {1900, 3277, 1444, 2042, 0, 19661, 0, 3, 2, 0, 0, 0, 0}},
        /* tau 0.7 s */
        {DVT_HATO, 63, 1014, 1516, 5167, {1900, 3277, 1444, 2042, 0, 19661, 0, 3, 2, 0, 0, 0, 0}},
        /* (stand-in) a body of the kit: 120 Hz bent down from 160 */
        {DVT_TOM, 53, 744, 377, 2858, {80, 30, 1444, 1500, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
        /* (stand-in) a short shell click, 740 Hz */
        {DVT_RIM, 32, 1248, 25, 5868, {254, 22000, 9000, 8192, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
        /* the cymbal: band 4.2 kHz, 60 ms + 0.9 s */
        {DVT_CYM, 53, 1014, 3773, 10841, {1766, 3413, 1729, 3413, 16384, 20000, 60, 19661, 0, 2, 0, 0, 0}},
    },
#endif
#if BEAT_K66
    {   /* 66 */
        /* 64 Hz, a slow rise, tau 58 ms */
        {DVT_PUNCH, 64, 570, 119, 4353, {0, 100, 0, 0, 0, 0, 0, 4096, 40, 0, 0, 0, 0}},
        /* shells 280 / 397 Hz, bright noise, tau 14 ms */
        {DVT_SNARE, 40, 979, 54, 10633, {107, 0, 100, 120, 6000, 1200, 1907, 8192, 30, 16000, 32767, 32767, 1828}},
        /* (stand-in) the snare noise struck 3 times */
        {DVT_CLAP, 48, 1777, 210, 7505, {0, 6827, 1870, 0, 6000, 30000, 50, 400, 3, 0, 0, 0, 0}},
        /* noise through a narrow band at 8 kHz, tau 52 ms */
        {DVT_HATC, 45, 1907, 225, 4594, {1907, 1024, 1870, 2042, 0, 0, 7000, 3, 6, 0, 0, 0, 0}},
        /* tau 78 ms */
        {DVT_HATO, 63, 1907, 197, 6084, {1907, 1024, 1870, 2042, 0, 0, 7000, 3, 6, 0, 0, 0, 0}},
        /* a low conga 157 Hz, tau 30 ms */
        {DVT_CONGA, 53, 819, 94, 5803, {0, 50, 1523, 0, 1500, 0, 0, 0, 0, 0, 0, 0, 0}},
        /* 1.5 kHz, tau 2.7 ms */
        {DVT_RIM, 32, 1441, 13, 8636, {304, 26000, 1000, 4096, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
        /* sines 830 / 613 Hz, tau 14 ms */
        {DVT_RIM, 40, 1280, 60, 3629, {-84, 30000, 7500, 4096, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
    },
#endif
#if BEAT_K55
    {   /* 55 */
        /* 55 Hz dropping from 100, tau 45 ms */
        {DVT_PUNCH, 60, 531, 103, 4388, {163, 120, 0, 1600, 0, 1444, 1500, 6000, 0, 0, 0, 0, 0}},
        /* 245 Hz, noise 4.2 .. 7.6 kHz, tau 22 ms */
        {DVT_SNARE, 40, 942, 92, 5087, {0, 26, 180, 64, 0, 9000, 1809, 4096, 100, 32767, 32000, 0, 1828}},
        /* (stand-in) the snare noise struck 3 times */
        {DVT_CLAP, 48, 1809, 175, 6050, {0, 5120, 1870, 0, 6000, 30000, 50, 360, 3, 0, 0, 0, 0}},
        /* a cluster 8 .. 14.7 kHz + noise, tau 25 ms */
        {DVT_HATC, 45, 1909, 94, 2473, {1996, 5120, 1940, 2042, 4000, 11469, 18022, 3, 3, 0, 0, 0, 0}},
        /* tau 125 ms */
        {DVT_HATO, 63, 1909, 354, 1662, {1996, 5120, 1940, 2042, 4000, 11469, 18022, 3, 3, 0, 0, 0, 0}},
        /* a low tom 150 Hz, tau 57 ms */
        {DVT_TOM, 53, 824, 179, 4091, {21, 600, 1523, 9000, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
        /* 500 + 1467 Hz, tau 2 ms */
        {DVT_RIM, 32, 1139, 10, 5884, {435, 22000, 22000, 24576, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
        /* a wide cluster 0.7 .. 7.6 kHz, tau 34 ms */
        {DVT_CYM, 50, 1240, 114, 13203, {1701, 4096, 1550, 4096, 22000, 20000, 30, 19661, 8192, 4, 0, 0, 0}},
    },
#endif
#if BEAT_K77
    {   /* 77 */
        /* 66 Hz, a swell, tau 140 ms */
        {DVT_PUNCH, 60, 579, 337, 2590, {26, 450, 0, 1500, 520, 1478, 1800, 4096, 30, 0, 0, 0, 0}},
        /* 226 Hz, noise 1.2 .. 8 kHz, 2.5 + 60 ms */
        {DVT_SNARE, 40, 919, 251, 4125, {0, 0, 100, 37, 0, 20000, 1585, 10240, 25, 32767, 14000, 0, 1828}},
        /* 8 claps 7 ms apart, a tail */
        {DVT_CLAP, 48, 1393, 281, 8368, {0, 6302, 1585, 1500, 8000, 30000, 52, 322, 6, 0, 0, 0, 0}},
        /* six pulses 3.7 .. 13.5 kHz, tau 80 ms */
        {DVT_HATC, 45, 1690, 300, 3359, {1828, 8192, 1596, 2042, 0, 29491, 0, 3, 5, 0, 0, 0, 0}},
        /* tau 0.47 s */
        {DVT_HATO, 63, 1690, 1188, 2748, {1828, 8192, 1596, 2042, 0, 29491, 0, 3, 5, 0, 0, 0, 0}},
        /* tom 140 Hz bent 7.5 %, tau 120 ms */
        {DVT_TOM, 53, 797, 377, 2858, {20, 180, 1523, 2500, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
        /* claves 2350 / 3180 Hz, tau 30 ms */
        {DVT_CLAVE, 32, 1568, 149, 2131, {84, 28000, 10000, 6348, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
        /* the cymbal: 34 ms + 0.3 s */
        {DVT_CYM, 53, 1690, 1100, 7582, {1969, 5120, 1748, 5120, 24000, 16000, 34, 24576, 6554, 5, 0, 0, 0}},
    },
#endif
#if BEAT_KMIX
    {   /* DEEP (1.5.6): the pieces of 77 80 77 80 80 77 80 10 */
        /* 77's kick 2 semitones down (66 -> 59 Hz), the swell, tau 140 ms */
        {DVT_PUNCH, 60, 547, 337, 2590, {26, 450, 0, 1500, 520, 1478, 1800, 4096, 30, 0, 0, 0, 0}},
        /* 80's snare: shells 173 / 336 Hz, noise 2.7 .. 7 kHz */
        {DVT_SNARE, 40, 845, 125, 5690, {241, 0, 100, 53, 32767, 11000, 1678, 6827, 30, 0, 28000, 0, 1828}},
        /* 77's claps: 8 claps 7 ms apart, a tail */
        {DVT_CLAP, 48, 1393, 281, 8368, {0, 6302, 1585, 1500, 8000, 30000, 52, 322, 6, 0, 0, 0, 0}},
        /* 80's hats: six squares, band 7.1 kHz */
        {DVT_HATC, 45, 893, 60, 9017, {1874, 5120, 2020, 2042, 7209, 32767, 0, 3, 0, 0, 0, 0, 0}},
        {DVT_HATO, 63, 893, 253, 13955, {1874, 5120, 1934, 2042, 1147, 32767, 0, 3, 0, 0, 0, 0, 0}},
        /* 77's tom 140 Hz bent 7.5 % */
        {DVT_TOM, 53, 797, 377, 2858, {20, 180, 1523, 2500, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
        /* 80's rim: 455 + 1667 Hz into a hard clip */
        {DVT_RIM, 32, 1113, 12, 4599, {360, 12000, 30000, 32000, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
        /* 10's cymbal: band 4.2 kHz, 60 ms + 0.9 s */
        {DVT_CYM, 53, 1014, 3773, 10841, {1766, 3413, 1729, 3413, 16384, 20000, 60, 19661, 0, 2, 0, 0, 0}},
    },
#endif
#if BEAT_KMIX
    {   /* TIGHT (1.5.6): the pieces of 55 66 80 55 55 55 66 80 */
        /* 55's kick: 55 Hz dropping from 100, tau 45 ms */
        {DVT_PUNCH, 60, 531, 103, 4388, {163, 120, 0, 1600, 0, 1444, 1500, 6000, 0, 0, 0, 0, 0}},
        /* 66's snare: shells 280 / 397 Hz, bright noise, tau 14 ms */
        {DVT_SNARE, 40, 979, 54, 10633, {107, 0, 100, 120, 6000, 1200, 1907, 8192, 30, 16000, 32767, 32767, 1828}},
        /* 80's clap: band 1 kHz, 3 teeth 10 ms, tail 90 ms */
        {DVT_CLAP, 48, 1331, 316, 13485, {0, 4096, 1678, 0, 2000, 30000, 35, 441, 3, 0, 0, 0, 0}},
        /* 55's hats: a cluster 8 .. 14.7 kHz + noise */
        {DVT_HATC, 45, 1909, 94, 2473, {1996, 5120, 1940, 2042, 4000, 11469, 18022, 3, 3, 0, 0, 0, 0}},
        {DVT_HATO, 63, 1909, 354, 1662, {1996, 5120, 1940, 2042, 4000, 11469, 18022, 3, 3, 0, 0, 0, 0}},
        /* 55's low tom 150 Hz */
        {DVT_TOM, 53, 824, 179, 4091, {21, 600, 1523, 9000, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
        /* 66's rim: 1.5 kHz, tau 2.7 ms */
        {DVT_RIM, 32, 1441, 13, 8636, {304, 26000, 1000, 4096, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
        /* 80's bell: squares 540 / 800 Hz, band 860 Hz */
        {DVT_BELL, 50, 1161, 252, 2697, {109, 129, 3413, 30000, 45, 0, 0, 0, 0, 0, 0, 0, 0}},
    },
#endif
#if BEAT_KMIX
    {   /* PERC (1.5.6): the pieces of 10 77 77 66 66 66 77 66 */
        /* 10's kick: 62 Hz swept from 90, tau 190 ms */
        {DVT_PUNCH, 60, 561, 464, 2239, {103, 180, 0, 0, 0, 1233, 2600, 4096, 0, 0, 0, 0, 0}},
        /* 77's snare: 226 Hz, noise 1.2 .. 8 kHz */
        {DVT_SNARE, 40, 919, 251, 4125, {0, 0, 100, 37, 0, 20000, 1585, 10240, 25, 32767, 14000, 0, 1828}},
        /* 77's claps */
        {DVT_CLAP, 48, 1393, 281, 8368, {0, 6302, 1585, 1500, 8000, 30000, 52, 322, 6, 0, 0, 0, 0}},
        /* 66's hats: noise through a narrow band at 8 kHz */
        {DVT_HATC, 45, 1907, 225, 4594, {1907, 1024, 1870, 2042, 0, 0, 7000, 3, 6, 0, 0, 0, 0}},
        {DVT_HATO, 63, 1907, 197, 6084, {1907, 1024, 1870, 2042, 0, 0, 7000, 3, 6, 0, 0, 0, 0}},
        /* 66's low conga 157 Hz on TOM */
        {DVT_CONGA, 53, 819, 94, 5803, {0, 50, 1523, 0, 1500, 0, 0, 0, 0, 0, 0, 0, 0}},
        /* 77's claves on RIM: 2350 / 3180 Hz */
        {DVT_CLAVE, 32, 1568, 149, 2131, {84, 28000, 10000, 6348, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
        /* 66's bell: sines 830 / 613 Hz */
        {DVT_RIM, 40, 1280, 60, 3629, {-84, 30000, 7500, 4096, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
    },
#endif
};
