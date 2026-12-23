# LIVEnPERF Yei Edition 0.6.6 (beta)

**Eleven synths in one firmware for the M-VAVE SMK-37 Pro and Elite, all played the same way — built on Jr-106 by FLM Firmware Lab (Fabio Lopes Music).**

> **Beta.** 0.6.6 has been measured on an SMK-37 Elite: every preset of the eleven synths with an 8-note chord, no late audio and no note dropped, 73 % of the processor at most. The SMK-37 Pro package is the same firmware but has not been tried on a Pro yet. Installing custom firmware is at your own risk: back up your keyboard's flash and keep M-VAVE's stock V016 package for your model at hand.

This is the first public release since 0.3: everything prepared in 0.4, 0.5 and 0.6 comes with it.

## What's new since 0.3

### Six more synths

| Synth | What it is | Presets |
| --- | --- | --- |
| **J-CZ1** | phase distortion, after the digital synths of the mid-1980s: eight waves, two lines, ring and noise modulation | 1–24 |
| **J-B3** | tonewheel organ: drawbar registrations, percussion, key click, stereo rotary | 1–24 |
| **J-BEAT** | electronic drums, every hit synthesized: no samples, no patterns | 1–24 |
| **J-8** | eight-voice polysynth after the classic of 1981: SYNC, CROSS MOD, 12 / 24 dB filter, two envelopes | 1–64 |
| **J-DX7** | six-operator FM, 32 algorithms | 1–64 |
| **J-OBX** | eight-voice polysynth after the 1980 classic: 12 dB filter or 4 POLE, SYNC with its own sweep | 1–48 |

With J-106 (1–256), J-MINI, J-PRO, J-C80 and J-FISA (1–24 each) that makes 600 presets.

### The first five, closer to the originals

- **J-106**: envelope, LFO, filter and pulse width follow the original's service manual, and the chorus keeps the dry sound and adds to it, as on the original.
- **J-MINI**: plays chords (pad 12 VOICE: POLY, MONO, LEGATO); the filter has its own contour, up to 8 octaves; oscillator 3 has its own interval and wave.
- **J-PRO**: the filter has its own envelope, which also drives POLY MOD; cleaner SYNC, deeper POLY MOD.
- **J-C80**: SINE LEVEL, a filter envelope, two resonant filters that follow the keys, RING MOD, and touch that makes a sound brighter.
- **J-FISA**: the rotary is in stereo and slows down to a stop when you switch it off.
- Several synths were also compared, note by note, with recordings of the real instruments: J-106, J-PRO, J-C80, J-CZ1 and J-OBX.

### Playing

