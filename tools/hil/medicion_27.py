#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""La carga del J-PRO de la 2.7 en el teclado (A3 del Auditor), unos 5 minutos; con --veces 1, la mitad.

  medicion_27.py --jim-dijo-si [--veces 2] [--salida medicion-27]
  medicion_27.py --emulador livenperf.wasm          prueba el guion (el emulador no mide CPU: sale 0)

  1 fabrica   cada preset del J-PRO, 8 notas; al lado, los pesados del J-106 y ANTHEM
  2 peor      INIT con los valores de CASOS (los sonidos mas caros de 150 al azar en computador, y todo al tope), 8 a 4 notas,
              sin y con el banco tocando
  3 partes    INIT, el peor y TOPE en 1, 2 y 3 partes, 4 notas cada una (las 8 voces se reparten: given_up sube por diseno)
  --base      con una 2.6 en el teclado: los valores que esa version no tiene se saltan, para comparar la misma escena
SUENA, bajo (LEVEL 40 en los casos), y cambia el sonido vivo; no escribe presets ni bancos. El grupo 3 enciende MULTI y al
final repone el objeto 40, como medicion_26.py. FALLA: late, shed o un vencimiento del segundo nucleo (c1_timeouts)."""
import argparse
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from cpu_motores import s14, v14  # noqa: E402
import medicion_26  # noqa: E402
from medicion_26 import P_MUTE, TRACK_PARAM, Medidor  # noqa: E402
from targets import EmuTarget, FM1Target, TargetError  # noqa: E402

JPRO, P_LEVEL = 13, 0
# {lugar: valor} sobre INIT (core.h P_*); instrucciones por bloque en computador: INIT 69,8 k, el peor del J-106 92,9 k
CASOS = {
    "PEOR": {5: -63, 6: 63, 7: 9, 13: -37, 14: -46, 15: 20, 64: 3, 65: 3, 66: 10, 67: 98, 68: 80, 69: 5, 70: 127, 71:
             114, 72: -53, 73: 2, 74: 30, 75: 127, 76: 28, 77: 63, 78: 127, 79: 12, 80: 23, 81: 127, 82: 29, 83: 45, 84:
             127, 85: 106, 86: 56, 87: 86, 88: 15, 89: 17, 90: 26},          # semilla 12 de auditoria-2/v27/cost.c, 143,2 k
    "TOPE": {5: 63, 6: 63, 7: 63, 9: 127, 13: 63, 14: 63, 15: 63, 64: 3, 65: 3, 66: 36, 67: 127, 68: 127, 69: 5, 70: 127,
             71: 127, 72: 63, 73: 2, 74: 127, 75: 127, 76: 127, 77: 63, 78: 127, 79: 127, 80: 127, 81: 127, 82: 127, 83:
             127, 84: 127, 85: 112, 86: 63, 87: 100, 88: 15, 89: 80, 90: 27},          # todos al maximo, 139,4 k
    "INIT": {},
}


class Medidor27(Medidor):
    base = False
    saltados = set()

    def toca(self, *a, **k):
        antes = self.t.stats() or {}
        super().toca(*a, **k)
        s = self.t.stats() or {}
        f = self.filas[-1]
        f["c1_vence"] = s.get("c1_timeouts", 0) - antes.get("c1_timeouts", 0)
        f["c1_ocupado"], f["pila_c1"] = s.get("c1_busy_q8", 0), s.get("stack_c1", 0)
        if f["c1_vence"]:
            print("         FALLA: el segundo nucleo vencio %d veces" % f["c1_vence"], flush=True)

    def pon(self, k, vals):
        """los valores en la parte k, leidos de vuelta"""
        for i, v in vals.items():
            b = self.q.pide(TRACK_PARAM, bytes([k, i]) + v14(v))
            if self.base and b is not None and s14(b, 2) != v:
                self.saltados.add(i)
                continue
            if b is None or s14(b, 2) != v:
                raise TargetError("parte %d, valor %d: pedido %d, quedo %s" % (k + 1, i, v, b and s14(b, 2)))

    def sonido(self, k, caso):
        self.parte(k)
        self.t.wait(300)                                  # (el mismo pedido dos veces en 250 ms no contesta)
        x = self.busca("INIT", JPRO)
        if not x or not self.q.carga(*x):
            raise TargetError("la parte %d no cargo INIT" % (k + 1))
        self.pon(k, {**CASOS.get(caso, {}), P_LEVEL: 40, P_MUTE: 0})

    def corre(self, veces):
        t = self.t
        sones = [(n, JPRO) for n in self.tabla[JPRO]] + [("HARD STAB", 14), ("LOW MIST", 14), ("ANTHEM", 22)]
        for son, e in sones:
            x = self.busca(son, e)
            for i in range(veces if x else 0):
                self.q.carga(*x)
                t.wait(1500)
                self.toca("fabrica", "8 notas, motor %d" % e, 1, son)
        for tocando in (False, True):
            self.play(tocando)
            for caso in CASOS:
                self.sonido(0, caso)
                for n in (8, 6, 5, 4):
                    for i in range(veces):
                        t.wait(1500)
                        self.toca("peor", "%d notas%s" % (n, ", bateria" if tocando else ""), 1, caso, n=n)
        self.play(False)
        if not self.multi():
            return
        for tocando in (False, True):
            self.play(tocando)
            for caso in ("INIT", "PEOR", "TOPE"):
                for n in (1, 2, 3):
                    for k in range(n):
                        self.sonido(k, caso)
                    for i in range(veces):
                        t.wait(1500)
                        self.toca("partes", "%d x 4 notas%s" % (n, ", bateria" if tocando else ""), n, caso)


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--jim-dijo-si", action="store_true")
    a.add_argument("--emulador")
    a.add_argument("--port")
    a.add_argument("--canal", type=int, default=1)
    a.add_argument("--veces", type=int, default=2)
    a.add_argument("--base", action="store_true", help="el teclado tiene la 2.6: saltar los valores que no conoce")
    a.add_argument("--salida", default="medicion-27")
    o = a.parse_args()
    if not o.emulador and not o.jim_dijo_si:
        raise SystemExit("va a sonar y cambia el sonido vivo: falta --jim-dijo-si")
    t = EmuTarget(o.emulador) if o.emulador else FM1Target(o.port)
    s, i = t.stats(), t.info()
    if not s or not i or s.get("playing") or s.get("show"):
        raise SystemExit("no contesta, esta tocando o en SHOW")
    print("%s, reposo %.1f %%" % (i["text"], s["cpu_pct"]))
    medicion_26.PARTES = [p[:4] for p in medicion_26.PARTES]
    m = Medidor27(t, o.canal, o.salida)
    m.base = o.base
    try:
        m.corre(o.veces)
        if o.base:
            print("valores que esta version no tiene: %s" % sorted(m.saltados))
    finally:
        m.cierra()


if __name__ == "__main__":
    main()
