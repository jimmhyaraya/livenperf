#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Jimmhy Araya
"""LIVEnPERF 2.7.1: the image laid out over a measured one's.

On the SMK-37 Pro the same instructions cost several points more or less with where their code lies: the flash is read through a
small cache that both cores share, and a change anywhere moved everything after it. Here every function and table of a build
whose load is known (tools/lnp_map_<board>.txt, its symbols) keeps its address: those of the same size or smaller stay; a grown
one of the audio keeps its start, and what it runs over goes a whole number of cache ways away; what is not the audio's makes
the room, in the holes and at the end.

tools/build.py uses it with LNP_MAP=1. The table: "address size name" a line, hexadecimal."""
import re
import struct
from pathlib import Path

SRC = Path(__file__).resolve().parent.parent
WAY = 4096
BASE = 0x02000120
# the files with nothing the audio runs: what grew of them may go anywhere
COLD = re.compile(r"^(ui|lnp_(?!load|vel|seq)|editor|project|upreset|storage|ota|console|splash|icons|params|main|bootguard)")
# (the loop that runs meanwhile on the same cache, in STAGE)
LOOP = tuple("""fm1_main lnp_poll lnp_on_draw lnp_stage_half ui_timers draw_frame
    ui_input lnp_sig lnp_stage_engl lnp_smk_words lnp_names lnp_snd_from lnp_capture lnp_fader_in lnp_cap_crc
    lnp_set_save lnp_head_marks lnp_w_c5 page_shown st_save3 lnp_snd_vals lnp_snd_label cz_loaded lnp_rframe
    lnp_fac_live lnp_rmt_sync lnp_setobj_find lnp_smk_ppoll lnp_smp_fb lnp_stage_dots lnp_dtw_keep lnp_rmt_put
    lnp_place_info page_id panel_enc lnp_song cz_poll lnp_eg_poll lnp_ped_codes lnp_dirty lnp_rrect st_xip lnp_eg_dot
    lnp_pick_draw lnp_snd_edited lnp_unsaved_own cursor_fix lnp_foot_msg lnp_unsaved_said st_current trk_short_name
    lnp_snd_kind lnp_trk_rings st_sector lnp_beat_now lnp_drum_hash lnp_pa_yield lnp_drlink lnp_bun_lent
    lnp_snd_arp_pat lnp_bt_min lnp_ccm_holds st_head lnp_st_save lnp_kin lnp_groove_long lnp_place_layer lnp_scn_of
    lnp_drum_ix lnp_unsaved_snd lnp_stage_strip lnp_vol_get lnp_name lnp_vol_small grid_keys_on lnp_fitn lnp_bw
    lnp_pat_from audio_quiet batt_shown lnp_groove_name preset_extras lnp_eg_base lnp_place_ringing lnp_at
    lnp_smk_scol lnp_song_col st_body st_crc32 lnp_ctlh_hosted lnp_list_pos lnp_grv_edited lnp_place_gone lnp_sw_at
    lnp_place_of lnp_nsounds""".split())            # (all it runs in STAGE, notes held)


class Hot(set):
    """the audio's names; a table inside a function, FUNCTION.TABLE, is its function's"""
    def __contains__(self, n):
        return set.__contains__(self, n) or set.__contains__(self, n.split(".")[0])


def hot_names(loop=LOOP):
    """the functions and tables of the audio's files (a definition starts a line)"""
    out = Hot(loop)
    for d in ("firmware/src", "firmware/hal", "shared/engines", "build/gen"):
        for f in sorted((SRC / d).glob("*.[ch]")):
            if COLD.match(f.name):
                continue
            for ln in f.read_text(errors="replace").splitlines():
                m = re.match(r"[A-Za-z_][^(=;]*?\b(\w+)\(", re.sub(r"__attribute__\(\(.*?\)\)", "", ln))
                if m and "UI_SMALL" not in ln and ("{" in ln or not re.sub(r"/\*.*", "", ln).rstrip().endswith(";")):
                    out.add(m[1])
            out.update(m[1] for m in re.finditer(r"^(?:static )?const \w[\w \*]*?(\w+)\[", f.read_text(errors="replace"), re.M))
    return out


def up(x, a):
    return (x + a - 1) // a * a


