# Credits

## LIVEnPERF Yei Edition

The **LIVEnPERF Yei Edition** is by Jimmhy Araya (LIVEnPERF, <https://livenperf.jimmhy.band>, source:
<https://github.com/jimmhyaraya/livenperf>, folder `yei/`), (C) 2026 Jimmhy Araya, GPL-3.0-only: eleven synths for
the M-VAVE SMK-37 Pro and Elite (J-106, J-MINI, J-PRO, J-FISA, J-C80, J-CZ1, J-B3, J-BEAT, J-8, J-DX7, J-OBX), the
panel framework, transparent preset editing and the preset store, the Yei editor and the browser emulator. The J-MINI
and J-PRO voices (LADDER, POLYMOD) and J-FISA's COMBO organ tone come from LIVEnPERF; J-C80 (DUAL) and J-OBX (OBX,
0.6: `firmware/src/eng_obx.c`) were written for the edition. J-FISA and J-B3 play Felucca-Engines' WHEEL and J-BEAT
Felucca's DRUM, with the edition's sounds.

**J-8**'s voice is a port of the voice engine of **[Mini-Ju08](https://github.com/eldontyrellcorp/Mini-Ju08)** by
Stephane Schmitz (GPL-3.0-only; a fixed-point port of the same author's jupiter8_esp32): the two VCOs with sync and cross
modulation, the high-pass and the 12 / 24 dB low-pass filter, the curves and the 64 patches (converted to the Yei's
parameters, four renamed). Thank you.

**J-DX7** plays **msfa** by Google Inc. and Pascal Gauthier, from **[Dexed](https://github.com/asb2m10/dexed)**
([Apache-2.0](LICENSES/Apache-2.0-msfa.txt)), in Felucca's FM6 engine. Its 64 patches were written for the edition: no
voice of any ROM, cartridge or third-party bank. Thank you.

**J-CZ1**'s engine (0.6, `shared/engines/je_cz1.c`) was written for the edition after the phase-distortion sound chip's
arithmetic as [MAME](https://github.com/mamedev/mame)'s emulation documents it (`src/devices/sound/upd933.cpp` by
**Devin Acker**, [BSD-3-Clause](LICENSES/BSD-3-Clause-MAME-upd933.txt)): the eight waves' transfer functions, the
resonance windows, the volume law, ring and noise modulation. Thank you. (Felucca's own PHASE engine, credited below,
stays in the tree for Felucca's builds; the Yei no longer plays it.)

It is built on, and thanks, everything credited below, unchanged: **Jr-106** by FLM Firmware Lab (Fabio Lopes
Music), the **Ultramaster KR-106** (Karl LaRocca, David Mansfield), **Felucca** by Leo Kuroshita (Hügelton
Instruments), its SMK-37 port by M. Geisler (genkigenki), and the work they credit in turn. What changed and where
each part comes from: [UPSTREAM-YEI.txt](UPSTREAM-YEI.txt).

## Jr-106

Jr-106 is by Fabio Lopes Music ([FLM Firmware Lab](https://github.com/fabiolopesmusic)): a Juno-106 for the M-VAVE SMK-37 Pro, built on Felucca. Besides everything Felucca
credits below, it uses and thanks:

- **Felucca's SMK-37 port**: M. Geisler ([genkigenki](https://github.com/genkigenki/Felucca), makkuro), GPL-3.0-only:
  the SMK-37 Pro hardware layer and build target
- **[Ultramaster KR-106](https://github.com/kayrockscreenprinting/ultramaster_kr106)** by Karl LaRocca and David Mansfield
  (GPL-3.0): the Juno-106 voice's measured constants and curves, the chorus constants and the factory patches
  (Juno-106 SysEx, Juno-60 tape). The KR-106 thanks Gordon Pearce for the ROM disassembly.
- Fonts: [Rajdhani](https://github.com/google/fonts/tree/main/ofl/rajdhani) by Indian Type Foundry,
  [Unbounded](https://github.com/google/fonts/tree/main/ofl/unbounded) by The Unbounded Project Authors, and
  [Mr Dafoe](https://github.com/google/fonts/tree/main/ofl/mrdafoe) by Alejandro Paul (Sudtipos; the "Yei" signature),
  [Saira Extra Condensed](https://github.com/google/fonts/tree/main/ofl/sairaextracondensed) by Omnibus-Type (the numbers in the knobs, the status bar),
  [Barlow Condensed](https://github.com/google/fonts/tree/main/ofl/barlowcondensed) by The Barlow Project Authors (the controls' names),
  [SIL OFL 1.1](LICENSES/) (`OFL-Rajdhani.txt`, `OFL-Unbounded.txt`, `OFL-MrDafoe.txt`, `OFL-SairaExtraCondensed.txt`,
  `OFL-BarlowCondensed.txt`)

Roland, Juno, Juno-60 and Juno-106 are trademarks of Roland Corporation; Jr-106 is not affiliated with Roland.

## Felucca

Felucca is Leo Kuroshita's ([@kurogedelic](https://github.com/kurogedelic), [Hügelton Instruments](https://hugelton.com)). It uses and
thanks the work below; each keeps its own licence (see [LICENSE](LICENSE), [LICENSING.md](LICENSING.md) and [LICENSES/](LICENSES/)).

- **[Hügelton Instruments](https://hugelton.com)** (Leo Kuroshita, [@kurogedelic](https://github.com/kurogedelic)):
  Felucca itself; the PHASE engine's waveforms (a C port of the oscillator of
  [CrispyZebra](https://github.com/hugelton/CrispyZebra), GPL-3.0); the DRUM voices and kits; the Hügelton Sample
  Pack (the drum samples, GPL-3.0-only, not CC0); the [Fukiai](https://github.com/hugelton/Fukiai) icon
  font ([MIT](LICENSES/MIT-Fukiai.txt)); the ANALOG, LOFI, TRIO, WHEEL and NOISE engines
  ([Felucca-Engines](https://github.com/hugelton/Felucca-Engines), [MIT](LICENSES/MIT-Felucca-Engines.txt))
- Fonts: [Inter Tight](https://github.com/rsms/inter-tight) by The Inter Project Authors, [SIL OFL 1.1](LICENSES/OFL-InterTight.txt);
  the browser emulator's labels: [DotGothic16](https://github.com/fontworks-fonts/DotGothic16) by The DotGothic16 Project Authors, [SIL OFL 1.1](LICENSES/OFL-DotGothic16.txt)
- Samples: [Versilian Studios](https://versilian-studios.com/) [VSCO-2 Community Edition](https://github.com/sgossner/VSCO-2-CE) and [VCSL](https://github.com/sgossner/VCSL), CC0 1.0: the SAMPLE sets, also SLICE's PIANO and PIANO HD ([attribution](assets/samples-cc0/ATTRIBUTION.txt))
- VOICE engine: after [klattsch](https://github.com/tgies/klattsch) by Tony Gies (MIT); formant data from Klatt (1980) and Hillenbrand et al. (1995)
- PHYS engine: models ported from [DaisySP](https://github.com/electro-smith/DaisySP) by Electrosmith and Emilie Gillet ([MIT](LICENSES/MIT-DaisySP.txt)) and from Emilie Gillet's [eurorack](https://github.com/pichenettes/eurorack) code ([MIT](LICENSES/MIT-Rings.txt))
- FM6 engine: msfa from [Dexed](https://github.com/asb2m10/dexed) by Google Inc. and Pascal Gauthier ([Apache-2.0](LICENSES/Apache-2.0-msfa.txt))
- Second core: its start, mailbox and guards from [X0X](https://github.com/charlesvestal/fm1-x0x) by [charlesvestal](https://github.com/charlesvestal)
  with the dual-core findings of [Melodee](https://github.com/keremimo/melodee) by [keremimo](https://github.com/keremimo); its audio split,
  measurements and hardening after [Jangada](https://github.com/zednaked/jangada) by [zednaked](https://github.com/zednaked) (all GPL-3.0)
- Browser emulator: after [X0X](https://github.com/charlesvestal/fm1-x0x) by [charlesvestal](https://github.com/charlesvestal) (GPL-3.0), a Felucca fork whose browser build showed the way
- Package format and boot files: [JieLi AC79 SDK](https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK) ([Apache-2.0](LICENSES/Apache-2.0.txt); three of its files are in every package, none in this tree)
- Contributions: [keremimo](https://github.com/keremimo) (white-key scales, #2), [ChanceTheMaker](https://github.com/ChanceTheMaker)
  (TRS MIDI, bend, sustain and clock, palettes, favourites, editor display settings: #8, #10, #11, #12),
  [andreahaku](https://github.com/andreahaku) (sample recording and trim, #29; SLICE manual slices and tests, #27, #22),
  [spinkham](https://github.com/spinkham) (the boot fix for 0.9 projects, #111; the emulator's MIDI knobs, #182),
  [ugai](https://github.com/ugai) (the Try page's horizontal knob drag, #240),
  [zednaked](https://github.com/zednaked) (ratchets, #100),
  [jasonpersinger](https://github.com/jasonpersinger) (the ROOM reverb click fix, #121),
  [renebohne](https://github.com/renebohne) (MIDI Program Change, #179),
  [gospodindilly-ops](https://github.com/gospodindilly-ops) (the second core, #247)
