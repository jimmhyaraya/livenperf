#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 ARAMAR SpA (LIVEnPERF)
"""Draw LIVEnPERF's own 12x12 parameter icons into assets/icons.png.

  draw_icons.py [OUT.png] [--sheet SHEET.png]

Every icon is drawn here from scratch, with LIVEnPERF's house style:
  - one-pixel strokes at full ink (3) for what the icon means;
  - faint ink (1) for context: an axis, a floor, a silhouette, a grid;
  - waveforms are drawn like a scope trace over a dotted centre line;
  - the envelope icons share one ADSR silhouette and light up their segment.
The order and the names are those of assets/icons.json (tools/gen_icons.py reads both), so the
firmware, the emulator and the VIBE get the new atlas with no code change.
"""
import json
import math
import sys
from pathlib import Path

N = 12
ROOT = Path(__file__).resolve().parents[2]


class C:
    def __init__(s):
        s.p = [[0] * N for _ in range(N)]

    def px(s, x, y, v=3):
        x, y = int(round(x)), int(round(y))
        if 0 <= x < N and 0 <= y < N:
            s.p[y][x] = max(s.p[y][x], v)

    def set(s, x, y, v):
        if 0 <= x < N and 0 <= y < N:
            s.p[y][x] = v

    def line(s, x0, y0, x1, y1, v=3):
        x0, y0, x1, y1 = map(lambda a: int(round(a)), (x0, y0, x1, y1))
        dx, dy = abs(x1 - x0), -abs(y1 - y0)
        sx, sy = (1 if x0 < x1 else -1), (1 if y0 < y1 else -1)
        e = dx + dy
        while True:
            s.px(x0, y0, v)
            if x0 == x1 and y0 == y1:
                break
            e2 = 2 * e
            if e2 >= dy:
                e += dy; x0 += sx
            if e2 <= dx:
                e += dx; y0 += sy

    def poly(s, pts, v=3):
        for a, b in zip(pts, pts[1:]):
            s.line(*a, *b, v)

    def rect(s, x0, y0, x1, y1, v=3, round_=False):
        s.line(x0 + round_, y0, x1 - round_, y0, v); s.line(x0 + round_, y1, x1 - round_, y1, v)
        s.line(x0, y0 + round_, x0, y1 - round_, v); s.line(x1, y0 + round_, x1, y1 - round_, v)

    def fill(s, x0, y0, x1, y1, v=3):
        for y in range(y0, y1 + 1):
            for x in range(x0, x1 + 1):
                s.px(x, y, v)

    def circ(s, cx, cy, r, v=3):
        for i in range(64):
            a = i * math.pi / 32
            s.px(cx + r * math.cos(a), cy + r * math.sin(a), v)

    def disc(s, cx, cy, r, v=3):
        for y in range(N):
            for x in range(N):
                if (x - cx) ** 2 + (y - cy) ** 2 <= r * r + 0.3:
                    s.px(x, y, v)

    def curve(s, f, x0=0, x1=N - 1, v=3):
        """y = f(t) for t in 0..1 over x0..x1, joined."""
        prev = None
        for x in range(x0, x1 + 1):
            y = f((x - x0) / max(1, x1 - x0))
            if prev is not None:
                s.line(x - 1, prev, x, y, v)
            prev = y

    def under(s, f, x0=0, x1=N - 1, floor=11, v=1):
        for x in range(x0, x1 + 1):
            y = int(round(f((x - x0) / max(1, x1 - x0))))
            for yy in range(y, floor + 1):
                s.px(x, yy, v)

    def axis(s, y=5.5):
        for x in range(0, N, 2):
            s.px(x, y, 1)

    def art(s, rows, v=3):
        for y, r in enumerate(rows):
            for x, ch in enumerate(r):
                lv = {".": 0, " ": 0, ":": 1, "+": 2, "#": 3}[ch]
                if lv:
                    s.set(x, y, lv)


# ---- the envelope family: one silhouette, one lit segment -------------------------------
ADSR = [(0, 11), (3, 1), (6, 6), (8, 6), (11, 11)]


def env(seg):
    c = C()
    for i, (a, b) in enumerate(zip(ADSR, ADSR[1:])):
        if seg not in (None, i):
            c.line(*a, *b, 1)
    for i, (a, b) in enumerate(zip(ADSR, ADSR[1:])):
        if seg in (None, i):
            c.line(*a, *b, 3)
    return c


def wave(fn, axis=True, v=3):
    c = C()
    if axis:
        c.axis()
    prev = None
    for x in range(N):
        y = 5.5 - 4.5 * fn(x / (N - 1))
        if prev is not None:
            # vertical edges are drawn whole
            c.line(x - 1, prev, x, y, v)
        prev = y
    return c


def W(fn):
    return lambda: wave(fn)


