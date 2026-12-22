// SPDX-License-Identifier: GPL-3.0-only
// This was SLOOP's offline copy of its installer and editor. Both addresses now lead to LIVEnPERF's (/install/, /editor/), so this
// worker only removes what the old one kept in a browser (its copies, sloop-site-*) and itself. No page registers it any more.
self.addEventListener("install", () => self.skipWaiting());
self.addEventListener("activate", (e) => {
  e.waitUntil((async () => {
    for (const k of await caches.keys()) if (k.startsWith("sloop-site-")) await caches.delete(k);
    await self.registration.unregister();
  })());
});
