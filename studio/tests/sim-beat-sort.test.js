/* BEAT < and BEAT > (the Beat FX buttons) in the song list's LIST MENU: on "Sort by" and in its list they step through the
 * orders; everywhere else they are the player's (source/src/mods/browse: browser_keys.c, browser_more.c). Through the production C.
 *
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, hasSource, logged, press, turn, KEY, OP, RELEASE } from "./fixtures/sim.mjs";

const skip = hasSource("browser_more.c") ? false : "this version has no LIST MENU";
const start = async () => {
  const base = RELEASE.replace("splash = explode", "splash = off").replace(/^(cdjview|visualiser|view|browser|menu_style) = .*$/gm, "");
  const engine = await boot("", { config: `${base}\nbrowser = mods\nmenu_style = professional\n` });
  for (const deck of engine.decks) deck.playing = false;
  engine.step(2500); return engine;
};
const songs = (engine) => { press(engine, KEY.BROWSE); engine.step(300); press(engine, KEY.KNOB); engine.step(200); press(engine, KEY.KNOB); engine.step(200); turn(engine, 2); engine.step(60); };
const orders = (engine) => logged(engine).filter((line) => line.startsWith("BRW_ORDER ")).map((line) => line.match(/^BRW_ORDER ([^,]+)/)[1]);
const song = (engine) => logged(engine).filter((line) => line.startsWith("BRW_VIEW")).at(-1).match(/'(.*)'/)[1];
const beat = (engine) => { const { value, unit } = engine.fxView(); return `${value} ${unit}`; };
/** A press of BEAT: true when ExtendRR kept both ends of it. */
const tap = (engine, id) => { const down = engine.key(id, 0, OP.DOWN); engine.step(60); const up = engine.key(id, 0, OP.UP); engine.step(100); assert.equal(down, up, "a press and its release go the same way"); return down; };

for (const inside of [false, true]) test(`${inside ? "in the SORT BY list" : "on the row Sort by"}: BEAT > the next order, BEAT < the one before, round at the ends`, { skip }, async () => {
  const engine = await start(); songs(engine); const at = song(engine), was = beat(engine);
  press(engine, KEY.MENU); engine.step(100); if (inside) { press(engine, KEY.KNOB); engine.step(100); }
  const open = engine.screenState().overlay.pixels.slice(0, 800 * 60).join();
  assert.ok(tap(engine, KEY.BEAT_RIGHT)); assert.equal(orders(engine).length, 1, "at once"); assert.equal(song(engine), at, "the cursor keeps its song");
  assert.ok(tap(engine, KEY.BEAT_LEFT)); assert.ok(tap(engine, KEY.BEAT_LEFT)); const back = orders(engine).at(-1);
  const seen = []; for (let i = 0; i < 40; i += 1) { assert.ok(tap(engine, KEY.BEAT_RIGHT)); seen.push(orders(engine).at(-1)); }
  assert.ok(new Set(seen).size > 5, [...new Set(seen)].join()); assert.ok(seen.indexOf(back) > 0 && seen.lastIndexOf(back) > seen.indexOf(back), "round at the ends");
  assert.equal(beat(engine), was, "the player's beat stays");
  assert.equal(engine.screenState().overlay.pixels.slice(0, 800 * 30).length, 24000); assert.ok(open.length);
  press(engine, KEY.BACK); engine.step(100); if (inside) { press(engine, KEY.BACK); engine.step(100); }
  assert.match(logged(engine).filter((line) => /^BRW_(VIEW|CLOSED|OPEN)/.test(line)).at(-1), /^BRW_VIEW level=3/, "the menu was still open: BACK closed it, not the list");
});

test("everywhere else BEAT < and > are the player's", { skip }, async () => {
  const engine = await start(); const moves = (where) => { const was = beat(engine), n = orders(engine).length; assert.equal(tap(engine, KEY.BEAT_RIGHT), false, where); assert.notEqual(beat(engine), was, where); assert.equal(tap(engine, KEY.BEAT_LEFT), false, where); assert.equal(beat(engine), was, where); assert.equal(orders(engine).length, n, where); };
  moves("on the decks"); songs(engine); moves("in the list"); press(engine, KEY.MENU); engine.step(100); turn(engine, 1); engine.step(60); moves("on another row of the LIST MENU");
  turn(engine, -1); engine.step(60); engine.key(KEY.BEAT_RIGHT, 0, OP.DOWN); press(engine, KEY.BACK); engine.step(100); assert.equal(engine.key(KEY.BEAT_RIGHT, 0, OP.UP), true, "let go after the menu closed: still ours");
  engine.step(100); moves("after it");
});
