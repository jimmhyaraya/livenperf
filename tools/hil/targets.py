# SPDX-License-Identifier: GPL-3.0-only
"""What the tests run on: the FM-1 over USB (MIDI with mido / python-rtmidi, audio with sounddevice), or the emulator
(docs/emu/livenperf.wasm through emu_bridge.mjs and node). Both answer the same SysEx; the suites only use this class's
methods, so a test written against the emulator runs unchanged on the unit."""
import base64
import json
import os
import re
import subprocess
import time

import lnp_proto as P

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
FS = 44100


class TargetError(Exception):
    pass


class Target:
    kind = "?"
    sim_time = False

    def sysex(self, req, cmd=None, timeout=1.0, match=None):
        """send one request, return the first reply to cmd that match(frame) accepts (None: no reply within timeout)"""
        raise NotImplementedError

    def midi(self, st, d1, d2):
        raise NotImplementedError

    def wait(self, ms):
        raise NotImplementedError

    def record(self, ms):
        """the audio out for ms milliseconds: a numpy int16 array (n, 2), or None when it cannot be captured"""
        return None

    def close(self):
        pass

    # ---- helpers on top
    def info(self):
        f = self.sysex(P.frame(P.INFO), P.INFO)
        return P.parse_info(f) if f else None

    def stats(self, clear=False):
        f = self.sysex(P.frame(P.STATS_CLR if clear else P.STATS), P.STATS_CLR if clear else P.STATS)
        return P.parse_stats(f) if f else None

    def bk_list(self):
        f = self.sysex(P.frame(P.BK_LIST), P.BK_LIST, timeout=3.0)
        return P.parse_bk_list(f) if f else (None, [])

    def bk_read(self, it):
        data = bytearray()
        for off in range(0, it["len"], 256):
            c = min(256, it["len"] - off)
            # (1.4.5, DevOps: a DAW echoing the port) only the reply to this object and offset, not an echo's
            f = self.sysex(P.bk_get_req(it["id"], off, c), P.BK_GET, timeout=2.0,
                           match=lambda g, o=off: P.parse_bk_get(g)[0] == it["id"] and P.parse_bk_get(g)[2] == o)
            if not f:
                raise TargetError("BK_GET %d: no reply" % it["id"])
            _, rc, _, d = P.parse_bk_get(f)
            if rc:
                raise TargetError("BK_GET %d rc %d" % (it["id"], rc))
            data += d
        if P.crc32(data) != it["crc"]:
            raise TargetError("BK_GET %d: CRC" % it["id"])
        return bytes(data)

    def bk_write(self, obj, data):
        """BK_PUT begin / data / commit: the commit's rc (0 written; 3 playing, 6 SHOW, 2 refused, 5 no begin)"""
        f = self.sysex(P.frame(P.BK_PUT, bytes([0, obj]) + P.u35(len(data)) + P.u35(P.crc32(data))), P.BK_PUT, 2.0)
        if not f or P.parse_bk_put(f)[2]:
            return P.parse_bk_put(f)[2] if f else 99
        for off in range(0, len(data), 256):
            c = data[off:off + 256]
            f = self.sysex(P.frame(P.BK_PUT, bytes([1, obj]) + P.u35(off) + P.pack7(c)), P.BK_PUT, 2.0)
            if not f or P.parse_bk_put(f)[2]:
                return P.parse_bk_put(f)[2] if f else 98
        f = self.sysex(P.frame(P.BK_PUT, bytes([2, obj])), P.BK_PUT, 5.0)
        return P.parse_bk_put(f)[2] if f else 97

    def test(self, sub, args=b"", timeout=0.5):
        f = self.sysex(P.test_req(sub, args), P.TEST, timeout)
        if not f:
            return None
        s, rc, data = P.parse_test(f)
        return rc, data

    def led(self, group, index, value=P.LED_LIT, rgb=None):
        """TEST sub 13 LED (LNP_TEST builds): one LED / pad shown as asked, nothing of the unit changed; the rc"""
        r = self.test(P.LED, P.led_args(group, index, value, rgb))
        return r[0] if r else None

    def led_all(self, dark=False):
        """TEST sub 13 ALL: dark=True every LED and pad off under the overrides; False every override let go"""
        r = self.test(P.LED, bytes([P.LED_ALL, 1 if dark else 0, 0]))
        return r[0] if r else None

    def remote_button(self, name, hold_ms=80):
        k = P.BUTTONS.index(name)
        self.midi(0xB0, P.REMOTE_BTN_CC0 + k, 127)
        self.wait(hold_ms)
        self.midi(0xB0, P.REMOTE_BTN_CC0 + k, 0)
        self.wait(60)


