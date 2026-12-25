/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.0: the SMK-37 build of the host harness (tests/hostsim.c, tests/editor_host.c with -DBOARD_SMK37=1).
 * The SMK's own input HAL (firmware/hal/smk_input.h) is included as the firmware does, so the SMK firmware's code
 * (lnp_smk.c, seq.c's velocity, the pads, the wheels) builds on the host from the same sources. Its registers are
 * a few low addresses (timers, SPI, ADC, GPIO); the host maps RAM there before main, so a read of a register is
 * harmless. fm1_ticks and fm1_delay_ms are the harness's own (tests/editor_host.c, tests/hostsim.c), as on the FM-1.
 * The tests drive fm1_in directly (notes, buttons, key_vel, pads, faders), as the FM-1 build drives its own. */
#pragma once
#include <sys/mman.h>
#include <stdio.h>
#include <stdlib.h>
#define SMK_HOST_REG_LO 0x10000u
#define SMK_HOST_REG_HI 0x60000u
static void smk_host_regs(void) __attribute__((constructor));
static void smk_host_regs(void)
{
    void *p = mmap((void *)(uintptr_t)SMK_HOST_REG_LO, SMK_HOST_REG_HI - SMK_HOST_REG_LO, PROT_READ | PROT_WRITE,
                   MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
    if (p != (void *)(uintptr_t)SMK_HOST_REG_LO) {
        fprintf(stderr, "smk_host_hw: cannot map the SMK's registers at 0x%x (vm.mmap_min_addr?)\n", SMK_HOST_REG_LO);
        exit(2);
    }
}
/* the HAL's interrupt masks and barriers (cli, sti, csync: the AC791N's) assemble to nothing on the host: one thread */
__asm__(".macro cli\n.endm\n.macro sti\n.endm\n.macro csync\n.endm\n");
/* the HAL's busy waits (fm1_time.h) would spin on a timer nobody advances: the host's own, as the FM-1 build's */
#define fm1_delay_ms smk_hw_delay_ms
#define fm1_delay_us smk_hw_delay_us
#define fm1_ticks smk_hw_ticks
#include "../firmware/hal/smk_input.h"
#undef fm1_delay_ms
#undef fm1_delay_us
#undef fm1_ticks
static uint32_t fm1_ticks(void) { return fm1_ms * 1000u * FM1_TICKS_PER_US; }
#define SMK_HOST 1
/* the pads' colours (lcd.c padled_set on the SMK, through smk_padlight.h): kept for the tests to read */
static uint8_t host_padled[SMK_NPAD][3];
static void padled_set(uint32_t pad, uint8_t r, uint8_t g, uint8_t b)
{
    if (pad < SMK_NPAD)
        host_padled[pad][0] = r, host_padled[pad][1] = g, host_padled[pad][2] = b;
}
