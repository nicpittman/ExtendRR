/* Tempo ranges (src/mods/tempo) through the production C, on Studio's player: the button's four steps, when a change
 * starts, All mods, and that CDJ View names the real range. Skipped for a version of ExtendRR without the module. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, hasModule, logged, menuRow, openMenu, press, turn, source, KEY, RELEASE } from "./fixtures/sim.mjs";

const skip = hasModule("tempo") ? false : "this version of ExtendRR has no tempo module";
const start = async (lines) => {
  const engine = await boot("", { config: `${RELEASE}\nsplash = off\n${lines}` });
  engine.step(1500);
  return engine;
};
const stop = (engine) => { for (const deck of engine.decks) { deck.playing = false; deck.sync = false; } engine.step(800); };
/** The tempo in % at the end of the slider, for the button's four positions. */
const ends = (engine) => {
  const deck = engine.decks[0];
  deck.tempo = 1;
  return [0, 1, 2, 3].map((position) => { deck.range = position; engine.step(20); return engine.snapshot().decks[0].pitch; });
};
const STOCK = [6, 10, 16, 100];

test("no setting: the player's own ranges, and not a word of the module's in the log", { skip }, async () => {
  const engine = await start("");
  stop(engine);
  assert.deepEqual(ends(engine), STOCK);
  assert.ok(!logged(engine).some((line) => /^TEMPO_(SET|WAIT|REFUSED)/.test(line)));
});

test("4,8,16,50 starts once both decks are stopped, never under a playing track", { skip }, async () => {
  const engine = await start("tempo_ranges = 4,8,16,50\n");
  for (const deck of engine.decks) { deck.playing = true; deck.sync = false; }
  engine.step(1000);
  assert.deepEqual(engine.menu.tempoRanges(), STOCK);
  assert.ok(logged(engine).some((line) => line.startsWith("TEMPO_WAIT")));
  stop(engine);
  assert.deepEqual(engine.menu.tempoRanges(), [4, 8, 16, 50]);
  assert.deepEqual(ends(engine), [4, 8, 16, 50]);
  engine.decks[0].range = 1; engine.step(20);
  assert.equal(engine.snapshot().decks[0].range, 8, "the screen is told 8, for which it has no picture");
});

test("a list it cannot use is refused in one line", { skip }, async () => {
  const engine = await start("tempo_ranges = 8,4,16,50\n");
  stop(engine);
  assert.deepEqual(ends(engine), STOCK);
  assert.equal(logged(engine).filter((line) => line.startsWith("TEMPO_REFUSED")).length, 1);
});

test("All mods off gives the player's ranges back, on again brings ours", { skip: skip || (/\bxrr_mods_on\b/.test(source("core/xrr.h")) ? false : "no main switch") }, async () => {
  const engine = await start("tempo_ranges = 4,8,16,50\n");
  stop(engine);
  openMenu(engine);
  assert.ok(menuRow(engine, "All mods"));
  press(engine, KEY.KNOB); engine.step(1000);
  assert.deepEqual(ends(engine), STOCK);
  press(engine, KEY.KNOB); engine.step(1000);
  assert.deepEqual(ends(engine), [4, 8, 16, 50]);
});

test("one range of your own, dialled in the menu: it takes the place of the nearest step", { skip }, async () => {
  const engine = await start("tempo_ranges = off\n");
  stop(engine);
  openMenu(engine); assert.ok(menuRow(engine, "Own tempo range")); press(engine, KEY.KNOB);
  for (let i = 0; i < 12; i += 1) turn(engine, 1);
  assert.equal(engine.snapshot().menu.value, "12%");
  press(engine, KEY.KNOB); engine.step(1000);
  assert.deepEqual(ends(engine), [6, 12, 16, 100]);
  press(engine, KEY.KNOB); for (let i = 0; i < 10; i += 1) turn(engine, 1); press(engine, KEY.KNOB); engine.step(1000);
  assert.deepEqual(ends(engine), [6, 10, 22, 100]);
  press(engine, KEY.KNOB); for (let i = 0; i < 30; i += 1) turn(engine, -20); press(engine, KEY.KNOB); engine.step(1000);
  assert.deepEqual(ends(engine), STOCK, "off again");
});
