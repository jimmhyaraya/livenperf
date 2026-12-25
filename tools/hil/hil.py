#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""LIVEnPERF hardware tests: run a suite on an FM-1 over USB, or on the emulator, and write a report.

  python3 tools/hil/hil.py                       the quick suite on the FM-1 (read only + PLAY / STOP)
  python3 tools/hil/hil.py --suite full          + SHOW, parts, load; on a test build latency, screens, watchdog
  python3 tools/hil/hil.py --suite soak --minutes 240
  python3 tools/hil/hil.py --suite install --model elite --packages NEW.fwsc OLD.fwsc
  python3 tools/hil/hil.py --model pro --suite smk      the SMK-37's own (pads, faders, latency); --model elite
  python3 tools/hil/hil.py --target emu --fixture --suite full      the same against docs/emu/livenperf.wasm
  python3 tools/hil/hil.py --list

Every run first saves the unit's objects (backup/) and writes report.txt and report.json in tools/hil/out/<time>/.
Exit code: 0 all passed (or skipped / warned), 1 a test failed, 2 the FM-1 or the emulator was not reached."""
import argparse
import json
import os
import sys
import time
import traceback

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lnp_proto as P  # noqa: E402
import suites  # noqa: E402
import targets  # noqa: E402


class Ctx:
    def ask(self, q):
        """a person's yes / no (None: no answer, no terminal)"""
        try:
            a = input(q).strip().lower()
        except EOFError:
            return None
        return True if a[:1] in ("y", "s") else False if a[:1] == "n" else None


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--target", choices=["fm1", "emu"], default="fm1")
    ap.add_argument("--suite", default="quick", help="quick, full, install, soak, or test names joined by commas")
    ap.add_argument("--port", help="the FM-1's MIDI port (part of its name)")
    ap.add_argument("--audio-device", type=int, help="the FM-1's USB audio input (sounddevice index)")
    ap.add_argument("--no-audio", action="store_true", help="do not capture the audio")
    ap.add_argument("--minutes", type=float, default=60, help="soak: how long")
    ap.add_argument("--play", type=float, default=0, help="keylat_play: seconds a person plays the keys (0: skipped)")
    ap.add_argument("--look", action="store_true", help="a person at the unit answers what they see (smk_leds)")
    ap.add_argument("--model", choices=["fm1", "pro", "elite"],
                    help="the device in your hands, from its label (an SMK-37 Elite may report a Pro); in the report, "
                         "and install's --model")
    ap.add_argument("--packages", nargs=2, metavar=("NEW", "OLD"), help="install: the two .fwsc")
    ap.add_argument("--old-wasm", help="install_emu: the emulator of the version before (git show v0.4:docs/emu/livenperf.wasm)")
    ap.add_argument("--ref-wasm", help="screens on an FM-1: the emulator of the same version to compare with")
    ap.add_argument("--wasm", help="emu target: the emulator to run (default docs/emu/livenperf.wasm)")
    ap.add_argument("--fixture", action="store_true", help="emu target: a demo setlist written first (4 songs)")
    ap.add_argument("--limits", help="a JSON file of limits (suites.LIMITS)")
    ap.add_argument("--out", help="the report's folder")
    ap.add_argument("--list", action="store_true")
    a = ap.parse_args(argv)
    if a.list:
        for k, v in suites.SUITES.items():
            print("%-8s %s" % (k, ", ".join(v)))
        for k, (f, needs, doc) in suites.REGISTRY.items():
            print("  %-13s %-26s %s" % (k, ("needs " + "+".join(needs)) if needs else "", doc))
        return 0
    if a.limits:
        with open(a.limits) as f:
            suites.LIMITS.update(json.load(f))
    names = suites.SUITES.get(a.suite) or a.suite.split(",")
    for n in names:
        if n not in suites.REGISTRY:
            print("unknown test or suite: %s (--list)" % n)
            return 2
    c = Ctx()
    c.out = a.out or os.path.join(os.path.dirname(os.path.abspath(__file__)), "out", time.strftime("%Y%m%d-%H%M%S"))
    os.makedirs(c.out, exist_ok=True)
    c.audio, c.minutes, c.packages, c.old_wasm = not a.no_audio, a.minutes, a.packages, a.old_wasm
    c.play = a.play
    c.model = a.model
    c.backup, c.stats0, c.info, c.ref = {}, None, None, None
    try:
        c.t = targets.EmuTarget(wasm=a.wasm) if a.target == "emu" else targets.FM1Target(a.port, a.audio_device)
    except targets.TargetError as e:
        print("NOT REACHED: %s" % e)
        return 2
    if a.target == "emu" and a.fixture:
        c.t._call({"op": "fixture"})
        c.t.wait(500)
    if a.ref_wasm:
        c.ref = targets.EmuTarget(wasm=a.ref_wasm)
    r = c.t.test(0, b"LNPT")
    c.test_build = r is not None
    if c.test_build:
        c.t.test(1)
    have = {"test": c.test_build, "marks": c.test_build, "fm1": a.target == "fm1", "emu": a.target == "emu",
            "packages": bool(a.packages and a.model), "old_wasm": bool(a.old_wasm), "person": a.play > 0,
            "look": a.look}
    i0 = c.t.info()
    have["smk"] = bool(i0 and i0.get("board") == 1)      # (INFO's last byte: the SMK-37, Pro and Elite)
    c.smk = have["smk"]                                  # (2.0, DevOps: screens on a Pro compared with the FM-1's emulator)
    s0 = c.t.stats() if a.target == "fm1" else None
    c.device = "%s, port %s, flash 0x%06X" % ({"fm1": "FM-1", "pro": "SMK-37 Pro", "elite": "SMK-37 Elite"}.get(
        a.model, "model not given (--model)"), getattr(c.t, "port_name", "-"), (s0 or {}).get("flash_id", 0))
    if a.model and i0 and (a.model == "fm1") == have["smk"]:
        print("the unit reports the %s's board, --model says %s: check the unit" % ("SMK-37" if have["smk"] else "FM-1", a.model))
        return 2
    print("device: %s" % c.device)
    if a.target == "emu":
        have["marks"] = False                           # (the emulator has no MARKS ring)
    results = []
    print("LIVEnPERF hardware tests: %s on the %s -> %s" % (a.suite, c.t.kind, c.out))
    for n in names:
        f, needs, doc = suites.REGISTRY[n]
        miss = [x for x in needs if not have.get(x)]
        t0 = time.time()
        if miss:
            res = suites.SKIP("needs " + ", ".join(miss))
        else:
            try:
                res = f(c)
            except Exception as e:                      # (a test that breaks is a failure, the run goes on)
                res = suites.FAIL("error: %s" % e, trace=traceback.format_exc())
        results.append({"test": n, "doc": doc, "status": res.status, "summary": res.summary,
                        "seconds": round(time.time() - t0, 1), "metrics": res.metrics})
        print("  %-4s %-13s %s" % (res.status, n, res.summary))
    s1 = c.t.stats()
    c.t.close()
    if c.ref:
        c.ref.close()
    rep = {"when": time.strftime("%Y-%m-%d %H:%M:%S"), "target": c.t.kind, "suite": a.suite,
           "version": c.info and c.info["text"].split("\x00")[0], "test_build": c.test_build, "device": c.device,
           "limits": suites.LIMITS, "results": results, "stats_end": s1}
    with open(os.path.join(c.out, "report.json"), "w") as f:
        json.dump(rep, f, indent=1, default=str)
    with open(os.path.join(c.out, "report.txt"), "w") as f:
        f.write("LIVEnPERF hardware tests\n%s, %s, suite %s, %s%s\n" % (
            rep["when"], rep["target"], a.suite, rep["version"], " (test build)" if c.test_build else ""))
        f.write("device: %s\n\n" % c.device)
        for r in results:
            f.write("%-4s %-13s %s\n" % (r["status"], r["test"], r["summary"]))
        if s1:
            f.write("\nSTATS at the end: %s\n" % ", ".join("%s %s" % (k, v) for k, v in s1.items()))
    fails = sum(r["status"] == "FAIL" for r in results)
    print("%d passed, %d failed, %d warned, %d skipped. Report: %s" % (
        sum(r["status"] == "PASS" for r in results), fails, sum(r["status"] == "WARN" for r in results),
        sum(r["status"] == "SKIP" for r in results), os.path.join(c.out, "report.txt")))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
