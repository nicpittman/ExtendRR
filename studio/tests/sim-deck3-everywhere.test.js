/* With Deck 3 on every line and list that shows decks 1 and 2 shows it as well, and with it off nothing on them changes: the real menu,
 * song list, FX page and terminal, looked at pixel by pixel. What stands in the lines is tested in source/tests/host_alldecks_test.c.
 * GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { withShift, boot, hasModule, menuRow, press, showDeck3, turn, SHIPPED, KEY, OP } from "./fixtures/sim.mjs";

const there = { skip: hasModule("deckc") ? false : "no Deck 3 in this ExtendRR" }, W = 800;
const start = async (lines) => {
  const keys = lines.split("\n").map((line) => line.split(" = ")[0]).concat("splash").join("|");
  const e = await boot("", { config: `${SHIPPED.replace(new RegExp(`^(${keys}) = .*$`, "gm"), "")}\nsplash = off\n${lines}\n`, asIs: true, tips: false });
  e.step(1000); return e;
};
const songs = (e) => { press(e, KEY.BROWSE); e.step(700); press(e, KEY.KNOB); e.step(400); press(e, KEY.KNOB); e.step(400); turn(e, 3); e.step(300); };
/* the fourth song on Deck 3 */
const load3 = (e) => { songs(e); e.key(KEY.SHIFT, 1, OP.DOWN); press(e, KEY.LOAD, 1); e.key(KEY.SHIFT, 1, OP.UP); e.step(1800); press(e, KEY.BROWSE); e.step(500); };
const shot = (e) => { const { pixels } = e.screenState().overlay; return Uint32Array.from(pixels); };
/* how many pixels of a field are not black */
const ink = (px, x0, y0, x1, y1) => { let n = 0; for (let y = y0; y < y1; y += 1) for (let x = x0; x < x1; x += 1) n += (px[y * W + x] & 0xffffff) !== 0; return n; };
const column = (deck, decks) => Math.floor((deck * W) / decks);
const at = (e, x0, x1, y0, y1) => e.menu.texts().filter(({ x, y, text }) => text && x >= x0 && x < x1 && y >= y0 && y < y1);

for (const [name, lines, y0, y1, open] of [
  ["the line under the menu", "menu_size = full screen", 414, 446, (e) => { press(e, KEY.MENU); e.step(900); }],
  ["the line under the FX page", "fx_page_size = full screen", 446, 478, (e) => { withShift(e, () => press(e, KEY.CALL_PREV, 2)); e.step(900); }],
]) test(`${name} has a column for Deck 3, and two halves without it`, there, async () => {
  const blank = await start(`deckc = off\n${lines}`); showDeck3(blank); blank.step(2000); open(blank);
  assert.equal(blank.menu.deck3().song, 0, "an explicit reveal does not load a song");
  const emptyWords = at(blank, column(2, 3), W, y0 - 3, y1);
  assert.ok(emptyWords.some(({ text }) => text === "No song"), `the empty deck says so in its column: ${JSON.stringify(emptyWords)}`);
  const song = await start(`deckc = headphones\n${lines}`); load3(song); open(song);
  const px = shot(song), words = at(song, column(2, 3), W, y0 - 3, y1);
  assert.ok(words.some(({ text }) => text === "Glass Garden"), "its song's title is in its column");
  assert.ok(words.some(({ text }) => /^-\d+:\d\d$/.test(text)), "its time left is in its column");
  assert.ok(words.some(({ text }) => /^\d+\.\d$/.test(text)), "its BPM is in its column");
  for (let deck = 0; deck < 3; deck += 1) assert.ok(ink(px, column(deck, 3) + 8, y0, column(deck, 3) + 22, y1) > 200, `the number of deck ${deck + 1}`);
  const off = await start(`deckc = off\n${lines}`), never = await start(`deckc = off\ndeckc_hand = \n${lines}`); open(off); open(never);
  assert.deepEqual(shot(off), shot(never)); assert.equal(ink(shot(off), column(1, 3) + 8, y0, column(1, 3) + 20, y1) > 200, false, "two decks: no number at a third of the line");
});

test("the song that is on Deck 3 has its number in the song list, as those on decks 1 and 2", there, async () => {
  const mark = (px, row) => ink(px, 0, 86 + row * 28 + 5, 30, 86 + row * 28 + 23);
  for (const style of ["professional", "original"]) {
    const none = await start(`deckc = headphones\nmenu_style = ${style}`), e = await start(`deckc = headphones\nmenu_style = ${style}`);
    load3(e); songs(none); songs(e); turn(none, 1); turn(e, 1); none.step(900); e.step(900);        /* the cursor's own white is not on that row */
    const a = shot(none), b = shot(e); let other = 0;
    for (let y = 50; y < 300; y += 1) for (let x = 0; x < 30; x += 1) other += a[y * W + x] !== b[y * W + x];
    assert.ok(other > 60, `${style}: ${other} pixels before the titles are others`); if (style === "professional") assert.ok(mark(b, 3) > mark(a, 3), "in the row of that song");
  }
});

test("the terminal's line counts Deck 3", there, async () => {
  const line = async (deck) => { const e = await start(`deckc = ${deck}`); if (deck !== "off") load3(e); press(e, KEY.MENU); e.step(300); assert.ok(menuRow(e, "Terminal")); press(e, KEY.KNOB); e.step(900); press(e, KEY.KNOB); e.step(900); const row = shot(e).subarray(458 * W, 459 * W); return row.filter((c) => c === row[W - 20]).length; };
  const two = await line("off"), three = await line("headphones"); assert.ok(three > two + 60, `the field with the decks is ${two} px wide, ${three} px with Deck 3`);
});