TAU = 2 * math.pi
saw = lambda t: 1 - 2 * ((t * 1.5) % 1)          # noqa: E731
tri = lambda t: 1 - 4 * abs(((t * 1.5 + .25) % 1) - .5)   # noqa: E731


def sqr_w(duty, cycles=1.5, pwm=False):
    c = C(); c.axis()
    period = 11 / cycles
    hi, lo = 1, 10
    x = 0.0
    k = 0
    y = lo
    c.line(0, lo, 0, lo)
    while x < 11:
        d = duty if not pwm else (0.2 + 0.25 * k)
        xr = min(11, round(x + period * d)); xe = min(11, round(x + period))
        c.line(round(x), lo, round(x), hi); c.line(round(x), hi, xr, hi)
        c.line(xr, hi, xr, lo); c.line(xr, lo, xe, lo)
        x += period; k += 1
    return c


def res_w(window):
    c = C(); c.axis()
    for half in (0, 6):
        prev = None
        for i in range(6):
            t = i / 5
            y = 5.5 - 4.5 * window(t) * math.cos(TAU * 1.6 * t)
            x = half + i
            if prev is not None:
                c.line(x - 1, prev, x, y)
            prev = y
    return c


# ---- each icon ------------------------------------------------------------------------
def i_generic():          # a knob, pointer at ten o'clock
    c = C(); c.circ(5.5, 5.5, 4.6); c.line(5, 5, 3, 3); c.px(5.5, 5.5)
    c.px(0, 11, 1); c.px(11, 11, 1)
    return c


def i_cutoff():
    c = C(); f = lambda t: 3 if t < .5 else 3 + 8 * ((t - .5) / .5) ** 1.6   # noqa: E731
    c.line(0, 11, 11, 11, 1); c.curve(f); return c


def i_reso():
    c = C()
    f = lambda t: 4 - 3.5 * math.exp(-((t - .55) / .09) ** 2) if t < .6 else 4 - 3.5 * math.exp(-((t - .55) / .09) ** 2) + 9 * ((t - .6) / .4) ** 1.3   # noqa: E731
    c.line(0, 11, 11, 11, 1); c.curve(f); return c


def i_rate():             # speed: an arrow with motion lines
    c = C(); c.line(0, 3, 3, 3, 1); c.line(0, 8, 3, 8, 1); c.line(1, 5.5, 4, 5.5, 2)
    c.poly([(5, 1), (10, 5), (10, 6), (5, 10)]); c.line(5, 1, 5, 10)
    return c


def i_lfo():              # one slow cycle with the point riding it
    c = wave(lambda t: math.sin(TAU * t))
    c.disc(3, 1.2, 1.1)
    return c


def i_wave():             # a sine that turns into a saw
    c = C(); c.axis()
    c.curve(lambda t: 5.5 - 4.5 * math.sin(TAU * t), 0, 5)
    c.line(6, 10, 11, 1); c.line(11, 1, 11, 5)
    return c


def i_pulse():
    c = sqr_w(.3, 1.6)
    return c


def i_shape():            # a waveshaper's transfer curve in its box
    c = C(); c.rect(0, 0, 11, 11, 1, True)
    c.curve(lambda t: 5.5 - 4.5 * math.tanh(3.2 * (t - .5)) / math.tanh(1.6), 1, 10)
    return c


def i_pitch():            # a note on a faint staff
    c = C()
    for y in (2, 5, 8, 11):
        c.line(0, y, 11, y, 1)
    c.fill(3, 8, 5, 10); c.px(2, 9); c.px(6, 9); c.line(6, 1, 6, 9); c.line(7, 1, 9, 3)
    return c


def i_tune():             # a needle tuner
    c = C()
    for i in range(9):
        a = math.pi * (1.15 + 0.7 * i / 8)
        c.px(5.5 + 5.4 * math.cos(a), 10 + 5.4 * math.sin(a), 1 if i != 4 else 3)
    c.line(5.5, 10, 6.5, 3); c.fill(5, 10, 6, 11)
    return c


def i_detune():           # two sines that drift apart
    c = C(); c.axis()
    c.curve(lambda t: 5.5 - 4.5 * math.sin(TAU * 1.2 * t), v=1)
    c.curve(lambda t: 5.5 - 4.5 * math.sin(TAU * 1.2 * t + 1.1))
    return c


def i_transpose():        # a key moves up
    c = C(); c.rect(0, 7, 4, 11, 2); c.fill(7, 1, 11, 5)
    c.line(3, 4, 6, 4); c.poly([(4, 2), (6, 4), (4, 6)])
    return c


def i_octave():           # two notes an octave apart, bracketed
    c = C(); c.fill(1, 8, 3, 10); c.fill(8, 1, 10, 3)
    c.line(5, 0, 5, 11, 1); c.line(5, 0, 6, 0, 1); c.line(5, 11, 6, 11, 1)
    c.line(3, 9, 8, 2, 2)
    return c


