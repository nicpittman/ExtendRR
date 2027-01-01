/* What the DJ's hands do with CDJ View and VJ View in Studio: SHIFT + BROWSE goes to the player's own screen and back, the faders and EQ
 * knobs show, and what VJ View does with the pads. Skipped without the visualiser. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, hasModule, logged, press, withShift, KEY, OP, RELEASE } from "./fixtures/sim.mjs";

const skip = hasModule("visualiser") && hasModule("cdjview") ? false : "this version of ExtendRR has no VJ View";
const start = async (lines) => {
  const engine = await boot("", { config: `${RELEASE.replace("splash = explode", "splash = off").replace(/^(cdjview|visualiser|vj_\w+) = .*$/gm, "")}\n${lines}` });
  for (const deck of engine.decks) deck.playing = true;
  engine.step(1500);
  return engine;
};
const view = (engine) => { const o = engine.screenState().overlay; return o && o.w === 800 && o.h === 480 ? o.pixels : null; };
const flip = (engine) => { withShift(engine, () => press(engine, KEY.BROWSE)); engine.step(500); };
const shows = (engine) => logged(engine).filter((line) => /^CDJVIEW_(SHOWN|HIDDEN)/.test(line)).at(-1);
const RED = (255 >> 3) << 11 | (40 >> 2) << 5 | 32 >> 3;
/* the sign ON AIR at the right end of the deck's two title lines */
const air = (engine) => [0, 1].map((deck) => { const px = view(engine); let n = 0; for (let y = 24; y < 44; y += 1) for (let x = 320; x < 396; x += 1) n += px[y * 800 + deck * 404 + x] === RED; return n > 400; });

test("SHIFT + BROWSE: the player's own screen and the last view, never the other one", { skip }, async () => {
  const both = await start("cdjview = double\nvisualiser = terrain\n");
  assert.match(shows(both), /SHOWN visualiser/, "both on in an older file: one of them, and the log says so");
  assert.ok(logged(both).some((line) => line.startsWith("CDJVIEW_OLD cdjview and visualiser are both on")));
  for (let i = 0; i < 2; i += 1) { flip(both); assert.equal(view(both) === null, true, "the stock screen"); flip(both); assert.match(shows(both), /SHOWN visualiser/); }
  const only = await start("cdjview = double\n");
  flip(only); assert.equal(view(only), null, "the stock screen");
  assert.equal(only.screenState().screen ?? "play", "play", "and not its browser");
  flip(only); assert.ok(view(only));
  withShift(both, () => press(both, KEY.BACK)); both.step(500);
  assert.equal(view(both) === null, true, "SHIFT + BACK: out");
});

test("CDJ View: ON AIR on each deck that is on air", { skip }, async () => {
  const engine = await start("cdjview = double\ncdjview_air = on\n");
  assert.deepEqual(air(engine), [true, true]);
  engine.player("fader-2", 1, 0); engine.step(300); assert.deepEqual(air(engine), [true, false]);
  engine.player("fader-2", 1, 1023); engine.player("crossfader", 0, 1023); engine.step(300); assert.deepEqual(air(engine), [false, true]);
});

test("VJ View's pads: the picture has the hot cue pads of a deck that plays, the player all others", { skip }, async () => {
  const engine = await start("visualiser = terrain\nstems = off\n"), ours = (deck) => { const held = engine.key(KEY.PAD1, deck, OP.DOWN); engine.key(KEY.PAD1, deck, OP.UP); return held; };
  engine.decks[0].playing = true; engine.decks[1].playing = false; engine.step(500);
  assert.deepEqual([ours(1), ours(2)], [true, false], "deck 2 stands still: hot cues, to cue the next track");
  for (const mode of [KEY.BEAT_LOOP, KEY.BEAT_JUMP, KEY.SLIP_LOOP]) { press(engine, mode, 1); engine.step(200); assert.equal(ours(1), false, "loops and jumps are the player's"); }
  press(engine, KEY.HOT_CUE, 1); engine.step(200); assert.equal(ours(1), true);
  ["aurora", "lasers", "pulsar", "kaleido", "tunnel", "terrain", "swarm", "ring"].forEach((name, i) => {
    const before = logged(engine).length;
    withShift(engine, () => press(engine, KEY.PAD1 + i % 4, 1 + Math.floor(i / 4))); engine.step(600);
    assert.ok(logged(engine).slice(before).includes(`VISUALISER ${name}`), `SHIFT + pad: ${name}`);
  });
  /* held for a second, the pad takes the picture that was there */
  const now = () => logged(engine).filter((line) => /^VISUALISER \w+$/.test(line)).at(-1), pad3 = (ms) => { withShift(engine, () => { engine.key(KEY.PAD1 + 2, 1, OP.DOWN); engine.step(ms); engine.key(KEY.PAD1 + 2, 1, OP.UP); }); engine.step(600); };
  assert.equal(now(), "VISUALISER ring"); pad3(300); assert.equal(now(), "VISUALISER pulsar"); withShift(engine, () => press(engine, KEY.PAD1 + 3, 2)); engine.step(600);
  pad3(1200); assert.equal(now(), "VISUALISER ring", "back again, and PAD 3 has it"); withShift(engine, () => press(engine, KEY.PAD1, 1)); engine.step(600); pad3(300); assert.equal(now(), "VISUALISER ring");
  const stock = await start("visualiser = terrain\nvj_pads = off\n");
  assert.equal(stock.key(KEY.PAD1, 1, OP.DOWN), false); stock.key(KEY.PAD1, 1, OP.UP);
});

test("VJ View's pads: one deck's in every pad mode, when vj_pads says so", { skip }, async () => {
  const engine = await start("visualiser = terrain\nvj_pads = deck1\n");
  assert.equal(engine.key(KEY.PAD1, 1, OP.DOWN), true); engine.step(300);
  const uneven = () => { const px = view(engine); let n = 0; for (let y = 60; y < 400; y += 5) for (let x = 0; x < 400; x += 5) n += Math.abs((px[y * 800 + x] >> 11) - (px[y * 800 + 799 - x] >> 11)) > 3; return n; };
  const held = uneven();
  engine.key(KEY.PAD1, 1, OP.UP); engine.step(400);
  assert.ok(held * 5 < uneven(), `mirrored while held: ${held} uneven points, ${uneven()} without`);
  assert.equal(engine.key(KEY.PAD1, 2, OP.DOWN), false, "deck 2's pads stay the player's"); engine.key(KEY.PAD1, 2, OP.UP);
  withShift(engine, () => press(engine, KEY.PAD1, 1)); engine.step(600);
  assert.ok(logged(engine).includes("VISUALISER aurora"), "SHIFT + pad 1: the first picture");
});
