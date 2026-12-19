// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// Package 5 DISCOVER: which page of the manual's "Every screen" annex (help.json, built from Marketing's manual by
// tools/help-build.mjs) the unit is on. By the screen's title when the firmware says it (STATE sub 3 SCREEN), else
// by what STATE always gives: STAGE / SHOW and the level (0..5): then the group of that level.
export const norm = (s) => String(s || "").toUpperCase().replace(/\s*\(GLO \d+\/\d+\)/, "").replace(/\s+/g, " ").trim();

// en: the English entries (titles and groups are matched there; the same number is the entry in any language)
// (2.0) names STATE sub 3 gives that the 2.0 manual calls otherwise (firmware 2.0 lnp_sv_screen kept 1.x's): -> the annex's
// A unit's screen name that the annex lacks -> the annex's names for that screen, tried in order (the first one the annex
// has). 2.0 drum pages; 2.0 / 2.1 / 2.2+ list names, both ways, so any 2.x unit finds any 2.x annex.
const ALIAS = { "DRUMS GRID": ["GRID"], "DRUMS KIT": ["KIT"], "DRUMS SOUND": ["DRUM"], "STAGE LAYER": ["STAGE"], "PART DRUMS": ["DRUMS"],
  // 2.0 -> 2.2+ (2.1)
  "SETLIST": ["BANK ORDER", "BANK LIST"], "SHOW SETLIST": ["SHOW BANK ORDER", "SHOW BANK LIST"], "SONGS": ["BANKS"], "SONG": ["BANK"],
  "SOUNDS": ["BANK PRESETS", "PLACES"], "BROWSE": ["ALL PRESETS", "PRESETS"], "PUT ON": ["PUT IN BANK"],
  // 2.1 -> 2.0 / 2.2+
  "PRESETS": ["BROWSE", "ALL PRESETS"], "BANKS": ["SONGS"], "BANK LIST": ["SETLIST", "BANK ORDER"],
  "SHOW BANK LIST": ["SHOW SETLIST", "SHOW BANK ORDER"], "PLACES": ["SOUNDS", "BANK PRESETS"], "BANK": ["SONG"],
  // 2.2+ -> 2.0 / 2.1
  "BANK ORDER": ["SETLIST", "BANK LIST"], "SHOW BANK ORDER": ["SHOW SETLIST", "SHOW BANK LIST"], "BANK PRESETS": ["SOUNDS", "PLACES"],
  "ALL PRESETS": ["BROWSE", "PRESETS"], "PUT IN BANK": ["PUT ON"] };
export function locate(en, { screen, stage, show, level }) {
  if (!en || !en.length) return null;
  if (screen) {
    const n0 = norm(screen), own = en.some((x) => norm(x.title) === n0 || norm(x.title).startsWith(n0 + " (")),
      a = own ? null : (ALIAS[n0] || []).find((c) => en.some((x) => norm(x.title) === c)), t = a || n0, e = en.find((x) => norm(x.title) === t) || en.find((x) => norm(x.title).startsWith(t + " ("));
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
