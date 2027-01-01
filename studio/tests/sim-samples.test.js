/* The sample pad (source/src/mods/samples) as a DJ uses it: what opens it, what ends it, the sign on every screen, the page.
 * Its eight sounds are tones made up by wasm/samples_host.c.
 *
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, logged, menuRow, openMenu, press, shift, turn, hasModule, KEY, RELEASE } from "./fixtures/sim.mjs";
import { OP } from "../sim/input.js";

const skip = hasModule("samples") ? false : "this version of ExtendRR has no sample pad";
const start = async (lines = "sample_pad = on\n", what = 0) => {
  const engine = await boot("", { config: `${RELEASE.replace("splash = explode", "splash = off").replace(/^(sample_pad|view) = .*$/gm, "")}\n${lines}` });
  engine.menu.api.studio_samples_stick(what);
  for (const deck of engine.decks) { deck.playing = true; deck.hotCues[0] = 30000; }
  engine.step(2500);
  return engine;
};
const state = (engine) => { const bits = engine.menu.api.studio_samples(); return { sounds: bits & 255, waits: bits >> 8 & 255, decks: bits >> 16 }; };
const hold = (engine, id, deck, ms = 700) => { engine.key(id, deck, OP.DOWN); engine.step(ms); const kept = engine.key(id, deck, OP.UP); engine.step(100); return kept; };
const box = (engine) => { const o = engine.screenState().overlay; return o ? [o.w, o.h, o.x, o.y] : null; };
/* amber in the last line of CDJ View or the first of VJ View, deck 2's half: SAMPLES stands on it */
const amber = (engine, top) => { const o = engine.screenState().overlay; let n = 0; for (let y = top ? 0 : 458; y < (top ? 22 : 480); y += 1) for (let x = 400; x < 800; x += 1) n += o.pixels[y * o.w + x] === ((255 >> 3) << 11 | (190 >> 2) << 5); return n; };
const words = (engine) => engine.menu.texts().map((text) => text.text);
const page = (engine) => { openMenu(engine); engine.step(100); assert.ok(menuRow(engine, "Sample pad")); press(engine, KEY.KNOB); engine.step(200); assert.equal(engine.snapshot().menu.page, "sample pad"); };

test("off: HOT CUE held and the pads are the player's", { skip }, async () => {
  const engine = await start("sample_pad = off\n"), deck = engine.decks[0];
  assert.equal(hold(engine, KEY.HOT_CUE, 1), false); assert.equal(state(engine).decks, 0); assert.equal(box(engine), null); deck.pages["hot-cue"] = 1;
  assert.equal(engine.key(KEY.PAD1, 1, OP.DOWN), false); engine.step(50); assert.ok(deck.positionMs >= 30000 && deck.positionMs < 31000, "the hot cue plays");
});

test("a short HOT CUE is the player's; held for half a second it is not, and the pads of that deck are samples", { skip }, async () => {
  const engine = await start(), [one, two] = engine.decks;
  one.padMode = "beat-loop"; engine.step(50);
  press(engine, KEY.HOT_CUE, 1, 200); engine.step(100); assert.equal(one.padMode, "hot-cue", "tapped: back to the hot cues"); assert.equal(state(engine).decks, 0);
  hold(engine, KEY.HOT_CUE, 1); assert.equal(state(engine).decks, 1); assert.deepEqual(box(engine), [792, 190, 4, 290], "all eight"); press(engine, KEY.BACK); engine.step(200); assert.deepEqual(box(engine), [400, 40, 0, 302], "BACK: the sign");
  const at = one.positionMs; assert.equal(engine.key(KEY.PAD1, 1, OP.DOWN), true); engine.step(60); assert.equal(engine.key(KEY.PAD1, 1, OP.UP), true);
  assert.ok(one.positionMs < at + 200, "no hot cue"); assert.equal(state(engine).sounds, 1); engine.step(1600); assert.equal(state(engine).sounds, 0, "1.4 s later it is over");
  engine.key(KEY.PAD1, 2, OP.DOWN); engine.step(60); engine.key(KEY.PAD1, 2, OP.UP); assert.ok(two.positionMs >= 30000, "deck 2 still has its hot cues");
  shift(engine, true); press(engine, KEY.PAD1, 1); shift(engine, false); engine.step(100); assert.equal(one.hotCues[0], 30000, "SHIFT + pad deletes nothing");
});

