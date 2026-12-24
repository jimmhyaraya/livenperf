// SPDX-License-Identifier: GPL-3.0-only
// A whole memory of one version opened by a later one: every USER sound, the 27 banks (432 places), favourites and
// velocities the same; each USER sound heard; the later one stores and saves, starts again, and the rest is as it was.
//   for x in OLDTREE:old .:new; do sh targets/vibe/tests/mem25_build.sh ${x%:*} build/mem25/${x#*:}.wasm; done
//   node targets/vibe/tests/mem25.mjs build/mem25/old.wasm build/mem25/new.wasm [report.tsv]
import fs from 'fs';
const [, , oldW, newW, rep] = process.argv, files = new Map(), dec = new TextDecoder();
let e, io, fails = 0;
const ok = (c, m) => { if (!c) fails++; console.log(`${c ? 'ok  ' : 'FAIL'} ${m}`); };
const boot = (w) => { let inst; inst = new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync(w)), { env: { vibe_host_log: () => {}, vibe_host_request: () => {},
  vibe_host_store: (op, np, nl, dp, len) => { const name = Buffer.from(inst.exports.memory.buffer, np, nl).toString(), f = files.get(name);
    if (op === 0) { if (!f) return -1; const n = Math.min(len, f.length); new Uint8Array(inst.exports.memory.buffer, dp, n).set(f.subarray(0, n)); return n; }
    if (op === 1) { files.set(name, Buffer.from(new Uint8Array(inst.exports.memory.buffer, dp, len).slice())); return 0; }
    if (op === 2) return f ? f.length : -1; if (op === 3) { files.delete(name); return 0; } if (op === 4) return 0; return -1; } } });
  e = inst.exports; e.vibe_wasm_init(48000); io = e.vibe_wasm_io(); run(2.5); };
const run = (s) => { let pk = 0; for (let i = Math.max(1, Math.round(s * 375)); i > 0; i--) { e.vibe_wasm_audio(128, 0); for (const v of new Float32Array(e.memory.buffer, io + 1024, 256)) pk = Math.max(pk, Math.abs(v)); if (i % 12 === 0) e.vibe_wasm_draw(); } return pk; };
const str = (n) => dec.decode(new Uint8Array(e.memory.buffer, e.m_ptr(), n).slice());
const btn = (id) => { e.vibe_wasm_event(3, id, 1, 0, 0); run(0.06); e.vibe_wasm_event(3, id, 0, 0, 0); run(0.15); };
const midi = (a, b, c) => e.vibe_wasm_event(5, 0, 0, 0, a | b << 8 | c << 16);
const tell = () => { const L = str(e.m_tell()).trim().split('\n'); return { U: L.filter((l) => l.startsWith('U ')), B: L.filter((l) => l.startsWith('B ')), rest: Object.fromEntries(L.filter((l) => !/^[UB] /.test(l)).map((l) => [l.split(' ')[0], l])) }; };
const places = () => { const o = []; for (let k = 0; k < 27; k++) for (let n = 0; n < 16; n++) o.push(str(e.m_place(k, n))); return o; };
const raw = (l) => l.split(' ')[2], same = (a, b) => a.filter((x, i) => x !== b[i]).length;

boot(oldW); btn(16); ok(e.m_busy() === 256, 'the old one: may write');
const fu = e.m_fill_user(); ok((fu & 65535) === 0 && fu >>> 16 === e.m_users(), `the old one: ${fu >>> 16} USER sounds stored, ${fu & 65535} refused`);
ok(e.m_fill_banks() === 0, 'the old one: 27 banks'); ok(e.m_fill_rest() === 0, 'the old one: favourites, velocities'); run(8);
const a = tell(), pa = places(); ok(a.U.every((l) => !l.endsWith('empty')) && a.B.every((l) => l.split(' ').pop().length > 500), 'the old one: every place full');
boot(oldW); const a2 = tell(); ok(!same(a.U, a2.U) && !same(a.B, a2.B), 'the old one, started again: the same');
const img = new Map([...files].map(([k, v]) => [k, Buffer.from(v)]));

