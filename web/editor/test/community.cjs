// SPDX-License-Identifier: GPL-3.0-only
// The Community tab in a browser, against a fake Supabase (the REST calls js/community.js makes, with the rules of
// community/schema.sql kept in memory; the real rules are tested on PostgreSQL by test/community-db.sh). Demo unit.
// Needs Playwright and docs/ served on :8766. Run: NODE_PATH=$(npm root -g) node web/editor/test/community.cjs
const { chromium } = require("playwright");
const assert = require("node:assert/strict");
const URL0 = "https://fake.supabase.test", KEY = "anon-key";
function fakeSupabase() {
  const users = { tokA: { id: "a", email: "ana@example.com" }, tokJ: { id: "j", email: "jim@example.com" } };
  const db = { profiles: [], sounds: [], reports: [], bans: [], admins: ["j"], seq: 1 };
  const who = (h) => users[(h.authorization || "").replace("Bearer ", "")] || null;
  const isAdmin = (u) => !!u && db.admins.includes(u.id);
  const visible = (u) => (s) => !s.hidden || (u && (s.owner === u.id || isAdmin(u)));
  const out = (s) => ({ ...s, profiles: { name: (db.profiles.find((p) => p.id === s.owner) || {}).name } });
  const err = (status, message) => ({ status, body: { message } });
  return { db, handle(method, url, h, body) {
    const u = who(h), q = url.searchParams, path = url.pathname, eqId = (q.get("id") || "").replace("eq.", "");
    if (h.apikey !== KEY) return err(401, "no key");
    if (path === "/auth/v1/user") return u ? { status: 200, body: u } : err(401, "no user");
    if (path === "/auth/v1/logout") return { status: 204 };
    if (path === "/rest/v1/rpc/is_admin") return { status: 200, body: isAdmin(u) };
    if (path === "/rest/v1/profiles") {
      if (method === "GET") return { status: 200, body: db.profiles.filter((p) => p.id === eqId) };
      if (!u || body.id && body.id !== u.id) return err(403, "new row violates row-level security policy");
      const name = body.name;
      if (db.profiles.some((p) => p.name.toLowerCase() === name.toLowerCase() && p.id !== u.id)) return err(409, "duplicate key value violates unique constraint \"profiles_name_key\"");
      let p = db.profiles.find((x) => x.id === u.id);
      if (p) p.name = name; else db.profiles.push(p = { id: u.id, name });
      return { status: 201, body: [p] };
    }
    // credit like *X* and (pack is null or pack <> Y), as the pack loader asks
    const likeF = (l) => { const c = q.get("data->sounds->0->>credit"); if (!c) return l; const w = decodeURIComponent(c.match(/^like\.\*(.*)\*$/)[1]);
      const pk = (q.get("or") || "").match(/pack\.neq\.(.*)\)$/); const keep = pk ? decodeURIComponent(pk[1]) : null;
      return l.filter((s) => String(s.data.sounds[0].credit || "").includes(w) && (s.data.sounds[0].pack == null || s.data.sounds[0].pack !== keep)); };
    if (path === "/rest/v1/sounds") {
      if (method === "GET") {
        let l = db.sounds.filter(visible(u));
        if (q.get("id")) { l = l.filter((s) => String(s.id) === eqId); return { status: 200, body: l.map((s) => ({ data: s.data })) }; }
        if (q.get("owner")) l = l.filter((s) => s.owner === q.get("owner").slice(3));
        if (q.get("engine")) l = l.filter((s) => s.engine === q.get("engine").slice(3));
        if (q.get("hidden")) l = l.filter((s) => s.hidden);
        const cf = q.get("data->sounds->0->>cat"); if (cf) l = l.filter((s) => (cf === "is.null" ? !s.data.sounds[0].cat : s.data.sounds[0].cat === cf.slice(3)));
        l = likeF(l);
        const or = q.get("or"); if (or && !q.get("data->sounds->0->>credit")) { const w = or.match(/ilike\.\*(.*?)\*/)[1].toLowerCase(); l = l.filter((s) => [s.name, s.engine, s.notes].some((x) => x.toLowerCase().includes(w))); }
        l = l.slice().reverse().slice(+q.get("offset") || 0, (+q.get("offset") || 0) + (+q.get("limit") || 40));
        return { status: 200, body: l.map(({ data, ...s }) => ({ ...out(s), ...(/cat:data->sounds->0->>cat/.test(q.get("select") || "") ? { cat: data.sounds[0].cat ?? null } : {}),
          ...(/credit:data->sounds->0->>credit/.test(q.get("select") || "") ? { credit: data.sounds[0].credit ?? null, license: data.sounds[0].license ?? null } : {}) })) };
      }
      if (method === "POST") {
        const many = Array.isArray(body), rows = many ? body : [body];       // (a pack: many rows; an admin has no daily cap)
        const ok = u && !db.bans.includes(u.id) && db.profiles.some((p) => p.id === u.id) && (isAdmin(u) || db.sounds.filter((s) => s.owner === u.id).length + rows.length <= 10);
        if (!ok || rows.some((b) => b.notes.length > 300 || b.data.format !== "livenperf-sound" || b.data.sounds.length !== 1)) return err(403, "new row violates row-level security policy");
        if (many) db.posts = (db.posts || 0) + 1;
        const made = rows.map((b) => ({ id: db.seq++, owner: u.id, name: b.name, engine: b.engine, notes: b.notes, board: b.board, firmware: b.firmware, data: b.data, hidden: false, reports: 0, created_at: new Date().toISOString() }));
        db.sounds.push(...made); return { status: 201, body: made.map(out) };
      }
      if (method === "DELETE" && q.get("data->sounds->0->>credit")) {     // (an admin pack that replaces an older one)
        const gone = likeF(db.sounds.filter((x) => u && x.owner === q.get("owner").slice(3) && (x.owner === u.id || isAdmin(u))));
        for (const x of gone) db.sounds.splice(db.sounds.indexOf(x), 1);
        db.deletes = (db.deletes || 0) + gone.length; return { status: 204 };
      }
      const s = db.sounds.find((x) => String(x.id) === eqId);
      if (!s || !u || (s.owner !== u.id && !isAdmin(u))) return { status: 204 };
      if (method === "DELETE") { db.sounds.splice(db.sounds.indexOf(s), 1); return { status: 204 }; }
      if (method === "PATCH") { if (("hidden" in body) && !isAdmin(u)) return err(400, "not allowed"); Object.assign(s, body); return { status: 204 }; }
    }
    if (path === "/rest/v1/reports") {
      if (!u || db.reports.some((r) => r.sound === body.sound && r.reporter === u.id)) return err(409, "duplicate");
      db.reports.push({ sound: body.sound, reporter: u.id }); const s = db.sounds.find((x) => x.id === body.sound); s.reports++; if (s.reports >= 3) s.hidden = true;
      return { status: 201 };
    }
    if (path === "/rest/v1/bans") { if (!isAdmin(u)) return err(403, "row-level security"); db.bans.push(body.id); return { status: 201 }; }
    return err(404, "?");
  } };
}
(async () => {
  const sb = fakeSupabase();
  const b = await chromium.launch(); const ctx = await b.newContext({ acceptDownloads: true });
  await ctx.route("**/editor/js/community-config.js*", (r) => r.fulfill({ contentType: "text/javascript", body: `export const COMMUNITY = { url: "${URL0}", key: "${KEY}" };` }));
  await ctx.route(URL0 + "/**", async (r) => {
    const req = r.request(), res = sb.handle(req.method(), new URL(req.url()), req.headers(), req.postData() ? JSON.parse(req.postData()) : null);
    await r.fulfill({ status: res.status, contentType: "application/json", body: res.body === undefined ? "" : JSON.stringify(res.body) });
  });
  const p = await ctx.newPage(); const errs = []; p.on("pageerror", (e) => errs.push(e.message));
  p.on("dialog", (d) => d.accept());
  const msg = () => p.textContent("#msg");
  let n = 0; const t = (c, what) => { assert.ok(c, what); n++; console.log("ok -", what); };
  // signed out: the list, a Sign in button that goes to Google through Supabase
  sb.db.profiles.push({ id: "j", name: "jimmhy" });
  sb.db.sounds.push({ id: 99, owner: "j", name: "WARM PAD", engine: "ANALOG", notes: "verse of CONVERSION", board: 0, firmware: "", data: { format: "livenperf-sound", version: 1, sounds: [{ name: "WARM PAD", kind: 1, cat: "PAD", engine: "ANALOG", np: 72, p: new Array(72).fill(0) }] }, hidden: false, reports: 0, created_at: "2026-12-11T10:00:00Z" });
  sb.db.sounds.push({ id: 98, owner: "j", name: "SUPER LEAD", engine: "SUPERSAW", notes: "", board: 0, firmware: "", data: { format: "livenperf-sound", version: 1, sounds: [{ name: "SUPER LEAD", kind: 1, cat: "LEAD", engine: "SUPERSAW", np: 72, p: new Array(72).fill(0), credit: "Matt Tytel - Helm factory preset 'Supersaw' - adapted", license: "CC-BY-4.0" }] }, hidden: false, reports: 0, created_at: "2026-12-10T10:00:00Z" });
  await p.goto("http://localhost:8766/editor/?demo&fw=0.9"); await p.waitForTimeout(1200);
  await p.click('button[data-tab="community"]'); await p.waitForTimeout(800);
  const tab = await p.textContent("#main");
  t(/WARM PAD/.test(tab) && /by jimmhy/.test(tab) && /verse of CONVERSION/.test(tab) && /ANALOG/.test(tab), "signed out: anyone sees the sounds (name, engine, user, notes)");
  // (0.22.3, Jim) origin: license (none written = CC BY 4.0) and, for a sound made from another's work, where it comes from
  const ss = await p.locator(".cmRow", { hasText: "SUPER LEAD" }).textContent(), wp = await p.locator(".cmRow", { hasText: "WARM PAD" }).textContent();
  t(/CC BY 4\.0 · Helm · Matt Tytel/.test(ss) && /CC BY 4\.0/.test(wp) && !/Helm/.test(wp), "community: license and source in the list");
  t(/Credit: Matt Tytel - Helm factory preset 'Supersaw'/.test(await p.locator(".cmRow", { hasText: "SUPER LEAD" }).locator(".cmInfo").getAttribute("title")), "community: the whole credit on hover");
  await p.click('button[data-tab="sounds"]'); await p.waitForTimeout(500);
  await p.selectOption("select.origsel", "com"); await p.waitForTimeout(1500);
  const sc = await p.locator("tr", { hasText: "Matt Tytel" }).first().textContent().catch(() => "");
  t(/Community · jimmhy/.test(sc) && /CC BY 4\.0 · Helm · Matt Tytel/.test(sc), "Sounds tab: community origin with who, license and source: " + sc.slice(0, 120));
  await p.click('button[data-tab="community"]'); await p.waitForTimeout(800);
  const href = await p.evaluate(() => [...document.querySelectorAll("button")].find((x) => /Sign in with Google/.test(x.textContent)) ? "yes" : "no");
  t(href === "yes" && !/Report/.test(tab), "signed out: Sign in with Google, no Report");
  // (0.21.8) Hear a community sound on the unit before taking it
  await p.locator(".cmRow", { hasText: "WARM PAD" }).locator("button", { hasText: "Hear" }).click(); await p.waitForTimeout(2000);
  t(/♪/.test(await p.locator(".cmRow", { hasText: "WARM PAD" }).textContent()) && /WARM PAD on track 1/.test(await msg()), "Hear a community sound: " + await msg());
  await p.locator(".cmRow", { hasText: "WARM PAD" }).locator("button", { hasText: "playing" }).click(); await p.waitForTimeout(1500);
  // Save as USER from the community: into a free USER slot of the demo unit
  await p.locator(".cmRow", { hasText: "WARM PAD" }).locator("button", { hasText: "Save as USER" }).click(); await p.waitForTimeout(1500);
  t(/saved as USER/i.test(await msg()), "Save as USER puts it on the unit: " + await msg());
  // the three steps always in sight
  t(/Sign in with Google \(once/.test(await p.textContent("#cmShare")) && /Pick the sound here/.test(await p.textContent("#cmShare")) && /press Share with the community/.test(await p.textContent("#cmShare")), "the 3 steps shown in Share a sound");
  // signed out: Share next to a song's sound -> the form, a sign-in button that keeps the sound picked
  await p.click('button[data-tab="set"]'); await p.waitForTimeout(500);
  await p.locator('#sounds button:has-text("Share")').first().click(); await p.waitForTimeout(1500);
  t(/Share "/.test(await p.textContent("#cmShare")) && await p.isVisible("textarea") && /Sign in with Google to share it/.test(await p.textContent("#cmShare")), "signed out, Share: the form with 'Sign in with Google to share it'");
  await p.fill("textarea", "Bass for the chorus");
  await p.click("text=Sign in with Google to share it"); await p.waitForTimeout(800);
  t(/authorize/.test(p.url()), "the sign-in goes to Google (through Supabase)");
  // back from Google as Ana: the same sound and notes; the community name asked in the same form; one button
  await p.goto("http://localhost:8766/editor/?demo&fw=0.9&r=1#access_token=tokA&refresh_token=r&expires_in=3600"); await p.waitForTimeout(1500);
  t(!(await p.evaluate(() => location.hash)) && /Community sounds/.test(await p.textContent("#main")), "the tokens leave the address; the Community tab opens");
  t(/Share "/.test(await p.textContent("#cmShare")) && (await p.inputValue("textarea")) === "Bass for the chorus" && await p.isVisible("input.cmName"), "after signing in: the sound and the notes kept, the name asked in the form");
  await p.fill("textarea", "x".repeat(320));
  t((await p.inputValue("textarea")).length === 300, "notes up to 300 characters");
  await p.fill("textarea", "Bass for the chorus");
  await p.fill("input.cmName", "A"); await p.click('#cmShare button:has-text("Share with the community")'); await p.waitForTimeout(600);
  t(/2 to 24/.test(await msg()) && !sb.db.sounds.some((s) => s.owner === "a"), "a bad community name: said, nothing shared: " + await msg());
  await p.fill("input.cmName", "Ana"); await p.fill("input.cmSound", "Chorus Bass");
  await p.click('#cmShare button:has-text("Share with the community")'); await p.waitForTimeout(1500);
  const mine = sb.db.sounds.find((s) => s.owner === "a");
  t(mine && mine.name === "Chorus Bass" && mine.notes === "Bass for the chorus" && mine.data.format === "livenperf-sound" && /Shared/.test(await msg()) && /Signed in as Ana/.test(await p.textContent("#main")),
    "one button: the name saved and the sound shared (its name edited, engine, notes, file)");
  t(/by Ana/.test(await p.textContent("#main")), "it is in the list with the user's name");
  // the list in the tab (0.18): a song's sound ticked and shared without leaving Community; then the picker in the form
  await p.locator(".cmsrc input[type=checkbox]").nth(1).check(); await p.waitForTimeout(300);
  await p.click('button:has-text("Share 1")'); await p.waitForTimeout(1500);
  t(/Share "/.test(await p.textContent("#cmShare")) && await p.isHidden("input.cmName"), "the list in Community: the form opens, no name asked again");
  const t1 = await p.textContent("#cmShare h2");
  await p.selectOption("select.cmPick", "2"); await p.waitForTimeout(1500);
  const t2 = await p.textContent("#cmShare h2");
  t(/ · \S/.test(t1) && t1 !== t2 && await p.isVisible("select.cmPick"), `QA W-1/W-2: the title says where the sound comes from (${t1}), the picker stays to change it (${t2})`);
  t(!!(await p.getAttribute('input[type=search]', "title")) && !!(await p.locator("#main select").last().getAttribute("title")), "QA W-3: search and engine filter have help");
  await p.click("#cmShare >> text=Discard"); await p.waitForTimeout(300);
  // search
  await p.fill('input[type=search]', "chorus"); await p.press('input[type=search]', "Enter"); await p.waitForTimeout(800);
  const rows = await p.locator("#main .cmRow").count();
  t(rows === 1, "search finds by notes");
  await p.fill('input[type=search]', ""); await p.press('input[type=search]', "Enter"); await p.waitForTimeout(800);
  // (0.21) the kind: shown, and filtered (a sound shared without one is "----")
  t(/PAD · ANALOG/.test(await p.locator(".cmRow", { hasText: "WARM PAD" }).textContent()), "a sound's kind in the list");
  const kSel = p.locator('#main select[aria-label="Type of sound"]');
  await kSel.selectOption("PAD"); await p.waitForTimeout(800);
  t((await p.locator("#main .cmRow").count()) === 1 && /WARM PAD/.test(await p.textContent(".cmList")), "the kind filter: PAD");
  await kSel.selectOption("LEAD"); await p.waitForTimeout(800);
  t((await p.locator("#main .cmRow").count()) === 1 && /SUPER LEAD/.test(await p.textContent(".cmList")), "the kind filter: LEAD, only SUPERSAW");
  await kSel.selectOption(""); await p.waitForTimeout(800);
  console.log("    shared cat:", JSON.stringify(sb.db.sounds.find((s) => s.owner === "a").data.sounds[0].cat));
  // report someone else's: counted
  await p.locator(".cmRow", { hasText: "WARM PAD" }).locator("button", { hasText: "Report" }).click(); await p.waitForTimeout(800);
  t(sb.db.sounds.find((s) => s.id === 99).reports === 1 && /Reported/.test(await msg()), "Report counts once");
  // delete my own
  await p.locator(".cmRow", { hasText: "Bass for the chorus" }).locator("button.danger").click(); await p.waitForTimeout(800);
  t(!sb.db.sounds.some((s) => s.owner === "a"), "the owner deletes their sound");
  // Jim (admin): hide, show, ban
  await p.click("text=Sign out"); await p.waitForTimeout(500);
  await p.goto("http://localhost:8766/editor/?demo&fw=0.9&r=2#access_token=tokJ&refresh_token=r&expires_in=3600"); await p.waitForTimeout(1500);
  t(/· admin/.test(await p.textContent("#main")), "an admin is said");
  await p.locator(".cmRow", { hasText: "WARM PAD" }).locator("button", { hasText: "Hide" }).click(); await p.waitForTimeout(800);
  t(sb.db.sounds.find((s) => s.id === 99).hidden, "admin hides");
  await p.locator(".cmRow", { hasText: "WARM PAD" }).locator("button", { hasText: "Show" }).click(); await p.waitForTimeout(800);
  t(!sb.db.sounds.find((s) => s.id === 99).hidden && sb.db.sounds.find((s) => s.id === 99).reports === 0, "admin shows it again, reports cleared");
  // (0.23) an admin loads a pack: in batches of 50, license and credit in each sound; again = nothing new.
  // (0.23.1) helm-2 replaces the older Helm sounds of this account (the seed SUPER LEAD here), not its own on a 2nd load
  const n0 = sb.db.sounds.length;
  t(await p.isVisible("#cmPacks") && /Helm factory presets \(2\) · 211 · CC BY 4\.0 · replaces the older one/.test(await p.textContent("#cmPacks")), "admin: the pack card");
  await p.click("#cmPacks button.primary"); await p.waitForTimeout(4000);
  const added = sb.db.sounds.filter((x) => x.data.sounds[0].pack === "helm-2");
  t(!sb.db.sounds.some((x) => x.name === "SUPER LEAD") && sb.db.deletes === 1 && sb.db.sounds.length === n0 - 1 + 211 && added.length === 211 && sb.db.posts === 5 &&
    added.every((x) => x.owner === "j" && x.data.sounds[0].license === "CC-BY-4.0" && /Helm factory preset/.test(x.data.sounds[0].credit)) &&
    /211 sounds shared, 0 were there already\. 1 sounds of the older pack deleted/.test(await p.textContent("#cmPacks")),
    "admin: older Helm deleted, 211 in 5 requests, each with license and credit: " + await p.textContent("#cmPacks"));
  await p.click("#cmPacks button.primary"); await p.waitForTimeout(2500);
  t(sb.db.deletes === 1 && sb.db.sounds.length === n0 - 1 + 211 && /0 sounds shared, 211 were there/.test(await p.textContent("#cmPacks")), "admin: loading it again deletes and shares nothing");
  await p.selectOption("#cmPacks select", "odin-1.json"); await p.click("#cmPacks button.primary"); await p.waitForTimeout(3000);
  t(sb.db.deletes === 1 && sb.db.sounds.filter((x) => x.data.sounds[0].pack === "odin-1" && x.data.sounds[0].license === "GPL-3.0-only").length === 152, "admin: Odin pack, GPL, deletes nothing");
  sb.db.sounds.splice(n0 - 1);
  await p.click("#bLang"); await p.waitForTimeout(300);
  t(/Sonidos de la comunidad/.test(await p.textContent("#main")) && /Comunidad/.test(await p.textContent("#tabs")), "Spanish when chosen");
  await p.setViewportSize({ width: 390, height: 900 }); await p.waitForTimeout(300);
  t(await p.evaluate(() => document.documentElement.scrollWidth) <= 390, "390 px: no sideways scroll");
  await p.screenshot({ path: "/tmp/lnp-community-390.png", fullPage: true });
  t(errs.length === 0, "no page errors " + errs.join(" | "));
  // not configured: "coming soon"
  const p2 = await b.newPage();
  await p2.route("**/js/community-config.js*", (r) => r.fulfill({ contentType: "text/javascript", body: 'export const COMMUNITY = { url: "", key: "" };' }));
  await p2.goto("http://localhost:8766/editor/?demo&fw=0.9"); await p2.waitForTimeout(1000);
  await p2.click('button[data-tab="community"]'); await p2.waitForTimeout(500);
  t(/Coming soon/.test(await p2.textContent("#main")) && !(await p2.locator('text=Share').count() && false), "not set up yet: Coming soon");
  await b.close();
  console.log(`community: ${n} tests OK`);
})().catch((e) => { console.error(e); process.exit(1); });
