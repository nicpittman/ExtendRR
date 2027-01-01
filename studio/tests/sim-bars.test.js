/* MODS menu > More > Display > Bar numbers: on the player's own waveforms, at its own ticks (source/src/mods/bars). */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, press, turn, openMenu, menuRow, logged, KEY, RELEASE } from "./fixtures/sim.mjs";
import { Waveforms, playColumn } from "../sim/wave.js";

const TOP = [0, 136], RED = 0xf945;
const quiet = RELEASE.replace("splash = explode", "splash = off").replace(/^(bar_numbers|playhead) = .*$/gm, "");
const start = async (lines) => { const engine = await boot("", { config: `${quiet}\n${lines}` }); engine.step(1500); for (const deck of engine.decks) deck.playing = false; return engine; };
const picture = (engine, zoom = 2, head = 268, flags = [[], []]) => {
  engine.waves ??= new Waveforms(engine.menu);
  return engine.waves.lanes(engine.decks.map((deck) => deck.positionMs), head, zoom, flags).slice();
};
const same = (a, b) => a.length === b.length && a.every((value, i) => value === b[i]);       /* deepEqual writes out 140,000 pixels when they differ */
/* The columns in which row `y` of a deck is another colour than without the numbers. */
const changed = (a, b, deck, y) => { const at = []; for (let x = 0; x < 536; x += 1) if (a[(TOP[deck] + y) * 536 + x] !== b[(TOP[deck] + y) * 536 + x]) at.push(x); return at; };
const reds = (px, deck) => { const at = []; for (let x = 0; x < 536; x += 1) if (px[TOP[deck] * 536 + x] === RED) at.push(x); return at; };

test("off, the player's picture is its own; on, each deck has a line at every red tick and a number beside it", async () => {
  for (const [zoom, head, lines] of [[1, 268, ""], [2, 268, ""], [4, 268, ""], [2, 144, "playhead = left\n"], [2, 268, "wave = off\n"]]) {
    const off = await start(`bar_numbers = off\n${lines}`), on = await start(`bar_numbers = on\n${lines}`);
    for (const engine of [off, on]) { for (const deck of engine.decks) deck.playing = true; engine.step(30000); }
    const a = picture(off, zoom, head), b = picture(on, zoom, head);
    for (const deck of [0, 1]) {
      const bars = reds(b, deck);
      assert.ok(bars.length >= 1, `zoom ${zoom}: a bar is in view`);
      assert.deepEqual(changed(a, b, deck, 18), bars, `zoom ${zoom} head ${head} ${lines}: the lines are at the red ticks`);
      const numbers = [...new Set([2, 4, 6, 8, 10].flatMap((y) => changed(a, b, deck, y)))];
      assert.ok(numbers.length > 5 && numbers.every((x) => bars.some((bar) => x > bar + 1 && x < bar + 40)), "numbers only right of a red tick");
      for (const y of [118, 125, 131]) assert.deepEqual(changed(a, b, deck, y), [], "nothing below the waveform");
    }
  }
});

test("a cue flag keeps its place, and the picture scrolls by whole columns as before", async () => {
  const engine = await start("bar_numbers = on\n");
  engine.decks[0].playing = true; engine.step(30000);
  const free = picture(engine), bar = reds(free, 0).find((x) => x > 20 && x < 440);
  const at = playColumn(engine.decks[0].positionMs, 2) - 268 + bar + 8;
  const flagged = picture(engine, 2, 268, [[(at * 2 + 1) * 1000 / 150], []]);
  const rows = [2, 4, 6, 8].flatMap((y) => changed(free, flagged, 0, y));
  assert.ok(rows.length > 0 && rows.every((x) => x > bar && x < bar + 40), "only the number beside the flag is gone");
});

for (const style of ["professional", "original"]) test(`${style}: the row turns it on and off at once`, async () => {
  const engine = await start(`menu_style = ${style}\n`), before = picture(engine);
  openMenu(engine); assert.ok(menuRow(engine, "Bar numbers", "screens")); press(engine, KEY.KNOB); engine.step(400);
  assert.ok(logged(engine).some((line) => /BARS on/.test(line)));
  assert.ok(!same(picture(engine), before));
  press(engine, KEY.KNOB); engine.step(400);
  assert.ok(same(picture(engine), before));
});

test("All mods off takes them away", async () => {
  const engine = await start("bar_numbers = on\nmods = off\n"), stock = await start("bar_numbers = off\nmods = off\n");
  assert.ok(same(picture(engine), picture(stock)));
});
