/* The row 3-BAND colours (wave_colors): one set for decks 1 to 4, from ExtendRR.txt and from the menu. Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { KEY, SHIPPED, boot, menuRow, press, shift, turn } from "./fixtures/sim.mjs";

const rgb = (r, g, b) => (r >> 3) << 11 | (g >> 2) << 5 | b >> 3;
const AMBER = rgb(242, 170, 60), ORANGE = rgb(0xf0, 0x8c, 0x1e), ICE = rgb(0x50, 0xc8, 0xdc);       /* the mids of STANDARD, FIRE and ICE */
/* how many pixels of a colour each of four stacked decks has beside its tile: the moving waveform and the whole song */
const inEach = (engine, color) => {
  const px = new Uint16Array(engine.menu.api.memory.buffer, engine.menu.api.studio_view_px(), 800 * 480);
  return [0, 1, 2, 3].map((deck) => { let n = 0; for (let y = deck * 108 + 26; y < deck * 108 + 106; y += 1) for (let x = 60; x < 790; x += 1) n += px[y * 800 + x] === color; return n; });
};
const start = async (colors) => {
  const set = { view: "cdj view", cdjview_layout: "stacked", deckc_decks: "4 decks", wave_look: "3-band", wave_colors: colors, splash: "off" };
  const config = Object.entries(set).reduce((text, [key, value]) => text.replace(new RegExp(`^${key} = .*$`, "m"), `${key} = ${value}`), SHIPPED);
  const engine = await boot("", { config, asIs: true, tips: false }); engine.step(1000);
  engine.player("play", 0); engine.player("play", 1); press(engine, KEY.BROWSE); engine.step(600);
  for (const side of [1, 2]) { shift(engine, true); press(engine, KEY.LOAD, side); shift(engine, false); engine.step(2500); turn(engine, 1); engine.step(200); }
  press(engine, KEY.BROWSE); engine.step(4000);
  return engine;
};

test("all four decks have the same three colours, and the menu changes them on all four", async () => {
  const engine = await start("fire"), fire = inEach(engine, ORANGE);
  assert.ok(fire.every((n) => n > 100) && inEach(engine, AMBER).every((n) => n === 0), `FIRE on each deck: ${fire}, amber: ${inEach(engine, AMBER)}`);
  press(engine, KEY.MENU); engine.step(300); assert.ok(menuRow(engine, "3-BAND colours")); assert.equal(engine.snapshot().menu.value, "FIRE");
  press(engine, KEY.KNOB); turn(engine, 1); press(engine, KEY.KNOB); engine.step(400); assert.equal(engine.snapshot().menu.value, "ICE");
  for (let i = 0; i < 5 && engine.snapshot().menu.open; i += 1) { press(engine, KEY.BACK); engine.step(200); }
  engine.step(1500); const ice = inEach(engine, ICE);
  assert.ok(ice.every((n) => n > 100) && inEach(engine, ORANGE).every((n) => n === 0), `ICE on each deck: ${ice}, orange: ${inEach(engine, ORANGE)}`);
});

test("STANDARD and a word nobody knows are the colours as they always were", async () => {
  for (const word of ["standard", "tartan"]) { const amber = inEach(await start(word), AMBER); assert.ok(amber.every((n) => n > 100), `${word}: ${amber}`); }
});
