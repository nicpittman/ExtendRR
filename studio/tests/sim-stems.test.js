/* The STEMS page (source/src/mods/stems/stempage.c, stemdraw.c, stemctl.c): the parts of both songs on the pads, their levels, the moves, the lights and
 * the way out. Through the production C; what the mix would get is what wasm/stems_host.c keeps. No sound here: tests/stemmix_test.c has that.
 *
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, hasModule, logged, menuRow, openMenu, press, showDeck3, turn, withShift, SHIPPED, RELEASE, KEY, OP } from "./fixtures/sim.mjs";

const there = { skip: hasModule("stems") ? false : "no stems in this ExtendRR" };
const TRACK_MARK = 0x0409, FX = 0x4323, FULL = 100 | 100 << 8 | 100 << 16;
const mix = (voice, drums, melody) => voice | drums << 8 | melody << 16;
/* 101, 103, 105 and 109 of the sample library have stems (sim/library.js), 102 has none */
const start = async (lines = "", songs = [101, 103], plays = true) => {
  const keys = lines.split("\n").map((line) => line.split(" = ")[0]).filter(Boolean).concat("splash").join("|");
  const e = await boot("", { config: `${SHIPPED.replace(new RegExp(`^(${keys}) = .*$`, "gm"), "")}\nsplash = off\n${lines}\n`, asIs: true, tips: false });
  e.step(2000); songs.forEach((id, deck) => e.load(deck, id)); e.step(1500);
  if (plays) { e.player("play", 0); e.player("play", 1); } e.step(3000);
  return e;
};
const hold = (e, deck) => { e.key(KEY.BEAT_LOOP, deck, OP.DOWN); e.step(700); e.key(KEY.BEAT_LOOP, deck, OP.UP); e.step(1000); };
const down = (e, deck, pad) => { const ours = e.key(KEY.PAD1 + pad - 1, deck, OP.DOWN); e.step(60); return ours; };
const up = (e, deck, pad) => { e.key(KEY.PAD1 + pad - 1, deck, OP.UP); e.step(60); };
const tap = (e, deck, pad) => { const ours = down(e, deck, pad); up(e, deck, pad); return ours; };
const heard = (e, deck) => e.menu.api.studio_stems_mix(deck - 1) & 0xffffff;
const lights = (e, deck) => e.lights().decks[deck - 1].pads.slice(0, 4).map(Number).join("");
const page = (e) => { e.step(150); return e.menu.api.studio_stems_page() === 1; };
/* how many of the 90 dots across the middle of a pad's tile are green: it sounds */
const green = (e, pad) => { const { pixels } = e.screenState().overlay; let n = 0; for (let i = 0; i < 90; i += 1) { const c = pixels[(290 + 29 + 74) * 800 + 12 + 98 * (pad - 1) + i]; n += (c >> 5 & 63) > 50 && (c >> 11) < 16; } return n; };

test("one BEAT LOOP press opens stems on both decks, then stock on the pressed deck", there, async () => {
  const e = await start(); assert.equal(page(e), false);
  press(e, KEY.BEAT_LOOP, 1);
  assert.deepEqual(e.snapshot().decks.map((deck) => deck.stems & 1), [1, 1]);
  assert.equal(page(e), true); e.step(1200);
  assert.equal(lights(e, 1), "1111", "the full song: all four");
  assert.ok([1, 2, 3, 4].every((pad) => green(e, pad) > 70)); tap(e, 1, 1); e.step(100); assert.equal(green(e, 1), 0, "its tile is dark, as its pad"); assert.ok(green(e, 2) > 70); tap(e, 1, 1);
  assert.equal(tap(e, 2, 1), true, "the other deck has its stems too");
  press(e, KEY.BEAT_LOOP, 1);
  assert.equal(tap(e, 1, 1), false, "the next press takes deck 1 back to stock");
  assert.equal(page(e), true); assert.equal(tap(e, 2, 1), true);
  press(e, KEY.BEAT_LOOP, 2); assert.equal(page(e), false);
});

