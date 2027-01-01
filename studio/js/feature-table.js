/*
 * ExtendRR Studio: which features there are and which of them a settings file leaves out. The list is the player's own:
 * source/src/core/features.c (name, label, modules, settings, needs, one line about it), and the rows of its menu,
 * source/src/mods/menu/settings.c (label, choices, default, help). Studio keeps no second copy. A feature that is left
 * out is not started and not in the menu; `leave_out = arcade, demo` in ExtendRR.txt says which. Pure.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { menuTree } from "./menu-tree.js";
import { SOURCE_URL, fetchText } from "./repo-files.js";

export const LEAVE_OUT = "leave_out";
/** features.c reads the value into 1024 characters, the end of it included. */
export const LEAVE_OUT_MAX = 1023;

const split = (list) => list.split("|").filter(Boolean);
/** The strings (or NULL as null) at the start of each table line `    { "a", NULL, "b", ...`. */
function* tableLines(code) {
  for (const line of String(code ?? "").replace(/"\s*XRR_PRODUCT\s*"/g, "ExtendRR").split("\n")) {      /* core/xrr.h has the name */
    if (!/^ {4}\{ ?"/.test(line)) continue;
    const cells = [];
    let rest = line.slice(line.indexOf("{") + 1);
    for (let cell; (cell = /^\s*("(?:[^"\\]|\\.)*"|NULL)\s*,?/.exec(rest)); rest = rest.slice(cell[0].length)) {
      cells.push(cell[1] === "NULL" ? null : cell[1].slice(1, -1).replace(/\\(.)/g, "$1"));
    }
    yield cells;
  }
}

/** [{ name, label, modules, keys, needs, what }] in the table's order. The one with an empty name is the core. */
export const parseFeatures = (code) => [...tableLines(code)].filter((cells) => cells.length === 6 && cells[1])
  .map(([name, label, modules, keys, needs, what]) => Object.freeze({ name, label, modules: split(modules), keys: split(keys), needs: split(needs), what }));

/** The menu's rows: [{ page, label, key, choices, fallback, module, help }]. key is "" where the row is no setting by name. */
export const parseMenuRows = (code) => [...tableLines(code)].filter((cells) => cells.length >= 7 && cells[1])
  .map(([page, label, key, choices, fallback, module, help]) => ({ page, label, key: key ?? "", choices: split(choices ?? ""), fallback, module, help: help ?? "" }));

/** The same name for the player: capitals, spaces, - and _ do not count. */
export const plainName = (name) => String(name ?? "").toLowerCase().replace(/[ _-]/g, "");

/** Features that are gone: an old file that leaves them out has what it wants (source/src/core/features.c). */
const WENT = ["lizard assistant", "morph"];
/** Features that have another name now: the old word still counts. */
const WAS = { lizard: "instant sample", listen: "preview" };
/** { chosen: names as the table spells them, unknown: words that are no feature } for the value of `leave_out`. */
export function readLeaveOut(value, features) {
  const chosen = [], unknown = [];
  for (const word of String(value ?? "").split(/[,;]/).map((part) => part.trim()).filter(Boolean)) {
    const name = WAS[plainName(word)] ?? word, found = features.find((feature) => feature.name && plainName(feature.name) === plainName(name));
    if (found) { if (!chosen.includes(found.name)) chosen.push(found.name); } else if (!["none", "off", ...WENT.map(plainName)].includes(plainName(word))) unknown.push(word);
  }
  return { chosen, unknown };
}

/** What goes with it: Map(name -> name of the feature it needs, or "" when it was left out itself), as the player follows it. */
export function leftOut(chosen, features) {
  const out = new Map(chosen.map((name) => [name, ""]));
  for (let again = true; again;) {
    again = false;
    for (const { name, needs } of features) {
      const missing = name && !out.has(name) && needs.find((need) => out.has(need));
      if (missing) { out.set(name, missing); again = true; }
    }
  }
  return out;
}

/** The features that need this one, also through another. */
export const dependents = (name, features) => [...leftOut([name], features).keys()].filter((other) => other !== name);
/** This feature and what it needs, also through another: to be included together. */
export function withNeeds(name, features) {
  const all = new Set([name]);
  for (const one of all) for (const need of features.find((feature) => feature.name === one)?.needs ?? []) all.add(need);
  return [...all];
}

/** The value to write: in the table's order; "none" when nothing is left out. */
export const leaveOutValue = (chosen, features) => features.filter(({ name }) => name && chosen.includes(name)).map(({ name }) => name).join(", ") || "none";

/**
 * Settings by feature: a function from a setting's key to its feature, or null. A setting belongs to the feature that
 * names it, whose module it is, or whose module its menu row has; else to one whose setting it is a part of
 * (eq_low under eq_from, tempo_own_x under tempo_own).
 */
export function settingOwner(features, rows) {
  const owners = new Map();
  const put = (key, feature) => { if (key && feature && !owners.has(key)) owners.set(key, feature); };
  for (const feature of features) for (const key of [...feature.modules, ...feature.keys]) put(key, feature);
  const byModule = new Map(features.flatMap((feature) => feature.modules.map((module) => [module, feature])));
  for (const row of rows) put(row.key, byModule.get(row.module));
  return (key) => {
    const name = String(key).toLowerCase();
    if (owners.has(name)) return owners.get(name);
    for (let stem = name; stem.includes("_");) {
      stem = stem.slice(0, stem.lastIndexOf("_"));
      if (owners.has(stem)) return owners.get(stem);
    }
    return null;
  };
}

/** The rows with the name and the sentence that the menu shows, and the group it has them in: { ...row, label, help, group }. */
export function shownRows(rows, treeCode) {
  const tree = menuTree(treeCode, rows), said = new Map(tree.pages.flatMap((page) => page.rows.map((place) => [place.row, place])));
  return { groups: tree.groups, rows: rows.map((row) => ({ ...row, label: tree.nameOf(row), help: said.get(row)?.help ?? row.help, group: tree.groupOf(row) })) };
}

/** { features, rows, groups } from the source this site is served with; null when it has no such table (an older version). */
export async function loadFeatureTable(fetchImpl) {
  const read = (path) => fetchText(new URL(`src/${path}`, SOURCE_URL), fetchImpl ? { fetchImpl } : {});
  try {
    const [table, menu, order] = await Promise.all([read("core/features.c"), read("mods/menu/settings.c").catch(() => ""), read("mods/menu/tree_order.h").catch(() => "")]);
    const features = parseFeatures(table);
    return features.length ? { features, ...shownRows(parseMenuRows(menu), order) } : null;
  } catch { return null; }
}