- **SEQ PLAY / SEQ REC** go to the synth before / the next one; **both together** go to J-FAV. Pad 16 is now **TAP** (tempo of the arpeggiator and the delay).
- **J-FAV** is the new name of USER: up to 32 favourites from any synth. Hold **BT** 2 s to save the sound you are playing there.
- **Pads 1 and 3** are a function of each synth (HPF, DRIVE, POLY MOD, VOICE, CHORUS ...), and the pads' light shows the state: dark is off, full is on, steps in between for pads with more options. The page of knobs is on **KNOB BANK**.
- **PARA** lists every parameter with its value. **GLOBE** is MIDI LEARN.
- **SCALE** changes the arpeggiator's type and **CHORD** its rate. **HOLD** (NOTE REPEAT) works with the arpeggiator.
- **SEQ** switches one function of each synth on and off (vibrato, rotary speed, DCW OPEN ...).
- **LEVEL** (the sound's own) is the last knob of the FX page. **INSERT**, one more effect, is the first knob of the FX page, except on J-106 (DCO, knob 5), J-FISA (VOICES, knob 8) and J-B3 (BARS, knob 8). Seven reverbs: ROOM, HALL, SPRING, PLATE, CATHEDRAL, AMBIENCE, STUDIO. The fourth fader of the FX bank is **CHORUS** (on J-BEAT, DRIVE).
- **LIM**, at the bottom of the screen, shows how many dB the output limiter takes off.
- **MENU > VELO** adds EXTRA SOFT and EXTRA HARD, and the pitch bend range of each synth (1 to 12 semitones; J-BEAT's drums do not bend).

### Sound and saving

- All the factory sounds are about as loud as each other, and four notes at full VOLUME stay clear of the limiter.
- No clicks when you change preset or synth with notes sounding, when a note is struck again, or when an effect changes type.
- **GLIDE** can be heard now, in every mode, up to 3 s.
- **Saving no longer cuts the sound**: it waits for a short silence (SAVE: WHEN QUIET), or, if you go on playing, fades the sound down for a moment after 5 s. BT asks for a second tap (SAVE? BT AGAIN).
- The keyboard comes back on the sound and the VOLUME you left.
- New synth screen, with the battery's percent.

## Coming from 0.3

**What you saved stays.** Your edited presets, your USER sounds (now J-FAV), the preset order you set in the web editor and your velocity settings are all read by 0.6.6. We checked it on a computer with a memory written by 0.3: 100 edited presets, 25 USER sounds and a custom order came back with every value the same. Updating from 0.3 has not been tried on a keyboard, so **make a backup in the web editor first**.

What you will notice:

- **Your saved J-106 sounds that use the chorus play louder**, about 5 dB as a rule: lower LEVEL (FX, knob 8) and save again. Your saved sounds of the other synths keep the level they had, and the new factory sounds are quieter than they were in 0.3, so yours can stand out.
- **A saved sound with GLIDE glides more slowly.**
- **A sound you saved keeps its older character.** For the new version of a preset, hold **SEQ REC** 2 s (BACK TO FACTORY): it deletes your version of that preset.
- **Some preset numbers move**: INIT is now the last of J-MINI and J-PRO, so what was J-MINI 5–24 is now 4–23, and J-PRO 6–24 is now 5–23, also for Program Change. Your versions stay with their sounds.
- **Controls that moved**: pad 16 was SYNTH (now SEQ PLAY / SEQ REC), pad 1 was KNOBS (now KNOB BANK), pad 3 was MANUAL (gone: a fader takes over once it reaches the value).
- **HOLD** no longer sustains without the arpeggiator.
- **MENU has no DISPLAY tab any more.** SCREEN OFF and LEDS keep what you set in 0.3 and cannot be changed in 0.6.6: before you update, set SCREEN OFF to NEVER, and LEDS as you like. Colours, STYLE, LARGE and ANIM are fixed; CLICK and COUNT-IN are off.

**Going back to 0.3**: make a backup in the web editor first. 0.3 does not know the six new synths, and saving there can lose your versions of them. Saving there also puts EXTRA SOFT and EXTRA HARD back to the factory curve.

## Install

1. **Update the keyboard to M-VAVE's stock firmware V016** with M-VAVE's updater (M-UPGRADE), and **keep that V016 package**: it is your way back.
2. **Back up the keyboard's flash**, and your sounds in the web editor if you already use the Yei Edition: https://livenperf.jimmhy.band/yei/editor/
3. Open the **web installer**: https://livenperf.jimmhy.band/yei/install/ (Chrome or Edge on a computer, with Web MIDI)
4. Use the package for **your model** — the installer only takes a package made for the connected model:
   - SMK-37 Pro: `livenperf-yei-smk37-pro-0.6.6.fwsc` (identity SMK-37 Pro_568066)
   - SMK-37 Elite: `livenperf-yei-smk37-elite-0.6.6.fwsc` (identity SMK-37 Elite_568066)
5. **Keep the USB cable connected** (directly, without a hub) until the keyboard restarts. If an update from 0.2 or later is cut, power the keyboard on again: it returns to update mode and the installer can finish.

Coming from the stock firmware or another one, the first start clears the settings and sounds that firmware kept in the shared data area.

**Going back to stock:** open M-UPGRADE, choose **your model's own stock V016 package** and start the upgrade. This has not been tried yet with the Yei Edition.

SHA-256 checksums: see SHA256SUMS in the release assets.

**Try it first in the browser:** https://livenperf.jimmhy.band/yei/emu/ · **Manual:** https://livenperf.jimmhy.band/yei/manual/

## Known limitations

- **Beta**: see the note at the top.
- J-B3 and J-DX7 can give a faint tick in two cases: J-B3's Organ Bass going back to a held note, and J-DX7's FEEDBACK moved from end to end at once.
- J-MINI in POLY can reach the limiter with a loud chord: lower its LEVEL.
- Up to 128 edited presets and 32 favourites. The web editor's backup does not carry a J-DX7 voice sent to the keyboard and saved over a preset.
- No sequencer (by design in this edition). MIDI over USB only; the TRS jack is not used.
- SMK-37 Pro and Elite only.

## Credits

- **Jr-106** by FLM Firmware Lab (Fabio Lopes Music) — the base: J-106 voice, panel and screen.
- **Felucca** by Leo Kuroshita (Hügelton Instruments) — the firmware Jr-106 is built on, the drum voices (J-BEAT) and the FM engine (J-DX7), which comes from Dexed's msfa.
- **SMK-37 port** of Felucca by M. Geisler (genkigenki).
- **Ultramaster KR-106** by Karl LaRocca and David Mansfield — the J-106 voice model and factory patch data.
- **Felucca-Engines** — the WHEEL engine (J-FISA, J-B3).
- **Mini-Ju08** by Stephane Schmitz — the J-8 voice and its patches.
- **MAME's `upd933.cpp`** by Devin Acker — the description of the sound chip J-CZ1 follows.
- **LIVEnPERF** (Jimmhy Araya) — the J-MINI, J-PRO, J-C80, J-CZ1 and J-OBX engines and the Yei Edition itself.

Source code: https://github.com/jimmhyaraya/livenperf-yei · every change: CHANGELOG.md · provenance: CREDITS.md, LICENSING.md, NOTICE-JR106.md, UPSTREAM-YEI.txt.

## Licence

**GPL-3.0-only**, with the licences of the parts named in LICENSING.md. No warranty.

---

*Roland, Juno, Jupiter, Moog, Minimoog, Sequential, Prophet, Yamaha, CS-80, DX7, Casio, Oberheim, Hammond and Farfisa are trademarks of their owners. The synths in this firmware are inspired by classic instruments; LIVEnPERF Yei Edition is not affiliated with those companies, nor with M-VAVE.*
