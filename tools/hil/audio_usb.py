#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Jimmhy Araya
"""Where the USB audio's cost lies: claude/v262-usb-medida's switches (STATS_CLR n), with cargas.py's "8 notes struck":
REED KEYS (J-106), the notes 48 52 55 59 62 65 69 72 struck every 700 ms at velocity 100, the live song's drums playing.

  audio_usb.py --jim-dijo-si --salida usb-elite [--pasadas 3] [--segundos 60]      about 25 minutes, only that build
  audio_usb.py --jim-dijo-si --eventos --salida ev-elite    about 20 minutes, only ee3086c5's build: where "events" goes
  audio_usb.py --emulador livenperf.wasm --segundos 5 --pasadas 1                   tries the script

R0 not recorded; R1 recorded; R2 recorded, no service in the render; R3 recorded, no copy; R4 both; D0 not recorded and no
drums; D1 the same with them (as R0). --eventos: D0, D1, H0 and H1 (HARD STAB), S0 and S1 (nothing struck), not recorded. The cases go round in each pass, each time starting at another one.
It SOUNDS and changes the live sound; it stores nothing, and what it records is thrown away. At 44.1 kHz: it asks the
computer for it and stops if it does not get it. At the end of every pass the switches are 0 again, and it checks it."""
import argparse
import csv
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import cargas as C  # noqa: E402
import lnp_proto as P  # noqa: E402
from targets import FS, PORT_RE, EmuTarget, FM1Target, TargetError  # noqa: E402

#        recorded, switches, drums
CASOS = {"R0": (0, 0, 1), "R1": (1, 0, 1), "R2": (1, 1, 1), "R3": (1, 2, 1), "R4": (1, 3, 1), "D0": (0, 0, 0), "D1": (0, 0, 1)}
EVENTOS = {"D0": (0, 0, 0), "D1": (0, 0, 1), "H0": (0, 0, 0), "H1": (0, 0, 1), "S0": (0, 0, 0), "S1": (0, 0, 1)}
SON = {"H": "HARD STAB", "S": None}
MIRA = ("events", "ev_head", "ev_seq", "uac", "tap", "t5_in", "t5_half", "wait", "drums", "units0", "block")


class Usb(C.Cargas):
    emu, casos = False, CASOS

    def usb(self, on):
        """as cargas.py's, the keyboard's own rate set to 44.1 kHz and looked at"""
        if self.rec:
            self.rec.stop()
            self.rec.close()
            self.rec = None
        if not on or self.emu:
            return
        import sounddevice as sd
        dev = [k for k, d in enumerate(sd.query_devices()) if d["max_input_channels"] >= 2 and PORT_RE.search(d["name"])]
        if not dev:
            raise TargetError("no USB audio input")
        mac = {"extra_settings": sd.CoreAudioSettings(change_device_parameters=True)} if sys.platform == "darwin" else {}
        self.rec = sd.InputStream(device=dev[0], channels=2, dtype="int16", samplerate=FS, callback=lambda *a: None, **mac)
        self.rec.start()
        self.t.wait(1000)
        if sys.platform == "darwin":
            import subprocess
            x = subprocess.run(["system_profiler", "SPAudioDataType"], capture_output=True, text=True).stdout
            nombre, tasa = sd.query_devices(dev[0])["name"], None
            for ln in x[x.find(nombre):].splitlines():
                if "Current SampleRate" in ln:
                    tasa = int(ln.split(":")[1])
                    break
            if tasa != FS:
                raise TargetError("the keyboard records at %s, not %d: set it in Audio MIDI Setup" % (tasa, FS))

    def llaves(self, n):
        f = self.t.sysex(P.frame(P.STATS_CLR, bytes([n])), P.STATS_CLR)
        s = self.t.stats()
        if not f or not s or (s.get("usb_sw") != n and not self.emu):
            raise TargetError("switches: asked %d, %s" % (n, s and s.get("usb_sw", "this is not the measuring build")))

    def corre(self, pasadas, seg):
        orden = list(self.casos)
        try:
            for v in range(pasadas):
                for que in orden[v * 2 % len(orden):] + orden[:v * 2 % len(orden)]:
                    graba, sw, bateria = self.casos[que]
                    self.m.play(bool(bateria))
                    self.llaves(sw)
                    self.usb(graba)
                    self.golpes(que, "pass %d" % (v + 1), graba, seg * 1000, SON.get(que[0], "REED KEYS"))
                    self.usb(False)
                    s, f = self.t.stats(), self.filas[-1]
                    f.update(given_up=s.get("given_up"), c1_wait_q8=s.get("c1_wait_q8"), usb_sw=s.get("usb_sw"))
                    if self.casos is EVENTOS and "ev_seq" not in f and not self.emu:
                        raise TargetError("no EV_HEAD nor EV_SEQ in STATS: this is not ee3086c5's build")
                    w = (s.get("prof") or {}).get("wait")
                    f["wait_mean_us"] = round(w[0] / max(w[2], 1) / 24, 2) if w else None
                    print("%s %s  late %d  shed %d  given_up %s  peak %.1f  load %.1f  core 2 %.1f | %s" % (
                        que, f["caso"], f["late"], f["shed"], f["given_up"], f["pico"], f["carga"], f["c1"],
                        "  ".join("%s %.2f/%.1f" % (k, f[k], f[k + "_max"]) for k in MIRA if k in f)), flush=True)
                self.llaves(0)
        finally:
            self.usb(False)
            self.m.play(False)
            self.llaves(0)
            self.m.q.carga(14, 0)
        print("\ncase  shed          late          (each pass)")
        for que in self.casos:
            f = [x for x in self.filas if x["que"] == que]
            print("%-4s  %-12s  %s" % (que, " ".join(str(x["shed"]) for x in f), " ".join(str(x["late"]) for x in f)))
        b = [x["c1"] for x in self.filas if self.casos[x["que"]][2]]
        if b and not self.emu and sum(b) / len(b) < 10:
            print("CAREFUL: core 2 at %.1f %%: this song's drums hardly play; choose one with drums and do it again" % (sum(b) / len(b)))


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--jim-dijo-si", action="store_true")
    a.add_argument("--emulador")
    a.add_argument("--port")
    a.add_argument("--canal", type=int, default=1)
    a.add_argument("--eventos", action="store_true")
    a.add_argument("--pasadas", type=int, default=3)
    a.add_argument("--segundos", type=int, default=60)
    a.add_argument("--salida", default="audio-usb")
    o = a.parse_args()
    if not (o.emulador or o.jim_dijo_si):
        a.error("--emulador FILE or --jim-dijo-si")
    t = EmuTarget(o.emulador) if o.emulador else FM1Target(o.port)
    print("INFO", t.info()["text"])
    c = Usb(t, o.canal, 1)
    c.emu = bool(o.emulador)
    c.casos = EVENTOS if o.eventos else CASOS
    try:
        c.corre(o.pasadas, o.segundos)
        s = t.stats()
        print("crashes %s  c1_gave_up %s  boots %s  switches %s" % tuple(s.get(k, "?") for k in ("crashes", "c1_gave_up", "boots", "usb_sw")))
    finally:
        if c.filas:
            with open(o.salida + ".csv", "w", newline="") as h:
                w = csv.DictWriter(h, fieldnames=list(c.filas[-1] if len(c.filas) == 1 else c.filas[0]))
                w.writeheader()
                w.writerows(c.filas)
        c.m.filas = []
        c.m.cierra()


if __name__ == "__main__":
    main()
