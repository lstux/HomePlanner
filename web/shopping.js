import { $, el, button } from "./dom.js";
import { upsert, remove, alive, newId } from "./lists.js";

// Un article : { name, done, order, in? } ; un groupe (rayon, plat…) : { name, group: 1, order }.
// `in` désigne le groupe de l'article ; un groupe disparu laisse l'article sans groupe.
const byName = (a, b) => a.name.localeCompare(b.name, "fr");
const byOrder = (a, b) => (a.order ?? Infinity) - (b.order ?? Infinity) || byName(a, b);

// À acheter d'abord, cochés à la fin ; chacun garde la place choisie (`order`), sinon ordre alphabétique.
export function sortItems(items) {
  return [...items].sort((a, b) => (a.done ? 1 : 0) - (b.done ? 1 : 0) || byOrder(a, b));
}
// { loose: articles sans groupe, groups: [{ group, items }] } dans l'ordre d'affichage.
export function layout(all) {
  const groups = all.filter((i) => i.group).sort(byOrder), known = new Set(groups.map((g) => g.id));
  const items = all.filter((i) => !i.group);
  return {
    loose: sortItems(items.filter((i) => !known.has(i.in))),
    groups: groups.map((group) => ({ group, items: sortItems(items.filter((i) => i.in === group.id)) })),
  };
}
// Vue « Tout » : un seul article par nom, dans l'ordre des groupes, avec les groupes d'où il vient.
export function merged(all) {
  const { loose, groups } = layout(all), rows = new Map();
  const add = (item, label) => {
    const key = item.name.trim().toLowerCase(), row = rows.get(key) || { name: item.name, ids: [], labels: [], done: true };
    row.ids.push(item.id); row.done = row.done && !!item.done;
    if (label && !row.labels.includes(label)) row.labels.push(label);
    rows.set(key, row);
  };
  loose.forEach((i) => add(i, ""));
  groups.forEach(({ group, items }) => items.forEach((i) => add(i, group.name)));
  return [...rows.values()].sort((a, b) => (a.done ? 1 : 0) - (b.done ? 1 : 0));
}
// Range les éléments dans l'ordre donné ([{ id, in? }]) ; ne réécrit que ce qui change.
export function applyOrder(list, rows) {
  const byId = new Map(alive(list).map((i) => [i.id, i]));
  rows.forEach(({ id, in: parent }, index) => {
    const item = byId.get(id);
    if (!item) return;
    const fields = {};
    if (item.order !== index) fields.order = index;
    if (!item.group && (item.in || "") !== (parent || "")) fields.in = parent || "";
    if (Object.keys(fields).length) upsert(list, id, fields);
  });
}
export const nextOrder = (items) => items.reduce((m, i) => Math.max(m, i.order ?? -1), -1) + 1;

const withId = (node, id) => { node.dataset.id = id; return node; };
const store = (key, fallback) => { try { return localStorage.getItem(key) ?? fallback; } catch { return fallback; } };
const keep = (key, value) => { try { localStorage.setItem(key, value); } catch { /* préférence perdue, sans gravité */ } };

