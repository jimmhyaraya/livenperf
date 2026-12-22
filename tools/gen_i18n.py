#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""lang/*.tsv -> targets/i18n/lnp_i18n_data.h: the texts and the letters of the box's languages.

  python3 tools/gen_i18n.py [--fonts DIR] [--out FILE]

lang/catalog.tsv   key (the English text as drawn), px (the room it has on the Orange Pi box: "font:px,..."), context
lang/<code>.tsv    key, translation. A key's wildcards: %d a number, %s a name (never translated), %t another text of the
                   table; the translation may name them %1 %2 .. to change their order. "long | short | shorter": the
                   first that fits every room of the catalogue is taken. {SAVE}: a control's name (tools/lang_pack.py, the FM-1 and SMK).
DIR holds the fonts (all SIL OFL 1.1, github.com/google/fonts): RobotoCondensed, NotoSansSC, NotoSansJP, NotoSansKR
(tools/gen_i18n_fonts.sh fetches them). Only the letters the texts use are drawn into the header, so the header is
committed and a build needs neither the fonts nor Python packages."""
import argparse, os, re, sys
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
LANGS = [  # code, its own name, English name, face
    ("en", "English", 0), ("de", "Deutsch", 0), ("es", "Español", 0), ("fr", "Français", 0), ("it", "Italiano", 0),
    ("ja", "日本語", 2), ("ko", "한국어", 3), ("pt", "Português", 0), ("ru", "Русский", 0), ("zh", "简体中文", 1)]
FILES = {0: "RobotoCondensed", 1: "NotoSansSC", 2: "NotoSansJP", 3: "NotoSansKR"}
# the SDK's faces: VG_SMALL Medium 14, VG_BOLD SemiBold 14, VG_MED SemiBold 15, VG_BIG SemiBold 22 (vibe_gfx.h)
SIZES = [(14, 500, 13), (14, 600, 13), (15, 600, 14), (22, 600, 21)]   # px, weight, ascent (vf_fonts[])
SDK_EXTRA = set("°·ÄÖ×ÜßäöüÀ–…←→↩■▶◀●✓") - {"À"}
LATIN = "ÁÀÂÃÄÅÆÇÉÈÊËÍÌÎÏÑÓÒÔÕÖØŒÚÙÛÜŸáàâãäåæçéèêëíìîïñóòôõöøœúùûüÿ¿¡«»’“”„ºª№"
CYR = "".join(chr(c) for c in range(0x410, 0x450)) + "Ёё"


def rows(path):
    if not os.path.exists(path):
        return []
    out = []
    for n, l in enumerate(open(path, encoding="utf-8")):
        l = l.rstrip("\n")
        if not l.strip() or l.startswith("#"):
            continue
        out.append(l.split("\t"))
    return out


class Fonts:
    def __init__(self, d):
        self.d, self.c = d, {}

    def get(self, face, f):
        k = (face, f)
        if k not in self.c:
            p = [x for x in os.listdir(self.d) if FILES[face] in x and x.endswith(".ttf")]
            if not p:
                sys.exit(f"gen_i18n: no {FILES[face]} in {self.d}")
            t = ImageFont.truetype(os.path.join(self.d, p[0]), SIZES[f][0])
            t.set_variation_by_axes([SIZES[f][1]])
            self.c[k] = t
        return self.c[k]

    def adv(self, face, f, ch):
        return max(1, round(self.get(0 if ord(ch) < 0x2000 else face, f).getlength(ch)))

    def width(self, face, f, s):
        return sum(self.adv(face, f, c) for c in s)

    def glyph(self, face, f, ch):
        t, asc = self.get(face, f), SIZES[f][2]
        im = Image.new("L", (64, 64))
        ImageDraw.Draw(im).text((16, 16 + asc), ch, font=t, fill=255, anchor="ls")
        b = im.getbbox() or (16, 16, 16, 16)
        px = im.crop(b).tobytes() if b[2] > b[0] else b""
        nib = [min(15, (v * 15 + 127) // 255) for v in px]
        nib += [0] * (len(nib) & 1)
        return (self.adv(face, f, ch), b[0] - 16, b[1] - 16, b[2] - b[0], b[3] - b[1],
                bytes(nib[i] | nib[i + 1] << 4 for i in range(0, len(nib), 2)))


WILD = re.compile(r"%([dst])")


def pat(key):
    return WILD.sub(lambda m: {"d": "\x01", "s": "\x02", "t": "\x03"}[m.group(1)], key)


def trans(key, t):
    """the translation with its captures as bytes 0x10 + n"""
    n = len(WILD.findall(key))
    if re.search(r"%[1-8]", t):
        r = re.sub(r"%([1-8])", lambda m: chr(0x0F + int(m.group(1))), t)
        used = {int(x) for x in re.findall(r"%([1-8])", t)}
        assert used == set(range(1, n + 1)) and not WILD.search(t), f"{key!r}: {t!r}: wildcards"
        return r
    i = iter(range(n))
    assert WILD.findall(key) == WILD.findall(t), f"{key!r}: {t!r}: wildcards"
    return WILD.sub(lambda m: chr(0x10 + next(i)), t)


def cstr(s):
    if s is None:
        return "0"
    o, hx = [], False
    for b in s.encode("utf-8"):
        c = chr(b)
        if 32 <= b < 127 and c not in '"\\?':
            o.append(('""' if hx and c in "0123456789abcdefABCDEF" else "") + c)
            hx = False
        elif c in '"\\?':
            o.append("\\" + c); hx = False
        else:
            o.append("\\%03o" % b); hx = False
    return '"' + "".join(o) + '"'


SAMPLE = {"%d": "16", "%s": "ABCDEFGH", "%t": "ABCDEF"}


def main():
    a = argparse.ArgumentParser()
    a.add_argument("--fonts", default=os.environ.get("LNP_FONTS", os.path.expanduser("~/fonts")))
    a.add_argument("--out", default=os.path.join(ROOT, "targets/i18n/lnp_i18n_data.h"))
    a.add_argument("--check", metavar="CODE", help="only say what is wrong in lang/CODE.tsv")
    a = a.parse_args()
    F = Fonts(a.fonts)
    cat, seen = [], set()
    for r in rows(os.path.join(ROOT, "lang/catalog.tsv")):
        assert r[0] not in seen, f"catalog: {r[0]!r} twice"
        seen.add(r[0])
        px = {int(x.split(":")[0]): int(x.split(":")[1]) for x in (r[1] if len(r) > 1 else "").split(",") if x}
        cat.append((r[0], px))
    tr, bad = {}, 0
    for code, own, face in LANGS[1:]:
        if a.check and code != a.check:
            continue
        d = tr[code] = {}
        for r in rows(os.path.join(ROOT, f"lang/{code}.tsv")):
            if len(r) < 2 or not r[1].strip():
                continue
            if r[0] not in seen:
                print(f"{code}: not in the catalogue: {r[0]!r}"); bad += 1; continue
            if r[0] in d:
                print(f"{code}: twice: {r[0]!r}"); bad += 1
            t = re.sub(r"\{([^{}]*)\}", r"\1", r[1])     # ({SAVE}: a control's name, for the FM-1's and SMK's packs)
            d[r[0]] = t.split(" | ")
        for key, px in cat:
            if key not in d:
                continue
            pick = None
            for v in d[key]:
                wc = WILD.findall(key)           # (%1..: a number, a name or a text, as in the English)
                m = re.sub(r"%([1-8])", lambda n: SAMPLE["%" + wc[int(n.group(1)) - 1]], v)
                for k, x in SAMPLE.items():
                    m = m.replace(k, x)
                e = key.split("@")[0]
                for k, x in SAMPLE.items():
                    e = e.replace(k, x)
                if all(F.width(face, f & 3, m) * (2 if f & 256 else 1) <= max(w, 0) for f, w in px.items() if w):
                    pick = v
                    break
            if pick is None:
                pick = d[key][-1]
                bad += 1
                over = {f: F.width(face, f & 3, m) * (2 if f & 256 else 1) - w for f, w in px.items() if w}
                print(f"{code}: too wide: {key!r} -> {pick!r} {over}")
            for v in d[key]:                     # (every variant keeps the wildcards)
                t = trans(key, v)
                if v == pick:
                    keep = t
            d[key] = keep
        miss = [k for k, _ in cat if k not in d]
        print(f"{code}: {len(cat) - len(miss)} of {len(cat)}" + (f", missing {miss[:5]}" if miss else ""))
    if a.check:
        sys.exit(1 if bad or len(miss) else 0)
    ex = [k for k, _ in cat if not WILD.search(k)]
    pk = sorted((k for k, _ in cat if WILD.search(k)), key=lambda k: (-len(WILD.sub("", k)), len(WILD.findall(k)), k))
    hn = 256
    while hn < 3 * max(1, len(ex)):
        hn *= 2

    def h(s):
        v = 2166136261
        for b in s.encode():
            v = ((v ^ b) * 16777619) & 0xFFFFFFFF
        return v
    ht = [0] * hn
    for i, k in enumerate(ex):
        j = h(k) & (hn - 1)
        while ht[j]:
            j = (j + 1) & (hn - 1)
        ht[j] = i + 1
    # the letters: face 0 = Latin + Cyrillic, all of them; 1-3 only what the language's texts use
    chars = {0: set(LATIN + CYR) - SDK_EXTRA, 1: set(), 2: set(), 3: set()}
    for code, own, face in LANGS:
        for s in list(tr.get(code, {}).values()):
            for c in s:
                if ord(c) >= 0x80 and c not in SDK_EXTRA:
                    chars[face if ord(c) >= 0x2000 or c not in chars[0] else 0].add(c)
        for c in own:                               # (a language's own name shows in every language: in every face)
            if ord(c) >= 0x2000:
                for f in range(4):
                    chars[f].add(c)
    own_face = {c: face for _, own, face in LANGS for c in own if ord(c) >= 0x2000}
    bits, faces = bytearray(), []
    out = ["/* generated by tools/gen_i18n.py from lang/*.tsv: do not edit.",
           " * SPDX-License-Identifier: GPL-3.0-only AND OFL-1.1 (the letters: Roboto Condensed, Copyright 2011 The Roboto Project",
           " * Authors; Noto Sans SC / JP / KR, Copyright 2014-2021 Adobe: SIL Open Font License 1.1, targets/i18n/OFL-1.1.txt) */",
           "typedef struct { const vf_glyph *g; uint32_t n; } lg_face;",
           "typedef struct { const char *code, *own; uint8_t face; } lg_lang_t;",
           "#if LNP_LANG > 1                        /* (1: the Latin and Cyrillic alphabets only) */", f"#define LG_NLANG {len(LANGS)}u",
           "#else", f"#define LG_NLANG {sum(not f for *_, f in LANGS)}u", "#endif", f"#define LG_HN {hn}u", f"#define LG_NP {len(pk)}u",
           "static const lg_lang_t LG_LANG[LG_NLANG] = {"]
    def cjk(face, l):                               # (a line only LNP_LANG 2 has)
        return f"#if LNP_LANG > 1\n{l}\n#endif" if face else l
    out += [cjk(f, f"    {{{cstr(c)}, {cstr(o)}, {f}}},") for c, o, f in LANGS] + ["};"]
    for face in range(4):
        for f in range(4):
            g = []
            for c in sorted(chars[face]):
                src = own_face.get(c, face) if face == 0 or c in own_face and c not in "".join(
                    s for code, _, ff in LANGS if ff == face for s in tr.get(code, {}).values()) else face
                adv, x, y, w, hh, b = F.glyph(src, f, c)
                g.append(f"{{{ord(c)},{adv},{x},{y},{w},{hh},{len(bits)}}}")
                bits += b
            out.append(f"static const vf_glyph LG_G{face}{f}[] = {{" + ",".join(g or ["{0}"]) + "};")
            faces.append((face, f, len(g)))
            nlat = nlat if face else len(bits)
    k = next(i for i, l in enumerate(out) if l.startswith("static const vf_glyph LG_G10"))
    out[k:k] = ["#if LNP_LANG > 1"]
    out += ["#endif", "static const lg_face LG_FACE[][4] = {"]
    for face in range(4):
        out.append(cjk(face, "    {" + ", ".join(f"{{LG_G{a_}{b_}, {n}}}" for a_, b_, n in faces if a_ == face) + "},"))
    out.append("};")
    out.append("static const uint8_t LG_BITS[] = {")
    for part, on in ((bits[:nlat], 0), (bits[nlat:], 1)):
        out += ["#if LNP_LANG > 1"] * on + [",".join(map(str, part[i:i + 60])) + "," for i in range(0, len(part), 60)] + ["#endif"] * on
    out.append("0};")
    out.append("static const uint16_t LG_HT[LG_HN] = {" + ",".join(map(str, ht)) + "};")
    out.append("static const char *const LG_K[] = {" + ",\n".join(cstr(k) for k in ex or [""]) + "};")
    out.append("static const char *const LG_PK[] = {" + ",\n".join(cstr(pat(k)) for k in pk or [""]) + "};")
    for name, ks in (("LG_T", ex), ("LG_PT", pk)):
        out.append(f"static const char *const {name}[LG_NLANG - 1u][{max(1, len(ks))}] = {{")
        for code, _, face in LANGS[1:]:
            out.append(cjk(face, "    {" + ",\n".join(cstr(tr[code].get(k)) for k in ks or [""]) + "},"))
        out.append("};")
    s = "\n".join(out) + "\n"
    open(a.out, "w").write(s)
    print(f"{a.out}: {len(ex)} texts, {len(pk)} patterns, letters {[n for *_, n in faces]}, {len(bits) // 1024} KB of letters, {len(s) // 1024} KB")
    return 1 if bad else 0


sys.exit(main())
