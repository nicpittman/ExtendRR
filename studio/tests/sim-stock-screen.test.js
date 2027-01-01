/* STOCK_SCREEN (source/src/mods/menu/stockscreen.c): one line in the log when the player shows another of its own screens, with the last
 * keys and who had them, so that a stock page which nobody asked for can be explained afterwards.
 *
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, withShift, press, logged, SHIPPED, KEY } from "./fixtures/sim.mjs";

const start = async () => { const engine = await boot("", { config: SHIPPED.replace("splash = explode", "splash = off"), asIs: true }); engine.step(5000); return engine; };
const lines = (engine) => logged(engine).filter((line) => line.startsWith("STOCK_SCREEN "));

test("SHIFT + BROWSE and back: a line each, with the key, how long ago and who had it", async () => {
  const engine = await start(), before = lines(engine).length;
  withShift(engine, () => press(engine, KEY.BROWSE)); engine.step(600);
  const there = lines(engine).slice(before); assert.equal(there.length, 1, there.join("\n"));
  assert.match(there[0], /^STOCK_SCREEN PLAY -> BROWSE, ours: [^;]+; BROWSE \d+ ms before, went to the player/);
  withShift(engine, () => press(engine, KEY.BROWSE)); engine.step(600);
  assert.match(lines(engine).at(-1), /^STOCK_SCREEN BROWSE -> PLAY, ours: [^;]+; BROWSE \d+ ms before/); assert.equal(lines(engine).length, before + 2);
});

test("our own list and menu are no stock screens: no line", async () => {
  const engine = await start(), before = lines(engine).length;
  for (const key of [KEY.BROWSE, KEY.BACK, KEY.MENU, KEY.MENU]) { press(engine, key); engine.step(500); }
  engine.step(20000); assert.equal(lines(engine).length, before, lines(engine).join("\n"));
});
