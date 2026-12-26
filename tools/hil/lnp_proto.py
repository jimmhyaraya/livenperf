# SPDX-License-Identifier: GPL-3.0-only
"""The wire format the hardware tests use: the editor's SysEx (F0 7D 46 4C cmd ... F7), INFO, STATS (cmd 96/97),
BK_LIST / BK_GET (read only) and TEST (cmd 98, LNP_TEST builds only; TEST-PROTOCOL.txt)."""
import struct
import zlib

HDR = bytes([0xF0, 0x7D, 0x46, 0x4C])
INFO, BK_LIST, BK_GET, STATS, STATS_CLR, TEST = 1, 34, 35, 96, 97, 98

# lnp_stats.c LNP_ST_* (STATS version 1), in order
STATS_NAMES = ["uptime_ms", "cpu_q8", "audio_max_us", "late", "halves", "shed", "given_up",
               "c1_state", "c1_timeouts", "c1_gave_up", "c1_busy_q8", "c1_wait_q8",
               "stack_main", "stack_sup", "stack_c1", "lowram", "flash_ok", "boots",
               "prev_rst", "rst_src", "crashes", "crash_pc", "usb_resets", "usb_suspends",
               "usb_retries", "usb_stalls", "usb_max_gap", "midi_rx", "midi_tx", "flash_max_ms",
               "flash_writes", "show", "song", "part", "playing", "flash_id", "voices",
               "loop_max_ms", "loop_slow", "loop_slow_at", "sx_drops", "erases", "erase_max_us",
               "sx_in", "sx_lost", "sx_out",   # (1.4.3)
               "c1_job_max_us", "c1_wait_max_us", "vs_set", "vs_blocks", "vs_voices"]   # (2.6.2: voices over the two cores)

# panel.c B_* (the MIDI remote's buttons CC 102 + k, TEST BUTTONS bit k) and EN_* (TEST ENC role)
BUTTONS = ["FX", "SEL", "ENV", "LFO", "EDIT", "GLO", "HOME", "SAVE", "ARP", "SEQ", "PLAY", "REC", "OCT-", "OCT+"]
ENCODERS = ["SELECT", "ALGO", "PRESETS", "K1", "K2", "K3", "K4"]
# the SMK-37 Pro's own buttons: TEST BUTTONS bits 14.. (lnp_test.c LNP_T_NBX)
SMK_BUTTONS = ["KNOB BANK", "FADER BANK", "<", ">"]
SMK_STATE = ["play", "fbank", "pdepth", "pwet", "at_lo", "at_hi", "sel", "lvl1", "lvl2", "lvl3", "lvldr", "filter",
             "fcaught", "pp_at", "cued", "smk_muted", "stage_pads", "fader1", "fader2", "fader3", "fader4",
             "mute1", "mute2", "mute3", "mutedr"]


def button_bit(name):
    """TEST BUTTONS' bit of a button: panel.c's B_* or, on the SMK-37, its own four"""
    return 1 << (BUTTONS.index(name) if name in BUTTONS else len(BUTTONS) + SMK_BUTTONS.index(name))
# the remote's factory map (lnp_rmt.c): knobs K1..K4, SELECT, PRESETS, ALGORITHM; FILTER SPACE DUST PUNCH
REMOTE_BTN_CC0 = 102
REMOTE_KNOB_CC = {"K1": 116, "K2": 117, "K3": 118, "K4": 119, "SELECT": 86, "PRESETS": 87, "ALGO": 88}
REMOTE_VALUE_CC = {"FILTER": 3, "SPACE": 9, "DUST": 14, "PUNCH": 15}

TEST_RC = {0: "ok", 1: "bad arguments", 2: "locked", 3: "taken back (a real control was touched)", 4: "flash cap reached"}
MARK_TYPES = {1: "MIDI_IN", 2: "ACTION", 3: "PART", 4: "SONG", 5: "FLASH_B", 6: "FLASH_E", 7: "BUTTON",
              8: "KEY", 9: "SOUND", 10: "SETTINGS"}
US_WRAP = (1 << 32) // 24 + 1                      # (the unit's t_us: TIMER4 / 24, back to 0 after ~178.96 s)


def us_diff(a, b):
    """b - a in us, across the wrap of the unit's clock"""
    return (b - a) % US_WRAP


def u35(v):
    v &= 0xFFFFFFFF
    return bytes((v >> (7 * i)) & 127 for i in range(5))


def r35(a, o=0):
    return sum((a[o + i] & 127) << (7 * i) for i in range(5))


def s32(v):
    return v - (1 << 32) if v & 0x80000000 else v


