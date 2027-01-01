/* 4 DECKS (deckc_decks) in Studio: Deck 4 on the right side, over the same stand-in for the engine as sim-deck3.test.js.
 * GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { deck3Tags } from "../sim/now-tags.js";
import { SAMPLE_LIBRARY } from "../sim/library.js";
import { boot, hasModule, logged, menuRow, menuSet, press, turn, SHIPPED, KEY, OP } from "./fixtures/sim.mjs";

const there = { skip: hasModule("deckc") ? false : "no Deck 3 in this ExtendRR" };
const start = (lines, library) => {
  const keys = lines.split("\n").map((line) => line.split(" = ")[0]).concat("splash").join("|");
  return boot("", { library, config: `${SHIPPED.replace(new RegExp(`^(${keys}) = .*$`, "gm"), "")}\nsplash = off\n${lines}\n`, asIs: true, tips: false });
};
const both = async (lines, library) => {                  /* the fourth song with SHIFT + LOAD 1, the fifth with SHIFT + LOAD 2 */
  const e = await start(lines, library); e.step(1000);
  press(e, KEY.BROWSE); e.step(700); press(e, KEY.KNOB); e.step(400); press(e, KEY.KNOB); e.step(400); turn(e, 3); e.step(300);
  for (const side of [1, 2]) { e.key(KEY.SHIFT, side, OP.DOWN); press(e, KEY.LOAD, side); e.key(KEY.SHIFT, side, OP.UP); e.step(2500); turn(e, 1); e.step(200); }
  press(e, KEY.BROWSE); e.step(500);
  return e;
};
const now = (e) => e.menu.deck3();
const knob = (e, id, ...values) => { for (const to of values) { const from = e.panel[id]; for (let i = 1; i <= 20; i += 1) { e.player(id, 0, from + (to - from) * i / 20); e.step(30); } e.step(200); } };

test("a cold wake for Deck 4 reveals only Deck 4, stays silent, and Number of decks 2 hides it", there, async () => {
  const e = await start("deckc = off\ndeckc_decks = 4 decks"); e.step(1500);
  assert.equal(now(e).shown, 2); assert.equal(now(e).four, 0);
  press(e, KEY.BROWSE); e.step(700); press(e, KEY.KNOB); e.step(400); press(e, KEY.KNOB); e.step(400); turn(e, 4); e.step(300);
  e.key(KEY.SHIFT, 2, OP.DOWN); press(e, KEY.LOAD, 2); e.key(KEY.SHIFT, 2, OP.UP); e.step(1800);
  assert.equal(now(e).shown, 4); assert.equal(now(e).song, 0); assert.equal(now(e).four, 2);
  assert.equal(now(e).room, 0); assert.equal(now(e).room4, 0); assert.equal(now(e).fourVolume, 0);
  press(e, KEY.BROWSE); e.step(300); press(e, KEY.MENU); e.step(300);
  menuRow(e, "Number of decks"); press(e, KEY.KNOB);
  for (let i = 0; i < 3 && e.snapshot().menu.choice > 0; i++) { turn(e, -1); e.step(100); }
  assert.equal(e.snapshot().menu.choice, 0); press(e, KEY.KNOB);
  e.step(1200); assert.equal(now(e).shown, 2); assert.equal(now(e).room4, 0);
});

test("explicit Number of decks 4 reveals empty decks without loading or starting one", there, async () => {
  const e = await start("deckc = off\ndeckc_decks = 4 decks"); e.step(1000);
  press(e, KEY.MENU); e.step(500); assert.ok(menuRow(e, "Number of decks")); press(e, KEY.KNOB); turn(e, 1); e.step(100); turn(e, 1); e.step(100); press(e, KEY.KNOB);
  e.step(2500); assert.equal(now(e).shown, 4); assert.equal(now(e).song, 0); assert.equal(now(e).four, 1);
  assert.equal(now(e).room, 0); assert.equal(now(e).room4, 0);
});