test("pads: a tap is off, a tap is on, SHIFT is only this part, 4 is the full song, held with TURN is the level", there, async () => {
  const e = await start(); hold(e, 1);
  assert.equal(tap(e, 1, 1), true); assert.equal(heard(e, 1), mix(0, 100, 100)); assert.equal(lights(e, 1), "0110");
  down(e, 1, 1); assert.equal(heard(e, 1), FULL, "back with the press"); up(e, 1, 1); assert.equal(heard(e, 1), FULL);
  withShift(e, () => tap(e, 1, 3)); assert.equal(heard(e, 1), mix(0, 100, 0)); assert.equal(lights(e, 1), "0010");
  tap(e, 1, 4); assert.equal(heard(e, 1), FULL); tap(e, 1, 4); assert.equal(heard(e, 1), mix(0, 100, 0));
  withShift(e, () => tap(e, 1, 3)); assert.equal(heard(e, 1), FULL); assert.equal(lights(e, 1), "1111");
  down(e, 1, 2); for (let i = 0; i < 10; i += 1) turn(e, -1); assert.equal(heard(e, 1), mix(100, 100, 50), "the melody at half"); up(e, 1, 2);
  assert.equal(heard(e, 1), mix(100, 100, 50), "and it stays when the pad is let go"); assert.equal(lights(e, 1), "1110");
  assert.equal(heard(e, 2), FULL, "deck 2 has nothing of it");
});

test("BACK, and SHIFT + BACK: closed, the pads and their lights are the player's at once, the view stays and what is off stays off", there, async () => {
  for (const shifted of [false, true]) {
    const e = await start(), before = lights(e, 1), view = e.snapshot().view; hold(e, 1); tap(e, 1, 1);
    if (shifted) withShift(e, () => press(e, KEY.BACK)); else press(e, KEY.BACK);
    e.step(100); assert.equal(lights(e, 1), before); assert.equal(page(e), false); assert.equal(e.snapshot().view, view);
    assert.deepEqual(e.snapshot().decks.map((deck) => deck.stems & 1), [0, 0]); assert.equal(heard(e, 1), mix(0, 100, 100)); assert.equal(tap(e, 1, 2), false);
  }
});

test("the moves: TURN chooses, PUSH does it, again all back; nothing happens by turning", there, async () => {
  const e = await start(); hold(e, 1);
  turn(e, 1); turn(e, 1); assert.equal(heard(e, 1), FULL); press(e, KEY.KNOB); assert.equal(heard(e, 1), mix(100, 0, 0), "VOICE ONLY");
  turn(e, -1); press(e, KEY.KNOB); assert.equal(heard(e, 1), mix(0, 100, 100), "NO VOICE"); press(e, KEY.KNOB); assert.equal(heard(e, 1), FULL);
  for (let i = 0; i < 9; i += 1) turn(e, 1); press(e, KEY.KNOB); assert.equal(heard(e, 2), mix(0, 100, 0), "the last one: DRUMS ONLY of deck 2, its pads need not be stems"); assert.equal(heard(e, 1), FULL);
});

for (const decks of ["2 decks", "3 decks", "4 decks"]) test(`stems on all four decks, ${decks}, before Deck 3 is used: the moves work on decks 1 and 2`, there, async () => {
  const e = await start(`stems4 = on\ndeckc_decks = ${decks}`); hold(e, 1); turn(e, 1); turn(e, 1); press(e, KEY.KNOB); e.step(100);
  assert.equal(heard(e, 1), mix(100, 0, 0), "VOICE ONLY");
});