def i_level():            # a fader
    c = C(); c.line(5.5, 0, 5.5, 11, 1); c.line(6, 0, 6, 11, 1)
    for y in (2, 5, 8, 11):
        c.px(1, y, 1); c.px(10, y, 1)
    c.fill(3, 3, 8, 5); c.line(3, 4, 8, 4, 0) if False else None
    c.set(4, 4, 0); c.set(5, 4, 0); c.set(6, 4, 0); c.set(7, 4, 0)
    return c


def i_pan():              # a horizontal fader, centred
    c = C(); c.line(0, 5.5, 11, 5.5, 1); c.line(0, 6, 11, 6, 1)
    c.px(0, 3, 2); c.px(11, 3, 2); c.px(0, 8, 2); c.px(11, 8, 2)
    c.fill(4, 3, 7, 8); c.line(5, 4, 5, 7, 0)
    for y in range(4, 8):
        c.set(5, y, 0); c.set(6, y, 0)
    return c


def i_mute():             # a speaker, struck through
    c = C()
    c.fill(1, 4, 2, 7); c.poly([(3, 4), (6, 1), (6, 10), (3, 7)])
    c.line(8, 4, 8, 7, 1); c.line(10, 2, 10, 9, 1)
    c.line(0, 11, 11, 0)
    return c


def i_dist():             # a clipped sine
    c = C(); c.line(0, 2, 11, 2, 1); c.line(0, 9, 11, 9, 1)
    c.curve(lambda t: max(2, min(9, 5.5 - 8 * math.sin(TAU * 1.1 * t))))
    return c


def i_drive():            # a gauge pushed to the right
    c = C()
    for i in range(11):
        a = math.pi * (1 + i / 10)
        c.px(5.5 + 5.2 * math.cos(a), 9 + 5.2 * math.sin(a), 3 if i >= 8 else 1)
    c.line(5.5, 9, 10, 5); c.fill(5, 9, 6, 10)
    return c


def i_fold():             # a wave folded back at its ceiling
    c = C(); c.line(0, 2, 11, 2, 1)
    f = lambda t: 5.5 - 7 * math.sin(math.pi * t)          # noqa: E731
    g = lambda t: (lambda y: 4 - y if y < 2 else y)(f(t))  # noqa: E731
    c.curve(lambda t: min(10.5, g(t)))
    return c


def i_bits():             # a staircase
    c = C(); c.line(0, 11, 11, 0, 1)
    c.poly([(0, 11), (0, 9), (3, 9), (3, 6), (6, 6), (6, 3), (9, 3), (9, 0), (11, 0)])
    return c


def i_chorus():           # three voices, slightly apart
    c = C()
    for k, (y, v) in enumerate(((2.5, 1), (5.5, 3), (8.5, 2))):
        c.curve(lambda t, y=y, k=k: y - 1.6 * math.sin(TAU * 1.3 * t + k * .9), v=v)
    return c


def i_delay():            # repeats, each one quieter
    c = C()
    for x, h, v in ((1, 10, 3), (4, 7, 3), (7, 5, 2), (10, 3, 1)):
        c.line(x, 11, x, 11 - h, v); c.line(x + 1, 11, x + 1, 11 - h, v)
    return c


def i_reverb():           # a source and its reflections
    c = C(); c.fill(0, 5, 1, 6)
    for r, v in ((3.5, 3), (6.5, 2), (9.5, 1)):
        for i in range(-12, 13):
            a = i * math.pi / 30
            c.px(0.5 + r * math.cos(a), 5.5 + r * math.sin(a), v)
    return c


def i_feedback():         # the output goes back in
    c = C(); c.line(0, 2, 10, 2); c.line(10, 2, 10, 9, 2); c.line(10, 9, 2, 9, 2); c.line(2, 9, 2, 3, 2)
    c.poly([(7, 0), (9, 2), (7, 4)]); c.fill(0, 1, 0, 3)
    return c


def i_arp():              # notes up and down, an arrow along them
    c = C()
    for x, y in ((0, 9), (3, 6), (6, 3), (9, 0)):
        c.fill(x, y, x + 2, y + 2)
    c.line(0, 11, 11, 11, 1)
    return c


def i_gate():
    c = C(); c.line(0, 10, 2, 10, 1); c.line(9, 10, 11, 10, 1)
    c.poly([(2, 10), (2, 2), (9, 2), (9, 10)]); c.line(3, 10, 8, 10, 1)
    return c


def i_swing():            # long-short pairs over an even grid
    c = C()
    for x in (0, 3, 6, 9):
        c.px(x, 11, 1); c.px(x + 1, 11, 1)
    for x in (0, 6):
        c.fill(x, 2, x + 1, 9)
    for x in (4, 10):
        c.fill(x, 6, x + 1, 9)
    return c


