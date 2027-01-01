/* Autoplay (Radio and Automix) in Studio: the player's own setting, and our song list goes on when a song ends. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, press, openMenu, menuRow, logged, RELEASE, KEY } from "./fixtures/sim.mjs";

const start = async () => {
  const engine = await boot("", { config: RELEASE.replace("splash = explode", "splash = off").replace("browser = stock", "browser = mods") });
  engine.step(1500);
  return engine;
};
const flip = (engine) => { openMenu(engine); menuRow(engine, "Autoplay"); press(engine, KEY.KNOB); engine.step(300); press(engine, KEY.BACK); press(engine, KEY.BACK); press(engine, KEY.BACK); engine.step(300); };
const loadFromList = (engine) => {             /* deck 1: the first song of all songs on the stick */
  engine.decks[0].playing = false; engine.step(100);
  press(engine, KEY.BROWSE); press(engine, KEY.KNOB); press(engine, KEY.KNOB); press(engine, KEY.LOAD, 1); engine.step(1000);
};
const toTheEnd = (engine) => { const deck = engine.decks[0]; deck.playing = true; deck.positionMs = deck.track.seconds * 1000 - 200; engine.step(1200); };

test("the row's switch is green while it is ON, also when the menu is opened again", async () => {
  const engine = await start();
  const green = () => {                        /* the switch of its own row: on this page AUTO CUE stands beside it, and goes off with it */
    openMenu(engine); menuRow(engine, "Autoplay"); engine.step(300);
    const o = engine.screenState().overlay, top = engine.menu.texts().find(({ text, x }) => text === "Autoplay" && x < 100).y - 4; let n = 0;
    for (let y = top; y < top + 22; y += 1) for (let x = 300; x < 400; x += 1) { const v = o.pixels[y * o.w + x]; if ((v >> 5 & 63) > 45 && v >> 11 < 15) n += 1; }
    press(engine, KEY.BACK); press(engine, KEY.BACK); press(engine, KEY.BACK); engine.step(100);
    return n;
  };
  const others = green();                       /* OFF: nothing green in its row */
  flip(engine); assert.ok(green() > others + 100, "ON");
  flip(engine); assert.equal(green(), others, "OFF again");
});

test("ON takes AUTO CUE away, OFF brings it back; if it was off before, it stays off", async () => {
  const engine = await start();
  assert.equal(engine.autoCue, true, "Studio's player starts with it");
  flip(engine); assert.equal(engine.autoCue, false);
  flip(engine); assert.equal(engine.autoCue, true);
  assert.ok(logged(engine).some((line) => /AUTOPLAY_ACUE deck 1 and 2: on again/.test(line)));
  engine._longPress("time-mode", 0); engine.step(100);
  flip(engine); flip(engine); assert.equal(engine.autoCue, false);
});

test("ON: the next song of our list is loaded when one ends, and plays; OFF: the deck stays at its end", async () => {
  const engine = await start(), deck = () => engine.decks[0];
  loadFromList(engine);
  const first = deck().track.id;
  toTheEnd(engine);
  assert.deepEqual([deck().track.id, deck().playing], [first, false], "off, as the player comes");
  flip(engine);
  assert.ok(logged(engine).some((line) => /AUTOPLAY_SET ON in the MODS menu: the player's setting is now ON/.test(line)));
  toTheEnd(engine);
  const second = deck().track.id;
  assert.notEqual(second, first); assert.equal(deck().playing, true, "it starts by itself");
  assert.ok(logged(engine).some((line) => /AUTOPLAY deck 1: song 2 of \d+ of our list is loaded/.test(line)));
  toTheEnd(engine);
  assert.ok(![first, second].includes(deck().track.id), "and the one after that");
  flip(engine);
  const last = deck().track.id;
  toTheEnd(engine);
  assert.deepEqual([deck().track.id, deck().playing], [last, false], "off again: it stops there");
});
