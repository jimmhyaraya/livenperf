# LIVEnPERF Yei Edition

**Five classic-inspired synths for the M-VAVE SMK-37 Pro and Elite**, by Jimmhy Araya — free, open-source custom
firmware (GPL-3.0-only), built on [Jr-106](https://github.com/fabiolopesmusic/Jr-106) by FLM Firmware Lab
(Fabio Lopes Music).

![LIVEnPERF Yei Edition](docs/fmhub.png)

> **Status:** beta (v0.1). Not yet tested on hardware. Installing custom firmware is **at your own risk**: keep a
> backup of your flash and M-VAVE's stock package (V016) at hand to go back.

## The synths

| Synth | Inspired by | Engine |
| --- | --- | --- |
| J-106 | a 1984 six-voice polysynth and its 1982 sibling (groups A-D) | JUNO (Jr-106) |
| J-MONO | a classic three-oscillator mono synth (group M) | LADDER (LIVEnPERF) |
| J-FIVE | a classic five-voice polysynth with poly-mod (group P) | POLYMOD (LIVEnPERF) |
| J-COMBO | a 60s transistor combo organ (group O) | WHEEL, combo registrations |
| J-80 | a classic eight-voice dual-layer polysynth (group E) | DUAL |

Every synth has the same layout: eight knobs in three pages (pad 1 changes page), its parameters always on screen as
bars, its switches on the lit pads, the faders as the envelope, the arpeggiator, and SEQ / SEQ PLAY as the synth's
own functions. There is no sequencer.

## Presets

- **< / >** step through every preset of every synth; **PATCH** shows the groups, banks and numbers on the pads.
- **BT** (tap) saves over the preset you are playing, with no question: your version is kept apart from the factory
  one and marked EDITED. **SEQ REC held 2 s** puts it back to factory; **MENU > RESTORE ALL** does it for every
  preset.
- **BT held 2 s** saves as a user preset (group U).
- The web editor can set the order the presets come in (SysEx commands 82-89, see `web/EDITOR_PROTOCOL.md`).

Storage details: [YEI-STORAGE.txt](YEI-STORAGE.txt).

## Build

See [BUILDING.md](BUILDING.md) (the JieLi toolchain; CI uses `zvenson/fm1-build`):

```sh
FELUCCA_SLICE=0 FELUCCA_JUNO=1 BOARD=smk37 ./build.sh --release 0.1               # SMK-37 Pro
FELUCCA_SLICE=0 FELUCCA_JUNO=1 BOARD=smk37 MODEL=elite ./build.sh --release 0.1   # SMK-37 Elite
```

Package identity: `SMK-37 Pro_568XYZ` / `SMK-37 Elite_568XYZ`. Host tests: `tests/run_tests.sh`,
`tests/yei_render.sh`. Browser emulator: `web/emu-yei/build.sh`.

## Credits and licence

GPL-3.0-only. Built on Jr-106 (FLM Firmware Lab, Fabio Lopes Music; its original README is
[README-Jr106.md](README-Jr106.md)), Felucca (Leo Kuroshita, Hügelton Instruments), the Felucca SMK-37 port
(genkigenki), Ultramaster KR-106 (Karl LaRocca, David Mansfield), Felucca-Engines, and LIVEnPERF (Jimmhy Araya).
Provenance: [UPSTREAM-YEI.txt](UPSTREAM-YEI.txt), [CREDITS.md](CREDITS.md), [LICENSING.md](LICENSING.md).

Roland, Juno, Moog, Minimoog, Sequential, Prophet, Yamaha, CS-80 and Farfisa are trademarks of their owners, named
only to describe what inspired each synth. Not affiliated with them, nor with M-VAVE.
