/* SPDX-License-Identifier: GPL-3.0-only */
/* The flash parts the firmware knows, by board: the JEDEC ids (0x9F). Same size (1 MiB), the same plain SPI NOR commands
 * (0x03/0x0B read, 0x02 program, 0x20 4 KiB erase, 0x05/0x35 status, 0x06 write enable).
 * FM-1:
 *   0x856014  Puya P25Q80, the FM-1 as first sold
 *   0xB36014  UC25HQ80, FM-1 units sold from late 2026 (mostly AliExpress)
 * SMK-37 Pro and Elite (LIVEnPERF, BOARD_SMK37, both models; DevOps 2026-12-06), none tied to a model:
 *   0xEB6014  the part Snoop37 read on one SMK-37 Pro (2026-10-09, over mask-ROM UBOOT)
 *   0x856014  Puya P25Q80, accepted by Snoop37 on both models (not measured on an SMK yet)
 *   0xB36014  UC25HQ80, the FM-1's second part: M-Vave changed supplier once on the same chip, the driver knows it
 * Any other id: the flash is left alone (saves stay in RAM, the update loader refuses). */
#pragma once
#include "fm1_cc.h"
#ifndef FL_JEDEC_OK
#if BOARD_SMK37
#define FL_JEDEC_OK(id) ((id) == 0xEB6014u || (id) == 0x856014u || (id) == 0xB36014u)
#else
#define FL_JEDEC_OK(id) ((id) == 0x856014u || (id) == 0xB36014u)
#endif
#endif
