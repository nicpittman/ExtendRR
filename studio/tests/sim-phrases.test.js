/* rekordbox's own phrases (source/src/mods/phrases): from the sample tracks' analysis files to CDJ View's strip.
 * Skipped in a version without them. */
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import { boot, logged, RELEASE } from "./fixtures/sim.mjs";

const skip = fs.existsSync(new URL("../../source/src/mods/phrases/phrases.c", import.meta.url)) ? false : "this version of ExtendRR does not read phrases";
const quiet = RELEASE.replace("splash = explode", "splash = off").replace(/^(view|cdjview\w*|phrases) = .*$/gm, "");
const start = async (lines) => {
  const engine = await boot("", { config: `${quiet}\n${lines}` });
  engine.step(2500);
  for (const deck of engine.decks) deck.playing = false;
  engine.decks[0].playing = true; engine.masterDeck = 0; engine.step(500);
  return engine;
};
const seek = (engine, deck, beat) => { const d = engine.decks[deck]; d.positionMs = d.analysis.firstBeatMs + beat * d.analysis.beatMs; engine.step(300); };
/* The colour of CDJ View's strip at a column of its band, in the row above the names. */
const band = (engine, x) => { const o = engine.screenState().overlay; return o.pixels[273 * 800 + x]; };

test("phrases: read with the waveform, and said in the log, also when a track has none", { skip }, async () => {
  const engine = await start("");
  const parts = engine.decks[0].analysis.phrases.length - 1;
  assert.ok(logged(engine).some((line) => line.startsWith(`PHRASES deck=1 ${parts} from rekordbox: intro 1, up 2, down 1`)));
  engine.load(1, 102); engine.step(1500);
  assert.ok(logged(engine).includes("PHRASES deck=2 none: rekordbox wrote no phrases for this track"));
  const off = await start("phrases = off\n");
  assert.ok(!logged(off).some((line) => line.startsWith("PHRASES")), "switched off: not even looked for");
});

test("CDJ View: the strip has the phrases of the track, a colour for each kind; without them its own blocks of 8", { skip }, async () => {
  const engine = await start("cdjview = single\ncdjview_phrase = on\nsections = rekordbox\n"), one = engine.decks[0];
  seek(engine, 0, 4); one.playing = false; engine.step(500);
  const at = (bar) => band(engine, 4 + bar * 11 + 9);
  assert.equal(at(5), at(14), "one intro of 16 bars"); assert.notEqual(at(14), at(17)); assert.notEqual(at(20), at(40));
  assert.equal(at(45), at(58), "two choruses, one colour");
  const real = [5, 20, 40].map(at);
  engine.load(0, 102); engine.step(2500); seek(engine, 0, 4); one.playing = false; engine.step(500);
  assert.notDeepEqual([5, 20, 40].map(at), real);
  assert.equal(at(20), at(28), "no phrases: all blocks to come look the same");
});
