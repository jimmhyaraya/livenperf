// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// LIVEnPERF editor: a simulated FM-1 that answers the contract v1 (INFO, PING, BK_LIST / GET / PUT of objects 40..49) with
// the firmware's structural checks (Developer's reply to the contract, 7a). For the DEMO mode and the tests; the real
// check is the emulator (docs/emu), which runs the firmware itself.
import { CMD, Reader, frame, unframe, crc32, u35enc, u35dec, pack7, unpack7 } from "./proto.js?v=36130182";
import { LNP, OFF, SDIV, SIG, SCALE, encodeSong, encodeBank, encodeSetobj, decodeSetobj, emptySong } from "./format.js?v=36130182";

const NENG = 12, PCOUNT = 71;
const DEMO = [   // Jim's set (2026-12-04): name, BPM, key, minor
  ["CONVERSION", 125, 11, 1], ["HUIR DE HORA", 125, 11, 1], ["PARABIEN", 123, 2, 1], ["MAMA MIRA", 118, 2, 1],
  ["JORNALERO", 100, 0, 0], ["CANSADO", 113, 2, 1], ["HACIA FINAL", 140, 0, 0], ["OPORTUNIDAD", 103, 11, 1],
  ["DE VOLAR", 120, 7, 0], ["QUEDATE", 110, 7, 1], ["VAGA EN TREN", 138, 4, 0], ["INTERMITENC", 130, 11, 1],
  ["BELLEZA", 155, 7, 1], ["COMO SOY YO", 84, 0, 0], ["FUERA DE AQU", 147, 5, 0], ["SE TE HACE T", 126, 0, 1]];

export function demoObjects() {
  const songs = [];
  for (let k = 0; k < LNP.SONGS; k++) {
    const s = emptySong(k), d = DEMO[k];
    if (d) {
      Object.assign(s, { used: true, ver: LNP.VER, np: PCOUNT, name: d[0], bpm: d[1], root: d[2], scale: d[3] ? 2 : 1, sig: 0, swing: 0 });
      s.snd = s.snd.map((x, i) => ({ kind: i < 3 ? 1 : i === 3 ? 2 : 0, engine: i < 3 ? i : 0, preset: i, user: 0,
        name: ["BASS", "PAD", "LEAD", "DRUMS", "", "", ""][i], p: new Array(LNP.UP_PMAX).fill(0) }));
    }
    songs.push(s);
  }
  const objs = new Map();
  for (let b = 0; b < LNP.BANKS; b++) objs.set(LNP.OBJ_SONG0 + b, encodeBank(songs.slice(b * 3, b * 3 + 3)));
  const so = decodeSetobj(null);
  so.set.slot = DEMO.map((_, i) => i);
  so.scn[0][1] = { used: true, snd: [0, 1, 0xFF], drum: 1, arp: [0, 0, 0], dry: 0, name: "VERSE", col: 2, fill: 0 };
  so.scn[0][2] = { used: true, snd: [0, 1, 2], drum: 1, arp: [0, 0, 0], dry: 0, name: "CHORUS", col: 4, fill: 1 };
  so.scn[0][0].name = "INTRO";
  objs.set(LNP.OBJ_SETLIST, encodeSetobj(so));
  // the rest of a unit, as BK_LIST names it (full backup): the settings, SLOOP's projects (empty), the preset banks
  // and the FM6 bank (empty), the SYN kits, the sample slots (empty)
  const fill = (n, seed) => Uint8Array.from({ length: n }, (_, i) => (i * 31 + seed) & 255);
  objs.set(1, fill(220, 1));
  for (const id of [2, 3, 4, 5, 6, 7, 8, 32, 33, 34]) objs.set(id, new Uint8Array(0));
  objs.set(9, fill(1464, 9));
  objs.set(50, new Uint8Array(32).fill(0xFF));                // (the LIBRARY favourites: none)
  return objs;
}

