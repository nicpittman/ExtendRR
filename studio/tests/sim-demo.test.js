/* Demo mode (source/src/mods/demo) on Studio's player: the whole round, its keys, and that it leaves nothing behind.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, hasModule, logged, menuRow, openMenu, press, turn, KEY, OP, RELEASE } from "./fixtures/sim.mjs";

const skip = hasModule("demo") ? false : "this version of ExtendRR has no demo";
const start = async (lines, playing = true) => {
  const keys = lines.split("\n").map((line) => line.split(" = ")[0]).filter(Boolean);
  let config = RELEASE.replace("splash = explode", "splash = off");
  for (const key of keys) config = config.replace(new RegExp(`^${key} = .*$`, "m"), "");
  const engine = await boot("", { config: `${config}\n${lines}` });
  if (!playing) for (const deck of [0, 1]) if (engine.decks[deck].playing) engine.player("play", deck);
  engine.step(1500); return engine;
};
const px = (engine) => { const o = engine.screenState().overlay; return o && o.w === 800 && o.h === 480 ? Buffer.from(new Uint16Array(o.pixels).buffer) : null; };
const has = (engine, pattern) => logged(engine).filter((line) => pattern.test(line)).length;
const bar = (engine) => px(engine)?.subarray(800 * 2 * 459);      /* the line at the bottom: which one it is */

for (const playing of [true, false]) test(`the whole round, ${playing ? "with a song" : "nothing plays"}`, { skip }, async () => {
  const engine = await start(playing ? "demo = start" : "demo = when idle\ndemo_idle_ms = 1000", playing);
  if (!playing) engine.step(3000);
  const settings = () => logged(engine).filter((line) => /^SETTING /.test(line)).join("\n"), before = settings();
  const seen = new Set();
  for (let s = 0; s < 420; s += 1) { const now = px(engine); assert.ok(now, `on the screen after ${s} s`); seen.add(bar(engine).subarray(0, 1600 * 20).toString("base64")); engine.step(1000); }
  assert.ok(seen.size > 100, `${seen.size} different lines at the bottom`);
  assert.equal(settings(), before, "no setting changed");
  press(engine, KEY.BACK); engine.step(600);
  assert.equal(px(engine), null); assert.equal(has(engine, /^DEMO showed (3[5-9]|[4-9]\d) scenes/), 1, logged(engine).filter((line) => /^DEMO/.test(line)).join("\n"));
  assert.equal(has(engine, /^DEMO_REFUSED|^DEMO ends: no memory|^ARCADE scores saved/), 0);
});

test("turn, push, BACK; any other key is the player's and ends it", { skip }, async () => {
  let engine = await start("demo = start"); const first = bar(engine).toString("base64");
  assert.equal(engine.key(KEY.KNOB, 0, OP.TURN, 1), true); engine.step(700); assert.notEqual(bar(engine).toString("base64"), first);
  press(engine, KEY.KNOB); engine.step(900); assert.ok(px(engine), "CDJ View"); assert.equal(has(engine, /^SETTING view = cdj view/), 1); assert.equal(has(engine, /^DEMO ends: PUSH/), 1);
  engine = await start("demo = start"); assert.equal(engine.key(KEY.PLAY, 1, OP.DOWN), false); assert.equal(engine.key(KEY.PLAY, 1, OP.UP), false); engine.step(600); assert.equal(px(engine), null);
  engine = await start("demo = start"); engine.key(KEY.KNOB, 0, OP.TURN, -1); engine.step(700); press(engine, KEY.KNOB); engine.step(500); assert.equal(engine.snapshot().menu.open, true, "the last one is the menu's");
  engine = await start("demo = start"); for (let i = 0; i < 2; i += 1) turn(engine, -1); engine.step(600); press(engine, KEY.KNOB); engine.step(600); assert.equal(engine.snapshot().menu.page, "info", "what it shows is where PUSH leads");
});

test("from the menu: START closes it, the row is OFF again afterwards", { skip }, async () => {
  const engine = await start("demo = off"); openMenu(engine); assert.ok(menuRow(engine, "Demo")); press(engine, KEY.KNOB); engine.step(100); turn(engine, 1); press(engine, KEY.KNOB); engine.step(1500);
  assert.equal(engine.snapshot().menu.open, false); assert.ok(px(engine)); press(engine, KEY.BACK); engine.step(700); openMenu(engine); assert.ok(menuRow(engine, "Demo")); assert.equal(engine.snapshot().menu.value, "OFF");
});
