/* The headroom test (src/mods/headroom) from the menu, on Studio's player: it asks, shows what it does, and BACK gets out
 * at every point. What it measures is the unit's business. Skipped for a version of ExtendRR without the module. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, hasModule, logged, menuRow, openMenu, press, turn, KEY, OP, RELEASE } from "./fixtures/sim.mjs";

const skip = hasModule("headroom") ? false : "this version of ExtendRR has no headroom test";
const start = async (lines = "", release = RELEASE) => { const engine = await boot("", { config: `${release.replace("splash = explode", "splash = off")}\nheadroom_step_ms = 1500\n${lines}` }); engine.step(1500); return engine; };
const has = (engine, pattern) => logged(engine).filter((line) => pattern.test(line)).length;
const box = (engine) => { const o = engine.screenState().overlay; return o ? `${o.name} ${o.w}x${o.h}` : ""; };
/** More > Tests > Headroom test: its card has said it all, so it starts at once and the menu closes. */
const run = (engine) => {
  openMenu(engine); assert.ok(menuRow(engine, "Headroom test"));
  press(engine, KEY.KNOB); press(engine, KEY.KNOB); engine.step(600);
  assert.equal(engine.snapshot().menu.open ?? false, false);
};

test("headroom = run in ExtendRR.txt asks; BACK does not start it", { skip }, async () => {
  const engine = await start("headroom = run\n");
  assert.match(box(engine), /^headroom box/);
  assert.equal(has(engine, /^HEADROOM asks/), 1);
  engine.step(5000);
  assert.equal(has(engine, /^HEADROOM run/), 0, "nothing starts by itself");
  press(engine, KEY.BACK); engine.step(600);
  assert.equal(has(engine, /^HEADROOM not started/), 1);
  assert.equal(box(engine), "");
});

test("PUSH makes the box one line at the top, and big again, while it runs; the result is the box, and PUSH closes it", { skip }, async () => {
  const engine = await start(), where = () => engine.screenState().overlay?.name, size = () => { const o = engine.screenState().overlay; return `${o.w}x${o.h} at ${o.x},${o.y}`; };      /* over CDJ View it is part of that picture */
  const BIG = "headroom box", LINE = "headroom line", push = () => { assert.equal(engine.key(KEY.KNOB, 0, OP.DOWN), true); engine.key(KEY.KNOB, 0, OP.UP); engine.step(400); };
  run(engine); assert.equal(where(), BIG); engine.step(300);
  assert.equal(size(), "664x264 at 70,108", "the box of every test (tests/look.h)"); push(); assert.equal(where(), LINE); assert.equal(size(), "664x24 at 70,0", "the line of every test (tests/left.h)"); push(); assert.equal(where(), BIG); push();
  engine.step(3000);
  assert.equal(has(engine, /^HEADROOM stopped/), 0, "it goes on meanwhile"); assert.ok(has(engine, /^HEADROOM as set/));
  press(engine, KEY.BACK); engine.step(600); assert.equal(has(engine, /^HEADROOM stopped with BACK/), 1, "BACK stops it from the line too");
  run(engine); assert.equal(where(), BIG); engine.step(1000); push(); engine.step(34000);
  assert.equal(has(engine, /^HEADROOM_RESULT/), 1, "the result is in the log"); assert.equal(where(), BIG, "also when the line was up");
  push(); engine.step(600); assert.ok(!engine.screenState().overlay);
});

test("with no word on the screen in ExtendRR.txt it puts back what counts then", { skip }, async () => {
  const engine = await start("", RELEASE.replace(/^(view|cdjview_layout|vj_picture) = .*$/gm, ""));
  run(engine); engine.step(6000);
  press(engine, KEY.BACK); engine.step(800);
  const now = (key) => logged(engine).filter((line) => line.startsWith(`SETTING ${key} = `)).at(-1)?.replace(/ \(.*/, "");
  assert.equal(now("view"), "SETTING view = player"); assert.equal(now("cdjview_layout"), "SETTING cdjview_layout = stacked");
});

test("PUSH starts it, BACK stops it, and the DJ's own screen is back", { skip }, async () => {
  const engine = await start("cdjview = single\n");
  run(engine); engine.step(6000);
  assert.equal(has(engine, /^HEADROOM run: All mods on/), 1);
  assert.ok(has(engine, /^HEADROOM as set/) && has(engine, /^SETTING view = cdj view/), "it is on its way through the screens");
  press(engine, KEY.BACK); engine.step(800);
  assert.equal(has(engine, /^HEADROOM stopped with BACK/), 1);
  assert.match(logged(engine).filter((line) => line.startsWith("SETTING cdjview_layout")).at(-1), /= single/);
  engine.step(20000);
  assert.equal(has(engine, /^HEADROOM_RESULT/), 0);
  run(engine); engine.step(34000);      /* 17 screens, 1.7 s each */
  assert.equal(has(engine, /^HEADROOM_RESULT/), 1, "again, to the end");
  assert.equal(has(engine, /^HEADROOM_RESULT .*memory 245 MB left \(6 MB free/), 1, "the same sum as More > Info: free 6, cache 110, buffers 130 MB, 1 MB of it /dev/shm");
  const result = engine.screenState().overlay;
  assert.ok(result, "the result stays until it is closed");
  engine.step(30000);
  press(engine, KEY.BACK); engine.step(600);
  assert.equal(engine.screenState().overlay?.name, "cdjview", "CDJ View as it was");
});
