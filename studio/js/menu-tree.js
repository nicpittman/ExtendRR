/*
 * ExtendRR Studio: the player's menu as the DJ sees it: which row stands where, under which name, and the way to it. Read from its own
 * source: the table in source/src/mods/menu/settings.c (parseMenuRows) and the order in source/src/mods/menu/tree_order.h. Studio
 * keeps no copy of either. The C that does the same on the player: tree_impl.h. Pure.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */

const text = (word) => (word === undefined || word === "NULL" ? null : word.slice(1, -1).replace(/\\(.)/g, "$1"));

/** [{ what: "AT"|"HEAD"|"ROW"|"ALSO"|"REST", page, id, name, help }], as written. */
export function parseTreeOrder(code) {
  const line = /^\s*(AT|HEAD|ROW|ALSO|REST)\((?:(PG_\w+),\s*)?("(?:[^"\\]|\\.)*")(?:,\s*("(?:[^"\\]|\\.)*"|NULL),\s*("(?:[^"\\]|\\.)*"|NULL))?\)/;
  return String(code ?? "").split("\n").map((one) => line.exec(one)).filter(Boolean)
    .map(([, what, page, id, name, help]) => ({ what, page: page ?? null, id: text(id), name: text(name), help: text(help) }));
}

/** "Group/Label", or the row's key in ExtendRR.txt -> the row of the table; undefined = not in this version. */
export function findRow(id, rows) {
  const cut = id.indexOf("/");
  return cut < 0 ? rows.find(({ key }) => key === id) : rows.find(({ page, label }) => page === id.slice(0, cut) && label === id.slice(cut + 1));
}

/**
 * The whole menu: { pages: [{ id, title, door, rows: [{ row, name, help, head, also }] }], nameOf(row), path(id or row), groupOf(row), groups }.
 * path: "MENU > Effects > EQ and knobs > EQ curve"; null = no such row here. A row that the order does not name stands where its group ends.
 */
export function menuTree(treeCode, rows) {
  const order = parseTreeOrder(treeCode), own = new Map(), pages = [];
  for (const line of order) if (line.what === "ROW") { const row = findRow(line.id, rows); if (row) own.set(row, line); }
  const nameOf = (row) => own.get(row)?.name ?? row.label;
  let page = null, head = null;
  const put = (row, also) => page.rows.push({ row, name: nameOf(row), help: own.get(row)?.help ?? row.help, head, also });
  for (const { what, page: id, id: word } of order) {
    if (what === "AT") { const door = word ? findRow(word, rows) : null; page = { id, door: door ?? null, title: word === "" ? "MENU" : door ? nameOf(door) : "", rows: [] }; head = null; pages.push(page); }
    else if (what === "HEAD") head = word;
    else if (what === "REST") rows.filter((row) => row.page === word && !own.has(row) && !GONE.includes(`${row.page}/${row.label}`)).forEach((row) => put(row, false));
    else { const row = findRow(word, rows); if (row) put(row, what === "ALSO"); }
  }
  const home = (row) => pages.find((one) => one.rows.some((place) => place.row === row && !place.also)) ?? pages.find((one) => one.rows.some((place) => place.row === row));
  const wayTo = (one) => (!one || one.title === "MENU" ? ["MENU"] : one.door ? [...wayTo(home(one.door)), one.title] : ["MENU", one.title]);
  const path = (what) => {
    const row = typeof what === "string" ? findRow(what, rows) : what, at = row && home(row);
    return at ? [...wayTo(at), nameOf(row)].join(" > ") : null;
  };
  /** The group of the first page that a row belongs to, by its title; null = it stands on the first page only. */
  const groupOf = (row) => {
    let at = home(row);
    if (at?.title === "MENU") at = pages.find((one) => one !== at && one.rows.some((place) => place.row === row));
    while (at?.door && home(at.door) && home(at.door).title !== "MENU") at = home(at.door);
    return at?.title || null;
  };
  const groups = [...new Set((pages[0]?.rows ?? []).filter(({ head: under }) => under).map(({ name }) => name))];      /* ALL SETTINGS */
  return { pages: pages.filter((one) => one.rows.length), nameOf, home, path, groupOf, groups };
}

/** Rows of the table that are no rows of the menu any more: what was behind them is one step nearer (tree_impl.h GONE). */
export const GONE = ["MODS/More..."];
