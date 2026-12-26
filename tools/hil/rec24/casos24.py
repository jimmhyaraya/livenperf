# SPDX-License-Identifier: GPL-3.0-only
"""Los casos de grabacion de LIVEnPERF 2.4: los del Auditor (auditoria-2/audio-2.4), los de carga (STATS) y el
barrido de todos los presets y kits. Los presets se buscan por NOMBRE en el equipo, nunca por numero.

Un caso: dict con id (3 digitos), nombre, busca, prep (lo que se hace antes de grabar, con respuesta) y eventos
[(t_ms, tipo, datos)], tipo = note_on / note_off / cc (datos con su canal al final, 0..15) / pc / param / global."""

# parametros de pista y globales que se usan, con la etiqueta que el equipo debe dar (graba24.py lo comprueba)
P = {"LVL": 0, "REL": 4, "MODE": 17, "TRN": 28, "DRIVE": 33, "CHORUS": 34, "DELAY": 35, "REVERB": 36, "PAN": 39, "MUTE": 40, "TYPE": 53}
G = {"BPM": 0, "SWING": 1, "TUNE": 3, "TIME": 4, "REPEAT": 5, "TONE": 6, "LEVEL": 7, "SIZE": 8, "DARK": 9, "SPEED": 10,
     "DEPTH": 11, "SYNC": 13, "IN": 14, "CH4": 24, "LVL": 25, "REV": 26, "DUST": 27, "DUCK": 28, "FILT": 29, "DLY": 32,
     "CH1": 33, "CH2": 34, "CH3": 35}
BASE_G = {"BPM": 120, "SWING": 0, "TUNE": 0, "TIME": 1, "REPEAT": 60, "TONE": 70, "LEVEL": 90, "SIZE": 90, "DARK": 60,
          "SPEED": 40, "DEPTH": 60, "SYNC": 0, "CH4": 10, "LVL": 100, "REV": 16, "DUST": 0, "DUCK": 0, "FILT": 0,
          "DLY": 0, "CH1": 1, "CH2": 2, "CH3": 3}
PUNCH = ["LOOP 4", "LOOP 8", "LOOP 16", "LOOP 32", "STUTTER", "REVERSE", "STOP", "HALF", "LOW", "HIGH", "PHONE", "CRUSH",
         "ALIAS", "GATE", "ECHO", "WOBBLE", "KILL LOW", "KILL MID", "KILL HIGH", "REWIND", "OCT UP", "FLANGER", "AUTO-PAN",
         "FREEZE", "LOOP 8T", "MONO", "FADE OUT"]
CC_PEDAL, CC_PLAY, CC_SPACE, CC_PUNCH = 30, 112, 9, 15        # canal 1, mapa de fabrica: 30 es el pedal PUNCH (el boton
                                                         # FX del REMOTE solo hace PUNCH en SHOW), el resto REMOTE
ACORDE, ACORDE8 = (48, 55, 60, 64), (36, 43, 48, 52, 55, 60, 64, 67)


def limpio(s):
    return "".join(c if c.isalnum() else "-" for c in s.lower()).strip("-")


class Lista:
    def __init__(self, presets, kits):
        self.presets, self.kits, self.casos = presets, kits, []   # {motor: [nombres]}, [nombres]

    def idx(self, motor, preset):
        v = [i for i, n in enumerate(self.presets[motor]) if n.strip() == preset]
        if len(v) != 1:
            raise SystemExit("el preset %s / %s no esta, o esta dos veces: %s" % (motor, preset, self.presets[motor]))
        return v[0]

    def caso(self, grupo, nombre, busca, sonidos, eventos, dur, params=(), globales=None, bpm=120, cc=(), kit=None, stats=False):
        """sonidos: [(pista 0..2, motor, preset)]; params: [(pista, P, valor)]; cc: antes de grabar"""
        prep = {"sonidos": [(p, m, self.idx(m, n) if isinstance(n, str) else n) for p, m, n in sonidos],
                "params": list(params), "globales": dict(globales or {}, BPM=bpm), "cc": list(cc), "kit": kit}
        ev = sorted(eventos, key=lambda e: e[0])
        self.casos.append({"id": "%03d" % (len(self.casos) + 1), "nombre": limpio(grupo + "-" + nombre), "grupo": grupo,
                           "busca": busca, "prep": prep, "eventos": ev, "duracion_ms": dur, "stats": stats})


def nota(n, a, b, v=100, ch=0):
    return [(a, "note_on", [n, v, ch]), (b, "note_off", [n, 0, ch])]


def acorde(ns, a, b, v=100, ch=0):
    return [e for n in ns for e in nota(n, a, b, v, ch)]


