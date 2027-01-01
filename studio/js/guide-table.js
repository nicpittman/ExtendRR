/*
 * ExtendRR Studio: the guide that is on the player (MENU > Setup and help > Guide), read from its own source, source/src/mods/guide/guide_text.c,
 * and the menu's rows from source/src/mods/menu (js/menu-tree.js). Studio keeps no copy of a word of it. Pure.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { buttonNames } from "./button-names.js";
import { parseFeatures, parseMenuRows, plainName } from "./feature-table.js";
import { menuTree } from "./menu-tree.js";
import { SOURCE_URL, fetchText } from "./repo-files.js";

/** The rows of strings of one C table: "a" "b" is one string, comments do not count. */
function tableRows(code, name) {
  const from = code.indexOf(`${name}[] = {`);
  const rows = [];
  if (from < 0) return rows;
  let row = null, cell = null;
  const token = /"((?:[^"\\]|\\.)*)"|\/\*[\s\S]*?\*\/|\{|\}|,|0/g;
  token.lastIndex = code.indexOf("{", from) + 1;
  for (let found; (found = token.exec(code));) {
    const [text, inside] = found;
    if (inside !== undefined) cell = (cell ?? "") + inside.replace(/\\(.)/g, (_, letter) => (letter === "n" ? "\n" : letter));
    else if (text === "{") row = [];
    else if (text === "," || text === "}") {
      if (row && cell !== null) { row.push(cell); cell = null; }
      if (text === "}") {
        if (!row) break;                         /* the end of the table */
        if (row.length) rows.push(row);
        row = null;
      }
    }
  }
  return rows;
}

/** A text as [{ button, words }]; button "" for plain words. {=Search} is the button that does it, {>Row} only that row's name. A line about a row that is not there is left out, as on the player. */
function readLines(text, tree, named, feature) {
  return text.split("\n").filter(Boolean).flatMap((line) => {
    let there = true;
    const tag = /^\[([^\]]+)\] /.exec(line)?.[1];
    if (tag && !feature(tag)) return [];
    const said = (tag ? line.slice(tag.length + 3) : line).replace(/\{([^}]*)\}/g, (_, name) => { const way = name.startsWith("=") ? named(name.slice(1).split("|")[0]) : name.startsWith(">") ? tree.path(name.slice(1))?.split(" > ").at(-1) : tree.path(name); there &&= Boolean(way); return way; });
    const button = /^\* (.*?): (.*)$/.exec(said);
    return there ? [button ? { button: button[1], words: button[2] } : { button: "", words: said }] : [];
  });
}

const slug = (text) => text.toLowerCase().replace(/[^a-z0-9]+/g, "-").replace(/^-|-$/g, "");

/** [{ name, what, id, entries: [{ title, id, what, use, out, ways: [{ path, choices, help }] }] }], only chapters that have a text. */
export function parseGuide(guideCode, menuCode, buttonsCode = "", treeCode, featuresCode = "") {
  const rows = parseMenuRows(menuCode), named = buttonNames(buttonsCode), tree = menuTree(treeCode, rows), features = parseFeatures(featuresCode);
  const feature = (name) => {
    if (name === "support" || name === "developer") return true;       /* test modes are enabled in this table; C applies the selected mode */
    const found = features.find((one) => plainName(one.name) === plainName(name));
    return found?.name === name;                                       /* [FLAC] is text; [fx page] is a feature of features.c */
  };
  const entries = tableRows(guideCode, "xrr_guide_text").filter((cells) => cells.length === 7).flatMap(([chapter, title, , list, what, use, out]) => {
    const names = list.split("|").filter(Boolean);
    const ways = names.map((name) => ({ path: tree.path(name), row: rows.find(({ page, label }) => `${page}/${label}` === name) })).filter(({ path }) => path);
    if (names.length && !ways.length) return [];           /* about something that is not in this version */
    return [{ chapter, title, id: `${slug(chapter)}-${slug(title)}`, what: readLines(what, tree, named, feature), use: readLines(use, tree, named, feature), out: readLines(out, tree, named, feature),
      ways: ways.map(({ path, row }) => ({ path, key: row.key, choices: row.choices.map((choice) => choice.toUpperCase()) })) }];
  });
  return tableRows(guideCode, "xrr_guide_chapters").map(([name, what]) => ({ name, what, id: slug(name), entries: entries.filter(({ chapter }) => chapter === name) })).filter((chapter) => chapter.entries.length);
}

export async function loadGuide(fetchImpl) {
  const read = (file) => fetchText(new URL(`src/mods/${file}`, SOURCE_URL), { name: file, fetchImpl });
  const [text, menu, buttons, order, features] = await Promise.all([read("guide/guide_text.c"), read("menu/settings.c"), read("menu/buttons.c"), read("menu/tree_order.h"), fetchText(new URL("src/core/features.c", SOURCE_URL), fetchImpl ? { fetchImpl } : {})]);
  const guide = parseGuide(text, menu, buttons, order, features);
  if (!guide.length) throw new Error("The guide has no text in this version.");
  return guide;
}
