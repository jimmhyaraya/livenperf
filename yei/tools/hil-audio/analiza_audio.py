#!/usr/bin/env python3
# analiza_audio.py - analizador de defectos de audio para LIVEnPERF J Edition (QA). Solo necesita numpy.
# Uso y significado de cada defecto: LEEME-analizador.txt (misma carpeta) o  python3 analiza_audio.py -h
import argparse, csv, glob, json, os, re, struct, sys
import numpy as np
from numpy.lib.stride_tricks import sliding_window_view as swv

# ---------------------------------------------------------------- lectura
def lee_wav(p):
    b = open(p, 'rb').read()
    if b[:4] != b'RIFF' or b[8:12] != b'WAVE': raise ValueError('no es WAV')
    i, fmt, data = 12, None, None
    while i + 8 <= len(b):
        k, n = b[i:i+4], struct.unpack('<I', b[i+4:i+8])[0]
        if k == b'fmt ':
            f = b[i+8:i+8+n]; fmt = list(struct.unpack('<HHIIHH', f[:16]))
            if fmt[0] == 0xFFFE: fmt[0] = struct.unpack('<H', f[24:26])[0]
        elif k == b'data':
            data = b[i+8:i+8+n] if n and i + 8 + n <= len(b) else b[i+8:]; break   # (tamano 0 o cortado: hasta el final)
        i += 8 + n + (n & 1)
    if fmt is None or data is None: raise ValueError('WAV sin fmt o data')
    tag, ch, fs, _, _, bits = fmt
    by = bits // 8; data = data[:len(data) // (by * ch) * by * ch]
    if tag == 3: x = np.frombuffer(data, '<f4' if bits == 32 else '<f8').astype(np.float64)
    elif bits == 16: x = np.frombuffer(data, '<i2') / 32768.0
    elif bits == 24:
        a = np.frombuffer(data, np.uint8).reshape(-1, 3).astype(np.int32)
        x = ((a[:, 0] | a[:, 1] << 8 | a[:, 2] << 16) << 8 >> 8) / 8388608.0
    elif bits == 32: x = np.frombuffer(data, '<i4') / 2147483648.0
    else: raise ValueError('bits %d' % bits)
    x = x.reshape(-1, ch)
    if ch == 1: x = np.repeat(x, 2, 1)
    return x[:, :2].copy(), fs, (bits if tag != 3 else 24)

