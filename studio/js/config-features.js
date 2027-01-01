/*
 * ExtendRR Studio: Configure as a list of features. Starting points on top, then one card for each feature: its name, one
 * sentence, its picture, INCLUDED or NOT INCLUDED, and its own settings when it is opened. What there is comes from the
 * C source (feature-table.js); the panel (config-panel.js) keeps the state. Browser only.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { LEAVE_OUT, dependents, leaveOutValue, leftOut, readLeaveOut, withNeeds } from "./feature-table.js";
import { STARTING_POINTS, matchingPoint, pointLeavesOut, pointText } from "./starting-points.js";
import { featureAreas } from "./feature-areas.js";
import { confirmDialog } from "./config-review.js";
import { el } from "./dom.js";
import { screenPicture } from "./picture.js";

const names = (list) => (list.length < 2 ? list.join("") : `${list.slice(0, -1).join(", ")} and ${list.at(-1)}`);
const idOf = (feature) => `xrr-cf-${(feature.name || "core").replace(/[^a-z0-9]+/g, "-")}`;
const labelOf = (panel, name) => panel.table.features.find((feature) => feature.name === name)?.label ?? name;

/** What the open settings leave out: Map(name -> the feature it needs, or "" when chosen). */
export const outNow = (panel) => leftOut(chosenNow(panel), panel.table.features);
const chosenNow = (panel) => readLeaveOut(panel.state?.[LEAVE_OUT], panel.table.features).chosen;

/* ------------------------------------------------------ starting points */

export function buildStartingPoints(panel) {
  const { features } = panel.table;
  const total = features.filter(({ name }) => name).length;
  panel.points = new Map(STARTING_POINTS.map((point) => [point.id, el("button", {
    type: "button", class: "xrr-cf-point", "aria-pressed": "false", on: { click: () => choosePoint(panel, point) },
  }, [
    el("strong", { text: point.title }), el("span", { text: point.text }),
    el("small", { text: `${total - pointLeavesOut(point, features).length} of ${total} features` }),
  ])]));
  return el("section", { class: "xrr-cf-start", "aria-labelledby": "xrr-cf-start-title" }, [
    el("h2", { id: "xrr-cf-start-title", text: "Start from" }),
    el("div", { class: "xrr-cf-points", role: "group", "aria-label": "Starting points" }, [...panel.points.values()]),
  ]);
}

function choosePoint(panel, point) {
  const start = () => {
    panel.openText(pointText(point, panel.releaseText, panel.table.features), point.title);
    panel.status.textContent = `${point.title} is loaded. You can change all settings below.`;
  };
  if (!panel.releaseText) { panel.status.textContent = "The release settings did not load. Import a file."; return; }
  const count = panel.changeCount();
  if (!count) start();
  else confirmDialog(panel.root, `Load ${point.title}? ${count === 1 ? "Your change will be" : `Your ${count} changes will be`} lost.`, start);
}

/** The name of the start these settings are measured with. */
export const startName = (panel, state) => matchingPoint(state, panel.table.features)?.title ?? "the release file";

/* ------------------------------------------------------- feature list */

/** Every heading with its features, and the core first. Puts a container for its settings into panel.groups for each. */
export function buildFeatureList(panel) {
  const { features, rows, groups } = panel.table;
  const core = features.find(({ name }) => !name);
  panel.items = new Map();
  const list = (area) => el("section", { class: "xrr-cf-area", "aria-labelledby": `xrr-cf-area-${area.id}`, dataset: { area: area.id } }, [
    el("h2", { id: `xrr-cf-area-${area.id}`, text: area.title }),
    el("ul", { class: "xrr-cf-list picture-cards" }, area.features.map((feature) => item(panel, feature))),
  ]);
  return [...(core ? [list({ id: "core", title: "Always included", features: [core] })] : []), ...featureAreas(features, rows, groups).map(list)];
}

/** One button for each heading, to get there on the long page. */
export const buildJumps = (box) => el("nav", { class: "xrr-cf-jumps", "aria-label": "Go to" }, [...box.querySelectorAll(".xrr-cf-area")].map((area) => el("button", {
  type: "button", text: area.querySelector("h2").textContent, on: { click: () => area.scrollIntoView({ block: "start" }) },
})));

