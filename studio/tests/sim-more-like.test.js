/* MENU on a song > More like it > Songs that fit: BEST MATCHES for that song, not for a deck (source/src/mods/browse:
 * browser_more.c, browser_mixes.c). Through the production C, on Studio's sample sticks. Skipped without it.
 *
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, hasSource, logged, press, turn, KEY, RELEASE } from "./fixtures/sim.mjs";

const skip = hasSource("best.c") ? false : "this version of ExtendRR has no BEST MATCHES";
const start = async (look = "professional") => {
  const base = RELEASE.replace("splash = explode", "splash = off").replace(/^(cdjview|visualiser|view|browser|menu_style) = .*$/gm, "");
  const engine = await boot("", { config: `${base}\nbrowser = mods\ntips = off\nmenu_style = ${look}\n` });
  for (const deck of engine.decks) deck.playing = false;
  engine.step(2500);
  press(engine, KEY.BROWSE); engine.step(300); press(engine, KEY.KNOB); engine.step(200); press(engine, KEY.KNOB); engine.step(200);
  turn(engine, 2); engine.step(60);
  return engine;
};
const last = (engine, word) => logged(engine).filter((line) => line.startsWith(word)).at(-1) ?? "";
const view = (engine) => { const [, cat, n, cur, name] = last(engine, "BRW_VIEW").match(/ cat=(\d+) n=(\d+) cur=(\d+) '(.*)'/) ?? []; return { cat: Number(cat), n: Number(n), cur: Number(cur), name }; };
const picture = (engine) => engine.screenState().overlay.pixels.join();
/* LIST MENU: Sort by, Search, Jump (only with more songs than rows), More like it; there the first row */
const fits = (engine) => { press(engine, KEY.MENU); engine.step(100); for (let i = view(engine).n > 7 ? 3 : 2; i > 0; i -= 1) turn(engine, 1); press(engine, KEY.KNOB); engine.step(100); press(engine, KEY.KNOB); engine.step(1500); };

for (const look of ["professional", "original"]) test(`${look}: several songs that fit the marked one, and BACK leads to it`, { skip }, async () => {
  const engine = await start(look); fits(engine);
  assert.match(last(engine, "BRW_MIX for"), /^BRW_MIX for song \d+ of the list: key '.+' \(\d+\), BPM \d+/);
  const list = view(engine); assert.equal(list.cat, 3); assert.ok(list.n > 1, `${list.n} songs`);
  engine.step(1000);                              /* the line about HOLD CUE/LOOP CALL > has come by now */
  const before = picture(engine); engine.step(3000); assert.equal(picture(engine), before, "a list for a song does not follow the decks");
  engine.decks[0].playing = true; engine.step(3000); assert.deepEqual(view(engine), list, "nor when one starts");
  press(engine, KEY.BACK); engine.step(200); assert.equal(view(engine).cat, 0); assert.equal(view(engine).cur, 2, "the song it was asked for");
});

test("from there on to the next, and BEST MATCHES itself is still the deck's", { skip }, async () => {
  const engine = await start(); fits(engine); const first = view(engine), one = last(engine, "BRW_MIX for");
  turn(engine, 1); engine.step(60); fits(engine); const second = view(engine);
  assert.equal(second.cat, 3); assert.notEqual(last(engine, "BRW_MIX for"), one, "for another song");
  press(engine, KEY.BACK); engine.step(1500); assert.deepEqual([view(engine), last(engine, "BRW_MIX for")], [first, one], "BACK: the first list");
  press(engine, KEY.BACK); engine.step(200); assert.deepEqual([view(engine).cat, view(engine).cur], [0, 2], "and again: the song it began with");
  press(engine, KEY.BACK); engine.step(200); assert.match(last(engine, "BRW_VIEW"), /level=1 /);
  engine.decks[0].playing = true; engine.step(500);
  turn(engine, -15); turn(engine, 3); engine.step(60); press(engine, KEY.KNOB); engine.step(1500); assert.equal(view(engine).cat, 3);
  assert.match(last(engine, "BRW_MIX for"), /^BRW_MIX for deck 1:/);
});
