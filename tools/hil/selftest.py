#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The runner tested without an FM-1: the audio analyser on made-up audio, and the FM-1 target's own MIDI code (mido
messages, port matching, SysEx framing) against a simulated FM-1, the emulator behind fake mido ports. Then the
quick and full suites on it. Run before taking the runner to the unit: python3 tools/hil/selftest.py"""
import os
import sys
import types

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import audio  # noqa: E402
import hil  # noqa: E402
import targets  # noqa: E402


def fake_mido(emu):
    """mido's API as FM1Target uses it, the emulator answering"""
    m = types.ModuleType("mido")
    pend = []

    class Message:
        def __init__(self, type, data=None, bytes_=None):
            self.type, self.data, self.bytes_ = type, data, bytes_

        @staticmethod
        def from_bytes(b):
            return Message("short", bytes_=list(b))

    class In:
        def poll(self):
            return pend.pop(0) if pend else None

        def iter_pending(self):
            while pend:
                yield pend.pop(0)

        def close(self):
            pass

    class Out:
        def send(self, msg):
            if msg.type == "sysex":
                r = emu._call({"op": "sysex", "data": [0xF0] + list(msg.data) + [0xF7]})
                emu.wait(20)
                for f in r["out"]:
                    pend.append(Message("sysex", data=f[1:-1]))
            else:
                st, d1, d2 = msg.bytes_
                emu.midi(st, d1, d2)

        def close(self):
            pass

    m.Message = Message
    m.get_input_names = lambda: ["IAC Driver Bus 1", "FM-1 MIDI 1"]
    m.get_output_names = lambda: ["IAC Driver Bus 1", "FM-1 MIDI 1"]
    m.open_input = lambda n: In()
    m.open_output = lambda n: Out()
    return m


def main():
    ok, a, b = audio.self_test()
    print("audio analyser: %s (a 6 ms hole found at %s s, a spike among %d clicks)" % (
        "ok" if ok else "FAILED", b["gaps"], len(b["clicks"])))
    emu = targets.EmuTarget()
    emu._call({"op": "fixture"})
    emu.wait(500)
    sys.modules["mido"] = fake_mido(emu)
    real_wait = targets.FM1Target.wait
    targets.FM1Target.wait = lambda self, ms: emu.wait(ms)     # (the emulator's time, not the wall's)
    targets.FM1Target.record = lambda self, ms: None
    t = targets.FM1Target()
    print("port picked: %s (the other MIDI port left alone)" % t.port_name)
    orig = targets.FM1Target.__init__
    targets.FM1Target.__init__ = lambda self, port=None, audio_device=None: orig(self, port, audio_device)
    lim = "/tmp/hil-selftest-limits.json"
    with open(lim, "w") as f:
        f.write('{"stack_min": 0}')                     # (the emulator has no stack to measure)
    rc = hil.main(["--target", "fm1", "--no-audio", "--limits", lim, "--out", "/tmp/hil-selftest", "--ref-wasm", os.path.join(targets.ROOT, "docs", "emu", "livenperf.wasm"), "--suite",
                   "identity,backup,health,remote_play,show_parts,show_load,test_unlock,keylat,screens"])   # (no watchdog)
    targets.FM1Target.wait = real_wait
    emu.close()
    print("selftest: %s" % ("ok" if ok and rc == 0 else "FAILED"))
    return 0 if ok and rc == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
