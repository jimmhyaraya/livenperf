# LIVEnPERF Yei Edition

**Eleven classic-inspired synths for the M-VAVE SMK-37 Pro and Elite**, by Jimmhy Araya — free, open-source custom
firmware (GPL-3.0-only), built on [Jr-106](https://github.com/fabiolopesmusic/Jr-106) by FLM Firmware Lab
(Fabio Lopes Music).

![LIVEnPERF Yei Edition](docs/fmhub.png)

> **Status:** beta (v0.6). Tested on the SMK-37 Elite. Installing custom firmware is **at your own risk**: keep a
> backup of your flash and M-VAVE's stock package (V016) at hand to go back.

## The synths

| Synth | Inspired by | Engine |
| --- | --- | --- |
| J-106 | a 1984 six-voice polysynth and its 1982 sibling (presets 1-256) | JUNO (Jr-106) |
| J-MINI | a classic three-oscillator mono synth | LADDER (LIVEnPERF) |
| J-PRO | a classic five-voice polysynth with poly-mod | POLYMOD (LIVEnPERF) |
| J-FISA | a 60s transistor combo organ | WHEEL, combo registrations |
| J-C80 | a classic eight-voice dual-layer polysynth | DUAL |
| J-CZ1 | the 1980s phase-distortion digital synths | PHASE, on its own new engine since 0.6 (`eng_cz.c`) |
| J-B3 | a classic tonewheel organ with a rotary speaker | TONE (WHEEL, tonewheel registrations) |
| J-BEAT | electronic drums after the classic drum machines, every hit synthesized | DRUM (Felucca) |
| J-8 (0.6) | a classic eight-voice, two-oscillator polysynth of 1981 | JU8 (the voice of Mini-Ju08) |
| J-DX7 (0.6) | the six-operator digital FM synths of the mid-1980s | FM6 (Felucca, on Dexed's msfa) |
| J-OBX (0.6) | a classic eight-voice polysynth of 1980 with a 12 dB filter | OBX |
| J-FAV | your favourites (0.6): up to 32 sounds of any synth, saved by you, each playing on its own synth's panel | - |

Every synth has the same layout: eight knobs in three pages (pad 1 changes page), its parameters always on screen as
bars, its switches on the lit pads (and on the PADS page), the faders as the envelope or the FX, the arpeggiator on the ARP
button, SEQ as the synth's own function and SEQ PLAY / SEQ REC to change synth (0.6). There is no sequencer, no drum
patterns and no samples (0.4: only synths). **PARA** (0.4) lists the eight knobs of all three pages with their values at
once, its LED lit; it stays open while pad 1 changes the page (0.5); a tap again, or PATCH, goes back to the bars.

### The faders

The four faders play the selected synth (the Yei plays one part). **FADER BANK** switches between two banks; its LED
is lit on FX, and the screen names the bank:

| Bank | Fader 1 | Fader 2 | Fader 3 | Fader 4 |
|---|---|---|---|---|
| ENV | ATTACK | DECAY | SUSTAIN | RELEASE |
| FX | VOLUME (G) | REV LEVEL | DLY LEVEL | DRIVE |

ENV is the envelope of the synth's level. On J-8 it is ENV-2 and on J-OBX the amplitude's (each has another envelope on
its second page); on J-DX7 it moves the carriers' envelopes, from the sound's own; on J-CZ1 it is the amp's, and the DCW
envelope's too until pad 15 gives that one its own.

The FX bank sets the same values as the FX page's knobs (their bars follow). A fader takes over only once it reaches
the current value, so nothing jumps: until then the screen says the value and UP or DOWN. A value changed since by
anything else (a knob, another preset, MIDI) has to be reached again. As with the knobs, REV LEVEL, DLY LEVEL and DRIVE
are the preset's (the asterisk); VOLUME is global.

### The knobs and pads of each synth

What the firmware does (yei_panels_*.c; where it differs from the design's table, this is what the engine has).
K1..K8 are the eight knobs of the page shown; pad 1 (KNOBS) or KNOB BANK changes page: 1 -> 2 -> FX -> PADS -> 1
(KNOB BANK lit on any page but the first); the **FX** button goes straight to the FX page. **PADS** (0.3) shows the 16
pads as two rows of eight, as on the keyboard, each in the colour its LED shows (filled when on, an outline in its
colour when off; RANGE, KNOBS, LFO WAVE and the other pads with several positions filled at their brightness) with its
short name under it, so you can see every switch at a glance; the screen follows each pad you press, and its last line
says what SEQ does. On the PADS page K1..K8 keep editing the page shown before it, FX, its knob's name and value on the
line above the pads. **(G)**: a global control, not part of the
preset (not saved with it, the same on every preset): its label is drawn in teal with a small G after its name. Every
other knob and pad is the preset's (BT saves it), but HOLD and ARP (played, not saved).

The same places on every synth (0.3): pad 1 KNOBS, 2 RANGE, 3 TAP TEMPO (0.4: from the third tap; it was MANUAL),
16 SYNTH (the next synth; lit in the colour of the synth played), the general ones white. RANGE steps 32' 16' 8' 4';
on J-106 16' 8' 4', on J-8 16' 8' 4' 2'. LFO TRIG is pad 13 on J-106, J-MINI and J-C80. LFO WAVE steps SINE, SAW, SQUARE,
S&H and its LED's brightness says which: pad 15 on J-MINI, J-PRO, J-C80 and J-OBX (there SINE, SQUARE, S&H), 14 on
J-DX7, 12 on J-8. The rest are in the synth's colour, full (its sound's switches) or light (the modulation, the
registrations, the LFO ..). A pad switches, a knob sets an amount. A pad that switches something off and on again (GLIDE,
J-MINI OSC 3, VIB ON, PERC, CHORUS, J-PRO B LO FREQ, J-OBX NOISE and TRACK, J-DX7 TREMOLO) puts back the value the preset
had; after another preset is loaded, its default. KNOBS (0.3.1) lights in the colour of the page shown (FX its own),
on J-106 always blue; on PADS in the synth's colour.

**The FX page** is the same on every synth (0.6: LEVEL is its last knob on all of them):

| Page | K1 | K2 | K3 | K4 | K5 | K6 | K7 | K8 |
|---|---|---|---|---|---|---|---|---|
| FX | VOLUME (G) | REV TYPE (G) | REV LEVEL | DLY TYPE (G) | DLY TIME (G) | DLY LEVEL | DRIVE | LEVEL |

VOLUME is the keyboard's overall volume; **LEVEL** is the preset's own, saved with it, to even out one sound against
another. REV TYPE: ROOM, HALL, SPRING, PLATE, CATHEDRAL, AMBIENCE, STUDIO; DLY TYPE: MONO, PING-PONG, STEREO, ANALOG. The
factory presets of J-MINI, J-PRO, J-FISA, J-C80, J-CZ1, J-B3, J-BEAT, J-DX7 and J-OBX come dry (no reverb, delay or drive;
some use the chorus); J-106's and J-8's have their own. TUNE (global) is on a knob of J-106, J-MINI, J-PRO and J-B3, and
in MENU > AUDIO for every synth.

**FADERS ENV / FX** (0.3): the footer always shows what the four faders move (FADER BANK): ENV (white: ATTACK DECAY
SUSTAIN RELEASE) or FX (blue: VOLUME REVERB DELAY DRIVE).
**ARP button** (0.3): a tap switches the arpeggiator on and off; its LED is lit while it is
on, and flashes with the beat while it plays. **Held 0.6 s**, it opens the arpeggiator's settings (the ARP pages:
mode, rate, octaves, gate ..; held again, the next page). (0.5) **SCALE** steps the arpeggio's
type (from off it starts it) and **CHORD** its rate (1/4, 1/8, 1/8T, 1/16, 1/16T, 1/32).
**HOLD** (the **NOTE REPEAT** button, next to ARP; 0.5: only with the arpeggiator) latches the arpeggio: a tap
switches it, its LED is lit while it is on (played, not saved). With the ARP off it says HOLD: ARP IS OFF; switching
the ARP off turns HOLD off too.
**GLOBE** (0.4.1) is MIDI LEARN: tap it, turn a knob, send a CC; GLOBE or PATCH ends it. The **mod wheel** is vibrato on
every synth but J-BEAT.
**SEQ** (0.5) is a switch of each synth's own function (the table below): a tap on, its LED lit; a tap again off;
another preset turns it off. It is played, not saved: BT saves the preset's own value. (0.6) **SEQ PLAY** goes to the
synth before, **SEQ REC** to the next (see Presets); both together go straight to J-FAV.

| Synth | SEQ | What it does |
|---|---|---|
| J-106 | VIBRATO | DCO LFO up to a vibrato's depth |
| J-MINI | GLIDE | glide on |
| J-PRO | VIBRATO | a little LFO > PITCH |
| J-FISA | ROTARY SPEED | the rotary speaker to FAST; from FAST to SLOW |
| J-C80 | TOUCH | full key pressure: the filter opens, vibrato |
| J-CZ1 | DCW OPEN | DCW to its brightest |
| J-B3 | ROTARY SPEED | as J-FISA's |
| J-BEAT | DRIVE | DRIVE up |
| J-8 | VIBRATO | VCO MOD LFO up to a vibrato's depth |
| J-DX7 | BRIGHT | TIMBRE up: the modulators about 8 dB louder |
| J-OBX | VIBRATO | LFO > PITCH up to a third of a semitone |

The tables below show each synth's own two pages; the third is the FX page above.

#### J-106

| Page | K1 | K2 | K3 | K4 | K5 | K6 | K7 | K8 |
|---|---|---|---|---|---|---|---|---|
| VCF | FREQ | RES | ENV | KYBD | VCF LFO | HPF | LFO RATE | LFO DELAY |
| DCO | DCO LFO | PWM | SUB | NOISE | - | PORTA | TUNE (G) | - |

Pads: 1 KNOBS, 2 RANGE, 3 TAP, 4 PULSE, 5 SAW, 6 PWM, 7 ENV +/-, 8 VCA, 9 CHORUS OFF, 10 CHORUS I, 11 CHORUS II, 12 CHORUS I+II, 13 LFO TRIG, 14 GLIDE (PORTA's time), 15 UNISON, 16 SYNTH

#### J-MINI

| Page | K1 | K2 | K3 | K4 | K5 | K6 | K7 | K8 |
|---|---|---|---|---|---|---|---|---|
| OSC | OSC 2 WAVE | LFO DELAY | PULSE WIDTH | DETUNE | OSC 2 LEVEL | OSC 3 LEVEL | GLIDE | MIXER DRIVE |
| FILTER | CUTOFF | EMPHASIS | CONTOUR | LFO > FILTER | LFO RATE | LFO > PITCH | TUNE (G) | - |

Pads: 1 KNOBS, 2 RANGE, 3 TAP, 4 SAW, 5 TRI, 6 SQR, 7 PULSE (OSC 1's wave), 8 GLIDE, 9 OSC 2 +7, 10 OSC 2 +12, 11 OSC 2 -12, 12 LEGATO, 13 LFO TRIG, 14 OSC 3 (on / off, its level kept), 15 LFO WAVE, 16 SYNTH. OSC 2 WAVE (K1) moves its wave only (SAW TRI SQR PLS), the interval stays the pads'

#### J-PRO

| Page | K1 | K2 | K3 | K4 | K5 | K6 | K7 | K8 |
|---|---|---|---|---|---|---|---|---|
| OSC | LFO DELAY | UNI DETUNE | OSC B TUNE | OSC B LEVEL | PULSE WIDTH | GLIDE | TUNE (G) | - |
| MOD+FLT | CUTOFF | RESONANCE | FILTER ENV | POLY MOD | LFO > AMP | LFO RATE | LFO > PITCH | LFO > FILTER |

Pads: 1 KNOBS, 2 RANGE, 3 TAP, 4 A SAW, 5 A PULSE, 6 SYNC, 7 B SAW, 8 B TRI, 9 B PULSE, 10 B LO FREQ, 11 PM>FREQ, 12 PM>PW, 13 PM>FILT, 14 GLIDE, 15 LFO WAVE, 16 SYNTH

POLY MOD's three pads choose where it goes; the lit one tapped again changes its source: PM>FREQ and PM>PW oscillator B
or the filter envelope, PM>FILT oscillator B or ALL (B and the envelope together, to the filter and to A's pitch). Its
amount is POLY MOD (K4). UNI DETUNE is the spread of UNISON, which has had no switch on J-PRO since SEQ PLAY changes
synth (0.6): it is heard only on a sound saved in UNISON.

#### J-FISA

| Page | K1 | K2 | K3 | K4 | K5 | K6 | K7 | K8 |
|---|---|---|---|---|---|---|---|---|
| VOICES | SPREAD | SUB 16' | BODY 8' 4' | TOP | PERCUSSION | KEY CLICK | DRIVE | - |
| VIBRATO | VIB DEPTH | VIB RATE | ROTARY (0.4) | VIB DELAY | CHORUS | REVERB | TREMOLO | GLIDE |

Pads: 1 KNOBS, 2 RANGE, 3 TAP, 4 VIB ON, 5 PERC, 6 ROTARY, 7 BASS, 8 SOLO, 9 GARAGE, 10 SKA, 11 SURF, 12 PSYCH, 13 BRIGHT, 14 DEEP, 15 MELLOW, 16 SYNTH

The eight combo registrations are all on pads (0.3); each puts SUB, BODY and TOP back to 0. ROTARY steps OFF, SLOW, FAST.
BASS plays an octave down, one note at a time.

#### J-C80

| Page | K1 | K2 | K3 | K4 | K5 | K6 | K7 | K8 |
|---|---|---|---|---|---|---|---|---|
| LAYERS | CHORUS | LFO DELAY | DETUNE II | BALANCE | PULSE WIDTH | PWM | TREMOLO | GLIDE |
| FILTER | BRILLIANCE | RESONANCE | HPF | INITIAL LVL | ATTACK LVL | LFO RATE | LFO > PITCH | LFO > FILTER |

Pads: 1 KNOBS, 2 RANGE, 3 TAP, 4 I SAW, 5 I PULSE, 6 I SINE, 7 II SAW, 8 II PULSE, 9 II SINE, 10 UNISON, 11 CHORUS (on / off, K1's amount kept), 12 MONO (POLY <-> LEGATO), 13 LFO TRIG, 14 GLIDE, 15 LFO WAVE, 16 SYNTH (the layers' balance: K4)

#### J-CZ1 (0.4, a new engine in 0.6)

| Page | K1 | K2 | K3 | K4 | K5 | K6 | K7 | K8 |
|---|---|---|---|---|---|---|---|---|
| DCO | WAVE 2 | DCW | DCW ENV | DETUNE | LINE 2 WAVE | LINE 2 PITCH | LINE 2 LEVEL | CHORUS |
| ENV | DCW ATTACK | DCW DECAY | DCW SUSTAIN | DCW RELEASE | DCW KEY FLW | VIB DEPTH | LFO RATE | LFO DELAY |

Pads: 1 KNOBS, 2 RANGE, 3 TAP, 4-11 WAVE 1 (SAW, SQUARE, PULSE, DOUBLE SINE, SAW-PULSE, RES SAW, RES TRI, RES TRAP), 12 RING/NOISE (line 2: MIX -> RING -> NOISE), 13 UNISON, 14 GLIDE, 15 DCW ENV (lit: the DCW envelope is its own, the ENV page's four knobs; dark: it follows the faders), 16 SYNTH. The GLIDE pad's time has no knob

0.6: the waves, the DCW bend, the envelopes' curves, ring and noise modulation follow the arithmetic of the 1980s
phase-distortion instruments' sound chip (after the description in MAME's `upd933.cpp`, see [CREDITS.md](CREDITS.md)).
WAVE 2 alternates with WAVE 1 every other cycle ("-": none); line 2 is a second oscillator with its own wave (SAME: line
1's), pitch (0 to 48 semitones above line 1), level and DETUNE. DCW KEY FLW (0 to 9) makes high notes duller. The four faders are the amp's envelope (the level moves in dB, as the
instrument's); the DCW envelope is the faders' until pad 15 gives it its own four knobs (they start where the faders have it). A sound saved before 0.6
keeps its values and plays on the new engine: one line, the DCW envelope on the faders, brighter at the same DCW
(the bend now reaches the instrument's full range), the resonance waves sweep about three times higher; its SUB OSC
and FOLD still sound but have no knob.

#### J-B3 (0.4)

| Page | K1 | K2 | K3 | K4 | K5 | K6 | K7 | K8 |
|---|---|---|---|---|---|---|---|---|
| BARS | REGISTRATION | SUB 16' 5' | BODY 8' 4' | TOP | PERCUSSION | KEY CLICK | DRIVE | - |
| ROTARY | ROTARY | VIB DEPTH | VIB RATE | CHORUS | REVERB | TREMOLO | SPREAD | TUNE (G) |

Pads: 1 KNOBS, 2 RANGE, 3 TAP, 4 PERC, 5 ROTARY, 6 BASS, 7 VIB ON, 8-14 registrations (FULL, GOSPEL, BLUES, JAZZ, ROCK, SMOOTH, FLUTE), 15 CHORUS, 16 SYNTH

#### J-BEAT (0.5)

The keys play the General MIDI drum map, the kick on the first C. No patterns, no sequencer.

| Page | K1 | K2 | K3 | K4 | K5 | K6 | K7 | K8 |
|---|---|---|---|---|---|---|---|---|
| KIT | KIT | TUNE | TONE | DECAY | SNAP | ACCENT | KICK | DRIVE |
| MIX | KICK | SNARE | CLAP | HAT CL | HAT OP | TOM | RIM | BELL |

Pads: 1 KNOBS, 2 RANGE, 3 TAP, 4-15 KICK, SNARE, CLAP, RIM, HAT CL, HAT OP, TOM L, TOM M, TOM H, BELL/CYM (the kit's own: a cowbell or a cymbal), KICK 2, SNARE 2, 16 SYNTH

A pad strikes at velocity 110, through the synth's velocity curve. KICK (PUNCH, ROUND) applies to the STD kit only.

#### J-8 (0.6)

Eight voices, each two VCOs, a high-pass and a 12 / 24 dB low-pass filter, and two envelopes: ENV-1 on the VCF page, ENV-2
on the faders.

| Page | K1 | K2 | K3 | K4 | K5 | K6 | K7 | K8 |
|---|---|---|---|---|---|---|---|---|
| VCO | VCO MOD LFO | VCO MOD ENV-1 | CROSS MOD | VCO-2 TUNE | VCO-2 FINE | SOURCE MIX | PULSE WIDTH | LFO RATE |
| VCF | CUTOFF | RESONANCE | VCF ENV | HPF | ENV-1 ATTACK | ENV-1 DECAY | ENV-1 SUSTAIN | ENV-1 RELEASE |

Pads: 1 KNOBS, 2 RANGE (VCO-1's: 16' 8' 4' 2'), 3 TAP, 4 V1 WAVE (TRIANGLE, SAW, PULSE, SQUARE), 5 V2 WAVE (SINE, SAW, PULSE, NOISE), 6 V2 MODE (NORMAL, SYNC, LOW FREQ), 7 MOD DEST (VCO 1+2, VCO-1, VCO-2), 8 PW MODE (MANUAL, LFO, ENV-1), 9 24 DB (lit 24 dB, dark 12 dB), 10 VCF ENV (ENV-2, ENV-1, ENV-1 INV, then ENV-2 with ENV-1 inverted), 11 VCF LFO (OFF, 1-4), 12 LFO WAVE, 13 LFO DLY (OFF, 0.25 s, 1 s, 2.5 s), 14 ASSIGN (POLY, UNISON, SOLO), 15 GLIDE (OFF, FAST, MID, SLOW), 16 SYNTH

VCO MOD LFO and VCO MOD ENV-1 bend the pitch of the VCOs MOD DEST picks. CROSS MOD bends VCO-1's pitch with VCO-2.
VCO-2 TUNE is in semitones against VCO-1 (-24 to +24) and VCO-2 FINE in cents; in SYNC VCO-2 restarts with VCO-1, in LOW
FREQ it runs slow, apart from the keys, as a second LFO for CROSS MOD, and VCO-2 TUNE is its rate. PULSE WIDTH goes from
50 % to 5 %: the width itself with PW MODE on MANUAL, else how far the LFO or ENV-1 moves it. The VCF's key follow is each
preset's; it has no knob.

#### J-DX7 (0.6)

Eight voices of six operators, 32 algorithms. A preset is a whole six-operator patch; the knobs play it, they do not
program it operator by operator.

| Page | K1 | K2 | K3 | K4 | K5 | K6 | K7 | K8 |
|---|---|---|---|---|---|---|---|---|
| FM | ALGORITHM | FEEDBACK | TIMBRE | MOD RATIO | MOD TIME | VEL SENS | DETUNE | GLIDE |
| ENV | ATTACK | DECAY | RELEASE | VIBRATO | LFO RATE | LFO DELAY | LFO > TIMBRE | CHORUS |

Pads: 1 KNOBS, 2 RANGE, 3 TAP, 4-9 OP 1 .. OP 6 (each operator on / off: bright a carrier, half a modulator, dark off), 10 MONO (POLY <-> LEGATO), 11 UNISON, 12 GLIDE, 13 CHORUS, 14 LFO WAVE, 15 TREMOLO, 16 SYNTH

ALGORITHM (1 to 32) is how the operators are wired. TIMBRE is the level of all the modulators (darker, brighter; the
middle is the patch's), MOD RATIO moves their ratios by whole steps, MOD TIME makes their envelopes shorter or longer, VEL
SENS adds to (or takes from) every operator's velocity sensitivity, DETUNE spreads the carriers. ATTACK at 0 is the
patch's own, up is slower; DECAY and RELEASE at 5.0 are the patch's, below shorter, above longer. ATTACK, DECAY and
RELEASE are the same values as the faders; SUSTAIN is on its fader only.

#### J-OBX (0.6)

Eight voices, each two oscillators and noise into a 12 dB filter (or, with 4 POLE, 24 dB), and a filter envelope of its own
beside the faders'. The voices are never quite alike in pitch and cutoff.

| Page | K1 | K2 | K3 | K4 | K5 | K6 | K7 | K8 |
|---|---|---|---|---|---|---|---|---|
| OSC | OSC 2 FREQ | DETUNE | PULSE WIDTH | PWM | MIX 1-2 | LFO RATE | LFO > PITCH | GLIDE |
| FILTER | CUTOFF | RESONANCE | FILTER ENV | LFO > FILTER | F-ATTACK | F-DECAY | F-SUSTAIN | F-RELEASE |

Pads: 1 KNOBS, 2 RANGE, 3 TAP, 4 1 SAW, 5 1 PULSE, 6 2 SAW, 7 2 PULSE (each oscillator's waves on / off; both: mixed, neither: a triangle), 8 SYNC (oscillator 2 restarts with oscillator 1), 9 F-ENV (the filter envelope to oscillator 2's pitch: OFF, +12, +24, +36 semitones), 10 NOISE, 11 4 POLE, 12 TRACK (the filter follows the keyboard), 13 UNISON, 14 LFO OSC (the oscillators the vibrato and PWM reach: 1+2, 1, 2), 15 LFO WAVE (SINE, SQUARE, S&H), 16 SYNTH

OSC 2 FREQ is -24 to +36 semitones over oscillator 1; with SYNC and F-ENV on, the filter envelope sweeps it. FILTER ENV
is signed: below 0 the envelope closes the filter.

### Velocity (0.2; 0.3: MIN and MAX)

Each synth has its own velocity setting, a keyboard setting (not part of the preset), as LIVEnPERF's GLO > VELO:
**MENU > VELO** (hold PATCH 0.7 s for MENU). **SYNTH** picks the synth (the one you are playing when the menu
opens); **CURVE** its curve: **LINEAR**, **SOFT** (up fast, then slow: a light touch plays louder), **HARD** (slow,
then up: loud takes a harder touch), **EXTRA SOFT** and **EXTRA HARD** (0.4: the same, stronger), **S** (soft at both ends), **OFF** (every note at MAX, as the Juno-106);
**MIN** and **MAX** the range the curve gives (1-127): raise MIN so the softest touch still sounds, lower MAX to tame
the hardest. Factory: J-106 OFF (every note at 127), every other synth HARD, with MAX 127 and this MIN (after the values LIVEnPERF
measured on the SMK-37's keys):

| J-MINI | J-PRO | J-FISA | J-C80 | J-CZ1 | J-B3 | J-BEAT | J-8 | J-DX7 | J-OBX |
|---|---|---|---|---|---|---|---|---|---|
| 63 | 57 | 55 | 55 | 55 | 55 | 40 | 57 | 55 | 57 |

Keys, MIDI IN and the arpeggiator all go through it; it reaches what velocity does on each engine: the level, and over 110
an accent that opens the filter (not on J-OBX); on J-DX7 the patch's own sensitivities, level and brightness. Kept with
the settings (`firmware/src/yei_velo.h`). **BEND** (0.4) sets each synth's pitch bend range, 1-12 semitones (factory 2;
J-BEAT's drums do not bend).

## Presets

There are no groups or banks (0.3). Each synth has its presets numbered 1, 2, 3 .. in a row:

| Synth | Presets |
|---|---|
| J-106 | 1-256 (the Juno-106's and the Juno-60's sounds, 106 or 60 over the number) |
| J-MINI, J-PRO, J-FISA, J-C80, J-CZ1, J-B3, J-BEAT | 1-24 each |
| J-8 | 1-64 |
| J-DX7 | 1-64 |
| J-OBX | 1-48 |

600 in all. Your favourites are their own list, **J-FAV** 1-32 (0.6; USER before): empty as shipped, any synth's sound
saved there with BT held 2 s (a copy: editing the original later does not change it). The status line shows the synth
(J-FAV: the synth its sound plays); the footer (0.4) the number, with EDITED above it when it is your version (or J-FAV,
106 / 60).

- **< / >** step to the previous / next preset of the synth you are playing (on the button's release), round inside
  it: after J-MINI's last comes J-MINI 1. On J-FAV they step through your favourites (the empty slots skipped). They
  follow the order the web editor sets, kept to that synth.
- **SEQ REC** (0.6) and **pad 16 SYNTH** go to the next synth, J-106 -> J-MINI -> J-PRO -> J-FISA -> J-C80 -> J-CZ1 ->
  J-B3 -> J-BEAT -> J-8 -> J-DX7 -> J-OBX -> J-FAV -> J-106, **SEQ PLAY** (0.6) to the one before, each on the preset you played last there since power-on, else its first; the
  screen shows its name. While J-FAV is empty it is a stop that says J-FAV EMPTY: HOLD BT (the sound does not change).
  **SEQ PLAY and SEQ REC together** go straight to J-FAV. **< / > held 0.6 s** does the same as SEQ REC / SEQ PLAY.
- **PATCH** (tap) turns the pads into the preset browser of the synth you are playing: the top row the pages of 8 (pad 1
  presets 1-8, pad 2 9-16 .. pad 8 57-64), the bottom row the 8 presets of the page (tap one to load it); the screen
  lists the page, its numbers and names. **OCT- / OCT+** show the 64 before / after (J-106: 1-64, 65-128, 129-192,
  193-256), and past the first / last the synth before / after (J-FAV only once it holds a sound), so every preset is
  reachable without leaving PATCH. PATCH again: the pads are the switches.
- **An unsaved edit** (the asterisk): the SYNTH pad or a PATCH pad first shows NOT SAVED: AGAIN TO GO, and a second tap
  of the same pad within 2 s loads. < >, SEQ PLAY, SEQ REC and Program Change load at once: the edit is lost.
- **MIDI Program Change** n loads preset n + 1 of the synth you are playing (PC 0 = 1; J-106 129-256: Bank Select
  CC 0 = 1 first, then PC 0-127; CC 0 = 0 for 1-128; J-FAV: its slot n + 1, an empty one ignored); a number past the synth's last is ignored.
- **BT** (tap) asks SAVE? BT AGAIN; a second tap within 3 s saves over the preset you are playing: your version is kept
  apart from the factory one and marked EDITED (up to 128 of them). **SEQ REC held 2 s** puts it back to factory (a
  tap: the next synth); **MENU > RESTORE ALL** does it for every preset.
- **BT held 2 s** saves the sound into J-FAV: the top pads choose the page (1-8 .. 25-32), the bottom pads the slot; an
  occupied slot asks for a second tap.
- The web editor can set the order the presets come in (SysEx commands 82-89, see `web/EDITOR_PROTOCOL.md`); it shows
  each preset with its synth and number. Inside, the presets keep their numbers of 0.2 (group * 64 + bank * 8 + n): your
  edited presets and the order survive the update.

Storage details: [YEI-STORAGE.txt](YEI-STORAGE.txt).

## Build

See [BUILDING.md](BUILDING.md) (the JieLi toolchain; CI uses `zvenson/fm1-build`):

```sh
FELUCCA_SLICE=0 FELUCCA_JUNO=1 BOARD=smk37 ./build.sh --release 0.6               # SMK-37 Pro
FELUCCA_SLICE=0 FELUCCA_JUNO=1 BOARD=smk37 MODEL=elite ./build.sh --release 0.6   # SMK-37 Elite
```

Package identity: `SMK-37 Pro_568XYZ` / `SMK-37 Elite_568XYZ`. Host tests: `tests/run_tests.sh`,
`tests/yei_render.sh`. Browser emulator: `web/emu-yei/build.sh`.

## Credits and licence

GPL-3.0-only. Built on Jr-106 (FLM Firmware Lab, Fabio Lopes Music; its original README is
[README-Jr106.md](README-Jr106.md)), Felucca (Leo Kuroshita, Hügelton Instruments), the Felucca SMK-37 port
(genkigenki), Ultramaster KR-106 (Karl LaRocca, David Mansfield), Felucca-Engines, and LIVEnPERF (Jimmhy Araya).
J-8's voice and its 64 patches are from [Mini-Ju08](https://github.com/eldontyrellcorp/Mini-Ju08) by Stephane Schmitz
(GPL-3.0-only). J-DX7 plays msfa, by Google Inc. and Pascal Gauthier, from
[Dexed](https://github.com/asb2m10/dexed) (Apache-2.0); its 64 sounds were written for the edition, no cartridge's or ROM's.
J-CZ1's engine follows the sound chip's arithmetic as [MAME](https://github.com/mamedev/mame)'s `upd933.cpp` by Devin
Acker documents it (BSD-3-Clause). J-OBX was written for the edition.
Provenance: [UPSTREAM-YEI.txt](UPSTREAM-YEI.txt), [CREDITS.md](CREDITS.md), [LICENSING.md](LICENSING.md).

Roland, Juno, Moog, Minimoog, Sequential, Prophet, Yamaha, CS-80 and Farfisa are trademarks of their owners, named
only to describe what inspired each synth, as are any other makers' names in these documents. Not
affiliated with them, nor with M-VAVE.
