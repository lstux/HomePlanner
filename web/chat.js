// Messagerie du foyer (ADR-011). La centrale garde les messages 30 jours ; l'appareil en garde une copie et une file d'envoi
// (on peut écrire sans réseau). La partie logique (sans DOM) est testée avec Node (tests/chat.test.mjs).
import { $, el } from "./dom.js";
import { choices, ADULT } from "./rights.js";

export const KEEP_S = 30 * 86400, MAX_CHARS = 1000;
const STORE = "home.chat";

export const dmOf = (a, b) => (a < b ? `dm.${a}.${b}` : `dm.${b}.${a}`);
export const isAdult = (me) => !!me && (me.admin === true || (me.ok === true && me.kind === ADULT));
// Peut-on discuter depuis cet appareil ? Un membre choisi et une identité validée (ou admin).
export const canChat = (me) => !!me?.member && (me.ok === true || me.admin === true);
export const newMessageId = () => Date.now().toString(36) + Math.random().toString(36).slice(2, 8);
export const cleanText = (text) => String(text ?? "").replace(/\r\n?/g, "\n").trim();
export const textOk = (text) => { const t = cleanText(text); return t.length > 0 && [...t].length <= MAX_CHARS; };

// Les conversations de « me » : le foyer, les adultes (adultes seulement), puis une conversation privée par personne.
export function conversations(config, me) {
  if (!canChat(me)) return [];
  const list = [{ id: "foyer", title: "Foyer", icon: "🏠" }];
  if (isAdult(me)) list.push({ id: "adultes", title: "Adultes", icon: "☕" });
  for (const p of choices(config)) {
    if (p.id === me.member) continue;
    list.push({ id: dmOf(me.member, p.id), title: p.name || "Sans nom", icon: p.kind === ADULT ? "🧑" : "🧒", with: p.id });
  }
  return list;
}

export const emptyState = () => ({ since: 0, messages: {}, deleted: {}, reads: {}, outbox: [] });
export function loadState(storage = globalThis.localStorage) {
  try {
    const s = JSON.parse(storage?.getItem(STORE) || "null");
    if (s && typeof s === "object") return { ...emptyState(), ...s, outbox: Array.isArray(s.outbox) ? s.outbox : [] };
  } catch { /* copie abîmée : on repart de zéro, la centrale renverra tout */ }
  return emptyState();
}
export function saveState(state, storage = globalThis.localStorage) {
  try { storage?.setItem(STORE, JSON.stringify(state)); return true; } catch { return false; }
}

// Ajoute ce que la centrale a renvoyé (GET /api/v1/messages) : messages, suppressions, accusés de lecture.
export function apply(state, answer) {
  for (const r of answer?.items || []) {
    if (r.t === "m" && !state.deleted[r.id]) state.messages[r.id] = { id: r.id, conv: r.c, from: r.a, at: r.at, text: r.x, seq: r.s };
    else if (r.t === "d") { delete state.messages[r.id]; state.deleted[r.id] = r.at; }
    else if (r.t === "r") {
      const conv = (state.reads[r.c] ||= {});
      if (!conv[r.a] || conv[r.a].seq < r.s) conv[r.a] = { upto: r.u, seq: r.s };
    }
  }
  if (typeof answer?.next === "number" && answer.next > state.since) state.since = answer.next;
  return state;
}

// Retire ce qui a plus de 30 jours (comme la centrale).
export function purge(state, nowS) {
  const oldest = nowS - KEEP_S;
  for (const [id, m] of Object.entries(state.messages)) if (m.at < oldest) delete state.messages[id];
  for (const [id, at] of Object.entries(state.deleted)) if (at < oldest) delete state.deleted[id];
  return state;
}

const order = (a, b) => a.at - b.at || (a.seq ?? Infinity) - (b.seq ?? Infinity) || String(a.id).localeCompare(String(b.id));
// Le fil d'une conversation : messages reçus puis ceux qui attendent d'être envoyés (pending: true).
export function thread(state, conv) {
  const sent = Object.values(state.messages).filter((m) => m.conv === conv);
  const waiting = state.outbox.filter((o) => o.kind === "post" && o.conv === conv && !state.messages[o.id])
    .map((o) => ({ id: o.id, conv, from: o.from, at: o.at, text: o.text, pending: true }));
  return [...sent, ...waiting].sort(order);
}

