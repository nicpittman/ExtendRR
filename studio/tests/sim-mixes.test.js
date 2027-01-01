/* The browser's list BEST MATCHES (src/mods/browse/mixes.c) on Studio's own sample tracks: it opens from the last
 * category, for the deck that plays, and follows that deck's tempo slider. Skipped for a version without the list. */
import test from "node:test";
import assert from "node:assert/strict";
import { createHash } from "node:crypto";
import { boot, hasSource, logged, press, KEY, RELEASE } from "./fixtures/sim.mjs";

const skip = hasSource("best.c") ? false : "this version of ExtendRR has no BEST MATCHES";

test("BEST MATCHES lists tracks for the playing deck and follows its tempo", { skip }, async () => {
  const engine = await boot("", { config: `${RELEASE.replace("splash = explode", "splash = off")}\nbrowser = mods\n` });
  engine.step(2500);
  const [a, b] = engine.decks;
  a.playing = true; b.playing = false; a.sync = b.sync = false; a.range = 1; a.tempo = 0;
  engine.step(500);
  const lists = () => logged(engine).filter((line) => line.startsWith("BRW_MIX"));
  press(engine, KEY.BROWSE); engine.step(300);
  for (let i = 0; i < 3 && !lists().length; i += 1) {
    if (/level 0/.test(logged(engine).findLast((line) => line.startsWith("BRW_OPEN")) ?? "") && i === 0) { press(engine, KEY.KNOB); engine.step(300); }
    engine.key(KEY.KNOB, 0, 4, 3); engine.step(60);
    press(engine, KEY.KNOB); engine.step(1500);
  }
  assert.equal(lists().length > 0, true, logged(engine).filter((line) => line.startsWith("BRW_")).join("\n"));
  const asked = () => lists().filter((line) => line.startsWith("BRW_MIX for deck 1:"));
  const bpm = () => Number(/BPM ([\d.]+)/.exec(asked().at(-1))?.[1]);
  const was = bpm();
  assert.ok(Math.abs(was - engine.snapshot().decks[0].bpm) < 0.02, asked().join("\n"));
  const fits = () => lists().filter((line) => /songs listed/.test(line)).length;
  const list = () => createHash("sha256").update(engine.screenState().overlay.pixels).digest("hex");
  engine.step(1500);
  const n = fits(), before = list();
  engine.step(1500);
  assert.deepEqual([fits(), list()], [n, before], "a tempo that stays: the list stays");
  a.tempo = 0.5; engine.step(2500);                                       /* +5 %: a new list, a second after the slider is still */
  assert.ok(fits() > n, lists().join("\n"));
  assert.notEqual(list(), before);
});
