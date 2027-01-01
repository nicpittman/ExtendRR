/* Under the ExtendRR song list: both songs in our own look, in place of the stock strip (source/src/mods/browse/deckfoot.c).
 * Setting list_foot = extendrr | stock. Through the production C, on Studio's sample sticks.
 *
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, logged, press, turn, KEY, OP, RELEASE } from "./fixtures/sim.mjs";

const start = async (lines = "", look = "professional") => {
  const base = RELEASE.replace("splash = explode", "splash = off").replace(/^(cdjview|visualiser|view|browser|menu_style|list_foot) = .*$/gm, "");
  const engine = await boot("", { config: `${base}\nbrowser = mods\nmenu_style = ${look}\n${lines}` });
  for (const deck of engine.decks) deck.playing = false;
  engine.step(2500); press(engine, KEY.BROWSE); engine.step(300); return engine;
};
const plane = (engine) => engine.screenState().overlay, size = (engine) => [plane(engine).w, plane(engine).h];
const part = (engine, x0, x1, y0 = 310, y1 = 480) => { const { pixels, w } = plane(engine), out = []; for (let y = y0; y < y1; y += 1) for (let x = x0; x < x1; x += 1) out.push(pixels[y * w + x]); return out.join(); };
const left = (engine) => part(engine, 0, 400), right = (engine) => part(engine, 400, 800), list = (engine) => part(engine, 0, 800, 118, 310);      /* without its first two rows: BEST MATCHES, the second, says there what they are for */

for (const look of ["professional", "original"]) test(`${look}: the whole screen is the list's, each deck has its half, and a playing one moves`, async () => {
  const engine = await start("list_foot = extendrr\n", look); assert.deepEqual(size(engine), [800, 480]);
  engine.step(3000); const was = [left(engine), right(engine), list(engine)];
  assert.ok(new Set(was[0].split(",")).size > 4, "something is drawn"); assert.notEqual(was[0], was[1]);
  engine.step(3000); assert.deepEqual([left(engine), right(engine), list(engine)], was, "nothing plays: nothing moves");
  engine.decks[1].playing = true; engine.step(3000);
  assert.equal(left(engine), was[0], "deck 1 stands"); assert.notEqual(right(engine), was[1], "deck 2 goes on"); assert.equal(list(engine), was[2], "the list is as it was");
  press(engine, KEY.KNOB); engine.step(200); press(engine, KEY.KNOB); engine.step(200); turn(engine, 1); engine.step(60); assert.notEqual(list(engine), was[2]);
  assert.equal(left(engine), was[0], "and the list's own work leaves it alone");
});

test("list_foot = stock: the plane ends above the stock strip", async () => {
  const engine = await start("list_foot = stock\n"); assert.deepEqual(size(engine), [800, 310]);
});

test("a song that is loaded comes into its half", async () => {
  const engine = await start("list_foot = extendrr\n"); press(engine, KEY.KNOB); engine.step(200); press(engine, KEY.KNOB); engine.step(200); turn(engine, 1); engine.step(3000);
  const was = left(engine), title = () => part(engine, 34, 320, 316, 342); const old = title();
  engine.key(KEY.LOAD, 1, OP.DOWN); engine.key(KEY.LOAD, 1, OP.UP); engine.step(5000);
  assert.ok(logged(engine).some((line) => /^BRW_LOAD deck=1/.test(line))); assert.notEqual(left(engine), was); assert.notEqual(title(), old);
});

/* The colours are the stick's own (PWV4 of ANLZ0000.EXT, preview.c); the played part and the place where the song is do not depend on them */
test("foot_wave = colour | stock | white: three looks of the same waveform", async () => {
  const seen = {};
  for (const way of ["colour", "stock", "white"]) {
    const engine = await start(`list_foot = extendrr\nfoot_wave = ${way}\n`); engine.step(3000);
    const { pixels, w } = plane(engine), tones = new Set();
    for (let y = 380; y < 470; y += 1) for (let x = 0; x < 400; x += 1) tones.add(pixels[y * w + x]);
    seen[way] = tones;
  }
  assert.ok(seen.colour.size > seen.white.size + 10, `colour ${seen.colour.size}, white ${seen.white.size}`);
  assert.ok(seen.stock.size > seen.white.size, `stock ${seen.stock.size}, white ${seen.white.size}`);
});
