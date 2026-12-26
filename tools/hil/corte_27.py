#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Jimmhy Araya
"""LIVEnPERF 2.7: what the overload's cut (audio.c SHED_PCT) protects, for two builds that differ in it (QA 2026-12-26).

  corte_27.py --jim-dijo-si --salida corte-92 [--bloques 5] [--minutos 10] [--sin-usb]        about 17 minutes
  corte_27.py --emulador livenperf.wasm --bloques 1 --minutos 0.2                              tries the script

jumps    three parts of OPEN SWEEP held with the drums, the first one's chord let go and eight notes struck, 20 times a block
sounds   the drums and eight notes held, the sound changed under them (RAIN PLUCK, E-PIANO), 20 times a block
hold     RAIN PLUCK, the drums, KILL MID held 3 s of every 4, the chord struck again every 12 s: --minutos, half of them with
         the USB audio being recorded (thrown away). Meanwhile STATS is asked for again and again: how long the answer takes
rec      the USB audio's recording started twenty times, each measured alone, under eight notes, the drums and KILL MID
rates    the hold not recorded, recorded at 48 kHz and at 44.1, in turns (only with --solo rates)
switches a measuring build's switches in turns, with the same hold (only with --solo switches; --llaves)
six      J-106's three heaviest, six notes with NOTES at MAX and the drums: plain and with KILL MID, not recorded and at 44.1
         (only with --solo six): may NORMAL let six sound?
normal   four notes, five sounds, the drums, no PUNCH: not recorded, at 48 kHz and at 44.1 (only with --solo normal)
A case fails with late halves in 2 or more of its 5 blocks. It SOUNDS and changes the live sound; it stores no song and no
preset. MULTI is switched on for the jumps through object 40, put back at the end as medicion_26.py does, and compared."""
import argparse
import os
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lnp_proto as P  # noqa: E402
from cpu_motores import BLOQUE_US, CC_EFECTO, CC_PUNCH, NFX, v14  # noqa: E402
from medicion_26 import OCHO, P_MUTE, PARTES, PUNCH, TRACK_PARAM  # noqa: E402
from modos_27 import Modos  # noqa: E402
from targets import FS, PORT_RE, EmuTarget, FM1Target, TargetError  # noqa: E402


