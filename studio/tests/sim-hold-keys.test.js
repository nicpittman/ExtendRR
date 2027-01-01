/* Launch on the bar (SHIFT + PLAY), tempo glide (SHIFT + MASTER TEMPO) and the pad light show, as a DJ uses them
 * (source/src/mods/launch, glide, padlights). */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, press, turn, openMenu, menuRow, logged, KEY, RELEASE } from "./fixtures/sim.mjs";
import { OP } from "../sim/input.js";

const quiet = RELEASE.replace("splash = explode", "splash = off").replace(/^(launch_bar|tempo_glide|pad_lights) = .*$/gm, "");
const start = async (lines) => {
  const engine = await boot("", { config: `${quiet}\n${lines}` });
  engine.step(2500);
  for (const deck of engine.decks) deck.playing = false;
  engine.decks[0].playing = true; engine.masterDeck = 0; engine.step(3000);
  return engine;
};
const shifted = (engine, action, deck) => { engine.key(KEY.SHIFT, deck + 1, OP.DOWN); engine.player(action, deck); engine.key(KEY.SHIFT, deck + 1, OP.UP); };
const saw = (engine, pattern) => logged(engine).some((line) => pattern.test(line));
/* Beats since the grid began, with a bar's "one". */
const beats = (deck) => (deck.positionMs - deck.analysis.firstBeatMs) / deck.analysis.beatMs;

test("SHIFT + PLAY: the deck starts with the other one's next bar, and stays put until then", async () => {
  const engine = await start("launch_bar = on\n"), [one, two] = engine.decks, at = two.positionMs;
  shifted(engine, "play", 1);
  assert.equal(two.playing, false); assert.equal(two.positionMs, at);
  let waited = 0;
  while (!two.playing && waited < 5000) { engine.step(15); waited += 15; }
  const off = (beats(one) % 4 + 4) % 4, ms = Math.min(off, 4 - off) * one.analysis.beatMs;
  assert.ok(two.playing && waited > 60, `it starts by itself, after ${waited} ms`);
  assert.ok(ms < 35, `${ms.toFixed(1)} ms from the bar`);
  engine.step(1000); assert.ok(saw(engine, /LAUNCH deck 2 started/));
});

test("PLAY starts it at once, CUE calls it off, and without the setting SHIFT + PLAY is PLAY", async () => {
  const engine = await start("launch_bar = on\n"), two = engine.decks[1];
  shifted(engine, "play", 1); engine.step(45); engine.player("play", 1);
  assert.equal(two.playing, true); engine.step(3000); assert.equal(two.playing, true, "and nothing toggles it later");
  engine.player("play", 1); engine.step(600); assert.equal(two.playing, false);
  shifted(engine, "play", 1); engine.step(45); const was = two.positionMs; engine.player("cue-down", 1); engine.step(150); engine.player("cue-up", 1); engine.step(4000);
  assert.equal(two.playing, false); assert.equal(two.positionMs, was, "and CUE did not play or move anything");
  const plain = await start(""); shifted(plain, "play", 1); assert.equal(plain.decks[1].playing, true);
});

test("SHIFT + MASTER TEMPO: to the track's own BPM in small steps, again: back; the slider has to come to the tempo", async () => {
  const engine = await start("tempo_glide = 8\n"), one = engine.decks[0], master = one.masterTempo;
  engine.player("tempo", 0, 0.5);
  assert.equal(one.tempo, 0.5);
  shifted(engine, "master-tempo", 0);
  assert.equal(one.masterTempo, master, "MASTER TEMPO itself is not switched");
  let largest = 0, was = one.tempo;
  for (let ms = 0; ms < 5000; ms += 15) { engine.step(15); largest = Math.max(largest, Math.abs(one.tempo - was)); was = one.tempo; }
  assert.equal(one.tempo, 0); assert.ok(largest < 0.02, `largest step ${largest}`);
  engine.player("tempo", 0, 0.4); assert.equal(one.tempo, 0, "the slider moves, the tempo stays");
  engine.player("tempo", 0, -0.05); assert.ok(Math.abs(one.tempo + 0.05) < 1e-6, "past the tempo: the slider's again");
  engine.player("tempo", 0, 0.5); shifted(engine, "master-tempo", 0); engine.step(5000); shifted(engine, "master-tempo", 0); engine.step(5000);
  assert.ok(Math.abs(one.tempo - 0.5) < 1e-6, "twice: back where the slider stands");
});

test("pad lights: the playing deck's pads count the bar, a stopped deck keeps its own", async () => {
  const engine = await start("pad_lights = beat\n"), [one, two] = engine.decks;
  engine.step(1500);
  const seen = new Set();
  for (let i = 0; i < 200; i += 1) {
    engine.step(15);
    const part = ((beats(one) % 1) + 1) % 1, lights = engine.lights().decks[0].pads;
    if (part < 0.3 || part > 0.6) continue;
    const want = (Math.floor(beats(one)) % 4 + 4) % 4;
    assert.deepEqual(lights, [0, 1, 2, 3].map((pad) => pad === want)); seen.add(want);
  }
  assert.equal(seen.size, 4);
  two.hotCues[1] = two.positionMs; engine.step(300);
  assert.deepEqual(engine.lights().decks[1].pads, two.hotCues.slice(0, 4).map((cue) => cue != null));
  engine.key(KEY.PAD1 + 2, 1, OP.DOWN); engine.key(KEY.PAD1 + 2, 1, OP.UP); one.playing = true; engine.step(300);
  assert.deepEqual(engine.lights().decks[0].pads, one.hotCues.slice(0, 4).map((cue) => cue != null), "after a press: which hot cues are set");
});

for (const style of ["professional", "original"]) test(`${style}: the three rows are in the menu and work at once`, async () => {
  const engine = await start(`menu_style = ${style}\n`);
  openMenu(engine);
  for (const [row, line] of [["Launch on bar", /LAUNCH ready/], ["Tempo glide", /GLIDE ready/], ["Pad lights", /PADLIGHTS ready/]]) {
    assert.ok(menuRow(engine, row), row); press(engine, KEY.KNOB);
    if (engine.snapshot().menu.editing) { turn(engine, 1); press(engine, KEY.KNOB); }
    engine.step(2500);
    assert.ok(saw(engine, line), row);
  }
});

test("pad lights with no other mod at the pads' lights: over the player's own", async () => {
  const lone = quiet.replace(/^(stems|jump) = .*$/gm, "");
  const engine = await boot("", { config: `${lone}\nstems = off\njump = off\npad_lights = beat\n` });
  engine.step(2500); for (const deck of engine.decks) deck.playing = true;
  engine.step(4000);
  assert.ok(logged(engine).some((line) => line.startsWith("PADLIGHTS ready, over the player's own lights")));
  assert.deepEqual([...engine.menu.blocked], []);
});
