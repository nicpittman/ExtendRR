/* PUSH on a song in our list, and the list stays; with SHIFT the decks are back (mods/browse/browser.c). With 2 decks it loads to the free one at once;
 * with 3, as shipped, it asks and the free one is chosen already; both play: PREVIEW is, until Deck 3 or 4 was used. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, hasModule, logged, press, turn, withShift, SHIPPED, KEY } from "./fixtures/sim.mjs";

const start = async (plays, decks = 2) => {
  const e = await boot("", { config: SHIPPED.replace("splash = explode", "splash = off").replace(/^deckc_decks = .*$/m, `deckc_decks = ${decks} decks`), asIs: true });
  e.decks.forEach((deck, d) => { deck.playing = plays[d]; }); e.step(2500);
  press(e, KEY.BROWSE); e.step(300); press(e, KEY.KNOB); e.step(200); press(e, KEY.KNOB); e.step(200);      /* USB1, TRACK */
  return e;
};
const loads = (e) => [1, 2].map((d) => logged(e).filter((l) => l.startsWith(`BRW_LOAD deck=${d} confirmed`)).length);
const extra = (e) => logged(e).filter((l) => /DECKC song \d+ of USB1 comes/.test(l)).length;
const box = (e) => e.menu.texts().map((t) => t.text).filter((text) => /^(PREVIEW|LOAD DECK \d|DECK 4 IS OFF)$/.test(text));
const shiftPush = (e) => withShift(e, () => press(e, KEY.KNOB));

for (const [plays, want] of [[[true, false], [0, 1]], [[false, true], [1, 0]]]) {
  test(`2 decks, deck ${plays[0] ? 1 : 2} plays: PUSH loads the other one, the list stays; SHIFT + PUSH closes it as well`, async () => {
    const e = await start(plays); press(e, KEY.KNOB); e.step(1500); assert.deepEqual(loads(e), want); assert.ok(e.snapshot().menu.open, "the list stays");
    const f = await start(plays); shiftPush(f); f.step(1500); assert.deepEqual(loads(f), want); assert.equal(f.snapshot().menu.open, false, "the decks"); assert.equal(f.menu.stockScreen(), "play");
  });
}

test("2 decks, both play or both stand: the box asks, and SHIFT + PUSH or the one before it closes the list after it", async () => {
  const h = await start([true, true]); shiftPush(h); h.step(600); assert.deepEqual(loads(h), [0, 0]); press(h, KEY.KNOB); h.step(1500); assert.deepEqual(loads(h), [0, 0], "Studio's player has LOAD LOCK on"); assert.ok(h.snapshot().menu.open, "not taken: the list stays and says so");
  for (const plays of [[false, false]]) {
    const e = await start(plays); press(e, KEY.KNOB); e.step(600); assert.deepEqual(loads(e), [0, 0], "nothing yet"); press(e, KEY.KNOB); e.step(1500); assert.deepEqual(loads(e), [1, 0]); assert.ok(e.snapshot().menu.open);
    const f = await start(plays); shiftPush(f); f.step(600); assert.deepEqual(loads(f), [0, 0]); assert.ok(f.snapshot().menu.open); press(f, KEY.KNOB); f.step(1500); assert.deepEqual(loads(f), [1, 0]); assert.equal(f.snapshot().menu.open, false);
    const g = await start(plays); shiftPush(g); g.step(300); press(g, KEY.BACK); g.step(300); press(g, KEY.KNOB); g.step(300); press(g, KEY.KNOB); g.step(1500); assert.deepEqual(loads(g), [1, 0]); assert.ok(g.snapshot().menu.open, "BACK took it all back");
  }
});

const three = { skip: hasModule("deckc") ? false : "no Deck 3 in this ExtendRR" };
for (const [plays, want] of [[[true, false], [0, 1]], [[false, true], [1, 0]]]) {
  test(`3 decks as shipped, deck ${plays[0] ? 1 : 2} plays: PUSH asks with the free deck chosen, PUSH again loads it, the list stays; SHIFT + PUSH does not ask`, three, async () => {
    const e = await start(plays, 3); press(e, KEY.KNOB); e.step(1500); assert.deepEqual(loads(e), [0, 0], "it only asks"); assert.deepEqual(box(e), ["PREVIEW", "LOAD DECK 1", "LOAD DECK 2", "LOAD DECK 3", "DECK 4 IS OFF"], "Deck 3 is offered from the start, and Deck 4 is there as OFF");
    press(e, KEY.KNOB); e.step(1500); assert.deepEqual([loads(e), extra(e)], [want, 0]); assert.deepEqual(box(e), []); assert.ok(e.snapshot().menu.open, "the list stays");
    const f = await start(plays, 3); shiftPush(f); f.step(1500); assert.deepEqual([loads(f), extra(f)], [want, 0]); assert.equal(f.snapshot().menu.open, false, "the decks"); assert.equal(f.menu.stockScreen(), "play");
  });
}

test("3 decks as shipped, both play: the box starts on PREVIEW, until Deck 3 was used once", three, async () => {
  const e = await start([true, true], 3); press(e, KEY.KNOB); e.step(600); press(e, KEY.KNOB); e.step(2000); assert.deepEqual([loads(e), extra(e), box(e).filter((t) => t !== "PREVIEW")], [[0, 0], 0, []], "PUSH PUSH only listens: the list says PREVIEW");
  press(e, KEY.KNOB); e.step(600); press(e, KEY.KNOB); e.step(600); turn(e, 3); e.step(300); press(e, KEY.KNOB); e.step(9000); assert.deepEqual([loads(e), extra(e)], [[0, 0], 1], "the first PUSH ends the preview, then the box: down to LOAD DECK 3");
  press(e, KEY.KNOB); e.step(600); press(e, KEY.KNOB); e.step(2000); assert.equal(extra(e), 2, "Deck 3 was used: now it is chosen at once");
});
test("3 decks as shipped, both stand: Deck 3 is the free one, and it is chosen", three, async () => {
  for (const plays of [[false, false]]) {
    const e = await start(plays, 3); press(e, KEY.KNOB); e.step(600); assert.deepEqual([loads(e), extra(e)], [[0, 0], 0], "nothing yet");
    press(e, KEY.KNOB); e.step(2000); assert.deepEqual([loads(e), extra(e)], [[0, 0], 1]); assert.ok(e.snapshot().menu.open, "the list stays");
  }
});

test("LOAD 1 / 2: the list stays; with SHIFT the song is for deck 3 and the list stays, without deck 3 the decks", async () => {
  const e = await start([true, false], 3); press(e, KEY.LOAD, 2); e.step(1500); assert.deepEqual(loads(e), [0, 1]); assert.ok(e.snapshot().menu.open);
  withShift(e, () => press(e, KEY.LOAD, 2)); e.step(1500);
  if (hasModule("deckc")) { assert.deepEqual(loads(e), [0, 1], "not on deck 1 or 2"); assert.ok(e.snapshot().menu.open); return; }
  assert.equal(e.snapshot().menu.open, false); assert.equal(e.menu.stockScreen(), "play");
});
