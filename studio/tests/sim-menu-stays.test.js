/* No screen of ours goes by itself: menu, guide, tests, terminal, live log, look inside, info and the song list are there until somebody
 * leaves them (source/src/mods/menu/menu.c). Only the player's own message or page takes one away, and then it comes back where it was
 * (aside.c). LOAD loads, and the menu stays. Through the production C.
 *
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, press, openMenu, menuRow, turn, withShift, logged, source, KEY, OP, RELEASE } from "./fixtures/sim.mjs";

const start = async (lines = "") => { const engine = await boot("", { config: `${RELEASE.replace("splash = explode", "splash = off")}\n${lines}` }); engine.step(1500); return engine; };
const menu = (engine) => engine.snapshot().menu, at = (engine) => [menu(engine).open, menu(engine).page, menu(engine).label];
const says = (engine, place, number) => { engine.menu.api.studio_says(place, number); engine.step(400); };
const LINE = 4, BOX = 3, ASKS = 324, UNKNOWN = 212;
const name = (engine) => engine.screenState().overlay?.name;
const pages = [["Menu style", null], ["Guide", "guide"], ["File browser", null], ["Terminal", null], ["Look inside", null], ["Live log", null], ["Info", null], ["EQ and knobs", null]];

for (const size of ["full screen", "small"]) test(`${size}: every page is still there after a long time without a key`, async () => {
  const engine = await start(`menu_size = ${size}\n`); let seen = 0; openMenu(engine);
  for (const [label] of pages) {
    if (!menu(engine).open) openMenu(engine);
    if (!menuRow(engine, label)) continue;
    if (label !== "Menu style") { press(engine, KEY.KNOB); engine.step(300); }
    const was = at(engine); engine.step(400000); assert.deepEqual(at(engine), was, label); assert.ok(was[0], label); seen += 1;
    assert.equal(engine.key(KEY.KNOB, 0, OP.TURN, 1), true, `${label}: the knob is still the menu's`); engine.step(30);
    withShift(engine, () => press(engine, KEY.BACK)); engine.step(300); assert.equal(menu(engine).open, false);
  }
  assert.ok(seen >= 3, `${seen} pages`);
});

for (const [what, place, number] of [["a box that asks", BOX, ASKS], ["a line nobody knows", LINE, UNKNOWN]]) test(`${what}: the menu makes way, and is back on its row once it is gone`, async () => {
  const engine = await start(); openMenu(engine); assert.ok(menuRow(engine, "Menu style")); const was = at(engine);
  says(engine, place, number); assert.equal(menu(engine).open, false, "it makes way");
  assert.equal(engine.key(KEY.BACK, 0, OP.DOWN), false, "BACK is the answer to it"); engine.key(KEY.BACK, 0, OP.UP);
  engine.step(20000); assert.equal(menu(engine).open, false, "as long as it stands");
  says(engine, place, 0); engine.step(600); assert.deepEqual(at(engine), was, "back where it was");
  assert.ok(logged(engine).some((line) => /^ASIDE .*our menu is back/.test(line)));
});

test("two boxes, one after the other: one way back, after the last", async () => {
  const engine = await start(); openMenu(engine); says(engine, BOX, ASKS); engine.menu.api.studio_says(BOX, 0); engine.step(100); says(engine, BOX, 322); assert.equal(menu(engine).open, false);
  says(engine, BOX, 0); engine.step(600); assert.equal(menu(engine).open, true); assert.equal(logged(engine).filter((line) => /^ASIDE .*back/.test(line)).length, 1);
});

test("the song list too, and a song in it is still the one", async () => {
  const engine = await start("browser = mods\n"); press(engine, KEY.BROWSE); engine.step(800); assert.equal(name(engine), "browser"); turn(engine, 1); const was = engine.screenState().overlay.pixels.slice();
  says(engine, BOX, ASKS); assert.notEqual(name(engine), "browser"); says(engine, BOX, 0); engine.step(800); assert.equal(name(engine), "browser");
  assert.deepEqual(engine.screenState().overlay.pixels.slice(0, 800 * 200), was.slice(0, 800 * 200), "the same picture");
});

test("somebody went elsewhere while the box stood, or left everything: it does not come back", async () => {
  for (const [how, leave] of [["a source button", (e) => press(e, KEY.SOURCE_LAST)], ["SHIFT + BACK", (e) => withShift(e, () => press(e, KEY.BACK))], ["BROWSE", (e) => press(e, KEY.BROWSE)]]) {
    const engine = await start(); openMenu(engine); says(engine, BOX, ASKS); leave(engine); says(engine, BOX, 0); engine.step(3000);
    assert.equal(menu(engine).open, false, `${how}: ${logged(engine).slice(-6).join(" | ")}`);
  }
});

test("LOAD loads, and the menu stays where it is", async () => {
  const engine = await start(); openMenu(engine); assert.ok(menuRow(engine, "Menu style")); const was = at(engine);
  for (const deck of [1, 2]) { assert.equal(engine.key(KEY.LOAD, deck, OP.DOWN), false, "the player has the key"); engine.step(30); engine.key(KEY.LOAD, deck, OP.UP); engine.step(3000); assert.deepEqual(at(engine), was, `LOAD ${deck}`); }
});

test("no source names a time after which a page of ours goes", () => {
  for (const file of ["mods/menu/menu.c", "mods/menu/menu_keys.c", "mods/menu/menu_says.c", "mods/guide/guide_page.c", "mods/terminal/term_page.c", "mods/lookinside/li_page.c", "mods/tests/tests_live.c"]) assert.doesNotMatch(source(file), /\bIDLE_MS|\bKEEP_MS|\bSURE\b/, file);
});
