/**
 * INFO over CDJ View: a tap shows both loaded songs over the picture, the next one takes them away. Over VJ View it opens that
 * view's settings instead (sim-visualiser.test.js). The player never sees that INFO. Skips itself in a checkout without the song list's half (xrr_browser_deck_info).
 */
import assert from "node:assert/strict";
import fs from "node:fs";
import test from "node:test";
import { boot, press, shift, withShift, logged, openMenu, KEY, OP } from "./fixtures/sim.mjs";

const skip = fs.existsSync(new URL("../../source/src/mods/browse/browser_info.c", import.meta.url)) ? false : "needs the song list's info (browser_info.c)";
const has = (engine, line) => logged(engine).filter((text) => line.test(text)).length;
const box = (engine) => (engine.screenState().overlay?.w === 800 ? has(engine, /^CDJVIEW_INFO on/) - has(engine, /^CDJVIEW_INFO off/) : 0);
const crop = (engine) => { const { pixels } = engine.screenState().overlay, out = []; for (let y = 50; y < 330; y += 1) out.push(...pixels.slice(y * 800 + 10, y * 800 + 790)); return out.join(); };
const tap = (engine) => { press(engine, KEY.INFO, 0, 120); engine.step(400); };

test("INFO in vj view: its settings, not the songs", { skip }, async () => {
  const engine = await boot("wave = on\nview = vj view\nmenu_style = original\n"); engine.step(2500);
  tap(engine); assert.equal(box(engine), 0); assert.equal(has(engine, /^MENU_KEY INFO tap of \d+ ms: the view's own/), 1); assert.equal(has(engine, /handed to the player/), 0, "kept from the player");
  press(engine, KEY.BEAT_RIGHT); engine.step(300); assert.equal(has(engine, /^CDJVIEW_QUICK Sensitivity: HIGH/), 1);
  withShift(engine, () => press(engine, KEY.BACK)); engine.step(400); assert.equal(engine.screenState().overlay?.w, 800, "SHIFT + BACK closes the settings, the view stays");
  withShift(engine, () => press(engine, KEY.BACK)); engine.step(400); assert.equal(engine.snapshot().overlay, "none", "and once more leaves it");
  tap(engine); assert.equal(has(engine, /handed to the player/), 1, "on the player's own screen INFO is the player's");
});

for (const [look, view] of [["professional", "cdj view"], ["original", "cdj view"]]) {
  test(`INFO in ${view}, ${look} look: both songs, and away again`, { skip }, async () => {
    const engine = await boot(`wave = on\nview = ${view}\nmenu_style = ${look}\n`);
    engine.step(2500);
    assert.equal(engine.screenState().overlay?.w, 800, "the view is up");
    const before = crop(engine);
    tap(engine);
    assert.equal(box(engine), 1); assert.notEqual(crop(engine), before);
    assert.equal(has(engine, /^MENU_KEY INFO tap of \d+ ms: the view's own/), 1); assert.equal(has(engine, /handed to the player/), 0, "kept from the player");
    tap(engine);
    assert.equal(box(engine), 0, "the next tap: gone"); assert.equal(engine.screenState().overlay?.w, 800, "the view stayed up");
    engine.key(KEY.INFO, 0, OP.DOWN); engine.step(700); engine.key(KEY.INFO, 0, OP.UP); engine.step(100);
    assert.equal(engine.snapshot().menu.open, true, "held: the menu, as everywhere"); assert.equal(box(engine), 0);
    press(engine, KEY.BACK); engine.step(200);
    tap(engine); assert.equal(box(engine), 1);
    withShift(engine, () => press(engine, KEY.BACK)); engine.step(400);
    assert.equal(box(engine), 0, "SHIFT + BACK takes the songs away"); assert.equal(engine.screenState().overlay?.w, 800, "and the view stays");
    withShift(engine, () => press(engine, KEY.BACK)); engine.step(400);
    assert.equal(engine.snapshot().overlay, "none", "once more, with nothing over the decks: the player's own screen");
    tap(engine); assert.equal(has(engine, /handed to the player/), 1, "on the player's own screen INFO is the player's");
  });
}

/* The box lies over the deck that stands, or over the one with more of its song left. Where it is: its left edge is the mark of deck 1, and
 * the row above it is still the view's */
const START = "wave = on\nview = cdj view\nsplash = off\n";
const at = (engine, [x, y, w, h]) => { const { pixels } = engine.screenState().overlay, dot = (dx, dy) => pixels[(y + dy) * 800 + x + dx], ink = dot(3, 2);
  for (let dy = 0; dy < 30; dy += 1) for (let dx = 1; dx < 13; dx += 1) if (dot(dx, dy) !== ink) return `no mark of deck 1 at ${x + dx}, ${y + dy}`;
  if (dot(3, -1) === ink && dot(9, -1) === ink && dot(3, -2) === ink) return "it begins higher up";
  const end = pixels.slice((y + h - 3) * 800 + x + 20, (y + h - 3) * 800 + x + w - 4); return end.every((dot_) => dot_ === end[0]) ? "" : "its last row is not there"; };
const [TOP_, LOW, ONE, HALF, LEFT, RIGHT, UP_LEFT, UP_RIGHT] = [[4, 44, 792, 187], [4, 237, 792, 175], [4, 44, 792, 93], [4, 207, 792, 93], [0, 72, 392, 229], [408, 72, 392, 229], [2, 44, 384, 343], [414, 44, 384, 343]];
for (const [layout, plays, done, where] of [
  ["stacked", [false, false], [0, 0], TOP_], ["stacked", [true, false], [0, 0], LOW], ["stacked", [false, true], [0, 0], TOP_], ["stacked", [true, true], [20000, 120000], TOP_], ["stacked", [true, true], [120000, 20000], LOW],
  ["double", [false, false], [0, 0], TOP_], ["double", [true, false], [0, 0], RIGHT], ["double", [false, true], [0, 0], LEFT], ["double", [true, true], [120000, 20000], RIGHT],
  ["vertical", [true, false], [0, 0], UP_RIGHT], ["vertical", [false, true], [0, 0], UP_LEFT], ["single", [false, false], [0, 0], ONE], ["single", [true, false], [0, 0], HALF],
]) test(`INFO, ${layout}, ${plays.map((p, d) => `deck ${d + 1} ${p ? "plays" : "stands"}`).join(", ")}${done[0] ? `, ${done.map((ms) => ms / 1000).join(" s and ")} s are over` : ""}: over the right deck, and it does not jump`, { skip }, async () => {
  const engine = await boot(`${START}cdjview_layout = ${layout}\n`); engine.step(2500);
  if (done[0]) done.forEach((ms, d) => { engine.decks[d].positionMs = ms; });
  plays.forEach((on, d) => { if (engine.decks[d].playing !== on) engine.player("play", d); }); engine.step(600);
  assert.deepEqual(engine.decks.map((deck) => deck.playing), plays);
  assert.notEqual(at(engine, where), "", "not there yet"); tap(engine); assert.equal(box(engine), 1); assert.equal(at(engine, where), "");
  if (plays[0] && plays[1]) { engine.decks[0].positionMs = done[1]; engine.decks[1].positionMs = done[0]; }
  engine.step(3000); assert.equal(at(engine, where), "", "it stays where it opened"); tap(engine); assert.equal(box(engine), 0, "the next tap closes it"); assert.notEqual(at(engine, where), "");
});
