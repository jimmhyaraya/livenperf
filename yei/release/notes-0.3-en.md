# LIVEnPERF Yei Edition 0.3 (beta)

**Five synths in one firmware for the M-VAVE SMK-37 Pro and Elite, all played the same way — built on Jr-106 by FLM Firmware Lab (Fabio Lopes Music).**

> **Beta.** Tested on an SMK-37 Elite and approved by the player it was made for; the SMK-37 Pro build is the same firmware but has not been tried on a Pro yet. Installing custom firmware is at your own risk: back up your keyboard's flash and keep M-VAVE's stock V016 package for your model at hand.

## Why it exists

The Yei Edition started with a request from a professional keyboard player. He liked how Jr-106 plays: every parameter as a bar on screen, the pads as the panel's switches, ready to play. He wanted the other synths he uses most to work the same way. So that way of playing was extended to five of the most representative kinds of synth, a classic three-oscillator mono included, with the same in-line bars for every parameter and no oscilloscope, which added nothing for him. The idea is plug and play: switch it on and play, with no show to program beforehand.

## What's new in 0.3

- **One list per synth, no groups or banks**: J-106 presets 1–256, J-MINI, J-PRO, J-FISA and J-C80 1–24 each, and your own sounds in **USER** 1–32. **< / >** step through the synth you are playing and wrap around; held 0.6 s they still jump to the previous / next synth.
- **Pad 16 SYNTH** goes to the next synth (J-106 → J-MINI → J-PRO → J-FISA → J-C80 → USER), back on the preset you played last there. **Pad 3 MANUAL** sets the envelope to where the faders stand.
- **PATCH** browses with the pads: the top row picks a page of 8, the bottom row loads a preset; **OCT− / OCT+** move by 64 and on to the next synth.
- **The same pads on every synth** (1 KNOBS, 2 RANGE, 3 MANUAL, 16 SYNTH), new switches on pads 14 and 15 (for example J-106 GLIDE and UNISON, J-MINI OSC 3 and LFO WAVE), J-FISA's eight registrations all on pads. A pad switches, a knob sets an amount: knobs that only repeated a pad now set LFO DELAY, UNISON DETUNE, LFO > AMP, SPREAD or CHORUS.
- **PADS page**: KNOB BANK's fourth page draws the 16 pads with their names and state.
- **HOLD is the NOTE REPEAT button**; with HOLD on, OCT− / OCT+ move the held chord. **ARP button**: a tap turns the arpeggiator on and off, held 0.6 s opens its settings.
- **FADER BANK** switches the faders between the envelope (ENV) and the effects (FX: VOLUME, REV LEVEL, DLY LEVEL, DRIVE); the footer always shows which, and a fader takes over at its own position (no jump).
- **Mod wheel = vibrato** on all five synths.
- **Velocity as in LIVEnPERF**: MENU > VELO sets, for each synth, the CURVE (LINEAR, SOFT, HARD, S, OFF) and the MIN and MAX it gives. Factory: J-106 OFF (as the original), the other four HARD from a minimum measured on the SMK-37's keys. A curve you chose in 0.2 keeps playing as before.
- **An unsaved edit is kept from a stray tap**: SYNTH or a PATCH pad first shows NOT SAVED: AGAIN TO GO; a second tap within 2 s goes ahead.
- **Program Change** n loads preset n + 1 of the synth you are playing; J-106 129–256 with Bank Select CC 0 = 1 first.
- Messages at the top of the synth screen stay at least 1.5 s; holding PARA no longer opens the inherited engine picker.
- The second CPU core is off: it only split parts, and the Yei plays one.

## What's in it

### Five synths

| Synth | What it is | Presets |
| --- | --- | --- |
| **J-106** | Six-voice polysynth with the Jr-106 voice and its chorus | 1–256: two sets of classic factory patches, then INIT sounds |
| **J-MINI** | Monophonic synth with three oscillators and a 24 dB ladder filter; always mono, legato or retriggered | 1–24 |
| **J-PRO** | Five-voice polysynth with two oscillators per voice, sync and poly-mod | 1–24 |
| **J-C80** | Eight-voice polysynth with two layers per voice, a high-pass and a resonant low-pass filter, BRILLIANCE and touch (channel pressure) | 1–24 |
| **J-FISA** | 60s-style transistor combo organ: eight registrations, vibrato, percussion, rotary and a bass manual | 1–24 |

Changing synth (pad 16, < / > held, PATCH) switches the screen, colours, knobs and pads with it.

