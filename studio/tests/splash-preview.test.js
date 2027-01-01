/* The power-on picture in Configure, without a page: from its beginning to its end, one picture at a time and back again. */
import test from "node:test";
import assert from "node:assert/strict";
import { bundled, SHIPPED } from "./fixtures/sim.mjs";
import { createMenu } from "../sim/menu-host.js";
import { StudioEngine } from "../sim/engine.js";
import { RATE, SplashRun } from "../js/splash-preview.js";

const make = async (lines = "") => {
  const engine = new StudioEngine(await createMenu(bundled));
  return new SplashRun(() => engine.reset({ config: `${SHIPPED.replace(/^splash_playing = .*$/m, "splash_playing = full")}\ntips = off\n${lines}\n` })).measure();
};
const pixels = (run) => Buffer.from(run.engine.screenState().overlay.pixels.buffer).toString("base64");

test("it stands on its first picture, goes on, comes back to the same one, and ends", async () => {
  const run = await make();
  assert.ok(run.first > 0 && run.last - run.first > 3 * RATE && run.last - run.first < 5.2 * RATE, `${run.first} to ${run.last}`);
  assert.equal(run.at, run.first); assert.equal(run.words, `0.0 of ${((run.last - run.first) / RATE).toFixed(1)} s`);
  run.go(run.first + 40); const there = pixels(run);
  run.go(run.first + 41); assert.ok(pixels(run) !== there, "one picture on"); run.go(run.first + 40); assert.ok(pixels(run) === there, "one back: the same picture");
  run.go(9999); assert.equal(run.at, run.end); assert.match(run.words, /^Over after [45]\.\d s$/); assert.ok(!run.engine.menu.film);
});

test("the small card has its own length, and instant has nothing to show", async () => {
  const card = await make("splash = simple"); assert.ok(Math.abs((card.last - card.first) / RATE - 3) < .3); assert.ok(!card.engine.menu.film);
  const none = await make("splash = instant"); assert.equal(none.first, 0); assert.match(none.words, /^No picture/); assert.equal(none.go(50).at, none.at);
});