def frame(cmd, args=b""):
    return HDR + bytes([cmd]) + bytes(args) + b"\xF7"


def is_reply(f, cmd):
    f = bytes(f)
    return len(f) >= 6 and f[:4] == HDR and f[4] == cmd and f[-1] == 0xF7


def unpack7(s):
    out, i = bytearray(), 0
    while i < len(s):
        hi = s[i]
        chunk = s[i + 1:i + 8]
        for k, b in enumerate(chunk):
            out.append(b | (((hi >> k) & 1) << 7))
        i += 1 + len(chunk)
    return bytes(out)


def crc32(b):
    return zlib.crc32(bytes(b)) & 0xFFFFFFFF


def parse_info(f):
    """INFO's reply: the version string (ASCII up to the first byte < 32) and the LIVEnPERF tail: lnp_proto, LNP_VER,
    set_ver, and from 0.6 the board (0 FM-1, 1 SMK-37 Pro, 2 VIBE; set_ver is 3 or more, so a byte of 0-2 is it), from
    2.1 the version (21: major * 10 + minor) after it; 2.2: 100 + it from a development build (no --release)."""
    body = f[5:-1]
    z = body.index(0) if 0 in body else len(body)
    txt = bytes(b for b in body[:z] if 32 <= b < 127).decode("ascii", "replace")
    rel = body[-1] if len(body) >= 5 and (body[-1] >= 21 or not body[-1]) and body[-2] <= 2 else None   # (2.1: then the version, 21;
    #                                                                     2.2: a development build's 122, lnp_ver.h;
    #                                                                     a branch's build, FELUCCA 0.0: 0)
    if rel is not None:
        body = body[:-1]
    nb = len(body) >= 4 and body[-1] <= 2
    t = body[:-1] if nb else body
    return {"raw": list(f[5:-1]), "text": txt, "lnp_proto": t[-3] if len(t) >= 3 else None,
            "song_ver": t[-2] if len(t) >= 3 else None, "set_ver": t[-1] if len(t) >= 3 else None,
            "board": (body[-1] if nb else 0), "rel": rel, "test_build": "-test" in txt}


# a measuring build's counters (LNP_PROF, cpu1.h PF_*): sum, longest and count of each, in ticks, after the values
PROF = ["events", "units0", "wait", "buses", "dust", "punch", "tail", "block", "click", "drums", "t5_in", "t5_half",
        "uac", "usb", "uart", "t5_out", "leds", "pads", "draw", "input"]
PROF_USB = PROF + ["tap"]                          # (claude/v262-usb-medida: one more, and the USB audio's switches last)
PROF_EV = PROF_USB + ["ev_head", "ev_seq"]          # (ee3086c5: inside events, up to the tracks' loop and the four seq_tick)
PROF_AT = 46                                       # (claude/v262-contadores: STATS' own values there)


def parse_stats(f):
    body = f[5:-1]
    ver, n = body[0], body[1]
    vals = [r35(body, 2 + 5 * i) for i in range(n)]
    d = {"ver": ver}
    if n == PROF_AT + 3 * len(PROF):
        d["prof"] = {k: tuple(vals[PROF_AT + 3 * i:PROF_AT + 3 * i + 3]) for i, k in enumerate(PROF)}
        vals = vals[:PROF_AT]
    elif n in (PROF_AT + 3 * len(PROF_USB) + 1, PROF_AT + 3 * len(PROF_EV) + 1):
        d["prof"] = {k: tuple(vals[PROF_AT + 3 * i:PROF_AT + 3 * i + 3]) for i, k in enumerate(PROF_EV) if PROF_AT + 3 * i + 3 < n}
        d["usb_sw"] = vals[-1]
        vals = vals[:PROF_AT]
    for i, v in enumerate(vals):
        d[STATS_NAMES[i] if i < len(STATS_NAMES) else "v%d" % i] = v
    d["cpu_pct"] = d.get("cpu_q8", 0) * 100.0 / 256.0
    return d


def parse_bk_list(f):
    body = f[5:-1]
    rc, n, items, p = body[0], body[1], [], 2
    for _ in range(n):
        if p + 11 > len(body):
            break
        items.append({"id": body[p], "len": r35(body, p + 1), "crc": r35(body, p + 6)})
        p += 11
    return rc, items


def bk_get_req(obj, off, count):
    return frame(BK_GET, bytes([obj]) + u35(off) + bytes([count & 127, count >> 7]))


def parse_bk_get(f):
    body = f[5:-1]
    obj, rc, off, count = body[0], body[1], r35(body, 2), body[7] | (body[8] << 7)
    return obj, rc, off, unpack7(body[9:])[:count] if rc == 0 else b""


