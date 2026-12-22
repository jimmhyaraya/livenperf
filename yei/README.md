# LIVEnPERF Yei Edition

**Eight classic-inspired synths for the M-VAVE SMK-37 Pro and Elite**, by Jimmhy Araya — free, open-source custom
firmware (GPL-3.0-only), built on [Jr-106](https://github.com/fabiolopesmusic/Jr-106) by FLM Firmware Lab
(Fabio Lopes Music).

![LIVEnPERF Yei Edition](docs/fmhub.png)

> **Status:** beta (v0.4). Tested on the SMK-37 Elite. Installing custom firmware is **at your own risk**: keep a
> backup of your flash and M-VAVE's stock package (V016) at hand to go back.

## The synths

| Synth | Inspired by | Engine |
| --- | --- | --- |
| J-106 | a 1984 six-voice polysynth and its 1982 sibling (presets 1-256) | JUNO (Jr-106) |
| J-MINI | a classic three-oscillator mono synth | LADDER (LIVEnPERF) |
| J-PRO | a classic five-voice polysynth with poly-mod | POLYMOD (LIVEnPERF) |
| J-FISA | a 60s transistor combo organ | WHEEL, combo registrations |
| J-C80 | a classic eight-voice dual-layer polysynth | DUAL |
| J-CZ1 | the 1980s phase-distortion digital synths | PHASE |
| J-B3 | a classic tonewheel organ with a rotary speaker | TONE (WHEEL, tonewheel registrations) |
| J-BEAT | electronic drums after the classic drum machines, every hit synthesized | DRUM (Felucca) |
| J-FAV | your favourites (0.6): up to 32 sounds of any synth, saved by you, each playing on its own synth's panel | - |

Every synth has the same layout: eight knobs in three pages (pad 1 changes page), its parameters always on screen as
bars, its switches on the lit pads (and on the PADS page), the faders as the envelope or the FX, the arpeggiator on the ARP
button, SEQ as the synth's own function and SEQ PLAY / SEQ REC to change synth (0.6). There is no sequencer, no drum patterns and no samples
(0.4: only synths). **PARA** (0.4) lists the eight knobs of all three pages with their values at once, its LED lit; it stays
open while pad 1 changes the page (0.5); a tap again, or PATCH, goes back to the bars.

### The faders

The four faders play the selected synth (the Yei plays one part). **FADER BANK** switches between two banks; its LED
is lit on FX, and the screen names the bank:

| Bank | Fader 1 | Fader 2 | Fader 3 | Fader 4 |
|---|---|---|---|---|
| ENV | ATTACK | DECAY | SUSTAIN | RELEASE |
| FX | VOLUME (G) | REV LEVEL | DLY LEVEL | DRIVE |

The FX bank sets the same values as the FX page's knobs (their bars follow). A fader takes over only once it reaches
the current value, so nothing jumps: until then the screen says the value and UP or DOWN. A value changed since by
anything else (a knob, another preset, MIDI) has to be reached again. As with the knobs, REV LEVEL, DLY LEVEL and DRIVE
are the preset's (the asterisk); VOLUME is global.

### The knobs and pads of each synth

What the firmware does (yei_panels_*.c; where it differs from the design's table, this is what the engine has).
K1..K8 are the eight knobs of the page shown; pad 1 (KNOBS) or KNOB BANK changes page: 1 -> 2 -> FX -> PADS -> 1
(KNOB BANK lit on any page but the first). **PADS** (0.3) shows the 16 pads as two rows of eight, as on the keyboard,
each in the colour its LED shows (filled when on, an outline in its colour when off; RANGE, KNOBS and LFO WAVE
filled at their brightness) with its short name under it, so you can see every switch at a glance; the screen follows
each pad you press. On the PADS page K1..K8 keep editing the FX page (the page shown
before it), its knob's name and value on the line above the pads. **(G)**: a global control, not part of the
preset (not saved with it, the same on every preset): its label is drawn in teal with a small G after its name. Every
other knob and pad is the preset's (BT saves it), but HOLD and ARP (played, not saved). Pad 2 RANGE steps 32' 16' 8' 4'.
0.3: the same places on every synth: pad 1 KNOBS, 2 RANGE, 3 TAP TEMPO (0.4; it was MANUAL), 16 SYNTH (the next synth; lit in the colour of the synth played), the others white; 13 LFO TRIG on J-106, J-MINI and J-C80 (J-PRO: PM>FILT)
(J-106, J-MINI, J-C80), 15 LFO WAVE (J-MINI, J-PRO, J-C80: SINE SAW SQUARE S&H, the LED's brightness says which);
the rest in the synth's colour, full (its sound's switches) or light (chorus, OSC 2, POLY MOD, the registrations, the
LFO). A pad switches; a knob sets an amount: no knob repeats a pad (0.3: the wave, route and registration knobs gave
their place to LFO DELAY, UNISON DETUNE, LFO > AMP, SPREAD and CHORUS). GLIDE, OSC 3, VIB ON, PERC and CHORUS switch
what their knob sets on and off. KNOBS (0.3.1) lights in the colour of the page shown (its bars' colour; FX its own), PADS white.
**FADERS ENV / FX** (0.3): the footer always shows what the four faders move (FADER BANK): ENV (white: ATTACK DECAY
SUSTAIN RELEASE) or FX (blue: VOLUME REVERB DELAY DRIVE).
**ARP button** (0.3): a tap switches the arpeggiator on and off (pad 15 did it before); its LED is lit while it is
on, and flashes with the beat while it plays. **Held 0.6 s**, it opens the arpeggiator's settings (the ARP pages:
mode, rate, octaves, gate ..; held again, the next page), as a tap did before. (0.5) **SCALE** steps the arpeggio's
type (from off it starts it) and **CHORD** its rate (1/4, 1/8, 1/8T, 1/16, 1/16T, 1/32).
**HOLD** (the **NOTE REPEAT** button, next to ARP; 0.5: only with the arpeggiator) latches the arpeggio: a tap
switches it, its LED is lit while it is on (played, not saved). With the ARP off it says HOLD: ARP IS OFF; switching
the ARP off turns HOLD off too.
**SEQ** (0.5) is a switch of each synth's own function (the table below): a tap on, its LED lit; a tap again off;
another preset turns it off. (0.6) **SEQ PLAY** goes to the synth before, **SEQ REC** to the next (see Presets); both
together go straight to J-FAV.

| Synth | SEQ |
|---|---|
| J-106 | VIBRATO |
| J-MINI | GLIDE |
| J-PRO | VIBRATO |
| J-FISA | ROTARY SPEED |
| J-C80 | TOUCH |
| J-CZ1 | DCW OPEN |
| J-B3 | ROTARY SPEED |
| J-BEAT | DRIVE |

#### J-106

| Page | K1 | K2 | K3 | K4 | K5 | K6 | K7 | K8 |
|---|---|---|---|---|---|---|---|---|
| VCF | FREQ | RES | ENV | KYBD | VCF LFO | HPF | LFO RATE | LFO DELAY |
| DCO | DCO LFO | PWM | SUB | NOISE | VCA LEVEL | PORTA | TUNE (G) | - |
| FX | VOLUME (G) | REV TYPE (G) | REV LEVEL | DLY TYPE (G) | DLY TIME (G) | DLY LEVEL | DRIVE | INSERT |

Pads: 1 KNOBS, 2 RANGE, 3 TAP, 4 PULSE, 5 SAW, 6 PWM, 7 ENV +/-, 8 VCA, 9 CHORUS OFF, 10 CHORUS I, 11 CHORUS II, 12 CHORUS I+II, 13 LFO TRIG, 14 GLIDE (PORTA's time), 15 UNISON, 16 SYNTH

#### J-MINI

| Page | K1 | K2 | K3 | K4 | K5 | K6 | K7 | K8 |
|---|---|---|---|---|---|---|---|---|
| OSC | OSC 2 WAVE | LFO DELAY | PULSE WIDTH | DETUNE | OSC 2 LEVEL | OSC 3 LEVEL | GLIDE | MIXER DRIVE |
| FILTER | CUTOFF | EMPHASIS | CONTOUR | LFO > FILTER | LFO RATE | LFO > PITCH | TUNE (G) | LEVEL |
| FX | VOLUME (G) | REV TYPE (G) | REV LEVEL | DLY TYPE (G) | DLY TIME (G) | DLY LEVEL | DRIVE | INSERT |

Pads: 1 KNOBS, 2 RANGE, 3 TAP, 4 SAW, 5 TRI, 6 SQR, 7 PULSE (OSC 1's wave), 8 GLIDE, 9 OSC 2 +7, 10 OSC 2 +12, 11 OSC 2 -12, 12 LEGATO, 13 LFO TRIG, 14 OSC 3 (on / off, its level kept), 15 LFO WAVE, 16 SYNTH. OSC 2 WAVE (K1) moves its wave only (SAW TRI SQR PLS), the interval stays the pads'

#### J-PRO

| Page | K1 | K2 | K3 | K4 | K5 | K6 | K7 | K8 |
|---|---|---|---|---|---|---|---|---|
| OSC | LFO DELAY | UNI DETUNE | OSC B TUNE | OSC B LEVEL | PULSE WIDTH | GLIDE | TUNE (G) | LEVEL |
| MOD+FLT | CUTOFF | RESONANCE | FILTER ENV | POLY MOD | LFO > AMP | LFO RATE | LFO > PITCH | LFO > FILTER |
| FX | VOLUME (G) | REV TYPE (G) | REV LEVEL | DLY TYPE (G) | DLY TIME (G) | DLY LEVEL | DRIVE | INSERT |

Pads: 1 KNOBS, 2 RANGE, 3 TAP, 4 A SAW, 5 A PULSE, 6 SYNC, 7 B SAW, 8 B TRI, 9 B PULSE, 10 B LO FREQ, 11 PM>FREQ, 12 PM>PW, 13 PM>FILT, 14 GLIDE, 15 LFO WAVE, 16 SYNTH (UNI DETUNE: the unison spread; 0.6: UNISON's switch left SEQ PLAY, its place to be chosen)

#### J-FISA

| Page | K1 | K2 | K3 | K4 | K5 | K6 | K7 | K8 |
|---|---|---|---|---|---|---|---|---|
| VOICES | SPREAD | SUB 16' | BODY 8' 4' | TOP | PERCUSSION | KEY CLICK | DRIVE | LEVEL |
| VIBRATO | VIB DEPTH | VIB RATE | ROTARY (0.4) | VIB DELAY | CHORUS | REVERB | TREMOLO | GLIDE |
| FX | VOLUME (G) | REV TYPE (G) | REV LEVEL | DLY TYPE (G) | DLY TIME (G) | DLY LEVEL | DRIVE | INSERT |

Pads: 1 KNOBS, 2 RANGE, 3 TAP, 4 VIB ON, 5 PERC, 6 ROTARY, 7 BASS, 8 SOLO, 9 GARAGE, 10 SKA, 11 SURF, 12 PSYCH, 13 BRIGHT, 14 DEEP, 15 MELLOW, 16 SYNTH

#### J-C80

| Page | K1 | K2 | K3 | K4 | K5 | K6 | K7 | K8 |
|---|---|---|---|---|---|---|---|---|
| LAYERS | CHORUS | LFO DELAY | DETUNE II | BALANCE | PULSE WIDTH | PWM | TREMOLO | GLIDE |
| FILTER | BRILLIANCE | RESONANCE | HPF | INITIAL LVL | ATTACK LVL | LFO RATE | LFO > PITCH | LFO > FILTER |
| FX | VOLUME (G) | REV TYPE (G) | REV LEVEL | DLY TYPE (G) | DLY TIME (G) | DLY LEVEL | DRIVE | INSERT |

Pads: 1 KNOBS, 2 RANGE, 3 TAP, 4 I SAW, 5 I PULSE, 6 I SINE, 7 II SAW, 8 II PULSE, 9 II SINE, 10 UNISON, 11 CHORUS (on / off, K1's amount kept), 12 MONO (POLY <-> LEGATO), 13 LFO TRIG, 14 GLIDE, 15 LFO WAVE, 16 SYNTH (the layers' balance: K4)

#### J-CZ1 (0.4, a new engine in 0.6)

| Page | K1 | K2 | K3 | K4 | K5 | K6 | K7 | K8 |
|---|---|---|---|---|---|---|---|---|
| DCO | WAVE 2 | DCW | DCW ENV | DETUNE | LINE 2 WAVE | LINE 2 PITCH | LINE 2 LEVEL | CHORUS |
| ENV | DCW ATTACK | DCW DECAY | DCW SUSTAIN | DCW RELEASE | DCW KEY FLW | VIB DEPTH | LFO RATE | LFO DELAY |
| FX | LEVEL | REV TYPE (G) | REV LEVEL | DLY TYPE (G) | DLY TIME (G) | DLY LEVEL | DRIVE | INSERT |

Pads: 1 KNOBS, 2 RANGE, 3 TAP, 4-11 WAVE 1 (SAW, SQUARE, PULSE, DOUBLE SINE, SAW-PULSE, RES SAW, RES TRI, RES TRAP), 12 RING/NOISE (line 2: MIX -> RING -> NOISE), 13 UNISON, 14 GLIDE, 15 DCW ENV (lit: the DCW envelope is its own, the ENV page's four knobs; dark: it follows the faders), 16 SYNTH

0.6: the waves, the DCW bend, the envelopes' curves, ring and noise modulation follow the arithmetic of the 1980s
phase-distortion instruments' sound chip (after the description in MAME's `upd933.cpp`, see [CREDITS.md](CREDITS.md)).
WAVE 2 alternates with WAVE 1 every other cycle; line 2 is a second oscillator with its own wave, pitch (0 to 48
semitones above line 1), level and DETUNE. The four faders are the amp's envelope (the level moves in dB, as the
instrument's); the DCW envelope is the faders' until pad 15 gives it its own four knobs. A sound saved before 0.6
keeps its values and plays on the new engine: one line, the DCW envelope on the faders, brighter at the same DCW
(the bend now reaches the instrument's full range), the resonance waves sweep about three times higher; its SUB OSC
and FOLD still sound but have no knob.

#### J-B3 (0.4)

| Page | K1 | K2 | K3 | K4 | K5 | K6 | K7 | K8 |
|---|---|---|---|---|---|---|---|---|
| BARS | REGISTRATION | SUB 16' 5' | BODY 8' 4' | TOP | PERCUSSION | KEY CLICK | DRIVE | LEVEL |
| ROTARY | ROTARY | VIB DEPTH | VIB RATE | CHORUS | REVERB | TREMOLO | SPREAD | TUNE (G) |
| FX | VOLUME (G) | REV TYPE (G) | REV LEVEL | DLY TYPE (G) | DLY TIME (G) | DLY LEVEL | DRIVE | INSERT |

Pads: 1 KNOBS, 2 RANGE, 3 TAP, 4 PERC, 5 ROTARY, 6 BASS, 7 VIB ON, 8-14 registrations (FULL, GOSPEL, BLUES, JAZZ, ROCK, SMOOTH, FLUTE), 15 CHORUS, 16 SYNTH

#### J-BEAT (0.5)

The keys play the General MIDI drum map, the kick on the first C. No patterns, no sequencer.

| Page | K1 | K2 | K3 | K4 | K5 | K6 | K7 | K8 |
|---|---|---|---|---|---|---|---|---|
| KIT | KIT | TUNE | TONE | DECAY | SNAP | ACCENT | KICK | DRIVE |
| MIX | KICK | SNARE | CLAP | HAT CL | HAT OP | TOM | RIM | BELL |
| FX | LEVEL | REV TYPE (G) | REV LEVEL | DLY TYPE (G) | DLY TIME (G) | DLY LEVEL | DRIVE | INSERT |

Pads: 1 KNOBS, 2 RANGE, 3 TAP, 4-15 KICK, SNARE, CLAP, RIM, HAT CL, HAT OP, TOM L, TOM M, TOM H, BELL/CYM (the kit's own: a cowbell or a cymbal), KICK 2, SNARE 2, 16 SYNTH

J-FISA's 8 COMBO registrations are all on pads (0.3): SOLO GARAGE SKA SURF PSYCH BRIGHT DEEP MELLOW; the vibrato's
speed is VIB RATE (K2 of VIBRATO). A pad that switches something off and on again (GLIDE, J-MINI OSC 3, J-FISA VIB ON
and PERC, J-C80 CHORUS, J-PRO B LO FREQ) puts back the value the preset had; after another preset is loaded, its
default.

### Velocity (0.2; 0.3: MIN and MAX)

Each synth has its own velocity setting, a keyboard setting (not part of the preset), as LIVEnPERF's GLO > VELO:
**MENU > VELO** (hold PATCH 0.7 s for MENU). **SYNTH** picks the synth (the one you are playing when the menu
opens); **CURVE** its curve: **LINEAR**, **SOFT** (up fast, then slow: a light touch plays louder), **HARD** (slow,
then up: loud takes a harder touch), **EXTRA SOFT** and **EXTRA HARD** (0.4: the same, stronger), **S** (soft at both ends), **OFF** (every note at MAX, as the Juno-106);
**MIN** and **MAX** the range the curve gives (1-127): raise MIN so the softest touch still sounds, lower MAX to tame
the hardest. Factory: J-106 OFF; J-MINI, J-PRO, J-FISA, J-C80, J-CZ1, J-B3 and J-BEAT HARD with MIN 63 / 57 / 55 / 55 / 55 / 55 / 40 and MAX 127 (the
values LIVEnPERF measured on the SMK-37's keys). Keys, MIDI IN, the steps and the arpeggiator all go through it; it
reaches what velocity already does on each engine (the level, and the filter's accent over 110). Kept with the
settings (`firmware/src/yei_velo.h`). **BEND** (0.4) sets each synth's pitch bend range, 1-12 semitones (factory 2).

## Presets

There are no groups or banks (0.3). Each synth has its presets numbered 1, 2, 3 .. in a row: J-106 1-256 (the
Juno-106's and the Juno-60's sounds, 106 or 60 under its name), J-MINI, J-PRO, J-FISA, J-C80, J-CZ1, J-B3 and J-BEAT 1-24 each. Your favourites are their own list,
**J-FAV** 1-32 (0.6; USER before): empty as shipped, any synth's sound saved there with BT held 2 s (a copy: editing
the original later does not change it). The status line shows the synth (J-FAV: the synth its sound plays); the
footer (0.4) the number, with EDITED above it when it is your version (or J-FAV, 106 / 60).

- **< / >** step to the previous / next preset of the synth you are playing (on the button's release), round inside
  it: after J-MINI's last comes J-MINI 1. On J-FAV they step through your favourites (the empty slots skipped). They
  follow the order the web editor sets, kept to that synth.
- **SEQ REC** (0.6) and **pad 16 SYNTH** go to the next synth, J-106 -> J-MINI -> J-PRO -> J-FISA -> J-C80 -> J-CZ1 -> J-B3 -> J-BEAT -> J-FAV -> J-106,
  **SEQ PLAY** (0.6) to the one before, each on the preset you played last there since power-on, else its first; the
  screen shows its name. While J-FAV is empty it is a stop that says J-FAV EMPTY: HOLD BT (the sound does not change).
  **SEQ PLAY and SEQ REC together** go straight to J-FAV. **< / > held 0.6 s** does the same as SEQ REC / SEQ PLAY.
- **PATCH** (tap) turns the pads into the preset browser of the synth you are playing: the top row the pages of 8 (pad 1
  presets 1-8, pad 2 9-16 .. pad 8 57-64), the bottom row the 8 presets of the page (tap one to load it); the screen
  lists the page, its numbers and names. **OCT- / OCT+** show the 64 before / after (J-106: 1-64, 65-128, 129-192,
  193-256), and past the first / last the synth before / after (J-FAV only once it holds a sound), so every preset is reachable without leaving PATCH.
  PATCH again: the pads are the switches.
- **An unsaved edit** (the asterisk) is never lost to a stray tap: SYNTH or a PATCH pad first shows NOT SAVED: AGAIN
  TO GO, and a second tap of the same pad within 2 s loads (< > and Program Change load at once).
- **MIDI Program Change** n loads preset n + 1 of the synth you are playing (PC 0 = 1; J-106 129-256: Bank Select CC 0 = 1 first, then PC 0-127; CC 0 = 0 for 1-128; J-FAV: its slot
  n + 1, an empty one ignored); a number past the synth's last is ignored.
- **BT** (tap) saves over the preset you are playing, with no question: your version is kept apart from the factory
  one and marked EDITED. **SEQ REC held 2 s** puts it back to factory (a tap: the next synth); **MENU > RESTORE ALL** does it for every
  preset.
- **BT held 2 s** saves the sound into J-FAV: the top pads choose the page (1-8 .. 25-32), the bottom pads the slot; an
  occupied slot asks for a second tap.
- The web editor can set the order the presets come in (SysEx commands 82-89, see `web/EDITOR_PROTOCOL.md`); it shows
  each preset with its synth and number. Inside, the presets keep their numbers of 0.2 (group * 64 + bank * 8 + n): your
  edited presets and the order survive the update.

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
