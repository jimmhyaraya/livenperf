// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Jimmhy Araya
// The page of tools/build_ctlr_page.sh in Chromium, from the disk, with a simulated Launchkey 37 MK4 on Web MIDI: the real
// firmware and the real layer between them.   node test.cjs livenperf-launchkey.html [screenshot.png]
const { chromium } = require('playwright'), path = require('path');
const PAGE = 'file://' + path.resolve(process.argv[2]), SHOT = process.argv[3];
const INIT = () => {
  const D = window.__d = { sent: [], peak: 0, alive: true };
  const port = (type, id, name) => ({ type, id, name, state: 'connected', onmidimessage: null, send(b) { if (!D.alive) throw new Error('gone'); D.sent.push([id, [...b]]); if (b[0] === 0xB6 && b[1] === 0x1D || b[0] === 0xB6 && b[1] === 0x1E) setTimeout(() => D.em('d', [0xB6, b[1], b[1] === 0x1D && b[2] === 1 ? 15 : b[2]]), 3);   /* (it says its mode back; Drum as 0F) */
    if (b[0] === 0xF0 && b[1] === 0x7E) setTimeout(() => D.em('d', [0xF0, 0x7E, 0, 6, 2, 0, 0x20, 0x29, 0x44, 1, 0, 1, ...(D.old ? [1, 1, 9, 0x5C] : [2, 0, 12, 0x6E]), 0xF7]), 5); } });
  D.p = [port('input', 'k', 'Launchkey MK4 37 MIDI Out'), port('input', 'd', 'Launchkey MK4 37 DAW Out'), port('output', 'K', 'Launchkey MK4 37 MIDI In'), port('output', 'D', 'Launchkey MK4 37 DAW In')];
  const acc = { inputs: new Map(D.p.slice(0, 2).map((x) => [x.id, x])), outputs: new Map(D.p.slice(2).map((x) => [x.id, x])), onstatechange: null };
  D.em = (id, ...l) => { const p = D.p.find((x) => x.id === id); for (const b of l) if (p.onmidimessage) p.onmidimessage({ data: Uint8Array.from(b) }); };
  D.state = (s) => { D.alive = s === 'connected'; for (const x of D.p) { x.state = s; if (acc.onstatechange) acc.onstatechange({ port: x }); } };
  Object.defineProperty(navigator, 'requestMIDIAccess', { configurable: true, value: async () => { if (D.deny) throw new DOMException('no', 'NotAllowedError'); return acc; } });
  const con = AudioNode.prototype.connect; AudioNode.prototype.connect = function (to, ...a) {   // (what is heard)
    if (to instanceof AudioDestinationNode) { const n = this.context.createAnalyser(), f = new Float32Array(n.fftSize); con.call(this, n); D.ctx = this.context; setInterval(() => { n.getFloatTimeDomainData(f); for (const v of f) D.peak = Math.max(D.peak, Math.abs(v)); }, 20); }
    return con.call(this, to, ...a); };
};
let bad = 0; const ok = (c, t, x = '') => { if (!c) bad++; console.log((c ? 'ok   ' : 'FAIL ') + t + (c ? '' : '  ' + x)); };
(async () => {
  const b = await chromium.launch({ args: ['--autoplay-policy=no-user-gesture-required'] }), c = await b.newContext({ viewport: { width: 1000, height: 1500 } }), p = await c.newPage(), errs = [];
  p.on('pageerror', (e) => errs.push(String(e))); p.on('console', (m) => m.type() === 'error' && errs.push(m.text())); await p.addInitScript(INIT);
  const W = (ms) => p.waitForTimeout(ms), sent = (clear = true) => p.evaluate((x) => { const r = __d.sent; if (x) __d.sent = []; return r; }, clear), em = (id, ...l) => p.evaluate(([i, l]) => __d.em(i, ...l), [id, l]);
  const text = (l) => { const s = ['', '', '']; for (const [, m] of l) if (m[0] === 0xF0 && m[6] === 6 && m[7] === 0x20) s[m[8]] = String.fromCharCode(...m.slice(9, -1)); return s; };
  const scr = () => p.evaluate(() => { const d = document.getElementById('cv').getContext('2d').getImageData(0, 0, 480, 320).data; let h = 0, n = 0; for (let i = 0; i < d.length; i += 4) { h = (h * 31 + d[i] * 65536 + d[i + 1] * 256 + d[i + 2]) >>> 0; if (d[i] + d[i + 1] + d[i + 2] > 60) n++; } return [h, n]; });
  const btn = async (cc) => { await em('d', [0xB0, cc, 127]); await W(80); await em('d', [0xB0, cc, 0]); await W(350); };
  await p.goto(PAGE); await p.click('#go'); await p.waitForSelector('#run:not([hidden])', { timeout: 20000 }); await W(3500);
  let l = await sent();
  ok(!(await p.textContent('#err')), 'starts from the disk', await p.textContent('#err')); ok(/Conectado/.test(await p.textContent('#st')), 'finds the keyboard');
  ok(l.length && l[0][1].join() === '159,12,127', 'DAW mode first', JSON.stringify(l[0])); ok(l.every((x) => x[0] === 'D'), 'all to the DAW port');
  ok((await scr())[1] > 2000, 'the screen is drawn', JSON.stringify(await scr()));
  await W(1500); { const q = await sent(); ok(!q.some(([, m]) => m[0] === 0xB6), 'its modes are not sent again and again', JSON.stringify(q.slice(0, 4))); l = l.concat(q); }
  await btn(0x4D); await btn(0x4D); await W(500); l = l.concat(await sent());   // HOME: past the first start's guide
  const pads = new Map(); for (const [, m] of l) if (m[0] === 0x99) pads.set(m[1], m[2]);
  ok(pads.size === 16, '16 pads told', String(pads.size)); ok([...pads.values()].filter(Boolean).length >= 1, 'pads with colour', JSON.stringify([...pads]));
  const bt = new Map(); for (const [, m] of l) if (m[0] === 0xB3) bt.set(m[1], m[2]); ok([...bt].filter(([, v]) => v).map(([k]) => k).sort((a, b) => a - b).join() === [0x4A, 0x4B, 0x4C, 0x4D, 0x66, 0x67, 0x68, 0x69, 0x6A, 0x6B, 0x73, 0x74, 0x75, 0x76].join(), '14 buttons lit (STAGE has no pages: their arrows dark)', JSON.stringify([...bt]));
  ok(text(l)[0].length <= 16 && text(l)[1].length <= 13 && text(l)[2].length <= 13, 'its lines fit'); ok(text(l).join('').trim().length > 5 && !/CONNECTING/.test(text(l)[1]), 'its screen: ' + JSON.stringify(text(l))); ok(!l.some(([, m]) => m[0] === 0xF0 && /RETURN|DATA P|HOLD HOME 3 S: SHO$/.test(String.fromCharCode(...m.slice(9, -1)))), 'no key named that it has not');
  await p.evaluate(() => { __d.peak = 0; }); await em('k', [0x90, 60, 100]); await W(500); const pk = await p.evaluate(() => __d.peak); await em('k', [0x80, 60, 0]); ok(pk > 0.005, 'a key sounds: ' + pk.toFixed(3));
  await sent(); await em('d', ...Array(6).fill([0xBF, 85, 62])); await W(400); let t = text(await sent()); ok(/\d/.test(t[1]), 'knob 1 says its name and value: ' + JSON.stringify(t));
  let a = await scr(); await em('d', [0xB0, 0x68, 127], [0xB0, 0x69, 127]); await W(80); await em('d', [0xB0, 0x69, 0], [0xB0, 0x68, 0]); await W(400); let g = await scr(); ok(a[0] !== g[0], '> held + Function: GLO opens its page'); if (SHOT) await p.screenshot({ path: SHOT }); await btn(0x34); ok((await scr())[0] !== g[0], 'the arrow by the knobs: the next page'); await sent(); await btn(0x66); await W(900); t = text(await sent()); ok(t[0] === 'STAGE' || /BANK/.test(t.join()), 'Track >: the next bank, on STAGE: ' + JSON.stringify(t)); await btn(0x67); await btn(0x4D);
  a = await scr(); { const r = await p.locator('#cv').boundingBox(); await p.mouse.click(r.x + r.width * .5, r.y + r.height * .5); await W(400); }
  ok((await scr())[1] > 500, 'a click on the screen: alive'); await btn(0x4D);
  await p.click('[data-o="1"][data-v="1"]'); await W(400); l = await sent(); ok(l.some(([, m]) => m[0] === 0xF0 && m[6] === 1 && m[7] === 0x43), 'pads B: colour by SysEx'); await p.click('[data-o="1"][data-v="0"]');
  await p.click('[data-o="2"][data-v="2"]'); await W(400); l = await sent(); ok(l.some(([, m]) => m[0] === 0xB0), 'buttons B: the palette'); await p.click('[data-o="2"][data-v="0"]');
  await em('k', [0x90, 64, 100]); await p.evaluate(() => __d.state('disconnected')); await W(2600); ok(/No se ve/.test(await p.textContent('#st')), 'unplugged: said'); await p.evaluate(() => { __d.sent = []; __d.state('connected'); }); await W(1200);
  l = await sent(); ok(/Conectado/.test(await p.textContent('#st')) && l[0] && l[0][1][0] === 0x9F, 'plugged again: all back');
  await p.evaluate(() => { __d.peak = 0; }); await W(300); ok((await p.evaluate(() => __d.peak)) < 0.01, 'the key held when it went is not left sounding', String(await p.evaluate(() => __d.peak)));
  await p.locator('#chk button').filter({ hasText: 'Bien' }).first().click(); const rep = await p.inputValue('#out'); ok(/BIEN +Los pads/.test(rep) && /firmware 1646/.test(rep) && /se hablan: sí/.test(rep) && /DAW bf 55 x6/.test(rep), 'the report', rep);
  ok(!/se detuvo/.test(rep), 'no crash, no silence');
  await p.evaluate(() => ctx.suspend()); await W(2500); ok(await p.isVisible('#wake') && /el sonido se detuvo/.test(await p.inputValue('#out')), 'Chrome stops the sound: said, and in the report'); await p.click('#wake'); await W(2500); ok(!(await p.isVisible('#wake')), 'and it goes on');
  const n = await p.evaluate(() => new Promise((r) => { const q = indexedDB.open('livenperf-launchkey', 1); q.onsuccess = () => { const c = q.result.transaction('f').objectStore('f').count(); c.onsuccess = () => { q.result.close(); r(c.result); }; }; })); ok(n > 0, 'saved in the browser: ' + n);
  await p.evaluate(() => { __d.sent = []; dispatchEvent(new Event('pagehide')); }); l = await sent(); ok(l.length && l[l.length - 1][1].join() === '159,12,0', 'on leaving, the keyboard goes back to its own mode');
  await p.reload(); await p.click('#go'); await p.waitForSelector('#run:not([hidden])'); await W(1500); ok(!(await p.textContent('#err')), 'opens again with what was saved');
  await p.reload(); await p.evaluate(() => { __d.deny = 1; }); await p.click('#go'); await W(300); ok(/no dio permiso/.test(await p.textContent('#err')) && await p.isEnabled('#go'), 'MIDI refused: said, can try again');
  await p.evaluate(() => { __d.deny = 0; __d.old = 1; __d.sent = []; }); await p.click('#go'); await p.waitForSelector('#run:not([hidden])'); await W(1500);
  ok(/firmware antiguo \(1244\)/.test(await p.textContent('#st')) && /firmware 1244 \(antiguo\)/.test(await p.inputValue('#out')) && text(await sent())[0] === 'OLD FIRMWARE', 'an old keyboard firmware: said, on both screens');
  await p.reload();
  await p.click('#alone'); await W(1500); ok(/Sin teclado/.test(await p.textContent('#st')), 'without a keyboard');
  ok(!errs.length, 'no page errors', errs.join(' | ')); await b.close(); console.log(bad ? bad + ' FAILED' : 'PASSED'); process.exit(bad ? 1 : 0);
})();
