#!/usr/bin/env node
/*
 * The ways through the player's menu as README.md and ExtendRR.txt write them ("Menu > Effects > EQ and knobs"), held to the menu itself
 * (js/menu-tree.js). Without an argument it rewrites the old form, "Menu > More > Display > Keys", to where that row stands now and
 * what it is called there; run twice it changes nothing more. --from <file> first takes the ways of an earlier tree_order.h (git show <commit>:source/src/mods/menu/tree_order.h)
 * to where the same rows stand now. --check only says what does not lead to a row. After a merge: run it once.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import fs from "node:fs";
import { fileURLToPath } from "node:url";
import { parseMenuRows } from "../js/feature-table.js";
import { menuTree } from "../js/menu-tree.js";

export const FILES = ["README.md", "FEATURES.md", "docs/DECK-3-ONE-PAGE.md", "docs/DECK-TEST-ONE-PAGE.md", "source/config/ExtendRR.txt", "source/config/defaults.txt"];
const HOME = new URL("../../", import.meta.url), read = (file) => fs.readFileSync(new URL(file, HOME), "utf8");
/** Names that rows had before, in texts that nobody had changed since. */
const ONCE = { "Beat FX extra": "Effects/Replace Beat FX", "FX chains": "Effects/FX page: pairs", "FX more": "Effects/FX page: 7 more", "Safety net": "Logs and tests/Safety net" };

export function loadMenu() {
  const rows = parseMenuRows(read("source/src/mods/menu/settings.c"));
  return { rows, tree: menuTree(read("source/src/mods/menu/tree_order.h"), rows) };
}

/** The longest of these names that the text begins with, as a word of its own. */
const starts = (text, names) => names.filter((name) => text.startsWith(name) && !/^[A-Za-z0-9]/.test(text.slice(name.length))).sort((a, b) => b.length - a.length)[0];

/** The old ways in a text, rewritten; bad gets those that lead nowhere. */
export function rewrite(text, { rows, tree }, bad = []) {
  const inGroup = (group) => rows.filter(({ page }) => page === group);
  return text.replace(/((?:MODS )?[Mm]enu > |MENU > )?More(?:\.\.\.)? > ([^\n]*)/g, function again(all, lead, tail) {
    let group = "More...", row = null, used = 0;
    for (;;) {
      const rest = tail.slice(used ? used + 3 : 0);
      if (used && !tail.slice(used).startsWith(" > ")) break;
      const name = starts(rest, [...inGroup(group).map(({ label }) => label), ...Object.keys(ONCE)]);
      if (!name) break;
      row = inGroup(group).find(({ label }) => label === name) ?? rows.find(({ page, label }) => `${page}/${label}` === ONCE[name]); used += (used ? 3 : 0) + name.length; group = name;
    }
    const page = row && (tree.path(row) ?? { "Tempo and practice": tree.path("More.../Decks"), Warnings: tree.path("MODS/Safety") }[row.label]);
    if (!page) { bad.push(all.slice(0, 60)); return all; }
    const after = tail.slice(used).replace(/((?:MODS )?[Mm]enu > |MENU > )?More(?:\.\.\.)? > ([^\n]*)/g, again);
    return page.replace("MENU", /^m/.test(lead ?? "") ? "menu" : "Menu") + after;
  });
}

/** Each way of the menu before, `old`, as the same row's way now. */
export function moved(text, old, { tree }) {
  const now = new Map();
  for (const page of old.tree.pages) for (const { row, name, also } of page.rows) {
    const to = tree.path(row), way = [...(page.door ? old.tree.path(page.door) : "MENU").split(" > "), name].join(" > ");
    if (to && (!also || !now.has(way.slice(7)))) now.set(way.slice(7), to.slice(7));
  }
  return text.replace(/\b([Mm]enu|MENU|MODS) > (\*\*)?([^\n]*)/g, function again(all, lead, bold = "", said) {
    const known = starts(said, [...now.keys()]);
    return `${lead} > ${bold}${known ? now.get(known) : ""}${said.slice(known?.length ?? 0).replace(/\b([Mm]enu|MENU|MODS) > (\*\*)?([^\n]*)/g, again)}`;
  });
}

/** What MENU has on the song list, and on the stock page GRID ADJUST. */
const LIST_MENU = ["Stock list", "Fewer songs", "Favourite", "RESET"];

/** Ways that lead to no row or page, as they stand in a text. */
export function wrongWays(text, { tree }) {
  const ways = new Set(tree.pages.flatMap((page) => page.rows.map(({ row, name, also }) => (also ? [...(page.door ? tree.path(page.door) : "MENU").split(" > "), name].join(" > ") : tree.path(row)))).map((way) => way.slice(7)));
  const bad = [];
  for (const [, said] of text.matchAll(/\b(?:[Mm]enu|MENU|MODS) > ([^\n]*)/g)) {
    const tail = said.replaceAll("**", ""), known = starts(tail, [...ways]);
    if (!LIST_MENU.some((name) => tail.startsWith(name)) && (!known || (tail.slice(known.length).startsWith(" > ") && known !== "Advanced > Tests"))) bad.push(tail.slice(0, 60));      /* the page Tests has lines of its own */
  }
  for (const [way] of text.matchAll(/\bMore(?:\.\.\.)? > [^\n]{0,40}/g)) bad.push(way);
  return bad;
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  const menu = loadMenu(), check = process.argv.includes("--check"), from = process.argv.indexOf("--from"); let wrong = 0;
  const old = from > 0 && { rows: menu.rows, tree: menuTree(fs.readFileSync(process.argv[from + 1], "utf8"), menu.rows) };
  for (const file of FILES.filter((name) => fs.existsSync(new URL(name, HOME)))) {
    const was = read(file), bad = [], now = check ? was : rewrite(old ? moved(was, old, menu) : was, menu, bad);
    if (now !== was) fs.writeFileSync(new URL(file, HOME), now);
    const left = wrongWays(now, menu); wrong += left.length;
    console.log(`${file}: ${was.split("\n").filter((line, i) => line !== now.split("\n")[i]).length} lines changed, ${left.length} ways lead nowhere${left.map((way) => `\n   ${way}`).join("")}`);
  }
  process.exitCode = wrong ? 1 : 0;
}