function item(panel, feature) {
  const id = idOf(feature);
  const body = el("div", { id: `${id}-body`, class: "xrr-cf-body", hidden: true });
  const rows = el("div", { class: "xrr-cp-rows" });
  const note = el("p", { class: "xrr-cp-note", hidden: true });
  body.append(note, rows);
  const file = panel.pictures[feature.name || "menu"];
  const open = el("button", {
    type: "button", class: "xrr-cf-open", "aria-expanded": "false", "aria-controls": body.id, on: { click: () => openInPlace(panel, feature.name, body.hidden) },
  }, [el("strong", { id: `${id}-name`, text: feature.label }), el("span", { text: feature.what })]);
  const changed = el("span", { class: "xrr-cp-changed", hidden: true });
  const include = feature.name ? el("button", {
    type: "button", class: "xrr-cf-include", role: "switch", "aria-label": `Include ${feature.label}`, on: { click: () => toggleFeature(panel, feature) },
  }) : el("span", { class: "xrr-cf-include is-fixed", text: "ALWAYS INCLUDED" });
  const why = el("p", { class: "xrr-cf-why", hidden: true });
  const row = el("li", { class: "xrr-cf picture-card", dataset: { feature: feature.name || "core" } }, [
    open, file ? screenPicture(file, feature.label, feature.what) : null, el("div", { class: "xrr-cf-end" }, [el("div", { class: "xrr-cf-line" }, [include, changed]), why]), body,
  ]);
  panel.items.set(feature.name, { feature, row, open, body, include, changed, why, note, rows });
  panel.groups.set(`feature-${feature.name}`, { box: row, rows, extra: rows, more: null, summary: null, title: feature.label, advanced: false });
  return row;
}

export function openFeature(panel, name, open = true) {
  const entry = panel.items.get(name);
  if (!entry) return null;
  entry.body.hidden = !open;
  entry.open.setAttribute("aria-expanded", String(open));
  entry.row.classList.toggle("is-open", open);
  return entry.row;
}
/** An open card takes the whole line, so it may move: the page scrolls with it, and it stays under the hand. */
function openInPlace(panel, name, open) {
  const button = panel.items.get(name).open, before = button.getBoundingClientRect().top;
  openFeature(panel, name, open);
  scrollBy({ top: button.getBoundingClientRect().top - before, behavior: "instant" });
}

/** Include or leave out one feature, with what cannot go without the other, and say so. */
function toggleFeature(panel, feature) {
  const { features } = panel.table;
  const chosen = chosenNow(panel), out = leftOut(chosen, features);
  let next, others, say;
  if (out.has(feature.name)) {
    const together = withNeeds(feature.name, features).filter((name) => out.has(name));
    next = chosen.filter((name) => !together.includes(name));
    const after = leftOut(next, features);
    others = [...out.keys()].filter((name) => name !== feature.name && !after.has(name));
    const needed = others.filter((name) => together.includes(name));
    say = `${feature.label} is included.${needed.length ? ` It needs ${names(needed.map((name) => labelOf(panel, name)))}, which is now included too.` : ""}`
      + (others.length > needed.length ? ` Also included again: ${names(others.filter((name) => !needed.includes(name)).map((name) => labelOf(panel, name)))}.` : "");
  } else {
    next = [...chosen, feature.name];
    others = dependents(feature.name, features).filter((name) => !out.has(name));
    say = `${feature.label} is left out.${others.length ? ` ${names(others.map((name) => labelOf(panel, name)))} ${others.length === 1 ? "is" : "are"} left out too: ${others.length === 1 ? "it needs" : "they need"} ${feature.label}.` : ""}`;
  }
  panel._set(LEAVE_OUT, leaveOutValue(next, features));
  panel.status.textContent = say;
}

