/* The sampler on the screen (source/src/mods/samples/smp_panel.c) as a DJ uses it: it is there with the pads, in every view, over the deck
 * that does not play; BACK and TRACK MARK make it a thin line and bring it back; the knob stays free; the menu and the lists go first.
 * Drawing, places and threads: source/tests/host_sampler_test.c.
 *
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { existsSync } from "node:fs";
import { boot, hasModule, KEY, logged, press, RELEASE, shift, turn } from "./fixtures/sim.mjs";
import { OP } from "../sim/input.js";

const skip = hasModule("samples") ? false : "this version has no sample pad";
const mark = existsSync(new URL("../../source/src/platform/panels.c", import.meta.url));      /* TRACK MARK for all our panels */
const start = async (view, more = "") => {
  const engine = await boot("", { config: `${RELEASE.replace("splash = explode", "splash = off").replace(/^(sample_pad|view|cdjview_layout|screen_keys) = .*$/gm, "")}\nsample_pad = on\n${more || "screen_keys = extendrr"}\n${view}` });
  engine.menu.api.studio_samples_stick(0); engine.decks[0].playing = true; engine.decks[1].playing = false; engine.step(2500); return engine;
};
const VIEWS = ["view = player", ...["stacked", "double", "vertical", "single"].map((layout) => `view = cdj view\ncdjview_layout = ${layout}`), "view = vj view"];
const hold = (engine, deck) => { engine.key(KEY.HOT_CUE, deck, OP.DOWN); engine.step(700); engine.key(KEY.HOT_CUE, deck, OP.UP); engine.step(200); };
const TRACK_MARK = 0x0409;
const samples = (engine) => engine.menu.api.studio_samples() >> 16;
const words = (engine) => engine.menu.texts().map((text) => text.text);
/* What is on the plane, not what was drawn once: the panel's first words stand on light, at the top left of the rows from 290 on */
const rgb = (r, g, b) => (r >> 3) << 11 | (g >> 2) << 5 | b >> 3, LIGHT = rgb(223, 229, 238), GREEN = rgb(72, 236, 112);      /* ui/dock.h, ui/theme.h */
const large = (engine) => {
  const o = engine.screenState().overlay; if (!o) return false;
  const row = 296 - o.y; if (row < 0 || row >= o.h) return false;
  return o.pixels.slice(row * o.w, (row + 1) * o.w).filter((dot) => dot === LIGHT).length > 90;
};
const eight = ["Air horn", "Siren", "Clap", "Rewind", "Kick", "Bell", "Drop"];

for (const view of VIEWS) test(`${view.split(" = ").at(-1)}: all eight are there with the pads, and gone with them`, { skip }, async () => {
  const engine = await start(view); assert.ok(!large(engine)); hold(engine, 2);
  assert.ok(large(engine)); assert.ok(engine.menu.texts().every((text) => !text.cut || text.text.startsWith("Long riser")), "nothing is cut but a long name"); for (const name of eight) assert.ok(words(engine).join(" ").includes(name), name); assert.ok(words(engine).includes("DECK 2 PADS: SAMPLES")); assert.ok(words(engine).includes("DECK 1 PADS")); assert.ok(words(engine).includes("HOLD HOT CUE: samples"));
  engine.step(60000); assert.ok(large(engine), "a minute later"); assert.ok(engine.decks[0].playing);
  press(engine, KEY.HOT_CUE, 2); engine.step(300); assert.ok(!large(engine)); assert.equal(samples(engine), 0);
});

test("BACK makes it a thin line, the pads stay samples, and that is remembered", { skip }, async () => {
  for (const view of VIEWS) {
    const engine = await start(view); hold(engine, 2); press(engine, KEY.BACK); engine.step(200); assert.ok(!large(engine), view); assert.equal(samples(engine), 2, view);
    press(engine, KEY.HOT_CUE, 2); engine.step(300); hold(engine, 1); assert.ok(!large(engine), `${view}: small as it was left`); assert.equal(samples(engine), 1);
  }
});

