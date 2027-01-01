/* INFO on a row of the MODS menu opens the guide at what it says about that row, and INFO or BACK there leads back to the row
 * (source/src/mods/menu/menu.c, mods/guide). MENU and SHIFT + BACK close the menu from everywhere. Through the production C.
 *
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, hasSource, press, openMenu, menuRow, turn, withShift, KEY, RELEASE } from "./fixtures/sim.mjs";

const skip = hasSource("guide_page.c") ? false : "this version has no guide";
const start = async (lines = "") => { const engine = await boot("", { config: `${RELEASE.replace("splash = explode", "splash = off")}\n${lines}` }); engine.step(1500); return engine; };
const menu = (engine) => engine.snapshot().menu, at = (engine) => [menu(engine).page, menu(engine).id];

for (const size of ["full screen", "small"]) for (const back of ["INFO", "BACK"]) test(`${size}: INFO on a row: the guide says what it is, ${back} leads back to the row`, { skip }, async () => {
  const engine = await start(`menu_size = ${size}\n`); openMenu(engine);
  for (const [label, page] of [["Keys for screens", "screens"], ["See-through", "this menu"], ["Menu style", "this menu"]]) {
    if (!menuRow(engine, label, page)) continue;
    const was = at(engine); press(engine, KEY.INFO); engine.step(100);
    assert.equal(menu(engine).page, "guide", label); assert.ok(menu(engine).open);
    press(engine, KEY[back]); engine.step(100); assert.deepEqual(at(engine), was, label);
  }
  menuRow(engine, "Menu style", "this menu"); press(engine, KEY.KNOB); turn(engine, -1); assert.ok(menu(engine).editing);
  press(engine, KEY.INFO); engine.step(100); assert.equal(menu(engine).page, "guide"); press(engine, KEY[back]); engine.step(100);
  assert.deepEqual([menu(engine).editing, ...at(engine)], [false, "this menu", "Menu style"], "a choice that was not taken is dropped");
});

const NAVY = (32 >> 3) << 11 | (58 >> 2) << 5 | 134 >> 3;
test("menu and song list: the title bar is navy, and the choice that is ours is called ExtendRR", { skip }, async () => {
  for (const size of ["full screen", "small"]) {
    const engine = await start(`menu_size = ${size}\nmenu_style = professional\nbrowser = mods\n`); openMenu(engine); assert.ok(menuRow(engine, "All screens")); engine.step(200);
    const top = () => { const { pixels, w } = engine.screenState().overlay; return pixels[6 * w + 6]; };
    assert.equal(top(), NAVY, size); assert.equal(menu(engine).value, "EXTENDRR"); assert.ok(menuRow(engine, "Song list")); assert.equal(menu(engine).value, "EXTENDRR");
    withShift(engine, () => press(engine, KEY.BACK)); engine.step(400); press(engine, KEY.BROWSE); engine.step(600); assert.equal(top(), NAVY, "the list");
  }
});

test("the guide's own row: BACK still leads to it, not to a row it was once asked from", { skip }, async () => {
  const engine = await start(); openMenu(engine); assert.ok(menuRow(engine, "Menu style", "this menu")); press(engine, KEY.INFO); engine.step(100); press(engine, KEY.INFO); engine.step(100);
  assert.ok(menuRow(engine, "Guide")); press(engine, KEY.KNOB); engine.step(100); assert.equal(menu(engine).page, "guide");
  press(engine, KEY.BACK); engine.step(100); assert.deepEqual(at(engine), ["help", "Guide"]);
});

for (const keys of ["extendrr", "stock"]) test(`screen_keys = ${keys}: MENU and SHIFT + BACK close it, also from the guide`, { skip }, async () => {
  const engine = await start(`screen_keys = ${keys}\nmenu_opens = last place\n`), key = () => { if (keys === "stock") withShift(engine, () => press(engine, KEY.MENU)); else press(engine, KEY.MENU); engine.step(400); };
  for (const close of [key, () => withShift(engine, () => press(engine, KEY.BACK))]) {
    key(); assert.ok(menu(engine).open); assert.ok(menuRow(engine, "Menu style", "this menu")); press(engine, KEY.INFO); engine.step(100);
    assert.equal(menu(engine).page, "guide"); close(); engine.step(400); assert.equal(menu(engine).open, false);
    key(); assert.equal(menu(engine).page, "guide", "where it was left"); press(engine, KEY.BACK); engine.step(100); assert.deepEqual(at(engine), ["this menu", "Menu style"], "and there it goes on");
    close(); engine.step(400); assert.equal(menu(engine).open, false);
  }
});
