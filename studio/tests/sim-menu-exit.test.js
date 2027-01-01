/* Out of the MODS menu, and seeing what was chosen: MENU and SHIFT + BACK close it from every page, "MENU: close" stands at
 * the same place on each, INFO held opens it again (on the first page, or where it was left with menu_opens = last place), and with Instant settings a choice that only CDJ View or VJ View can show closes the menu and is changed
 * further in the view's own line; without, the menu stays. Through the production C.
 *
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { createHash } from "node:crypto";
import { boot, press, openMenu, menuRow, turn, withShift, logged, hasModule, RELEASE, KEY, OP } from "./fixtures/sim.mjs";
import { MENU_PAGES } from "../sim/menu-host.js";

const VIEWS = hasModule("cdjview") && hasModule("visualiser");
const start = async (lines = "") => { const engine = await boot("", { config: `${RELEASE.replace("splash = explode", "splash = off")}\n${lines}` }); engine.step(1500); return engine; };
const menu = (engine) => engine.snapshot().menu, at = (engine) => [menu(engine).page, menu(engine).id];
const hold = (engine) => { engine.key(KEY.INFO, 0, OP.DOWN); engine.step(600); engine.key(KEY.INFO, 0, OP.UP); engine.step(100); };
const says = (engine, pattern) => logged(engine).filter((line) => pattern.test(line));
/** Onto that page from wherever the menu is. */
const DOOR = { info: "Info", "eq and knobs": "EQ and knobs" };
const go = (engine, page) => {
  for (let i = 0; i < 20 && menu(engine).page !== "main"; i += 1) press(engine, KEY.BACK);
  assert.equal(menu(engine).page, "main", `20 x BACK, on the way to ${page}: open ${menu(engine).open}, still on page ${menu(engine).page}`);
  if (page === "main") return true;
  if (DOOR[page]) { if (!menuRow(engine, DOOR[page])) return false; press(engine, KEY.KNOB); return menu(engine).page === page; }
  const first = engine.menu.menuRows(MENU_PAGES.indexOf(page)).filter(Boolean)[0];
  return first ? menuRow(engine, first, page) : false;
};

for (const opens of ["first page", "last place"]) test(`menu_opens = ${opens}: SHIFT + MENU and SHIFT + BACK close the menu from every page, and holding INFO brings it back ${opens === "first page" ? "on its first page" : "there"}`, async () => {
  const engine = await start(`menu_opens = ${opens}\n`); let pages = 0; openMenu(engine); const top = at(engine); openMenu(engine);
  for (const page of MENU_PAGES) {
    openMenu(engine); if (!go(engine, page)) { openMenu(engine); continue; }
    pages += 1; const was = opens === "first page" ? top : at(engine);
    withShift(engine, () => press(engine, KEY.MENU)); engine.step(100); assert.equal(menu(engine).open, false, `${page}: SHIFT + MENU`);
    hold(engine); assert.deepEqual(at(engine), was, `${page}: INFO held`);
    withShift(engine, () => press(engine, KEY.BACK)); engine.step(100); assert.equal(menu(engine).open, false, `${page}: SHIFT + BACK`);
  }
  assert.ok(pages >= 8, `${pages} pages`);
  assert.equal(says(engine, /^MENU_CLOSED \(SHIFT \+ BACK\)/).length, pages);
  openMenu(engine); menuRow(engine, "Keys"); press(engine, KEY.KNOB); assert.ok(menu(engine).editing);
  withShift(engine, () => press(engine, KEY.BACK)); engine.step(100); assert.equal(menu(engine).open, false, "also while something is being chosen"); assert.equal(says(engine, /^SETTING keys/).length, 0, "and nothing is taken");
});

test("the way out is written at the same place on every page", async () => {
  const engine = await start("menu_style = professional\n"), seen = new Map();
  for (const page of MENU_PAGES) {
    openMenu(engine); if (go(engine, page)) {
      engine.step(100); const { pixels, w } = engine.screenState().overlay, corner = [];
      for (let y = 2; y < 28; y += 1) for (let x = w - 86; x < w - 2; x += 1) corner.push(pixels[y * w + x]);
      assert.ok(corner.filter((c) => c).length > 150, `${page}: it is there`); seen.set(page, createHash("sha1").update(Uint16Array.from(corner)).digest("hex"));
    }
    openMenu(engine);
  }
  assert.equal(new Set(seen.values()).size, 1, [...seen].join("\n"));
});

