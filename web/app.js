import { dateKey, suggestRoutine, routinesPaused, evaluate, formatDuration, gauge, goKey, isDone, mark, stepTime, shiftStep, resolve, calmLabel } from "./routine.js";
import { pickLine, SPARE_IDEAS } from "./mascots.js";
import { loadConfig, saveConfig, loadProgress, saveProgress, loadMeta, saveMeta } from "./store.js";
import { defaultConfig } from "./data.js";
import { initCentral } from "./central.js";
import { stable } from "./sync.js";
import { loadLists, saveLists } from "./store.js";
import { choices, needsIdentity, personOf } from "./rights.js";
import { initShopping } from "./shopping.js";
import { initTodo } from "./todo.js";
import { initChat } from "./chat.js";
import { initWeather } from "./weather.js";
import { initMap } from "./map.js";
import { initContacts } from "./contacts.js";
import { initBins } from "./bins.js";
import { makeBackup, readBackup, restore, backupName, MAX_FILE } from "./backup.js";
import { initDashboard } from "./dashboard.js";
import { initAgenda } from "./agenda.js";
import { localDate, persons, PALETTE, EVENT_LISTS } from "./events.js";
import { activeMembers } from "./moments.js";
import { $, el } from "./dom.js";
import { withScreen } from "./screens.js";
import { withAutoUpdates } from "./ota.js";
import { THEMES, PALETTES, applyTheme, applyPalette, loadTheme, loadPalette, currentTheme, currentPalette, mascotUrl, setMascot } from "./theme.js";

applyTheme(loadTheme());
applyPalette(loadPalette());

const uid = () => Math.random().toString(36).slice(2, 10);
const DAYS = ["Di", "Lu", "Ma", "Me", "Je", "Ve", "Sa"];

let config = loadConfig();
let today = dateKey(new Date());
let progress = loadProgress(today);
let memberId = config.members[0].id;
let manualRoutine = null;
let reaction = null; // réaction temporaire à une case cochée / décochée
let lineSeed = new Date().getDate();
let lastState = "";
const meta = loadMeta();
const lists = loadLists();
let view = "dashboard";

const routine = () => config.routines.find((r) => r.id === manualRoutine) || suggestRoutine(config, new Date());
const member = () => config.members.find((m) => m.id === memberId) || config.members[0];
function doneMap() {
  const key = `${member().id}/${routine().id}`;
  return (progress.done[key] ||= {});
}

const STATUS = {
  early: ["good", "En avance"], ontime: ["good", "Dans les temps"], tight: ["warn", "C'est juste"],
  late: ["late", "Un peu de retard"], passed: ["late", "Heure dépassée"], done: ["good", "Terminé !"], empty: ["warn", "Aucune étape"],
};

