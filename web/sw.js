const CACHE = "homeplanner-pwa-v38";
const ASSETS = ["./", "./index.html", "./styles.css", "./app.js", "./routine.js", "./mascots.js", "./theme.js", "./store.js", "./data.js", "./central.js", "./ota.js", "./remote.js", "./chat.js", "./pairing.js", "./sync.js",
  "./dom.js", "./lists.js", "./rights.js", "./shopping.js", "./todo.js", "./weather.js", "./weather-detail.js", "./map.js", "./geo.js", "./basemaps.js", "./bins.js", "./contacts.js", "./backup.js", "./dashboard.js", "./moments.js", "./events.js", "./agenda.js", "./screens.js",
  "./vendor/leaflet/leaflet.css", "./vendor/leaflet/leaflet.js",
  "./manifest.webmanifest", "./icons/home-64.png", "./icons/home-192.png", "./icons/home-512.png", "./icons/home-maskable-512.png",
  ...["kids", "friends", "roadtrip"].flatMap((theme) => ["duo-walk", ...["fox", "rabbit"].flatMap((who) => ["content", "bravo", "think", "comfort"].map((mood) => `${who}-${mood}`))].map((name) => `./mascots/${theme}/${name}.webp`))];

self.addEventListener("install", (event) => event.waitUntil(
  caches.open(CACHE).then(async (cache) => {
    await cache.addAll(ASSETS.map((url) => new Request(url, { cache: "reload" })));
    // Poses supplémentaires des mascottes : la liste est dans mascots/poses.json (une pose manquante ne bloque pas l'installation).
    try {
      const poses = await (await fetch("./mascots/poses.json", { cache: "reload" })).json();
      await Promise.all(Object.entries(poses).flatMap(([theme, names]) => names.map((name) => cache.add(new Request(`./mascots/${theme}/${name}.webp`, { cache: "reload" })).catch(() => {}))));
    } catch { /* pas de liste : tant pis */ }
  }).then(() => self.skipWaiting())));
self.addEventListener("activate", (event) => event.waitUntil(
  caches.keys().then((keys) => Promise.all(keys.filter((k) => k.startsWith("homeplanner-") && k !== CACHE).map((k) => caches.delete(k)))).then(() => self.clients.claim())));

// Réseau d'abord (mises à jour immédiates), cache si hors ligne.
self.addEventListener("fetch", (event) => {
  const url = new URL(event.request.url);
  if (event.request.method !== "GET" || url.origin !== self.location.origin) return;
  event.respondWith(fetch(event.request).then((response) => {
    if (response.ok) { const copy = response.clone(); event.waitUntil(caches.open(CACHE).then((c) => c.put(event.request, copy))); }
    return response;
  }).catch(async () => (await caches.match(event.request, { cacheName: CACHE, ignoreSearch: true }))
    || (event.request.mode === "navigate" ? caches.match("./index.html", { cacheName: CACHE }) : Response.error())));
});
