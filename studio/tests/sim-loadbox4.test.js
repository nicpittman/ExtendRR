/* PUSH on a song with 3 or 4 decks on the screen: the box has a line for each of them under PREVIEW, and the extra ones take the song (src/mods/browse/browser.c). GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, hasModule, logged, press, turn, withShift, SHIPPED, KEY } from "./fixtures/sim.mjs";

const start = async (four) => {
  let config = SHIPPED.replace("splash = explode", "splash = off");
  config = config.replace(/^deckc = .*$/m, "deckc = mix").replace(/^deckc_decks = .*$/m, `deckc_decks = ${four ? 4 : 3} decks`);
  const e = await boot("", { config, asIs: true });
  e.decks.forEach((deck) => { deck.playing = false; }); e.step(2500);
  press(e, KEY.BROWSE); e.step(300); press(e, KEY.KNOB); e.step(200); press(e, KEY.KNOB); e.step(200);      /* USB1, TRACK */
  return e;
};
const player = (e) => [1, 2].map((d) => logged(e).filter((l) => l.startsWith(`BRW_LOAD deck=${d} confirmed`)).length);
const extra = (e) => [0, 1].map((side) => logged(e).filter((l) => /DECKC song \d+ of USB1 comes/.test(l) && l.endsWith(`side ${side + 1}`)).length);
/* line 0 is PREVIEW, 1 LOAD DECK 1 and so on */
const choose = (e, line) => { press(e, KEY.KNOB); e.step(200); turn(e, -9); e.step(60); turn(e, line); e.step(60); press(e, KEY.KNOB); e.step(2000); };
const there = { skip: hasModule("deckc") ? false : "no Deck 3 in this ExtendRR" };

for (const four of [false, true]) {
  test(`${four ? 4 : 3} decks: one press asks, each line loads its own deck, and the list stays`, there, async () => {
    const e = await start(four);
    withShift(e, () => press(e, KEY.LOAD, four ? 2 : 1)); e.step(2000);                                        /* the extra decks are on the screen now */
    const was = extra(e); assert.equal(was[0] + was[1], 1);
    e.decks[0].playing = true; e.step(500); press(e, KEY.KNOB); e.step(1500); assert.deepEqual(player(e), [0, 0], "deck 2 is free, and it asks all the same"); press(e, KEY.BACK); e.step(200);
    e.decks[0].playing = false; e.step(500);
    choose(e, 2); assert.deepEqual([player(e), extra(e)], [[0, 1], was]);
    choose(e, 1); assert.deepEqual([player(e), extra(e)], [[1, 1], was]);
    choose(e, 3); assert.deepEqual([player(e), extra(e)], [[1, 1], [was[0] + 1, was[1]]]);
    choose(e, 9); assert.deepEqual([player(e), extra(e)], four ? [[1, 1], [was[0] + 1, was[1] + 1]] : [[1, 1], [was[0] + 1, was[1]]], "the last line: deck 4, which loads nothing while it is off");
    if (!four) assert.ok(e.menu.texts().some(({ text }) => text.includes("DECK 4 IS OFF. MENU: NUMBER OF DECKS")), "and it says how to get it");
    assert.ok(e.snapshot().menu.open, "the list stays");
  });
}
