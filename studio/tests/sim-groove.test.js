/* The Groovebox (mods/groove) in Studio: all of its own files, its sound file too, on the simulated decks (wasm/groove_host.c). No sound.
 * GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, hasModule, logged, menuSet, press, showDeck3, turn, SHIPPED, withShift, KEY, OP } from "./fixtures/sim.mjs";
import { grooveNow, grooveTags } from "../sim/now-tags.js";

const there = { skip: hasModule("groove") ? false : "no Groovebox in this ExtendRR" };
const start = async (value = "on") => {
  const e = await boot("", { config: `${SHIPPED.replace(/^(splash|groove) = .*$/gm, "")}\nsplash = off\ngroove = ${value}\n`, asIs: true, tips: false });
  e.step(3000);
  return e;
};
const open = (e) => { e.key(KEY.SLIP_LOOP, 1, OP.DOWN); e.step(700); e.key(KEY.SLIP_LOOP, 1, OP.UP); e.step(300); };
const HATS = 1, KICK = 8, C_MINOR = 8;

test("SLIP LOOP held opens it, and it follows the song: 32 steps in order, the song's key", there, async () => {
  const e = await start(); assert.ok(!e.menu.notSimulated().includes("groove")); assert.equal(e.menu.groove().state, 1); assert.match(grooveNow(e.menu.groove()), /hold SLIP LOOP/);
  open(e);
  assert.deepEqual([e.menu.groove().state, e.menu.groove().panel, e.menu.groove().pads, e.menu.groove().key], [2, 1, 3, C_MINOR]);
  assert.match(grooveTags(e.menu.groove()).drums, /HATS/);
  const beatMs = e.decks[0].analysis.beatMs, seen = new Set(); let was = e.menu.groove().step, turns = 0;
  for (let t = 0; t < 8 * beatMs * 2; t += 15) { e.step(15); const now = e.menu.groove().step; if (now !== was) { assert.equal(now, (was + 1) % 32, "no step is left out"); turns += now === 0; } was = now; seen.add(now); }
  assert.equal(seen.size, 32); assert.equal(turns, 2, "eight beats are 32 steps");
});

test("a pad's part comes in with a bar, a chord sounds while it is held, a pad mode key gives the pads back", there, async () => {
  const e = await start(); open(e);
  press(e, KEY.PAD1, 1); press(e, KEY.PAD1 + 3, 1);
  assert.equal(e.menu.groove().parts, HATS | KICK);
  let at = -1; for (let i = 0; i < 200 && at < 0; i += 1) { e.step(15); if (e.menu.groove().live) at = e.menu.groove().step; }
  assert.ok(at % 16 === 0, `with the first beat of a bar, not on step ${at}`); assert.equal(e.menu.groove().live, HATS | KICK);
  e.step(100); assert.deepEqual([0, 3, 1].map((n) => e.menu.ledColour(17 + n, 1)).slice(0, 2), [0x28ff50, 0x28ff50], "a pad whose part sounds is green, like its tile");
  press(e, KEY.HOT_CUE, 1); e.step(100); assert.equal(e.menu.groove().pads, 2); assert.equal(e.menu.groove().live, HATS | KICK, "it plays on");
});

test("OUT waits for a PUSH, then the room hears it over one bar", there, async () => {
  const e = await start(); open(e); press(e, KEY.PAD1, 1); e.step(2500);
  for (let i = 0; i < 8; i += 1) { press(e, KEY.KNOB); e.step(60); }
  turn(e, 1); e.step(2500); assert.equal(e.menu.groove().room, 0, "only chosen");
  press(e, KEY.KNOB); e.step(4500); assert.equal(e.menu.groove().room, 100); assert.match(grooveNow(e.menu.groove()), /The room hears it/);
  press(e, KEY.BACK); e.step(200); assert.equal(e.menu.groove().panel, 0); assert.equal(e.menu.groove().state, 2, "BACK only hides it");
});

test("OUT on the free deck's fader: heard when that fader is open, and a song on that deck takes it back", there, async () => {
  const e = await start(); e.player("fader-2", 0, 0); open(e); press(e, KEY.PAD1, 1); e.step(2500);
  for (let i = 0; i < 8; i += 1) { press(e, KEY.KNOB); e.step(60); }
  turn(e, 1); turn(e, 1); e.step(200); assert.equal(e.menu.groove().fader, 0, "only chosen");
  press(e, KEY.KNOB); e.step(600); assert.deepEqual([e.menu.groove().fader, e.menu.groove().open], [2, 0]); assert.match(grooveNow(e.menu.groove()), /fader of deck 2, which is closed/);
  e.player("fader-2", 0, 1023); e.step(600); assert.equal(e.menu.groove().open, 1); assert.match(grooveNow(e.menu.groove()), /The room hears it: it uses the fader, EQ and Color FX of deck 2/);
  e.player("play", 1); e.step(1500);
  assert.equal(e.menu.groove().fader, 0); assert.equal(e.menu.groove().panel, 1, "the panel and its knob stay while it says so");
  assert.ok(logged(e).some((line) => /DECK 2 PLAYS A SONG: GROOVEBOX IN THE HEADPHONES/.test(line)));
});

test("its first line names its button: SLIP LOOP held hides it, brings it back, and gets the pads back", there, async () => {
  const e = await start(), g = () => e.menu.groove(); open(e); assert.deepEqual([g().panel, g().pads], [1, 3]);
  open(e); assert.equal(g().panel, 0, "hide"); open(e); assert.equal(g().panel, 1);
  press(e, KEY.HOT_CUE, 2); e.step(100); assert.equal(g().pads, 1); open(e); assert.deepEqual([g().panel, g().pads], [1, 3], "pads back, and the panel stays");
});

test("SHIFT + SLIP LOOP ends it from any screen, also with only its line there", there, async () => {
  const e = await start(), g = () => e.menu.groove(), end = () => withShift(e, () => press(e, KEY.SLIP_LOOP, 1));
  open(e); press(e, KEY.PAD1, 1); e.step(3000); open(e); assert.equal(g().panel, 0); end(); e.step(6000); assert.ok(logged(e).some((l) => /GROOVE goes out: SHIFT \+ its button/.test(l))); assert.equal(g().pads, 0, "the pads are the player's");
  open(e); assert.deepEqual([g().panel, g().pads], [1, 3], "held it opens again");
});

/* where the panel is: its name stands on light, 5 rows under its top. 44 and 237: over a deck's waveforms, 290: under both decks */
const top = (e) => { const { pixels } = e.screenState().overlay; return [44, 237, 290].filter((y) => { let n = 0; for (let x = 13; x < 100; x += 1) n += pixels[(y + 5) * 800 + x] === 0xdf3d; return n > 70; }).join(); };

