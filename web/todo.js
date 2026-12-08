import { $, el, button } from "./dom.js";
import { upsert, remove, alive, newId } from "./lists.js";

// Une tâche : { name, done, note?, order } ; l'ordre est celui de l'ajout, les tâches cochées passent à la fin.
// La liste tient dans une seule entité de la centrale (12 Ko) : on s'arrête un peu avant.
export const MAX_BYTES = 11000, MAX_NAME = 80, MAX_NOTE = 300;
export const listSize = (list) => new TextEncoder().encode(JSON.stringify(list)).length;
export const hasRoom = (list) => listSize(list) < MAX_BYTES;
export const cleanNote = (text) => String(text ?? "").replace(/\r\n?/g, "\n").trim().slice(0, MAX_NOTE);
export const nextOrder = (items) => items.reduce((m, i) => Math.max(m, i.order ?? -1), -1) + 1;
export const openCount = (list) => alive(list).filter((i) => !i.done).length;

export function sortTodos(items) {
  return [...items].sort((a, b) => (a.done ? 1 : 0) - (b.done ? 1 : 0) || (a.order ?? Infinity) - (b.order ?? Infinity) || a.name.localeCompare(b.name, "fr"));
}

// Déplacer une tâche ouverte à la place `to` parmi les autres tâches ouvertes (0 = en haut). Renvoie les ordres à écrire :
// d'ordinaire un seul (entre ses deux voisines, donc sans toucher aux autres) ; la liste est renumérotée si les voisines n'ont
// pas d'ordre ou sont trop proches.
export function planMove(items, id, to) {
  const open = sortTodos(items).filter((i) => !i.done);
  const from = open.findIndex((i) => i.id === id);
  if (from < 0) return [];
  const others = open.filter((i) => i.id !== id);
  const at = Math.max(0, Math.min(others.length, to));
  if (at === from) return [];
  const prev = others[at - 1], next = others[at];
  const a = prev?.order, b = next?.order;
  let order = null;
  if (prev && next) { if (Number.isFinite(a) && Number.isFinite(b) && b - a >= 1e-6) order = (a + b) / 2; }
  else if (prev) { if (Number.isFinite(a)) order = a + 1; }
  else if (Number.isFinite(b)) order = b - 1;
  if (order !== null) return [{ id, order }];
  const moved = [...others.slice(0, at), open[from], ...others.slice(at)];
  return moved.map((item, k) => ({ id: item.id, order: k })).filter((c) => open.find((i) => i.id === c.id).order !== c.order);
}

