#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""Pre-rasterise TTF fonts into anti-aliased 4-bit alpha glyph tables for the UI (run by
tools/build.py generate() with --preset inter-tight).

  gen_aa_font.py OUT.h --preset standin|inter-tight [--tracking EM] [--gamma G] [--kern-min N]
  gen_aa_font.py OUT.h --face NAME=FONT[#index]:PX:FIRST-LAST[+0xNN,...] ...   (explicit faces)

Faces of the presets (S labels, M values/headers, L big numerals / titles):
  standin     an installed Inter (~/Library/Fonts/Inter.ttc, else Inter in fonts/ next to tools/) with
              -2.5 % tracking: a stand-in for Inter Tight, for previews only.
  inter-tight assets/fonts/InterTight[wght].ttf (SIL OFL 1.1, Google Fonts) at weights 400 / 500 / 600.

Output (a C header; the glyph / font types live in the renderer, firmware/src/gfx.c):
  AF_<N>_DATA   4-bit alpha, trimmed to the ink box, rows back to back, each glyph a byte-aligned bit stream
                (MSB first) of canonical Huffman codes (AF_<N>_HC); a symbol is a value and a repeat count:
                a run of 1..16 zeros or 15s, or one value 1..14 (huff_pack; about 28 % less than 2 px per byte)
  AF_<N>_HC     the code: the number of codes of each length 1..15, then the symbols in code order
                ((count - 1) << 4 | value)
  AF_<N>_G      aag_t {off, adv (1/16 px), bx, by, bw, bh} per glyph and phase (PHASES of S M, PHASES_L of L:
                the glyph drawn at a pen of +0, +1/phases .. px, next to each other), ASCII 32..126, then the
                extras (Latin-1 by their code; the ellipsis U+2026 as code 0x85, as in Windows-1252)
  AF_<N>_KERN / _KD  kerning pairs (key = a<<8|b, sorted) and their deltas in 1/16 px (GPOS of the weight)
  AF_<N>        aafont_t (its last field: log2 of the phases)
Prints the byte cost of every face.
"""
import argparse
import heapq
import os
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import aa_raster as ar  # noqa: E402

FONTS = Path(__file__).resolve().parents[1] / "fonts"
LOCAL_INTER = os.path.expanduser("~/Library/Fonts/Inter.ttc")   # 4.001: 0 Regular, 10 Medium, 12 SemiBold
EXTRAS = [0xA9, 0xB0, 0xB7, 0xC4, 0xD6, 0xDC, 0xE4, 0xF6, 0xFC, 0x2026]  # (c) deg . A: O: U: a: o: u: (Latin-1), ...
CODE = {0x2026: 0x85}                  # characters outside Latin-1 -> their one-byte code in the firmware
PHASES, PHASES_L = 4, 2                # horizontal phases per glyph (aa_raster.raster_font): S M, L
# faces stored Huffman-coded (--huff): M and L. S, the most drawn and the least compressible (-15 %), stays
# 2 px per byte, so the labels draw at full speed
HUFF = [("M", "L", "J", "K", "P", "Q", "R", "S", "N", "X", "T", "Y")]   # (J K P Q R: Jr-106 only, FELUCCA_JUNO=1: the patch name and the bank)
# L draws only "FELUCCA", the UPDATE MODE countdown digit, the calibration's control names (panel.c
# B_NAME / E_NAME) and MENU > LARGE's card values and page titles (ui_draw.c draw_column_tall, ui_graph.c
# graph_title: # . / J W too; a value with another character is set in M): a sparse face of those glyphs, the
# space as its range and the rest as extras
# (ui_test.c checks that every L string is covered)
L_CHARS = " #+-./0123456789ABCDEFGHIJKLMNOPQRSTUVWXY"


# S M N X (JJ, 26-Dec: the originals' whole names, OSC 2 DETUNE, PORTAMENTO), Yei's small letters everywhere, in place of Inter
# Tight's: Saira Extra Condensed (SIL OFL 1.1), S the sections' titles and the lists, M the names under the knobs, N the pads' sections',
# Y (JJ, 26-Dec) what is inside the pads, as wide as N, capitals of 12 px (N's 10), only Y_CHARS (yei_padlabel_test.c);
# all of them drawn taller than the font has them (UX: the same width, more to read); X the figures inside the knobs, as it is
TALL = {"S": ("Medium", 1.2, 0.95, 2, 19), "M": ("Medium", 1.29, 0.95, 1, 22), "N": ("SemiBold", 1.24, 0.88, 0, 18),
        "Y": ("SemiBold", 0, 0.86, 0, 18)}
SHIFT = {k: v[3:] for k, v in TALL.items()}   # rows less over the capitals, the line's height


# T (JJ, 26-Dec, UX): the synth's name in the status bar alone, J at the height of the square beside it (capitals 17): only the
# glyphs of the names (yei_panel_t.model; yei_name_test.c checks them)
T_CHARS = "013678ABCDFIMNOPRSVXZ"
Y_CHARS = "'+-./0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZd"


def tall(name, src=None, sy=None):
    """TALL's face (or the font src): its outlines sy times as high and sx as wide, unhinted, in a file of its own; sy 0: capitals
    of 17 px at 24 (Y: a hair under 12 at 11)"""
    from fontTools.pens.recordingPen import DecomposingRecordingPen
    from fontTools.pens.transformPen import TransformPen
    from fontTools.pens.ttGlyphPen import TTGlyphPen
    from fontTools.ttLib import TTFont
    if src is None:
        w, sy, sx = TALL[name][:3]
        src = str(FONTS.parent / "assets" / "fonts" / ("SairaExtraCondensed-%s.ttf" % w))
    else:
        sx = 1
    f = TTFont(src)
    sy = sy or (17 / 24 if name == "T" else 11.95 / 11) * f["head"].unitsPerEm / f["OS/2"].sCapHeight
    gs, g = f.getGlyphSet(), {}
    for n in f.getGlyphOrder():
        rec, pen = DecomposingRecordingPen(gs), TTGlyphPen(None)
        gs[n].draw(rec)
        rec.replay(TransformPen(pen, (sx, 0, 0, sy, 0, 0)))
        g[n] = pen.glyph()
    for n in g:
        f["glyf"][n] = g[n]
    for t in ("fpgm", "prep", "cvt ", "gasp"):
        if t in f:
            del f[t]
    f["hmtx"].metrics = {k: (round(a * sx), round(b * sx)) for k, (a, b) in f["hmtx"].metrics.items()}
    f["hhea"].ascent, f["hhea"].descent = int(f["hhea"].ascent * sy), int(f["hhea"].descent * sy)
    p = os.path.join(tempfile.mkdtemp(), "Tall%s.ttf" % name)
    f.save(p)
    return p


def jr106_faces(fallback):
    """Jr-106 (FELUCCA_JUNO=1): J, the patch name (Rajdhani Bold 24, all of ASCII; Yei 0.1.1: also the synth's name
    in the status bar), K, the footer's "BANK n" (0.3: "PRESET", "PAGE n") and the preset's number (Yei 0.1.1, UX's mock-up 2: Rajdhani Bold 28,
    capitals 18; only " -0123456789ABEGKNPRST": Yei 0.3 PRESET and PAGE), and the preset's name big on the synth screen, the largest that fits
    226 px (jr106.c jr_draw_name): Q Rajdhani Bold 46 (capitals 30), R 40, P 34, all of ASCII; then J. Rajdhani (SIL OFL 1.1) lives in assets/fonts/ (build-juno.sh fetches it); without it the
    UI font stands in, so a build never fails for want of a font"""
    if os.environ.get("FELUCCA_JUNO") != "1":
        return []
    r = FONTS.parent / "assets" / "fonts" / "Rajdhani-Bold.ttf"
    f = str(r) if r.exists() else fallback + "@600"
    if not r.exists():
        print("gen_aa_font: Rajdhani-Bold.ttf not in assets/fonts: the UI font stands in for J and K")
    sa = FONTS.parent / "assets" / "fonts"
    return [("S", tall("S"), 13, (32, 126), EXTRAS, 0.0, PHASES),
            ("M", tall("M"), 14, (32, 126), EXTRAS, 0.0, PHASES),
            ("N", tall("N"), 11, (32, 126), [], 0.0, PHASES_L),
            ("Y", tall("Y"), 11, (32, 32), [ord(c) for c in Y_CHARS], 0.0, PHASES),
            ("X", str(sa / "SairaExtraCondensed-SemiBold.ttf"), 18, (32, 122), [], 0.0, PHASES_L),
            ("J", f, 24, (32, 126), [], 0.0, PHASES_L),
            ("T", tall("T", f, 0) if r.exists() else f, 24, (32, 32), [ord(c) for c in T_CHARS], 0.0, 1),
            ("K", f, 28, (32, 32), [ord(c) for c in "-0123456789ABEFGKNPRSTVX"], 0.0, PHASES_L),   # (0.4: ENV / FX in the footer)
            ("P", f, 34, (32, 126), [], 0.0, PHASES_L),
            ("Q", f, 46, (32, 126), [], 0.0, 1),
            ("R", f, 40, (32, 126), [], 0.0, 1)]


def preset(name):
    if name == "inter-tight":
        v = str(FONTS.parent / "assets" / "fonts" / "InterTight[wght].ttf")   # SIL OFL 1.1, Google Fonts
        ju = jr106_faces(v)
        return ([] if ju else [("S", v + "@400", 12, (32, 126), EXTRAS, 0.0, PHASES),
                ("M", v + "@500", 15, (32, 126), EXTRAS, 0.0, PHASES)]) + [
                ("L", v + "@600", 28, (32, 32), [ord(c) for c in L_CHARS[1:]], 0.0, PHASES_L)] + ju
    if name == "standin":
        if os.path.exists(LOCAL_INTER):
            reg, med, semi = LOCAL_INTER + "#0", LOCAL_INTER + "#10", LOCAL_INTER + "#12"
        else:                                  # the repo's Inter 3.019 (only Regular + Light)
            reg = med = semi = str(FONTS / "Inter-Regular.ttf")
        t = -0.025                             # Inter Tight is Inter with tighter spacing
        return [("S", reg, 12, (32, 126), EXTRAS, t, PHASES), ("M", med, 15, (32, 126), EXTRAS, t, PHASES),
                ("L", semi, 28, (32, 32), [ord(c) for c in L_CHARS[1:]], t, PHASES_L)]
    raise SystemExit(f"unknown preset {name}")


def parse_face(s):
    name, _, rest = s.partition("=")
    font, px, rng = rest.rsplit(":", 2)
    extras = []
    if "+" in rng:
        rng, ex = rng.split("+", 1)
        extras = [int(x, 0) for x in ex.split(",") if x]
    a, b = rng.split("-")
    return (name, font, int(px), (int(a), int(b)), extras, None, PHASES)


HC_MAXLEN = 15


def huff_symbols(v):
    """a glyph's alpha values -> symbols (count - 1) << 4 | value: runs of 1..16 zeros or 15s, single others"""
    out, i = [], 0
    while i < len(v):
        j = i + 1
        if v[i] in (0, 15):
            while j < len(v) and v[j] == v[i] and j - i < 16:
                j += 1
        out.append((j - i - 1) << 4 | v[i])
        i = j
    return out


def huff_lengths(count):
    """symbol -> code length (Huffman), at most HC_MAXLEN"""
    heap = [(c, k, (s,)) for k, (s, c) in enumerate(sorted(count.items()))]
    heapq.heapify(heap)
    length = {s: 0 for s in count}
    if len(heap) == 1:
        return {s: 1 for s in count}
    k = len(heap)
    while len(heap) > 1:
        a, b = heapq.heappop(heap), heapq.heappop(heap)
        for s in a[2] + b[2]:
            length[s] += 1
        k += 1
        heapq.heappush(heap, (a[0] + b[0], k, a[2] + b[2]))
    assert max(length.values()) <= HC_MAXLEN, "code too long: limit the lengths"
    return length


def huff_pack(glyph_values):
    """[alpha values per glyph] -> (hc table bytes, [bytes per glyph]): canonical Huffman, MSB first"""
    syms = [huff_symbols(v) for v in glyph_values]
    count = {}
    for g in syms:
        for s in g:
            count[s] = count.get(s, 0) + 1
    length = huff_lengths(count)
    order = sorted(count, key=lambda s: (length[s], s))
    code, c, prev = {}, 0, length[order[0]]
    for s in order:                                    # canonical: by length, then symbol
        c <<= length[s] - prev
        prev = length[s]
        code[s] = c
        c += 1
    hc = [sum(1 for s in order if length[s] == n) for n in range(1, HC_MAXLEN + 1)] + order
    out = []
    for g in syms:
        acc, nb, b = 0, 0, bytearray()
        for s in g:
            acc, nb = (acc << length[s]) | code[s], nb + length[s]
            while nb >= 8:
                nb -= 8
                b.append((acc >> nb) & 255)
        if nb:
            b.append((acc << (8 - nb)) & 255)
        out.append(bytes(b))
    return hc, out


def huff_unpack(hc, data, n):
    """the decoder (gfx.c cv_alpha_hc), for the self-check: n values from the bit stream data"""
    out, pos = [], 0
    while len(out) < n:
        code = first = idx = 0
        for ln in range(HC_MAXLEN):
            code |= (data[pos >> 3] >> (7 - (pos & 7))) & 1
            pos += 1
            if code - first < hc[ln]:
                break
            idx += hc[ln]
            first = (first + hc[ln]) << 1
            code <<= 1
        s = hc[HC_MAXLEN + idx + code - first]
        out += [s & 15] * ((s >> 4) + 1)
    assert len(out) == n
    return out


# faces whose digits use proportional widths (footer "11" closes up; UX 0.2)
PROPORTIONAL = {"K"}


def emit(face, tracking, gamma, kern_min):
    name, font, px, (first, last), extras, ftrack, phases = face
    chars = [chr(c) for c in range(first, last + 1)] + [chr(c) for c in extras]
    r = ar.raster_font(font, px, chars, tracking if ftrack is None else ftrack, gamma, name not in PROPORTIONAL, kern_min, phases)
    data, table, lines = bytearray(), [], []
    for ch in chars:
        adv16, ph = r["glyphs"][ch]
        off = len(data)
        for bx, by, bw, bh, b in ph:
            table.append((len(data), adv16, bx, by, bw, bh))
            data += b
        table += [(off,) + table[-1][1:]] * (phases - len(ph))   # one phase (aa_raster.FIXED): the same bitmap
    if ftrack is not None and name in SHIFT and "Tall" in font:
        d, h = SHIFT[name]
        table = [(o, adv, bx, max(by - d, 0), bw, bh) for o, adv, bx, by, bw, bh in table]
        r["h"], r["asc"] = h, r["asc"] - d
    raw, hc = bytes(data), []
    if name in HUFF[0]:
        # Huffman-code every distinct bitmap (phases may share one), byte-aligned per glyph
        offs = sorted({e[0] for e in table if e[4]})
        vals = []
        for off in offs:
            e = next(t for t in table if t[0] == off and t[4])
            v = []
            for byte in raw[off:off + (e[4] * e[5] + 1) // 2]:
                v += [byte >> 4, byte & 15]
            vals.append(v[:e[4] * e[5]])
        hc, packed = huff_pack(vals)
        data, newoff = bytearray(), {}
        for off, v, b in zip(offs, vals, packed):
            assert huff_unpack(hc, b, len(v)) == v
            newoff[off] = len(data)
            data += b
        table = [(newoff.get(off, 0),) + t[1:] for t in table for off in (t[0],)]
        data += bytes(2)                               # gfx.c cv_alpha_hc reads up to 2 bytes ahead
    assert len(data) < 65536, "glyph data over 64 KiB: split the face"
    kern = sorted(r["kern"].items())
    keys = [(ord(a) << 8) | ord(b) for (a, b), _ in kern if ord(a) < 256 and ord(b) < 256]
    deltas = [d for (a, b), d in kern if ord(a) < 256 and ord(b) < 256]
    order = sorted(range(len(keys)), key=lambda i: keys[i])
    keys, deltas = [keys[i] for i in order], [deltas[i] for i in order]
    psh = phases.bit_length() - 1
    lines.append(f"/* {name}: {os.path.basename(font.split('#')[0])} {px}px, h {r['h']}, baseline {r['asc']}, "
                 f"{len(chars)} glyphs x {phases} phases, {len(data)} B data"
                 + (f" (Huffman; {len(raw)} B as nibbles) */" if hc else " */"))
    lines.append(ar.c_array(f"AF_{name}_DATA", "uint8_t", list(data), 24, "0x{:02x}"))
    if hc:
        lines.append(ar.c_array(f"AF_{name}_HC", "uint8_t", hc, 24))
    lines.append(f"static const aag_t AF_{name}_G[{len(table)}] = {{")
    for off, adv, bx, by, bw, bh in table:
        lines.append(f"    {{{off}, {adv}, {bx}, {by}, {bw}, {bh}}},")
    lines.append("};")
    if keys:
        lines.append(ar.c_array(f"AF_{name}_KERN", "uint16_t", keys, 12))
        lines.append(ar.c_array(f"AF_{name}_KD", "int8_t", deltas, 24))
    ex = ", ".join(str(CODE.get(c, c)) for c in extras) or "0"
    lines.append(f"static const uint8_t AF_{name}_EX[{max(1, len(extras))}] = {{{ex}}};")
    lines.append(f"static const aafont_t AF_{name} = {{{r['h']}, {r['asc']}, {first}, {last}, {len(extras)}, {len(keys)}, "
                 f"AF_{name}_G, AF_{name}_DATA, {'AF_%s_KERN' % name if keys else '0'}, "
                 f"{'AF_%s_KD' % name if keys else '0'}, AF_{name}_EX, {psh}, {'AF_%s_HC' % name if hc else '0'}}};")
    if "H" in chars:                                  # the capitals' band (gfx.c CAP_IN: centring text by it)
        cap = table[chars.index("H") * phases]
        lines.append(f"#define AF_{name}_CAP_Y {cap[3]}   /* the ink of H: rows {cap[3]} .. {cap[3] + cap[5] - 1} of the line */")
        lines.append(f"#define AF_{name}_CAP_H {cap[5]}")
    cost = {"data": len(data) + len(hc), "glyph_table": 8 * len(table), "kern": 3 * len(keys), "extras": len(extras),
            "glyphs": len(chars), "phases": phases, "pairs": len(keys), "h": r["h"], "asc": r["asc"], "px": px,
            "font": os.path.basename(font.split("#")[0]), "adv_digit": r["glyphs"]["0"][0] / 16}
    cost["total"] = cost["data"] + cost["glyph_table"] + cost["kern"] + cost["extras"]
    return "\n".join(lines) + "\n", cost


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("out")
    ap.add_argument("--preset", choices=["standin", "inter-tight"])
    ap.add_argument("--face", action="append", default=[])
    ap.add_argument("--tracking", type=float, default=0.0, help="extra advance per glyph in em")
    ap.add_argument("--gamma", type=float, default=1.0, help="coverage curve; <1 thickens light-on-dark text")
    ap.add_argument("--kern-min", type=int, default=1, help="smallest kerning pair kept, in 1/16 px (0 pairs = no kerning)")
    ap.add_argument("--huff", default=",".join(HUFF[0]), help="faces stored Huffman-coded (comma list, '' = none)")
    a = ap.parse_args()
    HUFF[0] = tuple(x for x in a.huff.split(",") if x)
    faces = ([parse_face(s) for s in a.face] if a.face else []) or (preset(a.preset) if a.preset else None)
    if not faces:
        ap.error("--preset or --face is required")
    out = ["/* generated by tools/gen_aa_font.py: 4-bit alpha glyphs (Inter Tight, SIL OFL 1.1, "
           "Copyright 2022 The Inter Project Authors; see assets/fonts/OFL.txt) */",
           "#pragma once", "#include <stdint.h>", ""]
    total = 0
    for f in faces:
        text, c = emit(f, a.tracking, a.gamma, a.kern_min)
        out.append(text)
        total += c["total"]
        print(f"face {f[0]}: {c['font']} {c['px']}px h{c['h']} base{c['asc']}  {c['glyphs']} glyphs x {c['phases']}  "
              f"data {c['data']} B + table {c['glyph_table']} B + kern {c['kern']} B ({c['pairs']} pairs) "
              f"= {c['total']} B   digit adv {c['adv_digit']:.2f}px")
    Path(a.out).write_text("\n".join(out))
    print(f"fonts total {total} B  -> {a.out}")


if __name__ == "__main__":
    main()
