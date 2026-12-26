# Licensing

## LIVEnPERF Yei Edition

**LIVEnPERF Yei Edition** is by Jimmhy Araya: Copyright (C) 2026 Jimmhy Araya, licensed under **GPL-3.0-only**
(full text in [LICENSE](LICENSE)). It is a modified version of Jr-106 (FLM Firmware Lab, Fabio Lopes Music), which is
built on Felucca (Hügelton Instruments) and on the Ultramaster KR-106; every notice of theirs below is kept as it was.
What the Yei Edition changed and added, with the date and where each part comes from (GPL-3.0 section 5(a)):
[UPSTREAM-YEI.txt](UPSTREAM-YEI.txt); in the sources each change is marked "Yei Edition".

| Component | Licence | Where |
| --- | --- | --- |
| The Yei Edition's own files: the panel framework and panels (`firmware/src/yei_*.c`, `yei_*.h`), the preset store (`yei_store.c`, `editor_yei.c`), the engines written for it (DUAL `eng_dual.c`, OBX `eng_obx.c`; `eng_tone.c`, which plays WHEEL as J-B3), J-DX7's patches and presets (`yei_dx7_patches.h`, `tools/yei_dx7_sounds.py`), the splash (`lnp_splash.h`), the Yei editor (`web/yei-editor/`), the browser emulator (`web/emu-yei/`), their tools and tests (`tools/gen_yei_*.py`, `tools/gen_lnp_splash.py`, `tests/yei_*`) | GPL-3.0-only, (C) 2026 Jimmhy Araya | [LICENSE](LICENSE) |
| LADDER and POLYMOD (`firmware/src/eng_ladder.c`, `eng_polymod.c`), the COMBO tone (in `shared/engines/je_organ_tables.h`): from LIVEnPERF | GPL-3.0-only, (C) 2026 Jimmhy Araya | [LICENSE](LICENSE) |
| `firmware/engines/src/eng_wheel.c`: Felucca-Engines' WHEEL (MIT, its notice kept) with the Yei Edition's COMBO additions (GPL-3.0-only); distributed here as GPL-3.0-only | GPL-3.0-only AND MIT | [LICENSE](LICENSE), [LICENSES/MIT-Felucca-Engines.txt](LICENSES/MIT-Felucca-Engines.txt) |
| J-CZ1's engine (0.6: `shared/engines/je_cz1.c`, `je_cz1_tables.h`, one copy for this firmware and LIVEnPERF, `tools/gen_cz_tables.py`), written for the Yei Edition; its oscillator (the transfer functions, the resonance windows, the volume law, ring and noise modulation) follows the phase-distortion chip's arithmetic as documented by MAME's `src/devices/sound/upd933.cpp` by Devin Acker (<https://github.com/mamedev/mame>), re-written for fixed point (no MAME file is in this tree) | GPL-3.0-only, (C) 2026 Jimmhy Araya; the parts after MAME: BSD-3-Clause, notice kept | [LICENSE](LICENSE), [LICENSES/BSD-3-Clause-MAME-upd933.txt](LICENSES/BSD-3-Clause-MAME-upd933.txt) |
| The LIVEnPERF splash and hub images (`tools/art/lnp-splash-240.png`, `docs/fmhub.png`): the project's own artwork | GPL-3.0-only, (C) 2026 Jimmhy Araya | [LICENSE](LICENSE) |
| J-8's voice (`shared/engines/je_j8.c`, `je_j8_tables.h`, `firmware/src/eng_ju8.c`, `ju8_presets.h`, `tools/gen_ju8_tables.py`, `tools/gen_j8_presets.py`): a port of the voice engine, the tables and the 64 patches of [Mini-Ju08](https://github.com/eldontyrellcorp/Mini-Ju08) by Stephane Schmitz (`firmware/src/ju_dsp.c`, `ju_presets.h`, `tools/gen_ju_tables.py`), with the Yei Edition's changes (dated in [UPSTREAM-YEI.txt](UPSTREAM-YEI.txt)) | GPL-3.0-only, (C) 2026 Stephane Schmitz, (C) 2026 Jimmhy Araya | [LICENSE](LICENSE) |
| Changes to Jr-106's and Felucca's files (marked "Yei Edition") | GPL-3.0-only, like the files they change | [LICENSE](LICENSE) |

