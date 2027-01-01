/* Lock settings (club_lock) on the simulator: no setting changes by accident, what is played with stays free, and the way out is the row itself
 * (source/src/mods/menu/settings.c set_locked).
 *
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, press, turn, openMenu, menuRow, logged, KEY } from "./fixtures/sim.mjs";

const value = (engine) => engine.snapshot().menu.value.toLowerCase();
const push = (engine) => { press(engine, KEY.KNOB); engine.step(300); };
const locked = (engine) => logged(engine).filter((line) => line.startsWith("MENU_LOCKED")).length;

test("locked: a switch, a choice and a setting of the player stay as they are, and the log says why", async () => {
  const engine = await boot("club_lock = locked\n"); openMenu(engine);
  for (const [i, row] of ["SHIFT help", "Deck colours", "Quantize"].entries()) {
    assert.ok(menuRow(engine, row), row); const before = value(engine);
    push(engine); turn(engine, -1); turn(engine, 1); press(engine, KEY.KNOB); engine.step(300);
    assert.equal(value(engine), before, row); assert.equal(locked(engine), 2 * (i + 1), row);
  }
  assert.ok(!logged(engine).some((line) => /^MENU_SET /.test(line)), "nothing was set");
});

test("locked: Screen, Radio and All mods go on working", async () => {
  const engine = await boot("club_lock = locked\n"); openMenu(engine);
  assert.ok(menuRow(engine, "Screen")); push(engine); turn(engine, 1); push(engine);
  assert.ok(logged(engine).some((line) => /^MENU_SET Screen -> .* rc=0/.test(line)), "Screen"); assert.equal(locked(engine), 0);
  if (!engine.snapshot().menu.open) openMenu(engine);
  assert.ok(menuRow(engine, "All mods")); push(engine); assert.ok(logged(engine).some((line) => /^MENU_SET All mods -> OFF rc=0/.test(line)), "All mods");
});

test("the row unlocks it again with one PUSH, as every switch", async () => {
  const engine = await boot("club_lock = locked\n"); openMenu(engine);
  assert.ok(menuRow(engine, "Lock settings")); assert.equal(value(engine), "on"); push(engine); assert.equal(value(engine), "off");
  assert.ok(menuRow(engine, "SHIFT help")); push(engine); assert.equal(value(engine), "off", "now it changes"); assert.equal(locked(engine), 0);
  assert.ok(menuRow(engine, "Lock settings")); push(engine); assert.equal(value(engine), "on"); assert.ok(logged(engine).some((line) => line.startsWith("SETTING club_lock = locked")), "ExtendRR.txt has its old words for it");
});

test("as delivered it is off", async () => {
  const engine = await boot(""); openMenu(engine); assert.ok(menuRow(engine, "Lock settings")); assert.equal(value(engine), "off");
});
