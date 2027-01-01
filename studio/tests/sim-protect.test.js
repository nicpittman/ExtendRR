/* Hot cue protection: SHIFT + pad deletes a stored hot cue only when it comes twice (source/src/mods/hotcue). */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, logged, KEY, RELEASE } from "./fixtures/sim.mjs";
import { OP } from "../sim/input.js";

const quiet = RELEASE.replace("splash = explode", "splash = off").replace(/^hotcue_protect = .*$/gm, "");
const start = async (lines) => {
  const engine = await boot("", { config: `${quiet}\n${lines}` });
  engine.step(2500);
  for (const deck of engine.decks) { deck.playing = false; deck.hotCues[1] = 30000; deck.positionMs = 5000; }
  engine.step(200);
  return engine;
};
const tap = (engine, id, deck) => { engine.key(id, deck + 1, OP.DOWN); engine.key(id, deck + 1, OP.UP); };
/* the line's ground, amber, in the box at the top right */
const amber = (engine) => {
  const o = engine.screenState().overlay; if (!o || o.y !== 0 || o.x + o.w !== 800) return 0;
  let n = 0;
  for (const v of o.pixels) if (v === ((255 >> 3) << 11 | (190 >> 2) << 5)) n++;
  return n;
};

test("SHIFT + pad once: the hot cue stays and a line asks; twice: it is deleted and the line goes", async () => {
  const engine = await start("hotcue_protect = on\n"), deck = engine.decks[0];
  engine.key(KEY.SHIFT, 1, OP.DOWN); tap(engine, KEY.PAD1 + 1, 0); engine.step(400);
  assert.equal(deck.hotCues[1], 30000);
  assert.ok(amber(engine) > 6000, `the line is on the screen (${amber(engine)} pixels)`);
  tap(engine, KEY.PAD1 + 1, 0); engine.step(500);
  assert.equal(deck.hotCues[1], null); assert.equal(amber(engine), 0, "the line is gone");
  assert.ok(logged(engine).some((line) => /PROTECT deck 1: again after \d+ ms, the player deletes hot cue B/.test(line)));
});

test("too late is a first press again, a pad without SHIFT plays, and without the setting one press deletes", async () => {
  const engine = await start("hotcue_protect = on\n"), [one, two] = engine.decks;
  engine.key(KEY.SHIFT, 1, OP.DOWN); tap(engine, KEY.PAD1 + 1, 0); engine.step(2300);
  assert.equal(amber(engine), 0, "the line went by itself"); tap(engine, KEY.PAD1 + 1, 0); engine.step(100);
  assert.equal(one.hotCues[1], 30000);
  tap(engine, KEY.PAD1 + 1, 1); assert.equal(two.playing, true, "deck 2, without its SHIFT");
  const plain = await start(""); plain.key(KEY.SHIFT, 1, OP.DOWN); tap(plain, KEY.PAD1 + 1, 0); plain.step(100);
  assert.equal(plain.decks[0].hotCues[1], null);
});