def punch(fx, a, b):
    v = -(-PUNCH.index(fx) * 128 // len(PUNCH))
    return [("cc", CC_PUNCH, v)], [(a, "cc", [CC_PEDAL, 127, 0]), (b, "cc", [CC_PEDAL, 0, 0])]


def construye(presets, kits):
    L = Lista(presets, kits)
    seco = [(0, "REVERB", 0), (0, "DELAY", 0), (0, "CHORUS", 0)]

    # 1. repetir una nota que aun suena, y mas notas que voces
    for m, p, n in (("STRINGS", "SOFT STR", 36), ("LADDER", "SWEEP PAD", 60), ("REED", "REED ORGAN", 36), ("BLADE", "BLADE PAD", 48),
                    ("SUPERSAW", "HYPER PAD", 48), ("POLYMOD", "POLY PAD", 36), ("WAVE", "VECTOR PAD", 48), ("LA", "BELL PAD", 60),
                    ("OPS4", "FM BASS", 48), ("TINE", "BARK EP", 48)):
        e = []
        for k in range(6):                                  # soltar y repetir a los 20 ms
            e += nota(n, 300 + 420 * k, 700 + 420 * k)
        for k in range(12):                                 # 12 notas sostenidas, una cada 150 ms
            e += nota(36 + 5 * k, 3800 + 150 * k, 6200)
        L.caso("A1", m + " " + p, "clic al repetir la nota y al robar voces", [(0, m, p)], e, 7800, params=seco)
    # 2. la cola del chorus / ensemble al cambiar de preset, y el golpe en la nota siguiente
    for m, p, q in (("DCO", "CHORUS PAD", None), ("STRINGS", "SOFT STR", None), ("STRINGS", "CELLO BASS", None)):
        i = L.idx(m, p)
        L.caso("A2", m + " " + p, "corte a los 6 ms del cambio; golpe al empezar la nota suave", [(0, m, p)],
               acorde(ACORDE, 300, 1500) + [(1300, "preset", [m, i + 1])] + nota(84, 1600, 2100, 20), 3600, params=seco)
    # 3. LOOP y STUTTER apretados poco antes de la division, con PLAY andando y la bateria en silencio
    for fx in ("LOOP 4", "LOOP 8", "LOOP 16", "LOOP 32", "LOOP 8T", "STUTTER"):
        c, _ = punch(fx, 0, 0)
        e = [(300, "cc", [CC_PLAY, 127, 0]), (360, "cc", [CC_PLAY, 0, 0])] + acorde(ACORDE, 600, 19500)
        for k in range(8):                                  # 8 intentos, a 0, 5 .. 35 ms antes de un tiempo
            t = 300 + 2000 * (k + 1) - 5 * k
            e += [(t, "cc", [CC_PEDAL, 127, 0]), (t + 900, "cc", [CC_PEDAL, 0, 0])]
        e += [(19600, "cc", [CC_PLAY, 127, 0]), (19660, "cc", [CC_PLAY, 0, 0])]
        L.caso("A3", fx, "clic al llegar la division (el adelanto exacto varia: 8 intentos)", [(0, "ANALOG", "WARM PAD")], e, 20800,
               params=[(3, "MUTE", 1)], cc=c)
    # 4, 5, 6. REWIND, FREEZE, ECHO
    for fx, a, b, dur, que in (("REWIND", 1500, 5000, 7000, "audio viejo que vuelve tras 1,1 s"),
                               ("FREEZE", 1800, 4200, 7500, "clic al entrar con reverb sonando"),
                               ("ECHO", 1500, 4000, 6500, "clic en la primera repeticion (375 ms)")):
        c, e = punch(fx, a, b)
        L.caso("A%d" % {"REWIND": 4, "FREEZE": 5, "ECHO": 6}[fx], fx, que, [(0, "ANALOG", "WARM PAD")],
               acorde(ACORDE, 300, b + 600) + e, dur, cc=c)
    # 8. la entrada de la reverb con SPACE al maximo y tres pistas
    for m, p in (("CHIP", "CHIP NOISE"), ("DCO", "HOUSE CHRD")):
        e = []
        for t in range(3):
            e += acorde(ACORDE8[2 * t: 2 * t + 4], 300, 2500, 127, t)
        L.caso("A8", m + " " + p, "crujido por desborde (SPACE 127, LEVEL 127)", [(t, m, p) for t in range(3)], e, 9000,
               params=[(t, "LVL", 127) for t in range(3)], cc=[("cc", CC_SPACE, 127)], stats=True)
    # 9. de un preset con DRIVE a uno sin DRIVE
    L.caso("A9", "WHEEL DIRTY B3", "corte de la cola del DRIVE", [(0, "WHEEL", "DIRTY B3")],
           acorde(ACORDE, 300, 1500) + [(1300, "preset", ["WHEEL", L.idx("WHEEL", "SOUL ORGAN")])], 3000)
    # 10. INSERT CHORUS encendido con sonido
    L.caso("A10", "INSERT CHORUS", "clic a los 4 ms", [(0, "ANALOG", "SUB BASS")],
           nota(36, 300, 2600) + [(1200, "param", [0, "TYPE", 8]), (2000, "param", [0, "TYPE", 0])], 3600)
    # 11. PHASE: escalones al soltar
    for p, n in (("FOLD LEAD", 36), ("PD BASS", 48), ("RESO PLUCK", 48)):
        L.caso("A11", "PHASE " + p, "escalones cada 0,73 ms al soltar", [(0, "PHASE", p)],
               nota(n, 300, 1100) + nota(n, 1900, 2300) + nota(n, 2320, 2700) + nota(45, 3400, 4200), 5400, params=seco)
    # 12. carga: tres pistas y todos los efectos
    for m, p in (("PHYS", 0), ("SUPERSAW", "HYPER PAD"), ("REED", "MASTER ACC")):
        e = []
        for t in range(3):
            for k in range(8):
                e += acorde(ACORDE8[t: t + 4], 300 + 2000 * k, 300 + 2000 * k + 1800, 110, t)
        L.caso("C1", m + " x3", "cortes por carga; ver STATS", [(t, m, p) for t in range(3)], e, 18000,
               params=[(t, q, v) for t in range(3) for q, v in (("REVERB", 127), ("DELAY", 127), ("CHORUS", 127), ("DRIVE", 60),
                                                               ("TYPE", 6))], cc=[("cc", CC_SPACE, 127)], stats=True)
    # el barrido: cada preset con nota, acorde y nota repetida mientras suena
    for m, ps in presets.items():
        for i, n in enumerate(ps):
            e = nota(48, 300, 1000) + acorde(ACORDE, 1500, 2400, 127)   # (la nota a 100, para el nivel; el acorde a fondo)
            for k in range(5):
                e += nota(48, 3000 + 170 * k, 3150 + 170 * k)
            L.caso("P", "%s %02d %s" % (m, i + 1, n), "clic, corte, DC, nota colgada, volumen, distorsion del acorde", [(0, m, i)], e, 5200)
    for i, n in enumerate(kits):
        e = []
        for k, g in enumerate((36, 38, 42, 46, 39, 45, 49, 51, 36, 36, 38, 38, 42, 46, 42, 36)):
            e += nota(g, 300 + 200 * k, 350 + 200 * k, 110, 9)
        L.caso("K", "%02d %s" % (i + 1, n), "clic entre golpes", [], e, 5000, kit=i)
    return L.casos


BAJADOS = (("LA", "DREAM BELL"), ("SLICE", "STUTTER"), ("BLADE", "SWELL BRSS"), ("BLADE", "EPIC CHORD"), ("STRINGS", "CELLO BASS"),
           ("REED", "BASSOON"), ("CHIP", "CHIP CHORD"), ("PHYS", "SITAR"), ("REED", "BANDONEON"), ("CHIP", "MIN STAB"))


def corta(presets, kits):
    """lo que cambio de da0e144d a 0637d4ec: los 12 ACID a velocidad 60, 100 y 127, y los 10 presets con menos nivel; y dos casos de QA"""
    L = Lista(presets, kits)
    seco = [(0, "REVERB", 0), (0, "DELAY", 0), (0, "CHORUS", 0), (0, "TRN", 0)]
    for i, n in enumerate(presets["ACID"]):
        e = []
        for k, v in enumerate((60, 100, 127)):
            t = 300 + 3300 * k
            e += nota(60, t, t + 800, v) + nota(65, t + 1100, t + 1900, v) + acorde(ACORDE, t + 2200, t + 3000, v)
        L.caso("V", "ACID %02d %s" % (i + 1, n), "pitido de 2 a 11 kHz a velocidad 100 y 127", [(0, "ACID", i)], e, 10400,
               params=seco)
    for m, n in BAJADOS:
        e = nota(48, 300, 1000) + acorde(ACORDE, 1500, 2400, 127)
        for k in range(5):
            e += nota(48, 3000 + 170 * k, 3150 + 170 * k)
        L.caso("P", m + " " + n, "volumen, distorsion del acorde", [(0, m, n)], e, 5200)
    # QA, 22-dic: los dos que faltaba oir en un teclado
    e = acorde(ACORDE, 300, 6200)
    for k, paso in enumerate((4, 8, 16)):                   # DRIVE de 127 a 7 o menos, nunca 0: cada vez mas rapido
        t = 1000 + 1700 * k
        e += [(t - 300, "param", [0, "DRIVE", 127])]
        e += [(t + 10 * j, "param", [0, "DRIVE", v]) for j, v in enumerate(range(127, 0, -paso))]
    L.caso("Q1", "TINE EP DRIVE", "chasquidos al bajar DRIVE con el acorde sonando", [(0, "FM6", "TINE EP")], e, 7400, params=seco)
    e = nota(36, 300, 900) + [(5000, "preset", ["ACID", L.idx("ACID", "ACID HARD")])] + nota(48, 5400, 6200) + nota(48, 6600, 7400)
    L.caso("Q2", "ACID DEEP a HARD", "golpe en la primera nota tras cambiar de preset en silencio", [(0, "ACID", "ACID DEEP")], e, 8600,
           params=seco)
    for q, m, n, e in (("Q3", "PHYS", "MUTED GTR", acorde(ACORDE, 300, 600) + [(2100, "preset", ["ANALOG", L.idx("ANALOG", "G-FUNK LD")])]),
                       ("Q4", "ANALOG", "G-FUNK LD", [])):
        L.caso(q, n + " y G-FUNK LD", "el pico de los primeros 6 ms de la nota: Q3 igual a Q4", [(0, m, n)], e + nota(60, 3600, 4200),
               5200)
    return L.casos


# los que solo aparecian en el teclado (22-dic, da0e144d), mas los que entraron con la referencia del SMK
MARCADOS = ("010 013 020 027 059 062 063 065 070 091 114 115 147 151 155 168 191 204 214 219 222 227 240 260 269 273 289 290 299 310 "
            "322 331 337 342 343 355 358").split()


def marcados(presets, kits):
    return [c for c in construye(presets, kits) if c["id"] in MARCADOS]


def pausas(presets, kits):
    """frases por MIDI con silencios, cambiando antes un ajuste que se guarda solo (GLO > MIDI > CH3, 5 y de vuelta a 3): con
    --tope 40 se guarda de verdad. Desde 3925d0b2 espera 3 s sin voces: los silencios de 3 a 3,6 s caen encima"""
    L = Lista(presets, kits)
    for m, p in (("TINE", "BARK EP"), ("ACID", "ACID PLUCK"), ("SUPERSAW", "HYPER PAD")):
        for nombre, huecos in (("cortos", (300, 500, 800, 1200, 2000, 2700)), ("a", (3020, 3080, 3140, 3200)),
                               ("b", (3260, 3320, 3400, 3600))):
            e, t = nota(48, 300, 800), 800
            for k, h in enumerate(huecos):
                e.append((t + 100, "global", ["CH3", 3 if k % 2 else 5]))
                t += h                                      # (tras el hueco, notas sueltas 2,4 s: entre dos intentos pasan 5 s)
                for j in range(6):
                    e += nota(48 + 2 * j, t + 400 * j, t + 400 * j + 350)
                t += 2350
            if len(huecos) % 2:
                e.append((t + 100, "global", ["CH3", 3]))
            L.caso("H", "%s %s" % (p, nombre), "la nota tras el silencio, a su hora", [(0, m, p)], e, t + 4600,
                   params=[(0, "REVERB", 0), (0, "DELAY", 0), (0, "CHORUS", 0)])
    return L.casos


def guardado(presets, kits):
    """S24-R1: 52 pausas de 2,9 a 3,7 s despues de cambiar un ajuste (se guarda a los 3 s sin voces), y 8 iguales sin cambiar nada (casos
    014 y 015). En cada una: la nota que sigue a la pausa, 900 ms, y 1,7 s despues otra que da el retraso de esa grabacion.
    Correr con --tope 70. Lo lee guardado24.py"""
    L = Lista(presets, kits)
    huecos = [2900 + 50 * (k * 7 % 17) for k in range(52)] + [3000, 3200, 3400, 3600] * 2
    for i in range(0, 60, 4):
        e, t = nota(48, 300, 600), 600                      # t: cuando se solto la ultima
        for k, h in enumerate(huecos[i:i + 4]):
            if i < 52:                                      # (por medio, 5 y de vuelta a 3; entre dos escrituras, mas de 5 s)
                e.append((t + 100, "global", ["CH3", 3 if k % 2 else 5]))
            e += nota(48, t + h, t + h + 900) + nota(55, t + h + 1700, t + h + 2200)
            t += h + 2200
        L.caso("H", "%s %02d" % ("guardado" if i < 52 else "sin cambio", i // 4 + 1), "la nota tras la pausa", [(0, "TINE", "BARK EP")],
               e, t + 700, params=[(0, "REVERB", 0), (0, "DELAY", 0), (0, "CHORUS", 0)])
    return L.casos
