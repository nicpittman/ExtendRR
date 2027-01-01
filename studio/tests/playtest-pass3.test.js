/* What the playtest of 31 December 2026 (pass 3) found, each from a fresh start with the settings as shipped, and what a DJ expects instead.
 * A test marked todo fails until its fault is repaired. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { two } from "./mixset.mjs"; import { logged } from "./dj.mjs";
import { menuRow } from "./fixtures/sim.mjs";

const words = (d) => d.e.menu.texts().map((t) => t.text);
const plays = (d) => /D3 song1 plays1/.test(d.state());
/* Deck 3 plays for the room, the hands are on it */
const air = async () => { const d = await two({ lines: ["menu_rows = on"] }); d.k("BROWSE").t(1).sh("LOAD", 1).w(9000).sh("BACK").p("play", 1).knob("fader-1", 0).knob("fader-1", 900).w(3000); assert.ok(plays(d), "the room hears Deck 3"); return d; };

test("1a. Number of decks says END DECK 3?: one more PUSH does it", async () => {
  const d = await air(); d.k("MENU"); assert.ok(menuRow(d.e, "Number of decks")); d.push().t(-1).push().w(500);
  assert.ok(plays(d), "the first PUSH only asks"); d.push().w(1500);
  assert.ok(!plays(d), `PUSH again, as the row says, and Deck 3 is still there: ${d.state()}`);
});
test("1b. the question goes from the row when its time is over", async () => {
  const d = await air(); d.k("MENU"); assert.ok(menuRow(d.e, "Number of decks")); d.push().t(-1).push().w(500);
  const asks = () => words(d).some((t) => /END DECK 3\?/.test(t)); assert.ok(asks(), "it asks"); d.w(20000);
  assert.ok(!asks(), "20 s later it still says END DECK 3?, but a PUSH now starts the question anew");
});
test("2. Groovebox ON while the room hears Deck 3 asks first, as Number of decks does", async () => {
  const d = await air(); d.k("MENU"); assert.ok(menuRow(d.e, "Groovebox")); d.push().t(1).push().w(1500);
  assert.ok(plays(d), `one PUSH ended a deck the room hears: ${d.state()}`);
});
test("3. VJ View, 3 decks: the red 100 % does not lie on MASTER", async () => {
  const d = await air(); d.down("SHIFT", 1); d.t(1); d.up("SHIFT", 1); d.w(1500);
  /* the MASTER field of Deck 1's strip begins at x = 38 and is amber; the red of the fader's number must not be in it */
  const o = d.view(); let red = 0, amber = 0;
  for (let y = 384; y < 415; y += 1) for (let x = 38; x < 126; x += 1) { const p = o.pixels[y * o.w + x], r = p >> 11, g = p >> 5 & 63, b = p & 31; if (r > 24 && g < 16 && b < 10) red += 1; if (r > 24 && g > 36 && b < 12) amber += 1; }
  assert.ok(amber > 100, `MASTER is there (${amber})`); assert.ok(red < 100, `${red} red pixels on the MASTER field`);
});
test("4. the SHIFT sheet says what BACK does while the left side is Deck 3", async () => {
  const d = await air(); d.down("SHIFT", 1, 900); const w = words(d), says = w[w.lastIndexOf("BACK") + 1]; d.up("SHIFT", 1).w(500).sh("BACK").w(1500);
  assert.ok(says !== "Stock decks" || d.top() !== "cdjview", `the sheet says BACK: ${says}, and SHIFT + BACK gave the left side to Deck 1 and stayed in CDJ View`);
});
test("5. the way back from the stock screen to VJ View: the turn that opens it", async () => {
  const d = await two({ tips: true, lines: ["view = vj view"] }); d.w(3000).sh("BACK").w(1300); assert.ok(logged(d.e).some((l) => l.startsWith("TIPS line: VJ VIEW")), "the line is there"); d.down("SHIFT", 1, 1000); d.t(1); d.up("SHIFT", 1).w(1500);
  const last = logged(d.e).filter((l) => l.startsWith("SHIFT_SCREEN")).at(-1); assert.match(last ?? "", /CDJ VIEW|VJ VIEW/, `the line names both views, and one click to the right gives: ${last}`);
});
test("6. the strip below the list keeps the waveform of a song in memory when the stick was pulled with the list closed", async () => {
  const d = await two(); d.w(9000).p("stick", 1, false).w(4000).k("BROWSE").w(2000);
  const o = d.view(); let green = 0; for (let y = 372; y < 428; y += 1) for (let x = 20; x < 390; x += 1) { const p = o.pixels[y * o.w + x]; if ((p >> 5 & 63) > 30 && (p >> 11) < 16) green += 1; }
  assert.ok(green > 200, `${green} pixels of the waveform of Deck 1's song, which is in memory`);
});
