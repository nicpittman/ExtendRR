/* CDJ View, Smooth waveform (source/src/mods/cdjview/cdjview_smooth.c): two players do the same, one with it and one without. What the picture
 * must be is in source/tests/cdjview_smooth.h; here: the setting reaches it, in every layout and on decks 3 and 4's screen, and off is off.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, hasModule, menuSet, openMenu, press, turn, KEY, OP } from "./fixtures/sim.mjs";

const skip = hasModule("cdjview") ? false : "this version of ExtendRR has no cdjview module";
const live = (layout, more = "") => `tips = off\nwave = on\nbrowse = on\nmenu = on\nsplash = off\nview = cdj view\ncdjview_layout = ${layout}\n${more}`;
const picture = (engine) => engine.screenState().overlay;
const differ = (a, b, y0 = 0, y1 = 480) => { let n = 0; for (let i = y0 * 800; i < y1 * 800; i += 1) n += a.pixels[i] !== b.pixels[i]; return n; };
const pair = (layout) => Promise.all(["off", "on"].map((word) => boot("", { config: live(layout, `smooth_wave = ${word}\n`) })));

for (const layout of ["stacked", "double", "single", "vertical"]) {
  test(`Smooth waveform, ${layout}: another picture while the decks play, the same one when they stand`, { skip }, async () => {
    const two = await pair(layout); let other = 0;
    for (const engine of two) engine.step(7500);
    for (let i = 0; i < 40; i += 1) { for (const engine of two) engine.step(50); if (differ(picture(two[0]), picture(two[1])) > 1000) other += 1; }
    assert.ok(other > 20, `${other} of 40 pictures are another one`);
    for (const engine of two) { for (const deck of [0, 1]) if (engine.decks[deck].playing) engine.player("play", deck); engine.step(800); }
    assert.equal(differ(picture(two[0]), picture(two[1])), 0, "paused: the same picture, to the pixel");
  });
}

test("Smooth waveform: ON, an unknown word and no line at all are the same", { skip }, async () => {
  const three = await Promise.all(["smooth_wave = on\n", "smooth_wave = perhaps\n", ""].map((line) => boot("", { config: live("stacked", line) })));
  for (const engine of three) engine.step(7500);
  for (let i = 0; i < 20; i += 1) { for (const engine of three) engine.step(50); assert.equal(differ(picture(three[0]), picture(three[1])), 0); assert.equal(differ(picture(three[0]), picture(three[2])), 0); }
});

test("Smooth waveform on decks 3 and 4 too, each in its own row; deck 2 stands and stays as it is", { skip: skip || (hasModule("deckc") ? false : "no Deck 3 in this ExtendRR") }, async () => {
  const two = await Promise.all(["off", "on"].map((word) => boot("", { config: live("stacked", `deckc = mix\ndeckc_decks = 4 decks\nsmooth_wave = ${word}\n`), asIs: true, tips: false })));
  for (const e of two) {                                   /* the fourth song with SHIFT + LOAD 1, the fifth with SHIFT + LOAD 2; then PLAY on both sides */
    e.step(1000); press(e, KEY.BROWSE); e.step(700); press(e, KEY.KNOB); e.step(400); press(e, KEY.KNOB); e.step(400); turn(e, 3); e.step(300);
    for (const side of [1, 2]) { e.key(KEY.SHIFT, side, OP.DOWN); press(e, KEY.LOAD, side); e.key(KEY.SHIFT, side, OP.UP); e.step(2500); turn(e, 1); e.step(200); }
    press(e, KEY.BROWSE); e.step(500); for (const side of [0, 1]) e.player("play", side); e.step(2000);
  }
  const rows = [0, 0, 0, 0];
  for (let i = 0; i < 40; i += 1) { for (const e of two) e.step(50); for (let d = 0; d < 4; d += 1) if (differ(picture(two[0]), picture(two[1]), d * 108, d * 108 + 108) > 300) rows[d] += 1; }
  assert.deepEqual([two[1].decks[0].playing, two[1].decks[1].playing, two[1].menu.deck3().plays, two[1].menu.deck3().four], [true, false, 1, 3], "decks 1, 3 and 4 play");
  assert.ok(rows[0] > 20 && rows[2] > 20 && rows[3] > 20, `another picture in the rows of decks 1, 3 and 4: ${rows}`); assert.equal(rows[1], 0, "and not in deck 2's");
});

/* source/src/mods/cdjview/cdjview.c, frame_ms(): counted on the picture, with the waveforms on their way */
const pictures = (engine, ms = 2000) => { let n = 0, was = picture(engine); for (let i = 0; i < ms; i += 5) { engine.step(5); const now = picture(engine); if (differ(was, now)) n += 1; was = { ...now, pixels: now.pixels.slice() }; } return n * 1000 / ms; };
const near = (is, asked, what) => assert.ok(is > asked * 0.9 && is < asked * 1.1, `${what}: ${is} pictures a second, asked for ${asked}`);

test("Frame rate: 20 without a line or with one it does not know, 30 and 40 as asked", { skip }, async () => {
  for (const [line, asked] of [["", 20], ["cdjview_fps = 30\n", 30], ["cdjview_fps = 40\n", 40], ["cdjview_fps = 900\n", 20]]) {
    const engine = await boot("", { config: live("stacked", line) }); engine.step(7500); near(pictures(engine), asked, line || "no line");
  }
});

test("Frame rate: changed in the menu, it counts at once, and back again", { skip }, async () => {
  const engine = await boot("", { config: live("stacked") }); engine.step(7500);
  for (const [detents, asked] of [[1, 30], [-1, 20]]) {
    openMenu(engine); engine.step(300); assert.ok(menuSet(engine, "Frame rate", detents) !== false, "the row is there"); engine.step(300); openMenu(engine); engine.step(1500);
    near(pictures(engine), asked, "after the menu");
  }
});