export function initTodo(app) {
  const list = () => app.lists.todo;
  const done = () => { app.changed(); render(); };
  let editing = null, rendering = false;  // { id, field: "name" | "note", text }

  const full = () => {
    if (hasRoom(list())) return false;
    alert("La liste est pleine : retire des tâches terminées (bouton en bas) ou raccourcis des notes.");
    return true;
  };
  const check = (item) => {
    const node = button(item.done ? "✓" : "", "check" + (item.done ? " on" : ""), () => { upsert(list(), item.id, { done: !item.done }); done(); },
      (item.done ? "Décocher " : "Cocher ") + item.name);
    node.setAttribute("aria-pressed", String(!!item.done));
    return node;
  };

  // Champ modifiable sur place : Entrée valide (nom), Échap annule, quitter le champ valide.
  function editor(item, field) {
    const multi = field === "note";
    const input = el(multi ? "textarea" : "input", { value: editing.text, maxLength: multi ? MAX_NOTE : MAX_NAME, className: multi ? "todo-note-input" : "name-input",
      ariaLabel: multi ? "Note de " + item.name : "Modifier le nom", placeholder: multi ? "Une note : où, quoi, pour qui…" : "" });
    if (multi) input.rows = 3; else input.type = "text";
    const finish = (save) => {
      const text = multi ? cleanNote(input.value) : input.value.trim();
      editing = null;
      if (save && (multi || text) && text !== (item[field] || "")) {
        const before = JSON.stringify(list());
        upsert(list(), item.id, multi ? { note: text } : { name: text });
        if (!hasRoom(list())) { app.lists.todo = JSON.parse(before); full(); render(); return; }
        done();
      } else render();
    };
    input.oninput = () => { editing.text = input.value; };
    input.onkeydown = (e) => {
      if (e.key === "Enter" && !(multi && e.shiftKey)) { e.preventDefault(); finish(true); }
      if (e.key === "Escape") finish(false);
    };
    input.onblur = () => { if (!rendering && editing?.id === item.id && editing.field === field) finish(true); };
    queueMicrotask(() => { input.focus(); input.setSelectionRange(input.value.length, input.value.length); });
    return input;
  }

  const commitMove = (id, to) => {
    const changes = planMove(alive(list()), id, to);
    if (!changes.length) return false;
    changes.forEach((c) => upsert(list(), c.id, { order: c.order }));
    done();
    return true;
  };
  const openRows = () => [...$("todo-list").children].filter((r) => r.dataset.open === "1");

  // Poignée : glisser au doigt ou à la souris, ou flèches haut/bas au clavier.
  function grip(item) {
    const node = el("button", { type: "button", className: "grip", textContent: "⠿", ariaLabel: "Déplacer " + item.name, title: "Glisser pour déplacer" });
    node.onkeydown = (e) => {
      if (e.key !== "ArrowUp" && e.key !== "ArrowDown") return;
      e.preventDefault();
      const at = openRows().findIndex((r) => r.dataset.id === item.id) + (e.key === "ArrowUp" ? -1 : 1);
      if (at >= 0 && commitMove(item.id, at)) $("todo-list").querySelector(`[data-id="${CSS.escape(item.id)}"] .grip`)?.focus();
    };
    node.onpointerdown = (e) => {
      if (e.button > 0 || !node.setPointerCapture) return;
      e.preventDefault();
      const li = node.closest("li"), others = openRows().filter((r) => r !== li);
      const box = li.getBoundingClientRect(), centers = others.map((r) => { const b = r.getBoundingClientRect(); return b.top + b.height / 2; });
      const startY = e.clientY;
      let at = others.filter((r) => r.compareDocumentPosition(li) & Node.DOCUMENT_POSITION_FOLLOWING).length;
      node.setPointerCapture(e.pointerId);
      li.classList.add("dragging");
      const move = (m) => {
        li.style.transform = `translateY(${m.clientY - startY}px)`;
        const middle = box.top + box.height / 2 + (m.clientY - startY);
        at = centers.filter((c) => c < middle).length;
        if (m.clientY < 60) window.scrollBy(0, -12); else if (m.clientY > innerHeight - 60) window.scrollBy(0, 12);
      };
      const end = (up) => {
        node.removeEventListener("pointermove", move);
        node.removeEventListener("pointerup", end);
        node.removeEventListener("pointercancel", cancel);
        li.classList.remove("dragging");
        li.style.transform = "";
        if (up && !commitMove(item.id, at)) render();
      };
      const cancel = () => end(false);
      node.addEventListener("pointermove", move);
      node.addEventListener("pointerup", end);
      node.addEventListener("pointercancel", cancel);
    };
    return node;
  }

  function row(item) {
    const editName = editing?.id === item.id && editing.field === "name", editNote = editing?.id === item.id && editing.field === "note";
    const name = editName ? editor(item, "name")
      : button(item.name, "name", () => { editing = { id: item.id, field: "name", text: item.name }; render(); }, "Modifier " + item.name);
    const note = editNote ? editor(item, "note")
      : item.note ? el("button", { type: "button", className: "todo-note", textContent: item.note, ariaLabel: "Modifier la note de " + item.name,
        onclick: () => { editing = { id: item.id, field: "note", text: item.note }; render(); } }) : null;
    const noteButton = button("📝", "mini" + (item.note ? " on" : ""), () => { editing = { id: item.id, field: "note", text: item.note || "" }; render(); },
      (item.note ? "Modifier" : "Ajouter") + " la note de " + item.name);
    const li = el("li", { className: "item todo" + (item.done ? " done" : "") }, item.done ? null : grip(item), check(item), el("div", { className: "todo-body" }, name, note),
      item.note || editNote ? null : noteButton, button("✕", "mini", () => { remove(list(), item.id); done(); }, "Retirer " + item.name));
    li.dataset.id = item.id;
    li.dataset.open = item.done ? "0" : "1";
    return li;
  }

  function render() {
    rendering = true;
    const items = alive(list());
    $("todo-list").replaceChildren(...sortTodos(items).map(row));
    $("todo-empty").hidden = items.length > 0;
    $("todo-clear").hidden = !items.some((i) => i.done);
    const left = items.filter((i) => !i.done).length;
    $("todo-count").textContent = items.length ? `${left} à faire sur ${items.length}` : "";
    rendering = false;
  }

  $("todo-form").onsubmit = (event) => {
    event.preventDefault();
    const name = $("todo-input").value.trim();
    if (!name || full()) return;
    const all = alive(list()), existing = all.find((i) => !i.done && i.name.toLowerCase() === name.toLowerCase());
    if (!existing) upsert(list(), newId(), { name, done: false, order: nextOrder(all) });
    $("todo-input").value = "";
    done();
  };
  $("todo-clear").onclick = () => { alive(list()).filter((i) => i.done).forEach((i) => remove(list(), i.id)); done(); };
  return render;
}
