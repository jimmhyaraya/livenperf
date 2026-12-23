#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Yei Edition en una SMK-37: carga y notas perdidas con 8 notas en cada preset de los sintes.

  medicion_yei.py --serie /dev/cu.usbmodemXXXX [--puerto TEXTO] [--saltar N] [--salida medicion-yei]
  medicion_yei.py --serie ... --segunda medicion-yei.csv    los 3 mas pesados de cada sinte de esa tabla, mas los sospechosos,
                                                 en POLY con efectos a tope e INSERT PHASR, y ademas con arpegio
  medicion_yei.py --lee --serie ...         solo lee: INFO y status; no suena ni cambia nada

La Yei no contesta STATS (96): los contadores salen de la consola USB, y de ella solo se usa la orden "status".
SUENA y cambia el sonido vivo de la parte elegida; no escribe presets. El equipo si guarda solo su ultimo estado.
cpu es la carga promedio al final del acorde. pico_max es el maximo desde el encendido (el equipo no lo borra): vale para
el preset que lo sube. FALLA: audio_late, voices_shed o un reinicio. given_up se informa aparte."""
import argparse
import csv
import sys
import time

import mido
import serial

MOTORES = [13, 14, 15, 7, 16, 2, 17, 10, 20, 12, 19]      # (engines.c ENGINE_ORDER con FELUCCA_JUNO)
MOTOR_BATERIA = 10
MITAD_US = 128 * 1e6 / 44100                              # (core.h HALF_FRAMES)
OCHO = [48, 52, 55, 59, 62, 65, 69, 72]
BATERIA = [36, 38, 42, 46, 49, 45, 39, 56]
P = {"AMODE": 17, "CHOR": 34, "DLY": 35, "REV": 36, "VOICE": 37, "ITYPE": 96, "IMIX": 100, "E0": 103}   # (core.h 0.6.6)
SOSPECHOSOS = {14: (3, 7, 13), 20: (33, 49), 12: (25, 33), 13: (21, 29), 16: (13, 16), 19: (14,), 17: (12, 1), 15: (12, 1)}
CUENTA = ("audio_late", "voices_shed", "voices_given_up")


class Yei:
    def __init__(self, puerto, serie, canal):
        self.ch = canal - 1
        ins = [n for n in mido.get_input_names() if puerto.lower() in n.lower()]
        outs = [n for n in mido.get_output_names() if puerto.lower() in n.lower()]
        if len(ins) != 1 or len(outs) != 1:
            sys.exit("Se esperaba un solo puerto con %r: %s / %s" % (puerto, mido.get_input_names(), mido.get_output_names()))
        self.i, self.o = mido.open_input(ins[0]), mido.open_output(outs[0])
        self.s = serial.Serial(serie, 115200, timeout=0.05)

    def pide(self, cmd, args=(), espera=1.0):
        for _ in range(3):
            for _m in self.i.iter_pending():
                pass
            self.o.send(mido.Message("sysex", data=[0x7D, 0x46, 0x4C, cmd, *args]))
            fin = time.monotonic() + espera
            while time.monotonic() < fin:
                for m in self.i.iter_pending():
                    if m.type == "sysex" and tuple(m.data[:4]) == (0x7D, 0x46, 0x4C, cmd):
                        return list(m.data[4:])
                time.sleep(0.003)
        raise SystemExit("Sin respuesta a la orden %d %s" % (cmd, list(args)))

    def status(self):
        for _ in range(3):
            self.s.reset_input_buffer()
            self.s.write(b"status\r")
            b, fin = b"", time.monotonic() + 1.5
            while time.monotonic() < fin:
                b += self.s.read(4096)
                if b"\nflash " in b and b.rstrip(b"> ").endswith(b"\n"):
                    break
            d = {}
            for x in b.decode("ascii", "replace").splitlines():
                k, _, v = x.strip().partition(" ")
                d[k] = int(v) if v.strip().lstrip("-").isdigit() else v.strip()
            if all(k in d for k in ("uptime_ms", "cpu_pct", "audio_max_us", *CUENTA)):
                return d
        raise SystemExit("La consola no contesto status: %r" % b[-200:])

    def carga(self, e, pr):
        self.calla()
        self.pide(8, [e, pr % 128])
        if pr >= 128:                                     # (PRESET lleva 7 bits: los de arriba, por Bank Select)
            self.banco(pr // 128, pr % 128)
        time.sleep(0.12)

    def pon(self, k, v=None):
        """el parametro k de la parte a v (None: su maximo); responde lo que quedo"""
        if v is None:
            d = self.pide(5, [0, P[k]])
            v = (d[5] | d[6] << 7) - 8192                 # (DESC: scope, id, fmt, min, max)
        a = self.pide(3, [0, P[k], (v + 8192) & 127, (v + 8192) >> 7])
        return (a[2] | a[3] << 7) - 8192

    def lee(self, k):
        a = self.pide(2, [0, P[k]])
        return (a[2] | a[3] << 7) - 8192

    def mide(self, e, pr, segundos, caso):
        antes = self.status()
        acorde = BATERIA if e == MOTOR_BATERIA else OCHO
        for n in acorde:
            self.nota(n, 100)
        time.sleep(segundos)
        s = self.status()
        for n in acorde:
            self.nota(n, 0)
        f = {"motor": s["engine"], "id": e, "n": pr, "preset": s["preset"], "caso": caso, "cpu": s["cpu_pct"],
             "pico_max": round(100 * s["audio_max_us"] / MITAD_US, 1),
             "sube_pico": int(s["audio_max_us"] > antes["audio_max_us"])}
        f.update({k: s[k] - antes[k] for k in CUENTA})
        f["reinicio"] = int(s["uptime_ms"] < antes["uptime_ms"])
        if f["audio_late"] or f["voices_shed"] or f["reinicio"]:
            print("FALLA", f, flush=True)
        return f

    def nota(self, n, v):
        self.o.send(mido.Message("note_on" if v else "note_off", channel=self.ch, note=n, velocity=v))

    def banco(self, b, pr):
        self.o.send(mido.Message("control_change", channel=self.ch, control=0, value=b))
        self.o.send(mido.Message("program_change", channel=self.ch, program=pr))
        time.sleep(0.2)

    def calla(self):
        self.o.send(mido.Message("control_change", channel=self.ch, control=0, value=0))
        for c in (123, 120):
            self.o.send(mido.Message("control_change", channel=self.ch, control=c, value=0))


def nombres(a):
    n, ns, x = 256 if a[0] == 13 else a[1], [], ""        # (J-106: 256, que en 7 bits llega como 0)
    for b in a[2:]:
        if len(ns) == n:
            break
        if b:
            x += chr(b)
        else:
            ns.append(x)
            x = ""
    return ns + ["?"] * (n - len(ns))                     # (un sinte con muchos presets no cabe entero en la respuesta)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--serie", required=True)
    p.add_argument("--puerto", default="LIVEnPERF")
    p.add_argument("--canal", type=int, default=1)
    p.add_argument("--lee", action="store_true")
    p.add_argument("--segunda", metavar="CSV")
    p.add_argument("--saltar", type=int, default=1, help="uno de cada N presets")
    p.add_argument("--toca", type=float, default=0.7, help="segundos por acorde")
    p.add_argument("--salida", default="medicion-yei")
    a = p.parse_args()
    y = Yei(a.puerto, a.serie, a.canal)
    info = y.pide(1)
    print("INFO", bytes(info[:info.index(0)]).decode())
    s0 = s = y.status()
    print("status", {k: s.get(k) for k in ("uptime_ms", "boots", "cpu_pct", "audio_max_us", *CUENTA, "engine", "preset")})
    if a.lee:
        return
    filas, guardados = [], {}
    try:
        if a.segunda:
            if info[info.index(0) + 5] != P["E0"]:
                sys.exit("Otra tabla de parametros: P_E0 = %d" % info[info.index(0) + 5])
            guardados = {k: y.lee(k) for k in ("AMODE", "ITYPE", "IMIX")}
            with open(a.segunda) as h:
                t = list(csv.DictReader(h))
            for e in MOTORES:
                x = sorted((f for f in t if int(f["id"]) == e), key=lambda f: -int(f["cpu"]))[:3]
                lista = sorted({int(f["n"]) for f in x} | {n - 1 for n in SOSPECHOSOS.get(e, ())})
                for pr in lista:
                    for caso in ("poly+fx", "poly+fx+arp"):
                        y.carga(e, pr)
                        for k in ("CHOR", "DLY", "REV", "IMIX"):
                            y.pon(k)
                        y.pon("ITYPE", 6)
                        y.pon("VOICE", 0)
                        y.pon("AMODE", int(caso.endswith("arp")))
                        filas.append(y.mide(e, pr, 1.5, caso))
                        f = filas[-1]
                        print("%-8s %-12s %-12s cpu %3d  late %d  shed %d  given_up %d" % (
                            f["motor"], f["preset"], caso, f["cpu"], *(f[k] for k in CUENTA)), flush=True)
        for e in () if a.segunda else MOTORES:
            for pr in range(0, len(nombres(y.pide(10, [e]))), a.saltar):
                y.carga(e, pr)
                filas.append(y.mide(e, pr, a.toca, "solo"))
            x = [f for f in filas if f["id"] == e]
            m = max(x, key=lambda f: f["cpu"])
            print("%-8s %3d presets  cpu max %3d %% (%s)  pico hasta aqui %5.1f %%  late %d  shed %d  given_up %d" % (
                x[-1]["motor"], len(x), m["cpu"], m["preset"], x[-1]["pico_max"],
                *(sum(f[k] for f in x) for k in CUENTA)), flush=True)
    finally:
        for n in set(OCHO + BATERIA):
            y.nota(n, 0)
        y.calla()
        for k, v in guardados.items():
            y.pon(k, v)
        if guardados:
            y.carga(13, 0)
        if filas:
            with open(a.salida + ".csv", "w", newline="") as h:
                w = csv.DictWriter(h, filas[0].keys())
                w.writeheader()
                w.writerows(filas)
    s = y.status()
    print("TOTAL %d presets  late %d  shed %d  given_up %d  reinicios %d" % (
        len(filas), *(s[k] - s0[k] for k in CUENTA), sum(f["reinicio"] for f in filas)))


if __name__ == "__main__":
    main()