test("BACK does one thing: the panel, not the words of CDJ View, and an open line of settings goes first", { skip }, async () => {
  /* CDJ View writes with letters of its own, so by a pixel: right of the artist's name on deck 1, black, or the band behind "SHIFT + BACK: EXIT" */
  const band = (engine) => { const o = engine.screenState().overlay; return o.pixels[32 * o.w + 250] !== 0; };
  const stacked = await start(VIEWS[1]); stacked.step(9000); assert.ok(!band(stacked)); hold(stacked, 2); press(stacked, KEY.BACK); stacked.step(200);
  assert.ok(!large(stacked)); assert.ok(!band(stacked), "nothing about leaving"); press(stacked, KEY.BACK); stacked.step(200); assert.ok(band(stacked), "the next BACK is the view's again");
  for (const view of VIEWS.slice(1, 5)) {
    const engine = await start(view); press(engine, TRACK_MARK); engine.step(200); hold(engine, 2); assert.ok(large(engine));
    press(engine, KEY.BACK); engine.step(200); assert.ok(large(engine), `${view}: the line of settings was open, BACK closed that one`);
    press(engine, KEY.BACK); engine.step(200); assert.ok(!large(engine), `${view}: and the next one the panel`); assert.equal(samples(engine), 2);
  }
});

test("TRACK MARK hides it and brings it back, one press at a time", { skip: skip || (mark ? false : "without platform/panels.c") }, async () => {
  for (const view of VIEWS) {
    const engine = await start(view); hold(engine, 2); assert.ok(words(engine).includes("BACK or TRACK MARK: hide"), view);
    for (const there of [false, true, false, true]) { press(engine, TRACK_MARK); engine.step(200); assert.equal(large(engine), there, view); assert.equal(samples(engine), 2, "the pads stay as they are"); }
    press(engine, TRACK_MARK); engine.step(200); assert.ok(words(engine).includes("TRACK MARK: show"), `${view}: how to get it back`); engine.step(5000); assert.ok(!words(engine).includes("TRACK MARK: show"), "for a moment");
  }
});

test("both decks and the stock keys: how to get it back is there in full", { skip: skip || (mark ? false : "without platform/panels.c") }, async () => {
  for (const view of VIEWS) {
    const engine = await start(view, "screen_keys = stock"); hold(engine, 1); hold(engine, 2); press(engine, KEY.BACK); engine.step(200);
    const says = engine.menu.texts().filter((text) => text.text === "SHIFT + TRACK MARK: show"); assert.equal(says.length, 2, view); assert.ok(says.every((text) => !text.cut), view);
  }
});

test("the knob is not taken", { skip }, async () => {
  for (const view of VIEWS) {
  const plain = await start(view), engine = await start(view); hold(engine, 2); plain.step(900);
  for (const op of [[KEY.KNOB, 0, OP.TURN, 1], [KEY.KNOB, 0, OP.DOWN], [KEY.KNOB, 0, OP.UP]]) assert.equal(engine.key(...op), plain.key(...op), `${view}: the knob as without it`);
  }
});

test("the menu goes first, and after it the panel is there again", { skip }, async () => {
  const engine = await start("view = player"); hold(engine, 2);
  press(engine, KEY.MENU); engine.step(200); assert.ok(engine.snapshot().menu.open, "MENU"); assert.ok(!large(engine), "the menu goes first"); turn(engine, 1);
  for (let i = 0; i < 6 && engine.snapshot().menu.open; i += 1) press(engine, KEY.BACK); engine.step(400);
  assert.ok(!engine.snapshot().menu.open); assert.ok(large(engine), "after the menu it is there again"); assert.equal(samples(engine), 2);
  shift(engine, true); press(engine, KEY.BACK); shift(engine, false); engine.step(300); assert.ok(!large(engine)); assert.equal(samples(engine), 0, "SHIFT + BACK: hot cues again");
});