def lee_audio(p):
    if p.lower().endswith('.wav'): return lee_wav(p)
    x = np.fromfile(p, '<i2'); return (x[:len(x)//2*2].reshape(-1, 2) / 32768.0), 44100, 16

def ev(t, k, *d):
    d = [int(float(v)) for v in d]
    return (float(t), k, d[0] if d else 0, d[1] if len(d) > 1 else 0)

def lee_eventos(p, caso=None):
    """casos/NNN.txt | guion-j-edition.json (con caso) | CSV: [caso,]t_ms,tipo,datos..."""
    if p.endswith('.json'):
        for c in json.load(open(p))['casos']:
            if c['id'] == caso:
                e = [ev(t, 'eng', d[4], d[5]) if k == 'sysex' else ev(t, k, *d) for t, k, d in c['eventos']]
                return c['id'] + '-' + c['nombre'], e
        raise SystemExit('caso %s no esta en %s' % (caso, p))
    if p.endswith('.csv'):
        e = []
        with open(p, newline='') as f:
            r = csv.reader(f); h = [x.strip().lower() for x in next(r)]
            def col(*n): return next((h.index(x) for x in n if x in h), None)
            ci, ti, ki = col('caso', 'id'), col('t_real_ms', 'real_ms', 't_ms', 't', 'ms'), col('tipo', 'evento')
            di = [i for i in range(len(h)) if i > max(ti, ki)]
            for row in r:
                if not row or (caso and ci is not None and row[ci].strip()[:3] != caso): continue
                d = re.findall(r'-?\d+', ' '.join(row[i] for i in di if i < len(row)))
                k = row[ki].strip()
                e.append(ev(row[ti], 'eng', *d[-2:]) if k == 'sysex' else ev(row[ti], k, *d[:2]))
        return caso or os.path.basename(p), e
    L = open(p).read().split('\n'); e = []
    for l in L[1:]:
        w = l.split()
        if len(w) >= 2: e.append(ev(w[0], w[1], *w[2:4]))
    return L[0].split()[0], e

# ---------------------------------------------------------------- utilidades
def dB(a): return 20 * np.log10(np.maximum(a, 1e-7))
def bl(x, n, f): m = len(x) // n; return f(x[:m*n].reshape(m, n), 1)
def ant(b, w, gap):            # maximo de los w bloques anteriores a k-gap
    p = np.concatenate([np.zeros(w + gap), b]); return swv(p, w).max(1)[:len(b)]
def post(b, w, gap): return ant(b[::-1], w, gap)[::-1]

NOTA_ON = ('note_on', 'pad')
CAMBIO = ('pc', 'eng', 'load')

def analiza(x, fs, bits, evs, op):
    """x: (n,2) en +-1. evs: lista (t_ms, tipo, a, b) ya alineada con el audio. -> lista de hallazgos, medidas"""
    H, M = [], {}
    def add(t, clase, valor, texto, sev): H.append(dict(t=round(float(t), 1), clase=clase, valor=round(float(valor), 1), txt=texto, sev=sev))
    n = len(x); N = 32
    if n < fs // 5: return H, dict(corto=1)
    evs = sorted(evs); te = np.array([e[0] for e in evs]) if evs else np.zeros(0)
    ons = np.array([e[0] for e in evs if e[1] in NOTA_ON and (e[1] == 'pad' or e[3] > 0)])
    lat = op.tol                                     # tolerancia del instante (ms): 3 en render, 12+ en grabacion
    def cerca(t):                                    # evento que lo explica: el ultimo en [t-30, t+lat]
        if not len(te): return None
        i = np.searchsorted(te, t + lat) - 1
        if i < 0 or te[i] < t - 30: return None
        j = i
        while j > 0 and te[j-1] == te[i]: j -= 1
        for q in range(j, i + 1):
            if evs[q][1] in CAMBIO: return evs[q]
        return evs[j]
    def nom(e): return '%s %d %d' % (e[1], e[2], e[3]) if e else 'sin evento'
    pk = np.abs(x).max(1); P = bl(pk, N, np.max); tb = np.arange(len(P)) * N * 1000.0 / fs
    ms = lambda q: max(1, int(round(q * fs / 1000 / N)))
    M['pico_dBFS'] = round(float(dB(pk.max())), 1)

    # 1 CLICS: 2a derivada (un escalon de altura A da d2 = A); pico del bloque contra 70 ms antes y 70 ms despues
    d2 = np.zeros(n); d2[2:] = np.abs(x[2:] - 2 * x[1:-1] + x[:-2]).max(1); B = bl(d2, N, np.max)
    w = ms(70); a, d = ant(B, w, 2), post(B, w, 2); floor = max(3.0 / 2 ** (bits - 1), 10 ** (op.piso / 20))
    r = B / np.maximum(np.maximum(a, d), floor)
    nivel = np.maximum(np.maximum(ant(P, ms(40), 0), post(P, ms(40), 0)), P)
    # ataques en frio (referencia): bloque de ataque sin sonido 30 ms antes
    fr = []
    for t in ons:
        k = int(t * fs / 1000 / N); s = slice(max(0, k - ms(lat)), k + ms(30))
        if k > ms(30) and P[max(0, k - ms(lat + 25)):max(1, k - ms(lat))].max() < 10 ** (-60 / 20) and len(B[s]): fr.append(B[s].max())
    ref = max(fr) if fr else None; M['ataque_frio_d2_dBFS'] = round(float(dB(ref)), 1) if ref else None
    k = 0; idx = np.nonzero((r > op.clic) & (B > nivel * 10 ** (op.rel / 20)) & (B > 10 ** (op.min / 20)))[0]
    while k < len(idx):
        j = k
        while j + 1 < len(idx) and idx[j+1] - idx[j] <= ms(3): j += 1
        b = idx[k:j+1][np.argmax(B[idx[k:j+1]])]; t = tb[b]; e = cerca(t); k = j + 1
        rel = dB(B[b]) - dB(nivel[b]); on = len(ons) and ((ons <= t + lat) & (ons >= t - 20)).any()
        tx = 'escalon ~%.0f dBFS (%.0f dB del pico local), x%.1f del entorno; %s' % (dB(B[b]), rel, r[b], nom(e))
        if on and not (e and e[1] in CAMBIO):
            # antes sonaba? (redisparo / robo) o es un ataque desde silencio (natural)
            frio = P[max(0, b - ms(lat + 25)):max(1, b - ms(lat) + 1)].max() < 10 ** (-60 / 20)
            q = B[b] / ref if ref else None
            if frio: add(t, 'ATAQUE', r[b], tx + '; ataque desde silencio (natural)', 0)
            elif q and q < 1.6: add(t, 'ATAQUE', r[b], tx + '; como el ataque en frio (x%.1f)' % q, 0)
            else: add(t, 'CLIC-REDISPARO', r[b], tx + ('; x%.1f del ataque en frio' % q if q else ''), 2 if rel > -26 else 1)
        else: add(t, 'CLIC', r[b], tx, 3 if rel > -20 else 2 if rel > -32 else 1)

    # 2 CORTES EN SECO: el pico de 6 ms despues cae > 40 dB del de 15 ms antes, en < 2 ms
    ha, hd = ant(P, ms(15), 0), post(P, ms(6), ms(1.5)); c = (ha > 10 ** (-50 / 20)) & (hd < ha * 0.01)
    c &= np.concatenate([[False], ~c[:-1]])          # solo el comienzo
    c[len(c) - ms(10):] = False                      # el archivo se acaba: no es un corte
    for b in np.nonzero(c)[0]:
        # la caida entera en 2 ms? el ultimo bloque fuerte
        q = ha[b]; f = np.nonzero(P[max(0, b - ms(12)):b + ms(1.5) + 1] > q * 0.35)[0]
        if len(f) and (b + ms(1.5) - (max(0, b - ms(12)) + f[-1])) * N * 1000 / fs <= 3.6:
            t = tb[b]; e = cerca(t); add(t, 'CORTE', dB(hd[b]) - dB(q), 'de %.0f a %.0f dBFS en < 3 ms; %s' % (dB(q), dB(hd[b]), nom(e)), 1 if e and (e[1] in CAMBIO or (e[1] == 'cc' and e[2] == 120)) else 3)

    # 3 HUECOS (muestras iguales a mitad del sonido) y BLOQUES REPETIDOS
    def borde(i0, i1, u=1.8):                        # un salto en el borde (i0 o i1) que el entorno no tiene (una onda pulso plana no cuenta)
        z = int(0.05 * fs); lo, hi = max(0, i0 - z), min(n, i1 + z); g1 = max(4, int(0.0004 * fs))
        en = np.concatenate([d2[lo:max(lo, i0 - g1)], d2[min(hi, i1 + g1):hi]]); en = max(en.max() if len(en) else 0, floor)
        return max(d2[max(0, i0 - 2):i0 + 4].max(), d2[max(0, i1 - 2):i1 + 4].max() if i1 < n else 0) / en > u
    lsb = 1.5 / 2 ** (bits - 1); eq = (np.abs(np.diff(x, axis=0)).max(1) < lsb / 2).astype(np.int8)
    g = np.diff(np.concatenate([[0], eq, [0]])); s, f = np.nonzero(g == 1)[0], np.nonzero(g == -1)[0]
    for i, j in zip(s, f):
        L = j - i
        if L >= 24 and L < fs // 4:
            q = int(0.004 * fs); an, de = pk[max(0, i - q):i], pk[j + 1:j + 1 + q]
            if len(an) and len(de) and min(an.max(), de.max()) > 10 ** (-50 / 20) and borde(i, j):
                add(i * 1000 / fs, 'HUECO', L * 1000 / fs, '%d muestras quietas (%.1f ms) con sonido antes y despues' % (L, L * 1000 / fs), 3)
    m = x.mean(1)
    for Q in (32, 64, 128, 256, 512):
        QQ = int(round(Q * fs / 44100))
        if n < 4 * QQ: continue
        e2 = np.concatenate([[0], np.cumsum((m[QQ:] - m[:-QQ]) ** 2)]); p2 = np.concatenate([[0], np.cumsum(m ** 2)])
        er = e2[QQ:] - e2[:-QQ]; pw = (p2[2*QQ:] - p2[QQ:-QQ])[:len(er)]; er = er[:len(pw)]
        z = np.sqrt(np.maximum(er, 0) / np.maximum(pw, 1e-12)); ok = pw / QQ > 10 ** (-50 / 10)
        zz = bl(np.where(ok, z, 9), 16, np.min); w2 = max(2, 3 * QQ // 16)
        # entorno: minimo de z a los dos lados (un tono periodico repite siempre y no cuenta)
        inv = 1 / np.maximum(zz, 1e-9); al = np.maximum(ant(inv, 40 + w2, w2), post(inv, 40 + w2, w2))
        for b in np.nonzero((zz < op.rep) & (1 / np.maximum(al, 1e-9) > 12 * np.maximum(zz, op.rep / 4)))[0]:
            i = b * 16
            # la copia va de i + QQ a i + 2 QQ; su borde exacto: el mayor salto en +-24 muestras
            i += QQ; c0 = i + int(np.argmax(d2[i - 24:i + 24])) - 24 if i + QQ + 24 < n else i
            if not borde(c0, c0 + QQ, 1.5): continue
            if len(H) and any(h['clase'] == 'REPETICION' and abs(h['t'] - i * 1000 / fs) < 12 for h in H): continue
            add(i * 1000 / fs, 'REPETICION', Q, 'bloque de %d muestras repetido (error %.0f dB)' % (Q, dB(zz[b])), 3)

    # 4 SATURACION: tope y mesetas
    fsN = 1 - 2.0 / 2 ** (bits - 1); tope = int((pk >= fsN).sum()); M['muestras_en_tope'] = tope
    mes = 0; tm = 0
    for cH in (0, 1):
        y = np.abs(x[:, cH]); q = (y[1:-1] == y[:-2]) & (y[1:-1] == y[2:]) & (y[1:-1] > 0.4) & (y[1:-1] >= 0.98 * pk.max())
        mes += int(q.sum()); tm = tm or (np.nonzero(q)[0][0] * 1000 / fs if q.any() else 0)
    M['mesetas'] = mes
    if tope: add(np.argmax(pk >= fsN) * 1000 / fs, 'SATURACION', tope, '%d muestras en el tope digital' % tope, 3 if tope > 20 else 2)
    elif mes > 8: add(tm, 'MESETAS', mes, '%d muestras planas en el pico (recorte)' % mes, 2)

    # 5 DC (media de 0,5 s, el sonido grave promedia a cero con ventana)
    W = fs // 2; han = np.hanning(W); han /= han.sum(); dcs = [np.abs((x[i:i+W] * han[:, None]).sum(0)).max() for i in range(0, n - W + 1, W // 2)]
    if dcs:
        M['dc_max_dBFS'] = round(float(dB(max(dcs))), 1)
        if max(dcs) > 10 ** (-46 / 20): add(int(np.argmax(dcs)) * 250, 'DC', dB(max(dcs)), 'DC de %.0f dBFS' % dB(max(dcs)), 1)

    # 6 FINAL: ruido, silbido o nota colgada
    offs = [e[0] for e in evs if e[1] in ('note_on', 'note_off', 'pad', 'cc', 'pc', 'eng')]
    if offs and n * 1000 / fs - max(offs) > 1400:
        u = x[-int(0.5 * fs):]; v = x[-int(1.0 * fs):-int(0.5 * fs)]; ru, rv = [np.sqrt((q ** 2).mean()) for q in (u - u.mean(0), v - v.mean(0))]
        M['final_dBFS'] = round(float(dB(ru)), 1); M['final_pendiente_dB_s'] = round(float((dB(ru) - dB(rv)) * 2), 1)
        S = np.abs(np.fft.rfft((u[:, 0] + u[:, 1]) * np.hanning(len(u)))); q = int(np.argmax(S[8:])) + 8
        ton = dB(S[q]) - dB(np.median(S[8:]))
        if dB(ru) > op.fin:
            quieto = dB(ru) - dB(rv) > -1.5
            add(n * 1000 / fs - 500, 'COLGADA' if quieto else 'COLA-LARGA', dB(ru), 'al final queda %.0f dBFS (%+.1f dB/s), pico en %.0f Hz (%.0f dB sobre el fondo)' % (dB(ru), (dB(ru) - dB(rv)) * 2, q * fs / len(u), ton), 3 if quieto else 0)

    # 7 CREMALLERA: durante un barrido (mismo CC o bend, >= 12 mensajes seguidos a < 40 ms), la 2a derivada late al ritmo de los mensajes
    i = 0
    while i < len(evs):
        if evs[i][1] not in ('cc', 'bend', 'aftertouch'): i += 1; continue
        key = (evs[i][1], evs[i][2] if evs[i][1] == 'cc' else 0); T = [evs[i][0]]; j = i + 1
        while j < len(evs) and evs[j][0] - T[-1] < 40:
            if evs[j][1] == key[0] and (key[0] != 'cc' or evs[j][2] == key[1]): T.append(evs[j][0])
            j += 1
        if len(T) >= 12:
            per = (T[-1] - T[0]) / (len(T) - 1); a0, a1 = int(T[0] * fs / 1000), min(n, int(T[-1] * fs / 1000))
            y = d2[a0:a1]; hop = max(1, int(round(per * fs / 1000 / 16))); yy = bl(y, hop, np.max); f0 = len(yy) * hop / (per * fs / 1000)
            if len(yy) > 64:
                loc = np.convolve(yy, np.ones(33) / 33, 'same'); z = (yy / np.maximum(loc, floor) - 1) * np.hanning(len(yy)); S = np.abs(np.fft.rfft(z)); c0 = int(round(f0))
                if 8 < c0 < len(S) - 4:
                    pks = S[c0-1:c0+2].max(); al = np.median(S[max(1, c0 - 60):c0 + 60]); zip_ = dB(pks) - dB(al)
                    prof = pks * 4 / len(yy)          # profundidad de la modulacion a ese ritmo (0..)
                    rel = dB(yy.max()) - dB(np.abs(x[a0:a1]).max())
                    M.setdefault('cremallera', []).append(('%s%s' % key, round(float(zip_), 1), round(float(prof), 2)))
                    if zip_ > 16 and prof > 0.35 and rel > -50: add(T[0], 'CREMALLERA', zip_, '%s %s: la aspereza late a %.0f Hz (+%.0f dB, prof %.2f)' % (key[0], key[1], 1000 / per, zip_, prof), 1 if prof < 0.8 else 2)
        i = j

    # 8 SALTO DE NIVEL en cambios de preset o sinte (mediana de energia 300 ms antes y 250 ms despues)
    pw = (x ** 2).mean(1); cs = np.concatenate([[0], np.cumsum(pw)])
    rms = lambda a, b: np.sqrt(max(0.0, (cs[int(b)] - cs[int(a)]) / max(1, int(b) - int(a))))
    for t, k_, a_, b_ in evs:
        i = t * fs / 1000
        if k_ in CAMBIO and t > 600 and i + 0.35 * fs < n and i > 0.3 * fs:
            A, D = rms(i - 0.25 * fs, i - 0.01 * fs), rms(i + 0.08 * fs, i + 0.33 * fs)
            if A > 1e-3: M.setdefault('saltos_dB', []).append((round(t), round(float(dB(D) - dB(A)), 1)))
            if A > 1e-3 and dB(D) - dB(A) > 10: add(t, 'SALTO-NIVEL', dB(D) - dB(A), 'el sonido nuevo entra %.0f dB mas fuerte' % (dB(D) - dB(A)), 1)

    # 9 ALIAS: una sola nota aguda (>= 84) sostenida >= 400 ms: parciales por debajo de la fundamental
    act = {}
    for e in evs:
        if e[1] == 'note_on' and e[3] > 0: act[e[2]] = e[0]
        elif e[1] == 'note_off' and e[2] in act:
            t0, t1 = act.pop(e[2]), e[0]
            if e[2] >= 84 and t1 - t0 >= 400 and not act:
                s = m[int((t0 + 150) * fs / 1000):int(t1 * fs / 1000)]
                if len(s) > 8192 and np.abs(s).max() > 1e-3:
                    S = np.abs(np.fft.rfft(s * np.blackman(len(s)))); fq = np.arange(len(S)) * fs / len(s); f0 = 440 * 2 ** ((e[2] - 69) / 12)
                    tot = np.sqrt((S ** 2).sum()); bad = (fq > 40) & (fq < f0 * 2.2)
                    for h in (.125, .25, .5, .75, 1, 1.5, 2): bad &= np.abs(fq / (f0 * h) - 1) > 0.045
                    al = dB(np.sqrt((S[bad] ** 2).sum())) - dB(tot); M['alias_dB'] = round(float(al), 1); q = np.argmax(np.where(bad, S, 0))
                    if al > -40: add(t0, 'ALIAS', al, 'nota %d: energia fuera de los armonicos %.0f dB, mayor en %.0f Hz' % (e[2], al, fq[q]), 1)
    return sorted(H, key=lambda h: h['t']), M

def alinea(x, fs, evs):
    """desfase (ms) entre los eventos y la grabacion: primer sonido (sobre el ruido) contra la primera nota"""
    on = [e[0] for e in evs if e[1] in NOTA_ON]
    if not on: return 0.0
    x = x - np.median(x[:max(8, int(0.1 * fs))], 0)      # (la DC de la entrada no es sonido)
    P = bl(np.abs(x).max(1), 32, np.max); base = np.median(P[:max(8, int(0.15 * fs / 32))]); q = np.nonzero(P > max(base * 8, 10 ** (-50 / 20)))[0]
    return float(q[0] * 32 * 1000 / fs - on[0]) if len(q) else 0.0

def compara(x, fs, y, fy, off):
    """grabacion x contra render y: envolvente por 10 ms, igualada en nivel; tramos > 9 dB distintos durante >= 60 ms"""
    e = lambda z, f: np.sqrt(np.maximum(bl((z ** 2).mean(1), f // 100, np.mean), 1e-12))
    a, b = e(x, fs), e(y, fy); s = int(round(off / 10)); a = a[max(0, s):]; b = b[max(0, -s):]; n = min(len(a), len(b)); a, b = a[:n], b[:n]
    v = b > 10 ** (-45 / 20)
    if v.sum() < 20: return [], 0.0
    g = float(np.median(dB(a[v]) - dB(b[v]))); d = dB(a) - dB(b) - g; out = []
    bad = (np.abs(d) > 9) & (v | (dB(a) - g > -45)); i = 0
    while i < n:
        j = i
        while j < n and bad[j]: j += 1
        if j - i >= 6: out.append(dict(t=round(i * 10.0 + off, 1), clase='DISTINTO-DEL-RENDER', valor=round(float(np.median(d[i:j])), 1), txt='%+.0f dB contra el render durante %d ms' % (np.median(d[i:j]), (j - i) * 10), sev=2))
        i = max(j, i + 1)
    return out, g

def opciones(a=None):
    p = argparse.ArgumentParser(description='Busca clics, cortes, huecos, bloques repetidos, saturacion, DC, notas colgadas, cremallera, saltos de nivel y alias.')
    p.add_argument('audio', nargs='*', help='s16 (44,1 kHz estereo) o WAV 16/24/32 bit; NNN.s16 o NNN-nombre.wav')
    p.add_argument('--eventos', help='carpeta casos/, un NNN.txt, guion-j-edition.json o CSV con el instante real')
    p.add_argument('--ref', help='carpeta con NNN.s16 (render): compara nivel tramo a tramo')
    p.add_argument('--grabacion', action='store_true', help='grabacion real: alinea solo, tolerancia 15 ms, piso de ruido -66 dBFS')
    p.add_argument('--desfase', type=float, help='ms que la grabacion va atrasada (en vez de alinear solo)')
    p.add_argument('--tol', type=float, default=3); p.add_argument('--clic', type=float, default=3.0, help='veces sobre el entorno')
    p.add_argument('--rel', type=float, default=-40, help='dB bajo el pico local'); p.add_argument('--min', type=float, default=-60, help='dBFS minimo del escalon')
    p.add_argument('--piso', type=float, default=-80); p.add_argument('--fin', type=float, default=-66); p.add_argument('--rep', type=float, default=0.01)
    p.add_argument('--todo', action='store_true', help='lista tambien lo natural (sev 0)'); p.add_argument('--json', help='guarda todo en este archivo')
    o = p.parse_args(a)
    if o.grabacion:
        o.tol = max(o.tol, 15); o.piso = max(o.piso, -66); o.fin = max(o.fin, -58); o.rep = max(o.rep, 0.03)
    return o

def main():
    op = opciones(); todo = []; cuenta = {}
    F = sorted(sum([glob.glob(os.path.join(a, '*.s16')) + glob.glob(os.path.join(a, '*.wav')) if os.path.isdir(a) else [a] for a in op.audio], []))
    if not F: raise SystemExit('sin audio (-h: ayuda)')
    for f in F:
        cid = re.match(r'\d{3}', os.path.basename(f)); cid = cid.group(0) if cid else None
        x, fs, bits = lee_audio(f); nombre, evs = os.path.basename(f), []
        if op.eventos:
            p = os.path.join(op.eventos, '%s.txt' % cid) if os.path.isdir(op.eventos) else op.eventos
            nombre, evs = lee_eventos(p, cid)
        off = op.desfase if op.desfase is not None else alinea(x, fs, evs) if op.grabacion else 0.0
        evs = [(e[0] + off, *e[1:]) for e in evs]; H, M = analiza(x, fs, bits, evs, op)
        if off: M['desfase_ms'] = round(off, 1)
        if op.ref and cid:
            y, fy, _ = lee_audio(os.path.join(op.ref, cid + '.s16')); R, g = compara(x, fs, y, fy, off); H += R; M['ganancia_vs_render_dB'] = round(g, 1)
        todo.append(dict(archivo=f, caso=nombre, fs=fs, bits=bits, medidas=M, hallazgos=H))
        S = [h for h in H if h['sev'] or op.todo]; print('%s %s  %s' % ('MAL' if any(h['sev'] >= 2 for h in H) else 'rev' if S else 'ok ', nombre, ' '.join('%s=%s' % (k, v) for k, v in M.items() if k in ('pico_dBFS', 'final_dBFS', 'desfase_ms', 'alias_dB', 'muestras_en_tope') and v is not None)))
        for h in S:
            print('    [%d] %8.1f ms  %-15s %s' % (h['sev'], h['t'], h['clase'], h['txt'])); cuenta[h['clase']] = cuenta.get(h['clase'], 0) + 1
    print('TOTAL %d archivos; hallazgos: %s' % (len(F), ', '.join('%s %d' % k for k in sorted(cuenta.items())) or 'ninguno'))
    if op.json: json.dump(todo, open(op.json, 'w'), ensure_ascii=False, indent=0)
if __name__ == '__main__': main()
