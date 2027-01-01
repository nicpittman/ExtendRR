/* Deck 3 (mods/deckc) in Studio: its real files for keys, state and pictures over a stand-in for the engine (wasm/deck3_host.c).
 * GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, hasModule, logged, menuRow, menuSet, press, showDeck3, turn, SHIPPED, KEY, OP } from "./fixtures/sim.mjs";
import { deck3Now, deck3Tags } from "../sim/now-tags.js";

const there = { skip: hasModule("deckc") ? false : "no Deck 3 in this ExtendRR" };
const start = (lines = "") => {
  const keys = lines.split("\n").map((line) => line.split(" = ")[0]).concat("splash").join("|");
  return boot("", { config: `${SHIPPED.replace(new RegExp(`^(${keys}) = .*$`, "gm"), "")}\nsplash = off\n${lines}\n`, asIs: true, tips: false });
};
/* The way the DJ does it: all songs of USB 1, the fourth, SHIFT + LOAD 1, back to the decks. */
const loaded = async (lines) => {
  const e = await start(lines); e.step(1000);
  press(e, KEY.BROWSE); e.step(700); press(e, KEY.KNOB); e.step(400); press(e, KEY.KNOB); e.step(400); turn(e, 3); e.step(300);
  e.key(KEY.SHIFT, 1, OP.DOWN); press(e, KEY.LOAD, 1); e.key(KEY.SHIFT, 1, OP.UP); e.step(1800);
  press(e, KEY.BROWSE); e.step(500);
  return e;
};
const now = (e) => e.menu.deck3();
/* Shipped keys: MENU is ExtendRR's on its play screen, the player's in the stock list. */
const open = (e) => { if (e.menu.stockScreen() === "BROWSE") { press(e, KEY.BROWSE); e.step(300); } press(e, KEY.MENU); e.step(300); };
const two = (e) => { menuRow(e, "Number of decks"); press(e, KEY.KNOB); for (let i = 0; i < 4 && e.snapshot().menu.choice > 0; i++) turn(e, -1); assert.equal(e.snapshot().menu.choice, 0); press(e, KEY.KNOB); assert.equal(e.snapshot().menu.value, "2"); e.step(1000); };
const toMix = (e) => { e.player("crossfader-curve", 0, 0); e.step(100); e.player("crossfader", 0, 0); e.step(500); };
test("a stock-list SHIFT + LOAD passes through with All mods OFF, and mods ON stays hidden until its accepted load", there, async () => {
  const e = await start("deckc = off\nbrowser = stock"); e.step(1500);
  press(e, KEY.BROWSE); e.step(800); press(e, KEY.KNOB); e.step(400); press(e, KEY.KNOB); e.step(400);
  e.key(KEY.SHIFT, 1, OP.DOWN); press(e, KEY.LOAD, 1); e.key(KEY.SHIFT, 1, OP.UP); e.step(1800);
  assert.equal(now(e).shown, 3, "the real stock-list route is available on its first use");
  assert.equal(now(e).song, 1); assert.equal(now(e).room, 0);
  open(e); two(e); assert.equal(now(e).shown, 2);
  e.key(KEY.SHIFT, 1, OP.DOWN); e.key(KEY.SHIFT, 2, OP.DOWN); e.step(600);
  for (const ch of [2, 1]) e.key(KEY.SHIFT, ch, OP.UP); e.step(1000);
  assert.equal(now(e).shown, 2); assert.equal(now(e).room, 0);
  e.key(KEY.SHIFT, 1, OP.DOWN); press(e, KEY.LOAD, 1); e.key(KEY.SHIFT, 1, OP.UP); e.step(500);
  assert.equal(now(e).shown, 2, "All mods OFF leaves SHIFT + LOAD to the stock player");
});

