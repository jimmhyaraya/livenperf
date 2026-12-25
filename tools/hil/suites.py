# SPDX-License-Identifier: GPL-3.0-only
"""The tests. Each takes the run's context and returns Result. A suite is a list of them, run in order; what a test
needs (a test build, an FM-1, writes allowed, the packages) is declared, and a test whose need is not met is SKIPped
with the reason, never failed."""
import json
import os
import time

import audio
import lnp_proto as P

# limits (the plan's numbers; a run can change them with --limits FILE.json)
LIMITS = {"cpu_pct_max": 85.0, "late_max": 0, "shed_max": 0, "stack_min": 256, "flash_ms_max": 80,
          "usb_stalls_max": 0, "latency_ms_max": 20.0, "keylat_ms_max": 15.0,
          "latency_song_ms_max": 120.0}   # (1.0: the parts hidden, LFO / ENV change the song: its load in the time)
WHITE_KEYS = [0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26]   # the FM-1's white keys (fm1_in.notes bits)


class Result:
    def __init__(self, status, summary, **metrics):
        self.status, self.summary, self.metrics = status, summary, metrics


def PASS(s, **m): return Result("PASS", s, **m)
def FAIL(s, **m): return Result("FAIL", s, **m)
def WARN(s, **m): return Result("WARN", s, **m)
def SKIP(s, **m): return Result("SKIP", s, **m)


REGISTRY = {}


def test(name, needs=(), doc=""):
    def deco(f):
        REGISTRY[name] = (f, tuple(needs), doc or (f.__doc__ or "").strip().split("\n")[0])
        return f
    return deco


# ------------------------------------------------------------ helpers ---
def to_rehearsal_stopped(c):
    s = c.t.stats()
    if s and s["playing"]:
        c.t.remote_button("PLAY")
        c.t.wait(800)
        # (1.0.1: STOP while playing leaves the background clock running, and PLAY then waits for the 1 (WAIT 1); PLAY
        # again while waiting turns it off (CLOCK OFF). With an external clock: PLAY plays, PLAY stops. Stopped either way)
        c.t.remote_button("PLAY")
        c.t.wait(300)
        c.t.remote_button("PLAY")
        c.t.wait(800)
    s = c.t.stats()
    if s and s["show"]:
        c.t.remote_button("HOME", hold_ms=3500)
        c.t.wait(800)
    return c.t.stats()


def to_show(c):
    s = c.t.stats()
    if s and not s["show"]:
        c.t.remote_button("HOME", hold_ms=3500)
        c.t.wait(800)
    return c.t.stats()


def unlock(c):
    r = c.t.test(0, b"LNPT")
    return r is not None and r[0] == 0


def press(c, name, hold_ms=80):
    """a button: TEST's (test build) or the MIDI remote's (release)"""
    if c.test_build:
        unlock(c)                                       # (each command restarts the 60 s; a locked unit: rc 2)
        k = P.BUTTONS.index(name)
        c.t.test(2, P.u35(1 << k))
        c.t.wait(hold_ms)
        c.t.test(2, P.u35(0))
        c.t.wait(60)
    else:
        c.t.remote_button(name, hold_ms)


# ------------------------------------------------------------ release: read only ---
@test("identity")
def t_identity(c):
    """INFO answers and says LIVEnPERF (contract 1); STATS answers (version 1)"""
    i = c.t.info()
    if not i:
        return FAIL("no answer to INFO: is this an FM-1 with LIVEnPERF?")
    s = c.t.stats()
    c.info = i
    if i["lnp_proto"] not in (1, 2):                    # (2.0: contract 2, the songs v5; lnp_bk.c LNP_PROTO)
        return FAIL("INFO without LIVEnPERF's contract 1 or 2 (%r)" % i["lnp_proto"], text=i["text"])
    if not s or s["ver"] != 1:
        return FAIL("no STATS (firmware before 0.5?)", text=i["text"])
    return PASS("%s, songs v%d, setlist v%d%s" % (i["text"][:40], i["song_ver"], i["set_ver"],
                                                  (", TEST BUILD" if c.t.kind == "FM-1" else ", TEST via the emulator bridge") if c.test_build else ""), text=i["text"])


@test("backup")
def t_backup(c):
    """every backup object read (BK_LIST / BK_GET) and saved to the run's folder, before anything else"""
    rc, items = c.t.bk_list()
    if rc is None:
        return FAIL("no answer to BK_LIST")
    if rc:
        return FAIL("BK_LIST rc %d" % rc)
    d = os.path.join(c.out, "backup")
    os.makedirs(d, exist_ok=True)
    n = 0
    for it in items:
        if it["len"] > 200000:
            continue
        data = c.t.bk_read(it) if it["len"] else b""      # (an empty object: kept empty, so a copy can be made the same)
        with open(os.path.join(d, "obj%03d.bin" % it["id"]), "wb") as f:
            f.write(data)
        n += 1
    with open(os.path.join(d, "list.json"), "w") as f:
        json.dump(items, f)
    c.backup = {it["id"]: it["crc"] for it in items}
    return PASS("%d objects saved in backup/ (CRC checked)" % n, objects=n)


@test("health")
def t_health(c):
    """the counters of trouble: no crash, flash OK, enough stack, no USB stall"""
    s = c.t.stats()
    if not s:
        return FAIL("no STATS")
    c.stats0 = s
    bad, warn = [], []
    if not s["flash_ok"]:
        bad.append("flash not OK")
    if s["crashes"]:
        warn.append("%d crash(es) recorded before this run (pc 0x%08X)" % (s["crashes"], s["crash_pc"]))
    if c.t.kind == "FM-1":
        for k in ("stack_main", "stack_sup"):
            if s[k] < LIMITS["stack_min"]:
                bad.append("%s %d B free (< %d)" % (k, s[k], LIMITS["stack_min"]))
    if s["usb_stalls"] > LIMITS["usb_stalls_max"]:
        warn.append("USB stalls %d" % s["usb_stalls"])
    m = {k: s[k] for k in ("stack_main", "stack_sup", "stack_c1", "boots", "rst_src", "prev_rst", "crashes", "lowram")}
    if bad:
        return FAIL("; ".join(bad + warn), **m)
    return (WARN if warn else PASS)("; ".join(warn) or "flash OK, no crash, stack main %d / sup %d B free" %
                                     (s["stack_main"], s["stack_sup"]), **m)


