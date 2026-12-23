// QA (no product code): FM6 algorithms, the editor (fm6.js table, gr-e-fm6.js graphOf/layout) against the unit (fm6_core.c FM6_ALG,
// lnp_pages.c lnp_alg_draw ported): carriers, edges, feedback, rows, columns, left-right order. Env ED_JS (docs/editor/js), FW_SRC (firmware/src).
import fs from "fs";
const src = fs.readFileSync((process.env.ED_JS || "/home/user/pub20/docs/editor/js") + "/gr-e-fm6.js", "utf8");
const fw = fs.readFileSync((process.env.FW_SRC || "/home/user/rel20/firmware/src") + "/fm6_core.c", "utf8");
// firmware table
const tbl = fw.match(/FM6_ALG\[32\]\[6\] = \{[^;]*\};/s)[0];
const FWALG = [...tbl.matchAll(/\{(0x[0-9a-f]{2}(?:, 0x[0-9a-f]{2}){5})\}/g)].map((m) => m[1].split(", ").map(Number));
// editor table (fm6.js)
const f6 = fs.readFileSync((process.env.ED_JS || "/home/user/pub20/docs/editor/js") + "/fm6.js", "utf8");
const et = f6.slice(f6.indexOf("const ALG = [["), f6.indexOf("]];", f6.indexOf("const ALG = [[")) + 2);
const EDALG = eval(et.replace("const ALG = ", "(") + ")");
console.log("tables: fw", FWALG.length, "ed", EDALG.length, "equal", JSON.stringify(FWALG) === JSON.stringify(EDALG));
// editor graphOf + layout, verbatim
const g0 = src.indexOf("function graphOf"), g1 = src.indexOf("// ---- the patch through");
const edFns = new Function("ALG", src.slice(g0, g1) + "; return { graphOf, layout };")(EDALG);
// firmware layout, ported line by line from lnp_alg_draw
function fwLayout(a) {
  const al = FWALG[a & 31], tg = [0,0,0,0,0,0], bus = [0,0,0], dep = [], par = [], cx = [], ord = [], st = [];
  let nd = 0, nl = 0;
  for (let k = 0; k < 6; k++) { const f = al[k], ib = (f >> 4) & 3, ob = f & 3; tg[k] = 0;
    if (ib) for (let j = 0; j < k; j++) if ((bus[ib] >> j) & 1) tg[j] |= 1 << k;
    if (ob) bus[ob] = ((f & 4) ? bus[ob] : 0) | 1 << k; }
  for (let k = 6; k-- > 0;) { dep[k] = 0; par[k] = 0xFF; for (let j = 5; j > k; j--) if ((tg[k] >> j) & 1) { if (par[k] === 0xFF) par[k] = j; if (dep[j] + 1 > dep[k]) dep[k] = dep[j] + 1; } nd = Math.max(nd, dep[k]); }
  for (let k = 0; k < 6; k++) if (par[k] === 0xFF) st.push(k);
  while (st.length) { const k = st.pop(); ord.push(k); for (let j = 0; j < 6; j++) if (par[j] === k) st.push(j); }
  for (const k of ord) { cx[k] = 0xFF; if (!par.some((p) => p === k)) cx[k] = nl++ * 2; }
  for (let i = ord.length; i-- > 0;) { const k = ord[i]; const ch = [0,1,2,3,4,5].filter((j) => par[j] === k).map((j) => cx[j]); if (ch.length) cx[k] = Math.floor((Math.min(...ch) + Math.max(...ch)) / 2); }
  const fbk = [0,1,2,3,4,5].find((k) => al[k] & 0x40);
  // to operator numbers: op = 6 - k
  const out = { car: [], mods: {}, row: {}, x: {}, fb: fbk === undefined ? null : 6 - fbk, cols: nl };
  for (let k = 0; k < 6; k++) { const op = 6 - k; if (!dep[k]) out.car.push(op); out.row[op] = dep[k]; out.x[op] = cx[k] / 2; }
  for (let k = 0; k < 6; k++) for (let j = 0; j < 6; j++) if ((tg[k] >> j) & 1) (out.mods[6 - j] ??= []).push(6 - k);
  return out;
}
const norm = (o) => Object.fromEntries(Object.entries(o).filter(([, v]) => v.length).map(([k, v]) => [k, [...v].sort()]));
const rank = (x) => { const ops = [1,2,3,4,5,6]; return ops.map((o) => ops.filter((p) => x[p] < x[o]).length); };
let bad = 0;
for (let a = 0; a < 32; a++) {
  const gr = edFns.graphOf(a), L = edFns.layout(gr), F = fwLayout(a), d = [];
  const ecar = [...gr.car].sort().join(), fcar = [...F.car].sort().join();
  if (ecar !== fcar) d.push(`carriers ed ${ecar} fw ${fcar}`);
  if (JSON.stringify(norm(gr.mods)) !== JSON.stringify(norm(F.mods))) d.push(`edges ed ${JSON.stringify(norm(gr.mods))} fw ${JSON.stringify(norm(F.mods))}`);
  if (gr.fb !== F.fb) d.push(`feedback ed ${gr.fb} fw ${F.fb}`);
  const erow = [1,2,3,4,5,6].map((o) => L.pos[o].y).join(), frow = [1,2,3,4,5,6].map((o) => F.row[o]).join();
  if (erow !== frow) d.push(`rows(op1..6) ed ${erow} fw ${frow}`);
  const ex = [1,2,3,4,5,6].map((o) => L.pos[o].x), fx = [1,2,3,4,5,6].map((o) => F.x[o]);
  if (rank(Object.fromEntries(ex.map((v, i) => [i + 1, v]))).join() !== rank(Object.fromEntries(fx.map((v, i) => [i + 1, v]))).join()) d.push(`left-right order ed x=${ex.join("/")} fw x=${fx.join("/")}`);
  if (L.cols !== F.cols) d.push(`columns ed ${L.cols} fw ${F.cols}`);
  if (d.length) { bad++; console.log(`ALG ${a + 1}: ` + d.join(" ; ")); }
}
console.log(`${32 - bad}/32 algorithms drawn alike, ${bad} differ`);
