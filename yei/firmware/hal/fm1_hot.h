/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* The heaviest voices' loops (J-PRO, J-CZ1) in RAM: .hot_text (app.ld), copied from the flash at start-up (src/main.c).
 * The two cores share one 16 KiB cache of the flash; with both rendering, two of these loops and the mix do not fit in it,
 * and where the linker happened to put them moved the load by points. YEI_HOT 0: in the flash, as before.
 * JE_FAR: from that RAM a plain call does not reach the flash (4 MiB away): by the function's address. */
#ifndef FM1_HOT_H
#define FM1_HOT_H
#ifndef YEI_HOT
#define YEI_HOT 1
#endif
#if FELUCCA_CPU2 && YEI_HOT
#define JE_HOT __attribute__((section(".hot_text"), noinline, flatten))   /* (its helpers inside it) */
#define JE_FAR(f) ({ __typeof__(&(f)) far_ = &(f); __asm__ volatile("" : "+r"(far_)); far_; })
#endif
#endif
