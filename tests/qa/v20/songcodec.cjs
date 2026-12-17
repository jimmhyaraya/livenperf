// SPDX-License-Identifier: GPL-3.0-only
// QA Web 2.0: the song record v4 and v5, decoded on their own (from firmware/src/lnp_song4.h and the 2.0 contract,
// v20-sonidos/contrato-2.0-sonidos.txt §6), NOT from the editor's format.js: an independent check of the conversion.
const SZ = 274, PER = 14, P_LEVEL = 0, P_PAN = 39, P_MUTE = 40;   // (core.h)
const s16 = (b, o) => { const v = b[o] | (b[o + 1] << 8); return v & 0x8000 ? v - 0x10000 : v; };
const i8 = (v) => (v & 0x80 ? v - 256 : v);
const name = (b, o) => String.fromCharCode(...b.slice(o, o + 12)).replace(/\0.*$/, "");
function head(b) { return { used: b[0], ver: b[1], np: b[2], root: b[3], scale: b[4], sig: b[5], rsv0: [b[6], b[7]], bpm: s16(b, 8), swing: s16(b, 10), name: name(b, 12) }; }
function v4(b) {   // lnp_csong_t
  const h = head(b), pl = [];
  for (let n = 0; n < 16; n++) {
    const o = 32 + n * 7, kind = b[o] & 3, mute = !!(b[o] & 0x80), u = b[o + 3] | (b[o + 4] << 8);
    pl.push({ kind, mute, engine: b[o + 1], preset: b[o + 2], user: u, level: b[o + 5], pan: i8(b[o + 6]),
      pattern: n < 7 ? b[24 + n] : 0, arp: n < 7 ? [...b.slice(144 + n * 8, 152 + n * 8)].map(i8) : null });
  }
  return { ...h, drum: b[31], pl, dkit: b[200], dathi: b[201], dp: [...b.slice(202, 266)].map(i8) };
}
function v5(b) {   // contract §6
  const h = head(b), pl = [], arp = [];
  for (let n = 0; n < 16; n++) {
    const o = 24 + n * 7, f = b[o], r = b[o + 1] | (b[o + 2] << 8);
    pl.push({ kind: f & 3, pat: !!(f & 0x40), mute: !!(f & 0x80), user: r & 0x8000 ? r & 0x7fff : 0,
      engine: r & 0x8000 ? null : (r >> 8) & 0x7f, preset: r & 0x8000 ? null : r & 0xff,
      level: b[o + 3], pan: i8(b[o + 4]), pattern: b[o + 5], layer: b[o + 6] ? b[o + 6] - 1 : null });
  }
  for (let k = 0; k < 7; k++) { const o = 136 + k * 9; if (b[o]) arp.push({ place: b[o] - 1, v: [...b.slice(o + 1, o + 9)].map(i8) }); }   // (contract v2: 7 entries)
  return { ...h, pl, arp, rsv: [...b.slice(199, 208)], dkit: b[208], dathi: b[209], dp: [...b.slice(210, 274)].map(i8) };
}
const songsOf = (bank) => Array.from({ length: PER }, (_, i) => bank.slice(i * SZ, (i + 1) * SZ));
const isSong = (b) => b[0] === 0xA6 && (b[1] === 4 || b[1] === 5) && b[12] !== 0;
// a v4 song and the v5 one 2.0 made of it: every difference, as text ([] = the conversion kept everything)
function sameV4V5(a4, b5) {
  const A = v4(a4), B = v5(b5), d = [];
  const eq = (x, y, what) => { if (JSON.stringify(x) !== JSON.stringify(y)) d.push(`${A.name}: ${what} ${JSON.stringify(x)} -> ${JSON.stringify(y)}`); };
  eq(B.ver, 5, "ver");
  for (const k of ["used", "np", "root", "scale", "sig", "bpm", "swing", "name"]) eq(B[k], A[k], k);
  for (let n = 0; n < 16; n++) {
    const p = A.pl[n], q = B.pl[n], P = `place ${n + 1}`;
    if (p.kind === 2 || p.kind === 0) { eq(q.kind, 0, `${P} (v4 ${p.kind === 2 ? "drum place" : "empty"}) kind`); continue; }
    eq(q.kind, 1, `${P} kind`); eq(q.mute, p.mute, `${P} mute`);
    if (p.user) eq(q.user, p.user, `${P} USER slot+1`); else { eq(q.user, 0, `${P} factory`); eq(q.engine, p.engine, `${P} engine`); eq(q.preset, p.preset, `${P} preset`); }
    eq(q.level, p.level, `${P} level`); eq(q.pan, p.pan, `${P} pan`); eq(q.pattern, p.pattern, `${P} pattern`);
    if (p.arp && p.arp.some((x) => x)) { const r = B.arp.find((x) => x.place === n); if (p.arp[0] === 15 || r) eq(r ? r.v : null, p.arp, `${P} arp (MODE PAT)`); }
  }
  eq(B.rsv, [0, 0, 0, 0, 0, 0, 0, 0, 0], "rsv 199-207");
  if (A.drum !== 0xFF && A.pl[A.drum] && A.pl[A.drum].kind === 2) {
    // (contract v2: the drums as 1.4.x plays them: level / pan / mute of its place over the record's values)
    const want = A.dp.slice(), q = A.pl[A.drum];
    if (q.level !== 0xFF) want[P_LEVEL] = q.level; if (q.pan !== -128) want[P_PAN] = q.pan; want[P_MUTE] = q.mute ? 1 : 0;
    eq(B.dkit, A.dkit, "drums kit"); eq(B.dathi, A.dathi, "drums P_AT hi"); eq(B.dp, want, "drums values");
  }
  return d;
}
module.exports = { SZ, PER, v4, v5, songsOf, isSong, sameV4V5 };
