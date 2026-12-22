#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Graba LIVEnPERF 2.4 por USB, o hace la misma pasada en el simulador (la referencia). Mismos casos, mismo orden.

  graba24.py lista --wasm W                      los casos, y cuanto dura
  graba24.py ref   --wasm W --salida REF         la referencia: REF/ref/NNN-nombre.s16 y REF/casos/NNN.txt
      --lista corta        en los tres: solo ACID y los 10 presets que cambiaron en 0637d4ec
      --corrida MS         la misma, con el reloj corrido MS: las voces y los LFO caen en otra fase (cruza24.py)
  graba24.py graba --salida CARPETA              el teclado: CARPETA/NNN-nombre.wav, registro.json, STATS
      --tope N             deja pasar N escrituras, para medir cuanto duran (ESCRIBE en el teclado; 0 de fabrica)
      --solo 001-030,045   una parte      --port TEXTO   --audio N     --modelo fm1|pro|elite
  graba24.py autoguardado --salida CARPETA       el punto 7 del Auditor. ESCRIBE en el teclado: solo con el si de Jim

NO GUARDA NADA (graba). Exige la version -test: con ella, el tope de escrituras se pone en 0 y el equipo rechaza cualquier
autoguardado. Al terminar, tambien con Ctrl-C o con un error, el equipo se reinicia solo y vuelve a lo guardado. Despues se
comparan todos los objetos con los de antes. Lo que estuviera SIN GUARDAR antes de empezar se guarda al hacer el respaldo.
No tocar el teclado mientras graba: una tecla real quita el control, y el programa se detiene."""
import argparse
import json
import os
import re
import sys
import time
import wave

AQUI = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [AQUI, os.path.dirname(AQUI)]
import casos24 as C  # noqa: E402
import lnp_proto as L  # noqa: E402
import targets  # noqa: E402

REL = (24, 123, 124, 25, 125)                       # la 2.4 y la 2.5, y sus compilaciones de desarrollo
TODO_FUERA = [(c, n) for c in (0, 1, 2, 9) for n in (120, 123)]


ECO = (3, 8, 31)
LISTAS = {"todo": C.construye, "corta": C.corta, "marcados": C.marcados, "pausas": C.pausas, "guardado": C.guardado}
MARCA = {5: "ESCRIBE objeto", 6: "termino objeto", 7: "boton", 8: "tecla", 10: "cambio un ajuste, codigo"}
TOPE = 0                                            # --tope: cuantas escrituras se dejan pasar, para medir cuanto duran
ACID_MAX = {"todo": 99, "corta": 127, "marcados": 99, "pausas": 99, "guardado": 99}               # (corta: con el ACCENT, donde esta el pitido)


class Toco(Exception):
    """una perilla o tecla de verdad solto el modo TEST"""


class Alto(Exception):
    pass


def v14(v):
    return bytes([(v + 8192) & 127, (v + 8192) >> 7])


def cadena(b, o):
    z = b.index(0, o)
    return b[o:z].decode("ascii", "replace"), z + 1


class Equipo:
    """lo comun a los dos: pedir con respuesta (prep) y mandar en su instante (eventos)"""

    def __init__(self, t):
        self.t, self.real = t, not t.sim_time
        self.guia = True                                # (la bienvenida o la guia de un equipo sin datos; HOME en STAGE: nada)

    def pide(self, cmd, args=b"", intentos=3):
        if cmd in ECO:                                  # (SET, PRESET, PARAM: la respuesta es igual al pedido, y el equipo
            args = bytes(args) + b"\0"                  # descarta como eco un pedido igual a su ultima respuesta, ed_echo)
        for _ in range(intentos):
            f = self.t.sysex(L.frame(cmd, args), cmd)
            if f:
                return f[5:-1]
        raise Alto("sin respuesta al comando %d" % cmd)

    def lee_presets(self):
        b = self.pide(1)
        _, o = cadena(b, 0)
        ne, np = b[o], b[o + 1]
        o, motores = o + 5, []
        for _ in range(ne):
            n, o = cadena(b, o)
            motores.append(n)
        self.num = {m: i for i, m in enumerate(motores) if m != "-"}
        self.np = np
        pr = {}
        for m, i in self.num.items():
            b, ns = self.pide(10, bytes([i])), []
            o = 2
            for _ in range(b[1]):
                n, o = cadena(b, o)
                ns.append(n.strip())
            pr[m] = ns
        for sc, tab in ((0, C.P), (1, C.G)):           # las etiquetas: si un numero cambio de sentido, no seguir
            for et, i in tab.items():
                r = self.pide(5, bytes([sc, i]))
                hay = cadena(r, 9)[0].strip()
                if hay != et:
                    raise Alto("el parametro %d/%d se llama %s, no %s: revisar casos24.py" % (sc, i, hay, et))
        sel = self.pide(27)[0]                          # los kits: los valores del primer parametro de la bateria
        self.pide(27, bytes([3]))
        r = self.pide(5, bytes([0, np - 8]))
        self.pide(27, bytes([sel]))
        lo, hi = [(r[k] | r[k + 1] << 7) - 8192 for k in (3, 5)]
        o, ks = cadena(r, 9)[1], []
        _, o = cadena(r, o)
        while o < len(r) and len(ks) <= hi - lo:
            n, o = cadena(r, o)
            ks.append(n.strip())
        self.kit_p = np - 8
        return pr, ks

    def velocidad(self, acid):
        """las curvas de GLO > VELO a LINEAR 1..127, como de fabrica en la FM-1: la Pro y la Elite traen otras, y la misma nota
        saldria a otro nivel que en la referencia. ACID hasta acid: de fabrica 99, y su ACCENT es desde 100.
        OJO: SE GUARDA. Los ajustes van por st_save3, que el tope de TEST no frena (22-dic, Elite). curvas() las repone"""
        o = next(i for i in objetos(self.t) if i["id"] == 97)
        self.vel = self.t.bk_read(o)
        b = bytearray(self.vel)
        for k in range(b[1]):
            b[2 + 3 * k:5 + 3 * k] = bytes([0, 1, acid if k == self.num["ACID"] else 127])
        b[-1] = suma97(b[:-1])
        self.curvas(bytes(b))

    def curvas(self, b):
        """escribe las curvas (objeto 97) y las relee"""
        rc = self.t.bk_write(97, b)
        if rc not in (0, 4) or self.t.bk_read(next(i for i in objetos(self.t) if i["id"] == 97)) != b:
            raise Alto("no tomo las curvas de velocidad: rc %s" % rc)

    def pantalla(self):
        b = self.pide(99, bytes([3]))
        return cadena(b, 2)[0]

    def a_stage(self):
        """a STAGE: cierra la bienvenida, y baja o sube con HOME, nunca mantenido"""
        for _ in range(8):
            if self.pantalla() == "STAGE" and not self.guia:
                return
            self.t.midi(0xB0, 108, 127)
            self.t.wait(80)
            self.t.midi(0xB0, 108, 0)
            self.t.wait(400)
            self.guia = False
        raise Alto("no se llega a STAGE: la pantalla es %s. Dejar el equipo en STAGE" % self.pantalla())

    def param(self, pista, nombre, v):
        i = self.kit_p if nombre == "KIT" else C.P[nombre]
        return L.frame(31, bytes([pista, i]) + v14(v) + b"\0")

    def prepara(self, c):
        p, t = c["prep"], self.t
        for ch, n in TODO_FUERA:
            t.midi(0xB0 | ch, n, 0)
        for k, v in dict(C.BASE_G, **p["globales"]).items():
            self.pide(3, bytes([1, C.G[k]]) + v14(v))
        t.midi(0xB0, C.CC_SPACE, 0)
        self.pide(31, bytes([3, C.P["MUTE"]]) + v14(0))
        if p["kit"] is not None:
            self.pide(31, bytes([3, self.kit_p]) + v14(p["kit"]))
        for pista, m, i in p["sonidos"]:
            self.pide(27, bytes([pista]))
            r = self.pide(8, bytes([self.num[m], i]))
            if r[0] != self.num[m] or r[1] != i:
                raise Alto("caso %s: se pidio %s %d y hay %s" % (c["id"], m, i, list(r[:2])))
            for q, v in (("LVL", 104), ("PAN", 0), ("MUTE", 0), ("TYPE", 0)):
                self.pide(31, bytes([pista, C.P[q]]) + v14(v))
        for pista, q, v in p["params"]:
            self.pide(31, bytes([pista, C.P[q]]) + v14(v))
        self.pide(27, bytes([0]))
        for _, n, v in p["cc"]:
            t.midi(0xB0, n, v)
        t.wait(60)

    def manda(self, k, d):
        t = self.t
        if k == "note_on":
            t.midi(0x90 | d[2], d[0], d[1])
        elif k == "note_off":
            t.midi(0x80 | d[2], d[0], 0)
        elif k == "cc":
            t.midi(0xB0 | d[2], d[0], d[1])
        elif k == "param":
            self.sx(self.param(*d))
        elif k == "global":
            self.sx(L.frame(3, bytes([1, C.G[d[0]]]) + v14(d[1]) + b"\0"))
        elif k == "preset":
            self.sx(L.frame(8, bytes([self.num[d[0]], d[1], 0])))
        else:
            raise Alto("evento " + k)

    def sx(self, f):                                    # sin esperar la respuesta: el tiempo manda
        if self.real:
            self.t.out.send(self.t.mido.Message("sysex", data=list(f[1:-1])))
        else:
            self.t._call({"op": "sysex", "data": list(f)})


class Simulador(Equipo):
    fs = targets.FS

    def __init__(self, wasm):
        super().__init__(targets.EmuTarget(wasm))

    def corre(self, ms):
        import numpy as np
        return self.t.record(ms) if ms > 0 else np.zeros((0, 2), np.int16)

    def silencio(self, tope=12):
        import numpy as np
        for _ in range(int(tope * 10)):
            if np.abs(self.corre(100).astype(np.int32)).max() < 6:
                return True
        return False

    def graba(self, c):
        import numpy as np
        out, t0 = [], 0
        for t, k, d in c["eventos"]:
            if t > t0:
                out.append(self.corre(t - t0))
                t0 = t
            if k in ("note_on", "note_off", "cc"):     # (targets.midi correria 2 ms cada vez, sin grabarlos)
                st = {"note_on": 0x90, "note_off": 0x80, "cc": 0xB0}[k] | d[2]
                self.t._call({"op": "midi", "st": st, "d1": d[0], "d2": 0 if k == "note_off" else d[1]})
            else:
                self.manda(k, d)
        out.append(self.corre(c["duracion_ms"] - t0))
        return np.concatenate(out), []


class Teclado(Equipo):
    def __init__(self, a):
        import sounddevice as sd
        super().__init__(targets.FM1Target(a.port))
        dev = a.audio
        if dev is None:
            v = [k for k, d in enumerate(sd.query_devices()) if d["max_input_channels"] >= 2 and targets.PORT_RE.search(d["name"])]
            if len(v) != 1:
                raise Alto("entradas de audio que podrian ser el teclado: %s. Elegir con --audio" % v)
            dev = v[0]
        d = sd.query_devices(dev)
        self.sd, self.dev, self.fs, self.audio = sd, dev, int(d["default_samplerate"]), d["name"]
        self.bloques, self.fallas, self.n, self.reloj = [], 0, 0, []
        self.st = None

    def abre(self):
        def cb(x, n, _t, estado):
            if estado:
                self.fallas += 1
            self.bloques.append(x.copy())
            self.n += n
            self.reloj.append((self.n, time.perf_counter()))   # (si faltan muestras, la hora de llegada lo dice)
        self.st = self.sd.InputStream(device=self.dev, channels=2, dtype="int16", samplerate=self.fs, callback=cb)
        self.st.start()

    def saca(self):
        import numpy as np
        n = len(self.bloques)
        b, self.bloques = self.bloques[:n], self.bloques[n:]
        return np.concatenate(b) if b else np.zeros((0, 2), np.int16)

    def silencio(self, tope=12):
        import numpy as np
        fin = time.time() + tope
        while time.time() < fin:
            self.saca()
            time.sleep(0.2)
            x = self.saca()
            if not len(x):
                raise Alto("no llega audio de %s" % self.audio)
            if np.abs(x.astype(np.int32) - x.mean(0).astype(np.int32)).max() < 8:
                return True
        return False

    def graba(self, c):
        self.saca()
        self.fallas = 0
        n0, self.reloj = self.n, []
        t0, reales = time.perf_counter(), []
        for t, k, d in c["eventos"]:
            while True:
                r = t0 + t / 1000 - time.perf_counter()
                if r <= 0:
                    break
                time.sleep(r - 0.002 if r > 0.003 else 0)
            self.manda(k, d)
            reales.append(round((time.perf_counter() - t0) * 1000, 2))
        time.sleep(max(0, t0 + c["duracion_ms"] / 1000 - time.perf_counter()))
        x = self.saca()
        self.llegada = [[n - n0, round((q - t0) * 1000, 1)] for n, q in self.reloj[::20]]
        for _ in self.t.inp.iter_pending():
            pass
        return x, reales


# ---- el tope de escrituras (TEST, solo en la version -test)
def tope0(t, abrir=False):
    if abrir:
        r = t.test(0, b"LNPT")
        if not r or r[0]:
            raise Alto("esta version no es -test (TEST no responde): asi podria guardar. No se graba")
    r = t.test(9, L.u35(TOPE))
    if abrir and r and not r[0]:                        # WATCH: una perilla cuyo contacto tiembla ya no suelta el modo (Elite, 22-dic)
        w = t.test(10)
        if not w or w[0]:
            raise Alto("WATCH no responde: %s" % (w,))
    if not r or r[0]:
        raise Toco("el equipo solto el modo TEST (%s): se toco una tecla o una perilla" % (r and L.TEST_RC.get(r[0], r[0])))
    if L.r35(r[1]) > TOPE:
        raise Alto("el equipo escribio %d veces: detener y avisar" % L.r35(r[1]))


def objetos(t):
    rc, it = t.bk_list()
    if rc:
        raise Alto("BK_LIST rc %s" % rc)
    return it


def suma97(b):                                       # (lnp_vel.h vel_sum)
    s = 0x5A
    for x in b:
        s = (s * 31 + x) & 0xFF
    return s


def compara(a, b):
    a, b = [{i["id"]: (i["len"], i["crc"]) for i in q} for q in (a, b)]
    return sorted(k for k in set(a) | set(b) if a.get(k) != b.get(k))


def respaldo(t, carpeta):
    os.makedirs(carpeta, exist_ok=True)
    it = objetos(t)
    for o in it:
        if o["len"] and o["len"] <= 8192:              # (los samples, solo su CRC: son 80 KB cada uno y aqui no se tocan)
            with open(os.path.join(carpeta, "%02d.bin" % o["id"]), "wb") as f:
                f.write(t.bk_read(o))
    with open(os.path.join(carpeta, "lista.json"), "w") as f:
        json.dump(it, f)
    return it


def revisa(t, modelo):
    i = t.info()
    # (una compilacion de rama se llama "0.0" y no da la version: vale con el OK de Jim a ese paquete, verificado por su sha256)
    if not i or (i["rel"] not in REL and i["text"] not in ("FELUCCA 0.0-TEST", "FELUCCA 0.0")):
        raise Alto("no es LIVEnPERF 2.4 ni 2.5: %s" % (i and (i["text"], i["rel"])))
    if i["text"].startswith("FELUCCA 0.0") and i["raw"][-1] == 0:   # (su ultimo byte es la version, 0, y lnp_proto la toma por la placa)
        i["rel"], i["board"] = 0, i["raw"][-2]
    if modelo and (i["board"] == 0) != (modelo == "fm1"):
        raise Alto("la placa no es la de %s" % modelo)
    s = t.stats()
    if s["playing"] or s["show"]:
        raise Alto("detener la musica y salir de SHOW")
    if not s["flash_ok"]:
        raise Alto("el equipo no reconoce su flash")
    return i, s


# ---- salida
def escribe_caso(carpeta, c):
    with open(os.path.join(carpeta, c["id"] + ".txt"), "w", encoding="ascii") as f:   # (lo que lee analiza_audio.py)
        f.write("%s-%s 0 0 %d\n" % (c["id"], c["nombre"], c["duracion_ms"]))
        for t, k, d in c["eventos"]:
            if k in ("note_on", "note_off", "cc"):
                f.write("%d %s %s\n" % (t, k, " ".join(map(str, d[:2]))))
            else:
                f.write("%d cc 0 0\n" % t)             # (param / preset: solo la marca del instante)


def elige(casos, solo):
    if not solo:
        return casos
    ok = set()
    for p in solo.split(","):
        a, _, b = p.partition("-")
        ok |= set(range(int(a), int(b or a) + 1))
    return [c for c in casos if int(c["id"]) in ok]


def toma(e, c, cada):
    cada()
    e.prepara(c)
    callado = e.silencio()
    cada()
    if c["stats"]:
        e.t.stats(clear=True)
    x, reales = e.graba(c)
    r = {"id": c["id"], "nombre": c["nombre"], "callado_antes": callado, "reales_ms": reales}
    if e.real:
        r["cortes_captura"] = e.fallas
        r["llegada"] = getattr(e, "llegada", None)      # [muestras recibidas, ms]: el reloj del WAV contra el del Mac
        s = e.t.stats()
        r["stats"] = {k: s.get(k) for k in ("cpu_pct", "audio_max_us", "late", "shed", "given_up", "c1_state", "c1_timeouts",
                                            "c1_gave_up", "c1_busy_q8", "flash_writes", "erases")}
        r["marcas"] = marcas(e.t)
        for m in r["marcas"]:
            print("caso %s: %s %d, %d us" % (c["id"], MARCA[m[0]], m[1], m[2]), flush=True)
        cada()
    return x, r


def marcas(t, tipos=(5, 6, 7, 8, 10)):                                          # (TEST sub 6: 16 marcas a lo mas, tambien las del MIDI que mandamos)
    """[tipo, codigo, us]: 5 y 6 empieza y termina una escritura (codigo = objeto), 7 boton, 8 tecla, 10 que ajuste cambio"""
    v = []
    while True:
        r = t.test(6)
        if not r or r[0] not in (0, 4) or not r[1]:
            return v
        n, b = r[1][0] & 31, r[1][1:]
        v += [[b[8 * k], b[8 * k + 1] | b[8 * k + 2] << 7, L.r35(b, 8 * k + 3)] for k in range(n) if b[8 * k] in tipos]
        if n < 16:
            return v


def pasada(e, casos, cada, guarda):
    reg = []
    e.a_stage()
    toques = 0
    for n, c in enumerate(casos):
        while True:
            try:
                x, r = toma(e, c, cada)
                break
            except Toco as q:                               # se repite el caso, hasta 5 veces por corrida
                toques += 1
                print("caso %s: %s" % (c["id"], q), flush=True)
                if toques > 5:
                    raise
                e.t.wait(3000)
                tope0(e.t, abrir=True)
                e.a_stage()
        guarda(c, x)
        reg.append(r)
        if n % 10 == 9 or n + 1 == len(casos):
            print("%d de %d" % (n + 1, len(casos)), flush=True)
    return reg


def cmd_ref(a):
    import hashlib
    e = Simulador(a.wasm)
    casos = elige(LISTAS[a.lista](*e.lee_presets()), a.solo)
    e.velocidad(ACID_MAX[a.lista])
    e.t.wait(a.corrida)
    for d in ("ref", "casos"):
        os.makedirs(os.path.join(a.salida, d), exist_ok=True)

    def guarda(c, x):
        p = os.path.join(a.salida, "ref", "%s-%s.s16" % (c["id"], c["nombre"]))
        x.astype("<i2").tofile(p)
        ln = os.path.join(a.salida, "ref", c["id"] + ".s16")
        if os.path.lexists(ln):
            os.remove(ln)
        os.symlink(os.path.basename(p), ln)
        escribe_caso(os.path.join(a.salida, "casos"), c)
    reg = pasada(e, casos, lambda: None, guarda)
    with open(os.path.join(a.salida, "registro.json"), "w") as f:
        json.dump({"wasm_sha256": hashlib.sha256(open(a.wasm, "rb").read()).hexdigest(), "casos": reg}, f, indent=1)
    e.t.close()


def cmd_lista(a):
    e = Simulador(a.wasm)
    casos = LISTAS[a.lista](*e.lee_presets())
    for c in casos:
        print(c["id"], c["nombre"], "%.1f s" % (c["duracion_ms"] / 1000), "|", c["busca"])
    s = sum(c["duracion_ms"] for c in casos) / 1000
    print("%d casos, %.0f min de audio; con la preparacion y las colas, unos %.0f min" % (len(casos), s / 60, (s + 2.5 * len(casos)) / 60))
    e.t.close()


def cmd_graba(a):
    os.makedirs(a.salida, exist_ok=True)
    e = Teclado(a)
    t = e.t
    info, s0 = revisa(t, a.modelo)
    if t.test(12) is None:                              # (antes del respaldo: un pedido que no abre nada)
        raise Alto("hace falta la version -test: con la normal, el teclado podria guardar lo de la prueba")
    antes = respaldo(t, os.path.join(a.salida, "respaldo"))
    print("respaldo de %d objetos. Audio: %s a %d Hz" % (len(antes), e.audio, e.fs), flush=True)
    reg, error, e.vel = [], None, None
    global TOPE
    TOPE = a.tope
    try:
        tope0(t, abrir=True)
        casos = elige(LISTAS[a.lista](*e.lee_presets()), a.solo)
        if not TOPE:                                    # (con escrituras permitidas, las curvas quedarian guardadas)
            e.velocidad(ACID_MAX[a.lista])
        tope0(t)
        e.abre()

        def guarda(c, x):
            with wave.open(os.path.join(a.salida, "%s-%s.wav" % (c["id"], c["nombre"])), "wb") as w:
                w.setnchannels(2), w.setsampwidth(2), w.setframerate(e.fs)
                w.writeframes(x.astype("<i2").tobytes())
            reg.append(c["id"])
        det = pasada(e, casos, lambda: tope0(t), guarda)
        with open(os.path.join(a.salida, "registro.json"), "w") as f:
            json.dump({"info": info["text"], "rel": info["rel"], "audio": e.audio, "fs": e.fs, "stats_antes": s0, "casos": det},
                      f, indent=1)
    except (Exception, KeyboardInterrupt) as x:
        error = x
    finally:                                            # siempre: tope en 0, y reinicio sin guardar
        if e.st:
            e.st.stop(), e.st.close()
        if e.vel:
            try:
                e.curvas(e.vel)
            except Exception as x:
                print("NO SE REPUSIERON las curvas de velocidad (%s): escribir respaldo/97.bin" % x)
        ok = (t.test(9, L.u35(0)) or [1])[0] == 0       # (UNLOCK solo si se solto: abre el tope un instante)
        if not ok:
            t.test(0, b"LNPT")
            ok = (t.test(9, L.u35(0)) or [1])[0] == 0
        print("reinicio el equipo para que vuelva a lo guardado", flush=True)
        if not ok or (t.test(8) or [1])[0] not in (0, 4):   # (4: hecho, y el tope sigue frenando)
            print("NO SE PUDO REINICIAR: apagar el teclado AHORA con su interruptor, y encenderlo")
    volvio = t.reopen()                                 # (con un solo teclado conectado)
    dif = compara(antes, objetos(t)) if volvio else None
    for _ in range(5):                                  # (recien encendido, el 0 aun no es el de siempre)
        if not dif:
            break
        time.sleep(3)
        dif = compara(antes, objetos(t))
    print("grabados %d casos" % len(reg))
    print("el equipo no volvio solo: apagar y encender, y comparar los objetos" if dif is None else
          "objetos distintos a los de antes: %s (respaldo en %s)" % (dif, a.salida) if dif else
          "todos los objetos del teclado, iguales a los de antes")
    if error:
        raise Alto("se detuvo: %s" % (error or type(error).__name__))
    return 1 if dif or dif is None else 0


def cmd_autoguardado(a):
    """punto 7: parado, KNOB 4 un paso y seguir tocando 20 s. El equipo guarda el set; al final el paso se deshace"""
    if not a.jim_dijo_si:
        raise Alto("ESCRIBE en el teclado (un autoguardado del set, dos veces). Solo con el si de Jim: --jim-dijo-si")
    os.makedirs(a.salida, exist_ok=True)
    e = Teclado(a)
    t = e.t
    info, _ = revisa(t, a.modelo)
    antes = respaldo(t, os.path.join(a.salida, "respaldo-autoguardado"))
    r = t.test(0, b"LNPT")
    if not r or r[0]:
        raise Alto("TEST no responde")
    e.abre()
    t.stats(clear=True)
    ev = [(1000, 1)]
    for k in range(40):                                 # acordes seguidos, sin silencios: el autoguardado no encuentra hueco
        ev += [(300 + 500 * k, "on"), (300 + 500 * k + 520, "off")]
    e.saca()
    t0 = time.perf_counter()
    abajo = [0] * 128
    for ms, k in sorted(ev, key=lambda q: q[0]):
        time.sleep(max(0, t0 + ms / 1000 - time.perf_counter()))
        if k == 1:
            t.out.send(t.mido.Message("sysex", data=list(L.test_req(3, bytes([6]) + L.u35(1))[1:-1])))
            continue
        for n in C.ACORDE:
            abajo[n] += 1 if k == "on" else -1
            if k == "on":
                t.midi(0x90, n, 100)
            elif abajo[n] == 0:
                t.midi(0x80, n, 0)
    time.sleep(3)
    x = e.saca()
    with wave.open(os.path.join(a.salida, "autoguardado.wav"), "wb") as w:
        w.setnchannels(2), w.setsampwidth(2), w.setframerate(e.fs)
        w.writeframes(x.astype("<i2").tobytes())
    s = t.stats()
    t.test(3, bytes([6]) + L.u35(-1))                   # el paso, de vuelta; 15 s de silencio y queda guardado
    for _ in range(3):
        time.sleep(5)
        t.test(7)
    t.test(1)
    e.st.stop(), e.st.close()
    print("STATS: escrituras %s, borrados %s, el mas largo %s us, audio tarde %s" % (s["flash_writes"], s["erases"], s["erase_max_us"], s["late"]))
    dif = compara(antes, objetos(t))
    print("objetos distintos a los de antes: %s" % dif if dif else "todos los objetos, iguales a los de antes")
    return 1 if dif else 0


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("orden", choices=("lista", "ref", "graba", "autoguardado"))
    p.add_argument("--wasm")
    p.add_argument("--salida")
    p.add_argument("--solo")
    p.add_argument("--tope", type=int, default=0)
    p.add_argument("--lista", choices=sorted(LISTAS), default="todo")
    p.add_argument("--corrida", type=int, default=0)
    p.add_argument("--port")
    p.add_argument("--audio", type=int)
    p.add_argument("--modelo", choices=("fm1", "pro", "elite"))
    p.add_argument("--jim-dijo-si", action="store_true")
    a = p.parse_args()
    if a.solo and not re.fullmatch(r"[\d,-]+", a.solo):
        p.error("--solo 001-030,045")
    if (a.orden in ("lista", "ref") and not a.wasm) or (a.orden != "lista" and not a.salida):
        p.error("falta --wasm o --salida")
    try:
        return {"lista": cmd_lista, "ref": cmd_ref, "graba": cmd_graba, "autoguardado": cmd_autoguardado}[a.orden](a) or 0
    except (Alto, targets.TargetError) as x:
        print("ALTO: %s" % x, file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
