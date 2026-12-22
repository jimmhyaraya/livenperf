// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Jimmhy Araya
// ping.html in Chromium with made-up keyboards: a good one, one that takes few messages a second, a slow one, one that
// loses answers, a mute one, one unplugged halfway. Each must get its own verdict.   node ping-test.cjs ping.html [shot.png]
const { chromium } = require('playwright'), path = require('path'); const PAGE = 'file://' + path.resolve(process.argv[2]);
const INIT = (c) => {
  const D = (window.__d = { n: 0, last: [], end: 0 }), mk = (type, id, name) => ({ type, id, name, state: 'connected', onmidimessage: null });
  const I = mk('input', 'i', 'Launchkey MK4 37 DAW Out'), O = mk('output', 'o', 'Launchkey MK4 37 DAW In'), K = mk('input', 'k', 'Launchkey MK4 37 MIDI Out');
  const jobs = []; const pump = () => { const t = performance.now(); while (jobs.length && jobs[0].t <= t) { const j = jobs.shift(); if (I.onmidimessage) I.onmidimessage({ data: Uint8Array.from(j.b), timeStamp: j.t }); } }; const ch = new MessageChannel(); ch.port1.onmessage = () => { pump(); if (jobs.length) ch.port2.postMessage(0); };
  O.send = (b) => { b = [...b]; D.n++; D.last.push(b); if (D.last.length > 60) D.last.shift(); const t = performance.now(); if (b[0] !== 0xB7) D.light = t; D.end = Math.max(D.end, t) + (c.per || 0.05);   // a queue: each message takes its time
    let r = null; if (b[0] === 0xB7 && !c.noQuery) r = [0xB6, b[1], 1]; else if (b[0] === 0xF0 && b[1] === 0x7E && !c.mute) r = [0xF0, 0x7E, 0, 6, 2, 0, 0x20, 0x29, 0xF7];
    if (b[0] === 0xF0 && b[6] === 9 && b.length === 1225 && !c.noPic) { D.end += 6; r = [0xF0, 0, 0x20, 0x29, 2, 0x14, 9, 0x7F, 0xF7]; }
    if (r) D.asked = (D.asked || 0) + 1; if (r && D.asked !== c.loseAt && !(c.lose && Math.random() < c.lose)) { jobs.push({ t: D.end + (c.rt || 1.2) + Math.random() * 0.8 + (c.spike && t - D.light < 8 && Math.random() < 0.05 ? 80 : 0), b: r }); ch.port2.postMessage(0); } };
  const acc = { inputs: new Map([['k', K], ['i', I]]), outputs: new Map([['o', O]]), onstatechange: null }; if (c.gone) setTimeout(() => { I.state = 'disconnected'; acc.onstatechange && acc.onstatechange({ port: I }); }, c.gone);
  if (c.none) acc.inputs.delete('i'); Object.defineProperty(navigator, 'requestMIDIAccess', { configurable: true, value: async () => acc });
};
const T = [['good', {}, /^BUENO/, /dibujo completo de pantalla.*mediana [78],/], ['by identity', { noQuery: 1, noPic: 1 }, /^BUENO/, /identidad[^]*no confirmó/], ['200 messages/s', { per: 5 }, /^MALO/, /MALO +Mensajes de luces y pantalla por segundo sin atrasarse: 150/], ['450 messages/s', { per: 2.2 }, /^REGULAR/, /: 300/],
  ['1000 messages/s', { per: 1 }, /^BUENO|^REGULAR/, /sin atrasarse: 600/], ['slow answers', { rt: 14 }, /^MALO/, /MALO +En reposo, lo normal/], ['late now and then under load', { spike: 1 }, /^MALO/, /MALO +Con luces y pantalla cambiando, 99/], ['one lost', { loseAt: 300 }, /^REGULAR/, /REGULAR +Preguntas sin respuesta: 1/], ['20 messages/s', { per: 50 }, /^MALO/, /sin atrasarse: 0/], ['so-so answers', { rt: 5 }, /^REGULAR/], ['loses 1 %', { lose: 0.01 }, /^MALO/, /MALO +Preguntas sin respuesta/],
  ['mute', { noQuery: 1, mute: 1 }, null, /no contestó ninguna/], ['unplugged', { gone: 5000 }, null, /se desconectó/], ['not there', { none: 1 }, null, /No se ve/]];
(async () => {
  const b = await chromium.launch(); let bad = 0;
  const one = async ([n, c, v, t], i) => { const p = await (await b.newContext({ viewport: { width: 820, height: 1300 } })).newPage(), er = []; p.on('pageerror', (e) => er.push(e.message)); await p.addInitScript(INIT, c); await p.goto(PAGE); await p.click('#go');
    await p.waitForFunction(() => !document.getElementById('go').disabled, null, { timeout: 180000 }); const all = await p.textContent('#all'), out = (await p.inputValue('#out')) + (await p.textContent('#err')), last = await p.evaluate(() => __d.last.slice(-1)[0]);
    const ok = (v ? v.test(all) : !all && !(await p.isVisible('#res'))) && (!t || t.test(out)) && !er.length && (c.none || (last && last.join() === '159,12,0')); if (!ok) bad++; console.log((ok ? 'ok   ' : 'FAIL ') + n + (ok && i ? '' : '\n' + out + er)); if (!i && process.argv[3]) await p.screenshot({ path: process.argv[3], fullPage: true }); await p.context().close(); };
  const run = async (k) => { while (k < T.length) { const i = k; k += 3; await one(T[i], i); } }; await Promise.all([0, 1, 2].map(run));
  { const p = await (await b.newContext()).newPage(); await p.addInitScript(INIT, {}); await p.goto(PAGE); await p.click('#go'); await p.waitForTimeout(7000); const l = await p.evaluate(async () => { dispatchEvent(new Event('pagehide')); const a = __d.last.slice(-1)[0].join(), n = __d.n; await new Promise((r) => setTimeout(r, 300)); return [a, __d.n - n]; }); const ok = l[0] === '159,12,0' && !l[1]; if (!ok) bad++; console.log((ok ? 'ok   ' : 'FAIL ') + 'closed halfway: the keyboard as it was ' + l); }
  await b.close(); console.log(bad ? bad + ' FAILED' : 'PASSED'); process.exit(bad ? 1 : 0);
})();
