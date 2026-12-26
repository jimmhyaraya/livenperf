#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""El reparto de carga entre los dos nucleos, medido en el teclado: LIVEnPERF (FM-1, SMK-37) o la Yei Edition (--yei).

  dos_nucleos.py --jim-dijo-si --corta                unos 4 minutos: bateria sola, y los sonidos de cada motor en 8, 6 y 4
                                                      notas, sin y con la bateria (la Yei: sin bateria)
  dos_nucleos.py --jim-dijo-si --voces 0,auto,2,3,4,5 cuantas voces calcula el segundo nucleo: el mismo acorde con cada
                                                      cantidad, uno tras otro, con bateria. Solo versiones con reparto;
                                                      con --voces 0 a secas, cualquiera
  dos_nucleos.py --jim-dijo-si --efectos              unos 3 minutos, LnP recien encendida: el J-106 seco antes, justo
                                                      despues y 20 s despues de un sonido con delay y reverb
  dos_nucleos.py --jim-dijo-si --larga 60             una hora de acordes, cambios de sonido y PLAY al azar (--semilla)
  dos_nucleos.py --jim-dijo-si --graba toma.wav       los mismos acordes siempre, grabados por el audio USB, buscando
                                                      clics y huecos; se compara la toma de una version con la de otra
  dos_nucleos.py --emulador livenperf.wasm ...        prueba el guion (el emulador no mide carga: sale 0)