test("STACKED: it lies over the deck that does not play, goes there when no hand is on it, and stays while both play", there, async () => {
  const e = await start(); open(e); e.step(300); assert.equal(top(e), "237", "deck 1 plays: over deck 2");
  e.player("play", 1); e.step(6000); assert.equal(top(e), "237", "both play: it stays");
  e.player("play", 0); for (let i = 0; i < 6; i += 1) { turn(e, i % 2 ? 1 : -1); e.step(1000); } assert.equal(top(e), "237", "only deck 2 plays, a hand is on it: it stays");
  e.step(3500); assert.equal(top(e), "44", "no hand any more: over deck 1"); assert.equal(logged(e).filter((line) => /GROOVE panel: deck 2 plays alone/.test(line)).length, 1);
  e.player("play", 1); e.step(5000); assert.equal(top(e), "44", "none plays: it stays");
});

test("BEAT OF: the MASTER, or always deck 1 or deck 2, and then it waits while that one stands", there, async () => {
  const e = await start(); open(e); press(e, KEY.PAD1, 1); e.step(2500); const g = () => e.menu.groove(), was = g().step;
  for (let i = 0; i < 9; i += 1) { press(e, KEY.KNOB); e.step(60); }
  assert.equal(g().room, 0, "PUSH went over OUT, nothing changed there"); e.step(150); assert.notEqual(g().step, was);
  turn(e, 1); e.step(3000); assert.equal(g().live, HATS, "DECK 1 is the one it had"); turn(e, 1); e.step(1500);
  const stands = g().step; e.step(500); assert.equal(g().step, stands, "DECK 2 stands: so does the groove");
  assert.deepEqual(logged(e).filter((line) => /GROOVE beat of/.test(line)).map((line) => line.replace(/.*beat of: /, "").trim()), ["DECK 1", "DECK 2"]);
  e.player("play", 1); e.step(3500); assert.notEqual(g().step, stands, "deck 2 plays, and so does the groove");
  turn(e, -1); e.step(200); turn(e, -1); e.step(2500); assert.equal(g().live, HATS, "back with the MASTER");
});

