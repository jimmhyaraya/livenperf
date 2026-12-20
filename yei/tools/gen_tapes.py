# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Jimmhy Araya
"""J-TAPE's tape banks (Yei Edition 0.5): mellodron's three banks, made into two Felucca user sample slots each
(USR1, USR2: firmware/src/eng_sample.c smp_user_hdr_t, IMA ADPCM at 11025 Hz, looped), for the web editor's TAPES
page or tools/fm1_sample_upload.py.

The recordings are NOT GPL and are not kept in this repository: they are Bernie Kornowicz's (Taijiguy), published
through Leisureland, free for freeware with credit, never for commercial use (see TAPES-LICENSE.txt). This script
reads them from mellodron's generated header (github.com/eduskii/mellodron firmware/gen/mel_tapes.h).

  python3 tools/gen_tapes.py path/to/mel_tapes.h out_dir [--wav]

Writes out_dir/<BANK>.yeitape (a container: "YEITAPE1", then per slot u32 header length, header, u32 data length,
data) and, with --wav, a WAV of each zone to listen to. STRINGS keeps 6 of its 12 roots (every 6 semitones) so the
bank fits the 160 KiB of USR1 + USR2."""
import re
import struct
import sys
import wave
import zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import sampleio as sio  # noqa: E402

BLK_FILT = [(0, 0), (60, 0), (122, -60), (115, -52), (126, -63), (124, -61), (118, -58), (108, -52),
            (98, -55), (88, -50), (76, -46), (60, -40), (40, -36), (16, -32), (30, 0), (-30, -24)]
SLOT_RATE = 11025
BANKS = {"FLUTE": None, "STRINGS": [0, 2, 4, 6, 8, 10], "CHOIR": None}   # zones kept (None: all)


def s16(v):
    v &= 0xFFFF
    return v - 0x10000 if v & 0x8000 else v


def parse(path):
    s = Path(path).read_text()
    nums = lambda body: [int(x, 0) for x in re.findall(r"-?0x[0-9a-fA-F]+|-?\d+", body)]
    def arr(name):
        m = re.search(r"\b" + name + r"\[[^\]]*\](?:\[[^\]]*\])?\s*=\s*\{(.*?)\};", s, re.S)
        return m.group(1)
    zones = [nums(z) for z in re.findall(r"\{([^{}]*)\}", arr("MEL_ZONE"))]
    data = bytes(int(x) for x in re.findall(r"\d+", arr("MEL_DATA")))
    cks = nums(arr("MEL_CKS"))
    names = re.findall(r'"(\w+)"', arr("MEL_SET_NAME"))
    z0, nz = nums(arr("MEL_SET_Z0")), nums(arr("MEL_SET_NZ"))
    return zones, data, cks, names, z0, nz