test("cold boot hides a ready engine; menu reveal, accepted load, OFF and reboot keep visibility separate", there, async () => {
  for (const [lines, decks] of [["deckc = off", "3"], ["deckc = headphones", "3"], ["deckc = mix\ndeckc_decks = 4 decks", "4"], ["deckc = off\ndeckc_decks = 2 decks", "2"]]) {      /* the row says how many the DJ has; an extra one is on the screens once it has a song */
    const e = await start(lines); e.step(2000);
    assert.equal(now(e).shown, 2, lines);
    open(e); e.step(500); assert.ok(menuRow(e, "Number of decks")); assert.equal(e.snapshot().menu.value, decks, `power-on menu: ${lines}`);
    press(e, KEY.BACK); e.step(100); assert.equal(now(e).shown, 2, `looked at only: ${lines}`);
  }
  const e = await start("deckc = off"); e.step(1000);
  open(e); e.step(500); assert.ok(menuRow(e, "Number of decks")); press(e, KEY.KNOB); press(e, KEY.KNOB); assert.equal(e.snapshot().menu.value, "3");
  e.step(2500); assert.equal(now(e).shown, 3, "3 taken again: the empty deck is there"); assert.equal(now(e).song, 0); assert.equal(now(e).room, 0);
  assert.equal(e.snapshot().menu.open, true);
  two(e); assert.deepEqual([e.snapshot().menu.id, e.snapshot().menu.value], ["Number of decks", "2"]);
  assert.equal(now(e).shown, 2); assert.equal(now(e).mode, 0);
  const off = await start("deckc = off\ndeckc_decks = 4 decks"); off.step(2000);
  assert.equal(off.menu.deck3().shown, 2);
});

test("a loaded song does not start in the room before the existing fader safety action", there, async () => {
  const e = await loaded("deckc = off");
  assert.equal(e.menu.deck3().shown, 3);
  assert.equal(e.menu.deck3().room, 0);
  assert.equal(e.menu.deck3().plays, 0);
});
const says = (e, text) => assert.ok(logged(e).some((line) => text.test(line)), `the log says ${text}`);

test("SHIFT + LOAD puts a song on Deck 3, also while it is off, and the left side has it", there, async () => {
  const e = await loaded("deckc = off");
  assert.ok(!e.menu.notSimulated().includes("deckc")); assert.equal(e.menu.blocked.size, 0);
  const now = e.menu.deck3();
  assert.equal(now.mode, 2, "in the mix"); assert.equal(now.volume, 1, "and silent for the room until FADER 1 was all the way down"); assert.equal(now.hands, 1); assert.equal(now.song, 1); assert.equal(now.plays, 0);
  says(e, /DECKC song: \d+ beats, 5 hot cues/);
  assert.equal(e.decks[0].track.title, "Night Circuit", "deck 1 keeps its song"); assert.ok(e.decks[0].playing);
});

test("PLAY starts it in time with the MASTER, and it stays there; PLAY on the left no longer stops deck 1", there, async () => {
  const e = await loaded("deckc = headphones"), beatOf = (ms, bpm, first) => (((ms - first) / (60000 / bpm)) % 1 + 1) % 1;
  e.player("play", 0); e.step(3000);
  assert.ok(e.decks[0].playing); assert.equal(e.menu.deck3().plays, 1);
  const tracks = (await import("../sim/library.js")).SAMPLE_LIBRARY.tracks, { analyse } = await import("../sim/tracks.js");
  const song = analyse(tracks.find((track) => track.title === "Glass Garden")), deck = e.decks[0], off = [];
  for (let i = 0; i < 40; i += 1) {
    const by = beatOf(e.menu.deck3().ms, 60000 / song.beatMs, song.firstBeatMs) - beatOf(deck.positionMs, 60000 / deck.analysis.beatMs, deck.analysis.firstBeatMs);
    off.push(((by + 1.5) % 1) - 0.5); e.step(495);
  }
  assert.ok(Math.max(...off.map(Math.abs)) < 0.06, `never far from the beat of deck 1: ${off.map((x) => x.toFixed(3)).join(" ")}`);
});