const SYNTH = ["auto", "stab", "keys", "organ", "dub", "pad", "pluck", "sub", "acid"];
test("SYNTH: the field and the menu row are one setting, the kit's own sound comes back with AUTO, and its memory goes with the Groovebox", there, async () => {
  const e = await start(), g = () => e.menu.groove(); open(e); e.step(3000); assert.deepEqual([g().synth, g().sound], [0, 1], "as delivered: HOUSE has its STAB");
  for (let i = 0; i < 4; i += 1) { press(e, KEY.KNOB); e.step(60); } assert.equal(g().field, 4);
  for (let n = 1; n < SYNTH.length; n += 1) { turn(e, 1); e.step(4000); assert.deepEqual([g().synth, g().sound], [n, n], SYNTH[n]); }
  turn(e, 1); e.step(200); assert.equal(g().synth, 8, "ACID is the last one"); assert.ok(logged(e).some((line) => /SETTING groove_synth = acid/.test(line)));
  press(e, KEY.MENU); e.step(300); assert.match(String(menuSet(e, "Groovebox synth", -1)), /SUB/); press(e, KEY.MENU); e.step(4000); assert.deepEqual([g().synth, g().sound], [7, 7]);
  withShift(e, () => press(e, KEY.SLIP_LOOP, 1)); e.step(6000);
  press(e, KEY.MENU); e.step(300); menuSet(e, "Groovebox", -1); press(e, KEY.MENU); e.step(4000); assert.equal(g().state, 0); assert.equal(g().sound, 0);
  press(e, KEY.MENU); e.step(300); menuSet(e, "Groovebox", 1); press(e, KEY.MENU); e.step(4000); open(e); e.step(4000); assert.deepEqual([g().synth, g().sound], [7, 7], "on again: the choice is still there");
});

test("groove_synth in the file: one of its words, or AUTO", there, async () => {
  for (const [word, is] of [["organ", 3], ["PAD", 5], ["banana", 0], ["", 0]]) {
    const e = await boot("", { config: `${SHIPPED.replace(/^(splash|groove|groove_synth) = .*$/gm, "")}\nsplash = off\ngroove = on\n${word && `groove_synth = ${word}\n`}`, asIs: true, tips: false });
    e.step(3000); open(e); e.step(3000); assert.equal(e.menu.groove().synth, is, `"${word}"`);
  }
});

test("it and Deck 3 are never on together, and it can go and come back", { skip: there.skip || (hasModule("deckc") ? false : "no Deck 3") }, async () => {
  const e = await start("off"); assert.equal(e.menu.groove().state, 0); assert.equal(grooveNow(e.menu.groove()), "");
  press(e, KEY.MENU); e.step(300);
  assert.match(String(menuSet(e, "Groovebox", 1)), /ON/); e.step(1500); assert.equal(e.menu.groove().state, 1);
  press(e, KEY.MENU); e.step(300); showDeck3(e); e.step(2500); assert.equal(e.menu.groove().state, 0); assert.equal(e.menu.deck3().mode, 2, "3 taken again in the menu");      /* 3 is the number as shipped: it stands there all the time */
  assert.ok(logged(e).some((line) => /GROOVEBOX OFF, EXTRA DECKS ON/.test(line)));
});

test("the demo plays by itself in the headphones", there, async () => {
  const e = await start("demo"); e.step(9000);
  assert.equal(e.menu.groove().state, 2); assert.ok(e.menu.groove().live); assert.equal(e.menu.groove().room, 0);
});
