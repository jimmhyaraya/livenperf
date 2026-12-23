// Yei quick start PDFs (same method as LIVEnPERF's quick-start-build.cjs: Chromium print, A4 landscape, CSS page size).
// usage: (cd <repo>/docs && python3 -m http.server PORT) & PORT=PORT NODE_PATH=$(npm root -g) node build-pdf.cjs
const { chromium } = require('playwright');
const path = require('path');
const port = process.env.PORT || 8796;
(async () => {
  const b = await chromium.launch();
  for (const u of ['yei/quick-start/', 'yei/quick-start/es/']) {
    const p = await b.newPage({ deviceScaleFactor: 1 });
    const bad = [];
    p.on('response', r => { if (r.status() >= 400) bad.push(r.status() + ' ' + r.url()); });
    p.on('requestfailed', r => bad.push('FAIL ' + r.url()));
    await p.goto(`http://localhost:${port}/` + u, { waitUntil: 'networkidle' });
    await p.emulateMedia({ media: 'print' });
    const tag = u.includes('/es/') ? 'es' : 'en';
    const over = await p.evaluate(() => [...document.querySelectorAll('.page')].map((s, i) => { const f = s.querySelector('.foot'); const kids = [...s.children].filter(k => k !== f); const bottom = Math.max(...kids.map(k => k.getBoundingClientRect().bottom)); return (s.scrollHeight > s.clientHeight + 1 || (f && bottom > f.getBoundingClientRect().top)) ? (i + 1) + ':' + Math.round(bottom - f.getBoundingClientRect().top) : 0; }).filter(Boolean));
    await p.pdf({ path: path.join(__dirname, '..', `quick-start-yei-${tag}.pdf`), format: 'A4', landscape: true, preferCSSPageSize: true, printBackground: true });
    console.log(u, 'bad:', bad, 'overflowing pages (page:px):', over);
    await p.close();
  }
  await b.close();
})();
