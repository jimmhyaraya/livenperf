// SPDX-License-Identifier: GPL-3.0-only
// LIVEnPERF editor: a user sample slot (USR1..) from an audio file: decode (WAV here; AIFF here; anything else the
// browser decodes), mono, 22,050 Hz, peak-normalised, IMA ADPCM, the slot's header (eng_sample.c smp_user_hdr_t).
// Taken from the SLOOP editor (web/editor.html, GPL-3.0, Leo Kuroshita / Felucca): imaEncode, parseWav, resample,
// normalize, rootFromName, buildSlot. GPL only (not the dual-licensed core).
import { crc32 } from "./proto.js?v=f5586280";
export const SMP = { SLOT_SIZE: 0x14000, DATA_OFF: 512, RATE: 22050, HDR_LEN: 32 + 16 * 28, MAX_ZONES: 16 };
SMP.MAX_DATA = SMP.SLOT_SIZE - SMP.DATA_OFF;
const IMA_STEP = [7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88,
  97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658,
  724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660,
  4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818,
  18500, 20350, 22385, 24623, 27086, 29794, 32767];
const IMA_IDX = [-1, -1, -1, -1, 2, 4, 6, 8];
/* IMA ADPCM, 4 bit, low nibble first, from predictor 0 / index 0 -> {data, pred, idx} (state at loopStart) */
export function imaEncode(s, loopStart = 0) {
  let pred = 0, idx = 0, atLoop = [0, 0];
  const nib = new Uint8Array(s.length + (s.length & 1));
  for (let n = 0; n < s.length; n++) {
    if (n === loopStart) atLoop = [pred, idx];
    const step = IMA_STEP[idx];
    let diff = s[n] - pred, code = 0;
    if (diff < 0) { code = 8; diff = -diff; }
    let vd = step >> 3;
    if (diff >= step) { code |= 4; diff -= step; vd += step; }
    if (diff >= step >> 1) { code |= 2; diff -= step >> 1; vd += step >> 1; }
    if (diff >= step >> 2) { code |= 1; vd += step >> 2; }
    pred = Math.max(-32768, Math.min(32767, code & 8 ? pred - vd : pred + vd));
    idx = Math.max(0, Math.min(88, idx + IMA_IDX[code & 7]));
    nib[n] = code;
  }
  const out = new Uint8Array(nib.length >> 1);
  for (let k = 0; k < nib.length; k += 2) out[k >> 1] = nib[k] | (nib[k + 1] << 4);
  return { data: out, pred: atLoop[0], idx: atLoop[1] };
}

/* WAV: PCM 8/16/24/32 or float, any channel count, mixed to mono -> {sr, x} (gen_samples.read_any_wav) */
export function parseWav(buf) {
  const d = new Uint8Array(buf), v = new DataView(d.buffer, d.byteOffset, d.byteLength);
  const id = (i) => String.fromCharCode(d[i], d[i + 1], d[i + 2], d[i + 3]);
  if (d.length < 12 || id(0) !== "RIFF" || id(8) !== "WAVE") throw new Error("not a WAV file");
  let i = 12, fmt = null, data = null, loop = null;
  while (i + 8 <= d.length) {
    const cid = id(i), n = v.getUint32(i + 4, true);
    if (cid === "fmt ") {
      let tag = v.getUint16(i + 8, true);
      const ch = v.getUint16(i + 10, true), sr = v.getUint32(i + 12, true), bits = v.getUint16(i + 22, true);
      if (tag === 0xFFFE) tag = v.getUint16(i + 32, true);
      badFormat(ch, sr, bits);
      fmt = { tag, ch, sr, bits };
    } else if (cid === "data") {
      data = [i + 8, Math.min(d.length, i + 8 + n)];
    } else if (cid === "smpl" && n >= 60 && i + 8 + 60 <= d.length && v.getUint32(i + 8 + 28, true)) {
      loop = [v.getUint32(i + 8 + 44, true), v.getUint32(i + 8 + 48, true)];   /* (2.7) its first loop, in frames */
    }
    i += 8 + n + (n & 1);
  }
  if (!fmt || !data) throw new Error("WAV without fmt/data");
  const { tag, ch, sr, bits } = fmt, bps = bits >> 3, frame = bps * ch;
  if (!(tag === 1 || tag === 3) || !bps || !ch) throw new Error("unsupported WAV format");
  const nfr = Math.floor((data[1] - data[0]) / frame), x = new Float64Array(nfr);
  for (let f = 0; f < nfr; f++) {
    let acc = 0;
    for (let c = 0; c < ch; c++) {
      const o = data[0] + f * frame + c * bps;
      let s;
      if (tag === 3) s = bps === 4 ? v.getFloat32(o, true) : v.getFloat64(o, true);
      else if (bps === 2) s = v.getInt16(o, true) / 32768;
      else if (bps === 3) s = (((d[o] | (d[o + 1] << 8) | (d[o + 2] << 16)) << 8) >> 8) / 8388608;
      else if (bps === 4) s = v.getInt32(o, true) / 2147483648;
      else s = (d[o] - 128) / 128;
      acc += s;
    }
    x[f] = acc / ch;
  }
  return { sr, x, loop };
}