Product and model names of other makers that appear in upstream documents are trademarks of their owners; the
LIVEnPERF Yei Edition is not affiliated with them or endorsed by them.

## Jr-106

Jr-106 (Copyright (C) 2026 Fabio Lopes Music, FLM Firmware Lab) is licensed under **GPL-3.0-only**, like Felucca, which it is built on.
Its own files (`firmware/src/eng_juno.c`, the shared `je_106.c`, `je_106_chorus.h`, `je_106_tables.h`, `juno_patches.h`, `jr106.c`,
`tools/gen_jr_logo.py`) are GPL-3.0-only; they derive from the Ultramaster KR-106 (GPL-3.0, Karl LaRocca and
David Mansfield). The SMK-37 port (M. Geisler, genkigenki) is GPL-3.0-only.

| Component | Licence | Text |
| --- | --- | --- |
| Jr-106's files | GPL-3.0-only | [LICENSE](LICENSE) |
| Rajdhani Bold (screen text) | SIL OFL 1.1 | [LICENSES/OFL-Rajdhani.txt](LICENSES/OFL-Rajdhani.txt) |
| Barlow Condensed (the controls' names) | SIL OFL 1.1 | [LICENSES/OFL-BarlowCondensed.txt](LICENSES/OFL-BarlowCondensed.txt) |
| Saira Extra Condensed (the numbers in the knobs, the status bar) | SIL OFL 1.1 | [LICENSES/OFL-SairaExtraCondensed.txt](LICENSES/OFL-SairaExtraCondensed.txt) |
| Unbounded (logo) | SIL OFL 1.1 | [LICENSES/OFL-Unbounded.txt](LICENSES/OFL-Unbounded.txt) |
| Mr Dafoe (the "Yei" signature of the synth screen) | SIL OFL 1.1 | [LICENSES/OFL-MrDafoe.txt](LICENSES/OFL-MrDafoe.txt) |

Every Felucca component below keeps its own licence. What Jr-106 changed in Felucca: [NOTICE-JR106.md](NOTICE-JR106.md).

## Felucca

Felucca is free software, licensed under the GNU General Public License, version 3 only
(`GPL-3.0-only`, full text in `LICENSE`). That covers the code and its own assets. A few
bundled or ported parts keep their own licences; they are listed below, and their licence
texts are in `LICENSES/`.

Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments

## What is GPL-3.0-only

Every file in this tree that carries an `SPDX-License-Identifier: GPL-3.0-only` header:

- the firmware: `firmware/` (app, HAL, update loader; not `firmware/engines/`, MIT: below)
- the build script and tools: `build.sh`, `tools/`
- the web pages (installer, editor, the browser emulator `web/emu/`) and their tests: `web/` (not the Fukiai and DotGothic16 fonts, below)
- the host tests: `tests/`

Three source files are ports and keep the licence of their originals:
`firmware/src/phys_dsp.c` (DaisySP, MIT), `firmware/src/phys_symp.c` (Rings, MIT) and
`shared/engines/je_dx7_core.c` (msfa, Apache-2.0; `firmware/src/fm6_core.c` in the builds that are not the Yei's). The firmware built with them is GPL-3.0-only as
a whole.

Five engines and the code they share are under the MIT licence, not the GPL. They are
Hügelton Instruments' own work and live in their own repository, Felucca-Engines
(<https://github.com/hugelton/Felucca-Engines>), included here as the git submodule
`firmware/engines/`: the ANALOG, LOFI, TRIO, WHEEL and NOISE engines (`eng_analog.c`,
`eng_lofi.c`, `eng_trio.c`, `eng_wheel.c`, `eng_noise.c`) (LIVEnPERF Yei Edition: in this tree `eng_wheel.c` also
holds GPL-3.0-only COMBO presets and plays `shared/engines/je_organ.c`, WHEEL's code and the COMBO tones, both
distributed as GPL-3.0-only with its MIT notice kept; see the top of this file), the engine interface
(`felucca_engine.h`), the shared DSP helpers (`dsp.c`) and the generator of their tables
(`SPDX-License-Identifier: MIT`, `firmware/engines/LICENSE`, also
`LICENSES/MIT-Felucca-Engines.txt`). The firmware built with them is GPL-3.0-only as a whole.
Felucca's complete source includes that submodule: clone with `--recurse-submodules`, and
give it along with the rest when you share the source. Each release also offers
`felucca-X.Y.Z-source.tar.gz`, the whole source with the submodule's files in it (GitHub's
own source archives leave the submodule empty).

You may use, study, change and share Felucca under the GPL. If you distribute Felucca, or
firmware derived from it, you must also give your recipients its complete corresponding
source under the same licence. That includes devices that ship with modified Felucca inside.

## Hügelton Instruments' own work

All by Hügelton Instruments (Leo Kuroshita), in this tree:

| What | Licence | Where |
| --- | --- | --- |
| Felucca: firmware, tools, web pages, tests | GPL-3.0-only | `LICENSE` |
| The PHASE engine's waveforms: a C port of the oscillator of CrispyZebra (<https://github.com/hugelton/CrispyZebra>) | GPL-3.0 | `firmware/src/eng_phase.c` |
| The DRUM voices and kit | GPL-3.0-only | `shared/engines/je_beat.c` (its KIT STD), `firmware/src/eng_drum.c` |
| The Hügelton Sample Pack: Felucca's drum sounds, made by `tools/gen_waves.py`, from which the SLICE engine's BREAK is built (not CC0) | GPL-3.0-only | `tools/gen_waves.py` |
| The controls picture | GPL-3.0-only | `docs/controls.jpg` |
| The Fukiai icon font (<https://github.com/hugelton/Fukiai>): the firmware's icons (rasterised at build time by `tools/gen_aa_icons.py`) and the web editor's | MIT | `web/fukiai.ttf`, `LICENSES/MIT-Fukiai.txt`, `web/FUKIAI-LICENSE.txt` |
| The ANALOG, LOFI, TRIO, WHEEL and NOISE engines, the engine interface and the shared DSP helpers: Felucca-Engines (<https://github.com/hugelton/Felucca-Engines>) | MIT | `firmware/engines/`, `LICENSES/MIT-Felucca-Engines.txt` |

## Third-party material

| What | Licence | Where |
| --- | --- | --- |
| Inter Tight font by The Inter Project Authors: the UI text, rasterised into the firmware at build time (`tools/gen_aa_font.py`; the generated tables are not offered as a font, and the font declares no Reserved Font Name) | SIL OFL 1.1 | `assets/fonts/InterTight[wght].ttf`, `LICENSES/OFL-InterTight.txt` (also `assets/fonts/OFL.txt`) |
| Instrument samples (Versilian Studios VSCO-2 Community Edition, VCSL): the SAMPLE sets, also the SLICE engine's PIANO (the PIANO set's middle C) | CC0 1.0 | `assets/samples-cc0/`, provenance in `ATTRIBUTION.txt` there |
| DaisySP by Electrosmith, Corp and Emilie Gillet (<https://github.com/electro-smith/DaisySP>): the PHYS engine's modal and string models and the resonator, ported to fixed point | MIT | `firmware/src/phys_dsp.c`, `LICENSES/MIT-DaisySP.txt` |
| Rings by Emilie Gillet (<https://github.com/pichenettes/eurorack>): the PHYS engine's sympathetic strings, ported to fixed point | MIT | `firmware/src/phys_symp.c`, `LICENSES/MIT-Rings.txt` |
| msfa by Google Inc. and Pascal Gauthier, from Dexed (<https://github.com/asb2m10/dexed>): the FM6 engine's synthesis, ported to integer C (Dexed itself is GPL-3.0; only msfa is used; the FM6 factory patches are Felucca's own; the Yei Edition's J-DX7 has its own 64 patches and presets, `tools/gen_yei_dx7.py`, GPL-3.0-only: no ROM or cartridge voice of any instrument) | Apache-2.0 | `shared/engines/je_dx7_core.c`, `firmware/src/fm6_core.c`, `LICENSES/Apache-2.0-msfa.txt` |
| klattsch by Tony Gies (<https://github.com/tgies/klattsch>): design reference for the VOICE engine; no code copied. Formant data from Klatt (1980) / Hillenbrand et al. (1995) | MIT (klattsch) | credit only |
| X0X by charlesvestal (<https://github.com/charlesvestal/fm1-x0x>), a Felucca fork: the design of the browser emulator (the worklet, the device clock driven by its audio, the exports); its files credit it in their headers | GPL-3.0 | `web/emu/` |
| The second core: its start, mailbox and guards from X0X by charlesvestal (<https://github.com/charlesvestal/fm1-x0x>, with the dual-core findings of Melodee by keremimo, <https://github.com/keremimo/melodee>); its audio split, measurements and hardening after Jangada by zednaked (<https://github.com/zednaked/jangada>); each credited in its files | GPL-3.0 | `firmware/hal/fm1_cpu1.{h,S}`, `firmware/src/fx.c`, `tests/c1_host.h`, `tests/dualcore_test.c` |
| DotGothic16 font by The DotGothic16 Project Authors (<https://github.com/fontworks-fonts/DotGothic16>): the browser emulator's knob labels, served with its page (cut to printable ASCII; the font declares no Reserved Font Name) | SIL OFL 1.1 | `web/emu/fonts/DotGothic16-subset.woff`, `LICENSES/OFL-DotGothic16.txt` (also `web/emu/fonts/OFL.txt`) |
| JieLi AC79 SDK by JieLi Technology: three of its files go into every `.fwsc` package (below); none are in this tree | Apache-2.0 | `LICENSES/Apache-2.0.txt` |

On the device, HOME held > ABOUT opens the information screen; turning PRESETS scrolls on into
CREDITS, a short list of these authors, licences and source URLs.

## JieLi SDK files in the packages (Apache-2.0)

A `.fwsc` package made by `tools/build.py` (with `tools/fm1pkg_make.py`; this is the package the
web installer installs) holds three unmodified files from the JieLi AC79 SDK
(<https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK>, `cpu/wl82/tools/`). They are read from your SDK
checkout at build time (see BUILDING.md); no SDK files are in this tree.

| File in the package | What it is |
| --- | --- |
| `uboot.boot` | the first-stage boot loader (SPL) |
| `cfg_tool.bin` | the chip configuration block |
| `eq_cfg_hw.bin` | the default hardware EQ table |

They are licensed under the Apache License, Version 2.0 (`LICENSES/Apache-2.0.txt`), not under
the GPL, and their copyright stays with JieLi Technology. The SDK has no NOTICE file. Apache-2.0
files may be distributed together with GPL-3.0 code; Felucca itself stays GPL-3.0-only.

Every distribution of a package carries the licence texts with it: the release folder
(`tools/build.py --release`) and the site (`web/make_site.py`, next to the package in
`firmware/` and linked from the installer page).

## No vendor material

No M-VAVE material is part of Felucca. The firmware links no vendor code and contains no vendor
data, and the packages hold only Felucca and the three SDK files above. The installer's
"Return to official V15" holds only the official file's size and SHA-256: you select the
official firmware file you downloaded yourself, and it is checked and installed in your browser,
never uploaded or redistributed.

## Contributions

Contributions are welcome under GPL-3.0-only. Changes to the five engines and the code they
share (`firmware/engines/`) go to the Felucca-Engines repository, under the MIT licence.

## Trademarks

"Felucca" and "Hügelton Instruments" are names of Hügelton Instruments.

"M-VAVE" and "FM-1" are trademarks of their respective owners. Felucca is independent
firmware that runs on FM-1 hardware. It is not affiliated with, endorsed by or supported
by those owners.

## Radio

Felucca never enables the Bluetooth / Wi-Fi radio of the hardware.
