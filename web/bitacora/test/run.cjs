// SPDX-License-Identifier: GPL-3.0-only OR MIT
// The log end to end: schema.sql on a local PostgreSQL 16 behind a stand-in for the REST API, and the page in a phone
// and on a desktop. Needs postgres and Playwright; run as root: NODE_PATH=$(npm root -g) node web/bitacora/test/run.cjs [shots dir]
const { execFileSync: X, execFile } = require("child_process"), http = require("http"), fs = require("fs"), path = require("path"), crypto = require("crypto");
const { chromium } = require("playwright"), D = "/tmp/bitacora-pg", PG = "/usr/lib/postgresql/16/bin", P = "5497", shots = process.argv[2];
const su = c => X("su", ["postgres", "-c", c], { stdio: ["ignore", "ignore", "inherit"] });
const psql = (sql, u = "postgres") => new Promise((ok, no) => { const c = execFile("psql", ["-h", D, "-p", P, "-U", u, "-qtA", "-v", "ON_ERROR_STOP=1", "-v", "VERBOSITY=verbose", "-d", "postgres"], { maxBuffer: 1 << 26 }, (e, o, r) => e ? no(new Error(r)) : ok(o.trim())); c.stdin.end(sql); });
let n = 0; const t = (ok, m) => { if (!ok) throw new Error("FAIL - " + m); n++; console.log("ok - " + m); };
const K = { jim: "k-uno", ja: "k-dos", cl: "k-tres" }, q = v => typeof v === "boolean" || v === null ? String(v) : "$q$" + (typeof v === "object" ? JSON.stringify(v) : v) + "$q$";
let down = false;
const srv = http.createServer((req, res) => {
  const m = req.url.match(/^\/rest\/v1\/rpc\/(\w+)/);
  if (!m) { res.setHeader("Content-Type", "text/html"); return res.end(fs.readFileSync(path.join(__dirname, "../../../docs/bitacora/index.html"), "utf8").replace("<script type=\"module\">", "<script>window.BITACORA_DB={url:location.origin,key:'x'}</script><script type=\"module\">")); }
  let b = ""; req.on("data", d => b += d).on("end", async () => {
    if (down) return req.socket.destroy();
    try { const a = JSON.parse(b), o = await psql(`select public.${m[1]}(${Object.entries(a).map(([k, v]) => `${k} => ${q(v)}`).join(", ")})`, "anon"); res.setHeader("Content-Type", "application/json"); res.end(o === "t" ? "true" : o === "f" ? "false" : o || "null"); }
    catch (e) { res.statusCode = 400; res.end(JSON.stringify({ code: (e.message.match(/ERROR:\s+(\w{5})/) || [])[1] })); }
  });
});
const call = async (fn, a) => { const r = await fetch("http://localhost:8798/rest/v1/rpc/" + fn, { method: "POST", body: JSON.stringify(a) }), j = await r.json(); if (!r.ok) throw new Error(j.code); return j; };
const denied = async (p, code) => { try { await p; return false; } catch (e) { return e.message.includes(code); } };
(async () => {
  X("rm", ["-rf", D]); fs.mkdirSync(D); X("chown", ["postgres", D]);
  su(`${PG}/initdb -D ${D}/d -A trust && ${PG}/pg_ctl -w -D ${D}/d -o '-k ${D} -p ${P} -c listen_addresses=' -l ${D}/log start`);
  let br;
  try {
    // as Supabase does: new functions and tables in public are open to anon unless they are closed
    await psql("create role anon login; create role authenticated; alter default privileges in schema public grant execute on functions to anon, authenticated; alter default privileges grant all on tables to anon");
    const sql = fs.readFileSync(path.join(__dirname, "../schema.sql"), "utf8"); await psql(sql); await psql(sql);
    for (const [name, k, role] of [["Jim", K.jim, "user"], ["Ana", K.ja, "user"], ["Claude", K.cl, "claude"]]) await psql(`insert into obs.people (name, role, key_hash) values ('${name}','${role}','\\x${crypto.createHash("sha256").update(k).digest("hex")}')`);
    await new Promise(r => srv.listen(8798, r));
    t(await denied(call("obs_list", { k: "otra" }), "42501"), "a wrong key gets nothing");
    t(await denied(call("obs_add", { k: "", cid: crypto.randomUUID(), d: { body: "x" } }), "42501"), "no key cannot write");
    for (const [f, a] of [["obs_edit", { id: 1, rev: 1, d: {} }], ["obs_note", { id: 1, cid: crypto.randomUUID(), body: "x" }], ["obs_image", { id: 1 }], ["obs_image_del", { id: 1 }], ["obs_audio", { id: 1 }], ["obs_audio_text", { id: 1, was: "", body: "x" }], ["obs_audio_add", { id: 1, cid: crypto.randomUUID(), mime: "audio/mp4", secs: 1, b64: "AA==", as_note: true, body: "" }], ["obs_alert_add", { cid: crypto.randomUUID(), d: { title: "x" } }], ["obs_alert_withdraw", { id: 1 }], ["obs_image_add", { id: 1, cid: crypto.randomUUID(), mime: "image/png", b64: "AA==" }]]) t(await denied(call(f, { k: "otra", ...a }), "42501"), f + " needs a key");
    t(await denied(psql("select * from obs.items", "anon"), "42501") && await denied(psql("select obs.who('k-uno')", "anon"), "42501"), "the tables are not reachable directly");
    const cid = crypto.randomUUID(), a = await call("obs_add", { k: K.ja, cid, d: { product: "Yei Edition", version: "0.7.5", synth: "J-PRO", sound: "Flutes", body: "El <b>trino</b> baja" } });
    t((await call("obs_add", { k: K.ja, cid, d: { body: "otra" } })).id === a.id, "a repeated send adds one row");
    const e1 = await call("obs_edit", { k: K.cl, id: a.id, rev: a.rev, d: { answer: "Lo reviso", status: "revision" } });
    t(e1.item.answer === "Lo reviso" && e1.item.author === "Ana" && e1.item.updated_by === "Claude", "an answer keeps who wrote what");
    t((await call("obs_edit", { k: K.jim, id: a.id, rev: a.rev, d: { answer: "pisa" } })).conflict && (await call("obs_list", { k: K.jim })).items[0].answer === "Lo reviso", "an old revision changes nothing");
    t(await denied(call("obs_edit", { k: K.jim, id: a.id, rev: 2, d: { status: "rara" } }), "23514"), "only the known states");
    br = await chromium.launch({ args: ["--use-fake-device-for-media-stream", "--use-fake-ui-for-media-stream"] }); const errs = [];
    const page = async (o, k) => { const c = await br.newContext({ locale: "es-CL", ...o }), p = await c.newPage(); p.on("pageerror", e => errs.push(e.message)); p.setDefaultTimeout(8000); await p.goto("http://localhost:8798/bitacora/" + (k ? "#k=" + k : "")); return p; };
    const phone = { viewport: { width: 390, height: 844 }, deviceScaleFactor: 2, hasTouch: true, isMobile: true };
    const no = await page(phone); await no.waitForSelector("#enter:not([hidden])"); t((await no.textContent("#enter")).includes("sin tu clave"), "without a link it says how to get in"); await no.fill("#link", "http://localhost:8798/bitacora/#k=" + K.ja); await no.click("#enter button"); await no.waitForSelector(".item"); t(await no.isVisible("#new") && await no.isHidden("#enter"), "pasting the link there opens it");
    const bad = await page(phone, "mala"); await bad.waitForSelector("#msg:not([hidden])"); t((await bad.textContent("#msg")).includes("no da acceso") && await bad.isHidden("#new") && await bad.isVisible("#enter"), "a bad link shows nothing");
    const p = await page(phone, K.ja); await p.waitForSelector(".item");
    t((await p.textContent(".body")).includes("<b>trino</b>"), "text is shown as text, never as HTML");
    await p.click("#new"); await p.fill("[name=version]", "0.7.5"); await p.fill("[name=synth]", "J-8"); await p.fill("[name=sound]", "Brass 1"); await p.fill("[name=body]", "Suena un clic al soltar la tecla.\nEsperaba que se apagara suave.");
    const png = await p.evaluate(() => { const c = document.createElement("canvas"); c.width = 3000; c.height = 2000; const g = c.getContext("2d"); g.fillStyle = "#6cbe8c"; g.fillRect(0, 0, 3000, 2000); g.fillStyle = "#1a0f02"; g.font = "400px sans-serif"; g.fillText("J-8 Brass", 300, 1100); return c.toDataURL().split(",")[1]; });
    const file = { name: "foto.png", mimeType: "image/png", buffer: Buffer.from(png, "base64") };
    let ch = p.waitForEvent("filechooser"); await p.click("#addimg"); await (await ch).setFiles([file]); await p.waitForSelector("#pend img");
    if (shots) await p.screenshot({ path: shots + "/form.png" });
    down = true; await p.click("#send"); await p.waitForSelector("#fmsg:not([hidden])"); t((await p.inputValue("[name=body]")).includes("clic"), "without a connection the text stays"); down = false;
    await p.click("#send"); await p.waitForSelector("#dlg", { state: "hidden" }); await p.waitForSelector(".item .imgs img");
    t(await p.locator(".item").count() === 2 && (await p.locator(".item").first().textContent()).includes("Brass 1"), "a new observation with a picture, from a phone");
    const st = await psql("select octet_length(data) from obs.images"); t(+st < 400000, "the picture is reduced (" + st + " bytes)");
    await p.click(".item .imgs button"); await p.waitForSelector("#view img"); t(await p.evaluate(() => document.querySelector("#view img").naturalWidth) === 1600, "the picture opens large"); await p.click("#vclose");
    for (const [w, hh] of [[320, 568], [390, 660], [844, 390], [1280, 860]]) { await p.setViewportSize({ width: w, height: hh }); for (const y of [0, 400]) { await p.evaluate(y => scrollTo(0, y), y); const b = await p.locator("#new").boundingBox(); if (!b || b.y < 0 || b.y + b.height > hh || b.x > w / 3 || await p.evaluate(([x, y]) => document.elementFromPoint(x, y)?.id, [b.x + 20, b.y + 20]) !== "new") { if (shots) await p.screenshot({ path: shots + "/bad.png" }); throw new Error("FAIL - button at " + w + "x" + hh + " y" + y + " " + JSON.stringify(b)); }; } if (shots) await p.screenshot({ path: `${shots}/top${w}.png` }); }
    await p.setViewportSize({ width: 390, height: 844 }); t(true, "the button for a new one is always in view, top left, on small, wide and large screens");
    const d = await page({ viewport: { width: 1280, height: 860 } }, K.jim); await d.waitForSelector(".item");
    const c2 = d.locator(".item", { hasText: "Brass 1" });
    await c2.getByText("Responder", { exact: true }).click(); await c2.locator("textarea").fill("Encontrado: se corrige en la próxima."); await c2.locator("form input").fill("0.7.6");
    await call("obs_note", { k: K.cl, id: 2 + (await call("obs_list", { k: K.cl })).items[0].id - 2, cid: crypto.randomUUID(), body: "Medido: el clic dura 3 ms." });
    await c2.getByText("Guardar", { exact: true }).click(); await c2.getByText("Queda en la versión 0.7.6").waitFor();
    t((await c2.textContent()).includes("3 ms"), "a comment that arrived meanwhile does not block the answer");
    await c2.locator("select").selectOption("corregida"); await d.getByText("Resueltas 1").click(); t(await d.locator(".item").count() === 1, "anyone changes the state");
    await d.locator(".item").getByText("Editar respuesta").click(); await d.locator(".item textarea").fill("Texto de Jim");
    const cur = (await call("obs_list", { k: K.cl })).items[0]; await call("obs_edit", { k: K.cl, id: cur.id, rev: cur.rev, d: { answer: "Texto de Claude" } });
    await d.locator(".item").getByText("Guardar", { exact: true }).click(); await d.waitForSelector("#msg:not([hidden])");
    t((await d.textContent("#msg")).includes("Texto de Claude") && await d.locator(".item textarea").inputValue() === "Texto de Jim", "two answers at once: it warns and keeps what was typed");
    await d.locator(".item").getByText("Guardar", { exact: true }).click(); await d.locator(".item .ans .body", { hasText: "Texto de Jim" }).waitFor();
    await d.locator(".item").getByText("Ver cambios").click(); t((await d.locator(".item").textContent()).includes("Antes: Texto de Claude"), "what was there before is kept in the trail");
    await p.reload(); await p.getByText("Resueltas 1").click(); t(await p.locator(".fresh").count() === 1, "the other person sees it marked as new"); await p.getByText("Marcar como visto").click(); t(await p.locator(".fresh").count() === 0, "and can clear the mark");
    t(await p.evaluate(() => document.documentElement.scrollWidth <= innerWidth), "nothing wider than the phone");
    await p.locator(".item").getByText("Comentar", { exact: true }).click(); await p.locator(".item textarea").fill("Ahora sí"); await p.locator(".item").getByText("Guardar", { exact: true }).click(); await p.locator(".notes", { hasText: "Ahora sí" }).waitFor(); t(true, "a comment from the phone");
    await p.getByText("Todas 2").click(); if (shots) await p.screenshot({ path: shots + "/phone.png" });
    await d.getByText("Todas 2").click(); if (shots) await d.screenshot({ path: shots + "/desk.png" });
    // voice
    await p.click("#new"); await p.fill("[name=synth]", "J-B3"); await p.fill("[name=body]", ""); await p.getByText("Grabar voz").click(); await p.getByText("Detener 0:02").waitFor(); if (shots) await p.screenshot({ path: shots + "/rec.png" });
    await p.getByText("Detener").click(); await p.waitForSelector("#recbox audio"); down = true; await p.click("#send"); await p.waitForSelector("#fmsg:not([hidden])"); t(await p.locator("#recbox audio").count() === 1, "without a connection the recording stays"); down = false;
    await p.click("#send"); await p.waitForSelector("#dlg", { state: "hidden" }); const v = p.locator(".item", { hasText: "J-B3" }); await v.getByText("Escuchar 0:02").waitFor(); t((await v.textContent()).includes("Observación de voz"), "an observation only by voice");
    t(+await psql("select octet_length(data) from obs.audios") > 2000, "the sound is stored"); await v.getByText("Escuchar").click(); await v.locator("audio").waitFor();
    t(await v.locator("audio").evaluate(async a => { for (let n = 0; n < 40 && !(a.currentTime > .2); n++) await new Promise(r => setTimeout(r, 100)); return a.currentTime > .2; }), "and it plays");
    await v.getByText("Comentar", { exact: true }).click(); await v.getByText("Grabar voz").click(); await v.getByText("Detener 0:01").waitFor(); await v.getByText("Guardar", { exact: true }).click(); await v.locator(".notes", { hasText: "Nota de voz" }).getByText("Escuchar").waitFor(); t(await v.locator(".notes").getByText("Escuchar").count() === 1, "a comment by voice; saving stops the recording");
    const vi = (await call("obs_list", { k: K.cl })).items[0]; await call("obs_audio_text", { k: K.cl, id: vi.audios[0].id, was: "", body: "Suena un zumbido en el órgano" });
    t((await call("obs_audio_text", { k: K.jim, id: vi.audios[0].id, was: "", body: "pisa" })).conflict, "a text already written is not overwritten blindly");
    await p.reload(); await v.getByText("Suena un zumbido en el órgano").waitFor(); await v.getByText("Corregir texto").click(); await v.locator("textarea").fill("Suena un zumbido en el J-B3"); await v.getByText("Guardar", { exact: true }).click(); await v.getByText("Suena un zumbido en el J-B3").waitFor(); t(true, "the text appears and can be corrected");
    await p.fill("#q", "zumbido"); await p.waitForFunction(() => document.querySelectorAll(".item").length === 1); t(true, "the search finds what was said"); await p.fill("#q", "");
    await p.click("#new"); await p.getByText("Grabar voz").click(); await p.getByText("Detener").waitFor(); await p.click("#cancel"); await p.waitForTimeout(300); t(await psql("select count(*) from obs.audios") === "2", "cancelling throws the recording away"); await p.click("#new"); await p.getByText("Grabar voz").waitFor(); await p.click("#cancel");
    if (shots) await p.screenshot({ path: shots + "/voice.png" });
    await d.locator(".item", { hasText: "trino" }).getByText("Eliminar").click(); await d.getByText("Sí, eliminar").click(); await d.waitForFunction(() => ![...document.querySelectorAll(".item")].some(x => x.textContent.includes("trino"))); t(await psql("select count(*) from obs.items where deleted") === "1", "a deleted one leaves the list and stays in the database");
    // notices
    const al = (d, k = K.cl) => call("obs_alert_add", { k, cid: crypto.randomUUID(), d });
    t(await denied(al({ title: "x" }, K.ja), "42501") && await denied(call("obs_alert_withdraw", { k: K.jim, id: 1 }), "42501") && await denied(call("obs_alert_seen", { k: "otra", id: 1 }), "42501"), "only the threads publish notices");
    t(await denied(al({ title: "x", url: "javascript:alert(1)" }), "23514") && await denied(al({ title: "x", kind: "version" }), "23514"), "a notice only links to https, and a version says which");
    t(await p.isHidden("#bell") && await p.locator(".al").count() === 0, "without notices nothing shows");
    await al({ kind: "compilando", product: "Yei Edition", version: "0.7.5", title: "Se está compilando la Yei Edition 0.7.5" }); await p.reload(); await p.locator("#alerts .al").waitFor(); t((await p.textContent("#bell")) === "Avisos1", "a build that begins shows on top");
    const v5 = await al({ kind: "version", product: "Yei Edition", version: "0.7.5", title: "Ya puedes instalar la Yei Edition 0.7.5", body: "El <b>bend</b> muestra su número.\nFlutes ya no tiembla.", url: "https://example.com/i/" });
    await al({ kind: "version", product: "LIVEnPERF", version: "2.7", title: "LIVEnPERF 2.7" }); await p.reload(); await p.locator("#alerts .al").nth(1).waitFor();
    t(await p.locator("#alerts .al").count() === 2 && (await p.textContent("#alerts")).includes("<b>bend</b>") && await p.locator("#alerts a.go").getAttribute("href") === "https://example.com/i/", "the version replaces its build notice, not the other firmware's");
    for (const w of [320, 390]) { await p.setViewportSize({ width: w, height: 700 }); await p.evaluate(() => scrollTo(0, 0)); t(await p.evaluate(() => document.documentElement.scrollWidth <= innerWidth) && (await p.locator("#new").boundingBox()).y < 200, "with notices the page fits and the button stays, " + w + " px"); if (shots) await p.screenshot({ path: `${shots}/al${w}.png` }); }
    const a5 = p.locator("#alerts .al", { hasText: "0.7.5" }); down = true; await a5.getByText("Descartar").click(); await p.waitForSelector("#msg:not([hidden])"); t(await a5.count() === 1, "without a connection it is not dismissed"); down = false;
    await a5.getByText("Descartar").click(); await a5.waitFor({ state: "detached" }); await p.reload(); await p.locator("#alerts .al").waitFor(); t(await a5.count() === 0 && await p.title() === "(1) Bitácora", "dismissed, it does not come back");
    await d.reload(); await d.locator("#alerts .al").nth(1).waitFor(); t(await d.locator("#alerts .al").count() === 2, "the other person still sees it"); if (shots) await d.screenshot({ path: shots + "/aldesk.png" });
    await p.click("#bell"); t(await p.locator("#all .al").count() === 3 && (await p.textContent("#all")).includes("Descartado") && (await p.textContent("#all")).includes("Terminado"), "the menu keeps them all"); if (shots) await p.screenshot({ path: shots + "/almenu.png" });
    await p.locator("#all").getByText("Descartar", { exact: true }).click(); await p.waitForFunction(() => !document.querySelector("#alerts .al")); t(await p.textContent("#bell") === "Avisos", "and dismisses from there"); await p.click("#aclose");
    const v6 = await al({ kind: "version", product: "Yei Edition", version: "0.7.6", title: "Yei 0.7.6", url: "https://example.com/i/" }); await d.reload(); await d.locator("#alerts", { hasText: "0.7.6" }).waitFor(); await d.click("#bell");
    const o5 = d.locator("#all .al", { hasText: "instalar la Yei Edition 0.7.5" }); t(!(await d.textContent("#alerts")).includes("0.7.5") && (await o5.textContent()).includes("versión más nueva") && await o5.locator("a, button").count() === 0, "a newer version ends the request to install the older"); await d.click("#aclose");
    await call("obs_alert_withdraw", { k: K.cl, id: v6 }); await d.reload(); await d.locator("#alerts", { hasText: "0.7.5" }).waitFor(); t(!(await d.textContent("#all")).includes("0.7.6") && v5 < v6, "a withdrawn notice disappears and the one before counts again");
    for (let n = 1; n < 6; n++) await al({ title: "Nota " + n }); await d.reload(); await d.getByText("Ver 4 avisos más").waitFor(); t(await d.locator("#alerts .al").count() === 3, "many do not bury the list");
    await p.goto("http://localhost:8798/bitacora/"); await p.waitForSelector("#app:not([hidden])"); t(true, "the phone remembers the link");
    // questions
    await d.reload(); await p.reload(); await p.waitForSelector(".item"); await p.click("#new"); await p.locator("#kinds").getByText("Consulta").click(); t((await p.textContent("#dt")) === "Nueva consulta", "the form changes for a question"); await p.fill("[name=body]", "¿Cómo guardo un sonido?"); if (shots) await p.screenshot({ path: shots + "/ask.png" });
    await p.click("#send"); await p.waitForSelector("#dlg", { state: "hidden" }); await p.getByText("Consultas 1").click(); const qu = p.locator(".item"); t(await qu.count() === 1 && (await qu.textContent()).includes("Consulta N°"), "a question has its own list");
    const qi = (await call("obs_list", { k: K.cl })).items[0]; await call("obs_edit", { k: K.cl, id: qi.id, rev: qi.rev, d: { answer: "Mantén SAVE.", status: "corregida" } }); await p.reload(); await p.getByText("Consultas 1").click(); t((await qu.locator("select option:checked").textContent()) === "Respondida", "answered, it says so");
    // decisions
    const D1 = { person: "Ana", origin: "Yei Developer", question: "¿Compilamos la 0.7.9?", context: "Trae la <b>reverb</b> nueva.", options: [{ t: "Compilar", d: "Queda lista hoy." }, { t: "Esperar" }], best: 0, why: "Ya pasó las pruebas.", item: qi.id }, ask = (x = {}, k = K.cl) => call("obs_decision_add", { k, cid: crypto.randomUUID(), d: { ...D1, ...x } });
    const ans = (id, pin, x = {}, k = K.ja) => call("obs_decision_answer", { k, id, choice: 0, comment: "", pin, ...x });
    t(await denied(ask({}, K.jim), "42501") && await denied(call("obs_pin_set", { k: K.cl, pin: "482915" }), "42501") && await denied(ask({ person: "Claude" }), "P0002") && await denied(ask({ options: [{ t: "a" }] }), "23514") && await denied(ask({ best: 2 }), "23514"), "only the threads ask, only people are asked, two to four options");
    const d1 = await ask(); t(await denied(ans(d1, "482915", {}, K.jim), "42501") && await denied(ans(d1, "482915", {}, K.cl), "42501"), "nobody answers for someone else");
    t((await ans(d1, "482915")).pin === "none", "the link alone does not answer");
    await p.setViewportSize({ width: 390, height: 844 }); await p.reload(); const dc = p.locator("#decs .dec"); await dc.waitFor(); t((await dc.textContent()).includes("Te toca decidir") && (await dc.textContent()).includes("<b>reverb</b>") && await dc.getByText("Recomendada", { exact: true }).count() === 1, "the person sees the decision on top"); await p.evaluate(() => scrollTo(0, 0)); if (shots) await p.screenshot({ path: shots + "/dec.png" });
    await d.reload(); await d.locator(".item").first().waitFor(); t(await d.locator("#decs .dec").count() === 0, "the others are not asked"); await d.getByText("Decisiones 1").click(); t((await d.locator("#list .dec").textContent()).includes("Espera a Ana") && await d.locator("#list .opts button").count() === 0, "but can follow it");
    await dc.locator(".opts button").first().click(); const go = async (a, b) => { await p.fill("#pin", a); if (b !== undefined) await p.fill("#pin2", b); await p.click("#dok"); }, says = x => p.locator("#dmsg", { hasText: x }).waitFor();
    if (shots) await p.screenshot({ path: shots + "/pin.png" }); await go("111111", "111111"); await says("fácil"); await go("482915", "482916"); await says("no son iguales"); down = true; await go("482915", "482915"); await says("Sin conexión"); down = false;
    await p.fill("#dc", "Dale"); await p.click("#dok"); await p.waitForSelector("#ddlg", { state: "hidden" }); await dc.waitFor({ state: "detached" });
    const r1 = (await call("obs_list", { k: K.cl })).decisions[0]; t(r1.choice === 0 && r1.comment === "Dale" && r1.answered_at && r1.origin === "Yei Developer", "the answer, its time and who asked are kept");
    t(!JSON.stringify(await call("obs_list", { k: K.cl })).includes("$2a$") && (await psql("select pin_hash from obs.people where name='Ana'")).startsWith("$2a$"), "the PIN is stored scrambled and never sent"); t(await call("obs_pin_set", { k: K.ja, pin: "777123" }) === false, "a second PIN does not replace the first");
    t((await ans(d1, "482915", { choice: 1 })).already && (await call("obs_list", { k: K.cl })).decisions[0].choice === 0 && !await call("obs_decision_withdraw", { k: K.cl, id: d1 }), "an answered one does not change nor goes away");
    await d.reload(); await d.locator("#alerts", { hasText: "Ana creó su PIN" }).waitFor(); t(true, "everyone is told that the PIN was created"); await d.getByText("Decisiones 1").click(); t((await d.locator("#list .dec").textContent()).includes("Eligió: Compilar. Comentó: Dale"), "everyone sees what was decided"); if (shots) await d.screenshot({ path: shots + "/decdesk.png" });
    const d2 = await ask({ question: "¿Qué nombre?" }); t(await denied(ans(d2, "482915", { choice: -1 }), "23514") && await denied(ans(d2, "482915", { choice: 2 }), "23514"), "none of these needs a comment, and the option must exist");
    await p.reload(); await dc.getByText("Ninguna de estas").click(); t(await p.isHidden("#p2l"), "the next time it only asks for the PIN"); await go("999888"); await says("Escribe qué"); await p.fill("#dc", "NUBE"); await go("999888"); await says("no es tu PIN"); await go("482915"); await p.waitForSelector("#ddlg", { state: "hidden" }); t((await call("obs_list", { k: K.cl })).decisions[0].choice === -1, "another answer, in words");
    const d3 = await ask(); for (let n = 0; n < 4; n++) t((await ans(d3, "00000" + n)).pin === "wrong", "wrong PIN " + (n + 1)); t((await ans(d3, "000009")).pin === "locked" && (await ans(d3, "482915")).pin === "locked", "five wrong ones close it, even for the right one");
    await psql("update obs.people set pin_lock = now() - interval '1 second'"); t((await ans(d3, "482915")).decision.choice === 0, "and it opens again later");
    const d4 = await ask(); t(await call("obs_decision_withdraw", { k: K.cl, id: d4 }) && await denied(ans(d4, "482915"), "P0002"), "a withdrawn one cannot be answered");
    for (let n = 0; n < 3; n++) await ask({ question: "Pregunta " + n }); await p.setViewportSize({ width: 320, height: 700 }); await p.reload(); await p.locator("#decs .al").waitFor(); t(await p.locator("#decs .opts").count() === 0 && (await p.textContent("#decs")).includes("Te tocan 3 decisiones"), "several do not bury the page"); if (shots) await p.screenshot({ path: shots + "/decs3.png" }); await p.getByText("Ver y responder").click(); t(await p.locator("#list .dec").count() === 6 && await p.evaluate(() => document.documentElement.scrollWidth <= innerWidth), "many decisions, on a small phone");
    t(await denied(psql("select * from obs.decisions", "anon"), "42501") && await denied(psql("select pin_hash from obs.people", "anon"), "42501"), "decisions and PINs are not reachable directly");
    // the firmware on view
    const L = (await call("obs_add", { k: K.jim, cid: crypto.randomUUID(), d: { product: "LIVEnPERF", body: "Cosa de LIVEnPERF" } })).id; for (const [product, body] of [["Ambos", "Cosa de ambos"], ["Yei Edition", "Cosa de la Yei"]]) await call("obs_add", { k: K.jim, cid: crypto.randomUUID(), d: { product, body } });
    await al({ kind: "version", product: "LIVEnPERF", version: "2.8", title: "LIVEnPERF 2.8" }); await p.setViewportSize({ width: 320, height: 700 }); await p.reload(); await p.locator(".item").first().waitFor();
    const fwb = x => p.locator("#fw button", { hasText: x }), has = async x => (await p.textContent("#list")).includes(x), on = x => p.locator(`#fw [aria-pressed=true]:has-text("${x}")`).waitFor();
    await on("Todo"); t(await has("Cosa de LIVEnPERF") && await has("Cosa de la Yei"), "with little written it starts with everything");
    await fwb("Yei").click(); await on("Yei"); t(!await has("Cosa de LIVEnPERF") && await has("Cosa de la Yei") && await has("Cosa de ambos"), "one firmware leaves out the other's, not what concerns both");
    t(!(await p.textContent("#alerts")).includes("2.8") && !(await p.textContent("#all")).includes("2.8") && (await fwb("LIVEnPERF").textContent()) === "LIVEnPERF1", "a notice left out shows as a number on its button"); t(await p.evaluate(() => document.documentElement.scrollWidth <= innerWidth), "the three buttons fit in 320 px");
    await p.reload(); await on("Yei"); t(true, "the choice is remembered"); if (shots) { await p.setViewportSize({ width: 390, height: 844 }); await p.screenshot({ path: shots + "/fw.png" }); await d.reload(); await d.locator("#fw").getByText("Yei").click(); await d.screenshot({ path: shots + "/fwdesk.png" }); }
    await fwb("LIVEnPERF").click(); await on("LIVEnPERF"); t(await has("Cosa de LIVEnPERF") && !await has("Cosa de la Yei") && +(await fwb("Yei").locator("b").textContent()) >= 3, "decisions left out are counted too");
    await p.click("#new"); t(await p.inputValue("[name=product]") === "LIVEnPERF", "a new one takes the firmware on view"); await p.selectOption("[name=product]", "Yei Edition"); await p.fill("[name=body]", "Nueva de la Yei"); await p.click("#send"); await p.waitForSelector("#dlg", { state: "hidden" }); await on("Yei"); t(await has("Nueva de la Yei"), "and what was just written is always on view");
    for (let n = 0; n < 6; n++) await call("obs_add", { k: K.ja, cid: crypto.randomUUID(), d: { product: "Yei Edition", body: "Otra " + n } }); await psql("update obs.items set product = 'Yei Edition' where author = (select id from obs.people where name = 'Ana')");
    const f2 = await page(phone, K.ja); await f2.locator('#fw [aria-pressed=true]:has-text("Yei")').waitFor(); t(!(await f2.textContent("#list")).includes("Cosa de LIVEnPERF"), "who writes only about one starts there"); await call("obs_edit", { k: K.cl, id: L, rev: 1, d: { answer: "Visto" } });
    t(!errs.length, "no script errors " + errs.join("; ")); console.log("bitacora: " + n + " tests OK");
  } catch (e) { console.error(e); process.exitCode = 1; }
  finally { if (br) await br.close(); srv.close(); srv.closeAllConnections(); su(`${PG}/pg_ctl -D ${D}/d stop -m fast`); }
})();