// (Auditor 3 M4) a rate of 0, 1 or 4e9 in a damaged file hung the tab (a loop without end, or hours of averaging)
function badFormat(ch, sr, bits) {
  if (!Number.isFinite(sr) || sr < 1000 || sr > 384000) throw new Error("this audio file's sample rate is not valid");
  if (ch < 1 || ch > 32) throw new Error("this audio file's channel count is not valid");
  if (![8, 16, 24, 32, 64].includes(bits)) throw new Error("this audio file's bit depth is not supported");
}
/* gen_samples.resample: moving average over the ratio, then linear interpolation */
export function resample(x, sr, to) {
  if (!(sr >= 1000 && sr <= 384000) || !(to >= 1000)) throw new Error("this audio file's sample rate is not valid");
  if (sr === to) return Array.from(x);
  if (sr > to) {
    const k = Math.max(1, pyRound(sr / to));
    if (k > 1) {
      const y = new Array(x.length);
      for (let i = 0; i < x.length; i++) { let s = 0; for (let j = i; j < Math.min(x.length, i + k); j++) s += x[j]; y[i] = s / k; }
      x = y;
    }
  }
  const step = sr / to, out = [];
  let p = 0;
  while (p < x.length - 1) { const i = Math.floor(p), f = p - i; out.push(x[i] * (1 - f) + x[i + 1] * f); p += step; }
  return out;
}
function pyRound(v) { const f = Math.floor(v), r = v - f; return r > 0.5 ? f + 1 : r < 0.5 ? f : (f % 2 ? f + 1 : f); }

/* mono float -> int16, peak normalised to 30000 */
export function normalize(x) {
  let pk = 1e-9;
  for (const v of x) pk = Math.max(pk, Math.abs(v));
  return Int16Array.from(x, (v) => Math.max(-32768, Math.min(32767, Math.trunc(v / pk * 30000))));
}

/* SLOOP 2.6: how loud a sound is heard, in dB: K-weighted (ITU-R BS.1770, the ear's curve: the lows count less, the
   presence more), the mean square over 100 ms windows, the loudest window (a hit is heard by its loudest moment, not
   by its average with the silence after; a click shorter than a window counts over the whole window, as the ear does) */
