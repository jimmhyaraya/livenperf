<p align="center"><img src="docs/manual/img/escenario-show.png" alt="LIVEnPERF STAGE screen in SHOW mode" width="240"></p>

<h1 align="center">LIVEnPERF</h1>

<p align="center"><b>Live-performance firmware for the M-VAVE FM-1.</b><br>
Songs, parts, a setlist and one-gesture changes: the FM-1 as an instrument in the band.</p>

<p align="center">
<a href="https://jimmhyaraya.github.io/livenperf/emu/"><b>Try it in the emulator</b></a> ·
<a href="https://jimmhyaraya.github.io/livenperf/manual/">Manual (EN)</a> ·
<a href="https://jimmhyaraya.github.io/livenperf/manual/es/">Manual (ES)</a> ·
<a href="https://jimmhyaraya.github.io/livenperf/editor/">Web editor</a>
</p>

> [!WARNING]
> **LIVEnPERF is NOT approved for real FM-1 hardware yet. Do not install it.**
> There is no installer. Please do not flash any build from this repository onto your FM-1.
> We want to release LIVEnPERF responsibly. We are building an automated test suite that runs on a real FM-1, covering errors, installation and going back, and performance. It will run in iterations, and the firmware file will be published only when a build passes it and is verified on real hardware.
> You can try LIVEnPERF safely in the web emulator: https://jimmhyaraya.github.io/livenperf/emu/

## What it is

LIVEnPERF reshapes the FM-1 for playing live rather than sequencing:

- **Setlist > song > parts > sounds**, in one fixed tree. HOME goes up a level, SAVE goes in.
- **REH and SHOW modes.** In SHOW nothing is written to memory: every control is a performance gesture.
- **Quantized part and song changes**, count-in, fills and endings, on the bar.
- **Hands on stage:** PUNCH, DROP and LATCH, plus four performance knobs (FILTER, SPACE, DUST, PUNCH effect).
- **MIDI pedalboard** on the TRS input: 13 actions, each mapped to a CC or a note, with LEARN.
- **MIDI remote:** another keyboard or controller works the FM-1's buttons and knobs, from the factory map or with LEARN.
- **PAT** (riffs of fixed notes) and **LINK** (up to three tracks layered into one sound).
- **Web editor** to set up the setlist, songs, parts and pedal map from a computer.

Everything is described in the [manual](https://jimmhyaraya.github.io/livenperf/manual/), in English and Spanish.

## Status

The firmware and the web editor have been reviewed and tested in the emulator. LIVEnPERF is not approved for real FM-1 hardware yet.

We want to release LIVEnPERF responsibly. We are building an automated test suite that runs on a real FM-1, covering errors, installation and going back, and performance. It will run in iterations, and the firmware file will be published only when a build passes it and is verified on real hardware. The approved build will be announced here.

## Credits and license

LIVEnPERF is free software under the [GPL-3.0](LICENSE). It is a fork of [SLOOP](https://github.com/isod89/sloop-fm1) by isod89, which grew out of [Felucca](https://github.com/hugelton/Felucca) by Leo Kuroshita / Hügelton Instruments. The sound engines are theirs. The SMK-37 Pro board support comes from [Snoop37](https://github.com/genkigenki/sloop-fm1) by genkigenki (GPL-3.0). See [LICENSING.md](LICENSING.md) for third-party licenses. SLOOP's original README is kept in [SLOOP-README.md](SLOOP-README.md).

Building from source: [BUILDING.md](BUILDING.md).

M-VAVE and FM-1 are trademarks of their respective owners. LIVEnPERF is not affiliated with or endorsed by them.