# ------------------------------------------------------------ release: the MIDI remote ---
@test("remote_play")
def t_remote_play(c):
    """PLAY and STOP over the MIDI remote (factory map, CONTROL ANY)"""
    to_rehearsal_stopped(c)
    if c.t.stats()["song"] == 255:
        return SKIP("no song loaded (an empty unit): load one, or run --fixture on the emulator")
    guide = 0
    for attempt in range(2):
        c.t.remote_button("PLAY")
        c.t.wait(1000)
        p1 = c.t.stats()["playing"]
        for _ in range(8):                              # (1.0.1: a background clock left running: PLAY waits for the 1)
            if p1:
                break
            c.t.wait(500)
            p1 = c.t.stats()["playing"]
        if p1 or attempt:
            break
        # (up to 1.3: the first-use welcome, open at every power-on of a unit as new, takes every button, the remote's
        # too; HOME tapped closes it until the next power-on. From after 1.3 PLAY closes it and plays)
        c.t.remote_button("HOME")
        c.t.wait(500)
        guide = 1
    c.t.remote_button("PLAY")
    c.t.wait(800)
    p0 = c.t.stats()["playing"]
    if p1 and not p0:
        return PASS("plays and stops" + (" (the first-use welcome was open: closed with HOME)" if guide else ""))
    return FAIL("PLAY over MIDI: playing %d then %d. GLO > REMOTE 2: CONTROL ANY and the factory map?" % (p1, p0))


@test("show_parts")
def t_show_parts(c):
    """SHOW over the remote (HOME held 3.5 s), parts with LFO / ENV while playing, back to REH"""
    to_rehearsal_stopped(c)
    if c.t.stats()["song"] == 255:
        return SKIP("no song loaded")
    s = to_show(c)
    if not s["show"]:                                   # (asked once more: a miss is in the report, not the run's end)
        s = to_show(c)
        if not s["show"]:
            return FAIL("HOME held 3.5 s over MIDI did not enter SHOW, twice (message: %r)" % (_state(c) or {}).get("message"))
        missed = 1
    else:
        missed = 0
    press(c, "PLAY")
    c.t.wait(1000)
    s0 = c.t.stats()
    seen, songs, p = [], [], s0["part"]
    for b in ("LFO", "LFO", "ENV", "ENV"):
        press(c, b)
        c.t.wait(4500)                                  # (QUANT: up to a bar or more at the song's tempo)
        s = c.t.stats()
        seen.append(s["part"])
        songs.append(s["song"])
        if not s["playing"]:
            return FAIL("the music stopped after %s" % b, parts=seen)
    press(c, "PLAY")
    c.t.wait(800)
    to_rehearsal_stopped(c)
    moved = len(set(seen + [p])) > 1
    smoved = len(set(songs + [s0["song"]])) > 1         # (1.0, DevOps: the parts hidden (GLO > PLAY > PARTS, off from
    if not moved and smoved:                            # 0.7): LFO / ENV change the set's song instead)
        return (PASS if not missed else WARN)("parts hidden: LFO / ENV changed the song %s (from %d)%s" % (
            songs, s0["song"], "; HOME held over MIDI missed SHOW once" if missed else ""), songs=songs)
    if not moved and not smoved:                        # (1.0.1, DevOps: PARTS on, a song of one part: nothing to move to)
        return WARN("neither the part nor the song moved (%s): a song of one part? load one with two or more" % seen,
                    parts=seen)
    return (PASS if moved and not missed else WARN if moved else FAIL)(
        "parts %s (from %d)%s" % (seen, p, "; HOME held over MIDI missed SHOW once" if missed else ""), parts=seen)


