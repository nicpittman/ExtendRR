/* The row Waveform colour: 3-BAND, BASS, LOUDNESS, STOCK and REKORDBOX, in CDJ View and on the player's screen. Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, press, turn, openMenu, menuRow, RELEASE, KEY } from "./fixtures/sim.mjs";

const start = (more) => boot("", { config: `${RELEASE.replace("splash = explode", "splash = off").replace(/^(view|wave_look) = .*$/gm, "")}\n${more}` });
/* how many different colours, and how many pixels of a strong colour (not grey, not slate), in the lanes */
const lanes = (engine) => {
  const api = engine.menu.api;
  const px = new Uint16Array(api.memory.buffer, api.studio_view_px(), 800 * 480).slice(148 * 800, 326 * 800); let strong = 0;
  for (const c of px) { const r = (c >> 11) * 8, b = (c & 31) * 8; if (Math.abs(r - b) > 110) strong += 1; }
  return strong;
};

test("each look can be chosen in the menu, is kept while the menu is shut, and draws another picture", async () => {
  const engine = await start("view = cdj view\ncdjview_layout = stacked\n"); engine.step(1500);
  engine.decks[0].positionMs = 61000; engine.decks[0].playing = true; engine.step(1500);
  const seen = { "3-BAND": lanes(engine) };
  for (const [word, by] of [["BASS", 1], ["LOUDNESS", 1], ["STOCK", -3], ["3-BAND", 1], ["REKORDBOX", 3]]) {
    openMenu(engine); assert.ok(menuRow(engine, "Waveform")); press(engine, KEY.KNOB); for (let i = 0; i < Math.abs(by); i += 1) turn(engine, Math.sign(by)); press(engine, KEY.KNOB); engine.step(400);
    assert.equal(engine.snapshot().menu.value, word);
    for (let i = 0; i < 4 && engine.snapshot().menu.open; i += 1) { press(engine, KEY.BACK); engine.step(200); }
    engine.step(1500); seen[word] = word === "3-BAND" ? Math.max(seen[word], lanes(engine)) : lanes(engine);
  }
  assert.ok(seen["3-BAND"] > 3000 && seen.REKORDBOX > 3000 && seen.BASS < seen["3-BAND"] / 4 && seen.LOUDNESS < seen["3-BAND"] / 4, JSON.stringify(seen));
});

test("wave_look in ExtendRR.txt starts with it; a word nobody knows is 3-BAND", async () => {
  for (const [value, word] of [["bass", "BASS"], ["loudness", "LOUDNESS"], ["rekordbox", "REKORDBOX"], ["purple", "3-BAND"]]) {
    const engine = await start(`view = player\nwave_look = ${value}\n`); engine.step(800);
    openMenu(engine); assert.ok(menuRow(engine, "Waveform")); assert.equal(engine.snapshot().menu.value, word);
  }
});

test("the same setting is in CDJ View settings and under Screen: one change, the same everywhere", async () => {
  const engine = await start("view = cdj view\nwave_look = rekordbox\n"); engine.step(1500);
  openMenu(engine); assert.ok(menuRow(engine, "Waveform", "cdj view")); assert.equal(engine.snapshot().menu.value, "REKORDBOX"); press(engine, KEY.KNOB); turn(engine, -1); turn(engine, -1); press(engine, KEY.KNOB); engine.step(400);
  assert.equal(engine.snapshot().menu.value, "BASS");
  for (const page of ["display", "cdj view"]) { press(engine, KEY.MENU); engine.step(300); openMenu(engine); assert.ok(menuRow(engine, "Waveform", page), page); assert.equal(engine.snapshot().menu.value, "BASS", page); }
});
