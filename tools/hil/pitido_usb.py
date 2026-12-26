#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""El pitido de los audifonos que no sale por USB: en cual de tres situaciones aparece, a oido.

  pitido_usb.py --jim-dijo-si [--segundos 12] [--orden nada,datos,audio]
Cada tramo se anuncia con notas cortas: una para el primero, dos para el segundo, tres para el tercero. Despues, silencio:
  nada   los puertos MIDI y el audio USB cerrados
  datos  preguntas por SysEx sin parar (STATS y NAMES: no escriben nada)
  audio  la entrada de audio USB abierta, sin datos
Con audio abierto ademas mide lo que llega. Deja el equipo callado."""
import argparse
import time

import numpy as np

import lnp_proto as P
from cpu_motores import NAMES, Equipo
from targets import FM1Target


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--jim-dijo-si", action="store_true")
    a.add_argument("--port")
    a.add_argument("--segundos", type=int, default=12)
    a.add_argument("--orden", default="nada,datos,audio")
    a.add_argument("--preset", default="14:DRY PLUCK")
    o = a.parse_args()
    if not o.jim_dijo_si:
        raise SystemExit("va a sonar: falta --jim-dijo-si")
    t = FM1Target(o.port)
    q = Equipo(t, 1, 8)
    e, n = o.preset.split(":")
    nombres = {x: [s.strip().upper() for s in y] for x, y in q.motores() if y}
    q.carga(int(e), nombres[int(e)].index(n.upper()))
    for k, que in enumerate(o.orden.split(","), 1):
        if t is None:
            t = FM1Target(o.port)
        t.wait(800)
        for _ in range(k):
            t.midi(0x90, 72, 100)
            t.wait(180)
            t.midi(0x80, 72, 0)
            t.wait(320)
        t.wait(1000)
        print("%s  tramo %d: %s" % (time.strftime("%H:%M:%S", time.gmtime()), k, que), flush=True)
        if que == "nada":
            t.close()
            t = None
            time.sleep(o.segundos)
        elif que == "datos":
            fin, c = time.time() + o.segundos, 0
            while time.time() < fin:
                t.stats()
                t.sysex(P.frame(NAMES, bytes([c % 26])), NAMES)
                c += 1
            print("   %d pares de preguntas" % c)
        else:
            r = t.record(o.segundos * 1000)
            print("   audio USB: %s" % ("no se pudo abrir" if r is None else "maximo %d pasos en los ultimos %d s" % (
                np.abs(np.asarray(r)[88200:].astype(int)).max(), o.segundos - 2)))
        print("%s  fin del tramo %d" % (time.strftime("%H:%M:%S", time.gmtime()), k), flush=True)
    if t is None:
        t = FM1Target(o.port)
    s = t.stats()
    print({k: s[k] for k in ("voices", "playing", "crashes", "shed", "late")})
    t.close()


if __name__ == "__main__":
    main()