// Parties « vivantes », rafraîchies chaque seconde : heure, jauge et minuteur d'étape.
const hour = (time) => time.replace(":", " h ");
function renderTiming(r, info) {
  const [kind, label] = STATUS[info.state];
  $("clock").dataset.kind = kind;
  $("status-label").textContent = label;
  $("deadline-label").textContent = `${info.target.label} à ${hour(info.target.time)}`;
  $("countdown").textContent = calmLabel(info);

  const g = gauge(info.slack);
  $("gauge").hidden = info.state === "empty";
  $("gauge").dataset.tone = g.tone;
  $("gauge-needle").style.left = `${g.position}%`;
  const trend = !info.losing ? "" : info.slack >= 0 ? " · ⏳ l'avance fond" : " · ⏳ le retard grandit";
  $("gauge-label").textContent = (info.state === "done" ? "Fini : " : "") + g.label + trend;

  const { step, started, elapsed, free, available, waiting, wait } = info.timer;
  $("timer").hidden = !step || (info.state === "done" && !free);
  if ($("timer").hidden) return;
  const left = free ? available : waiting ? wait : step.minutes - elapsed;
  const running = started && !free;
  $("timer").dataset.over = String(running && left < 0);
  $("timer-title").textContent = `${step.icon} ${step.label}`;
  $("timer-bar").style.width = `${running && step.minutes ? Math.max(0, (100 * left) / step.minutes) : 100}%`;
  $("timer-go").hidden = free || started;
  $("timer-go").textContent = waiting ? "▶ On commence maintenant" : "▶ C'est parti";
  $("timer-hint").textContent = free
    ? (available >= 1 ? `Temps libre jusqu'à « ${info.target.label} » (${hour(info.target.time)}).` : "C'est l'heure : on passe à la suite !")
    : waiting ? `Prévu à ${hour(info.target.time)}.`
    : !started ? "Touche « C'est parti » quand tu commences."
    : left < 0 ? "Le temps prévu est passé : on termine tranquillement, puis on coche." : "Coche l'étape quand c'est fini.";
}
// Heure fixe du jour (le repas) : les parents peuvent la décaler.
function renderAnchor(r, done) {
  const s = resolve(r).steps.find((x) => x.at && !isDone(done, x.id));
  $("anchor").hidden = !s;
  if (!s) return;
  $("anchor-label").textContent = `${s.icon} ${s.label} : ${hour(stepTime(s, done))}`;
  for (const button of $("anchor").querySelectorAll("button")) button.onclick = () => {
    if (!adult()) return;
    shiftStep(s, doneMap(), Number(button.dataset.shift), new Date());
    saveProgress(progress); central.soon(); render();
  };
}
// Demandes d'identité à valider : prévenir les adultes sur l'accueil et la routine.
function renderRequests() {
  const joining = central.joining(), waiting = central.requests();
  $("request-notice").hidden = !((waiting > 0 || joining) && central.can() && (view === "home" || view === "dashboard"));
  $("request-notice-text").textContent = joining ? `La centrale « ${joining} » demande à rejoindre la maison.`
    : waiting > 1 ? `${waiting} appareils attendent ta validation.` : "Un appareil attend ta validation.";
}
let shownState = "";
function tickTiming() {
  if (document.hidden || view !== "home") return;
  const r = routine(), info = evaluate(r, doneMap(), new Date());
  if (dateKey(new Date()) !== today || `${info.state}/${info.next?.id}/${info.target.time}` !== shownState) render();
  else renderTiming(r, info);
}

// « C'est parti » ou « je fais celle-là » : démarre le minuteur de cette étape.
function focusStep(s) {
  const done = doneMap();
  done[goKey(s.id)] = mark(done[goKey(s.id)], true);
  if (!saveProgress(progress)) $("speech").textContent = "Impossible d'enregistrer sur cet appareil.";
  reaction = null;
  central.soon();
  navigator.vibrate?.(30);
  render();
}

