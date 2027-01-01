/* PUSH on a song in the MODS browser asks which deck (src/mods/browse/browser.c), as the player's own list does:
 * PUSH again is deck 1. With 2 decks; with 3 as shipped: sim-push-loads.test.js. Skipped where the browser has no such box. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, logged, press, turn, source, KEY, RELEASE } from "./fixtures/sim.mjs";

const skip = /brl_load/.test(source("mods/browse/browser.c")) ? false : "this version of the browser has no load box";
const start = async (style) => {
  const engine = await boot("", { config: `${RELEASE.replace("splash = explode", "splash = off").replace(/^(cdjview|visualiser|view|browser|menu_style|deckc_decks) = .*$/gm, "")}\nbrowser = mods\ndeckc_decks = 2 decks\nmenu_style = ${style}\n` });
  for (const deck of engine.decks) deck.playing = false;
  engine.step(2500);
  press(engine, KEY.BROWSE); engine.step(300);
  press(engine, KEY.KNOB); engine.step(200); press(engine, KEY.KNOB); engine.step(200);        /* USB1, TRACK */
  return engine;
};
const list = (engine) => engine.screenState().overlay.pixels.join();
const loaded = (engine, deck) => logged(engine).filter((line) => line.startsWith(`BRW_LOAD deck=${deck} confirmed`)).length;

test("PUSH, PUSH loads deck 1; one turn in between: deck 2; BACK closes the box", { skip }, async () => {
  const engine = await start("professional"), before = list(engine);
  press(engine, KEY.KNOB); engine.step(200); const box = list(engine); assert.notEqual(box, before);
  turn(engine, 1); engine.step(100); assert.notEqual(list(engine), box, "the other line");
  press(engine, KEY.BACK); engine.step(200); assert.equal(list(engine), before, "closed: exactly as before, the knob did not move the list");
  press(engine, KEY.KNOB); engine.step(200); press(engine, KEY.KNOB); engine.step(1200); assert.deepEqual([loaded(engine, 1), loaded(engine, 2)], [1, 0]);
  press(engine, KEY.KNOB); engine.step(200); turn(engine, 1); engine.step(60); press(engine, KEY.KNOB); engine.step(1200); assert.deepEqual([loaded(engine, 1), loaded(engine, 2)], [1, 1]);
});

test("original: PUSH says which buttons load, as before", { skip }, async () => {
  const engine = await start("original");
  press(engine, KEY.KNOB); engine.step(200); press(engine, KEY.KNOB); engine.step(1200); assert.deepEqual([loaded(engine, 1), loaded(engine, 2)], [0, 0]);
});