// Séquence jusqu'où « member » a lu dans « conv » (0 : rien).
export function readSeq(state, conv, member) {
  const r = state.reads[conv]?.[member];
  if (!r) return 0;
  return state.messages[r.upto]?.seq ?? r.seq;
}
export function unread(state, conv, member) {
  const upto = readSeq(state, conv, member);
  return Object.values(state.messages).filter((m) => m.conv === conv && m.from !== member && m.seq > upto).length;
}
export const totalUnread = (state, convs, member) => convs.reduce((n, c) => n + unread(state, c.id, member), 0);
// Qui a lu ce message (hors l'auteur et moi) : des noms.
export function readers(state, message, config, me) {
  if (!message?.seq) return [];
  const names = new Map(choices(config).map((p) => [p.id, p.name]));
  return Object.keys(state.reads[message.conv] || {})
    .filter((member) => member !== message.from && member !== me && readSeq(state, message.conv, member) >= message.seq)
    .map((member) => names.get(member) || "?");
}

// Dernier message (pour la liste des conversations).
export const lastOf = (state, conv) => thread(state, conv).at(-1) || null;

// File d'envoi : poster, supprimer, accuser lecture.
export function queuePost(state, conv, from, text, nowS) {
  const message = { kind: "post", id: newMessageId(), conv, from, at: nowS, text: cleanText(text) };
  state.outbox.push(message);
  return message;
}
export function queueDelete(state, id) {
  const before = state.outbox.length;
  state.outbox = state.outbox.filter((o) => !(o.kind === "post" && o.id === id));  // pas encore parti : on l'annule
  if (state.outbox.length === before) state.outbox.push({ kind: "delete", id });
  delete state.messages[id];
  state.deleted[id] = Math.floor(Date.now() / 1000);
}
export function queueRead(state, conv, member, upto) {
  state.outbox = state.outbox.filter((o) => !(o.kind === "read" && o.conv === conv));
  state.outbox.push({ kind: "read", conv, upto });
  const reads = (state.reads[conv] ||= {});
  const seq = state.messages[upto]?.seq ?? 0;
  if (!reads[member] || readSeq(state, conv, member) < seq) reads[member] = { upto, seq };
}

// Envoie la file puis récupère les nouveautés. request(path, body) : celle de central.js.
// Une erreur réseau arrête là (on réessaie plus tard) ; un refus de la centrale (4xx) retire l'opération.
export async function exchange(state, request, nowS) {
  const refused = [];
  while (state.outbox.length) {
    const o = state.outbox[0];
    const [path, body] = o.kind === "post" ? ["/api/v1/messages", { id: o.id, conv: o.conv, at: o.at, text: o.text }]
      : o.kind === "delete" ? ["/api/v1/messages/delete", { id: o.id }] : ["/api/v1/messages/read", { conv: o.conv, upto: o.upto }];
    try { await request(path, body); }
    catch (error) {
      if (!(error.status >= 400 && error.status < 500) || error.status === 401 || error.status === 429) throw error;
      if (!(o.kind === "delete" && error.status === 404)) refused.push({ ...o, status: error.status });
    }
    state.outbox.shift();
  }
  for (let page = 0; page < 20; page++) {
    const answer = await request(`/api/v1/messages?since=${state.since}`);
    apply(state, answer);
    if (!answer.more) break;
  }
  purge(state, nowS);
  return refused;
}

// --- Écran ---------------------------------------------------------------------------------------------------------

const timeText = (at) => {
  const d = new Date(at * 1000), today = new Date();
  const time = d.toLocaleTimeString("fr-FR", { hour: "2-digit", minute: "2-digit" });
  return d.toDateString() === today.toDateString() ? time : `${d.toLocaleDateString("fr-FR", { weekday: "short", day: "numeric", month: "short" })} ${time}`;
};