test("every way out", { skip }, async () => {
  const engine = await start(), [one] = engine.decks, open = () => { hold(engine, KEY.HOT_CUE, 1); assert.equal(state(engine).decks & 1, 1); };
  for (const id of [KEY.HOT_CUE, KEY.BEAT_LOOP, KEY.BEAT_JUMP, KEY.SLIP_LOOP].filter(Boolean)) { open(); engine.key(id, 1, OP.DOWN); if (id !== KEY.HOT_CUE) assert.equal(state(engine).decks, 0, "at once"); engine.step(30); engine.key(id, 1, OP.UP); assert.equal(state(engine).decks, 0, "HOT CUE when it is let go: held it is the page CATCH"); engine.step(900); assert.equal(state(engine).decks, 0); }
  open(); hold(engine, KEY.HOT_CUE, 2); assert.equal(state(engine).decks, 3); shift(engine, true); press(engine, KEY.BACK); shift(engine, false); engine.step(100); assert.equal(state(engine).decks, 0, "SHIFT + BACK: both");
  open(); one.playing = false; engine.load(0, engine.decks[1].track.id); engine.step(3000); assert.equal(state(engine).decks, 0, "a new song");
  engine.step(300); assert.equal(box(engine), null, "no sign is left behind");
});

test("SHIFT + BACK with the pads on samples: the pads go back, the view stays, and once more leaves the view", { skip }, async () => {
  const back = (engine) => { shift(engine, true); press(engine, KEY.BACK); shift(engine, false); engine.step(400); };
  for (const view of ["cdj view", "vj view"]) {
    const engine = await start(`sample_pad = on\nview = ${view}\n`), left = () => logged(engine).filter((line) => /^CDJVIEW_KEY SHIFT \+ BACK: the player's own screen/.test(line)).length;
    hold(engine, KEY.HOT_CUE, 1); hold(engine, KEY.HOT_CUE, 2); assert.equal(state(engine).decks, 3, view);
    back(engine); assert.equal(state(engine).decks, 0, `${view}: hot cues again`); assert.equal(left(), 0, `${view}: it stays`);
    back(engine); assert.equal(left(), 1, `${view}: once more is the stock screen`);
  }
});

test("BEAT waits for the beat, HOLD ends with the pad", { skip }, async () => {
  const engine = await start("sample_pad = on\nsample_1 = beat\nsample_2 = hold\n"); hold(engine, KEY.HOT_CUE, 1);
  let waited = 0; for (let i = 0; i < 6; i += 1) { press(engine, KEY.PAD1, 1, 10); waited += state(engine).waits & 1; engine.step(130); } assert.ok(waited >= 3, `waited ${waited} of 6`);
  engine.step(600); assert.equal(state(engine).waits, 0); engine.step(1500);
  engine.key(KEY.PAD1 + 1, 1, OP.DOWN); engine.step(500); assert.equal(state(engine).sounds, 2); engine.key(KEY.PAD1 + 1, 1, OP.UP); engine.step(60); assert.equal(state(engine).sounds, 0);
});

test("the sign is there on every screen, with the menu and the SHIFT sheet too", { skip }, async () => {
  for (const [view, sign] of [["player", [400, 40, 400, 302]], ["cdj view", null], ["vj view", null]]) {
    const engine = await start(`sample_pad = on\nview = ${view}\n`); hold(engine, KEY.HOT_CUE, 2); engine.step(200); press(engine, KEY.BACK); engine.step(200);      /* the panel with all eight: sim-sampler.test.js */
    const says = () => words(engine).some((text) => /^(DECK 2 PADS: SAMPLES|2 SAMPLES)$/.test(text));
    assert.ok(says(), view); if (!sign) assert.ok(amber(engine, view === "vj view") > 1000, `${view}: the sign`); if (sign) assert.deepEqual(box(engine), sign); else assert.deepEqual(box(engine), [800, 480, 0, 0], `${view} stays`);
    openMenu(engine); engine.step(200); assert.ok(says(), `${view}, menu`); openMenu(engine); engine.step(300);
    shift(engine, true); engine.step(1000); assert.ok(says(), `${view}, SHIFT held`); assert.ok(words(engine).includes("SAMPLE PADS")); shift(engine, false); engine.step(300); assert.ok(says(), `${view}, after it`);
    press(engine, KEY.HOT_CUE, 2); engine.step(300); assert.ok(sign ? !box(engine) : amber(engine, view === "vj view") < 100, `${view}: and gone`);
  }
});

test("the page: on and off, each pad's way, and what is not used says why", { skip }, async () => {
  const engine = await start("sample_pad = off\n", 4); page(engine);
  press(engine, KEY.KNOB); engine.step(800); assert.ok(logged(engine).some((line) => /SETTING sample_pad = on/.test(line)));
  for (const text of ["Air horn", "1.4 s", "Cannot be played", "Not enough memory", "No sound in the file", "Cannot be read"]) assert.ok(words(engine).includes(text), text);
  turn(engine, 1); turn(engine, 1); press(engine, KEY.KNOB); turn(engine, 1); press(engine, KEY.BACK); assert.ok(!logged(engine).some((line) => /SETTING sample_2/.test(line)), "BACK leaves it");
  press(engine, KEY.KNOB); turn(engine, 1); press(engine, KEY.KNOB); engine.step(100); assert.ok(logged(engine).some((line) => /SETTING sample_2 = hold/.test(line)));
  assert.ok(words(engine).includes("HOLD")); press(engine, KEY.BACK); engine.step(100); assert.equal(engine.snapshot().menu.page, "pads and cues"); assert.equal(engine.snapshot().menu.label, "Sample pad");
});

test("the page: no text is cut or touches another one, whatever it shows", { skip }, async () => {
  const bad = new Set(), look = (engine, where) => {
    engine.step(60); const all = engine.menu.texts().filter((text) => text.wide === 400);
    assert.ok(all.length > 20, where);
    all.forEach((a, i) => { if (a.cut) bad.add(`${where}: cut "${a.text}"`); all.slice(i + 1).forEach((b) => { if (a.x < b.x + b.w + 3 && b.x < a.x + a.w + 3 && a.y < b.y + b.h + 1 && b.y < a.y + a.h + 1) bad.add(`${where}: "${a.text}" touches "${b.text}"`); }); });
  };
  for (const what of [0, 1, 2, 3, 4, 5]) {
    const engine = await start("sample_pad = off\n", what); page(engine); look(engine, `${what} off`); press(engine, KEY.KNOB); engine.step(800); look(engine, `${what} on`);
    for (let field = 1; field < 14; field += 1) {
      turn(engine, 1); look(engine, `${what} field ${field}`); if (field === 11 || field === 12) continue;
      press(engine, KEY.KNOB); for (let n = 0; n < 5; n += 1) { look(engine, `${what} field ${field}, choice ${n}`); turn(engine, n ? 1 : -5); } press(engine, KEY.KNOB); look(engine, `${what} field ${field} taken`);
    }
  }
  assert.deepEqual([...bad], []);
});

for (const [what, value, help] of [[1, "NO STICK", /Insert the ExtendRR stick/], [2, "NO FOLDER", /Make a folder SAMPLES/], [3, "NO SOUNDS", /empty/], [5, "NO SOUNDS", /No file in SAMPLES can play/]]) {
  test(`${value} (${what}): the row says it, HOT CUE stays the player's`, { skip }, async () => {
    const engine = await start("sample_pad = on\ncatch = off\n", what);
    assert.equal(hold(engine, KEY.HOT_CUE, 1), false); assert.equal(state(engine).decks, 0);
    openMenu(engine); assert.ok(menuRow(engine, "Sample pad")); engine.step(100); assert.equal(engine.snapshot().menu.value, value); assert.match(words(engine).join(" "), help);
  });
}
