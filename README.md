<p align="center"><img src="docs/manual/img/escenario-show.png" alt="LIVEnPERF STAGE screen in SHOW mode" width="240"></p>

<h1 align="center">LIVEnPERF</h1>

<p align="center"><b>Live-performance firmware for the M-VAVE FM-1, SMK-37 Pro and SMK-37 Elite.</b><br>
A setlist, songs with their own sounds and a SHOW mode: the keyboard as an instrument in the band.</p>

<p align="center">
<a href="https://livenperf.jimmhy.band/"><b>Site</b></a> ·
<a href="https://livenperf.jimmhy.band/emu/"><b>Try it in the emulator</b></a> ·
<a href="https://livenperf.jimmhy.band/install/">Installer</a> ·
<a href="https://livenperf.jimmhy.band/manual/">Manual (EN)</a> ·
<a href="https://livenperf.jimmhy.band/manual/es/">Manual (ES)</a> ·
<a href="https://livenperf.jimmhy.band/editor/">Web editor</a>
</p>

> [!IMPORTANT]
> **LIVEnPERF 1.0.1 is a stable release** for the FM-1, the SMK-37 Pro and the SMK-37 Elite. It is unofficial firmware, installed at your own risk.
> With the unit connected from start to finish, the installations done on the FM-1, the Pro and the Elite have all finished well; the one failure came from unplugging the keyboard halfway through writing. Keep the unit connected until the installer says it has finished. On the SMK-37 Pro and Elite, when installing 0.8 or later (from any earlier LIVEnPERF version), if the installation is interrupted, the keyboard starts in update mode the next time it is switched on: run the installation again to finish it (tested on the Pro). The rescue cable remains the last resort.
> It is recommended to have a rescue cable at hand (a Seeed XIAO RP2040 with [FM-1 Transporter](https://github.com/kurogedelic/FM-1-transporter)). The manual explains [how to recover a unit](https://livenperf.jimmhy.band/manual/#recovery).
> Bug reports are welcome in [Issues](https://github.com/jimmhyaraya/livenperf/issues).

## What it is

LIVEnPERF reshapes the FM-1 and the SMK-37 for playing live rather than sequencing:

- **Setlist > song > sounds**, in one fixed tree. HOME goes up a level, SAVE goes in. 16 sounds per song.
- **Optional parts.** The PART function is off from the factory, and LIVEnPERF works as if each song had a single part. It is turned on in GLO > LIVE TIMING, KNOB 3 PARTS.
- **REH and SHOW modes.** In SHOW nothing is written to memory: every control is a performance gesture.
- **Quantized part and song changes**, count-in, fills and endings, on the bar.
- **Hands on stage:** PUNCH, DROP and LATCH, plus four performance knobs (FILTER, SPACE, DUST, PUNCH effect).
- **MIDI pedalboard** (on the FM-1's TRS input, or over USB MIDI): 13 actions, each mapped to a CC or a note, with LEARN.
- **MIDI remote:** another keyboard or controller works the unit's buttons and knobs, from the factory map or with LEARN.
- **PAT** (riffs of fixed notes) and **LINK** (up to three tracks layered into one sound).
- **SMK-37 Pro and Elite:** pads for setlist songs, notes or the song's sounds; faders with pickup; pad pressure per sound.
- **Web editor** to set up the setlist, songs, sounds and pedal map from a computer, and a **Companion app**.

Everything is described in the [manual](https://livenperf.jimmhy.band/manual/), in English and Spanish.

## Status

Version 1.0.1 is a stable release. It has been tested in the emulator and on real FM-1, SMK-37 Pro and SMK-37 Elite units (installation, latency, pads, faders, pressure and battery), including automatic hardware-in-the-loop tests on the FM-1 and the SMK-37 Pro. Installing is described step by step in the [manual](https://livenperf.jimmhy.band/manual/#install).

## Credits and license

LIVEnPERF is free software under the [GPL-3.0](LICENSE). It is a fork of [SLOOP](https://github.com/isod89/sloop-fm1) by isod89, which grew out of [Felucca](https://github.com/hugelton/Felucca) by Leo Kuroshita / Hügelton Instruments. The sound engines are theirs. The SMK-37 Pro board support comes from [Snoop37](https://github.com/genkigenki/sloop-fm1) by genkigenki (GPL-3.0). See [LICENSING.md](LICENSING.md) for third-party licenses. SLOOP's original README is kept in [SLOOP-README.md](SLOOP-README.md).

Building from source: [BUILDING.md](BUILDING.md).

M-VAVE and FM-1 are trademarks of their respective owners. LIVEnPERF is not affiliated with or endorsed by them.
