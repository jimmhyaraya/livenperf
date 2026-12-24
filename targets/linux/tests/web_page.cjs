// SPDX-License-Identifier: GPL-3.0-only
// The real editor (web/editor/box.sh's OUT/box) in a real browser, on the real lnp-web and lnp-host: a phone and a computer.
//   node targets/linux/tests/web_page.cjs OUT/box [pictures-dir]      (B=build/linux; needs Playwright)
// It opens by the QR's address, draws every synth's panel, turns a knob and the firmware has the new value after opening the page
// again, plays a key, and SHOW on the unit turns it off. The sound's blocks meanwhile, in the last line.
const { chromium } = require('playwright'), { spawn } = require('child_process'), fs = require('fs'), os = require('os'), path = require('path');
const [, , www, shots] = process.argv, B = process.env.B || 'build/linux', T = fs.mkdtempSync(os.tmpdir() + '/wp'), PORT = 8061;
let bad = 0; const ok = (c, m, x) => { console.log((c ? 'ok   ' : 'FAIL ') + m + (c || x === undefined ? '' : '  ' + JSON.stringify(x))); if (!c) bad++; }, nap = (t) => new Promise((r) => setTimeout(r, t));
fs.writeFileSync(T + '/s.txt', require('child_process').execSync('sh ' + path.join(__dirname, 'web_script.sh')) + `3600 shot ${T}/unit.ppm\n`);
const kid = spawn('sh', [path.join(__dirname, 'web_try.sh'), www, PORT, '--midi-log', T + '/midi.txt'], { env: { ...process.env, B, T }, detached: true, stdio: 'ignore' });
const end = () => { try { process.kill(-kid.pid, 'SIGTERM'); } catch {} };
(async () => {
  for (let i = 0; i < 100; i++) { try { if ((await fetch(`http://127.0.0.1:${PORT}/lnp-box.json`)).ok) break; } catch {} await nap(200); }
  const b = await chromium.launch(), errs = [], asked = [];
  const open = async (w, h) => { const phone = w < 600, c = await b.newContext({ viewport: { width: w, height: h }, isMobile: phone, hasTouch: phone, deviceScaleFactor: 2, locale: 'en-US' }), p = await c.newPage(); p.setDefaultTimeout(20000);
    p.on('pageerror', (e) => errs.push(e.message)); p.on('console', (m) => m.type() === 'error' && errs.push(m.text())); p.on('request', (r) => { const u = new URL(r.url()); if (/^(http|ws)/.test(u.protocol) && u.port !== String(PORT)) asked.push(r.url()); });
    const t = Date.now(); await p.goto(`http://127.0.0.1:${PORT}/#pin=123456`); await p.waitForSelector('.syn .sed:not(.going) .panel'); p.took = Date.now() - t; return p; };
  const shot = (p, n) => shots && (fs.mkdirSync(shots, { recursive: true }), p.screenshot({ path: `${shots}/${n}.png` }));
  for (const [who, w, h] of [['phone', 390, 844], ['computer', 1360, 900]]) {
    const p = await open(w, h); ok(true, `${who}: opens, ${p.took} ms to its first panel`);
    const names = await p.$$eval('.yesyn button', (l) => l.map((e) => e.textContent)), miss = [];
    for (const n of names) { await p.locator('.yesyn button', { hasText: new RegExp(`^${n}$`) }).click(); await nap(350); const c = '.p-' + n.toLowerCase(); if (!(await p.locator(`.sed:not(.going) .panel${c}`).count()) && !(await p.waitForSelector(`.sed:not(.going) .panel${c}`, { timeout: 5000 }).catch(() => 0)) && !(await p.locator('.yehint').count())) miss.push(n); if (/^J-(PRO|MINI|DX7)$/.test(n)) await shot(p, `${who}-${n}`); }
    ok(names.length > 8 && !miss.length, `${who}: ${names.length} synths, each with its panel`, miss);
    await p.locator('.yesyn button', { hasText: /^J-PRO$/ }).click(); await p.waitForSelector('.sed:not(.going) .panel.p-j-pro');
    const k = p.locator('.panel .vc[role=slider]').first(), v0 = await k.getAttribute('aria-valuetext'); await k.focus(); const up = who === 'phone' ? 'ArrowUp' : 'ArrowDown';
    for (let i = 0; i < 3; i++) { await p.keyboard.press(up); await nap(60); } await nap(300); const v1 = await k.getAttribute('aria-valuetext'); ok(v1 !== v0, `${who}: a knob turned (${v0} to ${v1})`);
    await p.locator('.pkeys .pkey').first().click({ position: { x: 6, y: 40 } }).catch((e) => ok(false, `${who}: a key`, e.message)); await nap(200);
    await p.context().close();
    const q = await open(w, h); await nap(400); const v2 = await q.locator('.panel .vc[role=slider]').first().getAttribute('aria-valuetext'); ok(v2 === v1, `${who}: opened again, the unit has the new value`, [v1, v2]); await q.context().close();
  }
  ok(!errs.length, 'no error on the page', errs.slice(0, 5)); ok(!asked.length, 'nothing asked of the internet', asked.slice(0, 5));
  if (shots && fs.existsSync(T + '/unit.ppm')) fs.copyFileSync(T + '/unit.ppm', shots + '/unit.ppm');
  await b.close(); end(); await nap(800); const f = (fs.readFileSync(T + '/host.log', 'utf8').match(/.*block avg.*/g) || ['(no figures)']).pop(); ok(+(/peak ([\d.]+)/.exec(f) || [])[1] > 0.02, 'the page\'s keys sound, however short the tap'); console.log(f); console.log(bad ? `web_page: ${bad} FAILED` : 'web_page: PASSED'); process.exit(bad ? 1 : 0);
})().catch((e) => { console.log('web_page: FAILED', e.message); end(); process.exit(1); });