/** Show what the state says: included or not and why, how many settings changed, which starting point it is. */
export function syncFeatures(panel, changed) {
  const { features } = panel.table;
  const out = outNow(panel), before = leftOut(readLeaveOut(panel.baseline.state[LEAVE_OUT], features).chosen, features);
  for (const { feature, row, include, changed: mark, why, note, rows } of panel.items.values()) {
    const gone = out.has(feature.name), needs = out.get(feature.name);
    row.classList.toggle("is-out", gone);
    if (feature.name) {
      include.setAttribute("aria-checked", String(!gone));
      include.textContent = gone ? "NOT INCLUDED" : "INCLUDED";
    }
    why.hidden = !gone || !needs;
    why.textContent = needs ? `It needs ${labelOf(panel, needs)}, which is not included. If you include this, ${labelOf(panel, needs)} is included too.` : "";
    const count = [...rows.querySelectorAll("[data-key]")].filter((node) => changed.has(node.dataset.key)).length;
    const moved = gone !== before.has(feature.name);
    mark.hidden = !count && !moved;
    mark.textContent = [moved ? (gone ? "Left out" : "Added") : "", count ? `${count} changed` : ""].filter(Boolean).join(" · ");
    const others = dependents(feature.name, features).map((name) => labelOf(panel, name));
    note.textContent = [
      gone ? "This feature does not start and is not in the menu of the player. Its settings have no effect until you include it." : "",
      !gone && others.length && feature.name ? `Needed by ${names(others)}.` : "",
      rows.childElementCount ? "" : "This feature has no settings.",
    ].filter(Boolean).join(" ");
    note.hidden = !note.textContent;
  }
  const point = panel.pointOf();
  for (const [id, button] of panel.points) button.setAttribute("aria-pressed", String(point?.id === id));
}

/** Changes of `leave_out` in words: [{ key, label, text }], one for each feature that came or went. */
export function featureChanges(panel) {
  const { features } = panel.table;
  const now = outNow(panel), before = leftOut(readLeaveOut(panel.baseline.state[LEAVE_OUT], features).chosen, features);
  return features.filter(({ name }) => name && now.has(name) !== before.has(name)).map(({ name, label }) => ({
    key: LEAVE_OUT, label, text: `${label} · ${before.has(name) ? "not included → included" : "included → not included"}${now.get(name) ? ` (needs ${labelOf(panel, now.get(name))})` : ""}`,
  }));
}

/** Rows of a feature in the order of the player's menu, then of ExtendRR.txt. */
export function sortRows(panel) {
  const order = new Map([...panel.table.features.flatMap((feature) => feature.modules), ...panel.table.rows.map((row) => row.key), ...panel.notes.keys()].filter(Boolean).map((key, index) => [key, index]));
  for (const { rows } of panel.items.values()) {
    const place = (node) => order.get(node.dataset.key?.toLowerCase()) ?? (node === panel.bankBox ? (order.get("colorfx") ?? 0) + .5 : 1e6);
    rows.append(...[...rows.children].sort((a, b) => place(a) - place(b)));
  }
}

/** Find: a feature whose own words fit shows closed, one with fitting settings opens on them. Returns how many of each fit. */
export function filterFeatures(panel, words) {
  const hit = (text) => words.every((word) => text.includes(word));
  let features = 0, settings = 0;
  for (const { feature, row, rows, body } of panel.items.values()) {
    const own = hit(`${feature.label} ${feature.name} ${feature.what}`.toLowerCase());
    const nodes = [...rows.querySelectorAll(".xrr-cp-field, .xrr-cp-bank-line")];
    const fitting = nodes.filter((node) => !node.hidden).length;
    if (words.length && own) for (const node of nodes) node.hidden = false;
    row.hidden = words.length > 0 && !own && !fitting;
    if (!words.length) { if (body.dataset.found !== undefined) { openFeature(panel, feature.name, false); delete body.dataset.found; } continue; }
    if (own) features += 1;
    else if (fitting) { settings += fitting; if (body.hidden) { openFeature(panel, feature.name); body.dataset.found = ""; } }
    if (own && body.dataset.found !== undefined) { openFeature(panel, feature.name, false); delete body.dataset.found; }
  }
  for (const area of panel.groupsBox.querySelectorAll(".xrr-cf-area")) area.hidden = [...area.querySelectorAll(".xrr-cf")].every((row) => row.hidden);
  return { features, settings };
}