function render() {
  const now = new Date();
  if (dateKey(now) !== today) { today = dateKey(now); progress = loadProgress(today); manualRoutine = null; reaction = null; }
  const r = routine();
  const done = doneMap();
  const info = evaluate(r, done, now);
  shownState = `${info.state}/${info.next?.id}/${info.target.time}`;

  $("members").replaceChildren(...config.members.map((m) => el("button", {
    className: "chip" + (m.id === member().id ? " active" : ""), textContent: m.name, type: "button",
    onclick: () => { memberId = m.id; reaction = null; render(); },
  })));
  $("members").hidden = config.members.length < 2;
  $("routine-select").replaceChildren(...config.routines.map((x) => el("option", { value: x.id, textContent: `${x.icon} ${x.name}`, selected: x.id === r.id })));

  const paused = routinesPaused(config, now);
  $("home").classList.toggle("paused", paused);
  $("pause-banner").hidden = !paused;
  if (paused) $("pause-note").textContent = config.pauseUntil ? `Jusqu'au ${new Date(`${config.pauseUntil}T12:00`).toLocaleDateString("fr-FR", { weekday: "long", day: "numeric", month: "long" })} inclus.` : "Jusqu'à ce que tu les reprennes.";
  renderTiming(r, info);
  const doneButton = $("step-done");
  doneButton.hidden = !info.next || info.state === "done";
  if (!doneButton.hidden) {
    doneButton.textContent = `✓ Fait : ${info.next.icon} ${info.next.label}`;
    doneButton.onclick = () => toggle(info.next);
  }
  renderAnchor(r, done);
  renderRequests();
  $("progress-bar").style.width = info.total ? `${(100 * info.doneCount) / info.total}%` : "0";
  $("progress-text").textContent = `${info.doneCount} / ${info.total}`;

  let situation = info.state;
  if (info.doneCount === 0 && (situation === "early" || situation === "ontime")) situation = "welcome";
  if (reaction && info.state !== "done") situation = reaction.type;
  if (situation !== lastState) { lastState = situation; lineSeed++; }
  const line = pickLine(situation, { name: member().name, next: info.next?.label.toLowerCase(), step: reaction?.label }, lineSeed, info.next?.id);
  setMascot($("mascot"), line.image, line.fallback);
  $("mascot").alt = line.who === "fox" ? "Le renard" : "Le lapin";
  $("speech").textContent = line.text;
  $("duo").hidden = info.state !== "done";

  // Temps libre : seulement le matin, et sans écran.
  const spare = r.period !== "evening" && info.state === "early" && info.doneCount > 0 && info.slack >= 15 && info.left <= 120;
  $("spare").hidden = !spare;
  if (spare) $("spare").textContent = `Tu as environ ${formatDuration(info.slack)} de marge : tu pourrais ${SPARE_IDEAS[now.getDate() % SPARE_IDEAS.length]}`;

  $("steps").replaceChildren(...resolve(r).steps.map((s) => {
    const checked = isDone(done, s.id);
    const button = el("button", { type: "button", className: "step" + (checked ? " done" : "") + (info.next?.id === s.id ? " next" : "") },
      el("span", { className: "step-icon", textContent: s.icon }),
      el("span", { className: "step-text" },
        el("strong", { textContent: s.label }),
        el("small", { textContent: s.free
          ? `temps libre${info.next?.id === s.id ? ` · environ ${formatDuration(info.timer.available)}` : ""}`
          : `${s.at ? `à ${hour(stepTime(s, done))} · ` : ""}${s.minutes} min${s.optional ? " · facultatif" : ""}` })),
      el("span", { className: "check", textContent: checked ? "✓" : "" }));
    button.setAttribute("aria-pressed", String(checked));
    button.onclick = () => toggle(s);
    const play = !checked && info.next?.id !== s.id
      ? el("button", { type: "button", className: "play", textContent: "▶", ariaLabel: `Je fais « ${s.label} » maintenant`, onclick: () => focusStep(s) })
      : null;
    return el("li", {}, button, play);
  }));
}

let reactionTimer;
function toggle(s) {
  const done = doneMap();
  const checked = !isDone(done, s.id);
  done[s.id] = mark(done[s.id], checked);
  if (!saveProgress(progress)) $("speech").textContent = "Impossible d'enregistrer sur cet appareil.";
  reaction = { type: checked ? "checked" : "unchecked", label: s.label };
  central.soon();
  lineSeed++;
  navigator.vibrate?.(30);
  $("mascot").classList.remove("pop"); void $("mascot").offsetWidth; $("mascot").classList.add("pop");
  clearTimeout(reactionTimer);
  reactionTimer = setTimeout(() => { reaction = null; render(); }, 4000);
  render();
  if (!$("duo").hidden) window.scrollTo({ top: 0, behavior: "smooth" });
}

// ---------- Réglages ----------
let draft;
function field(label, input) { return el("label", { className: "field" }, el("span", { textContent: label }), input); }
function input(type, value, onchange, extra = {}) {
  const node = el("input", { type, value, ...extra });
  node.oninput = () => onchange(node.value);
  return node;
}
const small = (text, onclick, title) => el("button", { type: "button", className: "mini", textContent: text, onclick, title, ariaLabel: title });

