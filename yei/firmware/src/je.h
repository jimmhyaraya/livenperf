/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* The engines this firmware shares with LIVEnPERF (shared/engines at the repository's root, see its README.md), included
 * as #include JE_SRC(je_mini.c). In the Yei Edition's own repository, which is this folder alone, the copy its release
 * makes in firmware/shared_engines. The Yei keeps the laws of the sounds saved by its older versions: JE_OLD_LAW 1 */
#ifndef YEI_JE_H
#define YEI_JE_H
#define JE_OLD_LAW 1
#define JE_STR(x) #x
#if __has_include("../../../shared/engines/je_common.h")
#define JE_SRC(f) JE_STR(../../../shared/engines/f)
#else
#define JE_SRC(f) JE_STR(../shared_engines/f)
#endif
#endif
