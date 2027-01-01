/* What the player does as shipped, without a word changed in ExtendRR.txt: CDJ View, the menu over the whole screen, MENU opens it. And the way back.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, press, turn, menuRow, menuSet, withShift, logged, SHIPPED, KEY, OP } from "./fixtures/sim.mjs";
import { MENU_PAGES } from "../sim/menu-host.js";

const start = async (change = (text) => text) => { const e = await boot("", { config: change(SHIPPED.replace("splash = explode", "splash = off")), asIs: true }); e.step(1500); return e; };
const openMenu = (e) => press(e, KEY.MENU), shiftMenu = (e) => withShift(e, () => press(e, KEY.MENU));      /* as shipped MENU alone is ours (sim-keyrule.test.js) */
const menu = (e) => e.snapshot().menu;
const size = (e) => { const o = e.screenState().overlay; return o ? [o.w, o.h] : null; };
const hold = (e, id, ms) => { e.key(id, 0, OP.DOWN); e.step(ms); e.key(id, 0, OP.UP); e.step(100); };

test("as shipped: MENU opens our menu over the whole screen, MENU again closes it", async () => {
  const e = await start(); press(e, KEY.MENU); e.step(300);
  assert.deepEqual([menu(e).open, menu(e).page], [true, "main"]); assert.deepEqual(size(e), [800, 480]);
  press(e, KEY.MENU); e.step(300); assert.equal(menu(e).open, false);
});

test("MENU held opens Player settings, the player's UTILITY in ours", async () => {
  const e = await start(); hold(e, KEY.MENU, 700); assert.deepEqual([menu(e).open, menu(e).page], [true, "player settings"]);
});