test("SWAP DRUMS waits for the next bar and needs SYNC, two songs that play and one deck without drums", there, async () => {
  const e = await start(); hold(e, 1); for (let i = 0; i < 4; i += 1) turn(e, 1);
  press(e, KEY.KNOB); e.step(3000); assert.equal(heard(e, 1), FULL, "no SYNC: nothing"); assert.equal(heard(e, 2), FULL);
  e.player("sync", 1); e.step(60); e.player("release", 1, "sync"); e.step(1000); assert.deepEqual(e.decks.map((deck) => deck.track.id), [101, 103], "two songs, not one twice"); press(e, KEY.KNOB); e.step(3000); assert.equal(heard(e, 1), FULL, "both have drums: nothing is guessed");
  tap(e, 1, 3); assert.equal(heard(e, 1), mix(100, 0, 100));
  const pos = () => { const deck = e.decks[0]; return (deck.positionMs - deck.analysis.firstBeatMs) / deck.analysis.beatMs / 4 % 1; };
  for (let i = 0; i < 1000 && Math.abs(pos() - 0.3) > 0.02; i += 1) e.step(10);
  assert.ok(Math.abs(pos() - 0.3) <= 0.02, "deck 1 plays: it comes by this place in the bar");
  press(e, KEY.KNOB); let ms = 0; while (heard(e, 1) !== FULL && ms < 4000) { e.step(10); ms += 10; }
  assert.equal(heard(e, 1), FULL, "deck 1 has its drums"); assert.equal(heard(e, 2), mix(100, 0, 100), "deck 2 has none now");
  assert.ok(pos() > 0.96 || pos() < 0.02, `at the bar: ${pos().toFixed(3)} of it`);
});

test("a song without stems says so and leaves its pads; a new song gives the pads back, and the page stays", there, async () => {
  const e = await start("", [102, 103]); hold(e, 1); assert.equal(page(e), true); assert.equal(e.snapshot().decks[0].stems & 1, 0); assert.equal(tap(e, 1, 1), false);
  assert.ok(logged(e).some((line) => /STEMS_PAGE open, deck 1: no stems for this song/.test(line)));
  press(e, KEY.BEAT_LOOP, 2); tap(e, 2, 1); assert.equal(heard(e, 2), mix(0, 100, 100));
  e.load(1, 105); e.step(200); assert.equal(heard(e, 2), FULL, "the new song starts whole"); assert.equal(e.snapshot().decks[1].stems & 1, 0);
  e.step(1500); assert.equal(page(e), true); assert.equal(tap(e, 2, 1), false, "its pads are the player's until BEAT LOOP is pressed again");
});

test("SONGS: chosen already for a song without stems, opens the song list with only those that have some; BACK leads back to the page", there, async () => {
  const e = await start("", [102, 103]); hold(e, 1); press(e, KEY.KNOB); e.step(300);
  assert.equal(page(e), false, "the list has the screen"); assert.ok(logged(e).some((line) => /BRW_OPEN_KEY the Stems page/.test(line)));
  const at = logged(e).filter((line) => line.startsWith("BRW_VIEW")).at(-1); assert.match(at, /n=4 /, "101, 103, 105 and 109");
  press(e, KEY.BACK); e.step(500); assert.equal(page(e), true); assert.equal(heard(e, 1), FULL);
  const f = await start(); hold(f, 1); for (let i = 0; i < 5; i += 1) turn(f, 1); press(f, KEY.KNOB); f.step(300); assert.ok(logged(f).some((line) => /BRW_OPEN_KEY the Stems page/.test(line)), "beside SWAP DRUMS, for a song that has them too");
});

test("timing not checked yet: a part that is off is still heard, and its pad flashes; then it is dark", there, async () => {
  const e = await start("", [101, 103], false); hold(e, 1); tap(e, 1, 1);
  const seen = new Set(); for (let i = 0; i < 40; i += 1) { e.step(50); seen.add(lights(e, 1)); }
  assert.deepEqual([...seen].sort(), ["0110", "1110"]); e.player("play", 0); e.step(3000);
  seen.clear(); for (let i = 0; i < 40; i += 1) { e.step(50); seen.add(lights(e, 1)); } assert.deepEqual([...seen], ["0110"]);
});

test("the stick goes out: the full song, the pads are the player's, nothing hangs", there, async () => {
  const e = await start(); hold(e, 1); tap(e, 1, 1); e.player("stick", 0, 0); e.step(3000);
  assert.equal(heard(e, 1), FULL); assert.equal(e.snapshot().decks[0].stems & 1, 0); assert.equal(page(e), true); press(e, KEY.BACK); assert.equal(page(e), false);
});

