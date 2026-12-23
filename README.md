<p align="center"><img src="docs/manual/img/escenario-show.png" alt="LIVEnPERF STAGE screen in SHOW mode" width="240"></p>

<h1 align="center">LIVEnPERF</h1>

<p align="center"><b>Live-performance firmware for the M-VAVE FM-1, SMK-37 Pro and SMK-37 Elite.</b><br>
Sound first: your keyboard, ready for the stage. 26 carefully tested engines, tap tempo, changes on the bar and a SHOW mode that never overwrites.</p>

<p align="center">
<a href="https://livenperf.jimmhy.band/"><b>Site</b></a> ·
<a href="https://livenperf.jimmhy.band/emu/"><b>Try it in the emulator</b></a> ·
<a href="https://livenperf.jimmhy.band/install/">Installer</a> ·
<a href="https://livenperf.jimmhy.band/manual/">Manual (EN)</a> ·
<a href="https://livenperf.jimmhy.band/manual/es/">Manual (ES)</a> ·
<a href="https://livenperf.jimmhy.band/editor/">Web editor</a>
</p>

> [!IMPORTANT]
> **LIVEnPERF 2.5.1 is the current release** for the FM-1, the SMK-37 Pro and the SMK-37 Elite. It is unofficial firmware, installed at your own risk.
> With the unit connected from start to finish, the installations done on the FM-1, the Pro and the Elite have all finished well; the one failure came from unplugging the keyboard halfway through writing. Keep the unit connected until the installer says it has finished. On the SMK-37 Pro and Elite, when installing 0.8 or later (from any earlier LIVEnPERF version), if the installation is interrupted, the keyboard starts in update mode the next time it is switched on: run the installation again to finish it (tested on the Pro). The rescue cable remains the last resort.
> It is recommended to have a rescue cable at hand (a Seeed XIAO RP2040 with [FM-1 Transporter](https://github.com/kurogedelic/FM-1-transporter)). The manual explains [how to recover a unit](https://livenperf.jimmhy.band/manual/#recovery).
> Bug reports are welcome in [Issues](https://github.com/jimmhyaraya/livenperf/issues).

## What it is

Sound first: your keyboard, ready for the stage. 26 engines, with every sound and control carefully tested to keep glitches out of your show. Tap tempo that finds the band's 1, complex riffs and arps from one key, changes on the bar, PUNCH, DROP, LATCH and a SHOW mode where nothing is overwritten. Free and open source for the M-VAVE FM-1, SMK-37 Pro and SMK-37 Elite.

- **Presets, banks, bank order.** A bank works like a song: it keeps its tempo, key, drums and up to 16 presets. A show is an order of banks.
- **One gesture each on stage:** previous and next preset, bank changes on the bar, PUNCH, DROP, LATCH.
- **SHOW mode,** where nothing is written to memory.
- **Its own clock:** three taps on the band's 1.
- **Pedals and MIDI,** and on the SMK-37 Pro and Elite, pressure pads, assignable faders and a footswitch.
- **Web editor** to prepare the show from a computer.

Everything is described in the [manual](https://livenperf.jimmhy.band/manual/), in English and Spanish.

## Status

2.5.1 is the current release. Each version passes automatic tests and a code review before release; what was measured on real units is told on the [site](https://livenperf.jimmhy.band/). Installing is described step by step in the [manual](https://livenperf.jimmhy.band/manual/#install).

## Credits and license

LIVEnPERF is free software under the [GPL-3.0](LICENSE). It is a fork of [SLOOP](https://github.com/isod89/sloop-fm1) by isod89, which grew out of [Felucca](https://github.com/hugelton/Felucca) by Leo Kuroshita / Hügelton Instruments. The sound engines are theirs. The SMK-37 Pro board support comes from [Snoop37](https://github.com/genkigenki/sloop-fm1) by genkigenki (GPL-3.0). See [LICENSING.md](LICENSING.md) for third-party licenses. SLOOP's original README is kept in [SLOOP-README.md](SLOOP-README.md).

Building from source: [BUILDING.md](BUILDING.md).

M-VAVE and FM-1 are trademarks of their respective owners. LIVEnPERF is not affiliated with or endorsed by them.
