/* What the review of 24 December 2026 found in keys and screens, each with the keys that showed it.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, hasModule, logged, menuRow, openMenu, press, shift, turn, KEY, OP, RELEASE } from "./fixtures/sim.mjs";

const all = (...names) => names.every(hasModule) ? false : "not in this version of ExtendRR";
const start = async (lines, ms = 3000) => {
  const keys = lines.split("\n").map((line) => line.split(" = ")[0]).filter(Boolean);
  let config = RELEASE.replace("splash = explode", "splash = off");
  for (const key of keys) config = config.replace(new RegExp(`^${key} = .*$`, "m"), "");
  const engine = await boot("", { config: `${config}\n${lines}` }); engine.step(ms); return engine;
};
const tap = (engine, id, channel = 0, ms = 30) => { const kept = engine.key(id, channel, OP.DOWN); engine.step(ms); engine.key(id, channel, OP.UP); engine.step(30); return kept; };
const has = (engine, pattern) => logged(engine).filter((line) => pattern.test(line)).length;
const overlay = (engine) => { const o = engine.screenState().overlay; return o ? `${o.w}x${o.h}` : ""; };
const arcade = (engine) => { openMenu(engine); assert.ok(menuRow(engine, "RR Arcade")); press(engine, KEY.KNOB); engine.step(2500); };

test("a long push of the knob under a full picture never reaches the player", { skip: all("practice", "arcade", "cdjview") }, async () => {
  for (const lines of ["view = cdj view\npractice = 1", "view = vj view", "view = cdj view"]) { const engine = await start(lines); assert.equal(tap(engine, KEY.KNOB, 0, 1300), true, lines); assert.equal(engine.knobMode, "zoom", lines); }
  const engine = await start("view = player"); arcade(engine); assert.equal(tap(engine, KEY.KNOB, 0, 1300), true, "RR Arcade"); assert.equal(engine.knobMode, "zoom");
});

test("Radio does not take a held gate cue for a song that plays", { skip: all("radio", "gate") }, async () => {
  const engine = await start("radio = on\ngate_cue = on", 1000);
  for (const deck of engine.decks) { deck.playing = false; deck.hotCues[1] = 30000; deck.positionMs = 5000; }
  engine.step(4000); tap(engine, KEY.PAD1 + 1, 1, 900); engine.step(1500);
  assert.equal(has(engine, /AUTOMIX (mix|yours|next)|^SETTING radio = off/), 0);
});

test("practice leaves other mods' boxes alone", { skip: all("practice", "cdjview", "protect") }, async () => {
  let engine = await start("view = cdj view\npractice = 1"); tap(engine, KEY.INFO); engine.step(1500); assert.equal(has(engine, /^CDJVIEW_INFO on/), 1); assert.equal(has(engine, /^CDJVIEW_INFO off/), 0);
  engine = await start("view = player\npractice = 1\nhotcue_protect = on"); engine.decks[0].hotCues[0] = 20000; engine.step(100); shift(engine, true); tap(engine, KEY.PAD1, 1); engine.step(100); assert.equal(overlay(engine), "344x32"); shift(engine, false);
});

test("a game opens over VJ View with practice on, and no line lies across it", { skip: all("practice", "arcade", "visualiser") }, async () => {
  for (const lines of ["view = vj view\npractice = 1", "view = player\npractice = 1"]) { const engine = await start(lines); arcade(engine); assert.equal(has(engine, /^ARCADE open/), 1, lines); assert.equal(overlay(engine), "800x480", lines); }
});