boot(newW); const b = tell(), pb = places();
ok(same(a.U.map(raw), b.U.map(raw)) === 0, `opened by the new one: ${b.U.length} USER records byte for byte`);
ok(same(a.B, b.B) === 0, 'the 27 banks byte for byte');
for (const k of ['FAV', 'VELD', 'SET']) ok(a.rest[k] === b.rest[k], `${k} the same${a.rest[k] === b.rest[k] ? '' : `: ${a.rest[k]} -> ${b.rest[k]}`}`);
{ const v = (l) => { const n = l.trim().split(/\s+/).slice(1).map(Number), o = {}; for (let i = 0; i + 3 < n.length; i += 4) o[n[i]] = n.slice(i + 1, i + 4).join(); return o; }, x = v(a.rest.VEL), y = v(b.rest.VEL), bad = Object.keys(x).filter((k) => x[k] !== y[k]); ok(!bad.length, `VEL: ${Object.keys(x).length} engines' velocities the same${bad.map((k) => ` ${k}: ${x[k]} -> ${y[k]}`)}`); }
ok(!pb.some((p) => /GONE/.test(p)), `432 places: none without a sound [${pb.filter((p) => /GONE/.test(p)).slice(0, 4)}]`);
ok(pa.every((p, i) => !p.startsWith('USER') || p === pb[i]), 'the places with a USER sound: the same one');
const fac = new Map(); pa.forEach((p, i) => { if (!p.startsWith('USER')) fac.set(p, pb[i]); });
const cut = (p) => p.replace(/^\d+ \d+ /, ''), ch = [...fac].filter(([x, y]) => { const n = cut(x).split('/')[1], q = cut(y).split('/')[1]; return n !== q; });
console.log(`     ${fac.size} factory sounds in the banks, ${ch.length} are another one now`);
// the engines that did not change: every value of every USER sound the same
{ const un = new Set(a.U.map((l) => l.split(' ')[3]).filter((x) => ![2, 7, 9, 12, 13, 14, 25].includes(+x))); let n = 0, bad = 0; a.U.forEach((l, i) => { if (un.has(l.split(' ')[3])) { n++; if (l.split(' | ')[1] !== b.U[i].split(' | ')[1]) { bad++; if (bad < 4) console.log('    ', l.slice(-420), '\n    ', b.U[i].slice(-420)); } } }); ok(!bad, `${n} USER sounds of the engines kept: the same values (${bad} not)`); }
// each USER sound heard
const mute = [], loud = []; const N = e.m_users();
for (let k = 0; k < N; k++) { e.m_load(k); run(0.03); midi(0x90, 60, 100); let p = run(0.35); if (p < 0.002) p = run(0.65); midi(0x80, 60, 0); run(0.1); if (p < 0.002) mute.push(k);   /* (a slow attack: M13122, a CZ-1, 0.0018 then 0.05) */ if (!(p <= 1.0)) loud.push(k); }
const quiet = (W) => { files.clear(); for (const [k, v] of img) files.set(k, Buffer.from(v)); boot(W); return mute.filter((k) => { e.m_load(k); run(0.03); midi(0x90, 60, 100); const p = Math.max(run(0.35), run(0.65)); midi(0x80, 60, 0); run(0.1); return p >= 0.004; }); };   // (well heard there: M13255 is 0.0019 to 0.0022 in 2.3.1, 2.6 and 2.7)
const was = quiet(oldW), nm = (k) => `${k + 1}:${a.U[k].split(' | ')[0].split(' ').slice(3).join(' ')}`;
ok(!was.length, `${N} USER sounds played: ${mute.length} silent in 1 s, ${was.length} of them heard in the old one [${was.slice(0, 12).map(nm)}]`); ok(!loud.length, `none past full scale [${loud.slice(0, 5)}]`);
// the new one writes, starts again
files.clear(); for (const [k, v] of img) files.set(k, Buffer.from(v)); boot(newW); btn(16); e.m_load(10); run(0.2); ok(e.m_store(11) === 0, 'the new one: a USER sound stored'); e.m_open_bank(3); run(1); e.m_save(77); run(8); boot(newW); const c = tell();
const du = c.U.map((l, i) => raw(l) !== raw(a.U[i]) ? i : -1).filter((i) => i >= 0), db = c.B.map((l, i) => l !== a.B[i] ? i : -1).filter((i) => i >= 0);
ok(du.join() === '11' && c.U[11].includes('STORED NOW'), `started again: only that one is another [${du}]`); ok(db.join() === '3', `the banks: only the one saved [${db}]`);
{ const x = c.U[11].split(' | ')[1], y = c.U[10].split(' | ')[1]; const X = x.trim().split(' '), Y = y.trim().split(' '), w = X.map((v, i) => v !== Y[i] && !e.m_kept(i) ? `${i}: ${Y[i]} -> ${v}` : '').filter(Boolean); ok(!w.length, `and it has the values of the one it came from [${w}]`); }
// and back to the old one
boot(oldW); const d = tell(), lost = d.U.map((l, i) => i !== 11 && raw(l) !== raw(a.U[i]) ? i : -1).filter((i) => i >= 0); ok(!lost.length && d.B.every((l, i) => i === 3 || l === a.B[i]), `back in the old one: the rest as it was [${lost}]`);
if (rep) fs.writeFileSync(rep, [...fac].map(([x, y]) => `${x}\t${y}`).join('\n') + '\n');
console.log(fails ? `mem25: ${fails} FAILED` : 'mem25: PASSED'); process.exit(fails ? 1 : 0);