def i_tempo():            # a heartbeat: beats per minute
    c = C(); c.line(0, 7, 11, 7, 1)
    c.poly([(0, 7), (3, 7), (4, 9), (5, 1), (7, 11), (8, 6), (9, 7), (11, 7)])
    return c


def i_scale():            # notes climbing a staff
    c = C()
    for y in (2, 5, 8, 11):
        c.line(0, y, 11, y, 1)
    for x, y in ((0, 9), (3, 7), (6, 5), (9, 3)):
        c.fill(x, y, x + 1, y + 1)
    return c


def i_quantize():         # notes snapped onto the grid
    c = C()
    for y in (1, 4, 7, 10):
        for x in (1, 4, 7, 10):
            c.px(x, y, 1)
    for x, y in ((1, 7), (4, 4), (7, 7), (10, 1)):
        c.fill(x - 1, y - 1, x + 1, y + 1)
    return c


def i_glide():            # from one note to the next, smoothly
    c = C(); c.fill(0, 9, 1, 10); c.fill(10, 1, 11, 2)
    c.curve(lambda t: 9.5 - 8 * (3 * t * t - 2 * t * t * t), 2, 9)
    return c


def i_slide():            # two held notes tied by a straight slide
    c = C(); c.fill(0, 8, 4, 9); c.fill(7, 2, 11, 3); c.line(4, 8, 7, 3, 2)
    return c


def i_voice():            # stacked voices
    c = C()
    c.rect(4, 0, 11, 5, 1, True); c.rect(2, 3, 9, 8, 2, True)
    for y in range(6, 12):
        for x in range(0, 8):
            c.set(x, y, 0)
    c.rect(0, 6, 7, 11, 3, True)
    return c


def i_mod():              # FX: a spark
    c = C(); c.line(5, 0, 5, 10); c.line(0, 5, 10, 5)
    c.line(3, 3, 7, 7, 2); c.line(3, 7, 7, 3, 2); c.px(5, 5, 0)
    c.fill(9, 9, 10, 10, 1); c.px(10, 1, 1)
    return c


def i_noise():
    c = C()
    pts = [(0, 3, 3), (1, 8, 2), (2, 1, 1), (2, 5, 3), (3, 10, 3), (4, 3, 2), (5, 7, 3), (5, 0, 1), (6, 4, 1),
           (6, 10, 2), (7, 2, 3), (8, 6, 2), (8, 9, 1), (9, 1, 2), (9, 4, 3), (10, 8, 3), (11, 2, 1), (11, 6, 2),
           (1, 11, 1), (3, 6, 1), (7, 11, 1), (10, 11, 2), (0, 6, 1), (4, 9, 1)]
    for x, y, v in pts:
        c.px(x, y, v)
    return c


def i_sub():              # a fast wave over a slow one
    c = C(); c.curve(lambda t: 2.5 - 1.8 * math.sin(TAU * 3 * t), v=1)
    c.poly([(0, 11), (0, 6), (5, 6), (5, 11), (11, 11), (11, 6)])
    return c


def i_ratio():            # two wheels, small and big
    c = C(); c.circ(2.5, 3.5, 2.2); c.circ(7.5, 7.5, 3.8); c.px(2.5, 3.5, 2); c.px(7.5, 7.5, 2)
    return c


def i_algorithm():        # operators feeding a carrier
    c = C()
    for x, y in ((2, 2), (9, 2), (5.5, 8)):
        c.circ(x, y, 1.6)
    c.line(3, 4, 5, 6, 2); c.line(8, 4, 6, 6, 2); c.line(5.5, 10, 5.5, 11)
    return c


def i_sample():           # a recorded waveform in its frame
    c = C(); c.rect(0, 0, 11, 11, 1, True)
    for x, h in ((2, 1), (3, 3), (4, 4), (5, 2), (6, 4), (7, 3), (8, 2), (9, 1)):
        c.line(x, 5.5 - h, x, 5.5 + h)
    return c


