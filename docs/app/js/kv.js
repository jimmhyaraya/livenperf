// SPDX-License-Identifier: GPL-3.0-only OR MIT
// LIVEnPERF Companion: the phone's own storage (the working copy, the backups, the song notes). IndexedDB in the
// browser and in the native app's web view (both keep it until the app is removed); a Map for the tests.
//   kv = {get(key), put(key, value), del(key), keys(prefix) -> sorted keys}
export function memoryKv() {
  const m = new Map();
  const clone = (v) => (v === undefined ? v : structuredClone(v));
  return {
    async get(k) { return clone(m.get(k)); },
    async put(k, v) { m.set(k, clone(v)); },
    async del(k) { m.delete(k); },
    async keys(prefix = "") { return [...m.keys()].filter((k) => k.startsWith(prefix)).sort(); },
    _map: m,
  };
}

export async function idbKv(name = "livenperf-companion") {
  const db = await new Promise((res, rej) => {
    const r = indexedDB.open(name, 1);
    r.onupgradeneeded = () => r.result.createObjectStore("kv");
    r.onsuccess = () => res(r.result);
    r.onerror = () => rej(r.error);
  });
  const done = (t) => new Promise((res, rej) => { t.oncomplete = () => res(); t.onerror = t.onabort = () => rej(t.error); });
  const reqv = (r) => new Promise((res, rej) => { r.onsuccess = () => res(r.result); r.onerror = () => rej(r.error); });
  return {
    async get(k) { const t = db.transaction("kv"); return reqv(t.objectStore("kv").get(k)); },
    async put(k, v) { const t = db.transaction("kv", "readwrite"); t.objectStore("kv").put(v, k); await done(t); },
    async del(k) { const t = db.transaction("kv", "readwrite"); t.objectStore("kv").delete(k); await done(t); },
    async keys(prefix = "") {
      const t = db.transaction("kv");
      const all = await reqv(t.objectStore("kv").getAllKeys(prefix ? IDBKeyRange.bound(prefix, prefix + "￿") : undefined));
      return all.map(String).sort();
    },
  };
}

// asks the browser not to clear this site's storage when space runs low (Chrome grants it to installed apps)
export async function keepStorage() {
  try { return navigator.storage && navigator.storage.persist ? await navigator.storage.persist() : false; } catch { return false; }
}
