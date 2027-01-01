/* Track Memory (More > Track Memory) as somebody uses it in the browser. What it does with a real stick, also when the power goes:
 * source/tests/host_trackmem_test.c. Every loop has a limit. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, press, openMenu, menuRow, turn, logged, RELEASE, KEY } from "./fixtures/sim.mjs";

const said = (engine) => engine.menu.texts().map((t) => t.text).join(" | ");
const start = async (on = true) => { const engine = await boot("", { config: `${RELEASE.replace("splash = explode", "splash = off").replace(/^track_memory = .*$/m, `track_memory = ${on ? "on" : "off"}`)}\n` }); engine.step(1500); return engine; };
test("no song: the page says so and only offers the other deck", async () => {
  const engine = await start(); engine.menu.loadDeck(0, null); engine.menu.loadDeck(1, null); engine.step(600); openMenu(engine);      /* Studio starts with a song on the deck */
  assert.ok(menuRow(engine, "Track Memory"), "there is a row"); press(engine, KEY.KNOB); engine.step(300);
  assert.equal(engine.snapshot().menu.page, "track memory"); assert.match(said(engine), /No song on this deck/); assert.match(said(engine), /Deck 1/);
  press(engine, KEY.KNOB); engine.step(100); assert.match(said(engine), /Deck 2/);
  press(engine, KEY.BACK); engine.step(100); assert.equal(engine.snapshot().menu.label, "Track Memory");
  assert.ok(logged(engine).some((line) => /^TRACKMEM read/.test(line)), "read once");
  assert.ok(!logged(engine).some((line) => /^TRACKMEM saved/.test(line)), "nothing written");
});
test("a note for a song: chosen, saved, and shown when it loads again", async () => {
  const engine = await start(); engine.load(0, 101); engine.step(2500); openMenu(engine);
  assert.ok(menuRow(engine, "Track Memory")); press(engine, KEY.KNOB); engine.step(400);
  const saves = () => logged(engine).filter((line) => /^TRACKMEM saved: ok/.test(line)).length;
  turn(engine, 1); turn(engine, 1); press(engine, KEY.KNOB); for (let i = 0; i < 4; i += 1) turn(engine, 1); press(engine, KEY.KNOB); engine.step(100);
  assert.match(said(engine), /4 of 5/); assert.match(said(engine), /1 song not saved yet/); assert.equal(saves(), 0);
  press(engine, KEY.BACK); engine.step(100); assert.match(said(engine), /Save on the stick now/);
  press(engine, KEY.KNOB); engine.step(600); assert.equal(saves(), 1); assert.match(said(engine), /saved/);
  press(engine, KEY.BACK); engine.step(100); assert.equal(engine.snapshot().menu.label, "Track Memory");
});
test("as delivered it is off: the page says what it is, PUSH switches it on", async () => {
  const engine = await start(false); openMenu(engine); assert.ok(menuRow(engine, "Track Memory")); press(engine, KEY.KNOB); engine.step(200);
  assert.match(said(engine), /Track Memory is off/); assert.match(said(engine), /PUSH: switch on, until power off/); assert.ok(!logged(engine).some((line) => /^TRACKMEM/.test(line)), "the stick is not looked at");
  press(engine, KEY.KNOB); engine.step(400); assert.match(said(engine), /Save on the stick/);
});