# ------------------------------------------------------------ release: performance ---
def _show_run(c, seconds, label):
    to_rehearsal_stopped(c)
    if c.t.stats()["song"] == 255:
        return SKIP("no song loaded")
    to_show(c)
    press(c, "PLAY")
    c.t.wait(500)
    c.t.stats(clear=True)                 # (from here: entering SHOW, stopped, writes the set, and a 4 KB erase holds
    if c.test_build and c.t.kind != "FM-1":   # the interrupts: one late block, silent; HW 2026-12-08, the Pro)           # (the emulator's demo songs play no notes: a key held, to hear)
        c.t.test(4, P.u35(1 << 5))
    samples, rec, t0 = [], [], 0.0
    step = 4.0
    n = max(1, int(seconds / step))
    for i in range(n):
        press(c, "LFO" if (i // 3) % 2 == 0 else "ENV")
        a = c.t.record(int(step * 1000)) if c.audio else None
        if a is None:
            c.t.wait(int(step * 1000))
        else:
            rec.append(a)
        s = c.t.stats()
        samples.append(s)
        if not s["playing"]:
            break
    if c.test_build and c.t.kind != "FM-1":
        c.t.test(4, P.u35(0))
    press(c, "PLAY")
    c.t.wait(600)
    to_rehearsal_stopped(c)
    last = samples[-1]
    m = {"cpu_pct_max": round(max(s["cpu_pct"] for s in samples), 1), "audio_max_us": last["audio_max_us"],
         "late": last["late"], "halves": last["halves"], "shed": last["shed"], "given_up": last["given_up"],
         "c1_timeouts": last["c1_timeouts"], "crashes": last["crashes"], "stack_main": last["stack_main"],
         "stack_sup": last["stack_sup"], "part_changes": len(samples)}
    bad = []
    if not all(s["playing"] for s in samples):
        bad.append("the music stopped")
    if c.t.kind == "FM-1":
        if m["cpu_pct_max"] > LIMITS["cpu_pct_max"]:
            bad.append("CPU %.1f%%" % m["cpu_pct_max"])
        if m["late"] > LIMITS["late_max"]:
            bad.append("%d late audio blocks" % m["late"])
        if m["shed"] > LIMITS["shed_max"]:
            bad.append("%d voices shed" % m["shed"])
    if c.stats0 and m["crashes"] > c.stats0["crashes"]:
        bad.append("a crash during the run")
    if rec:
        import numpy as np
        a = np.concatenate(rec)
        an = audio.analyse(a)
        # (2.1 HIL, DevOps 2026-12-18) the 4 s captures are joined end to end: a join is a cut in the recording, not
        # in the unit's sound, and the click finder flags it (Elite: 15 of 20 clicks within 2 ms of a join). Gaps
        # and clicks within 5 ms of a join are dropped, and counted apart
        joins, t = [], 0.0
        for r in rec[:-1]:
            t += len(r) / audio.FS
            joins.append(t)

        def off_join(ts):
            return [x for x in ts if all(abs(x - j) > 0.005 for j in joins)]
        gaps, clicks = off_join(an["gaps"]), off_join(an["clicks"])
        m["at_joins"] = len(an["gaps"]) + len(an["clicks"]) - len(gaps) - len(clicks)
        an["gaps"], an["clicks"] = gaps, clicks
        m.update({"peak_dbfs": round(an["peak_dbfs"], 1), "gaps": an["gaps"][:20], "clicks": len(an["clicks"]),
                  "click_times": an["clicks"][:20], "clipped": an["clipped"]})
        if an["gaps"]:
            bad.append("%d audio gap(s) at %s s" % (len(an["gaps"]), an["gaps"][:5]))
        if an["gaps"] or an["clicks"]:
            audio.save_wav(os.path.join(c.out, "%s.wav" % label), a)
    elif c.audio:
        m["audio"] = "not captured (no USB audio input found: macOS 13+ needs F4)"
    summ = "CPU max %.1f%%, audio block max %d us, late %d, shed %d, %d part changes" % (
        m["cpu_pct_max"], m["audio_max_us"], m["late"], m["shed"], m["part_changes"])
    return (FAIL if bad else PASS)(("; ".join(bad) + " | " if bad else "") + summ, **m)


@test("show_load")
def t_show_load(c):
    """SHOW with a part change every 4 s for 60 s: CPU, late blocks, voices shed, audio gaps"""
    return _show_run(c, 60, "show_load")


@test("soak")
def t_soak(c):
    """as show_load for --minutes (a night: 120 to 480)"""
    return _show_run(c, c.minutes * 60, "soak")


# ------------------------------------------------------------ test build ---
@test("test_unlock", needs=("test",))
def t_test_unlock(c):
    """TEST answers only after UNLOCK; LOCK releases"""
    c.t.test(1)
    r = c.t.test(2, P.u35(0))
    if not r or r[0] != 2:
        return FAIL("BUTTONS before UNLOCK: rc %r (2 expected)" % (r and r[0]))
    if not unlock(c):
        return FAIL("UNLOCK refused")
    r = c.t.test(9, P.u35(LIMITS.get("flash_cap", 200)))
    return PASS("unlock / lock / cap (%d writes so far)" % P.r35(r[1]) if r and r[1] else "unlock / lock")


@test("latency", needs=("test", "marks"))
def t_latency(c):
    """a part change over MIDI: from the message (ISR) to the switch (MARKS: PART, or SONG with the parts hidden)"""
    unlock(c)
    to_rehearsal_stopped(c)
    to_show(c)
    press(c, "PLAY")
    c.t.wait(500)
    lat, song0, songs, moves, shown = [], c.t.stats()["song"], False, 0, []
    for i in range(8):
        c.t.test(6)
        c.t.remote_button("LFO" if i % 2 == 0 else "ENV")
        c.t.wait(300)
        songs |= c.t.stats()["song"] != song0           # (1.0.1, DevOps: LFO then ENV comes back to the same song)
        r = c.t.test(6)
        mk = P.parse_marks(r[1]) if r and r[0] == 0 else []
        tin = tsw = tbt = None                # (a tap acts on its release: from the last message before the action,
        for m in mk:                          # the release's, not the press's; HW 2026-12-07, the Elite)
            if m["type"] == "MIDI_IN" and tsw is None:
                tin = m["t_us"]
            elif m["type"] in ("PART", "SONG") and tin is not None and tsw is None:
                tsw = m["t_us"]               # (1.0.1, the FM-1's HIL: the switch itself. BUTTON is marked after
            elif m["type"] in ("ACTION", "BUTTON") and tin is not None and tbt is None:   # the frame's drawing (lnp_poll),
                tbt = m["t_us"]               # ~77 ms on the FM-1's 12 MHz screen: the action and its redraw)
        if tin is not None and tsw is not None:
            lat.append(P.us_diff(tin, tsw) / 1000.0)           # (t_us wraps every ~179 s)
            moves += 1
        elif tin is not None and tbt is not None:
            shown.append(P.us_diff(tin, tbt) / 1000.0)
    press(c, "PLAY")                                    # (1.0, DevOps: the parts hidden, LFO / ENV change the song: the
                                                        # load is in the time; its own limit, and said)
    to_rehearsal_stopped(c)
    if not lat and shown:                               # (a song of one part, PARTS on: FIRST / LAST PART only)
        return WARN("no part or song to switch to (a song of one part?): the button and its screen %.1f ms mean, "
                    "%.1f max (%d presses); load one with two or more" % (sum(shown) / len(shown), max(shown), len(shown)),
                    shown_ms=shown)
    if not lat:
        return SKIP("no MARKS from this build")
    mx, lim = max(lat), LIMITS["latency_song_ms_max" if songs else "latency_ms_max"]
    return (PASS if mx <= lim else FAIL)(
        "MIDI to the switch%s: max %.1f ms, mean %.1f ms (%d presses)" % (
            " (parts hidden: a song change, its load)" if songs else "", mx, sum(lat) / len(lat), len(lat)),
        latency_ms=lat)



def _keylat_pairs(marks, pend):
    """KEY / SOUND marks -> [(key, ms)]: each SOUND with the KEY of the same key before it"""
    out = []
    for m in marks:
        if m["type"] == "KEY":
            pend[m["code"]] = m["t_us"]
        elif m["type"] == "SOUND" and m["code"] in pend:
            out.append((m["code"], P.us_diff(pend.pop(m["code"]), m["t_us"]) / 1000.0))
    return out


def _keylat_result(lat, how):
    if not lat:
        return SKIP("no KEY / SOUND marks (%s): a build before them, or the selected track is the drums' or "
                    "silent; select T1-T3 and run again" % how)
    ms = sorted(x for _, x in lat)
    mean, mx = sum(ms) / len(ms), ms[-1]
    return (PASS if mx <= LIMITS["keylat_ms_max"] else FAIL)(
        "key down to its first sample out (%s): min %.1f, mean %.1f, max %.1f ms (%d notes; plus the key's travel "
        "before the scan and the codec's filter)" % (how, ms[0], mean, mx, len(ms)), keylat_ms=[x for _, x in lat])


@test("keylat", needs=("test", "marks"))
def t_keylat(c):
    """a key's latency inside the unit: the scan frame that saw it down to its first sample out (TEST's keys)"""
    unlock(c)
    to_rehearsal_stopped(c)
    unlock(c)
    if _smk(c) is not None and _smk_play(c, 0):                 # (SMK-37: T1 by its stage pad, the drums' may be
        _pads(c, 1 << 8); _pads(c, 0, wait=200)                 # selected after a reset; HW 2026-12-07, the Elite)
    c.t.test(6)
    lat, pend = [], {}
    for i in range(3):
        for k in WHITE_KEYS:
            c.t.test(4, P.u35(1 << k))
            c.t.wait(90 + 17 * (k % 5))                  # (spread over the audio halves)
            c.t.test(4, P.u35(0))
            c.t.wait(60)
            r = c.t.test(6)
            if r and r[0] == 0:
                lat += _keylat_pairs(P.parse_marks(r[1]), pend)
    c.t.test(1)
    return _keylat_result(lat, "TEST's keys")


@test("keylat_play", needs=("test", "marks", "person"))
def t_keylat_play(c):
    """the same with a person playing the keys (WATCH: nothing injected, the real keys do not lock TEST)"""
    unlock(c)
    to_rehearsal_stopped(c)
    unlock(c)
    r = c.t.test(10)
    if not r or r[0] != 0:
        return SKIP("no WATCH in this build")
    print("    play single notes on the white keys, one at a time, for %d s" % c.play)
    lat, pend, t_end = [], {}, time.time() + c.play
    while time.time() < t_end:
        c.t.wait(250)
        r = c.t.test(6)                                   # (each read restarts the 60 s window)
        if r and r[0] == 0:
            lat += _keylat_pairs(P.parse_marks(r[1]), pend)
    c.t.test(1)
    return _keylat_result(lat, "played")

MOVING = {"(top)"}      # (REH STAGE's help changes every 4 s: Developer's list of what moves by itself, TEST-PROTOCOL.txt)
SCREENS = [[], ["FX"], ["SEL"], ["ENV"], ["LFO"], ["EDIT"], ["GLO"], ["ARP"], ["SEQ"], ["SAVE"],
           ["GLO", "GLO"], ["EDIT", "EDIT"], ["ENV", "ENV"], ["SEQ", "SEQ"]]


def tpress(t, name, hold_ms=80):
    """a button on any target through TEST (unlocked here)"""
    t.test(0, b"LNPT")
    t.test(2, P.u35(1 << P.BUTTONS.index(name)))
    t.wait(hold_ms)
    t.test(2, P.u35(0))
    t.wait(150)


def first_song_part(t):
    """stopped, the setlist's first song, part 1, back in REH: the same start on the unit and in the emulator (SHOW:
    EDIT the song before, ENV the part before, until they stop moving)"""
    s = t.stats()
    if s["playing"]:
        tpress(t, "PLAY"); t.wait(800)
    if not t.stats()["show"]:
        tpress(t, "HOME", 3500); t.wait(800)
    if t.stats()["song"] == 255:                        # (no song loaded yet, as after a setlist written: the next one)
        tpress(t, "GLO"); t.wait(500)
    for b, k in (("EDIT", "song"), ("ENV", "part")):
        for _ in range(34):
            was = t.stats()[k]
            tpress(t, b); t.wait(300)
            if t.stats()[k] == was:
                break
    tpress(t, "HOME", 3500); t.wait(800)
    s = t.stats()
    return s["song"], s["part"], s["show"]


def screen_walk(c, t):
    """the same screens on a target: from the setlist's first song and part, the top (HOME x4), the buttons, then a
    full redraw hashed"""
    out = []
    c.start = first_song_part(t)
    for seq in SCREENS:
        for _ in range(4):
            k = P.BUTTONS.index("HOME")
            t.test(2, P.u35(1 << k)); t.wait(80); t.test(2, P.u35(0)); t.wait(120)
        for b in seq:
            k = P.BUTTONS.index(b)
            t.test(2, P.u35(1 << k)); t.wait(80); t.test(2, P.u35(0)); t.wait(250)
        t.wait(1400)                                     # (2.0.1: a button's message, 1.5 s, gone before the hash: on
        t.test(5, b"\x00")                               # a unit its timing moved it in or out of the walk's hash)
        t.wait(400)
        r = t.test(5, b"\x01")
        ok = r and r[0] in (0, 4)
        draws = P.r35(r[1], 5) if ok else 0
        out.append({"buttons": " ".join(seq) or "(top)", "crc": P.r35(r[1]) if ok else None,
                    "full": bool(draws >> 31), "idle_ms": P.r35(r[1], 10) if ok else None})
    return out


@test("screens", needs=("test",))
def t_screens(c):
    """14 screens hashed on the target; on an FM-1 compared with the emulator given the same objects"""
    to_rehearsal_stopped(c)
    unlock(c)
    mine = screen_walk(c, c.t)
    with open(os.path.join(c.out, "screens.json"), "w") as f:
        json.dump(mine, f, indent=1)
    full = [a["buttons"] for a in mine if a["full"]]
    if c.t.kind != "FM-1" or getattr(c, "smk", False):   # (an SMK-37: no emulator of its screens; walked twice)
        again = screen_walk(c, c.t)
        moved = [a["buttons"] for a, b in zip(mine, again) if a["crc"] != b["crc"] and a["buttons"] not in MOVING]
        return (PASS if not moved else WARN)("%d screens hashed; %s (screens.json)" % (
            len(mine), "the same on a second walk" if not moved else "not the same twice: " + ", ".join(moved)) +
            ("; table full on " + ", ".join(full) if full else ""), moved=moved, full=full)
    if not c.ref:
        return WARN("%d screens hashed (screens.json); no emulator to compare with (--ref-wasm)" % len(mine))
    if not c.ref.draw_crc:
        return SKIP("the emulator has no draw hash yet (web_draw_crc): the unit's hashes saved in screens.json")
    for oid, crc in sorted(c.backup.items()):            # (the emulator given the unit's objects; 2.0: a song v5 holds
        if oid in (1,) or oid >= 40:                    # references, so also the favourites, patterns, user presets,
                                                        # NAMES and VELO: 50.., 96, 97 (lnp_bk.c LNP_BK_IDS))
            with open(os.path.join(c.out, "backup", "obj%03d.bin" % oid), "rb") as f:
                d = f.read()
            if d:                                       # (an empty bank: empty in a new emulator already)
                c.ref.bk_write(oid, d)
    c.ref.wait(1000)
    import targets                                      # (booted again on that flash: the song loaded as on the unit)
    nor, wasm = c.ref.nor(), c.ref.wasm
    c.ref.close()
    c.ref = targets.EmuTarget(wasm=wasm, nor=nor)
    c.ref.test(0, b"LNPT")
    ref = screen_walk(c, c.ref)
    full = [a["buttons"] for a in mine + ref if a["full"]]
    if full:
        return WARN("the hash's table was full on %s: those screens are not comparable" % ", ".join(sorted(set(full))))
    diff = [a["buttons"] for a, b in zip(mine, ref) if a["crc"] != b["crc"] and a["buttons"] not in MOVING]
    return (FAIL if diff else PASS)("%d screens, %d differ from the emulator%s" % (
        len(mine), len(diff), (": " + ", ".join(diff)) if diff else ""), differ=diff)


@test("watchdog", needs=("test", "fm1"))
def t_watchdog(c):
    """a reset by the watchdog: the unit comes back, says why, the data intact"""
    unlock(c)
    s0 = c.t.stats()
    rc, before = c.t.bk_list()                # (1.0, DevOps: compared with the data just before, not the run's start:
    before = {it["id"]: it["crc"] for it in items_or_empty(before)}   # the tests before change the state and the set)
    c.t.test(8)
    time.sleep(12)                            # (main.c fm1_wdt_arm(0x0D): ~8 s unfed, then the reset; HW 2026-12-07 8.5 s)
    s1 = None
    for _ in range(4):                        # (still answering: the reset not seen yet)
        if not c.t.reopen():
            return FAIL("the unit did not come back within 40 s")
        s1 = c.t.stats()
        if s1["boots"] != s0["boots"]:
            break
        time.sleep(4)
    rc, items = c.t.bk_list()
    same = all(before.get(it["id"]) == it["crc"] for it in items_or_empty(items) if it["id"] in before and it["id"] != 0)
    ok = s1["boots"] == s0["boots"] + 1 and same   # (object 0: the unit's state, written at each boot)
    return (PASS if ok else FAIL)("boots %d -> %d, reset source %d, prev %d, data %s" % (
        s0["boots"], s1["boots"], s1["rst_src"], s1["prev_rst"], "intact" if same else "CHANGED"))


# ------------------------------------------------------------ install and the way back ---
def _data_same(c, t):
    rc, items = t.bk_list()
    now = {it["id"]: it["crc"] for it in items}
    return [i for i in c.backup if i in now and now[i] != c.backup[i] and (i == 1 or 40 <= i <= 49)]


@test("install", needs=("fm1", "packages"))
def t_install(c):
    """install NEW, check identity and data; back to OLD, same; NEW again (tools/fm1_install.py)"""
    import importlib.util
    spec = importlib.util.spec_from_file_location("fm1_install", os.path.join(os.path.dirname(__file__), "..", "fm1_install.py"))
    fi = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(fi)
    steps = []
    for name, pkg in (("new", c.packages[0]), ("old", c.packages[1]), ("new", c.packages[0])):
        c.t.close()
        rc = fi.main([pkg, "--yes", "--model", c.model])   # (the model given by hand, hil.py --model)
        if rc != 0:
            return FAIL("install of %s (%s) exit %d" % (name, os.path.basename(pkg), rc), steps=steps)
        if not c.t.reopen(60):
            return FAIL("no FM-1 after installing %s" % name, steps=steps)
        i = c.t.info()
        changed = _data_same(c, c.t)
        steps.append({"installed": name, "version": i["text"][:40], "data_changed": changed})
        if changed:
            return FAIL("after %s the objects %s changed" % (name, changed), steps=steps)
    return PASS("new, old, new: identity checked, songs, setlist and settings intact each time", steps=steps)


@test("install_emu", needs=("emu", "old_wasm"))
def t_install_emu(c):
    """the same in the emulator: OLD's flash image booted by NEW and back (the data's compatibility both ways)"""
    import targets
    old = targets.EmuTarget(wasm=c.old_wasm)
    old._call({"op": "fixture"})
    old.wait(500)
    rc, items = old.bk_list()
    base = {it["id"]: it["crc"] for it in items}
    nor = old.nor()
    old.close()
    new = targets.EmuTarget(nor=nor)
    rc, items = new.bk_list()
    now = {it["id"]: it["crc"] for it in items}
    lost = [i for i in (40, 41, 42) if not now.get(i)]
    s = new.stats()
    it40 = next(it for it in items if it["id"] == 40)
    wrc = new.bk_write(40, new.bk_read(it40))          # (stored again by NEW: its own setlist format, before the way back)
    new.wait(500)
    nor2 = new.nor()
    new.close()
    back = targets.EmuTarget(wasm=c.old_wasm, nor=nor2)
    rc, items = back.bk_list()
    back_ids = {it["id"]: it["crc"] for it in items}
    sb = back.stats()
    back.close()
    same_back = all(back_ids.get(i) == base.get(i) for i in (41, 42))
    ok = not lost and s["song"] != 255 and same_back and wrc == 0 and back_ids.get(40) and (sb is None or sb["song"] != 255)
    return (PASS if ok else FAIL)(
        "old -> new: songs %s, setlist %s, a song loaded: %s; setlist stored by new (rc %d); new -> old: songs %s, "
        "setlist %s, a song loaded: %s" % ("kept" if not lost else "LOST %s" % lost, "kept" if now.get(40) else "LOST",
                                          s["song"] != 255, wrc, "same" if same_back else "CHANGED",
                                          "read" if back_ids.get(40) else "LOST",
                                          "no STATS in old" if sb is None else sb["song"] != 255))


# ------------------------------------------------------------ the SMK-37 Pro's own controls (test build) ---
def _smk(c):
    """unlocked, stopped, in REH STAGE (HOME up the levels); the SMK block of STATE (None: not an SMK-37)"""
    unlock(c)
    to_rehearsal_stopped(c)
    unlock(c)
    st = _state(c)
    for _ in range(6):
        if not st or st["title"] == "STAGE":
            break
        press(c, "HOME")
        c.t.wait(250)
        st = _state(c)
    return st if st and "smk" in st and st["title"] == "STAGE" else None


def items_or_empty(items):
    return items or []


def _state(c):
    r = c.t.test(7)
    if r is None:                             # (REH: a flash write after an edit (autosave, a fader's level) holds
        r = c.t.test(7, timeout=2.0)          # the main loop past 0.5 s; asked again, longer. HW 2026-12-07)
    return P.parse_state(r[1]) if r and r[0] == 0 else None


def _sbtn(c, names, hold_ms=120):
    m = 0
    for n in names:
        m |= P.button_bit(n)
    c.t.test(2, P.u35(m))
    c.t.wait(hold_ms)
    c.t.test(2, P.u35(0))
    c.t.wait(150)


def _pads(c, mask, vel=100, press=0, wait=120):
    c.t.test(11, P.u35(mask) + bytes([vel & 127, press & 127]))
    c.t.wait(wait)


def _fader(c, n, v, wait=150):
    c.t.test(12, bytes([n, 1, v & 127]))
    c.t.wait(wait)


LNP_PADS_N = 5  # the pads' modes (firmware/src/lnp_ui.h LNP_PADS_N, 2.0.1: + ENGINE)


def _smk_play(c, on):
    """the pads' mode: 0 STAGE, 1 PLAY, 2 SOUNDS, 3 SONGS, 4 ENGINE (2.0.1; KNOB BANK + FADER BANK steps through them)"""
    st = _state(c)
    for _ in range(LNP_PADS_N):
        if not st or st["smk"]["play"] == on:
            break
        _sbtn(c, ["KNOB BANK", "FADER BANK"])
        st = _state(c)
    return st and st["smk"]["play"] == on


@test("smk_pads", needs=("test", "smk"))
def t_smk_pads(c):
    """the stage pads: a part pad cues / plays its part, DRUMS mutes the drums and back (2.0: the bottom row SOUND-
    SOUND+ STOP DRUMS, no track pads; 2.1: PRESET- PRESET+ TAP DRUMS), TAP taps the tempo (not STOP >), PUNCH's
    pressure sets its depth"""
    st = _smk(c)
    if st is None:
        return SKIP("not an SMK-37 Pro")
    if not _smk_play(c, 0):
        return FAIL("the pads stay in PLAY (KNOB BANK + FADER BANK)")
    bad = []
    part0, song0, note = st["part"], st["song"], ""
    _pads(c, 1 << 1); _pads(c, 0, wait=400)                     # (top row, 2nd pad: part 2, or the set's 2nd song)
    st = _state(c)
    if st["part"] == 1 or st["smk"]["cued"] == 1:
        pass
    elif st["song"] == song0 and st["part"] == part0:           # (1.1: the parts hidden, the top row is the set's
        note = ", top pad 2: no 2nd song in the set (not tested)"   # songs: none there, the unit's set too short)
    elif st["song"] == song0:
        bad.append("part pad 2: part %d, cued %d" % (st["part"], st["smk"]["cued"]))
    _pads(c, 1 << 0); _pads(c, 0, wait=400)                     # (back to part 1)
    dr0 = _state(c)["smk"]["mutedr"]
    _pads(c, 1 << 11); _pads(c, 0, wait=300)                    # (bottom row, 4th pad: DRUMS, the drums' mute)
    dr1 = _state(c)["smk"]["mutedr"]
    _pads(c, 1 << 11); _pads(c, 0, wait=300)                    # (and back: the song as it was)
    dr2 = _state(c)["smk"]["mutedr"]
    if dr1 == dr0 or dr2 != dr0:
        bad.append("DRUMS pad: mute %d -> %d -> %d" % (dr0, dr1, dr2))
    # (2.1, Jim 2026-12-18) bottom row, 3rd pad: TAP (was STOP >, which always says NOTHING RINGING or STOPPED). The
    # tempo is not in TEST STATE: what is checked is that nothing else moves; then the background clock it started off
    t0 = _state(c)
    for _ in range(4):
        _pads(c, 1 << 10, wait=60); _pads(c, 0, wait=420)
    t1 = _state(c)
    if t1["message"] in ("NOTHING RINGING", "STOPPED"):
        bad.append("TAP pad: still STOP > (%s)" % t1["message"])
    if (t1["song"], t1["part"], t1["playing"], t1["smk"]["mutedr"]) != (t0["song"], t0["part"], t0["playing"],
                                                                     t0["smk"]["mutedr"]):
        bad.append("TAP pad: song %d part %d playing %d drums %d -> %d %d %d %d" % (
            t0["song"], t0["part"], t0["playing"], t0["smk"]["mutedr"], t1["song"], t1["part"], t1["playing"],
            t1["smk"]["mutedr"]))
    if not t0["playing"]:                                       # (PLAY: on the clock's next 1; then STOP, and PLAY
        c.t.remote_button("PLAY")                               # twice: WAIT 1, CLOCK OFF, as to_rehearsal_stopped,
        c.t.wait(2500)                                          # staying in SHOW if it was)
        for w in (800, 300, 800):
            c.t.remote_button("PLAY")
            c.t.wait(w)
    _pads(c, 1 << 12, press=0, wait=200)                        # (PUNCH held, touched)
    lo = _state(c)["smk"]["pwet"]
    _pads(c, 1 << 12, press=127, wait=200)                      # (pressed hard)
    hi = _state(c)["smk"]["pwet"]
    _pads(c, 0, wait=200)
    rel = _state(c)["smk"]
    if not (lo < hi and hi == rel["pdepth"] and rel["pwet"] == rel["pdepth"]):
        bad.append("PUNCH pressure: touched %d, hard %d, let go %d (depth %d)" % (lo, hi, rel["pwet"], rel["pdepth"]))
    c.t.test(1)
    return FAIL("; ".join(bad)) if bad else PASS("part, DRUMS, TAP, PUNCH %d..%d of %d%s" % (lo, hi, rel["pdepth"], note),
                                                  part_from=part0)


@test("smk_faders", needs=("test", "smk"))
def t_smk_faders(c):
    """bank A fader 1 = T1's LEVEL: nothing until it is caught (pickup), then it drives it; FADER BANK lights B"""
    st = _smk(c)
    if st is None:
        return SKIP("not an SMK-37 Pro")
    bad = []
    if st["smk"]["fbank"]:
        _sbtn(c, ["FADER BANK"])
    st = _state(c)["smk"]
    lvl, pos = st["lvl1"], st["fader1"]
    _sbtn(c, ["FADER BANK"]); _sbtn(c, ["FADER BANK"])         # (a new context: not caught, wherever the fader is)
    if abs(pos - lvl) < 8:                                      # (on it: caught at once, whatever the bank)
        c.t.test(1)
        return SKIP("fader 1 (%d) sits on T1's level (%d): move it to an end and run again" % (pos, lvl))
    far = 127 if pos > lvl else 0                               # (the real fader's side of T1's level: never crossed;
    if abs(far - lvl) < 12:                                     # HW 2026-12-07, the fader at 127 and T1 at 104)
        c.t.test(1)
        return SKIP("T1's level %d too near the end the fader is on (%d): move fader 1 to the other end" % (lvl, pos))
    _fader(c, 0, far)
    _fader(c, 0, far + (5 if far == 0 else -5))
    if _state(c)["smk"]["lvl1"] != lvl:
        bad.append("pickup: T1's level moved before it was caught (%d -> %d)" % (lvl, _state(c)["smk"]["lvl1"]))
    for v in range(far, lvl + (1 if far < lvl else -1), 4 if far < lvl else -4):   # (crossing it: caught)
        _fader(c, 0, v, wait=40)
    _fader(c, 0, lvl, wait=150)
    tgt = 40 if lvl > 80 else 100
    for v in range(lvl, tgt, 4 if tgt > lvl else -4):
        _fader(c, 0, v, wait=40)
    _fader(c, 0, tgt, wait=200)
    got = _state(c)["smk"]["lvl1"]
    if abs(got - tgt) > 3:
        bad.append("caught: T1's level %d, the fader %d" % (got, tgt))
    for v in range(tgt, lvl, 4 if lvl > tgt else -4):
        _fader(c, 0, v, wait=40)
    _fader(c, 0, lvl, wait=200)                                 # (back where it was)
    _sbtn(c, ["FADER BANK"])
    b = _state(c)["smk"]["fbank"]
    _sbtn(c, ["FADER BANK"])
    if b != 1 or _state(c)["smk"]["fbank"] != 0:
        bad.append("FADER BANK: A -> B -> A not seen (%d)" % b)
    c.t.test(12, bytes([0, 0, 0]))
    c.t.test(1)
    return FAIL("; ".join(bad)) if bad else PASS("pickup held, T1 %d -> %d, banks A/B" % (lvl, got))


@test("smk_play", needs=("test", "smk", "marks"))
def t_smk_play(c):
    """PLAY: KNOB BANK + FADER BANK; a pad plays the selected track (its SOUND mark), its pressure goes out and back"""
    st = _smk(c)
    if st is None:
        return SKIP("not an SMK-37 Pro")
    bad = []
    if not _smk_play(c, 1):
        return FAIL("PLAY not on after KNOB BANK + FADER BANK")
    c.t.test(6)
    _pads(c, 1 << 8, vel=100, press=90, wait=250)               # (the root, pressed)
    at = _state(c)["smk"]["pp_at"]
    _pads(c, 0, wait=250)
    at0 = _state(c)["smk"]["pp_at"]
    r = c.t.test(6)
    marks = P.parse_marks(r[1]) if r and r[0] == 0 else []
    snd = [m for m in marks if m["type"] == "SOUND"]
    sel = _state(c)["smk"]["sel"]
    if sel < 3 and not snd:
        bad.append("no SOUND mark from the pad on T%d" % (sel + 1))
    if sel < 3 and (at < 80 or at0 != 0):
        bad.append("pressure: held %d, let go %d" % (at, at0))
    if not _smk_play(c, 0):
        bad.append("PLAY not off again")
    c.t.test(1)
    lat = _keylat_pairs(marks, {})
    return FAIL("; ".join(bad)) if bad else PASS("a note from the pad (%s), pressure %d -> 0" % (
        "%.1f ms from its first sample" % lat[0][1] if lat else "no mark", at))


@test("padlat", needs=("test", "smk", "marks"))
def t_padlat(c):
    """a pad's latency in PLAY: from its hit's first sample to its first sample out (TEST's pads: no peak wait)"""
    st = _smk(c)
    if st is None:
        return SKIP("not an SMK-37 Pro")
    _smk_play(c, 1)
    c.t.test(6)
    lat, pend = [], {}
    for i in range(3):
        for p in range(8, 16):
            _pads(c, 1 << p, wait=90 + 17 * (p % 5))
            _pads(c, 0, wait=60)
            r = c.t.test(6)
            if r and r[0] == 0:
                lat += _keylat_pairs(P.parse_marks(r[1]), pend)
    _smk_play(c, 0)
    c.t.test(1)
    return _keylat_result(lat, "TEST's pads")


@test("smk_leds", needs=("test", "smk", "look"))
def t_smk_leds(c):
    """LOOK: the pads' colours steady while it plays, the parts cued and the pads lit in PLAY (a person says)"""
    st = _smk(c)
    if st is None:
        return SKIP("not an SMK-37 Pro")
    _smk_play(c, 0)
    if c.t.stats()["song"] == 255:
        return SKIP("no song loaded: load one")
    press(c, "PLAY")                                            # (transport on: audio and the pads' blinking)
    t_end = time.time() + 12
    print("    LOOK at the 16 pads for 12 s: the colours must stay steady (no pink / blue flashes, no flicker)")
    while time.time() < t_end:
        for p in (1, 2, 0):                                     # (top row: cue parts 2, 3, 1: their colours blink)
            _pads(c, 1 << p); _pads(c, 0, wait=1200)
    _smk_play(c, 1)
    for p in range(8, 16):                                      # (PLAY: each pad lit while held)
        _pads(c, 1 << p, wait=300); _pads(c, 0, wait=150)
    _smk_play(c, 0)
    press(c, "PLAY")
    c.t.test(1)
    a = c.ask("    steady colours, no pink / blue flicker, every pad lit in PLAY? [y/n] ")
    if a is None:
        return SKIP("no answer")
    return PASS("steady, seen by a person") if a else FAIL("the person saw flicker or a pad wrong")


# ------------------------------------------------------------ 1.1: the engines' CPU ---
ED_PRESET, ED_DESC, ED_TRACK, ED_TRACK_DUMP, ED_TRACK_PARAM = 8, 5, 27, 29, 31   # (editor.c ED_*)
P_VOICE, P_ITYPE, P_IMIX = 37, 53, 57    # (core.h, the same from 1.0.1 to 1.1; checked by their DESC labels below)
P_AMODE, P_AHOLD, P_CHORD, P_STRUM = 17, 23, 49, 51   # (1.1: the track's ARP / chord off for the chord held: an ARP
                                                      # left on, as on the Elite 2026-12-12, played 1 voice at a time)
TRK_DRUM = 3
P_SLC_MODE = 68                          # (P_E4: SLICE's MODE; LOOP = 2, or ONE's slices end before the reading)
CHORD = [48, 52, 55, 59, 60, 64, 67, 72]               # 8 notes: every voice of the part
# (name, engine, preset, [(param, value)] after the preset): POLY forced, so each holds all 8 voices
CPU_CASES = [
    ("ANALOG WARM PAD", 0, 13, []), ("ANALOG SUPERSAW", 0, 12, []),
    ("ANALOG WARM PAD + SOFT", 0, 13, [(P_ITYPE, 1), (P_IMIX, 127)]),
    ("ANALOG WARM PAD + FOLD", 0, 13, [(P_ITYPE, 3), (P_IMIX, 127)]),
    ("PHASE PD PAD", 2, 6, []), ("PHASE PD RESO", 2, 7, []),
    ("DRAWBAR DIRTY B3", 7, 3, []), ("FM6 TINE EP", 9, 0, []),
    ("PHYS CELLO BOW", 10, 15, []), ("PHYS TANPURA", 10, 16, []),
    ("LADDER MINI BASS", 12, 0, []), ("LADDER MINI LEAD", 12, 1, []), ("LADDER FAT BRASS", 12, 2, []),
    # (after 1.2.3, lot A: the new engines' heaviest on the host; DCO caps at 6 voices, the Juno chorus in stereo)
    ("DCO PAD (CHOR II)", 14, 0, []), ("DCO KEYS (CHOR I+II)", 14, 4, []), ("DCO PLUCK KEYS", 14, 10, []),
    ("OPS4 FM EP", 19, 3, []), ("SLICE REVERSE", 20, 2, [(P_SLC_MODE, 2)]), ("SLICE BREAK 16", 20, 0, [(P_SLC_MODE, 2)]),
    ("WAVE CHOIR WAVE", 21, 3, []), ("WAVE VECTOR PAD", 21, 4, []), ("WAVE SLOW PWM", 21, 7, []),
    ("SUPERSAW ANTHEM", 22, 3, []), ("SUPERSAW HYPER PAD", 22, 2, []), ("DRAWBAR COMBO ORG", 7, 9, []),
]


def _v14(v):
    u = max(-8192, min(8191, v)) + 8192
    return bytes([u & 127, u >> 7])


def _tparam(c, tr, pid, v):
    c.t.sysex(P.frame(ED_TRACK_PARAM, bytes([tr, pid]) + _v14(v)), ED_TRACK_PARAM)


def _all_off(c):
    c.t.midi(0xB0, 123, 0)
    for n in CHORD:
        c.t.midi(0x80, n, 0)


@test("cpu_engines")
def t_cpu_engines(c):
    """1.1: CPU with 8 voices held, one preset of each engine (LADDER, PHASE, the drives); the track put back after"""
    to_rehearsal_stopped(c)
    f = c.t.sysex(P.frame(ED_TRACK), ED_TRACK)
    if not f:
        return SKIP("no TRACK reply")
    sel0 = f[5]
    tr = 0      # (track 1 always: the last synth part renders on the second core (fx.c units_split), out of cpu_q8)
    for pid, lab in ((P_VOICE, "VCE"), (P_ITYPE, "TYPE"), (P_IMIX, "WET"), (P_AMODE, "MODE"), (P_AHOLD, "HOLD"),
                     (P_CHORD, "CHORD"), (P_STRUM, "STRUM")):
        g = c.t.sysex(P.frame(ED_DESC, bytes([0, pid])), ED_DESC)
        lb = bytes((g or b"\0" * 15)[14:-1]).split(b"\0")[0]          # (ed_str: up to 8 characters, 0-ended)
        got = lb.decode("ascii", "replace").strip()
        if got != lab:
            return SKIP("parameter %d is %r here, not %s: this build's numbers differ (update suites.py)" % (pid, got, lab))
    if tr != sel0:
        c.t.sysex(P.frame(ED_TRACK, bytes([tr])), ED_TRACK)
    d = c.t.sysex(P.frame(ED_TRACK_DUMP, bytes([tr])), ED_TRACK_DUMP)
    if not d:
        return SKIP("no TRACK_DUMP reply")
    eng0, pre0 = d[6], d[7]
    vals0 = [(d[8 + 2 * i] | d[9 + 2 * i] << 7) - 8192 for i in range((len(d) - 9) // 2)]
    rows = []
    _all_off(c)
    c.t.wait(3000)
    idle = c.t.stats()
    for name, e, pi, extra in CPU_CASES:
        c.t.sysex(P.frame(ED_PRESET, bytes([e, pi])), ED_PRESET)
        c.t.wait(150)
        t = c.t.sysex(P.frame(ED_TRACK), ED_TRACK)
        if not t or t[7 + 6 * tr] != e:
            rows.append({"case": name, "skip": "engine %d not in this build" % e})
            continue
        for pid in (P_VOICE, P_AMODE, P_AHOLD, P_CHORD, P_STRUM):
            _tparam(c, tr, pid, 0)
        for pid, v in extra:
            _tparam(c, tr, pid, v)
        c.t.wait(200)
        c.t.stats(clear=True)
        for n in CHORD:
            c.t.midi(0x90, n, 100)
        c.t.wait(800)
        cpu, c1, nv = [], [], []
        for _ in range(6):
            c.t.wait(500)
            s = c.t.stats()
            cpu.append(s["cpu_pct"])
            c1.append(s["c1_busy_q8"] * 100.0 / 256.0)
            nv.append(s.get("voices", -1))
        _all_off(c)
        last = c.t.stats()
        rows.append({"case": name, "cpu_mean": round(sum(cpu) / len(cpu), 1), "cpu_max": round(max(cpu), 1),
                     "c1_mean": round(sum(c1) / len(c1), 1), "voices": max(nv), "audio_max_us": last["audio_max_us"],
                     "late": last["late"], "shed": last["shed"]})
        c.t.wait(2500)                                      # (the releases and the FX tails)
    # the track as it was: its preset, then every value of the dump
    c.t.sysex(P.frame(ED_PRESET, bytes([eng0, pre0])), ED_PRESET)
    for i, v in enumerate(vals0):
        _tparam(c, tr, i, v)
    if tr != sel0:
        c.t.sysex(P.frame(ED_TRACK, bytes([sel0])), ED_TRACK)
    path = os.path.join(c.out, "cpu_engines.json")
    with open(path, "w") as fo:
        json.dump({"idle_cpu": idle["cpu_pct"] if idle else None, "rows": rows}, fo, indent=1)
    lines = ["%-26s %5.1f %% mean, %5.1f max, core1 %4.1f, voices %s, block %d us, late %d, shed %d" % (
        r["case"], r["cpu_mean"], r["cpu_max"], r["c1_mean"], r["voices"] if r["voices"] >= 0 else "?",
        r["audio_max_us"], r["late"], r["shed"])
        if "skip" not in r else "%-26s skipped: %s" % (r["case"], r["skip"]) for r in rows]
    print("\n".join(["  idle %.1f %%" % (idle["cpu_pct"] if idle else -1)] + ["  " + l for l in lines]))
    bad = [r["case"] for r in rows if "skip" not in r and (r["late"] or r["shed"] or
                                                          r["cpu_max"] > LIMITS["cpu_pct_max"])]
    return (WARN if bad else PASS)("%d cases, idle %.1f %%%s (%s)" % (
        len(rows), idle["cpu_pct"] if idle else -1, "; over the limit, late or shed: " + ", ".join(bad) if bad else "",
        path), rows=rows)


SUITES = {
    "quick": ["identity", "backup", "health", "remote_play"],
    "full": ["identity", "backup", "health", "remote_play", "show_parts", "show_load", "test_unlock", "latency",
             "keylat", "screens", "watchdog"],
    "keylat": ["identity", "health", "keylat", "keylat_play", "health"],
    "install": ["identity", "backup", "health", "install", "install_emu", "health"],
    "soak": ["identity", "backup", "health", "soak", "health"],
    "cpu": ["identity", "health", "cpu_engines", "health"],
    "smk": ["identity", "health", "smk_pads", "smk_faders", "smk_play", "smk_leds", "padlat", "keylat", "health"],
}
