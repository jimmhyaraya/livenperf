# LIVEnPERF Yei Edition 0.2 (beta)

**Five synths in one firmware for the M-VAVE SMK-37 Pro and Elite, all played the same way — built on Jr-106 by FLM Firmware Lab (Fabio Lopes Music).**

> **Beta.** Tested on an SMK-37 Elite (install, play, save, Program Change, an install cut by power loss); the SMK-37 Pro build is the same firmware but has not been tried on a Pro yet. Installing custom firmware is at your own risk: back up your keyboard's flash and keep M-VAVE's stock V016 package for your model at hand.

## Why it exists

The Yei Edition started with a request from a professional keyboard player. He liked how Jr-106 plays: every parameter as a bar on screen, the pads as the panel's switches, ready to play. He wanted the other synths he uses most to work the same way. So that way of playing was extended to five of the most representative kinds of synth, a classic three-oscillator mono included, with the same in-line bars for every parameter and no oscilloscope, which added nothing for him. The idea is plug and play: switch it on and play, with no show to program beforehand.

## What's new in 0.2

- **No more clicks** when something changes while you play: VOLUME, track LEVEL, PAN and the effect sends glide sample by sample; the J-106 chorus fades in and out; changing preset (also by Program Change) fades the old sound out in under 3 ms; J-MINI and J-PRO retrigger without resetting the filter; J-C80's CUT and BRI glide.
- **HOLD works like the 106's**: it sustains the chord also with the arpeggiator off; a new chord played after every key is up replaces it; only pressing HOLD again turns it off. Panic and All Notes Off clear it.
- **Jump between synths**: hold **<** or **>** for 0.6 s to go to the previous or next synth (J-106, J-MINI, J-PRO, J-FISA, J-C80). A tap still moves one preset.
- **Velocity per synth**: MENU > AUDIO > VELO SYNTH / VELO CURVE turns velocity off or picks a curve (SOFT, NORMAL, HARD) for each synth. The defaults play as 0.1 did.
- **Install-cut protection** (from LIVEnPERF): if the power or the cable is lost during an update, the keyboard is not left unusable: at the next power-on it starts the firmware it had, or goes back to update mode, and the install can simply be repeated. Tested on an SMK-37 Elite with an update cut at 30 %.
- **New synth screen**: the preset name much larger, taller bars, one LIVEnPERF colour per synth, BANK and the preset number in plain proportional figures, the synth's name in the header with the "Yei" signature.
- **New names**: J-MINI, J-PRO, J-FISA and J-C80 (formerly J-MONO, J-FIVE, J-COMBO and J-80), and shorter preset names so every name shows large.
- **Splash**: the LIVEnPERF picture with "Yei Edition" signed across it.
- PAN no longer marks the preset as changed: it belongs to the track.

## What's in it

### Five synths

| Synth | What it is | Presets |
| --- | --- | --- |
| **J-106** | Six-voice polysynth with the Jr-106 voice and its chorus | Groups A–D: two sets of classic factory patches, then INIT sounds |
| **J-MINI** | Monophonic synth with three oscillators and a 24 dB ladder filter; always mono, legato or retriggered | Group M, 24 presets |
| **J-PRO** | Five-voice polysynth with two oscillators per voice, sync and poly-mod | Group P, 24 presets |
| **J-C80** | Eight-voice polysynth with two layers per voice, a high-pass and a resonant low-pass filter, BRILLIANCE and touch (channel pressure) | Group E, 24 presets |
| **J-FISA** | 60s-style transistor combo organ: eight registrations, vibrato, percussion, rotary and a bass manual | Group O, 24 presets |

Loading a preset from another group switches the synth: the screen, colours, knobs and pads change with it.

### One way to play all five

- **8 knobs in 3 pages** (pad 1 or KNOB BANK changes page). The third page is always **FX**.
- **The eight knob bars are always on screen**, with the name and value of the knob you touched last. Values read 0.0–10.0.
- **16 pads as the synth's switches**: pad 1 KNOBS, pad 2 RANGE (32' 16' 8' 4'), pad 3 GROUP (same bank and number in the next group), the rest are the synth's own switches. Lit = on.
- **4 faders as the ADSR envelope**, with pick-up: a fader only takes over when it reaches the preset's value, so the sound never jumps. MANUAL takes all four at once.
- **SEQ and SEQ PLAY** are each synth's own performance functions (chorus, vibrato, glide, unison, rotary…). There is no sequencer.
- **< / >** step through every preset of every synth; held 0.6 s they jump to the previous / next synth; **PATCH** picks group, bank and number on the pads.
- Global controls (VOLUME, TUNE, REV TYPE, DLY TYPE, DLY TIME) belong to the keyboard, not to the preset; they are marked with a teal label and a small **G**.