// app : { central, config(), visible() } ; onUnread(n) met à jour la pastille de l'onglet.
export function initChat(app, onUnread) {
  const state = loadState();
  let open = null, busy = false, lastSync = 0, problem = "";
  const me = () => app.central.me();
  const convs = () => conversations(app.config(), me());
  const save = () => saveState(state);

  async function sync(force) {
    if (busy || !app.central.paired() || !canChat(me())) return;
    if (!force && Date.now() - lastSync < (app.visible() ? 10000 : 60000)) return;
    busy = true; lastSync = Date.now();
    try {
      const refused = await exchange(state, app.central.request, Math.floor(Date.now() / 1000));
      problem = refused.length ? "Un message n'a pas pu être envoyé (refusé par la centrale)." : "";
    } catch (error) {
      problem = error.status === 404 ? "La centrale doit être mise à jour pour la messagerie."
        : error.status === 501 ? "Cette centrale (Waveshare C6) n'a pas la place pour la messagerie : il faut une autre centrale principale." : state.outbox.length ? "Hors connexion : envoi dès que possible." : "";
    } finally { busy = false; save(); render(); }
  }

  function markRead() {
    if (!open || !app.visible() || document.hidden) return;
    const last = thread(state, open).filter((m) => !m.pending).at(-1);
    if (!last || readSeq(state, open, me().member) >= last.seq) return;
    queueRead(state, open, me().member, last.id);
    save(); sync(true);
  }

  function renderList() {
    const list = convs();
    $("chat-list").replaceChildren(...list.map((c) => {
      const last = lastOf(state, c.id), n = unread(state, c.id, me().member);
      const who = last ? (last.from === me().member ? "Moi" : (choices(app.config()).find((p) => p.id === last.from)?.name || "?")) : "";
      return el("li", {},
        el("button", { type: "button", className: "chat-conv", onclick: () => { open = c.id; render(); markRead(); } },
          el("span", { className: "chat-icon", textContent: c.icon }),
          el("span", { className: "chat-conv-text" },
            el("strong", { textContent: c.title }),
            el("small", { className: "muted", textContent: last ? `${who} : ${last.text}` : "Pas encore de message" })),
          n ? el("span", { className: "chat-badge", textContent: String(n) }) : ""));
    }));
  }

  function renderThread() {
    const conv = convs().find((c) => c.id === open);
    if (!conv) { open = null; return; }
    $("chat-title").textContent = `${conv.icon} ${conv.title}`;
    const config = app.config(), names = new Map(choices(config).map((p) => [p.id, p.name]));
    const messages = thread(state, open);
    const mine = messages.filter((m) => m.from === me().member && !m.pending).at(-1);
    $("chat-thread").replaceChildren(...messages.map((m) => {
      const own = m.from === me().member;
      const seen = m === mine ? readers(state, m, config, me().member) : [];
      return el("li", { className: own ? "chat-msg own" : "chat-msg" },
        own ? "" : el("small", { className: "chat-author", textContent: names.get(m.from) || "?" }),
        el("p", { className: "chat-text", textContent: m.text }),
        el("small", { className: "chat-meta", textContent: m.pending ? "En attente d'envoi" : timeText(m.at) + (seen.length ? ` · Lu par ${seen.join(", ")}` : "") }),
        own ? el("button", { type: "button", className: "link chat-delete", textContent: "Supprimer",
          onclick: () => { if (confirm("Supprimer ce message pour tout le monde ?")) { queueDelete(state, m.id); save(); render(); sync(true); } } }) : "");
    }));
    $("chat-empty").hidden = messages.length > 0;
    requestAnimationFrame(() => { const t = $("chat-thread"); t.lastElementChild?.scrollIntoView({ block: "end" }); });
  }

  function render() {
    const total = totalUnread(state, convs(), me()?.member);
    onUnread?.(total);
    if (!app.visible()) return;
    const ok = app.central.paired() && canChat(me());
    $("chat-off").hidden = ok;
    $("chat-off").textContent = !app.central.paired() ? "Appaire cet appareil à la centrale de la maison pour discuter."
      : "Choisis qui tu es dans les réglages (et fais-toi valider par un adulte) pour discuter.";
    $("chat-home").hidden = !ok || !!open;
    $("chat-open").hidden = !ok || !open;
    $("chat-problem").textContent = problem;
    $("chat-problem").hidden = !problem;
    if (!ok) return;
    if (open) renderThread(); else renderList();
  }

  $("chat-back").onclick = () => { open = null; render(); };
  $("chat-form").onsubmit = (event) => {
    event.preventDefault();
    const input = $("chat-input");
    if (!open || !textOk(input.value)) return;
    queuePost(state, open, me().member, input.value, Math.floor(Date.now() / 1000));
    input.value = "";
    save(); render(); sync(true);
  };
  $("chat-input").maxLength = MAX_CHARS;
  render();
  return {
    render: () => { render(); markRead(); },
    sync,
    close: () => { open = null; },
  };
}
