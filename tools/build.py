#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
"""Build Felucca: the app, the update loader and an installable .fwsc package.

  tools/build.py [--release X.Y[-suffix]] [--board fm1|smk37] [--model pro|elite|mke]

Outputs in build/: felucca.bin (app), loader/ota.bin (update loader),
felucca.fwsc (package). See BUILDING.md for the toolchain and the SDK.

BOARD=smk37 (or --board smk37) builds for the M-Vave SMK-37 Pro: -DBOARD_SMK37=1 for the app and the
loader, identity SMK-37 Pro_900 (release SMK-37 Pro_567XYZ), the SMK flash layout (fm1pkg_make.py), and
the package build/livenperf-smk37.fwsc (livenperf-smk37-X.Y.fwsc for a release). The default stays the FM-1.
(LIVEnPERF: from Snoop37, genkigenki/sloop-fm1 snoop37 259c7bb.)
MODEL=elite / mke (or --model) with smk37: the same build under the SMK-37 Elite's or the MKE-P37's model
name (identity SMK-37 Elite_900 / MKE-P37_900, the loader's and the update record's name too; -DSMK_MODEL),
so M-Vave's updater still takes that unit's factory package; build/livenperf-smk37-elite.fwsc, -mke.fwsc.

The JieLi toolchain is Linux x86-64 only. JIELI_TOOLCHAIN points at it; on
macOS (or with JIELI_DOCKER=1) each tool runs in a linux/amd64 container.
"""
import argparse
import hashlib
import os
import platform
import re
import shutil
import struct
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

SRC = Path(__file__).resolve().parents[1]
FW = SRC / "firmware"
OUT = SRC / "build"
GEN = OUT / "gen"
LDR = OUT / "loader"
sys.path.insert(0, str(SRC / "tools"))
import fm1pkg_make  # noqa: E402
import lz4blk  # noqa: E402

APP_XIP = 0x02000120                # app.bin offset 0 in the XIP map; the SPL jumps here
APP_SLOT = fm1pkg_make.APP_SLOT
LOADER_LOAD = 0x01C0A800
LOADER_NAME = b"usb_hid_ota.bin"    # the file name the SPL looks for
DOCKER_IMAGE = os.environ.get("JIELI_DOCKER_IMAGE", "debian:bookworm-slim")
CFLAGS = ["-Os", "-ffunction-sections", "-fno-builtin", "-Wall", "-Wno-unused-function"]
LINE = re.compile(r"^\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s*\t(.*)$")

# SDK files of AC79NN_SDK_V1.2.1_2023-12-13 (the tested version)
SDK_SHA256 = {
    "uboot.boot": "4e3b4c220dc96641cb5a723f41e68ce41d5261ae9434bb33fbd7f2c59976ded4",
    "cfg_tool.bin": "276579954f076886a6a7694f65dc71c034a63a2c204b76749065c0ac7b010d1b",
    "cfg/eq_cfg_hw.bin": "41167491bffed4651750719c973d2758adeb9021a5670d02d6a53c85ed80ea7d",
}

PRODUCT = "FM-1_900"                # package identity; release builds are FM-1_567XYZ (1.1: LIVEnPERF's own)
BOARD = "fm1"                       # fm1 (default) or smk37: BOARD env or --board
# identity of a release build: prefix + X + Y + Z. LIVEnPERF 1.1 (Jim 2026-12-11, The Firmware Hub): its own number,
# 567 (L N P on a phone's keys) then the version, X.Y.Z one digit each (Z 0 when not given): FM-1_567110. Up to 1.0.1
# it was Felucca's FM-1_9XY, which other firmwares use too. The update loader kept "ota-FM-1_900" (Felucca's) up to
# 2.3.1; from 2.3.2 an FM-1 release's is "ota-" + its identity, ota-FM-1_567232 (The Firmware Hub: Felucca's number is
# other firmwares' too; build_loader). The SMK-37's and a development build's stay _900
ID_OWN = "567"
BOARD_PREFIX = {"fm1": "FM-1_" + ID_OWN, "smk37": "SMK-37 Pro_" + ID_OWN}
BOARD_DEFS = {"fm1": [], "smk37": ["-DBOARD_SMK37=1"]}       # the FM-1 build gets no new flag (byte-identical)
# smk37: the keyboard's model name (MODEL env or --model); one hardware, three names. pro adds no flag
MODELS = {"pro": "SMK-37 Pro", "elite": "SMK-37 Elite", "mke": "MKE-P37"}
VERSION = None                      # FELUCCA_VERSION for release builds (default: firmware/src/ui.c)
LNP_VER = None                      # LIVEnPERF: LNP_VERSION for release builds, X.Y (default: firmware/src/splash.c)
LNP_REL = None                      # LIVEnPERF 2.1: INFO's last byte, major * 10 + minor (default: firmware/src/lnp_ver.h,
                                    # a development build's 100 + X * 10 + Y; LIVEnPERF 2.2)


def toolchain():
    tc = os.environ.get("JIELI_TOOLCHAIN")
    if not tc or not (Path(tc) / "pi32v2" / "bin" / "clang").exists():
        raise SystemExit("JIELI_TOOLCHAIN must point at the JieLi Linux toolchain "
                         "(the directory with pi32v2/ and common/; see tools/get_toolchain.sh)")
    return Path(tc).resolve()