// Poignée de glisser-déposer : on déplace les autres blocs autour de celui qu'on tient.
function handle(r) {
  const grip = el("button", { type: "button", className: "grip", textContent: "⠿", ariaLabel: "Glisser pour déplacer" });
  grip.onpointerdown = (down) => {
    down.preventDefault();
    const block = grip.closest(".step-edit"), parent = block.parentNode;
    const blocks = () => [...parent.querySelectorAll(":scope > .step-edit")];
    const before = blocks();
    block.classList.add("dragging");
    const onMove = (e) => {
      for (const other of blocks()) {
        if (other === block) continue;
        const box = other.getBoundingClientRect(), middle = box.top + box.height / 2;
        const above = !!(block.compareDocumentPosition(other) & Node.DOCUMENT_POSITION_PRECEDING);
        if (above && e.clientY < middle) { parent.insertBefore(block, other); break; }
        if (!above && e.clientY > middle) parent.insertBefore(other, block);
      }
      if (e.clientY < 70) window.scrollBy(0, -14); else if (e.clientY > innerHeight - 70) window.scrollBy(0, 14);
    };
    const onUp = () => {
      removeEventListener("pointermove", onMove); removeEventListener("pointerup", onUp); removeEventListener("pointercancel", onUp);
      r.steps = blocks().map((b) => r.steps[before.indexOf(b)]);
      renderSettings();
    };
    addEventListener("pointermove", onMove); addEventListener("pointerup", onUp); addEventListener("pointercancel", onUp);
  };
  return grip;
}
// Une personne : prénom, couleur parmi la palette, retrait.
function personRow(p, color, onremove) {
  const swatches = el("div", { className: "swatches" }, ...PALETTE.map((c, i) => {
    const swatch = el("button", { type: "button", className: "swatch", ariaLabel: `Couleur ${i + 1}`, onclick: () => { p.color = c; renderSettings(); } });
    swatch.style.background = c;
    swatch.setAttribute("aria-pressed", String(c === color));
    return swatch;
  }));
  return el("div", { className: "person" }, el("div", { className: "row" },
    input("text", p.name, (v) => (p.name = v), { maxLength: 20, ariaLabel: "Prénom" }),
    small("✕", onremove, "Retirer")), swatches,
    el("label", { className: "birth" }, el("span", { textContent: "🎂 Anniversaire" }),
      input("date", p.birth || "", (v) => { if (v) p.birth = v; else delete p.birth; }, { ariaLabel: "Date de naissance", max: localDate(new Date()) })));
}
function renderPeople() {
  const colors = new Map(persons(draft).map((p) => [p.id, p.color]));
  $("member-list").replaceChildren(...draft.members.map((m, i) => personRow(m, colors.get(m.id),
    () => { if (draft.members.length > 1) { draft.members.splice(i, 1); renderSettings(); } })));
  $("adult-list").replaceChildren(...(draft.adults || []).map((a, i) => personRow(a, colors.get(a.id),
    () => { draft.adults.splice(i, 1); renderSettings(); })));
}
function renderSettings() {
  renderPeople();
  $("holidays").checked = draft.holidays;
  $("pause").checked = Boolean(draft.pause);
  $("pause-until-row").hidden = !draft.pause;
  $("pause-until").value = draft.pauseUntil || "";
  const open = new Set([...$("routine-list").querySelectorAll("details[open]")].map((d) => d.dataset.id));
  $("routine-list").replaceChildren(...draft.routines.map((r) => {
    const days = el("div", { className: "days" }, ...DAYS.map((name, day) => {
      const box = el("input", { type: "checkbox", checked: r.days.includes(day) });
      box.onchange = () => {
        // Un jour n'appartient qu'à une routine par période.
        if (box.checked) draft.routines.filter((x) => x.period === r.period).forEach((x) => (x.days = x.days.filter((d) => d !== day)));
        r.days = r.days.filter((d) => d !== day);
        if (box.checked) r.days.push(day);
        renderSettings();
      };
      return el("label", {}, box, el("span", { textContent: name }));
    }));
    const move = (from, to) => { if (to < 0 || to >= r.steps.length) return; r.steps.splice(to, 0, ...r.steps.splice(from, 1)); renderSettings(); };
    const kinds = (s) => {
      const select = el("select", { ariaLabel: "Type d'étape" }, ...[["normal", "Durée"], ["fixed", "Heure fixe"], ["free", "Temps libre"]]
        .map(([value, textContent]) => el("option", { value, textContent, selected: value === (s.free ? "free" : s.at !== undefined ? "fixed" : "normal") })));
      select.onchange = () => {
        delete s.at; delete s.free;
        if (select.value === "fixed") { s.at = r.period === "evening" ? "19:00" : r.deadline; s.optional = false; }
        if (select.value === "free") { s.free = true; s.optional = false; s.minutes = 0; }
        else if (!s.minutes) s.minutes = 5;
        renderSettings();
      };
      return select;
    };
    const steps = r.steps.map((s, i) => el("div", { className: "step-edit" },
      el("div", { className: "row" },
        handle(r),
        input("text", s.icon, (v) => (s.icon = v), { className: "icon-input", maxLength: 8, ariaLabel: "Emoji" }),
        input("text", s.label, (v) => (s.label = v), { maxLength: 40, ariaLabel: "Nom de l'étape" })),
      el("div", { className: "row" }, kinds(s),
        s.at !== undefined ? input("time", s.at, (v) => { if (v) s.at = v; }, { ariaLabel: "Heure prévue" }) : null,
        s.free ? el("span", { className: "muted", textContent: "dure ce qui reste" })
          : input("number", s.minutes, (v) => (s.minutes = Math.min(180, Math.max(0, Math.round(Number(v) || 0)))), { min: 0, max: 180, className: "minutes", ariaLabel: "Durée en minutes" }),
        s.free ? null : el("span", { textContent: "min" })),
      el("div", { className: "row" },
        s.free || s.at !== undefined ? null : el("label", { className: "inline" }, Object.assign(el("input", { type: "checkbox", checked: !!s.final }), { onchange: (e) => (s.final = e.target.checked) }), "dernière ligne droite"),
        s.free || s.at !== undefined ? null : el("label", { className: "inline" }, Object.assign(el("input", { type: "checkbox", checked: s.optional }), { onchange: (e) => (s.optional = e.target.checked) }), "facultatif"),
        small("↑", () => move(i, i - 1), "Monter"),
        small("↓", () => move(i, i + 1), "Descendre"),
        small("✕", () => { r.steps.splice(i, 1); renderSettings(); }, "Supprimer"))));
    const details = el("details", { open: open.has(r.id) },
      el("summary", { textContent: `${r.icon} ${r.name}` }),
      field(`${r.deadlineLabel} à`, input("time", r.deadline, (v) => { if (v) r.deadline = v; })),
      r.period === "any" ? el("p", { className: "muted", textContent: "Utilisée le matin quand le mode vacances est activé." }) : days,
      ...steps,
      el("button", { type: "button", className: "button secondary", textContent: "+ Ajouter une étape",
        onclick: () => { r.steps.push({ id: uid(), icon: "⭐", label: "Nouvelle étape", minutes: 5, optional: false }); renderSettings(); } }));
    details.dataset.id = r.id;
    return details;
  }));
}