test("DECK 1/2: 1, 2, 3 for the hands; held: the mixer with all three, BACK closes it", there, async () => {
  const e = await loaded("deckc = mix"), hands = () => e.menu.deck3().hands;
  e.player("deck-select"); e.step(100); assert.equal(hands(), 0);
  e.player("deck-select"); e.step(100); e.player("deck-select"); e.step(100); assert.equal(hands(), 1);
  e.player("deck-select", 0, "held"); e.step(800); e.player("release", 0, "deck-select"); e.step(200);
  assert.equal(e.menu.deck3().page, 1); assert.equal(hands(), 1, "the hold is no tap");
  press(e, KEY.BACK); e.step(300); assert.equal(e.menu.deck3().page, 0);
  e.player("deck-select", 0, "held"); e.releaseAll(); assert.equal(e.deckHeld, false, "focus lost: let go");
});

/* DECK 1/2 and VINYL say with a bold black line, three wide, inside the number which deck the hands hold; nothing else has one. */
test("VINYL on the left: deck 1 and 3; the chosen deck has the black line inside its number", there, async () => {
  const e = await loaded("deckc = headphones\nview = cdj view\ncdjview_layout = stacked"), hands = () => e.menu.deck3().hands;
  const lined = () => { e.step(300); const { pixels } = e.screenState().overlay; return [0, 1, 2].filter((deck) => [2, 3, 4].every((x) => [40, 60, 100].every((y) => pixels[(deck * 145 + y) * 800 + x] === 0))); };
  assert.equal(hands(), 1); assert.deepEqual(lined(), [2]);
  press(e, KEY.VINYL, 1); assert.equal(hands(), 0); assert.deepEqual(lined(), [0]);
  e.player("deck-select"); assert.deepEqual(lined(), [1]);
  press(e, KEY.VINYL, 1); assert.equal(hands(), 1); assert.deepEqual(lined(), [2]);
});

test("an older file with deckc = headphones: Deck 3 is in the mix as always, and silent until its fader was at the silent end", there, async () => {
  const e = await loaded("deckc = headphones\ndeckc_fader = left"); e.player("crossfader-curve", 0, 0); e.player("crossfader", 0, 512); e.step(300); e.player("play", 0); e.step(2500);
  assert.equal(e.menu.deck3().mode, 2, "in the mix"); assert.equal(e.menu.deck3().volume, 1, "silent, the crossfader stands in the middle");
  e.player("crossfader", 0, 900); e.step(400); assert.equal(e.menu.deck3().volume, 1, "and moving it from there lets nothing in");
  e.player("crossfader", 0, 0); e.step(400); assert.equal(e.menu.deck3().volume, 2);
});

test("PUSH while the mixer is open is the mixer's: neither the player nor the view under it gets it", there, async () => {
  const e = await loaded("deckc = mix"), page = () => e.menu.deck3().page, layouts = () => logged(e).filter((l) => /^SETTING cdjview_layout/.test(l)).length;
  e.player("deck-select", 0, "held"); e.step(800); e.player("release", 0, "deck-select"); e.step(400); assert.equal(page(), 1);
  const kept = e.key(KEY.KNOB, 0, OP.DOWN); e.step(60); e.key(KEY.KNOB, 0, OP.UP); e.step(1500); assert.ok(kept, "not the player's"); assert.equal(page(), 1);
  assert.equal(layouts(), 0, "the layout of CDJ View behind it stays");
});

test("the crossfader is its volume with the CURVE switch on THRU, from the silent end on, also after a click far away", there, async () => {
  const e = await loaded("deckc = mix\ndeckc_fader = left");
  assert.equal(e.menu.deck3().volume, 0); assert.equal(deck3Tags(e.menu.deck3()).volume, "");
  e.player("crossfader-curve", 0, 0); e.step(200);
  assert.equal(e.menu.deck3().volume, 1); assert.match(deck3Tags(e.menu.deck3()).volume, /FIRST ALL THE WAY LEFT/);
  e.player("crossfader", 0, 0); e.step(500); assert.equal(e.menu.deck3().volume, 2);
  e.player("play", 0); e.step(1000); e.player("crossfader", 0, 1023); e.step(500);
  assert.equal(e.menu.deck3().volume, 2); assert.match(deck3Now(e.menu.deck3()), /crossfader is the volume of Deck 3/);
});