def use_docker():
    native = platform.system() == "Linux" and platform.machine() in ("x86_64", "AMD64")
    return os.environ.get("JIELI_DOCKER", "0" if native else "1") == "1"


LAST_ERR = ""                       # what the last failed toolchain call said (build_app: XIP overflowed)


def tc(tool, *args):
    """run a toolchain binary (pi32v2/bin/..., common/bin/...) with cwd SRC; paths relative to SRC"""
    rel = [str(Path(a).resolve().relative_to(SRC)) if isinstance(a, Path) else a for a in args]
    if tool == "cc":                # the toolchain's cc wrapper needs python3; call clang directly
        tool, rel = "pi32v2/bin/clang", ["-target", "pi32v2", *rel]
    if use_docker():
        cmd = ["docker", "run", "--rm", "--platform", "linux/amd64", "-v", f"{SRC}:/work",
               "-v", f"{toolchain()}:/opt/jieli:ro", "-w", "/work", DOCKER_IMAGE, f"/opt/jieli/{tool}", *rel]
    else:
        cmd = [str(toolchain() / tool), *rel]
    r = subprocess.run(cmd, cwd=SRC, capture_output=True, text=True)
    if r.returncode:
        global LAST_ERR
        LAST_ERR = r.stdout + r.stderr
        sys.stderr.write(LAST_ERR)
        raise SystemExit(f"build: {tool} failed")
    if r.stderr.strip():
        sys.stderr.write(r.stderr)
    return r.stdout


def tc_all(*cmds):
    with ThreadPoolExecutor(len(cmds)) as ex:
        return list(ex.map(lambda c: tc(*c), cmds))


