# LIVEnPERF Controller: MIDI protocol

Protocol version 1, LIVEnPERF firmware 2.4 and later, M-VAVE SMK-37 Pro and Elite.

<!-- SPDX-License-Identifier: GPL-3.0-only OR MIT -->
Copyright (c) 2026 ARAMAR SpA. This document and the test page in this folder may be used under the GPL-3.0 or the
MIT license, at your choice ([license text](https://github.com/jimmhyaraya/livenperf/blob/livenperf/LICENSING-APP.txt)). The
LIVEnPERF firmware is GPL-3.0 only.

In CONTROL mode the SMK-37 running LIVEnPERF makes no sound. It sends what its keys, pads, knobs,
faders, wheels, buttons and pedal do as MIDI, and it shows what a host sends back: pad colours,
button lights, text, transport state, and the name and value of the control being moved.

The host is the firmware the SMK-37 controls: another LIVEnPERF unit (an FM-1, another SMK-37,
the VIBE), which understands all of this without any setup, or any external host that
speaks MIDI, with a firmware or a program written for it. A test page that plays the host's part in
the browser is in this folder (`index.html`).

## 1. Entering and leaving CONTROL mode

- On the SMK: GLO > BUTTON MAP > MODE > CONTROL, then PARA (SAVE) to confirm; while the SMK
  plays it answers STOP FIRST. The choice is kept with the setlist, so the SMK starts in CONTROL mode at every power-on until it is changed back.
- To go back to the synth: hold PATCH + PARA (HOME + SAVE) for 2 seconds. The synth comes back with
  all its banks, presets and settings; CONTROL mode only silences it.
- The screen's title is "LIVEnPERF Controls". A host can put its own name there (SysEx 0C).
- Going in, the SMK ends any note still sounding, sends its HELLO, and sends the position of each wheel
  that differs from the last one it sent (after power-on, always the pitch wheel's).
- Going out, it releases everything it held at the host: note-offs for held keys and pads, the pedal
  up, every held button up, pitch bend centred and CC 1 at 0.

## 2. Channels

| Channel | What |
|---|---|
| 1 | Keys, pitch bend, mod wheel (CC 1). Any synth hears them as a normal keyboard. |
| 16 | Everything else: pads, pad pressure, knobs, faders, buttons, pedal. |

## 3. From the controller

### 3.1 Keys

Note-on with the velocity read by the SMK (factory calibration; the host applies its own velocity
curve). Note-off is `8n note 0`. The lowest key (C3) is note 48 at octave 0. OCTAVE− and OCTAVE+
move the next notes from −3 to +3 octaves; a held note ends with the note it started with. Both
buttons are also sent as buttons (section 3.6).

### 3.2 Wheels (channel 1)

- Pitch wheel: pitch bend, 14 bits, centre 8192. The wheel's full travel is the full pitch-bend
  range; the semitones are set on the receiving instrument. At most one message every 5 ms.
- Mod wheel: CC 1, 0 to 127.
- Wheel calibration: GLO > SETUP > WHEELS on the SMK, or SysEx 09 from the host (section 4).

### 3.3 Pads (channel 16)

Notes 36 to 51 with velocity. Pad 0 (note 36) is bottom left; the bottom row is pads 0 to 7, left to
right, the top row pads 8 to 15 (note 51 top right). Pressure goes out as polyphonic aftertouch
(`AF note value`) when it changes by 2 or more, at most once every 10 ms per pad.

### 3.4 Knobs (channel 16)

| Knob on the SMK | Role | CC | Control id |
|---|---|---|---|
| K1 | MASTER | 89 | 0 |
| K3 | PAGES | 86 | 1 |
| K4 | ALGORITHM | 88 | 2 |
| K2 | LEVELS | 87 | 3 |
| K5 | KNOB 1 | 116 | 4 |
| K6 | KNOB 2 | 117 | 5 |
| K7 | KNOB 3 | 118 | 6 |
| K8 | KNOB 4 | 119 | 7 |

The CC follows the knob's role, so it stays the same if the SMK's knob layout changes.

Two modes, GLO > BUTTON MAP > KNOBS:

- **REL** (default): relative steps, two's complement. 1 to 63 is that many steps
  up, 65 to 127 is 128 minus the value steps down.
- **ABS**: each knob keeps its own value, 0 to 127, and sends it. The values start at 64 at power-on
  and are kept when CONTROL mode is left and entered again. When the host sends
  the same CC back on channel 16 (its own value of that parameter), the knob takes that
  value, so the next turn continues from it.

### 3.5 Faders (channel 16)

| Bank | Faders 1 to 4 | Control ids |
|---|---|---|
| A | CC 41, 42, 43, 44 | 8 to 11 |
| B | CC 45, 46, 47, 48 | 12 to 15 |

Absolute, 0 to 127. FADER BANK pressed alone switches the bank on the SMK; its light shows bank B.

**Relative levels (2.5).** CC 49 to 56, channel 16: the same eight slots (49 = A1 ... 56 = B4), relative,
two's complement as a REL knob (1 to 63 up, 65 to 127 = 128 minus the steps down), a step 1/127 of the
range. For a controller with endless knobs; the SMK-37 does not send them. A LIVEnPERF host moves what
GLO > FADERS gives the slot at once, from the value it has now, with no pickup, and holds it at the ends
of its range; a slot that is OFF does nothing, and one that sends a CC goes on from the last value it
sent. The host answers with VALUE (id 8 to 15, "PRST LEVEL|62%") and TEXT field 5, as for a knob; when
several levels move together, only the last one's VALUE. A fader on the same slot (CC 41 to 48) must
reach the value again before it moves it. Send them only to a host whose HELLO has flag bit 1
(section 4): others ignore them.

### 3.6 Buttons (channel 16)

Each SMK button sends the CC of the FM-1 role that GLO > BUTTON MAP gives it: 127 when pressed,
0 when released.

| Role | CC | Light index | Default SMK button |
|---|---|---|---|
| FX | 102 | 0 | FX |
| SEL | 103 | 1 | SCALE |
| ENV | 104 | 2 | CHORD |
| LFO | 105 | 3 | NOTE REPEAT |
| EDIT | 106 | 4 | BT |
| GLO | 107 | 5 | GLOBE |
| HOME | 108 | 6 | PATCH |
| SAVE | 109 | 7 | PARA |
| ARP | 110 | 8 | ARP |
| SEQ | 111 | 9 | SEQ |
| PLAY | 112 | 10 | SEQ PLAY |
| REC | 113 | 11 | SEQ REC |
| OCT− | 114 | 12 | OCTAVE− |
| OCT+ | 115 | 13 | OCTAVE+ |
| (PLAY, red) | – | 14 | SEQ PLAY's second colour |

Buttons outside the map:

| Button | CC |
|---|---|
| <, if BUTTON MAP gives it no role | 90 (127 / 0) |
| >, if BUTTON MAP gives it no role | 91 (127 / 0) |
| KNOB BANK + FADER BANK | 92: 127 then 0 (the pads' mode on a LIVEnPERF host) |

### 3.7 Pedal (channel 16)

CC 23: 127 when pressed, 0 when released.

### 3.8 HELLO

`F0 7D 4C 50 07 01 mm F7`, where `01` is the protocol version and `mm` the model (1 SMK-37 Pro,
2 SMK-37 Elite; 3 to 127: another make, or a translator speaking for one, use 3; never 0, a host).
A LIVEnPERF host says SMK CONTROLLER / SMK CONTROLLER GONE for models 1 and 2, CONTROLLER ON /
CONTROLLER GONE for any other (2.5; before it, SMK CONTROLLER for all). Sent when CONTROL mode starts, every 2 seconds, and in answer to the host's HELLO.

### 3.9 Control ids

The screen identifies each continuous control by an id, used by VALUE and COLOR (section 4):

| Id | Control |
|---|---|
| 0 | K1, MASTER |
| 1 to 7 | PAGES, ALGORITHM, LEVELS, KNOB 1 to 4 (by role) |
| 8 to 15 | Faders A1 to A4, B1 to B4 |
| 16 | Pitch wheel |
| 17 | Mod wheel |

## 4. From the host

All host messages are SysEx: `F0 7D 4C 50 cc data F7`. `7D` is the MIDI "non-commercial" ID;
`4C 50` ("LP") marks LIVEnPERF. Every data byte is 0 to 127. Any of these frames tells the SMK
that a host is present. After 5 seconds without one, the screen shows CONTROL STATE (it waits for a control to move) and the pads show a dim fixed palette. A pad or button being pressed always lights.

| cc | Name | Data |
|---|---|---|
| 01 | PAD | `pad r g b`: pad 0 to 15 (as in 3.3), colour 0 to 127 per channel |
| 02 | PADS | 48 bytes: `r g b` for pads 0 to 15 |
| 03 | BUTTON | `index level`: light index 0 to 14 (table 3.6), level as below |
| 04 | BUTTONS | up to 15 levels, light index 0 first |
| 05 | TEXT | `field` then up to 20 ASCII characters (0x20 to 0x7E) |
| 06 | STATE | 8 bytes, below |
| 07 | HELLO | `01 00 [ff]`: version 1, model 0 (a host), optional flags: bit 0 set, the host reads the knobs as relative only (a LIVEnPERF unit sends `01`, or `03` from 2.5 if it has faders to assign), so the SMK sends them relative even with KNOBS ABS, for as long as that host is present; bit 1 set (2.5), the host takes the relative levels, CC 49 to 56 (3.5); the other bits 0, ignored. For bit 0: after 5 seconds without a message from it the knobs are ABS again, and a host that comes back after a longer silence sends HELLO again. The SMK answers with its own HELLO, at most once a second. Never answer the SMK's periodic HELLO with a HELLO |
| 09 | WHEELS | no data: the SMK shows its wheel calibration screens and sends nothing until they end (OCTAVE+ steps through them, any other button cancels, 30 seconds untouched also cancels). Taken only when the host's last STATE says stopped, not recording and not in SHOW, and not within 10 seconds of the last one ending (2.4) |
| 0A | VALUE | `id value flags` then up to 20 ASCII characters `NAME|TEXT` (2.4) |
| 0B | COLOR | `id r g b`: the bar colour of control id, or of every control with id 127 (2.4) |
| 0C | NAME | 1 to 12 ASCII characters: the name in the screen's title, "NAME Controls"; no data: "LIVEnPERF" again (2.4) |

Light levels: 0 off, 1 glow, 2 medium, 3 on, 4 blinking (the SMK blinks it).

Lights go by role, not by physical button: the SMK places them according to its BUTTON MAP.
FADER BANK, KNOB BANK, < and > are lit by the SMK itself.

### 4.1 TEXT fields

| Field | Shown as |
|---|---|
| 0 | Song name, large |
| 1 | Sound name |
| 2 | Level or page (sent by LIVEnPERF hosts; the SMK-37 does not show it) |
| 3 | Message (sent by LIVEnPERF hosts; the SMK-37 does not show it) |
| 4 | Position of the sound in the list ("3/9"), before the sound name |
| 5 | The control being moved ("FILTER 64"), large for about 2 seconds. Hosts for 2.4 send VALUE instead; field 5 is still shown by earlier firmware |
| 6 | The bank queued, to load at the next bar or STOP (SHOW's NEXT line); empty (`05 06`, no text) when none is (2.5; sent by LIVEnPERF hosts; the SMK-37 does not show it, and ignores fields it does not know) |

### 4.2 STATE

| Byte | Meaning |
|---|---|
| 0, 1 | Tempo in BPM: byte 0 × 128 + byte 1 |
| 2 | 1 in SHOW, 0 in rehearsal |
| 3 | Selected sound, 0 to 15, or 127 |
| 4 | Level on screen (0 STAGE) |
| 5 | Flags: bit 0 playing, bit 1 recording, bit 2 PUNCH, bit 3 DROP, bit 4 LATCH, bit 5 NOT SAVED (2.5: the bank or a preset has changes not saved; never in SHOW). Bit 6 is 0: ignore it |
| 6 | Bar (low 7 bits) |
| 7 | Beat in the bar while playing |

The SMK shows the tempo, SHOW or REH, and PLAY, PCH (PUNCH), DRP (DROP), LAT (LATCH).
NOT SAVED is a small red mark at the end of the song name (2.5; earlier firmware ignores the bit).

### 4.3 VALUE (2.4)

When a knob, fader or wheel moves, the SMK shows its name, its value in large type, a bar with the
ends of its range, and its CC, for about 2 seconds. Faders and wheels show their position as a
percentage by themselves. A host can say what the control actually does:

`F0 7D 4C 50 0A id value flags NAME|TEXT F7`

- `id`: the control (3.9). VALUE is taken only for the control the SMK is showing, that is, the last
  one moved in the past 2 seconds, so automation for other controls does not take over the screen.
- `value`: 0 to 127, the position in the parameter's own range, for the bar.
- `flags`: bit 0 = bipolar (the bar fills from the centre, ends shown as −100% and +100%).
- `NAME|TEXT`: up to 20 characters. The name (up to 12) replaces the control's; the text (up to 11)
  replaces the percentage. `CUTOFF|1.2 KHZ` shows both; `CUTOFF` alone shows the name and the
  percentage; `|-6 DB` keeps the control's name.

Example, KNOB 1 at the middle of a bipolar filter: `F0 7D 4C 50 0A 04 40 01 46 49 4C 54 45 52 F7`
("FILTER").

A LIVEnPERF host sends VALUE for MASTER and KNOB 1 to 4, with the parameter's name, value and unit,
and for the levels moved by CC 49 to 56 (2.5). For the absolute faders it sends TEXT field 5 only.

### 4.4 NAME (2.4)

`F0 7D 4C 50 0C name F7`, for example `F0 7D 4C 50 0C 4D 59 20 42 4F 58 F7` shows "MY BOX Controls".
The name is kept until the SMK is switched off; a host sends it with its refresh after each HELLO.
Until a host sends one, the title is "LIVEnPERF Controls". `F0 7D 4C 50 0C F7`, with no name, puts that
title back. The name is also kept when CONTROL mode is left and entered again, or another host is
connected: a host with no name of its own can send the empty NAME.

### 4.5 COLOR (2.4)

`F0 7D 4C 50 0B id r g b F7`, colour 0 to 127 per channel, id 127 for every control. `0 0 0` goes
back to the default (knobs in the highlight colour, faders cyan, wheels violet); any other colour is
shown, one too dark for the screen as nearly black (`0 0 1` for a black bar). Colours are kept
until the SMK is switched off; a host sends them again after a HELLO.

The SMK-37 has no LEDs on its knobs or faders, so the colour is shown on the screen only.

## 5. Timing for hosts

- Answer the SMK's first HELLO with yours and a full refresh (PADS, BUTTONS, STATE, TEXT). Do not
  answer its later HELLOs (one every 2 seconds) with a HELLO.
- Leave at least 10 ms between SysEx messages: the SMK holds only a few that arrive together.
- Then send changes only, at most about 30 messages per second, and everything again every 2
  seconds, so an SMK that is plugged in later catches up. A control that moves may take VALUE and
  TEXT field 5 together in one of those slots, as a LIVEnPERF host does: two messages, one slot.
- Send something at least every 5 seconds so the SMK shows the host's screen and colours.
- A CC on channel 16 with a knob's number sets that knob's value (ABS, 3.4). No other MIDI message
  is part of this protocol. The SMK's own synth still takes a few: CC 120, 121 and 123 (all sound
  off, reset controllers, all notes off) on the channels it plays, and clock, start and stop when its
  SYNC is set to that input.

## 6. Compatibility

- Firmware 2.0 to 2.3 speak this protocol without 09, 0A, 0B, 0C and without ABS knobs; they ignore
  those messages. A host for both sends VALUE and TEXT field 5.
- 2.5 adds HELLO models from 3, HELLO flag bit 1, STATE flag bit 5, TEXT field 6 and CC 49 to 56. A 2.0 to
  2.4 SMK ignores the bits and the field; a 2.0 to 2.4 host takes any model from 1 and ignores CC 49 to 56.
  A host sends its HELLO only once, when it first hears the controller: a translator keeps the flags
  until 5 seconds without a message from the host.
- A LIVEnPERF unit acting as host recognises the SMK by its HELLO and takes channel 16 as the
  controller's while it hears it, without changing its saved MIDI settings. After 5 seconds without
  HELLO it goes back to them.

## 7. Testing

Serve this folder on localhost (`python3 -m http.server`) and open it in Chrome or Edge with the SMK
connected: Web MIDI needs https or localhost. The page takes a port by
itself only when exactly one SMK is there; otherwise choose In and Out. Nothing is sent before that. `test/e2e.cjs` runs the page against the SMK's own controller code (`firmware/src/lnp_ctl.c`), with no hardware.
