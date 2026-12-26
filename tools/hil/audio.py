# SPDX-License-Identifier: GPL-3.0-only
"""The captured audio, looked at statistically (phase 2 of the plan): level, clipping, gaps (a dropout: the sound
stops for a few ms and comes back, as a flash erase or a late block does) and clicks (a single-sample jump far above
what the signal around it does, as a cut without a fade does). Bit-exact comparison is phase 3."""
import wave

import numpy as np

FS = 44100


def analyse(a, fs=FS):
    """a: int16 (n, 2). -> dict of numbers and the times (s) of what looks wrong"""
    if a is None or len(a) == 0:
        return {"captured": False}
    x = a.astype(np.float64).mean(axis=1) / 32768.0
    n = len(x)
    out = {"captured": True, "seconds": n / fs, "peak_dbfs": _db(np.max(np.abs(x))), "rms_dbfs": _db(np.sqrt(np.mean(x * x)))}
    out["clipped"] = int(np.count_nonzero(np.abs(a) >= 32767))
    # gaps: 2 ms windows below -70 dBFS with sound (above -45 dBFS) in the 50 ms before and after
    w = int(fs * 0.002)
    m = n // w
    if m > 60:
        # (2.1 HIL, DevOps 2026-12-18: the factory song's stereo chorus cancels in L+R, a false gap) each channel's
        # energy, the louder one: a dropout silences both
        c = a[:m * w].astype(np.float64) / 32768.0
        e = np.sqrt(np.mean(c.reshape(m, w, 2) ** 2, axis=1)).max(axis=1)
        quiet, loud = e < 10 ** (-70 / 20), e > 10 ** (-45 / 20)
        k = 25
        gaps = [i * w / fs for i in range(k, m - k) if quiet[i] and loud[i - k:i].any() and loud[i + 1:i + 1 + k].any()]
        out["gaps"] = _merge(gaps, 0.01)
    else:
        out["gaps"] = []
    # clicks: the second difference far above its local spread (median absolute value over 10 ms)
    d2 = np.abs(np.diff(x, 2))
    if len(d2) > 1000:
        win = int(fs * 0.01)
        med = np.convolve(d2, np.ones(win) / win, mode="same")
        hits = np.nonzero((d2 > 12 * med + 0.02))[0]
        out["clicks"] = _merge([i / fs for i in hits], 0.005)
    else:
        out["clicks"] = []
    return out


def _db(v):
    return float(20 * np.log10(v)) if v > 0 else -120.0


def _merge(ts, gap):
    out = []
    for t in ts:
        if not out or t - out[-1] > gap:
            out.append(round(t, 4))
    return out


def save_wav(path, a, fs=FS):
    with wave.open(path, "wb") as w:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(fs)
        w.writeframes(np.ascontiguousarray(a, dtype=np.int16).tobytes())


def self_test():
    """the analyser on made-up audio: a clean tone, then the same with a 5 ms hole and a single-sample spike"""
    t = np.arange(FS * 2) / FS
    tone = (0.3 * np.sin(2 * np.pi * 220 * t) * 32767).astype(np.int16)
    clean = np.stack([tone, tone], axis=1)
    a = analyse(clean)
    bad = clean.copy()
    bad[FS // 2:FS // 2 + int(FS * 0.006)] = 0
    bad[FS + 1234] = 30000
    b = analyse(bad)
    ok = not a["gaps"] and not a["clicks"] and len(b["gaps"]) == 1 and len(b["clicks"]) >= 1
    return ok, a, b