const printable = (b, o, n) => { let i = 0; for (; i < n && b[o + i]; i++) if (b[o + i] < 32 || b[o + i] > 126) return false; for (; i < n; i++) if (b[o + i]) return false; return true; };
// the firmware's structural checks (rc 2), contract 7a
export function validObject(id, d) {
  const v = new DataView(d.buffer, d.byteOffset, d.byteLength);
  if (id >= LNP.OBJ_SONG0 && id < LNP.OBJ_SONG0 + LNP.BANKS) {
    if (d.length !== LNP.BANK_SIZE) return "bank length";
    for (let i = 0; i < LNP.PER_BANK; i++) {
      const s = d.subarray(i * LNP.SONG_SIZE), O = OFF.song;
      if (s[0] === 0) continue;
      if (s[0] !== LNP.USED) return "used";
      if (s[O.ver] !== 1 && s[O.ver] !== 2) return "ver";
      if (s[O.np] < 8 || s[O.np] > LNP.UP_PMAX) return "np";
      if (!printable(s, O.name, 12)) return "song name";
      for (let k = 0; k < LNP.SND; k++) {
        const o = O.snd + k * LNP.SND_SIZE;
        if (s[o] > 2 || (s[o] === 1 && s[o + 1] >= NENG)) return "sound kind/engine";
        for (let j = 0; j < 8; j++) if (s[o + 4 + j] > 127) return "sound name";
        if (s[O.plen + k] > LNP.ARP_PATN) return "plen";
        for (let j = 0; j < LNP.ARP_PATN; j++) if (s[O.pat + k * LNP.ARP_PATN + j] >= 128) return "pat note";
      }
    }
    return null;
  }
  if (id === LNP.OBJ_SETLIST) {
    const S = LNP.SETOBJ;
    if (d.length !== S.size && d.length !== S.sizeRmt) return "setlist length";
    if (v.getUint32(0, true) !== LNP.SET_MAGIC) return "magic";
    if (d[4] > LNP.SETMAX) return "n";
    for (let i = 0; i < d[4]; i++) if (d[8 + i] >= LNP.SONGS) return "slot";
    if (d[6] > 16) return "show channel";
    if (d[S.ped + LNP.PA0] !== LNP.PED_OK) return "ped mark";
    if (d[S.ext] !== LNP.EXT_OK || d[S.ext + 1] > 3 || d[S.ext + 2] > 1) return "ext";
    for (let k = 0; k < LNP.SONGS * LNP.SCN; k++) {
      const p = S.scn + k * LNP.SCN_SIZE;
      if (d[p] !== LNP.SCN_USED) continue;
      for (let t = 0; t < 3; t++) if (d[p + 1 + t] >= LNP.SND && d[p + 1 + t] !== LNP.NONE) return "scene sound";
      for (let j = 0; j < 6; j++) if (d[p + 9 + j] > 127) return "scene name";
      if ((d[p + 15] & 15) > 8 || (d[p + 15] & 0x70)) return "scene colour";
    }
    for (let g = 0; g < LNP.UGR; g++) { const p = S.ugr + g * LNP.UGR_SIZE; if (d[p] >= 1 && d[p] <= 16 && d[p + 1] >= SDIV.length) return "groove div"; }
    return null;
  }
  if (id === 50) return d.length === 32 ? null : "favourites length";
  if (id >= 1 && id <= 11) return null;                        // (SLOOP's objects: the firmware's own checks)
  return "id";
}
// a sample header as the firmware checks it at SMP_END (editor.c ed_smp_end): "FSMP", version 1, zones 1..16, the data's CRC
function sampleHeader(h, data) {
  const v = new DataView(h.buffer, h.byteOffset, h.byteLength);
  if (h.length !== 480 || v.getUint32(0, true) !== 0x504D5346 || v.getUint16(4, true) !== 1 || !h[6] || h[6] > 16) return 2;
  const len = v.getUint32(16, true);
  if (len > data.length) return 2;
  return crc32(data.subarray(0, len)) === v.getUint32(20, true) ? 0 : 3;
}

