/* The deck demo (source/src/mods/deckdemo) on Studio's player: its four layouts, its keys, and that it leaves nothing behind.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, hasModule, logged, menuRow, openMenu, press, turn, KEY, OP, RELEASE } from "./fixtures/sim.mjs";

const skip = hasModule("deckdemo") ? false : "this version of ExtendRR has no deck demo";
const W = 800, SILENT = 0xfdc5;
const start = async (lines = "deckdemo = start", playing = true) => {
  const keys = lines.split("\n").map((line) => line.split(" = ")[0]);
  let config = RELEASE.replace("splash = explode", "splash = off").replace("start = extendrr", "start = stock").replace("menu_size = full screen", "menu_size = small");
  for (const key of keys) config = config.replace(new RegExp(`^${key} = .*$`, "m"), "");
  const engine = await boot("", { config: `${config}\n${lines}` });
  for (const deck of [0, 1]) if (engine.decks[deck].playing !== playing) engine.player("play", deck);
  engine.step(4500); return engine;
};
/* pictures are compared with ===: assert would write both of them out, which takes all the memory there is */
const px = (engine) => { const o = engine.screenState().overlay; return o && o.w === W && o.h === 480 ? new Uint16Array(o.pixels) : null; };
const has = (engine, pattern) => logged(engine).filter((line) => pattern.test(line)).length;
/* the words "DEMO: DECKS 3 AND 4 ARE SILENT": what is at the bottom left */
const foot = (pixels) => { const row = []; for (let y = 460; y < 480; y += 1) for (let x = 0; x < 325; x += 1) row.push(pixels[y * W + x]); return row.join(); };
const part = (pixels, x0, y0, x1, y1) => { const out = []; for (let y = y0; y < y1; y += 1) for (let x = x0; x < x1; x += 1) out.push(pixels[y * W + x]); return out.join(); };

test("four layouts, each with the line that it is silent; decks 3 and 4 move; nothing of the player changes", { skip }, async () => {
  const engine = await start(); const settings = () => logged(engine).filter((line) => /^SETTING /.test(line)).join("\n"), before = settings();
  const first = px(engine); assert.ok(first, "on the screen"); const words = foot(first); assert.ok(new Set(words.split(",")).size > 2, "words at the bottom");
  const seen = new Set();
  for (let i = 0; i < 4; i += 1) {
    const one = px(engine); assert.ok(foot(one) === words, `layout ${i}: silent, it says`); seen.add(part(one, 0, 0, W, 440));
    engine.step(700); assert.ok(part(px(engine), 0, 0, W, 440) !== part(one, 0, 0, W, 440), `layout ${i} moves`);
    assert.equal(engine.key(KEY.KNOB, 0, OP.TURN, 1), true); engine.step(1200);
  }
  assert.equal(seen.size, 4); assert.equal(has(engine, /^DECKDEMO (STACKED|VERTICAL), [34] DECKS/), 4);
  const wide = part(px(engine), 52, 260, W, 340); press(engine, KEY.KNOB); engine.step(300); assert.ok(part(px(engine), 52, 260, W, 340) !== wide, "PUSH: another zoom");
  assert.equal(engine.key(KEY.PLAY, 1, OP.DOWN), false, "PLAY is the player's"); engine.key(KEY.PLAY, 1, OP.UP);
  assert.equal(settings(), before, "no setting changed");
  press(engine, KEY.BACK); engine.step(900); assert.ok(px(engine) === null, "BACK: over"); assert.equal(has(engine, /^DECKDEMO ends: BACK/), 1); assert.equal(has(engine, /^DECKDEMO_REFUSED/), 0);
});

test("nobody plays; the crossfader is drawn where it stands", { skip }, async () => {
  const engine = await start("deckdemo = start", false); assert.ok(px(engine));
  engine.player("crossfader", 0, 0); engine.step(7000); const left = part(px(engine), 200, 258, 400, 282); engine.player("crossfader", 0, 1023); engine.step(400);
  assert.ok(part(px(engine), 200, 258, 400, 282) !== left, "another number");
});

test("from the menu; the deck test needs the player", { skip }, async () => {
  let engine = await start("deckdemo = off"); assert.ok(px(engine) === null); openMenu(engine); assert.ok(menuRow(engine, "Deck demo")); press(engine, KEY.KNOB); engine.step(100); turn(engine, 1); press(engine, KEY.KNOB); engine.step(4000);
  assert.equal(engine.snapshot().menu.open, false); assert.ok(px(engine)); press(engine, KEY.BACK); engine.step(900); assert.ok(px(engine) === null);
  engine = await start("deckdemo = start\ndecktest = quick"); assert.equal(has(engine, /^TESTS_RESULT Deck test: not tested/), 1, "Studio has no player to test, so the setting goes off and the demo may run (on the bench: harness_deckdemo.c)");
});
