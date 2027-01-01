/* A button pressed for a test must never work Deck 3 (test15 on the player, log 1533.196: the PUSH that was to close a result put Deck 3 into the
 * mix, as PUSH did then in its mixer). The mixer is asked for with DECK 1/2 before the test, during it, or in the moment it ends; then the test ends
 * in every way there is, and PUSH comes as fast as a finger can. Deck 3 plays on as it was, and the room does not hear it.
 * In source/src/mods/deckc/dc_keys.c the mixer takes a button only while it is on the screen (page_seen).
 *
 * Copyright (C) 2026 Nic Pittman and contributors. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, hasModule, logged, menuRow, openMenu, press, shift, source, turn, KEY, OP, SHIPPED } from "./fixtures/sim.mjs";

const MIX = 2, MIXER = 1;
const skip = hasModule("deckc") && hasModule("tests") ? false : "no Deck 3 or no Tests page in this ExtendRR";
const todo = /page_seen/.test(source("mods/deckc/dc_keys.c")) ? false : "this ExtendRR is from before the repair in dc_keys.c";
const OWN = "test_profile = support\ndeckc = mix\nview = cdj view\nscreen_keys = stock\nsplash = off";
const names = OWN.split("\n").map((line) => line.split(" = ")[0]).join("|");
const CONFIG = `${SHIPPED.replace(new RegExp(`^(${names}) = .*$`, "gm"), "")}\n${OWN}\n`;

const box = (e) => /^tests/.test(e.screenState().overlay?.name ?? "");
const hold = (e, ms = 800) => { e.player("deck-select", 0, "held"); e.step(ms); e.player("release", 0, "deck-select"); e.step(200); };
/* not which deck the left side controls: DECK 1/2 itself and leaving the view change that. volume 2: its fader is taken and may be open */
const is = (e) => { const { mode, plays, volume, song, eq, room } = e.menu.deck3(); return { mode, plays, song, eq, room, open: volume === 2 }; };
const both = (e) => { shift(e, true, 1); shift(e, true, 2); e.step(700); shift(e, false, 1); shift(e, false, 2); e.step(600); };
/* a song plays on Deck 3 while the player waits for its fader (volume 1): nobody in the room hears it */
async function deck3() {
  const e = await boot("", { config: CONFIG, asIs: true, tips: false }); e.step(1000);
  press(e, KEY.BROWSE); e.step(700); press(e, KEY.KNOB); e.step(400); press(e, KEY.KNOB); e.step(400); turn(e, 3); e.step(300);
  shift(e, true); press(e, KEY.LOAD, 1); shift(e, false); e.step(1800); press(e, KEY.BROWSE); e.step(500);
  e.player("play", 0); e.step(1500);
  assert.deepEqual(is(e), { mode: MIX, plays: 1, song: 1, eq: 0, room: 0, open: false });
  return e;
}
const begin = (e, name) => { openMenu(e); assert.ok(menuRow(e, name), name); press(e, KEY.KNOB); press(e, KEY.KNOB); e.step(400); assert.ok(box(e), `${name} has its box`); };
const result = (e, name) => { e.step(33000); assert.ok(logged(e).some((line) => line.startsWith(`TESTS_RESULT ${name}`)), `${name} has a result`); assert.ok(box(e)); };

const WAYS = {
  "its result, closed with PUSH": ["Sound path", (e) => { result(e, "Sound path"); return () => press(e, KEY.KNOB); }],
  "its result, closed with BACK": ["Sound path", (e) => { result(e, "Sound path"); return () => press(e, KEY.BACK); }],
  "stopped with BACK": ["Sound path", (e) => { e.step(3000); return () => press(e, KEY.BACK); }],
  "stopped with USB STOP": ["Sound path", (e) => { e.step(3000); return () => press(e, KEY.USB_STOP); }],
  "stopped with SHIFT + BACK": ["Sound path", (e) => { e.step(3000); return () => { shift(e, true); press(e, KEY.BACK); shift(e, false); }; }],
  "the stick is removed, then BACK": ["Stick speed", (e) => { e.step(500); e.player("stick", 1, 0); e.step(2000); return () => press(e, KEY.BACK); }],
  "All mods off, and on again": ["Sound path", (e) => { e.step(3000); return () => { both(e); both(e); }; }],
  "the menu over it, and BACK": ["Sound path", (e) => { e.step(3000); return () => { openMenu(e); e.step(300); for (let i = 0; i < 6 && e.snapshot().menu.open; i += 1) press(e, KEY.BACK); press(e, KEY.BACK); }; }],
  "a question, PUSH for yes": ["Lights", (e) => { e.step(9500); return () => press(e, KEY.KNOB); }],
  "the profile, stopped with BACK": ["Performance profile", (e) => { e.step(5000); return () => press(e, KEY.BACK); }],
};
const MIXERS = {
  "asked for during the test": { during: hold },
  "open before the test": { before: (e) => { hold(e); assert.equal(e.menu.deck3().page, MIXER, "the mixer is there"); } },
  "asked for as the test ends": { ends: hold },
};

for (const [when, mixer] of Object.entries(MIXERS)) test(`Deck 3's mixer ${when}: no way out of a test works Deck 3`, { skip, todo }, async () => {
  const wrong = [];
  for (const [way, [name, ready]] of Object.entries(WAYS)) {
    const e = await deck3(); mixer.before?.(e); const was = JSON.stringify({ ...is(e), ...(/^All mods off/.test(way) && { plays: 0 }) }), changed = () => JSON.stringify(is(e)) !== was;      /* mods off stops an extra deck */
    begin(e, name); e.step(600); mixer.during?.(e);
    const out = ready(e); mixer.ends?.(e, 500); out();
    for (let i = 0; i < 3; i += 1) { e.step(90); press(e, KEY.KNOB); }                              /* a finger that is faster than the screen */
    e.step(400); if (changed()) wrong.push(`${way}: at once, ${was} is ${JSON.stringify(is(e))}`);
    e.step(3500); press(e, KEY.KNOB); e.step(300);                                                   /* and one that comes late */
    if (changed()) wrong.push(`${way}: ${was} is ${JSON.stringify(is(e))}`);
    if (/PUSH/.test(way) && !logged(e).some((line) => /^MENU_PANEL tests box hidden \(no longer wanted\)/.test(line))) wrong.push(`${way}: its box never got the PUSH`);
    assert.ok(e.decks[0].playing, "deck 1 plays on");
  }
  assert.deepEqual(wrong, []);
});
