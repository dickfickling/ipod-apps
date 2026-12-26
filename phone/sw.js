// Keeps a copy of the page so it opens without a connection. With one, the newest version wins.
const NAME = 'ipodapps';
self.addEventListener('install', e => {
  self.skipWaiting();
  e.waitUntil(caches.open(NAME).then(c => c.addAll(['./', 'player.js', 'disk.js', 'assets.js', 'app.webmanifest', 'icon-180.png'])));
});
self.addEventListener('activate', e => e.waitUntil(self.clients.claim()));
self.addEventListener('fetch', e => {
  if (e.request.method !== 'GET' || new URL(e.request.url).origin !== location.origin) return;
  e.respondWith((async () => {
    const c = await caches.open(NAME);
    try {
      const r = await fetch(e.request, { cache: 'no-cache' });
      if (r.ok) e.waitUntil(c.put(e.request, r.clone()));
      return r;
    } catch (err) {
      return await c.match(e.request, { ignoreSearch: true }) || Promise.reject(err);
    }
  })());
});