test("a pad lights up in it while its sound is heard", { skip }, async () => {
  const engine = await start("view = player"); hold(engine, 2); const green = () => { let n = 0; for (const p of engine.screenState().overlay.pixels) n += p === GREEN; return n; };
  assert.equal(green(), 0); press(engine, KEY.PAD1 + 1, 2, 30); engine.step(100); assert.ok(green() > 3000, "pad 6"); assert.ok(logged(engine).some((line) => /^SAMPLES deck 2: the pads are samples/.test(line)));
  shift(engine, true); press(engine, KEY.PAD1 + 1, 2); shift(engine, false); engine.step(1200); assert.equal(green(), 0, "SHIFT + pad stops it");
});

/* In STACKED the Groovebox lies over the waveforms of the deck that is not played, and the deck that plays keeps all of its own: sim-groove.test.js */
test("sample pad, CATCH and Groovebox: both decks above them, the same as above the FX page, in every layout and in VJ View", { skip }, async () => {
  for (const view of VIEWS.slice(1)) {
    const engine = await start(view, "screen_keys = extendrr\ngroove = on"), decks = () => { engine.step(700); const o = engine.screenState().overlay; return o.w === 800 ? o.pixels.slice(0, 288 * 800).join() : ""; };
    engine.player("play", 0); engine.step(9000); const plain = decks();                     /* nothing moves */
    shift(engine, true); press(engine, KEY.COLOR_ECHO, 1); shift(engine, false); const fx = decks(); press(engine, KEY.BACK); assert.notEqual(fx, plain, `${view}: the FX page`);
    hold(engine, 1); assert.ok(large(engine), view); const sampler = decks(); assert.notEqual(sampler, plain, `${view}: the panel lies over the picture`); assert.equal(sampler, fx, `${view}: sample pad`);
    hold(engine, 1); assert.equal(decks(), fx, `${view}: CATCH`); press(engine, KEY.HOT_CUE, 1); if (!/vj view/.test(view)) assert.equal(decks(), plain, `${view}: closed, the picture is whole`);
    engine.key(KEY.SLIP_LOOP, 1, OP.DOWN); engine.step(700); engine.key(KEY.SLIP_LOOP, 1, OP.UP); if (/stacked/.test(view)) assert.notEqual(decks(), plain, `${view}: Groovebox`); else assert.equal(decks(), fx, `${view}: Groovebox`);
  }
});

test("a pad that sounds is green like its tile, the others keep their own colour", { skip }, async () => {
  const engine = await start(VIEWS[1]); engine.step(8000); hold(engine, 1); const pad = (n) => engine.menu.ledColour(17 + n, 1); engine.step(200);
  assert.deepEqual([pad(0), pad(1)], [0xff6000, 0xff6000], "ready"); press(engine, KEY.PAD1, 1, 30); engine.step(60); assert.deepEqual([pad(0), pad(1)], [0x28ff50, 0xff6000], "pad 1 sounds"); engine.step(4000); assert.equal(pad(0), 0xff6000, "over");
});
test("the thin line of one deck stands at the right of CDJ View's last line: no word at the left is cut, and it is green while something sounds", { skip }, async () => {
  const AMBER = rgb(255, 176, 0), tag = (engine) => { const o = engine.screenState().overlay; return o.pixels[461 * o.w + 388]; };
  for (const view of VIEWS.slice(1, 5)) for (const deck of [1, 2]) {
    const engine = await start(view); engine.step(8000); hold(engine, deck); press(engine, KEY.BACK); engine.step(2000); const o = engine.screenState().overlay;
    assert.ok(o.pixels.slice(469 * 800 + 380, 469 * 800 + 386).every((dot, i, all) => dot === all[0]), `${view}: nothing runs into it`); const quiet = tag(engine);
    press(engine, KEY.PAD1, deck, 30); engine.step(100); assert.equal(tag(engine), GREEN, `${view}, deck ${deck}: it sounds`); assert.notEqual(quiet, GREEN); engine.step(4000); assert.equal(tag(engine), quiet, "over"); void AMBER;
  }
});