SUENA y cambia el sonido vivo; no escribe presets ni bancos. Primero salen los bloques tardios, que se pueden oir.
FALLA: un bloque tardio, un reinicio, o el segundo nucleo que se rinde (c1_gave_up, c1_timeouts).
c1_pila_libre: bytes de la pila del segundo nucleo nunca usados desde el encendido (LnP); bajo 256, avisar."""
import argparse
import csv
import os
import random
import sys
import time

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lnp_proto as P  # noqa: E402
from audio import analyse, save_wav  # noqa: E402
from cpu_motores import BLOQUE_US, reparte, v14  # noqa: E402
from medicion_26 import OCHO, TRACK_PARAM, Medidor, nucleo1  # noqa: E402
from targets import FS, EmuTarget, FM1Target, TargetError  # noqa: E402

ACORDES = [[48, 55, 60, 64], [45, 52, 57, 60, 64, 69], OCHO, [36, 43]]
CTL_US = 32 * 1e6 / 44100                                 # (el segundo nucleo recibe su trabajo por bloque de control, CTL)
SALUD = ("crashes", "c1_gave_up", "c1_timeouts")
YEI_LOAD, YEI_LOADSTAT = 90, 93                           # (web/EDITOR_PROTOCOL.md, Yei 0.7.6 o posterior)
YEI_SINTES = [("J-106", 0), ("J-MINI", 256), ("J-PRO", 320), ("J-FISA", 384), ("J-C80", 448), ("J-CZ1", 576), ("J-B3", 640),
              ("J-BEAT", 704), ("J-8", 832), ("J-OBX", 896), ("J-DX7", 960)]


class LnP:
    def __init__(self, t, canal, motores, por_motor):
        self.t, self.m = t, Medidor(t, canal, "dos-nucleos")
        ms = motores or [14, 27, 28, 13, 9, 22]           # (J-106, J-8, J-OBX, J-PRO, J-DX7, ANTHEM)
        self.sonidos = [("%d %s" % (e, self.m.tabla[e][p]), (e, p)) for e in ms if e in self.m.tabla
                        for p in reparte(len(self.m.tabla[e]), por_motor)]
        self.play, self.notas, self.vintage, self.id_vint = self.m.play, self.m.notas, 0, 0

    def pon_vintage(self, v):
        """VINTAGE de cada sonido que se cargue, 0 a 10 (core.h: P_VINT, detras de P_E0..7 y los 24 propios del motor)"""
        r = self.t.info()["raw"]
        self.vintage, self.id_vint = v, r[r.index(0) + 5] + 8 + 24

    def carga(self, x):
        if not self.m.q.carga(*x):
            raise TargetError("no cargo %s" % (x,))
        if self.vintage:
            b = self.m.q.pide(TRACK_PARAM, bytes([0, self.id_vint]) + v14(self.vintage))
            if b is None or bytes(b[:4]) != bytes([0, self.id_vint]) + v14(self.vintage):
                raise TargetError("esta version no acepta VINTAGE (%s)" % (None if b is None else bytes(b).hex()))

    def lee(self, limpia=False):
        s = self.t.stats(clear=limpia)
        if s is None:
            raise TargetError("STATS no responde")
        return {"pico": round(100 * s.get("audio_max_us", 0) / BLOQUE_US, 1), "media": round(s["cpu_pct"], 1), **nucleo1(s),
                "c1_pico": round(100 * s.get("c1_job_max_us", 0) / CTL_US, 1),
                "c1_espera_max": round(100 * s.get("c1_wait_max_us", 0) / CTL_US, 1),
                "vs_voces": round(s.get("vs_voices", 0) / max(s.get("vs_blocks", 0), 1), 1), "late": s.get("late", 0), "shed": s.get("shed", 0), "given_up": s.get("given_up", 0),
                "c1_pila_libre": s.get("stack_c1", 0), **{k: s.get(k, 0) for k in SALUD}}

    def cierra(self):
        self.m.filas = []
        self.m.cierra()


class YeiEd:
    """la Yei no contesta STATS: su carga sale de la orden 93, y no dice nada del segundo nucleo"""
    def __init__(self, t, canal, motores, por_motor):
        self.t, self.ch = t, canal - 1
        self.sonidos = [("%s %d" % (n, p), a + p) for n, a in YEI_SINTES if not motores or n in motores
                        for p in range(por_motor or 3) if self.pide(YEI_LOAD, [(a + p) & 127, (a + p) >> 7])[2] == 0]

    def pide(self, cmd, args):
        for _ in range(3):
            f = self.t.sysex(bytes([0xF0, 0x7D, 0x46, 0x4C, cmd, *args, 0xF7]), cmd, 1.0)
            if f:
                return f[5:-1]
        raise TargetError("la Yei no contesta la orden %d" % cmd)

    def carga(self, p):
        if self.pide(YEI_LOAD, [p & 127, p >> 7])[2]:
            raise TargetError("no cargo el preset %d" % p)

    def notas(self, ns, v):
        for n in ns:
            self.t.midi((0x90 if v else 0x80) | self.ch, n, v)

    def play(self, on):
        pass

    def lee(self, limpia=False):
        r = self.pide(YEI_LOADSTAT, [int(limpia)])
        v = [r[2 + 2 * k] | r[3 + 2 * k] << 7 for k in range(5)]
        return {"pico": round(100 * v[0] / max(v[1], 1), 1), "media": r[1], "late": v[2], "shed": v[3], "given_up": v[4]}

    def cierra(self):
        self.notas(range(24, 101), 0)
        self.t.close()


def fila(q, son, ns, tocando, ms=1000):
    q.lee(limpia=True)
    q.notas(ns, 100)
    q.t.wait(ms)
    f = {"sonido": son, "notas": len(ns), "bateria": int(tocando), **q.lee()}
    q.notas(ns, 0)
    print(("FALLA  " if f["late"] else "") + "  ".join("%s %s" % z for z in f.items() if z[0] not in SALUD), flush=True)
    return f


def corta(q, yei):
    filas = []
    for tocando in (False,) if yei else (False, True):
        q.play(tocando)
        if tocando:
            q.t.wait(1500)
            filas += [fila(q, "bateria sola", [], True, 1500) for _ in range(4)]
        for son, x in q.sonidos:
            for n in (8, 6, 4):
                q.carga(x)
                q.t.wait(800)
                filas.append(fila(q, son, OCHO[:n], tocando))
    q.play(False)
    return filas


def pon(q, v, sin=False):
    """voces para el segundo nucleo: 0 a 8, o 127 la regla del firmware. Rige hasta apagar; no se guarda"""
    q.t.sysex(P.frame(P.STATS_CLR, bytes([v])), P.STATS_CLR)
    s = q.t.stats()                                       # (vs_set: cpu1_voices + 1, y 0 es la regla del firmware)
    if sin and "vs_set" not in s:                         # una version sin reparto, medida con los mismos acordes
        return
    if s.get("vs_set") != (0 if v == 127 else v + 1):
        raise TargetError("esta version no reparte voces (vs_set %s)" % s.get("vs_set"))


def reparte_voces(q, veces, cuantas, bat=True):
    """cada acorde con todas las cantidades seguidas, y el orden rota: la deriva de la sesion les toca igual a todas"""
    filas, k, sin = [], 0, cuantas == [0]                 # (--voces 0 solo: tambien una version sin reparto)
    q.play(bat)
    try:
        for i in range(veces):
            for son, x in q.sonidos:
                for n in (8, 6, 4):
                    for j in range(len(cuantas)):
                        v = cuantas[(j + k) % len(cuantas)]
                        q.carga(x)
                        pon(q, v, sin)
                        q.t.wait(700)
                        filas.append({"voces2": "auto" if v == 127 else v, **fila(q, son, OCHO[:n], bat)})
                    k += 1
    finally:
        pon(q, 127, sin)                                   # (no se guarda; queda como la version lo trae)
        q.play(False)
    for v in cuantas:
        w = [f for f in filas if f["voces2"] == ("auto" if v == 127 else v)]
        print("segundo nucleo %-4s voces: tardios %d  notas quitadas %d  pico %.1f (max %.1f)  el segundo: pico %.1f (max %.1f)  "
              "espera max %.1f" % (w[0]["voces2"], sum(f["late"] for f in w), sum(f["shed"] for f in w),
                                   sum(f["pico"] for f in w) / len(w), max(f["pico"] for f in w),
                                   sum(f["c1_pico"] for f in w) / len(w), max(f["c1_pico"] for f in w),
                                   max(f["c1_espera_max"] for f in w)))
    return filas


def efectos(q):
    """el J-106 sin envios (CC 91, 93 y 94 en 0) en 8 y 6 notas. limpio: los efectos sin usar, si recien se encendio;
    cola: 0,8 s despues de un acorde con los envios al maximo; reposo: 20 s despues. Con la bateria, sus propios envios
    (GLO > DRUMS) mantienen despiertos los efectos"""
    filas, ch = [], q.m.q.ch
    js = [z for z in q.sonidos if z[1][0] == 14]
    if not js:
        raise TargetError("no hay sonidos del J-106 (motor 14)")

    def envios(v):
        q.t.wait(150)                                      # (el sonido recien cargado trae los suyos)
        for cc in (91, 93, 94):
            q.t.midi(0xB0 | ch, cc, v)

    def moja():
        q.carga(js[0][1])
        envios(127)
        q.t.wait(300)
        q.notas(OCHO[:4], 100)
        q.t.wait(1000)
        q.notas(OCHO[:4], 0)

    def vuelta(cuando, tocando):
        for son, x in js:
            for n in (8, 6):
                if cuando == "cola":
                    moja()
                q.carga(x)
                envios(0)
                q.t.wait(800)
                filas.append({"efectos": cuando, **fila(q, son, OCHO[:n], tocando)})
    try:
        for cuando in ("limpio", "cola", "reposo"):
            if cuando == "reposo":
                q.t.wait(20000)
            for tocando in (False, True):
                if cuando == "limpio" and tocando:         # (la bateria moja los efectos: limpio es solo sin ella)
                    continue
                q.play(tocando)
                vuelta(cuando, tocando)
            q.play(False)
    finally:
        q.carga(js[0][1])                                  # (vuelve a los envios del sonido)
        q.play(False)
    for c, b in dict.fromkeys((f["efectos"], f["bateria"]) for f in filas):
        w = [f for f in filas if (f["efectos"], f["bateria"]) == (c, b)]
        print("%-6s bateria %d: tardios %d  notas quitadas %d  pico %.1f (max %.1f)  media %.1f" % (
            c, b, sum(f["late"] for f in w), sum(f["shed"] for f in w), sum(f["pico"] for f in w) / len(w),
            max(f["pico"] for f in w), sum(f["media"] for f in w) / len(w)))
    return filas


def larga(q, minutos, semilla):
    """hasta el final aunque falle, salvo que el teclado deje de contestar: importa cuantas veces y con que sonido"""
    r, filas, t0, sim = random.Random(semilla), [], time.time(), 0
    base = q.lee(limpia=True)
    tocando, minuto = False, 0
    while (sim / 60000 if q.t.sim_time else (time.time() - t0) / 60) < minutos:
        son, x = r.choice(q.sonidos)
        q.carga(x)
        if r.random() < 0.15:
            tocando = not tocando
            q.play(tocando)
        for _ in range(r.randint(1, 5)):
            ns = [k + r.choice((-12, 0, 0, 12)) for k in r.sample(OCHO, r.randint(1, 8))]
            ns, ms = sorted(set(ns)), r.randint(120, 1500)
            q.notas(ns, r.randint(40, 127))
            q.t.wait(ms)
            q.notas(ns, 0)
            sim += ms + 60
            q.t.wait(60)                                  # (corto: el acorde siguiente cae sobre la cola de este)
        f = {"minuto": round((sim / 60000 if q.t.sim_time else (time.time() - t0) / 60), 1), "sonido": son,
             "bateria": int(tocando), **q.lee(limpia=False)}
        q.lee(limpia=True)
        filas.append(f)
        malo = f["late"] or any(f.get(k, 0) != base.get(k, 0) for k in SALUD)
        if malo or int(f["minuto"]) > minuto:
            minuto = int(f["minuto"])
            print(("FALLA  " if malo else "") + "  ".join("%s %s" % z for z in f.items()), flush=True)
        for k in SALUD:
            base[k] = f.get(k, 0)
    q.play(False)
    return filas


def graba(q, wav):
    """una toma por sonido y acorde: siempre lo mismo, para poner una version al lado de otra"""
    filas, tomas = [], []
    for son, x in q.sonidos:
        q.carga(x)
        q.t.wait(1500)
        for i, ns in enumerate(ACORDES):
            q.lee(limpia=True)
            q.notas(ns, 100)
            a = q.t.record(1500)
            q.notas(ns, 0)
            if a is None:
                raise TargetError("no hay audio USB del teclado")
            r = analyse(a)
            f = {"sonido": son, "notas": len(ns), "segundo": round(sum(len(z) for z in tomas) / FS, 2), **q.lee(),
                 "nivel": round(r["rms_dbfs"], 1), "tope": round(r["peak_dbfs"], 1), "clics": len(r["clicks"]),
                 "huecos": len(r["gaps"]), "recorte": r["clipped"]}
            filas.append(f)
            tomas.append(a)
            print("  ".join("%s %s" % z for z in f.items() if z[0] not in SALUD), flush=True)
            q.t.wait(900)
    save_wav(wav, np.concatenate(tomas))
    if not any(f["nivel"] > -60 for f in filas):
        print("OJO: la toma esta en silencio (USB AUDIO, o el permiso de microfono del Mac)")
    return filas


def resumen(filas):
    v = [f for f in filas if f["late"]]
    print("\nTARDIOS: %d en %d de %d filas%s" % (sum(f["late"] for f in v), len(v), len(filas), "" if v else ", ninguno"))
    for f in v[:40]:
        print("   %s, %s, bateria %s: %d" % (f["sonido"], f.get("notas", "-"), f.get("bateria", "-"), f["late"]))
    for d in (0, 1):
        w = [f for f in filas if f.get("bateria", 0) == d]
        if w:
            print("bateria %d: " % d + "  ".join("%s %.1f" % (k, sum(f[k] for f in w) / len(w)) for k in (
                "pico", "media", "c1_busy", "c1_wait", "c1_pico") if k in w[0]) + "  pico maximo %.1f  notas quitadas %d" % (
                max(f["pico"] for f in w), sum(f["shed"] for f in w)))
    if "clics" in filas[0]:
        print("clics %d  huecos %d  recorte %d" % tuple(sum(f[k] for f in filas) for k in ("clics", "huecos", "recorte")))
    print("salud al final: " + "  ".join("%s %s" % (k, filas[-1].get(k, "?")) for k in (*SALUD, "c1_pila_libre")))


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--jim-dijo-si", action="store_true")
    a.add_argument("--emulador")
    a.add_argument("--port")
    a.add_argument("--canal", type=int, default=1)
    a.add_argument("--yei", action="store_true")
    a.add_argument("--motores", default="", help="LnP: numeros (14,27); Yei: nombres (J-106,J-8)")
    a.add_argument("--por-motor", type=int, default=3, help="sonidos de cada motor, repartidos por su tabla; 0 todos (LnP)")
    a.add_argument("--veces", type=int, default=1, help="de --voces")
    a.add_argument("--sin-bateria", action="store_true", help="de --voces: el segundo nucleo solo con las voces")
    a.add_argument("--vintage", type=int, choices=range(11), default=0, help="LnP con VINTAGE: ese valor en cada sonido")
    a.add_argument("--semilla", type=int, default=1)
    a.add_argument("--salida", default="dos-nucleos")
    g = a.add_mutually_exclusive_group(required=True)
    g.add_argument("--corta", action="store_true")
    g.add_argument("--voces", metavar="0,auto,3")
    g.add_argument("--pon", metavar="N|auto", help="solo deja esa cantidad puesta, para medir con otro guion; no suena")
    g.add_argument("--efectos", action="store_true")
    g.add_argument("--larga", type=float, metavar="MINUTOS")
    g.add_argument("--graba", metavar="WAV")
    o = a.parse_args()
    if not o.emulador and not o.jim_dijo_si:
        raise SystemExit("va a sonar y cambia el sonido vivo: falta --jim-dijo-si")
    if (o.efectos or o.vintage) and o.yei:
        raise SystemExit("--efectos y --vintage son solo para LnP")
    t = EmuTarget(o.emulador) if o.emulador else FM1Target(o.port)
    ms = [x if o.yei else int(x) for x in o.motores.split(",") if x]
    q = (YeiEd if o.yei else LnP)(t, o.canal, ms, o.por_motor)
    if o.vintage:
        q.pon_vintage(o.vintage)
    if o.pon:
        pon(q, 127 if o.pon == "auto" else int(o.pon))
        print("puesto:", o.pon, q.lee())
        return t.close()
    print("%d sonidos; al partir: %s" % (len(q.sonidos), q.lee()), flush=True)
    filas = []
    try:
        filas = corta(q, o.yei) if o.corta else efectos(q) if o.efectos else reparte_voces(q, o.veces, [127 if v == "auto" else int(v) for v in o.voces.split(",")], not o.sin_bateria) if o.voces else larga(q, o.larga, o.semilla) if o.larga else graba(q, o.graba)
    finally:
        q.cierra()
    with open(o.salida + ".csv", "w", newline="", encoding="utf-8") as f:
        w = csv.DictWriter(f, list(filas[0]))
        w.writeheader()
        w.writerows(filas)
    resumen(filas)


if __name__ == "__main__":
    main()
