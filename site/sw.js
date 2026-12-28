// The phone page used to be here and kept itself with a service worker. It's in phone/ now, with its own; this one steps aside.
self.addEventListener('install', () => self.skipWaiting());
self.addEventListener('activate', e => e.waitUntil(self.registration.unregister()));
