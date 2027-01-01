/* Set Preflight (More > Set Preflight) as somebody uses it in the browser: source/src/mods/preflight over the made-up result of
 * wasm/glue/pre_page.c. What it finds in real files: source/tests/host_preflight_test.c. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, press, openMenu, menuRow, turn, RELEASE, KEY } from "./fixtures/sim.mjs";

const said = (engine) => engine.menu.texts().map((t) => t.text).join(" | ");
test("a stick: progress, one word, the songs, what to do", async () => {
  const engine = await boot("", { config: `${RELEASE.replace("splash = explode", "splash = off").replace(/^preflight = .*$/m, "preflight = on")}` });
  engine.step(1500); openMenu(engine);
  assert.ok(menuRow(engine, "Set Preflight"), "there is a row"); press(engine, KEY.KNOB); engine.step(200);
  assert.equal(engine.snapshot().menu.page, "set preflight"); assert.match(said(engine), /USB 1, the whole stick/);
  press(engine, KEY.KNOB); engine.step(120); assert.match(said(engine), /\d+ of \d+ songs/);
  for (let i = 0; i < 400 && !/WARNINGS/.test(said(engine)); i += 1) engine.step(100);
  assert.match(said(engine), /WARNINGS/); assert.match(said(engine), /Save as text/);
  turn(engine, 1); press(engine, KEY.KNOB); engine.step(100); assert.match(said(engine), /The file is incomplete/);
  press(engine, KEY.BACK); press(engine, KEY.BACK); engine.step(100); assert.match(said(engine), /The last result/);
  press(engine, KEY.BACK); engine.step(100); assert.equal(engine.snapshot().menu.label, "Set Preflight");
});
test("as delivered it is off: the page says what it is, PUSH switches it on", async () => {
  const engine = await boot("", { config: RELEASE.replace("splash = explode", "splash = off") });
  engine.step(1500); openMenu(engine); assert.ok(menuRow(engine, "Set Preflight")); press(engine, KEY.KNOB); engine.step(200);
  assert.match(said(engine), /Set Preflight is off/); assert.match(said(engine), /PUSH: switch on, until power off/);
  press(engine, KEY.KNOB); engine.step(300); assert.match(said(engine), /USB 1, the whole stick/);
});