class Free:
    """the free stretches, [start, end)"""
    def __init__(self, a, b):
        self.s = [(a, b)]

    def take(self, a, b):
        for i, (x, y) in enumerate(self.s):
            if x <= a and b <= y:
                self.s[i:i + 1] = [p for p in ((x, a), (b, y)) if p[0] < p[1]]
                return True
        return False

    def fits(self, a, b):
        return any(x <= a and b <= y for x, y in self.s)

    def best(self, size, align):
        """the tightest hole before the open end; else the open end"""
        c = [(y - up(x, align) - size, up(x, align)) for x, y in self.s[:-1] if up(x, align) + size <= y]
        return min(c)[1] if c else up(self.s[-1][0], align)


def plan(ref, secs, start, limit, hot, tight=0, loose=0):
    """{section: address}, and what it says of it"""
    def nm(s):
        return s.split(".", 2)[-1]
    free, at, pool = Free(start, limit), {}, []
    known = sorted((ref[nm(s)][0], s) for s in secs if nm(s) in ref and ref[nm(s)][0] >= start)
    pool = [s for s in secs if nm(s) not in ref or ref[nm(s)][0] < start]
    # the audio's: each at its address; when one that grew runs over the next, the smaller of the two goes elsewhere
    line = []
    for a, s in known:
        if nm(s) in hot:
            if a % secs[s][1]:
                pool.append(s)
                continue
            while line and at[line[-1]] + secs[line[-1]][0] > a and secs[line[-1]][0] < secs[s][0]:
                pool.append(line[-1])
                del at[line.pop()]
            if line and at[line[-1]] + secs[line[-1]][0] > a:
                pool.append(s)
            else:
                at[s] = a
                line.append(s)
    taken = sorted((a, a + secs[s][0]) for s, a in at.items())
    top, over = max(r[0] + r[1] for r in ref.values()), [(a, a + secs[s][0]) for a, s in known if nm(s) not in hot]
    # the large ones the measured build has not: between two of those, over the least of the rest
    for s in sorted([s for s in pool if secs[s][0] >= 1024 and not (nm(s) in hot and nm(s) in ref)], key=lambda s: -secs[s][0]):
        size, al = secs[s]
        c = [x for x in {up(x, al) for p, q in taken + over for x in (p, q)} if start <= x <= top - size and
             not any(p < x + size and x < q for p, q in taken)]
        if c:
            at[s] = min(c, key=lambda x: (sum(q - p for p, q in over if p < x + size and x < q), x))
            taken.append((at[s], at[s] + size))
            pool.remove(s)
    # its own that must move: a whole number of ways from where they were, over what is not the audio's
    for s in sorted([s for s in pool if nm(s) in hot and nm(s) in ref], key=lambda s: -secs[s][0]):
        a, (size, al) = ref[nm(s)][0], secs[s]
        c = [x for x in range(start + (a - start) % WAY, top - size, WAY) if x % al == 0 and
             not any(p < x + size and x < q for p, q in taken)]
        if c:
            # (over the least and the smallest of the rest: a large one has nowhere else to go)
            at[s] = min(c, key=lambda x: (max([q - p for p, q in over if p < x + size and x < q], default=0), abs(x - a)))
            taken.append((at[s], at[s] + size))
            pool.remove(s)
    marks = sorted((a, a + secs[s][0]) for s, a in at.items()) + [(top, limit)]
    # the rest, a run at a time between two of those: at their address, or pushed by what grew; no room, the one that
    # frees enough and is the smallest goes elsewhere
    rest, lo, runs = [k for k in known if nm(k[1]) not in hot], start, []
    for x, y in marks:
        run = [k for k in rest if k[0] < x]
        rest, lo = rest[len(run):], runs.append([lo, x, run]) or y

    def need(lo, x, r):
        p = lo
        for _, s in r:
            p = up(p, secs[s][1]) + secs[s][0]
        return p - x
    for lo, x, run in runs:
        if x - lo < loose:
            pool += [s for _, s in run]
            continue
        while run and need(lo, x, run) > 0:
            z, sz = need(lo, x, run), lambda k: secs[k[1]][0]
            c, d = [k for k in run if sz(k) >= z], [k for k in run if sz(k) < z]
            k = min(c, key=sz) if c else None
            if d and (not k or (sz(k) > 2 * z and sum(map(sz, d)) >= z)):
                k = max(d, key=sz)
            c = [k for k in run if sz(k) < 2048]         # (a large one has nowhere else to go)
            if sz(k) >= 2048 and sum(map(sz, c)) >= z:
                k = max(c, key=sz)
            run.remove(k)
            pool.append(k[1])
        late, q = {}, x                                  # (the latest each can start with those after it still in)
        for a, s in reversed(run):
            q = (q - secs[s][0]) // secs[s][1] * secs[s][1]
            late[s] = q
        p = lo
        for a, s in run:
            al = secs[s][1]
            at[s] = up(p, al) if x - lo < tight else max(up(p, al), min(up(a, al), late[s]))
            p = at[s] + secs[s][0]
    for s, a in sorted(at.items(), key=lambda k: k[1]):
        if not free.take(a, a + secs[s][0]):
            raise SystemExit(f"map: {s} at {a:#x} does not fit")
    # the largest first, in the tightest hole; the end last (tight: runs shorter than that lie packed, their holes in one)
    for s in sorted([s for s in pool if s not in at], key=lambda s: -secs[s][0]):
        a = free.best(*secs[s])
        if not free.take(a, a + secs[s][0]):
            return None, [f"map: no room for {s}, {secs[s][0]} bytes, of {sum(y - x for x, y in free.s)} in holes", s]
        at[s] = a
    e, h = max(a + secs[s][0] for s, a in at.items()), [s for s in at if nm(s) in hot]
    d = {s: at[s] - ref[nm(s)][0] for s in at if nm(s) in ref}
    say = [f"map: {sum(1 for s in d if d[s] == 0)} of {len(secs)} where the measured build has them; the audio's {len(h)}: "
           f"{sum(1 for s in h if d.get(s) == 0)}, and {sum(1 for s in h if d.get(s) and d[s] % WAY == 0)} whole ways away; "
           f"holes {sum(y - x for x, y in free.s[:-1])} bytes, end {e:#x}, {limit - e} left",
           "map: grown there: " + " ".join(f"{nm(s)}+{secs[s][0] - ref[nm(s)][1]}" for s in h if d.get(s) == 0 and secs[s][0] > ref[nm(s)][1]),
           "map: elsewhere: " + " ".join(f"{nm(s)}({secs[s][0]})" for s in h if s not in d or d[s] % WAY)]
    return at, say