const VIEWS = ["dashboard", "agenda", "home", "shopping", "todo", "messages", "weather", "map-view", "contacts", "bins", "settings"];
function show(name) {
  view = name;
  binsView?.close();
  agendaView?.close();
  if (name !== "messages") chat?.close();
  if (name === "agenda") agendaView.open();
  for (const id of VIEWS) $(id).hidden = id !== name;
  for (const tab of document.querySelectorAll("[data-view]")) tab.setAttribute("aria-current", String(tab.dataset.view === name));
  $("tabs").hidden = name === "settings";
  window.scrollTo(0, 0);
  renderRequests();
  renderView();
}
// Pendant une routine on l'affiche, sinon l'accueil. On ne bascule qu'au changement de situation,
// pour ne pas contrarier une navigation à la main.
const running = () => activeMembers(config, progress.date === dateKey(new Date()) ? progress : { done: {} }, new Date());
let wasRunning = false;
function showMoment() {
  const ids = running();
  wasRunning = ids.length > 0;
  if (wasRunning && !ids.includes(member().id)) memberId = ids[0];
  if (wasRunning) manualRoutine = null;
  show(wasRunning ? "home" : "dashboard");
}
function followMoment() {
  if ((view === "home" || view === "dashboard") && running().length > 0 !== wasRunning) showMoment();
}
function renderView() {
  if (view === "dashboard") { renderDashboard(); weather.refresh(); }
  else if (view === "home") { render(); binsView.renderHome(); weather.render(); weather.refresh(); }
  else if (view === "bins") binsView.render();
  else if (view === "agenda") agendaView.render();
  else if (view === "weather") { weather.render(); weather.refresh(); }
  else if (view === "shopping") renderShopping();
  else if (view === "todo") renderTodo();
  else if (view === "messages") { chat.render(); chat.sync(true); }
  else if (view === "map-view") renderMap();
  else if (view === "contacts") renderContacts();
}
function saveAll() { saveConfig(config); saveProgress(progress); saveMeta(meta); saveLists(lists); }

