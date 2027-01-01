/* RR Radio (More > Auto, Next song: RADIO) in Studio: it picks the songs, Automix' engine mixes them from deck to deck; a touch never switches it
 * off. What it chooses is tested in source/tests/host_radiopick_test.c and host_radio_test.c, when and how it mixes in
 * host_automix_test.c. Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, press, shift, turn, withShift, openMenu, menuRow, hasModule, logged, RELEASE, KEY } from "./fixtures/sim.mjs";

const start = async (more = "") => {
  const keys = ["radio.*", "automix.*", ...more.split("\n").map((line) => line.split(" = ")[0]).filter(Boolean)].join("|");
  const engine = await boot("", { config: `${RELEASE.replace("splash = explode", "splash = off").replace("browser = stock", "browser = mods").replace(new RegExp(`^(${keys}) = .*$`, "gm"), "")}\n${more}` });
  engine.step(2500);
  return engine;
};
const said = (engine, pattern) => logged(engine).filter((line) => pattern.test(line)).length;
const play = (engine) => { const deck = engine.decks[0]; deck.positionMs = 0; deck.playing = true; engine.step(1500); };
const until = (engine, what, seconds) => { for (let i = 0; i < seconds * 5; i += 1) { if (what()) return true; engine.step(200); } return what(); };
const page = (engine) => { openMenu(engine); assert.ok(menuRow(engine, "Next song", "auto")); engine.step(600); };
const choose = (engine, label, detents) => { assert.ok(menuRow(engine, label, "auto"), label); press(engine, KEY.KNOB); turn(engine, detents); press(engine, KEY.KNOB); engine.step(600); return engine.snapshot().menu.value; };

test("as delivered it is off: the song ends and the deck stays there", async () => {
  const engine = await start(), deck = engine.decks[0], id = deck.track.id;
  play(engine); deck.positionMs = deck.track.seconds * 1000 - 400; engine.step(5000);
  assert.deepEqual([deck.track.id, deck.playing, said(engine, /AUTOMIX (Radio )?on/)], [id, false, 0]);
});

test("switched on in the menu it loads the free deck and mixes; a hand has the mix, Radio stays on and goes on by itself", async () => {
  const engine = await start("automix_style = quick\n"), [one, two] = engine.decks, first = one.track.id, other = two.track.id;
  play(engine); page(engine);
  assert.deepEqual([engine.snapshot().menu.label, engine.snapshot().menu.value], ["Next song", "MANUAL"]);
  assert.deepEqual([choose(engine, "Next song", 1), (choose(engine, "Change", 1), choose(engine, "Change", 1))], ["RADIO", "MIX"]); engine.step(1500);
  for (let i = 0; i < 4 && engine.snapshot().menu.open; i += 1) { press(engine, KEY.BACK); engine.step(200); }
  assert.deepEqual([one.track.id, one.playing, two.track.id, two.playing], [first, true, other, false], "deck 1 plays on; what stands on deck 2 is next");
  one.positionMs = one.track.seconds * 1000 - 90000;
  assert.ok(until(engine, () => one.playing && two.playing, 90), "deck 2 starts while deck 1 plays"); engine.step(2000);
  engine.player("play", 0); engine.step(500);
  assert.equal(said(engine, /AUTOMIX yours/), 1, "PLAY on deck 1: the mix is the hand's");
  assert.deepEqual([one.playing, two.playing], [false, true], "and the player did what the key says");
  assert.ok(until(engine, () => one.track.id !== first, 20), "the next song comes by itself");
  assert.deepEqual([said(engine, /AUTOMIX goes on/), said(engine, /^SETTING radio = off|AUTOMIX (Radio )?off/)], [1, 0], "Radio was on all the time");
});

test("its settings are changed while it runs: another next song, and it stays on; SHIFT + SYNC is its switch", async () => {
  const engine = await start("radio = on\n"), [one, two] = engine.decks;
  play(engine);
  withShift(engine, () => engine.player("sync", 0)); engine.step(500); turn(engine, 1); engine.step(200);
  press(engine, KEY.KNOB); engine.step(500);
  assert.ok(until(engine, () => said(engine, /AUTOMIX next/) === 1 && !two.playing, 10), "OTHER SONG and PUSH: another one than the song that stands there");
  page(engine); assert.ok(menuRow(engine, "Order", "auto")); press(engine, KEY.KNOB); turn(engine, 1); press(engine, KEY.KNOB); engine.step(200);
  for (let i = 0; i < 4 && engine.snapshot().menu.open; i += 1) { press(engine, KEY.BACK); engine.step(200); }
  assert.ok(until(engine, () => said(engine, /AUTOMIX next/) === 2, 15), "chosen again");
  assert.deepEqual([one.playing, said(engine, /^SETTING radio = off|AUTOMIX (Radio )?off/)], [true, 0]);
  withShift(engine, () => { engine.player("sync", 0, "held"); engine.step(1000); engine.player("release", 0, "sync"); }); engine.step(500);
  assert.deepEqual([said(engine, /AUTOMIX Radio off by SHIFT \+ SYNC/), one.playing], [1, true]);
  withShift(engine, () => engine.player("sync", 0)); engine.step(500);
  assert.equal(said(engine, /AUTOMIX Radio on by SHIFT \+ SYNC/), 1);
});

test("the settings in ExtendRR.txt are the words of the menu", async () => {
  const engine = await start("radio = on\nradio_play = everything\nradio_order = shuffle\nradio_key = stay\nautomix_style = cut\n");
  page(engine);
  for (const [label, value] of [["Next song", "RADIO"], ["Play", "EVERYTHING"], ["Order", "SHUFFLE"], ["Key", "STAY"], ["Change", "MIX"], ["Mix", "CUT"]]) { assert.ok(menuRow(engine, label, "auto"), label); assert.equal(engine.snapshot().menu.value, value); }
});

/* Far from a mix it is one line, and that stays up for hours, so it must not take anything from anybody. */
const top = (engine) => engine.screenState().overlay?.name;      /* what is drawn over the player's own screen */
const small = (engine) => top(engine) === "radio line";

