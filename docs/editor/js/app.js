// SPDX-License-Identifier: GPL-3.0-only
// LIVEnPERF editor: the page. One working copy (js/store.js), drawn again after each structural change.
import { STR } from "./i18n.js?v=447d31f9";
import { Store } from "./store.js?v=447d31f9";
import { patDur, patSteps, songToNp, P_AT, AT_DEST, atPack, atUnpack, PBANK, PBANK_L, decodePats as decodePats0, putPat as putPat0, patNext as patNext0, setPatNext as setPatNext0 } from "./format.js?v=447d31f9";
const songFw = (m) => (songLayOf(m).v >= 5 ? "2.0" : "1.4.1");
import { decodeBank, songLayOf, LNP, NOTE, SCALE, SIG, AMODE, SDIV, SCOL, SCOLN, DRUM_LANE, PED_ACTION, QUANT, defaultScene, emptySong, cleanName } from "./format.js?v=447d31f9";
import { FAD_DEST, FAD_GLOBAL, FAD_SOUND, FAD_CC, fadFactory } from "./format.js?v=447d31f9";
import { encode5, decodeSong, songUnpack, songUnpack4, song5to4, emptyPlace, defaultDrums, SONG_LAY } from "./format.js?v=447d31f9";   // (2.0: the v5 song)
import { hasWebMidi, openUsb, openEmu, openDemo } from "./transport.js?v=447d31f9";
import * as PT from "./transport.js?v=447d31f9";
import { playPanel } from "./play.js?v=447d31f9";
import { J106_LAW } from "./gr-j106.js?v=447d31f9";
let GR = null;                                          // (2.0) graphs.js, loaded (import()) when a sound is opened for editing
import * as PG from "./patgrid.js?v=447d31f9";
import * as BK from "./backup.js?v=447d31f9";
import { KITS, kitSlots, kitLabel, isUserKit, kitList, kitNm, GM_AS } from "./kits.js?v=447d31f9";
import { USER_KINDS, setUnitFw } from "./soundfile.js?v=447d31f9";
import { UP, soundFile, readSoundFile, soundLinks, linkNeeds, attachable, slotOf, b64, unb64, relink, userLayout, czRef, czPlace, czRecords, putCzRecords, CZT, decodeUsers, decodeUpBank3, encodeUserBank, withoutNewer, newerLost, uLabel, mapByCount, upName, fit26, engineLabel, engineIndex, engineChoices, UP3, RETIRED, userNow, usersGone, NEAR_CHIP, NEAR_OPS4, NEAR_WAVE, is26u, is27u, hasOwn, cutP, recsFor, engineAt, oldName, ALIAS, presetChoices, OWN } from "./soundfile.js?v=447d31f9";
import { unitText as pageText, descNow, FOLLOW } from "./unitsay.js?v=447d31f9";
import { bkList, bkRead, bkWrite, smpWrite, req, parse, CMD, SMP as SMP_P, crc32, DeviceError } from "./proto.js?v=447d31f9";
import * as EX from "./examples.js?v=447d31f9";
import { SMP, decodeAudio, slotImage, slotInfo, slotSeconds, slotLen, rootFromName } from "./samples.js?v=447d31f9";
import { FM6 } from "./fm6.js?v=447d31f9";
import * as JP from "./jpro27.js?v=447d31f9";
import { conv27, placeVoices, sameVoice, farName } from "./conv27.js?v=447d31f9";
import { parseJuno, junoParams, junoLabel } from "./juno.js?v=447d31f9";
const SMP_SLOTS = SMP_P.SLOTS;
const P_FTYPE = 58;                 // (ANALOG's filter TYPE)
const P_TRANS = 28;                 // (the sound's TRANS, semitones; core.h P_TRANS)
import { SoundEditor, groupsFor, parseDump } from "./sound.js?v=447d31f9";
import * as VZ from "./viz.js?v=447d31f9";
import { libWrap } from "./libpanel.js?v=447d31f9";
import { fullLabel, tabLabel, KCOL } from "./labels.js?v=447d31f9";
import { sayer, panelName, unitText } from "./say27.js?v=447d31f9";
import { KINDS, PRESET_KIND, kindOfPreset } from "./kinds.js?v=447d31f9";
import { Community, NOTES_MAX } from "./community.js?v=447d31f9";
import { COMMUNITY } from "./community-config.js?v=447d31f9";
import * as GL from "./glo.js?v=447d31f9";
import { helpIcon, helpClose } from "./help.js?v=447d31f9";
import { DEV_STR } from "./i18n-device.js?v=447d31f9";
for (const k of Object.keys(DEV_STR)) Object.assign(STR[k], DEV_STR[k]);   // (the Device tab's words, kept apart)
import { PED_STR } from "./i18n-pedals.js?v=447d31f9";
for (const k of Object.keys(PED_STR)) Object.assign(STR[k], PED_STR[k]);   // (the words of Pedals, Grooves, Patterns, Backup, the top bar: kept apart)
import { SETLIB_STR } from "./i18n-setlib.js?v=447d31f9";
for (const k of Object.keys(SETLIB_STR)) Object.assign(STR[k], SETLIB_STR[k]);   // (the help words of Set & songs, Library and Community, kept apart)
import { SND_STR } from "./i18n-sounds.js?v=447d31f9";
import { ENG26_STR } from "./i18n-eng26.js?v=447d31f9";
import { helpOn as hOn, helpIcon as hIcon } from "./help.js?v=447d31f9";
for (const k of Object.keys(SND_STR)) Object.assign(STR[k], SND_STR[k], ENG26_STR[k]);   // (the Sounds tab's and the sound editor's help words, kept apart)
import { KIT_STR } from "./i18n-kits.js?v=447d31f9";
import { kitsPage } from "./kitspage.js?v=447d31f9";
import { LANG_STR } from "./i18n-lang.js?v=447d31f9";
import { langCard } from "./langcard.js?v=447d31f9";
import { YE_STR } from "./i18n-ye.js?v=447d31f9";
import * as PASS from "./passport.js?v=447d31f9";
import * as YV from "./ye.js?v=447d31f9";
import * as PN from "./panel.js?v=447d31f9";
import { keeper, EDITIONS } from "./keep.js?v=447d31f9";
import { unitVers, stamp, newer } from "./soundver.js?v=447d31f9";
for (const k of Object.keys(KIT_STR)) Object.assign(STR[k], KIT_STR[k], LANG_STR[k], YE_STR[k]);   // (the user drum kits' page, kept apart)

export const EDITOR_VERSION = "0.43.6";
const $ = (id) => document.getElementById(id);
let lang = localStorage.getItem("lnp-ed-lang") || "en";   // (Jim: English by default; Spanish only when chosen)
// the unit's name in every text: its model once connected ("SMK-37 Pro"), "device" / "equipo" before (the texts say FM-1;
// {fm1} where they mean the FM-1 itself)
const UNIT = { en: "device", es: "equipo" };
let unitName = null;
function unitWords(s) {
  if (Array.isArray(s)) return s.map(unitWords);
  if (typeof s !== "string") return s;
  const u = unitName || UNIT[lang] || UNIT.en, a = unitName ? "an " : "a ";
  return s.replace(/\b([Aa])n FM-1/g, (_, c) => (c === "A" ? a[0].toUpperCase() + a.slice(1) : a) + u)
    .replace(/^FM-1/, u[0].toUpperCase() + u.slice(1)).replace(/FM-1/g, u).replace(/\{fm1\}/g, "FM-1");
}
// (0.22.2, Jim: the unit's GLO > SETUP NAMES, SONGS or BANKS) with BANKS the editor says it the unit's way too: a song is a
// bank, the setlist the bank list, S01 B01 (the firmware's lnp_names.h: whole words, where drawn). Chosen in the header
let names = localStorage.getItem("lnp-ed-names") === "banks" ? "banks" : "songs";
const BW = {
  en: [[/\bSet & songs\b/g, "Banks"], [/\bSetlist\b/g, "Bank list"], [/\bsetlist\b/g, "bank list"], [/\bSETLIST\b/g, "BANK LIST"], [/\bSet list\b/g, "Bank list"], [/\bset list\b/g, "bank list"],
    [/\bSongs\b/g, "Banks"], [/\bsongs\b/g, "banks"], [/\bSONGS\b/g, "BANKS"], [/\bSong\b/g, "Bank"], [/\bsong\b/g, "bank"], [/\bSONG\b/g, "BANK"]],
  es: [[/\b[Ll]a canción\b/g, (m) => (m[0] === "L" ? "El banco" : "el banco")], [/\b[Ll]as canciones\b/g, (m) => (m[0] === "L" ? "Los bancos" : "los bancos")],
    [/\b[Uu]na canción\b/g, (m) => (m[0] === "U" ? "Un banco" : "un banco")], [/\b[Ee]sta canción\b/g, (m) => (m[0] === "E" ? "Este banco" : "este banco")],
    [/\bninguna canción\b/g, "ningún banco"], [/\bcanción nueva\b/g, "banco nuevo"], [/\bnueva canción\b/g, "nuevo banco"], [/\b[Dd]e la canción\b/g, (m) => (m[0] === "D" ? "Del banco" : "del banco")],
    [/\b[Aa] la canción\b/g, (m) => (m[0] === "A" ? "Al banco" : "al banco")],
    [/\bSetlist\b/g, "Lista de bancos"], [/\bsetlist\b/g, "lista de bancos"], [/\bSETLIST\b/g, "LISTA DE BANCOS"],
    [/Canciones/g, "Bancos"], [/canciones/g, "bancos"], [/CANCIONES/g, "BANCOS"], [/Canción/g, "Banco"], [/canción/g, "banco"], [/CANCIÓN/g, "BANCO"],
    [/\bSONGS\b/g, "BANKS"], [/\bSONG\b/g, "BANK"]],
};
// (1.4.1, Core 23b2467) the unit says it: BK object 96, 4 B [0x4E, 0 SONGS / 1 BANKS, 0, 0], live. Read with the songs; the
// header's choice written back to it (an older unit has none: the choice stays this browser's)
const DEMO_PRESETS = {};                                // the demo's factory presets by engine: six real names of each (js/kinds.js)
for (const k of Object.keys(PRESET_KIND)) { const [e, n] = [k.slice(0, k.indexOf(":")), k.slice(k.indexOf(":") + 1)], l = (DEMO_PRESETS[e] ??= []); if (l.length < 6 && n !== "INIT") l.push(n); }
const NAMES_ID = 96;
let namesOnUnit = false;
async function namesRead() {
  namesOnUnit = false;
  if (!dev || is21()) return;
  try {
    const it = (await bkList(dev.rq)).find((x) => x.id === NAMES_ID);
    if (!it || it.len !== 4) return;
    const d = await bkRead(dev.rq, it);
    if (d[0] !== 0x4E) return;
    namesOnUnit = true; names = d[1] === 1 ? "banks" : "songs"; localStorage.setItem("lnp-ed-names", names); $("sNames").value = names;
  } catch (e) { console.warn("NAMES", e); }
}
async function namesWrite() {
  if (!dev || !namesOnUnit || is21()) return;
  try { await bkWrite(dev.rq, NAMES_ID, Uint8Array.from([0x4E, names === "banks" ? 1 : 0, 0, 0])); }
  catch (e) { sayErr(e); }
}
// (2.1, Jim 2026-12-18: "the presets first") the unit says PRESET (before: sound), BANK (song), BANK LIST (setlist): one word, no SETUP NAMES.
// A unit of 2.1 or later (its identity, FM-1_5672nn with nn >= 10) is always in the bank words and in the preset words
// (2.4, Jim) with no unit connected (the first visit, a file opened) the words are those of the published firmware, never 1.x's: a unit
// that says it is older keeps its own while it is connected and after (lastRel). major * 10 + minor
const PUBLISHED = 26;
let lastRel = PUBLISHED;
// a number box with what the unit shows for it beside (js/unitsay.js)
const LEVEL = { fmt: 6, min: 0, max: 127 };
const withUnit = (input, q) => {
  const o = h("output", { class: "usay" }), say1 = () => { o.textContent = input.value.trim() === "" ? "" : pageText(q, Math.max(q.min, Math.min(q.max, Math.round(+input.value || 0)))); };
  input.addEventListener("input", say1); input.addEventListener("change", say1); say1(); return h("span", { class: "unum" }, input, o);
};
const relOf = () => {
  if (typeof dev === "undefined" || !dev) return lastRel;
  const info = typeof st !== "undefined" && st && st.info;
  if (info && info.rel) return (lastRel = info.rel % 100);   // (INFO's last byte: the firmware's own word; 100 + it on a development build)
  if (dev.id && dev.id.version) return (lastRel = dev.id.version >= 567000 ? Math.floor((dev.id.version % 1000) / 10) : 10);   // (its identity, FM-1_567nnn; _9xx: 1.0 or before)
  if (!info) return lastRel;                                 // (connected, not read yet)
  const m = /^(\d+)\.(\d+)/.exec(info.version || "");   // (the emulator and a dev build: INFO's version)
  return (lastRel = m ? +m[1] * 10 + +m[2] : 10);
};
const is21 = () => relOf() >= 21;
// (after 2.7) J-PRO with the original's laws and RELEASE switch, and one kind of POLY MOD: the unit's own word, never the YE's
const is28u = () => !!dev && !ye && !!st.info && st.info.rel % 100 >= 28;
// (2.2, Core: the page BANK LIST is BANK ORDER; BANK PRESETS, BANKS and ALL PRESETS are the other lists) a unit that says 2.2 or later
const is22 = () => relOf() >= 22;
// (2.4, Core: PEDAL action 5 is BANK#) a unit that says 2.4 or later
const is24 = () => relOf() >= 24;
// (2.5) the loaded language: asked only of a unit that says 2.5 or later, and not of a port (board 2: no reply)
const is25 = () => {
  if (!dev || !is24() || !st.info || st.info.board === 2) return false;
  if (st.info.rel) return st.info.rel % 100 >= 25;
  return !!(dev.id && dev.id.version >= 567250);
};
const ORDER = {
  en: [[/\bBank list\b/g, "Bank order"], [/\bbank list\b/g, "bank order"], [/\bBANK LIST\b/g, "BANK ORDER"],
    [/\b(reads|keeps) the set\b/g, "$1 the bank order"], [/\bthen the set\b/g, "then the bank order"], [/\bbanks and set\b/g, "banks and bank order"], [/\bset file\b/g, "banks file"], [/^set place\b/, "bank order place"], [/\(Set tab >/g, "(Banks tab >"], [/\bGoes back to the set\b/g, "Goes back to the banks"],
    [/\bbanks, parts and grooves\b/g, "banks and grooves"], [/\(parts, grooves/g, "(grooves"], [/, (S01|B01)\.\.\. or B01\.\.\. in Banks mode/g, ", from B01"], [/\bbank, (sound|preset) or bank\b/g, "bank or preset"], [/ "\(copy\)" \(units before 1\.1 only\).*$/, ""]],
  es: [[/\bde la lista de bancos\b/g, "del orden de bancos"], [/\bDe la lista de bancos\b/g, "Del orden de bancos"], [/\b([Ll])a lista de bancos\b/g, (m, c) => c + "a" === "La" ? "El orden de bancos" : "el orden de bancos"],
    [/\b([Uu])na lista de bancos\b/g, (m, c) => (c === "U" ? "Un" : "un") + " orden de bancos"], [/\b[Ll]ista de bancos\b/g, (m) => (m[0] === "L" ? "Orden de bancos" : "orden de bancos")], [/\bLISTA DE BANCOS\b/g, "ORDEN DE BANCOS"],
    [/\blee el set\b/g, "lee el orden de bancos"], [/\bdespués el set\b/g, "después el orden de bancos"], [/\bDescargar archivo deja el set\b/g, "Descargar archivo deja el orden de bancos"], [/\bbancos y su set\b/g, "bancos y su orden"], [/\barchivo de set\b/g, "archivo de bancos"], [/^lugar del set\b/, "lugar del orden de bancos"], [/\(pestaña Set >/g, "(pestaña Bancos >"], [/\bVuelve al set\b/g, "Vuelve a los bancos"], [/ "\(copia\)" \(solo equipos anteriores a 1\.1\).*$/, ""]],
};
// (2.2 on) the texts that called the bank order "the set": as the unit says it. By key, whole: "set" is also a verb and a set of samples
const ORDER_STR = {
  en: { tagline: "Set up your show on the computer, then save it to the FM-1.", demoNote: "Demo: a simulated FM-1 with sample banks. Nothing leaves this page.",
    setObj: "the bank order (order, grooves, pedals, settings)", readOk: "Read: {songs} banks, {set} in the bank order.", tabSet: "Banks", setEmpty: "The bank order is empty. Add banks from the library.",
    add: "Add to bank order", remove: "Remove from bank order", eraseQ: "Erase bank {name}? It leaves the bank order too.",
    rsSetOnly: "This file has the banks and their order only (made with Download file). To bring them to the unit: Open file, then Save to FM-1. A full backup is made with the button above.",
    uToNoSong: "There are no banks yet: make one in the Banks tab.", setRemoved: "{name} left the bank order.",
    tipTabSet: "Your banks, the order you play them in (bank order), and each bank's presets and drums.", tipSave: "Save the banks and the bank order you see here in a .json file on this computer, to keep working later or to share them. Presets, samples and settings are not in it: for everything, use Backup." },
  es: { tagline: "Arma tu show en el computador y guárdalo en el FM-1.", demoNote: "Demo: un FM-1 simulado con bancos de ejemplo. Nada sale de esta página.",
    setObj: "el orden de bancos (orden, grooves, pedalera, ajustes)", readOk: "Leído: {songs} bancos, {set} en el orden.", tabSet: "Bancos", setEmpty: "El orden de bancos está vacío. Agrega bancos desde la biblioteca.",
    add: "Agregar al orden de bancos", remove: "Quitar del orden de bancos", eraseQ: "¿Borrar el banco {name}? También sale del orden de bancos.",
    rsSetOnly: "Este archivo tiene solo los bancos y su orden (hecho con Descargar archivo). Para llevarlos al equipo: Abrir archivo y después Guardar en el FM-1. El respaldo completo se hace con el botón de arriba.",
    uToNoSong: "Aún no hay bancos: crea uno en la pestaña Bancos.", setRemoved: "{name} salió del orden de bancos.",
    tipTabSet: "Tus bancos, el orden en que los tocas (orden de bancos) y los presets y la batería de cada uno.", tipSave: "Guarda los bancos y el orden de bancos que ves aquí en un archivo .json en este computador, para seguir después o compartirlos. No lleva presets, samples ni ajustes: para todo, usa Respaldo." },
};
// (2.2 on, es) what agreed with "canción" and is not beside the word: by phrase, after the words are changed
const AGREE_ES = [["Banco nueva", "Banco nuevo"], ["banco pedida", "banco pedido"], ["en que las tocas", "en que los tocas"], ["de cada una", "de cada uno"], ["todas los bancos", "todos los bancos"], ["Las otros bancos", "Los otros bancos"],
  ["las otros bancos", "los otros bancos"], ["Esa banco", "Ese banco"], ["esa banco", "ese banco"], ["guardada por un LIVEnPERF", "guardado por un LIVEnPERF"], ["y la saca del", "y lo saca del"], ["X la saca", "X lo saca"], ["la trae de vuelta", "lo trae de vuelta"], ["una versión de ella", "una versión de él"],
  ["diferenciarlas", "diferenciarlos"], ["(0 = la primera)", "(0 = el primero)"], ["para editarla", "para editarlo"], ["Arrástrala", "Arrástralo"], ["marca las que están en", "marca los que están en"], ["crea una ahí", "crea uno ahí"], ["y la abre", "y lo abre"], ["tenías elegida", "tenías elegido"], ["batería de la que", "batería del que"],
  ["El equipo la recibe", "El equipo lo recibe"], ["a otras. 1)", "a otros. 1)"], ["todas las demás con contenido", "todos los demás con contenido"], ["bancos marcadas", "bancos marcados"], ["una puede usar un kit de rock y la siguiente", "uno puede usar un kit de rock y el siguiente"],
  ["después de la siguiente", "después del siguiente"], ["Deshacer la devuelve", "Deshacer lo devuelve"], ["Elige otra para soltar presets en ella", "Elige otro para soltar presets en él"], ["(su preset o preset USER)", "(de fábrica o USER)"], ["este preset o preset USER", "este preset"], ["otro preset o preset USER", "otro preset"],
  ["(hasta 27, B01... o B01... en modo Bancos)", "(hasta 27, desde B01)"], ["los bancos, partes y grooves", "los bancos y grooves"], ["(partes, grooves", "(grooves"], ["banco, preset o banco", "banco o preset"]];
const PED24 = { "PART#": "BANK#" }, PED21 = { "SONG-": "BANK-", "SONG+": "BANK+", "SND-": "PRST-", "SND+": "PRST+" }, PADS21 = { SOUNDS: "PRESETS", "SONG+TRACKS": "BANKS" };
const PW = {
  en: [[/\bSounds\b/g, "Presets"], [/\bsounds\b/g, "presets"], [/\bSOUNDS\b/g, "PRESETS"], [/\bSound\b/g, "Preset"], [/\bsound\b/g, "preset"], [/\bSOUND\b/g, "PRESET"]],
  es: [[/\bSonidos\b/g, "Presets"], [/\bsonidos\b/g, "presets"], [/\bSONIDOS\b/g, "PRESETS"], [/\bSonido\b/g, "Preset"], [/\bsonido\b/g, "preset"], [/\bSONIDO\b/g, "PRESET"]],
};
PW.en.unshift([/\(a preset or a USER sound\)/g, "(a factory preset or a USER preset)"], [/\bsound presets\b/g, "presets"]);   // (2.1: "a sound (a preset or a USER sound)", "your sound presets")
PW.es.unshift([/\bSOUNDS\b/g, "PRESETS"], [/\bLibrary > USER sounds\b/g, "Biblioteca > presets USER"], [/\(un preset o un sonido USER\)/g, "(un preset de fábrica o un preset USER)"], [/\bpresets de sonido\b/g, "presets"]);
for (const l of ["en", "es"]) PW[l].unshift([/\bSOUND-/g, "PRST-"], [/\bSOUND\+(?!\w)/g, "PRST+"]), PW[l].push([/\bSND-/g, "PRST-"], [/\bSND\+/g, "PRST+"]);
// (QW-26-6) where "sound" is not the thing with a name but a verb, or how something sounds: left as it is (odd pieces of a split by these)
const KEEP = { en: /(\{[^}]*\}|\b(?:will|may|not|note|voices|reeds) sounds?\b|\bwhat sounds\b|\bdrum sounds\b(?! cannot)|\bset sounds natural\b|\bsound effects\b)/, es: /(\{[^}]*\}|\bsonidos de batería\b(?! no)|\befectos de sonido\b)/ };
const TONE = /^help\.sed\.(p|pg|gt|sg|id|m|at|kit)\b/;     // (the help of the engines, pages, pictures: how it sounds)
function presetWords(s) {
  if (!is21()) return s;
  if (Array.isArray(s)) return s.map(presetWords);
  if (s && typeof s === "object") return Object.fromEntries(Object.entries(s).map(([k, v]) => [k, presetWords(v)]));   // (pedHelp: {action: text})
  if (typeof s !== "string") return s;
  s = s.split(KEEP[lang] || KEEP.en).map((x, i) => { if (i & 1) return x; for (const [a, b] of PW[lang] || PW.en) x = x.replace(a, b); return x; }).join("");
  if (lang === "es" && is22()) for (const [a, b] of AGREE_ES) s = s.replaceAll(a, b);
  return s;
}
function bankWords(s, tone = false) {
  if (names !== "banks" && !is21()) return tone ? s : presetWords(s);
  s = bankWords1(s);
  return tone ? s : presetWords(s);
}
// (es: "canción" is feminine, "banco" masculine: what agrees with it follows, "una canción nueva" -> "un banco nuevo")
const FEM2MASC = { una: "un", unas: "unos", la: "el", las: "los", esta: "este", estas: "estos", otra: "otro", otras: "otros", toda: "todo", todas: "todos", mismas: "mismos", misma: "mismo", nuevas: "nuevos", nueva: "nuevo", ninguna: "ningún" };
function bancoGender(x) {
  x = x.replace(/\b(una|unas|las|esta|estas|otra|otras|toda|todas|ninguna)(\s+(?:las\s+)?(?:mismas?\s+)?(?:nuevas?\s+)?)(bancos?)\b/gi, (m, a, mid, b) => (FEM2MASC[a.toLowerCase()] ? (a[0] === a[0].toUpperCase() ? FEM2MASC[a.toLowerCase()][0].toUpperCase() + FEM2MASC[a.toLowerCase()].slice(1) : FEM2MASC[a.toLowerCase()]) : a) + mid.replace(/\b(mismas?|nuevas?)\b/g, (w) => FEM2MASC[w]).replace(/\blas\b/, "los") + b);
  x = x.replace(/\b(bancos?)(\s+)(nuevas?|elegidas?|abiertas?|vacías?|guardadas?|seleccionadas?|propias?|mismas?|actuales)\b/g, (m, b, sp, a) => b + sp + (a === "actuales" ? a : a.replace(/a(s?)$/, "o$1").replace(/ías?$/, (z) => "ío" + (z.endsWith("s") ? "s" : ""))));
  return x.replace(/\bde el banco\b/g, "del banco").replace(/\ba el banco\b/g, "al banco");
}
function bankWords1(s) {
  if (Array.isArray(s)) return s.map(bankWords);
  if (s && typeof s === "object") return Object.fromEntries(Object.entries(s).map(([k, v]) => [k, bankWords(v)]));
  if (typeof s !== "string") return s;
  if (is21()) s = s.replace(/SONG\+TRACKS/g, "BANKS");
  return s.split(/(\{[^}]*\})/).map((x) => {           // (the {placeholders} as they are)
    if (x[0] === "{") return x;
    for (const [a, b] of BW[lang] || BW.en) x = x.replace(a, b);
    if (lang === "es") x = bancoGender(x);
    if (is22()) for (const [a, b] of ORDER[lang] || ORDER.en) x = x.replace(a, b);
    return x.replace(/\bS(\d\d)\b/g, "B$1");
  }).join("");
}
// (the unit's name first, then the values: a value naming a unit, "the FM-1" a move came from, stays as it is)
// (2.0) a key's "$20" variant is what a unit with sounds in places shows (no tracks, no T1..T3): the 1.x wording stays for 1.x units
const is20 = () => !!(typeof st !== "undefined" && st && st.lay && st.lay.v === 5);
function sy(t) { return String(t).split(/([●▶◉→–])/).filter((x) => x !== "").map((x) => (/^[●▶◉→–]$/.test(x) ? h("span", { class: "nolnp" }, x) : x)); }   // (RD-9) ● ▶ ◉ → – are not in the LNP fonts: system font
// (2.6) the texts that name an engine: by the name the unit has for it now
const ENG_RE = new RegExp("\\b(" + Object.keys(ALIAS).join("|") + ")\\b", "g");
const engWords = (s) => (Array.isArray(s) ? s.map(engWords) : typeof s === "string" ? s.replace(ENG_RE, (n) => ALIAS[n]) : s);
const T = (k, vars) => { const k20 = k + "$20"; if (is20() && (STR[lang][k20] ?? STR.en[k20]) != null) k = k20; if ((STR[lang][k] ?? STR.en[k] ?? ORDER_STR.en[k]) == null) return k;   // (QW-26-17: a text there is not is its key, untouched)
  let s = unitWords((is22() && (ORDER_STR[lang] || ORDER_STR.en)[k]) || (STR[lang][k] ?? STR.en[k] ?? k)); if (!/^(names|tipNames)/.test(k)) s = bankWords(s, TONE.test(k)); if (relOf() >= 26) s = engWords(s); if (vars && typeof s === "string") for (const [a, b] of Object.entries(vars)) s = s.split(`{${a}}`).join(b); return s; };
// (help, js/help.js) hp(el, "snd.edit"): the text "help.snd.edit" on any control (hover, focus; {corner: true}: a "?" in a value cell); hq: a "?" button
const hp = (el, id, o) => hOn(el, id, { T, ...o });
const hq = (id, name, side) => hIcon(id, { h, T, name, side });
// the connected unit's model: what it reports (USB), else its board (INFO: 0 the FM-1, 1 the SMK-37), with the version
function unitOf(d, info) {
  if (d && d.id && /^(FM-1|SMK-37 Pro|SMK-37 Elite)$/i.test(d.id.model)) return d.id.model;
  return info && info.board === 1 ? "SMK-37" : info && info.board === 2 ? "VIBE" : "FM-1";
}
function h(tag, attrs = {}, ...kids) {
  const e = document.createElement(tag);
  for (const [k, v] of Object.entries(attrs || {})) {
    if (v == null || v === false) continue;
    if (k.startsWith("on")) e.addEventListener(k.slice(2), v);
    else if (k === "class") e.className = v;
    else if (k === "style") e.setAttribute("style", v);
    else if (k in e && k !== "list") e[k] = v;
    else e.setAttribute(k, v === true ? "" : v);
  }
  for (const c of kids.flat(Infinity)) if (c != null && c !== false) e.append(c.nodeType ? c : String(c));
  return e;
}
// (RD-9) arrows, star and triangles drawn by CSS (the unit font has no such glyphs): up dn lf rt star0 star1
const ic = (n) => h("span", { class: "ic ic-" + n, "aria-hidden": "true" });
// (Jim: "a help on every control") the "?" of Pedals, Grooves, Patterns, Backup and the top bar (js/help.js; null while a text is missing).
// pField: a label.f with its "?" (id: the text "help.<id>"); a "?" beside a button or a group is pHelp(id, name)
const pHelp = (id, name, side) => helpIcon(id, { h, T, name, side });
const pRow = (label, input, id, name) => { const e = pField(label, input, id, name); e.classList.add("row"); return e; };   // (the same, inline: a card header)
const pField = (label, input, id, name) => { const q = id ? pHelp(id, name || label) : null; return h("label", { class: q ? "f hh" : "f" }, h("span", {}, label), q, input); };
const opt = (v, label, sel) => h("option", { value: v, selected: v === sel }, label);
const sel = (vals, cur, onchange, attrs = {}) => h("select", { onchange: (e) => onchange(+e.target.value), ...attrs }, vals.map(([v, l]) => opt(v, l, cur)));

const st = new Store();
st.lay = SONG_LAY[5]; st.setObjects(new Map(), st.lay);                  // (nothing read yet: the banks as 2.x has them)
let dev = null, tab = "set", cur = null, busy = false;   // cur: the song shown (slot)
let busyAs = "reading";                                // (what the unit is busy with, as the bar's button says it: "reading" | "sending")
const busyOn = (as) => { busy = true; busyAs = as; header(); };
const unitBusy = () => busy;                           // (a Read / Send runs; the sound page has its own "busy")
const keyLabel = (s) => NOTE[s.root] + (s.scale === 2 ? "m" : s.scale === 1 ? "" : " " + SCALE[s.scale]);
const objName = (id) => (id === LNP.OBJ_SETLIST ? T("setObj") : id >= LNP.OBJ_SONG0 && id < LNP.OBJ_SONG0 + LNP.BANKS ? `${SP()}${String((id - LNP.OBJ_SONG0) * st.lay.perBank + 1).padStart(2, "0")}-${SP()}${String(Math.min(LNP.SONGS, (id - LNP.OBJ_SONG0 + 1) * st.lay.perBank)).padStart(2, "0")}`
  : id === 1 ? T("oSettings") : id <= 5 ? T("oProject", { x: "ABCD"[id - 2] }) : id <= 7 ? T("oPresets", { n: id - 5 }) : id === 8 ? T("oFm6") : id === 9 ? T("oSyn")
  : id === 99 ? T("oTunes") : id === 100 ? T("oKits") : id === 96 ? "NAMES" : id === 97 ? "VELO" : id === 98 ? "GLO" : id === 10 ? T("oMidi") : id === 11 ? T("oTheme") : id === 50 ? T("oFav") : id === 51 ? T("oPat")
  : id >= 52 && id < 64 ? `USER ${uLabel((id - 52) * uPer())}-${uLabel((id - 52) * uPer() + uPer() - 1)}` : "USR" + (id - 31));
const uPer = () => (users && users.lay && users.lay.per) || 24;   // (USER records a bank: 24 on 1.0..1.3, 42 on 1.4)
// the firmware's version in its identity: _9XY (up to 1.0.x) or, from 1.1, _567XYZ (Core 4a1f655)
const lnpVersion = (n) => (n >= 567000 && n <= 567999 ? ` · LIVEnPERF ${Math.floor(n / 100) % 10}.${Math.floor(n / 10) % 10}.${n % 10}`
  : n >= 900 && n <= 999 ? ` · LIVEnPERF ${Math.floor((n % 100) / 10)}.${n % 10}` : "");
const SP = () => (names === "banks" || is21() ? "B" : "S");   // (the slot letter: S01 song, B01 bank)
const slotLabel = (k) => SP() + String(k + 1).padStart(2, "0");

// ------------------------------------------------------------- messages ---
let said = null;                                       // (the last message, said again in the other language)
let sayTimer = 0;
// (Jim 2026-12-18) the notices float (css #msg: fixed, bottom centre) and never push the page: a click on one closes it; ok and info fade after 7 s, errors and warnings stay
let oldErr = false;                                      // (QW-24-4) the error on screen is from before the person's last action: what that one says takes its place
let heldOk = null;                                       // (QW-31-T04) an ok / info notice that came while an error or warning was still showing: said when that one is closed
function say(text, kind = "", again) {
  const m = $("msg");
  const showing = !oldErr && !m.hidden && /\b(err|warn)\b/.test(m.className) && !/\bwait\b/.test(m.className);   // ("warn wait": something under way; what comes of it takes its place, QW-24-1)
  if (showing && text && (kind === "ok" || kind === "")) { heldOk = [text, kind, again]; return; }   // (the error stays until it is read or closed)
  heldOk = null; oldErr = false;
  said = again || null; m.textContent = text; m.className = "banner toast " + kind; m.hidden = !text;
  m.setAttribute("role", /^(err|warn)/.test(kind) ? "alert" : "status");
  clearTimeout(sayTimer); const close = () => { m.hidden = true; const k = heldOk; heldOk = null; if (k) say(...k); };
  m.onclick = close; m.tabIndex = 0; m.onkeydown = (e) => { if (e.key === "Enter" || e.key === " " || e.key === "Escape") { e.preventDefault(); close(); } };
  m.onmouseenter = () => clearTimeout(sayTimer);
  m.onmouseleave = () => { if (text && (kind === "ok" || kind === "") && !m.hidden) { clearTimeout(sayTimer); sayTimer = setTimeout(() => { if (m.textContent === text) m.hidden = true; }, 3000); } };   // (QW-312-N2)
  if (text && (kind === "ok" || kind === "")) sayTimer = setTimeout(() => { if (m.textContent === text) m.hidden = true; }, 7000);
}
// (QW-24-4) an action begun by the person: any button but the tabs, the language and the "?"; a file chosen. Those that may end with
// nothing to say (the top bar, a file) close the old error at once; an error nobody answered with an action stays, as before
const topActs = new Set(["bUsb", "bEmu", "bDemo", "bRead", "bSend", "bSave", "bBarSave"]);
function acted(e) {
  const t = e.target.closest && e.target.closest("button, input[type=file]"), m = $("msg");
  if (!t || t.id === "bLang" || t.closest("#tabs, #lnp-help, .hlp") || (e.type === "change") !== (t.type === "file")) return;
  if (m.hidden || !/\b(err|warn)\b/.test(m.className) || /\bwait\b/.test(m.className)) return;
  oldErr = true; heldOk = null;
  if (t.type === "file" || topActs.has(t.id)) say("");
}
document.addEventListener("click", acted, true); document.addEventListener("change", acted, true);
// (QW-31-T02) an error / warning stays until it is closed: the page gets room under it (scroll up to reach what it covers)
new MutationObserver(() => { const m = $("msg"), on = !m.hidden && /\b(err|warn)\b/.test(m.className); document.documentElement.style.setProperty("--toast-h", on ? m.offsetHeight + 28 + "px" : "0px"); })
  .observe($("msg"), { attributes: true, attributeFilter: ["hidden", "class"], childList: true, characterData: true, subtree: true });
const noAns = (n) => (STR.en["noAnsW" + n] ? T("noAnsDo", { n, w: T("noAnsW" + n) }) : T("noAnswer", { n }));   // (QW-31-S5: says what was being done)
const sayK = (k, vars, kind = "") => say(T(k, vars), kind, () => sayK(k, vars, kind));
function sayErr(e) {
  console.error(e);
  const k = e && e.key;
  const na = e && /^no answer to command (\d+)/.exec(e.message || "");
  if (k === "read") say(na ? noAns(na[1]) : T("read_", { d: e.message }), "err");
  else if (k && STR.en[k]) sayK(k, { d: e.message }, k === "playing" || k === "showMode" ? "warn" : "err");
  else if (e && /^no answer to command (\d+)/.test(e.message || "")) say(noAns(/(\d+)/.exec(e.message)[1]), "err");
  else say(T("write", { d: (e && e.message) || e }), "err");
}
function progress(f) { const p = $("prog"); p.hidden = f == null; if (f != null) p.firstChild.style.width = Math.round(f * 100) + "%"; }

// --------------------------------------------------------------- header ---
// (the top bar and the footer) a "?" after each control, made once; it follows the control's hidden state and the language
const topQ = [];
function topHelp() {
  if (topQ.length) return;
  const L = [["bUsb", "top.connect"], ["bEmu", "top.emu"], ["bDemo", "top.demo"], ["bOff", "top.disconnect"], ["bRead", "top.read"], ["bSend", "top.send"], ["bSave", "top.save"], ["fOpen", "top.open"], ["sNames", "top.names"]];
  const all = L.map(([id, hid]) => { const e = $(id); return [e.closest("label.btn") || e, hid, e]; });
  for (const a of document.querySelectorAll("footer.foot a")) all.push([a, /emu/.test(a.getAttribute("href")) ? "foot.emu" : "foot.manual", a]);
  for (const [el, hid, ctl] of all) {
    const name = () => { const t = el.matches("[data-t]") ? el : el.querySelector("[data-t]"); return t ? T(t.dataset.t) : ctl.getAttribute("aria-label") || el.textContent.trim(); };
    const b = pHelp(hid, name(), "bottom"); if (!b) continue;
    el.after(b); topQ.push({ el, b, name });
  }
}
function header() {
  document.documentElement.lang = lang;
  topHelp();
  for (const e of document.querySelectorAll("[data-t]")) e.textContent = T(e.dataset.t);
  for (const e of document.querySelectorAll("[data-tip]")) e.title = T(e.dataset.tip);   // (Jim: what each button is for)
  $("bLang").textContent = T("lang");
  $("sNames").hidden = is21(); if ($("sNames").previousElementSibling && $("sNames").previousElementSibling.classList.contains("hlp")) $("sNames").previousElementSibling.hidden = is21();   // (2.1: one word, no SETUP NAMES)
  for (const a of document.querySelectorAll("footer.foot a")) if (/emu/.test(a.getAttribute("href"))) a.textContent = T("emu");   // (QW-31-H09)
  const s = $("status");
  s.textContent = dev ? T("connectedTo", { name: dev.label || dev.name }) : st.source === "file" ? T("fromFile") : T("notConnected");
  s.className = "pill" + (dev ? " on" : "");
  $("bOff").hidden = !dev;
  for (const id of ["bUsb", "bEmu", "bDemo"]) $(id).hidden = !!dev;
  $("bRead").disabled = !dev || busy;
  const ch = st.changes(), n = ch.length;
  $("bSend").disabled = !dev || busy || !n;
  $("bSend").textContent = n ? T("sendN", { n }) : T("send");
  lastCh = ch; saveBar(ch); markChanged(ch);
  $("nomidi").hidden = hasWebMidi();
  for (const b of $("tabs").children) b.classList.toggle("on", b.dataset.tab === tab);
  for (const x of topQ) { x.b.hidden = x.el.hidden; x.b.setAttribute("aria-label", T("helpLabel") + ": " + x.name()); }
}
// (0.38.5, UX: Jim never saw that a change still had to be saved) the bar at the bottom of every tab while something is not on the
// unit: what (the first three by name) and the button that writes it, or, with no unit, the one that connects it. Its elements stay
// (only their texts change): a click that follows a field's change finds its button. Hidden while a sound is open: that page has
// its own Done / Save where the bar would be, and the unit takes no songs until it is closed
let lastCh = [];                                       // (st.changes() as header() last found them)
const chName = (c) => (c.t === "song" ? T("chgSong", { x: st.songs[c.i].name || st.baseName(c.i) || slotLabel(c.i) }) : c.t === "groove" ? T("chgGroove", { x: `USER ${c.i + 1}` })
  : c.t === "kit" ? T("chgKit", { x: KP().changed(c.i) }) : T({ order: "chgOrder", play: "chgPlay", pats: "chgPats" }[c.t]));
function saveBar(ch) {
  const n = ch.length, b = $("bBarSave"), u = $("bBarUndo"), file = !dev && !n && st.source === "file";   // (a file just opened, no unit yet)
  $("savebar").hidden = !n && !file || !!sed; $("savebar").setAttribute("aria-label", T("barLabel"));
  $("sbText").textContent = (!dev ? T("barConnect") : n === 1 ? T("barOne") : T("barMany", { n })) + ":";
  $("sbWhat").textContent = file ? T("barFile") : ch.slice(0, 3).map(chName).join(", ") + (n > 3 ? " " + T("barMore", { n: n - 3 }) : "");
  b.textContent = T(busy ? busyAs : dev ? "send" : "barDo"); b.disabled = busy;
  u.hidden = tab !== "kits" || !ch.some((c) => c.t === "kit") || !KP().canUndo();   // (it undoes a kit's change, no other)
}
// (something dragged: the rows under the bar take the drop, and are seen; after a tick: a page that changes in dragstart cancels the drag)
document.addEventListener("dragstart", () => setTimeout(() => $("savebar").classList.add("thru"), 0), true);
for (const e of ["dragend", "drop", "pointerdown"]) document.addEventListener(e, () => $("savebar").classList.remove("thru"), true);
new ResizeObserver(() => document.documentElement.style.setProperty("--bar-h", $("savebar").offsetHeight + "px")).observe($("savebar"));
// each song changed: a dot on its rows; a card with something changed says NOT SAVED instead of ON THE UNIT
function markChanged(ch) {
  const songs = new Set(ch.filter((c) => c.t === "song").map((c) => c.i)), any = (t) => ch.some((c) => c.t === t);
  for (const d of document.querySelectorAll("#main .chdot[data-song]")) d.hidden = !songs.has(+d.dataset.song);
  for (const e of document.querySelectorAll("#lists .meta[data-song]")) e.textContent = rowMeta(st.songs[+e.dataset.song]);   // (a tempo half typed shows on its row too)
  for (const s of document.querySelectorAll("#main .src[data-dev]")) {
    const w = s.dataset.dev, on = w === "song" ? songs.has(cur) : any(w);
    s.classList.toggle("new", on); s.textContent = T(on ? "srcNew" : "srcDev"); s.title = T(on ? "srcNewT" : "srcDevT");
  }
}
const rowMeta = (s) => `${s.bpm} · ${keyLabel(s)}`;
const chDot = (k) => h("span", { class: "chdot", "data-song": k, role: "img", "aria-label": T("srcNew"), title: T("srcNewT"), hidden: true });
const touched = () => header();                       // a value changed: only the counts

// ------------------------------------------------------------ connecting ---
async function connect(how, keep) {          // keep: the changes here stay, not asked (the bar: connected to save them)
  if (busy) return;
  busyOn("reading");
  try {
    const onLost = () => { dev = null; kp = null; const was = !!ye; yeGone(); if (was) render(); glo = null; unitName = null; smpN = null; say(T("noDevice"), "err"); header(); };
    users = null;
    smpN = null;
    const fw0 = new URLSearchParams(location.search).get("fw") || "2.6", d27 = fw0 === "2.7", demoFw = d27 ? "2.6" : fw0;   // (2.7: 2.6's demo without CHIP and OPS4)
      // (the demo is the published firmware; ?demo&fw=0.9 and on: an older one)
    const demo2 = parseFloat(demoFw) >= 2.4;                  // (its engines and preset names are the firmware's)
    dev = how === "usb" ? await openUsb({ onLost }) : how === "emu" ? await openEmu({ onWaiting: () => sayK("emuWaiting", null, "warn wait"), onRestart: () => sayK("emuRestarted", null, "warn") }) : await openDemo({ sv: demoSv, board: new URLSearchParams(location.search).get("board") === "1" ? 1 : 0, u2: ["1.0", "1.1", "1.4", "1.4.1", "2.0", "2.1", "2.2", "2.4", "2.5", "2.6"].includes(demoFw), s3: { "1.4": 3, "1.4.1": 4, "2.0": 5, "2.1": 5, "2.2": 5, "2.4": 5, "2.5": 5, "2.6": 5 }[demoFw] || 0, d26: how === "demo" && demoFw === "2.6" ? await import("./mock26.js" + new URL(import.meta.url).search) : null, d27, vint: new URLSearchParams(location.search).get("vint") === "1", kits: (demoFw === "2.5" || demoFw === "2.6") && "demo", vel: ["2.0", "2.1", "2.2", "2.4", "2.5", "2.6"].includes(demoFw), engines: new URLSearchParams(location.search).get("engines") || (demo2 ? "all" : null), presets: demo2 ? DEMO_PRESETS : null });   // (?demo&fw=1.0: USER 144/240; fw=1.4: songs 7 x 4)
    if (how === "demo" && ["2.6", "2.5", "2.4"].includes(demoFw)) { const m = new URLSearchParams(location.search).get("board") === "1" ? "SMK-37" : "FM-1", v = 567000 + fw0.replace(".", "") * 10; dev.id = { text: m + "_" + v, model: m, version: v }; }   // (2.4: BANK#; 2.5: the user drum kits)
    if (how === "demo" && demoFw === "2.2") dev.id = { text: "FM-1_567220", model: "FM-1", version: 567220 };   // (2.2: BANK ORDER)
    if (how === "demo" && demoFw === "2.1") dev.id = { text: "FM-1_567210", model: "FM-1", version: 567210 };   // (2.1: PRESET, BANK, BANK LIST)
    if (how === "demo" && demoFw === "1.1") dev.id = { text: "FM-1_567110", model: "FM-1", version: 567110 };
    if (how === "demo" && demoFw === "1.2.3") dev.id = { text: "FM-1_567123", model: "FM-1", version: 567123 };   // (16 patterns of 104)   // (?demo&fw=1.1: a song keeps only the mix)
    // (0.41, Jim: one editor that knows the keyboard) the Yei Edition, identity _568XYZ or "Yei" in the port's name: its own page, on a synth's panel
    if (dev.id && ((dev.id.version >= 568000 && dev.id.version <= 568999) || /yei/i.test(dev.id.text || ""))) {
      if (YEI_ON) { await yeOpen(); return; }
      const d0 = dev; dev = null; try { d0.close(); } catch {} busy = false; say(T("yeiUnit"), "err"); header(); return;   // (as 0.38.4: nothing is read from it nor written to it)
    }
    if (how === "demo") sayK("demoNote", null, "ok"); else say("");
    busy = false;
    const file = st.source === "file";                         // (a file opened with no unit is something to lose, edited or not)
    await read(true, (st.dirty || file) && (keep || !confirm(T(file ? "confirmFile" : "confirmRead"))));   // (keep: changes not sent stay, compared with this device)
  } catch (e) { dev = null; sayErr(e); }
  finally { busy = false; header(); }
}
// (0.43.4) the Yei Edition's page is off until it has been tried on a real keyboard: this browser's own "lnp-ed-yei" turns it on (the tests do)
const YEI_ON = localStorage.getItem("lnp-ed-yei") === "1";
// the Yei Edition's page (js/yepage.js); null with any other unit
let ye = null;
async function yeOpen() {
  const q = new URL(import.meta.url).search; sayK("reading"); st.clear();
  const YP = await import("./yepage.js" + q), id = dev.id;
  ye = await YP.yePage({ model: unitOf(dev, { board: 1 }), h, T, sq, say, sayK, sayErr, render, download, fileSafe, editor: soundEditor, sed: () => sed, abLost, busy: (b) => { busy = b; header(); }, close: soundClose1,
    openDemo: async () => PT.openDemo({ d26: await import("./mock26.js" + q), d27: true, u2: true, s3: 5, vint: true }),
    open: async (s, se, stay) => {                         // (stay: nobody asked for it, what the keyboard plays on connecting: the page the person went to meanwhile is left as it is)
      patStop(); const d = s.snd[0]; st.info = se.info; sed = { slot: "YE", k: 0, d, t: se.t, se, busy: true, gshow: sed && sed.d.engine === d.engine ? sed.gshow : undefined }; render(); await soundMeta(); sed.snap = structuredClone(d); sed.busy = false; if (!stay) tab = "ye"; render();
    } }, dev);
  st.info = ye.info; unitName = unitOf(dev, { board: 1 }); dev.label = `${unitName} · Yei Edition ${YP.yeiVersion(id.version)}`.trim(); tab = "ye"; busy = false; say(""); render(); await ye.start();
}
function yeGone() { if (!ye) return; ye = null; sed = null; st.clear(); st.lay = SONG_LAY[5]; st.setObjects(new Map(), st.lay); tab = "set"; }
function disconnect() { if (ye && ye.dirty() && !confirm(T("unsaved"))) return; if (dev && st.dirty && !confirm(T("unsaved"))) return; const d0 = dev; sq(async () => { await soundClose1(); await fxStop(); await junoStop(); await placeStop(); if (d0) d0.close(); }); dev = null; kp = null; cm.list = null; cm.engine = ""; yeGone(); unitName = null; smpN = null; fadNames = null; users = null; ex = null; namesOnUnit = false; say(""); render(); }
async function read(force, keep = false) {
  if (!dev || busy) return;
  if (!force && st.dirty && !confirm(T("confirmRead"))) return;
  await sq(soundClose1);
  undo = null; glo = null; if (langC) langC.forget();                                // (QW-D2: the Device tab reads the unit again too)
  busyOn("reading"); sayK("reading"); progress(0);
  try {
    await st.read(dev.rq, progress, keep); erasedHere.clear();
    await namesRead();
    unitName = unitOf(dev, st.info);
    setUnitFw(dev.id ? dev.id.version : is27u(st.info) ? 567270 : 0);   // (the emulator has no USB identity)
    const v = dev.id ? lnpVersion(dev.id.version) : "";
    dev.label = dev.id ? unitName + v : dev.name.includes(unitName) ? dev.name : `${unitName} · ${dev.name}`;
    const used = st.songs.filter((s) => s.used).length;
    if (st.bad.size) sayK("badObjects", { list: [...st.bad].map(objName).join(", ") }, "err");
    else if (st.carried) { const n = st.setobj.set.slot.length, again = () => say(T("readOk", { songs: used, set: n }) + " " + carriedSaid(), "warn", again); again(); }
    else sayK("readOk", { songs: used, set: st.setobj.set.slot.length }, "ok");
    if (cur == null || !st.songs[cur].used) cur = st.setobj.set.slot[0] ?? st.songs.findIndex((s) => s.used);
    if (cur < 0) cur = null;
    await keepOn();
  } catch (e) { if (!e.key) e.key = "read"; sayErr(e); }   // (QA: a read that fails is said as a read, not a send)
  finally { busy = false; progress(null); render(); }
}
// (an SMK-37 that goes to the Yei Edition and comes back: js/keep.js)
const demoSv = (() => { const t = new URLSearchParams(location.search).get("sv"); return t ? Object.fromEntries(t.split(",").map((x) => { const [e, v] = x.split(":"); return [e, +v]; })) : null; })();   // (tests: ?demo&sv=J-PRO:1)
let kp = null;
async function keepOn() {
  kp = null; if (!dev || !dev.id || !st.info || st.info.board !== 1) return;
  const x = keeper({ h, T, ed: "lnp", model: unitOf(dev, st.info), busy: () => busy, say, render, download: (t, n) => download(t, n, "application/json"),
    run: async (f) => { if (busy || (st.dirty && !confirm(T("bkDirty")))) return; busyOn("reading"); sayK("bkReading"); progress(0); try { await f(); } catch (e) { sayErr(e); } finally { busy = false; progress(null); render(); } },
    capture: async () => ({ file: await BK.capture(dev.rq, st.info, progress), what: T("kpBanks", { n: st.songs.filter((s) => s.used).length }) }),
    gone: (f) => BK.noneLeft(dev.rq, BK.objectsOf(f)),
    // (the same restore as from a file: what goes is ticked, and asked)
    back: (f, done) => { const m = BK.objectsOf(f), sum = BK.summary(m); rs = { name: "livenperf-backup.json", f, m, sum, pick: new Set(sum.filter((g) => g.ids.length).map((g) => g.key)), done }; tab = "backup"; render(); inView(".restore"); } });
  await x.seen(); kp = x;
}
let kitsPg = null;                                       // (js/kitspage.js, made at its first use)
const KP = () => (kitsPg ??= kitsPage({ h, T, st, render, header, say, pHelp, slotLabel, send, busy: () => busy, dev: () => dev, version: () => { const r = st.info && st.info.rel % 100, v = dev && dev.id && dev.id.version; return r ? `${Math.floor(r / 10)}.${r % 10}` : v >= 567100 && v <= 567999 ? `${Math.floor(v / 100) % 10}.${Math.floor(v / 10) % 10}` : null; } }));
// the banks with presets of engines the unit does not have, as said: "MYMILA (J-8, J-FISA)", the first three (a browser's question has little room)
const NEW_ENG = { 27: "J-8", 28: "J-OBX", 29: "J-FISA" };
function goneList(l) {
  const t = l.slice(0, 3).map((g) => `${g.name || slotLabel(g.slot)} (${[...new Set(g.engines)].map((e) => NEW_ENG[e] || "ENG " + e).join(", ")})`);
  return t.join(", ") + (l.length > 3 ? " " + T("goneMore", { n: l.length - 3 }) : "");
}
const erasedHere = new Set();                            // (places emptied with Erase since the last read or file)
async function send() {
  if (!dev || busy) return;
  if (sed) { sayK("sendSoundOpen", null, "warn"); return; }   // the unit reloads the song on Send: a sound open on a track would change under the edits
  const undo0 = undo; undo = null;                       // (RD-40) what was sent cannot be undone from here (QW-26-24: cancelled, it can)
  // (QA E385-1) songs the unit has and the editor does not (a file opened, then this unit connected): asked, by name. Not the ones erased here
  // by hand, each asked then; with a kit changed, the question about the kits says them
  const wipe = st.kitsChanged().length ? [] : st.gone().filter((i) => !erasedHere.has(i));
  if (wipe.length && !confirm(T("wipeQ", { list: wipe.map((i) => chName({ t: "song", i })).join(", ") }))) { undo = undo0; sayK("wipeNo", null, "warn"); return; }
  const kc = st.kitsChanged().length, bare = kc ? KP().nameless() : -1;
  if (bare >= 0) { tab = "kits"; render(); sayK("ktNoName", { k: "K" + (bare + 1) }, "err"); return; }
  busyOn("sending"); sayK("sending"); progress(0);
  try {
    // (UX 2.5: one question before a Send, and only when a user kit changes or the unit changed since it was read)
    const n = st.changeCount();
    let ids = null, moved = false, fell = [], gone = null;
    // (QW-26-22) presets the unit would lose with this Send: asked, null = no
    const go = async (force) => {
      try { return await st.send(dev.rq, progress, force); }
      catch (e) {
        if (e.key !== "enginesGone") throw e;
        progress(null); say(""); gone = e.gone;
        if (!confirm(T("goneQ", { list: goneList(gone) }))) { undo = undo0; sayK("goneNo", null, "warn"); return null; }
        sayK("sending"); progress(0);
        return st.send(dev.rq, progress, force, false, true);
      }
    };
    if (kc) {
      const s = await editorFor().state();
      if (s && (s.show || s.playing)) { sayK(s.show ? "ktShow" : "ktPlay", null, "warn"); return; }
    }
    try { ids = kc ? await st.send(dev.rq, progress, false, true) : await go(false); if (!ids) return; }
    catch (e) { if (e.key !== "changedOnDevice") throw e; moved = true; fell = e.fell; }
    if (kc || moved) {
      progress(null); say("");
      const a = await KP().askSend(moved, fell);
      if (!dev || a !== "send" && a !== "read") { undo = undo0; return; }       // (cancelled: everything stays, not sent)
      if (a === "read") { busy = false; await read(true); return; }
      sayK("sending"); progress(0);
      ids = await go(moved); if (!ids) return;
    }
    KP().sent();
    try { await oldFlush(); } catch (e) { console.error(e); }   // (2.7: the old places of sounds moved, now the songs are saved)
    const left = [st.setTrimmed && (st.setTrimmed === "lang" ? "langTrimmed" : "setTrimmed"), st.untuned && "rsTuning", gone && "goneDone"].filter(Boolean), said1 = () => say([T("sendOk", { n }), ...left.map((k) => T(k, { list: gone ? goneList(gone) : "" }))].join(" "), "warn", said1);   // (what stayed out: until it is read, QW-24-2 / -3)
    left.length ? said1() : ids.length ? sayK("sendOk", { n }, "ok") : sayK("nothingToSend", null, "ok");
  } catch (e) {
    if (e.done && e.done.length) sayK("partial", { done: e.done.map(objName).join(", "), left: e.left.map(objName).join(", "), why: /^no answer to command (\d+)/.test(e.message || "") ? noAns(/(\d+)/.exec(e.message)[1]) : T(e.key && STR.en[e.key] ? e.key : "write", { d: e.message }) }, "err");
    else sayErr(e);
  }
  finally { busy = false; progress(null); render(); }
}
function saveFile() {
  const blob = new Blob([JSON.stringify(st.toFile(), null, 1)], { type: "application/json" });
  const a = h("a", { href: URL.createObjectURL(blob), download: `livenperf-set-${new Date().toISOString().slice(0, 10)}.json` });
  document.body.append(a); a.click(); a.remove(); setTimeout(() => URL.revokeObjectURL(a.href), 5000);
}
async function openFile(file) {
  try {
    // (Designer: a set from someone else would replace this FM-1's pedal and remote maps: asked)
    await sq(soundClose1);
    const f = JSON.parse(await file.text());
    st.fromFile(f, st.source === "device" && !confirm(T("fileMaps")));
    undo = null; erasedHere.clear();
    cur = st.setobj.set.slot[0] ?? null;
    if (st.carried) { const again = () => say(T(f.kind === "full" ? "fileFull" : "fileOk") + " " + carriedSaid(), "warn", again); again(); }
    else sayK(f.kind === "full" ? "fileFull" : "fileOk", null, "ok");
  } catch (e) { console.error(e); sayK(["fileSongsNewer", "badFile", "kitsFull"].includes(e.key) ? e.key : "badFile", { fw: e.fw || "1.4.1" }, "err"); }
  render();
}

// ------------------------------------------------------------ the set tab ---
function inSet(k) { return st.setobj.set.slot.includes(k); }
// (QA Web C1, decided: undo in place, no question) the last removal (a song out of the set, a groove cleared), with an
// Undo next to where it was; a Read or a file opened drops it
let undo = null;                                         // {where, text, fn}
function undoBar(where) {
  if (undo && undo.ok && !undo.ok()) undo = null;          // (RD-40) the song changed after the drop: nothing left to undo
  if (!undo || undo.where !== where) return null;
  return h("p", { class: "note undo" }, undo.text, " ", hp(h("button", { class: "small", onclick: () => { const u = undo; undo = null; u.fn(); touched(); render(); } }, T("undoIt")), "snd.undo"));
}
let dragFrom = null;                                   // the BANK ORDER row being dragged; out of the card, that is drawn again while the presets load
const ROW = "text/x-lnp-row";                           // (what is dropped says it is a row: a file dropped here moves nothing)
function setlistCard() {
  const slots = st.setobj.set.slot;
  const move = (i, j) => { if (j < 0 || j >= slots.length) return; const [x] = slots.splice(i, 1); slots.splice(j, 0, x); render(); };
  const items = slots.map((k, i) => {
    const s = st.songs[k];
    return h("li", { class: k === cur ? "sel" : "", draggable: true, onclick: () => { cur = k; render(); showSong(); },
      ondragstart: (e) => { dragFrom = i; e.currentTarget.classList.add("drag"); e.dataTransfer.effectAllowed = "move"; e.dataTransfer.setData(ROW, String(i)); },
      ondragend: (e) => e.currentTarget.classList.remove("drag"),
      ondragover: (e) => { if (drag) { if (drag.type === "snd" && drag.slot !== k) { e.preventDefault(); e.currentTarget.classList.add("dropok"); } return; } e.preventDefault(); e.currentTarget.classList.add("over"); },
      ondragleave: (e) => e.currentTarget.classList.remove("over", "dropok"),
      ondrop: (e) => { e.preventDefault(); e.currentTarget.classList.remove("over", "dropok"); if (drag) { const d = drag; drag = null; if (d.type === "snd" && d.slot !== k) dropSound(st.songs[d.slot], d.k, st.songs[k], v5on(st.songs[k]) ? -1 : d.k); return; } const f = dragFrom; dragFrom = null; if (f != null && e.dataTransfer.types.includes(ROW)) move(f, i); } },
    h("span", { class: "n" }, i + 1), chDot(k), h("span", { class: "nm", "data-k": k }, s.name || slotLabel(k)), h("span", { class: "meta", "data-song": k }, rowMeta(s)),
    h("span", { class: "ctl" },
      h("button", { title: T("tipSlUp"), "aria-label": T("up"), onclick: (e) => { e.stopPropagation(); move(i, i - 1); } }, ic("up")),
      h("button", { title: T("tipSlDown"), "aria-label": T("down"), onclick: (e) => { e.stopPropagation(); move(i, i + 1); } }, ic("dn")),
      h("button", { title: T("tipSlRemove"), "aria-label": T("remove"), onclick: (e) => {
        e.stopPropagation(); slots.splice(i, 1);
        undo = { where: "set", text: T("setRemoved", { name: s.name || slotLabel(k) }), fn: () => { if (slots.length < LNP.SETMAX) slots.splice(Math.min(i, slots.length), 0, k); } };
        render(); } }, "X")));
  });
  return h("section", { class: "card" }, h("h2", {}, T("setlist"), hq("set.setlist", T("setlist")), h("span", { class: "sp" }), h("span", { class: "meta" }, `${slots.length}/${LNP.SETMAX}`)),
    undoBar("set"), slots.length ? h("ol", { class: "list", "data-hg": "1" }, items) : h("p", { class: "note" }, T("setEmpty")));
}
function libraryCard() {
  const items = st.songs.map((s, k) => h("li", { class: (k === cur ? "sel " : "") + (s.used ? "" : "empty"), onclick: () => { if (s.used) { cur = k; render(); showSong(); } },
    ...(s.used ? dropOn((d) => d && d.type === "snd" && d.slot !== k, (d) => dropSound(st.songs[d.slot], d.k, s, v5on(s) ? -1 : d.k)) : {}) },
    h("span", { class: "n" }, slotLabel(k)), chDot(k), h("span", { class: "nm", "data-k": s.bad ? null : k }, s.bad ? T("unreadable") : s.used ? s.name || slotLabel(k) : T("empty")),
    s.used ? h("span", { class: "meta" }, inSet(k) ? sy("●") : "") : null,
    h("span", { class: "ctl" + (s.used ? " add" : "") }, s.used
      ? h("button", { title: T("add") + ": " + T("tipAddSet"), "aria-label": T("add"), disabled: st.setobj.set.slot.length >= LNP.SETMAX,   /* (the unit takes a song twice too: lnp_song.c; RD-30: a short "+" that keeps the name visible; the button no longer sits over the name) */ onclick: (e) => { e.stopPropagation(); st.setobj.set.slot.push(k); render(); } }, "+", h("span", { class: "vh" }, " " + T("add")))
      : s.bad ? null : h("button", { title: T("tipNew1"), onclick: (e) => { e.stopPropagation(); newSong(k); } }, "+ " + T("newSong")))));
  const free = st.songs.findIndex((x) => !x.used && !x.bad);
  return h("section", { class: "card" }, h("h2", {}, T("library"), hq("set.library", T("library")), h("span", { class: "sp" }),
    h("button", { id: "bNew", class: "small", disabled: free < 0, title: free < 0 ? T("noEmpty") : T("tipNewSong") + " (" + slotLabel(free) + ")", onclick: () => newSong(free) }, "+ " + T("newSong")), hq("set.newsong", T("newSong"))),
    h("ul", { class: "list", "data-hg": "1" }, items));
}
// one column (a phone): the song is below the lists, so go to it
function showSong() { const c = $("song"); if (c && window.matchMedia("(max-width: 820px)").matches) c.scrollIntoView({ behavior: "smooth", block: "start" }); }
function newSong(k, from) {
  const s = from ? structuredClone(from) : emptySong(k);
  s.slot = k;
  if (!from) {
    Object.assign(s, { used: true, ver: LNP.VER, np: st.info ? st.info.pcount : 71, name: "", bpm: 120, root: 0, scale: 1, sig: 0, swing: 0 });
    // its sounds: the selected song's (as the FM-1 does when a song is saved as another one); none: no sound stored, so
    // the FM-1 keeps what its tracks have when the song loads, and SAVE there stores them
    const src = cur != null && st.songs[cur] && st.songs[cur].used ? st.songs[cur] : null;
    if (st.lay.v === 5) {                              // (2.0: its sounds and its drums: the selected song's, as it was; none: 16 empty places and the factory kit)
      s.v5 = src && src.v5 ? structuredClone(src.v5) : { pl: Array.from({ length: 16 }, emptyPlace), arp: Array.from({ length: 8 }, () => new Array(9).fill(0)), ...defaultDrums() };
      s.rec5 = new Uint8Array(SONG_LAY[5].size); s.np = src ? src.np : s.np; proj5(s);
    } else if (src) { s.snd = structuredClone(src.snd); s.pat = patInSong() ? structuredClone(src.pat) : src.pat.map(() => []); s.np = src.np; if (s.raw && src.raw) s.raw.set(src.raw.subarray(24, 24 + LNP.SND), 24); }
  }
  st.songs[k] = s;
  st.setobj.scn[k] = from ? structuredClone(st.setobj.scn[from.slot]) : st.setobj.scn[k].map((_, j) => defaultScene(j));
  if (!from && s.v5) { const so = cur != null && st.songs[cur] && st.songs[cur].used ? st.setobj.scn[cur][0] : null; if (so) Object.assign(st.setobj.scn[k][0], { dg: so.dg, drum: so.drum }); }   // (the drums' groove with the drums)
  cur = k; render(); showSong();
}
function songCard() {
  if (cur == null || !st.songs[cur] || !st.songs[cur].used) return h("section", { class: "card" }, h("p", { class: "empty-state" }, T("selectSong")));
  const s = st.songs[cur], k = cur;
  const f = (label, input, hid) => { const q = hid ? hq("set." + hid, label) : null; return h("label", { class: q ? "f hh" : "f" }, h("span", {}, label), q, input); };
  const num = (key, lo, hi) => h("input", { type: "number", min: lo, max: hi, value: s[key], oninput: (e) => { s[key] = +e.target.value; touched(); },
    onchange: (e) => { s[key] = Math.max(lo, Math.min(hi, Math.round(+e.target.value || lo))); render(); } });
  const empties = () => st.songs.map((x, i) => (x.used || x.bad ? null : i)).filter((i) => i != null);
  const dup = sel([[-1, T("duplicate")], ...empties().map((i) => [i, slotLabel(i)])], -1, (to) => { if (to >= 0) newSong(to, s); });
  dup.title = T("tipDup");
  const erase = h("button", { class: "small danger", title: T("tipErase"), onclick: () => {
    if (!confirm(T("eraseQ", { name: s.name }))) return;
    st.songs[k] = emptySong(k); erasedHere.add(k); st.setobj.set.slot = st.setobj.set.slot.filter((x) => x !== k); cur = st.setobj.set.slot[0] ?? null; render(); } }, T("erase"));
  const head = h("section", { class: "card" },
    h("h2", {}, `${T("song")} · ${slotLabel(k)}`, hq("set.song", T("song")), h("span", { class: "sp" }), dup, hq("set.dup", T("duplicate")), erase, hq("set.erase", T("erase"))),
    h("div", { class: "grid" },
      f(T("name"), h("input", { type: "text", maxLength: 12, value: s.name, placeholder: slotLabel(k), oninput: (e) => { s.name = cleanName(e.target.value, 12); touched(); }, onchange: (e) => { e.target.value = s.name; render(); } }), "name"),
      f(T("bpm"), num("bpm", 40, 240), "bpm"),
      f(T("key"), sel(NOTE.map((n, i) => [i, n]), s.root, (v) => { s.root = v; render(); }), "key"),
      f(T("scale"), sel(SCALE.map((n, i) => [i, n]), s.scale, (v) => { s.scale = v; render(); }), "scale"),
      f(T("sig"), sel(SIG.map((n, i) => [i, n]), s.sig, (v) => { s.sig = v; render(); }), "sig"),
      f(T("swing"), num("swing", 0, 100), "swing")),
    (() => { const n = (s.name || "").trim().toUpperCase(), j = n ? st.songs.findIndex((x, i) => i !== k && x.used && (x.name || "").trim().toUpperCase() === n) : -1;   // (QA Web C3: allowed, said softly)
      return j >= 0 ? h("p", { class: "note" }, T("dupName", { name: s.name.trim(), slot: slotLabel(j) })) : null; })());
  if (v5on(s)) return [head, soundsCard5(s), drumsCard5(s)];     // (2.0: sounds in places and the song's own drums; no parts, no tracks)
  return [head, noParts() ? null : partsCard(k), soundsCard(s)];   // (1.1: no parts, Jim 2026-12-11; the stored scenes kept as they are)
}
// (0.7) a song's sound 8..16, by reference: "9 FM6 #12" (a factory preset) or "10 USER 3 PADNAME"; null when empty
function refName(r, i) {
  if (!r || !r.kind) return null;
  if (r.kind === LNP.REF_FAC) return `${i + 1} ${(st.info && st.info.engines && engineLabel(st.info, r.a)) || "ENG " + r.a} #${r.b + 1}`;
  const u = users && users.recs && users.recs[r.a];
  return `${i + 1} ${uLabel(r.a)}${u && u.name ? " " + u.name : ""}`;
}
function soundName(s, i) {
  const d = s.snd[i];
  if (!d || d.kind === 0) return null;
  const eng = d.kind === 2 ? T("drums") : st.info && st.info.engines[d.engine] ? engineLabel(st.info, d.engine) : "ENG " + d.engine;
  return `${i + 1} ${d.name || eng}`;
}
// ------------------------------------------------------------- sounds ---
// A song has up to 7 sounds; its parts say which sound each track plays. A sound is made and edited with the FM-1 (or
// the emulator) as the instrument: it plays on one of its tracks while open (js/sound.js), and Done puts that track back
let sed = null;                                        // the sound open: {slot, k, d, t, se, desc, names, busy, snap}
let sedQ = Promise.resolve(), sedCache = null;         // (one change at a time on the wire; DESC / NAMES kept per device)
const sq = (f) => (sedQ = sedQ.then(async () => { while (busy) await new Promise((r) => setTimeout(r, 100)); return f(); }).catch((e) => { console.error(e); if (sed) sed.busy = false; sayErr(e); render(); }));
// (0.17) sound k of a song, 0..15: 0 none, 1 synth, 2 drums (8..16: a reference, synth while it names one)
const kindOf = (s, k) => (k < LNP.SND ? s.snd[k].kind : s.ref && s.ref[k - LNP.SND] && s.ref[k - LNP.SND].kind ? 1 : 0);
// (0.17, Core) a deleted sound: the part tracks that played it go silent, as SOUNDS > CLEAR does on the unit (an empty
// sound a track still points at: the firmware keeps what the track has, QA D2). The drums: left as they are
function silenceUses(slot, k) {
  for (const c of st.setobj.scn[slot]) if (c.used) for (let t = 0; t < 3; t++) if (c.snd[t] === k) c.snd[t] = LNP.NONE;
}
const usesOf = (slot, k) => (noParts()                                        // (1.1: one scene, its tracks)
  ? (kindOf(st.songs[slot], k) === 2 ? (st.setobj.scn[slot][0].drum ? [T("drums")] : []) : st.setobj.scn[slot][0].snd.map((x, t) => (x === k ? `T${t + 1}` : null)).filter(Boolean))
  : kindOf(st.songs[slot], k) === 2                // (the drums: every part with the drums on)
  ? st.setobj.scn[slot].flatMap((c, j) => (c.used && c.drum ? [`P${j + 1}`] : []))
  : st.setobj.scn[slot].flatMap((c, j) => (c.used ? c.snd.map((x, t) => (x === k ? `P${j + 1}·T${t + 1}` : null)).filter(Boolean) : [])));
const engName = (d) => (d.kind === 2 ? T("drums") : (st.info && engineLabel(st.info, d.engine) + (st.info.engines[d.engine] === "-" ? " " + T("retiredEng") : "")) || "ENG " + d.engine);
const blankSound = (kind) => { const p = new Array(LNP.UP_PMAX).fill(0); p[0] = 104; return { kind, engine: kind === 2 ? 12 : 0, preset: 0, user: 0, name: kind === 2 ? "DRUMS" : "", p }; };
function editorFor() {
  if (!sedCache || sedCache.dev !== dev) sedCache = { dev, se: new SoundEditor(dev.rq, st.info) };
  return sedCache.se;
}
// (2.6) a synth sound of a unit whose engines have values of their own past the eight (soundfile.js OWN)
const ownOn = (d) => d.kind === 1 && is26u(st.info);
async function soundMeta() {
  const d = sed.d, se = sed.se;
  sed.names = d.kind === 1 ? await se.presetNames(d.engine) : null;
  if (!GR) { try { GR = await import("./graphs.js" + new URL(import.meta.url).search); } catch (e) { console.warn("graphs.js:", e); } }
  sed.desc = await se.describe(d.kind === 2 ? st.info.nengines : d.engine, groupsFor(d.kind, st.info.pe0, AT_UI && st.info.board === 1, ownOn(d), !!st.info.vint).flatMap((g) => g[1]));
}
// (Jim: what opens must open in sight) the panel just opened, scrolled to when it is not on screen
const inView = (q) => requestAnimationFrame(() => { const e = document.querySelector(q); if (e) e.scrollIntoView({ block: "nearest", behavior: "smooth" }); });
function soundOpen(s, k, fresh = false, t = null) {
  if (!dev || !st.info) { sayK("soundNeedsDevice", null, "warn"); return; }
  sq(async () => {
    await soundClose1(); await placeStop();
    const d = s.snd[k];
    if (t == null) { const u = st.setobj.scn[s.slot].find((c) => c.used && c.snd.includes(k)); t = d.kind === 2 ? 3 : u ? u.snd.indexOf(k) : 0; }
    if (songToNp(s, st.info.pcount)) touched();          // (a song from before 0.6: its sounds to today's parameters, as the unit does)
    d.np = s.np || st.info.pcount;
    let back = null;
    if (!fresh && mixOnly() && d.kind === 1 && s.slot !== "U") {   // (a USER opened in place holds its own values) (B3: the unit's real sound under the song's mix, not zeros)
      const r = await realSoundP(s, k);
      if (r) { back = { p: d.p.slice(), engine: d.engine, shown: r.engine }; d.engine = r.engine; d.p = r.p; }
    }
    sed = { slot: s.slot, k, d, t, se: editorFor(), busy: true, snap: structuredClone(d), back };
    render(); window.scrollTo(0, 0); inView("#sounds .sed");   // (RD-38: the editor is its own view: from the top, its header in sight)
    try { await sed.se.open(d, t, fresh); await soundMeta(); if (fresh) { if (d.kind === 1) d.name = cleanName(sed.names.list[d.preset] || "", 8); sed.snap = structuredClone(d); }
      else if (s.slot === "U") sed.snap = structuredClone(d); }   // (RD-24: opening fills some defaults (p19/p20/p46 0 -> 1): the original to compare with is what the editor holds once open)
    catch (e) { const x = sed; sed = null; if (fresh) Object.assign(d, blankSound(0), { kind: 0, name: "" }); try { await x.se.close(); } catch {} throw e; }
    sed.busy = false; say(""); render();
  });
}
// (QA QW-28-10) the version of A and B that is not shown, when it holds changes that are nowhere else: its letter, or ""
const abSound = (d) => JSON.stringify([d.engine, d.p]);
const abLost = (x) => (!!x && !!x.ab && ![x.d, x.snap, x.ab.was].some((o) => o && abSound(o) === abSound(x.ab.other)) ? (x.ab.on === "A" ? "B" : "A") : "");
async function soundClose1() {
  patStop(); if (!sed) return; const x = sed; sed = null;
  // (QA Web QW-D3) what was shown only (the preset's values under the song's mix) goes back as the song had it: the song keeps
  // only the mix, so its record does not change by opening and closing (units 1.1-1.4 store the rest, unused)
  if (x.back) { for (let i = 0; i < x.d.p.length; i++) if (!songKeeps(i, x.d.p)) x.d.p[i] = x.back.p[i] ?? 0; if (x.d.engine === x.back.shown) x.d.engine = x.back.engine; x.d.p.length = Math.min(x.d.p.length, OWN.ID0); }
  try { await x.se.close(); } catch (e) { console.error(e); }
}   // (a lost device: nothing to put back)
// (1.1, Core 7a6c4b8 / 0f67c4e, Jim C) a song keeps of a sound of its own only its level and pan (the arp too on MODE PAT):
// the rest is its preset's or USER sound's as they are now (lnp_parts.c lnp_song_prm). Units before 1.1 keep it all
const AM_PAT = 15;
const noParts = () => mixOnly();                       // (the same firmware: 1.1 has no parts and keeps only the mix)
const mixOnly = () => !!(dev && ((dev.id && dev.id.version >= 567000 && dev.id.version <= 567999) || (st.info && ((st.info.engines || []).includes("-") || st.info.songVer >= 3))));   // (1.4: songs of 784 B, songVer 3)   // (the emulator: no identity; 1.1's retired engines say it)
const songKeeps = (i, p) => i === 0 || i === 39 || i === 40 || (i >= 17 && i <= 24 && p[17] === AM_PAT);
const lostEdits = (x) => x.d.kind === 1 && ((!!x.edited && [...x.edited].some((i) => !songKeeps(i, x.d.p)))
  || (!x.d.user && x.snap && x.d.name !== x.snap.name));   // (Jim 2026-12-13: a factory sound renamed is no longer the factory's: saved as USER)
const soundClose = () => sq(async () => {
  const x = sed;
  if (x && x.slot === "U") { if (!(await uEditSave(x))) { x.closing = false; return; } await soundClose1(); uSong = null; render(); return; }
  if (abLost(x) && !confirm(T("abLeave", { v: abLost(x), name: x.d.name || T("tabSounds") }))) { x.closing = false; return; }
  if (x && mixOnly() && lostEdits(x)) {
    const d = x.d, s = st.songs[x.slot];
    // (Jim 2026-12-13: edited again, it made a second USER sound) a sound the song already plays from a USER place: that
    // place takes the changes (every song that plays it hears them); Cancel: the question for a new one, as before
    const mine = d.user && users && users.recs && users.recs[d.user - 1];
    if (mine && confirm(T("userUpdQ", { u: uLabel(d.user - 1), name: mine.name }))) {
      const i = await songSoundToUser(s, x.k, d.user - 1, true);
      if (i == null) return;
    } else if (confirm(T("mixOnlyQ"))) {
      const i = await songSoundToUser(s, x.k);
      if (i != null) { d.user = i + 1; const r = users && users.recs[i]; if (r && r.name) d.name = cleanName(r.name, 8); touched(); }
      else return;                                       // (no USER written: the sound stays open)
    } else {                                             // (what the song would drop anyway: the preset's values back, its mix kept)
      const keep = d.p.slice();
      try { await x.se.preset(d, d.engine, d.preset); } catch (e) { console.error(e); }
      d.p = d.p.map((v, i) => (songKeeps(i, keep) ? keep[i] : v));
      touched();
    }
  }
  await soundClose1(); render();
});
// (0.17, Jim: the sketch approved 2026-12-13) drag and drop: from a catalog to a place on the unit, and between places.
// One thing dragged at a time (drag); a target says what it takes (ok) and what a drop does (act). Files from the
// computer (.lnpsound) can be dropped too. The buttons stay (a phone cannot drag)
let drag = null;                                       // {type: "snd", slot, k} | {type: "pick", x} | {type: "fmv", i} | {type: "juno", i}
const dragSrc = (data) => ({ draggable: true,
  ondragstart: (e) => { drag = data; e.stopPropagation(); e.dataTransfer.setData("text/plain", "livenperf"); e.dataTransfer.effectAllowed = "copyMove"; e.currentTarget.classList.add("drag"); },
  ondragend: (e) => { drag = null; e.currentTarget.classList.remove("drag"); document.querySelectorAll(".dropok").forEach((x) => x.classList.remove("dropok")); } });
const hasFiles = (e) => [...(e.dataTransfer.types || [])].includes("Files");
const dropOn = (ok, act) => ({
  ondragover: (e) => { if (!ok(drag, hasFiles(e))) return; e.preventDefault(); e.stopPropagation(); e.dataTransfer.dropEffect = "copy"; e.currentTarget.classList.add("dropok"); },
  ondragleave: (e) => e.currentTarget.classList.remove("dropok"),
  ondrop: (e) => {
    const f = e.dataTransfer.files && e.dataTransfer.files.length ? e.dataTransfer.files[0] : null;
    if (!ok(drag, !!f)) return;
    e.preventDefault(); e.stopPropagation(); e.currentTarget.classList.remove("dropok");
    const d = drag; drag = null; act(d, f, e);
  } });
// a song's place as something to put elsewhere: {own: lnp_snd_t} | {ref: lnp_ref_t} | null (empty)
const placeOf = (s, k) => (k < LNP.SND ? (s.snd[k].kind ? { own: s.snd[k] } : null) : s.ref && s.ref[k - LNP.SND].kind ? { ref: s.ref[k - LNP.SND] } : null);
// place ka of song a into place kb of song b (swap: the two change places, same kind of place only)
// (Jim 2026-12-13) inside one song a drop MOVES the sound: its place empties and the tracks that played it follow it
// (Ctrl/Cmd: a copy); onto another song it is a copy
function moveDone(s, ka, kb) {
  for (const c of st.setobj.scn[s.slot]) if (c.used) for (let t = 0; t < 3; t++) if (c.snd[t] === ka) c.snd[t] = kb;
  if (ka < LNP.SND) { s.snd[ka] = Object.assign(blankSound(0), { kind: 0, name: "", p: new Array(LNP.UP_PMAX).fill(0) }); s.pat[ka] = []; if (s.raw) s.raw[24 + ka] = 0; }
  else s.ref[ka - LNP.SND] = { kind: 0, a: 0, b: 0 };
}
function dropSound(a, ka, b, kb, swap = false, copy = false) {
  if (v5on(a) || v5on(b)) { if (v5on(a) && v5on(b)) dropSound5(a, ka, b, kb, swap, copy); return; }
  if (a === b && ka === kb) return;
  const src = placeOf(a, ka), refsB = b.ver === LNP.VER && b.ref, nm = b.name || slotLabel(b.slot);
  if (!src) return;
  if (kb >= LNP.SND && !refsB) { sayK("dndNoRef", null, "warn"); return; }
  if (sed && ((sed.slot === b.slot && sed.k === kb) || (swap && sed.slot === a.slot && sed.k === ka))) { sayK("closeSoundFirst", null, "warn"); return; }
  if (src.own && src.own.kind === 2) {
    if (kb >= LNP.SND) { sayK("dndDrumsRef", null, "warn"); return; }
    if (b.snd.some((x, i) => x.kind === 2 && i !== kb && !(a === b && i === ka && swap))) { sayK("dndDrumsHas", { name: nm }, "warn"); return; }
  }
  const sameKind = (ka < LNP.SND) === (kb < LNP.SND);
  if (swap && sameKind) {
    if (st.info) { songToNp(a, st.info.pcount); songToNp(b, st.info.pcount); }
    if (a.np !== b.np) { sayK("dndNp", null, "warn"); return; }
    if (ka < LNP.SND) {
      const x = a.snd[ka], y = b.snd[kb], px = a.pat[ka], py = b.pat[kb], fx_ = prefOf(a, ka), fy = prefOf(b, kb);
      a.snd[ka] = y; b.snd[kb] = x; a.pat[ka] = py; b.pat[kb] = px;
      if (a.raw) a.raw[24 + ka] = fy; if (b.raw) b.raw[24 + kb] = fx_;
    } else { const x = a.ref[ka - LNP.SND]; a.ref[ka - LNP.SND] = b.ref[kb - LNP.SND]; b.ref[kb - LNP.SND] = x; }
    a.used = b.used = true; touched(); render(); sayK("dndSwapped", { a: ka + 1, b: kb + 1 }, "ok"); return;
  }
  if (placeOf(b, kb) && !confirm(T("dndReplaceQ", { n: kb + 1, name: nm }))) return;
  let asRef = false;
  if (ka < LNP.SND && kb < LNP.SND) {                  // (a whole own sound: as it is, its pattern too)
    if (st.info) { songToNp(a, st.info.pcount); songToNp(b, st.info.pcount); }
    if (a.np !== b.np) { sayK("dndNp", null, "warn"); return; }
    b.snd[kb] = structuredClone(src.own); b.pat[kb] = (a.pat[ka] || []).slice(); if (b.raw) b.raw[24 + kb] = prefOf(a, ka);
  } else if (ka >= LNP.SND && kb >= LNP.SND) {
    b.ref[kb - LNP.SND] = { ...src.ref };
  } else if (kb >= LNP.SND) {                          // (own -> 8..16: what it plays, by reference; its own edits stay where they were)
    const d = src.own;
    b.ref[kb - LNP.SND] = d.user ? { kind: LNP.REF_USR, a: d.user - 1, b: 0 } : { kind: LNP.REF_FAC, a: d.engine, b: d.preset };
    if (!d.user) asRef = true;
  } else {                                             // (8..16 -> own: as Change does)
    const r = src.ref;
    const was = b.snd[kb];
    const lv = r.kind === LNP.REF_FAC ? facLive(r.a, r.b) : null;   // (a retired engine's preset: the sound the unit plays now)
    pickTake(b, kb, r.kind === LNP.REF_USR ? { user: r.a } : lv ? { e: lv.e, p: lv.p, name: lv.name || facName(lv.e, lv.p) || "" } : { e: r.a, p: r.b, name: facName(r.a, r.b) || "" }, false);
    if (a === b && !copy && b.snd[kb] !== was && b.snd[kb].kind) { moveDone(b, ka, kb); render(); sayK("dndMoved", { a: ka + 1, b: kb + 1 }, "ok"); }
    return;
  }
  const move = a === b && !copy && !asRef;
  if (move) moveDone(b, ka, kb);
  b.used = true; touched(); render();
  if (move) { sayK("dndMoved", { a: ka + 1, b: kb + 1 }, "ok"); return; }
  say(T("dndCopied", { a: ka + 1, b: kb + 1, name: nm }) + (asRef ? " " + T("dndAsRef") : ""), asRef ? "warn" : "ok");
}
// (0.17, Jim 2026-12-13) all 16 of a song's sounds: 1..7 its own (edited here, the song keeps them; since 1.1 only their
// mix and arp), 8..16 a factory preset or a USER sound as it is (lnp_ref_t {kind, a, b}: FAC a engine, b preset; USR a
// slot). Any of them is chosen or changed from PRESETS / USER (Choose...), with an engine filter and a search
let pick = null;                                       // {slot, k, eng: "all" | "user" | engine, q}
let pnames = null;                                     // {dev, map: engine -> [names], want: Set} (NAMES, per device)
const pnOf = () => (pnames && pnames.dev === dev ? pnames : (pnames = { dev, map: new Map(), want: new Set() }));
function wantNames(engs) {                             // (asked once, one at a time with the sound editor's own traffic)
  if (!dev || !st.info) return;
  const pn = pnOf(), need = [...new Set(engs)].filter((e) => !pn.map.has(e) && !pn.want.has(e));
  if (!need.length) return;
  need.forEach((e) => pn.want.add(e));
  sq(async () => {
    for (const e of need) { try { pn.map.set(e, ((await editorFor().presetNames(e)).list || []).slice()); } catch (x) { console.error(x); pn.map.set(e, []); } }
    if (pnames === pn) render();
  });
}
const facName = (e, p) => { const l = pnOf().map.get(e); return l && l[p] ? l[p] : null; };
async function facNameNow(e, p) {                      // (Elite B12) the same, its engine's names asked first if not here yet
  const pn = pnOf();
  if (dev && st.info && !pn.map.has(e)) { try { pn.map.set(e, ((await editorFor().presetNames(e)).list || []).slice()); } catch (x) { console.error(x); } }
  return facName(e, p);
}
// (1.1, lnp_parts.c lnp_fac_live) a factory sound of a retired engine as the unit plays it now: TRIO's are CHIP's from 8 on
// (CHIP_TRIO0, LOFI's 8), DIGITAL's and GRAIN's the nearest sound of another engine, by name. -> {e, p, name?} | null
const NEAR_DIG = [["TINE", "STAGE EP"], ["FM6", "TINE EP"], ["TINE", "REED EP"], ["CLAV", "FUNK CLAV"], ["TINE", "BELL EP"], ["TINE", "SUITCASE"],
  ["FM6", "GLASS BELL"], ["FM6", "GLASS BELL"], ["PHYS", "MODAL BAR"], ["PHYS", "THUMB PNO"], ["FM6", "GLASS BELL"], ["FM6", "SOFT PAD"],
  ["FM6", "ROUND BASS"], ["PHYS", "STEEL PAN"], ["PHYS", "VIBRA BAR"], ["FM6", "GLASS BELL"], ["FM6", "WOOD BARS"], ["PHYS", "PHYS HARP"],
  ["PHYS", "PLUCK BASS"], ["PHYS", "CHIMES"], ["FM6", "NYLON PICK"], ["FM6", "TINE EP"]];
const NEAR_GRN = [["SAMPLE", "LOFI KEYS"], ["PHYS", "VIBRA BAR"], ["SAMPLE", "LOFI FLUTE"], ["STRINGS", "BIG STRING"], ["DCO", "DCO PAD"],
  ["PHYS", "TANPURA"], ["SAMPLE", "GRAND PNO"], ["SAMPLE", "HORN STAB"]];
const NEAR = { DIGITAL: NEAR_DIG, GRAIN: NEAR_GRN, CHIP: NEAR_CHIP, OPS4: NEAR_OPS4, WAVE: NEAR_WAVE };   // (the last two 2.7's, soundfile.js)
// (QW-26-14) on 2.6 the combos among J-B3's presets (2.5's WHEEL 9..15) are J-FISA's first seven: same: nothing was retired
function facLive(e, p) {
  if (st.info && is26u(st.info) && st.info.engines[e] === "J-B3" && p >= 9 && p <= 15 && engineAt(st.info, "J-FISA") >= 0) return { e: engineAt(st.info, "J-FISA"), p: p - 9, same: true };
  if (!st.info || st.info.engines[e] !== "-") return null;
  const old = RETIRED[e], at = (n) => engineAt(st.info, n);
  if (old === "TRIO" && at("CHIP") >= 0) return { e: at("CHIP"), p: p + 8 };
  const l0 = NEAR[old === "TRIO" ? "CHIP" : old] || [], q = old === "TRIO" ? (p < 14 ? p + 8 : 22) : p, m = l0[q] || (l0 === NEAR_CHIP || l0 === NEAR_OPS4 || l0 === NEAR_WAVE ? l0[l0.length - 1] : null);
  if (!m || at(m[0]) < 0) return null;
  const e2 = at(m[0]), l = pnOf().map.get(e2), p2 = l ? l.indexOf(m[1]) : -1;
  return { e: e2, p: p2 >= 0 ? p2 : 0, name: m[1] };
}
// (the same, that engine's names asked first: until they are here its number is not known)
async function facReady(e, p) { const lv = facLive(e, p); if (lv && lv.name) await facNameNow(lv.e, 0); }
// (2.7) a USER sound as the unit plays it when its engine is retired: {engine, preset, p: null, warn}; null: as it is
async function goneSound(e) {
  const u = userNow(st.info, e); if (!u) return null;
  const engine = engineAt(st.info, u.eng); await facNameNow(engine, 0);
  return { engine, preset: Math.max(0, (pnOf().map.get(engine) || []).indexOf(u.name)), p: null, warn: T("uGoneHear", { e: engineLabel(st.info, e), as: `${u.eng} ${u.name}` }) };
}
const goneU = (r) => { const u = r && !r.newer && userNow(st.info, r.engine); if (u) sayK(RETIRED[r.engine] === "WAVE" ? "uGoneEditW" : "uGoneEdit", { name: r.name, e: engineLabel(st.info, r.engine), as: `${u.eng} ${u.name}` }, "warn"); return !!u; };
// ... asked before such sounds are written to the unit: the question first, the list last and short (a native box: QW-26-23)
// (after 2.7: WAVE left too, and its presets are not converted: no other engine has its tables)
const goneUQ = (l) => T(l.every((x) => x.engine === "WAVE") ? "uGoneQW" : l.some((x) => x.engine === "WAVE") ? "uGoneQ2" : "uGoneQ", { list: l.slice(0, 3).map((x) => `${uLabel(x.slot)} ${x.name} (${x.engine})`).join(", ") + (l.length > 3 ? " " + T("goneMore", { n: l.length - 3 }) : "") });
// a reference's {name, eng, src}
// (0.21.7, Jim: "I can't tell a factory preset from a USER sound") where a place's sound comes from, as a badge
function origBadge(d, ref = false) {
  const b = (cls, txt, tip) => h("span", { class: "orig " + cls, title: tip }, txt);
  if (ref) {
    if (d.kind === LNP.REF_USR) return b("user", "USER " + uLabel(d.a), T("origUserT"));
    const lv = facLive(d.a, d.b);
    return b("fac", T("origFac"), T("origFacT", { name: lv ? lv.name || facName(lv.e, lv.p) || "" : facName(d.a, d.b) || `#${d.b + 1}` }));
  }
  if (d.kind === 2) return b("kit", T("origKit"), "");
  if (d.user) return b("user", "USER " + uLabel(d.user - 1), T("origUserT"));
  const pn = facName(d.engine, d.preset) || "";
  return mixOnly() ? b("fac", T("origFac") + (pn ? " · " + pn : ""), T("origFacT", { name: pn || `#${d.preset + 1}` })) : b("own", T("origOwn") + (pn ? " · " + pn : ""), T("origOwnT", { name: pn || `#${d.preset + 1}` }));
}
// (1.4.1) a song keeps no names of its own sounds: a place 1-7 without one is named as its USER sound or preset is now
function sndName(d) {
  if (d.kind !== 1 || !st.info) return d.name || engName(d);
  // (QW-N2) 1.4.1 keeps no name of its own for sounds 1-7: shown is the preset's or USER sound's, which is what it plays
  if (d.name && !mixOnly()) return d.name;
  return refInfo(d.user ? { kind: LNP.REF_USR, a: d.user - 1, b: 0 } : { kind: LNP.REF_FAC, a: d.engine, b: d.preset }).name || d.name || engName(d);
}
function refInfo(r) {
  if (r.kind === LNP.REF_FAC) {
    const lv = facLive(r.a, r.b);
    if (lv && lv.same && !facName(lv.e, lv.p)) wantNames([lv.e]);
    if (lv) return { name: lv.name || facName(lv.e, lv.p) || `#${lv.p + 1}`, eng: engineLabel(st.info, lv.e), src: lv.same ? T("srcPreset") : T("srcWas", { e: engineLabel(st.info, r.a), n: r.b + 1 }) };
    if (!facName(r.a, r.b)) wantNames([r.a]);          // (Elite: "#1" where the preset's name goes: its engine's names asked)
    return { name: facName(r.a, r.b) || `#${r.b + 1}`, eng: (st.info && engineLabel(st.info, r.a)) || "ENG " + r.a, src: T("srcPreset") };
  }
  const u = users && users.recs && users.recs[r.a];
  return { name: u ? u.name : users && users.recs ? `${uLabel(r.a)} ${T("empty")}` : uLabel(r.a), eng: u && st.info ? uEngine(u) : "", src: uLabel(r.a) };
}
// (0.18, Jim: "no hay cómo escucharlos en el editor") a place heard on the unit without sending anything: a borrowed
// track (the one that plays it, else T1) takes it as the unit would play it (its preset, its USER sound; since 1.1 an
// own sound is its preset or USER with the song's level and pan), and Stop / leaving the song gives the track back
let hs = null;                                         // {se, t, slot, k}
async function placeStop() { if (!hs) return; const x = hs; hs = null; try { await x.se.close(); } catch (e) { console.error(e); } say(""); }
function placeSound(s, k) {                            // -> {engine, preset, p | null} as the unit plays place k
  const np = st.info.pcount, own = k < LNP.SND ? s.snd[k] : null, r = own ? null : s.ref[k - LNP.SND];
  const user = (i) => { const u = users && users.recs && users.recs[i]; return u && !u.newer ? { engine: u.engine, preset: 0, p: mapByCount(u.p, u.np, np) } : null; };
  const fac = (e, p) => { const lv = facLive(e, p); return { engine: lv ? lv.e : e, preset: lv ? lv.p : p, p: null }; };
  if (r) return r.kind === LNP.REF_USR ? user(r.a) : fac(r.a, r.b);
  if (own.user) { const u = user(own.user - 1); if (u) { u.p[0] = own.p[0]; u.p[39] = own.p[39]; u.p[40] = 0; } return u; }
  if (mixOnly() || st.info.engines[own.engine] === "-") { const f = fac(own.engine, own.preset); f.mix = [own.p[0], own.p[39]]; return f; }
  songToNp(s, np);
  return { engine: own.engine, preset: own.preset, p: own.p.slice() };
}
function placeHear(s, k) {
  if (sed) { sayK("closeSoundFirst", null, "warn"); return; }
  sq(async () => {
    const d = placeSound(s, k);
    if (!d) { sayK("dndNoUser", { u: uLabel(k < LNP.SND ? s.snd[k].user - 1 : s.ref[k - LNP.SND].a) }, "warn"); return; }
    const u = usesOf(s.slot, k).find((x) => /^T\d$/.test(x)), t = u ? +u[1] - 1 : 0;
    if (hs && hs.t !== t) await placeStop();
    if (!hs) { const se = new SoundEditor(dev.rq, st.info); await se.borrow(t); hs = { se, t }; }
    if (d.p) await hs.se.hear({ kind: 1, engine: d.engine, preset: d.preset, np: st.info.pcount, p: d.p }, null, true);
    else {
      await hs.se.ask(CMD.PRESET, [d.engine, d.preset], 1500);
      if (d.mix) { await hs.se.param(0, d.mix[0]); await hs.se.param(39, d.mix[1]); }
    }
    await hs.se.param(40, 0);     // (Jim 2026-12-13: a track a part leaves silent is MUTE on the unit; heard, it plays; Done / Stop put it back)
    hs.slot = s.slot; hs.k = k;
    const nm = k < LNP.SND ? sndName(s.snd[k]) : refInfo(s.ref[k - LNP.SND]).name;
    sayK("fm6Hear", { name: `${k + 1} ${nm}`, t: t + 1 }, "ok"); render();
  });
}
// (Jim 2026-12-13: "¿cómo voy a poder elegir?") any sound of the picker heard on the unit before it is chosen: on the track
// that plays the place it is for (else T1), as a place's Hear; nothing is written
const pickKey = (x) => (x.user != null ? "u" + x.user : `f${x.e}:${x.p}`);
function pickHear(s, x) {
  if (sed) { sayK("closeSoundFirst", null, "warn"); return; }
  sq(async () => {
    const np = st.info.pcount;
    let d;
    if (x.user != null) { const u = users && users.recs && users.recs[x.user]; if (!u) { sayK("dndNoUser", { u: uLabel(x.user) }, "warn"); return; } if (newerU(u)) return; d = { engine: u.engine, preset: 0, p: mapByCount(u.p, u.np, np) }; d.p[40] = 0; const g = await goneSound(u.engine); if (g) d = g; }
    else d = { engine: x.e, preset: x.p, p: null };
    const u = pick && pick.k != null && !v5on(s) ? usesOf(s.slot, pick.k).find((y) => /^T\d$/.test(y)) : null, t = u ? +u[1] - 1 : 0;
    if (hs && hs.t !== t) await placeStop();
    if (!hs) { const se = new SoundEditor(dev.rq, st.info); await se.borrow(t); hs = { se, t }; }
    if (d.p) await hs.se.hear({ kind: 1, engine: d.engine, preset: d.preset, np, p: d.p }, null, true);
    else await hs.se.ask(CMD.PRESET, [d.engine, d.preset], 1500);
    await hs.se.param(40, 0);     // (the track may be a silent one: MUTE)
    hs.slot = "pick"; hs.k = pickKey(x);
    if (d.warn) say(T("v5Hearing", { name: x.name }) + " " + d.warn, "warn"); else if (v5on(s)) sayK("v5Hearing", { name: x.name }, "ok"); else sayK("fm6Hear", { name: x.name, t: t + 1 }, "ok");
    render();
  });
}
// (0.21.8, Jim: "the USER sounds screen, I can't hear them") a USER sound of the Library or a Community sound heard on
// track 1, as Hear elsewhere: nothing is written, Stop / leaving the tab puts the track back
function libHear(tag, key, get) {
  if (tab === "sounds" && !kbOpen) { kbOpen = true; render(); }
  if (sed) { sayK("closeSoundFirst", null, "warn"); return; }
  if (!dev) { sayK("soundNeedsDevice", null, "warn"); return; }
  sq(async () => {
    let d = await get();
    if (!d) return;
    const g = d.p ? await goneSound(d.engine) : null; if (g) d = { ...d, ...g };
    if (hs && hs.t !== 0) await placeStop();
    if (!hs) { const se = new SoundEditor(dev.rq, st.info); await se.borrow(0); hs = { se, t: 0 }; }
    if (d.p) await hs.se.hear({ kind: 1, engine: d.engine, preset: 0, np: st.info.pcount, p: d.p }, null, true);
    else await hs.se.ask(CMD.PRESET, [d.engine, d.preset], 1500);      // (0.22: a factory preset of the Sounds tab)
    if (d.voice) { await wait(120); await hs.se.audition(d.voice, d.engine, false); }   // (2.7: its own J-DX7 voice, on the track only: after the one of its place)
    await hs.se.param(40, 0);
    hs.slot = tag; hs.k = key;
    if (d.warn) say(T("fm6Hear", { name: d.name, t: 1 }) + " " + d.warn, "warn"); else sayK("fm6Hear", { name: d.name, t: 1 }, "ok");
    render();
  });
}
// (0.21.9, Jim: "an arrow to move quickly between sounds") a list's sounds in the order shown (its filters applied), heard
// one after another with ↑ / ↓ (or the ▲ ▼ buttons): each list registers what it shows at every render. At the ends:
// nothing. Reusable for the coming Sound Browser (UX Expert): register(tag, keys, hear) and browseStep(dir)
const browsers = new Map();                             // tag -> {keys: [key...], hear(key)}
const browseReg = (tag, keys, hear, use = null) => { browsers.set(tag, { keys, hear, use }); };
const hearingTag = (tag) => (hs && hs.slot === tag ? hs.k : undefined);
function browseTag() {
  if (hs && browsers.has(hs.slot)) return hs.slot;
  return tab === "sounds" ? (sb.orig === "com" ? "sbc" : "snd") : tab === "users" ? "lib" : tab === "community" ? "cm" : tab === "set" && pick ? "pick" : null;
}
function browseStep(dir, tag = browseTag()) {
  const b = tag && browsers.get(tag);
  if (!b || !b.keys.length || busy) return false;
  const i = b.keys.indexOf(hearingTag(tag)), j = i < 0 ? (dir > 0 ? 0 : b.keys.length - 1) : i + dir;
  if (j < 0 || j >= b.keys.length) return true;          // (at an end: nothing)
  b.hear(b.keys[j]);
  return true;
}
const browseBtns = (tag) => (dev && st.info ? h("span", { class: "brw" },
  hp(h("button", { class: "small", title: T("tipBrwUp"), "aria-label": T("tipBrwUp"), onclick: () => browseStep(-1, tag) }, ic("up")), "snd.brwUp"),
  hp(h("button", { class: "small", title: T("tipBrwDn"), "aria-label": T("tipBrwDn"), onclick: () => browseStep(1, tag) }, ic("dn")), "snd.brwDn")) : null);
window.addEventListener("keydown", (e) => {
  if (e.key === "Escape") { const m = $("msg"); if (m && !m.hidden && !document.querySelector(".hlp-pop:not([hidden])")) { clearTimeout(sayTimer); m.onclick ? m.onclick() : (m.hidden = true); } }   // (QW-31-T02)
  if (undo && undo.ok && !undo.ok()) undo = null;
  if ((e.key === "z" || e.key === "Z") && (e.ctrlKey || e.metaKey) && !e.shiftKey && !sed && undo && undo.where === "drop") {   // (RD-25: Ctrl+Z undoes the last drop; a text field keeps its own)
    const tn = e.target && e.target.tagName;
    if (tn !== "INPUT" && tn !== "TEXTAREA" && tn !== "SELECT") { e.preventDefault(); const u = undo; undo = null; u.fn(); touched(); render(); return; }
  }
  if ((e.key !== "ArrowDown" && e.key !== "ArrowUp" && e.key !== "Enter") || e.altKey || e.ctrlKey || e.metaKey || sed) return;
  const el = document.activeElement, tn = el && el.tagName;
  if (e.key === "Enter") {                               // (0.22, UX Expert: Enter uses the row being heard)
    if (tn === "BUTTON" || tn === "INPUT" || tn === "SELECT" || tn === "TEXTAREA" || tn === "A") return;
    const tag = browseTag(), b = tag && browsers.get(tag), k = hearingTag(tag);
    if (b && b.use && k !== undefined && !busy) { e.preventDefault(); b.use(k); }
    return;
  }
  if (tn === "TEXTAREA" || tn === "SELECT" || (tn === "INPUT" && el.type !== "search" && el.type !== "checkbox") || (el && el.getAttribute && el.getAttribute("role") === "slider")) return;
  if (browseStep(e.key === "ArrowDown" ? 1 : -1)) e.preventDefault();
});
// (QA 0.22/0.24) any other button stops what is heard first: the track goes back and the row no longer says "♪ playing"
document.addEventListener("click", (e) => {
  const b = e.target && e.target.closest && e.target.closest("button");
  if (!hs || !b || b.classList.contains("hear") || b.closest(".brw")) return;
  sq(async () => { await placeStop(); render(); });
}, true);
// the row heard: in sight after each render
function hearInView() {
  const el = hs && document.querySelector(`[data-hk="${hs.slot}:${hs.k}"]`);
  if (el) el.scrollIntoView({ block: "nearest" });
}
const libHearBtn = (tag, key, get) => (dev && st.info ? hp(h("button", { class: "small hear", disabled: busy, title: T("tipPickHear"),
  onclick: () => (hs && hs.slot === tag && hs.k === key ? sq(async () => { await placeStop(); render(); }) : libHear(tag, key, get)) },
  hs && hs.slot === tag && hs.k === key ? "♪ " + T("fm6Hearing") : T("fm6HearBtn")), "snd.hear") : null);
const pickHearBtn = (s, x) => (dev && st.info ? hp(h("button", { class: "small hear", disabled: busy, title: T("tipPickHear"),
  onclick: () => (hs && hs.slot === "pick" && hs.k === pickKey(x) ? sq(async () => { await placeStop(); render(); }) : pickHear(s, x)) },
  hs && hs.slot === "pick" && hs.k === pickKey(x) ? "♪ " + T("fm6Hearing") : T("fm6HearBtn")), "snd.hear") : null);
const hearBtn = (s, k) => (dev && st.info ? hp(h("button", { class: "small hear", title: T("tipPlaceHear"), disabled: busy,
  onclick: () => (hs && hs.slot === s.slot && hs.k === k ? sq(async () => { await placeStop(); render(); }) : placeHear(s, k)) },
  hs && hs.slot === s.slot && hs.k === k ? "♪ " + T("fm6Hearing") : T("fm6HearBtn")), "snd.hear") : null);
function soundsCard(s) {
  if (v5on(s)) return soundsCard5(s);
  const own = s.snd.map((d, k) => [d, k]), refs = s.ver === LNP.VER && s.ref ? s.ref : null;
  const free = s.snd.findIndex((d) => !d.kind), hasDrums = s.snd.some((d) => d.kind === 2);
  if (refs) wantNames(refs.filter((r) => r.kind === LNP.REF_FAC).flatMap((r) => { const old = st.info && st.info.engines[r.a] === "-" && RETIRED[r.a]; return old === "TRIO" && engineAt(st.info, "CHIP") >= 0 ? [engineAt(st.info, "CHIP")] : old ? ["FM6", "TINE", "CLAV", "PHYS", "SAMPLE", "STRINGS", "DCO", "ANALOG", "SUPERSAW", "NOISE", "REED"].map((n) => engineAt(st.info, n)).filter((i) => i >= 0) : [r.a]; }));
  if (refs && refs.some((r) => r.kind === LNP.REF_USR) && dev && !users && !busy) readUsers();
  if (mixOnly()) wantNames(s.snd.filter((d) => d.kind === 1 && !d.user).map((d) => d.engine));
  if (s.snd.some((d) => d.kind === 1 && d.user && !d.name) && dev && !users && !busy) readUsers();   // (1.4.1: their names)   // (the FACTORY badge names the preset)
  const useText = (k) => { const u = usesOf(s.slot, k); return u.length ? T("usedBy", { list: u.join(" ") }) : T(noParts() ? "notPlayed" : "notUsed"); };
  const chooseBtn = (k, has) => h("button", { class: "small", disabled: !dev || !st.info, title: dev ? T("tipChooseSnd") : T("soundNeedsDevice"),
    onclick: () => { pick = { slot: s.slot, k, eng: pick ? pick.eng : "all", kind: pick ? pick.kind : "all", orig: pick ? pick.orig : "all", q: "" }; render(); inView("#sounds tr.under .spick"); } }, T(has ? "changeSnd" : "chooseSnd"));
  const isPick = (k) => pick && pick.slot === s.slot && pick.k === k;
  const placeOk = (k) => (d, file) => file ? k < LNP.SND : !!d && (d.type === "pick" || (d.type === "snd" && !(d.slot === s.slot && d.k === k)));
  const placeAct = (k) => (d, file, e) => {
    if (file) { importToSong(s, file); return; }
    if (d.type === "pick") { pickTake(s, k, d.x, true); return; }
    dropSound(st.songs[d.slot], d.k, s, k, e.altKey, e.ctrlKey || e.metaKey);
  };
  const rows = own.map(([d, k]) => {
    const open = sed && sed.slot === s.slot && sed.k === k;
    if (!d.kind) return h("tr", { class: "empty" + (isPick(k) ? " sel" : ""), ...dropOn(placeOk(k), placeAct(k)) }, h("td", { class: "n" }, k + 1), h("td", { class: "note" }, T("empty")), h("td", {}), h("td", { class: "note" }, T("ownSnd")), h("td", { class: "r" }, chooseBtn(k, false)));
    return h("tr", { class: open || isPick(k) ? "sel" : "", ...dragSrc({ type: "snd", slot: s.slot, k }), ...dropOn(placeOk(k), placeAct(k)), title: T("dndTipPlace") },
      h("td", { class: "n" }, k + 1),
      h("td", {}, h("b", {}, sndName(d))),
      h("td", { class: "note" }, d.kind === 2 ? T("drums") : engName(d)),
      h("td", { class: "note" }, origBadge(d), " " + useText(k)),
      h("td", { class: "r" },
        d.kind === 1 ? hearBtn(s, k) : null,
        h("button", { class: "small", disabled: !dev || open, title: dev ? T("tipEditSound") : T("soundNeedsDevice"), onclick: () => soundOpen(s, k) }, T("editSound")),
        hp(h("button", { class: "small", title: T("exportSoundT"), onclick: () => exportSounds([songSoundOut(s, k)], sndName(d)) }, T("exportSound")), "snd.export"),
      com.ready ? h("button", { class: "small", title: T("tipShare"), onclick: () => shareFrom(songSoundOut(s, k), s.name || slotLabel(s.slot)) }, T("share")) : null,
        d.kind === 1 ? h("button", { class: "small", disabled: !dev || busy, title: T("toUserT"), onclick: () => { ug = ug && ug.slot === s.slot && ug.k === k ? null : { slot: s.slot, k }; render(); } }, T("toUser") + "...") : null,
        h("button", { class: "small danger", disabled: open, title: T("tipDelSnd"), "aria-label": T("deleteSound"),
          onclick: () => { if (!confirm(T("deleteSoundQ", { n: k + 1, uses: useText(k) }))) return; if (d.kind === 1) silenceUses(s.slot, k); s.snd[k] = Object.assign(blankSound(0), { kind: 0, name: "", p: new Array(LNP.UP_PMAX).fill(0) }); touched(); render(); } }, "X")));
  });
  if (refs) refs.forEach((r, i) => {
    const k = LNP.SND + i;
    if (!r.kind) { rows.push(h("tr", { class: "empty ref" + (isPick(k) ? " sel" : ""), ...dropOn(placeOk(k), placeAct(k)) }, h("td", { class: "n" }, k + 1), h("td", { class: "note" }, T("empty")), h("td", {}), h("td", { class: "note" }, T("refSnd")), h("td", { class: "r" }, chooseBtn(k, false)))); return; }
    const x = refInfo(r);
    rows.push(h("tr", { class: "ref" + (isPick(k) ? " sel" : ""), ...dragSrc({ type: "snd", slot: s.slot, k }), ...dropOn(placeOk(k), placeAct(k)), title: T("dndTipPlace") },
      h("td", { class: "n" }, k + 1),
      h("td", {}, h("b", {}, x.name)),
      h("td", { class: "note" }, x.eng),
      h("td", { class: "note" }, origBadge(r, true), (r.kind === LNP.REF_FAC && facLive(r.a, r.b) ? " " + x.src : "") + " " + useText(k)),
      h("td", { class: "r" }, hearBtn(s, k),
        h("button", { class: "small danger", title: T("tipDelSnd"), "aria-label": T("deleteSound"),
          onclick: () => { if (!confirm(T("deleteSoundQ", { n: k + 1, uses: useText(k) }))) return; silenceUses(s.slot, k); s.ref[i] = { kind: 0, a: 0, b: 0 }; touched(); render(); } }, "X"))));
  });
  // (Jim 2026-12-13: what opens from a place opens right under it, in sight)
  const und = [];
  if (sed && sed.slot === s.slot) und.push([sed.k, soundEditor(s)]);            // (the sound open: under its place too)
  if (ug && ug.slot === s.slot && s.snd[ug.k] && s.snd[ug.k].kind === 1) und.push([ug.k, userGrid(s)]);
  if (pick && pick.slot === s.slot && pick.k != null) und.push([pick.k, soundPicker(s)]);
  und.sort((a, b) => b[0] - a[0]).forEach(([k, el]) => { if (el && rows[k]) rows.splice(k + 1, 0, h("tr", { class: "under" }, h("td", { colspan: 5 }, el))); });
  // (a kit goes to the last free slot: the first ones are what new parts play on tracks 1..3)
  const add = (kind) => { const k = kind === 2 ? s.snd.map((d) => !d.kind).lastIndexOf(true) : free; s.snd[k] = blankSound(kind); soundOpen(s, k, kind === 1); };
  const nFree = s.snd.filter((d) => !d.kind).length + (refs ? refs.filter((r) => !r.kind).length : 0);
  return h("section", { class: "card", id: "sounds" },
    h("h2", {}, T("sounds"), h("span", { class: "note" }, ` ${LNP.SND + (refs ? LNP.NREF : 0) - nFree}/${LNP.SND + (refs ? LNP.NREF : 0)}`), hq("set.sounds", T("sounds")), h("span", { class: "sp" }),
      h("button", { class: "small", title: T("tipNewSound"), disabled: !dev || free < 0, onclick: () => add(1) }, "+ " + T("newSound")), hq("set.newsound", T("newSound")),
      hasDrums ? null : h("button", { class: "small", title: T("tipNewDrums"), disabled: !dev || free < 0, onclick: () => add(2) }, "+ " + T("newDrums")), hasDrums ? null : hq("set.newdrums", T("newDrums")),
      soundFilePicker(T("importSound"), (f) => importToSong(s, f), free < 0, T("tipImportSong")), hq("set.import", T("importSound")),
      h("button", { class: "small", title: T("tipCatSnd"), disabled: !dev || !st.info, onclick: () => { pick = pick && pick.slot === s.slot && pick.k == null ? null : { slot: s.slot, k: null, eng: pick ? pick.eng : "all", q: "" }; render(); } }, T("catSnd")), hq("set.catalog", T("catSnd")),
      h("button", { class: "small", title: T("tipCopySnd"), disabled: st.songs.filter((x) => x && x.used).length < 2, onclick: () => { cp = cp && cp.slot === s.slot ? null : { slot: s.slot, places: new Set(Array.from({ length: LNP.SND + (refs ? LNP.NREF : 0) }, (_, i) => i)), songs: new Set(), mode: "replace", tracks: false }; render(); } }, T("copySnd")), hq("set.copy", T("copySnd"))),
    cp && cp.slot === s.slot ? copyPanel(s) : null,
    h("p", { class: "note" }, T(dev ? (refs ? "soundsNote16" : noParts() ? "soundsNote11" : "soundsNote") : "soundsNoteOff")),
    pick && pick.slot === s.slot && pick.k == null           // (the catalog beside the places, in sight while dragging)
      ? h("div", { class: "sndcat" }, h("table", { class: "snd", "data-hg": "1" }, h("tbody", {}, rows)), soundPicker(s))
      : h("table", { class: "snd", "data-hg": "1" }, h("tbody", {}, rows)),
  );
}
// ======================================================================= 2.0: sounds in places, the song's own drums ===
// (contract 2.0, 17-Dec-2026) a v5 song is an ordered list of up to 16 equal places, each a sound by reference with its own
// level, pan, mute, pattern (bank PAT 1..24) and LAYER partner; the drums are the song's own (kit, level, pan, mute, groove),
// not a place. Everything is edited in s.v5 (format.js); s.snd / s.ref stay a projection (proj5) for the views that read them
const v5on = (s) => !!(s && s.v5 && st.lay && st.lay.v === 5);
const GROOVE_NM = ["ROCK", "ROCK 2", "POP", "BALAD", "HALF", "FUNK", "DISCO", "HOUSE", "HIPHOP", "BREAK", "DEMBOW", "REGGAE", "CUMBIA", "BOSSA", "SAMBA", "SHUFL", "JAZZ", "6/8", "WALTZ", "PERC", "TOMS", "CLICK"];   // (lnp_parts.c LNP_GROOVE; then USER 1..8)
const grooveNm = (g) => (g >= 1 && g <= GROOVE_NM.length ? GROOVE_NM[g - 1] : "USER " + (g - GROOVE_NM.length));
function proj5(s) {
  try { const f = decodeSong(songUnpack(songUnpack4(song5to4(encode5(s)))), s.slot, true); s.snd = f.snd; s.ref = f.ref; s.raw = f.raw; } catch (e) { console.error(e); }
}
const ch5 = (s, f) => { f(); proj5(s); touched(); };                   // a v5 value changed (no redraw)
const done5 = (s) => { s.used = true; proj5(s); touched(); render(); };
const list5 = (s) => s.v5.pl.map((x, n) => (x.on ? n : -1)).filter((n) => n >= 0);
const info5 = (x) => refInfo(x.user ? { kind: LNP.REF_USR, a: x.user - 1, b: 0 } : { kind: LNP.REF_FAC, a: x.e, b: x.p });
const arpIx5 = (s, n) => s.v5.arp.findIndex((a) => a && a[0] === n + 1);
const unArp5 = (s, n) => { const j = arpIx5(s, n); if (j >= 0) s.v5.arp[j] = new Array(9).fill(0); };
function setMpat5(s, n, on, noKey = "v5NoArp") {                       // MODE PAT: the song keeps this place's arp (at most 7 places: NARP)
  const x = s.v5.pl[n];
  if (!on) { x.mpat = false; unArp5(s, n); return true; }
  let j = arpIx5(s, n);
  if (j < 0) {
    j = s.v5.arp.findIndex((a) => !a || !a[0]);
    if (j < 0) { sayK(noKey, null, "warn"); return false; }
    const tpl = s.v5.arp.find((a) => a && a[0] && a[1] === 15);
    s.v5.arp[j] = [n + 1, ...(tpl ? tpl.slice(1) : [15, 2, 1, 64, 0, 127, 0, 0])];   // template: RATE 2, OCT 1, GATE 64, PROB 127 (a PROB 0 arp stays silent)
  }
  x.mpat = true; return true;
}
// LAYER is a pair, both ways (contract v2): a place that takes a partner lets go of its old one, and so does the partner's old one
function setLayer5(s, n, v) {
  const pl = s.v5.pl, rel = (k) => { const m = pl[k].layer - 1; if (pl[k].layer && pl[m]) pl[m].layer = 0; pl[k].layer = 0; };
  rel(n);
  if (v) { rel(v - 1); pl[n].layer = v; pl[v - 1].layer = n + 1; }
}
function clearPlace5(s, n) {                                           // the place empties; layers that pointed to it let go
  s.v5.pl[n] = emptyPlace(); unArp5(s, n);
  s.v5.pl.forEach((x) => { if (x.layer === n + 1) x.layer = 0; });
}
function swap5(s, a, b) {                                              // two places change contents; layers and arps follow
  const pl = s.v5.pl; [pl[a], pl[b]] = [pl[b], pl[a]];
  pl.forEach((x) => { if (x.layer === a + 1) x.layer = b + 1; else if (x.layer === b + 1) x.layer = a + 1; });
  s.v5.arp.forEach((r) => { if (r && r[0] === a + 1) r[0] = b + 1; else if (r && r[0] === b + 1) r[0] = a + 1; });
}
function putSound5(s, n, x) {                                          // x: a picker entry ({user} | {e, p}); the place keeps its level, pan, pattern...
  const keep = s.v5.pl[n].on ? s.v5.pl[n] : emptyPlace();
  let e = x.e, p = x.p;
  if (x.user == null && st.info && st.info.engines[e] === "-") { const lv = facLive(e, p); if (lv) { e = lv.e; p = lv.p; } }
  s.v5.pl[n] = { ...keep, on: true, user: x.user != null ? x.user + 1 : 0, e: x.user != null ? 0 : e, p: x.user != null ? 0 : p };
}
// (RD-25) the last drop can be undone (a note with Undo beside the song, or Ctrl+Z): the songs it touched go back as they were
function withUndo5(songs, fn) {
  const snap = songs.filter((x, i) => x && x.v5 && songs.indexOf(x) === i).map((x) => [x, JSON.stringify(x.v5), x.used]);
  const r = fn();
  const changed = snap.filter(([x, j]) => JSON.stringify(x.v5) !== j);
  if (changed.length) {
    // (RD-40) only the places the drop touched go back (a level written later elsewhere stays); it stops being offered after any other change
    const ent = changed.map(([x, j, u]) => {
      const a = JSON.parse(j), b = x.v5, pls = [], keys = [];
      for (const k of Object.keys(b)) if (k !== "pl" && JSON.stringify(a[k]) !== JSON.stringify(b[k])) keys.push(k);
      for (let i = 0; i < b.pl.length; i++) if (JSON.stringify(a.pl[i]) !== JSON.stringify(b.pl[i])) pls.push(i);
      return { x, a, u, pls, keys, after: JSON.stringify(b) };
    });
    undo = { where: "drop", text: T("dropDone"), ok: () => ent.every((e) => JSON.stringify(e.x.v5) === e.after),
      fn: () => { for (const e of ent) { for (const i of e.pls) e.x.v5.pl[i] = e.a.pl[i]; for (const k of e.keys) e.x.v5[k] = e.a[k]; e.x.used = e.u; proj5(e.x); } } };
  }
  if (changed.length) render();
  return r;
}
function pickTake5(s, k, x, dropped = false) { return dropped ? withUndo5([s], () => pickTake50(s, k, x, dropped)) : pickTake50(s, k, x, dropped); }
function pickTake50(s, k, x, dropped = false) {
  if (x.user != null && !(users && users.recs && users.recs[x.user])) { sayK("dndNoUser", { u: uLabel(x.user) }, "warn"); return; }
  const n = k != null && k >= 0 ? k : s.v5.pl.findIndex((p) => !p.on);
  if (n < 0) { sayK("v5Full", null, "warn"); return; }
  if (dropped && s.v5.pl[n].on && !confirm(T("v5ReplaceQ", { name: s.name || slotLabel(s.slot) }))) return;
  putSound5(s, n, x);
  if (pick && pick.k != null) pick = null;
  done5(s);
}
// a place's sound as the unit plays it: {engine, preset, p | null, lv, pan}
function placeSound5(s, n) {
  const x = s.v5.pl[n], np = st.info.pcount;
  let d;
  if (x.user) { const u = users && users.recs && users.recs[x.user - 1]; if (!u || newerU(u)) return null; d = { engine: u.engine, preset: 0, p: mapByCount(u.p, u.np, np) }; }
  else { const lv = facLive(x.e, x.p); d = { engine: lv ? lv.e : x.e, preset: lv ? lv.p : x.p, p: null }; }
  d.lv = x.level; d.pan = x.pan;
  if (d.p) { if (x.level != null) d.p[0] = x.level; if (x.pan != null) d.p[39] = x.pan; d.p[40] = 0; }
  return d;
}
function placeHear5(s, n) {
  if (sed) { sayK("closeSoundFirst", null, "warn"); return; }
  sq(async () => {
    const x5 = s.v5.pl[n]; if (!x5.user) await facReady(x5.e, x5.p);
    let d = placeSound5(s, n);
    if (!d) { sayK("dndNoUser", { u: uLabel(s.v5.pl[n].user - 1) }, "warn"); return; }
    const g5 = x5.user ? await goneSound(d.engine) : null; if (g5) d = { ...d, ...g5 };
    if (!hs) { const se = new SoundEditor(dev.rq, st.info); await se.borrow(0); hs = { se, t: 0 }; }
    if (d.p) await hs.se.hear({ kind: 1, engine: d.engine, preset: d.preset, np: st.info.pcount, p: d.p }, null, true);
    else {
      await hs.se.ask(CMD.PRESET, [d.engine, d.preset], 1500);
      if (d.lv != null) await hs.se.param(0, d.lv);
      if (d.pan != null) await hs.se.param(39, d.pan);
    }
    await hs.se.param(40, 0);
    hs.slot = s.slot; hs.k = n;
    if (d.warn) say(T("v5Hearing", { name: info5(x5).name }) + " " + d.warn, "warn"); else sayK("v5Hearing", { name: info5(x5).name }, "ok"); render();
  });
}
// Edit a place's sound: a USER sound opens right under it (Save writes the USER place: every song that plays it follows); a
// factory preset first becomes a USER sound of its own (asked), as the song keeps only the reference
let ed5 = null;                                        // {slot, n}: the place whose sound is open
function edit5(s, n) {
  const x = s.v5.pl[n];
  if (!dev || !st.info) { sayK("soundNeedsDevice", null, "warn"); return; }
  if (sed) { sayK("closeSoundFirst", null, "warn"); return; }
  const open = (i) => { if (goneU(users.recs[i])) return; uEdit(i); ed5 = { slot: s.slot, n }; };
  if (x.user) { if (!(users && users.recs && users.recs[x.user - 1])) { sayK("dndNoUser", { u: uLabel(x.user - 1) }, "warn"); return; } open(x.user - 1); return; }
  const inf = info5(x);
  if (!confirm(T("v5FacEditQ", { name: inf.name }))) return;
  sq(async () => {
    await placeStop();
    if (!users || users.err) await readUsers();
    if (!users || users.err) return;
    await facReady(x.e, x.p); const np = st.info.pcount, lv = facLive(x.e, x.p), e = lv ? lv.e : x.e, pr = lv ? lv.p : x.p, p = await facValues(e, pr);
    p[40] = 0;
    const nm = cleanName(inf.name, 8), tmp = { slot: s.slot, np, snd: [{ kind: 1, engine: e, preset: pr, user: 0, name: nm, p }] };
    const i = await songSoundToUser(tmp, 0, null, false, upName(inf.name) || "SOUND");
    if (i == null) return;
    x.user = i + 1; x.e = 0; x.p = 0; proj5(s); touched(); render();
    open(i);
  });
}
const hearBtn5 = (s, n) => (dev && st.info ? hp(h("button", { class: "small hear", title: T("tipPlaceHear"), disabled: busy,
  onclick: () => (hs && hs.slot === s.slot && hs.k === n ? sq(async () => { await placeStop(); render(); }) : placeHear5(s, n)) },
  hs && hs.slot === s.slot && hs.k === n ? "♪ " + T("fm6Hearing") : T("fm6HearBtn")), "snd.hear") : null);
// drop: a place of this or another song, or a row of the picker, onto a place (kb) or the list (kb < 0: the first empty place)
function dropSound5(a, ka, b, kb, swap = false, copy = false) { return withUndo5([a, b], () => dropSound50(a, ka, b, kb, swap, copy)); }
function dropSound50(a, ka, b, kb, swap = false, copy = false) {
  const src = a.v5.pl[ka];
  if (!src || !src.on) return;
  if (a === b) {
    if (kb < 0 || kb === ka) return;
    if (copy) {
      const f = b.v5.pl.findIndex((x) => !x.on);
      if (f < 0) { sayK("v5Full", null, "warn"); return; }
      b.v5.pl[f] = { ...src, layer: 0 }; if (src.mpat) { b.v5.pl[f].mpat = false; setMpat5(b, f, true); }
      done5(b); sayK("v5Copied", { name: info5(src).name, song: b.name || slotLabel(b.slot) }, "ok"); return;
    }
    swap5(b, ka, kb); done5(b); sayK("v5Moved", { name: info5(b.v5.pl[kb]).name }, "ok"); return;
  }
  let n = kb;
  if (n < 0 || !b.v5.pl[n]) n = b.v5.pl.findIndex((x) => !x.on);
  if (n < 0) { sayK("v5FullSong", { name: b.name || slotLabel(b.slot) }, "warn"); return; }
  if (b.v5.pl[n].on && !confirm(T("v5ReplaceQ", { name: b.name || slotLabel(b.slot) }))) return;
  if (b.v5.pl[n].on) clearPlace5(b, n);
  b.v5.pl[n] = { ...src, layer: 0, mpat: false };
  if (src.mpat) setMpat5(b, n, true);
  done5(b); sayK("v5Copied", { name: info5(src).name, song: b.name || slotLabel(b.slot) }, "ok");
}
function soundsCard5(s) {
  const pl = s.v5.pl, ls = list5(s), free = pl.findIndex((x) => !x.on);
  wantNames(pl.filter((x) => x.on && !x.user).map((x) => (facLive(x.e, x.p) || x).e));   // (a retired engine's: the one the unit plays now)
  if (pl.some((x) => x.on && x.user) && dev && !users && !busy) readUsers();
  const nameOf = (n) => info5(pl[n]).name;
  const isPick = (n) => pick && pick.slot === s.slot && pick.k === n;
  const ok = (n) => (d, file) => !!file || (!!d && (d.type === "pick" || (d.type === "snd" && !(d.slot === s.slot && d.k === n))));
  const act = (n) => (d, f, e) => {
    if (f) { importToSong(s, f); return; }
    if (d.type === "pick") pickTake5(s, n, d.x, true);
    else dropSound5(st.songs[d.slot], d.k, s, n, false, e.altKey || e.ctrlKey || e.metaKey);
  };
  const num = (get, lo, hi, set, ph) => h("input", { type: "number", style: "width:4.6em", min: lo, max: hi, value: get() == null ? "" : get(), placeholder: ph,
    oninput: (e) => ch5(s, () => set(e.target.value === "" ? null : Math.max(lo, Math.min(hi, Math.round(+e.target.value || 0))))),
    onchange: (e) => { e.target.value = get() == null ? "" : get(); } });
  const rows = ls.map((n, i) => {
    const x = pl[n], inf = info5(x), editing = ed5 && ed5.slot === s.slot && ed5.n === n && sed && sed.slot === "U" && uSong;
    const layers = [[0, "—"], ...ls.filter((m) => m !== n).map((m) => [m + 1, `${m + 1} ${nameOf(m)}`])];
    if (x.layer && !layers.some(([v]) => v === x.layer)) layers.push([x.layer, `${x.layer}`]);
    const tr = h("tr", { class: (editing || isPick(n) ? "sel" : "") + (hs && hs.slot === s.slot && hs.k === n ? " hearing" : ""), "data-place": n, ...dragSrc({ type: "snd", slot: s.slot, k: n }), ...dropOn(ok(n), act(n)), title: T("dndTipPlace") },
      h("td", { class: "n" }, n + 1),
      h("td", {}, h("b", {}, inf.name), x.layer ? h("span", { class: "note" }, " + " + T("v5Layer")) : null),
      h("td", { class: "note" }, inf.eng, " ", origBadge(x.user ? { kind: LNP.REF_USR, a: x.user - 1, b: 0 } : { kind: LNP.REF_FAC, a: x.e, b: x.p }, true), !x.user && userNow(st.info, x.e) ? " " + inf.src : ""),   // (2.7: "was CHIP #8, the unit plays this now")
      h("td", {}, withUnit(num(() => x.level, 0, 127, (v) => { x.level = v; }, T("v5Own")), LEVEL)),
      h("td", {}, num(() => x.pan, -64, 63, (v) => { x.pan = v; }, T("v5Own"))),
      h("td", { class: "c" }, h("input", { type: "checkbox", "aria-label": T("v5Mute"), checked: x.mute, onchange: (e) => ch5(s, () => { x.mute = e.target.checked; }) })),
      h("td", {}, sel([[0, "—"], ...Array.from({ length: 24 }, (_, j) => [j + 1, "P" + String(j + 1).padStart(2, "0")])], x.pat, (v) => { ch5(s, () => { x.pat = v; if (v && !x.mpat) setMpat5(s, n, true, "v5NoArpPat"); else if (!v && x.mpat) setMpat5(s, n, false); }); render(); }, { "aria-label": T("v5Pat"), title: T("tipV5Pat") })),
      h("td", {}, sel(layers, x.layer, (v) => { ch5(s, () => { setLayer5(s, n, v); }); render(); }, { "aria-label": T("v5Layer"), title: T("tipV5Layer") })),
      h("td", { class: "c" }, h("input", { type: "checkbox", "aria-label": T("v5ModePat"), title: T("tipV5ModePat"), checked: x.mpat, onchange: (e) => { if (setMpat5(s, n, e.target.checked)) { proj5(s); touched(); } render(); } })),
      h("td", { class: "r" },
        h("button", { class: "small", disabled: i === 0, title: T("tipV5UpT"), "aria-label": T("v5Up"), onclick: () => { swap5(s, n, ls[i - 1]); done5(s); } }, ic("up")),
        h("button", { class: "small", disabled: i === ls.length - 1, title: T("tipV5DownT"), "aria-label": T("v5Down"), onclick: () => { swap5(s, n, ls[i + 1]); done5(s); } }, ic("dn")),
        hearBtn5(s, n),
        h("button", { class: "small", disabled: !dev || !!sed, title: dev ? T("tipEditSound") : T("soundNeedsDevice"), onclick: () => edit5(s, n) }, T("editSound")),
        h("button", { class: "small", disabled: !dev || !st.info, title: T("tipChooseSnd"), onclick: () => { pick = { slot: s.slot, k: n, eng: pick ? pick.eng : "all", kind: pick ? pick.kind : "all", orig: pick ? pick.orig : "all", q: "" }; render(); inView("#sounds .spick"); } }, T("changeSnd")),
        x.user && users && users.recs && users.recs[x.user - 1] ? hp(h("button", { class: "small", title: T("exportSoundT"), onclick: () => exportSounds([recOut(users.recs[x.user - 1])], users.recs[x.user - 1].name) }, T("exportSound")), "snd.export") : null,
        h("button", { class: "small danger", disabled: !!editing, title: T("tipDelSnd"), "aria-label": T("deleteSound"),
          onclick: () => { if (!confirm(T("v5RemoveQ", { name: inf.name }))) return; clearPlace5(s, n); done5(s); } }, "X")));
    return editing ? [tr, h("tr", { class: "under" }, h("td", { colspan: 10 }, soundEditor(uSong)))] : [tr];
  }).flat();
  const head = h("tr", {}, ...[["#", "thplace"], [T("sbName"), "thname"], [T("engine"), "theng"], [T("v5Level"), "thlevel"], [T("v5Pan"), "thpan"], [T("v5Mute"), "thmute"], [T("v5Pat"), "thpat"], [T("v5Layer"), "thlayer"], [T("v5ModePat"), "thmpat"], ["", "thacts"]].map(([t, id]) => h("th", { style: "white-space:nowrap" }, t, hq("set." + id, t || T("setActs")))));
  const addAct = (d, f, e) => { if (f) { importToSong(s, f); return; } if (d.type === "pick") pickTake5(s, -1, d.x, false); else dropSound5(st.songs[d.slot], d.k, s, -1, false, e.altKey || e.ctrlKey || e.metaKey); };
  const table = h("div", { class: "tablewrap", style: "overflow-x:auto", ...dropOn((d, file) => !!file || (!!d && (d.type === "pick" || (d.type === "snd" && d.slot !== s.slot))), addAct) },
    ls.length ? h("table", { class: "snd s5" }, h("thead", {}, head), h("tbody", {}, rows)) : h("p", { class: "note" }, T("v5NoSounds")));
  return h("section", { class: "card", id: "sounds" },
    h("h2", {}, T("sounds"), h("span", { class: "note" }, ` ${ls.length}/16`), hq("set.sounds", T("sounds")), h("span", { class: "sp" }),
      h("button", { id: "bAdd5", class: "small", title: T("tipV5Add"), disabled: !dev || !st.info || free < 0, onclick: () => { pick = { slot: s.slot, k: free, eng: pick ? pick.eng : "all", kind: pick ? pick.kind : "all", orig: pick ? pick.orig : "all", q: "" }; render(); inView("#sounds .spick"); } }, "+ " + T("v5Add")), hq("set.add", T("v5Add")),
      soundFilePicker(T("importSound"), (f) => importToSong(s, f), free < 0 || !dev, T("tipImportSong5")), hq("set.import", T("importSound")),
      h("button", { class: "small", title: T("tipCatSnd"), disabled: !dev || !st.info, onclick: () => { pick = pick && pick.slot === s.slot && pick.k == null ? null : { slot: s.slot, k: null, eng: pick ? pick.eng : "all", q: "" }; render(); } }, T("catSnd")), hq("set.catalog", T("catSnd")),
      h("button", { class: "small", title: T("tipCopySnd"), disabled: st.songs.filter((x) => x && x.used).length < 2, onclick: () => { cp = cp && cp.slot === s.slot ? null : { slot: s.slot, places: new Set(Array.from({ length: 16 }, (_, i) => i)), songs: new Set(), mode: "replace", tracks: false, drums: false }; render(); } }, T("copySnd")), hq("set.copy", T("copySnd"))),
    cp && cp.slot === s.slot ? copyPanel(s) : null,
    undoBar("drop"),
    h("p", { class: "note" }, T(dev ? "v5Note" : "v5NoteOff")),
    pick && pick.slot === s.slot ? soundPicker(s) : null,
    table);
}
function copyNow5(s) {
  const skip = [];
  let done = 0;
  for (const j of [...cp.songs].sort((a, b) => a - b)) {
    const t = st.songs[j];
    if (!t || !t.used || !t.v5) continue;
    for (const k of [...cp.places].sort((a, b) => a - b)) {
      const src = s.v5.pl[k], has = t.v5.pl[k].on;
      if (cp.mode === "empty" && has) continue;
      if (!src.on) { if (has) clearPlace5(t, k); continue; }
      if (has) clearPlace5(t, k);
      t.v5.pl[k] = { ...src, layer: src.layer && cp.places.has(src.layer - 1) ? src.layer : 0, mpat: false };
      if (src.mpat && !setMpat5(t, k, true)) skip.push(`${t.name || slotLabel(j)} ${k + 1}`);
      const a = arpIx5(s, k), b = arpIx5(t, k);
      if (src.mpat && a >= 0 && b >= 0) t.v5.arp[b] = [k + 1, ...s.v5.arp[a].slice(1)];
    }
    if (cp.drums) {
      Object.assign(t.v5, { dkit: s.v5.dkit, dathi: s.v5.dathi, dp: s.v5.dp.slice() });
      Object.assign(st.setobj.scn[j][0], { dg: st.setobj.scn[s.slot][0].dg, drum: st.setobj.scn[s.slot][0].drum });
    }
    proj5(t); done++;
  }
  cp = null; touched(); render();
  say(T("copyOk", { n: done }) + (skip.length ? " " + T("copySkip", { list: skip.join(", ") }) : ""), skip.length ? "warn" : "ok");
}
// the drums are the song's own: kit, level, pan, mute (dp) and the groove of part 1 (the setlist object's scene 1: dg = groove + 1)
// (2.5) the user kits K1..K16 are kits 47..62: by their own names (object 100), the free places not offered
// (the names are the firmware's own list, the same since 2.0: a unit does not answer NAMES for its drums, only for its engines)
function kitOpts(cur) {
  const us = st.kits ? kitSlots(st.kits) : null, out = kitList(!!us).map((k) => [k, kitNm(k)]), at = out.findIndex(([k]) => k >= KITS.USR);
  if (us) out.splice(at, 0, ...us.map((k, i) => (k ? [KITS.K0 + i, kitLabel(i, k)] : null)).filter(Boolean));   // (the unit's order: factory, K1..K16, USR)
  if (cur < KITS.FAC0) { const o = out.find(([k]) => k === KITS.FAC0 + GM_AS[cur]); if (o) o[0] = cur; }   // (an old sampled kit: the one that plays for it)
  if (!out.some(([k]) => k === cur)) out.push([cur, drumKitNm(cur)]);   // (the bank's own, out of the list: never lost)
  return out;
}
const drumKitNm = (k) => userKitNm(k) || kitNm(k) || `${T("v5Kit")} ${k + 1}`;
function userKitNm(k) { if (!st.kits || !isUserKit(k)) return null; const r = kitSlots(st.kits)[k - KITS.K0]; return r ? kitLabel(k - KITS.K0, r) : T("kitEmptyOpt", { n: k - KITS.K0 + 1 }); }
function drumsCard5(s) {
  const v = s.v5, row0 = st.setobj.scn[s.slot][0];
  const f = (label, input, hid) => { const q = hid ? hq("set." + hid, label) : null; return h("label", { class: q ? "f hh" : "f" }, h("span", {}, label), q, input); };
  const val = (i, lo, hi, def) => h("input", { type: "number", min: lo, max: hi, value: v.dp[i] > hi || v.dp[i] < lo ? def : v.dp[i],
    oninput: (e) => ch5(s, () => { v.dp[i] = Math.max(lo, Math.min(hi, Math.round(+e.target.value || 0))); }) });
  const pan = h("input", { type: "number", min: -64, max: 63, value: (v.dp[39] << 24) >> 24,
    oninput: (e) => ch5(s, () => { v.dp[39] = Math.max(-64, Math.min(63, Math.round(+e.target.value || 0))) & 255; }) });
  return h("section", { class: "card", id: "drums5" },
    h("h2", {}, T("drums"), hq("set.drums", T("drums"))),
    h("p", { class: "note" }, T("v5DrumsNote")),
    h("div", { class: "grid" },
      f(T("v5Kit"), sel(kitOpts(v.dkit), v.dkit, (x) => { ch5(s, () => { v.dkit = x; }); render(); }), "kit"),
      f(T("v5Level"), val(0, 0, 127, 104), "dlevel"),
      f(T("v5Pan"), pan, "dpan"),
      h("label", { class: "f row" }, h("input", { type: "checkbox", checked: !!v.dp[40], onchange: (e) => ch5(s, () => { v.dp[40] = e.target.checked ? 1 : 0; }) }), h("span", {}, T("v5Mute")), hq("set.dmute", T("v5Mute"))),
      // the unit's own list (lnp_drum_pick): OFF (drums muted), KEYS (on, no groove: played on the keys), the grooves
      f(T("v5Groove"), sel([[0, "OFF"], [1, T("v5Keys")], ...Array.from({ length: GROOVE_NM.length + LNP.UGR }, (_, i) => [i + 2, grooveNm(i + 1)])], row0.drum ? row0.dg + 1 : 0, (g) => { row0.drum = g ? 1 : 0; row0.dg = g > 1 ? g - 1 : 0; touched(); render(); }), "groove"),
      h("span", { class: "row" }, h("button", { class: "small", title: T("tipV5GrooveEdit"), onclick: () => { tab = "grooves"; render(); } }, T("v5GrooveEdit")), hq("set.grooveedit", T("v5GrooveEdit")))));
}
// (0.17, Jim: "¿puedo usar el mismo set de sonidos para todas mis canciones?") song s's sounds, the places ticked, into
// the songs ticked: replace (the same as s, an empty place too) or fill only their empty places. Optionally which sound
// each track plays when the song loads (no parts: its one scene). Nothing is sent until Send
let cp = null;                                         // {slot, places: Set, songs: Set, mode, tracks}
function copyPanel(s) {
  const v5 = v5on(s), nPl = v5 ? 16 : LNP.SND + (s.ver === LNP.VER ? LNP.NREF : 0), others = st.songs.map((x, j) => [x, j]).filter(([x, j]) => x && x.used && j !== s.slot);
  const label = (k) => (v5 ? (s.v5.pl[k].on ? info5(s.v5.pl[k]).name : T("empty")) : k < LNP.SND ? (s.snd[k].kind ? sndName(s.snd[k]) : T("empty")) : s.ref[k - LNP.SND].kind ? refInfo(s.ref[k - LNP.SND]).name : T("empty"));
  const box = (set, v, text) => h("label", { class: "chk" }, h("input", { type: "checkbox", checked: set.has(v), onchange: (e) => { e.target.checked ? set.add(v) : set.delete(v); render(); } }), h("span", {}, text));
  const all = (set, vals, on) => h("button", { class: "small ghost", onclick: () => { vals.forEach((v) => (on ? set.add(v) : set.delete(v))); render(); } }, T(on ? "tickAll" : "untickAll"));
  const places = Array.from({ length: nPl }, (_, k) => k);
  return h("section", { class: "spick cpanel" },
    h("div", { class: "row" }, h("b", {}, T("copyTitle", { name: s.name || slotLabel(s.slot) })), hq("set.cp", T("copySnd")), h("span", { class: "sp" }), h("button", { class: "small", onclick: () => { cp = null; render(); } }, T("close")), hq("set.cpclose", T("close"))),
    h("p", { class: "note" }, T("copyPlaces")), h("div", { class: "row", "data-hg": "1" }, all(cp.places, places, true), all(cp.places, places, false), hq("set.cpplaces", T("copyPlaces"))),
    h("div", { class: "chks", "data-hg": "1" }, places.map((k) => box(cp.places, k, `${k + 1} ${label(k)}`))),
    h("p", { class: "note" }, T("copySongs")), h("div", { class: "row", "data-hg": "1" }, all(cp.songs, others.map(([, j]) => j), true), all(cp.songs, others.map(([, j]) => j), false), hq("set.cpsongs", T("copySongs"))),
    h("div", { class: "chks", "data-hg": "1" }, others.map(([x, j]) => box(cp.songs, j, `${slotLabel(j)} ${x.name || ""}`))),
    h("div", { class: "row", "data-hg": "1" },
      h("label", { class: "chk" }, h("input", { type: "radio", name: "cpm", checked: cp.mode === "replace", onchange: () => { cp.mode = "replace"; render(); } }), h("span", {}, T("copyReplace"))),
      h("label", { class: "chk" }, h("input", { type: "radio", name: "cpm", checked: cp.mode === "empty", onchange: () => { cp.mode = "empty"; render(); } }), h("span", {}, T("copyEmpty"))), hq("set.cpmode", T("copyReplace")),
      v5 ? h("label", { class: "chk" }, h("input", { type: "checkbox", checked: cp.drums, onchange: (e) => { cp.drums = e.target.checked; } }), h("span", {}, T("v5CopyDrums"))) : noParts() ? h("label", { class: "chk" }, h("input", { type: "checkbox", checked: cp.tracks, onchange: (e) => { cp.tracks = e.target.checked; } }), h("span", {}, T("copyTracks"))) : null,
      v5 ? hq("set.cpdrums", T("v5CopyDrums")) : noParts() ? hq("set.cptracks", T("copyTracks")) : null,
      h("span", { class: "sp" }),
      h("button", { class: "small primary", disabled: !cp.places.size || !cp.songs.size || !!sed, onclick: () => copyNow(s) }, T("copyGo", { n: cp.songs.size })), hq("set.cpgo", T("copySnd"))));
}
function copyNow(s) {
  if (v5on(s)) { copyNow5(s); return; }
  const pc = st.info ? st.info.pcount : s.np, skip = [];
  if (st.info) songToNp(s, pc);
  let done = 0;
  for (const j of [...cp.songs].sort((a, b) => a - b)) {
    const t = st.songs[j];
    if (!t || !t.used) continue;
    if (st.info) songToNp(t, pc);
    const nm = t.name || slotLabel(j);
    for (const k of [...cp.places].sort((a, b) => a - b)) {
      if (k < LNP.SND) {
        const d = s.snd[k], has = !!t.snd[k].kind;
        if (cp.mode === "empty" && has) continue;
        if (!d.kind) { if (has) { if (t.snd[k].kind === 1) silenceUses(j, k); t.snd[k] = Object.assign(blankSound(0), { kind: 0, name: "", p: new Array(LNP.UP_PMAX).fill(0) }); t.pat[k] = []; patPoint(t, k, -1); } continue; }
        if (t.np !== s.np) { skip.push(`${nm} ${k + 1}`); continue; }
        if (d.kind === 2 && t.snd.some((x, i) => x.kind === 2 && i !== k)) { skip.push(`${nm} ${k + 1} (${T("drums")})`); continue; }
        t.snd[k] = structuredClone(d); t.pat[k] = (s.pat[k] || []).slice();
        if (t.raw) t.raw[24 + k] = prefOf(s, k);
      } else {
        if (t.ver !== LNP.VER || !t.ref) { skip.push(`${nm} ${k + 1}`); continue; }
        const r = s.ref[k - LNP.SND], has = !!t.ref[k - LNP.SND].kind;
        if (cp.mode === "empty" && has) continue;
        if (!r.kind && has) silenceUses(j, k);
        t.ref[k - LNP.SND] = { ...r };
      }
    }
    if (cp.tracks && noParts()) {
      const a = st.setobj.scn[s.slot][0], b = st.setobj.scn[j][0];
      b.snd = a.snd.slice(); b.drum = a.drum & 1; b.used = a.used || b.used;   // (its groove, dg, stays the song's own)
    }
    done++;
  }
  cp = null; touched(); render();
  say(T("copyOk", { n: done }) + (skip.length ? " " + T("copySkip", { list: skip.join(", ") }) : ""), skip.length ? "warn" : "ok");
}
// (0.18, Jim: "Save as USER no me permite elegir dónde guardarlo"; the drag and drop way) the USER places in sight: click
// one, or drop a song's sound on it; a used one asks before it is replaced
let ug = null;                                         // {slot, k}: the song's sound to save as USER
function userGrid(s) {
  if (dev && !users && !busy) readUsers();
  const d = s.snd[ug.k];
  const take = (i) => sq(async () => { const done = await songSoundToUser(s, ug ? ug.k : 0, i); if (done != null) ug = null; render(); });
  const boxes = users && users.recs ? users.recs.map((r, i) => h("button", { class: "ubox" + (r ? "" : " free"), disabled: busy, title: r ? T("ugReplace", { u: uLabel(i), name: r.name }) : T("ugFree", { u: uLabel(i) }),
    onclick: () => take(i), ...dropOn((x) => !!x && x.type === "snd" && x.slot === s.slot && x.k < LNP.SND && s.snd[x.k].kind === 1 && !busy, (x) => { ug = { slot: s.slot, k: x.k }; take(i); }) },
    h("b", {}, uLabel(i)), h("span", {}, r ? r.name : T("empty")))) : [];
  return h("section", { class: "spick" },
    h("div", { class: "row" }, h("b", {}, T("ugTitle", { n: ug.k + 1, name: sndName(d) })), hq("set.ug", T("toUser")), h("span", { class: "sp" }), h("button", { class: "small", onclick: () => { ug = null; render(); } }, T("close")), hq("set.pkclose", T("close"))),
    h("p", { class: "note" }, T("ugNote")),
    users && users.recs ? h("div", { class: "tablewrap ugrid", "data-hg": "1" }, h("div", { class: "ugridin" }, boxes)) : h("p", { class: "note" }, T("loadingNames")));
}
// (0.22, Sound Browser, UX Expert + Jim) every sound in one list: the factory presets (NAMES, per engine) and the USER
// sounds, with their type, engine and origin; filtered by name, type, engine and origin. The Sounds tab and the song's
// picker / catalog use it (sbEntries + sbFilters). Origin is its own filter: USER is no longer an engine
function sbEntries(f) {
  const choices = engineChoices(st.info).filter(([, n]) => n && n !== "-");
  const oF = !f.orig || f.orig === "all" || f.orig === "fac", oU = !f.orig || f.orig === "all" || f.orig === "user";
  if (oF) wantNames(choices.map(([e]) => e));
  if (dev && !users && !busy) readUsers();
  const pn = pnOf(), q = (f.q || "").trim().toUpperCase(), all = [], eng = f.eng ?? "all";
  if (oU)
    (users && users.recs ? users.recs : []).forEach((u, i) => { if (u && (eng === "all" || u.engine === eng)) all.push({ user: i, engine: u.engine, name: u.name, eng: uEngine(u) + fm6VoiceOf(u), src: uLabel(i), kind: u.kind ? USER_KINDS[u.kind - 1] : "" }); });
  if (oF)
    for (const [e, en] of choices) {
      if (eng !== "all" && eng !== e) continue;
      presetChoices(st.info, e, pn.map.get(e) || []).forEach(([p, n]) => { if (n) all.push({ e, p, engine: e, name: n, eng: en, src: T("srcPreset"), kind: kindOfPreset(e, n) || "" }); });
    }
  if (is26u(st.info)) all.sort((a, b) => (a.kind === "INIT") - (b.kind === "INIT"));   // (Jim 2026-12-23: the INITs at the end of the list)
  const kf = f.kind || "all";
  const list = all.filter((x) => (!q || x.name.toUpperCase().includes(q) || x.eng.toUpperCase().includes(q)) && (kf === "all" || (kf === "----" ? !x.kind : x.kind === kf)));
  const loading = (oF && choices.some(([e]) => (eng === "all" || eng === e) && !pn.map.has(e))) || (oU && !users);
  return { list, loading, choices };
}
function sbFilters(f, choices, qSel, onChange = () => {}, withCom = false) {
  const set = (k, v) => { f[k] = v; onChange(k); render(); };
  return [
    hp(h("select", { "aria-label": T("kindF"), title: T("kindF"), onchange: (ev) => set("kind", ev.target.value) },
      [["all", T("allKinds")], ...KINDS.map((k) => [k, k]), ["INIT", "INIT"], ["----", "---- " + T("kindUnknown")]].map(([v, n]) => h("option", { value: v, selected: v === (f.kind || "all") }, n))), "snd.f.kind"),
    hp(h("select", { "aria-label": T("engine"), title: T("engine"), onchange: (ev) => { const v = ev.target.value; set("eng", v === "all" ? v : +v); } },
      [["all", T("allEngines")], ...choices].map(([v, n]) => h("option", { value: v, selected: String(v) === String(f.eng ?? "all") }, n))), "snd.f.eng"),
    hp(h("select", { "aria-label": T("origF"), title: T("origF"), class: "origsel", onchange: (ev) => set("orig", ev.target.value) },
      [["all", T("origAll")], ["fac", T("origFacF")], ["user", T("origUserF")], ...(withCom ? [["com", T("origComF")]] : [])].map(([v, n]) => h("option", { value: v, selected: v === (f.orig || "all") }, n))), "snd.f.orig"),
    hp(h("input", { type: "search", placeholder: T("searchSnd"), value: f.q || "", oninput: (ev) => { f.q = ev.target.value; const at = ev.target.selectionStart; onChange("q"); render(); const el = document.querySelector(qSel); if (el) { el.focus(); el.setSelectionRange(at, at); } } }), "snd.f.q"),
  ];
}
// a community sound's origin (Jim 2026-12-14): who shared it, its license (none written = CC BY 4.0, the community's), and
// where it comes from when it was made from another's work ("Helm · Matt Tytel"); the whole credit on hover
const LIC = { "CC-BY-4.0": "CC BY 4.0", "CC-BY-SA-4.0": "CC BY-SA 4.0", "CC0-1.0": "CC0", "GPL-3.0-only": "GPL-3.0", "MIT": "MIT" };
const licShort = (l) => LIC[l || "CC-BY-4.0"] || l;
function creditShort(c) {
  if (!c) return "";
  const m = /^(.*?) - (.+?) factory preset/i.exec(c);
  return m ? `${m[2]} · ${m[1]}` : c.length > 40 ? c.slice(0, 39) + "..." : c;
}
const comWho = (x) => (x.profiles && x.profiles.name) || "?";
const comTip = (x) => T("tipComOrigin", { name: comWho(x), lic: licShort(x.license) }) + (x.credit ? "\n" + T("comCredit", { c: x.credit }) : "");
const comOrigin = (x) => h("span", { class: "comorig", title: comTip(x) }, h("span", { class: "o com" }, T("origComT", { name: comWho(x) })),
  h("span", { class: "note comlic" }, [licShort(x.license), creditShort(x.credit)].filter(Boolean).join(" · ")));
const origCell = (x) => (x.user != null ? h("span", { class: "o usr" }, T("origUserT2", { u: uLabel(x.user) })) : h("span", { class: "o fac" }, T("origFac")));
// the picker: the song's catalog (k == null, to drag) or the chooser of place k
function soundPicker(s) {
  const k = pick.k;
  if (pick.eng === "user") { pick.eng = "all"; pick.orig = "user"; }
  const { list, loading, choices } = sbEntries(pick);
  const v5 = v5on(s), cur = k == null ? null : v5 ? s.v5.pl[k] : k < LNP.SND ? s.snd[k] : s.ref[k - LNP.SND];
  const isCur = (x) => (k == null ? false : v5 ? cur.on && (x.user != null ? cur.user === x.user + 1 : !cur.user && cur.e === x.e && cur.p === x.p) : k < LNP.SND ? cur.kind === 1 && (x.user != null ? cur.user === x.user + 1 : !cur.user && cur.engine === x.e && cur.preset === x.p)
    : x.user != null ? cur.kind === LNP.REF_USR && cur.a === x.user : cur.kind === LNP.REF_FAC && cur.a === x.e && cur.b === x.p);
  const [kindSel, engSel, origSel, qIn] = sbFilters(pick, choices, ".spick input[type=search]");
  browseReg("pick", list.slice(0, 400).map(pickKey), (key) => { const x = list.find((y) => pickKey(y) === key); if (x) pickHear(s, x); },
    k == null ? null : (key) => { const x = list.find((y) => pickKey(y) === key); if (x && !isCur(x)) pickTake(s, k, x); });
  const rows = list.slice(0, 400).map((x) => h("tr", { class: (isCur(x) ? "sel" : "") + (hearingTag("pick") === pickKey(x) ? " hearing" : ""), "data-hk": "pick:" + pickKey(x), ...dragSrc({ type: "pick", x }), title: T("dndTipPick") },
    h("td", {}, h("b", {}, x.name)), h("td", { class: "note kindc" }, x.kind || "----"), h("td", { class: "note" }, x.eng), h("td", {}, origCell(x)),
    h("td", { class: "r" }, pickHearBtn(s, x), k == null ? null : h("button", { class: "small", disabled: isCur(x) || busy, onclick: () => pickTake(s, k, x) }, T("takeSnd")))));
  return h("section", { class: "spick" },
    h("div", { class: "row" }, h("b", {}, k == null ? T("catSnd") : v5 ? T(cur.on ? "v5ChangeFor" : "v5AddFor") : T("pickFor", { n: k + 1 }) + " · " + T(k < LNP.SND ? "ownSnd" : "refSnd")), hq("set.pk", T("catSnd")), h("span", { class: "sp" }), kindSel, hq("set.pkkind", T("kindF")), engSel, hq("set.pkeng", T("engine")), origSel, hq("set.pkorig", T("origF")), qIn, hq("set.pksearch", T("searchSnd")), browseBtns("pick"),
      h("button", { class: "small", onclick: () => { pick = null; render(); } }, T("close")), hq("set.pkclose", T("close"))),
    h("p", { class: "note" }, T(k == null ? (v5 ? "v5CatNote" : "catNote") : v5 ? "v5PickNote" : k < LNP.SND ? "pickOwnNote" : "pickRefNote")),
    loading ? h("p", { class: "note" }, T("loadingNames")) : null,
    h("div", { class: "tablewrap spl", "data-hg": "1" }, h("table", { class: "snd" }, h("tbody", {}, rows.length ? rows : [h("tr", {}, h("td", { class: "note" }, loading ? "" : T("noMatch")))]))));
}
function pickTake(s, k, x, dropped = false) {
  if (v5on(s)) { pickTake5(s, k, x, dropped); return; }
  if (x.user != null && k < LNP.SND && !(users && users.recs && users.recs[x.user])) { sayK("dndNoUser", { u: uLabel(x.user) }, "warn"); return; }
  if (dropped && placeOf(s, k) && !confirm(T("dndReplaceQ", { n: k + 1, name: s.name || slotLabel(s.slot) }))) return;
  if (k >= LNP.SND) {                                  // (a reference: only its number, nothing to ask the unit)
    s.ref[k - LNP.SND] = x.user != null ? { kind: LNP.REF_USR, a: x.user, b: 0 } : { kind: LNP.REF_FAC, a: x.e, b: x.p };
    if (pick && pick.k != null) pick = null; s.used = true; touched(); render(); return;
  }
  const old = s.snd[k], np = s.np || st.info.pcount;
  if (sed && sed.slot === s.slot && sed.k === k) { sayK("closeSoundFirst", null, "warn"); return; }
  if (pick && pick.k != null) pick = null;
  if (x.user != null) {                                // (a USER sound: its values, the song plays it by its slot)
    const u = users.recs[x.user]; if (newerU(u)) return;
    s.snd[k] = { kind: 1, engine: u.engine, preset: 0, user: x.user + 1, name: cleanName(u.name, 8), p: mapByCount(u.p, u.np, np) };
    if (old && old.kind === 1) for (const i of [0, 39]) s.snd[k].p[i] = old.p[i];   // (the level and pan the song had: kept)
    s.snd[k].p[40] = 0;                                // (P_MUTE off, as lnp_snd_user: a muted sound leaves its track silent)
    s.pat[k] = []; s.used = true; touched(); render(); return;
  }
  // a factory preset: the unit gives its values (the sound opens on it, as a new sound does: Done keeps it)
  if (st.info && st.info.engines[x.e] === "-") { const lv = facLive(x.e, x.p); if (lv) x = { e: lv.e, p: lv.p, name: lv.name || facName(lv.e, lv.p) || x.name }; }
  s.snd[k] = Object.assign(blankSound(1), { engine: x.e, preset: x.p, name: cleanName(x.name, 8) });
  if (old && old.kind === 1) s.snd[k].p[0] = old.p[0];
  s.pat[k] = []; s.used = true; touched();
  soundOpen(s, k, true);
}
// PAT patterns (Jim 2026-12-13): the unit's pattern bank (object 51, firmware 0.9+), P01..P24 of up to 64 events / 128
// steps; a song's sound plays one when its ARP MODE is PAT (song pref[k] = 1 + slot, 0 none). Songs keep no patterns of
// their own: the editor writes the chosen pattern's first 16 into the song's old pat[] only because units before Core's
// next version read the bank only when that is not empty (lnp_pat_to); the next one ignores it.
// The grid (0.14, Jim: the old list of chips was hard to use): click or drag on steps, record from any MIDI keyboard,
// the on-screen piano or the computer's keys, and a preview in the browser (the notes and timing, not the sound)
const patPrev = new PG.Preview();
let patMidiOff = null, patRec = null;                    // patRec: the grid recording now (its state)
const PAT_KEYS = "awsedftgyhujk";                         // (C..C, as on a piano: A W S E D F T G Y H U J K)
const patSt = new Map();                                  // a grid's state by its key ("bank" / "snd"): rows, recording
function patStop() {
  patPrev.stop();
  if (patMidiOff) { patMidiOff(); patMidiOff = null; }
  window.removeEventListener("keydown", patKeyDown);
  if (patRec) { patRec.rec = false; if (patRec.rt) { clearTimeout(patRec.rt.timer); patRec.rt = null; } }
  patRec = null;
}
function patKeyDown(e) {
  const ps = patRec;
  if (!ps || !ps.rec || e.repeat || e.ctrlKey || e.metaKey || e.altKey || /^(INPUT|SELECT|TEXTAREA)$/.test(e.target.tagName)) return;
  const c = e.key.toLowerCase(), i = PAT_KEYS.indexOf(c);
  if (i >= 0) { e.preventDefault(); ps.input(ps.kbd + i); }
  else if (c === "z" || c === "x") { e.preventDefault(); ps.kbd = Math.max(0, Math.min(108, ps.kbd + (c === "z" ? -12 : 12))); render(); }
  else if (c === " ") { e.preventDefault(); ps.rest(); }
  else if (c === "-" || c === "_") { e.preventDefault(); ps.tie(); }
  else if (c === "backspace") { e.preventDefault(); ps.undo(); }
}
// the bank's layout: 24 x 64 events (0.9 to 1.2.2). Core's next one (Jim choosing its size) starts with a format mark
// (byte 0 = 0x51) and another length: read by its content once its offsets are known; until then the old one only
const patL = () => (new URLSearchParams(location.search).get("pl") === "16x104" ? PBANK_L.v123 : PBANK_L.old);
const decodePats = (b) => decodePats0(b, patL()), putPat = (b, i, ev) => putPat0(b, i, ev, patL());
const patNext = (i) => patNext0(st.pbank, i, patL()), setPatNext = (i, j) => { st.pbank = setPatNext0(st.pbank, i, j, patL()); };
// (1.2.3, Core 8c19442) a song keeps no notes of its own: only pref. Before, the first 16 too (lnp_pat_to needs them)
const patInSong = () => !(dev && dev.id && dev.id.version >= 567123 && dev.id.version <= 567999);
const patBankOk = () => !!(dev && st.pbankOn && !st.bad.has(51));
const pLabel = (i) => "P" + String(i + 1).padStart(2, "0");
const prefOf = (s, k) => (s.raw && k < LNP.SND ? s.raw[24 + k] : 0);
function patUses(slot) {                                  // the songs' sounds that play bank slot: [{s, k}]
  const out = [];
  for (const s of st.songs) if (s && s.used && s.raw) for (let k = 0; k < LNP.SND; k++) if (s.raw[24 + k] === slot + 1) out.push({ s, k });
  return out;
}
const patFree5 = () => { const b = decodePats(st.pbank); const used = new Set(); for (const so of st.songs) if (so && so.used && so.v5) for (const q of so.v5.pl) if (q && q.pat) used.add(q.pat - 1); return b.findIndex((p, i) => !p && !used.has(i) && !patUses(i).length); };
const patFree = () => { const b = decodePats(st.pbank); return b.findIndex((p, i) => !p && !patUses(i).length); };
function patPoint(s, k, slot) {                           // song s's sound k plays bank slot (-1: none)
  if (!s.raw || k >= LNP.SND) return;
  s.raw[24 + k] = slot >= 0 ? slot + 1 : 0;
  s.pat[k] = slot >= 0 && patInSong() ? (decodePats(st.pbank)[slot] || []).slice(0, LNP.ARP_PATN) : [];   // (units before 1.2.3)
}
function patBankSave(slot, ev) {                          // the bank's slot now ev; the sounds that play it follow
  st.pbank = putPat(st.pbank, slot, ev);
  if (!ev || !ev.length) decodePats(st.pbank).forEach((p, i) => { if (p && patNext(i) === slot) setPatNext(i, -1); });   // (none plays an empty one next)
  for (const u of patUses(slot)) u.s.pat[u.k] = patInSong() ? ev.slice(0, LNP.ARP_PATN) : [];
  touched();
  return true;
}
const usesText = (slot) => patUses(slot).map((u) => `${SP()}${String(u.s.slot + 1).padStart(2, "0")} ${u.s.name || ""} · ${T("soundN", { n: u.k + 1 })}`.trim());
// the grid of one pattern: c = { key, get() its events, save(ev) (false: refused), opts() for the preview, rate }
function patGrid(c) {
  const ps = patSt.get(c.key) || { rec: false, cur: 0, step: 1, base: null, kbd: 60, msg: "", hist: [], id: null };
  patSt.set(c.key, ps);
  if (ps.id !== c.id) { if (patRec === ps) patStop(); Object.assign(ps, { id: c.id, base: null, msg: "", hist: [], cur: 0, rec: false, mid: null }); }
  const pat = c.get(), maxEv = patL().EVN;
  const g0 = PG.decode(pat), empty = !g0.len, view = empty ? PG.setLen(PG.clone(g0), 16) : g0;
  if (ps.base == null) ps.base = g0.notes.length ? Math.max(0, Math.min(103, Math.round(((Math.min(...g0.notes.map((x) => x.n)) + Math.max(...g0.notes.map((x) => x.n))) / 2 - 12) / 12) * 12)) : 48;   // (its notes in the middle)
  const save = (ev) => { if (!c.save(ev)) { render(); return false; } return true; };
  const commit = (g) => {                                // the grid → the events: refused past 64 (the unit's limit)
    const ev = PG.encode(g);
    if (ev.length > maxEv) { ps.msg = T("patTooMany64", { n: maxEv }); render(); return false; }
    if (!save(ev)) return false;
    ps.msg = ""; render(); return true;
  };
  // recording, one step at a time (as the unit's ARP > ARP PAT): each note on the marked step, then the next
  const recPut = (f) => { const g = PG.decode(c.get()); ps.hist.push([c.get(), ps.cur]); if (!f(g) || !commit(g)) ps.hist.pop(); };
  ps.input = (n) => {
    patPrev.hit(n);
    if (!ps.rec) return;
    if (ps.cur + ps.step > PG.MAX_STEPS) { ps.msg = T("patTooLong"); render(); return; }
    recPut((g) => { PG.setLen(g, Math.max(g.len, ps.cur + ps.step)); PG.place(g, ps.cur, n, ps.step); ps.cur += ps.step; return true; });
  };
  ps.rest = () => { if (!ps.rec || ps.cur + ps.step > PG.MAX_STEPS) return; recPut((g) => { PG.setLen(g, Math.max(g.len, ps.cur + ps.step)); PG.remove(g, ps.cur); ps.cur += ps.step; return true; }); };
  ps.tie = () => {
    if (!ps.rec || ps.cur >= PG.MAX_STEPS) return;
    recPut((g) => { const x = PG.noteAt(g, ps.cur - 1); if (!x) return false; PG.setLen(g, Math.max(g.len, ps.cur + 1)); PG.place(g, x.s, x.n, x.l + 1); ps.cur += 1; return true; });
  };
  ps.undo = () => { const u = ps.hist.pop(); if (!u) return; save(u[0]); ps.cur = u[1]; ps.msg = ""; render(); };
  const recStart = async () => {
    patStop();
    ps.before = c.get(); ps.hist = []; ps.cur = 0; ps.rec = true; ps.msg = "";
    patRec = ps; save([]);
    window.addEventListener("keydown", patKeyDown);
    if (!patMidiOff) patMidiOff = await PT.midiNotes((n) => { if (patRec === ps) ps.input(n); });
    render();
  };
  const recEnd = (keep) => { if (!keep) save(ps.before || []); patStop(); ps.hist = []; if (ps.msg === T("patRtOn")) ps.msg = ""; render(); };   // (QW-D7: "Recording..." not left after Done)
  // (2026-12-16, Jim: "record continuously") live: a bar of clicks, then each note played lands on the step its time
  // falls on (the pattern's RATE at the song's BPM), as long as it is held; one note a step (the newest wins); stops at
  // 128 steps or Done. Web MIDI notes, the computer's keys too (their own time)
  const rtStart = async () => {
    patStop();
    const o = c.opts ? c.opts() : {}, stepMs = 60000 / Math.max(20, o.bpm || 120) / PG.stepsPerBeat(c.rate || o.rate || "1/16");
    const beatMs = 60000 / Math.max(20, o.bpm || 120), t0 = performance.now() + 4 * beatMs;
    ps.before = c.get(); ps.hist = []; ps.cur = 0; ps.rec = true; ps.rt = { t0, stepMs, held: new Map(), g: { len: 16, lead: 0, notes: [] } }; ps.msg = T("patRtOn");
    patRec = ps; save([]);
    const off = await PT.midiEvents((n, v, on, ts) => { if (patRec === ps && ps.rt) rtNote(n, on, ts); });
    if (!off) { patStop(); ps.rec = false; ps.rt = null; ps.msg = T("patRtNoMidi"); save(ps.before); render(); return; }
    patMidiOff = off;
    let ac = null;                                             // (the clicks: the count-in, then every beat while it records)
    try { ac = new (window.AudioContext || window.webkitAudioContext)(); } catch {}
    const click = (hi) => { if (!ac) return; const t = ac.currentTime, os = ac.createOscillator(), gn = ac.createGain(); os.frequency.value = hi ? 1760 : 880; gn.gain.setValueAtTime(0.25, t); gn.gain.exponentialRampToValueAtTime(0.001, t + 0.05); os.connect(gn).connect(ac.destination); os.start(t); os.stop(t + 0.06); };
    let beat = -4;
    const tick = () => { if (patRec !== ps || !ps.rt) { if (ac) ac.close(); return; } click(beat % 4 === 0); ps.cur = Math.max(0, Math.floor((performance.now() - t0) / stepMs)); if (beat < 0) { ps.msg = T("patRtOn") + " " + (-beat); render(); } else if (beat === 0) { ps.msg = T("patRtOn"); render(); } beat++; ps.rt.timer = setTimeout(tick, t0 + beat * beatMs - performance.now()); };
    tick();
    render();
  };
  const rtNote = (n, on, ts) => {
    const r = ps.rt, s = Math.round((ts - r.t0) / r.stepMs);
    patPrev.hit(n);
    if (on) { if (s >= -1 && s < PG.MAX_STEPS) r.held.set(n, Math.max(0, s)); return; }
    if (!r.held.has(n)) return;
    const s0 = r.held.get(n); r.held.delete(n);
    const l = Math.max(1, Math.min(PG.MAX_STEPS - s0, s - s0));
    const g = r.g;
    PG.setLen(g, Math.min(PG.MAX_STEPS, Math.max(g.len, Math.ceil((s0 + l) / 16) * 16)));
    PG.place(g, s0, n, l);
    const ev = PG.encode(g);
    if (ev.length > maxEv) { PG.remove(g, s0); ps.msg = T("patTooMany64", { n: maxEv }); render(); return; }
    save(ev); render();
    if (s0 + l >= PG.MAX_STEPS) recEnd(true);
  };
  // the grid: a row a note (two octaves from base, high on top), a column a step; click = a note there (one at a
  // time: it takes the step), drag right = longer, click its first step again = gone
  const rows = Array.from({ length: 25 }, (_, i) => ps.base + 24 - i).filter((n) => n >= 0 && n <= 127);
  const nn = (n) => NOTE[n % 12] + (Math.floor(n / 12) - 1), black = (n) => [1, 3, 6, 8, 10].includes(n % 12);
  const cells = new Map();                                 // "s,n" → its cell
  const paint = (g) => {
    for (const [key, el] of cells) {
      const [sx, n] = key.split(",").map(Number), x = PG.noteAt(g, sx);
      el.className = "pc" + (black(n) ? " bk" : "") + (sx % 4 === 0 ? " beat" : "") + (sx >= g.len ? " out" : "") + (sx < g.lead ? " lead" : "")
        + (x && x.n === n ? (x.s === sx ? " on st" : " on") : "") + (ps.rec && sx === ps.cur ? " cur" : "");
    }
  };
  let drag = null;
  const at = (e) => { const el = document.elementFromPoint(e.clientX, e.clientY); return el && el.dataset && el.dataset.s != null ? [+el.dataset.s, +el.dataset.n] : null; };
  const down = (e) => {
    const p = at(e);
    if (!p || ps.rec || e.button > 0) return;
    const [sx, n] = p, g = empty ? view : PG.decode(pat);
    if (sx >= g.len) return;
    const x = PG.noteAt(g, sx);
    drag = x && x.n === n ? { g, s0: x.s, n, del: x.s === sx, moved: false, tmp: g } : { g, s0: sx, n, del: false, moved: true, tmp: PG.place(PG.clone(g), sx, n, ps.step) };
    if (!drag.del) patPrev.hit(n);
    paint(drag.tmp);
    if (e.pointerType !== "touch") { e.preventDefault(); window.addEventListener("pointermove", move); }
    window.addEventListener("pointerup", up, { once: true });
    window.addEventListener("pointercancel", () => { window.removeEventListener("pointerup", up); window.removeEventListener("pointermove", move); drag = null; paint(empty ? view : PG.decode(pat)); }, { once: true });
  };
  const move = (e) => {
    const p = drag && at(e);
    if (!p || p[0] < drag.s0) return;
    const l = p[0] - drag.s0 + 1, cur = PG.noteAt(drag.tmp, drag.s0);
    if (cur && cur.l === l && cur.n === drag.n) return;
    drag.moved = true; drag.tmp = PG.place(PG.clone(drag.g), drag.s0, drag.n, l); paint(drag.tmp);
  };
  const up = () => {
    window.removeEventListener("pointermove", move);
    const x = drag; drag = null;
    if (!x) return;
    if (x.del && !x.moved) { const g = PG.clone(x.g); PG.remove(g, x.s0); commit(g); return; }
    if (!commit(x.tmp)) paint(empty ? view : PG.decode(pat));
  };
  // a MIDI file (Jim): one track's notes on the grid's steps (a step = RATE, or what is picked), cut at 64 events / 128 steps
  const STEPV = ["1/4", "1/8", "1/16", "1/32", "8T", "16T"];
  // (2026-12-16, Jim: "the MIDI has a lot of silence: centre on where the sound is") the part: where the sound is (the
  // longest run of bars with notes, from its first note, no drones longer than 4 bars), the whole track, or the bars picked
  const midApply = () => {
    const m = ps.mid, tr = m.m.tracks[m.tr], bar = m.m.ppq * 4, found = PG.findSound(tr, m.m.ppq);
    m.found = found;
    if (m.part === "auto" && found) { m.a = found.fromBar; m.b = found.toBar; }
    const opt = m.part === "all" ? {} : { from: (m.a - 1) * bar, to: m.b * bar, start: "note" };
    if (m.low > 0) opt.low = m.low;
    if (m.long) opt.maxLen = m.long * bar;
    const r = PG.fromMidi(tr, m.m.ppq, PG.stepsPerBeat(m.step), PG.MAX_STEPS, maxEv, opt);
    if (!r.g.notes.length) { ps.msg = T("midNone"); render(); return; }
    if (!save(PG.encode(r.g))) return;
    // (2026-12-16, decided: chain patterns) what does not fit goes on in a second, free pattern of the bank (the same
    // one on each re-import, emptied when it is no longer needed); the unit plays them one after the other from 2.0
    let rest = "";
    if (m.restAt >= 0 && (decodePats(st.pbank)[m.restAt] || null) && !patUses(m.restAt).length) patBankSave(m.restAt, []);
    if (r.cut && c.slot >= 0) {
      const r2 = PG.fromMidi(tr, m.m.ppq, PG.stepsPerBeat(m.step), PG.MAX_STEPS, maxEv, { ...opt, from: Math.max(opt.from || 0, r.end), start: r.end });
      const at = m.restAt >= 0 && !patUses(m.restAt).length && !decodePats(st.pbank)[m.restAt] ? m.restAt : patFree();
      // (coordinator, 2026-12-16) the rest repeats the first phrase (at most 15 % of its notes differ): imported once, no
      // chain; the pattern loops while the key is held. "Chain the variation" keeps the rest as a second pattern
      const dn = PG.differs(r.g, r2.g), rep = r2.g.len <= r.g.len && dn <= Math.max(1, Math.round(r.g.notes.length * 0.15));
      m.rep = rep && r2.g.notes.length ? { dn, steps: r2.g.len } : null;
      if (m.rep && !m.chainVar) { if (m.restAt >= 0 && patNext(c.slot) === m.restAt) setPatNext(c.slot, -1); m.restAt = -1; rest = " " + T(dn ? "midRepVar" : "midRep", { n: dn }); }
      else if (r2.g.notes.length && at >= 0 && at !== c.slot) {
        patBankSave(at, PG.encode(r2.g)); m.restAt = at; setPatNext(c.slot, at);
        rest = " " + T("midRest", { p: pLabel(at), s: r2.g.len }) + (r2.cut ? " " + T("midRest2", { all: r.steps - r.g.len - r2.g.len }) : "");
      } else if (r2.g.notes.length) rest = " " + T("patBankFull");
    } else { if (m.restAt >= 0 && patNext(c.slot) === m.restAt) setPatNext(c.slot, -1); m.restAt = -1; m.rep = null; }
    const where = found && m.part === "auto" ? T(found.quiet ? "midFound" : "midFound0", { a: found.fromBar, b: found.toBar, n: found.notes, s: found.quiet }) + " " : "";
    ps.base = null; ps.msg = where + (r.cut ? (m.rep && !m.chainVar ? T("midOnce", { s: r.g.len }) : T("midCut", { s: r.g.len, all: r.steps, n: maxEv })) + rest : ""); render();
  };
  const midOpen = async (f) => {
    const m = PG.parseMidi(new Uint8Array(await f.arrayBuffer()));
    if (!m || !m.tracks.length) { ps.msg = T(m ? "midNone" : "midBad"); render(); return; }
    const tr = m.tracks.reduce((bi, x, i, a) => (x.notes.length > a[bi].notes.length ? i : bi), 0);
    ps.mid = { m, tr, step: STEPV.includes(c.rate) ? c.rate : "1/16", file: f.name, part: "auto", a: 1, b: 1, low: 0, long: 4, restAt: -1 };
    midApply();
  };
  const midBars = (m) => Math.max(1, Math.ceil(m.m.tracks[m.tr].notes.reduce((a, x) => Math.max(a, x.t + x.d), 0) / (m.m.ppq * 4)));   // (QW-D4: no spread)
  const cols = ps.rec ? Math.min(PG.MAX_STEPS, Math.max(view.len, ps.cur + 1, 16)) : view.len;   // (recording: room after the end)
  const grid = h("div", { class: "pgrid", style: `grid-template-columns: 44px repeat(${cols}, var(--pc))`, onpointerdown: down },
    h("div", { class: "pl hd" }), Array.from({ length: cols }, (_, sx) => h("div", { class: "pn" + (sx % 4 === 0 ? " beat" : ""), "data-col": sx }, sx % 4 === 0 ? String(sx + 1) : "")),
    rows.flatMap((n) => [h("button", { class: "pl" + (black(n) ? " bk" : "") + (n % 12 === 0 ? " c" : ""), title: T("patHear"), onclick: () => ps.input(n) }, nn(n)),
      ...Array.from({ length: cols }, (_, sx) => { const el = h("div", { "data-s": sx, "data-n": n }); cells.set(sx + "," + n, el); return el; })]));
  paint(view);
  const onStep = (sx) => { grid.querySelectorAll(".ph").forEach((el) => el.classList.remove("ph")); if (sx >= 0) grid.querySelectorAll(`[data-s="${sx}"],[data-col="${sx}"]`).forEach((el) => el.classList.add("ph")); };
  if (patPrev.playing && patPrev.key === c.key) patPrev.onStep = onStep;
  const outside = g0.notes.filter((x) => x.n < ps.base || x.n > ps.base + 24).length;
  const lens = [...new Set([4, 8, 12, 16, 24, 32, 48, 64, 96, 128, view.len])].sort((a, b) => a - b);
  const piano = h("div", { class: "piano" }, Array.from({ length: 25 }, (_, i) => ps.kbd + i).filter((n) => n <= 127).map((n) =>
    h("button", { class: black(n) ? "bk" : "", title: T("patKeyTip", { n: nn(n) }), "aria-label": nn(n), onpointerdown: (e) => { e.preventDefault(); ps.input(n); } }, n % 12 === 0 ? nn(n) : "")));
  const playing = patPrev.playing && patPrev.key === c.key;
  return [
    h("div", { class: "row patbar" },
      h("button", { class: "small" + (playing ? " primary" : ""), disabled: !pat.length,
        onclick: () => { if (playing) patPrev.stop(); else { patPrev.key = c.key; patPrev.onStep = onStep; patPrev.start(c.get, c.opts); } render(); } }, playing ? "■ " + T("patStop") : sy("▶ " + T("patPlay"))), pHelp("pat.play", T("patPlay")),
      ps.rec ? null : [h("button", { class: "small", onclick: recStart }, sy("● " + T("patRec"))), pHelp("pat.rec", T("patRec"))],
      ps.rec ? null : [h("button", { class: "small", onclick: rtStart }, sy("◉ " + T("patRt"))), pHelp("pat.rt", T("patRt"))],
      pField(T("patLen"), sel(lens.map((v) => [v, String(v)]), view.len, (v) => { const g = empty ? view : PG.decode(pat); commit(PG.setLen(g, v)); }, { disabled: ps.rec }), "pat.len"),
      pField(T("patStepLen"), sel([1, 2, 3, 4, 6, 8, 16].map((v) => [v, String(v)]), ps.step, (v) => { ps.step = v; }), "pat.stepLen"),
      h("span", { class: "f hg" }, h("span", {}, T("patOct")), pHelp("pat.oct", T("patOct")), h("span", { class: "row tight" },
        h("button", { class: "small", "aria-label": T("patDown"), title: T("patDownTip"), disabled: ps.base <= 0, onclick: () => { ps.base = Math.max(0, ps.base - 12); render(); } }, ic("dn")),
        h("button", { class: "small", "aria-label": T("patUp"), title: T("patUpTip"), disabled: ps.base >= 103, onclick: () => { ps.base = Math.min(103, ps.base + 12); render(); } }, ic("up")))),
      ps.rec ? null : [h("button", { class: "small", disabled: !pat.length, onclick: () => { save([]); patPrev.stop(); render(); } }, T("patEmptyIt")), pHelp("pat.clear", T("patEmptyIt"))],
      ps.rec ? null : [h("label", { class: "btn small" }, h("span", {}, T("midImport")),
        h("input", { type: "file", accept: ".mid,.midi,audio/midi", hidden: true, onchange: (e) => { const f = e.target.files[0]; e.target.value = ""; if (f) midOpen(f); } })), pHelp("pat.import", T("midImport"))],
      h("span", { class: "note" }, h("b", { class: pat.length >= maxEv ? "full" : "" }, T("patCount", { n: pat.length, m: maxEv, s: g0.len })), c.rate ? [" · ", T("patRate", { r: c.rate })] : null)),
    ps.rec && ps.rt ? h("div", { class: "patrec" }, h("p", { class: "note" }, h("b", {}, sy("◉ " + (ps.msg || T("patRtOn"))))),
      h("div", { class: "row hg" }, h("button", { class: "small primary", onclick: () => recEnd(true) }, T("done")), h("button", { class: "small", onclick: () => recEnd(false) }, T("patCancel")), pHelp("pat.rtKeys", T("patRt"))))
    : ps.rec ? h("div", { class: "patrec" },
      h("p", { class: "note" }, h("b", {}, sy("● " + T("patRecOn", { n: ps.cur + 1 }))), " ", T("patRecHelp")),
      h("div", { class: "row hg" },
        h("button", { class: "small", onclick: ps.rest }, T("patRest") + " (␣)"),
        h("button", { class: "small", disabled: !PG.noteAt(PG.decode(pat), ps.cur - 1), onclick: ps.tie }, T("patTie") + " (-)"),
        h("button", { class: "small", disabled: !ps.hist.length, onclick: ps.undo }, T("patUndo") + " (⌫)"),
        h("button", { class: "small primary", onclick: () => recEnd(true) }, T("done")),
        h("button", { class: "small", onclick: () => recEnd(false) }, T("patCancel")), pHelp("pat.recKeys", T("patRec")))) : null,
    ps.mid && !ps.rec ? h("div", { class: "row midrow" },
      h("span", { class: "note" }, T("midFrom", { f: ps.mid.file })),
      pField(T("midTrack"), sel(ps.mid.m.tracks.map((x, i) => [i, `${x.name} (${x.notes.length})`]), ps.mid.tr, (v) => { ps.mid.tr = v; midApply(); }), "pat.midTrack"),
      pField(T("midStep"), sel(STEPV.map((v, i) => [i, v]), STEPV.indexOf(ps.mid.step), (v) => { ps.mid.step = STEPV[v]; midApply(); }), "pat.midStep"),
      pField(T("midRange"), h("select", { onchange: (e) => { ps.mid.part = e.target.value; midApply(); } },
        opt("auto", T("midAuto"), ps.mid.part), opt("all", T("midAll"), ps.mid.part), opt("bars", T("midManual"), ps.mid.part)), "pat.midRange"),
      ps.mid.part === "all" ? null : pField(T("midRgFrom"), h("input", { type: "number", min: 1, max: midBars(ps.mid), value: ps.mid.a,
        onchange: (e) => { ps.mid.part = "bars"; ps.mid.a = Math.max(1, Math.min(midBars(ps.mid), +e.target.value || 1)); ps.mid.b = Math.max(ps.mid.a, ps.mid.b); midApply(); } }), "pat.midFrom"),
      ps.mid.part === "all" ? null : pField(T("midRgTo"), h("input", { type: "number", min: 1, max: midBars(ps.mid), value: ps.mid.b,
        onchange: (e) => { ps.mid.part = "bars"; ps.mid.b = Math.max(ps.mid.a, Math.min(midBars(ps.mid), +e.target.value || 1)); midApply(); } }), "pat.midTo"),
      pField(T("midLow"), sel([[0, "—"], ...Array.from({ length: 8 }, (_, k) => [24 + 12 * k, nn(24 + 12 * k)])], ps.mid.low, (v) => { ps.mid.low = v; midApply(); }), "pat.midLow"),
      pField(T("midLong"), sel([[0, T("midLongOff")], [1, "1 " + T("midBars")], [2, "2 " + T("midBars")], [4, "4 " + T("midBars")]], ps.mid.long, (v) => { ps.mid.long = v; midApply(); }), "pat.midLong"),
      ps.mid.rep && ps.mid.rep.dn && c.slot >= 0 ? h("label", { class: "f row" }, h("input", { type: "checkbox", checked: !!ps.mid.chainVar,
        onchange: (e) => { ps.mid.chainVar = e.target.checked; midApply(); } }), h("span", {}, T("midChainVar")), pHelp("pat.midChain", T("midChainVar"))) : null,
      h("button", { class: "small", onclick: () => { ps.mid = null; render(); } }, T("done")), pHelp("pat.midDone", T("done"))) : null,
    ps.msg ? h("p", { class: "patmsg" }, ps.msg) : pat.length >= maxEv ? h("p", { class: "patmsg" }, T("patFull64", { n: maxEv })) : null,
    outside ? h("p", { class: "note" }, T("patOutside", { n: outside })) : null,
    h("div", { class: "hg" }, h("div", { class: "pscroll" }, grid), h("p", { class: "note" }, T(ps.rec ? "patPianoRec" : "patGridHelp"), pHelp("pat.grid", T("patGridName")))),
    h("div", { class: "row tight hg" },
      h("button", { class: "small", disabled: ps.kbd <= 0, onclick: () => { ps.kbd = Math.max(0, ps.kbd - 12); render(); } }, ic("lf"), " " + nn(Math.max(0, ps.kbd - 12))),
      piano,
      h("button", { class: "small", disabled: ps.kbd >= 96, onclick: () => { ps.kbd = Math.min(108, ps.kbd + 12); render(); } }, sy(nn(Math.min(108, ps.kbd + 12)) + " ▶")), pHelp("pat.piano", T("patPiano")))];
}
const patOpts = (s, d) => () => { const q = sed && sed.desc[18]; return { bpm: s ? s.bpm : 120, rate: q && q.names.length && d ? q.names[d.p[18] - q.min] : "1/16", oct: d ? d.p[19] : 1, gate: d ? d.p[20] : 96 }; };
const patSummary = (ev) => { const g = PG.decode(ev); return T("patSum", { n: ev.length, s: g.len }); };
// a song's sound: which bank pattern it plays (or none), and that pattern's grid right there
// (2.0, Jim 2026-12-18) a place of a v5 song keeps its pattern in the song (pl[n].pat) and plays it only with MODE PAT (the song's arp for that
// place): the sound page of a song's place assigns both. A USER sound opened from the Sounds tab keeps no pattern.
const v5Place = () => (is20() && ed5 && st.songs[ed5.slot] && st.songs[ed5.slot].v5 && st.songs[ed5.slot].v5.pl[ed5.n] ? { s: st.songs[ed5.slot], n: ed5.n, x: st.songs[ed5.slot].v5.pl[ed5.n] } : null);
// (QW-31-P2) the sound page of a song's place remembers the pattern and MODE PAT the place had when it opened (first change only):
// "Undo changes" and "Discard" put them back
function pat5Save(song, n) {
  if (!sed || sed.pat5) return;
  const x = song.v5.pl[n], j = arpIx5(song, n);
  sed.pat5 = { slot: song.slot, n, pat: x.pat, mpat: !!x.mpat, arp: j >= 0 ? song.v5.arp[j].slice() : null };
}
function pat5Restore() {
  const p = sed && sed.pat5, song = p && st.songs[p.slot];
  if (!song || !song.v5 || !song.v5.pl[p.n]) { if (sed) sed.pat5 = null; return; }
  ch5(song, () => {
    song.v5.pl[p.n].pat = p.pat;
    if (p.mpat) { if (setMpat5(song, p.n, true) && p.arp) { const j = arpIx5(song, p.n); if (j >= 0) song.v5.arp[j] = p.arp.slice(); } } else setMpat5(song, p.n, false);
  });
  sed.pat5 = null;
}
function patEditor(s, k, d) {
  const v5 = v5Place();
  if ((s.slot === "U" && !v5) || s.slot === "YE") return null;                // (a USER sound keeps no pattern: only songs do)
  if (v5) {
    const song = v5.s, n = v5.n, x = v5.x, on = !!x.mpat;
    const head5 = [h("legend", {}, T("patTitle"), hq("sed.pat", T("patTitle"))),
      on ? h("p", { class: "note" }, T("patOn5")) : h("p", { class: "note warn" }, T(x.pat ? "patOff5" : "patOff5n"), " ",
        hp(h("button", { class: "small primary", onclick: () => { pat5Save(song, n); ch5(song, () => { setMpat5(song, n, true); }); render(); } }, T("patUse")), "sed.patUse"))];
    if (!patBankOk()) return h("fieldset", { class: "pg pat" + (on ? "" : " off") }, head5, h("p", { class: "note warn" }, T("patNoBank")));
    const bank = decodePats(st.pbank), slot = x.pat ? x.pat - 1 : -1;
    const point = (v) => { ch5(song, () => { pat5Save(song, n); x.pat = v >= 0 ? v + 1 : 0; setMpat5(song, n, v >= 0, "v5NoArpPat"); }); render(); };
    const pick = (v) => { if (v === -2) { const f = patFree5(); if (f < 0) { patSt.set("sndmsg", T("patBankFull")); render(); return; } point(f); } else point(v); };
    const msg = patSt.get("sndmsg"); patSt.delete("sndmsg");
    return h("fieldset", { class: "pg pat" + (on ? "" : " off") }, head5,
      h("div", { class: "row" },
        hp(h("label", { class: "f" }, h("span", {}, T("patWhich")),
          sel([[-1, T("patNone")], ...bank.map((p, i) => [i, pLabel(i) + (p ? " · " + patSummary(p) : " · " + T("patEmptySlot"))]), [-2, "+ " + T("patNew")]], slot, pick)), "sed.patWhich"),
        hp(h("button", { class: "small ghost", onclick: () => { tab = "patterns"; patTab.sel = slot >= 0 ? slot : patTab.sel; render(); } }, T("patAll")), "sed.patAll")),
      msg ? h("p", { class: "patmsg" }, msg) : null,
      slot < 0 ? h("p", { class: "note" }, T("patNoneNote")) : null);
  }
  const on = d.p[17] === AM_PAT, q = sed.desc[18], rateName = q && q.names.length ? q.names[d.p[18] - q.min] : "";
  const head = [h("legend", {}, T("patTitle"), hq("sed.pat", T("patTitle"))),
    on ? h("p", { class: "note" }, T("patOn", { r: rateName })) : h("p", { class: "note warn" }, T("patOff"), " ",
      hp(h("button", { class: "small primary", onclick: () => { d.p[17] = AM_PAT; sedLive(17, AM_PAT); render(); } }, T("patUse")), "sed.patUse"))];
  if (!patBankOk()) return h("fieldset", { class: "pg pat" + (on ? "" : " off") }, head, h("p", { class: "note warn" }, T("patNoBank")));
  if (k >= LNP.SND) return h("fieldset", { class: "pg pat" + (on ? "" : " off") }, head, h("p", { class: "note" }, T("patRefSound")));
  const bank = decodePats(st.pbank), pref = prefOf(s, k), slot = pref ? pref - 1 : -1;
  const others = slot >= 0 ? patUses(slot).filter((u) => !(u.s === s && u.k === k)) : [];
  const pick = (v) => { if (v === -2) { const f = patFree(); if (f < 0) { patSt.set("sndmsg", T("patBankFull")); render(); return; } patPoint(s, k, f); } else patPoint(s, k, v);
    if (v !== -1 && d.p[17] !== AM_PAT) { d.p[17] = AM_PAT; sedLive(17, AM_PAT); }      // (QW-31-P5: a pattern chosen here plays: ARP MODE goes to PAT as in 2.0)
    touched(); render(); };
  const copy = () => { const f = patFree(); if (f < 0) { patSt.set("sndmsg", T("patBankFull")); render(); return; } st.pbank = putPat(st.pbank, f, bank[slot] || []); patPoint(s, k, f); touched(); render(); };
  const msg = patSt.get("sndmsg"); patSt.delete("sndmsg");
  return h("fieldset", { class: "pg pat" + (on ? "" : " off") }, head,
    h("div", { class: "row" },
      hp(h("label", { class: "f" }, h("span", {}, T("patWhich")),
        sel([[-1, T("patNone")], ...bank.map((p, i) => [i, pLabel(i) + (p ? " · " + patSummary(p) : " · " + T("patEmptySlot"))]), [-2, "+ " + T("patNew")]], slot, pick)), "sed.patWhich"),
      slot >= 0 && others.length ? hp(h("button", { class: "small", title: T("patCopyTip"), onclick: copy }, T("patCopyMine")), "sed.patCopy") : null,
      hp(h("button", { class: "small ghost", onclick: () => { tab = "patterns"; patTab.sel = slot >= 0 ? slot : patTab.sel; render(); } }, T("patAll")), "sed.patAll")),
    msg ? h("p", { class: "patmsg" }, msg) : null,
    slot >= 0 && others.length ? h("p", { class: "note" }, T("patShared2", { p: pLabel(slot), c: others.length })) : null,
    slot < 0 ? h("p", { class: "note" }, T("patNoneNote")) :
      patGrid({ key: "snd", id: `${s.slot}:${k}:${slot}`, slot, get: () => (decodePats(st.pbank)[slot] || []).slice(), save: (ev) => patBankSave(slot, ev), opts: patOpts(s, d), rate: rateName }));
}
// the Patterns tab: the bank P01..P24, which sounds play each, and the grid of the one picked
const patTab = { sel: 0 };
function patternsTab() {
  const editTitle = T("patEditing", { p: pLabel(patTab.sel) });
  const card = (title, ...body) => h("section", { class: "card" }, h("h2", {}, title, pHelp(title === editTitle ? "pat.edit" : "pat.card", title)), ...body);
  if (!dev) return [card(T("patsTitle", { p: pLabel(patL().NPAT - 1) }), h("p", { class: "note" }, T("usersNeedsDevice")))];
  if (!patBankOk()) return [card(T("patsTitle", { p: pLabel(patL().NPAT - 1) }), h("p", { class: "note warn" }, T("patNoBank")))];
  const bank = decodePats(st.pbank), i0 = patTab.sel;
  const clear = (i) => {
    const u = patUses(i);
    if (!confirm(u.length ? T("patClearUsedQ", { p: pLabel(i), c: u.length }) : T("patClearQ", { p: pLabel(i) }))) return;
    st.pbank = putPat(st.pbank, i, null);
    for (const x of u) patPoint(x.s, x.k, -1);
    touched(); render();
  };
  const copy = (i) => { const f = patFree(); if (f < 0) { alert(T("patBankFull")); return; } st.pbank = putPat(st.pbank, f, bank[i]); patTab.sel = f; touched(); render(); };
  const rows = bank.map((p, i) => {
    const u = usesText(i);
    return h("tr", { class: i === i0 ? "sel" : "" },
      h("td", { class: "n" }, h("b", {}, pLabel(i))),
      h("td", {}, p ? [patSummary(p), patNext(i) >= 0 ? sy(" → " + pLabel(patNext(i))) : ""] : h("span", { class: "note" }, T("patEmptySlot"))),
      h("td", { class: "note" }, u.length ? u.join(", ") : "—"),
      h("td", { class: "r" },
        h("button", { class: "small" + (i === i0 ? " primary" : ""), onclick: () => { patTab.sel = i; render(); } }, T(p ? "patEditBtn" : "patNew")),
        p ? h("button", { class: "small", title: T("patCopyTip2"), onclick: () => copy(i) }, T("copy")) : null,
        p || u.length ? h("button", { class: "small danger", title: T("patClearTip2"), "aria-label": T("patClearTip"), onclick: () => clear(i) }, "X") : null));
  });
  return [card(T("patsTitle", { p: pLabel(patL().NPAT - 1) }), h("p", { class: "note" }, T("patsNote", { n: patL().EVN })),
      h("div", { class: "tablewrap", style: "overflow-x:auto;max-width:100%" }, h("table", { class: "snd pats" }, h("thead", {}, h("tr", {}, [["patThPat", "pat.thPat"], ["patThContent", "pat.thContent"], ["patThUsed", "pat.thUsed"], ["patThActs", "pat.thActs"]].map(([k, id]) => h("th", {}, T(k), pHelp(id, T(k)))))), h("tbody", {}, rows)))),
    card(T("patEditing", { p: pLabel(i0) }), h("div", { class: "sed" }, h("fieldset", { class: "pg pat" },
      usesText(i0).length ? h("p", { class: "note" }, T("patUsedBy", { u: usesText(i0).join(", ") })) : null,
      bank[i0] && patL() === PBANK_L.old ? h("div", { class: "row" }, pField(T("patNext"),
        sel([[-1, T("patNextNone")], ...bank.map((p, i) => [i, pLabel(i) + (p ? " · " + patSummary(p) : " · " + T("patEmptySlot"))]).filter(([i]) => i !== i0 && bank[i])],
          patNext(i0), (v) => { setPatNext(i0, v); touched(); render(); }), "pat.next"), h("span", { class: "note" }, T("patNextNote"))) : null,
      patGrid({ key: "bank", id: i0, slot: i0, get: () => (decodePats(st.pbank)[i0] || []).slice(), save: (ev) => patBankSave(i0, ev), opts: patOpts(null, null), rate: "" }))))];
}
// the arpeggiator: MODE and RATE as buttons (the unit's own names), the rest as knobs; its pattern right after it
function arpPanel(title, ids, ctl, d, s) {
  const seg = (id) => {
    const q = sed.desc[id];
    if (!q || !q.names.length) return ctl(id);
    return h("div", { class: "f seg-f" }, h("span", {}, q.label),
      h("div", { class: "seg" }, q.names.map((n, i) => h("button", { class: d.p[id] === q.min + i ? "on" : "", "aria-pressed": String(d.p[id] === q.min + i),
        onclick: () => { d.p[id] = q.min + i; sedLive(id, q.min + i); if (id === 17 && q.min + i !== AM_PAT) patPrev.stop(); render(); } }, n))));
  };
  const off = d.p[17] === 0;
  return [h("fieldset", { class: "pg arp" }, h("legend", {}, title),
    seg(17), off ? h("p", { class: "note" }, T("arpOff")) : [arpPic(ids, d), seg(18), h("div", { class: "knobs" }, ids.filter((i) => i > 18).flatMap((i) => ctl(i) || []))]),
    patEditor(s, sed.k, d)];
}
const sedLive = (id, v) => sed && sed.live && sed.live(id, v);
const redrawViz = (x) => { if (x && x.redraw) for (const f of x.redraw) f(); };
function arpPic(ids, d) {                                   // (0.19) the order the mode plays a chord in
  if (!sed.gOf) return null;
  const q = sed.desc[17], v = VZ.arpViz(sed.gOf(ids), () => (q && q.names.length ? q.names[d.p[17] - q.min] : AMODE[d.p[17]]) || "");
  v.draw(); sed.redraw.push(v.draw);
  return h("div", { class: "viz arpv", title: T("arpPicT") }, v.el);
}
// (2.0) a select that looks as a value cell: the cell shows the value as text, a transparent <select> over it opens the native menu
const selCell = (label, vals, cur, onchange) => {
  const txt = h("div", { class: "vcval" }, (vals.find(([v]) => v === cur) || [0, ""])[1]);
  return h("label", { class: "vc vc-sel" }, h("span", { class: "vclab" }, label), txt,
    h("select", { class: "vcsel", onchange: (e) => { txt.textContent = e.target.options[e.target.selectedIndex].text; onchange(+e.target.value); } }, vals.map(([v, l]) => opt(v, l, cur))));
};
// (UX, paginas-y-perillas-2.6) the titles of the pages an engine has past EDIT 1 and 2; gFenv: the third row of ENV (FLT, but J-CZ1's); gOwn: what only the editor shows
const PAGES26 = { "J-MINI": { gMore: "OSC 3" }, "J-PRO": { gMore: "MORE" }, "J-106": { gMore: "MORE" }, "J-CZ1": { gMore: "LINE 2", gFenv: "DCW", gOwn: "LINES" },
  "J-C80": { gMore: ["COLOR", "RING MOD"], gOwn: "RING ENV" }, "J-8": { gMore: ["MOD", "MORE"] }, "J-OBX": { gMore: ["MOD", "MORE"] }, "J-DX7": { gOwn: "OPS" } };
function soundEditor(s) {
  const d = sed.d, se = sed.se, busy = sed.busy;
  if (busy || !sed.desc) return h("div", { class: "sed" }, h("p", { class: "note" }, T("soundLoading")));
  sed.waitEl = h("p", { class: "note sedwait", role: "status", hidden: !(unitBusy() && sed.fly && sed.fly.size) }, T("sedWaitSend"));
  const live = (id, v) => {                              // the latest value of a control goes to the FM-1 (as you move it)
    sed.want = sed.want || {}; sed.fly = sed.fly || new Set();
    sed.want[id] = v; (sed.edited = sed.edited || new Set()).add(id);
    if (unitBusy() && sed.waitEl) sed.waitEl.hidden = false;   // (QW-31-S5: a Send / Read is running: these changes wait for it)
    if (sed.fly.has(id)) return;
    sed.fly.add(id);
    const x = sed;
    clearTimeout(x.settle);
    sq(async () => {
      try { while (x.want[id] !== undefined) { const w = x.want[id]; delete x.want[id]; await x.se.set(x.d, id, w); } }
      finally { x.fly.delete(id); if (!x.fly.size && x.waitEl) x.waitEl.hidden = true; }                        // (QW-31-S3: a control whose write got no answer must not stay "in flight")
      touched(); redrawViz(x); if (sed === x && x.abn) x.abn();
      if (ownOn(x.d)) settle(x);
      if (x.d.kind !== 1 || id < st.info.pe0 || id === OWN.VINT || sed !== x) return;   // an engine id: the engine may rename or hide its others
      const ids = [...Array.from({ length: 8 }, (_, i) => st.info.pe0 + i), ...(ownOn(x.d) ? Object.keys(x.desc).map(Number).filter((i) => i >= OWN.ID0 && x.desc[i] && x.desc[i].max > x.desc[i].min) : [])], nd = await x.se.describe(x.d.engine, ids, true);
      if (sed === x && ids.some((i) => JSON.stringify(nd[i]) !== JSON.stringify(x.desc[i]))) { Object.assign(x.desc, nd); render(); }
    });
  };
  // (2.6) a value can move others of its engine on the unit (J-DX7: PTCH brings the voice's ALG and FB; J-CZ1: the first touch of the DCW's
  // envelope takes the volume's): once the hand is off the knob, the track is read and the sound is what the unit has
  const settle = (x) => {
    clearTimeout(x.settle);
    x.settle = setTimeout(() => {
      if (sed !== x) return;
      if (x.fly.size || document.querySelector(".sed :active")) { settle(x); return; }
      sq(async () => {
        if (sed !== x) return;
        const now = await x.se.dump(x.t), p = now.p;
        if (now.engine !== x.d.engine) return;                // (QW-26-1: the unit plays another in its place: not this sound's values)
        if (sed !== x || x.fly.size || p.length <= OWN.ID0) return;
        const ch = p.map((v, i) => i).filter((i) => p[i] !== x.d.p[i] && i !== 40);
        if (ch.length) { for (const i of ch) x.d.p[i] = p[i]; touched(); render(); }
      });
    }, 350);
  };
  // (help) a value cell's words: the engine's own setting (help.sed.p.<ENGINE>.<0..7>, the manual's tables), what an envelope / LFO sends to the filter or shape in this engine
  // (help.sed.m.<ENGINE>.<id>), or the common one by its id (help.sed.id.<id>); the first that has a text
  const eName = d.kind === 1 ? st.info.engines[d.engine] || "" : "";
  const cellHelp = (el, id) => {
    const pe0 = st.info.pe0, ids = [];
    if (d.kind === 2 && id === pe0) ids.push("sed.kit");
    else if (id === OWN.VINT) ids.push("sed.id.96");
    else if (id >= pe0) ids.push(`sed.p.${eName}.${id - pe0}`, `sed.p.${oldName(eName)}.${id - pe0}`);   // (2.6: past the eight, 8..31)
    else { if (eName) ids.push(`sed.m.${eName}.${id}`, `sed.m.${oldName(eName)}.${id}`); ids.push("sed.id." + id); }
    for (const k of ids) { hp(el, k, { corner: true }); if (el.dataset.help) break; }
    return el;
  };
  // (2.7) J-PRO as its panel: groups of the original's switches, dials over more than a value (jpro27.js); what each one moves goes to the unit value by value
  const jp = eName === "J-PRO" && ownOn(d) && is27u(st.info);
  const jpSet = (f) => { const p = d.p.slice(); f(p); let n = 0; p.forEach((v, i) => { if (v !== d.p[i]) { d.p[i] = v; live(i, v); n++; } }); if (n) redrawViz(sed); return n; };
  // (Jim, 24-dic) the engine's panel drawn as the original's (js/panel.js): the same values, in its sections; its cells are the ones below, with a knob on them
  const hasPanel = d.kind === 1 && is27u(st.info) && ownOn(d) && !!PN.PANELS[eName] && (eName !== "J-PRO" || jp), panelOn = hasPanel && (localStorage.getItem("lnp-ed-panel") || (s.slot === "YE" ? "1" : "0")) === "1"; let kn = VZ.knob;
  const viewCtl = () => (hasPanel ? h("div", { class: "pview", role: "group", "aria-label": T("pnView") }, [["1", "pnPanel"], ["0", "pnGraphs"]].map(([v, k]) => h("button", { class: "small" + (panelOn === (v === "1") ? " on" : ""), "aria-pressed": panelOn === (v === "1") ? "true" : "false", onclick: () => { localStorage.setItem("lnp-ed-panel", v); render(); } }, T(k)))) : null);
  const panel = () => {
    const jpGo = (f) => { if (jpSet(f)) render(); }, desc = (id) => { const q = sed.desc[id]; return id === P_TRANS ? q || { min: -24, max: 24, names: [] } : q && q.label && q.max > q.min ? q : null; }, put = (id, x, still) => { d.p[id] = x; live(id, x); redrawViz(sed); if (!still) render(); };
    try {
      return PN.draw(eName, { h, rel: is28u() ? 28 : 27, wheel: st.info.board === 1 || s.slot === "YE", desc, put, get: (id) => d.p[id],
        cell: (label, key, skin) => {
          const q = typeof key === "number" ? desc(key) : null; if (typeof key === "number" && !q) return null; kn = { f: PN.fader, b: PN.drawbar }[skin] || PN.knob;
          const el = q && q.names.length ? cellHelp(kn({ ...q, label }, d.p[key], (x) => put(key, x, true)), key) : jp && (JP.DIAL[key] || key >= 64 || key === 5) ? jpCell([key, label]) : [].concat(ctl(key) || [])[0];
          if (!el) return null; const l = el.querySelector(".vclab"); if (l) l.textContent = label; el.setAttribute("aria-label", label); return el;
        },
        turn: (label, words, i, set) => PN.knob({ min: 0, max: words.length - 1, names: words, label }, i, set),
        sw: (key) => { const g = JP.SW[key]; return { mask: g.get(d.p), old: g.old && g.old(d.p), flip: (i) => jpGo((p) => g.set(p, g.get(p) ^ (1 << i))) }; },
        voice: () => { const q = sed.desc[37], at = (re) => q.names.findIndex((n) => re.test(n)), u = at(/^UNI/i), v = d.p[37] - q.min; return { on: v === u, word: v === u || v === at(/^POLY/i) ? null : q.names[v], flip: () => put(37, q.min + (v === u ? Math.max(0, at(/^POLY/i)) : u)) }; } });
    } finally { kn = VZ.knob; }
  };
  const jpCell = ([key, label]) => {
    const tip = (el, k) => el.classList.remove("vc-txt") || hp(el, "sed.jp." + k, { corner: true });
    if (typeof key === "number") { const q = sed.desc[key]; return q && q.max > q.min ? tip(kn({ ...q, text: (x) => JP.panelText(q, x), label, short: label, orig: sed.snap && sed.snap.p ? sed.snap.p[key] : undefined }, d.p[key], (x) => { d.p[key] = x; live(key, x); redrawViz(sed); }), key) : h("span", { class: "vcnone", "aria-hidden": "true" }); }
    const dl = JP.DIAL[key], sw = JP.SW[key];
    if (dl) return tip(kn({ min: dl.min || 0, max: dl.max, mid: dl.min, names: [], label, short: label, def: dl.def, text: dl.text, orig: sed.snap && sed.snap.p ? dl.get(sed.snap.p) : undefined }, dl.get(d.p), (x) => jpSet((p) => dl.set(p, x))), key);
    const m = sw.get(d.p), old = sw.old && sw.old(d.p);
    return tip(h("div", { class: "vc jpsw", role: "group", "aria-label": label, "data-jp": key }, h("span", { class: "vclab" }, label + (old ? " " + old : "")), h("span", { class: "opbs", style: `grid-template-columns:repeat(${sw.n.length},1fr)` }, sw.n.map((n, i) => {
      const on = !!(m >> i & 1), w = sw.n.length === 1 ? (old || (on ? "ON" : "OFF")) : n;
      return h("button", { class: "opb" + (on ? " on" : ""), type: "button", "aria-pressed": on ? "true" : "false", title: `${label}: ${n} ${on ? "ON" : "OFF"}`, onclick: () => { if (jpSet((p) => sw.set(p, sw.get(p) ^ (1 << i)))) render(); } }, w);
    }))), key);
  };
  const ctl = (id, scc) => {
    if (id && id.jp !== undefined) return id.jp ? jpCell(id.jp) : h("span", { class: "vcnone", "aria-hidden": "true" });
    if (id === P_FTYPE && d.kind === 1 && d.engine !== 0) return null;   // (QW-27-06: the filter's TYPE is ANALOG's; no other engine reads it)
    if (jp && id === 5) return null;                       // (ENV AMOUNT: with the filter's, as on the unit's panel)
    if (jp && id === 10) {                                 // (WAVE: the common one or, set by SHAPE, the switches': one cell says which)
      const w = JP.lfoWord(d.p), q = sed.desc[id], cur = w ? w.wave ?? -1 : d.p[id];
      return [cellHelp(selCell(fullLabel(q.label, scc, lang), [...(cur === -1 ? [[-1, w.word]] : []), ...q.names.map((n, i) => [q.min + i, n])], cur, (x) => { if (x >= 0 && jpSet((p) => JP.setWave(p, x))) render(); }), id)];
    }
    if (id === P_AT && st.info.pe0 > P_AT) {               // AFTERTOUCH: one packed value, three fields
      const a = atUnpack(d.p[id]), put = (ch) => { const v = atPack({ ...atUnpack(d.p[id]), ...ch }); d.p[id] = v; live(id, v); };
      return [hp(selCell(T("atSens"), [[0, T("off")], ...Array.from({ length: 10 }, (_, i) => [i + 1, String(i + 1)])], a.sens, (v) => { put({ sens: v }); }), "sed.at.sens", { corner: true }),
        hp(selCell(T("atDest"), AT_DEST.map((n, i) => [i, n]), a.dest, (v) => { put({ dest: v }); }), "sed.at.dest", { corner: true }),
        hp(h("label", { class: "f knob" }, h("span", {}, T("atAmt"), " ", h("output", {}, String(a.amt))),
          h("input", { type: "range", min: -64, max: 63, value: a.amt, oninput: (e) => { e.target.previousSibling.lastChild.textContent = e.target.value; put({ amt: +e.target.value }); } })), "sed.at.amt")];
    }
    const q = ye ? sed.desc[id] : descNow(sed.desc[id], id, d.p);
    if (!q || !q.label || q.max <= q.min) return q && q.none ? h("span", { class: "vcnone", "aria-hidden": "true" }) : null;   // (its place on the unit's page stays, empty)
    if (eName === "J-DX7" && id >= OWN.ID0 && id < OWN.VINT) {              // (OP and ON/OFF are the unit's window on OFF, a bit an operator: here the six at once)
      if (id !== OWN.ID0 + 12) return null;
      return [cellHelp(h("div", { class: "vc opsw", role: "group", "aria-label": T("opsOn") }, h("span", { class: "vclab" }, T("opsOn")), h("span", { class: "opbs" }, range6.map((k) => {
        const on = !(d.p[id] & (1 << k));
        return h("button", { class: "opb" + (on ? " on" : ""), type: "button", "aria-pressed": on ? "true" : "false", title: `OP${k + 1} ${on ? "ON" : "OFF"}`, onclick: () => { d.p[id] ^= 1 << k; live(id, d.p[id]); render(); } }, String(k + 1));
      }))), id)];
    }
    const v = d.p[id], full = id >= 54 && id <= 56 && q.label.trim().toUpperCase() === "INS" ? "INS " + "ABC"[id - 54] : fullLabel(q.label, scc, lang), tip = (el) => { el.title = q.label.trim(); return cellHelp(el, id); };   // (2.0: plain words; the "?" in its corner says what it does: help.sed.*)
    if (q.fmt === 8 && q.names.length) { const nm = d.kind === 1 && is27u(st.info) ? panelName(eName, id, scc) : null, el = tip(selCell(nm || full, q.names.map((n, i) => [q.min + i, n]), v, (x) => { d.p[id] = x; live(id, x); if (FOLLOW.includes(id)) render(); else redrawViz(sed); })); if (nm && el.dataset.help) el.dataset.hname = nm; return el; }
    const text = eName === "J-DX7" && id === st.info.pe0 + 7 && GR ? (x) => GR.voiceName(x, gdata()) : undefined;   // (its voice by its name)
    if (d.kind === 1 && is27u(st.info)) {                  // (what the unit says: its panel's 0.0 .. 10, or its common pages' ms, Hz, %; js/say27.js)
      const nm = panelName(eName, id, scc), el = tip(kn({ ...q, text: text || sayer(eName, id, q, d.p, st.info.pe0, is28u()) || ((x) => pageText(q, x)), label: nm || full, short: q.label, orig: sed.snap && sed.snap.p ? sed.snap.p[id] : undefined }, v, (x) => { d.p[id] = x; live(id, x); redrawViz(sed); }));
      if (!text) el.classList.remove("vc-txt"); if (nm && el.dataset.help) el.dataset.hname = nm; return el;
    }
    // (a unit before 2.7, and the drums: every page as params.c param_format says it, js/unitsay.js; a YE as it was)
    const says = text || (is28u() && (q.fmt === 1 || q.fmt === 2) && !q.names.length ? (x) => unitText(q, x, true) : ye ? undefined : (x) => pageText(q, x)), el = tip(kn({ ...q, text: says, label: full, short: q.label, orig: sed.snap && sed.snap.p ? sed.snap.p[id] : undefined }, v, (x) => { d.p[id] = x; live(id, x); redrawViz(sed); }));   // (0.19: knobs, the pictures follow them)
    if (!text) el.classList.remove("vc-txt"); return el;
  };
  // (0.21.4, Jim: "where do I set how high or low it plays") TRANSPOSE / OCTAVE at the top of every engine's sound:
  // the sound's TRANS (28, semitones), with octave and semitone steps
  const transCtl = () => {
    const q = sed.desc[P_TRANS] || { min: -24, max: 24 }, v = d.p[P_TRANS] | 0;
    const set = (x) => { x = Math.max(q.min, Math.min(q.max, x)); if (x === d.p[P_TRANS]) return; d.p[P_TRANS] = x; live(P_TRANS, x); render(); };
    const b = (label, dv, tip, hid) => hp(h("button", { class: "small tbtn", title: tip, "aria-label": tip, disabled: v + dv < q.min || v + dv > q.max, onclick: () => set(v + dv) }, label), hid);
    return hp(h("span", { class: "chip trans", title: T("tipTrans") + (v ? " (" + v + " " + T("semis") + ")" : "") }, b("-", -1, T("tipSemiDn"), "sed.semiDn"),
      hp(h("output", { class: "tval", title: T("tipTrans0"), onclick: () => set(0) }, (v > 0 ? "+" : "") + v + " ST"), "sed.trans0"), b("+", 1, T("tipSemiUp"), "sed.semiUp")), "sed.trans");
  };
  // a group's values by the label the unit gives them (DESC), for the pictures
  const gOf = (ids) => (lb) => {
    for (const id of ids) {
      const q = sed.desc[id];
      if (!q || !q.label || q.label.trim().toUpperCase() !== lb) continue;
      const v = d.p[id], rg = q.max - q.min || 1, n = (v - q.min) / rg;
      return { v, n, min: q.min, b: q.min < 0 ? (v < 0 ? v / -q.min : v / (q.max || 1)) : n, name: q.names.length ? q.names[v - q.min] || "" : "" };
    }
    return null;
  };
  sed.redraw = [];
  // (2.0) the pictures drawn from the engine's own parameters (graphs.js: graphs(engine)): the ones of EDIT page 1 under the OSC cells,
  // page 2 under FILTER, the sound's own (page 0) and ENV / LFO in their row. A picture's reading goes to the panel's caption line
  const nowN = oldName(st.info.engines[d.engine]), en = d.kind === 1 && GR ? (GR.engineOf(nowN) ? nowN : !ownOn(d) && GR.engineOf(d.engine) ? d.engine : null) : null;   // (its name; the protocol number where the unit names it otherwise)
  const gdata = () => ({ fm6Bank: s.slot === "YE" ? (d.attach || []).map((a) => unb64(a.data)) : lib && lib.fm6 ? lib.fm6.slots : undefined });
  // (2.0) ONE table of the EDIT page titles (the team's): the arrays `pages` of the engines' gr-e-*.js, with the two that differ
  // (REZO: BODY | EXCT; CHIP in SID mode: page 2 = FILT)
  const pageTitle = (i) => {
    if (!en || !GR.ENGINES[en] || eName === "J-FISA") return "";
    if (en === "REZO") return ["BODY", "EXCT"][i];
    if (en === "CHIP" && i === 1 && (d.p[st.info.pe0] | 0) >= 5) return "FILT";
    return (GR.ENGINES[en].pages || [])[i] || "";
  };
  const PGCOL = { "sc-osc": "#6E9BE0", "sc-flt": "#6CBE8C", "sc-env": "#E3CF5C", "sc-lfo": "#E0664A" };
  const HOME = { "sc-osc": 1, "sc-flt": 2, "sc-env": "env", "sc-lfo": "lfo" };
  sed.gshow = sed.gshow || {};                                  // (the panel's pictures shown, by home: kept when the screen is redrawn)
  // a panel's pictures: the main ones (2 at most) always, the others as tabs in its header that take the second place (by a tap, or by touching
  // one of their cells: they stay when it is let go); one picture = full width, two = half and half; the reading goes in the header, right
  // (help) the "?" of a panel's header: the engine's own words for its page 1 / 2 (help.sed.pg.<ENGINE>.1), else the common ones
  const pgHelp = (scc, cap) => {
    const k = { "sc-osc": "1", "sc-flt": "2", "sc-env": "env", "sc-lfo": "lfo" }[scc];
    for (const id of [`sed.pg.${eName}.${k}`, `sed.pg.${oldName(eName)}.${k}`, `sed.pg.${k}`]) { const q = hq(id, cap); if (q) return q; }
    return null;
  };
  const gtHelp = (el, g) => { for (const k of [`sed.gt.${en}.${g.id}`, `sed.gt.${g.id}`]) { hp(el, k); if (el.dataset.help) break; } return el; };   // (help: what a picture shows, by engine)
  const grFor = (scc, title, cap) => {
    if (!en) return null;
    const home = HOME[scc], all = GR.graphs(en).filter((g) => g.home === home);
    if (!all.length) return null;
    const col = PGCOL[scc], main = all.filter((g) => g.main).slice(0, 2);
    let shown = (sed.gshow[home] || []).filter((id) => all.some((g) => g.id === id));
    if (!shown.length) shown = main.map((g) => g.id);
    const ws = all.map((g) => ({ g, cv: gtHelp(h("canvas", { class: "grc", "data-kind": g.id, role: "img", "aria-label": String(g.title || g.id).toUpperCase(), title: String(g.title || g.id).toUpperCase() + (g.why ? " · " + g.why : "") }), g) }));
    const grid = h("div", { class: "grs" }, ws.map((w) => w.cv)), ro = h("span", { class: "grro" });
    const tabs = all.length > 1 ? all.map((g) => gtHelp(h("button", { class: "grtab", type: "button", "data-g": g.id, onclick: () => show(g.id) }, tabLabel(g.title, lang)), g)) : [];
    const one = all.length === 1 && String(all[0].title).toUpperCase() !== String(scc === "sc-env" ? "ENV" : scc === "sc-lfo" ? "LFO" : title).toUpperCase() ? [h("span", { class: "grtab on one" }, tabLabel(all[0].title, lang))] : [];
    const head = h("div", { class: "grh", style: `--a:${col}` }, h("b", { class: "grt" }, cap), pgHelp(scc, cap), ...tabs, ...one, ro);
    const draw = () => {
      const rd = [];
      ws.forEach((w) => {
        const on = shown.includes(w.g.id);
        w.cv.style.display = on ? "" : "none";
        if (!on) return;
        const r = GR.draw(w.cv, en, eName === en ? d.p : GR.as25(eName, d.p, gdata()), w.g.id, { data: gdata(), color: col, law: eName === "J-106" ? J106_LAW : null, vals: { ...GR.ownOf(eName, d.p), ...(jp ? JP.picture(d.p) : {}) } });
        if (r && r.label) rd.push(String(r.label).toUpperCase());
      });
      grid.style.gridTemplateColumns = shown.length > 1 ? "1fr 1fr" : "1fr";
      head.querySelectorAll(".grtab[data-g]").forEach((t) => t.classList.toggle("on", shown.includes(t.dataset.g)));
      ro.replaceChildren(...sy(rd.join("  ·  ")));
    };
    const show = (id) => {
      if (shown.includes(id)) return;
      const first = shown.length ? shown[0] : main.length ? main[0].id : null;
      shown = first && first !== id ? [first, id] : [id]; sed.gshow[home] = shown; draw();
    };
    // touching a cell (k = the engine's value 0..7) brings the picture that waits for it
    const hook = (ctls, ks) => {
      const hit = (ev) => {
        let cell = ev.target;
        while (cell && cell !== ctls && !ks.has(cell)) cell = cell.parentNode;
        const k = ks.get(cell);
        if (k == null) return;
        const g = all.find((x) => !x.main && (x.trigger || []).includes(k));
        if (g) show(g.id);
      };
      ctls.addEventListener("pointerdown", hit, true); ctls.addEventListener("focusin", hit);
    };
    draw(); sed.redraw.push(draw); setTimeout(draw, 0);
    return { head, el: grid, hook };
  };
  const vizFor = (ids, scc) => {
    const eng = ids.filter((i) => i >= st.info.pe0 && i < st.info.pe0 + 8).length ? Array.from({ length: 8 }, (_, i) => st.info.pe0 + i) : null;
    const has = (lb) => ids.some((i) => sed.desc[i] && (sed.desc[i].label || "").trim().toUpperCase() === lb);
    const out = [];
    if (ids[0] === 1) out.push(VZ.envViz(gOf(ids)));
    else if (ids[0] === 9) out.push(VZ.lfoViz(gOf(ids)));
    else if (eng) {                                          // (each picture in the half of the engine's 8 that has its knob)
      const en = oldName(st.info.engines[d.engine]);
      if (has("ALG") && (en === "FM6" || en === "OPS4")) out.push(VZ.algViz(gOf(eng), en));
      if (has("SAWS")) out.push(VZ.sawsViz(gOf(eng)));
      else if (has("WAVE") || has("WAV") || has("WAVA") || has("OSC") || has("SHAPE")) out.push(VZ.oscViz(gOf(eng)));
      if (has("CUT") || has("CUTOFF") || has("FREQ")) out.push(VZ.filterViz(gOf(eng)));
      const mx = VZ.MIXES.find((l) => l.filter((x) => has(x)).length >= 2);
      if (mx) out.push(VZ.mixViz(gOf(eng), mx));
    }
    out.forEach((v) => { v.draw(); sed.redraw.push(v.draw); });
    return out.map((v) => v.el);
  };
  sed.gOf = gOf;
  sed.live = live;
  const titles = sed.names ? sed.names.titles : [];
  const groups = groupsFor(d.kind, st.info.pe0, AT_UI && st.info.board === 1, ownOn(d), !!st.info.vint).flatMap(([g, ids]) => (g === "gEngine" ? [[pageTitle(0) || titles[0] || T("gEngine"), ids.slice(0, 4), "sc-osc", g], [pageTitle(1) || titles[1] || T("gEngine"), ids.slice(4), "sc-flt", g]] : [[T(g), ids, { gEnv: "sc-env", gLfo: "sc-lfo", gFx: "sc-fx", gArp: "sc-arp", gVoice: "sc-voice", gSlicer: "sc-slc", gMix: "sc-mix", gAt: "sc-at", gMore: "sc-more", gFenv: "sc-fenv", gOwn: "sc-more" }[g] || "", g]]));
  const reload = (f) => sq(async () => { sed.busy = true; render(); await f(); await soundMeta(); sed.busy = false; render(); });
  const pick = (engine, preset) => reload(async () => {
    const old = sed.names && sed.names.list[d.preset];
    if (sed.edited) sed.edited.clear();                     // (the preset's own values now: the song keeps them by reference)
    delete d.anyPre;
    await se.preset(d, engine, preset);
    const nm = (await se.presetNames(d.engine)).list[d.preset];
    if (!d.name || d.name === cleanName(old || "", 8)) d.name = cleanName(nm || "", 8);
  });
  // (0.22, Jim 2026-12-13, way 1) since 1.1 a song keeps of its own sound only the level and pan (and the arp with its
  // pattern, MODE PAT: lnp_song_prm): the rest is its USER sound's or preset's as it is now. So in a song only those;
  // the sound itself is edited in the Sounds tab (its USER place), and every song that plays it follows
  if (s.slot !== "U" && s.slot !== "YE" && d.kind === 1 && mixOnly()) {
    const ui = d.user ? d.user - 1 : -1, ur = ui >= 0 && users && users.recs ? users.recs[ui] : null;
    const toUser = () => sq(async () => {
      const k = sed.k, i = await songSoundToUser(s, k);
      if (i == null) return;
      d.user = i + 1; const r = users && users.recs[i]; if (r && r.name) d.name = cleanName(r.name, 8); touched();
      sed.snap = structuredClone(d); await soundClose1(); tab = "sounds"; sb.orig = "user"; render(); uEdit(i);
    });
    const goEdit = () => sq(async () => { await soundClose1(); tab = "sounds"; render(); uEdit(ui); });
    return h("div", { class: "sed sedmix" },
      h("h3", {}, T("soundN", { n: sed.k + 1 }), " ", sndName(d), " ", origBadge(d)),
      h("p", { class: "note live" }, st.lay.v === 5 ? T("v5Live") : T("soundLive", { t: sed.t + 1 })), sed.waitEl,
      h("p", { class: "note" }, T(ur ? "songOnlyUser" : "songOnlyFac", { u: ui >= 0 ? uLabel(ui) : "", name: facName(d.engine, d.preset) || d.name })),
      h("div", { class: "row" },
        ur ? hp(h("button", { class: "primary", title: T("tipSongEditUser"), onclick: goEdit }, T("songEditUser", { u: uLabel(ui) })), "sed.songEditUser")
          : hp(h("button", { class: "primary", title: T("tipSongToUserEdit"), onclick: toUser }, T("songToUserEdit")), "sed.songToUser"),
        (st.lay.v === 5 ? null : hp(h("label", { class: "f" }, h("span", {}, T("playsOn")), sel([0, 1, 2].map((t) => [t, T("track", { n: t + 1 })]), sed.t, (t) => { const k = sed.k; sq(async () => { await soundClose1(); }); soundOpen(s, k, false, t); })), "sed.playsOn"))),
      h("fieldset", { class: "pg" }, h("legend", {}, T("songMix")), h("div", { class: "ctls" }, [0, 39].flatMap((id) => ctl(id) || []))),
      ((ag) => (d.p[17] === AM_PAT && ag ? arpPanel(T(ag[0]), ag[1], ctl, d, s) : patEditor(s, sed.k, d)))(groupsFor(d.kind, st.info.pe0, AT_UI && st.info.board === 1, ownOn(d), !!st.info.vint).find(([, ids]) => ids[0] === 17)),
      h("div", { class: "row" },
        hp(h("button", { class: "small", title: T("tipRevert"), onclick: () => reload(async () => { pat5Restore(); Object.assign(d, structuredClone(sed.snap)); if (sed.edited) sed.edited.clear(); await se.load(d); }) }, T("revert")), "sed.revert"),
        hp(h("button", { class: "small primary", title: T("tipDone"), onclick: soundClose }, T("done")), "sed.done")));
  }
  const isU = s.slot === "U", ur = isU && users && users.recs ? users.recs[s.ui] : null;
  const revert = () => reload(async () => { pat5Restore(); Object.assign(d, structuredClone(sed.snap)); if (sed.edited) sed.edited.clear(); await se.load(d); });
  // (Jim, 24-dic) A and B: two versions of the sound at hand. B starts as it was opened; the one shown is the one that plays, is edited and is saved
  const ab = (sed.ab = sed.ab || { on: "A", other: structuredClone(sed.snap || d), was: structuredClone(sed.snap || d) });
  const abGo = () => reload(async () => {
    const now = structuredClone(d), to = ab.other, keep = { name: d.name, at: d.at }; pat5Restore(); for (const k of Object.keys(d)) delete d[k];
    Object.assign(d, to, keep); if (keep.at === undefined) delete d.at; ab.other = now; ab.on = ab.on === "A" ? "B" : "A"; if (sed.edited) d.p.forEach((v, i) => { if (v !== now.p[i]) sed.edited.add(i); });
    await se.load(d); touched();
  });
  const abCtl = () => {
    const o = ab.on === "A" ? "B" : "A", abn = h("span", { class: "abn" });
    (sed.abn = () => { const n = d.engine !== ab.other.engine ? -1 : d.p.filter((v, i) => v !== ab.other.p[i]).length; abn.textContent = T(n < 0 ? "abEng" : n > 1 ? "abN" : n ? "ab1" : "abSame", { n }); })();
    return hp(h("div", { class: "abctl", role: "group", "aria-label": T("abT"), title: T("abT") }, ["A", "B"].map((x) => h("button", { class: "small" + (x === ab.on ? " on" : ""), "aria-pressed": x === ab.on ? "true" : "false", onclick: () => { if (x !== ab.on) abGo(); } }, x)),
      h("button", { class: "small ghost", title: T("abCopyT", { a: ab.on, b: o }), onclick: () => { ab.other = structuredClone(d); say(T("abCopied", { a: ab.on, b: o }), "ok"); render(); } }, `${ab.on} > ${o}`), abn), "sed.ab");
  };
  const sndHead = () => {                                // (2.0) the sound's header: crumb, the name (click to edit), chips, actions
    const cat = isU ? (ur && ur.kind ? USER_KINDS[ur.kind - 1] : "") : catOfSongSound(d);
    const fromSet = isU && !!ed5, sSong = fromSet ? st.songs[ed5.slot] : null;
    const crumb = fromSet && sSong ? T("crumbSnd", { song: (sSong.name || "").trim() || slotLabel(sSong.slot), n: String(ed5.n + 1), m: "16" }) + " · " + T("crumbUser", { u: uLabel(s.ui) }) : isU ? T("crumbUser", { u: uLabel(s.ui) }) : T("crumbSnd", { song: (s.name || "").trim() || slotLabel(s.slot), n: String(sed.k + 1), m: String(v5on(s) ? 16 : LNP.SND) });
    const nameIn = hp(h("input", { type: "text", class: "sedname", title: T("sndNameT"), "aria-label": T("name"), maxLength: isU ? 12 : 8, value: d.name,
      oninput: (e) => { d.name = isU ? upName(e.target.value) : cleanName(e.target.value, 8); if (!isU) touched(); }, onchange: (e) => { e.target.value = d.name; if (!isU) renderLists(); } }), "sed.name");
    return h("header", { class: "sedhead", title: help }, h("div", { class: "sedid" }, h("h3", { class: "crumb" }, hp(h("button", { class: "small backbtn", title: T(isU ? "tipDone" : "tipDone"), onclick: soundClose }, [ic("lf"), " ", fromSet ? T("backSet") : isU ? T("tabSounds").toUpperCase() : T("backSong")]), "sed.back" + (fromSet ? "Set" : isU ? "Snd" : "Song")), " ", crumb), nameIn,
      h("div", { class: "chips" },
        d.kind === 1 ? hp(h("select", { class: "chipsel eng", "aria-label": T("engine"), title: T("engine"), onchange: (e) => pick(+e.target.value, 0) }, engineChoices(st.info, d.engine).map(([v, n]) => opt(v, n, d.engine))), "sed.engine") : h("span", { class: "chip eng" }, engName(d)),
        d.kind === 1 ? hp(h("select", { class: "chipsel pre", "aria-label": T("preset"), title: T("preset"), onchange: (e) => pick(d.engine, +e.target.value) }, d.anyPre ? h("option", { value: "", selected: true, disabled: true }, T("preOf")) : null, presetChoices(st.info, d.engine, sed.names.list, d.anyPre ? -1 : d.preset).map(([i, n]) => opt(i, n, d.anyPre ? -1 : d.preset))), "sed.preset") : null,
        d.kind === 1 ? transCtl() : null,
        d.kind === 1 && st.lay.v !== 5 ? hp(h("select", { class: "chipsel on", "aria-label": T("playsOn"), title: T("playsOn"), onchange: (e) => { const t = +e.target.value, k = sed.k; sq(async () => { await soundClose1(); }); soundOpen(s, k, false, t); } }, [0, 1, 2].map((t) => opt(t, T("track", { n: t + 1 }), sed.t))), "sed.playsOn") : null,
        cat ? h("span", { class: "chip cat", style: KCOL[cat] ? "border-color:" + KCOL[cat] + ";color:" + KCOL[cat] : "" }, cat) : null)),
      h("div", { class: "sedact" },
        viewCtl(), abCtl(), hp(h("button", { class: "small", title: T("tipRevert"), onclick: revert }, T("revert")), "sed.revert"),
        isU ? hp(h("button", { class: "small ghost", title: T("tipUEdDiscard"), onclick: () => sq(async () => { pat5Restore(); Object.assign(d, structuredClone(sed.snap)); if (sed.edited) sed.edited.clear(); await soundClose1(); uSong = null; render(); }) }, T("uEdDiscard")), "sed.discard") : null,
        hp(h("button", { class: "small primary", title: T(isU ? "tipUEdSave" : "tipDone"), onclick: soundClose }, isU ? T("uEdSave", { u: uLabel(s.ui) }) : T("done")), isU ? "sed.save" : "sed.done")));
  };
  const help = s.slot === "YE" ? "" : [isU ? uEdUses(s.ui) : d.kind === 1 ? T(d.user ? "origUserEd" : mixOnly() ? "origFacEd" : "origOwnEd", { u: d.user ? uLabel(d.user - 1) : "", name: facName(d.engine, d.preset) || "" }) : "",
    st.lay.v === 5 ? T("v5Live") : T("soundLive", { t: sed.t === 3 ? T("drums") : sed.t + 1 }),
    d.kind === 1 && mixOnly() && !isU ? T(d.user ? "mixOnlyUser" : "mixOnlyNote", { u: d.user ? uLabel(d.user - 1) : "" }) : ""].filter(Boolean).join(" ");
  // (2.0) the arpeggiator is one cell, MODE (a click opens the menu of modes); once it plays, its other knobs follow in the same strip
  const arpCells = (ids) => {
    const q = sed.desc[17];
    if (!q || !q.names.length) return ids.flatMap((i) => ctl(i) || []);
    const v5p = v5Place(), songPat = !!(v5p && v5p.x.mpat);   // (P4: the song's place is MODE PAT: the cell SHOWS PAT, but nothing is written to the sound)
    const mode = selCell(fullLabel(q.label.trim(), "", lang), q.names.map((n, i) => [q.min + i, n]), songPat ? AM_PAT : d.p[17], (x) => { d.p[17] = x; sedLive(17, x); if (x !== AM_PAT) patPrev.stop(); render(); });
    if (songPat) { mode.dataset.songPat = "1"; mode.querySelector("select").title = T("armPatSong"); mode.append(h("span", { class: "vcnote", title: T("armPatSong"), style: "display:block;font-size:10px;opacity:.8" }, T("armPatSongS"))); }
    hp(mode, "sed.id.17", { corner: true });
    return [mode, ...(d.p[17] === 0 ? [] : ids.filter((i) => i > 17).flatMap((i) => ctl(i) || []))];
  };
  const MAIN = ["sc-osc", "sc-flt", "sc-env", "sc-lfo"];
  const SFIRST = new Set(["sc-osc", "sc-flt"]);                 // (cells first, the pictures under them; ENV / LFO: the pictures above)
  // (UX, 2.6) the filter's envelope is the last row of the ENV panel, knob under knob with the volume's
  const fenv = (groups.find((g) => g[3] === "gFenv") || [0, []])[1].map((id) => (jp && id === 80 ? { jp: ["fatk", "ATTACK"] } : id));   // (80: J-PRO's, a dial over two values)
  if (jp) {
    const own = (r) => r.flatMap(([, ...c]) => c.map((x) => ({ jp: x })));
    for (const [scc, k] of [["sc-osc", "osc"], ["sc-flt", "flt"]]) { const g = groups.find((x) => x[2] === scc); g[1] = own(JP.ROWS[k]); g.rows = JP.ROWS[k].map((r) => r[0]); }
    if (is28u() && !panelOn) { const g = groups.find((x) => x[3] === "gVoice"); if (g) g[1] = g[1].flatMap((id) => (id === 38 ? [38, { jp: ["rel", "RELEASE"] }] : [id])); }   // (beside GLIDE, as on the unit)
    const m = groups.findIndex((g) => g[3] === "gMore");
    if (m >= 0) { if (st.info.board === 1) groups[m] = ["WHEEL-MOD", JP.ROWS.wheel.map((x) => ({ jp: x })), "sc-more", "gWheel"]; else groups.splice(m, 1); const o = groups.findIndex((g) => g[3] === "gOwn"); if (o >= 0) groups.splice(o, 1); }   // (the FM-1 has no wheel: nor its panel)
  }
  if (panelOn) {                                             // (what the panel does not have goes below it, in the strip)
    const on = PN.shown(eName); for (const g of groups) g[1] = g[1].filter((x) => !on.has(x)); if (jp) for (const k of ["gEngine", "gWheel", "gMore", "gOwn"]) for (let i; (i = groups.findIndex((g) => g[3] === k)) >= 0;) groups.splice(i, 1);
  }
  const parts = groups.filter((g) => g[3] !== "gFenv").flatMap((g) => (g[3] === "gMore" ? [[g[0], g[1].slice(0, 4), g[2], g[3], 0], [g[0], g[1].slice(4), g[2], g[3], 1]] : [g])).flatMap((grp0) => {
    const [title, ids, scc, gk, pgi] = grp0;
    const isArp = d.kind === 1 && ids[0] === 17;
    const cellOf = new Map();                                   // (a cell -> the engine's value 0..7 it sets, for the pictures that wait for it)
    const c = isArp ? arpCells(ids) : ids.filter((id) => !(d.kind === 1 && id === P_TRANS)).flatMap((id) => { const e = ctl(id, scc) || []; if (id >= st.info.pe0 && id < st.info.pe0 + 8) [].concat(e).forEach((x) => cellOf.set(x, id - st.info.pe0)); return e; });   // (TRANS: at the top, transCtl)
    if (!c.length) return [];
    if (panelOn || !MAIN.includes(scc)) {                                  // the strip: one row of cells, a coloured label over each group
      const lk = "sg" + String(gk || "").slice(1), pgs = PAGES26[eName] || {}, lt = [].concat(pgs[gk] || T(lk))[pgi || 0] || T(lk);
      const grp = h("div", { class: "sgrp " + (scc || "sc-mix") }, h("div", { class: "slab" }, lt !== lk ? lt : title, hq("sed.sg." + String(gk || "").slice(1), lt !== lk ? lt : title)), h("div", { class: "scells" }, c));
      return isArp ? [[scc, grp], ["arppat", patEditor(s, sed.k, d)]] : [[scc, grp]];
    }
    const fe = scc === "sc-env" ? fenv.flatMap((id) => ctl(id, scc) || []) : [], feN = (PAGES26[eName] || {}).gFenv || "FLT";
    const np = Math.ceil(c.length / 4), pages = Array.from({ length: np }, (_, i) => c.slice(i * 4, i * 4 + 4));   // (2.0) a row of 4 = a page of the unit
    // (UX 17-dic) the header says the page: "OSC 1/2" (an engine's EDIT page 1/2 or 2/2); ENV / LFO: their name, the rows of 4 carry their "1/2" at the left
    const ep = en && (scc === "sc-osc" || scc === "sc-flt");
    const cap = ep ? title + " " + (scc === "sc-osc" ? 1 : 2) + "/2" : scc === "sc-env" ? "ENV" : scc === "sc-lfo" ? "LFO" : title;
    const gr = d.kind === 1 ? grFor(scc, title, cap) : null;
    const vz = gr || (d.kind === 1 && en) ? [] : d.kind === 1 ? vizFor(ids, scc) : [];
    // "K1 TO K4" is the cells' tooltip (the row's), not a label
    const kTip = (i) => T("pageCap", { t: title, i: String(ep ? (scc === "sc-osc" ? 1 : 2) : i + 1), n: String(ep ? 2 : np), k: String(pages[i].length) }).replace(/^.*?· /, "");
    pages.forEach((pg, i) => pg.forEach((el) => { if (el.title !== undefined && !el.dataset.help) el.title = (el.title ? el.title + " · " : "") + kTip(i); }));
    // an engine with no ENV of its own (FM6: its operators' envelopes): the four cells stay, dim, under a line that says so
    const noEnv = scc === "sc-env" && en && eName !== "J-DX7" && GR.ENGINES[en] && (GR.ENGINES[en].hide || []).includes("env");
    const cells = pages.flatMap((pg, i) => (np > 1 ? [h("span", { class: "pgn", title: kTip(i) }, grp0.rows ? grp0.rows[i] : `${i + 1}/${np}`), ...pg] : pg));
    if (fe.length) cells.push(h("span", { class: "pgn", title: "ENV " + feN }, h("span", { class: "pgx" }, "ENV "), feN), ...fe);
    const ctls = h("div", { class: "ctls" + (np > 1 || fe.length ? " mp" : "") + (noEnv ? " noenv" : ""), title: kTip(0) }, cells);
    if (noEnv) ctls.setAttribute("aria-disabled", "true");
    if (gr) gr.hook(ctls, cellOf);
    const wells = gr ? gr.el : vz.length ? h("div", { class: "viz" }, vz) : null;
    if (noEnv) ctls.querySelectorAll(".vc, select, input, button").forEach((c) => { c.tabIndex = -1; c.setAttribute("aria-disabled", "true"); if (c.matches("select, input, button")) c.disabled = true; });   // (RD-35: the dimmed cells are not reachable by keyboard)
    const nenote = noEnv ? h("div", { class: "noenvnote" }, T("noEnv", { e: en })) : null;
    return [[scc, h("fieldset", { class: "pg" + (wells ? " vzp" : "") + (gr ? " grp" : "") + (scc ? " " + scc : "") }, gr ? gr.head : h("legend", {}, cap, pgHelp(scc, cap)),
      ...(SFIRST.has(scc) && !gr ? [ctls, wells] : [wells, ctls, nenote]))]];
  }).map(([scc, el]) => [scc, [].concat(el).filter(Boolean)]);
  return h("div", { class: "sed" }, s.slot === "YE" ? ye.head(d, revert, [viewCtl(), abCtl()]) : sndHead(), sed.waitEl,
    panelOn ? panel() : h("div", { class: "sedgrid" }, parts.filter(([c]) => MAIN.includes(c)).flatMap(([, el]) => el)),
    h("div", { class: "sedstrip" }, parts.filter(([c]) => (panelOn || !MAIN.includes(c)) && c !== "arppat").flatMap(([, el]) => el),
      // (2.0) the keyboard is folded in the editor too: its button ends the strip, the keys open below it
      hp(h("button", { class: "small kbtn skb", "aria-expanded": kbOpen ? "true" : "false", title: T("tipKb"), onclick: () => { kbOpen = !kbOpen; render(); } }, ic(kbOpen ? "dn" : "rt"), " " + T("kbBtn")), "snd.kb")),
    ...parts.filter(([c]) => c === "arppat").flatMap(([, el]) => el),
    kbOpen ? playBox() : null);
}
function partsCard(k) {
  const s = st.songs[k], row = st.setobj.scn[k];
  let n = 1;
  while (n < LNP.SCN && row[n].used) n++;                    // (parts 1..n in use, as lnp_scn_count)
  const sounds = [[LNP.NONE, "— " + T("silent")], ...s.snd.map((_, i) => [i, soundName(s, i) || `${i + 1} ${T("empty")}`]),
    ...(s.ref || []).map((r, i) => [LNP.SND + i, refName(r, LNP.SND + i)]).filter(([, n]) => n)];
  // a part on a sound 8..16 the song does not have (or an older editor's unknown value): kept, shown by its number
  for (const c of row) for (const v of c.snd) if (v !== LNP.NONE && !sounds.some(([k]) => k === v)) sounds.push([v, `${v + 1} ${T("empty")}`]);
  const arps = [[0, T("own")], ...AMODE.map((m, i) => [i + 1, m])];
  const cards = row.slice(0, n).map((c, j) => {
    const col = c.col >= 1 && c.col <= 8 ? c.col - 1 : j % 8;
    const bit = (b, on) => { c.dry = on ? c.dry | (1 << b) : c.dry & ~(1 << b); touched(); };
    const trk = [0, 1, 2].map((t) => h("tr", {},
      h("td", {}, T("track", { n: t + 1 })),
      h("td", {}, sel(sounds, c.snd[t], (v) => { c.snd[t] = v; render(); })),
      h("td", {}, sel(arps, c.arp[t], (v) => { c.arp[t] = v; touched(); }, { title: T("arp") }))));
    const flags = [0, 1, 2].map((t) => h("div", {}, h("span", { class: "chk" }, T("track", { n: t + 1 }) + ":"),
      h("label", { class: "chk" }, h("input", { type: "checkbox", checked: !!(c.dry & (1 << t)), onchange: (e) => bit(t, e.target.checked) }), T("noFx")),
      h("label", { class: "chk" }, h("input", { type: "checkbox", checked: !!(c.dry & (8 << t)), onchange: (e) => bit(3 + t, e.target.checked) }), T("link"))));
    return h("div", { class: "part", style: `--c:${SCOL[col]}` },
      h("header", {}, h("b", {}, `${T("part")} ${j + 1}`),
        h("input", { type: "text", maxLength: 6, value: c.name, placeholder: `PART ${j + 1}`, oninput: (e) => { c.name = cleanName(e.target.value, 6); touched(); }, onchange: (e) => { e.target.value = c.name; } }), hq("set.partname", T("part")),
        j > 0 ? h("button", { class: "small danger", title: T("tipPDel"), onclick: () => { if (!confirm(T("delPartQ", { n: j + 1 }))) return; row.splice(j, 1); row.push(defaultScene(LNP.SCN)); render(); } }, "X") : null, j > 0 ? hq("set.pdel", T("delPart")) : null),
      h("table", { "data-hg": "1" }, h("tbody", {}, trk,
        h("tr", {}, h("td", {}, T("drums")), h("td", { colspan: 2 }, h("label", { class: "chk" }, h("input", { type: "checkbox", checked: !!c.drum, onchange: (e) => { c.drum = e.target.checked ? 1 : 0; render(); } }), "ON"),
          h("label", { class: "chk" + (c.drum ? "" : " off"), title: c.drum ? "" : T("fillNeedsDrums") }, h("input", { type: "checkbox", disabled: !c.drum, checked: !!c.fill, onchange: (e) => { c.fill = e.target.checked ? 1 : 0; touched(); } }), T("fill")))),
        h("tr", {}, h("td", {}, T("colour")), h("td", { colspan: 2 }, sel([[0, T("auto")], ...SCOLN.map((x, i) => [i + 1, x])], c.col, (v) => { c.col = v; render(); }),
          " ", h("span", { class: "swatch", style: `background:${SCOL[col]}` }))))),
      h("details", { "data-hg": "1" }, h("summary", { class: "note" }, `${T("noFx")} / ${T("link")}`), flags));
  });
  return h("section", { class: "card" }, h("h2", {}, T("parts"), hq("set.parts", T("parts")), h("span", { class: "sp" }),
    h("button", { class: "small", title: T("tipAddPart"), disabled: n >= LNP.SCN, onclick: () => { row[n] = { ...structuredClone(row[n - 1]), used: true, name: "", col: 0, fill: 0 }; render(); } }, "+ " + T("addPart")), hq("set.addpart", T("addPart"))),
    h("div", { class: "parts" }, cards));
}

// --------------------------------------------------------- pedals and play ---
// 0.5's channels (GLO > MIDI on the FM-1): PLAY plays the selected track, PEDAL the pedal map, CONTROL the remote; MULTI the
// tracks' own channels. Kept in the remote's map: a setlist object without it (an older FM-1) shows them as set there
function midiChannels(so) {
  const m = so.midi, ch = (from) => Array.from({ length: 16 }, (_, i) => [from + i, "CH " + (i + 1)]);
  if (!m || !m.ok) return [h("p", { class: "note" }, T(dev ? "chOnDevice" : "chNoDev"))];
  const f = (label, input, hid) => pField(label, input, hid);
  return [
    f(T("chPlay"), sel([[1, T("off")], ...ch(2)], m.play, (v) => { m.play = v; render(); }), "ped.chPlay"),
    f(T("chPedal"), sel([[0, T("off")], [1, T("sameCtrl")], ...ch(2)], m.pedal, (v) => { m.pedal = v; render(); }), "ped.chPedal"),
    f(T("chCtrl"), sel([[0, T("off")], [1, T("same")], ...ch(2)], m.ctrl, (v) => { m.ctrl = v; render(); }), "ped.chCtrl"),
    h("label", { class: "f row" }, h("input", { type: "checkbox", checked: !!m.multi, onchange: (e) => { m.multi = e.target.checked ? 1 : 0; touched(); } }), h("span", {}, T("chMulti")), pHelp("ped.chMulti", "MULTI")),
  ];
}
// the SMK-37's 4 faders x 2 banks (setlist object V5, shown only when INFO says SMK-37): destination, track, number
const range6 = [0, 1, 2, 3, 4, 5];
const AT_UI = true;                                      // (P_AT's three fields; the SMK-37 only)
let fadNames = null;                                     // (SOUND PARAM's choices, from the unit's DESC: once)
const P_SLEN = 29;                                       // (the P_* order never changes: Core Developer)
function fadParamNames() {
  if (fadNames || !dev || !st.info) return;
  fadNames = {};
  const se = editorFor(), ids = Array.from({ length: st.info.pe0 }, (_, i) => i);
  sq(async () => {                                       // (as LNP_FD_POK: no list of names, a range of 16 or more, not LEN)
    const d = await se.describe(0, ids);
    for (const i of ids) if (d[i] && d[i].label && !d[i].names.length && d[i].max - d[i].min >= 16 && i !== P_SLEN && i !== P_AT) fadNames[i] = d[i].label;
    render();
  });
}
function fadersCard(so) {
  if (!so.fad || !st.info || st.info.board !== 1) return null;
  fadParamNames();
  const pe0 = st.info.pe0 || 63;
  const params = (cur) => {                              // the unit's parameters a fader may move, then the engine's 8
    const l = Object.entries(fadNames || {}).map(([i, n]) => [+i, n]);
    for (let k = 0; k < 8; k++) l.push([pe0 + k, "ENGINE " + (k + 1)]);
    if (!l.some(([i]) => i === cur)) l.unshift([cur, "P " + cur]);
    return l;
  };
  const tracks = is20() ? [[0, T("fadSel")], [4, T("fadDrums")]] : [[0, T("fadSel")], [1, "T1"], [2, "T2"], [3, "T3"], [4, T("fadDrums")]];   // (2.0: no T1-T3; a stored 1-3 is the chosen sound too)
  const rows = so.fad.map((f, i) => {
    const edit = (ch) => { const n = { ...f, on: 1, ...ch }; if (is20() && n.track >= 1 && n.track <= 3) n.track = 0; so.fad[i] = n; render(); };
    const glob = FAD_GLOBAL.has(f.dest);
    const arg = f.dest === FAD_SOUND ? sel(params(f.arg), f.arg, (v) => edit({ arg: v }))
      : f.dest === FAD_CC ? h("input", { type: "number", min: 0, max: 127, value: f.arg, onchange: (e) => edit({ arg: Math.max(0, Math.min(127, +e.target.value || 0)) }) })
      : "";
    return h("tr", {},
      h("td", {}, h("b", {}, (i < 4 ? "A" : "B") + ((i % 4) + 1)), f.on ? "" : h("span", { class: "note" }, " (" + T("fadFactory") + ")")),
      h("td", {}, sel(FAD_DEST.map((n, k) => [k, k === FAD_SOUND ? T("fadParam") : k === FAD_CC ? T("fadCc") : n]), f.dest,
        (v) => edit({ dest: v, track: FAD_GLOBAL.has(v) ? 0 : f.track, arg: v === FAD_CC ? (f.dest === FAD_CC ? f.arg : 1) : v === FAD_SOUND ? (f.dest === FAD_SOUND ? f.arg : pe0) : 0 }))),
      h("td", {}, glob ? "" : sel(tracks, f.track === 4 ? 4 : 0, (v) => edit({ track: v }))),
      h("td", {}, arg),
      h("td", {}, f.on ? [h("button", { class: "small", onclick: () => { so.fad[i] = fadFactory(i); render(); } }, T("fadReset")), pHelp("fad.reset", T("fadReset") + " " + (i < 4 ? "A" : "B") + ((i % 4) + 1))] : ""));
  });
  const th = (k, id) => h("th", {}, T(k), pHelp(id, T(k)));
  return h("section", { class: "card" }, h("h2", {}, T("fadTitle"), pHelp("fad.card", T("fadTitle"))), h("p", { class: "note" }, T("fadNote")),
    h("table", { class: "ped fad" }, h("thead", {}, h("tr", {}, th("fadPos", "fad.thPos"), th("fadDest", "fad.thDest"), th("fadTrack", "fad.thTrack"), th("fadArg", "fad.thArg"), h("th", {}, ""))),
      h("tbody", {}, rows)));
}
const partGone = new WeakMap();                          // (QW-24-5) setobj -> {2 / 3: {by: the action whose code took PART- / PART+'s, code}}
function pedalsTab() {
  const so = st.setobj;
  const codeEditor = (i) => {
    const OFF = i >= 13 ? 0 : LNP.PED_OFF;                  // (STOP and ALL MUTE: 0 is OFF, and they take a CC only)
    const c = so.ped[i], kind = c === OFF ? "off" : c < 128 ? "cc" : "note", val = c === OFF ? 0 : c & 127;
    const set = (k, v) => { so.ped[i] = k === "off" ? OFF : k === "cc" ? Math.max(0, Math.min(127, v)) : 0x80 + Math.max(1, Math.min(127, v));
      const gone = partGone.get(so) || {}; partGone.set(so, gone);
      // (QW-24-5: a code only passed through, stepping with the arrows, is given back)
      for (const k2 of [2, 3]) { const g = gone[k2]; if (g && g.by === i && so.ped[i] !== g.code) { delete gone[k2]; if (so.ped[k2] === LNP.PED_OFF && !so.ped.includes(g.code)) so.ped[k2] = g.code; } }
      if (is24() && so.ped[i] !== OFF) for (const k2 of [2, 3]) if (k2 !== i && so.ped[k2] === so.ped[i]) { gone[k2] = { by: i, code: so.ped[k2] }; so.ped[k2] = LNP.PED_OFF; }   // (2.4: PART- / PART+ not shown but still answered: a code given to another action is let go there, as LEARN does)
      render(); };
    return h("div", { class: "code" },
      h("select", { onchange: (e) => set(e.target.value, e.target.value === "note" ? 60 : 20 + i) },
        opt("off", T("off"), kind), opt("cc", "CC", kind), i < 13 ? opt("note", "NOTE", kind) : null),
      kind === "off" ? null : h("input", { type: "number", min: kind === "cc" ? 0 : 1, max: 127, value: val, onchange: (e) => set(kind, +e.target.value) }));
  };
  const dup = new Set(so.ped.filter((c, i) => c !== LNP.PED_OFF && so.ped.indexOf(c) !== i));
  const acts = PED_ACTION.map((a, i) => [a, i]).filter(([, i]) => (is20() || i < 13) && !(is24() && (i === 2 || i === 3)));   // (2.4: PART- / PART+ are not listed, as on the unit; a pedal already on them still steps the banks; the map's indexes stay)   // (a 1.x unit has 13 actions; 9 is its MUTE)
  const rows = acts.map(([a0, i]) => { const a = !is20() && i === 9 ? "MUTE" : a0; return h("tr", { class: dup.has(so.ped[i]) ? "dup" : "" }, h("td", {}, h("b", {}, is24() && PED24[a] || is21() && PED21[a] || a), pHelp("ped.act." + a, is24() && PED24[a] || is21() && PED21[a] || a)), h("td", {}, codeEditor(i)),
    h("td", { class: "h" }, dup.has(so.ped[i]) ? h("span", { class: "dupw" }, "⚠ " + T("pedDup")) : T("pedHelp")[a] || "")); });
  return [
    h("section", { class: "card" }, h("h2", {}, T("pedals"), pHelp("ped.card", T("pedals"))),
      h("div", { class: "grid" },
        ...midiChannels(so),
        so.midi && so.midi.ok && h("label", { class: "f row" }, h("input", { type: "checkbox", checked: !!so.pcOn, onchange: (e) => { so.pcOn = e.target.checked ? 1 : 0; touched(); } }), h("span", {}, T("pcOn")), pHelp("ped.pcOn", "PC"))),
      h("table", { class: "ped" }, h("thead", {}, h("tr", {}, h("th", {}, T("action"), pHelp("ped.thAction", T("action"))), h("th", {}, T("code"), pHelp("ped.thCode", T("code"))), h("th", {}, ""))), h("tbody", {}, rows)),
      dup.size ? h("p", { class: "banner err" }, "⚠ " + T("pedDupMsg", { c: [...dup].map((c) => (c < 128 ? "CC " + c : "NOTE " + (c - 128))).join(", ") })) : null),
    fadersCard(so),
    h("section", { class: "card" }, h("h2", {}, T("play"), pHelp("ped.play", T("play"))),
      h("div", { class: "grid" },
        pField(T("quant"), sel(QUANT.map((q, i) => [i, q]), so.quant, (v) => { so.quant = v; touched(); }), "ped.quant", "QUANT"),
        pField(T("countIn"), sel([[0, "OFF"], [1, "ON"]], so.countIn, (v) => { so.countIn = v; touched(); }), "ped.countIn"),
        pField(T("output"), sel([[0, T("stereo")], [1, T("mono")]], so.mono, (v) => { so.mono = v; touched(); }), "ped.output"))),
  ];
}

// ---------------------------------------------------------------- device ---
// (Jim 2026-12-16) the unit's GLO pages from the editor (js/glo.js): live values (GET / SET scope 1, kept by the unit at
// once), the settings object 1 (LIGHTS, LOWCUT, USB: written when the person presses Apply) and the setlist object's bits
// (sent with the songs). Read when the tab opens, once a connection
let glo = null;                                          // {dev, live: {id: v}, s1: {raw, cur, base}, err}
function gloLoad(force) {
  if (!dev || (glo && glo.dev === dev && !force) || (glo && glo.loading)) return;
  glo = { dev, loading: true, live: null, s1: null };
  sq(async () => {
    try { glo.live = await GL.readLive(dev.rq); } catch (e) { glo.liveErr = e.message || String(e); }
    try {
      const it = (await bkList(dev.rq)).find((x) => x.id === 1);
      const raw = it && it.len ? await bkRead(dev.rq, it) : null, d = GL.decodeSettings(raw);
      if (d) glo.s1 = { raw, cur: { ...d }, base: { ...d } };
      const v = (await bkList(dev.rq)).find((x) => x.id === GL.VEL_ID), vr = v && v.len ? await bkRead(dev.rq, v) : null, vd = GL.decodeVel(vr);
      if (vd) glo.vel = { cur: vd.map((r) => ({ ...r })), base: JSON.stringify(vd) };
    } catch (e) { glo.s1Err = e.message || String(e); }
    glo.loading = false; render();
  });
}
function gloLiveSet(d, v) {
  if (!dev || !glo || !glo.live) return;
  const was = glo.live[d.id];
  glo.live[d.id] = GL.clampLive(d, v);
  sq(async () => {
    try { glo.live[d.id] = await GL.writeLive(dev.rq, d, v); sayK("gloSaved", { what: (is20() && d.label20) || d.label }, "ok"); }
    catch (e) { glo.live[d.id] = was; sayErr(e); }                 // (QW-D8: not taken, the field shows what the unit keeps)
    render();
  });
}
// (QA Web QW-D10) a value set back to what the unit has: its byte(s) as read, so no change is left for Send (TIPS and PADS
// also set a mark when written)
function unitBitBack(raw) {
  const base = st.base.get(LNP.OBJ_SETLIST);
  if (!base || base.length !== raw.length) return;
  const now = JSON.stringify(GL.decodeUnitBits(raw));
  for (const o of [5, 7, 3764 + 6, 3772 + 2, 3772 + 54]) {
    if (raw[o] === base[o]) continue;
    const keep = raw[o]; raw[o] = base[o];
    if (JSON.stringify(GL.decodeUnitBits(raw)) !== now) raw[o] = keep;
  }
}
function gloS1Apply(what, key) {
  const s = glo && glo.s1;
  if (!s || !dev) return;
  sq(async () => {
    // (Core 1: GET 1 is the snapshot of the last LIST, and the lights word also holds SYNC, OUT, IN: so LIST, GET, change only
    // LIGHTS / LOWCUT / USB, PUT, one after the other; the panel and the song order go back as they came)
    try {
      const it = (await bkList(dev.rq)).find((x) => x.id === 1), now = await bkRead(dev.rq, it), d = GL.decodeSettings(now);
      // (QA Web QW-D2) only the field changed here; the others as the unit has them now (it may have changed them since)
      const want = key ? { ...d, [key]: s.cur[key] } : { ...d, ...s.cur };
      const out = GL.encodeSettings(now, want);
      await bkWrite(dev.rq, 1, out); s.raw = out; s.cur = { ...want }; s.base = { ...want }; s.err = null; sayK("gloSaved", { what: what || T("gloLights") }, "ok");
    }
    catch (e) { s.cur = { ...s.base }; s.err = e.key === "invalid" ? T("gloS1Refused") : e.key === "showMode" ? T("gloS1Show") : (e.message || String(e)); if (e.key === "showMode") sayK("gloS1Show", null, "warn"); else sayErr(e); }   // (QW-D17: in SHOW nothing stays pending: said so)   // (Elite B13: said in the card too, the value back)
    render();
  });
}
function gloVelApply() {
  const v = glo && glo.vel;
  if (!v || !dev) return;
  sq(async () => {
    try { await bkWrite(dev.rq, GL.VEL_ID, GL.encodeVel(v.cur)); v.base = JSON.stringify(v.cur); sayK("gloSaved", { what: "VELO" }, "ok"); }
    catch (e) { sayErr(e); }
    render();
  });
}
// VELO: one row a engine (the unit's names; retired ones, "-", left out) and the drums last
function velCard() {
  const v = glo && glo.vel;
  if (!v) return h("section", { class: "card" }, h("h2", {}, T("gloVelT")), h("p", { class: "note" }, T("gloVelNote")));
  const names = (st.info && st.info.engines) || [], dirty = JSON.stringify(v.cur) !== v.base;
  const rows = v.cur.map((r, i) => {
    const name = i === v.cur.length - 1 ? T("gloDrums") : names[i] || "E" + i;
    if (name === "-") return null;
    const num = (k) => h("input", { type: "number", min: 1, max: 127, value: r[k], disabled: k === "max" && r.curve === 4, onchange: (e) => { r[k] = Math.max(1, Math.min(127, +e.target.value || 1)); if (r.min > r.max) { if (k === "min") r.max = r.min; else r.min = r.max; } render(); } });   // (QW-D13: MIN never above MAX)
    return h("tr", {}, h("td", {}, h("b", {}, name)), h("td", {}, sel(GL.VCURVE.map((c, k) => [k, c]), r.curve, (x) => { r.curve = x; render(); })),
      h("td", {}, num("min")), h("td", {}, num("max")));
  });
  const hv = (id, name) => helpIcon("glo." + id, { h, T, name });
  return h("section", { class: "card" }, h("h2", {}, T("gloVelT") + " (GLO > VELO)", hv("velo", "GLO > VELO")), h("p", { class: "note" }, T("gloVelOn")),
    h("div", { class: "tablewrap dev" }, h("table", { class: "ped" }, h("thead", {}, h("tr", {}, h("th", {}, T("gloEngine")), h("th", {}, T("gloVelCurve"), hv("velcurve", T("gloVelCurve"))), h("th", {}, T("gloVelMin"), hv("velmin", T("gloVelMin"))), h("th", {}, "MAX", hv("velmax", "MAX")))), h("tbody", {}, rows))),
    h("p", {}, hp(h("button", { class: dirty ? "primary" : "", disabled: !dirty, title: T("tipGloVelApply"), onclick: gloVelApply }, T("gloApply")), "dev.velApply")));
}
let langC = null;                                        // (js/langcard.js, made at its first use)
const LC = () => (langC ??= langCard({ h, T, render, say, sayK, progress, dev: () => dev, smk: () => !!st.info && st.info.board === 1, run: (f) => sq(async () => { await soundClose1(); busy = true; header(); try { await f(); } finally { busy = false; progress(null); render(); } }) }));
function deviceTab() {
  if (!dev) return [h("section", { class: "card" }, h("h2", {}, T("tabDevice")), h("p", { class: "note" }, T("gloConnect")))];
  gloLoad(false);
  const so = st.setobj, raw = so && so.raw, bits = raw ? GL.decodeUnitBits(raw) : null, smk = st.info && st.info.board === 1;
  // (hid: the id of its help text, "help.glo.<hid>": a "?" next to the name; with it the old title tip is not needed)
  const hi = (hid, name) => (hid ? helpIcon("glo." + hid, { h, T, name }) : null);
  const f = (label, input, tip, hid, name) => { const q = hi(hid, name || label); return h("label", { class: q ? "f hh" : "f", title: q ? "" : tip || "" }, h("span", {}, label), q, input); };
  const HID = { 2: "click", 3: "tune", 13: "sync", 48: "clkout", 28: "duck", 12: "out", 44: "bend", 46: "drmap", 4: "dtime", 5: "drepeat", 6: "dtone", 7: "dlevel", 8: "rsize", 9: "rdark", 10: "rspeed", 11: "rdepth", 33: "player", 34: "player", 35: "player", 24: "drums" };
  const liveField = (d) => {
    const v = glo && glo.live ? glo.live[d.id] : null;
    if (v == null) return f((is20() && d.label20) || d.label, h("span", { class: "note" }, glo && glo.loading ? "..." : "—"), "", HID[d.id]);
    const input = d.names ? sel(d.names.map((n, i) => [i, n]), v, (x) => gloLiveSet(d, x))
      : h("input", { type: "number", min: d.min, max: d.max, value: v, onchange: (e) => { if (e.target.value.trim() === "") { e.target.value = v; return; } gloLiveSet(d, +e.target.value); } });   // (QW-D11: emptied, nothing written)
    const said = d.fmt ? withUnit(input, d) : input;
    return f(((is20() && d.label20) || d.label) + (d.unit ? ` (${d.unit})` : ""), said, "", HID[d.id], (is20() && d.label20) || d.label);
  };
  const page = (p) => GL.LIVE.filter((d) => d.page === p).map(liveField);
  const taken = GL.takenChannels(so && so.midi), tchBad = glo && glo.live ? GL.LIVE.filter((d) => d.page === "tch" && taken.has(glo.live[d.id])) : [];
  const bit = (key, label, names, tip, hid) => (bits && bits[key] != null ? f(label, sel(names.map((n, i) => [i, n]), bits[key], (v) => { GL.setUnitBit(raw, key, v); unitBitBack(raw); touched(); render(); }), tip, hid) : null);
  const s1 = glo && glo.s1;
  const rem = raw ? GL.decodeRemote(raw) : null, clash = rem ? GL.remoteClashes(rem) : new Set();
  const remRow = (r, i) => {
    const kind = r.code === 0x80 ? "off" : r.code < 128 ? "cc" : "note", val = r.code === 0x80 ? 0 : r.code & 127;
    const put = (code, ch) => { GL.setRemote(raw, i, code, ch); touched(); render(); };
    return h("tr", { class: clash.has(i) ? "dup" : "" }, h("td", {}, h("b", {}, is21() ? ({ PAGES: "PRESET", LEVELS: "BANK" }[r.name] || r.name) : r.name)),   // (2.1: the two wheels are PRESET and BANK; same codes)
      h("td", {}, h("div", { class: "code" },
        h("select", { onchange: (e) => put(e.target.value === "off" ? 0x80 : e.target.value === "cc" ? GL.remoteDefault(i) & 127 : 0x80 + 60, r.ch) },
          opt("off", T("off"), kind), opt("cc", "CC", kind), opt("note", "NOTE", kind)),
        kind === "off" ? null : h("input", { type: "number", min: kind === "cc" ? 0 : 1, max: 127, value: val,
          onchange: (e) => put(kind === "cc" ? Math.max(0, Math.min(127, +e.target.value)) : 0x80 + Math.max(1, Math.min(127, +e.target.value)), r.ch) }))),
      h("td", {}, sel([[0, T("gloSameCtrl")], ...Array.from({ length: 16 }, (_, k) => [k + 1, "CH " + (k + 1)])], r.ch, (v) => put(r.code, v))),
      h("td", {}, r.code !== GL.remoteDefault(i) || r.ch ? h("button", { class: "small", title: T("tipGloRemReset"), onclick: () => put(GL.remoteDefault(i), 0) }, T("fadReset")) : ""));
  };
  return [
    h("section", { class: "card" }, h("h2", {}, T("gloLiveTitle")), h("p", { class: "note" }, T("gloLiveNote")),
      glo && glo.liveErr ? h("p", { class: "banner err" }, T("gloNoLive")) : null,
      h("h3", {}, "CLICK + SYNC", hi("clock", "CLICK + SYNC")), h("div", { class: "grid" }, ...page("clock")),
      h("h3", {}, "LIVE TIMING", hi("timing", "LIVE TIMING")), h("div", { class: "grid" }, ...page("play")),
      h("h3", {}, "MIDI OPTIONS", hi("midi", "MIDI OPTIONS")), h("div", { class: "grid" }, ...page("midi")),
      h("h3", {}, is20() ? "PLAYER CH MULTI" : "TRACK CH MULTI", hi("tch", is20() ? "PLAYER CH MULTI" : "TRACK CH MULTI")), h("div", { class: "grid" }, ...page("tch")),
      h("h3", {}, "FX > DLY", hi("dly", "FX > DLY")), h("div", { class: "grid" }, ...page("dly")),
      h("h3", {}, "FX > REV / CHO", hi("rev", "FX > REV / CHO")), h("div", { class: "grid" }, ...page("rev")),
      tchBad.length ? h("p", { class: "banner warn" }, "⚠ " + T("gloTchTaken", { t: tchBad.map((d) => (is20() && d.label20) || d.label).join(", ") })) : null,
      h("p", {}, hp(h("button", { class: "small", title: T("tipGloReread"), onclick: () => gloLoad(true) }, T("gloReread")), "dev.reread"))),
    h("section", { class: "card" }, h("h2", {}, T("gloLights")), h("p", { class: "note" }, T("gloLightsNote")),
      s1 ? h("div", { class: "grid" },
        // (Elite B13: the other values here are kept at once, so these too: written on each change, no Apply)
        f("LIGHTS", sel(GL.LIGHTS.map((n, i) => [i, n]), s1.cur.lights, (v) => { s1.cur.lights = v; gloS1Apply("LIGHTS", "lights"); }), "", "lights"),
        f("LOWCUT", sel([[0, "OFF"], [1, "ON"]], s1.cur.lowcut, (v) => { s1.cur.lowcut = v; gloS1Apply("LOWCUT", "lowcut"); }), "", "lowcut"),
        f("USB", sel([[0, "MASTER"], [1, "FULL"]], s1.cur.usb, (v) => { s1.cur.usb = v; gloS1Apply("USB", "usb"); }), T("tipGloUsb"), "usb"))
        : h("p", { class: "note" }, glo && glo.loading ? "..." : T("gloNoSettings")),
      s1 && s1.err ? h("p", { class: "banner warn" }, "⚠ " + s1.err) : null),
    h("section", { class: "card" }, h("h2", {}, T("gloSetTitle")), h("p", { class: "note" }, T("gloSetNote")),
      bits ? h("div", { class: "grid" },
        bit("knobs", "KNOBS", GL.KNOBS, T("tipGloKnobs"), "knobs"),
        bit("tips", "TIPS", ["OFF", "ON"], "", "tips"),
        bit("tap8", "TAP", ["BEAT", "8THS"], T("tipGloTap"), "tap"),
        bit("punch", "PUNCH (KNOB 4)", GL.PUNCH, T("tipGloPunch"), "punch"),
        f(T("output"), sel([[0, T("stereo")], [1, T("mono")]], so.mono, (v) => { so.mono = v; touched(); }), "", "output"),
        smk ? bit("lr", "< >", is21() ? GL.LR.map((x) => (x === "SONGS" ? "BANKS" : x)) : GL.LR, "", "lr") : null,
        smk ? bit("mode", "MODE", GL.MODE, T("tipGloMode"), "mode") : null,
        smk ? bit("pads", "PADS", is21() ? GL.PADS.map((x) => PADS21[x] || x) : GL.PADS, T("tipGloPads"), "pads") : null) : h("p", { class: "note" }, T("gloNoSet"))),
    rem ? h("section", { class: "card" }, h("h2", {}, T("gloRemTitle"), helpIcon("glo.remote", { h, T, name: "REMOTE" })), h("p", { class: "note" }, T("gloRemNote")),
      clash.size ? h("p", { class: "banner err" }, "⚠ " + T("gloRemClash")) : null,
      h("div", { class: "tablewrap dev" }, h("table", { class: "ped" }, h("thead", {}, h("tr", {}, h("th", {}, T("gloRemCtl"), hi("remctl", T("gloRemCtl"))), h("th", {}, T("gloRemSends"), hi("remmsg", T("gloRemSends"))), h("th", {}, T("gloRemCh"), hi("remch", T("gloRemCh"))), h("th", {}, ""))),
        h("tbody", {}, rem.map(remRow))))) : null,
    is25() ? LC().view() : null,
    velCard(),
  ];
}

// --------------------------------------------------------------- grooves ---
function groovesTab() {
  const cycle = [0, 1, 3, 2];                                     // off, NORM, HARD, SOFT
  const stepTip = (i, v) => T("grStepTip", { s: i + 1, v: T("grV" + v), nx: T("grV" + cycle[(cycle.indexOf(v) + 1) % 4]) });   // (what the step is and what a click does)
  const LANES0 = [0, 2, 4, 5, 3, 7];                             // a new groove: KICK SNARE HAT OPEN HAT CLAP RIM
  const cards = st.setobj.ugr.map((g, gi) => {
    const fresh = !g.len && g.row.every((x) => !x) && (g.lane.every((x) => !x) || g.lane[0] === 0xA7);   // (2.4: len 0 with lane[0] 0xA7 = a USER groove named by its origin, lane[1] = the factory groove: kept as it came until a step is edited; shown with LANES0, kept at the first step)
    const lane = fresh ? LANES0 : g.lane;
    const len = g.len || 16;
    const rows = [0, 1, 2, 3, 4, 5].map((r) => h("tr", {},
      h("td", { class: "l" }, sel([[255, "—"], ...DRUM_LANE.map((n, i) => [i, n])], lane[r] < 16 ? lane[r] : 255, (v) => { if (fresh) g.lane = LANES0.slice(); g.lane[r] = v; touched(); })),
      ...Array.from({ length: 16 }, (_, i) => {
        const v = (g.row[r] >>> (2 * i)) & 3, on = i < len;
        return h("td", {}, h("button", { title: stepTip(i, v), class: `st v${v}${i % 4 === 0 && i ? " b4" : ""}${on ? "" : " off"}`, disabled: !on, "aria-label": `${r + 1}:${i + 1}`,
          onclick: (e) => {
            const nv = cycle[(cycle.indexOf((g.row[r] >>> (2 * i)) & 3) + 1) % 4];
            g.row[r] = ((g.row[r] & ~(3 << (2 * i))) | (nv << (2 * i))) >>> 0;
            if (fresh) g.lane = LANES0.slice();
            if (!g.len) { g.len = 16; render(); return; }
            e.currentTarget.className = `st v${nv}${i % 4 === 0 && i ? " b4" : ""}`; e.currentTarget.title = stepTip(i, nv); touched();
          } }));
      })));
    return h("section", { class: "card" },
      h("h2", {}, T("groove", { n: gi + 1 }), pHelp("gr.card", T("groove", { n: gi + 1 })), h("span", { class: "sp" }),
        pRow(T("steps"), sel([[0, "—"], ...Array.from({ length: 16 }, (_, i) => [i + 1, String(i + 1)])], g.len, (v) => { g.len = v; render(); }), "gr.len"),
        pRow(T("div"), sel(SDIV.map((d, i) => [i, d]), g.div, (v) => { g.div = v; touched(); }), "gr.div"),
        h("button", { class: "small", onclick: () => {
          const was = { len: g.len, row: g.row.slice(), lane: g.lane && g.lane.slice() };
          g.len = 0; g.row = g.row.map(() => 0);
          if (was.len || was.row.some((x) => x)) undo = { where: "groove" + gi, text: T("grooveCleared", { n: gi + 1 }), fn: () => { g.len = was.len; g.row = was.row; if (was.lane) g.lane = was.lane; } };
          render(); } }, T("clear")), pHelp("gr.clear", T("clear"))),
      undoBar("groove" + gi),
      h("div", { class: "gr hg" }, pHelp("gr.grid", T("grooveGrid", { n: gi + 1 })), h("table", {}, h("tbody", {}, rows))));
  });
  return [h("p", { class: "note" }, T("groovesNote")), ...cards];
}
function helpTab() {
  return h("section", { class: "card" }, h("h2", {}, T("help")), h("ol", { class: "help" }, T("helpText").map((t) => h("li", {}, t))),
    h("p", { class: "note" }, hasWebMidi() ? "" : T("noMidi")));
}

// ------------------------------------------------- sounds to share (.lnpsound) ---
// one sound or a pack, from a song or from the unit's USER presets; see js/soundfile.js. With a device, what a sound uses
// of its unit (a USR sample, an FM6 bank patch) can travel with it, and goes to the slot the person picks on import
const fileSafe = (n) => String(n || "sound").normalize("NFD").replace(/[̀-ͯ]/g, "").replace(/[^A-Za-z0-9 _-]/g, "").trim().replace(/ +/g, "-") || "sound";
const SHARED_ENG = new Set(["SAMPLE", "GRAIN", "SLICE", "FM6", "J-DX7", "DRUM"]);
const engOf = (d) => (d.kind === 2 ? "DRUM" : (st.info && engineLabel(st.info, d.engine)) || "");
function download(bytes, name, type = "application/octet-stream") {
  const a = h("a", { href: URL.createObjectURL(new Blob([bytes], { type })), download: name });
  document.body.append(a); a.click(); a.remove(); setTimeout(() => URL.revokeObjectURL(a.href), 5000);
}
// what a sound links to on this unit ([{id, value, name}]): the names of its engine's values, from the unit (DESC answers
// for the selected track's engine: the sound goes on a track for a moment and the track comes back as it was)
async function linksOf(d) {
  if (!dev || !st.info || !SHARED_ENG.has(engOf(d))) return [];
  const pe0 = st.info.pe0, eng = d.kind === 2 ? st.info.nengines : d.engine, ids = Array.from({ length: 8 }, (_, k) => pe0 + k);
  const se = editorFor(), p = mapByCount(d.p, d.np || st.info.pcount, st.info.pcount);
  const old = d.kind === 1 && is26u(st.info) && !hasOwn(p);              // (2.6: a sound of before has its numbers as they were: the unit's now)
  let pv = p;
  if (old || !ids.every((id) => se.descs.has(`${eng}:${id}`))) {
    await soundClose1();
    const x = { kind: d.kind, engine: d.engine, preset: 0, user: 0, name: "", np: st.info.pcount, p: p.slice() };
    try { await se.open(x, d.kind === 2 ? 3 : 0); await se.describe(eng, ids); if (old) pv = x.p; } finally { await se.close(); }
  }
  const descs = {};
  for (const id of ids) descs[id] = se.descs.get(`${eng}:${id}`);
  return soundLinks({ p: pv }, descs, pe0);
}
// list: [{name, kind, engine, np, p, pat?, seq?}] -> a .lnpsound file (asks whether to take the samples / patches along)
// (after 2.7) a J-PRO sound with the original's laws goes in a file as 2.7 plays it, its own values beside (js/ye.js plain); and comes in as this unit has it
function proOut(x) {
  const c = x.engine === "J-PRO" && x.x ? YV.plain([...x.p, ...x.x, x.vint | 0]) : null; if (!c) return;
  x.p = c.p.slice(0, 72); x.x = c.p.slice(72, 96); x.p28 = c.p28; if (x.ye) { const m = YV.plain(x.ye.made); if (m) x.ye = { ...x.ye, made: m.p }; }
}
function proIn(r) {
  if (is28u()) for (const d of r.sounds) if (d.kind === 1 && d.engineName === "J-PRO" && hasOwn(d.p)) {
    const f = { engine: "J-PRO", p: d.p.slice(0, 72), x: d.p.slice(72, 96), vint: d.p[OWN.VINT] | 0 };
    const y = d.ye ? YV.soundOf({ ...f, ye: d.ye }) : null, c = YV.at28({ ...f, p28: d.p28, ye: y && y.ye });
    JP.newKind(c.p); d.p = c.p; if (d.ye) { if (c.ye) { JP.newKind(c.ye.made); d.ye = c.ye; } else delete d.ye; }
  }
  return r;
}
// the .lnpsound file of these sounds, with what they use when the person says so -> {f, out}
async function buildSounds(list) {
    const out = [];
    let asked = null;
    for (const d of list) {
      const links = await linksOf(d), x = { ...d, needs: linkNeeds(links), attach: [] };
      const can = links.filter(attachable);
      if (can.length) {
        if (asked == null) asked = confirm(T("attachQ", { list: [...new Set(list.length > 1 ? [T("theirs")] : can.map((l) => l.name))].join(", ") }));
        if (asked) for (const l of can) {
          const data = l.name.startsWith("USR") ? await readSampleImg(slotOf(l.name) - 1) : await readFm6Patch(slotOf(l.name) - 1);
          if (data) x.attach.push({ type: l.name.startsWith("USR") ? "sample" : "fm6", from: l.name, id: l.id, value: l.value, data: b64(data) });
        }
      }
      if (x.attach.length) x.needs = x.needs.filter((n) => !x.attach.some((a) => a.from === n || (a.type === "fm6" && n === "FM6 bank")));
      out.push(x);
    }
    const file = (f) => { f.sounds.forEach((x, i) => { const y = out[i].kind === 1 && PASS.get(PASS.lnpKey(x.engine, [...x.p, ...(x.x || []), x.vint | 0])); if (y) x.ye = y; if (out[i].kind === 1) proOut(x); }); return f; };   // (what it was on the Yei Edition goes with it)
    const vers = dev ? await unitVers(dev) : {};
    return { f: stamp(file(soundFile(out, st.info || { engines: [], pcount: list[0].np, pe0: list[0].np - 8 })), vers), out };
}
// a file whose engines are newer than this keyboard's (js/soundver.js): the update first; -> true to go on
async function verOk(f) {
  const l = dev ? newer(f, await unitVers(dev)) : []; if (!l.length) return true;
  if (confirm(T("svOlder", { list: l.join(", ") }))) return true;
  sayK("svUpdate", { to: EDITIONS.lnp.name }, "warn"); return false;
}
function exportSounds(list, name) {
  if (list.some(newerU)) return;
  sq(async () => {
    const { f, out } = await buildSounds(list);
    out.forEach((d, i) => { const e = czEnv(d); if (e) f.sounds[i].cze = b64(e); });
    download(JSON.stringify(f, null, 1), `${fileSafe(name)}.lnpsound`, "application/json");
    const needs = [...new Set(out.flatMap((d) => d.needs))], took = out.flatMap((d) => d.attach.map((a) => a.from)), stay = [...new Set(out.map(engOf).filter((e) => !/^J-/.test(e)))];
    say(T("exportOk", { n: out.length }) + (took.length ? " " + T("exportTook", { list: took.join(", ") }) : "") + (needs.length ? " " + T("exportNeeds", { list: needs.join(", ") }) : "") + (is27u(st.info) && stay.length ? " " + T("yeStays", { list: stay.join(", ") }) : ""), needs.length ? "warn" : "ok");
  });
}
const songSoundOut = (s, k) => ({ name: s.snd[k].name, kind: s.snd[k].kind, engine: s.snd[k].engine, np: s.np || (st.info && st.info.pcount) || 72,
  p: cutP(s.snd[k].p, s.np || 72), pat: patOfSound(s, k), cat: catOfSongSound(s.snd[k]) });
// (0.21, Jim: every list filters by kind) a song's sound's kind: its USER sound's, else its factory preset's
function catOfSongSound(d) {
  if (d.kind !== 1) return "";
  if (d.user) { const r = users && users.recs && users.recs[d.user - 1]; return r && r.kind ? USER_KINDS[r.kind - 1] : ""; }
  return kindOfPreset(d.engine, facName(d.engine, d.preset) || "") || "";
}
// the notes a song's sound plays: its bank pattern's (pref), or (a unit before 0.9 / no bank read) the song's own
function patOfSound(s, k) { const pf = prefOf(s, k); return patBankOk() ? (pf ? (decodePats(st.pbank)[pf - 1] || []).slice() : []) : (s.pat[k] || []).slice(); }
function soundFilePicker(label, take, disabled = false, tip = "", hid = "") {
  return hp(h("label", { class: "btn small ghost" + (disabled ? " off" : ""), title: tip }, h("span", {}, label),
    h("input", { type: "file", accept: ".lnpsound,.json,application/json", hidden: true, disabled,
      onchange: async (e) => { const file = e.target.files[0]; e.target.value = ""; if (!file) return;
        let f; try { f = JSON.parse(await file.text()); } catch { sayK("badSound", null, "err"); return; }
        take(f); } })), hid || "snd.importOther");
}
// (QW-26-4) J-DX7's voices F9..F16 are 2.6's: on a unit of before, such a sound brings its voice with it, to a place of the bank the
// person picks (left out: F1, never what the bank has at another number)
function ownVoices(r) {
  const fm = engineAt(st.info, "FM6");
  if (st.info.nengines < 30) for (const d of r.sounds) {
    const id = d.np - 1, v = d.p[id];
    if (d.kind !== 1 || d.engine !== fm || v < 35 || v > 42) continue;
    const n = v - 26;                                      // (skip: what the notice says if it is left out)
                                                           // (F9..F16; value: what makes relink give Bk's)
    d.p[id] = 0; d.attach.push({ type: "fm6", from: "F" + n, id, value: FM6_B0 - 1 + n, skip: "attachToF1", data: b64(Uint8Array.from(FM6.pack(FM6.factory(v)))) });
  }
  return r;
}
// (2.7) a file's CHIP and OPS4 sounds, on a unit that no longer has them: as ANALOG's and J-DX7's (conv27.js), their voice to a place of the bank by
// itself (auto). The file stays as it is: a 2.6 takes the same one whole
const cvWas = (e) => (st.info && RETIRED[e] !== "WAVE" && userNow(st.info, e) ? RETIRED[e] : null);
const cvMemo = new Map(), wait = (ms) => new Promise((r) => setTimeout(r, ms));
function convOf(r) {
  const was = cvWas(r.engine); if (!was) return null;
  const k = [was, r.name, ...r.p].join(); let c = cvMemo.get(k);
  if (!c) { c = conv27(was, r.p, r.name); c = { ...c, was, to: c.engine, engine: engineAt(st.info, c.engine) }; cvMemo.set(k, c); }
  return { ...c, p: c.p.slice() };
}
function was26(r) {
  for (const d of r.sounds) {
    const c = d.kind === 1 ? convOf(d) : null; if (!c) continue;
    Object.assign(d, { was: c.was, far: c.far, engine: c.engine, engineName: c.to, p: c.p, voice: c.voice });
    if (c.voice) d.attach.push({ type: "fm6", from: "B1", id: d.np - 1, value: FM6_B0, data: b64(c.voice), auto: true });
  }
  return r;
}
// the places their voices get, before anything is asked: the ones with no room are left out, and said
async function convFit(sounds, extra) {
  const l = sounds.filter((d) => d.voice); if (!l.length || !dev) return sounds;
  const f = placeVoices((await readFm6()).slots, l.map((d) => d.voice)), out = l.filter((d, i) => { d.vto = f.to[i]; return d.vto < 0; });
  if (out.length) extra.push(T("cvNoRoom", { list: nameList(out) }));
  return sounds.filter((d) => !out.includes(d));
}
const nameList = (l, n = 6) => l.slice(0, n).map((d) => d.name).join(", ") + (l.length > n ? " " + T("goneMore", { n: l.length - n }) : "");
const convSaid = (l) => { const c = l.filter((d) => d.was), far = c.filter((d) => d.far); return c.length ? T("cvIn", { n: c.length }) + (far.length ? " " + T("cvFar", { list: nameList(far) }) : "") : ""; };
function readSounds(f) {                               // -> {sounds, warnings} or null (said)
  if (!st.info) { sayK("soundNeedsDevice", null, "warn"); return null; }
  try { return proIn(was26(ownVoices(readSoundFile(f, st.info)))); }
  catch (e) { sayK(e.message === "soundNewer" ? "soundNewer" : "badSound", null, "err"); return null; }
}
function importNotes(r, extra = []) {                  // the warnings, in the person's language
  const w = r.warnings.map(([k, v]) => T(k, v)).concat(extra);
  const needs = [...new Set(r.sounds.flatMap((d) => d.needs))];
  if (needs.length) w.push(T("importNeeds", { list: needs.join(", ") }));
  else if (r.sounds.some((d) => SHARED_ENG.has(d.engineName) && !d.attach.length)) w.push(T("importMayNeed"));
  return w;
}
// what came with the sounds: each to a slot the person picks (a used one only when they say so); the sound then names it
// -> what puts J-DX7's bank back as it was, for when the sounds are not written after all
async function placeAttachments(sounds, notes) {
  const auto = sounds.filter((d) => d.vto >= 0); let back = async () => {};
  if (auto.length && dev) {
    const b = await readFm6(), s2 = b.slots.slice(), put = new Set();
    for (const d of auto) {
      if (!s2[d.vto]) { s2[d.vto] = d.voice; put.add(d.vto); } else if (!sameVoice(s2[d.vto], d.voice)) throw new DeviceError("stale", "object 8 changed since it was read");
      d.p[d.np - 1] = FM6_B0 + d.vto;
    }
    if (put.size) {
      await bkWrite(dev.rq, 8, FM6.bankObj(s2)); notes.push(T("cvPlaced", { list: [...put].map((k) => "B" + (k + 1)).join(", ") }));
      back = async () => { const now = await readFm6(); for (const k of put) if (now.slots[k] && sameVoice(now.slots[k], s2[k])) now.slots[k] = null; await bkWrite(dev.rq, 8, FM6.bankObj(now.slots)); };
    }
  }
  for (const d of sounds) for (const a of d.attach.filter((x) => !x.auto)) {
    if (!dev) { notes.push(T("attachNoDevice", { from: a.from })); continue; }
    const isS = a.type === "sample", data = unb64(a.data);
    if (isS ? !slotInfo(data) : data.length !== 128) { notes.push(T("attachBad", { from: a.from })); continue; }
    const slots = isS ? await readSampleSlots() : (await readFm6()).slots.map((pk, k) => ({ k, name: pk ? FM6.name(FM6.unpack(pk)) : null }));
    const label = (x) => (isS ? "USR" : "B") + (x.k + 1) + ": " + (x.name || T("emptySlot"));
    const free = slots.find((x) => !x.name), what = isS ? slotInfo(data).name : FM6.name(FM6.unpack(data));
    const ans = prompt(T(isS ? "attachSampleQ" : "attachFm6Q", { name: what, from: a.from, list: slots.map(label).join("\n") }), String(((free || slots[0]).k) + 1));
    const k = ans == null ? -1 : (+String(ans).replace(/\D/g, "") || 0) - 1;
    if (!slots[k]) { notes.push(T(a.skip || "attachSkipped", { from: a.from })); continue; }
    if (isS && data.length > slotLen(k, st.info.board)) { notes.push(T("attachTooBig", { name: what, to: "USR" + (k + 1) })); continue; }
    if (slots[k].name && !confirm(T("attachReplace", { slot: label(slots[k]), name: what }))) { notes.push(T(a.skip || "attachSkipped", { from: a.from })); continue; }
    if (isS) await smpWrite(dev.rq, k, data, () => {});
    else { const b = await readFm6(); b.slots[k] = FM6.pack(FM6.unpack(data)); await bkWrite(dev.rq, 8, FM6.bankObj(b.slots)); }
    const to = (isS ? "USR" : "B") + (k + 1);
    d.p[a.id] = relink(a.value, a.from, to);
    notes.push(T("attachPlaced", { name: what, to }));
    if (users && !busyUsers) users = null;            // (the Library reads the unit again when it is shown)
  }
  return back;
}
// (2.0) a sound file into a v5 song: each synth sound becomes a USER sound (the song keeps only the reference) and takes the
// first empty place; its pattern goes into the unit's bank and the place plays it. Drums are the song's own: not taken
function importToSong5(s, f) {
  const r = readSounds(f);
  if (!r) return;
  if (!dev) { sayK("v5ImportNeedsUnit", null, "warn"); return; }
  sq(async () => {
    if (!users || users.err) await readUsers();
    if (!users || users.err) return;
    const extra = [], synth0 = r.sounds.filter((d) => d.kind === 1);
    if (synth0.length < r.sounds.length) extra.push(T("v5ImportDrums"));
    const synth = await convFit(synth0, extra);
    const empty = s.v5.pl.map((x, n) => (x.on ? -1 : n)).filter((n) => n >= 0), slots = freeUsers(synth.length);
    const nput = Math.min(synth.length, empty.length, slots.length);
    if (synth.length > nput) extra.push(T(slots.length < empty.length && slots.length < synth.length ? "userFull" : "importFull", { n: synth.length - nput }));
    if (!nput) { say(importNotes(r, extra).join(" "), "warn"); return; }
    let take; try { take = await czImport(synth.slice(0, nput)); } catch (e) { sayErr(e); return; }
    if (!take) return;
    let back; try { back = await placeAttachments(take, extra); } catch (e) { sayErr(e); return; }
    if (convSaid(take)) extra.unshift(convSaid(take));
    const recs2 = users.recs.slice();
    slots.slice(0, nput).forEach((i, j) => { const d = take[j]; recs2[i] = { engine: d.engine, np: st.info.pcount, name: upName(d.name), p: d.p.slice(), seq: d.seq, kind: USER_KINDS.indexOf(d.cat) + 1 }; });
    if (!(await writeUsers(recs2, "importUserOk", { n: nput }))) { try { await back(); } catch (e) { console.error(e); } return; }
    take.forEach((d, j) => {
      const n = empty[j], x = { ...emptyPlace(), on: true, user: slots[j] + 1 };
      if (d.pat && d.pat.length && patBankOk()) {
        const fr = patFree();
        if (fr >= 0) { st.pbank = putPat(st.pbank, fr, d.pat.slice(0, PBANK.EVN)); x.pat = fr + 1; } else extra.push(T("patBankFull"));
      }
      s.v5.pl[n] = x;
    });
    s.used = true; proj5(s); touched();
    const w = importNotes(r, extra);
    say(T("importSongOk", { n: nput }) + (w.length ? " " + w.join(" ") : ""), w.length ? "warn" : "ok");
    render();
  });
}
function importToSong(s, f) {
  if (f && typeof f.text === "function") {            // (a file dropped on the list: read it first; the picker gives it parsed)
    f.text().then((txt) => { let j; try { j = JSON.parse(txt); } catch { sayK("badSound", null, "err"); return; } importToSong(s, j); });
    return;
  }
  verOk(f).then((ok) => ok && importToSongOk(s, f));
}
function importToSongOk(s, f) {
  if (v5on(s)) { importToSong5(s, f); return; }
  const r = readSounds(f);
  if (!r) return;
  sq(async () => {
    const extra = [], take = [];
    for (const d of r.sounds) {
      if (d.kind === 2 && (s.snd.some((x) => x.kind === 2) || take.some((x) => x.kind === 2))) { extra.push(T("importDrumsHas", { name: d.name || "DRUMS" })); continue; }
      take.push(d);
    }
    const room = s.snd.filter((x) => !x.kind).length;
    if (take.length > room) extra.push(T("importFull", { n: take.length - room }));
    const put = take.slice(0, room);
    await placeAttachments(put, extra);
    songToNp(s, st.info.pcount);
    for (const d of put) {
      const k = d.kind === 2 ? s.snd.map((x) => !x.kind).lastIndexOf(true) : s.snd.findIndex((x) => !x.kind);
      s.snd[k] = { kind: d.kind, engine: d.engine, preset: 0, user: 0, name: cleanName(d.name, 8), p: d.p.slice() };
      s.pat[k] = [];
      if (d.kind === 1 && d.pat.length) {                 // (its pattern: into the unit's bank, the sound pointing at it)
        const f = patBankOk() ? patFree() : -1;
        if (f >= 0) { st.pbank = putPat(st.pbank, f, d.pat.slice(0, PBANK.EVN)); patPoint(s, k, f); }
        else if (patBankOk()) extra.push(T("patBankFull"));
        else s.pat[k] = d.pat.slice(0, LNP.ARP_PATN);
      }
    }
    // (QA Web QW-N3) a 1.4.1 song keeps only the engine, the preset or USER place, the level and the pan of a sound: an imported
    // sound goes to a free USER place (its name), which the song plays; none free (or no unit): said, not "Send to keep them"
    if (mixOnly()) {
      let lost = 0;
      for (const d of put) {
        if (d.kind !== 1) continue;
        const k = s.snd.findIndex((x, j) => x.kind === 1 && x.user === 0 && x.engine === d.engine && x.name === cleanName(d.name, 8) && JSON.stringify(x.p) === JSON.stringify(d.p) && j >= 0);
        if (k < 0) continue;
        const i = dev ? await songSoundToUser(s, k, null, false, cleanName(d.name, 8) || "SOUND") : null;
        if (i != null) { s.snd[k].user = i + 1; const r2 = users && users.recs[i]; if (r2 && r2.name) s.snd[k].name = cleanName(r2.name, 8); }
        else lost++;
      }
      if (lost) extra.push(T("importMixLost", { n: lost }));
    }
    if (put.length) { s.used = true; touched(); }
    const w = importNotes(r, extra);
    say(T("importSongOk", { n: put.length }) + (w.length ? " " + w.join(" ") : ""), w.length ? "warn" : "ok");
    render();
  });
}

// ---- the unit's library: USER presets (objects 6, 7), user samples (USR1.., SMP_*), the FM6 bank (object 8)
let users = null;                                      // {raw: [bank 6, bank 7], recs: [32], sel} | {err}
let busyUsers = false;                                 // (an import into USER: its own read follows)
let lib = null;                                        // {smp: [{k, name, seconds}], fm6: {raw, slots}} | {err}
async function readUsers() {
  if (!dev || busy) return;
  busyOn("reading");
  try {
    const items = await bkList(dev.rq), raw = [], lay = userLayout(items, dev.id && dev.id.version ? dev.id.version >= 567140 : null, is27u(st.info));   // (1.0: USER 144/240 in banks 52..)
    for (const id of lay.ids) { const it = items.find((x) => x.id === id); raw.push(it && it.len ? await bkRead(dev.rq, it) : new Uint8Array(0)); }
    users = { lay, raw, recs: recsFor(st.info, decodeUsers(lay, raw)).slice(0, lay.slots), old: recsFor(st.info, decodeUsers(lay, raw)).slice(lay.slots), sel: new Set(), kf: users && users.kf, ef: users && users.ef, q: users && users.q };
    lib = { smp: await readSampleSlots(), fm6: await readFm6() };
  } catch (e) { users = { err: true }; sayErr(e); }
  finally { busy = false; render(); }
}
// the sample slots this unit has: by SMP_INFO's capacities (1.4 SMK-37: USR1-2, Core 6ba6295; before: USR1), else by model
let smpN = null;
const smpSlots = () => smpN ?? (st.info && st.info.board === 1 ? 1 : SMP_SLOTS);
async function smpCount() {
  if (smpN == null && dev) { try { smpN = (await EX.readSlots(dev.rq, st.info.board)).reduce((m, x) => Math.max(m, x.k + 1), 0) || null; } catch (_) {} }
  return smpSlots();
}
// the user sample slots: their header only (name, length); BK objects 32.. as BK_LIST names them
async function readSampleSlots() {
  const items = await bkList(dev.rq), out = [], n = await smpCount();
  for (let k = 0; k < n; k++) {
    const it = items.find((x) => x.id === 32 + k);
    if (!it || !it.len) { out.push({ k, name: null }); continue; }
    const g = parse[CMD.BK_GET](await dev.rq(req.bkGet(32 + k, 0, 32), { timeout: 1500, retries: 2 }));
    const hd = new Uint8Array(SMP.HDR_LEN); hd.set(g.data.slice(0, 32));
    const i = slotInfo(hd);
    out.push({ k, name: i ? i.name || "USR" + (k + 1) : null, seconds: i ? i.seconds : 0 });
  }
  return out;
}
async function readSampleImg(k) {
  const it = (await bkList(dev.rq)).find((x) => x.id === 32 + k);
  return it && it.len ? bkRead(dev.rq, it) : null;
}
async function readFm6() {
  const it = (await bkList(dev.rq)).find((x) => x.id === 8);
  const raw = it && it.len ? await bkRead(dev.rq, it) : new Uint8Array(0), slots = FM6.bankUnobj(raw);
  if (!slots) throw new Error("FM6 bank: unknown format");
  return { raw, slots };
}
async function readFm6Patch(k) { return (await readFm6()).slots[k] || null; }
// the unit's object still equals what was read (another editor or the unit itself may have changed it): else refuse (lost update)
async function unchanged(id, raw) {
  const it = (await bkList(dev.rq)).find((x) => x.id === id), len = it ? it.len : 0;
  if (len !== (raw ? raw.length : 0) || (len && it.crc !== crc32(raw))) throw new DeviceError("stale", `object ${id} changed since it was read`);
}
const fm6Put = async (slots) => { await unchanged(8, lib && lib.fm6 && lib.fm6.raw); await bkWrite(dev.rq, 8, FM6.bankObj(slots)); };
// recs2: the 32 as they should be; writes the banks that changed
async function writeUsers(recs2, okKey, vars) {
  if (!dev || busy || !users || users.err) return false;
  busyOn("sending");
  try {
    if (users.lay.unsure) {                                  // (1.4: every bank empty, the layout found by writing one)
      const lay = await BK.userLayoutOf(dev.rq, await bkList(dev.rq), is27u(st.info));
      const its = await bkList(dev.rq);                      // (finding the layout wrote a bank: what is there now is the base)
      users.lay = lay; users.raw = [];
      for (const id of lay.ids) { const it = its.find((x) => x.id === id); users.raw.push(it && it.len ? await bkRead(dev.rq, it) : new Uint8Array(0)); }
    }
    // (2.7) USER sounds of an engine this unit retired, new to it: said before anything is written
    const gone = usersGone(st.info, recs2.map((r, i) => [i, r === users.recs[i] ? null : r]), users.recs);
    if (gone.length && !confirm(goneUQ(gone))) { sayK("uGoneNo", null, "warn"); return false; }
    const { ids, per } = users.lay;
    for (let b = 0; b < ids.length; b++) {
      const part = recs2.slice(b * per, b * per + per).map((r, i) => (r === users.recs[b * per + i] ? undefined : r && !r.newer ? { ...r, p: fit26(r.engine, r.p, st.info) } : r));
      if (part.every((r) => r === undefined)) continue;
      await unchanged(ids[b], users.raw[b]);
      const bytes = encodeUserBank(users.lay, part, users.raw[b]);
      const less = async (x) => {
        if (!confirm(T("usersNewerQ", { list: x.left.join(", ") }))) { sayK("usersNewerNo", null, "warn"); return false; }
        await bkWrite(dev.rq, ids[b], x.b); return true;
      };
      if (users.lay.v === 3 && newerLost(bytes, st.info.nengines)) { if (!(await less(withoutNewer(bytes, b)))) return false; continue; }
      try { await bkWrite(dev.rq, ids[b], bytes); } catch (e) {   // (a unit gone back to a firmware of before refuses a bank with presets of the newer one, soundfile.js)
        const x = e.key === "invalid" && users.lay.v === 3 ? withoutNewer(bytes, b, st.info) : null; if (!x || !x.left.length) throw e;
        if (!(await less(x))) return false;
      }
    }
    const reused = recs2.map((r, i) => (r && !users.recs[i] && uUsers(i).length ? uLabel(i) : null)).filter(Boolean);
    if (reused.length) say(T(okKey, vars) + " " + T("userReused", { list: reused.join(", ") }), "warn"); else sayK(okKey, vars, "ok");
    return true;
  } catch (e) { sayErr(e); return false; }
  finally { busy = false; await readUsers(); }
}
// (a USER sound of a newer firmware, soundfile.js: kept as it is; what needs its values is not done, and said)
const newerU = (r) => { if (r && r.newer) sayK("uNewer", { name: r.name }, "warn"); return !!(r && r.newer); };
const uEngine = (u) => { const g = userNow(st.info, u.engine), n = engineLabel(st.info, u.engine) || "?"; return g ? T("uGoneAs", { e: n, as: `${g.eng} ${g.name}` }) : n; };
const recOut = (r) => ({ name: r.name, kind: 1, engine: r.engine, np: r.np, p: cutP(r.p, r.np), seq: r.seq, cat: r.kind ? USER_KINDS[r.kind - 1] : "", ...(r.newer ? { newer: true } : {}) });
// (QW-N4) the empty places no song still points at come first: a new sound must not change what an existing song plays
// (2.7) J-CZ1's envelopes edited live in the USER's last bank (soundfile.js czPlace): a sound's, from the unit
const czRaw = () => (users && users.lay && users.lay.czId !== undefined ? users.raw[users.lay.ids.length - 1] : null);
const czEnv = (d) => { const k = czRef(d), raw = czRaw(); return k >= 0 && raw ? czRecords([raw]).get(k) || null : null; };
const czWrite = async (bytes) => { const b = users.lay.ids.length - 1; await unchanged(users.lay.czId, users.raw[b]); await bkWrite(dev.rq, users.lay.czId, bytes); users.raw[b] = bytes; };
// sounds from a file, before they are written: their envelopes to free places of this unit (written first: a cut leaves one unused, never a
// sound with another's). -> the sounds with their TREF, or null (said; nothing written)
async function czImport(take) {
  if (!users.lay || users.lay.czId === undefined) return take;
  const raw = czRaw(), unit = czRecords([raw]), busy = new Set(), add = new Map(), out = [];
  const use = (r) => { const k = czRef(r); if (k >= 0) busy.add(k); };
  users.recs.forEach(use); (users.old || []).forEach((r, k) => { if (r) busy.add(k); });
  for (let t = 0; t < 4; t++) try { const d = parseDump(await dev.rq([29, [t]], { timeout: 800, retries: 1 })); use({ engine: d.engine, p: d.p }); } catch (e) { console.warn("TRACK_DUMP", e); }
  for (const d of take) {
    const complete = d.engine === 2 && d.p.length > OWN.ID0 + 6 && d.p[OWN.ID0 + 4];
    if (!complete || d.p[OWN.ID0 + 6] < CZT.REF0) { out.push(d); continue; }
    const env = d.cze ? unb64(d.cze) : null;
    if (czRef(d) < 0 || !env || env.length !== CZT.RSIZE || env[0] !== CZT.USED) { sayK("czNoEnv", { name: d.name }, "warn"); return null; }
    const cur = new Map([...unit, ...add]), placed = czPlace([d], new Map([[czRef(d), env]]), cur, busy);
    if (placed.full.length) { sayK("czFull", null, "warn"); return null; }
    const k = czRef(placed.recs[0]); busy.add(k); add.set(k, placed.store.get(k)); out.push(placed.recs[0]);
  }
  const fresh = new Map([...add].filter(([k, v]) => !(unit.get(k) && unit.get(k).every((x, i) => x === v[i]))));
  if (fresh.size) await czWrite(putCzRecords(raw, fresh));
  return out;
}
// old places still to be emptied: their songs are repointed in the editor and not saved yet
const oldPending = new Map();
async function oldErase({ id, k, name }) {
  const it = (await bkList(dev.rq)).find((x) => x.id === id);
  if (!it || !it.len) return;
  const bytes = Uint8Array.from(await bkRead(dev.rq, it)), o = 4 + k * UP3.RSIZE, r = decodeUpBank3(bytes)[k];
  if (!r || r.name !== name) return;                     // (not that sound any more: left alone)
  bytes.fill(0, o, o + UP3.RSIZE); await bkWrite(dev.rq, id, bytes);
}
async function oldFlush() {                              // after the songs were saved
  for (const [from, x] of oldPending) if (x.dev === dev && !uUsers(from).length) { await oldErase(x); oldPending.delete(from); users = null; }
}
// (2.7) a USER sound a version before stored in the envelopes' bank: moved to a free slot when asked, the old place emptied only once the
// copy reads back, and the songs and favourites that used it pointed at its new place
async function moveOld(k) {
  const r = users.old[k], from = users.lay.slots + k, to = freeUsers(1)[0];
  if (to === undefined) { sayK("oldNoRoom", null, "warn"); return; }
  const songs = uUsers(from);
  if (!confirm(T("oldMoveQ", { name: r.name, from: uLabel(from), to: uLabel(to) }))) return;
  const recs2 = users.recs.slice(); recs2[to] = r;
  if (!(await writeUsers(recs2, "oldCopied", { to: uLabel(to) }))) return;
  const got = users && users.recs && users.recs[to];
  if (!got || got.name !== r.name || got.engine !== r.engine || got.p.join() !== r.p.join()) { sayK("oldCheck", { to: uLabel(to) }, "warn"); return; }
  busyOn("sending");
  try {
    if (songs.length) oldPending.set(from, { dev, id: users.lay.czId, k, name: r.name });
    else await oldErase({ id: users.lay.czId, k, name: r.name });
    const it = (await bkList(dev.rq)).find((x) => x.id === 50);      // (the library favourites: 16 x u16, 0x8000 | slot)
    if (it && it.len) { const f = Uint8Array.from(await bkRead(dev.rq, it)), v = new DataView(f.buffer); let n = 0;
      for (let i = 0; i + 1 < f.length; i += 2) if (v.getUint16(i, true) === (0x8000 | from)) { v.setUint16(i, 0x8000 | to, true); n++; }
      if (n) await bkWrite(dev.rq, 50, f); }
    st.songs.forEach((s) => { if (!s || !s.used) return;
      (s.ref || []).forEach((x) => { if (x && x.kind === LNP.REF_USR && x.a === from) x.a = to; });
      s.snd.forEach((d) => { if (d.kind === 1 && d.user === from + 1) d.user = to + 1; });
      if (v5on(s) && s.v5.pl.some((x) => x.user === from + 1)) { s.v5.pl.forEach((x) => { if (x.user === from + 1) x.user = to + 1; }); proj5(s); } });
    if (songs.length) { touched(); say(T("oldMovedSongs", { to: uLabel(to), n: songs.length }), "warn"); } else sayK("oldMoved", { to: uLabel(to) }, "ok");
  } catch (e) { sayErr(e); }
  finally { busy = false; await readUsers(); }
}
const oldCard = () => (users && users.old && users.old.some(Boolean) ? h("section", { class: "card", id: "uOld" }, h("h2", {}, T("oldTitle")), h("p", { class: "note" }, T("oldNote")),
  h("table", {}, h("tbody", {}, users.old.map((r, k) => (r ? h("tr", {}, h("td", { class: "n" }, uLabel(users.lay.slots + k)), h("td", {}, r.name), h("td", { class: "note" }, r.newer ? "" : uEngine(r)),
    h("td", {}, oldPending.has(users.lay.slots + k) ? h("span", { class: "note" }, T("oldWaits")) : h("button", { class: "small", disabled: busy, onclick: () => moveOld(k) }, T("oldMove")),
      r.newer ? "" : h("button", { class: "small", onclick: () => exportSounds([recOut(r)], r.name) }, T("exportSound")))) : null))))) : null);
function freeUsers(n) {
  const clean = [], used = [];
  users.recs.forEach((r, i) => { if (!r) (uUsers(i).length ? used : clean).push(i); });
  return clean.concat(used).slice(0, n).sort((x, y) => x - y);
}
async function importToUsers(f) {
  if (!users || users.err || !(await verOk(f))) return;
  const r = readSounds(f);
  if (!r) return;
  const synth0 = r.sounds.filter((d) => d.kind === 1), extra = [];
  if (synth0.length < r.sounds.length) extra.push(T("importNoDrumsUser"));
  let synth = synth0; try { synth = await convFit(synth0, extra); } catch (e) { sayErr(e); return; }
  const slots = freeUsers(synth.length);
  if (slots.length < synth.length) extra.push(T("importFull", { n: synth.length - slots.length }));
  if (synth.some((d) => d.ye)) { const YP = await import("./yepage.js" + new URL(import.meta.url).search); synth.forEach((d) => { const t = YP.cameFromYe(T, d, is28u()); if (t) extra.push(`${d.name}: ${t}`); }); }
  if (!slots.length) { say(importNotes(r, extra).join(" "), "warn"); return; }
  let take = synth.slice(0, slots.length); const conv = convSaid(take);
  if (!confirm(T("toUserQ", { n: slots.length, list: slots.map((i) => i + 1).join(", ") }) + (conv ? "\n\n" + conv : ""))) return;
  try { take = await czImport(take); } catch (e) { sayErr(e); return; }
  if (!take) return;
  busyUsers = true; busyOn("sending"); let back;
  try { back = await placeAttachments(take, extra); } catch (e) { sayErr(e); if (take.some((d) => d.voice)) { header(); return; } } finally { busy = false; busyUsers = false; }
  const recs2 = users.recs.slice();
  slots.forEach((i, j) => { const d = take[j]; recs2[i] = { engine: d.engine, np: st.info.pcount, name: upName(d.name), p: d.p.slice(), seq: d.seq, kind: USER_KINDS.indexOf(d.cat) + 1 }; });
  const w = importNotes(r, extra);
  if (!(await writeUsers(recs2, "importUserOk", { n: slots.length }))) { if (back) { try { await back(); await readUsers(); } catch (e) { console.error(e); } } }
  else { take.forEach((d) => { if (d.ye) PASS.put(PASS.lnpKey(d.engineName, d.p), d.ye); }); if (w.length) say(T("importUserOk", { n: slots.length }) + " " + w.join(" "), "warn"); }
}
// a factory preset's values (np, and its engine's own on 2.6), read from the unit: a track borrowed, put back. On 2.6 a SAMPLE whose set
// is not there plays as another engine: those are not its values
async function facValues(e, k) {
  const np = st.info.pcount, se = new SoundEditor(dev.rq, st.info);
  let now;
  try {
    await se.borrow(0);
    // (QW-26-18: the unit changes to the other a moment after it has the preset's values: read again when that came first)
    for (let i = 0; i < 4 && !(now && now.engine === e); i++) { await se.ask(CMD.PRESET, [e, k, se.seq()], 1500); now = await se.dump(0); }
  } finally { await se.close(); }
  if (is26u(st.info) && now.engine !== e) throw new DeviceError("facNoSet", facName(e, k) || `#${k + 1}`);
  return mapByCount(now.p, np, np);
}
// (QA Elite B3, 2026-12-16) on a unit that keeps only the mix in a song (1.1+), a song's own sound's p[] holds the mix and
// zeros: its real values are its USER's or its factory preset's. -> p[] (np values) as the unit plays place k, the song's
// level and pan (and its arp on MODE PAT) on top; read from the unit for a factory preset (a track borrowed, put back)
async function realSoundP(s, k) {
  const d = s.snd[k], np = st.info.pcount, ps = placeSound(s, k);
  if (!ps) return null;
  let p = ps.p;
  p = p ? mapByCount(p, p.length, np) : await facValues(ps.engine, ps.preset);
  p[0] = d.p[0]; p[39] = d.p[39]; p[40] = 0;
  if (d.p[17] === 15) for (let i = 17; i <= 24; i++) p[i] = d.p[i];    // (ARP MODE PAT: the song's arp)
  return { engine: ps.engine, p };
}
async function songSoundToUser(s, k, slot = null, update = false, autoName = null) {   // (slot: the USER place picked; none: the first free one; update: that place's own sound, its name kept, nothing asked)
  if (!users || users.err) await readUsers();
  if (!users || users.err) return;
  const [i] = slot != null ? [slot] : freeUsers(1);
  if (i == null) { sayK("userFull", null, "warn"); return; }
  if (slot != null && users.recs[i] && !update && !confirm(T("dndUserQ", { u: uLabel(i), name: users.recs[i].name, j: sndName(s.snd[k]) }))) return;
  const d = s.snd[k], np = s.np || st.info.pcount;
  if (d.kind === 1 && !d.user) { const lv = facLive(d.engine, d.preset); await facNameNow(lv ? lv.e : d.engine, lv ? lv.p : d.preset); }   // (B12: its preset's name and type, not "FM6" / "----")
  const name = autoName != null ? autoName : update && users.recs[i] ? users.recs[i].name : prompt(T("toUserName", { n: i + 1 }), upName(sndName(d)));
  if (name == null) return;
  const recs2 = users.recs.slice();
  const kn = update && users.recs[i] ? users.recs[i].kind : d.user && users.recs[d.user - 1] ? users.recs[d.user - 1].kind : USER_KINDS.indexOf(kindOfPreset(d.engine, facName(d.engine, d.preset) || (sed && sed.d === d && sed.names ? sed.names.list[d.preset] : "")) || "") + 1;
  let eng = d.engine, pv = mapByCount(d.p, np, st.info.pcount);
  if (mixOnly() && d.kind === 1 && s.slot !== "U" && autoName == null && !(sed && sed.d === d)) {   // (not open: its p[] is the mix only, B3; an imported one (autoName) has its own)
    const r = await realSoundP(s, k);
    if (!r) { sayK("dndNoUser", { u: uLabel(d.user - 1) }, "warn"); return; }
    eng = r.engine; pv = r.p;
  }
  recs2[i] = { engine: eng, np: st.info.pcount, name: upName(name), p: pv, seq: null, kind: kn || 0 };
  return (await writeUsers(recs2, "toUserOk", { n: i + 1, name: upName(name) })) ? i : null;
}
// a long write (a sample, the FM6 bank), the device's refusals said; then the library read again
async function libWrite(f, okKey, vars) {
  if (!dev || busy) return;
  busyOn("sending"); progress(0);
  try { await f(); sayK(okKey, vars, "ok"); }
  catch (e) { sayErr(e); }
  finally { busy = false; progress(null); await readUsers(); }
}
let smpLoop = false;
async function uploadSample(k, file) {
  let x;
  try { x = await decodeAudio(await file.arrayBuffer()); } catch (e) { console.error(e); sayK("smpBadFile", { name: file.name }, "err"); return; }
  const base = file.name.replace(/\.[^.]*$/, "");
  let built;
  try { built = slotImage(fileSafe(base).toUpperCase().replace(/[^A-Z0-9]/g, "").slice(0, 8) || "SAMPLE", x, { root: rootFromName(base), loop: smpLoop, size: slotLen(k, st.info.board) }); }
  catch (e) { sayK("smpBadFile", { name: file.name }, "err"); return; }
  const cur = lib.smp[k];
  if (!confirm(T(cur.name ? "smpReplaceQ" : "smpSendQ", { k: k + 1, old: cur.name || "", name: file.name, s: built.seconds.toFixed(1) }) + (built.cut ? "\n" + T("smpCut", { s: slotSeconds(k, st.info.board).toFixed(1) }) : ""))) return;
  const total = built.img.length - SMP.DATA_OFF;
  let done = 0;
  await libWrite(() => smpWrite(dev.rq, k, built.img, (n) => { done += n; progress(done / total); }), "smpSent", { k: k + 1, s: built.seconds.toFixed(1) });
}
// ---- example samples (Jim 2026-12-11: the factory recordings left the firmware; the build serves them as slot images)
const EX_BASE = new URL("../samples/examples/", location.href).href;
let ex = null;                                         // {sets, want: Set of ids} | {err}
async function exLoad() {
  try { const sets = EX.forBoard(await EX.fetchIndex(EX_BASE), st.info.board); ex = { sets, want: new Set(sets.filter((x) => EX.DEFAULT_ON.includes(x.name)).map((x) => x.id)) }; }
  catch (e) { console.warn(e); ex = { err: true }; }
  render();
}
const exSlots = () => lib.smp.map((x) => ({ k: x.k, name: x.name, cap: slotLen(x.k, st.info.board) }));
async function exInstall() {
  const todo = EX.plan(ex.sets, exSlots(), ex.want).filter((p) => p.why === "ok");
  if (!todo.length || !dev || busy) return;
  if (!confirm(T("exQ", { list: todo.map((p) => `${p.x.name} → USR${p.k + 1}`).join(", ") }))) return;
  busyOn("sending"); progress(0);
  let r = null;
  try { r = await EX.installSets(dev.rq, st.info.board, EX_BASE, ex.sets, ex.want, progress); } catch (e) { sayErr(e); }
  busy = false; progress(null); await readUsers();
  if (!r) return;
  const bad = r.filter((p) => p.why === "failed"), ok = r.filter((p) => p.why === "ok");
  if (!bad.length) sayK("exOk", { n: ok.length }, "ok");
  else if (bad[0].err && bad[0].err.key) sayErr(bad[0].err);
  else if (bad[0].err && bad[0].err.file) say(T("exBadFile", { name: bad[0].x.name, why: bad[0].err.message }), "err");
  else say(T("exCheck", { list: bad.map((p) => p.x.name).join(", ") }) + (bad[0].err ? ` (${bad[0].err.message})` : ""), "err");
}
function examplesCard() {
  const card = (...b) => h("section", { class: "card cat" }, h("h2", {}, T("exTitle"), hq("lib.ex", T("exTitle"))), h("p", { class: "note" }, T("exNote")), ...b);
  if (!ex) { exLoad(); return card(h("p", { class: "note" }, T("exLoading"))); }
  if (ex.err || !ex.sets.length) return card(h("p", { class: "note" }, T("exNone")));
  const pl = EX.plan(ex.sets, exSlots(), new Set(ex.sets.map((x) => x.id)));
  const pick = EX.plan(ex.sets, exSlots(), ex.want);
  const rows = ex.sets.map((x) => {
    const there = pl.find((p) => p.x === x && p.why === "there"), q = pick.find((p) => p.x === x);
    return h("tr", {},
      h("td", { class: "c" }, there ? "✓" : h("input", { type: "checkbox", checked: ex.want.has(x.id), disabled: busy, title: T("tipExPick"),
        onchange: (e) => { e.target.checked ? ex.want.add(x.id) : ex.want.delete(x.id); render(); } })),
      h("td", {}, h("b", {}, x.name)), h("td", { class: "note" }, Math.round(x.bytes / 1024) + " KB"),
      h("td", { class: "note" }, there ? T("exThere", { k: there.k + 1 }) : q ? (q.why === "ok" ? "→ USR" + (q.k + 1) : T("exNoSlot")) : ""));
  });
  const n = pick.filter((p) => p.why === "ok").length;
  return card(h("table", { class: "snd", "data-hg": "1" }, h("tbody", {}, rows)),
    h("div", { class: "row" }, h("button", { class: "primary", title: T("tipExInstall"), disabled: busy || !n, onclick: exInstall }, T("exInstall", { n })), hq("lib.exinstall", T("exInstall", { n: "" }).replace(/[()]/g, "").trim()),
      pick.some((p) => p.why === "noSlot") ? h("span", { class: "note" }, T("exFree")) : null));
}
// (PO / Jim 2026-12-11: "importing DX7 sounds is what makes it viable") a DX7 file opens as a list of its voices: tick
// the ones wanted, each to a B slot (the free ones in order; a used one is said), hear one on a track before writing
let fx = null;                                         // {file, r, rows: [{v, name, alg, on, to}], t, se, on: row heard}
// (Core 7a6c4b8) LIVEnPERF's own FM6 voices, docs/fm6/examples: offered as a DX7 file whose voices go to the free B slots
const FM6_EX = new URL("../fm6/examples/livenperf-fm6.syx", location.href).href;
function fm6Import(file, examples = false) {
  sq(async () => {
    let r;
    try { r = FM6.parseSysex(new Uint8Array(await file.arrayBuffer())); } catch { r = { voices: [] }; }
    if (examples) r.voices = r.voices.filter((x) => !/^INIT VOICE/.test(x.name || ""));   // (the bank's 5 empty ones)
    if (!r.voices.length) { sayK(examples ? "fm6ExNone" : "fm6NoVoice", { name: file.name }, "err"); return; }
    await fxStop();
    fx = { file: file.name, examples, r, t: 0, se: null, on: null, rows: r.voices.map((x) => ({ v: x.v, name: x.name || "?", alg: (x.v[134] & 31) + 1, on: false, to: null })) };
    if (fx.rows.length === 1) fxTick(fx.rows[0], true);
    if (examples) fx.rows.forEach((x) => { if (fxFree().length) fxTick(x, true); });   // (only into free slots, in order)
    render();
  });
}
function fm6Examples() {
  sq(async () => {
    let res = null;
    try { res = await fetch(FM6_EX, { cache: "no-cache" }); } catch (_) { /* below */ }
    if (!res || !res.ok) { sayK("fm6ExNone", null, "err"); return; }
    const b = await res.arrayBuffer();
    fm6Import({ name: T("fm6ExName"), arrayBuffer: async () => b }, true);
  });
}
// the free slots no ticked row takes, in order
const fxFree = () => lib.fm6.slots.map((x, k) => (x || fx.rows.some((r) => r.on && r.to === k) ? -1 : k)).filter((k) => k >= 0);
function fxTick(row, on) {
  row.on = on;
  if (on && row.to == null) { const f = fxFree(); row.to = f.length ? f[0] : null; }
  if (!on) row.to = null;
}
// (Jim 2026-12-12: "Tick as many as fit" did nothing on a full bank, said now; Tick all fills the free slots, then B1..)
function fxTickFit() {
  fx.rows.forEach((x) => fxTick(x, false));
  fx.rows.forEach((x) => { if (fxFree().length) fxTick(x, true); });
  if (!fx.rows.some((x) => x.on)) sayK("fm6NoFree", null, "warn"); else say("");
  render();
}
function fxTickAll() {
  fx.rows.forEach((x) => fxTick(x, false));
  const free = fxFree(), used = lib.fm6.slots.map((x, k) => (x ? k : -1)).filter((k) => k >= 0);
  const order = [...free, ...used];
  fx.rows.slice(0, FM6.BANK_N).forEach((x, i) => { x.on = true; x.to = order[i]; });
  say(""); render();
}
async function fxStop() {
  if (!fx || !fx.se) return;
  const se = fx.se;
  fx.se = null; fx.on = null;
  try { await se.close(); } catch (e) { console.error(e); }
  say("");                                                   // (QA D-1: "... play the keys" no longer true)
}
function fxListen(i) {
  if (!dev) { sayK("soundNeedsDevice", null, "warn"); return; }
  const eng = engineAt(st.info, "FM6");
  if (eng < 0) { sayK("fm6NoEngine", null, "warn"); return; }
  sq(async () => {
    const first = !fx.se;
    if (first) { const se = new SoundEditor(dev.rq, st.info); await se.borrow(fx.t); fx.se = se; }
    await fx.se.audition(FM6.pack(fx.rows[i].v), eng, first);
    fx.on = i; sayK("fm6Hear", { name: fx.rows[i].name, t: fx.t + 1 }, "ok"); render();
  });
}
// (Jim 2026-12-12, UX option A: "importing makes the sound") each voice written to B also becomes a USER sound, ready to
// play: engine FM6, the voice's name, PTCH = its B (8 + k: F1-F8 come first), macros at 0, the rest as the factory FM6
// presets have it (read from the unit: preset 0 on a borrowed track). The USER sound points at B (no copy: 0 B of firmware)
const FM6_B0 = 8;
let fm6Def = null;                                     // {dev, p}: a factory FM6 preset's values on this unit
async function fm6Defaults() {
  if (fm6Def && fm6Def.dev === dev) return fm6Def.p;
  const eng = engineAt(st.info, "FM6");
  const se = new SoundEditor(dev.rq, st.info);
  await se.borrow(0);
  let now;
  try { now = await se.preset({ kind: 1, engine: eng, preset: 0, np: st.info.pcount, p: new Array(st.info.pcount).fill(0) }, eng, 0); }
  finally { try { await se.close(); } catch (e) { console.error(e); } }
  fm6Def = { dev, p: now.p.slice(0, st.info.pcount) };
  return fm6Def.p;
}
function fm6UserRec(def, name, k) {
  const np = st.info.pcount, p = def.slice(0, np);
  for (let i = 0; i < 7; i++) p[np - 8 + i] = 0;      // (ALG FB MLVL MRAT MEG VMOD DTUN: the voice as it is)
  p[np - 1] = FM6_B0 + k;                             // PTCH: Bk
  return { engine: engineAt(st.info, "FM6"), np, name: upName(name), p, seq: null };
}
// the sounds that play B(k+1): USER sounds and the songs' own (the editor has all of them read)
function bUsers(k) {
  const eng = st.info ? engineAt(st.info, "FM6") : -1, out = [];
  if (eng < 0) return out;
  if (users && users.recs) users.recs.forEach((r, i) => { if (r && r.engine === eng && r.p[r.np - 1] === FM6_B0 + k) out.push(`${uLabel(i)} ${r.name}`); });
  st.songs.forEach((s, j) => { if (s && s.used) s.snd.forEach((d, n) => { const np = s.np || st.info.pcount; if (d.kind === 1 && d.engine === eng && d.p[np - 1] === FM6_B0 + k) out.push(`${s.name || slotLabel(j)} ${n + 1}`); }); });
  return out;
}
// (0.21.10, Jim: "la idea de recorrer esa lista es poder mandarlo a las canciones") USER sounds of the Library put into a
// song: the row's "To song" (or the selected ones) opens a panel: song + place 1-16; places 1-7 take a copy (editable in
// the song), 8-16 play the USER slot itself. Several sounds fill the empty places from the one chosen on. As the picker's
// Use (pickTake): nothing is written until Send
let uTo = null;                                         // {list: [USER index | {e, p, name} (0.22: a factory preset)...], s: song slot, k: place}
const uToName = (it) => (typeof it === "number" ? users && users.recs && users.recs[it] && users.recs[it].name : it.name);
const placeName = (so, k) => (v5on(so) ? (so.v5.pl[k].on ? info5(so.v5.pl[k]).name : "") : k < LNP.SND ? (so.snd[k].kind ? (so.snd[k].kind === 2 ? T("drums") : sndName(so.snd[k])) : "")
  : so.ref && so.ref[k - LNP.SND] && so.ref[k - LNP.SND].kind ? refInfo(so.ref[k - LNP.SND]).name : "");
function uToOpen(list) {
  const songs = st.songs.filter((x) => x && x.used);
  if (!songs.length) { sayK("uToNoSong", null, "warn"); return; }
  const cur = uTo && st.songs[uTo.s] && st.songs[uTo.s].used ? uTo.s : songs[0].slot;
  uTo = { list, s: cur, k: uTo ? uTo.k : v5on(st.songs[cur]) ? -1 : 0 }; render();
}
function uToDo() {
  const so = st.songs[uTo.s], nPl = v5on(so) ? 16 : so.ver === LNP.VER && so.ref ? LNP.SNDS : LNP.SND, list = uTo.list.slice();
  if (sed) { sayK("closeSoundFirst", null, "warn"); return; }
  let places;
  if (v5on(so)) {                                      // (2.0: a place of the list: the first empty one, or the one chosen; a sound goes by reference)
    const empties = so.v5.pl.map((x, n) => (x.on ? -1 : n)).filter((n) => n >= 0);
    if (list.length === 1) places = [uTo.k >= 0 ? uTo.k : empties[0]];
    else places = (uTo.k >= 0 ? empties.filter((n) => n >= uTo.k) : empties).slice(0, list.length);
    if (places.length < list.length || places[0] == null) { sayK("uToNoRoom", { n: list.length, m: places.filter((n) => n != null).length, name: so.name || slotLabel(so.slot) }, "warn"); return; }
    if (list.length === 1 && so.v5.pl[places[0]].on && !confirm(T("v5ReplaceQ", { name: so.name || slotLabel(so.slot) }))) return;
    list.forEach((it, j) => { const x = typeof it === "number" ? { user: it } : it; if (x.user != null && !(users && users.recs && users.recs[x.user])) return; clearPlace5(so, places[j]); putSound5(so, places[j], x); });
    uTo = null; done5(so);
    sayK("uToOk5", { list: places.map((n) => n + 1).join(", "), name: so.name || slotLabel(so.slot) }, "ok"); return;
  }
  if (list.length === 1) places = [uTo.k];
  else { places = []; for (let k = uTo.k; k < nPl && places.length < list.length; k++) if (!placeName(so, k)) places.push(k); }
  if (places.length < list.length) { sayK("uToNoRoom", { n: list.length, m: places.length, name: so.name || slotLabel(so.slot) }, "warn"); return; }
  if (list.length === 1 && placeName(so, places[0]) && !confirm(T("dndReplaceQ", { n: places[0] + 1, name: so.name || slotLabel(so.slot) }))) return;
  if (list.length === 1 && typeof list[0] !== "number" && places[0] < LNP.SND) {   // (a factory preset into places 1-7: it opens in the song, Done keeps it)
    uTo = null; tab = "set"; cur = so.slot; pickTake(so, places[0], list[0], false); return;
  }
  list.forEach((it, j) => pickTake(so, places[j], typeof it === "number" ? { user: it } : it, false));
  uTo = null;
  sayK("uToOk", { list: places.map((k) => k + 1).join(", "), name: so.name || slotLabel(so.slot) }, "ok"); render();
}
function uToPanel() {
  if (!uTo) return null;
  const so = st.songs[uTo.s], v5 = v5on(so), nPl = v5 ? 16 : so && so.ver === LNP.VER && so.ref ? LNP.SNDS : LNP.SND;
  if (uTo.k >= nPl) uTo.k = 0;
  if (v5 && !(uTo.k >= 0)) uTo.k = -1; else if (!v5 && uTo.k < 0) uTo.k = 0;
  const names = uTo.list.map(uToName).filter(Boolean);
  return h("div", { class: "uto" },
    h("b", {}, T("uToTitle", { list: names.slice(0, 3).join(", ") + (names.length > 3 ? ` +${names.length - 3}` : "") })), hq("snd.uto", T("uToSong")),
    hp(h("select", { "aria-label": T("uToSong"), title: T("uToSong"), onchange: (e) => { uTo.s = +e.target.value; render(); } },
      st.songs.filter((x) => x && x.used).map((x) => h("option", { value: x.slot, selected: x.slot === uTo.s }, `${slotLabel(x.slot)} ${x.name || ""}`))), "snd.uto.song"),
    hp(h("select", { "aria-label": T("uToPlace"), title: T("tipUToPlace"), onchange: (e) => { uTo.k = +e.target.value; render(); } },
      v5 ? [h("option", { value: -1, selected: uTo.k < 0 }, T("uToFirstEmpty")), ...Array.from({ length: 16 }, (_, k) => h("option", { value: k, selected: k === uTo.k }, `${k + 1} · ${placeName(so, k) || T("empty")}`))]
        : Array.from({ length: nPl }, (_, k) => h("option", { value: k, selected: k === uTo.k }, `${k + 1} · ${placeName(so, k) || T("empty")}${k < LNP.SND ? "" : " · " + T("refSnd")}`))), "snd.uto.place"),
    hp(h("button", { class: "small", disabled: busy, onclick: uToDo }, T(uTo.list.length > 1 ? "uToPutN" : "uToPut", { n: uTo.list.length })), "snd.uto.put"),
    hp(h("button", { class: "small ghost", onclick: () => { uTo = null; render(); } }, T("uToCancel")), "snd.uto.cancel"),
    h("span", { class: "note" }, T(v5 ? (uTo.list.some((x) => typeof x === "number") ? "uToNote5" : "uToNoteFac") : uTo.list.length > 1 ? "uToNoteN" : typeof uTo.list[0] === "number" ? "uToNote" : "uToNoteFac")));
}
// (0.21.10, Jim: "que dijera dónde está ocupado el sonido") the songs that play USER slot i:
// by reference (sounds 8-16: deleting the slot leaves them without it) or as their own copy taken from it
function uUsers(i) {
  const out = [];
  st.songs.forEach((s, j) => {
    if (!s || !s.used) return;
    const ref = !!(s.ref && s.ref.some((r) => r && r.kind === LNP.REF_USR && r.a === i));
    const copy = s.snd.some((d) => d.kind === 1 && d.user === i + 1);
    const pl = !!(v5on(s) && s.v5.pl.some((x) => x.on && x.user === i + 1));   // (the bank's places, 1.4 on)
    // (since 1.1 a song keeps of its own sounds only the mix: the rest is the USER sound's as it is now, so it follows it)
    if (ref || copy || pl) out.push({ label: `${slotLabel(j)} ${s.name || ""}`.trim(), ref: ref || pl || mixOnly() });
  });
  return out;
}
// (0.22.1, Jim: "a factory preset can be in a song too") the songs that play factory preset (e, p): an own place on it
// (not from a USER sound) or a reference to it
function fUsers(e, p) {
  const out = [];
  st.songs.forEach((s, j) => {
    if (!s || !s.used) return;
    const ref = !!(s.ref && s.ref.some((r) => r && r.kind === LNP.REF_FAC && r.a === e && r.b === p));
    const own = s.snd.some((d) => d.kind === 1 && !d.user && d.engine === e && d.preset === p);
    if (ref || own) out.push({ label: `${slotLabel(j)} ${s.name || ""}`.trim(), ref: true });
  });
  return out;
}
const usedCell = (u) => (u.length ? h("span", { title: T("uUsedTip") }, sy("→ " + T("uUsedIn", { list: u.slice(0, 3).map((x) => x.label + (x.ref ? "" : " " + T("uCopy"))).join(", ") + (u.length > 3 ? ` +${u.length - 3}` : "") })))
  : null);
const uUsedCell = (i) => { const u = uUsers(i);
  return u.length ? h("span", { title: T("uUsedTip") }, sy("→ " + T("uUsedIn", { list: u.slice(0, 3).map((x) => x.label + (x.ref ? "" : " " + T("uCopy"))).join(", ") + (u.length > 3 ? ` +${u.length - 3}` : "") })))
    : null; };
// (0.17, Jim: "un gráfico que explique la relación") where a voice comes from and where it ends up
const fm6Flow = () => h("div", { class: "flow", role: "img", "aria-label": T("flowAria") },
  ...[["flow1", "flow1b"], ["flow2", "flow2b"], ["flow3", "flow3b"], ["flow4", "flow4b"]].flatMap(([a, b], i) =>
    [i ? h("span", { class: "arr nolnp" }, "→") : null, h("div", { class: "box" }, h("b", {}, T(a)), h("span", {}, T(b)))]));
// (0.17, Jim) a USER sound on FM6: the voice it plays, " · voice B3 E.PIANO 1" (F1-F8: the built-in ones)
function fm6VoiceOf(r) {
  if (!st.info || r.engine !== engineAt(st.info, "FM6")) return "";
  const v = r.p[r.np - 1];
  if (v < FM6_B0 || v >= 35) return " · " + T("fm6Voice", { v: "F" + (v < FM6_B0 ? v + 1 : v - 26) });
  const pk = lib && lib.fm6 && lib.fm6.slots[v - FM6_B0];
  return " · " + T("fm6Voice", { v: "B" + (v - FM6_B0 + 1) + (pk ? " " + FM6.name(FM6.unpack(pk)) : lib && lib.fm6 ? " " + T("empty") : "") });
}
const bUsedText = (k) => { const u = bUsers(k); return u.length ? " " + T("fm6UsedBy", { n: u.length, list: u.slice(0, 6).join(", ") + (u.length > 6 ? "..." : "") }) : ""; };
function fxWrite(whole, only = null) {                   // (only: one voice dropped on a B place; the list stays open)
  sq(async () => {
    const slots = lib.fm6.slots.slice();
    let rows = only ? [only] : fx.rows.filter((r) => r.on && r.to != null);
    if (whole) rows = fx.rows.slice(0, FM6.BANK_N).map((r, k) => ({ ...r, to: k }));
    if (!rows.length) { sayK("fm6PickSome", null, "warn"); return; }
    const dup = rows.find((r, i) => rows.findIndex((q) => q.to === r.to) !== i);
    if (dup) { sayK("fm6Twice", { k: dup.to + 1 }, "err"); return; }
    const over = rows.filter((r) => slots[r.to]).map((r) => `B${r.to + 1} ${FM6.name(FM6.unpack(slots[r.to]))}${bUsedText(r.to)}`);
    const mk = fx.mkUser !== false, freeU = mk && users && users.recs ? freeUsers(rows.length) : [];
    const userNote = mk ? "\n" + (freeU.length >= rows.length ? T("fm6MakesUsers", { n: rows.length }) : T("fm6FewUsers", { n: freeU.length, m: rows.length })) : "";
    if (whole ? !confirm(T("fm6WholeQ2", { m: rows.length }) + (over.length ? "\n" + T("fm6Replaces", { list: over.join(", ") }) : "") + userNote) : !confirm(T("fm6WriteQ", { n: rows.length, list: rows.map((r) => `${r.name} → B${r.to + 1}`).join(", ") }) + userNote + (over.length ? "\n" + T("fm6Replaces", { list: over.join(", ") }) : ""))) return;
    await fxStop();
    let def = null;
    if (freeU.length) { try { def = await fm6Defaults(); } catch (e) { console.error(e); sayErr(e); } }
    rows.forEach((r) => { slots[r.to] = FM6.pack(r.v); });
    await libWrite(() => fm6Put(slots), "fm6Sent", { n: rows.length });
    if (def && users && users.recs && lib.fm6.slots.every((x, k) => !rows.some((r) => r.to === k) || x)) {   // (the bank written: its sounds)
      const free = freeUsers(rows.length), recs2 = users.recs.slice();
      rows.slice(0, free.length).forEach((r, i) => { recs2[free[i]] = fm6UserRec(def, r.name, r.to); });
      if (free.length) await writeUsers(recs2, "fm6UsersOk", { n: free.length, first: uLabel(free[0]), last: uLabel(free[free.length - 1]), b1: "B" + (rows[0].to + 1), b2: "B" + (rows[free.length - 1].to + 1) });
    }
    if (!only) fx = null;
    render();
  });
}
// Juno patches (PO / Jim 2026-12-13): the Jr-106 project's juno_patches.h, downloaded there by the person and opened
// here, into USER sounds on the DCO engine (js/juno.js). LIVEnPERF does not ship them
const JR106 = "https://github.com/fabiolopesmusic/Jr-106";
const JR106_RAW = "https://raw.githubusercontent.com/fabiolopesmusic/Jr-106/master/firmware/src/juno_patches.h";   // (the file itself: Save as)
const JR106_BLOB = "https://github.com/fabiolopesmusic/Jr-106/blob/master/firmware/src/juno_patches.h";
let jx = null;                                          // {file, rows: [{j, i, on}]}
let engDef = null;                                      // {dev, name, p}: a factory preset's values on this unit
async function engDefaults(name) {                      // (Core: the engine's INIT, dry; DCO's is preset 5)
  if (engDef && engDef.dev === dev && engDef.name === name) return engDef.p;
  const eng = engineAt(st.info, name), se = new SoundEditor(dev.rq, st.info);
  await se.borrow(0);
  let now, pr = 5;
  try {
    const names = (await se.presetNames(eng)).list || [], k = names.findIndex((x) => /^\s*INIT\b/i.test(x || ""));
    pr = k >= 0 ? k : 5;
    now = await se.preset({ kind: 1, engine: eng, preset: pr, np: st.info.pcount, p: new Array(st.info.pcount).fill(0) }, eng, pr);
  }
  finally { try { await se.close(); } catch (e) { console.error(e); } }
  engDef = { dev, name, pr, p: now.p.slice(0, st.info.pcount) };
  return engDef.p;
}
async function junoOpen(f) {
  const rows = parseJuno(await f.text());
  if (!rows) { sayK("junoBad", null, "err"); return; }
  jx = { file: f.name, rows: rows.map((j, i) => ({ j, i, on: false })), q: "", kind: "", t: 0, se: null, on: null };
  render();
}
function junoWrite() {
  sq(async () => {
    await junoStop();
    const pick = jx.rows.filter((r) => r.on), free = freeUsers(pick.length);
    if (!pick.length) { sayK("fm6PickSome", null, "warn"); return; }
    if (free.length < pick.length && !confirm(T("junoFew", { n: free.length, m: pick.length }))) return;
    if (!free.length) return;
    let def;
    try { def = await engDefaults("DCO"); } catch (e) { sayErr(e); return; }
    const eng = engineAt(st.info, "DCO"), np = st.info.pcount, recs2 = users.recs.slice();
    pick.slice(0, free.length).forEach((r, k) => { recs2[free[k]] = { engine: eng, np, name: upName(r.j.name), p: junoParams(r.j, def, np), seq: null, kind: JUNO_TO_KIND[junoKind(r.j.name)] || 0 }; });
    if (await writeUsers(recs2, "junoOk", { n: Math.min(pick.length, free.length), first: uLabel(free[0]), last: uLabel(free[Math.min(pick.length, free.length) - 1]) })) jx = null;
    render();
  });
}
// one patch dropped on the USER list (slot null: the first free one) or on a USER sound (that one, replaced: asked)
function junoTo(i, slot) {
  sq(async () => {
    const r = jx && jx.rows.find((x) => x.i === i);
    if (!r || !users || !users.recs) return;
    if (slot == null) { const f = freeUsers(1); if (!f.length) { sayK("dndUserFull", null, "warn"); return; } slot = f[0]; }
    else if (users.recs[slot] && !confirm(T("dndUserQ", { u: uLabel(slot), name: users.recs[slot].name, j: r.j.name }))) return;
    await junoStop();
    let def;
    try { def = await engDefaults("DCO"); } catch (e) { sayErr(e); return; }
    const recs2 = users.recs.slice(), np = st.info.pcount;
    recs2[slot] = { engine: engineAt(st.info, "DCO"), np, name: upName(r.j.name), p: junoParams(r.j, def, np), seq: null, kind: JUNO_TO_KIND[junoKind(r.j.name)] || 0 };
    await writeUsers(recs2, "junoOk", { n: 1, first: uLabel(slot), last: uLabel(slot) });
    render();
  });
}
// (0.17, Jim: "sería bueno escucharlos primero") a patch heard on a borrowed track as the USER sound would be (its values
// on DCO's INIT), before any USER slot is spent; the track back on Stop, on leaving Library, or before writing
const JUNO_KINDS = [["init", /^\s*init\b/i], ["brass", /brass|horn|trump|tromb|sax|fanfare|tuba/i], ["strings", /string|violin|cello|orch|ensem/i],
  ["winds", /flute|clarinet|oboe|recorder|piccolo|reed|harmonica|accordion|whistle/i], ["pad", /pad|swell|choir|voice|vox|space|sweep|ethereal/i],
  ["bass", /bass/i], ["lead", /lead|solo|mono|sync/i],
  ["keys", /piano|organ|owgan|clav|harps|key|vib|mari|bell|celest|calliope|tine|xylo|glock|chime|rhodes|honky|\bb-3|\bc-3|combo/i],
  ["pluck", /pluck|guitar|harp|pizz|koto|banjo|sitar|lute|strum/i],
  ["fx", /fx|effect|noise|wind|laser|zap|bird|sci|drum|perc|tom|snare|kick|helicopter|thunder|storm|blizzard|rocket|ufo|planet|lunar|martian|vulcan|surge|cavern|frog|cat\b|surf|gong|timpani|shaker|clap|thud|taps|going up/i],
  ["synth", /funk|wah|reson|chorus|squonk|chop|chord|phase|pwm|repeat|sustain|rise|myster|popcorn|wave/i]];
const JUNO_TO_KIND = { bass: 1, keys: 2, pad: 4, strings: 4, lead: 5, brass: 5, winds: 5, pluck: 6, fx: 8 };   // (1.4: USER's kind, 1..8 BASS..FX)
const junoKind = (name) => { const k = JUNO_KINDS.find(([, re]) => re.test(name)); return k ? k[0] : "other"; };
async function junoStop() {
  if (!jx || !jx.se) return;
  const se = jx.se; jx.se = null; jx.on = null;
  try { await se.close(); } catch (e) { console.error(e); }
  say("");
}
function junoHear(r) {
  sq(async () => {
    const eng = engineAt(st.info, "DCO"), np = st.info.pcount, t0 = performance.now();
    if (!jx.se) {                                      // (the INIT's values read on the track heard itself, not on another
      const se = new SoundEditor(dev.rq, st.info);     //  one borrowed and given back: ~80 requests less on the first Hear)
      const names = (await se.presetNames(eng)).list || [], k = names.findIndex((x) => /^\s*INIT\b/i.test(x || "")), pr = k >= 0 ? k : 5;
      await se.borrow(jx.t); jx.se = se;
      await se.ask(CMD.PRESET, [eng, pr], 1500);
      const p0 = (await se.dump(jx.t)).p.slice(0, np);
      if (!(engDef && engDef.dev === dev && engDef.name === "DCO")) engDef = { dev, name: "DCO", pr, p: p0 };
      jx.last = p0;
    }
    const d = { kind: 1, engine: eng, preset: engDef.pr, np, p: junoParams(r.j, engDef.p, np) };
    const nq = await jx.se.hear(d, jx.last, false);
    jx.last = d.p; console.log(`[juno] hear ${r.j.name}: ${nq} values, ${Math.round(performance.now() - t0)} ms`);
    jx.on = r.i; sayK("fm6Hear", { name: r.j.name, t: jx.t + 1 }, "ok"); render();
  });
}
function junoCard() {
  const hasDco = st.info && engineAt(st.info, "DCO") >= 0, link = h("a", { href: JR106, target: "_blank", rel: "noopener" }, "Jr-106");
  const head = [h("h2", {}, T("junoTitle"), hq("lib.juno", T("junoTitle")), h("span", { class: "sp" }),
    hasDco ? h("label", { class: "btn small ghost" + (busy ? " off" : ""), title: T("junoOpenTip") }, h("span", {}, T("junoOpen")),
      h("input", { type: "file", accept: ".h,.txt,text/plain", hidden: true, disabled: busy, onchange: (e) => { const f = e.target.files[0]; e.target.value = ""; if (f) junoOpen(f); } })) : null, hasDco ? hq("lib.junoopen", T("junoOpen")) : null),
    h("p", { class: "note" }, T("junoNote1"), " ", link, " ", T("junoNote2")),
    h("p", { class: "note" }, T("junoGet"), " ",
      h("a", { href: JR106_RAW, target: "_blank", rel: "noopener" }, "juno_patches.h"), " · ",
      h("a", { href: JR106_BLOB, target: "_blank", rel: "noopener" }, T("junoGitHub")))];
  if (!hasDco) return h("section", { class: "card cat" }, head, h("p", { class: "note warn" }, T("junoNoDco")));
  if (!jx) return h("section", { class: "card cat", id: "juno" }, head);
  const n = jx.rows.filter((r) => r.on).length, nFree = freeUsers(999).length, q = jx.q.trim().toLowerCase();
  const shown = jx.rows.filter((r) => (!q || r.j.name.toLowerCase().includes(q) || junoLabel(r.i).toLowerCase() === q) && (!jx.kind || (jx.kind === "j106" ? r.i < 128 : jx.kind === "j60" ? r.i >= 128 : junoKind(r.j.name) === jx.kind)));
  const rows = shown.map((r) => h("tr", { class: jx.on === r.i ? "sel" : "", ...dragSrc({ type: "juno", i: r.i }), title: T("dndTipJuno") },
    h("td", { class: "c" }, h("input", { type: "checkbox", checked: r.on, "aria-label": r.j.name, onchange: (e) => { r.on = e.target.checked; render(); } })),
    h("td", { class: "n" }, junoLabel(r.i)), h("td", {}, h("b", {}, r.j.name)), h("td", { class: "note" }, T("jk_" + junoKind(r.j.name))),
    h("td", { class: "r" }, h("button", { class: "small", disabled: !dev || busy, title: T("tipJunoHear"), onclick: () => junoHear(r) }, jx.on === r.i ? "♪ " + T("fm6Hearing") : T("fm6HearBtn")))));
  const kinds = [["", T("junoAll")], ["j106", "Juno-106 (A, B)"], ["j60", "Juno-60 (C, D)"], ...[...JUNO_KINDS.map(([k]) => k), "other"].map((k) => [k, T("jk_" + k)])];
  const qIn = hp(h("input", { type: "search", placeholder: T("searchSnd"), value: jx.q, oninput: (ev) => { jx.q = ev.target.value; const at = ev.target.selectionStart; render(); const el = document.querySelector("#juno input[type=search]"); if (el) { el.focus(); el.setSelectionRange(at, at); } } }), "snd.f.q");
  return h("section", { class: "card cat", id: "juno" }, head,
    h("p", { class: "note" }, T("junoFrom", { f: jx.file, n: jx.rows.length, free: nFree })),
    h("p", { class: "note" }, T("junoPickNote")),
    h("div", { class: "row" },
      h("select", { "aria-label": T("junoKind"), onchange: (ev) => { jx.kind = ev.target.value; render(); } }, kinds.map(([v, l]) => h("option", { value: v, selected: v === jx.kind }, l))), hq("lib.junokind", T("junoKind")),
      qIn, hq("lib.junosearch", T("searchSnd")), h("span", { class: "note" }, T("junoShown", { n: shown.length, m: n })),
      h("span", { class: "sp" }), is20() ? null : h("span", { class: "note" }, T("fm6HearOn")),
      is20() ? null : sel([0, 1, 2].map((t) => [t, T("track", { n: t + 1 })]), jx.t, (v) => { sq(async () => { await junoStop(); jx.t = v; render(); }); }), is20() ? null : hq("lib.junotrack", T("fm6HearOn")),
      jx.se ? h("button", { class: "small ghost", onclick: () => sq(async () => { await junoStop(); render(); }) }, T("fm6StopHear")) : null, jx.se ? hq("lib.dx7stop", T("fm6StopHear")) : null,
      h("button", { class: "small ghost", title: T("tipJunoTickShown"), onclick: () => { let k = nFree - n; shown.forEach((r) => { if (!r.on && k > 0) { r.on = true; k--; } }); render(); } }, T("junoTickShown")), hq("lib.junotick", T("junoTickShown")),
      h("button", { class: "small ghost", onclick: () => { jx.rows.forEach((r) => { r.on = false; }); render(); } }, T("fm6Untick")), hq("lib.junoclear", T("fm6Untick"))),
    h("div", { class: "tablewrap juno", "data-hg": "1" }, h("table", { class: "snd" }, h("tbody", {}, rows))),
    h("div", { class: "row" }, h("button", { class: "primary", disabled: busy || !n, onclick: junoWrite }, T("junoWrite", { n })), hq("lib.junowrite", T("junoTitle")),
      h("button", { class: "small ghost", onclick: () => sq(async () => { await junoStop(); jx = null; render(); }) }, T("mvDiscard")), hq("lib.junodiscard", T("mvDiscard"))));
}
function fxCard() {
  if (!fx) return null;
  const used = (k) => lib.fm6.slots[k];
  const r = fx.r, warn = [r.badSum && T("fm6BadSum", { n: r.badSum }), r.short && T("fm6Short", { n: r.short }), r.dirty && T("fm6Dirty", { n: r.dirty }), r.skipped && T("fm6Skipped", { list: r.kinds.join(", ") })].filter(Boolean);
  const n = fx.rows.filter((x) => x.on && x.to != null).length;
  const rows = fx.rows.map((x, i) => h("tr", { class: fx.on === i ? "sel" : "", ...dragSrc({ type: "fmv", i }), title: T("dndTipVoice") },
    h("td", { class: "c" }, h("input", { type: "checkbox", checked: x.on, "aria-label": x.name, onchange: (e) => { fxTick(x, e.target.checked); render(); } })),
    h("td", { class: "n" }, i + 1), h("td", {}, h("b", {}, x.name)), h("td", { class: "note" }, T("fm6Alg", { a: x.alg })),
    h("td", {}, x.on ? sel([[-1, "—"], ...Array.from({ length: FM6.BANK_N }, (_, k) => [k, `B${k + 1}` + (used(k) ? ` · ${FM6.name(FM6.unpack(used(k)))}` : "")])], x.to ?? -1,
      (v) => { x.to = v < 0 ? null : v; render(); }, { title: T("tipFm6To") }) : null,
      x.on && x.to != null && used(x.to) ? h("span", { class: "note warn" }, " " + T("fm6Over")) : null),
    h("td", { class: "r" }, h("button", { class: "small", title: T("tipFm6Hear"), disabled: !dev || busy, onclick: () => fxListen(i) }, fx.on === i ? "♪ " + T("fm6Hearing") : T("fm6HearBtn")))));
  return h("section", { class: "card cat", id: "fx" }, h("h2", {}, T("fm6FromFile", { name: fx.file, n: fx.rows.length }), hq("lib.dx7", T("fm6Import"))),
    h("p", { class: "note" }, T("fxIsSource")),
    !fxFree().length && !fx.rows.some((x) => x.on) ? h("p", { class: "note warn" }, T("fm6NoFree")) : null,
    h("p", { class: "note" }, fx.examples ? T("fm6ExNote", { n: fxFree().length + fx.rows.filter((x) => x.on && x.to != null).length }) : T("fm6PickNote")),
    warn.length ? h("p", { class: "note warn" }, warn.join(" ")) : null,
    h("div", { class: "row" }, is20() ? null : h("span", { class: "note" }, T("fm6HearOn")),
      is20() ? null : sel([0, 1, 2].map((t) => [t, T("track", { n: t + 1 })]), fx.t, (v) => { sq(async () => { await fxStop(); fx.t = v; render(); }); }, { title: T("tipFm6Track") }), is20() ? null : hq("lib.dx7track", T("fm6HearOn")),
      fx.se ? h("button", { class: "small ghost", onclick: () => sq(async () => { await fxStop(); render(); }) }, T("fm6StopHear")) : null, fx.se ? hq("lib.dx7stop", T("fm6StopHear")) : null,
      h("span", { class: "sp" }),
      fx.rows.length > 1 && !fx.examples ? h("button", { class: "small primary", disabled: busy, title: T("tipFm6Whole"), onclick: () => fxWrite(true) }, T("fm6WholeBtn", { m: Math.min(fx.rows.length, FM6.BANK_N) })) : null, fx.rows.length > 1 && !fx.examples ? hq("lib.dx7whole", T("fm6WholeBtn", { m: Math.min(fx.rows.length, FM6.BANK_N) })) : null,
      h("button", { class: "small ghost", title: T("tipFm6TickFit"), onclick: fxTickFit }, T("fm6TickFit")), hq("lib.dx7fit", T("fm6TickFit")),
      h("button", { class: "small ghost", title: T("tipFm6TickAll"), onclick: fxTickAll }, T("fm6TickAll")), hq("lib.dx7all", T("fm6TickAll")),
      h("button", { class: "small ghost", onclick: () => { fx.rows.forEach((x) => fxTick(x, false)); render(); } }, T("fm6Untick")), hq("lib.dx7none", T("fm6Untick"))),
    h("table", { class: "snd", "data-hg": "1" }, h("tbody", {}, rows)),
    h("label", { class: "f row" }, h("input", { type: "checkbox", checked: fx.mkUser !== false, onchange: (e) => { fx.mkUser = e.target.checked; } }), h("span", {}, T("fm6MkUser")), hq("lib.dx7user", T("fm6MkUser"))),
    h("div", { class: "row" }, h("button", { class: "primary", disabled: busy || !n, onclick: () => fxWrite(false) }, T("fm6WriteBtn", { n })), hq("lib.dx7write", T("fm6Import")),
      h("button", { class: "small ghost", onclick: () => sq(async () => { await fxStop(); fx = null; render(); }) }, T("mvDiscard")), hq("lib.dx7discard", T("mvDiscard"))));
}
// (0.22, Sound Browser, UX Expert + Jim 2026-12-13) the Sounds tab: every sound in one table (factory and USER; Community
// as a section of its own at the end, off by default: the server pages and filters it). Hear on every row, ↑ / ↓ go
// through them, Enter opens "To song" for the one heard. USER rows: type, where it is used, export, share, delete
const sb = { q: "", kind: "all", eng: "all", orig: "all" };
const sbCom = () => com.ready && (sb.orig === "all" || sb.orig === "com");   // (0.22.1, Jim: Community is one more origin, in All too)
let sbT = 0;                                            // (the community list follows the filters, a moment after typing)
function sbCm() {
  if (!sbCom()) return;
  const en = sb.eng === "all" ? "" : engineLabel(st.info, sb.eng) || "";
  cm.q = sb.q || ""; cm.engine = en; cm.cat = USER_KINDS.includes(sb.kind) ? sb.kind : sb.kind === "----" ? "----" : ""; cm.mine = false; cm.hidden = false;
  clearTimeout(sbT); sbT = setTimeout(() => cmLoad(), 400);
}
function uKindCell(r, i, card) {
  return users.lay.v === 3
    ? hp(h("select", { class: "kindsel", title: T("tipUserKind"), "aria-label": T("kindF"), disabled: busy || r.newer, onchange: (e) => { const recs2 = users.recs.slice(); recs2[i] = { ...r, kind: +e.target.value }; writeUsers(recs2, "userKindOk", { n: i + 1 }); } },
      ["----", ...USER_KINDS].map((k, j) => h("option", { value: j, selected: j === (r.kind || 0) }, card && j === 0 ? T("kindAdd") : k))), "snd.kindsel")
    : (r.kind ? USER_KINDS[r.kind - 1] : card ? T("kindAdd") : "----");
}
// (H14, as the unit's BROWSE > SAVE onto another place) a copy of USER i in the first free USER place, its name and kind
function uDup(i) {
  return sq(async () => {
    const [j] = freeUsers(1);
    if (j == null) { sayK("uDupFull", null, "warn"); return; }
    const recs2 = users.recs.slice();
    recs2[j] = { ...structuredClone(users.recs[i]), seq: null };
    await writeUsers(recs2, "uDupDone", { slot: uLabel(j) });
    render();
  });
}
function uDelete(i) {
  const r = users.recs[i];
  return sq(async () => {
    const rf = uUsers(i).filter((x) => x.ref);
    if (!confirm(T("deleteUserQ", { n: i + 1, name: r.name }) + (rf.length ? "\n\n" + T("deleteUserRefs", { list: rf.map((x) => x.label).join(", ") }) : ""))) return;
    const recs2 = users.recs.slice(); recs2[i] = null;
    const fm = engineAt(st.info, "FM6"), k = r.engine === fm ? r.p[r.np - 1] - FM6_B0 : -1;
    users.sel.delete(i);
    if (!(await writeUsers(recs2, "deleteUserOk", { n: i + 1 }))) return;
    if (lib && k >= 0 && k < FM6.BANK_N && lib.fm6.slots[k] && !bUsers(k).length && confirm(T("fm6FreeB", { k: k + 1, name: FM6.name(FM6.unpack(lib.fm6.slots[k])) }))) {   // (Jim, UX A: nothing else plays it)
      const s2 = lib.fm6.slots.slice(); s2[k] = null; await libWrite(() => fm6Put(s2), "fm6Cleared", { k: k + 1 });
    }
    render();
  });
}
// a Community sound as Hear plays it: its first sound; a sample or FM6 voice it needs plays as this unit has it (said)
const cmGetFor = (x) => async () => {
  const f = await com.file(x.id), r = f && readSounds(f), d = r && r.sounds.find((y) => y.kind === 1 && y.engine >= 0 && y.engine < st.info.nengines);
  if (!d) { sayK("cmHearNo", null, "warn"); return null; }
  const att = (d.attach || []).filter((a) => !a.auto), needs = [...(d.needs || []), ...(att.map((a) => a.what || a.kind || "").filter(Boolean))];
  return { engine: d.engine, name: d.name, p: d.p, voice: d.voice, warn: d.was ? T(d.far ? "cvHearFar" : "cvHear", { e: d.was, as: d.engineName }) : needs.length || att.length ? T("cmHearNeeds", { list: needs.join(", ") || "?" }) : "" };
};
// a Community sound's engine, and the one it will have here when this firmware retired it
const cmEng = (x) => { const was = st.info ? cvWas(engineIndex(st.info, x.engine)) : null; return was ? [`${x.engine} → ${was === "OPS4" ? "J-DX7" : "ANALOG"}`, farName(was, x.name) ? cvBadge() : null] : [x.engine === "WAVE" && userNow(st.info, 21) ? T("uGoneAs", { e: "WAVE", as: "J-CZ1 INIT" }) : x.engine]; };
const cvBadge = () => h("span", { class: "orig cvfar", title: T("cvFarT") }, T("cvFarB"));
const sbGet = (x) => async () => {
  if (x.user == null) return { engine: x.e, preset: x.p, name: x.name, p: null };
  const u = users && users.recs && users.recs[x.user];
  if (!u) { sayK("dndNoUser", { u: uLabel(x.user) }, "warn"); return null; }
  if (newerU(u)) return null;
  return { engine: u.engine, name: u.name, p: mapByCount(u.p, u.np, st.info.pcount) };
};
// (0.22, Jim: "toda la edición de sonido debería estar en la librería de usuario") a USER sound edited in place: the
// same editor as a song's sound, on track 1 of the unit, as a one-sound song of its own ("U"); Save writes the USER
// place, every song that plays it hears the change (said first); Discard / leaving: nothing written
let uSong = null;
// (2.7) the unit's own USER sounds of CHIP and OPS4: it keeps them and plays a plain sound in their place. Offered as sounds of the engines it has,
// heard before; nothing is written until the person says so, and then each one takes the place of the original, for the banks that play it
let cv = null;                                          // {off: Set of USER places not ticked}
const cvList = () => (users && users.recs ? users.recs : []).map((r, i) => [i, r]).filter(([, r]) => r && !r.newer && cvWas(r.engine));
function cvOpen() { sq(async () => { sayK("cvWorking", null, "warn wait"); await wait(30); for (const [, r] of cvList()) { convOf(r); await wait(0); } cv = { off: new Set() }; say(""); render(); }); }
function cvCard() {
  const l = cvList(); if (!l.length || !lib || !lib.fm6) { cv = null; return null; }
  const head = [h("h2", {}, T("cvTitle", { n: l.length }), hq("snd.conv", T("cvTitle", { n: l.length }))), h("p", { class: "note" }, T("cvNote"))];
  if (!cv) return h("section", { class: "card", id: "cv" }, ...head, h("div", { class: "row" }, h("button", { class: "primary", disabled: busy, onclick: cvOpen }, T("cvSee"))));
  const rows = l.map(([i, r]) => ({ i, r, c: convOf(r) })), on = rows.filter((x) => !cv.off.has(x.i)), f = placeVoices(lib.fm6.slots, on.map((x) => x.c.voice)), out = f.to.filter((k) => k === -1).length, free = lib.fm6.slots.filter((x) => !x).length;
  const hear = (x) => async () => ({ engine: x.c.engine, name: x.r.name, p: x.c.p, voice: x.c.voice, warn: T(x.c.far ? "cvHearFar" : "cvHear", { e: x.c.was, as: x.c.to }) });
  browseReg("cv", rows.map((x) => x.i), (i) => { const x = rows.find((y) => y.i === i); if (x) libHear("cv", i, hear(x)); });
  return h("section", { class: "card", id: "cv" }, ...head,
    rows.length > 1 ? h("div", { class: "row" }, h("button", { class: "small", disabled: busy || on.length === rows.length, onclick: () => { cv.off.clear(); render(); } }, T("cvAll")), h("button", { class: "small", disabled: busy || !on.length, onclick: () => { rows.forEach((x) => cv.off.add(x.i)); render(); } }, T("cvNone"))) : null,
    h("div", { class: "tablewrap" }, h("table", { class: "snd" }, h("tbody", {}, rows.map((x) => h("tr", { class: hearingTag("cv") === x.i ? "hearing" : "", "data-hk": "cv:" + x.i },
      h("td", { class: "c" }, h("input", { type: "checkbox", "aria-label": T("sbSelect") + " " + x.r.name, checked: !cv.off.has(x.i), disabled: busy, onchange: (e) => { e.target.checked ? cv.off.delete(x.i) : cv.off.add(x.i); render(); } })),
      h("td", { class: "n" }, uLabel(x.i)), h("td", {}, h("b", {}, x.r.name)), h("td", { class: "note" }, `${x.c.was} → ${x.c.to}`), h("td", { class: "m" }, x.c.far ? cvBadge() : null), h("td", { class: "r" }, libHearBtn("cv", x.i, hear(x)))))))),
    h("div", { class: "cvbar" }, h("p", { class: "note" + (out ? " warn" : "") }, T("cvRoom", { v: f.added.length + out, n: free }) + (out ? " " + T("cvRoomNo", { n: out }) : "")),
    h("div", { class: "row" }, h("button", { class: "primary", disabled: busy || !on.length || !!out, onclick: () => cvDo(on) }, T("cvDo", { n: on.length })),
      h("button", { class: "small", disabled: busy, title: T("cvSaveT"), onclick: () => exportSounds(rows.map((x) => recOut(x.r)), "presets-2.6") }, T("cvSave")),
      h("button", { class: "small ghost", disabled: busy, onclick: () => { cv = null; render(); } }, T("cvClose")))));
}
function cvDo(on) {
  return sq(async () => {
    await placeStop(); const f = placeVoices(lib.fm6.slots, on.map((x) => x.c.voice)), was = lib.fm6.slots; if (f.to.includes(-1)) return;
    if (!confirm(T("cvDoQ", { n: on.length, list: nameList(on.map((x) => x.r)) }))) return;
    if (f.added.length) { busyOn("sending"); try { await fm6Put(f.slots); } catch (e) { sayErr(e); return; } finally { busy = false; header(); } }
    const recs2 = users.recs.slice();
    on.forEach((x, j) => { const p = x.c.p.slice(); if (f.to[j] != null) p[st.info.pcount - 1] = FM6_B0 + f.to[j]; recs2[x.i] = { engine: x.c.engine, np: st.info.pcount, name: x.r.name, p, seq: null, kind: x.r.kind }; });
    if (await writeUsers(recs2, "cvDone", { n: on.length })) cv = null;
    else if (f.added.length && lib && lib.fm6) { try { await fm6Put(lib.fm6.slots.map((x, k) => (f.added.includes(k) ? was[k] : x))); await readUsers(); } catch (e) { console.error(e); } }   // (the voices go too: nothing half done)
    render();
  });
}
function uEdit(i) {
  ed5 = null;                                            // (2.0: from a song's place, edit5 sets it again)
  const r = users && users.recs && users.recs[i];
  if (!r || newerU(r) || goneU(r)) return;                // (2.7: opened, its values would be the plain sound's, and Save would write them over it)
  if (sed) { sayK("closeSoundFirst", null, "warn"); return; }
  const np = st.info.pcount, d = { kind: 1, engine: r.engine, preset: 0, user: 0, name: r.name, p: mapByCount(r.p, r.np, np), np, anyPre: true };   // (QW-26-15, anyPre: a USER keeps no preset of origin: none is shown as its own)
  d.p[40] = 0;                                           // (MUTE off: it plays while edited)
  uSong = { slot: "U", used: true, ver: LNP.VER, np, snd: [d], ref: null, pat: [[]], name: "USER " + uLabel(i), ui: i };
  soundOpen(uSong, 0, false, 0);
}
function uEdUses(i) {
  const u = uUsers(i), live = u.filter((x) => x.ref), cp = u.filter((x) => !x.ref);
  if (!u.length) return T("uEdNoSong");
  return [live.length ? T("uEdLive", { list: live.map((x) => x.label).join(", ") }) : "", cp.length ? T("uEdCopy", { list: cp.map((x) => x.label).join(", ") }) : ""].filter(Boolean).join(" ");
}
async function uEditSave(x) {
  const i = uSong && uSong.ui, r = users && users.recs && users.recs[i], d = x.d;
  if (!r) return true;
  const same = JSON.stringify({ e: d.engine, n: d.name, p: d.p }) === JSON.stringify({ e: x.snap.engine, n: x.snap.name, p: x.snap.p });
  const v = abLost(x), name = d.name || r.name;
  if (same) return !v || confirm(T("abLeave", { v, name }));   // (nothing changed in the one shown: just closed)
  if (!confirm(T("uEdSaveQ", { u: uLabel(i), name }) + "\n\n" + uEdUses(i) + (v ? "\n\n" + T("abNotKept", { v }) : ""))) return false;
  const np = st.info.pcount, recs2 = users.recs.slice(), p = mapByCount(d.p, np, np);
  p[40] = r.p[40] | 0;                                   // (its own MUTE as it was: only off while edited)
  recs2[i] = { ...r, engine: d.engine, np, name: upName(d.name || r.name), p };
  const was = PASS.get(PASS.lnpKey(st.info.engines[r.engine], r.p)), w = await writeUsers(recs2, "uEdOk", { u: uLabel(i), name: recs2[i].name });
  if (w && was && r.engine === d.engine) PASS.put(PASS.lnpKey(st.info.engines[d.engine], p), was);
  return w;
}
// (P1 redesign) stars (kept in this browser, not on the unit) and the list / cards view of the sound lists
const starsKey = "lnp.editor.stars", viewKey = "lnp.editor.sndview";
let starSet = null;
const starsLoad = () => { if (!starSet) { try { starSet = new Set(JSON.parse(localStorage.getItem(starsKey) || "[]")); } catch (_) { starSet = new Set(); } } return starSet; };
const starOn = (k) => starsLoad().has(String(k));
const starToggle = (k) => { const S = starsLoad(); S.has(String(k)) ? S.delete(String(k)) : S.add(String(k)); try { localStorage.setItem(starsKey, JSON.stringify([...S])); } catch (_) {} render(); };
const starBtn = (k) => hp(h("button", { class: "star" + (starOn(k) ? " on" : ""), "aria-pressed": starOn(k) ? "true" : "false", title: T("tipStar"), "aria-label": T("tipStar"), onclick: (e) => { e.stopPropagation(); starToggle(k); } }, ic(starOn(k) ? "star1" : "star0")), "snd.star");
const kindClass = (k) => "k-" + String(k || "none").toUpperCase().replace(/[^A-Z0-9]/g, "");
let sndCards = (() => { try { const v = localStorage.getItem(viewKey); return v == null ? true : v === "cards"; } catch (_) { return true; } })();   // (2.0: cards by default)
const sndViewBtn = () => hp(h("button", { class: "small", title: T("tipCards"), onclick: () => { sndCards = !sndCards; try { localStorage.setItem(viewKey, sndCards ? "cards" : "list"); } catch (_) {} render(); } }, sndCards ? T("viewList") : T("viewCards")), "snd.view");
// (P2) play sounds without the unit: one piano panel, moved to where it is wanted (sound editor, Sounds tab)
let playEl = null;
let playLang = null;
const playSend = (b) => PT.usbMidi(b) || PT.emuMidi(b) || !!(dev && dev.mock);   // (the unit on USB, else the emulator tab; the Demo only pretends)
const playBox = () => {
  if (playEl && playLang !== lang) { playEl.detach(); playEl = null; }   // (the panel's texts are built once: new language, new panel)
  if (!playEl) { playEl = playPanel({ h, T, send: playSend, channel: () => 0, demo: () => !!(dev && dev.mock) }); playLang = lang; }
  playEl.setConnected(!!dev);
  return playEl;
};
const nolnp = (t) => (/[^\x20-\x7e]/.test(String(t)) ? " nolnp" : "");   // (the LNP fonts are ASCII only: other text goes in the system font)
// (2.0) the Sounds tab: the keyboard folded into one line until it is asked for (or a sound is heard)
let kbOpen = false;
const kbBox = () => h("div", { class: "kbfold" + (kbOpen ? " open" : "") }, hp(h("button", { class: "small kbtn", "aria-expanded": kbOpen ? "true" : "false", title: T("tipKb"), onclick: () => { kbOpen = !kbOpen; render(); } }, ic(kbOpen ? "dn" : "rt"), " " + T("kbBtn")), "snd.kb"), kbOpen ? playBox() : null);
// (2.0) the type filter as pills coloured by category (BASS, KEYS...), ALL first; again on the lit one = all
const kindChips = (f) => h("div", { class: "kindchips", role: "group", "aria-label": T("kindF") }, hq("snd.chips", T("kindF")),
  [["all", T("kindAll")], ...KINDS.map((k) => [k, k])].map(([v, n]) => { const on = (f.kind || "all") === v;
    return hp(h("button", { class: "kchip " + (v === "all" ? "k-all" : kindClass(v)) + (on ? " on" : ""), "aria-pressed": on ? "true" : "false", title: T("tipKindChip"), style: v !== "all" ? "--kc:" + KCOL[v] : "",
      onclick: () => { f.kind = on || v === "all" ? "all" : v; sbCm(); render(); } }, n), "snd.chip." + v); }));
// the category of a song's place (v5: x.user = USER n+1, or the factory x.e / x.p)
const kindOfPlace = (x) => { const lv = x.user ? null : facLive(x.e, x.p); return kindOfPlace0(lv ? { user: 0, e: lv.e, p: lv.p } : x); };
const kindOfPlace0 = (x) => (x.user ? ((r) => (r && r.kind ? USER_KINDS[r.kind - 1] : ""))(users && users.recs && users.recs[x.user - 1]) : kindOfPreset(x.e, facName(x.e, x.p) || "") || "");
function soundsTab() {
  const card = (title, ...body) => h("section", { class: "card" }, h("h2", {}, title), ...body);
  if (!dev || !st.info) return [card(T("sbTitle"), h("p", { class: "note" }, T("sbNeedsDevice")))];
  if (!users || users.err) {
    if (!users && !busy) readUsers();
    return [card(T("sbTitle"), users ? h("button", { class: "small", title: T("tipReloadUsers"), disabled: busy, onclick: readUsers }, T("reload")) : h("p", { class: "note" }, T("usersLoading")))];
  }
  const { list: list0, loading, choices } = sbEntries(sb);
  const list = sb.star ? list0.filter((x) => starOn("s:" + pickKey(x))) : list0;
  const shown = list.slice(0, 800), used = users.recs.filter(Boolean).length;
  const key = pickKey;
  // (2.0 it. 5) the selection is by key (USER and factory sounds): click selects, Ctrl / Cmd adds, Shift takes a range; the actions above act on it
  const ks = sb.ks || (sb.ks = new Set()), selX = list.filter((x) => ks.has(key(x))), selU = selX.filter((x) => x.user != null).map((x) => x.user).sort((a, b) => a - b);
  const one = selX.length === 1 ? selX[0] : null, entry = (x) => (x.user != null ? x.user : { e: x.e, p: x.p, name: x.name });
  const eachU = (f) => { (async () => { for (const i of selU) await f(i); })(); };
  const cardPick = (e, x, i) => {
    if (e.target.closest && e.target.closest("button, select, input, a")) return;
    const k = key(x), add = e.ctrlKey || e.metaKey, a = e.shiftKey && sb.anchor != null ? shown.findIndex((y) => key(y) === sb.anchor) : -1;
    if (a >= 0) { if (!add) ks.clear(); for (let j = Math.min(a, i); j <= Math.max(a, i); j++) ks.add(key(shown[j])); }
    else if (add) { ks.has(k) ? ks.delete(k) : ks.add(k); sb.anchor = k; }
    else { if (ks.size === 1 && ks.has(k)) return; ks.clear(); ks.add(k); sb.anchor = k; }
    render();
  };
  browseReg("snd", shown.map(key), (k) => { const x = shown.find((y) => key(y) === k); if (x) libHear("snd", k, sbGet(x)); },
    (k) => { const x = shown.find((y) => key(y) === k); if (x) uToOpen([x.user != null ? x.user : { e: x.e, p: x.p, name: x.name }]); });
  const [kindSel, engSel, origSel, qIn] = sbFilters(sb, choices, "#sb input[type=search]", () => sbCm(), com.ready);
  const rows = shown.map((x) => { const u = x.user != null ? users.recs[x.user] : null;
    return h("tr", { class: (hearingTag("snd") === key(x) ? "hearing " : "") + kindClass(x.kind), "data-hk": "snd:" + key(x), ...dragSrc({ type: "pick", x }), title: T("dndTipPick") },
      h("td", { class: "c" }, hp(h("input", { type: "checkbox", "aria-label": T("sbSelect"), checked: ks.has(key(x)), onchange: (e) => { e.target.checked ? ks.add(key(x)) : ks.delete(key(x)); render(); } }), "snd.sel")),
      h("td", {}, starBtn("s:" + key(x)), h("b", {}, x.name)),
      h("td", { class: "note kindc" }, u ? uKindCell(u, x.user) : x.kind || "----"),
      h("td", { class: "note" }, x.eng),
      h("td", {}, origCell(x)),
      h("td", { class: "note uused" }, u ? uUsedCell(x.user) : usedCell(fUsers(x.e, x.p))),
      h("td", { class: "r" },
        libHearBtn("snd", key(x), sbGet(x)),
        u ? hp(h("button", { class: "small", title: T("tipUEdit"), disabled: busy || !!sed, onclick: () => uEdit(x.user) }, T("uEdBtn")), "snd.edit") : null,
        hp(h("button", { class: "small", title: T("tipUTo"), disabled: busy, onclick: () => uToOpen([u ? x.user : { e: x.e, p: x.p, name: x.name }]) }, T("uToBtn")), "snd.to"),
        u ? hp(h("button", { class: "small", title: T("tipUDup"), disabled: busy, onclick: () => uDup(x.user) }, T("uDup")), "snd.dup") : null,
        u ? hp(h("button", { class: "small", title: T("exportSoundT"), disabled: busy, onclick: () => exportSounds([recOut(u)], u.name) }, T("exportSound")), "snd.export") : null,
        u && com.ready ? hp(h("button", { class: "small", title: T("tipShare"), disabled: busy, onclick: () => shareFrom(recOut(u), "USER " + uLabel(x.user)) }, T("share")), "snd.share") : null,
        u ? hp(h("button", { class: "small danger", disabled: busy, title: T("deleteUser"), "aria-label": T("deleteUser"), onclick: () => uDelete(x.user) }, "X"), "snd.del") : null)); });
  // (2.0 it. 5) the card: category label (click: change it), star, name, "ENGINE · ORIGIN" and ▶ HEAR; the rest is in the actions above
  const scard = (x, i) => { const u = x.user != null ? users.recs[x.user] : null, g = u ? uUsers(x.user) : fUsers(x.e, x.p), k = key(x), on = ks.has(k), hearing = hearingTag("snd") === k;
    const lab = u && users.lay.v === 3 ? uKindCell(u, x.user, true) : x.kind || (u ? T("kindAdd") : ""), none   /* (RD-36: "+ TYPE" only where USER can choose one; a factory card shows its fixed category or nothing) */ = u ? !u.kind : !x.kind;
    return hp(h("div", { class: "scard " + kindClass(x.kind) + (on ? " sel" : "") + (hearing ? " hearing" : ""), role: "option", tabindex: "0", "aria-selected": on ? "true" : "false", "data-hk": "snd:" + k, ...dragSrc({ type: "pick", x }), title: T("dndTipPick"),
      onclick: (e) => cardPick(e, x, i),
      ondblclick: (e) => { if (u && !busy && !sed && !(e.target.closest && e.target.closest("button, select, input, a"))) uEdit(x.user); },
      onkeydown: (e) => { if (e.target !== e.currentTarget) return; if (e.key === " ") { e.preventDefault(); cardPick({ target: e.target, ctrlKey: true }, x, i); } else if (e.key === "Enter") { e.preventDefault(); e.stopPropagation(); if (u && !busy && !sed) uEdit(x.user); } } },
      h("div", { class: "sc1" }, typeof lab === "string" ? h("span", { class: "klab" + (none ? " empty" : ""), title: u ? "" : T("tipKindFixed") }, lab) : h("span", { class: "klab" + (none ? " empty" : "") }, lab), starBtn("s:" + k)),
      h("b", { class: "scn" + nolnp(x.name), title: x.name }, x.name),
      h("div", { class: "sc3" },
        h("div", { class: "sco" }, x.eng, h("span", { class: "nolnp" }, " · "), (u ? uLabel(x.user) : T("origFac"))),
        dev && st.info ? hp(h("button", { class: "hear rnd", disabled: busy, title: T("tipPickHear"), "aria-label": hearing ? T("cardStop") : T("cardHear"), onclick: () => (hearing ? sq(async () => { await placeStop(); render(); }) : libHear("snd", k, sbGet(x))) }, hearing ? "\u25A0" : "\u25B6"), "snd.hear") : null),
      g.length ? h("div", { class: "scin" + nolnp(T("inSongN", { n: 2 })), title: T("uUsedTip") + " " + g.map((y) => y.label).join(", ") }, T(g.length === 1 ? "inSong1" : "inSongN", { n: g.length })) : null), "snd.card", { mode: "focus" }); };
  // Community: its own block, after the table (the server's search, pages of 40)
  let cmBlock = null;
  if (sbCom()) {
    if ((cm.list === null && !cm.busy && !cm.err) || cmStale()) sbCm();
    browseReg("sbc", (cm.list || []).map((x) => x.id), (id) => { const x = cm.list.find((y) => y.id === id); if (x) libHear("sbc", id, cmGetFor(x)); });
    const crow = (x) => h("tr", { class: (hearingTag("sbc") === x.id ? "hearing " : "") + kindClass(x.cat), "data-hk": "sbc:" + x.id },
      h("td", {}), h("td", {}, starBtn("c:" + x.id), h("b", {}, x.name)), h("td", { class: "note kindc" }, x.cat || "----"), h("td", { class: "note" }, ...cmEng(x)),
      h("td", {}, comOrigin(x)), h("td", { class: "note" }, x.notes ? x.notes.slice(0, 60) : ""),
      h("td", { class: "r" }, libHearBtn("sbc", x.id, cmGetFor(x)),
        hp(h("button", { class: "small", title: T("tipCmUser"), disabled: busy || cm.busy, onclick: () => cmToUser(x) }, T("toUser")), "snd.c.touser"),
        hp(h("button", { class: "small", title: T("tipCmDownload"), onclick: () => cmDownload(x) }, ".lnpsound"), "snd.c.dl")));
    cmBlock = h("div", { class: "sbcom" }, h("h3", {}, T("sbComTitle")), h("p", { class: "note" }, T("sbComNote")), cmOut(),
      cm.err ? h("p", { class: "note" }, cmMsg(cm.err)) : cm.list === null || (cm.busy && !cm.list.length) ? h("p", { class: "note" }, T("cmLoading"))
        : cm.list.length ? h("table", { class: "snd" + (sndCards ? " cards" : "") }, h("tbody", {}, cm.list.map(crow))) : h("p", { class: "note" }, T("cmEmpty")),
      cm.more ? hp(h("button", { class: "small", disabled: cm.busy, onclick: () => cmLoad(true) }, T("cmMore")), "snd.c.more") : null);
  }
  if (sed && sed.slot === "U" && uSong) return [h("section", { class: "card sedview", id: "sb" }, h("div", { class: "uEd" }, soundEditor(uSong)))];   // (2.0) editing is its own view: Done returns to the list
  const head = h("tr", {}, ...["", T("sbName"), T("sbType"), T("engine"), T("sbOrigin"), T("sbUsed"), ""].map((t) => h("th", {}, t)));
  return [cvCard(), h("section", { class: "card", id: "sb", ...dropOn((d, file) => (file ? !busy : false), (d, file) => (file ? importToUsers(file) : null)) },
    h("h2", {}, T("sbTitle"), hq("snd.title", T("sbTitle")), h("span", { class: "sp" }),
      hp(h("button", { class: "small", title: T("tipStarOnly"), "aria-pressed": sb.star ? "true" : "false", onclick: () => { sb.star = !sb.star; render(); } }, ic(sb.star ? "star1" : "star0"), " " + T("starsOnly")), "snd.stars"), sndViewBtn(),
      soundFilePicker(T("importSound"), importToUsers, busy || used >= users.lay.slots, T("tipImportUser"), "snd.import"),
      hp(h("button", { class: "small ghost", title: T("tipReloadUsers"), disabled: busy, onclick: readUsers }, T("reload")), "snd.reload")),
    h("p", { class: "note" }, T("sbNote", { u: used, n: users.lay.slots })),
    h("div", { class: "row sbact", role: "toolbar", "aria-label": T("sbActs") }, hq("snd.acts", T("sbActs")),
      hp(h("button", { class: "small", title: T("tipUEdit"), disabled: busy || !!sed || !(one && one.user != null), onclick: () => uEdit(one.user) }, T("uEdBtn")), "snd.edit"),
      hp(h("button", { class: "small", title: T("tipUTo"), disabled: !selX.length || busy, onclick: () => uToOpen(selX.map(entry)) }, T("uToSel", { n: selX.length })), "snd.to"),
      hp(h("button", { class: "small", title: T("tipUDup"), disabled: !selU.length || busy, onclick: () => eachU(uDup) }, T("uDup")), "snd.dup"),
      hp(h("button", { class: "small", title: T("tipExportSel"), disabled: !selU.length || busy, onclick: () => exportSounds(selU.map((i) => recOut(users.recs[i])), selU.length === 1 ? users.recs[selU[0]].name : `livenperf-${selU.length}-sounds`) }, T("exportSel", { n: selU.length })), "snd.export"),
      com.ready ? hp(h("button", { class: "small", title: T("tipShare"), disabled: busy || !(one && one.user != null), onclick: () => shareFrom(recOut(users.recs[one.user]), "USER " + uLabel(one.user)) }, T("share")), "snd.share") : null,
      hp(h("button", { class: "small danger", title: T("deleteUser"), disabled: !selU.length || busy, onclick: () => eachU(uDelete) }, "X " + T("sbDelete")), "snd.del"),
      selX.length ? hp(h("button", { class: "small ghost", onclick: () => { ks.clear(); render(); } }, T("untickAll")), "snd.untick") : null),
    h("div", { class: "row sbbar" }, qIn, engSel, origSel, browseBtns("snd")),
    kindChips(sb),
    h("p", { class: "note" }, T("sbKeys") + (sndCards ? " " + T("sbCardKeys") : "")),
    uToPanel(),
    sed && sed.slot === "U" && uSong ? h("div", { class: "uEd" }, soundEditor(uSong)) : null,
    loading ? h("p", { class: "note" }, T("loadingNames")) : null,
    kbBox(),
    sb.orig === "com" ? null : sndCards
      ? h("div", { class: "tablewrap sbl" }, shown.length ? h("div", { class: "sndgrid", role: "listbox", "aria-multiselectable": "true", "aria-label": T("sbTitle") }, shown.map(scard)) : h("p", { class: "note" }, loading ? "" : T("noMatch")))
      : h("div", { class: "tablewrap sbl" }, h("table", { class: "snd" }, h("thead", {}, head), h("tbody", {}, rows.length ? rows : [h("tr", {}, h("td", { colspan: 7, class: "note" }, loading ? "" : T("noMatch")))]))),
    sb.orig === "com" ? null : h("p", { class: "note" }, T("sbCount", { n: list.length }) + (list.length > shown.length ? " " + T("sbMore", { n: shown.length }) : "")),
    cmBlock)];
}
function libraryTab() {
  const card = (title, ...body) => h("section", { class: "card" }, h("h2", {}, title), ...body);
  if (!dev) return [card(T("usersTitle"), h("p", { class: "note" }, T("usersNeedsDevice")))];
  if (!users || users.err || !lib) {
    if (!users && !busy) readUsers();
    return [card(T("usersTitle"), users ? h("button", { class: "small", title: T("tipReloadUsers"), disabled: busy, onclick: readUsers }, T("reload")) : h("p", { class: "note" }, T("usersLoading")))];
  }
  const used = users.recs.filter(Boolean).length;
  const audioPick = (k) => h("label", { class: "btn small ghost" + (busy ? " off" : ""), title: T("tipSmpUpload") }, h("span", {}, T(lib.smp[k].name ? "smpReplace" : "smpUpload")),
    h("input", { type: "file", accept: "audio/*,.wav,.aif,.aiff", hidden: true, disabled: busy, onchange: (e) => { const f = e.target.files[0]; e.target.value = ""; if (f) uploadSample(k, f); } }));
  const smpRows = lib.smp.map((x) => h("tr", {},
    h("td", { class: "n" }, "USR" + (x.k + 1)), h("td", {}, x.name ? h("b", {}, x.name) : h("span", { class: "note" }, T("emptySlot"))),
    h("td", { class: "note" }, x.name ? x.seconds.toFixed(1) + " s" : ""),
    h("td", { class: "r" }, audioPick(x.k),
      x.name ? h("button", { class: "small danger", disabled: busy, title: T("smpErase"), "aria-label": T("smpErase"),
        onclick: () => { if (confirm(T("smpEraseQ", { k: x.k + 1, name: x.name }))) libWrite(() => smpWrite(dev.rq, x.k, new Uint8Array(0)), "smpErased", { k: x.k + 1 }); } }, "X") : null)));
  const fmUsed = lib.fm6.slots.filter(Boolean).length;
  const bDrop = (k) => dropOn((d) => !!d && d.type === "fmv" && !!fx && !busy, (d) => { const x = fx.rows[d.i]; if (x) fxWrite(false, { ...x, on: true, to: k }); });
  const fmRows = lib.fm6.slots.map((pk, k) => !pk ? (fx ? h("tr", { class: "empty", ...bDrop(k) }, h("td", { class: "n" }, "B" + (k + 1)), h("td", { class: "note" }, T("empty")), h("td", { class: "note" }, T("dndDropVoice")), h("td", {})) : null)
    : h("tr", { ...bDrop(k) }, h("td", { class: "n" }, "B" + (k + 1)), h("td", {}, h("b", {}, FM6.name(FM6.unpack(pk)) || "?")),
    h("td", { class: "note" }, ((u) => (u.length ? sy("→ " + T("fm6PlayedBy", { list: u.slice(0, 4).join(", ") + (u.length > 4 ? ` +${u.length - 4}` : "") })) : T("fm6NoUse")))(bUsers(k))),
    h("td", { class: "r" },
      h("button", { class: "small", title: T("tipSyx"), onclick: () => download(FM6.singleSysex(FM6.unpack(pk)), `${fileSafe(FM6.name(FM6.unpack(pk)))}.syx`) }, ".syx"),
      h("button", { class: "small danger", disabled: busy, title: T("fm6Clear"), "aria-label": T("fm6Clear"),
        onclick: () => { if (!confirm(T("fm6ClearQ", { k: k + 1 }) + bUsedText(k))) return; const s2 = lib.fm6.slots.slice(); s2[k] = null; libWrite(() => fm6Put(s2), "fm6Cleared", { k: k + 1 }); } }, T("fm6ClearBtn"))))).filter(Boolean);
  return [
    // (0.22, Sound Browser) the USER list itself is in the Sounds tab; here: how many, import, and the drop place for files and Juno patches
    oldCard(), h("section", { class: "card", id: "uSum", ...dropOn((d, file) => (file ? !busy : !!d && d.type === "juno" && !busy), (d, file) => (file ? importToUsers(file) : junoTo(d.i, null))) }, h("h2", {}, T("usersTitleN", { n: users.lay.slots }), hq("lib.users", T("tabUsers")), h("span", { class: "sp" }),
      soundFilePicker(T("importSound"), importToUsers, busy || used >= users.lay.slots, T("tipImportUser")), hq("lib.import", T("importSound")),
      hp(h("button", { class: "small ghost", title: T("tipReloadUsers"), disabled: busy, onclick: readUsers }, T("reload")), "snd.reload")),
      h("p", { class: "note" }, T("usersMoved", { n: used, free: users.lay.slots - used })),
      h("div", { class: "row" }, h("button", { class: "primary", onclick: () => { sb.orig = "user"; tab = "sounds"; render(); } }, T("openSoundsUser")), hq("lib.open", T("openSoundsUser")))),
    h("section", { class: "card" }, h("h2", {}, T("smpTitle"), hq("lib.smp", T("smpTitle"))),
      h("p", { class: "note" }, T("smpNote", { s: slotSeconds().toFixed(1), n: lib.smp.length }) + (st.info.board !== 1 && lib.smp.length > 2 ? " " + T("smpUsr3", { s: slotSeconds(2, 0).toFixed(1) }) : st.info.board === 1 && lib.smp.length > 1 ? " " + T("smpUsr2", { s: slotSeconds(1, 1).toFixed(1) }) : "")),
      h("label", { class: "f row" }, h("input", { type: "checkbox", checked: smpLoop, onchange: (e) => { smpLoop = e.target.checked; } }), h("span", {}, T("smpLoop")), hq("lib.smploop", T("smpLoop"))),
      h("table", { class: "snd", "data-hg": "1" }, h("tbody", {}, smpRows))),
    examplesCard(),
    h("section", { class: "card" }, h("h2", {}, T("fm6Title"), hq("lib.fm6", T("fm6Title")), h("span", { class: "sp" }),
      h("label", { class: "btn small ghost" + (busy ? " off" : ""), title: T("tipFm6Import") }, h("span", {}, T("fm6Import")),
        h("input", { type: "file", accept: ".syx,.SYX,.bin,application/octet-stream", hidden: true, disabled: busy, onchange: (e) => { const f = e.target.files[0]; e.target.value = ""; if (f) fm6Import(f); } })), hq("lib.fm6imp", T("fm6Import")),
      h("button", { class: "small ghost", title: T("tipFm6Ex"), disabled: busy, onclick: fm6Examples }, T("fm6ExBtn")), hq("lib.fm6ex", T("fm6ExBtn")),
      h("button", { class: "small", title: T("tipFm6Export"), disabled: !fmUsed, onclick: () => download(FM6.bankSysex(lib.fm6.slots.map((pk) => (pk ? FM6.unpack(pk) : null))), "livenperf-fm6-bank.syx") }, T("fm6ExportBank")), hq("lib.fm6exp", T("fm6ExportBank"))),
      fm6Flow(),
      h("p", { class: "note" }, T("fm6Note")),
      fmRows.length ? h("table", { class: "snd", "data-hg": "1" }, h("tbody", {}, fmRows)) : h("p", { class: "note" }, T("fm6Empty")),
      h("p", { class: "note" }, T("fm6Free", { n: FM6.BANK_N - fmUsed }))),
    fxCard(),
    junoCard(),
  ];
}

// ------------------------------------------------------------ the backup tab ---
// what a restore or a move left out of the setlist object and the drums (backup.js restore)
const drumsSaid = (r) => [r.setTrimmed ? T(r.setTrimmed === "lang" ? "langTrimmed" : "setTrimmed") : "", r.kitsDown.length ? T("kitsDown", { list: r.kitsDown.join(", ") }) : r.kitsGone ? T("kitsGone", { n: r.kitsGone }) : "",
  r.kitsEmpty.length ? T("kitsEmpty", { list: r.kitsEmpty.join(", ") }) : "", r.untuned && r.written.some((id) => id >= LNP.OBJ_SONG0 && id < LNP.OBJ_SONG0 + LNP.BANKS) ? T("rsTuning") : "", r.usersNewer.length ? T("usersNewer", { list: r.usersNewer.join(", ") }) : "", (r.usersOld || []).length ? T("usersOld", { list: r.usersOld.join(", ") }) : "", (r.vintLeft || []).length ? T("vintLeft", { list: r.vintLeft.join(", ") }) : ""].filter(Boolean);
// the same of a set file's songs, opened on this unit (store.js carried)
const carriedSaid = () => { const c = st.carried; return !c ? "" : [c.down.length ? T("kitsDown", { list: c.down.join(", ") }) : "", c.empty.length ? T("kitsEmpty", { list: c.empty.join(", ") }) : "", c.untuned.length ? T("untunedList", { list: c.untuned.join(", ") }) : "", c.left.length ? T("ktLeft", { list: c.left.join(", ") }) : "", c.stays && c.stays.length ? T("ktStays", { list: c.stays.join(", ") }) : ""].filter(Boolean).join(" "); };
let rs = null;                                         // the backup file picked to restore: {name, f, m, sum, pick}
async function backupAll() {
  if (!dev || busy) return;
  if (st.dirty && !confirm(T("bkDirty"))) return;
  busyOn("reading"); sayK("bkReading"); progress(0);
  try {
    const f = await BK.capture(dev.rq, st.info, progress);
    const text = JSON.stringify(f);
    const blob = new Blob([text], { type: "application/json" });
    const a = h("a", { href: URL.createObjectURL(blob), download: `livenperf-backup-${new Date().toISOString().slice(0, 10)}.json` });
    document.body.append(a); a.click(); a.remove(); setTimeout(() => URL.revokeObjectURL(a.href), 5000);
    sayK("bkOk", { n: f.objects.length, kb: Math.round(f.objects.reduce((s, o) => s + o.len, 0) / 1024) }, "ok");
  } catch (e) { sayErr(e); }
  finally { busy = false; progress(null); render(); }
}
async function pickRestore(file) {
  try {
    const f = JSON.parse(await file.text()), m = BK.objectsOf(f), sum = BK.summary(m);
    rs = { name: file.name, f, m, sum, pick: new Set(sum.filter((g) => g.on && g.ids.length).map((g) => g.key)) };
    say("");
  } catch (e) { console.error(e); rs = null; sayK("badFile", null, "err"); }
  render();
}
async function restoreNow() {
  if (!dev || busy || !rs || !rs.pick.size) return;
  const keys = BK.ORDER.filter((k) => rs.pick.has(k));
  // (QA 0.24) 1.4.1 songs onto an older unit: left out, so the question does not list them and says why
  const newer = keys.includes("gSongs") && st.info && BK.songsNewer(rs.m, st.info.songVer || 0);
  const list = keys.map((k) => (k === "gSongs" && newer ? T("gSongsNotSongs") : T(k))).join("; ");
  let overQ = "";
  try { const g = keys.includes("gSounds") ? await BK.usersGoneIn(dev.rq, rs.m, st.info) : []; if (g.length) overQ += "\n\n" + goneUQ(g); } catch (e) { sayErr(e); return; }
  try { const ov = keys.includes("gSounds") ? await BK.userOver(dev.rq, rs.m) : []; if (ov.length) overQ += "\n\n" + T("userOverQ", { n: ov.length, first: ov[0], last: ov[ov.length - 1], to: unitName }); } catch (_) {}
  try { const kr = keys.includes("gSongs") && !newer ? await BK.kitsReplaced(dev.rq, rs.m) : []; if (kr.length) overQ += "\n\n" + T("kitsReplQ", { list: kr.join(", "), to: unitName }); } catch (_) {}
  if (!confirm(T("rsConfirm", { list }) + overQ + (newer ? "\n\n" + T("rsSongsNewerQ", { fw: songFw(rs.m) }) : keys.includes("gSongs") && st.dirty ? "\n\n" + T("rsDirty") : ""))) return;
  busyOn("sending"); sayK("rsRunning", null, "warn wait"); progress(0);
  const names = (a) => a.map((x) => objName(x.id ?? x)).join(", ");
  let text, kind;                                      // (a function: said again in the other language)
  try {
    const r = await BK.restore(dev.rq, rs.m, keys, progress, { slots: await smpCount(), songVer: st.info.songVer, cz: is27u(st.info) });
    text = () => {
      const parts = [T("rsOk", { list: names(r.written) || T("rsNothing") })];
      const sk = r.skipped.filter((x) => x.why === "notHere");
      if (sk.length) parts.push(T("rsSkipped", { list: names(sk) }));
      const ns = r.skipped.filter((x) => x.why === "noSlot" && rs.m.get(x.id).length);
      if (ns.length) parts.push(T("rsNoSlot", { list: names(ns) }));
      if (r.failed.length) parts.push(T("rsFailed", { list: names(r.failed) }));
      parts.push(...drumsSaid(r));
      if (r.skipped.some((x) => x.why === "songsFailed")) parts.push(T("rsSetSkipped"));
      if (r.skipped.some((x) => x.why === "songsNewer")) parts.push(T("rsSongsNewer", { fw: songFw(rs.m) }));
      if (r.skipped.some((x) => x.why === "badSongs")) parts.push(T("rsBadSongs"));
      if (r.skipped.some((x) => x.why === "settingsNewer")) parts.push(T("rsSettingsNewer"));
      return parts.join(" ");
    };
    kind = r.failed.length ? "err" : drumsSaid(r).length ? "warn" : "ok";
    if (!r.failed.length && rs.done) await rs.done();   // (the kept backup is back on its unit)
  } catch (e) {
    console.error(e);
    const k = e.key === "playing" ? "rsPlaying" : e.key === "showMode" ? "rsShow" : e.key;   // (QA RB-3: restore's words)
    const why = () => T(k && STR.en[k] ? k : "write", { d: e.message });
    text = () => (e.result ? T("rsStopped", { at: objName(e.at), why: why(), done: names(e.result.written) || T("rsNothing") }) : why());
    kind = "err";
  }
  busy = false; progress(null);
  await read(true);                                    // (the editor shows what the FM-1 has now)
  const again = () => say(text(), kind, again);
  again();
}
// --- move to another unit (Jim 2026-12-08): take everything from one unit, connect the other, send it there ---
let mv = null;                                         // {m, from, at, songs, smp: [names]} taken from a unit
async function moveTake() {
  if (!dev || busy) return;
  if (st.dirty && !confirm(T("bkDirty"))) return;
  busyOn("reading"); sayK("mvTaking"); progress(0);
  try {
    const f = await BK.capture(dev.rq, st.info, progress), m = BK.objectsOf(f);
    const smp = [0, 1, 2].map((k) => (m.get(32 + k) && m.get(32 + k).length ? (slotInfo(m.get(32 + k)) || {}).name || "?" : null));
    const keep = new Set(BK.GROUPS.filter((g) => BK.MOVE_KEYS.includes(g.key)).flatMap((g) => g.ids));
    for (const id of [...m.keys()]) if (!keep.has(id)) m.delete(id);
    f.objects = f.objects.filter((o) => keep.has(o.id)); f.kind = "move"; f.from = unitName || "?";
    mv = { f, m, from: f.from, at: new Date(), songs: st.songs.filter((x) => x.used).length, smp, samples: true, maps: false };
    sayK("mvTaken", { from: mv.from }, "ok");
  } catch (e) { sayErr(e); }
  finally { busy = false; progress(null); render(); }
}
async function moveSend() {
  if (!dev || busy || !mv) return;
  const board = st.info.board, slots = await smpCount();
  let dst40 = null;
  try { const it = (await bkList(dev.rq)).find((x) => x.id === LNP.OBJ_SETLIST); if (it && it.len) dst40 = await bkRead(dev.rq, it); }
  catch (e) { sayErr(e); return; }
  const plan = BK.moveObjects(mv.m, dst40, { maps: mv.maps, samples: mv.samples, slots, slotLen: (k) => slotLen(k, board) });
  const lost = mv.smp.map((n, k) => (n && (k >= slots || plan.dropped.some((x) => x.id === 32 + k)) ? `USR${k + 1} ${n}` : null)).filter(Boolean);
  const q = [T("mvConfirm", { from: mv.from, to: unitName }), T(mv.maps ? "mvMapsFrom" : "mvMapsKept", { from: mv.from, to: unitName })];
  if (lost.length) q.push(T("mvLost", { list: lost.join(", "), to: unitName }));
  try { const g = await BK.usersGoneIn(dev.rq, plan.m, st.info); if (g.length) q.push(goneUQ(g)); } catch (e) { sayErr(e); return; }
  try { const ov = await BK.userOver(dev.rq, plan.m); if (ov.length) q.push(T("userOverQ", { n: ov.length, first: ov[0], last: ov[ov.length - 1], to: unitName })); } catch (_) {}
  try { const kr = await BK.kitsReplaced(dev.rq, plan.m); if (kr.length) q.push(T("kitsReplQ", { list: kr.join(", "), to: unitName })); } catch (_) {}
  if (st.dirty) q.push(T("rsDirty"));
  if (!confirm(q.join("\n\n"))) return;
  busyOn("sending"); sayK("mvSending", { to: unitName }, "warn wait"); progress(0);
  const names = (a) => a.map((x) => objName(x.id ?? x)).join(", ");
  let text, kind;
  try {
    const r = await BK.restore(dev.rq, plan.m, plan.keys, progress, { slots, songVer: st.info.songVer, cz: is27u(st.info) });
    text = () => [T("mvOk", { to: unitName, list: names(r.written) || T("rsNothing") }),
      r.skipped.some((x) => x.why === "notHere") ? T("rsSkipped", { list: names(r.skipped.filter((x) => x.why === "notHere")) }) : "",
      r.skipped.some((x) => x.why === "noSlot") ? T("rsNoSlot", { list: names(r.skipped.filter((x) => x.why === "noSlot")) }) : "",
      ...drumsSaid(r),
      r.failed.length ? T("rsFailed", { list: names(r.failed) }) : "", r.skipped.some((x) => x.why === "songsNewer") ? T("rsSongsNewer", { fw: songFw(plan.m) }) : "", r.skipped.some((x) => x.why === "badSongs") ? T("rsBadSongs") : "", r.skipped.some((x) => x.why === "settingsNewer") ? T("rsSettingsNewer") : "", lost.length ? T("mvLostDone", { list: lost.join(", ") }) : ""].filter(Boolean).join(" ");
    kind = r.failed.length ? "err" : drumsSaid(r).length ? "warn" : "ok";
  } catch (e) {
    console.error(e);
    const k = e.key === "playing" ? "rsPlaying" : e.key === "showMode" ? "rsShow" : e.key;
    const why = () => T(k && STR.en[k] ? k : "write", { d: e.message });
    text = () => (e.result ? T("rsStopped", { at: objName(e.at), why: why(), done: names(e.result.written) || T("rsNothing") }) : why());
    kind = "err";
  }
  busy = false; progress(null);
  await read(true);
  const again = () => say(text(), kind, again);
  again();
}
// the move as a file (Jim: to send it to a friend): the same objects, opened on another computer with the same care
function moveSave() {
  if (!mv) return;
  const blob = new Blob([JSON.stringify(mv.f)], { type: "application/json" });
  const a = h("a", { href: URL.createObjectURL(blob), download: `livenperf-set-${cleanName(mv.from, 20).replace(/[^A-Z0-9]+/g, "-").toLowerCase()}-${new Date().toISOString().slice(0, 10)}.json` });
  document.body.append(a); a.click(); a.remove(); setTimeout(() => URL.revokeObjectURL(a.href), 5000);
  sayK("mvSaved", null, "ok");
}
async function moveOpen(file) {
  try {
    const f = JSON.parse(await file.text()), m = BK.objectsOf(f);
    const has = (id) => m.has(id) && m.get(id).length;
    if (![...m.keys()].some((id) => id === LNP.OBJ_SETLIST || (id >= LNP.OBJ_SONG0 && id < LNP.OBJ_SONG0 + LNP.BANKS))) throw new Error("badFile");
    for (const id of [...m.keys()]) if (![...BK.GROUPS.filter((g) => BK.MOVE_KEYS.includes(g.key)).flatMap((g) => g.ids)].includes(id)) m.delete(id);
    const FL = songLayOf(m);
    const songs = [...m.keys()].filter((id) => id >= LNP.OBJ_SONG0 && id < LNP.OBJ_SONG0 + FL.banks).reduce((n, id) => n + decodeBank(m.get(id), id - LNP.OBJ_SONG0, FL).filter((x) => x.used).length, 0);
    const smp = [0, 1, 2].map((k) => (has(32 + k) ? (slotInfo(m.get(32 + k)) || {}).name || "?" : null));
    mv = { f, m, from: f.from || file.name, file: file.name, at: new Date(f.date || Date.now()), songs, smp, samples: true, maps: false };
    sayK("mvOpened", { name: file.name }, "ok");
  } catch (e) { console.error(e); sayK("badFile", null, "err"); }
  render();
}
function moveCard() {
  const at = mv && mv.at.toLocaleString(lang === "es" ? "es-CL" : "en-GB", { dateStyle: "short", timeStyle: "short" });
  return h("section", { class: "card" }, h("h2", {}, T("mvTitle"), pHelp("bk.move", T("mvTitle"))), h("p", {}, T("mvText")),
    mv ? h("div", {},
      h("p", { class: "note" }, T("mvHave", { from: mv.from, at, n: mv.songs, smp: mv.smp.map((n, k) => (n ? `USR${k + 1}` : null)).filter(Boolean).join(", ") || "—" })),
      h("label", { class: "chk wrap" }, h("input", { type: "checkbox", checked: mv.samples, onchange: (e) => { mv.samples = e.target.checked; } }), T("mvSamples"), pHelp("bk.samples", T("mvSamples"))),
      h("label", { class: "chk wrap" }, h("input", { type: "checkbox", checked: mv.maps, onchange: (e) => { mv.maps = e.target.checked; } }), T("mvMaps", { from: mv.from }), pHelp("bk.maps", T("mvMapsName"))),
      h("div", { class: "row" },
        h("button", { class: "primary", disabled: !dev || busy, onclick: moveSend }, dev ? T("mvSend", { to: unitName }) : T("mvSendOther")), pHelp("bk.send", T("mvSendOther")),
        h("button", { class: "small", disabled: busy, onclick: moveSave }, T("mvSave")), pHelp("bk.save", T("mvSave")),
        h("button", { class: "small ghost", disabled: busy, onclick: () => { mv = null; render(); } }, T("mvDiscard")), pHelp("bk.discard", T("mvDiscard"))),
      dev ? h("p", { class: "note" }, T("mvNext")) : h("p", { class: "note" }, T("mvConnectOther")))
    : h("div", {}, h("div", { class: "row" }, h("button", { class: "primary", disabled: !dev || busy, onclick: moveTake }, T("mvTake")), pHelp("bk.take", T("mvTake")),
        h("label", { class: "btn ghost" }, h("span", {}, T("mvOpen")), h("input", { type: "file", accept: ".json,application/json", hidden: true,
          onchange: (e) => { if (e.target.files[0]) moveOpen(e.target.files[0]); e.target.value = ""; } })), pHelp("bk.open", T("mvOpen"))),
      dev ? null : h("p", { class: "note" }, T("bkNeedsDevice"))));
}
function backupTab() {
  const pickBox = (g) => h("label", { class: "chk" + (g.ids.length ? "" : " off") },
    h("input", { type: "checkbox", checked: rs.pick.has(g.key), disabled: !g.ids.length,
      onchange: (e) => { e.target.checked ? rs.pick.add(g.key) : rs.pick.delete(g.key); render(); } }),
    h("span", {}, T(g.key), " ", h("span", { class: "note" }, g.ids.length ? `(${g.used ? Math.max(1, Math.round(g.bytes / 1024)) + "\u00a0KB" : T("rsEmpty")})` : `(${T("rsNone")})`)), pHelp("bk.pick." + g.key, T(g.key)));
  return [
    kp && kp.card(),
    moveCard(),
    h("section", { class: "card" }, h("h2", {}, T("bkTitle")), h("p", {}, T("bkText")),
      h("button", { class: "primary", disabled: !dev || busy, onclick: backupAll }, T("bkBtn")), pHelp("bk.full", T("bkBtn")),
      dev ? null : h("p", { class: "note" }, T("bkNeedsDevice"))),
    h("section", { class: "card" }, h("h2", {}, T("rsTitle")), h("p", {}, T("rsText")),
      [h("label", { class: "btn ghost" }, h("span", {}, T("rsChoose")), h("input", { type: "file", accept: ".json,application/json", hidden: true,
        onchange: (e) => { if (e.target.files[0]) pickRestore(e.target.files[0]); e.target.value = ""; } })), pHelp("bk.choose", T("rsChoose"))],
      rs ? h("div", { class: "restore" },
        h("p", { class: "note" }, T("rsFile", { name: rs.name, date: String(rs.f.date || "?").slice(0, 10), n: rs.m.size })),
        rs.f.kind === "full" || rs.f.kind === "move" ? null : h("p", { class: "note" }, T("rsSetOnly")),
        h("div", { class: "picks" }, rs.sum.map(pickBox)),
        h("p", { class: "note" }, T("rsGlobalNote")),
        h("button", { class: "primary", disabled: !dev || busy || !rs.pick.size, onclick: restoreNow }, T("rsBtn")), pHelp("bk.restore", T("rsBtn")),
        dev ? null : h("p", { class: "note" }, T("bkNeedsDevice"))) : null),
  ];
}

// ---------------------------------------------------------------- render ---
// (QA W1) leaving a text field must not draw the page again: the click that left it would land on a removed element.
// The field shows its normalized value in place; only the lists are drawn again
// (the elements stay: a click that starts as the field loses focus still lands; only the names change)
function renderLists() {
  for (const e of document.querySelectorAll("#lists .nm[data-k]")) { const x = st.songs[+e.dataset.k]; e.textContent = x.used ? x.name || slotLabel(+e.dataset.k) : T("empty"); }
  header();
}
// ------------------------------------------------------------ the community tab ---
// (Jim 2026-12-11) sounds shared by anyone signed in (Google): user name, sound name, engine, notes up to 300 characters.
const com = new Community(COMMUNITY);
const cm = { me: undefined, list: null, q: "", engine: "", mine: false, hidden: false, more: false, pending: null, notes: "", busy: false, err: null, name: "", without: "", out: 0 };
// (after 2.7) a unit without WAVE: Community's sounds of WAVE would all be one there, J-CZ1 INIT. They are left out of the list, and it says how many;
// without a unit, or with one that has it, all are there, and one's own always (to take them down)
const cmWithout = () => (dev && st.info && !ye && userNow(st.info, 21) && !cm.mine && !cm.hidden ? "WAVE" : "");
const cmStale = () => cm.list !== null && !cm.busy && !cm.err && cm.without !== cmWithout();
const cmOut = () => (cm.without && cm.out ? h("p", { class: "note cmOut" }, T(cm.out === 1 ? "cmOut1" : "cmOut", { n: cm.out, e: cm.without })) : null);
async function cmLoad(more = false) {
  cm.busy = true; render();
  try {
    if (cm.me === undefined) cm.me = await com.me();
    const without = cmWithout(); if (without && cm.engine === without) cm.engine = "";
    const o = { q: cm.q, engine: cm.engine || (ye ? ye.synths : ""), not: without, cat: cm.cat || "", mine: cm.mine, hidden: cm.hidden, offset: more && cm.list ? cm.list.length : 0 }, page = await com.list(o);
    if (!more) cm.out = without && !o.engine ? await com.count(o, without).catch(() => 0) : 0; cm.without = without;
    cm.list = more && cm.list ? cm.list.concat(page) : page; cm.more = page.length >= 40; cm.err = null;
  } catch (e) { console.error(e); cm.err = e; }
  finally { cm.busy = false; render(); }
}
async function cmDo(f, okKey) {
  cm.busy = true; render();
  try { await f(); if (okKey) sayK(okKey, null, "ok"); } catch (e) { console.error(e); say(cmMsg(e), "err"); }
  finally { cm.busy = false; await cmLoad(); }
}
const cmMsg = (e) => {                                    // (QA E16-1: no network = plain words; a known refusal said as it is)
  if (!e.status && e instanceof TypeError) return T("cmOffline");
  const w = cmWhy(e);
  return w !== e.message ? w : T("cmFailed", { why: w });
};
// (Jim 2026-12-11: sharing must be simple) the sound picked to share survives the trip to Google and back
const CM_PEND = "lnp-cm-pending";
function cmSignIn() {
  if (dev && st.dirty && !confirm(T("unsaved"))) return;
  try { if (cm.pending) sessionStorage.setItem(CM_PEND, JSON.stringify({ p: cm.pending, notes: cm.notes })); } catch (_) {}
  location.href = com.signInUrl(location.origin + location.pathname);
}
function cmRestore() {
  try {
    const o = JSON.parse(sessionStorage.getItem(CM_PEND) || "null");
    sessionStorage.removeItem(CM_PEND);
    if (o && o.p && o.p.f) { cm.pending = o.p; cm.notes = o.notes || ""; return true; }
  } catch (_) {}
  return false;
}
const cmWhy = (e) => (/row-level security|violates/.test(e.message) ? T("cmRefused") : /duplicate key.*profiles/.test(e.message) ? T("cmNameTaken") : e.message);
// a sound from a song or from USER, to share: its file made as Export makes it (what it uses, when the person says so)
function shareFrom(d, from = "") {
  if (!com.ready || newerU(d)) return;
  sq(async () => {
    const { f, out } = await buildSounds([d]);
    cm.pending = { f, name: (d.name || engName(d) || "SOUND").trim(), engine: f.sounds[0].engine, needs: out[0].needs || [], from };
    cm.notes = ""; tab = "community"; render(); window.scrollTo(0, 0);
  });
}
// what can be shared from here (Marketing: without leaving the tab): the songs' sounds and the USER sounds read
function cmSources() {
  const out = [];
  if (users && users.recs) users.recs.forEach((r, i) => { if (r && !r.newer) out.push({ g: "USER", label: `${uLabel(i)} ${r.name}`, get: () => recOut(r), from: "USER " + uLabel(i) }); });
  st.songs.forEach((s, i) => { if (s.used) s.snd.forEach((d, k) => { if (d.kind) out.push({ g: s.name || slotLabel(i), label: sndName(d), get: () => songSoundOut(s, k), from: s.name || `${SP()}${String(i + 1).padStart(2, "0")}` }); }); });
  return out;
}
// (0.18, Jim: USER sounds too, and several at once) every sound that can be shared, ticked in a list; "Share N" makes
// one entry per sound, each with its own name and the same notes
function cmSourceList() {
  if (ye) { const x = ye.sharing(); return h("div", { class: "row" }, h("button", { class: "primary", disabled: !x || cm.busy, onclick: () => sq(async () => { cm.pending = { ...(await x.get()), from: T("yeEdition") }; cm.notes = ""; render(); }) }, x ? T("yeShare", { name: x.name }) : T("yePickOne"))); }
  if (dev && !users && !busy) readUsers();
  const src = cmSources();
  if (!src.length) return null;
  cm.sel = cm.sel || new Set();
  const key = (x) => `${x.from}|${x.label}`, groups = [...new Set(src.map((x) => x.g))];
  const n = src.filter((x) => cm.sel.has(key(x))).length;
  return h("div", {},
    h("div", { class: "tablewrap cmsrc", "data-hg": "1" }, groups.map((g) => h("div", { class: "cmgrp" }, h("b", {}, g),
      h("div", { class: "chks" }, src.filter((x) => x.g === g).map((x) => h("label", { class: "chk" },
        h("input", { type: "checkbox", checked: cm.sel.has(key(x)), onchange: (e) => { e.target.checked ? cm.sel.add(key(x)) : cm.sel.delete(key(x)); render(); } }), h("span", {}, x.label))))))),
    h("div", { class: "row" }, h("button", { class: "primary", disabled: !n || cm.busy, onclick: () => shareMany(src.filter((x) => cm.sel.has(key(x)))) }, T("cmShareN", { n })), hq("com.sharen", T("cmShareBtn")),
      n ? h("button", { class: "small ghost", onclick: () => { cm.sel.clear(); render(); } }, T("untickAll")) : null, n ? hq("com.untick", T("untickAll")) : null, hq("com.src", T("cmShareTitle"))));
}
function shareMany(list) {
  if (!com.ready || !list.length) return;
  sq(async () => {
    const many = [];
    for (const x of list) { const d = x.get(), { f, out } = await buildSounds([d]); many.push({ f, name: (d.name || engName(d) || "SOUND").trim(), engine: f.sounds[0].engine, needs: out[0].needs || [], from: x.from }); }
    cm.pending = many.length === 1 ? many[0] : { many, name: T("cmNSounds", { n: many.length }), engine: "", needs: [], from: "" };
    cm.notes = ""; render(); window.scrollTo(0, 0);
  });
}
function cmSourcePick() {
  const src = cmSources();
  if (!src.length) return null;
  const groups = [...new Set(src.map((x) => x.g))];
  return h("span", { class: "row" }, h("select", { class: "cmPick", title: T("tipCmFrom"), disabled: cm.busy, onchange: (e) => { const x = src[+e.target.value]; if (x) shareFrom(x.get(), x.from); } },
    h("option", { value: "" }, T("cmFrom")),
    ...groups.map((g) => h("optgroup", { label: g }, ...src.map((x, i) => (x.g === g ? h("option", { value: String(i) }, x.label) : null)).filter(Boolean)))), hq("com.from", T("cmFrom")));
}
async function cmPick(f) {
  if (!f || f.format !== "livenperf-sound" || !Array.isArray(f.sounds) || !f.sounds.length) { sayK("badSound", null, "err"); return; }
  if (f.sounds.length > 1) { sayK("cmOneSound", null, "warn"); return; }
  cm.pending = { f, name: f.sounds[0].name || "SOUND", engine: f.sounds[0].engine || "?", needs: f.sounds[0].needs || [], from: T("cmFromFile") }; cm.notes = ""; render();
}
async function cmShare() {
  const p0 = cm.pending;
  if (p0 && p0.many) {                                 // (several: one entry each; the community name first if needed)
    if (p0.many.some((x) => !(x.name || "").trim())) { sayK("cmNoSoundName", null, "warn"); return; }
    const big = p0.many.find((x) => JSON.stringify(x.f).length > 190000);
    if (big) { sayK("cmTooBig", { kb: Math.round(JSON.stringify(big.f).length / 1024) }, "err"); return; }
    const first = !cm.me.profile, pick = cm.name.trim();
    if (first && !/^[A-Za-z0-9 ._-]{2,24}$/.test(pick)) { sayK("cmBadName", null, "warn"); return; }
    await cmDo(async () => {
      if (first) { await com.setName(pick); cm.me = await com.me(); }
      for (const x of p0.many) await com.share({ name: x.name.trim().slice(0, 24), engine: String(x.engine).slice(0, 12), notes: cm.notes, board: x.f.from && x.f.from.board, firmware: (x.f.from && x.f.from.firmware) || "", data: x.f });
      cm.pending = null; cm.notes = ""; if (cm.sel) cm.sel.clear();
    }, "cmShared");
    return;
  }
  const p = cm.pending, size = JSON.stringify(p.f).length, nm = (p.name || "").trim();
  if (!nm) { sayK("cmNoSoundName", null, "warn"); return; }
  if (size > 190000) { sayK("cmTooBig", { kb: Math.round(size / 1024) }, "err"); return; }
  const first = !cm.me.profile, pick = cm.name.trim();          // (first share: the community name in the same step)
  if (first && !/^[A-Za-z0-9 ._-]{2,24}$/.test(pick)) { sayK("cmBadName", null, "warn"); return; }
  await cmDo(async () => {
    if (first) { await com.setName(pick); cm.me = await com.me(); }
    await com.share({ name: nm.slice(0, 24), engine: String(p.engine).slice(0, 12), notes: cm.notes, board: p.f.from && p.f.from.board, firmware: (p.f.from && p.f.from.firmware) || "", data: p.f });
    cm.pending = null; cm.notes = "";
  }, "cmShared");
}
async function cmToUser(x) {
  if (!dev) { sayK("soundNeedsDevice", null, "warn"); return; }
  const f = await com.file(x.id);
  if (!users || users.err) await readUsers();
  // (Elite B14) the name and the type it was shared with, not the ones inside its file
  if (f && Array.isArray(f.sounds) && f.sounds.length === 1) { if (x.name) f.sounds[0].name = x.name; if (USER_KINDS.includes(x.cat)) f.sounds[0].cat = x.cat; }
  if (f) await importToUsers(f);
}
async function cmDownload(x) { const f = await com.file(x.id); if (f) download(JSON.stringify(f, null, 1), `${fileSafe(x.name)}.lnpsound`, "application/json"); }
// (admin, Jim 2026-12-14) sound packs made from others' presets (tools/helm-pack.mjs: packs/*.json, listed in
// packs/index.json): loaded into the community in batches of 50, each with its license and credit in its file; a sound this
// account has already shared (same name and engine) is left out, so a pack can be loaded again
const PACK_BATCH = 50;
const pk = { list: null, sel: "", busy: false, msg: "" };
async function packList() {
  try { const r = await fetch("packs/index.json", { cache: "no-cache" }); pk.list = r.ok ? (await r.json()).packs || [] : []; }
  catch { pk.list = []; }
  if (!pk.sel && pk.list.length) pk.sel = pk.list[0].file;
  render();
}
async function packLoad() {
  const e = pk.list.find((x) => x.file === pk.sel);
  if (!e) return;
  // a pack that replaces an older one (index.json "replaces": a piece of the older sounds' credit): those go first
  const old = e.replaces ? (await com.mineLike(e.replaces, e.id)).length : 0;
  if (!confirm(T("packQ", { name: e.name, n: e.count }) + (old ? "\n" + T("packReplaceQ", { n: old }) : ""))) return;
  pk.busy = true; pk.msg = T("packReading"); render();
  try {
    if (old) await com.removeMineLike(e.replaces, e.id);
    const pack = await (await fetch("packs/" + e.file, { cache: "no-cache" })).json();
    const have = await com.mineKeys(), rows = pack.sounds.filter((x) => !have.has(x.name + "|" + x.engine));
    let n = 0;
    for (let i = 0; i < rows.length; i += PACK_BATCH) {
      await com.shareMany(rows.slice(i, i + PACK_BATCH));
      n += Math.min(PACK_BATCH, rows.length - i);
      pk.msg = T("packSent", { n, of: rows.length }); render();
    }
    pk.msg = T("packDone", { n, skip: pack.sounds.length - rows.length }) + (old ? " " + T("packReplaced", { n: old }) : "");
    cmLoad();
  } catch (err) { pk.msg = cmWhy(err); }
  pk.busy = false; render();
}
function packCard() {
  if (pk.list === null) { pk.list = []; packList(); return null; }
  if (!pk.list.length) return null;
  return h("section", { class: "card", id: "cmPacks" }, h("h2", {}, T("packTitle"), hq("com.packs", T("packTitle"))), h("p", { class: "note" }, T("packNote")),
    h("div", { class: "row" },
      h("select", { "aria-label": T("packTitle"), disabled: pk.busy, onchange: (ev) => { pk.sel = ev.target.value; } },
        pk.list.map((x) => h("option", { value: x.file, selected: x.file === pk.sel }, `${x.name} · ${x.count} · ${x.license}` + (x.replaces ? " · " + T("packReplaces") : "")))), hq("com.packsel", T("packTitle")),
      h("button", { class: "primary", title: T("tipPackLoad"), disabled: pk.busy || cm.busy, onclick: packLoad }, T("packLoad")), hq("com.packload", T("packLoad"))),
    pk.msg ? h("p", { class: "note" }, pk.msg) : null);
}
function communityTab() {
  const card = (title, ...body) => h("section", { class: "card" }, h("h2", {}, title), ...body);
  if (!com.ready) return [card(T("cmTitle"), h("p", { class: "note" }, T("cmSoon")))];
  if ((cm.list === null && !cm.busy && !cm.err) || cmStale()) { cm.busy = true; setTimeout(() => { cm.busy = false; cmLoad(); }, 0); }   // (after this render: cmLoad renders too)
  const me = cm.me;
  const p = cm.pending;
  const signIn = h("span", { class: "row" }, h("button", { class: "primary", title: T("tipSignIn"), onclick: cmSignIn }, T(p ? "cmSignInShare" : "cmSignIn")), hq("com.signin", T("cmSignIn")));
  const who = me ? h("div", { class: "row" }, h("span", { class: "note" }, T("cmSignedAs", { name: me.profile ? me.profile.name : me.user.email || "?" }) + (me.admin ? " · admin" : "")),
    h("button", { class: "small ghost", title: T("tipSignOut"), onclick: async () => { await com.signOut(); cm.me = null; render(); } }, T("cmSignOut")), hq("com.signout", T("cmSignOut"))) : null;
  // Share a sound: the three steps always in sight; the sound picked first (Share next to it), then sign in, the
  // community name asked once inside the same form, one button
  const how = h("ol", { class: "cmHow" }, h("li", {}, T("cmHow1")), h("li", {}, T(ye ? "yeCmHow" : "cmHow2")), h("li", {}, T("cmHow3")));
  const form = p ? h("div", { class: "cmForm" },
    p.many ? null : ye ? null : h("div", { class: "row" }, cmSourcePick(), h("span", { class: "note" }, T("cmOther"))),
    p.many ? h("div", {}, p.many.map((x) => h("div", { class: "row" },
      h("input", { type: "text", class: "cmSound", maxlength: 24, value: x.name, "aria-label": T("cmSoundName"), oninput: (e) => { x.name = e.target.value; } }), hq("com.name", T("cmSoundName")),
      h("span", { class: "note" }, `${x.from} · ${x.engine}` + (x.needs.length ? " · " + T("exportNeeds", { list: x.needs.join(", ") }) : ""))))) : null,
    p.many ? null : h("p", { class: "note" }, (p.from ? T("cmFromWhere", { from: p.from }) + " · " : "") + p.engine + (p.needs.length ? " · " + T("exportNeeds", { list: p.needs.join(", ") }) : "")),
    p.many ? null : h("label", { class: "f hh" }, h("span", {}, T("cmSoundName")), hq("com.name", T("cmSoundName")), h("input", { type: "text", class: "cmSound", maxlength: 24, value: p.name, oninput: (e) => { p.name = e.target.value; } })),
    h("label", { class: "f hh" }, h("span", {}, T("cmNotes", { n: NOTES_MAX })), hq("com.notes", T("cmNotes", { n: NOTES_MAX }).replace(/\s*\(.*$/, "")), h("textarea", { rows: 3, maxlength: NOTES_MAX, value: cm.notes, oninput: (e) => { cm.notes = e.target.value; } })),
    me && !me.profile ? h("label", { class: "f hh" }, h("span", {}, T("cmPickName")), hq("com.pickname", T("cmPickName").replace(/\s*\(.*$/, "")), h("input", { type: "text", class: "cmName", maxlength: 24, value: cm.name, placeholder: T("cmNameEg"), oninput: (e) => { cm.name = e.target.value; } })) : null,
    h("p", { class: "note" }, T("cmLicence")),
    h("div", { class: "row" }, me ? h("button", { class: "primary", title: T("tipCmShare"), disabled: cm.busy, onclick: cmShare }, p.many ? T("cmShareN", { n: p.many.length }) : T("cmShareBtn")) : signIn, me ? hq("com.sharego", T("cmShareBtn")) : null,
      h("button", { class: "small ghost", onclick: () => { cm.pending = null; render(); } }, T("mvDiscard")), hq("com.discard", T("mvDiscard"))))
    : h("div", {}, me ? null : h("div", { class: "row" }, signIn),
      cmSourceList(),
      h("div", { class: "row" }, soundFilePicker(T("cmPickFile"), cmPick, cm.busy, T("tipCmPick")), hq("com.pickfile", T("cmPickFile"))),
      ye ? null : h("p", { class: "note" }, T("cmOrShare")));
  const shareCard = h("section", { class: "card", id: "cmShare" }, h("h2", {}, p ? T("cmShareThis", { name: p.name }) + (p.from ? ` · ${p.from}` : "") : T("cmShareTitle"), hq("com.share", T("cmShareTitle"))), how, form);
  const engines = ye ? ye.synths : [...new Set([...(st.info && st.info.engines ? engineChoices(st.info).map(([, n]) => n) : []), ...(cm.list || []).map((x) => x.engine)])].filter((n) => n && n !== "-");
  const search = h("div", { class: "row" },
    h("input", { type: "search", placeholder: T("cmSearch"), title: T("tipCmSearch"), value: cm.q, onchange: (e) => { cm.q = e.target.value; cmLoad(); } }), hq("com.search", T("cmSearch")),
    sel([["", T("cmAllEngines")], ...engines.map((e) => [e, e])].map(([v, l], i) => [i, l]), Math.max(0, ["", ...engines].indexOf(cm.engine)), (i) => { cm.engine = ["", ...engines][i]; cmLoad(); }, { title: T("tipCmEngine") }), hq("com.engine", T("engine")),
    h("select", { "aria-label": T("kindF"), title: T("kindF"), onchange: (e) => { cm.cat = e.target.value; cmLoad(); } },
      [["", T("allKinds")], ...USER_KINDS.map((k) => [k, k]), ["----", "---- " + T("kindUnknown")]].map(([v, n]) => h("option", { value: v, selected: v === (cm.cat || "") }, n))), hq("com.kind", T("kindF")),
    ye ? null : browseBtns("cm"),
    me ? h("label", { class: "f row" }, h("input", { type: "checkbox", checked: cm.mine, onchange: (e) => { cm.mine = e.target.checked; cmLoad(); } }), h("span", {}, T("cmMine")), hq("com.mine", T("cmMine"))) : null,
    me && me.admin ? h("label", { class: "f row" }, h("input", { type: "checkbox", checked: cm.hidden, onchange: (e) => { cm.hidden = e.target.checked; cmLoad(); } }), h("span", {}, T("cmHiddenOnly")), hq("com.hidden", T("cmHiddenOnly"))) : null);
  const mineOf = (x) => me && x.owner === me.user.id;
  const cmGet = cmGetFor;
  browseReg("cm", (cm.list || []).map((x) => x.id), (id) => { const x = cm.list.find((y) => y.id === id); if (x) libHear("cm", id, cmGet(x)); });
  const rows = (cm.list || []).map((x) => h("div", { class: "cmRow" + (hearingTag("cm") === x.id ? " hearing" : ""), "data-hk": "cm:" + x.id },
    h("div", { class: "cmInfo", title: comTip(x) }, h("b", {}, x.name), h("div", { class: "note" }, `${x.cat || "----"} · `, ...cmEng(x), ` · ${T("cmBy", { name: comWho(x) })} · ${licShort(x.license)}` + (x.credit ? ` · ${creditShort(x.credit)}` : "") + ` · ${new Date(x.created_at).toLocaleDateString(lang)}` + (x.hidden ? " · " + T("cmHidden") : "")),
      x.notes ? h("div", { class: "note cmNotes" }, x.notes) : null),
    h("div", { class: "cmActs" },
      ye ? h("button", { class: "small primary", title: T("yeCmOpenT"), disabled: cm.busy, onclick: () => sq(async () => { const f = await com.file(x.id); if (f && ye) { if (f.sounds && f.sounds.length === 1 && x.name) f.sounds[0].name = x.name; tab = "ye"; render(); ye.take(f); } }) }, T("yeCmOpen")) : null,
      ye ? null : libHearBtn("cm", x.id, cmGet(x)),
      ye ? null : hp(h("button", { class: "small", title: T("tipCmUser"), disabled: !dev || busy || cm.busy, onclick: () => cmToUser(x) }, T("toUser")), "snd.c.touser"),
      hp(h("button", { class: "small", title: T("tipCmDownload"), onclick: () => cmDownload(x) }, ".lnpsound"), "snd.c.dl"),
      me && !mineOf(x) ? h("button", { class: "small ghost", title: T("tipCmReport"), disabled: cm.busy, onclick: () => { if (confirm(T("cmReportQ", { name: x.name }))) cmDo(() => com.report(x.id), "cmReported"); } }, T("cmReport")) : null,
      me && me.admin ? h("button", { class: "small ghost", title: T(x.hidden ? "tipCmShow" : "tipCmHide"), disabled: cm.busy, onclick: () => cmDo(() => com.setHidden(x.id, !x.hidden)) }, T(x.hidden ? "cmShow" : "cmHide")) : null,
      me && me.admin && !mineOf(x) ? h("button", { class: "small danger", title: T("tipCmBan"), disabled: cm.busy, onclick: () => { if (confirm(T("cmBanQ", { name: (x.profiles && x.profiles.name) || "?" }))) cmDo(() => com.ban(x.owner), "cmBanned"); } }, T("cmBan")) : null,
      me && (mineOf(x) || me.admin) ? h("button", { class: "small danger", title: T("tipCmDelete"), "aria-label": T("tipCmDelete"), disabled: cm.busy, onclick: () => { if (confirm(T("cmDeleteQ", { name: x.name }))) cmDo(() => com.remove(x.id), "cmDeleted"); } }, "X") : null)));
  return [
    h("section", { class: "card" }, h("h2", {}, T("cmTitle"), hq("com.about", T("cmTitle"))), who, h("p", { class: "note" }, T("cmNote"))),
    shareCard,
    me && me.admin ? packCard() : null,
    h("section", { class: "card" }, h("h2", {}, T("cmListTitle"), hq("com.list", T("cmListTitle")), h("span", { class: "sp" }),
      h("button", { class: "small ghost", title: T("tipCmReload"), disabled: cm.busy, onclick: () => cmLoad() }, T("reload")), hq("com.reload", T("reload"))),
      search, cmOut(),
      cm.err ? h("p", { class: "note" }, cmMsg(cm.err)) : cm.list === null ? h("p", { class: "note" }, T("cmLoading"))
        : rows.length ? h("div", { class: "cmList", "data-hg": "1" }, rows) : h("p", { class: "note" }, T("cmEmpty")),
      cm.more ? hp(h("button", { class: "small", disabled: cm.busy, onclick: () => cmLoad(true) }, T("cmMore")), "snd.c.more") : null),
  ];
}

// (0.17, Jim) what lives only in the editor (a catalog: LIVEnPERF voices, Juno patches, sample examples, the community,
// files) and what is on the unit (songs, setlist, USER, samples, FM6 bank, patterns...): one color and one tag each
// (0.38.5) which of st.changes() a card shows; "": none (what it holds is written at once, or its rows say it)
const devPart = (c) => (tab === "set" ? (c.closest("#song") ? "song" : c === $("lists").firstChild ? "order" : "") : { pedals: "play", grooves: "groove", patterns: "pats" }[tab] || "");
function markCards(m) {
  const devTab = ["set", "sounds", "pedals", "grooves", "patterns", "users"].includes(tab);
  for (const c of m.querySelectorAll("section.card")) {
    const cat = c.classList.contains("cat") || tab === "community";
    if (!cat && !devTab) continue;
    c.classList.add(cat ? "cat" : "dev");
    const h2 = c.querySelector("h2");
    if (h2 && !h2.querySelector(".src")) h2.insertBefore(h("span", { class: "src", "data-dev": cat ? null : devPart(c), title: T(cat ? "srcCatT" : "srcDevT") }, T(cat ? "srcCat" : "srcDev")), h2.childNodes[1] || null);
  }
}
// (1280x800) while a sound is edited the top bar keeps the brand and the connection and the sound's header (CSS: absolute, in the
// bar's line) takes the rest of it: where the connection ends and the language button begins
function sedBar() {
  const top = document.querySelector("header.top"), cn = top.querySelector(".conn").getBoundingClientRect(), lg = $("bLang").getBoundingClientRect();
  const r = document.documentElement.style;
  r.setProperty("--sedl", Math.round(cn.right + 8) + "px"); r.setProperty("--sedr", Math.round(document.documentElement.clientWidth - lg.left + 8) + "px"); r.setProperty("--toph", top.offsetHeight + "px");
}
window.addEventListener("resize", () => { if (sed) sedBar(); });
function render() {
  if (sed && sed.slot !== "YE" && (sed.slot === "U" ? tab !== "sounds" && !(tab === "set" && ed5 && ed5.slot === cur) : (sed.slot !== cur || tab !== "set")) && !sed.closing) { sed.closing = true; soundClose(); }
  if (patRec && !((tab === "patterns" && patSt.get("bank") === patRec) || (tab === "set" && sed && patSt.get("snd") === patRec))) patStop();   // (another page: the recording ends)   // (another song or page: the FM-1's track back)
  if (fx && fx.se && tab !== "users") sq(fxStop);
  if (jx && jx.se && tab !== "users") sq(junoStop);
  if (hs && hs.se && (hs.slot === "lib" ? tab !== "users" : hs.slot === "cm" ? tab !== "community" : hs.slot === "snd" || hs.slot === "sbc" || hs.slot === "cv" ? tab !== "sounds" : (tab !== "set" || (hs.slot === "pick" ? !pick : cur !== hs.slot)))) sq(placeStop);   // (a song's sound heard: the track back)            // (a Juno patch heard: the same)              // (a DX7 voice heard: the track back when leaving Library)
  header();
  document.body.dataset.tab = tab;                        // (the Read / Send help shows on SET & SONGS only)
  document.body.classList.toggle("editing", !!sed && !ye); document.body.classList.toggle("ye", !!ye);       // (the sound editor is its own view: the page's explanations step aside)
  const m = $("main");
  const y = window.scrollY;
  // (0.18, Jim: Hear on a patch far down sent the list back to its top) the lists that scroll inside a card keep their place
  const inner = (el) => [...el.querySelectorAll(".tablewrap")].map((e, i) => [`${(e.closest("section") || {}).id || ""}#${i}`, e]);
  const keep = new Map(inner(m).map(([k, e]) => [k, e.scrollTop]));
  helpClose();
  const ka = tab === "kits" ? document.activeElement : null, kk = ka && ka.dataset.kk;   // (the kits' page drawn again by something else: the keyboard stays where it was)
  const at = ka && ka.type === "text" ? [ka.selectionStart, ka.selectionEnd] : null;
  m.replaceChildren();
  if (tab === "set" && sed && sed.slot === "U" && uSong && ed5) m.append(...soundsTab().flat().filter((x) => x != null && x !== false));   // (RD-22: from a place of the Set: the sound's own view; back returns to the Set)
  else if (ye && tab === "ye") m.append(...ye.view().filter(Boolean));
  else if (ye && tab === "backup") m.append(...ye.backupTab().flat().filter((x) => x != null && x !== false));
  else if (tab === "set") m.append(kp ? kp.bar() || "" : "", h("div", { class: "cols" }, h("div", { id: "lists" }, setlistCard(), libraryCard()), h("div", { id: "song" }, songCard())));
  else if (tab === "pedals") m.append(...pedalsTab().flat().filter((x) => x != null && x !== false));
  else if (tab === "device") m.append(...deviceTab().flat().filter((x) => x != null && x !== false));
  else if (tab === "grooves") m.append(...groovesTab().flat().filter((x) => x != null && x !== false));
  else if (tab === "kits") m.append(...KP().view());
  else if (tab === "patterns") m.append(...patternsTab().flat().filter((x) => x != null && x !== false));
  else if (tab === "backup") m.append(...backupTab().flat().filter((x) => x != null && x !== false));
  else if (tab === "sounds" && sed && sed.slot === "U") m.append(...soundsTab().flat().filter((x) => x != null && x !== false));   // (2.0) editing: no library panel
  else if (tab === "sounds") m.append(...libWrap({ h, T, hp, hq, st, render, undoBar, v5on, cur: () => cur, slotLabel, info5, list5, kindOfPlace, wantNames, dropOn, dragSrc, pickTake5, dropSound5, cards: () => sndCards, kitName: drumKitNm }, soundsTab().flat().filter((x) => x != null && x !== false)));
  else if (tab === "users") m.append(...libraryTab().flat().filter((x) => x != null && x !== false));
  else if (tab === "community") m.append(...communityTab().flat().filter((x) => x != null && x !== false));
  else m.append(helpTab());
  markCards(m); markChanged(lastCh);
  sedBar();
  for (const [k, e] of inner(m)) if (keep.get(k)) e.scrollTop = keep.get(k);
  if (kk) {
    const e = m.querySelector(`[data-kk="${kk}"]`); if (e) e.focus({ preventScroll: true });
    if (e && ka.type === "text" && ka.dataset.k === e.dataset.k) { e.value = ka.value; e.setSelectionRange(...at); }   // (a name half typed: its letters and the cursor stay)
  }
  window.scrollTo(0, y);
  hearInView();
}

$("bUsb").onclick = () => connect("usb");
$("bEmu").onclick = () => connect("emu");
$("bDemo").onclick = () => connect("demo");
$("bOff").onclick = disconnect;
$("bRead").onclick = () => read(false);
$("bSend").onclick = send;
$("bBarSave").onclick = () => (dev ? send() : connect("usb", true));
$("bBarUndo").onclick = () => KP().undo();
$("bSave").onclick = saveFile;
$("fOpen").onchange = (e) => { if (e.target.files[0]) openFile(e.target.files[0]); e.target.value = ""; };
$("sNames").onchange = (e) => { names = e.target.value === "banks" ? "banks" : "songs"; localStorage.setItem("lnp-ed-names", names); namesWrite(); if (said) said(); render(); };
$("bLang").onclick = () => { lang = lang === "es" ? "en" : "es"; localStorage.setItem("lnp-ed-lang", lang); if (said) said(); render(); };
$("tabs").onclick = (e) => { const t = e.target.dataset.tab; if (t) { if (undo && undo.where === "drop") undo = null; tab = t; render(); if (t === "device" && langC && !busy) langC.again(); } };
window.addEventListener("beforeunload", (e) => { if (st.dirty || dev && langC && langC.busy()) { e.preventDefault(); e.returnValue = T("unsaved"); } });
if (new URLSearchParams(location.search).has("demo")) connect("demo");
if (com.takeHash(location.hash)) { history.replaceState(null, "", location.pathname + location.search); tab = "community"; }   // (back from Google)
if (cmRestore()) tab = "community";                          // (the sound picked before signing in)
render();
