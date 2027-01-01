/* SHIFT + turn puts a song list in another order, SHIFT + push shows only the songs like the one under the cursor
 * (src/mods/browse/browser_sort.c), through the menu's keys. Skipped where the menu does not pass them on. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, hasSource, logged, press, turn, withShift, source, KEY, RELEASE } from "./fixtures/sim.mjs";

const skip = hasSource("browser_sort.c") && /xrr_brw_sort/.test(source("mods/menu/menu.c")) ? false : "this version of the menu has no keys for it";
const start = async () => {
  const engine = await boot("", { config: `${RELEASE.replace("splash = explode", "splash = off").replace(/^(cdjview|visualiser|view|browser|menu_style) = .*$/gm, "")}\nbrowser = mods\nmenu_style = professional\n` });
  engine.step(2500);
  press(engine, KEY.BROWSE); engine.step(300);
  press(engine, KEY.KNOB); engine.step(200); press(engine, KEY.KNOB); engine.step(200);        /* USB1, TRACK */
  return engine;
};
const list = (engine) => engine.screenState().overlay?.pixels.join();
const orders = (engine) => logged(engine).filter((line) => line.startsWith("BRW_ORDER"));
const by = (engine) => orders(engine).at(-1)?.replace(/^BRW_ORDER (.*), filter (.*): (\d+) items.*$/, "$1/$2/$3");

test("SHIFT + turn: the next order and back; without SHIFT the knob only moves", { skip }, async () => {
  const engine = await start(), before = list(engine);
  turn(engine, 1); engine.step(100); turn(engine, -1); engine.step(100); assert.equal(orders(engine).length, 0); assert.equal(list(engine), before);
  withShift(engine, () => { turn(engine, 1); engine.step(100); }); engine.step(200); assert.match(by(engine), /^ARTIST\/off\//); assert.notEqual(list(engine), before);
  withShift(engine, () => { turn(engine, 1); engine.step(100); }); engine.step(200); assert.match(by(engine), /^BPM\/off\//);
  withShift(engine, () => { turn(engine, -1); engine.step(100); turn(engine, -1); engine.step(100); }); engine.step(200); assert.match(by(engine), /^TITLE\/off\//); assert.equal(list(engine), before, "back: exactly as before");
});

test("LIST MENU, Fewer songs: only the songs like this one, BACK shows all again and stays in the list", { skip }, async () => {
  const engine = await start();
  withShift(engine, () => { turn(engine, 1); engine.step(100); turn(engine, 1); engine.step(100); }); engine.step(200);
  const all = list(engine), n = Number(by(engine).split("/")[2]);
  press(engine, KEY.MENU); engine.step(100); for (let i = 0; i < 4; i += 1) turn(engine, 1); press(engine, KEY.KNOB); engine.step(300); assert.match(by(engine), /^BPM\/BPM\//); assert.ok(Number(by(engine).split("/")[2]) < n); assert.notEqual(list(engine), all);
  press(engine, KEY.BACK); engine.step(200); assert.equal(by(engine), `BPM/off/${n}`); assert.equal(list(engine), all, "the same list, the same song");
});