export function initShopping(app) {
  const list = () => app.lists.shopping;
  const done = () => { app.changed(); render(); };
  let editing = null, rendering = false, target = "";
  let view = store("hp-shop-view", "groups"), folded = new Set(JSON.parse(store("hp-shop-folded", "[]")));

  // Ordre à plat tel qu'affiché : sans groupe, puis chaque groupe suivi de ses articles.
  const flat = () => {
    const { loose, groups } = layout(alive(list()));
    return [...loose.map((i) => ({ id: i.id })), ...groups.flatMap(({ group, items }) => [{ id: group.id }, ...items.map((i) => ({ id: i.id, in: group.id }))])];
  };
  function moveGroup(id, delta) {
    const { groups } = layout(alive(list())), order = groups.map((g) => g.group.id), from = order.indexOf(id), to = from + delta;
    if (to < 0 || to >= order.length) return;
    order.splice(to, 0, order.splice(from, 1)[0]);
    order.forEach((gid, index) => { if (alive(list()).find((g) => g.id === gid).order !== index) upsert(list(), gid, { order: index }); });
    done();
  }

  // Glisser une ligne : le groupe d'un article est le dernier titre rencontré au-dessus de lui.
  function drag(grip, row) {
    grip.onpointerdown = (down) => {
      down.preventDefault();
      const parent = row.parentNode, rows = () => [...parent.children];
      row.classList.add("dragging");
      const onMove = (e) => {
        for (const other of rows()) {
          if (other === row || other.hidden) continue;
          const box = other.getBoundingClientRect(), middle = box.top + box.height / 2;
          const above = !!(row.compareDocumentPosition(other) & Node.DOCUMENT_POSITION_PRECEDING);
          if (above && e.clientY < middle) { parent.insertBefore(row, other); break; }
          if (!above && e.clientY > middle) parent.insertBefore(other, row);
        }
        if (e.clientY < 70) window.scrollBy(0, -14); else if (e.clientY > innerHeight - 70) window.scrollBy(0, 14);
      };
      const onUp = () => {
        removeEventListener("pointermove", onMove); removeEventListener("pointerup", onUp); removeEventListener("pointercancel", onUp);
        let current = "";
        const ordered = rows().map((r) => {
          if (r.classList.contains("group")) { current = r.dataset.id; return { id: r.dataset.id }; }
          return { id: r.dataset.id, in: current };
        });
        applyOrder(list(), ordered); done();
      };
      addEventListener("pointermove", onMove); addEventListener("pointerup", onUp); addEventListener("pointercancel", onUp);
    };
  }

  // Le nom : un tap le modifie sur place (Entrée ou un tap ailleurs valide, Échap annule).
  function nameCell(item, className, rename = (name) => upsert(list(), item.id, { name })) {
    if (editing?.id !== item.id) {
      return button(item.name, "name " + className, () => { editing = { id: item.id, text: item.name }; render(); }, "Modifier " + item.name);
    }
    const input = el("input", { type: "text", value: editing.text, maxLength: 60, className: "name-input", ariaLabel: "Modifier le nom" });
    const finish = (save) => {
      const name = input.value.trim();
      editing = null;
      if (save && name && name !== item.name) { rename(name); done(); } else render();
    };
    input.oninput = () => { editing.text = input.value; };
    input.onkeydown = (e) => { if (e.key === "Enter") { e.preventDefault(); finish(true); } if (e.key === "Escape") finish(false); };
    input.onblur = () => { if (!rendering && editing?.id === item.id) finish(true); };
    queueMicrotask(() => { input.focus(); input.setSelectionRange(input.value.length, input.value.length); });
    return input;
  }
  const check = (item, onclick) => {
    const node = button(item.done ? "✓" : "", "check" + (item.done ? " on" : ""), onclick, (item.done ? "Décocher " : "Cocher ") + item.name);
    node.setAttribute("aria-pressed", String(!!item.done));
    return node;
  };

  function itemRow(item) {
    const grip = el("button", { type: "button", className: "grip", textContent: "⠿", ariaLabel: "Glisser pour déplacer " + item.name });
    const row = withId(el("li", { className: "item" + (item.done ? " done" : "") }, grip, nameCell(item, ""),
      check(item, () => { upsert(list(), item.id, { done: !item.done }); done(); }),
      button("✕", "mini", () => { remove(list(), item.id); done(); }, "Retirer " + item.name)), item.id);
    drag(grip, row);
    return row;
  }
  function groupRow(group, items) {
    const open = !folded.has(group.id), left = items.filter((i) => !i.done).length;
    const toggle = button(open ? "▾" : "▸", "mini fold", () => {
      open ? folded.add(group.id) : folded.delete(group.id);
      keep("hp-shop-folded", JSON.stringify([...folded])); render();
    }, (open ? "Replier " : "Déplier ") + group.name);
    const row = withId(el("li", { className: "group" + (items.length ? (left ? "" : " done") : " idea") },
      toggle, nameCell(group, "group-name"), el("small", { textContent: items.length ? `${left}/${items.length}` : "idée" }),
      button("▲", "mini", () => moveGroup(group.id, -1), "Monter " + group.name), button("▼", "mini", () => moveGroup(group.id, 1), "Descendre " + group.name),
      button("✕", "mini", () => { remove(list(), group.id); done(); }, "Retirer le groupe " + group.name)), group.id);
    return row;
  }

  function render() {
    rendering = true;
    const all = alive(list()), { loose, groups } = layout(all), count = all.filter((i) => !i.group).length;
    let rows;
    if (view === "all") {
      rows = merged(all).map((r) => {
        const item = { id: "all:" + r.name.toLowerCase(), name: r.name, done: r.done };
        const name = nameCell(item, "", (value) => r.ids.forEach((id) => upsert(list(), id, { name: value })));
        if (name.tagName === "BUTTON" && r.labels.length) name.append(el("small", { textContent: " · " + r.labels.join(", ") }));
        return el("li", { className: "item" + (r.done ? " done" : "") }, name,
          check(item, () => { r.ids.forEach((id) => upsert(list(), id, { done: !r.done })); done(); }));
      });
    } else {
      rows = [...loose.map(itemRow), ...groups.flatMap(({ group, items }) => {
        const open = !folded.has(group.id);
        return [groupRow(group, items), ...(open ? items.map(itemRow) : [])];
      })];
    }
    $("shopping-list").replaceChildren(...rows);
    $("shopping-empty").hidden = all.length > 0;
    $("shopping-clear").hidden = !all.some((i) => i.done && !i.group);
    $("shopping-view").hidden = !groups.length;
    for (const b of $("shopping-view").children) b.setAttribute("aria-pressed", String(b.dataset.v === view));
    const select = $("shopping-group");
    select.hidden = !groups.length || view === "all";
    select.replaceChildren(el("option", { value: "", textContent: "Sans groupe" }), ...groups.map(({ group }) => el("option", { value: group.id, textContent: group.name })));
    select.value = groups.some(({ group }) => group.id === target) ? target : "";
    $("shopping-count").textContent = count ? `${count} article${count > 1 ? "s" : ""}` : "";
    rendering = false;
  }

  $("shopping-group").onchange = () => { target = $("shopping-group").value; };
  for (const b of $("shopping-view").children) b.onclick = () => { view = b.dataset.v; keep("hp-shop-view", view); render(); };
  $("shopping-form").onsubmit = (event) => {
    event.preventDefault();
    const name = $("shopping-input").value.trim();
    if (!name) return;
    const all = alive(list()), parent = view === "all" ? "" : target;
    const existing = all.find((i) => !i.group && (i.in || "") === parent && i.name.toLowerCase() === name.toLowerCase());
    upsert(list(), existing?.id || newId(), existing ? { name, done: false } : { name, done: false, order: nextOrder(all), ...(parent ? { in: parent } : {}) });
    $("shopping-input").value = "";
    done();
  };
  $("shopping-add-group").onclick = () => {
    const name = $("shopping-input").value.trim();
    if (!name) { $("shopping-input").focus(); return; }
    const all = alive(list()), existing = all.find((i) => i.group && i.name.toLowerCase() === name.toLowerCase());
    target = existing?.id || upsert(list(), newId(), { name, group: 1, order: nextOrder(all) });
    $("shopping-input").value = "";
    done();
  };
  $("shopping-clear").onclick = () => { alive(list()).filter((i) => i.done && !i.group).forEach((i) => remove(list(), i.id)); done(); };
  return render;
}