### Save, WRITE and back to factory

- **BT (tap)** saves over the preset you are playing — factory presets included. Your version is kept apart from the factory one and marked **EDITED**. Up to 128 presets can hold an edited version.
- **BT held 2 s (WRITE)** saves as a new sound in a **U slot**. If the slot is in use, the screen asks first (**USED: TAP AGAIN**).
- **SEQ REC held 2 s** puts the current preset back to factory. **MENU > SYSTEM > RESTORE ALL** does it for every preset (your U sounds stay).
- Everything on the panel is part of the preset, including RANGE and LEVEL. An asterisk after the name means "changed, not saved"; a MIDI CC and the LEVEL, PAN, REV and DLY fader banks set it too (ARP and HOLD never do).

### U slots

32 user slots (U11–U48, banks 1–4) for any of the five synths. Empty slots are skipped by < / >. The U sound you were playing opens again at power-on.

### Arpeggiator

Every synth has an **ARP** pad and a **HOLD** pad. HOLD sustains what you play, with or without the arpeggiator, until you press it again. The ARP button opens its settings (mode, rate, octaves, gate…). ARP and HOLD are performance switches: they are not saved with the preset and keep running in time when you change preset, so you can switch sounds under a running arpeggio. The arpeggiator follows the keyboard's own tempo (K2 on the ARP pages, or TAP with GLOBE held); it does not follow an incoming MIDI clock.

### FX page

The same on all five synths: VOLUME, REV TYPE (ROOM, HALL, SPRING), REV LEVEL, DLY TYPE (MONO, PING-PONG, STEREO, ANALOG), DLY TIME (20 ms to 1.4 s), DLY LEVEL, DRIVE and INSERT (OFF, SOFT, HARD, FOLD, FUZZ, CRUSH, PHASR, FLANG, CHOR). The FX button's DLY page shows the same DLY TYPE and DLY TIME. VOLUME starts at 7.1 at every power-on, on purpose, as on Jr-106.

### Keys, wheels and MIDI

- **Velocity**: set per synth in MENU > AUDIO (VELO SYNTH, VELO CURVE: OFF, SOFT, NORMAL, HARD). By default J-106 plays every note at full level, like the original, and the other four play louder the harder you play.
- **Mod wheel**: vibrato on J-106. The other four have their own vibrato on SEQ, SEQ PLAY or a pad.
- **Program Change** loads a preset as PATCH does (your saved version when there is one), counted within the synth's groups: J-106 A11–B88 or C11–D88, the 24 presets of the other synths' own group (J-FISA: group O only), U11–U48 on a U sound.
- **Control changes** set cutoff, resonance, attack, decay, release, level, pan, reverb, delay and chorus. **MIDI LEARN** (hold GLOBE and press D4) assigns your controller's CCs to the knobs of the FX, ARP and SCALE pages.

### Emulator and web tools

- **Browser emulator**: the same firmware compiled for the browser, with a simulated SMK-37 (screen, knobs, faders, pads, keys, Web MIDI).: https://livenperf.jimmhy.band/yei/emu/
- **Web installer**: https://livenperf.jimmhy.band/yei/install/
- **Web preset editor**: set the order presets come in with < / >, see which presets are edited, send presets back to factory, and back up / restore your edits to a file.

## What changed compared with Jr-106

The Yei Edition starts from Jr-106 v0.7 (commit 9438e28) and keeps its J-106 voice, panel style and screen. On top of it:

- **Four new synths**: J-MINI and J-PRO (the LADDER and POLYMOD engines from LIVEnPERF), J-FISA (Felucca-Engines' WHEEL engine with LIVEnPERF's COMBO registrations) and J-C80 (DUAL, a new engine written for this edition). Each has its own panel, colours, logo and 24 level-matched presets.
- **A table-driven panel framework**: one panel per synth, picked by the preset's group (A B C D M P O E U).
- **New preset storage**: your edits of any preset (BT), back to factory (one or all), and a custom preset order, in a dedicated flash area that the stock firmware, Jr-106 and Felucca do not use. Every write is checked by reading it back, and a power cut at any point leaves the store as it was before or after the save. Saves are refused while the transport is running (STOP FIRST).
- **WRITE asks** before replacing a used U slot; RANGE and LEVEL are now saved with the sound; the U slot in use opens again at power-on.
- **Screen**: the eight bars are always shown (no oscilloscope); global knobs are marked; the status bar shows the arpeggiator's mode and HOLD; shorter, clearer messages.
- **Menu**: SYSTEM > RESTORE ALL, with a confirmation.
- **No sequencer**: SEQ, SEQ PLAY and SEQ REC are the synth's own functions on every screen.
- **Arpeggiator**: keeps exact time (a rounding loss per step was fixed), keeps running and keeps the held keys through a preset change; turning ARP on or off hands the held keys over cleanly.
- **Faders** pick up again after the same preset is reloaded.
- **Splash**: the LIVEnPERF boot picture with "Yei Edition" signed across it. MENU > ABOUT shows LIVEnPERF, Yei Edition by Jimmhy Araya, the version and "built on Jr-106, Felucca, KR-106", then the credits.
- **Names on screen**: the 106 engine shows as J-106 on every screen, and the messages no longer name Jr-106 (ON THE PANEL).
- **MIDI**: Program Change loads the preset the panel would load (your saved version, the current group; J-FISA: group O only); CCs and the LEVEL, REV and DLY fader banks mark the preset changed (ARP and HOLD don't).
- **FX button, DLY page**: shows the delay this edition uses (DLY TYPE, DLY TIME) instead of the base firmware's unused one.
- **No clicks** on live changes (per-sample ramps), HOLD as on the 106, synth jump, velocity per synth, install-cut protection.
- **Own package identity** for each model, so the keyboard's own stock package still installs over it.
- **Web**: browser emulator, web installer and web preset editor (SysEx commands 82–89).

## Install

1. **Update the keyboard to M-VAVE's stock firmware V016** with M-VAVE's updater (M-UPGRADE), and **keep that V016 package**: it is your way back.
2. **Back up the keyboard's flash.**
3. Open the **web installer**: https://livenperf.jimmhy.band/yei/install/ (Chrome or Edge on a computer, with Web MIDI)
4. Use the package for **your model** — the installer only takes a package made for the connected model:
   - SMK-37 Pro: `livenperf-yei-smk37-pro-0.2.fwsc` (identity SMK-37 Pro_568020)
   - SMK-37 Elite: `livenperf-yei-smk37-elite-0.2.fwsc` (identity SMK-37 Elite_568020)
5. **Keep the USB cable connected** (directly, without a hub) until the keyboard restarts. If an update is cut, power the keyboard on again: it starts the firmware it had (or goes back to update mode) and you can install again. The protection comes with 0.2 itself: updating from 0.1 to 0.2 is not protected yet, so keep the cable in for that one.

The first start clears the stock firmware's settings in the shared data area.

**Going back:** open M-UPGRADE, choose **your model's own stock V016 package** (the Elite uses the Elite one, not the Pro's) and start the upgrade. Going back to stock has not been tried yet with the Yei Edition.

SHA-256 checksums: see SHA256SUMS in the release assets.

## Known limitations

- **Beta.** Tested on an SMK-37 Elite; the Pro build is untested on hardware.
- No sequencer (by design in this edition).
- Saving is not possible while the transport is running: stop first.
- Up to 128 edited presets and 32 U slots.
- MIDI works over USB only; the SMK-37's TRS jack is not used.
- SMK-37 Pro and Elite only; there is no build for other keyboards.
- Some details in the manual may still change before the final release.

## Credits

- **Jr-106** by FLM Firmware Lab (Fabio Lopes Music) — the base: J-106 voice, panel and screen.
- **Felucca** by Leo Kuroshita (Hügelton Instruments) — the firmware Jr-106 is built on.
- **SMK-37 port** of Felucca by M. Geisler (genkigenki).
- **Ultramaster KR-106** by Karl LaRocca and David Mansfield — the J-106 voice model and factory patch data.
- **Felucca-Engines** — the WHEEL engine (J-FISA).
- **LIVEnPERF** (Jimmhy Araya) — the LADDER (J-MINI) and POLYMOD (J-PRO) engines, the COMBO registrations, the DUAL engine (J-C80) and the Yei Edition itself.

Source code: https://github.com/jimmhyaraya/livenperf-yei

Full provenance in the source: CREDITS.md, LICENSING.md, NOTICE-JR106.md, UPSTREAM-YEI.txt, and on the keyboard under MENU > ABOUT.

## Licence

**GPL-3.0-only.** The WHEEL engine file comes from Felucca-Engines (MIT); with the GPL COMBO registrations added, it is distributed here under GPL-3.0-only. No warranty.

---

*Roland, Juno, Moog, Minimoog, Sequential, Prophet, Yamaha, CS-80 and Farfisa are trademarks of their owners. The synths in this firmware are inspired by classic instruments; LIVEnPERF Yei Edition is not affiliated with those companies, nor with M-VAVE.*
