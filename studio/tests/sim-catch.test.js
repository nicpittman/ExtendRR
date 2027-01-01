/* CATCH (source/src/mods/samples/ctc_*.c, catch.c) as a DJ uses it: an empty pad of the sample pad catches what its deck just played.
 * How it sounds and that it stays in time: source/tests/host_catch_test.c.
 *
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, logged, menuRow, openMenu, press, shift, turn, hasModule, KEY, RELEASE } from "./fixtures/sim.mjs";
import { OP } from "../sim/input.js";

const GREEN = (72 >> 3) << 11 | (236 >> 2) << 5 | 112 >> 3;      /* ui/theme.h */

const skip = hasModule("samples") ? false : "this version of ExtendRR has no sample pad";
const start = async (lines = "", stick = 1) => {
  const engine = await boot("", { config: `${RELEASE.replace("splash = explode", "splash = off").replace(/^(sample_pad|catch|view) = .*$/gm, "")}\nsample_pad = on\n${lines}` });
  engine.menu.api.studio_samples_stick(stick); engine.decks[0].playing = true; engine.decks[1].playing = false; for (const deck of engine.decks) deck.hotCues[0] = 30000;
  engine.step(16000); return engine;
};
const hold = (engine, deck) => { engine.key(KEY.HOT_CUE, deck, OP.DOWN); engine.step(700); engine.key(KEY.HOT_CUE, deck, OP.UP); engine.step(100); };
const words = (engine) => engine.menu.texts().map((text) => text.text);
const has = (engine, word) => words(engine).join(" ").includes(word);           /* a tile has its words in two lines */
/* the green word LOOP on our plane, 268 wide: in the middle at the top of the player's screen, else at the right of its first or last line */
const sign = (engine) => { const o = engine.screenState().overlay; if (!o) return false; for (const y of [0, 458]) for (let j = y; j < y + 22; j += 1) for (let i = 531; i < 580; i += 1) { const x = o.w === 800 ? i : i - 531, at = o.h > 22 ? j : j - y; if (x < o.w && at < o.h && o.pixels[at * o.w + x] === GREEN) return true; } return false; };
const said = (engine, what) => logged(engine).filter((line) => what.test(line)).length;
const caught = (engine, pad = 0, deck = 1) => { press(engine, KEY.PAD1 + pad, deck); engine.step(2600); };

/* the page of the panel: the hint in its foot names the other one */
const open = (engine) => { const other = words(engine).map((word) => /^HOLD HOT CUE: (SAMPLES|CATCH)$/.exec(word)?.[1]).find(Boolean); return !other ? "" : other === "CATCH" ? "SAMPLES" : "CATCH"; };
const screens = (engine) => { shift(engine, true); engine.step(40); turn(engine, 1); shift(engine, false); engine.step(1200); return said(engine, /^SHIFT_SCREEN/); };

test("an empty pad catches four bars, is ready and silent, and the next press plays them", { skip }, async () => {
  const engine = await start(); assert.equal(engine.key(KEY.PAD1, 1, OP.DOWN), false, "without the sample pad open the pads are the player's"); engine.key(KEY.PAD1, 1, OP.UP);
  engine.step(16000); hold(engine, 1); assert.ok(has(engine, "CATCH") && has(engine, "the last 4 bars"));
  caught(engine); assert.equal(said(engine, /^CATCH pad 1: 4 bars of deck 1/), 1); assert.ok(has(engine, "READY")); assert.ok(!has(engine, "SHIFT + HOT CUE: stop loops"), "silent");
  press(engine, KEY.PAD1, 1); engine.step(700); assert.ok(has(engine, "ON") && has(engine, "NO LOWS"), "a deck has the bass"); assert.ok(!has(engine, "READY"));
  press(engine, KEY.PAD1, 1); engine.step(700); assert.ok(has(engine, "OFF"), "and off again");
});

