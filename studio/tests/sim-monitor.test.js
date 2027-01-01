/* Performance (More > Logs and tests) and its line over the screen: source/src/mods/monitor, with the made-up numbers of
 * wasm/glue/monitor.c. What the numbers mean is tested in source/tests/host_monitor_test.c. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, press, turn, openMenu, menuRow, menuSet, logged, KEY } from "./fixtures/sim.mjs";

const menu = (engine) => engine.snapshot().menu;
/* The line: a plane of 792 x 24 at the bottom of the screen, as text to compare; null = it is not there. */
const foot = (engine) => { const o = engine.screenState().overlay; return o && o.w === 792 && o.h === 24 && o.y === 456 ? Array.from(o.pixels).join() : null; };
const start = async (lines = "") => { const engine = await boot(lines); engine.step(1500); return engine; };
const open = (engine) => { openMenu(engine); assert.ok(menuRow(engine, "Performance"), "there is a row"); press(engine, KEY.KNOB); engine.step(3500); };

test("the page opens from its row, reads, says that all is well, and BACK leads back to the row", async () => {
  const engine = await start(); open(engine);
  assert.equal(menu(engine).page, "performance"); assert.equal(menu(engine).label, "fine", "its state is what the log calls it");
  assert.ok(logged(engine).some((line) => /MONITOR in Studio every number is made up/.test(line)));
  const texts = () => engine.menu.texts().map((text) => text.text);
  assert.ok(texts().includes("43 C"), "how warm it is");
  assert.ok(texts().includes("Processor 0")); turn(engine, 1); engine.step(1100); assert.ok(texts().includes("Color FX") && !texts().includes("Processor 0"), `turn: the parts, and not ${texts().join(" | ")}`);
  press(engine, KEY.BACK); assert.deepEqual([menu(engine).page, menu(engine).label], ["speed", "CPU and temperature"]);
});

test("the temperature has its place in both sizes of the menu, with its name in the large one", async () => {
  for (const size of ["full screen", "small"]) {
    const engine = await start(`menu_size = ${size}`); open(engine); const texts = engine.menu.texts().map((text) => text.text);
    assert.ok(texts.includes("43 C") && texts.includes("Temperature") === (size === "full screen"), `${size}: ${texts.join(" | ")}`);
  }
});

test("the memory that Keep songs takes has its name on the page: SONG RESCUE", async () => {
  const said = (engine) => engine.menu.texts().map((text) => text.text).filter((text) => /SONG RESCUE/.test(text));
  const without = await start("keep_songs = off"); open(without); assert.deepEqual(said(without), []);
  const engine = await start("keep_songs = on\nmenu_size = full"); engine.step(6000); open(engine); assert.match(said(engine).join(), /^SONG RESCUE: 100 % of song 1/);
  const small = await start("keep_songs = on\nmenu_size = small"); small.step(6000); open(small); assert.deepEqual(said(small), ["SONG RESCUE"], "the small menu has no room for more");
});

test("PUSH on the page keeps one line on the screen, and takes it away again", async () => {
  const engine = await start(); assert.equal(foot(engine), null); open(engine);
  press(engine, KEY.KNOB); engine.step(100); assert.ok(logged(engine).some((line) => /SETTING monitor = on/.test(line)));
  for (let i = 0; i < 6 && menu(engine).open; i += 1) press(engine, KEY.BACK);
  engine.step(3000); const line = foot(engine); assert.ok(line, "the line is there");
  engine.step(6000); assert.equal(foot(engine), line, "and stands still while nothing happens");
  open(engine); press(engine, KEY.KNOB); for (let i = 0; i < 6 && menu(engine).open; i += 1) press(engine, KEY.BACK);
  engine.step(1500); assert.equal(foot(engine), null, "away again");
});

test("SIGN keeps only a small sign in the corner while all is well", async () => {
  const engine = await start("monitor = sign"); engine.step(4000); const o = engine.screenState().overlay;
  assert.ok(o && o.w === 40 && o.h === 24 && o.y === 456 && o.x + o.w <= 800, "the small sign"); assert.equal(foot(engine), null, "no line");
});

test("its own row does the same, and All mods off takes it away", async () => {
  const engine = await start();
  openMenu(engine); menuSet(engine, "Performance line", 2); for (let i = 0; i < 6 && menu(engine).open; i += 1) press(engine, KEY.BACK);
  engine.step(3000); assert.ok(foot(engine));
  openMenu(engine); menuSet(engine, "All mods", -1); for (let i = 0; i < 6 && menu(engine).open; i += 1) press(engine, KEY.BACK);
  engine.step(4500); assert.equal(foot(engine), null);
  assert.ok(!logged(engine).some((entry) => /FAULT|REFUSED monitor/.test(entry)));
});
