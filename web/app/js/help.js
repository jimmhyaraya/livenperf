// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// Package 5 DISCOVER: which page of the manual's "Every screen" annex (help.json, built from Marketing's manual by
// tools/help-build.mjs) the unit is on. By the screen's title when the firmware says it (STATE sub 3 SCREEN), else
// by what STATE always gives: STAGE / SHOW and the level (0..5): then the group of that level.
export const norm = (s) => String(s || "").toUpperCase().replace(/\s*\(GLO \d+\/\d+\)/, "").replace(/\s+/g, " ").trim();

// en: the English entries (titles and groups are matched there; the same number is the entry in any language)
// (2.0) names STATE sub 3 gives that the 2.0 manual calls otherwise (firmware 2.0 lnp_sv_screen kept 1.x's): -> the annex's
const ALIAS = { "DRUMS GRID": "GRID", "DRUMS KIT": "KIT", "DRUMS SOUND": "DRUM", "STAGE LAYER": "STAGE",
  // (2.1, spec-nav-2.1) a 2.1 unit's names while the help still has the 2.0 annex: used only when the annex has no screen
  // of the unit's name
  "PRESETS": "BROWSE", "BANKS": "SONGS", "BANK LIST": "SETLIST", "SHOW BANK LIST": "SHOW SETLIST", "PLACES": "SOUNDS", "BANK": "SONG",
  "PART DRUMS": "DRUMS" };   // (2.1-dev a886ffd says PART DRUMS on the bank's DRUMS page: asked of Core)
export function locate(en, { screen, stage, show, level }) {
  if (!en || !en.length) return null;
  if (screen) {
    const n0 = norm(screen), a = ALIAS[n0], t = a && !en.some((x) => norm(x.title) === n0 || norm(x.title).startsWith(n0 + " (")) && en.some((x) => norm(x.title) === a) ? a : n0, e = en.find((x) => norm(x.title) === t) || en.find((x) => norm(x.title).startsWith(t + " ("));
    if (e) return { n: e.n, exact: true };
  }
  if (stage) return { n: (en.find((x) => x.title === (show ? "SHOW STAGE" : "STAGE")) || en[0]).n, exact: !screen };
  if (level >= 1 && level <= 5) {
    const g = en.find((x) => new RegExp("^Level " + level + "\\b").test(x.grp));
    if (g) return { group: g.grp, ns: en.filter((x) => x.grp === g.grp).map((x) => x.n), exact: false };
  }
  return null;
}
export const byN = (list, n) => (list || []).find((x) => x.n === n) || null;