### One way to play all five

- **8 knobs in 3 pages** (pad 1 or KNOB BANK changes page). The third page is always **FX**; a fourth, **PADS**, shows every pad.
- **The eight knob bars are always on screen**, with the name and value of the knob you touched last. Values read 0.0–10.0.
- **16 pads as the synth's switches**: pad 1 KNOBS, pad 2 RANGE (32' 16' 8' 4'), pad 3 MANUAL, pad 16 SYNTH, the rest are the synth's own switches. Lit = on.
- **4 faders as the ADSR envelope or the FX** (FADER BANK), with pick-up: a fader only takes over when it reaches the value, so the sound never jumps. MANUAL takes all four at once.
- **SEQ and SEQ PLAY** are each synth's own performance functions (chorus, vibrato, glide, unison, rotary…). There is no sequencer.
- **< / >** step through the presets of the synth you are playing; held 0.6 s they jump to the previous / next synth; **PATCH** picks the page and the preset on the pads.
- Global controls (VOLUME, TUNE, REV TYPE, DLY TYPE, DLY TIME) belong to the keyboard, not to the preset; they are marked with a teal label and a small **G**.

### Save, WRITE and back to factory

- **BT (tap)** saves over the preset you are playing — factory presets included. Your version is kept apart from the factory one and marked **EDITED**. Up to 128 presets can hold an edited version.
- **BT held 2 s (WRITE)** saves as a new sound in a **USER** slot (top pads the page, bottom pads the slot). If the slot is in use, the screen asks first (**USED: TAP AGAIN**).
- **SEQ REC held 2 s** puts the current preset back to factory. **MENU > SYSTEM > RESTORE ALL** does it for every preset (your USER sounds stay).
- Everything on the panel is part of the preset, including RANGE and LEVEL. An asterisk after the name means "changed, not saved"; a MIDI CC and the FX faders set it too (ARP and HOLD never do).

### USER

32 user slots (USER 1–32) for any of the five synths. Empty slots are skipped by < / >. The USER sound you were playing opens again at power-on.

### Arpeggiator

The **ARP** button turns the arpeggiator on and off (held 0.6 s: its settings — mode, rate, octaves, gate…); **NOTE REPEAT** is **HOLD**: it sustains what you play, with or without the arpeggiator, until you press it again, and OCT− / OCT+ move the held chord. ARP and HOLD are performance switches: they are not saved with the preset and keep running in time when you change preset, so you can switch sounds under a running arpeggio. The arpeggiator follows the keyboard's own tempo (K2 on the ARP pages, or TAP with GLOBE held); it does not follow an incoming MIDI clock.

### FX page

The same on all five synths: VOLUME, REV TYPE (ROOM, HALL, SPRING), REV LEVEL, DLY TYPE (MONO, PING-PONG, STEREO, ANALOG), DLY TIME (20 ms to 1.4 s), DLY LEVEL, DRIVE and INSERT (OFF, SOFT, HARD, FOLD, FUZZ, CRUSH, PHASR, FLANG, CHOR). The FX button's DLY page shows the same DLY TYPE and DLY TIME. VOLUME starts at 7.1 at every power-on, on purpose, as on Jr-106.

### Keys, wheels and MIDI

- **Velocity**: set per synth in MENU > VELO (SYNTH, CURVE: LINEAR, SOFT, HARD, S, OFF; MIN; MAX). By default J-106 plays every note at full level, like the original, and the other four use HARD from a minimum matched to the SMK-37's keys.
- **Mod wheel**: vibrato on all five synths.
- **Program Change** n loads preset n + 1 of the synth you are playing, as PATCH does (your saved version when there is one); J-106 129–256: send Bank Select CC 0 = 1 first (CC 0 = 0 for 1–128); on USER, slot n + 1.
- **Control changes** set cutoff, resonance, attack, decay, release, level, pan, reverb, delay and chorus. **MIDI LEARN** (hold GLOBE and press D4) assigns your controller's CCs to the knobs of the FX, ARP and SCALE pages.

### Emulator and web tools

- **Browser emulator**: the same firmware compiled for the browser, with a simulated SMK-37 (screen, knobs, faders, pads, keys, Web MIDI).: https://livenperf.jimmhy.band/yei/emu/
- **Web installer**: https://livenperf.jimmhy.band/yei/install/
- **Web preset editor**: https://livenperf.jimmhy.band/yei/editor/ — set the order presets come in with < / >, see which presets are edited, send presets back to factory, and back up / restore your edits to a file.

