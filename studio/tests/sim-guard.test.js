/* Tempo slider guard: a bump against the slider of a playing deck does nothing, a clear move does (source/src/mods/guard). */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, logged, RELEASE } from "./fixtures/sim.mjs";

const quiet = RELEASE.replace("splash = explode", "splash = off").replace(/^tempo_guard = .*$/gm, "");
const start = async (lines) => {
  const engine = await boot("", { config: `${quiet}\n${lines}` });
  engine.step(2500);
  engine.decks[0].playing = true; engine.player("tempo", 0, 0.3); engine.step(11000);
  return engine;
};
const slide = (engine, from, to) => { for (let i = 1; i <= 40; i++) { engine.player("tempo", 0, i === 40 ? to : from + (to - from) * i / 40); engine.step(15); } return engine.decks[0].tempo; };
const near = (a, b) => Math.abs(a - b) < 0.0005;

test("after its rest a bump does nothing; a clear move takes the tempo along, in small steps", async () => {
  const engine = await start("tempo_guard = 10\n");
  assert.ok(near(slide(engine, 0.3, 0.335), 0.3)); assert.ok(near(slide(engine, 0.335, 0.3), 0.3), "put back");
  let largest = 0, was = engine.decks[0].tempo;
  for (let v = 0.3; v < 0.6; v += 0.003) { engine.player("tempo", 0, v); engine.step(15); largest = Math.max(largest, Math.abs(engine.decks[0].tempo - was)); was = engine.decks[0].tempo; }
  assert.ok(largest < 0.0091, `largest step ${largest}`); assert.ok(Math.abs(was - 0.6) < 0.004, `it caught up: ${was}`);
  assert.ok(logged(engine).some((line) => /TGUARD deck 1: the slider was moved/.test(line)));
});

test("off, or on a deck that stands: the slider is followed at once", async () => {
  const plain = await start(""); assert.ok(near(slide(plain, 0.3, 0.31), 0.31));
  const engine = await start("tempo_guard = 10\n"); engine.decks[0].playing = false; engine.step(100);
  assert.ok(near(slide(engine, 0.3, 0.31), 0.31));
});
