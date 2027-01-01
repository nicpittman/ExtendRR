/* Gate cue: a hot cue on a standing deck plays while its pad is held, as a DJ uses it (source/src/mods/hotcue). */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, logged, KEY, RELEASE } from "./fixtures/sim.mjs";
import { OP } from "../sim/input.js";

const quiet = RELEASE.replace("splash = explode", "splash = off").replace(/^gate_cue = .*$/gm, "");
const start = async (lines) => {
  const engine = await boot("", { config: `${quiet}\n${lines}` });
  engine.step(2500);
  for (const deck of engine.decks) { deck.playing = false; deck.hotCues[1] = 30000; deck.hotCues[5] = 60000; deck.positionMs = 5000; }
  engine.step(200);
  return engine;
};
const pad = (engine, n, op, deck = 0) => engine.key(KEY.PAD1 + n, deck + 1, op);
const near = (deck, ms) => Math.abs(deck.positionMs - ms) < 1;

test("held: it plays; let go: the deck stands at the hot cue again; off: it plays on", async () => {
  const engine = await start("gate_cue = on\n"), deck = engine.decks[0];
  pad(engine, 1, OP.DOWN); engine.step(400);
  assert.ok(deck.playing && deck.positionMs > 30300, `it plays, at ${deck.positionMs}`);
  pad(engine, 1, OP.UP); engine.step(100);
  assert.ok(!deck.playing && near(deck, 30000), `it stands at the hot cue, at ${deck.positionMs}`);
  assert.ok(logged(engine).some((line) => /GATE deck 1: let go/.test(line)));
  const plain = await start(""); pad(plain, 1, OP.DOWN); plain.step(300); pad(plain, 1, OP.UP); plain.step(300);
  assert.equal(plain.decks[0].playing, true);
});

test("PLAY while the pad is held: it plays on; the second page of pads on deck 2 has its own hot cues", async () => {
  const engine = await start("gate_cue = on\n"), [one, two] = engine.decks;
  pad(engine, 1, OP.DOWN); engine.step(200); engine.player("play", 0); engine.step(100); pad(engine, 1, OP.UP); engine.step(1000);
  assert.equal(one.playing, true);
  two.pages["hot-cue"] = 2; engine.step(50);
  pad(engine, 1, OP.DOWN, 1); engine.step(200); assert.ok(two.playing && two.positionMs > 60100);
  pad(engine, 1, OP.UP, 1); engine.step(100); assert.ok(!two.playing && near(two, 60000), `at ${two.positionMs}`);
});

test("a deck that plays already, or has SLIP on, or a pad that stores a new hot cue: as without it", async () => {
  const engine = await start("gate_cue = on\n"), [one, two] = engine.decks;
  one.playing = true; engine.step(50); pad(engine, 1, OP.DOWN); engine.step(200); pad(engine, 1, OP.UP); engine.step(200);
  assert.equal(one.playing, true);
  engine.key(KEY.SHIFT, 2, OP.DOWN); engine.key(KEY.CUE_MEMORY, 2, OP.DOWN); engine.key(KEY.CUE_MEMORY, 2, OP.UP); engine.key(KEY.SHIFT, 2, OP.UP); engine.step(50);
  assert.equal(two.slip, true, "SHIFT + MEMORY: SLIP is on");
  pad(engine, 1, OP.DOWN, 1); engine.step(200); pad(engine, 1, OP.UP, 1); engine.step(200);
  assert.equal(two.playing, true);
  one.playing = false; one.positionMs = 7000; engine.step(50); pad(engine, 2, OP.DOWN); engine.step(200); pad(engine, 2, OP.UP); engine.step(200);
  assert.ok(!one.playing && one.hotCues[2] != null && near(one, 7000));
});