test("it goes on with another song, without the panel and with the pads given back; SHIFT + HOT CUE: close", { skip }, async () => {
  for (const view of ["view = player", "view = cdj view", "view = vj view"]) {
    const engine = await start(view); hold(engine, 1); caught(engine); press(engine, KEY.PAD1, 1); engine.step(700);
    engine.decks[0].playing = false; engine.load(0, engine.decks[1].track.id); engine.step(3000);
    assert.ok(has(engine, "LOOP") && sign(engine), `${view}: the pads are hot cues again, and the sign is there`);
    shift(engine, true); assert.equal(engine.key(KEY.HOT_CUE, 1, OP.DOWN), true); engine.step(30); engine.key(KEY.HOT_CUE, 1, OP.UP); shift(engine, false); engine.step(300);
    assert.equal(said(engine, /^CATCH all loops end/), 1, view); assert.ok(!sign(engine), `${view}: and the sign gone`);
    shift(engine, true); engine.key(KEY.HOT_CUE, 1, OP.DOWN); engine.key(KEY.HOT_CUE, 1, OP.UP); shift(engine, false); engine.step(100); assert.equal(said(engine, /^CATCH all loops end/), 1, "no loop: that press is the player's");
  }
});

test("a pad held: BEAT < > is the length, else the Beat FX's", { skip }, async () => {
  const engine = await start(); hold(engine, 1);
  assert.equal(engine.key(KEY.BEAT_LEFT, 0, OP.DOWN), false, "no pad held"); engine.key(KEY.BEAT_LEFT, 0, OP.UP);
  engine.key(KEY.PAD1, 1, OP.DOWN); engine.step(2600); assert.ok(has(engine, "BEAT < >: length"));
  assert.equal(engine.key(KEY.BEAT_LEFT, 0, OP.DOWN), true); engine.key(KEY.BEAT_LEFT, 0, OP.UP); engine.step(100); engine.key(KEY.PAD1, 1, OP.UP); engine.step(100);
  assert.equal(said(engine, /^CATCH pad 1: 2 bars now/), 1); assert.ok(has(engine, "2 BARS") && has(engine, "the last 2 bars"));
});

test("SHIFT + pad empties it, and again brings it back", { skip }, async () => {
  const engine = await start(), again = () => { shift(engine, true); press(engine, KEY.PAD1, 1); shift(engine, false); engine.step(100); }; hold(engine, 1); caught(engine);
  again(); assert.ok(has(engine, "SHIFT + pad: undo") && !has(engine, "READY")); again(); assert.ok(has(engine, "READY")); assert.equal(engine.decks[0].hotCues[0], 30000, "no hot cue is deleted");
});

test("pads with a sound stay what they were, catch = off is the sample pad without it, and nothing is caught where nothing plays", { skip }, async () => {
  const engine = await start("", 6); hold(engine, 1); press(engine, KEY.PAD1, 1); engine.step(60); assert.equal(engine.menu.api.studio_samples() & 1, 1, "a sound of the stick"); assert.equal(said(engine, /^CATCH pad/), 0);
  hold(engine, 2); press(engine, KEY.PAD1, 2); engine.step(100); assert.ok(has(engine, "NOTHING CAUGHT") && has(engine, "DECK NOT PLAYING"));
  const off = await start("catch = off"); hold(off, 1); assert.equal(off.menu.api.studio_samples() >> 16, 0, "no sound and no CATCH: HOT CUE is the player's");
  const bad = await start("", 5); hold(bad, 1); assert.equal(bad.menu.api.studio_samples() >> 16, 1, "no sound can play: the page CATCH"); assert.equal(open(bad), "CATCH");
  openMenu(engine); assert.ok(menuRow(engine, "Sample pad")); press(engine, KEY.KNOB); for (let i = 0; i < 12; i += 1) turn(engine, 1); engine.step(100); assert.ok(has(engine, "Empty pads") && has(engine, "Lows of loops"));
});