def decode(z, data, cks):
    off, n, ls, ck, root, lo, hi, sh, kind, gain = z[:10]
    first = cks[ck]
    out = []
    if kind == 0:                                     # block ADPCM: 32 samples in 17 bytes
        p1, p2 = s16(first & 0xFFFF), s16(first >> 16)
        for pos in range(n):
            blk = off + (pos >> 5) * 17
            hd = data[blk]
            b = data[blk + 1 + ((pos & 31) >> 1)]
            code = b >> 4 if pos & 1 else b & 15
            c1, c2 = BLK_FILT[hd >> 4]
            p = ((c1 * p1 + c2 * p2 + 32) >> 6) + ((code ^ 8) - 8) * (1 << (hd & 15))
            p2, p1 = p1, max(-32768, min(32767, p))
            out.append(p1)
    elif kind == 3:                                   # IMA ADPCM
        pred, idx = s16(first & 0xFFFF), first >> 16
        for pos in range(n):
            b = data[off + (pos >> 1)]
            code = b >> 4 if pos & 1 else b & 15
            step = sio.IMA_STEP[idx]
            vd = step >> 3
            if code & 4: vd += step
            if code & 2: vd += step >> 1
            if code & 1: vd += step >> 2
            pred = max(-32768, min(32767, pred - vd if code & 8 else pred + vd))
            idx = max(0, min(88, idx + sio.IMA_IDX[code & 7]))
            out.append(pred)
    else:
        raise ValueError(f"zone kind {kind}")
    if sh != 1:
        raise ValueError(f"zone rate 22050 >> {sh}: only 11025 Hz tapes")
    return [max(-32768, min(32767, v * gain // 32)) for v in out], ls, root


# each set's level (the slot header's rsv byte, Q6: eng_tape.c): Init as loud as JUNO's median (tests/yei_engines_test.c
# LEVELS=1 TAPES=X.yeitape: FLUTE -11.9, STRINGS -16.5, CHOIR -16.2 dB at 64, JUNO -13.2)
LEVEL = {"FLUTE": 55, "STRINGS": 94, "CHOIR": 90}


def tape_cents(x, ls, root):
    """(0.5 QA JA-02) how far the tape plays from its root, in cents, measured on its loop (autocorrelation around the
    root's period, parabolic peak): the recordings are off by up to 26 cents; the slot's root16 takes it in"""
    import numpy as np
    seg = np.asarray(x[ls:ls + SLOT_RATE], dtype=np.float64)
    seg -= seg.mean()
    f0 = 440.0 * 2 ** ((root - 69) / 12)
    p0 = SLOT_RATE / f0
    lags = np.arange(int(p0 * 0.94), int(p0 * 1.06) + 2)
    n = len(seg) - lags[-1] - 1
    ac = np.array([np.dot(seg[:n], seg[k:k + n]) / np.sqrt(np.dot(seg[k:k + n], seg[k:k + n]) + 1e-9) for k in lags])
    i = int(np.argmax(ac[1:-1])) + 1
    a, b, c = ac[i - 1], ac[i], ac[i + 1]
    lag = lags[i] + (0.5 * (a - c) / (a - 2 * b + c) if a - 2 * b + c else 0.0)
    return 1200 * np.log2((SLOT_RATE / lag) / f0)


def slot(name, zones, level=64):
    """zones: [(samples, loop start, root, lo, hi)] -> (480-byte header, ADPCM data)"""
    zb, data = b"", bytearray()
    rate = SLOT_RATE * 65536 // 44100
    for x, ls, root, lo, hi in zones:
        adp, (pred, idx) = sio.ima_encode(x, ls)
        r16 = root * 16 + round(tape_cents(x, ls, root) / 6.25)   # (1/16 st = 6.25 cents)
        zb += struct.pack("<5I2h4B", len(data), len(x), ls, len(x) - 1, rate, r16, pred, idx, lo, hi, 1)
        data += adp
        if len(data) & 1:
            data += b"\0"
    if len(data) > sio.SLOT_MAX_DATA or not 1 <= len(zones) <= 16:
        raise ValueError(f"{name}: {len(data)} B in {len(zones)} zones does not fit a slot")
    nm = name.upper()[:8].encode().ljust(8, b"\0")
    hdr = struct.pack("<IHBB8sII8x", 0x504D5346, 1, len(zones), level, nm, len(data), zlib.crc32(data)) + zb
    return hdr.ljust(sio.SLOT_HDR_LEN, b"\0"), bytes(data)


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    zones, data, cks, names, z0, nz = parse(sys.argv[1])
    out = Path(sys.argv[2])
    out.mkdir(parents=True, exist_ok=True)
    for b, (name, keep) in enumerate(BANKS.items()):
        k = names.index(name)
        idx = keep if keep is not None else list(range(nz[k]))
        tapes = [decode(zones[z0[k] + i], data, cks) for i in idx]
        roots = [t[2] for t in tapes]
        split = sio.key_split(roots)
        full = [(x, ls, root, lo, hi) for (x, ls, root), (lo, hi) in zip(tapes, split)]
        half = (len(full) + 1) // 2                  # low roots in USR1, high in USR2
        if name == "FLUTE":
            half = 5                                 # (5 x 14 KB + 3 x 14 KB: each under 79.5 KB)
        parts = [slot(f"{name[:7]}1", full[:half], LEVEL[name]), slot(f"{name[:7]}2", full[half:], LEVEL[name])]
        blob = b"YEITAPE1" + b"".join(struct.pack("<I", len(h)) + h + struct.pack("<I", len(d)) + d for h, d in parts)
        (out / f"{name}.yeitape").write_bytes(blob)
        print(f"{name}: {len(full)} tapes, roots {roots}, slots {len(parts[0][1])} + {len(parts[1][1])} B "
              f"= {(len(parts[0][1]) + len(parts[1][1])) / 1024:.1f} KiB")
        if "--wav" in sys.argv:
            for x, ls, root, lo, hi in full:
                with wave.open(str(out / f"{name}-{root}.wav"), "wb") as w:
                    w.setnchannels(1), w.setsampwidth(2), w.setframerate(SLOT_RATE)
                    w.writeframes(struct.pack(f"<{len(x)}h", *x))


if __name__ == "__main__":
    main()
