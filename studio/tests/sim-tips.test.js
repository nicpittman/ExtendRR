/* The tips on the simulator: the line of a screen, the sheet of a held SHIFT, a word at the right moment (source/src/mods/tips). The
 * texts are read from its table (js/tips-text.js), so this file repeats none.
 *
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { createHash } from "node:crypto";
import { boot, press, shift, turn, withShift, openMenu, menuRow, menuSet, logged, hasModule, RELEASE, KEY, OP } from "./fixtures/sim.mjs";

const skip = hasModule("tips") ? false : "this version of ExtendRR has no tips";
const MINE = /^(cdjview\w*|view|browser|tips|splash|mixer|keep_songs) = .*$/gm;
const start = async (more = "", tips = "tips = on\n", rescue = false) => {      /* rescue: with the small sign of Song rescue */
  const engine = await boot("", { tips: true, rescue, config: `${RELEASE.replace(MINE, "")}\nsplash = off\nmixer = on\n${tips}${more}` });
  for (const deck of engine.decks) deck.playing = false;
  return engine;
};
const lines = (engine) => logged(engine).filter((line) => line.startsWith("TIPS line")), count = (engine) => lines(engine).length;
const box = (engine) => { const o = engine.screenState().overlay; return o ? { x: o.x, y: o.y, w: o.w, h: o.h } : null; };
const small = (engine) => { const o = box(engine); return !!o && o.w < 500 && o.h <= 32; };
const pixels = (engine) => { const o = engine.screenState().overlay; return o ? createHash("sha1").update(Uint16Array.from(o.pixels)).digest("hex") : ""; };
const list = (engine, open) => { press(engine, KEY.BROWSE); engine.step(open ? 700 : 400); };

test("PLAY screen: one line between the waveforms, right of the playhead; four seconds; twice, then never", { skip }, async () => {
  const engine = await start(); engine.decks[0].playing = true;
  engine.step(1500); assert.ok(small(engine)); const { x, y, w, h } = box(engine); assert.ok(x > 280 && x + w <= 668 && y === 142 && h === 18, `${x},${y} ${w}x${h}`);
  engine.step(2500); assert.ok(small(engine), "still there"); engine.step(1500); assert.equal(box(engine), null, "gone by itself");
  engine.step(20000); assert.equal(count(engine), 1);
  list(engine, true); engine.step(6000); list(engine, false); engine.step(1500); assert.ok(small(engine), "the second time");
  press(engine, KEY.PLAY, 1); engine.step(500); assert.equal(box(engine), null, "gone with a press");
  list(engine, true); engine.step(6000); list(engine, false); engine.step(3000); assert.equal(box(engine), null, "not a third time");
  assert.equal(lines(engine).filter((line) => /PLAY SCREEN/.test(line)).length, 2);
});

test("SHIFT + BACK out of a view: the way back, for a few seconds, each time; not after SHIFT + TURN, not with tips off", { skip: skip || (hasModule("cdjview") ? false : "no views") }, async () => {
  const mixing = async (more, tips, rescue) => { const engine = await start(more, tips, rescue); for (const deck of engine.decks) deck.playing = true; engine.step(3000); return engine; };      /* two decks heard: no other line comes */
  for (const view of hasModule("visualiser") ? ["cdj view", "vj view"] : ["cdj view"]) {
    const engine = await mixing(`view = ${view}\n`, "tips = first\n"), says = () => engine.menu.texts().some((t) => t.text === (view === "vj view" ? "CDJ, VJ VIEW" : "CDJ VIEW"));
    withShift(engine, () => press(engine, KEY.BACK)); engine.step(1500); assert.ok(small(engine) && says(), `${view}: it is there`);
    engine.step(4000); assert.equal(box(engine), null, "and gone by itself");
    shift(engine, true); turn(engine, view === "vj view" ? 2 : 1); shift(engine, false); engine.step(1500); assert.equal(box(engine).w, 800, "it is true: the view is back");
    withShift(engine, () => press(engine, KEY.BACK)); engine.step(1500); assert.ok(small(engine), "the second time too");
    const turned = await mixing(`view = ${view}\n`); shift(turned, true); turned.step(40); turn(turned, -1); if (view === "vj view") turn(turned, -1); turned.step(300); shift(turned, false); turned.step(1500); assert.equal(box(turned), null, `${view}, SHIFT + TURN: the DJ knows the way`);
    const kept = await mixing(`view = ${view}\nkeep_songs = on\n`, undefined, true); kept.step(20000); withShift(kept, () => press(kept, KEY.BACK)); kept.step(1500); assert.ok(kept.menu.texts().some((t) => t.text === "SHIFT + TURN") && box(kept).w > 80, "before the small sign of Song rescue"); kept.step(4500); assert.ok(box(kept)?.w === 80, "which comes after it");
    const off = await mixing(`view = ${view}\n`, "tips = off\n"); withShift(off, () => press(off, KEY.BACK)); off.step(1500); assert.equal(box(off), null, "tips = off");
  }
});