test("INFO has one job however long it is held, SHIFT + MENU is the stock menu", async () => {
  const e = await start(); hold(e, KEY.INFO, 700); assert.equal(menu(e).open, false, "MENU opens the menu, INFO does not"); assert.equal(e.menu.stockScreen(), "play");
  assert.ok(logged(e).some((line) => /^MENU_KEY INFO tap of \d{3} ms: the view's own/.test(line)), "it is the songs' info, as a tap is"); hold(e, KEY.INFO, 700); hold(e, KEY.INFO, 60);
  press(e, KEY.MENU); e.step(300); assert.ok(menu(e).open); press(e, KEY.MENU); e.step(300); assert.equal(menu(e).open, false);
  shiftMenu(e); e.step(300); assert.equal(menu(e).open, false); assert.equal(e.menu.api.studio_stock_menu(), 1);
});

test("All screens STOCK: the player's own PLAY screen and its MENU; ExtendRR brings CDJ View back", async () => {
  const e = await start(); openMenu(e); assert.ok(menuRow(e, "All screens")); assert.equal(menu(e).value, "EXTENDRR");
  assert.equal(menuSet(e, "All screens", 1), "STOCK"); e.step(600); assert.ok(logged(e).some((line) => /^SCREENS STOCK, view rc=0/.test(line)));
  assert.ok(menuRow(e, "Screen")); assert.equal(menu(e).value, "STOCK");
  shiftMenu(e); e.step(300); assert.equal(menu(e).open, false);
  press(e, KEY.MENU); e.step(300); assert.equal(menu(e).open, false, "a plain MENU is the player's again"); press(e, KEY.BACK); e.step(300);
  shiftMenu(e); assert.equal(menuSet(e, "All screens", -1), "EXTENDRR"); e.step(600); assert.equal(menu(e).open, true, "the menu stays"); assert.ok(menuRow(e, "Screen")); assert.equal(menu(e).value, "CDJ VIEW");
});

test("start = stock in ExtendRR.txt: nothing of ours is up, whatever view says; SHIFT + MENU opens the menu", async () => {
  const e = await start((text) => text.replace(/^start = .*$/m, "start = stock")); press(e, KEY.MENU); e.step(300); assert.equal(menu(e).open, false);
  shiftMenu(e); e.step(200); assert.ok(menu(e).open); assert.ok(menuRow(e, "All screens")); assert.equal(menu(e).value, "STOCK"); assert.ok(menuRow(e, "Screen")); assert.equal(menu(e).value, "STOCK");
});

test("Menu size FULL SCREEN / SMALL is the first row of This menu, waits for PUSH, and the cursor stays on it", async () => {
  const e = await start((text) => text.replace("view = cdj view", "view = player")); openMenu(e); assert.ok(menuRow(e, "Menu", "this menu"));
  assert.equal(menu(e).page, "this menu"); assert.equal(e.menu.menuRows(MENU_PAGES.indexOf("this menu")).filter(Boolean)[0], "Menu size");
  press(e, KEY.KNOB); e.key(KEY.KNOB, 0, OP.TURN, 1); e.step(400); assert.deepEqual(size(e), [800, 480], "only offered: nothing changes yet"); assert.equal(menu(e).label, "Menu size");
  press(e, KEY.BACK); e.step(400); assert.deepEqual(size(e), [800, 480], "BACK: as it was"); assert.equal(menu(e).label, "Menu size");
  assert.equal(menuRow(e, "See-through", "this menu"), false, "nothing to see through");
  assert.equal(menuSet(e, "Menu", 1), "SMALL"); e.step(400); assert.equal(menu(e).label, "Menu size"); assert.ok(menuRow(e, "See-through", "this menu"));
  assert.equal(menuSet(e, "Menu", -1), "FULL SCREEN"); e.step(400); assert.deepEqual(size(e), [800, 480]);
});

test("the player's UTILITY and its list from the menu: ours steps aside and is back after them, on that row", async () => {
  for (const [label, back] of [["UTILITY", KEY.MENU], ["Stock song list", KEY.BROWSE]]) {
    const e = await start(); openMenu(e); assert.ok(menuRow(e, label), label); press(e, KEY.KNOB); e.step(800);
    assert.equal(menu(e).open, false, label); assert.ok(logged(e).some((line) => line.startsWith(`MENU_VISIT_PLAYER ${label} rc=0`)), label);
    assert.ok(!e.screenState().overlay || e.screenState().overlay.name !== "cdjview", label);
    press(e, back); e.step(1500); assert.deepEqual([menu(e).open, menu(e).label], [true, label]);
  }
});

test("Credits: the names, and BACK leads back to Help", async () => {
  const e = await start(); openMenu(e); assert.ok(menuRow(e, "Credits")); press(e, KEY.KNOB); e.step(300); assert.equal(menu(e).page, "credits");
  const all = e.menu.texts().map((text) => text.text).join(" ");
  for (const who of ["Nic Pittman", "RRMODS by Johan Li and contributors", "asis2-debug", "XZ Mods", "dr_flac", "TJpgDec", "Inter"]) assert.ok(all.includes(who), who);
  press(e, KEY.KNOB); e.key(KEY.KNOB, 0, OP.TURN, 1); e.step(200); assert.equal(menu(e).page, "credits"); press(e, KEY.BACK); e.step(200); assert.equal(menu(e).page, "credits"); press(e, KEY.BACK); e.step(200); assert.equal(menu(e).page, "help");
});

test("All screens = STOCK says at once that MENU is the stock one now, and what brings ours back; and that is so", async () => {
  const e = await start(); press(e, KEY.MENU); e.step(400); assert.equal(menu(e).open, true); assert.ok(menuRow(e, "All screens"));
  const help = () => e.menu.texts().map((text) => text.text).join(" ");
  assert.match(help(), /STOCK: stock decks, song list and MENU/); press(e, KEY.KNOB); turn(e, 1); press(e, KEY.KNOB); e.step(400);
  assert.deepEqual([menu(e).open, menu(e).value], [true, "STOCK"]); assert.match(help(), /Now MENU opens the stock menu.*SHIFT \+ MENU: back to this menu/);
  withShift(e, () => press(e, KEY.MENU)); e.step(400); assert.equal(menu(e).open, false); withShift(e, () => press(e, KEY.MENU)); e.step(400); assert.equal(menu(e).open, true, "SHIFT + MENU opens it");
});