# ---- TEST (cmd 98) ----
def test_req(sub, args=b""):
    return frame(TEST, bytes([sub]) + bytes(args))


# TEST sub 13 LED (2.2): what an LED shows, nothing of the unit changed (TEST-PROTOCOL.txt)
LED, LED_GROUP, LED_PAD, LED_BUTTON, LED_ALL = 13, 0, 1, 2, 127
LED_OFF, LED_LIT, LED_GLOW, LED_MID, LED_FREE = 0, 1, 2, 3, 127   # (MID: the SMK-37 Pro only)
# the SMK-37 Pro's LEDs by hardware id (LED_GROUP's index; firmware/hal/smk_input.h SMK_LEDC)
SMK_LEDS = ["KNOB BANK", "FADER BANK", "<", ">", "OCTAVE-", "OCTAVE+", "ARP", "NOTE REPEAT", "SCALE", "CHORD",
            "GLOBE", "BT", "PATCH", "PARA", "FX", "SEQ", "SEQ PLAY", "SEQ REC", "SEQ PLAY RED"]


def led_args(group, index, value=LED_LIT, rgb=None):
    """sub 13's args: LED_GROUP / LED_BUTTON index (an SMK_LEDS name, a BUTTONS name, or a number) and value;
    LED_PAD index 0..15 with rgb (0..127 each; value LED_LIT) or value LED_OFF / LED_FREE"""
    if isinstance(index, str):
        index = SMK_LEDS.index(index) if group == LED_GROUP else BUTTONS.index(index)
    a = bytes([group & 127, index & 127, value & 127])
    if group == LED_PAD and value == LED_LIT:
        r, g, b = rgb or (127, 127, 127)
        a += bytes([r & 127, g & 127, b & 127])
    return a


def led_req(group, index, value=LED_LIT, rgb=None):
    """the whole TEST LED request: target.test(LED, led_args(...)) sends the same"""
    return test_req(LED, led_args(group, index, value, rgb))


def led_all_req(dark=False):
    """ALL: dark=True every LED and pad off (the overrides after it on a dark panel); False every override let go"""
    return test_req(LED, bytes([LED_ALL, 1 if dark else 0, 0]))


def parse_test(f):
    body = f[5:-1]
    return body[0], body[1], bytes(body[2:])          # sub, rc, data


def parse_marks(data, info=None):
    n, out = data[0] & 31, []                          # (bit 6: marks dropped since the last read, the ring full)
    if info is not None:
        info["lost"] = bool(data[0] & 64)
    for i in range(n):
        o = 1 + 8 * i                                  # (draft 2: the code in 2 bytes, CC n / NOTE 128+n / PC 256+n)
        out.append({"type": MARK_TYPES.get(data[o], data[o]), "code": data[o + 1] | data[o + 2] << 7,
                    "t_us": r35(data, o + 3)})
    return out


def parse_state(data):
    show, song, part, playing, level, page = data[:6]
    rest = data[6:]
    z1 = rest.index(0)
    title = rest[:z1].decode("ascii", "replace")
    rest = rest[z1 + 1:]
    z2 = rest.index(0)
    msg = rest[:z2].decode("ascii", "replace")
    rest = rest[z2 + 1:]
    d = {"show": show, "song": song, "part": part, "playing": playing, "level": level, "page": page,
         "title": title, "message": msg}
    if len(rest) >= 2 + 50 + 4 + 25:                   # (draft 2: codes in 2 bytes, then the channels)
        d["rctl"], d["rmode"] = rest[0], rest[1]
        d["rcodes"] = [rest[2 + 2 * i] | rest[3 + 2 * i] << 7 for i in range(25)]
        d["play"], d["pedal"], d["multi"], d["pc_on"] = rest[52], rest[53], rest[54], rest[55]
        d["rch"] = list(rest[56:81])
        smk = rest[81:]
        if len(smk) >= 1 + len(SMK_STATE) and smk[0] == ord("S"):   # (the SMK-37's block)
            d["smk"] = dict(zip(SMK_STATE, smk[1:1 + len(SMK_STATE)]))
    return d


BK_PUT = 36


def pack7(data):
    out = bytearray()
    for i in range(0, len(data), 7):
        chunk = data[i:i + 7]
        out.append(sum(((b >> 7) & 1) << k for k, b in enumerate(chunk)))
        out += bytes(b & 127 for b in chunk)
    return bytes(out)


def parse_bk_put(f):
    body = f[5:-1]
    return body[0], body[1], body[2]                    # op, id, rc