class EmuTarget(Target):
    kind = "emulator"
    sim_time = True

    def __init__(self, wasm=None, nor=None, node="node"):
        self.wasm = wasm or os.path.join(ROOT, "docs", "emu", "livenperf.wasm")
        self.p = subprocess.Popen([node, os.path.join(os.path.dirname(__file__), "emu_bridge.mjs")],
                                  stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, bufsize=1)
        r = self._call({"op": "boot", "wasm": self.wasm, "nor": nor})
        self.draw_crc = bool(r.get("draw_crc"))
        self.wait(3000)                                   # (the boot)

    def _call(self, m):
        self.p.stdin.write(json.dumps(m) + "\n")
        self.p.stdin.flush()
        line = self.p.stdout.readline()
        if not line:
            raise TargetError("the emulator bridge stopped")
        r = json.loads(line)
        if not r.get("ok"):
            raise TargetError(r.get("err", "bridge error"))
        return r

    def sysex(self, req, cmd=None, timeout=1.0, match=None):
        r = self._call({"op": "sysex", "data": list(req)})
        self.wait(20)
        for f in r["out"]:
            if (cmd is None or P.is_reply(f, cmd)) and (match is None or match(bytes(f))):
                return bytes(f)
        return None

    def midi(self, st, d1, d2):
        self._call({"op": "midi", "st": st, "d1": d1, "d2": d2})
        self.wait(2)

    def wait(self, ms):
        self._call({"op": "run", "ms": ms, "audio": 0})

    def record(self, ms):
        import numpy as np
        r = self._call({"op": "run", "ms": ms, "audio": 1})
        return np.frombuffer(base64.b64decode(r["pcm"]), dtype=np.int16).reshape(-1, 2)

    def nor(self):
        return self._call({"op": "nor"})["nor"]

    def close(self):
        try:
            self.p.stdin.write(json.dumps({"op": "quit"}) + "\n")
            self.p.stdin.flush()
            self.p.wait(5)
        except Exception:
            self.p.kill()


PORT_RE = re.compile(r"fm-1|livenperf|felucca|sloop|smk", re.I)     # never probe other gear


class FM1Target(Target):
    kind = "FM-1"

    def __init__(self, port=None, audio_device=None):
        try:
            import mido
        except ImportError:
            raise TargetError("needs mido and python-rtmidi: pip3 install -r tools/hil/requirements.txt")
        self.mido = mido
        ins, outs = mido.get_input_names(), mido.get_output_names()
        pick = (lambda names: [n for n in names if (port.lower() in n.lower() if port else PORT_RE.search(n))])
        i, o = pick(ins), pick(outs)
        if not i or not o:
            raise TargetError("FM-1 not found. MIDI inputs: %s; outputs: %s" % (ins, outs))
        self.inp, self.out = mido.open_input(i[0]), mido.open_output(o[0])
        self.port_name = o[0]
        self.audio_device = audio_device
        time.sleep(0.3)
        for _ in self.inp.iter_pending():
            pass

    def sysex(self, req, cmd=None, timeout=1.0, match=None):
        for _ in self.inp.iter_pending():
            pass
        self.out.send(self.mido.Message("sysex", data=list(req[1:-1])))
        end = time.time() + timeout
        while time.time() < end:
            m = self.inp.poll()
            if m is None:
                time.sleep(0.002)
                continue
            if m.type != "sysex":
                continue
            f = bytes([0xF0] + list(m.data) + [0xF7])
            if (cmd is None or P.is_reply(f, cmd)) and (match is None or match(f)):
                return f
        return None

    def midi(self, st, d1, d2):
        self.out.send(self.mido.Message.from_bytes([st, d1, d2]))

    def wait(self, ms):
        time.sleep(ms / 1000.0)

    def record(self, ms):
        try:
            import sounddevice as sd
        except ImportError:
            return None
        dev = self.audio_device
        if dev is None:
            for k, d in enumerate(sd.query_devices()):
                if d["max_input_channels"] >= 2 and PORT_RE.search(d["name"]):
                    dev = k
                    break
        if dev is None:
            return None
        a = sd.rec(int(ms * FS / 1000), samplerate=FS, channels=2, dtype="int16", device=dev)
        sd.wait()
        return a

    def reopen(self, wait_s=40):
        """after an install or a reset: the ports come back with the unit"""
        self.close()
        end = time.time() + wait_s
        while time.time() < end:
            time.sleep(1)
            try:
                self.__init__(audio_device=self.audio_device)
                if self.info():
                    return True
            except TargetError:
                pass
        return False

    def close(self):
        for p in ("inp", "out"):
            try:
                getattr(self, p).close()
            except Exception:
                pass