## What changed compared with Jr-106

The Yei Edition starts from Jr-106 v0.7 (commit 9438e28) and keeps its J-106 voice, panel style and screen. On top of it:

- **Four new synths**: J-MINI and J-PRO (the LADDER and POLYMOD engines from LIVEnPERF), J-FISA (Felucca-Engines' WHEEL engine with LIVEnPERF's COMBO registrations) and J-C80 (DUAL, a new engine written for this edition). Each has its own panel, colours, logo and 24 level-matched presets.
- **A table-driven panel framework**: one panel per synth; each synth's presets in one list.
- **New preset storage**: your edits of any preset (BT), back to factory (one or all), and a custom preset order, in a dedicated flash area that the stock firmware, Jr-106 and Felucca do not use. Every write is checked by reading it back, and a power cut at any point leaves the store as it was before or after the save. Saves are refused while the transport is running (STOP FIRST).
- **WRITE asks** before replacing a used USER slot; RANGE and LEVEL are now saved with the sound; the USER slot in use opens again at power-on.
- **Screen**: the eight bars are always shown (no oscilloscope); global knobs are marked; the status bar shows the arpeggiator's mode and HOLD; shorter, clearer messages.
- **Menu**: SYSTEM > RESTORE ALL, with a confirmation.
- **No sequencer**: SEQ, SEQ PLAY and SEQ REC are the synth's own functions on every screen.
- **Arpeggiator**: keeps exact time (a rounding loss per step was fixed), keeps running and keeps the held keys through a preset change; turning ARP on or off hands the held keys over cleanly.
- **Faders** pick up again after the same preset is reloaded.
- **Splash**: the LIVEnPERF boot picture with "Yei Edition" signed across it. MENU > ABOUT shows LIVEnPERF, Yei Edition by Jimmhy Araya, the version and "built on Jr-106, Felucca, KR-106", then the credits.
- **Names on screen**: the 106 engine shows as J-106 on every screen, and the messages no longer name Jr-106 (ON THE PANEL).
- **MIDI**: Program Change loads the preset the panel would load (your saved version, in the synth's own list; Bank Select for J-106 129–256); CCs and the FX faders mark the preset changed (ARP and HOLD don't).
- **FX button, DLY page**: shows the delay this edition uses (DLY TYPE, DLY TIME) instead of the base firmware's unused one.
- **No clicks** on live changes (per-sample ramps), HOLD as on the 106 (on NOTE REPEAT), synth jump (< / > held, pad 16), velocity per synth with MIN / MAX, install-cut protection, mod wheel vibrato on every synth, FADER BANK ENV / FX.
- **Own package identity** for each model, so the keyboard's own stock package still installs over it.
- **Web**: browser emulator, web installer and web preset editor (SysEx commands 82–89).

## Install

1. **Update the keyboard to M-VAVE's stock firmware V016** with M-VAVE's updater (M-UPGRADE), and **keep that V016 package**: it is your way back.
2. **Back up the keyboard's flash.**
3. Open the **web installer**: https://livenperf.jimmhy.band/yei/install/ (Chrome or Edge on a computer, with Web MIDI)
4. Use the package for **your model** — the installer only takes a package made for the connected model:
   - SMK-37 Pro: `livenperf-yei-smk37-pro-0.3.fwsc` (identity SMK-37 Pro_568030)
   - SMK-37 Elite: `livenperf-yei-smk37-elite-0.3.fwsc` (identity SMK-37 Elite_568030)
5. **Keep the USB cable connected** (directly, without a hub) until the keyboard restarts. If an update is cut, power the keyboard on again: it returns to update mode and the installer can finish. Updating from 0.2 is protected; updating from 0.1 is not, so keep the cable in.
6. Your edited presets, USER sounds and preset order are kept when you update from 0.2.

The first start clears the stock firmware's settings in the shared data area.

**Going back:** open M-UPGRADE, choose **your model's own stock V016 package** (the Elite uses the Elite one, not the Pro's) and start the upgrade. Going back to stock has not been tried yet with the Yei Edition.

SHA-256 checksums: see SHA256SUMS in the release assets.

## Known limitations

- **Beta.** Tested on an SMK-37 Elite; the Pro build is untested on hardware.
- No sequencer (by design in this edition).
- Saving is not possible while the transport is running: stop first.
- Up to 128 edited presets and 32 USER slots.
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
