// Liaison avec la centrale : adresse, appairage (code ou bouton), appareils connectés et planification de la synchro.
import { syncOnce } from "./sync.js";
import { pair, seenText } from "./pairing.js";
import { canAct, roleText, deviceTitle, sortDevices, isStale, centralDetail } from "./rights.js";
import { DELAYS, MAX_WINDOWS, defaultWindow, canFlip, hasDashboard, screenKey, screenSettings, delayLabel, windowProblem } from "./screens.js";
import { latestFirmware, newerVersion, versionLabel, sendFirmware, startSelfUpdate, waitForVersion, autoUpdates } from "./ota.js";

const $ = (id) => document.getElementById(id);
const read = (k) => { try { return localStorage.getItem(k) || ""; } catch { return ""; } };
const keep = (k, v) => { try { localStorage.setItem(k, v); } catch {} };

let server = read("home.server");
// Jeton propre à cet appareil, remis par la centrale à l'appairage.
let key = read("home.key");
let deviceName = read("home.deviceName") || "Téléphone";
// Identité de cet appareil (donnée par la centrale), gardée pour les moments hors ligne.
let me = (() => { try { return JSON.parse(read("home.me")); } catch { return null; } })();
let requests = 0, joining = "";

async function request(path, body) {
  const url = new URL(server + path);
  const local = ["localhost", "127.0.0.1"].includes(url.hostname);
  // Chrome : autorise l'appel HTTP vers le réseau local depuis une page HTTPS (après accord de l'utilisateur).
  const lan = location.protocol === "https:" && url.protocol === "http:" && !local ? { targetAddressSpace: "local" } : {};
  const headers = { "X-HomePlanner-Key": key, ...(body ? { "Content-Type": "application/json" } : {}) };
  let response;
  try {
    response = await fetch(url, { ...lan, headers, method: body ? "POST" : "GET", body: body && JSON.stringify(body), signal: AbortSignal.timeout(15000) });
  } catch { throw new Error("Centrale injoignable"); }
  if (response.status === 401) throw Object.assign(new Error("Appareil non appairé"), { status: 401 });
  if (response.status === 404) throw Object.assign(new Error("Firmware de la centrale à mettre à jour"), { status: 404 });
  if (!response.ok) throw Object.assign(new Error("Erreur de la centrale (" + response.status + ")"), { status: response.status });
  return response.json();
}

