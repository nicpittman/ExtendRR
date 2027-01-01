/* The small boxes over a screen: LOAD DECK (browse/browser_professional.c), and how wide a box may be
 * (platform/display.c). Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { SAMPLE_LIBRARY } from "../sim/library.js";
import { boot, hasModule, press, shift, turn, withShift, SHIPPED, KEY, OP } from "./fixtures/sim.mjs";

const start = (lines, library) => {
  const keys = lines.split("\n").map((line) => line.split(" = ")[0]).concat("splash").join("|");
  return boot("", { library, config: `${SHIPPED.replace(new RegExp(`^(${keys}) = .*$`, "gm"), "")}\nsplash = off\n${lines}\n`, asIs: true, tips: false });
};
const plays = (engine) => { engine.decks.forEach((deck, i) => { if (!deck.playing) engine.player("play", i); }); engine.step(1500); };
const songs = (engine) => { press(engine, KEY.BROWSE); engine.step(700); press(engine, KEY.KNOB); engine.step(400); press(engine, KEY.KNOB); engine.step(400); };
const RED = (31 << 11) | (40 >> 2 << 5) | (32 >> 3);

test("LOAD DECK with 4 decks: every line is 26 rows high or more, on every song of the screen, and a deck the room hears says ON AIR", { skip: hasModule("deckc") ? false : "no Deck 3 in this ExtendRR" }, async () => {
  const engine = await start("deckc_decks = 4 decks"); plays(engine); songs(engine); turn(engine, 3); engine.step(300);
  for (const side of [1, 2]) { withShift(engine, () => press(engine, KEY.LOAD, side), side); engine.step(2500); turn(engine, 1); engine.step(200); }
  turn(engine, -5); engine.step(200);                                /* the first song; one more step and the knob is on the filters */
  for (let row = 0; row < 8; row += 1) {
    if (row) turn(engine, 1); engine.step(300); press(engine, KEY.KNOB); engine.step(700);
    const all = engine.menu.texts(), lines = all.filter(({ text }) => /^(PREVIEW|LOAD DECK \d)$/.test(text)); assert.equal(lines.length, 5, `song ${row}: ${lines.map(({ text }) => text)}`);
    for (let i = 1; i < 5; i += 1) assert.ok(lines[i].y - lines[i - 1].y >= 26, `song ${row}: ${lines[i].text} ${lines[i].y - lines[i - 1].y} rows below the one before`);
    assert.ok(lines.at(-1).y < 300, "it stays within the list");
    const air = all.filter(({ text, x, y }) => text === "ON AIR" && y < 300 && x < 400).length; assert.equal(air, 2, `song ${row}: decks 1 and 2 are on air, 3 and 4 are not`);
    press(engine, KEY.BACK); engine.step(400);
  }
});

test("the filters over the song list: a genre is whole as long as the words after it have room, and those stay", async () => {
  const engine = await start("galaxy = on", { ...SAMPLE_LIBRARY, tracks: SAMPLE_LIBRARY.tracks.map((track) => ({ ...track, genre: "Deep House" })) }); plays(engine); songs(engine); engine.step(500);
  const row = engine.menu.texts().filter(({ y }) => y > 50 && y < 90).map(({ text }) => text); assert.ok(row.includes("Deep House"), `${row}`); assert.ok(row.some((text) => /TRACK MARK/.test(text)), `${row}`);
});

test("under the list a volume bar is red only on a deck that is on air: over an empty deck it is grey", async () => {
  const engine = await start("list_foot = extendrr"); engine.menu.loadDeck(0, null); engine.menu.loadWave(0, null); Object.assign(engine.decks[0], { track: null, playing: false, analysis: null });
  engine.player("play", 1); engine.step(1500); press(engine, KEY.BROWSE); engine.step(1200);
  const { pixels, w } = engine.screenState().overlay, bar = (x) => pixels[470 * w + x + 3];
  assert.equal(bar(400), RED, "deck 2 plays, its fader is up"); assert.notEqual(bar(0), RED, "deck 1 has no song"); assert.notEqual(bar(0), 0, "its fader is up all the same");
});

test("a box is a multiple of 8 wide: the display unit fills up the rest with its last colour, and its right edge gets thicker", async () => {
  const wide = {}, look = (engine) => { const it = engine.screenState().overlay; if (it) wide[it.name] = it.w; };
  const engine = await start("view = player"); plays(engine);
  shift(engine, true); engine.step(900); look(engine); turn(engine, 1); engine.step(300); look(engine); shift(engine, false); engine.step(900);
  const other = await start("view = player"); for (const c of [1, 2]) other.key(KEY.SHIFT, c, OP.DOWN); other.step(700); for (const c of [2, 1]) other.key(KEY.SHIFT, c, OP.UP); other.step(150); look(other);
  assert.ok(Object.keys(wide).length >= 3, JSON.stringify(wide)); for (const [name, w] of Object.entries(wide)) assert.equal(w % 8, 0, `${name}: ${w}`);
});