def i_steps():            # a step grid, some on
    c = C()
    for i in range(8):
        x, y = (i % 4) * 3, 1 + (i // 4) * 6
        if i in (0, 2, 5, 7):
            c.fill(x, y, x + 1, y + 3)
        else:
            c.rect(x, y, x + 1, y + 3, 1)
    return c


def i_accent():           # one beat stands out
    c = C()
    for x in (0, 3, 9):
        c.line(x, 11, x, 8, 1); c.line(x + 1, 11, x + 1, 8, 1)
    c.fill(6, 1, 7, 11); c.px(6.5, -1)
    return c


def i_time():             # an hourglass
    c = C(); c.line(1, 0, 10, 0); c.line(1, 11, 10, 11)
    c.poly([(2, 1), (5, 5), (6, 5), (9, 1)]); c.poly([(2, 10), (5, 6), (6, 6), (9, 10)])
    c.fill(4, 9, 7, 10, 2); c.px(5, 8, 2); c.px(6, 8, 2)
    return c


def i_phase():            # a phasor
    c = C(); c.circ(5.5, 5.5, 4.6, 1); c.line(5.5, 5.5, 9, 2.5); c.disc(9, 2.5, 1)
    c.line(5.5, 5.5, 9, 5.5, 2)
    return c


def i_fade():             # a ramp of ink
    c = C()
    for x in range(N):
        top = 11 - x
        for y in range(top, 12):
            c.px(x, y, 1 + (x * 3) // 12)
    return c


def i_mix():              # two signals become one
    c = C(); c.poly([(0, 1), (3, 1), (6, 5.5)]); c.poly([(0, 10), (3, 10), (6, 5.5)], 2)
    c.line(6, 5.5, 11, 5.5)
    return c


def i_keytrack():         # higher keys, more
    c = C(); c.line(0, 6, 11, 1, 2)
    for x in range(0, 12, 2):
        c.line(x, 8, x, 11)
    for x in (1, 5, 9):
        c.px(x, 8, 1); c.px(x, 9, 1)
    return c


def i_size():             # rooms, growing
    c = C(); c.rect(0, 0, 11, 11, 1, True); c.rect(2, 2, 9, 9, 2, True); c.rect(4, 4, 7, 7, 3)
    return c


def i_damp():             # a ringing that dies away
    c = C(); c.axis()
    c.curve(lambda t: 5.5 - 5 * math.exp(-3 * t) * math.cos(TAU * 2.5 * t))
    return c


def i_tone():             # a tilt around its pivot
    c = C(); c.line(0, 9, 11, 2); c.poly([(4, 10), (5.5, 7), (7, 10)], 2); c.line(4, 10, 7, 10, 2)
    return c


def i_sweep():            # a filter swept along an arc
    c = C()
    for i in range(10):
        a = math.pi * (1.05 + 0.85 * i / 9)
        c.px(5.5 + 5 * math.cos(a), 10 + 8 * math.sin(a), 3)
    c.poly([(8, 1), (10, 2), (9, 4)])
    c.line(0, 11, 11, 11, 1)
    return c


def i_vibrato():          # a held note that wobbles
    c = C(); c.fill(0, 4, 2, 6)
    c.curve(lambda t: 5 - 1.6 * math.sin(TAU * 3 * t), 3, 11)
    c.line(3, 9, 11, 9, 1)
    return c


def i_loop():             # the repeat sign
    c = C(); c.fill(0, 1, 1, 10); c.line(3, 1, 3, 10); c.fill(5, 3, 6, 4, 2); c.fill(5, 7, 6, 8, 2)
    c.line(9, 0, 9, 11, 1); c.line(11, 0, 11, 11, 1)
    return c


def i_hold():             # a fermata
    c = C()
    for i in range(15):
        a = math.pi * (1 + i / 14)
        c.px(5.5 + 5 * math.cos(a), 7 + 5 * math.sin(a))
    c.fill(5, 5, 6, 6); c.line(0, 10, 11, 10, 1)
    return c


DIG = {"1": [".#.", "##.", ".#.", ".#.", "###"], "2": ["##.", "..#", ".#.", "#..", "###"],
       "3": ["##.", "..#", ".#.", "..#", "##."]}


def i_order():            # 1 2 3
    c = C()
    for k, d in enumerate("123"):
        for y, r in enumerate(DIG[d]):
            for x, ch in enumerate(r):
                if ch == "#":
                    c.px(k * 4 + x, 2 + k * 2 + y, 3 if k == 0 else 2)
    return c


def i_prob():             # a per cent sign
    c = C(); c.line(1, 11, 10, 0); c.rect(0, 0, 3, 3, 3, True); c.rect(8, 8, 11, 11, 3, True)
    return c


def i_length():           # a ruler
    c = C(); c.line(0, 9, 11, 9)
    for x, h in ((0, 6), (3, 2), (6, 4), (9, 2), (11, 6)):
        c.line(x, 9, x, 9 - h, 3 if h == 6 else 2)
    c.line(1, 4, 10, 4, 1)
    return c


def i_division():         # ÷
    c = C(); c.line(0, 5.5, 11, 5.5); c.fill(5, 1, 6, 2); c.fill(5, 9, 6, 10)
    return c


def i_chip():
    c = C(); c.rect(2, 2, 9, 9, 3, True); c.px(4, 4, 2)
    for k in (3, 5, 6, 8):
        c.px(k, 0, 2); c.px(k, 11, 2); c.px(0, k, 2); c.px(11, k, 2)
    return c


def i_midi():             # a five-pin socket
    c = C(); c.circ(5.5, 5.5, 5.3, 3)
    for a in (180, 225, 270, 315, 360):
        r = math.radians(a)
        c.px(5.5 + 3.2 * math.cos(r), 6 + 3.2 * math.sin(r), 2)
    c.fill(5, 10, 6, 11, 0)
    return c


def i_save():             # a floppy
    c = C(); c.rect(0, 0, 11, 11, 3); c.set(11, 0, 0); c.px(10, 1)
    c.fill(3, 1, 8, 3, 2); c.set(6, 2, 0); c.rect(2, 7, 9, 11, 1)
    return c


def i_load():             # a folder that gives something back
    c = C(); c.poly([(0, 11), (0, 3), (3, 3), (4, 4), (11, 4), (11, 11), (0, 11)], 2)
    c.line(5.5, 10, 5.5, 1); c.poly([(3, 3), (5.5, 0.5), (8, 3)])
    c.set(5, 0, 3)
    return c


def i_clear():            # an eraser
    c = C(); c.poly([(1, 8), (6, 1), (11, 5), (6, 11), (3, 11), (1, 8)])
    c.line(3, 5, 8, 9, 2)
    for x, y in ((2, 8), (3, 9), (4, 10), (3, 8), (4, 9), (5, 10), (4, 8), (5, 9), (2, 9)):
        c.px(x, y, 2)
    c.line(8, 11, 11, 11, 1)
    return c


def i_dsin():
    return wave(lambda t: abs(math.sin(TAU * t)) * 1.0 if t < .5 else math.sin(TAU * t))


def i_spls():             # saw-pulse: a ramp that holds, then falls
    c = C(); c.axis()
    c.poly([(0, 10), (3, 1), (5, 1), (5, 10), (6, 10), (9, 1), (11, 1), (11, 10)])
    return c


def i_tape():             # two reels, the tape between them
    c = C(); c.circ(2.6, 4, 2.4); c.circ(8.4, 4, 2.4); c.px(2.6, 4, 2); c.px(8.4, 4, 2)
    c.line(0, 4, 0, 9, 2); c.line(0, 9, 11, 9, 2); c.line(11, 4, 11, 9, 2); c.fill(4, 10, 7, 11, 1)
    return c


def i_drum():             # a drum and two sticks
    c = C(); c.line(0, 0, 4, 4, 2); c.line(11, 0, 7, 4, 2)
    c.rect(1, 5, 10, 11, 3, True); c.line(2, 7, 9, 7, 1)
    for x in (3, 5, 7):
        c.px(x, 9, 1); c.px(x + 1, 10, 1)
    return c


def i_mouth():            # a speech bubble that sings
    c = C(); c.rect(0, 0, 11, 8, 3, True); c.poly([(3, 8), (2, 11), (6, 8)])
    c.set(4, 8, 0); c.set(5, 8, 0)
    c.curve(lambda t: 4 - 2 * math.sin(TAU * 1.5 * t), 2, 9, 2)
    return c


def i_trio():             # strings and a bow
    c = C()
    for x in (3, 5, 7):
        c.line(x, 0, x, 11, 2)
    c.line(0, 9, 11, 2); c.line(0, 10, 11, 3, 1)
    return c


def i_drawbar():          # organ drawbars, pulled out
    c = C(); c.line(0, 0, 11, 0, 1)
    for k, h in enumerate((7, 10, 4, 8)):
        x = k * 3
        c.line(x, 1, x, h - 1, 2); c.line(x + 1, 1, x + 1, h - 1, 2)
        c.fill(x, h - 1, x + 1, h + 1, 3)
    return c


def i_slice():            # a waveform cut in slices
    c = C()
    for x, h in ((0, 2), (1, 4), (2, 3), (4, 4), (5, 2), (6, 1), (8, 3), (9, 4), (10, 2), (11, 1)):
        c.line(x, 5.5 - h, x, 5.5 + h)
    for x in (3, 7):
        for y in range(0, 12, 2):
            c.px(x, y, 2)
    return c


def i_grain():            # little windowed bursts, scattered
    c = C()
    for gx, gy in ((0, 2), (6, 0), (2, 7), (8, 6)):
        c.poly([(gx, gy + 3), (gx + 1, gy + 1), (gx + 2, gy), (gx + 3, gy + 1), (gx + 4, gy + 3)], 3)
        c.line(gx, gy + 4, gx + 4, gy + 4, 1)
    return c


ICONS = {
    "generic": i_generic,
    "attack": lambda: env(0), "decay": lambda: env(1), "sustain": lambda: env(2),
    "release": lambda: env(3), "env": lambda: env(None),
    "cutoff": i_cutoff, "reso": i_reso, "rate": i_rate, "lfo_wave": i_lfo, "wave": i_wave,
    "pulse": i_pulse, "shape": i_shape, "pitch": i_pitch, "tune": i_tune, "detune": i_detune,
    "transpose": i_transpose, "octave": i_octave, "level": i_level, "pan": i_pan, "mute": i_mute,
    "dist": i_dist, "drive": i_drive, "fold": i_fold, "bits": i_bits, "chorus": i_chorus,
    "delay": i_delay, "reverb": i_reverb, "feedback": i_feedback, "arp": i_arp, "gate": i_gate,
    "swing": i_swing, "tempo": i_tempo, "scale": i_scale, "quantize": i_quantize, "glide": i_glide,
    "slide": i_slide, "voice": i_voice, "mod": i_mod, "noise": i_noise, "sub": i_sub,
    "ratio": i_ratio, "algorithm": i_algorithm, "sample": i_sample, "steps": i_steps,
    "accent": i_accent, "time": i_time, "phase": i_phase, "fade": i_fade, "mix": i_mix,
    "keytrack": i_keytrack, "size": i_size, "damp": i_damp, "tone": i_tone, "sweep": i_sweep,
    "vibrato": i_vibrato, "loop": i_loop, "hold": i_hold, "order": i_order, "prob": i_prob,
    "length": i_length, "division": i_division, "chip": i_chip, "midi": i_midi, "save": i_save,
    "load": i_load, "clear": i_clear,
    "w_sin": W(lambda t: math.sin(TAU * 1.5 * t)),
    "w_tri": W(tri),
    "w_saw": W(saw),
    "w_sqr": lambda: sqr_w(.5),
    "w_pls": lambda: sqr_w(.25),
    "w_pwm": lambda: sqr_w(0, 2.2, pwm=True),
    "w_sh": None,
    "w_dsin": i_dsin, "w_spls": i_spls,
    "w_rsaw": lambda: res_w(lambda t: 1 - t),
    "w_rtri": lambda: res_w(lambda t: 1 - abs(2 * t - 1)),
    "w_rtrp": lambda: res_w(lambda t: min(1, 3 * t, 3 * (1 - t))),
    "tape": i_tape, "drum": i_drum, "mouth": i_mouth, "trio": i_trio, "drawbar": i_drawbar,
    "slice": i_slice, "grain": i_grain,
}


def i_sh():               # sample and hold: random held steps
    c = C(); c.axis()
    c.poly([(0, 7), (2, 7), (2, 2), (4, 2), (4, 9), (6, 9), (6, 4), (8, 4), (8, 10), (10, 10), (10, 3), (11, 3)])
    return c


ICONS["w_sh"] = i_sh


def build(names):
    from PIL import Image
    cols = 16
    rows = (len(names) + cols - 1) // cols
    img = Image.new("L", (cols * N, rows * N), 0)
    for i, n in enumerate(names):
        c = ICONS[n]()
        ox, oy = (i % cols) * N, (i // cols) * N
        for y in range(N):
            for x in range(N):
                img.putpixel((ox + x, oy + y), c.p[y][x] * 85)
    return img


def main(argv):
    names = json.loads((ROOT / "assets" / "icons.json").read_text())["names"]
    missing = [n for n in names if n not in ICONS]
    if missing:
        raise SystemExit(f"draw_icons: not drawn: {missing}")
    out = Path(argv[0]) if argv and not argv[0].startswith("--") else ROOT / "assets" / "icons.png"
    build(names).save(out)
    print(f"draw_icons: {len(names)} icons -> {out}")



# ---- icons drawn by hand, pixel by pixel ('#' full ink, '+' two thirds, ':' a third) ----
HAND = {
    "pitch": [          # a note on a faint staff
        "............",
        "......###...",
        "......#..#..",
        "::::::#:::::",
        "......#.....",
        "......#.....",
        "::::::#:::::",
        "...####.....",
        "..#####.....",
        "::####::::::",
        "............",
        "............"],
    "tune": [           # a needle tuner
        "............",
        "..:..#...:..",
        ".....#......",
        ":....#.....:",
        ".....#......",
        "+....#.....+",
        ".....#......",
        ".....#......",
        "....###.....",
        "....###.....",
        "............",
        "::::::::::::"],
    "detune": [         # two voices drifting apart
        "..###.......",
        ".#...#......",
        "#.::::#.....",
        ".:...:.#....",
        ":.....:.#...",
        ":......:.#..",
        "........:.#.",
        "........:..#",
        ".........::.",
        "............",
        "............",
        "............"],
    "mute": [           # a speaker, struck through
        "...........#",
        ".....#....#.",
        "....##...#..",
        "..###+..#...",
        "..#..+.#....",
        "..#..+#.....",
        "..#..#......",
        "..##+#......",
        "...#++......",
        "..#..#......",
        ".#..........",
        "#..........."],
    "drive": [          # a gauge pushed into the red
        "............",
        "...:::+##...",
        "..:.....##..",
        ".:.......#..",
        ":.......#.#.",
        ":......#..#.",
        ":.....#...#.",
        ":....#.....:",
        ":...##......",
        "....##......",
        "............",
        "::::::::::::"],
    "chorus": [         # three voices, slightly apart
        ".::.....::..",
        ":..::.::..::",
        "............",
        "..##.....##.",
        "##..##.##..#",
        "......#.....",
        "............",
        ".++.....++..",
        "+..++.++..++",
        "......+.....",
        "............",
        "............"],
    "quantize": [       # notes snapped onto the grid
        "............",
        ".:..:..:..##",
        "..........##",
        "............",
        ".:..##.:..:.",
        "....##......",
        "............",
        "##..:..##.:.",
        "##.....##...",
        "............",
        ".:..:..:..:.",
        "............"],
    "vibrato": [        # a held note that wobbles
        "............",
        "............",
        "............",
        "......#...#.",
        "###..#.#.#.#",
        "####.....#..",
        "###.........",
        "............",
        "............",
        "............",
        "::::::::::::",
        "............"],
    "clear": [          # an eraser
        "......#.....",
        ".....#.#....",
        "....#...#...",
        "...#.....#..",
        "..#+.....#..",
        ".#+++...#...",
        "#+++++.#....",
        ".#+++##.....",
        "..#+#.......",
        "...#........",
        "............",
        "...:::::::::"],
    "sample": [         # a recorded waveform in its frame
        ":::::::::::.",
        ":..........:",
        ":....#.....:",
        ":...##..#..:",
        ":.#.###.##.:",
        ":#########.:",
        ":.#.###.##.:",
        ":...##..#..:",
        ":....#.....:",
        ":..........:",
        ".::::::::::.",
        "............"],
    "arp": [            # notes up, then down
        "............",
        "......##....",
        "......##....",
        "...##....##.",
        "...##....##.",
        "##.........#",
        "##.........#",
        "............",
        "............",
        "............",
        "::::::::::::",
        "............"],
    "trio": [           # strings and a bow
        "...+.+.+....",
        "...+.+.+....",
        "...+.+.+..##",
        "...+.+.+##..",
        "...+.+##....",
        "...+##.+....",
        "..##.+.+....",
        "##.+.+.+....",
        "...+.+.+....",
        "...+.+.+....",
        "..+++++++...",
        "............"],
    "slice": [          # a waveform cut in slices
        "...+...+....",
        "............",
        ".#.+...+.#..",
        "##.+#..+##..",
        "##.##..+###.",
        "####.##+####",
        "##.##..+###.",
        "##.+#..+##..",
        ".#.+...+.#..",
        "............",
        "...+...+....",
        "............"],
    "tape": [           # two reels, the tape below
        ".###....###.",
        "#...#..#...#",
        "#.+.#..#.+.#",
        "#...#..#...#",
        ".###....###.",
        "+..........+",
        "+..........+",
        "+..........+",
        "++++++++++++",
        "............",
        "...::::::...",
        "............"],
    "pulse": [          # a narrow pulse train, its width marked
        "............",
        ".###....###.",
        ".#.#....#.#.",
        ".#.#....#.#.",
        ".#.#....#.#.",
        ".#.#....#.#.",
        ".#.#....#.#.",
        ".#.#....#.#.",
        "##.######.##",
        "............",
        ".:.:........",
        ".:::........"],
}
for _n, _rows in HAND.items():
    ICONS[_n] = (lambda rows: (lambda: (lambda c: (c.art(rows), c)[1])(C())))(_rows)

HAND.update({
    "mix": [            # two signals that overlap
        "............",
        "..###.......",
        ".#...#......",
        "#...+++.....",
        "#..+#..+....",
        "#..+#..+....",
        ".#.+.#.+....",
        "..##+#.+....",
        "....+..+....",
        ".....++.....",
        "............",
        "............"],
    "fade": [           # a line that fades out
        "##..........",
        "..##........",
        "....##......",
        "......++....",
        "........++..",
        "..........::",
        "............",
        "............",
        "............",
        "............",
        "............",
        "::::::::::::"],
    "drum": [           # a kick drum, from the front
        "...######...",
        "..#......#..",
        ".#........#.",
        "#..::::....#",
        "#.:....:...#",
        "#.:.++.:...#",
        "#.:.++.:...#",
        "#..::::....#",
        ".#........#.",
        "..#......#..",
        "...######...",
        ".++......++."],
    "tape": [           # two reels, the tape below
        "............",
        ".###....###.",
        "#...#..#...#",
        "#.+.#..#.+.#",
        "#...#..#...#",
        ".###....###.",
        "+..........+",
        "+..........+",
        "++++++++++++",
        "............",
        "...::::::...",
        "............"],
})
for _n, _rows in HAND.items():
    ICONS[_n] = (lambda rows: (lambda: (lambda c: (c.art(rows), c)[1])(C())))(_rows)


if __name__ == "__main__":
    main(sys.argv[1:])