export function rootFromName(name) {
  const m = /(?<![A-Za-z])([A-G])([#b]?)(-?\d)(?!\d)/.exec(name);
  if (!m) return 60;
  const n = { C: 0, D: 2, E: 4, F: 5, G: 7, A: 9, B: 11 }[m[1]] + (m[2] === "#" ? 1 : m[2] === "b" ? -1 : 0) + (parseInt(m[3], 10) + 1) * 12;
  return Math.max(0, Math.min(127, n));
}

export const LOOP = {
  NAMES: ["ONE SHOT", "LOOP", "LOOP+TAIL"], MIN: 64, SNAP: 512,
  /* the loop's [ls, le] of a file of n samples */
  range(z) {
    const n = z.s.length;
    if (z.loop === 1 || n < 2 * LOOP.MIN) return [0, n - 1];
    const ls = Math.max(0, Math.min(n - LOOP.MIN - 1, Math.round(z.ls ?? 0)));
    return [ls, Math.max(ls + LOOP.MIN - 1, Math.min(n - 1, Math.round(z.le ?? n - 1)))];
  },
  /* the nearest rising zero crossing to i (s[i - 1] < 0 <= s[i]), within SNAP samples, else i */
  snap(s, i) {
    for (let d = 0; d <= LOOP.SNAP; d++)
      for (const j of d ? [i - d, i + d] : [i])
        if (j >= 1 && j < s.length && s[j - 1] < 0 && s[j] >= 0) return j;
    return i;
  },
  /* start and end points snapped: the loop starts on a crossing and its last sample is just before one, so the jump
     back lands where the wave was going anyway (no click) */
  snapRange(s, ls, le) {
    const n = s.length, a = Math.max(0, Math.min(n - LOOP.MIN - 1, LOOP.snap(s, ls)));
    let b = LOOP.snap(s, le + 1) - 1;
    if (b < a + LOOP.MIN - 1 || b > n - 1) b = Math.max(a + LOOP.MIN - 1, Math.min(n - 1, le));
    return [a, b];
  },
};

/* zones: [{s: Int16Array (22050 Hz), root, lo?, hi?, loop?, ls?, le?}] -> {hdr (480 B), data, zones} (sampleio.user_slot) */
export function buildSlot(name, zonesIn) {
  const zones = [], parts = [];
  let len = 0;
  for (const z of zonesIn) {
    const [ls, le] = z.loop ? LOOP.range(z) : [0, z.s.length - 1];
    const e = imaEncode(z.s, ls);                   /* (the decoder's state at the loop start) */
    zones.push({ off: len, n: z.s.length, ls, le, looped: z.loop ? 2 : 0, root: z.root, lo: z.lo ?? null, hi: z.hi ?? null,
      pred: e.pred, idx: e.idx });
    parts.push(e.data);
    len += e.data.length;
  }
  const data = new Uint8Array(len);
  let o = 0;
  for (const p of parts) { data.set(p, o); o += p.length; }
  if (len > SMP.MAX_DATA) throw new Error(`too long: ${len} B (max ${SMP.MAX_DATA} B)`);
  if (!zones.length || zones.length > SMP.MAX_ZONES) throw new Error("1..16 files per slot");
  zones.sort((a, b) => a.root - b.root);
  zones.forEach((z, j) => {
    if (z.lo == null) {
      z.lo = j === 0 ? 0 : Math.floor((zones[j - 1].root + z.root) / 2) + 1;
      z.hi = j === zones.length - 1 ? 127 : Math.floor((z.root + zones[j + 1].root) / 2);
    }
  });
  const hdr = new Uint8Array(SMP.HDR_LEN), v = new DataView(hdr.buffer);
  v.setUint32(0, 0x504D5346, true);
  v.setUint16(4, 1, true);
  hdr[6] = zones.length;
  const nm = String(name).toUpperCase().replace(/[^\x20-\x7E]/g, "").slice(0, 8);
  for (let i = 0; i < nm.length; i++) hdr[8 + i] = nm.charCodeAt(i);
  v.setUint32(16, len, true);
  v.setUint32(20, crc32(data), true);
  const rate = pyRound(SMP.RATE / 44100 * 65536);
  zones.forEach((z, j) => {
    const b = 32 + j * 28;
    [z.off, z.n, z.ls, z.le, rate].forEach((x, k) => v.setUint32(b + k * 4, x >>> 0, true));
    v.setInt16(b + 20, z.root * 16, true);
    v.setInt16(b + 22, z.pred, true);
    hdr[b + 24] = z.idx; hdr[b + 25] = z.lo; hdr[b + 26] = z.hi; hdr[b + 27] = z.looped || 0;
  });
  return { hdr, data, zones };
}

// ---- LIVEnPERF: AIFF (Chrome does not decode it), any audio file -> mono at SMP.RATE, a slot image for proto.smpWrite
// AIFF / AIFF-C "NONE"/"sowt": PCM 8..32 bit, big endian (sowt: little), any channel count, mixed to mono -> {sr, x}
export function parseAiff(buf) {
  const d = new Uint8Array(buf), v = new DataView(d.buffer, d.byteOffset, d.byteLength);
  const id = (i) => String.fromCharCode(d[i], d[i + 1], d[i + 2], d[i + 3]);
  if (d.length < 12 || id(0) !== "FORM" || !(id(8) === "AIFF" || id(8) === "AIFC")) throw new Error("not an AIFF file");
  let i = 12, comm = null, ssnd = null;
  while (i + 8 <= d.length) {
    const cid = id(i), n = v.getUint32(i + 4, false);
    if (cid === "COMM") {
      const ch = v.getUint16(i + 8), frames = v.getUint32(i + 10), bits = v.getUint16(i + 14);
      const e = v.getUint16(i + 16) & 0x7FFF, m = v.getUint32(i + 18) * 2 ** 32 + v.getUint32(i + 22);   // (80-bit extended)
      const sr = Math.round(m * 2 ** (e - 16383 - 63));
      const comp = id(8) === "AIFC" && n >= 22 ? id(i + 26) : "NONE";
      badFormat(ch, sr, bits);
      if (frames > 2 ** 28) throw new Error("this audio file is too long");
      comm = { ch, frames, bits, sr, le: comp === "sowt" };
      if (!(comp === "NONE" || comp === "sowt")) throw new Error("compressed AIFF-C is not supported");
    } else if (cid === "SSND") ssnd = i + 16 + v.getUint32(i + 8, false);
    i += 8 + n + (n & 1);
  }
  if (!comm || ssnd == null) throw new Error("AIFF without COMM/SSND");
  const { ch, bits, sr, le } = comm, bps = (bits + 7) >> 3, frame = bps * ch;
  const nfr = Math.min(comm.frames, Math.floor((d.length - ssnd) / frame)), x = new Float64Array(nfr);
  for (let f = 0; f < nfr; f++) {
    let acc = 0;
    for (let c = 0; c < ch; c++) {
      const o = ssnd + f * frame + c * bps;
      let s;
      if (bps === 1) s = ((d[o] << 24) >> 24) / 128;
      else if (bps === 2) s = v.getInt16(o, le) / 32768;
      else if (bps === 3) s = le ? (((d[o] | (d[o + 1] << 8) | (d[o + 2] << 16)) << 8) >> 8) / 8388608 : (((d[o] << 16) | (d[o + 1] << 8) | d[o + 2]) << 8 >> 8) / 8388608;
      else s = v.getInt32(o, le) / 2147483648;
      acc += s;
    }
    x[f] = acc / ch;
  }
  return { sr, x };
}
// an audio file's bytes -> mono Float64 at SMP.RATE (WAV and AIFF here, the rest as the browser decodes it)
export async function decodeAudio(buf) {
  try { const w = parseWav(buf); return resample(w.x, w.sr, SMP.RATE); } catch { /* not a plain WAV */ }
  try { const a = parseAiff(buf); return resample(a.x, a.sr, SMP.RATE); } catch (e) { if (/compressed/.test(e.message)) throw e; }
  const Ctx = globalThis.OfflineAudioContext || globalThis.webkitOfflineAudioContext;
  if (!Ctx) throw new Error("this browser cannot decode the file");
  const ab = await new Ctx(1, 1, SMP.RATE).decodeAudioData(buf.slice(0));
  const x = new Float64Array(ab.length);
  for (let c = 0; c < ab.numberOfChannels; c++) { const d = ab.getChannelData(c); for (let i = 0; i < d.length; i++) x[i] += d[i] / ab.numberOfChannels; }
  return Array.from(x);
}
// the longest sound a slot takes (IMA ADPCM, 2 samples a byte), in samples and seconds
export const SLOT_SAMPLES = 2 * (SMP.SLOT_SIZE - SMP.DATA_OFF);
// (LIVEnPERF 0.9, eng_sample.c SMP_USER_LEN) a slot's bytes: the FM-1's USR3 (k 2) is 4 KiB shorter (its last sector
// holds the pattern bank's copy B); the SMK-37 (board 1) unchanged. The editor keeps to it on every FM-1 firmware
export const slotLen = (k, board = 0) => ((board !== 1 && k === 2) || (board === 1 && k === 1) ? SMP.SLOT_SIZE - 0x1000 : SMP.SLOT_SIZE);   // (76 KiB: FM-1 USR3, 1.4 SMK USR2 0xEB000-0xFDFFF)
export const slotSamples = (k = 0, board = 0) => 2 * (slotLen(k, board) - SMP.DATA_OFF);
export const slotSeconds = (k = 0, board = 0) => slotSamples(k, board) / SMP.RATE;
// x (mono float at SMP.RATE) -> the slot image proto.smpWrite sends: header (480 B), 32 B 0xFF, the data at 512.
// opt: {root (MIDI note), loop (0 one shot, 1 loop), trim: cut the silence at both ends, size: the slot's bytes (slotLen)}
export function slotImage(name, x, opt = {}) {
  let a = 0, b = x.length;
  if (opt.trim !== false) {                       // (below -60 dB of the peak: silence)
    let pk = 1e-9; for (const v of x) pk = Math.max(pk, Math.abs(v));
    const th = pk * 0.001;
    while (a < b && Math.abs(x[a]) < th) a++;
    while (b > a && Math.abs(x[b - 1]) < th) b--;
  }
  let y = Array.from(x.slice(a, b));
  const max = opt.size ? 2 * (opt.size - SMP.DATA_OFF) : SLOT_SAMPLES;
  const cut = y.length > max;
  if (cut) { y = y.slice(0, max); const F = Math.min(441, y.length); for (let i = 0; i < F; i++) y[y.length - 1 - i] *= i / F; }
  if (y.length < 2) throw new Error("no audio");
  const s = normalize(y);
  const { hdr, data } = buildSlot(name, [{ s, root: opt.root ?? 60, loop: opt.loop ? 1 : 0 }]);
  const img = new Uint8Array(SMP.DATA_OFF + data.length).fill(0xFF);
  img.set(hdr, 0); img.set(data, SMP.DATA_OFF);
  return { img, seconds: s.length / SMP.RATE, cut };
}
// a slot image's name and length (its header), or null
export function slotInfo(img) {
  if (!img || img.length < SMP.HDR_LEN) return null;
  const v = new DataView(img.buffer, img.byteOffset, img.byteLength);
  if (v.getUint32(0, true) !== 0x504D5346 || v.getUint16(4, true) !== 1 || !img[6]) return null;
  let name = ""; for (let i = 8; i < 16 && img[i]; i++) name += String.fromCharCode(img[i]);
  const dl = v.getUint32(16, true);
  return { name, zones: img[6], bytes: dl, seconds: (2 * dl) / SMP.RATE };
}
