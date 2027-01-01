/* Trim helper (source/src/mods/gain): the next song as loud as the one that is heard. How loud a song is: source/tests/host_loud_test.c. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, logged, RELEASE } from "./fixtures/sim.mjs";

const quiet = RELEASE.replace("splash = on", "splash = off").replace(/^(trim_helper|set_list|tips|view) = .*$/gm, "");
/** Deck 1 plays to the room, deck 2 stands ready with its fader down. */
const start = async (word) => {
  const e = await boot("", { config: `${quiet}\nview = cdj view\ntips = off\ntrim_helper = ${word}\n` }), [a, b] = e.decks;
  e.step(500); a.playing = true; b.playing = false; e.player("fader-1", 0, 1023); e.player("fader-2", 1, 0); e.step(6000);
  return e;
};
const lines = (e, word) => logged(e).filter((line) => line.includes(word));
/** Coloured points at the right end of the last line: a note stands there, in its deck's colour. */
const note = (e) => { const px = new Uint16Array(e.screenState().overlay.pixels); let n = 0; for (let y = 461; y < 479; y += 1) for (let x = 560; x < 796; x += 1) { const c = px[y * 800 + x], r = c >> 11, g = c >> 5 & 63, b = c & 31; if (r + g + b > 60) n += 1; } return n; };

test("SHOW: a message only when the next song is far too quiet or too loud", async () => {
  const e = await start("show"); assert.equal(lines(e, "this song is at").length, 2); const none = note(e);
  e.player("trim-2", 1, 300); e.step(1500); const low = note(e); assert.ok(low > none + 300, `too quiet: ${low} points, ${none} before`);
  e.step(20000); assert.equal(note(e), low, "it stays until TRIM is near");
  e.player("trim-2", 1, 512); e.step(6000); assert.equal(note(e), none, "TRIM is there: gone");
  e.player("trim-2", 1, 900); e.step(1500); assert.ok(note(e) > none + 300, "too loud");
  e.player("fader-2", 1, 1023); e.decks[1].playing = true; e.step(1500); assert.equal(note(e), none, "it is heard now: the hand and the ears");
  assert.equal(lines(e, "by itself").length, 0, "SHOW changes no sound");
});

test("AUTO: a song gets its correction once and only while its deck is not heard; OFF takes it back", async () => {
  const e = await start("auto");
  assert.equal(lines(e, "TRIM deck 1: heard already").length, 1); assert.equal(lines(e, "TRIM deck 2: +").length, 1);
  e.player("fader-2", 1, 1023); e.decks[1].playing = true; e.step(3000); e.player("fader-2", 1, 0); e.step(3000);
  assert.equal(lines(e, "by itself").length, 1, "not a second time");
  assert.equal(lines(e, "TRIM_REFUSED").length, 0);
});

test("off: nothing is measured and nothing said", async () => {
  const e = await start("off"); e.player("trim-2", 1, 300); const before = note(e); e.step(4000);
  assert.equal(note(e), before); assert.equal(lines(e, "TRIM deck").length, 0);
});