const up = (engine) => says(engine, /^CDJVIEW_SHOWN/).at(-1)?.split(" ")[1];
for (const [page, view, rows] of [["cdj view", /^(stacked|double|single|vertical)$/, ["Layout", "Other deck", "Sections", "Bar numbers", "Key match", "On air", "Zoom"]], ["vj view", /^visualiser$/, ["Picture", "Tracks"]]])
  test(`${page}: with Instant settings, what only the view can show is seen at once, and changed further there`, { skip: VIEWS ? false : "no views in this version" }, async () => {
    for (const label of rows) {
      const engine = await start(`instant_settings = on\nmenu_opens = last place\n${label === "Other deck" ? "cdjview_layout = double\n" : ""}`);
      assert.equal(up(engine), undefined); openMenu(engine); assert.ok(menuRow(engine, label, page)); const was = at(engine);
      press(engine, KEY.KNOB); if (menu(engine).editing) { turn(engine, menu(engine).choice ? -1 : 1); press(engine, KEY.KNOB); }
      engine.step(900);
      assert.equal(menu(engine).open, false, `${label}: the menu is gone`); assert.match(up(engine) ?? "", view); assert.equal(says(engine, /^SETTING view = /).at(-1).split(" (")[0], `SETTING view = ${page}`);
      press(engine, KEY.BEAT_RIGHT); engine.step(400);
      const line = says(engine, /^CDJVIEW_QUICK/); assert.equal(line.length, 1, `${label}: BEAT > is the line's`); assert.ok(line[0].startsWith(`CDJVIEW_QUICK ${label}: `), line[0]);
      hold(engine); assert.deepEqual(at(engine), was, `${label}: INFO held, and the menu is there again`); assert.equal(menu(engine).value, line[0].split(": ")[1], "with what was chosen in the line");
      withShift(engine, () => press(engine, KEY.MENU)); engine.step(500);
      withShift(engine, () => press(engine, KEY.BACK)); engine.step(500); assert.ok(!engine.screenState().overlay, "SHIFT + BACK leaves the view as always");      /* not equal(.., null): what a failed one prints of the picture is gigabytes */
    }
  });

test("without Instant settings, as shipped, no choice closes the menu, and none switches a view on by itself", { skip: VIEWS ? false : "no views in this version" }, async () => {
  const engine = await start(); openMenu(engine);
  for (const [label, page] of [["Layout", "cdj view"], ["Sections", "cdj view"], ["Zoom", "cdj view"], ["Picture", "vj view"], ["Tracks", "vj view"]]) {
    assert.ok(menuRow(engine, label, page), label); press(engine, KEY.KNOB); if (menu(engine).editing) { turn(engine, menu(engine).choice ? -1 : 1); press(engine, KEY.KNOB); }
    engine.step(600); assert.deepEqual([menu(engine).open, menu(engine).label, up(engine)], [true, label, undefined], label);
  }
  assert.ok(menuRow(engine, "Screen", "main")); press(engine, KEY.KNOB); turn(engine, 1); press(engine, KEY.KNOB); engine.step(900);
  assert.deepEqual([menu(engine).open, menu(engine).value], [true, "CDJ VIEW"]); assert.match(up(engine) ?? "", /./, "the view is on, under the menu");
});

test("SHIFT + BACK with the menu open over a view closes the menu only", { skip: VIEWS ? false : "no views in this version" }, async () => {
  const engine = await start("view = cdj view\n"); engine.step(500); assert.match(up(engine), /./);
  openMenu(engine); withShift(engine, () => press(engine, KEY.BACK)); engine.step(500);
  assert.equal(menu(engine).open, false); assert.equal(engine.screenState().overlay?.w, 800, "the view stays"); assert.equal(says(engine, /^CDJVIEW_KEY/).length, 0);
});

test("a row takes PUSH: turning through its words changes nothing, but for See-through, which is judged by eye", async () => {
  const engine = await start(); openMenu(engine); const from = {}, set = (key) => says(engine, new RegExp(`^SETTING ${key}\\b`)).length - (from[key] ?? 0);
  for (const key of ["menu_size", "menu_alpha"]) from[key] = set(key);
  const size = () => [engine.screenState().overlay.w, engine.screenState().overlay.h], was = size(), other = was[0] === 800 ? 1 : -1;
  assert.ok(menuRow(engine, "See-through", "this menu")); press(engine, KEY.KNOB); turn(engine, 1); engine.step(200); assert.equal(set("menu_alpha"), 1, "seen at once");
  press(engine, KEY.BACK); engine.step(200); assert.equal(set("menu_alpha"), 2, "BACK: as it was");
  assert.ok(menuRow(engine, "Menu", "this menu")); press(engine, KEY.KNOB); assert.ok(menu(engine).editing);
  turn(engine, other); engine.step(400); assert.deepEqual([size(), set("menu_size")], [was, 0], "the size waits for PUSH");
  press(engine, KEY.BACK); engine.step(400); assert.deepEqual([size(), set("menu_size"), menu(engine).editing], [was, 0, false], "BACK: as it was");
  press(engine, KEY.KNOB); turn(engine, other); press(engine, KEY.KNOB); engine.step(400); assert.equal(set("menu_size"), 1); assert.notDeepEqual(size(), was, "PUSH takes it");
});
