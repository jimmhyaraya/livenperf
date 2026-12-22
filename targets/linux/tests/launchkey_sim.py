#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Jimmhy Araya
"""A Launchkey MK4 (37 or Mini 37) that is not there: it takes what lnp-host sends the real one (--ctlr-log FILE) and
keeps what it would show: the pads' colours, the buttons' lights, the three lines of the screen, its modes.

    python3 targets/linux/tests/launchkey_sim.py LOG [--at MS] [--mini]     a drawing of it at that time (the end)

It is strict: a message that Novation's guide does not have (or before DAW mode, or a text the screen cannot take) is an
error. What it cannot tell: whether the guide and this file read it as the unit does (ctlr/launchkey_mk4.h: [?])."""
import sys

BUTTONS = {0x33: 'KNOBS UP', 0x34: 'KNOBS DOWN', 0x67: 'TRACK <', 0x66: 'TRACK >', 0x6A: 'PADS UP', 0x6B: 'PADS DOWN',
           0x68: '>', 0x69: 'FUNC', 0x4A: 'CAPTURE', 0x4B: 'QUANTISE', 0x4C: 'METRONOME', 0x4D: 'UNDO', 0x73: 'PLAY',
           0x74: 'STOP', 0x75: 'RECORD', 0x76: 'LOOP'}
MINI = (0x33, 0x34, 0x6A, 0x6B, 0x68, 0x69, 0x73, 0x75)
DRUM = [40, 41, 42, 43, 48, 49, 50, 51, 36, 37, 38, 39, 44, 45, 46, 47]   # as they lie: the top row, the bottom one
DAW = list(range(96, 104)) + list(range(112, 120))
FEATURES = {0x1D, 0x1E, 0x1F, 0x3F, 0x45, 0x49, 0x4A, 0x54, 0x64, 0x6C, 0x6D, 0x6E, 0x6F, 0x71}


class Launchkey:
    def __init__(self, mini=False):
        self.mini, self.daw, self.errors, self.n = mini, False, [], 0
        self.feature, self.pads, self.leds = {}, [0] * 16, {}
        self.config, self.text, self.shown = {}, {}, None

    def screen(self):
        return [self.text.get((self.shown, i), '') for i in range(3)] if self.shown is not None else None

    def message(self, role, b):
        self.n += 1
        try:
            assert role == 1, "to the keys' port"
            if b == bytes.fromhex('f07e7f0601f7'):            # who are you
                return
            (self.sysex if b[0] == 0xF0 else self.short)(b)
        except (AssertionError, IndexError) as e:
            self.errors.append('%s: %s' % (e or 'unknown message', b.hex(' ')))

    def short(self, b):
        st, ch = b[0] & 0xF0, b[0] & 15
        assert len(b) == 3 and b[1] < 128 and b[2] < 128, 'not a short message'
        if b[0] == 0x9F and b[1] == 0x0C:
            assert b[2] in (0, 127), 'DAW mode 00 or 7F'
            self.daw = b[2] > 0
            if not self.daw:                                  # its own lights and screen again
                self.pads, self.leds, self.shown = [0] * 16, {}, None
            return
        if b[0] == 0xB6:
            assert b[1] in FEATURES, 'no such feature'
            if b[1] == 0x1E:
                self.feature[0x45] = 0                        # a new knobs' mode forgets "relative"
            self.feature[b[1]] = b[2]
            return
        assert self.daw, 'a light before DAW mode'
        if st == 0xB0 and ch == 0:
            assert b[1] in (MINI if self.mini else BUTTONS), 'no such button'
            self.leds[b[1]] = b[2]
        elif st == 0xB0 and ch == 3:                          # one-colour lights by brightness: drawn as 1, 2, 3
            assert b[1] in (MINI if self.mini else BUTTONS), 'no such button'
            self.leds[b[1]] = 0 if not b[2] else 1 if b[2] < 32 else 2 if b[2] < 96 else 3
        elif st == 0x90 and ch == 9:
            assert self.feature.get(0x1D) == 1 and self.feature.get(0x54), 'the pads are not in the Drum mode of the DAW'
            assert b[1] in DRUM, 'no such pad'
            self.pads[DRUM.index(b[1])] = b[2]
        elif st == 0x90 and ch == 0:
            assert self.feature.get(0x1D) == 2 and b[1] in DAW, 'no such pad in this mode'
            self.pads[DAW.index(b[1])] = b[2]
        else:
            assert False

    def sysex(self, b):
        assert b[1:6] == bytes([0, 0x20, 0x29, 2, 0x13 if self.mini else 0x14]) and b[-1] == 0xF7, 'not its header'
        assert all(x < 128 for x in b[1:-1]), 'not 7 bits'
        c, a = b[6], b[7:-1]
        if c == 0x01 and a[0] == 0x43:
            assert self.daw and len(a) == 5 and a[1] in DAW and self.feature.get(0x1D) == 2, 'a colour for no pad'
            self.pads[DAW.index(a[1])] = tuple(a[2:])
        elif c == 0x04:
            assert len(a) == 2 and (0x05 <= a[0] <= 0x1C or 0x20 <= a[0] <= 0x28), 'no such screen'
            if a[1] == 0x7F:
                assert a[0] in self.config, 'shown before configured'
                self.shown = a[0]
            elif a[1] == 0:
                self.shown = None if self.shown == a[0] else self.shown
            else:
                self.config[a[0]] = a[1]
        elif c == 0x06:
            assert a[0] in self.config, 'text for a screen not configured'
            assert a[1] < 3 and len(a) <= 2 + (13 if a[1] else 16) and all(0x20 <= x < 0x7F for x in a[2:]), 'text the screen cannot take'
            self.text[a[0], a[1]] = a[2:].decode()
        else:
            assert False

    def __str__(self):
        o = ['Launchkey %s37 MK4, DAW mode %s' % ('Mini ' if self.mini else '', 'on' if self.daw else 'off'), '+------------------+']
        o += ['| %-16s |' % l for l in self.screen() or ['', '(its own screen)', '']] + ['+------------------+']
        for r in (0, 8):
            o.append(' '.join('%-6s' % (p if isinstance(p, int) else '%02x%02x%02x' % p) for p in self.pads[r:r + 8]))
        o.append('  '.join('%s %d' % (BUTTONS[k], v) for k, v in sorted(self.leds.items()) if v))
        return '\n'.join(o)


def play(path, mini=False, at=None, each=None):
    """the device after the log's messages up to at (ms); each(ms, device) after every one"""
    d = Launchkey(mini)
    for line in open(path):
        ms, role, *h = line.split()
        if at is not None and int(ms) > at:
            break
        d.message(int(role), bytes(int(x, 16) for x in h))
        if each:
            each(int(ms), d)
    return d


if __name__ == '__main__':
    a = sys.argv[1:]
    d = play(a[0], '--mini' in a, int(a[a.index('--at') + 1]) if '--at' in a else None)
    print(d)
    for e in d.errors:
        print('ERROR', e)
    sys.exit(1 if d.errors else 0)