// -> {send(bytes), onmessage}: a MIDI port pair in one object
export function makeMockDevice(opts = {}) {
  const objs = opts.objects || demoObjects();
  const dev = { objs, playing: false, writes: 0, onmessage: null, put: null, log: [] };
  const reply = (cmd, args) => setTimeout(() => dev.onmessage && dev.onmessage(Uint8Array.from(frame(cmd, args))), opts.latency ?? 2);
  dev.send = (bytes) => {
    const f = unframe(bytes);
    if (!f) return;
    const r = new Reader(f.a);
    dev.log.push(f.cmd);
    switch (f.cmd) {
      case CMD.INFO: {
        const s = (t) => [...Array.from(t, (c) => c.charCodeAt(0)), 0];
        const engines = ["ANALOG", "FM", "WAVE", "PLUCK", "SAMPLE", "GRAIN", "FM6", "LOFI", "PHYS", "CHIP", "ORGAN", "STRING"];
        reply(CMD.INFO, [...s("FELUCCA SLOOP 2.8.5"), NENG, PCOUNT, 45, 64, 63, ...engines.flatMap(s), 4, 12,
          ...(opts.legacy ? [] : [opts.lnp ?? 1, LNP.VER, 3])]);
        return;
      }
      case CMD.PING: reply(CMD.PING, [0]); return;
      case CMD.SMP_BEGIN: case CMD.SMP_ERASE: {
        const k = r.b();
        if (k >= 3) return;                                       // (USR4: the songs' flash; no reply, as the firmware)
        const rc = dev.playing ? 3 : dev.show ? 6 : 0;
        if (!rc) { objs.set(32 + k, new Uint8Array(0)); dev.smp = f.cmd === CMD.SMP_BEGIN ? { k, data: new Uint8Array(0x14000 - 512).fill(0xFF), max: 0 } : null; }
        reply(f.cmd, [k, rc]); return;
      }
      case CMD.SMP_WRITE: {
        const k = r.b(), a1 = r.b(), a2 = r.b(), a3 = r.b(), off = a1 | (a2 << 7) | (a3 << 14), data = unpack7(f.a.slice(r.i));
        const rc = off < 512 || (off & 255) || !data.length ? 1 : !dev.smp || dev.smp.k !== k ? 4 : dev.playing || dev.show ? (dev.smp = null, 4) : 0;
        if (!rc) { dev.smp.data.set(data, off - 512); dev.smp.max = Math.max(dev.smp.max, off - 512 + data.length); }
        reply(CMD.SMP_WRITE, [k, a1, a2, a3, rc]); return;
      }
      case CMD.SMP_END: {
        const k = r.b(), hdr = unpack7(f.a.slice(r.i));
        if (!dev.smp || dev.smp.k !== k || dev.playing || dev.show) { dev.smp = null; reply(CMD.SMP_END, [k, 6]); return; }
        const rc = sampleHeader(hdr, dev.smp.data);
        if (!rc) {
          const len = new DataView(hdr.buffer, hdr.byteOffset).getUint32(16, true), o = new Uint8Array(512 + len).fill(0xFF);
          o.set(hdr); o.set(dev.smp.data.subarray(0, len), 512); objs.set(32 + k, o); dev.writes++;
        }
        dev.smp = null; reply(CMD.SMP_END, [k, rc]); return;
      }
      case CMD.BK_LIST: {
        const ids = [...objs.keys()].sort((a, b) => a - b);
        reply(CMD.BK_LIST, [0, ids.length, ...ids.flatMap((id) => [id, ...u35enc(objs.get(id).length), ...u35enc(crc32(objs.get(id)))])]);
        return;
      }
      case CMD.BK_GET: {
        const id = r.b(), off = u35dec(r), n = r.b() | (r.b() << 7), d = objs.get(id);
        if (!d || off + n > d.length) { reply(CMD.BK_GET, [id, 1, ...u35enc(off), n & 127, n >> 7]); return; }
        reply(CMD.BK_GET, [id, 0, ...u35enc(off), n & 127, n >> 7, ...pack7(d.subarray(off, off + n))]);
        return;
      }
      case CMD.BK_PUT: {
        const op = r.b(), id = r.b(), ok = (rc) => reply(CMD.BK_PUT, [op, id, rc]);
        if (op === 0) {
          if (!(id === LNP.OBJ_SETLIST || (id >= LNP.OBJ_SONG0 && id < LNP.OBJ_SONG0 + LNP.BANKS) || ((id >= 1 && id <= 11 || id === 50) && !(opts.noIds || []).includes(id)))) { ok(5); return; }
          if (dev.show) { ok(6); return; }
          const len = u35dec(r), crc = u35dec(r);
          dev.put = { id, len, crc, buf: new Uint8Array(len), pos: 0 };
          ok(0); return;
        }
        if (!dev.put || dev.put.id !== id) { ok(5); return; }
        if (op === 1) {
          const off = u35dec(r), data = unpack7(f.a.slice(r.i));
          if (off !== dev.put.pos || off + data.length > dev.put.len) { ok(1); return; }
          dev.put.buf.set(data, off); dev.put.pos += data.length; ok(0); return;
        }
        if (op === 2) {
          const p = dev.put;
          if (dev.playing) { ok(3); return; }
          if (dev.show) { ok(6); return; }
          dev.put = null;
          if (p.pos !== p.len || crc32(p.buf) !== p.crc) { ok(2); return; }
          const why = validObject(id, p.buf);
          if (why) { dev.lastRefusal = why; ok(2); return; }
          objs.set(id, p.buf); dev.writes++; ok(0); return;
        }
        dev.put = null; ok(0); return;
      }
      default: return;                       // (other commands: no reply, as the firmware does for unknown ones)
    }
  };
  return dev;
}
