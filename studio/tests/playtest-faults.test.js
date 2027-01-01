/* What the playtest before the public beta found, each from a fresh start with the settings as shipped, and what a DJ expects instead.
 * They fail until the fault is repaired (todo: they do not break the run). Take the todo away with the repair. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { two } from "./mixset.mjs";
import { menuRow } from "./fixtures/sim.mjs";

test("in a mix, PUSH PUSH on a song does not take FADER 1 and PLAY 1 away from Deck 1", async () => {
  const d = await two(), { e } = d; d.p("play", 2);
  d.k("BROWSE").t(1).push().push().w(2500);
  assert.doesNotMatch(d.state(), /D3 song1 plays0 hands1/, `the left side is Deck 3's now, and Deck 1 is on air: ${d.state()}`);
});
test("Number of decks: 2 while the room hears Deck 3 asks once more, as HOLD SHIFT + LOAD does", async () => {
  const d = await two(), { e } = d;
  d.k("BROWSE").t(1).sh("LOAD", 1).w(9000).sh("BACK").p("play", 1).knob("fader-1", 0).knob("fader-1", 900).w(3000);
  assert.ok(/D3 song1 plays1/.test(d.state()), "the room hears Deck 3");
  d.k("MENU"); assert.ok(menuRow(e, "Number of decks")); d.push().t(-1).push().w(1500);
  assert.ok(/D3 song1 plays1/.test(d.state()), `one PUSH ended a deck the room hears: ${d.state()}`);
});
test("Deck 4 keeps its disk sign when Deck 3 is empty", async () => {
  const d = await two({ lines: ["deckc_decks = 4 decks"] });
  d.k("BROWSE").t(1).sh("LOAD", 1).w(2500).t(1).sh("LOAD", 2, 2).w(12000).sh("BACK").w(500);
  /* the disk stands before the title of Deck 4: the light pixels in its row, left of the words */
  const light = () => { const o = d.view(); let n = 0; for (let y = 326; y < 346; y += 1) for (let x = 77; x < 91; x += 1) if (o.pixels[y * o.w + x] === 0xffff) n += 1; return n; };
  const was = light(); d.down("SHIFT", 1).k("LOAD", 1, 1200).up("SHIFT", 1).w(3000);
  d.look("x"); assert.ok(was > 30 && light() > 30, `white pixels where the disk is: ${was} with Deck 3 loaded, ${light()} without`);
});
test("BACK on the black screen brings the decks back, not the song list", async () => {
  const d = await two({ lines: ["saver_time = 1 min"] }), { e } = d; d.w(5000).p("play", 1); for (let s = 0; s < 960; s += 1) e.step(1000);
  assert.equal(d.top(), "splash", "black"); d.k("BACK").w(500); assert.equal(d.top(), "cdjview");
});
test("VJ View: TRACK MARK's sign has room for FULL TRACKS", async () => {
  const d = await two(), { e } = d; d.down("SHIFT", 1); d.t(1); d.up("SHIFT", 1); d.w(1500).k("MARK").w(400).k("MARK").w(400);
  assert.deepEqual(e.menu.texts().filter((t) => t.text === "TRACKS" && t.cut), []);
});
