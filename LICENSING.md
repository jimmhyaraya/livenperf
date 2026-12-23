# Felucca licensing

Felucca is free software. Its **code** is licensed under the GNU General Public License,
version 3 only (`GPL-3.0-only`, full text in `LICENSE`). Its **assets** are not part of
that licence: the panel image `docs/panel.jpg` and the drum sounds made by
`tools/gen_waves.py` (the Hügelton Sample Pack) are Copyright (C) 2026 Hügelton Instruments,
all rights reserved. Their licence terms will be published later. SLOOP's firmware does not contain the
Hügelton Sample Pack: its sampled drum kit is made of CC0 recordings (`assets/samples-cc0/KIT`). LIVEnPERF
(after 1.3) does not contain it either: the SLICE engine's built-in BREAK is arranged from the same CC0 kit, no
build step runs `gen_waves.py` (only a host test's input loop), and `tests/cc0_only.sh` checks both.

Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments

## What is code (GPL-3.0-only)

Every file in this tree that carries an `SPDX-License-Identifier: GPL-3.0-only` header (one source file
carries another: `shared/engines/je_dx7_core.c`, msfa, Apache-2.0, below; the firmware built with it is
GPL-3.0-only as a whole):

- the firmware: `firmware/` (app, HAL, update loader)
- the build script and tools: `build.sh`, `tools/`
- the web pages (installer, editor) and their tests: `web/` (not the Fukiai font, below)
- the host tests: `tests/`

You may use, study, change and share it under the GPL. If you distribute Felucca, or
firmware derived from it, you must also give your recipients its complete corresponding
source under the same licence. That includes devices that ship with modified Felucca
inside.

## Additional permission (GPL-3.0 section 7)

As an additional permission under GPL-3.0 section 7, you may combine Felucca, or a work
based on it, with the Felucca Assets (above), and convey the combination.
This is allowed even though the Felucca Assets are not licensed under the GPL, provided
that:

- you follow the GPL for every part that is not a Felucca Asset; and
- you follow the terms published for the assets.

The Felucca Assets are data (wavetables, icons, sample data). They are not program
code. A firmware image built from the GPL sources with replacement assets, or with no
assets, is entirely governed by the GPL.

## LIVEnPERF's icons

LIVEnPERF does not use Felucca's icon atlas. `assets/icons.png` holds LIVEnPERF's own 86 icons, drawn by
`tools/art/draw_icons.py` (same cell size, order and names as `assets/icons.json`). The atlas and its script are
Copyright (C) 2026 ARAMAR SpA and licensed under GPL-3.0-only, like the rest of the firmware.

## Third-party material

| What | Licence | Where |
| --- | --- | --- |
| Instrument and drum samples (Versilian Studios VSCO-2 CE, VCSL; Sonic Pi: SCRCH) | CC0 1.0 | `assets/samples-cc0/`, provenance in `ATTRIBUTION.txt` there |
| Optional hip-hop sample pack (from SLOOP 2.0): EPIANO = Greg Sullivan's Wurlitzer EP200 samples (<https://github.com/sfzinstruments/GregSullivan.E-Pianos>), processed; BASS, HORNS, STRINGS = VSCO-2 CE; UPRIGHT, VIBES = VCSL; SCRATCH = Sonic Pi sample set | EPIANO: CC BY 3.0 (<https://creativecommons.org/licenses/by/3.0/>); the rest: CC0 1.0 | `assets/hiphop-pack/`, credits in `CREDITS.txt` and `pack.json` there |
| Terminus font 8x16: the FM-1's screen up to 1.4 (Terminus Bold, ter-u16b, SLOOP 2.6), and the web editor's font (the regular ter-u16n; `tools/gen_webfont.py` makes it a TrueType font inlined in `web/editor.html`) | SIL OFL 1.1 | `assets/fonts/ter-u16b.bdf`, `assets/fonts/ter-u16n.bdf`, `assets/fonts/Terminus-LICENSE.txt` |
| LNP letter 8x16 and 16x32: the screen's letters since 2.0 (Spleen 8x16 / 16x32 2.3.0 by Frederic Cambus, the 4 and the Y redrawn, the 16x32 strokes thickened; `tools/gen_font.py`) | BSD 2-Clause | `assets/fonts/lnp-8x16.bdf`, `assets/fonts/lnp-16x32b.bdf`, `assets/fonts/Spleen-LICENSE.txt` |
| Fukiai icon font (Hügelton Instruments), web editor only | MIT | `web/fukiai.ttf`, `web/FUKIAI-LICENSE.txt` |
| VIBE FM SDK by Sven Trogus (zvenson) (<https://github.com/Vibe-FM-SDK/vibe-fm-sdk>, pinned af3ca4e): its headers and C sources (`vibe.h`, `vibe_gfx.h`, `vibe_dsp.h`, `sdk/src`) are compiled into the VIBE build only (`targets/vibe`, `tools/build_vibe.sh`); not in the FM-1 / SMK-37 firmware. "VIBE FM" is Sven Trogus's trademark: LIVEnPERF is "built with the VIBE FM SDK" | Apache-2.0 (NOTICE kept) | `targets/vibe/third-party/VIBE-FM-SDK-NOTICE.txt`, `VIBE-FM-SDK-LICENSE-Apache-2.0.txt` |
| Roboto Condensed (Google) and Archivo (The Archivo Project Authors): the VIBE build's display fonts, as glyph bitmaps in the SDK's `src/vibe_font.c` (`vg_text`); VIBE build only | SIL OFL 1.1 | `targets/vibe/third-party/VIBE-FM-SDK-LICENSE-FONTS-OFL-1.1.txt` |
| MAME's NEC uPD933 emulation (`src/devices/sound/upd933.cpp`) by Devin Acker: the oscillator arithmetic of J-CZ1 (PHASE) follows it, written anew | BSD 3-Clause | `shared/engines/je_cz1.c`; text in `LICENSES/BSD-3-Clause-MAME-upd933.txt` |
| Snoop37 by genkigenki (M. Geisler) (<https://github.com/genkigenki/sloop-fm1>, branch snoop37): the SMK-37 Pro board support (inputs, LCD wiring, pad LEDs, wheels, velocity, TRS MIDI OUT, flash map, packaging) | GPL-3.0 | `firmware/hal/smk_*.h`, `firmware/src/smk_*.h`, the SMK parts of `firmware/hal/fm1_lcd_hw.h`, `fm1_flash_map.h`, `tools/` |
| Jr-106 by Fabio Lopes Music (FLM Firmware Lab) (<https://github.com/fabiolopesmusic/Jr-106>): the J-106 engine's (ENGI_DCO) voice (its oscillator mix, filter, high-pass and VCA, from Jr-106's `eng_juno.c`, adapted to LIVEnPERF's parameters) and its chorus (from `juno_chorus.c`); the Juno-60 mode and the factory patches are not used. Its constants and curves are derived from Ultramaster KR-106 by Karl LaRocca and David Mansfield (<https://github.com/kayrockscreenprinting/ultramaster_kr106>, GPL-3.0) | GPL-3.0 | `shared/engines/je_106.c`, `je_106_chorus.h`, `je_106_tables.h`, `firmware/src/eng_dco.c` |
| klattsch by Tony Gies (<https://github.com/tgies/klattsch>): design reference for the VOICE (formant) engine; no code copied. Formant data from Klatt (1980) / Hillenbrand et al. (1995) | MIT (klattsch) | credit only |
| Mini-Ju08 by Stephane Schmitz (<https://github.com/eldontyrellcorp/Mini-Ju08>): the J-8 engine's voice, its tables and the patches its sounds come from, ported for the J Edition and shared with it | GPL-3.0-only | `shared/engines/je_j8.c`, `shared/engines/je_j8_tables.h`, `firmware/src/eng_ju8.c` |
| msfa by Google Inc. and Pascal Gauthier, from Dexed (<https://github.com/asb2m10/dexed>): the J-DX7 (FM6) engine's synthesis (SLOOP 2.4), ported to integer C for Felucca 1.0 by Leo Kuroshita (Dexed itself is GPL-3.0; only msfa is used; the FM6 factory patches are Felucca's own) | Apache-2.0 | `shared/engines/je_dx7_core.c`, `LICENSES/Apache-2.0-msfa.txt` |
| DaisySP (Electrosmith, Emilie Gillet) and Rings' sympathetic strings (Emilie Gillet): the PHYS engine's models (SLOOP 2.5, from Felucca 1.0, ported to fixed point by Leo Kuroshita) | MIT | `firmware/src/phys_dsp.c`, `firmware/src/phys_symp.c` (the notice is in each file) |
| JieLi AC79 SDK: `uboot.boot`, `cfg_tool.bin`, `eq_cfg_hw.bin` are read from your SDK checkout at build time and placed in the package; no SDK files are in this tree | Apache-2.0 | <https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK> |

## stagedsp

`lib/stagedsp` is Copyright (C) 2026 ARAMAR SpA and licensed under Apache-2.0 on its own (`lib/stagedsp/LICENSE`).
It is compiled into the VIBE and Linux builds only; a program built with it here is GPL-3.0-only as a whole. The files
that connect it to the firmware (`firmware/src/lnp_hq.h`, `hq_*.c`) are GPL-3.0-only.

## Contributions

Contributions are welcome under GPL-3.0-only. By submitting one, you agree that it may be
combined with the Felucca Assets under the section 7 permission above.

## Trademarks

"Felucca" and "Hügelton Instruments" are names of Hügelton Instruments.

"M-VAVE" and "FM-1" are trademarks of their respective owners. Felucca is independent
firmware that runs on FM-1 hardware. It is not affiliated with, endorsed by or supported
by those owners.

## Radio

Felucca never enables the Bluetooth / Wi-Fi radio of the hardware.
