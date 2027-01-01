/* The menu stays tidy: few rows on a page, nothing cut, nothing experimental where a DJ looks during a set. Through the production C, as shipped.
 * One home for each row and the list of the rows that may stand a second time: source/tests/host_tree_test.c, T12 to T14 and LINKS.
 *
 * A row that breaks one of these: find it another page, or change the number here with the reason and the date beside it.
 *
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, press, menuRow, menuSet, hasModule, SHIPPED, KEY } from "./fixtures/sim.mjs";
import { MENU_PAGES } from "../sim/menu-host.js";

/* Rows of a page as shipped. 10 fit without scrolling. Player settings is the stock UTILITY list, whole */
const MOST = 13, MOST_ON = { main: 19, loading: 10, "player settings": 18 };
const DECKS = 400;      /* from here down: the decks, whose song names may be too long */
const start = async (lines = "") => {
  const engine = await boot("", { config: `${SHIPPED.replace(/^splash = .*$/gm, "")}\nsplash = off\n${lines}`, asIs: true, tips: false });
  engine.step(1500); press(engine, KEY.MENU); engine.step(300); return engine;
};
const pages = (engine) => MENU_PAGES.filter((name) => name !== "info").map((name) => [name, engine.menu.menuIds(MENU_PAGES.indexOf(name)).filter(Boolean)]).filter(([, rows]) => rows.length);

test("no page is longer than it may be, with two decks, with three as shipped and with four", async () => {
  const engine = await start(), long = () => pages(engine).filter(([name, rows]) => rows.length > (MOST_ON[name] ?? MOST)).map(([name, rows]) => `${name}: ${rows.length} rows, at most ${MOST_ON[name] ?? MOST}`);
  assert.ok(pages(engine).length > 20); assert.deepEqual(long(), []);
  if (!hasModule("deckc")) return;
  for (const [by, decks] of [[1, "4"], [-2, "2"]]) { assert.equal(menuSet(engine, "Number of decks", by), decks); engine.step(2500); assert.deepEqual(long(), [], `${decks} decks`); }
});

for (const decks of ["2", "3", "4"]) test(`${decks} decks, full screen: no name, value or word of the pane is cut, whatever row the cursor is on`, async () => {
  const engine = await start(), cut = new Set(); let rows = 0;
  if (decks !== "3") { if (!hasModule("deckc")) return; assert.equal(menuSet(engine, "Number of decks", decks === "4" ? 1 : -1), decks); engine.step(2500); }
  for (const [page, labels] of pages(engine)) for (const label of labels) {
    if (!menuRow(engine, label, page)) { assert.ok(page === "tests", `${page} > ${label} is reached`); continue; }      /* that page has lines of its own */
    engine.step(120); rows += 1;
    for (const text of engine.menu.texts()) if (text.wide === 800 && text.cut && text.y < DECKS) cut.add(`${page} > ${label}: ${text.text}`);
  }
  assert.ok(rows > 150, `${rows} rows seen`); assert.deepEqual([...cut], []);
});

test("nothing experimental on the first page or on Loading", async () => {
  const engine = await start(), found = [];
  for (const page of ["main", "loading"]) for (const label of engine.menu.menuIds(MENU_PAGES.indexOf(page)).filter(Boolean)) {
    assert.ok(menuRow(engine, label, page), label); engine.step(120);
    if (engine.menu.texts().some(({ text }) => /experimental|not yet tested/i.test(text))) found.push(`${page} > ${label}`);
  }
  assert.deepEqual(found, []);
});

test("Auto power off is held off while Stock power off is BLOCK: grey, it says why, PUSH leaves the player's value alone; ALLOW brings it back", async () => {
  const engine = await start("stock_power_off = block\n"), menu = () => engine.snapshot().menu, words = () => engine.menu.texts().map(({ text }) => text).join(" ");
  for (const page of ["player settings", "screen off and sleep"]) {
    assert.ok(menuRow(engine, "Power off by itself", page), page); engine.step(200); assert.equal(menu().value, "HELD OFF"); assert.match(words(), /Held off by Stock power off/);
    press(engine, KEY.KNOB); engine.step(200); assert.deepEqual([menu().editing, menu().value, menu().id], [false, "HELD OFF", "Power off by itself"], "PUSH does nothing");
  }
  assert.equal(menuSet(engine, "Stock power off", 1), "ALLOW"); engine.step(800);
  assert.ok(menuRow(engine, "Power off by itself", "player settings")); engine.step(200); assert.equal(menu().value, "20 MIN", "the player's own value was never touched");
  assert.equal(menuSet(engine, "All mods"), "OFF"); engine.step(700); assert.equal(menuSet(engine, "All mods"), "ON");
});

test("Extra decks: how to is a lesson: START, and PUSH closes the menu for it; its key stays on and off", { skip: hasModule("deckc") ? false : "no extra decks" }, async () => {
  const engine = await start(), menu = () => engine.snapshot().menu;
  assert.ok(menuRow(engine, "Extra decks: how to")); assert.equal(menu().value, "START"); press(engine, KEY.KNOB); engine.step(1500);
  assert.equal(menu().open, false, "the lesson has the screen");
  assert.ok(engine.seen.some((event) => event.type === "log" && /SETTING deckc_teach = on/.test(event.line)));
  press(engine, KEY.MENU); engine.step(300); assert.ok(menuRow(engine, "Extra decks: how to")); press(engine, KEY.KNOB); engine.step(600);
  assert.ok(engine.seen.some((event) => event.type === "log" && /SETTING deckc_teach = off/.test(event.line)), "PUSH again ends it");
});