for (const layout of ["stacked", "double", "vertical", "single"]) test(`INFO over CDJ View, ${layout}: a row for each deck, Deck 3 too`, there, async () => {
  const e = await loaded(`deckc = mix\nview = cdj view\ncdjview_layout = ${layout}`); e.step(1500);
  const mark = (row) => { const { pixels } = e.screenState().overlay, at = (x, y) => pixels[y * 800 + x], ink = at(7, 44 + row * 97 + 3); return ink !== 0 && [5, 9, 14].every((x) => [2, 6, 12].every((y) => at(x, 44 + row * 97 + y) === ink)); };
  const tap = () => { press(e, KEY.INFO, 0, 120); e.step(500); };
  tap(); assert.deepEqual([0, 1, 2].map(mark), [true, true, true]); says(e, /CDJVIEW_INFO on/); tap(); says(e, /CDJVIEW_INFO off/); assert.notDeepEqual([0, 1, 2].map(mark), [true, true, true]);
});

/* As the hand does it, not in one leap */
const fader1 = (e, to) => { const from = e.panel["fader-1"]; for (let i = 1; i <= 20; i += 1) { e.player("fader-1", 0, from + (to - from) * i / 20); e.step(30); } e.step(200); };
test("as released: with the hands on Deck 3 FADER 1 is its volume, from all the way down on, and deck 1 keeps its own", there, async () => {
  const e = await loaded("deckc = mix"), now = () => e.menu.deck3(), tag = () => deck3Tags(now()).fader;
  assert.equal(now().one, 1); assert.equal(now().hands, 1); e.player("play", 0); e.step(1500);
  assert.equal(now().volume, 1); assert.match(tag(), /DECK 3: FIRST ALL THE WAY DOWN/); assert.equal(deck3Tags(now()).volume, "", "nothing on the crossfader"); assert.equal(deck3Tags(now()).knobs, "DECK 3 EQ");
  fader1(e, 500); assert.equal(now().volume, 1, "half way is not enough"); fader1(e, 0); assert.equal(now().volume, 2); fader1(e, 700); assert.equal(tag(), "DECK 3 VOLUME");
  e.player("deck-select"); e.step(200); assert.equal(now().hands, 0); says(e, /the left side is deck 1's.*FADER 1 stands at 68\d, deck 1 has 1000, deck 3 68\d of 1000/);
  assert.match(tag(), /DECK 1: FIRST UP/); fader1(e, 1023); assert.doesNotMatch(tag(), /FIRST/, "deck 1 has it again");
  e.player("deck-select"); e.step(200); e.player("deck-select"); e.step(200); assert.equal(now().hands, 1); assert.match(tag(), /DECK 3: FIRST DOWN/, "Deck 3 kept its 680"); assert.ok(e.decks[0].playing);
});
const knob = (e, name, to) => { const from = e.panel[name]; for (let i = 1; i <= 20; i += 1) { e.player(name, 0, from + (to - from) * i / 20); e.step(30); } e.step(200); };
test("deckc_fader = mic knobs: MIC EQ HI is its volume, from all the way left on, whichever deck the left side works; FADER 1 stays deck 1's", there, async () => {
  const e = await loaded("deckc = mix\ndeckc_fader = mic knobs"), now = () => e.menu.deck3(), tag = () => deck3Tags(now()).eq, level = () => e.menu.deck3Level?.();
  assert.equal(now().knob, 1); assert.equal(now().one, 0); e.player("play", 0); e.step(1500);
  assert.equal(now().volume, 1); assert.match(tag(), /HI ALL THE WAY LEFT FIRST/); knob(e, "mic-high", 900); assert.equal(now().volume, 1, "turned up from the middle: silent"); knob(e, "mic-high", 0); knob(e, "mic-high", 1023); assert.equal(now().volume, 2);
  assert.equal(tag(), "DECK 3: HI = VOLUME, LOW = BASS"); assert.deepEqual([deck3Tags(now()).fader, deck3Tags(now()).knobs, deck3Tags(now()).volume], ["", "", ""], "nothing on the left side and the crossfader");
  e.player("deck-select"); e.step(200); assert.equal(now().hands, 0); assert.equal(now().volume, 2, "the hands on deck 1: it is still in the mix");
  fader1(e, 300); fader1(e, 1023); assert.ok(e.decks[0].playing); assert.equal(now().volume, 2);
});
test("SYNC on Deck 3 is a switch, as on decks 1 and 2: on, off, and off it stays", there, async () => {
  const e = await loaded("deckc = headphones"), tap = () => { e.player("sync", 0); e.step(700); }, lines = () => logged(e).filter((line) => /SYNC deck 3: /.test(line));
  e.player("play", 0); e.step(4000); tap(); assert.match(lines().at(-1), /SYNC deck 3: off \(the button\); MASTER is deck 1/); e.player("play", 0); e.step(800); e.player("play", 0); e.step(2000); assert.match(lines().at(-1), /off/, "PLAY does not switch it on"); tap(); e.step(800); assert.match(lines().at(-1), /SYNC deck 3: on; MASTER is deck 1, its beats [+-]\d+ ms/);
});
test("CUE of channel 1 is Deck 3's headphones while the hands are on it, else the player's", there, async () => {
  const e = await loaded("deckc = mix"), cue = () => logged(e).filter((line) => /DECKC headphones CUE/.test(line)).length, was = e.panel["phones-1"];
  e.player("phones-1"); e.step(200); assert.equal(cue(), 1); assert.equal(e.panel["phones-1"], was);
  e.player("deck-select"); e.step(200); assert.equal(e.menu.deck3().hands, 0); e.player("phones-1"); e.step(200); assert.equal(cue(), 1); assert.notEqual(e.panel["phones-1"], was);
});

test("SYNC held twice on its side: the song goes on on the deck that stands, in time, and Deck 3 is free", there, async () => {
  const e = await loaded("deckc = mix\ndeckc_fader = left");
  toMix(e); e.player("play", 0); e.step(2500); e.player("crossfader", 0, 1023); e.step(500);
  e.player("fader-2", 0, 0); e.step(300);
  const hold = () => { e.player("sync", 0, "held"); e.step(900); e.player("release", 0, "sync"); };
  hold(); e.step(1000); assert.notEqual(e.decks[1].track.title, "Glass Garden", "held once: it only asks");
  hold(); e.step(4000);
  assert.equal(e.decks[1].track.title, "Glass Garden"); assert.ok(e.decks[1].playing); assert.ok(Math.abs(e.decks[1].positionMs - e.menu.deck3().ms) < 20);
  for (let i = 1; i <= 20; i += 1) { e.player("fader-2", 0, 1023 * i / 20); e.step(100); }
  e.step(2000);
  says(e, /deck 2 has the song/); assert.equal(e.menu.deck3().song, 0); assert.ok(e.decks[0].playing);
});

test("a hand on the left wheel with VINYL on: Deck 3 stands, goes back with it, plays on in time; with VINYL off it plays through", there, async () => {
  const e = await loaded("deckc = headphones"), at = () => e.menu.deck3().ms;
  const hand = (down) => { e.key(KEY.JOG_TOUCH, 1, down ? OP.DOWN : OP.UP); e.step(600); }, wheel = (by, times) => { for (let i = 0; i < times; i += 1) { e.key(KEY.JOG, 1, OP.TURN, by); e.step(30); } };
  e.player("play", 0); e.step(6000);
  hand(true); const held = at(); e.step(1000);
  assert.ok(e.menu.deck3().plays && Math.abs(at() - held) < 2, `held for a second: ${at() - held} ms`);
  wheel(-2, 60); assert.ok(at() - held < -1400 && at() - held > -2200, `turned back for 1.8 s, as fast as it plays: ${at() - held} ms`);
  wheel(2, 90); assert.ok(at() - held > 400, `and on: ${at() - held} ms`);
  hand(false); e.step(1500); const on = at(); e.step(1000); assert.ok(Math.abs(at() - on - 1000) < 100, `let go, it plays: ${at() - on} ms in a second`);
  e.key(KEY.SHIFT, 1, OP.DOWN); press(e, KEY.VINYL, 1); e.key(KEY.SHIFT, 1, OP.UP); e.step(300); assert.equal(e.decks[0].vinyl, false, "SHIFT + VINYL is the player's VINYL");
  hand(true); const off = at(); e.step(1000); assert.ok(at() - off > 900, `VINYL off, the hand holds nothing: ${at() - off} ms`); hand(false);
});

test("without Deck 3 the panel says nothing about it", there, async () => {
  const e = await start("deckc = off"); e.step(500);
  assert.deepEqual(deck3Tags(e.menu.deck3()), { side: "", volume: "", eq: "", fader: "", knobs: "", fader4: "", knobs4: "" }); assert.equal(deck3Now(e.menu.deck3()), ""); assert.equal(deck3Now(null), "");
});

test("a deck's keys (all but CUE/LOOP CALL) are the player's alone while Deck 3 is off or not in the hands", there, async () => {
  const PRESSES = [["track-search", -1], ["track-search", 1], ["search", -1], ["search", 1], ["loop-in"], ["loop-out"], ["reloop"], ["master"], ["tempo-range"]];
  const IDS = [KEY.TRACK_REV, KEY.TRACK_FWD, KEY.SEARCH_REV, KEY.SEARCH_FWD, KEY.LOOP_IN, KEY.LOOP_OUT, KEY.RELOOP, KEY.MASTER, KEY.TEMPO_RANGE];
  const sent = (engine, side) => {
    const seen = new Set(), { menu } = engine, key = menu.key;
    menu.key = (id, ...rest) => { if (IDS.includes(id)) seen.add(id); return key.call(menu, id, ...rest); };
    try { for (const [action, value] of PRESSES) { engine.player(action, side, value); engine.step(30); if (action === "search") engine.player(action, side, 0); if (action === "loop-in") engine.player("release", side, action); } } finally { delete menu.key; }
    return seen.size;
  };
  for (const mode of ["off", "headphones", "mix"]) {
    const engine = await start(`deckc = ${mode}`);
    engine.step(1000);
    assert.deepEqual([sent(engine, 0), sent(engine, 1)], [0, 0], `deckc = ${mode}, the left side works deck 1`);
    if (mode === "off") continue;
    showDeck3(engine); press(engine, KEY.VINYL, 1); engine.step(100);
    assert.equal(engine.menu.deck3().hands, 1);
    assert.deepEqual([sent(engine, 0), sent(engine, 1)], [IDS.length, 0], `deckc = ${mode}, the left side works Deck 3: its keys, and never deck 2's`);
  }
});

test("SHIFT + CUE/LOOP CALL < opens the FX page and closes it, also with the hands on Deck 3, and deck 1 never gets the key", there, async () => {
  const e = await loaded("deckc = mix"), panel = () => logged(e).filter((line) => /^PANEL FX page (with|hidden with) CUE\/LOOP CALL/.test(line)).length, reached = [];
  assert.equal(e.menu.deck3().hands, 1);
  const tap = () => { e.key(KEY.SHIFT, 1, OP.DOWN); reached.push(e.key(0x4323, 1, OP.DOWN)); e.step(60); reached.push(e.key(0x4323, 1, OP.UP)); e.key(KEY.SHIFT, 1, OP.UP); e.step(400); };
  tap(); assert.equal(panel(), 1, "open"); tap(); assert.equal(panel(), 2, "and closed");
  assert.ok(reached.every(Boolean), `kept: ${reached}`); assert.equal(e.menu.deck3().hands, 1);
});

test("TAG TRACK with the hands on Deck 3 tags its song; back on deck 1, deck 1's", there, async () => {
  const e = await loaded("deckc = headphones"), list = () => logged(e).filter((line) => line.startsWith("BRW_VIEW")).at(-1), tap = (id) => { press(e, id); e.step(900); };
  assert.equal(e.menu.deck3().hands, 1); tap(KEY.TAG_TRACK); says(e, /TAGLIST.*added: 1 songs/);
  tap(KEY.TAG_LIST); assert.match(list(), /cat=17 n=1 cur=0 'Glass Garden'/); tap(KEY.TAG_LIST);
  e.player("deck-select"); e.step(300); if (e.menu.deck3().hands) { e.player("deck-select"); e.step(300); }
  assert.equal(e.menu.deck3().hands, 0); tap(KEY.TAG_TRACK); says(e, /TAGLIST.*added: 2 songs/);
});