test("Four-deck stems keep each side's pads and levels independent", { skip: there.skip || !hasModule("stems") }, async () => {
  const library = { ...SAMPLE_LIBRARY, tracks: SAMPLE_LIBRARY.tracks.map(track => ({ ...track, stems: true })) };
  const e = await both("deckc = off\ndeckc_decks = 4 decks\nstems4 = on", library);
  e.player("play", 0); e.player("play", 1); e.step(4500);
  for (const deck of [3, 4]) assert.ok(logged(e).some(line => line.includes(`STEMS_SYNC deck ${deck} confirmed`)));
  const levels = () => [0, 1, 2, 3].map(d => e.menu.api.studio_stems_mix(d) & 0xffffff);
  const full = 0x646464;
  const stock = levels().slice(0, 2);
  press(e, KEY.BEAT_LOOP, 1); e.step(900);
  press(e, KEY.PAD1, 1); press(e, KEY.PAD1 + 1, 2); e.step(400);
  assert.deepEqual(levels(), [...stock, 0x646400, 0x006464]);
  press(e, KEY.PAD1 + 2, 1); press(e, KEY.PAD1 + 3, 2); e.step(400);
  assert.deepEqual(levels(), [...stock, 0x640000, full]);
  press(e, KEY.PAD1 + 3, 1); e.step(400);
  assert.deepEqual(levels(), [...stock, full, full]);
});

test("4 DECKS: SHIFT + LOAD 1 is Deck 3, SHIFT + LOAD 2 is Deck 4, and each side has its own", there, async () => {
  const e = await both("deckc = off\ndeckc_decks = 4 decks");
  assert.ok(!e.menu.notSimulated().includes("deckc")); assert.equal(e.menu.blocked.size, 0);
  assert.equal(now(e).song, 1); assert.equal(now(e).four, 2, "a song on Deck 4"); assert.equal(now(e).hands, 1); assert.equal(now(e).fourHands, 1);
  assert.ok(e.decks[0].playing, "deck 1 plays on");
  e.player("play", 1); e.step(1500); assert.equal(now(e).four, 3, "PLAY 2 starts Deck 4"); assert.equal(now(e).plays, 0, "and not Deck 3"); assert.equal(now(e).fourVolume, 0, "the room does not hear it yet");
  assert.equal(deck3Tags(now(e)).fader4, "DECK 4: FIRST ALL THE WAY DOWN"); knob(e, "fader-2", 300); assert.equal(now(e).fourVolume, 0, "FADER 2 most of the way down: still silent"); knob(e, "fader-2", 0, 900); assert.ok(now(e).fourVolume > 50, `from its lower end up: its volume, ${JSON.stringify(now(e))}`); assert.equal(deck3Tags(now(e)).fader4, "DECK 4 VOLUME");
  assert.ok(e.decks[1].fader === undefined || e.decks[1].fader > .9, "deck 2 keeps its level");
  press(e, KEY.VINYL, 2); e.step(200); assert.equal(now(e).fourHands, 0, "VINYL on the right gives that side back to deck 2"); assert.equal(now(e).hands, 1, "the left side stays with Deck 3"); assert.equal(deck3Tags(now(e)).fader4, "DECK 2: FIRST UP"); assert.ok(now(e).fourVolume > 50, "and Deck 4 plays on as loud");
  knob(e, "fader-2", 1023); assert.equal(deck3Tags(now(e)).fader4, "", "deck 2 has its fader again");
});

test("4 DECKS on MIC KNOBS: MIC EQ LOW is the volume of Deck 4", there, async () => {
  const e = await both("deckc = off\ndeckc_decks = 4 decks\ndeckc_fader = mic knobs"); e.player("play", 1); e.step(1500);
  knob(e, "mic-low", 700); assert.equal(now(e).fourVolume, 0, "MIC EQ LOW from the middle: still silent"); knob(e, "mic-low", 0, 900); assert.ok(now(e).fourVolume > 50, `from its left end up: its volume, ${JSON.stringify(now(e))}`);
  knob(e, "mic-low", 0); assert.equal(now(e).fourVolume, 0); assert.equal(now(e).four, 3, "faded out, it plays on");
  press(e, KEY.VINYL, 2); e.step(200); assert.equal(now(e).fourHands, 0, "VINYL on the right gives that side back to deck 2"); assert.equal(now(e).hands, 1, "the left side stays with Deck 3");
});

test("3 DECKS, as delivered: SHIFT + LOAD 2 is Deck 3 as before, there is no Deck 4", there, async () => {
  assert.match(SHIPPED, /^deckc_decks = 3 decks$/m);
  const e = await both("deckc = off"); assert.equal(now(e).song, 1); assert.equal(now(e).four, 0); assert.equal(now(e).fourHands, 0);
  assert.ok(!logged(e).some((line) => /deck 4 is on/.test(line)));
});