def generate():
    """generated headers (fonts, icons, tables, samples)"""
    GEN.mkdir(parents=True, exist_ok=True)
    tools = SRC / "tools"
    cmds = [[tools / "gen_font.py", GEN / "felucca_font.h"],
            [tools / "gen_icons.py", GEN / "felucca_icons.h"],
            [tools / "gen_tables.py", GEN / "felucca_tables.h"],
            [tools / "gen_samples.py", GEN / "felucca_samples.h"],
            [tools / "gen_drumkits.py", GEN / "felucca_drumkits.h"],
            [tools / "gen_fm6_patches.py", GEN / "felucca_fm6.h"],
            [tools / "gen_logo.py", GEN / "sloop_logo.h"]]
    procs = [subprocess.Popen([sys.executable, *map(str, c)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                              text=True) for c in cmds]
    failed = []
    for c, p in zip(cmds, procs):
        sys.stdout.write(p.communicate()[0])
        if p.returncode:
            failed.append(c[0].name)
    if failed:
        raise SystemExit(f"build: {', '.join(failed)} failed")


# ---- update loader

def crc16(d, c=0):
    for b in d:
        c ^= b << 8
        for _ in range(8):
            c = ((c << 1) ^ 0x1021) if c & 0x8000 else c << 1
        c &= 0xFFFF
    return c


def ldr_head(dcrc, a, b, attr, name):
    body = struct.pack("<HIIBBH16s", dcrc, a, b, attr, 0, 0, name)
    return struct.pack("<H", crc16(body)) + body


def ldr_wrap(image):
    """ota.bin = outer JLFS head (32 B) + inner head (32 B, load address) +
    blocks [clen u32][dlen u32][LZ4 block], dlen 4096 except the last"""
    blocks = bytearray()
    for i in range(0, len(image), 4096):
        raw = image[i:i + 4096]
        c = lz4blk.compress(raw)
        if len(c) > 4096 or lz4blk.decompress(c) != raw:
            raise SystemExit(f"loader: block {i // 4096} does not compress below 4096 B")
        blocks += struct.pack("<II", len(c), len(raw)) + c
    inner = ldr_head(crc16(image), len(image), LOADER_LOAD, 0, LOADER_NAME)
    body = inner + bytes(blocks)
    return ldr_head(crc16(body), 0x20, len(body), 0x41, LOADER_NAME) + body


def build_loader():
    LDR.mkdir(parents=True, exist_ok=True)
    src = FW / "loader"
    flags = [*CFLAGS, *BOARD_DEFS[BOARD], "-Ifirmware/hal", "-Ifirmware/src"]
    if BOARD == "fm1" and PRODUCT.startswith(BOARD_PREFIX["fm1"]):   # (2.3.2) a release: the loader's own number
        flags.append(f'-DFELUCCA_LDR_ID="ota-{PRODUCT}"')
    tc_all(("cc", "-c", src / "crt0_ldr.S", "-o", LDR / "crt0_ldr.o"),
           ("cc", *flags, "-c", src / "loader.c", "-o", LDR / "loader.o"))
    elf = LDR / "loader.elf"
    tc("pi32v2/bin/ld", "--gc-sections", "-e", "_start", "-T", src / "loader.ld",
       LDR / "crt0_ldr.o", LDR / "loader.o", "-o", elf)
    _, dis, hdr, syms = tc_all(("common/bin/objcopy", "-O", "binary", "-j", ".text", elf, LDR / "loader.bin"),
                               ("common/bin/objdump", "-d", elf),
                               ("common/bin/objdump", "-h", elf),
                               ("common/bin/objdump", "-t", elf))
    (LDR / "loader.dis").write_text(dis)
    for ln in hdr.splitlines():     # the loader rewrites the flash: nothing may run from XIP
        p = ln.split()
        if len(p) > 4 and p[1].startswith(".") and int(p[3], 16) >= 0x02000000 and int(p[2], 16):
            raise SystemExit(f"loader: section {p[1]} at {p[3]} is outside RAM")
    image = (LDR / "loader.bin").read_bytes()
    if not image or len(image) > 0x14000:
        raise SystemExit("loader: image empty or too big")
    ota = ldr_wrap(image)
    (LDR / "ota.bin").write_bytes(ota)
    bss = [int(ln.split()[0], 16) for ln in syms.splitlines() if ln.rstrip().endswith("_bss_end")]
    print(f"loader: image {len(image)} B at {LOADER_LOAD:#x}" + (f", bss end {bss[0]:#x}" if bss else ""))
    print(f"loader: ota.bin {len(ota)} B")
    return ota


# ---- app

PIN_FRONT = "KEEP(*(.lnp_pada)) *(.text.dco_render) KEEP(*(.lnp_padb)) *(.text.dco_post) "


PIN_LAST = (0, 0, None)             # (the last build_app's: pin_eng adds its own to them, pin_tab its own to both)
PIN_LAST_ENG = 0


def build_app(pad=0, fill=0, front=None, eng=0, tab=0):
    global PIN_LAST, PIN_LAST_ENG
    PIN_LAST, PIN_LAST_ENG = (pad, fill, front), eng
    flags = [*CFLAGS, *BOARD_DEFS[BOARD], "-Ifirmware/hal", "-Ifirmware/src", "-Ibuild/gen"]
    if pad:                         # LIVEnPERF 2.7: main.c lnp_pad0 (pin_app)
        flags.append(f"-DLNP_PAD0={pad}")
    if fill:                        # fx.c LNP_FILL1
        flags.append(f"-DLNP_PAD1={fill}")
    if eng:                         # eng_slice.c lnp_pade
        flags.append(f"-DLNP_PADE={eng}")
    if tab:                         # main.c lnp_padr
        flags.append(f"-DLNP_PADR={tab}")
    if front is not None:           # main.c lnp_pada, lnp_padb: the J-106's renders first, each at its place
        flags += [f"-DLNP_PADA={front[0]}", f"-DLNP_PADB={front[1]}"]
    for flag in ("FELUCCA_FLASH", "FELUCCA_OTA", "FELUCCA_OTA_DRYRUN", "FELUCCA_CDC", "FELUCCA_UART",
                 "FELUCCA_ICONS", "FELUCCA_SLICE", "FELUCCA_CPU1", "FELUCCA_LOGO_TEXT", "LNP_TEST", "LNP_NO_BEAT",
                 "LNP_CUERPO"):   # (2.1 prototype: the -test packages of a hand-run build, release.yml)
        v = os.environ.get(flag)    # unset: the default in firmware/src/felucca.c
        if v in ("0", "1"):
            flags.append(f"-D{flag}={v}")
    flags.append(f'-DFELUCCA_ID="{PRODUCT}"')
    flags.append("-DJE_TAB_RAM=1")      # LIVEnPERF 2.6: two tables of the engines rebuilt in RAM at boot (tab_ram.c)
    flags.append("-DUI_MS_TICKS=1")     # LIVEnPERF 1.4.2: the UI's timers in ms (lnp_ui.h), not frames
    if VERSION:
        flags.append(f'-DFELUCCA_VERSION="{VERSION}"')
    if LNP_VER:                     # LIVEnPERF: the screen's version (splash.c, GLO > INFO) the package's (Jim 2026-12-08)
        flags.append(f'-DLNP_VERSION="{LNP_VER}"')
    if LNP_REL is not None:         # (2.1, risks R6) INFO's version byte from --release, never one left behind
        flags.append(f"-DLNP_REL={LNP_REL}u")
    tc_all(("cc", "-c", FW / "crt0.S", "-o", OUT / "crt0.o"),
           ("cc", "-c", FW / "hal" / "fm1_vec.S", "-o", OUT / "fm1_vec.o"),
           ("cc", "-c", FW / "hal" / "fm1_isr.S", "-o", OUT / "fm1_isr.o"),
           ("cc", "-c", FW / "hal" / "fm1_cpu1.S", "-o", OUT / "fm1_cpu1.o"),
           ("cc", *flags, "-c", FW / "src" / "felucca.c", "-o", OUT / "felucca.o"))
    elf = OUT / "felucca.elf"
    ld = FW / "app.ld"
    if APP_SLOT != 0x85FBC or front is not None:   # another board's app slot (SMK-37 Pro): the same script, its XIP length
        txt = ld.read_text()
        if txt.count("LENGTH = 0x85FBC") != 1:
            raise SystemExit("app.ld: the XIP LENGTH line was not found")
        if front is not None:
            if txt.count("KEEP(*(.lnp_pad0))") != 1:
                raise SystemExit("app.ld: .lnp_pad0 was not found")
            txt = txt.replace("KEEP(*(.lnp_pad0))", PIN_FRONT + "KEEP(*(.lnp_pad0))")
        ld = OUT / "app.ld"
        ld.write_text(txt.replace("LENGTH = 0x85FBC", f"LENGTH = {APP_SLOT:#X}".replace("0X", "0x")))
    tc("pi32v2/bin/ld", "-T", ld, OUT / "crt0.o", OUT / "fm1_vec.o", OUT / "fm1_isr.o",
       OUT / "fm1_cpu1.o", OUT / "felucca.o", "-o", elf)
    for sect in ("text.bin", "data.bin", "ramtext.bin", "c1text.bin"):
        (OUT / sect).unlink(missing_ok=True)
    *_, syms, dis, rt = tc_all(("common/bin/objcopy", "-O", "binary", "-j", ".text", elf, OUT / "text.bin"),
                               ("common/bin/objcopy", "-O", "binary", "-j", ".data", elf, OUT / "data.bin"),
                               ("common/bin/objcopy", "-O", "binary", "-j", ".ram_text", elf, OUT / "ramtext.bin"),
                               ("common/bin/objcopy", "-O", "binary", "-j", ".c1_text", elf, OUT / "c1text.bin"),
                               ("common/bin/objdump", "-t", elf),
                               ("common/bin/objdump", "-d", elf),
                               ("common/bin/objdump", "-d", "-j", ".ram_text", elf))
    (OUT / "felucca.dis").write_text(dis)

    def symv(name):
        return int(re.search(r"^([0-9a-f]+) .*\s" + name + r"$", syms, re.M).group(1), 16)
    img = bytearray((OUT / "text.bin").read_bytes())
    # .ram_text, .c1_text (the second core's loop) and .data follow .text at their load addresses, in
    # that order; main.c copies them by words at boot
    for sect, lname in (("ramtext.bin", "_rt_load"), ("c1text.bin", "_c1_load"), ("data.bin", "_data_load")):
        load = symv(lname)
        if load % 4:
            raise SystemExit(f"{lname} {load:#x} is not word aligned")
        blob = (OUT / sect).read_bytes() if (OUT / sect).exists() else b""
        if blob:
            if load - APP_XIP < len(img):
                raise SystemExit(f"{lname} overlaps the image")
            img += b"\xff" * (load - APP_XIP - len(img))
            img += blob
    img += b"\xff" * (-len(img) % 4)
    (OUT / "felucca.bin").write_bytes(img)
    return bytes(img), syms, dis, rt


# LIVEnPERF 2.7: LNP_PIN=1 puts mix_block where the measured build of tools/lnp_pin.txt has it, whole cache ways
# apart (lnp_place.py WAY), with bytes that run nothing after crt0 (main.c lnp_pad0, app.ld .lnp_pad0). The mixing,
# the drums and the audio interrupt lie together around it and move with it; what grew between them still shows in
# lnp_place.py. A build that does not fit with them is built without, and says so.
PIN_WAY = 4096
PIN_NEAR = 2                        # (an instruction's half: the same cache lines but for what straddles two)


def pin_sym(syms, name):
    """(address, size) of a function of the image, or None"""
    m = re.search(r"^([0-9a-f]+) .*\s([0-9a-f]+) " + re.escape(name) + r"$", syms, re.M)
    return (int(m.group(1), 16), int(m.group(2), 16)) if m else None


def pin_pad(syms, ref):
    """the bytes to add before the code so that mix_block lies a whole number of ways from ref"""
    return pin_plan(syms, [("mix_block", ref)], [0])[0]


def pin_plan(syms, refs, pads):
    """refs: (function, measured address) in the image's order, each with its own bytes before it (pads): the bytes
    each needs so that all lie whole ways from their addresses, counting what the ones before it move"""
    out, shift = [], 0
    for (name, ref), p in zip(refs, pads):
        at = pin_sym(syms, name)
        if not at:
            raise SystemExit(f"pin: {name} is not in the image")
        new = (p + ref - at[0] - shift) % PIN_WAY
        shift += new - p
        out.append(new)
    return out


def pin_fill(size, want, n, size0):
    """how many of fx.c's filling instructions bring mix_part_run (size, with n of them; size0 with none) to want
    bytes: one is taken for 2 bytes until a build says otherwise. 0: it is as long or longer, or it cannot"""
    unit = (size - size0) // n if n and size > size0 else 2
    need = want - size0
    return need // unit if need > 0 and unit > 0 and need % unit == 0 and need // unit <= 16 else 0


def pin_ref(key, path=None):
    for ln in (path or SRC / "tools" / "lnp_pin.txt").read_text().splitlines():
        f = ln.split("#")[0].split()
        if len(f) == 2 and f[0] == key:
            return int(f[1], 16)
    return None


def pin_app(built, j106=False):
    key = BOARD + ("-test" if os.environ.get("LNP_TEST") == "1" else "")
    names = (["dco_render", "dco_post"] if j106 else []) + ["mix_block"]
    refs = [(n, pin_ref(key if n == "mix_block" else f"{key}:{n}")) for n in names]
    want = pin_ref(f"{key}:mix_part_run_size")
    # (the coordinator 2026-12-25) a version's package is never built without the pin by oversight: it stops. A
    # measuring build (LNP_ID_Z), a -test package and a build that is not a release only say it
    strict = LNP_REL is not None and not os.environ.get("LNP_ID_Z") and os.environ.get("LNP_TEST") != "1"
    if any(r is None for _, r in refs):
        if strict:
            raise SystemExit(f"pin: no measured place for {key} (tools/lnp_pin.txt): a release is not built without "
                             "it (LNP_PIN=0 to build one so)")
        print(f"pin: no measured place for {key} (tools/lnp_pin.txt): built as it is")
        return built
    plain = built
    pads, fill, size0 = [0] * len(refs), 0, (pin_sym(built[1], "mix_part_run") or (0, 0))[1]
    frozen, tried = False, {0}      # (fillings already built: one that did not bring it there is not asked again,
                                    #  DevOps 2026-12-25: the FM-1's -test went from one to the other seven times)

    seen = []                       # (how far mix_block lies from its place, its bytes, its fillings) of each build

    def make():
        b = build_app(pads[-1], fill, (pads[0], pads[1]) if j106 else None)
        off = (pin_sym(b[1], "mix_block")[0] - refs[-1][1] + PIN_WAY // 2) % PIN_WAY - PIN_WAY // 2
        seen.append((off, pads[-1], fill))
        return b
    try:
        if j106:                    # the script that puts the J-106's renders first, before anything is counted
            built = make()
        for _ in range(7):
            size = (pin_sym(built[1], "mix_part_run") or (0, 0))[1]
            nf = pin_fill(size, want, fill, size0) if want and size != want else fill
            if frozen:
                nf = fill
            elif nf != fill and nf in tried:   # (no filling brings it there: none, if with them it came out longer)
                frozen, nf = True, 0 if fill and size > want else fill
            tried.add(nf)
            new = pin_plan(built[1], refs, pads)
            if nf != fill and not frozen:   # (it grows before mix_block: its bytes off the last filling at once)
                new[-1] = (new[-1] - (want - size)) % PIN_WAY
            if new == pads and nf == fill:
                for (n, r), p in zip(refs, pads):
                    print(f"pin: {n} a whole number of ways from {r:#x}, {p} bytes before it")
                print(f"pin: mix_part_run {size} bytes" + (f", the measured build's {want}" if want else "") +
                      f", {fill} filling instructions")
                return built
            pads, fill = new, nf
            built = make()
        # (DevOps 2026-12-25, the 2.6.3's FM-1 and Elite) the linker makes calls and jumps longer or shorter with the
        # place: 2 bytes more moved it 4, and it went from one side of its place to the other. The bytes around the
        # nearest build are tried, and with none there, that nearest one is taken up to PIN_NEAR bytes away
        if not j106:
            off, p0, fill = min(seen, key=lambda t: (abs(t[0]), t[2]))
            done = {(p, f) for _, p, f in seen}
            for d in (2, -2, 4, -4, 6, -6):
                if off and p0 + d >= 0 and (p0 + d, fill) not in done:
                    pads = [p0 + d]
                    built = make()
                    if not seen[-1][0]:
                        off, p0 = 0, p0 + d
                        break
            else:
                off, p0, fill = min(seen, key=lambda t: (abs(t[0]), t[2]))
                if abs(off) <= PIN_NEAR:
                    pads = [p0]
                    built = make()
            if abs(off) <= PIN_NEAR:
                print(f"pin: mix_block {off:+d} bytes from {refs[-1][1]:#x} (whole ways apart), {p0} bytes before it, "
                      f"{fill} filling instructions, {len(seen)} builds")
                return built
    except SystemExit:
        if strict:
            raise SystemExit(f"pin: {pads} bytes and {fill} instructions do not build or do not fit: a release is not "
                             "built without them (LNP_PIN=0 to build one so)")
        print(f"pin: {pads} bytes and {fill} instructions do not build or do not fit: built without them")
        return build_app()          # (again: felucca.elf is what the symbols and the sizes are read from)
    if strict:
        raise SystemExit(f"pin: the code did not come to its place: {seen}")
    print("pin: the code did not come to its place: built without the bytes", seen)
    return build_app()


PIN_ENG = "supersaw_note_on"        # the first function of the engines that follow SLICE's: SUPERSAW .. J-8, J-OBX


def pin_eng(built):
    """(2.7, LNP_PIN=3, measure X.Y.5) after pin_app: those engines too a whole number of ways from the measured build,
    with instructions of eng_slice.c lnp_pade. The FM-1, 2026-12-26: J-8 and J-OBX, the same instructions as the 2.6.2's
    but 2036 bytes further, took a note more off with the drums. Not there, or mix_block moved: built without, and said"""
    key = BOARD + ("-test" if os.environ.get("LNP_TEST") == "1" else "")
    ref, mix, last = pin_ref(f"{key}:{PIN_ENG}"), pin_ref(key), PIN_LAST

    def off(b, name, r):
        return (pin_sym(b[1], name)[0] - r + PIN_WAY // 2) % PIN_WAY - PIN_WAY // 2
    if ref is None or mix is None:
        print(f"pin: no measured place for {key}:{PIN_ENG}: the engines as they fall")
        return built
    n, out = 0, built
    try:
        for _ in range(6):
            at = off(out, PIN_ENG, ref)
            if abs(at) <= PIN_NEAR:
                if abs(off(out, "mix_block", mix)) > PIN_NEAR:
                    break
                print(f"pin: {PIN_ENG} {at:+d} bytes from {ref:#x} (whole ways apart), {n} instructions before it; "
                      f"mix_block {off(out, 'mix_block', mix):+d}")
                return out
            if n:
                unit = max(2, (pin_sym(out[1], "lnp_pade") or (0, 0))[1] // n // 2 * 2)
                n = (n - at // unit) % (PIN_WAY // unit)
            else:
                n = 16                                          # (a few first: they say how long one is)
            out = build_app(*last, eng=n)
    except SystemExit:
        pass
    print(f"pin: {PIN_ENG} did not come to its place ({n} instructions): the engines as they fall")
    return build_app(*last)


PIN_TAB = "JU8_G"                   # J-8's gains: the constants are one section, they all move with it


def pin_tab(built):
    """(2.7, LNP_PIN=4, measure X.Y.7) after pin_eng: the constants too, J-8's a whole number of ways from the measured
    build. The 2.6.3, whose code is the 2.6.2's, takes off more notes on the FM-1 and on the Pro (2026-12-26): its
    constants lie some 700 bytes further, a suspicion only. Not there, or the code moved: built without, and said"""
    key = BOARD + ("-test" if os.environ.get("LNP_TEST") == "1" else "")
    ref, last, eng = pin_ref(f"{key}:{PIN_TAB}"), PIN_LAST, PIN_LAST_ENG
    code = [(n, pin_sym(built[1], n)) for n in ("mix_block", PIN_ENG)]
    if ref is None:
        print(f"pin: no measured place for {key}:{PIN_TAB}: the constants as they fall")
        return built
    n, out = 0, built
    try:
        for _ in range(4):
            at = (pin_sym(out[1], PIN_TAB)[0] - ref + PIN_WAY // 2) % PIN_WAY - PIN_WAY // 2
            if any(pin_sym(out[1], f) != p for f, p in code):
                break
            if not at:
                print(f"pin: {PIN_TAB} a whole number of ways from {ref:#x}, {n} bytes before the constants")
                return out
            n = (n - at) % PIN_WAY
            out = build_app(*last, eng=eng, tab=n)
    except SystemExit:
        pass
    print(f"pin: {PIN_TAB} did not come to its place ({n} bytes): the constants as they fall")
    return build_app(*last, eng=eng)


def check(img, syms, dis, rt):
    errors, notes = [], []
    m = re.search(r"^([0-9a-f]+) .*\s_start$", syms, re.M)
    if not m or int(m.group(1), 16) != APP_XIP:
        errors.append(f"_start is not at {APP_XIP:#x}")
    if img[:4] != bytes.fromhex("04818000"):
        errors.append(f"image starts with {img[:4].hex()}, not the entry stub")
    rt_calls = [ln for ln in rt.splitlines() if re.search(r"\bcall\b", ln)]
    if rt_calls:                    # RAM code runs with the flash off: no calls into XIP
        errors.append(f".ram_text contains calls: {rt_calls[:3]}")
    else:
        notes.append(f".ram_text: {len([ln for ln in rt.splitlines() if LINE.match(ln)])} insns, no calls")
    # nor a load from it: no operand may hold an address in the XIP window (a constant pool, .rodata, a table left in
    # the flash: the first erase would hang there; LIVEnPERF 1.4.2, Auditor on fl_leds_keep)
    rt_xip = []
    for ln in rt.splitlines():
        mm = LINE.match(ln)
        if not mm:
            continue
        for v in re.findall(r"(?<![\w.])(-?\d+|0x[0-9a-f]+)\b", mm.group(3)):
            val = (int(v, 16) if v.startswith("0x") else int(v)) & 0xFFFFFFFF
            if 0x02000000 <= val < 0x02200000:
                rt_xip.append(ln.strip())
                break
    if rt_xip:
        errors.append(f".ram_text refers to the XIP window: {rt_xip[:3]}")
    mc1 = [re.search(r"^([0-9a-f]+) .*\s" + n + r"$", syms, re.M) for n in ("_c1_start", "_c1_end")]
    if all(mc1):
        notes.append(f".c1_text: {int(mc1[1].group(1), 16) - int(mc1[0].group(1), 16)} B, the second core's loop in RAM")
    for ln in dis.splitlines():     # nothing may call or load an address in the chip ROM
        mm = LINE.match(ln)
        if not mm:
            continue
        for v in re.findall(r"= (-?\d+) <|call -?\d+ <[^:>]*: ([0-9a-f]+) >", mm.group(3)):
            val = (int(v[0]) & 0xFFFFFFFF) if v[0] else int(v[1], 16) & 0xFFFFFFFF
            if 0xFFC00000 <= val < 0xFFD00000:
                errors.append(f"reference to ROM address {val:#010x}: {ln.strip()}")
    if len(img) > APP_SLOT:
        errors.append(f"image {len(img)} B exceeds the app slot")

    def sym(name):
        mm = re.search(r"^([0-9a-f]+) .*\s" + name + r"$", syms, re.M)
        return int(mm.group(1), 16) if mm else 0
    bss = sym("_bss_end") - 0x01C08000
    pool = sym("_pool_end") - sym("_pool_start")
    lowram = sym("_lr_end") - sym("_lr_start")    # the SRAM below the RAM region (app.ld .lowram), up to 0x01C07F00
    notes.append(f"image {len(img)} B; RAM .data+.bss {bss} B of 98304; lowram {lowram} B of "
                 f"{0x01C07F00 - sym('_lr_start')}; pool {pool} B of {0x54000}")
    if bss > 96 * 1024:
        errors.append("RAM region overflow")
    if 0x54000 - pool < 8192:                     # keep >= 8 KiB of the pool spare
        errors.append(f"pool headroom {0x54000 - pool} B < 8192 B")
    return errors, notes


# Every hardware register access lives in hal/. In src/ and loader/ (comments stripped):
#  - no volatile pointer cast, except of a C object's address (`*(volatile T *)&x`: a read-once
#    of a RAM flag shared with an ISR, e.g. usb.c ota_wire_send);
#  - no literal in a register or reserved window (core SFRs 0x10000-0x13FFF, SFC 0x40000-0x43FFF,
#    GPIO/IOMAP 0x50000-0x51FFF, CPU 0x1EE0000-0x1EEFFFF, RAM top 0x01C7F000- (boot info,
#    mailbox, vectors), XIP 0x02000000-0x020FFFFF);
#  - no inline asm, except the empty compiler barrier RING_PUBLISH() (emits no instruction);
#  - no HAL register macro (a hal/ #define that is, or expands to, a volatile access).
# Linker symbols (_bss_start[], _rt_load[], ...) are plain C objects and pass.
MMIO_LIT = re.compile(r"\b0x0*(1[0-3][0-9a-f]{3}|4[0-3][0-9a-f]{3}|5[01][0-9a-f]{3}|1ee[0-9a-f]{4}|"
                      r"1c7f[0-9a-f]{3}|20[0-9a-f]{5})u?l?\b", re.I)
MMIO_CAST = re.compile(r"\(\s*(?:const\s+)?volatile\b[^()]*\*\s*\)(?!\s*&)")
MMIO_ASM = re.compile(r"\b(?:__asm__|asm)\b(?!\s+volatile\s*\(\s*\"\"\s*:::\s*\"memory\"\s*\))")


def mmio_check():
    def strip(s):
        s = re.sub(r"/\*.*?\*/", lambda m: "\n" * m.group(0).count("\n"), s, flags=re.S)
        return re.sub(r"//[^\n]*", "", s)
    defs = {}
    for h in sorted((FW / "hal").glob("*.h")):
        for m in re.finditer(r"^#define\s+(\w+)(?:\([^)]*\))?\s+(.*)$", strip(h.read_text()), re.M):
            defs[m.group(1)] = m.group(2)
    regs = {n for n, b in defs.items() if re.search(r"\bvolatile\b", b)}
    while True:                                   # macros built on register macros (FM1_WR_LIMIT_H -> FM1_X2)
        more = {n for n, b in defs.items() if n not in regs and set(re.findall(r"\w+", b)) & regs}
        if not more:
            break
        regs |= more
    errors = []
    for f in sorted([*(FW / "src").glob("*.[ch]"), *(FW / "loader").glob("*.c")]):
        for no, ln in enumerate(strip(f.read_text()).splitlines(), 1):
            where = f"{f.relative_to(FW)}:{no}"
            for rx, what in ((MMIO_LIT, "register/window address"), (MMIO_CAST, "volatile pointer cast"),
                             (MMIO_ASM, "inline asm")):
                m = rx.search(ln)
                if m:
                    errors.append(f"{where}: {what} outside hal/ ({m.group(0).strip()}); add a hal/ helper")
            used = set(re.findall(r"\b[A-Z_][A-Z0-9_]*\b", ln)) & regs
            if used:
                errors.append(f"{where}: HAL register macro {sorted(used)[0]} outside hal/; use a hal/ helper")
    return errors


def main():
    global PRODUCT, VERSION, BOARD, APP_SLOT, LNP_VER, LNP_REL
    ap = argparse.ArgumentParser()
    ap.add_argument("--release", metavar="X.Y", help="release build: identity FM-1_567XYZ, version string X.Y")
    ap.add_argument("--board", choices=sorted(BOARD_PREFIX), default=None,
                    help="target board: fm1 (default) or smk37 (default: $BOARD, else fm1)")
    ap.add_argument("--model", choices=sorted(MODELS), default=None,
                    help="smk37: the model name, pro (default), elite or mke (default: $MODEL, else pro)")
    ap.add_argument("--sdk", type=Path, help="JieLi AC79 SDK checkout (default: $AC79_SDK)")
    a = ap.parse_args()
    BOARD = (a.board or os.environ.get("BOARD") or "fm1").lower().replace("-", "")
    if BOARD not in BOARD_PREFIX:
        raise SystemExit(f"BOARD={BOARD}: use fm1 or smk37")
    model = (a.model or os.environ.get("MODEL") or "pro").lower()
    if model not in MODELS or (model != "pro" and BOARD != "smk37"):
        raise SystemExit(f"MODEL={model}: pro, elite or mke, with BOARD=smk37")
    fm1pkg_make.set_board(BOARD)
    APP_SLOT = fm1pkg_make.APP_SLOT
    stem = "felucca" if BOARD == "fm1" else "livenperf-" + BOARD   # (LIVEnPERF: the FM-1's keeps SLOOP's name; a 2.1+
                                                                    # release's is livenperf-fm1-X.Y.fwsc, below)
    PRODUCT = fm1pkg_make.BOARDS[BOARD][2]
    if model != "pro":              # another model name: identity, loader and update record (fm1_cc.h SMK_MODEL)
        BOARD_DEFS[BOARD] = [*BOARD_DEFS[BOARD], f'-DSMK_MODEL="{MODELS[model]}"']
        if model == "elite":        # (1.0.1) its own battery table (lnp_batt.c LNP_ELITE)
            BOARD_DEFS[BOARD] = [*BOARD_DEFS[BOARD], "-DLNP_ELITE=1"]
        PRODUCT = PRODUCT.replace(MODELS["pro"], MODELS[model])
        BOARD_PREFIX[BOARD] = BOARD_PREFIX[BOARD].replace(MODELS["pro"], MODELS[model])
        stem += "-" + model
    name = f"{stem}.fwsc"
    if a.release:                   # one digit each
        m = re.fullmatch(r"(\d)\.(\d)(\.\d)?(-[A-Za-z0-9]+)?", a.release)   # (0.9.1, Jim 2026-12-09: X.Y.Z, the
        if not m:                                                        # identity has Z too from 1.1; X.Y up to 1.0.1)
            raise SystemExit(f"--release {a.release}: use X.Y, X.Y.Z or X.Y-suffix, one digit each")
        PRODUCT = BOARD_PREFIX[BOARD] + m[1] + m[2] + (m[3][1:] if m[3] else "0")
        # (2.6.1) a measuring build (release.yml "measure"): the identity's last digit alone, so INFO's text and every
        # string of the image are the release's own, byte for byte as long: nothing lies elsewhere for it
        z = os.environ.get("LNP_ID_Z", "")
        if z:
            if not re.fullmatch(r"[5-9]", z) or m[3]:       # (QA M262-1: 1..4 are a corrective release's)
                raise SystemExit(f"LNP_ID_Z={z}: one digit 5..9, with --release X.Y")
            PRODUCT = PRODUCT[:-1] + z
        VERSION = a.release.upper()   # (1.0.1, Jim 2026-12-11: a stable release; " BETA" only when its --release says
                                      # so, X.Y-beta; up to 1.0.1 every release had it)
        LNP_VER = a.release.upper()
        LNP_REL = int(m[1]) * 10 + int(m[2])   # (2.1: INFO's last byte, lnp_bk.c; X.Y one digit each: up to 99)
        name = f"{stem}-{a.release}.fwsc"
        if BOARD == "fm1" and (int(m[1]), int(m[2])) >= (2, 1):   # (2.1, The Firmware Hub: livenperf-fm1-X.Y.fwsc;
            name = f"livenperf-fm1-{a.release}.fwsc"              # build/felucca.fwsc stays the development build's)
    if os.environ.get("LNP_TEST") == "1":   # LIVEnPERF: the hardware tests' build (cmd 98 TEST): its own name, never a
        name = name[:-5] + "-test.fwsc"     # release's (TEST-PROTOCOL.txt); INFO's version ends "-TEST"
        VERSION = (VERSION or "DEV") + "-TEST"
    fm1pkg_make.SDK = a.sdk
    for rel, sha in SDK_SHA256.items():          # fail early without the SDK
        if hashlib.sha256(fm1pkg_make.sdk_file(rel)).hexdigest() != sha:
            print(f"warning: SDK {rel} differs from AC79NN_SDK_V1.2.1; the package will not match the reference")
    OUT.mkdir(parents=True, exist_ok=True)
    with ThreadPoolExecutor(2) as ex:
        gen, ldr = ex.submit(generate), ex.submit(build_loader)
        gen.result()
        ota = ldr.result()
    try:
        img, syms, dis, rt = build_app()
    except SystemExit:
        # (2.7) the flash is full: the boot logo as text ("S" and "LOOP" in the tracks' colours, splash.c) gives 4.6 KB
        if "overflow" not in LAST_ERR or os.environ.get("FELUCCA_LOGO_TEXT") == "1":
            raise
        print("build: the flash is full: building again with the boot logo as text (FELUCCA_LOGO_TEXT=1, 4.6 KB less)")
        os.environ["FELUCCA_LOGO_TEXT"] = "1"
        img, syms, dis, rt = build_app()
    # (2.7, measured on the Pro and the Elite 2026-12-25: with LNP_PIN=1 the 2.7 sheds what the 2.6.2 does and the
    # passage's F3 sounds; without, more notes are shed; 2 is worse) every build pins the mixing; LNP_PIN=0: as it falls
    if os.environ.get("LNP_PIN", "1") in ("1", "2", "3", "4"):   # (2: the J-106's renders at their places too; 3: pin_eng; 4: and pin_tab)
        img, syms, dis, rt = pin_app((img, syms, dis, rt), os.environ.get("LNP_PIN") == "2")
    if os.environ.get("LNP_PIN") in ("3", "4"):
        img, syms, dis, rt = pin_eng((img, syms, dis, rt))
    if os.environ.get("LNP_PIN") == "4":
        img, syms, dis, rt = pin_tab((img, syms, dis, rt))
    errors, notes = check(img, syms, dis, rt)
    hal_err = mmio_check()
    errors += hal_err
    if not hal_err:
        notes.append("register access: hal/ only (src/, loader/ clean)")
    for n in notes:
        print("  ok   ", n)
    for e in errors:
        print("  FAIL ", e)
    if errors:
        raise SystemExit("build: checks failed")
    pkg = fm1pkg_make.ufw(fm1pkg_make.flash_image(img, fm1pkg_make.KEY), ota, PRODUCT)
    (OUT / name).write_bytes(pkg)
    att = SRC / "assets" / "samples-cc0" / "ATTRIBUTION.txt"
    if att.exists():
        shutil.copy(att, OUT / "ATTRIBUTION.txt")
    print(f"app      {OUT / 'felucca.bin'}  {len(img)} B")
    print(f"loader   {LDR / 'ota.bin'}  {len(ota)} B")
    print(f"package  {OUT / name}  {len(pkg)} B, identity {PRODUCT}, board {BOARD}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