test("another page on top: it goes away for it, and TRACK MARK hides the page and brings it back, the pads stay stems", there, async () => {
  const e = await start(); hold(e, 1);
  press(e, TRACK_MARK); assert.equal(page(e), false); assert.equal(tap(e, 1, 1), true); press(e, TRACK_MARK); assert.equal(page(e), true);
  e.step(500);
  withShift(e, () => press(e, FX, 1)); e.step(500); assert.equal(e.screenState().overlay?.name, "FX page"); assert.equal(page(e), false, "the FX page has the place"); assert.equal(e.snapshot().decks[0].stems & 1, 1);
  withShift(e, () => press(e, FX, 1)); e.step(500); press(e, KEY.BEAT_LOOP, 2); e.step(500); press(e, KEY.BEAT_LOOP, 2); e.step(500); assert.equal(page(e), true, "BEAT LOOP opens it again");
});

test("stems_page = off: only the pads change, as before there was a page", there, async () => {
  const e = await start("stems_page = off"); hold(e, 1); assert.equal(page(e), false); assert.equal(e.snapshot().decks[0].stems & 1, 1); tap(e, 1, 1); assert.equal(heard(e, 1), mix(0, 100, 100));
  const knob = e.key(KEY.KNOB, 0, OP.TURN, 1); e.step(50); assert.equal(heard(e, 1), mix(0, 100, 100)); assert.notEqual(knob, undefined);
});

test("stems4 opt-in: the extra-deck model loads and confirms separately", { skip: there.skip || (hasModule("deckdemo") ? false : "no deck demo") }, async () => {
  const config = RELEASE.replace("splash = explode", "splash = off").replace("start = extendrr", "start = stock").replace("menu_size = full screen", "menu_size = small");
  const e = await boot("", { config: `${config}\nstems4 = on`, library: { sources: [{ source: 2, title: "USB1 (SAMPLE DATA)" }], playlists: ["Warm Up"], tracks: [{ id: 101, source: 2, title: "Blue Hour", artist: "Studio One", bpm: 122, exportedKey: "8A", seconds: 342, stems: true, playlist: "Warm Up" }, { id: 103, source: 2, title: "Night Circuit", artist: "Modular Lines", bpm: 126.5, exportedKey: "Cm", seconds: 405, stems: true, playlist: "Warm Up" }, { id: 105, source: 2, title: "Parallel Motion", artist: "Modular Lines", bpm: 128, exportedKey: "Gbm", seconds: 388, stems: true, playlist: "Warm Up" }] } });
  e.load(0, 101); e.load(1, 103); e.step(50);
  openMenu(e);
  assert.ok(menuRow(e, "Deck demo"), "the row is in the menu");
  press(e, KEY.KNOB); turn(e, 1); press(e, KEY.KNOB); e.step(4500);
  assert.equal(e.menu.deck3().id, 105, "the demo and the extra-deck model name the same made-up song");
  assert.equal(e.menu.api.studio_stems_mix(0) & 0xffffff, FULL, "Deck 1 stays on the stock two-deck model");
  assert.ok(logged(e).some((line) => /STEMS_BANK deck 3 id 105:/.test(line)), "the extra deck has its own bank request");
  assert.ok(logged(e).some((line) => /STEMS_SYNC deck 3 confirmed/.test(line)), "its own timing estimate completes");
});

test("Deck 3 in hand on the left: the pads of the left side are Deck 3's, not the stems'", { skip: there.skip || (hasModule("deckc") ? false : "no Deck 3") }, async () => {
  const e = await start("deckc = headphones", [101, 103]); showDeck3(e); hold(e, 1); assert.equal(tap(e, 1, 1), true); assert.equal(heard(e, 1), mix(0, 100, 100));
  e.player("deck-select"); e.step(200); if (e.menu.deck3().hands !== 1) { e.player("deck-select"); e.step(200); } if (e.menu.deck3().hands !== 1) { e.player("deck-select"); e.step(200); }
  assert.equal(e.menu.deck3().hands, 1); tap(e, 1, 2); assert.equal(heard(e, 1), mix(0, 100, 100), "pad 2 was Deck 3's");
});