// Droits d'adulte : admin ou adulte validé par la centrale (téléphone seul : tout est permis).
function adult() {
  if (central.can()) return true;
  alert("Réservé aux adultes validés. Choisis qui tu es dans Réglages → Moi ; un adulte devra confirmer.");
  return false;
}
const shared = {
  get config() { return config; },
  lists,
  adult,
  changed() { if (!saveLists(lists)) alert("Impossible d'enregistrer sur cet appareil."); central.soon(); },
  configChanged() { meta.dirty = true; saveAll(); central.soon(); },
};
const weather = initWeather(shared);
const renderShopping = initShopping(shared);
const renderTodo = initTodo(shared);
const renderMap = initMap(shared);
const renderContacts = initContacts(shared);
const binsView = initBins(shared);
const agendaView = initAgenda(shared);
const renderDashboard = initDashboard(shared, { weather, bins: binsView, agenda: agendaView, open: (name) => show(name) });
shared.weatherChanged = () => { if (view === "dashboard") renderDashboard(); };
const central = initCentral({
  get config() { return config; },
  set config(value) { config = value; },
  get progress() { return progress; },
  lists,
  meta,
  adult,
  // Réglage d'écran d'une centrale : dans la configuration, et dans le brouillon des réglages ouverts.
  setScreen(key, settings) {
    if (!adult()) return;
    const value = structuredClone(settings);
    config = withScreen(config, key, value);
    if (draft) draft = withScreen(draft, key, value);
    meta.dirty = true;
    saveAll();
    central.soon();
  },
  setAutoUpdates(on) {
    if (!adult()) return;
    config = withAutoUpdates(config, on);
    if (draft) draft = withAutoUpdates(draft, on);
    meta.dirty = true;
    saveAll();
    central.soon();
  },
  canApplyConfig: () => $("settings").hidden,
  identityChanged: () => onIdentity(),
  save: saveAll,
}, (result) => {
  if (result.replacedLocalConfig) alert("Les réglages avaient aussi changé sur un autre appareil : ceux de la maison ont été repris.");
  if (result.configChanged || result.progressChanged || result.listsChanged) { followMoment(); renderView(); }
});
// Messagerie : la pastille de l'onglet montre les messages non lus.
const chat = initChat({ central, config: () => config, visible: () => view === "messages" && !document.hidden }, (n) => {
  $("chat-tab-badge").hidden = !n;
  $("chat-tab-badge").textContent = n > 9 ? "9+" : String(n);
});
// ---------- Qui je suis, et réglages par onglets ----------
let pane = "me", whoSkipped = false;
function showPane(name) {
  pane = name;
  for (const b of $("settings-tabs").children) b.setAttribute("aria-pressed", String(b.dataset.pane === name));
  for (const panel of document.querySelectorAll("#settings [data-pane].panel")) panel.hidden = panel.dataset.pane !== name;
  document.querySelector("#settings .save-bar").classList.toggle("only-close", name !== "home" && name !== "routines");
  if (name === "devices") central.devices();
}
// Apparence de cet appareil : mascottes et couleurs, deux choix séparés, appliqués tout de suite (sans « Enregistrer »).
function renderThemes() {
  $("theme-list").replaceChildren(...Object.entries(THEMES).map(([id, t]) => {
    const b = el("button", { type: "button", className: "theme-card" },
      el("img", { src: mascotUrl("fox-content", id), alt: "", width: 72, height: 72 }),
      el("strong", { textContent: t.label }), el("small", { textContent: t.hint }));
    b.setAttribute("aria-pressed", String(id === currentTheme()));
    b.onclick = () => { applyTheme(id, { save: true }); renderThemes(); };
    return b;
  }));
  $("palette-list").replaceChildren(...Object.entries(PALETTES).map(([id, p]) => {
    const b = el("button", { type: "button", className: "palette-chip" },
      el("span", { className: "palette-dot" }), el("span", { textContent: p.label }));
    b.setAttribute("aria-pressed", String(id === currentPalette()));
    b.style.setProperty("--dot", p.dot);
    b.onclick = () => { applyPalette(id, { save: true }); renderThemes(); };
    return b;
  }));
}
function renderMe() {
  const me = central.me(), person = me && personOf(config, me.member), paired = central.paired();
  const line = (text, className = "") => el("p", { className, textContent: text });
  $("me-card").replaceChildren(...(!paired
    ? [line("Cet appareil n'est pas relié à une centrale : tout est permis. Relie-le plus bas pour partager avec la famille.", "muted")]
    : !me ? [line("Connexion à la centrale…", "muted")]
    : [line(person ? `Je suis ${person.name}` : "Je n'ai pas encore choisi qui je suis", "me-name"),
       line(me.admin ? "Admin de la maison" : !person ? "Sans droits particuliers" : !me.ok ? "En attente de validation par un adulte" : me.kind === 2 ? "Adulte" : "Enfant", "muted")]));
  $("me-change").hidden = !paired || !me;
  // Sections réservées aux adultes : cachées tant qu'on n'en est pas un.
  const allowed = central.can();
  for (const b of $("settings-tabs").querySelectorAll("[data-adult]")) b.hidden = !allowed;
  if (!allowed && pane !== "me" && pane !== "more") showPane("me");
}
function renderWho() {
  const me = central.me(), list = choices(config);
  const open = central.paired() && !!me && needsIdentity(config, me) && !whoSkipped;
  $("who").hidden = !open;
  if (!open) return;
  $("who-empty").hidden = list.length > 0;
  $("who-settings").hidden = !me.admin;
  $("who-list").replaceChildren(...list.map((p) => {
    const b = el("button", { type: "button", className: "button secondary who-choice", textContent: `${p.name || "Sans prénom"}${p.kind === 2 ? " · adulte" : ""}` });
    if (p.color) b.style.background = p.color;
    b.onclick = async () => {
      b.disabled = true;
      try { await central.identify(p.id, p.kind); if (p.kind === 1) { memberId = p.id; reaction = null; } onIdentity(); renderView(); }
      catch { alert("Impossible de joindre la centrale : réessaie."); b.disabled = false; }
    };
    return b;
  }));
}
function onIdentity() { renderMe(); renderWho(); renderRequests(); }
$("who-later").onclick = () => { whoSkipped = true; renderWho(); };
$("who-settings").onclick = () => { whoSkipped = true; renderWho(); openSettings("home"); };
$("me-change").onclick = () => { whoSkipped = false; renderWho(); };
$("request-open").onclick = () => openSettings("devices");
for (const b of $("settings-tabs").children) b.onclick = () => showPane(b.dataset.pane);
$("recover-admin").onclick = async () => {
  if (!central.paired() && !$("server-url").value.trim()) { alert("Saisis d'abord l'adresse de la centrale."); return; }
  try { await central.recover(); } catch (error) { alert(error.message); }
};
function openSettings(name = "me") {
  draft = structuredClone(config);
  delete draft.pin; delete draft.pins; delete draft.pinReset;
  renderSettings(); renderMe(); renderThemes(); show("settings"); showPane(central.can() ? name : "me");
}
$("open-settings").onclick = () => openSettings();
for (const tab of document.querySelectorAll("[data-view]")) tab.onclick = () => show(tab.dataset.view);
$("weather-chip").onclick = () => show("weather");
$("bins-dates").onclick = () => show("bins");
$("cancel-settings").onclick = () => { showMoment(); central.sync(); };
$("add-member").onclick = () => { draft.members.push({ id: uid(), name: "" }); renderSettings(); };
$("add-adult").onclick = () => { (draft.adults ||= []).push({ id: uid(), name: "" }); renderSettings(); };
$("holidays").onchange = (e) => (draft.holidays = e.target.checked);
$("pause").onchange = (e) => { draft.pause = e.target.checked; if (!draft.pause) draft.pauseUntil = ""; renderSettings(); };
$("pause-until").onchange = (e) => (draft.pauseUntil = e.target.value);
$("reset-config").onclick = () => { if (confirm("Revenir aux routines par défaut ?")) { draft = { ...defaultConfig(), adults: draft.adults, screens: draft.screens, updates: draft.updates, pause: draft.pause, pauseUntil: draft.pauseUntil }; renderSettings(); } };
$("save-settings").onclick = () => {
  if (!adult()) return;
  draft.members.forEach((m, i) => (m.name = m.name.trim() || `Enfant ${i + 1}`));
  draft.adults?.forEach((a, i) => (a.name = a.name.trim() || `Adulte ${i + 1}`));
  draft.routines.forEach((r) => r.steps.forEach((s) => (s.label = s.label.trim() || "Étape")));
  if (stable(draft) !== stable(config)) meta.dirty = true;
  saveMeta(meta);
  config = draft; manualRoutine = null; reaction = null;
  if (!saveConfig(config)) { alert("Impossible d'enregistrer sur cet appareil."); return; }
  showMoment(); central.sync();
};
$("pause-resume").onclick = () => {
  if (!adult()) return;
  const next = { ...config, pause: false, pauseUntil: "" };
  meta.dirty = true; saveMeta(meta);
  config = next; manualRoutine = null; reaction = null;
  if (!saveConfig(config)) { alert("Impossible d'enregistrer sur cet appareil."); return; }
  render(); central.sync();
};
$("backup-export").onclick = () => {
  const url = URL.createObjectURL(new Blob([JSON.stringify(makeBackup(config, lists), null, 1)], { type: "application/json" }));
  el("a", { href: url, download: backupName(dateKey(new Date())) }).click();
  setTimeout(() => URL.revokeObjectURL(url), 60000);
};
$("backup-import").onclick = () => { if (adult()) $("backup-file").click(); };
$("backup-file").onchange = async (e) => {
  const file = e.target.files[0];
  e.target.value = "";
  if (!file) return;
  let backup;
  try {
    if (file.size > MAX_FILE) throw new Error("Ce fichier n'est pas une sauvegarde Home.");
    backup = readBackup(await file.text());
  } catch (error) { alert(error.message); return; }
  const when = new Date(backup.date).toLocaleDateString("fr-FR", { dateStyle: "long" });
  const count = (n) => Object.keys(backup.lists[n]).length;
  const events = EVENT_LISTS.reduce((total, n) => total + count(n), 0);
  if (!confirm(`Restaurer la sauvegarde du ${when} ?\n${backup.config.routines.length} routines, ${count("contacts")} contact(s), ${count("places")} lieu(x), ${count("shopping")} article(s), ${events} événement(s).\n\nLes réglages et routines actuels seront remplacés, sur tous les téléphones reliés. Les événements, contacts, lieux et courses ajoutés depuis sont gardés.`)) return;
  showMoment();
  await central.sync(); // part de la dernière version de la maison, pour que la restauration l'emporte
  config = restore(config, lists, backup);
  meta.dirty = true; memberId = config.members[0].id; manualRoutine = null; reaction = null;
  saveAll(); renderView(); central.soon();
  alert("Sauvegarde restaurée.");
};
$("routine-select").onchange = (e) => { manualRoutine = e.target.value; reaction = null; render(); };
$("reset-day").onclick = () => { if (!adult()) return; const d = doneMap(); for (const k in d) if (!k.startsWith("_at:")) d[k] = mark(d[k], false); saveProgress(progress); reaction = null; render(); central.soon(); };

showMoment();
onIdentity();
central.sync();
function tick() {
  if (document.hidden || view === "settings") return;
  if (dateKey(new Date()) !== today) render(); // nouveau jour
  followMoment();
  if (view === "home") { render(); binsView.renderHome(); weather.render(); weather.refresh(); }
  else if (view === "dashboard") { renderRequests(); renderDashboard(); weather.refresh(); }
  central.sync();
  chat.sync();
}
setInterval(tick, 15000);
setInterval(tickTiming, 1000);
$("timer-go").onclick = () => { const s = evaluate(routine(), doneMap(), new Date()).next; if (s) focusStep(s); };
let hiddenAt = 0;
document.addEventListener("visibilitychange", () => {
  if (document.hidden) { hiddenAt = Date.now(); return; }
  if (hiddenAt && Date.now() - hiddenAt > 5 * 60000 && (view === "home" || view === "dashboard")) { reaction = null; showMoment(); }
  tick();
});
if ("serviceWorker" in navigator) window.addEventListener("load", () => navigator.serviceWorker.register("./sw.js").catch(console.error));
