// SPDX-License-Identifier: GPL-3.0-only
// LIVEnPERF editor: the FM6 engine's patches (DX7 voices) and its bank, backup object 8 (fm6_bank.c fm6_bank_t).
// Taken from the SLOOP editor (web/editor.html, GPL-3.0, Leo Kuroshita / Felucca), unchanged: DX7 SysEx (single voice,
// 32-voice bank, raw) -> voices; pack / unpack as eng_fm6.c; the bank object. GPL only (not the dual-licensed core).
export const FM6 = (() => {
  /* per operator byte: name, highest value; then the voice bytes */
  const OP = [["R1", 99], ["R2", 99], ["R3", 99], ["R4", 99], ["L1", 99], ["L2", 99], ["L3", 99], ["L4", 99],
    ["BP", 99], ["LD", 99], ["RD", 99], ["LC", 3], ["RC", 3], ["RS", 7], ["AMS", 3], ["KVS", 7], ["OL", 99],
    ["MODE", 1], ["FC", 31], ["FF", 99], ["DET", 14]];
  const VOICE = [["PR1", 99], ["PR2", 99], ["PR3", 99], ["PR4", 99], ["PL1", 99], ["PL2", 99], ["PL3", 99], ["PL4", 99],
    ["ALG", 31], ["FB", 7], ["OKS", 1], ["LFS", 99], ["LFD", 99], ["LPMD", 99], ["LAMD", 99], ["LKS", 1], ["LFW", 5],
    ["LPMS", 7], ["TRNSP", 48]];
  const OPI = Object.fromEntries(OP.map(([n], i) => [n, i])), VI = Object.fromEntries(VOICE.map(([n], i) => [n, 126 + i]));
  const NAME = 145, SIZE = 155, PACKED = 128;
  const max = (i) => (i < 126 ? OP[i % 21][1] : i < NAME ? VOICE[i - 126][1] : 126);
  /* byte i of operator n (1..6) */
  const at = (n, field) => (6 - n) * 21 + OPI[field];
  function sanitize(v) {
    const o = Uint8Array.from(v.slice(0, SIZE));
    for (let i = 0; i < SIZE; i++) o[i] = i >= NAME ? (o[i] < 32 || o[i] > 126 ? 32 : o[i]) : Math.min(o[i], max(i));
    return o;
  }
  function unpack(b) {                            /* eng_fm6.c fm6_unpack */
    const v = new Uint8Array(SIZE);
    for (let k = 0; k < 6; k++) {
      const o = k * 17, d = k * 21;
      for (let i = 0; i < 11; i++) v[d + i] = b[o + i] & 127;
      v[d + 11] = b[o + 11] & 3; v[d + 12] = b[o + 11] >> 2 & 3; v[d + 13] = b[o + 12] & 7; v[d + 20] = b[o + 12] >> 3 & 15;
      v[d + 14] = b[o + 13] & 3; v[d + 15] = b[o + 13] >> 2 & 7; v[d + 16] = b[o + 14] & 127; v[d + 17] = b[o + 15] & 1;
      v[d + 18] = b[o + 15] >> 1 & 31; v[d + 19] = b[o + 16] & 127;
    }
    for (let i = 0; i < 9; i++) v[126 + i] = b[102 + i] & 127;
    v[134] &= 31; v[135] = b[111] & 7; v[136] = b[111] >> 3 & 1;
    for (let i = 0; i < 4; i++) v[137 + i] = b[112 + i] & 127;
    v[141] = b[116] & 1; v[142] = b[116] >> 1 & 7; v[143] = b[116] >> 4 & 7; v[144] = b[117] & 127;
    for (let i = 0; i < 10; i++) v[NAME + i] = b[118 + i] & 127;
    return sanitize(v);
  }
  function pack(v) {                              /* eng_fm6.c fm6_pack */
    const b = new Array(PACKED).fill(0);
    for (let k = 0; k < 6; k++) {
      const o = k * 17, d = k * 21;
      for (let i = 0; i < 11; i++) b[o + i] = v[d + i] & 127;
      b[o + 11] = (v[d + 11] & 3) | (v[d + 12] & 3) << 2; b[o + 12] = (v[d + 13] & 7) | (v[d + 20] & 15) << 3;
      b[o + 13] = (v[d + 14] & 3) | (v[d + 15] & 7) << 2; b[o + 14] = v[d + 16] & 127;
      b[o + 15] = (v[d + 17] & 1) | (v[d + 18] & 31) << 1; b[o + 16] = v[d + 19] & 127;
    }
    for (let i = 0; i < 9; i++) b[102 + i] = v[126 + i] & 127;
    b[110] &= 31; b[111] = (v[135] & 7) | (v[136] & 1) << 3;
    for (let i = 0; i < 4; i++) b[112 + i] = v[137 + i] & 127;
    b[116] = (v[141] & 1) | (v[142] & 7) << 1 | (v[143] & 7) << 4; b[117] = v[144] & 127;
    for (let i = 0; i < 10; i++) b[118 + i] = v[NAME + i] & 127;
    return b;
  }
  const name = (v) => String.fromCharCode(...v.slice(NAME, NAME + 10)).replace(/\s+$/, "");
  function setName(v, s) {
    const t = String(s).toUpperCase().replace(/[^\x20-\x7E]/g, " ").slice(0, 10).padEnd(10, " ");
    for (let i = 0; i < 10; i++) v[NAME + i] = t.charCodeAt(i);
    return v;
  }
  const checksum = (a) => (128 - (a.reduce((s, x) => s + x, 0) & 127)) & 127;
  /* every voice in a file's bytes: [{name, v}] (after Felucca 1.0.3's editor: files cut short, banks with a bad
     checksum, several banks or voices in one file, raw 4096-byte banks one after another are read); badSum: messages
     whose checksum did not match (still read), short: messages cut short (their whole voices read), skipped / kinds:
     the SysEx that were not 6-operator voices (4-op, another maker, universal...), sysex: the file held any */
  function parseSysex(bytes) {
    const d = Uint8Array.from(bytes), voices = [], kinds = [];
    let badSum = 0, short = 0, skipped = 0, dirty = 0;
    const add = (v) => voices.push({ v, name: name(v) });
    const kind = (k) => { skipped++; if (!kinds.includes(k)) kinds.push(k); };
    const sysex = d.includes(0xF0);
    if (d[0] !== 0xF0 && !sysex) {                  /* raw data: banks of 4096, one voice of 155 or packed 128 */
      if (d.length && d.length % 4096 === 0) {
        for (let o = 0; o < d.length; o += 128) add(unpack(d.subarray(o, o + 128)));
      } else if (d.length >= 4096 + 6 && d.length <= 4096 + 8 && d[0] === 0x43) {   /* a bank without its F0 */
        for (let o = 5; o + 128 <= 5 + 4096; o += 128) add(unpack(d.subarray(o, o + 128)));
      } else if (d.length === SIZE) add(sanitize(d));
      else if (d.length === PACKED) add(unpack(d));
      return { voices, badSum, short, skipped, kinds, sysex, dirty };
    }
    for (let i = 0; i < d.length; i++) {
      if (d[i] !== 0xF0) continue;
      const id = d[i + 1], st = d[i + 2], f = d[i + 3];
      if (id === 0x43 && st !== undefined && (st & 0xF0) === 0 && (f === 0 || f === 9) && i + 6 <= d.length) {
        const want = f === 0 ? SIZE : 4096, s0 = i + 6;
        let e = s0;
        while (e < d.length && e < s0 + want && d[e] < 0x80) e++;
        let data = d.subarray(s0, e);
        /* (PO 2026-12-11, files found in the wild) a byte with its top bit set inside a whole message (the F7 where it
           belongs, after the checksum): the message is read whole, every byte to 7 bits, and said like a bad checksum */
        if (e < s0 + want && s0 + want + 1 < d.length && d[s0 + want + 1] === 0xF7) {
          e = s0 + want; data = d.subarray(s0, e).map((x) => x & 0x7F); dirty++;
        }
        if (data.length < want) short++;
        else if (e < d.length && d[e] < 0x80 && checksum(data) !== d[e]) badSum++;
        if (f === 0) {
          if (data.length >= NAME) { const v = new Uint8Array(SIZE); v.set(data); add(sanitize(v)); }
        } else {
          for (let o = 0; o + 118 <= data.length; o += 128) {    /* whole voices, and one cut in its name (at 118) */
            const pk = new Uint8Array(128); pk.set(data.subarray(o, o + 128)); add(unpack(pk));
          }
        }
        i = e - 1;                                  /* on to the next F0 (the checksum, F7, junk are passed over) */
        continue;
      }
      if (id === 0x43) kind(f === 3 || f === 4 ? "fm4" : "other43");
      else if (id === 0x7E || id === 0x7F) kind("universal");
      else if (id !== undefined && id < 0x80) kind("maker:" + (id === 0 ? [0, d[i + 2], d[i + 3]] : [id])
        .map((x) => (x ?? 0).toString(16).toUpperCase().padStart(2, "0")).join(" "));
    }
    return { voices, badSum, short, skipped, kinds, sysex, dirty };
  }
  function singleSysex(v, ch = 0) {
    const data = Array.from(sanitize(v));
    return Uint8Array.from([0xF0, 0x43, ch & 15, 0, 0x01, 0x1B, ...data, checksum(data), 0xF7]);
  }
  function bankSysex(voices, ch = 0) {            /* up to 32 voices (155 bytes each), the rest the init voice */
    const data = [];
    for (let k = 0; k < 32; k++) data.push(...(voices[k] ? pack(voices[k]) : INIT_PK));
    return Uint8Array.from([0xF0, 0x43, ch & 15, 9, 0x20, 0, ...data, checksum(data), 0xF7]);
  }
  /* the 32 algorithms (msfa's tables; fm6_core.c FM6_ALG): per operator, the sixth first */
  const ALG = [[0xc1, 0x11, 0x11, 0x14, 0x01, 0x14], [0x01, 0x11, 0x11, 0x14, 0xc1, 0x14], [0xc1, 0x11, 0x14, 0x01, 0x11, 0x14],
    [0xc1, 0x11, 0x94, 0x01, 0x11, 0x14], [0xc1, 0x14, 0x01, 0x14, 0x01, 0x14], [0xc1, 0x94, 0x01, 0x14, 0x01, 0x14],
    [0xc1, 0x11, 0x05, 0x14, 0x01, 0x14], [0x01, 0x11, 0xc5, 0x14, 0x01, 0x14], [0x01, 0x11, 0x05, 0x14, 0xc1, 0x14],
    [0x01, 0x05, 0x14, 0xc1, 0x11, 0x14], [0xc1, 0x05, 0x14, 0x01, 0x11, 0x14], [0x01, 0x05, 0x05, 0x14, 0xc1, 0x14],
    [0xc1, 0x05, 0x05, 0x14, 0x01, 0x14], [0xc1, 0x05, 0x11, 0x14, 0x01, 0x14], [0x01, 0x05, 0x11, 0x14, 0xc1, 0x14],
    [0xc1, 0x11, 0x02, 0x25, 0x05, 0x14], [0x01, 0x11, 0x02, 0x25, 0xc5, 0x14], [0x01, 0x11, 0x11, 0xc5, 0x05, 0x14],
    [0xc1, 0x14, 0x14, 0x01, 0x11, 0x14], [0x01, 0x05, 0x14, 0xc1, 0x14, 0x14], [0x01, 0x14, 0x14, 0xc1, 0x14, 0x14],
    [0xc1, 0x14, 0x14, 0x14, 0x01, 0x14], [0xc1, 0x14, 0x14, 0x01, 0x14, 0x04], [0xc1, 0x14, 0x14, 0x14, 0x04, 0x04],
    [0xc1, 0x14, 0x14, 0x04, 0x04, 0x04], [0xc1, 0x05, 0x14, 0x01, 0x14, 0x04], [0x01, 0x05, 0x14, 0xc1, 0x14, 0x04],
    [0x04, 0xc1, 0x11, 0x14, 0x01, 0x14], [0xc1, 0x14, 0x01, 0x14, 0x04, 0x04], [0x04, 0xc1, 0x11, 0x14, 0x04, 0x04],
    [0xc1, 0x14, 0x04, 0x04, 0x04, 0x04], [0xc4, 0x04, 0x04, 0x04, 0x04, 0x04]];
  /* operators 1..6 that are carriers (on the output bus), and the one with the feedback, of algorithm a (0..31) */
  const carriers = (a) => [1, 2, 3, 4, 5, 6].filter((n) => !(ALG[a & 31][6 - n] & 3));
  const feedbackOp = (a) => [1, 2, 3, 4, 5, 6].find((n) => (ALG[a & 31][6 - n] & 0xc0) === 0xc0);
  /* an operator's frequency as text: x ratio, or Hz for a fixed one (msfa note osc_freq) */
  function freqText(v, n) {
    const fc = v[at(n, "FC")], ff = v[at(n, "FF")];
    if (v[at(n, "MODE")]) return (10 ** ((fc & 3) + ff / 100)).toPrecision(4) + " Hz";
    return "x" + ((fc ? fc : 0.5) * (1 + ff / 100)).toFixed(2);
  }
  const INIT_PK = [99,99,99,99,99,99,99,0,39,0,0,0,56,0,0,2,0,99,99,99,99,99,99,99,0,39,0,0,0,56,0,0,2,0,99,99,99,99,99,99,99,0,39,0,0,0,56,0,0,2,0,99,99,99,99,99,99,99,0,39,0,0,0,56,0,0,2,0,99,99,99,99,99,99,99,0,39,0,0,0,56,0,0,2,0,99,99,99,99,99,99,99,0,39,0,0,0,56,0,99,2,0,99,99,99,99,50,50,50,50,0,8,35,0,0,0,49,24,73,78,73,84,32,86,79,73,67,69];
  const FACTORY_PK = [
    [95,40,30,60,99,80,0,0,39,0,0,0,56,12,52,2,0,95,30,20,60,99,90,0,0,39,0,0,0,48,4,78,2,0,97,62,40,60,99,60,0,0,39,0,0,0,59,24,68,28,0,95,20,20,50,99,95,0,0,39,0,0,0,66,8,90,2,0,95,50,35,78,99,75,0,0,39,0,0,0,59,28,58,2,0,96,25,25,67,99,75,0,0,39,0,0,0,59,8,98,2,0,99,99,99,99,50,50,50,50,4,11,34,33,0,0,41,24,84,73,78,69,32,69,80,32,32,32],   /* TINE EP */
    [99,60,40,45,99,50,0,0,39,0,0,0,56,0,60,2,0,99,60,40,45,99,50,0,0,39,0,0,0,40,0,78,10,40,99,50,30,40,99,60,0,0,39,0,0,0,56,12,70,10,0,99,45,30,40,99,70,0,0,39,0,0,0,72,4,84,4,38,99,35,25,35,99,70,0,0,39,0,0,0,56,12,78,6,50,99,40,25,35,99,80,0,0,39,0,0,0,56,4,96,2,0,99,99,99,99,50,50,50,50,4,8,35,0,0,0,1,24,71,76,65,83,83,32,66,69,76,76],   /* BELL */
    [99,99,99,99,99,99,99,0,39,0,0,0,56,0,0,2,0,99,99,99,99,99,99,99,0,39,0,0,0,56,0,0,2,0,99,72,50,75,99,65,40,0,39,0,0,0,56,24,78,4,0,99,55,40,75,99,70,50,0,39,0,0,0,64,4,80,2,0,99,60,40,75,99,72,55,0,39,0,0,0,56,20,80,2,0,99,40,30,75,99,85,70,0,39,0,0,0,56,8,99,2,0,99,99,99,99,50,50,50,50,4,8,35,0,0,0,1,24,82,79,85,78,68,32,66,65,83,83],   /* FM BASS */
    [52,50,40,60,99,85,82,0,39,0,0,0,56,8,72,2,0,62,50,40,60,99,92,90,0,39,0,0,0,40,4,88,2,0,50,50,40,60,99,88,85,0,39,0,0,0,56,12,78,2,0,62,50,40,60,99,92,90,0,39,0,0,0,72,4,92,2,0,55,50,40,60,99,88,85,0,39,0,0,0,56,12,80,2,0,65,50,40,60,99,92,90,0,39,0,0,0,56,4,98,2,0,80,60,99,60,46,50,50,50,4,13,33,50,6,0,57,24,66,82,65,83,83,32,83,69,67,84],   /* BRASS */
    [35,30,40,40,85,90,85,0,39,0,0,0,56,0,50,2,0,38,30,40,40,99,95,90,0,39,0,0,0,56,0,80,4,0,30,25,40,40,80,90,85,0,39,0,0,0,56,4,55,4,0,40,30,40,40,99,95,90,0,39,0,0,0,80,0,92,2,0,35,30,40,40,85,90,80,0,39,0,0,0,56,4,60,2,0,40,30,40,40,99,95,90,0,39,0,0,0,40,0,92,2,0,99,99,99,99,50,50,50,50,4,10,30,60,4,0,41,24,83,79,70,84,32,80,65,68,32,32],   /* PAD */
    [99,99,99,99,99,99,99,0,39,0,0,0,56,0,0,2,0,99,99,99,99,99,99,99,0,39,0,0,0,56,0,0,2,0,99,80,50,60,99,0,0,0,39,0,0,0,59,12,45,2,0,99,70,50,60,99,0,0,0,39,0,0,0,59,12,72,8,0,99,75,50,60,99,0,0,0,39,0,0,0,59,20,70,8,0,99,52,40,55,99,0,0,0,39,0,0,0,58,8,99,2,0,99,99,99,99,50,50,50,50,4,8,35,0,0,0,1,24,87,79,79,68,32,66,65,82,83,32],   /* MARIMBA */
    [99,99,99,85,99,99,99,0,39,0,0,0,56,0,72,2,50,99,99,99,85,99,99,99,0,39,0,0,0,56,0,78,8,0,99,99,99,85,99,99,99,0,39,0,0,0,56,0,76,6,0,99,99,99,85,99,99,99,0,39,0,0,0,56,0,86,4,0,99,99,99,85,99,99,99,0,39,0,0,0,56,0,84,0,0,99,99,99,85,99,99,99,0,39,0,0,0,56,0,90,2,0,99,99,99,99,50,50,50,50,31,8,60,0,3,0,57,24,68,82,65,87,66,65,82,83,32,32],   /* ORGAN */
    [99,99,99,99,99,99,99,0,39,0,0,0,56,0,0,2,0,99,99,99,99,99,99,99,0,39,0,0,0,56,0,0,2,0,99,75,40,60,99,30,0,0,39,0,0,0,58,12,68,2,0,99,60,40,60,99,30,0,0,39,0,0,0,66,8,74,4,0,99,70,40,60,99,40,0,0,39,0,0,0,58,16,76,6,0,99,45,30,60,99,60,0,0,39,0,0,0,58,8,98,2,0,99,99,99,99,50,50,50,50,4,8,35,0,0,0,1,24,78,89,76,79,78,32,80,73,67,75],   /* PLUCK */
  ];
  /* backup object 8, the PTCH bank as the firmware stores it (fm6_bank.c fm6_bank_t, 3472 bytes): "FM6B", version 1,
     27 slots, the used bits, 4 reserved, then 27 packed records (an empty slot: zeros). slots: [packed 128 | null] */
  function bankObj(slots) {
    const o = new Uint8Array(16 + 27 * PACKED);
    let used = 0;
    o.set([0x46, 0x4D, 0x36, 0x42, 1, 0, 27, 0]);
    for (let k = 0; k < 27; k++) if (slots[k]) { o.set(Array.from(slots[k], (x) => x & 0x7F), 16 + k * PACKED); used |= 1 << k; }
    o.set([used & 255, (used >> 8) & 255, (used >> 16) & 255, (used >>> 24) & 255], 8);
    return o;
  }
  /* bytes -> [packed | null] x 27; an empty object (length 0): all empty; anything else: null (not a bank) */
  function bankUnobj(b) {
    if (!b || !b.length) return new Array(27).fill(null);
    if (b.length !== 16 + 27 * PACKED || b[0] !== 0x46 || b[1] !== 0x4D || b[2] !== 0x36 || b[3] !== 0x42 || b[4] !== 1 || b[6] !== 27) return null;
    const used = (b[8] | (b[9] << 8) | (b[10] << 16) | (b[11] << 24)) >>> 0;
    if (used >>> 27 || b.subarray(16).some((x) => x > 127)) return null;
    return Array.from({ length: 27 }, (_, k) => ((used >> k) & 1 ? b.slice(16 + k * PACKED, 16 + (k + 1) * PACKED) : null));
  }
  const init = () => unpack(INIT_PK);
  // (LIVEnPERF 2.6) F9..F16, the J Edition's own voices (shared/engines/je_dx7_voices.h; PTCH 35..42)
  const FACTORY2_PK = [
    [97,42,28,56,99,88,70,0,39,0,16,0,58,16,69,6,0,96,32,24,56,99,90,0,0,39,0,0,0,74,12,88,2,0,98,46,30,58,99,88,0,0,39,0,34,0,59,24,78,28,0,97,40,26,56,99,84,0,0,39,0,0,0,59,16,95,2,0,97,44,26,56,99,90,72,0,39,0,8,0,58,16,75,2,0,96,34,24,56,99,88,0,0,39,0,0,0,58,12,99,2,0,99,99,99,99,50,50,50,50,4,10,35,0,0,0,9,24,67,82,89,83,84,65,76,32,69,80],
    [99,66,48,68,99,70,0,0,39,0,16,0,56,28,82,10,0,99,48,34,68,99,84,60,0,39,0,8,0,56,16,77,2,0,99,42,30,68,99,88,0,0,39,0,0,0,56,8,92,0,0,99,60,40,68,99,76,0,0,39,0,16,0,56,24,80,6,0,99,52,34,68,99,88,80,0,39,0,8,0,56,20,85,2,0,99,44,32,68,99,84,0,0,39,0,0,0,56,12,99,2,0,99,99,99,99,50,50,50,50,2,12,35,0,0,0,9,24,83,76,65,80,32,66,65,83,83,32],
    [99,99,99,99,99,99,99,0,39,0,0,0,56,0,0,2,0,80,36,24,60,99,92,80,0,39,0,0,0,56,4,90,0,0,52,40,26,60,99,96,90,0,39,0,8,0,56,12,69,4,0,78,36,22,60,99,92,78,0,39,0,0,0,72,8,88,2,0,46,34,24,60,99,96,90,0,39,0,8,0,56,16,75,2,0,78,34,22,60,99,94,80,0,39,0,0,0,56,8,99,2,0,99,99,99,99,50,50,50,50,4,0,35,0,0,0,9,24,70,82,69,84,76,69,83,83,32,32],
    [99,64,46,56,99,70,0,0,39,0,34,0,59,20,67,20,0,99,50,40,56,99,76,0,0,39,0,20,0,59,16,68,8,0,98,34,26,52,99,88,0,0,39,0,0,0,58,12,59,2,0,98,30,24,52,99,90,0,0,39,0,0,0,66,8,88,2,0,99,48,30,52,99,82,0,0,39,0,16,0,58,16,69,8,0,98,30,24,52,99,90,0,0,39,0,0,0,58,8,99,2,0,99,99,99,99,50,50,50,50,4,8,35,0,0,0,9,24,86,73,66,82,65,80,72,79,78,69],
    [99,56,42,52,99,76,0,0,39,0,16,0,59,20,71,10,0,99,48,40,52,99,78,0,0,39,0,10,0,58,16,80,4,0,99,48,36,50,99,92,76,0,39,0,16,0,58,20,76,6,1,98,42,36,50,99,82,0,0,39,0,0,0,74,12,89,2,0,99,46,36,50,99,92,76,0,39,0,8,0,58,20,80,4,0,98,40,36,50,99,84,0,0,39,0,0,0,58,12,99,2,0,99,99,99,99,50,50,50,50,4,10,35,0,0,0,9,24,83,84,69,69,76,32,68,82,85,77],
    [90,50,40,60,99,80,60,0,39,0,34,0,56,12,90,22,3,80,52,40,60,99,70,50,0,39,0,16,0,56,16,62,6,0,50,40,30,60,99,96,93,0,39,0,8,0,56,12,63,4,0,58,50,30,60,99,92,86,0,39,0,10,0,56,12,74,4,0,50,40,30,60,99,96,93,0,39,0,8,0,56,12,68,2,0,60,50,30,60,99,96,94,0,39,0,0,0,56,8,99,2,0,99,99,99,99,50,50,50,50,4,7,35,0,0,0,9,24,70,76,85,84,69,32,32,32,32,32],
    [62,46,30,62,99,97,94,0,39,0,8,0,56,16,81,2,0,66,50,32,62,99,96,92,0,39,0,0,0,32,8,86,2,0,62,46,30,62,99,97,94,0,39,0,8,0,72,16,78,2,0,66,50,32,62,99,94,88,0,39,0,8,0,56,8,84,4,0,62,46,30,62,99,97,94,0,39,0,8,0,56,16,83,2,0,66,50,32,62,99,96,92,0,39,0,0,0,56,8,99,2,0,99,99,99,99,50,50,50,50,4,6,35,0,0,0,9,24,72,65,82,77,79,78,73,67,65,32],
    [44,40,30,44,99,97,94,0,39,0,8,0,56,8,68,4,0,48,40,30,44,99,96,92,0,39,0,0,0,80,4,88,2,0,44,40,30,44,99,97,94,0,39,0,8,0,56,8,76,2,0,46,40,30,44,99,94,90,0,39,0,14,0,56,8,82,6,0,44,40,30,44,99,97,94,0,39,0,8,0,72,8,73,2,0,48,40,30,44,99,96,92,0,39,0,0,0,56,4,99,2,0,99,99,99,99,50,50,50,50,4,5,35,0,0,0,9,24,67,72,79,73,82,32,65,65,72,32]];
  const factory = (k) => unpack(k >= 35 ? FACTORY2_PK[k - 35] : FACTORY_PK[k]);
  return { OP, VOICE, OPI, VI, NAME, SIZE, PACKED, max, at, sanitize, unpack, pack, name, setName, checksum, parseSysex,
    singleSysex, bankSysex, ALG, carriers, feedbackOp, freqText, INIT_PK, FACTORY_PK, init, factory, bankObj, bankUnobj,
    TARGET: { TRACK: 0, BANK: 1, FACTORY: 2 }, BANK_N: 27 };
})();

