#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Modules no compiler gives (tests/fw.sh; after the Auditor's probes).
#   make.py start IN.wasm OUT.wasm     its exported function "evil" (a loop with no end) as the start section
#   make.py worker IN.wasm OUT.wasm    its "evil_worker" exported as vibe_wasm_worker
#   make.py big MB OUT.wasm            one function of so many MB with 2000 locals: minutes and gigabytes to compile
import sys

def leb(b, i):
    v = s = 0
    while True:
        c = b[i]; i += 1; v |= (c & 127) << s; s += 7
        if c < 128:
            return v, i

def enc(v):
    o = b''
    while True:
        c = v & 127; v >>= 7; o += bytes([c | (128 if v else 0)])
        if not v:
            return o

def sec(t, d):
    return bytes([t]) + enc(len(d)) + d

if sys.argv[1] in ('start', 'worker'):
    b = open(sys.argv[2], 'rb').read(); i = 8; secs = []; fn = {}
    while i < len(b):
        n, j = leb(b, i + 1); secs.append((b[i], b[j:j + n])); i = j + n
    d = dict(secs)[7]; n, k = leb(d, 0)
    for _ in range(n):
        l, k = leb(d, k); name = d[k:k + l]; kind = d[k + l:k + l + 1]; x, k = leb(d, k + l + 1); fn[name] = (kind, x)
    if sys.argv[1] == 'worker':
        fn[b'vibe_wasm_worker'] = fn[b'evil_worker']
        secs = [(t, enc(n) + b''.join(enc(len(a)) + a + k + enc(x) for a, (k, x) in fn.items())) if t == 7 else (t, d) for t, d in secs]
    out = b[:8]; done = sys.argv[1] == 'worker'
    for t, d in secs:
        if t == 8 and sys.argv[1] == 'start':
            continue                                 # (the linker's own: it sets the shared memory up)
        if t in (9, 10, 12) and not done:
            out += sec(8, enc(fn[b'evil'][1])); done = True
        out += sec(t, d)
else:
    nl = 2000
    unit = b''.join(b'\x20' + enc(i) + b'\x04\x40\x20' + enc(i * 7 % nl) + b'\x20' + enc(i * 13 % nl) + b'\x6a\x21' + enc(i * 31 % nl) + b'\x0b' for i in range(nl))
    f = b'\x01' + enc(nl) + b'\x7f' + unit * max(1, int(float(sys.argv[2]) * 1e6) // len(unit)) + b'\x0b'
    out = b'\0asm\1\0\0\0' + sec(1, b'\x01\x60\x00\x00') + sec(3, b'\x01\x00') + sec(5, b'\x01\x01\x01\x02') + sec(10, b'\x01' + enc(len(f)) + f)
open(sys.argv[3], 'wb').write(out)