test("first time only: once; off: nothing, and every picture as without tips", { skip }, async () => {
  const first = await start("", "tips = first\n"); first.step(6000); list(first, true); first.step(6000); list(first, false); first.step(4000);
  assert.equal(lines(first).filter((line) => /PLAY SCREEN/.test(line)).length, 1);
  const off = await start("", "tips = off\n"); off.step(6000); list(off, true); off.step(3000); list(off, false); off.step(3000); assert.equal(count(off), 0); assert.equal(box(off), null);
  shift(off, true); off.step(800); const plain = box(off); shift(off, false); off.step(100);
  const on = await start(); on.step(8000); shift(on, true); on.step(800); assert.notDeepEqual(box(on), plain, "with tips it is another sheet"); shift(on, false);
  openMenu(off); assert.ok(menuRow(off, "Tips")); assert.equal(off.snapshot().menu.value.toLowerCase(), "off");
  assert.equal(menuSet(off, "Tips", 2).toLowerCase(), "on"); off.step(600); assert.ok(logged(off).some((line) => line === "TIPS on"));
});

test("each layout has its own in the foot, and the picture under it is the same before and after", { skip: skip || (hasModule("cdjview") ? false : "no views") }, async () => {
  for (const view of ["cdjview_layout = stacked\nview = cdj view", "cdjview_layout = single\nview = cdj view", "cdjview_layout = double\nview = cdj view", "cdjview_layout = vertical\nview = cdj view"]) {
    const still = `${view}\nkeep_songs = off\n`;      // Song rescue changes the sign beside each song while it is copied: its small disk fills
    const engine = await start(still), quiet = await start(still, "tips = off\n");
    engine.step(1500); quiet.step(8500);
    const a = [...engine.screenState().overlay.pixels]; engine.step(7000);
    const b = engine.screenState().overlay.pixels; let inside = 0, outside = 0;
    for (let i = 0; i < a.length; i += 1) if (a[i] !== b[i]) { const x = i % 800, y = Math.floor(i / 800); if (x >= 376 && y >= 458) inside += 1; else outside += 1; }
    assert.ok(inside > 300, `${view}: ${inside}`); assert.equal(outside, 0, `${view}: only in the foot`); assert.equal(count(engine), 1, view);
    assert.equal(pixels(engine), pixels(quiet), `${view}: gone, not a pixel is left`);
  }
});

test("two decks heard together: no line; the player's list and ours have one each", { skip }, async () => {
  const mix = await start(); for (const deck of mix.decks) deck.playing = true;
  mix.step(6000); assert.equal(count(mix), 0);
  const ours = await start("browser = mods\n"); ours.step(6000); list(ours, true);
  const open = pixels(ours); assert.match(lines(ours).at(-1), /SONG LIST/); ours.step(5500); assert.notEqual(pixels(ours), open);
  const plain = await start("browser = mods\n", "tips = off\n"); plain.step(6000); list(plain, true); plain.step(5500); assert.equal(pixels(ours), pixels(plain), "the headings are back");
  press(ours, KEY.KNOB); ours.step(600); press(ours, KEY.KNOB); ours.step(700); assert.match(lines(ours).at(-1), /SONG LIST, SONGS/);
  turn(ours, 1); ours.step(500); press(plain, KEY.KNOB); plain.step(600); press(plain, KEY.KNOB); plain.step(700); turn(plain, 1); plain.step(500); assert.equal(pixels(ours), pixels(plain), "a turn takes it away");
});

test("the sheet is of the screen one is on; the menu, a combination and shift_help = off are as before", { skip }, async () => {
  const seen = new Set();
  for (const more of ["view = player\n", "view = cdj view\n", "view = vj view\n"]) {
    const engine = await start(more); engine.step(6000); shift(engine, true); engine.step(800); seen.add(pixels(engine)); shift(engine, false); engine.step(200);
    assert.deepEqual(logged(engine).filter((line) => line.startsWith("SHIFT_NO_ROOM")), [], more);
  }
  assert.equal(seen.size, 3);
  const engine = await start(); engine.step(6000); withShift(engine, () => press(engine, KEY.MENU)); engine.step(300); assert.ok(engine.snapshot().menu.open);
  const menu = pixels(engine); engine.step(6000); assert.equal(pixels(engine), menu, "no line over the menu");
});

test("BACK alone in a view says how to leave it, each time, and takes nothing from the player", { skip: skip || (hasModule("cdjview") ? false : "no views") }, async () => {
  const engine = await start("view = cdj view\n"); engine.step(8000);
  for (let i = 0; i < 3; i += 1) {
    const before = pixels(engine); press(engine, KEY.BACK); engine.step(700); assert.notEqual(pixels(engine), before); engine.step(6000); assert.equal(pixels(engine), before);
  }
});

test("cost: a line is drawn while it fades, and not once in between", { skip }, async () => {
  const engine = await start(); let shown = 0, last = "";
  for (let t = 0; t < 6000; t += 15) { engine.step(15); const now = small(engine) ? pixels(engine) : ""; if (now !== last) { shown += 1; last = now; } }
  assert.ok(shown >= 6 && shown <= 11, `${shown} pictures`);
});