test("CDJ View's knob is still CDJ View's while the line is there", async () => {
  const engine = await start("radio = on\nview = cdj view\ncdjview_layout = stacked\ncdjview_zoom = normal\n");
  play(engine);
  assert.ok(until(engine, () => small(engine), 40), "the window has become a line");
  turn(engine, 1); engine.step(600);
  assert.equal(said(engine, /^SETTING cdjview_zoom = 4 bars/), 1);
  engine.step(2500);
  assert.equal(small(engine), true, "and the line is back after what the knob says");
});

test("practice asks first: BACK keeps Radio, PUSH switches it off and starts", { skip: hasModule("practice") ? false : "no practice module" }, async () => {
  const engine = await start("radio = on\npractice = off\n");
  play(engine);
  assert.ok(until(engine, () => small(engine), 40), "the window has become a line");
  const choose = () => { openMenu(engine); assert.ok(menuRow(engine, "Beatmatching")); press(engine, KEY.KNOB); turn(engine, 1); press(engine, KEY.KNOB); engine.step(1000); };
  choose();
  assert.deepEqual([said(engine, /^PRACTICE asks: RADIO on/), said(engine, /^PRACTICE on/), top(engine)], [1, 0, "practice question"]);
  press(engine, KEY.BACK); engine.step(3000);
  assert.deepEqual([said(engine, /^PRACTICE not started: RADIO on/), said(engine, /^PRACTICE on|^SETTING radio = off/), small(engine)], [1, 0, true], "Radio's line again");
  choose(); press(engine, KEY.KNOB); engine.step(9000);
  assert.deepEqual([said(engine, /^PRACTICE yes: RADIO off/), said(engine, /^PRACTICE on/)], [1, 1]);
  for (let i = 0; i < 30; i += 1) { engine.step(70); assert.ok(top(engine) && !/automix|radio/.test(top(engine)), `practice's line, never Radio's (${i})`); }
  shift(engine, true, 1); press(engine, KEY.BACK); shift(engine, false, 1); engine.step(3000);
  assert.equal(said(engine, /^PRACTICE off/), 1);
});