// app : voir syncOnce ; onChange(result) rafraîchit l'écran.
export function initCentral(app, onChange) {
  let running = null, again = false, timer;
  const setMe = (value, waiting, join = "") => {
    const changed = JSON.stringify(value) !== JSON.stringify(me) || waiting !== requests || join !== joining;
    me = value; requests = waiting || 0; joining = join || "";
    keep("home.me", JSON.stringify(me));
    if (changed) app.identityChanged?.();
  };
  const status = (text, ok) => {
    for (const id of ["sync-state", "server-state"]) { $(id).textContent = text; $(id).dataset.ok = ok; }
    $("sync-state").hidden = !server || !key;
  };

  function sync() {
    if (!server || !key) { status("Non configurée", false); return Promise.resolve(); }
    if (running) { again = true; return running; }
    running = (async () => {
      try {
        const result = await syncOnce(app, request);
        if (result.me) setMe(result.me, result.requests, result.join);
        if (result.oldFirmware) status("Courses et contacts non partagés : firmware de la centrale à mettre à jour.", false);
        else if (result.tooBig.length) status("Une liste est trop longue pour la centrale : supprime des éléments.", false);
        else status(result.pending ? "Synchronisation en cours…" : "Synchronisé avec la maison", true);
        onChange(result);
        if (result.pending) again = true;
      } catch (error) {
        again = false;
        app.save();
        if (error.status === 401) { forget(); status("Cet appareil n'est plus appairé avec la centrale : réglages → Connecter. Données enregistrées sur cet appareil.", false); }
        else status(error.message + " · enregistré sur cet appareil", false);
      } finally {
        running = null;
        if (again) { again = false; soon(); }
      }
    })();
    return running;
  }
  function soon() { clearTimeout(timer); timer = setTimeout(sync, 800); }

  function forget() { key = ""; keep("home.key", ""); me = null; keep("home.me", "null"); requests = 0; joining = ""; $("devices").replaceChildren(); app.identityChanged?.(); }

  let attempt = 0;
  // Code saisi (centrale avec écran) ou appui sur le bouton de la centrale.
  function startPairing() {
    const mine = ++attempt, code = $("pairing-key").value.trim().toUpperCase();
    status(code ? "Appairage…" : "Appairage en cours…", false);
    pair(request, {
      name: deviceName, code,
      onWaiting: () => status("Appuie sur le bouton BOOT de la centrale (ou saisis le code affiché sur son écran, puis touche « Connecter »).", false),
      cancelled: () => mine !== attempt,
    }).then((result) => {
      if (!result) return;
      key = result.token; keep("home.key", key); $("pairing-key").value = "";
      status("Appareil appairé. Ferme les réglages pour synchroniser.", true);
      devices();
    }).catch((error) => { if (mine === attempt) status(error.status === 404 ? "Firmware de la centrale à mettre à jour (version 0.10 ou plus)." : error.message, false); });
  }

  const text = (tag, content, className) => Object.assign(document.createElement(tag), { textContent: content, className: className || "" });
  // Réglages de l'écran d'une centrale tactile : enregistrés dès qu'on les change, envoyés à la fermeture des réglages.
  function screenEditor(id, board) {
    const box = text("details", "", "screen-settings");
    box.append(text("summary", "Écran : extinction"));
    const body = text("div", "");
    box.append(body);
    const render = () => {
      const settings = screenSettings(app.config, id);
      const save = () => app.setScreen(id, settings);
      const redraw = () => { save(); render(); };
      const delay = document.createElement("select");
      const choices = DELAYS.includes(settings.delay) ? DELAYS : [...DELAYS, settings.delay].sort((a, b) => a - b);
      delay.append(...choices.map((s) => new Option(delayLabel(s), s, false, s === settings.delay)));
      delay.onchange = () => { settings.delay = Number(delay.value); save(); };
      const delayField = text("label", "", "field");
      delayField.append(text("span", "Délai sans toucher (retour à l'accueil ou à la routine, extinction pendant une plage)"), delay);
      const rows = settings.off.map((w, i) => {
        const row = text("div", "", "row screen-window");
        const problem = text("p", windowProblem(w), "muted warn");
        const time = (field, label) => {
          const input = Object.assign(document.createElement("input"), { type: "time", value: w[field], ariaLabel: label });
          input.onchange = () => { w[field] = input.value; problem.textContent = windowProblem(w); save(); };
          return input;
        };
        const remove = Object.assign(text("button", "✕", "button secondary"), { type: "button", ariaLabel: "Retirer la plage", title: "Retirer la plage", onclick: () => { settings.off.splice(i, 1); redraw(); } });
        row.append(text("span", "de"), time("from", "Début"), text("span", "à"), time("to", "Fin"), remove, problem);
        return row;
      });
      const add = Object.assign(text("button", "+ Ajouter une plage", "button secondary"), { type: "button", onclick: () => { settings.off.push(defaultWindow()); redraw(); } });
      add.hidden = settings.off.length >= MAX_WINDOWS;
      const flip = Object.assign(document.createElement("input"), { type: "checkbox", checked: settings.flip === true });
      flip.onchange = () => { if (flip.checked) settings.flip = true; else delete settings.flip; save(); };
      const flipField = text("label", "", "field");
      flipField.append(flip, text("span", " Écran retourné (rotation de 180°, appliquée à la prochaine synchro)"));
      flipField.hidden = !canFlip(board);
      body.replaceChildren(delayField, flipField,
        text("p", settings.off.length
          ? "Plages d'extinction : l'écran reste éteint, un toucher le rallume. Une routine, un appairage ou une panne passent devant."
          : "Aucune plage : l'écran ne s'éteint jamais tout seul.", "muted"),
        ...rows, add);
    };
    render();
    return box;
  }

  // Liste des appareils connectés : adultes et admins voient tout et traitent les demandes.
  async function devices() {
    const box = $("devices");
    if (!server || !key) { box.replaceChildren(text("p", "Connecte d'abord cet appareil à la centrale (onglet Moi).", "muted")); return; }
    try {
      const answer = await request("/api/v1/devices");
      const self = answer.devices.find((d) => d.self);
      if (self) setMe({ member: self.member, kind: self.kind, ok: self.validated, admin: self.admin }, answer.pending, answer.join);
      const act = async (path, body, sure) => {
        if (sure && !confirm(sure)) return;
        try { await request(path, body); } catch (error) { alert(error.status === 403 ? "Réservé aux adultes validés (ou aux admins pour ce choix)." : error.message); }
        devices(); soon();
      };
      const joinCard = !answer.join ? [] : [(() => {
        const card = text("div", "", "device-card");
        const wrap = text("div", "", "device-buttons");
        const answerJoin = (approve) => act("/api/v1/devices/join", { approve });
        wrap.append(
          Object.assign(text("button", "Valider", "button primary"), { type: "button", onclick: () => answerJoin(true) }),
          Object.assign(text("button", "Refuser", "button secondary"), { type: "button", onclick: () => answerJoin(false) }));
        card.append(text("p", `🖥️ La centrale « ${answer.join} » demande à rejoindre la maison. Tu peux aussi appuyer sur BOOT sur la centrale principale.`), wrap);
        return card;
      })()];
      // Mise à jour : réservée aux admins, proposée quand le site publie un firmware plus récent pour la carte de la centrale.
      const found = {};
      if (me?.admin) {
        const boards = [answer.central?.board, ...answer.devices.filter((d) => d.peer).map((d) => d.board)].filter(Boolean);
        await Promise.all([...new Set(boards)].map(async (board) => { found[board] = await latestFirmware(board); }));
      }
      const upgrade = async (button, base, name, current, latest) => {
        if (!confirm(`Mettre à jour « ${name} » de ${versionLabel(current)} à ${versionLabel(latest.version)} ?\nLa centrale redémarre (environ 30 secondes) et reste injoignable pendant ce temps.`)) return;
        button.disabled = true;
        try {
          // La centrale télécharge elle-même le firmware sur le site ; sinon (firmware d'avant 0.17), on le lui envoie.
          button.textContent = "La centrale télécharge…";
          const self = await startSelfUpdate(base, key);
          if (!self) {
            button.textContent = "Téléchargement…";
            const blob = await (await fetch(latest.url, { cache: "no-store" })).blob();
            if (blob.size < 100000) throw new Error("Firmware illisible sur le site.");
            button.textContent = "Envoi à la centrale…";
            await sendFirmware(base, key, blob);
          }
          button.textContent = "Redémarrage…";
          const back = await waitForVersion(base, latest.version, { timeoutMs: self ? 300000 : 120000 });
          alert(back ? `« ${name} » est à jour (${versionLabel(latest.version)}).` : "La centrale ne répond pas avec la nouvelle version. Attends une minute puis rouvre cet écran ; si elle est revenue à l'ancienne, c'est que la nouvelle n'a pas retrouvé le Wi-Fi (retour automatique).");
        } catch (error) { alert(error.message); }
        devices();
      };
      const updateButton = (info, base, name) => {
        const latest = found[info.board];
        if (!me?.admin || !latest || !info.firmware || !newerVersion(latest.version, info.firmware)) return null;
        const button = text("button", `Mettre à jour → ${versionLabel(latest.version)}`, "button primary");
        return Object.assign(button, { type: "button", onclick: () => upgrade(button, base, name, info.firmware, latest) });
      };
      const primaryRow = !answer.central ? [] : [(() => {
        const row = text("div", "", "row device");
        const label = text("span", "");
        label.append(text("strong", "🖥️ Centrale principale"), text("span", ` · ${centralDetail(answer.central)}`, "muted"));
        row.append(label);
        const button = updateButton(answer.central, server, "Centrale principale");
        const screen = hasDashboard(answer.central.board) ? screenEditor(screenKey(null), answer.central.board) : null;
        if (!button && !screen) return row;
        const card = text("div", "", "device-card"), wrap = text("div", "", "device-buttons");
        card.append(row);
        if (button) { wrap.append(button); card.append(wrap); }
        if (screen) card.append(screen);
        return card;
      })()];
      // Réglage de la maison, réservé aux admins : chaque centrale s'installe seule entre 3 h et 4 h 30.
      const autoRow = !me?.admin || !answer.central ? [] : [(() => {
        const field = text("label", "", "inline");
        const check = Object.assign(document.createElement("input"), { type: "checkbox", checked: autoUpdates(app.config) });
        check.onchange = () => app.setAutoUpdates(check.checked);
        field.append(check, text("span", "Mises à jour automatiques la nuit (entre 3 h et 4 h 30 ; retour à l'ancienne version si la nouvelle ne retrouve pas le Wi-Fi)"));
        return field;
      })()];
      box.replaceChildren(...joinCard, ...primaryRow, ...autoRow, ...sortDevices(answer.devices).map((d) => {
        const row = text("div", "", "row device");
        const label = text("span", "");
        label.append(text("strong", deviceTitle(d, app.config)),
          text("span", ` · ${roleText(d)}${d.self ? " · cet appareil" : ""}${d.peer && centralDetail(d) ? ` · ${centralDetail(d)}` : ""} · ${isStale(d) ? "⚠️ " : ""}${seenText(d.seen_s_ago)}${isStale(d) ? " (retirée de la liste après 2 semaines)" : ""}`, isStale(d) ? "muted warn" : "muted"));
        label.style.flex = "1";
        const make = (title, onclick, kind = "secondary") => Object.assign(text("button", title, "button " + kind), { type: "button", onclick });
        const buttons = [];
        if (d.kind && !d.validated && !d.admin) {
          buttons.push(make("Valider", () => act("/api/v1/devices/validate", { id: d.id, approve: true }), "primary"));
          buttons.push(make("Refuser", () => act("/api/v1/devices/validate", { id: d.id, approve: false }, `Refuser « ${deviceTitle(d, app.config)} » ? L'appareil sera déconnecté.`)));
        } else if (me?.admin && d.validated && !d.self && !d.peer) {
          buttons.push(make(d.admin ? "Retirer admin" : "Nommer admin", () => act("/api/v1/devices/admin", { id: d.id, admin: !d.admin })));
        }
        const upgradeButton = d.peer && d.ip ? updateButton(d, `http://${d.ip}`, deviceTitle(d, app.config)) : null;
        if (upgradeButton) buttons.push(upgradeButton);
        buttons.push(make("Déconnecter", async () => {
          if (!confirm(d.self ? "Déconnecter cet appareil de la centrale ? Il faudra l'appairer de nouveau." : `Déconnecter « ${deviceTitle(d, app.config)} » ? Il faudra l'appairer de nouveau.`)) return;
          try {
            await request("/api/v1/devices/revoke", { id: d.id });
            if (d.self) { forget(); status("Cet appareil est déconnecté de la centrale.", false); } else devices();
          } catch (error) { alert(error.status === 403 ? "Tu n'as pas le droit de déconnecter cet appareil." : error.message); }
        }));
        const wrap = text("div", "", "device-buttons");
        wrap.append(...buttons);
        row.append(label);
        const card = text("div", "", "device-card");
        card.append(row, wrap);
        if (d.peer && hasDashboard(d.board)) card.append(screenEditor(screenKey(d), d.board));
        return card;
      }));
    } catch (error) {
      box.replaceChildren(text("p", error.status === 401 ? "Cet appareil n'est plus appairé avec la centrale." : error.message, "muted"));
      if (error.status === 401) { forget(); status("Cet appareil n'est plus appairé avec la centrale : touche « Connecter ».", false); }
    }
  }

  // « Qui je suis » : choisir un membre du foyer (un adulte ou un admin doit ensuite valider).
  async function identify(member, kind) {
    await request("/api/v1/devices/identify", { member, kind });
    await sync();
    devices();
  }

  // Téléphone de l'admin perdu : appui sur BOOT de la centrale, cet appareil devient admin.
  async function recover() {
    const previous = me;
    let oldId = "";
    try { oldId = (await request("/api/v1/devices")).devices.find((d) => d.self)?.id || ""; } catch { /* pas encore appairé */ }
    status("Appuie sur le bouton BOOT de la centrale pour devenir admin…", false);
    const result = await pair(request, { name: deviceName, admin: true });
    key = result.token; keep("home.key", key);
    if (oldId) { try { await request("/api/v1/devices/revoke", { id: oldId }); } catch { /* l'ancien appareil reste dans la liste */ } }
    if (previous?.member) { try { await request("/api/v1/devices/identify", { member: previous.member, kind: previous.kind }); } catch { /* à rechoisir */ } }
    status("Cet appareil est maintenant admin.", true);
    await sync(); devices();
  }

  $("server-url").value = server;
  $("device-name").value = deviceName;
  $("save-server").addEventListener("click", () => {
    let value = $("server-url").value.trim().replace(/\/+$/, "");
    if (value && !/^https?:\/\//i.test(value)) value = "http://" + value;
    try { if (value) new URL(value); } catch { status("Adresse invalide", false); return; }
    server = value; $("server-url").value = value;
    deviceName = $("device-name").value.trim().slice(0, 24) || "Téléphone"; $("device-name").value = deviceName;
    keep("home.server", server); keep("home.deviceName", deviceName);
    if (!server) { status("Non configurée", false); return; }
    // Un code saisi, ou pas encore appairé : on (re)lance l'appairage.
    if (!key || $("pairing-key").value.trim()) { startPairing(); return; }
    status("Connexion…", false);
    // Depuis les réglages, on ne remplace pas la saisie en cours : synchro à la fermeture.
    request("/api/v1/sync/snapshot").then(() => { status("Connexion réussie. Ferme les réglages pour synchroniser.", true); devices(); sync(); })
      .catch((error) => { if (error.status === 401) { forget(); startPairing(); } else status(error.message, false); });
  });
  window.addEventListener("online", soon);
  status(server && key ? "Connexion à la maison…" : "Non configurée", false);
  return {
    sync, soon, devices, identify, recover,
    me: () => me, requests: () => requests, joining: () => joining, paired: () => !!(server && key),
    can: () => canAct(!!(server && key), me),
    isAdmin: () => !!me?.admin,
  };
}