def defectos(x):
    """a recording's faults, x = int16 (frames, 2): frames held (the ring ran dry: 6 or more alike, not silence), pieces of 16
    frames heard again within 4096 (a block sent twice) and jumps (a second difference over 12000). A drum has jumps too:
    compare them with the same case copied by core 0. Nothing of the sound is kept"""
    import numpy as np
    if len(x) < 64:
        return "too short"
    y = x.view(np.uint32).ravel() if x.flags["C_CONTIGUOUS"] else np.ascontiguousarray(x).view(np.uint32).ravel()
    igual = (y[1:] == y[:-1]) & (y[1:] != 0)
    igual &= np.abs(x[1:].astype(np.int32)).max(axis=1) > 8
    quietos = int(np.count_nonzero(np.convolve(igual.astype(np.int32), np.ones(5, np.int32), "valid") == 5))
    n, h = len(y) - 15, np.zeros(len(y) - 15, np.uint64)
    for k in range(16):
        h = h * np.uint64(0x9E3779B97F4A7C15) + y[k:k + n].astype(np.uint64) + np.uint64(1)
    fuerte = np.convolve((np.abs(x.astype(np.int32)).max(axis=1) > 64).astype(np.int32), np.ones(16, np.int32), "valid") >= 12
    i = np.flatnonzero(fuerte)
    o = i[np.argsort(h[i], kind="stable")]
    par = (h[o[1:]] == h[o[:-1]]) & (o[1:] - o[:-1] <= 4096)
    otra = np.unique(o[1:][par] // 64)
    d = np.abs(np.diff(x.astype(np.int32), 2, axis=0)).max(axis=1)
    return "held %d  repeated %d  jumps %d (the largest %d)" % (quietos, len(otra), int(np.count_nonzero(d > 12000)), int(d.max()))


class Corte(Modos):
    def bloque(self, caso, k):
        s = self.t.stats()
        if s is None:
            raise TargetError("STATS does not answer")
        f = {"caso": caso, "bloque": k, "late": s["late"], "shed": s["shed"], "given_up": s["given_up"],
             "pico": round(100 * s["audio_max_us"] / BLOQUE_US, 1), "erases": s["erases"], "loop_ms": s["loop_max_ms"],
             "stack_c1": s["stack_c1"], **{k: round(s.get(k + "_q8", 0) / 2.56, 1) for k in ("c1_busy", "c1_wait")}}
        self.res.append(f)
        print("  ".join("%s %s" % x for x in f.items()), flush=True)
        if "prof" in s:                                   # (ticks, 24 a us: sum / longest / count)
            print("   prof " + "  ".join("%s %d/%d/%d" % (k, *v) for k, v in s["prof"].items()), flush=True)

    def saltos(self, n):
        t, m = self.t, self.m
        if not m.multi():
            return
        x = m.busca("OPEN SWEEP", 28)
        m.play(True)
        for k in range(3):
            m.parte(k)
            t.wait(300)
            if not m.q.carga(*x):
                raise TargetError("part %d: no OPEN SWEEP" % (k + 1))
            m.q.pide(TRACK_PARAM, bytes([k, P_MUTE]) + v14(0))   # (a muted part would leave the load at half)
        t.wait(1500)
        for b in range(n):
            t.stats(clear=True)
            for k in range(3):
                m.notas(PARTES[k], 100, k)
            t.wait(500)
            for i in range(20):
                a, z = (PARTES[0], OCHO) if i % 2 == 0 else (OCHO, PARTES[0])
                m.notas(a, 0, 0)
                t.wait(30)
                m.notas(z, 110, 0)
                t.wait(300)
            self.bloque("jumps", b + 1)
            for k in range(3):
                m.notas(PARTES[k], 0, k)
            m.notas(OCHO, 0, 0)
            t.wait(1500)
        m.play(False)
        m.parte(0)
        t.wait(300)

    def sonidos_apretados(self, n):
        t, m = self.t, self.m
        s = [m.busca("RAIN PLUCK", 14), m.busca("E-PIANO", 27)]
        m.play(True)
        for b in range(n):
            m.q.carga(*s[0])
            t.wait(1000)
            t.stats(clear=True)
            for i in range(20):
                m.notas(OCHO, 100)
                t.wait(300)
                m.q.carga(*s[(i + 1) % 2])                 # (under the held notes)
                t.wait(200)
                m.notas(OCHO, 0)
                t.wait(100)
            self.bloque("sounds", b + 1)
            t.wait(1500)

    tasa, las_tasas = 0, (0, 48000, 44100)

    def tasa_real(self, nombre):
        """the keyboard's own rate (at 48 kHz it resamples, in the audio interrupt), whatever this program asked for"""
        if sys.platform != "darwin":
            return "?"
        x = subprocess.run(["system_profiler", "SPAudioDataType"], capture_output=True, text=True).stdout
        for ln in x[x.find(nombre):].splitlines():
            if "Current SampleRate" in ln:
                return ln.split(":")[1].strip()
        return "?"

    def usb(self, on):
        if self.rec:
            falta = 100 - 100 * self.muestras / ((self.tasa or FS) * (time.monotonic() - self.desde))
            print("USB audio: %d samples, %.1f %% missing%s" % (self.muestras, falta, "   NOT RECORDED" if falta > 5 else ""), flush=True)
            self.rec.stop()
            self.rec.close()
            self.rec = None
            if self.tasa and self.trozos:                 # (at the keyboard's own rate the samples come as they were sent)
                import numpy as np
                print("   recorded: " + defectos(np.concatenate(self.trozos)), flush=True)
            self.trozos = []
        if on:
            self.trozos = []
            import sounddevice as sd
            dev = [k for k, d in enumerate(sd.query_devices()) if d["max_input_channels"] >= 2 and PORT_RE.search(d["name"])]
            if not dev:
                raise TargetError("no USB audio input")
            self.huecos, self.muestras, self.desde = 0, 0, time.monotonic()

            def llega(datos, n, tiempo, estado):
                self.huecos += bool(estado)                # (an overflow told by the computer)
                self.muestras += n
                if self.tasa:
                    self.trozos.append(datos.copy())
            mac = {"extra_settings": sd.CoreAudioSettings(change_device_parameters=True)} if self.tasa and sys.platform == "darwin" else {}
            self.rec = sd.InputStream(device=dev[0], channels=2, dtype="int16", samplerate=self.tasa or FS, callback=llega, **mac)
            self.rec.start()
            print("USB audio: the keyboard sends %s Hz" % self.tasa_real(sd.query_devices(dev[0])["name"]), flush=True)
        self.t.wait(1000)

    def bateria_sola(self):
        """what the load starts from: with the drums alone core 1 is 13 to 16 % busy on the Pro; under it, no drums play"""
        t = self.t
        self.m.play(True)
        t.wait(1000)
        t.stats(clear=True)
        t.wait(2000)
        s = t.stats()
        print("drums alone: core 1 %.1f %% busy, peak %.1f" % (s.get("c1_busy_q8", 0) / 2.56, 100 * s["audio_max_us"] / BLOQUE_US), flush=True)

    def tasas(self, minutos, n):
        """not recorded, recorded at 48 and at 44.1 kHz, one after another in the same state: only these three compare"""
        for v in range(n):
            for tasa in self.las_tasas:
                self.tasa = tasa
                self.sostenido(minutos, bool(tasa), 1, "%d Hz" % tasa if tasa else "not recorded")

    def normales(self, minutos, n):
        """what is played: four notes every 700 ms with the drums and no PUNCH, a sound after another, not recorded and at each rate"""
        t, m = self.t, self.m
        sonidos = [(x, m.busca(*x)) for x in (("RAIN PLUCK", 14), ("REED KEYS", 14), ("HARD STAB", 14), ("E-PIANO", 27), ("OPEN SWEEP", 28))]
        sonidos = [x for x in sonidos if x[1]]
        m.play(True)
        for v in range(n):
            for tasa in self.las_tasas:
                self.tasa = tasa
                if tasa:
                    self.usb(True)
                try:
                    for (nombre, _), x in sonidos:
                        m.q.carga(*x)
                        t.wait(1000)
                        t.stats(clear=True)
                        for _ in range(max(1, round(minutos * 60 / .7 / len(sonidos)))):
                            m.notas(OCHO[:4], 100)
                            t.wait(500)
                            m.notas(OCHO[:4], 0)
                            t.wait(200)
                        self.bloque("normal, %s" % ("%d Hz" % tasa if tasa else "not recorded"), "%d %s" % (v + 1, nombre))
                finally:
                    m.notas(OCHO[:4], 0)
                    if tasa:
                        self.usb(False)

    def seis(self, minutos, n):
        """six notes of J-106 in MAX (NORMAL holds it to 5 on the SMK-37), --minutos / 10 each case; the mode found is put back"""
        t, m, modo, seis = self.t, self.m, self.lee(), OCHO[:6]
        m.play(False)                                      # (nothing is written while it plays: rc 3)
        t.wait(500)
        self.pone("MAX")
        self.bateria_sola()
        try:
            for v in range(n):
                for tasa in (0, 44100):
                    self.tasa = tasa
                    if tasa:
                        self.usb(True)
                    try:
                        for nombre in ("RAIN PLUCK", "REED KEYS", "HARD STAB"):
                            for punch in (0, 127):
                                m.q.carga(*m.busca(nombre, 14))
                                m.q.cc(CC_EFECTO, (PUNCH["KILL MID"] * 128 + NFX - 1) // NFX)
                                t.wait(1000)
                                t.stats(clear=True)
                                voces = 0
                                for _ in range(max(1, round(minutos * 60 / 4 / 6))):
                                    m.notas(seis, 110)
                                    m.q.cc(CC_PUNCH, punch)
                                    t.wait(2700)
                                    voces = max(voces, (t.stats() or {}).get("voices", 0))
                                    m.q.cc(CC_PUNCH, 0)
                                    t.wait(800)
                                    m.notas(seis, 0)
                                    t.wait(500)
                                self.bloque("six, %s, %s" % ("KILL MID" if punch else "plain", "%d Hz" % tasa if tasa else "not recorded"), "%d %s" % (v + 1, nombre))
                                print("   voices seen: %d" % voces, flush=True)
                    finally:
                        m.q.cc(CC_PUNCH, 0)
                        m.notas(seis, 0)
                        if tasa:
                            self.usb(False)
        finally:
            m.play(False)
            t.wait(500)
            self.pone(modo)
            m.play(True)

    def llaves(self, casos, minutos, n):
        """a measuring build's switches (llaves.py), in turns: 48:32 = recorded at 48 kHz with 32, 0:0 = not recorded with 0"""
        def pone(v):
            if self.t.sysex(P.frame(P.STATS_CLR, bytes([v])), P.STATS_CLR) is None:
                raise TargetError("STATS_CLR %d: no answer" % v)
            s = self.t.stats() or {}
            if s.get("usb_sw", v) != v:
                raise TargetError("switches: asked %d, %s" % (v, s["usb_sw"]))
        try:
            for _ in range(n):
                for c in casos.split(","):
                    khz, v = (int(x) for x in c.split(":"))
                    pone(v)
                    self.tasa = {0: 0, 44: 44100, 48: 48000}[khz]
                    self.sostenido(minutos, bool(khz), 1, "%s, switches %d" % ("%d kHz" % khz if khz else "not recorded", v))
        finally:
            pone(0)

    def sostenido(self, minutos, con_usb, n, nombre=None):
        t, m = self.t, self.m
        m.q.carga(*m.busca("RAIN PLUCK", 14))
        m.q.cc(CC_EFECTO, (PUNCH["KILL MID"] * 128 + NFX - 1) // NFX)
        m.play(True)
        if con_usb:
            self.usb(True)
        nombre, ida = nombre or ("hold, USB audio" if con_usb else "hold"), []
        try:
            for b in range(n):
                t.stats(clear=True)
                for v in range(max(1, round(minutos * 60 / n / 4))):
                    if v % 3 == 0:
                        m.notas(OCHO, 0)
                        t.wait(50)
                        m.notas(OCHO, 110)
                    m.q.cc(CC_PUNCH, 127)
                    for i in range(16):
                        if i == 12:
                            m.q.cc(CC_PUNCH, 0)
                        t0 = time.monotonic()
                        if t.stats() is None:
                            raise TargetError("STATS does not answer")
                        ida.append(1000 * (time.monotonic() - t0))
                        t.wait(max(0, 250 - ida[-1]))
                self.bloque(nombre, b + 1)
        finally:
            m.q.cc(CC_PUNCH, 0)
            m.notas(OCHO, 0)
            if con_usb:
                self.usb(False)
        ida.sort()
        print("%s: %d answers, median %.1f ms, 99 %% within %.1f, the longest %.1f%s" % (
            nombre, len(ida), ida[len(ida) // 2], ida[int(len(ida) * .99)], ida[-1],
            "; gaps the computer told: %d" % self.huecos if con_usb else ""), flush=True)

    def empieza_y_para(self, n, suave=False):
        """the recording started and stopped under eight held notes, the drums and KILL MID (the cut's limit may change with it)"""
        t, m = self.t, self.m
        notas, punch, caso = (OCHO[:4], 0, "rec starts, normal") if suave else (OCHO, 127, "rec starts")
        m.q.carga(*m.busca("RAIN PLUCK", 14))
        m.q.cc(CC_EFECTO, (PUNCH["KILL MID"] * 128 + NFX - 1) // NFX)
        m.play(True)
        try:
            for b in range(4 * n):                  # (each start by itself: the voices it takes and its late halves)
                m.notas(notas, 110)
                t.wait(300)
                m.q.cc(CC_PUNCH, punch)
                t.stats(clear=True)
                t.wait(500)
                antes = t.stats(clear=True) or {"audio_max_us": 0, "shed": 0}
                self.usb(True)
                self.bloque(caso, b + 1)
                print("   before: peak %.1f shed %d" % (100 * antes["audio_max_us"] / BLOQUE_US, antes["shed"]), flush=True)
                self.usb(False)
                m.q.cc(CC_PUNCH, 0)
                m.notas(notas, 0)
                t.wait(500)
            x = [f["shed"] for f in self.res if f["caso"] == caso]
            print("%s: %.1f voices taken a start, %d the most" % (caso, sum(x) / len(x), max(x)))
        finally:
            m.q.cc(CC_PUNCH, 0)
            m.notas(notas, 0)
            self.usb(False)

    def todo(self, bloques, minutos, usb, solo):
        self.res, self.rec, lista = [], None, self.lista()
        try:
            self.m.estado()
            self.bateria_sola()
            if "rates" in solo:
                self.tasas(minutos / 10, bloques)
            if "normal" in solo:
                self.normales(minutos / 10, bloques)
            if "six" in solo:
                self.seis(minutos / 10, bloques)
            if "switches" in solo:
                self.llaves(self.casos_llaves, self.minutos_llaves, bloques)
            if "sounds" in solo:
                self.sonidos_apretados(bloques)
            if "hold" in solo:
                self.sostenido(minutos / 2 if usb else minutos, False, bloques)
            if usb and "usb" in solo:
                self.sostenido(minutos / 2, True, bloques)
            if usb and "rec" in solo:
                self.empieza_y_para(bloques)
            if usb and "recn" in solo:                     # (four notes and no PUNCH: only with --solo recn)
                self.empieza_y_para(bloques, True)
            self.m.play(False)
            if "jumps" in solo:
                self.saltos(bloques)
        finally:
            if (self.t.stats() or {}).get("playing"):
                self.m.play(False)
            if self.m.obj40:                               # (MULTI off again, before the list is looked at)
                rc = self.t.bk_write(40, self.m.obj40)
                self.t.wait(1500)
                print("object 40 put back: rc %d" % rc)
                self.m.obj40 = None
                self.m.trabajo()
            self.repone_efecto(lista)
            self.m.cierra()
        for c in dict.fromkeys(f["caso"] for f in self.res):
            f = [x for x in self.res if x["caso"] == c]
            k = sum(x["late"] > 0 for x in f)
            print("%-16s late in %d of %d blocks (%d), shed %d, peak %.1f, loop %d ms%s" % (
                c, k, len(f), sum(x["late"] for x in f), sum(x["shed"] for x in f), max(x["pico"] for x in f),
                max(x["loop_ms"] for x in f), "   FAILS" if k >= 2 else ""))


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--jim-dijo-si", action="store_true")
    a.add_argument("--emulador")
    a.add_argument("--port")
    a.add_argument("--canal", type=int, default=1)
    a.add_argument("--bloques", type=int, default=5)
    a.add_argument("--minutos", type=float, default=10)
    a.add_argument("--llaves", default="48:0,48:32,48:12,48:8,0:0,0:12", help="with --solo switches: kHz:switches, a tenth of --minutos each")
    a.add_argument("--tasa", type=int, default=0, choices=(0, 44100, 48000), help="the keyboard's rate (0: as the computer has it)")
    a.add_argument("--tasas", default="0,48000,44100", help="rates and normal: 0 not recorded; 1c353105 and later offer 44100 alone until GLO > USB says 48")
    a.add_argument("--sin-usb", action="store_true")
    a.add_argument("--solo", default="sounds,hold,usb,rec,jumps", help="these cases alone")
    a.add_argument("--salida", default="corte-27")
    o = a.parse_args()
    if not o.emulador and not o.jim_dijo_si:
        raise SystemExit("it sounds and changes the live sound: --jim-dijo-si is missing")
    t = EmuTarget(o.emulador) if o.emulador else FM1Target(o.port)
    s = t.stats()
    if not s or s.get("playing") or s.get("show"):
        raise SystemExit("no answer, playing or in SHOW")
    c = Corte(t, o.canal, o.salida)
    c.tasa, c.casos_llaves, c.minutos_llaves = o.tasa, o.llaves, o.minutos / 10
    c.las_tasas = tuple(int(x) for x in o.tasas.split(","))
    c.todo(o.bloques, o.minutos, not o.sin_usb and not o.emulador, o.solo.split(","))


if __name__ == "__main__":
    main()