def lay(ref, secs, start, limit):
    """the plan, as loose as it fits; the whole of STAGE's loop in its place too if there is room (the FM-1: not)"""
    for loop in (LOOP, LOOP[:6]):
        at, say = lay_out(ref, secs, start, limit, hot_names(loop))
        if at:
            return at, say + [f"map: {len(loop)} of STAGE's loop with the audio's"]
    return None, say


def lay_out(ref, secs, start, limit, hot):
    for loose in (0, 500, 1000, 2000, 3000, 4000, 6000, 8000, 16000, 32000, 1 << 30):
        for tight in (0, 1000, 3000, 8000, 16000, 32000, 1 << 30):
            at, say = plan(ref, secs, start, limit, hot, tight, loose)
            while not at and secs[say[1]][0] >= 2048 and say[1].split(".", 2)[-1] in ref:   # (a large one of the rest: as if new, its room first)
                ref = {n: v for n, v in ref.items() if n != say[1].split(".", 2)[-1]}
                at, say = plan(ref, secs, start, limit, hot, tight, loose)
            if at:
                return at, say + [f"map: of the rest, runs under {tight} bytes packed, those under {loose} anywhere"]
    return None, say[:1]


def sections(obj):
    """an ELF object's {name: (size, align)}, .text.NAME and .rodata*; and the bytes of what follows them in the image"""
    if obj[:5] != b"\x7fELF\x01":
        raise SystemExit("map: the object is not ELF32")
    off, (ent, num, names) = struct.unpack_from("<I", obj, 32)[0], struct.unpack_from("<3H", obj, 46)
    heads = [struct.unpack_from("<10I", obj, off + i * ent) for i in range(num)]
    out, rest = {}, 0
    for h in heads:
        at = heads[names][4] + h[0]
        n, size, al = obj[at:obj.index(b"\0", at)].decode(), h[5], max(h[8], 1)
        if not size or not h[2] & 2:                      # (SHF_ALLOC)
            continue
        if n.startswith((".text", ".rodata")):
            a, b = out.get(n, (0, 1))
            out[n] = (up(a, al) + size, max(b, al))
        elif n.startswith((".ram_text", ".c1_text", ".data", ".sdata", ".lnp_tail")):
            rest += up(size, 4) + 4
    return out, rest


def script(at, base=BASE):
    out = []
    for s, a in sorted(at.items(), key=lambda k: k[1]):
        out.append(f". = {a - base:#x}; *({s})")
    return "\n        ".join(out)


def read_ref(path):
    ref = {}
    for ln in Path(path).read_text().splitlines():
        if ln and ln[0] != "#":
            a, n, name = ln.split()
            ref[name] = (int(a, 16), int(n, 16))
    return ref