test("two pages: with eight sounds HOT CUE held opens SAMPLES, held once more it is CATCH, and there all eight pads catch", { skip }, async () => {
  for (const view of ["view = player", "view = cdj view\ncdjview_layout = stacked", "view = cdj view\ncdjview_layout = vertical", "view = vj view"]) {
    const engine = await start(view, 0); hold(engine, 1); assert.equal(open(engine), "SAMPLES", view); assert.ok(has(engine, "Air horn") && !has(engine, "the last 4 bars"));
    hold(engine, 1); assert.equal(open(engine), "CATCH", view); hold(engine, 1); assert.equal(open(engine), "SAMPLES", view); hold(engine, 1); assert.equal(open(engine), "CATCH", view);
    assert.ok(!has(engine, "Air horn")); assert.equal(engine.menu.api.studio_samples() >> 16, 1, "the pads stay ours, and only this side's");
    caught(engine, 0); caught(engine, 3); assert.equal(said(engine, /^CATCH pad [14]: 4 bars of deck 1/), 2, view); assert.equal(engine.menu.api.studio_samples() & 255, 0, "no sound of the stick");
  }
});

test("deck 2's four pads catch deck 2 on the page CATCH", { skip }, async () => {
  const engine = await start("", 0); engine.decks[1].playing = true; engine.step(16000); hold(engine, 2); hold(engine, 2);
  for (let pad = 0; pad < 4; pad += 1) caught(engine, pad, 2);
  assert.equal(said(engine, /^CATCH pad [5-8]: 4 bars of deck 2/), 4);
});

test("the page used last opens again; the first time without a sound it is CATCH", { skip }, async () => {
  const none = await start("", 1); hold(none, 1); assert.equal(open(none), "CATCH");
  const engine = await start("", 0), end = () => { press(engine, KEY.HOT_CUE, 1); engine.step(300); };
  hold(engine, 1); hold(engine, 1); end(); assert.equal(engine.menu.api.studio_samples() >> 16, 0, "the pads are hot cues"); hold(engine, 1); assert.equal(open(engine), "CATCH");
  hold(engine, 1); end(); hold(engine, 1); assert.equal(open(engine), "SAMPLES");
});

test("a loop goes on when the page changes, and its pad on SAMPLES is the sound of the stick", { skip }, async () => {
  const engine = await start("", 0); hold(engine, 1); hold(engine, 1); caught(engine); press(engine, KEY.PAD1, 1); engine.step(700); assert.ok(has(engine, "ON"));
  hold(engine, 1); assert.ok(has(engine, "SHIFT + HOT CUE: stop loops"), "it still sounds"); assert.equal(said(engine, /^CATCH all loops end/), 0);
  press(engine, KEY.PAD1, 1); engine.step(60); assert.equal(engine.menu.api.studio_samples() & 1, 1, "pad 1 is Air horn"); engine.step(2600);
  hold(engine, 1); assert.ok(has(engine, "ON"), "and the loop is where it was");
});

test("SHIFT + TURN over the open panel changes the screen, as without it; the page stays", { skip }, async () => {
  const engine = await start("", 0); hold(engine, 1); assert.equal(open(engine), "SAMPLES"); assert.equal(screens(engine), 1); assert.equal(open(engine), "SAMPLES"); assert.equal(engine.menu.api.studio_samples() >> 16, 1);
});

test("catch = off is one page: HOT CUE held again ends it at once, as a short one", { skip }, async () => {
  const off = await start("catch = off", 0); hold(off, 1); assert.equal(open(off), ""); assert.ok(has(off, "Air horn")); assert.equal(screens(off), 1);
  off.key(KEY.HOT_CUE, 1, OP.DOWN); off.step(60); assert.equal(off.menu.api.studio_samples() >> 16, 0); off.step(900); off.key(KEY.HOT_CUE, 1, OP.UP); off.step(200); assert.equal(off.menu.api.studio_samples() >> 16, 0);
});
