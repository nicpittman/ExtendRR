/* CDJ View (source/src/mods/cdjview) in Studio: ExtendRR' own module, thread and
 * fb1 ownership on the simulated player. What the picture must look like for a
 * given state is source/tests/cdjview_test.c's job; here it has to appear, move,
 * follow the decks, and make way. Skipped for a version of ExtendRR whose source
 * does not have the module.
 * Copyright (C) 2026 Nic Pittman.
 * GPL-3.0-or-later.
 */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, bundled, hasModule, RELEASE, press, turn, withShift, openMenu, menuRow, menuSet, logged, KEY, OP } from "./fixtures/sim.mjs";
import { createMenu } from "../sim/menu-host.js";
import fs from "node:fs";

const skip = hasModule("cdjview") ? false : "this version of ExtendRR has no cdjview module";

const songInfo = fs.existsSync(new URL("../../source/src/mods/browse/browser_info.c", import.meta.url));      /* INFO is the view's own then: sim-view-info.test.js */

const FULL = { x: 0, y: 0, w: 800, h: 480, alpha: 255 };
/* Parts of the picture (cdjview_draw.c, make_layout): both panes' waveforms, and deck 1's. */
const LANES = { x: 0, y: 72, w: 800, h: 228 };
const HEAD1 = { x: 45, y: 2, w: 347, h: 40 };
const OVER1 = { x: 4, y: 366, w: 324, h: 88 };
const MENU = { x: 200, y: 82, w: 400, h: 316 };            /* menu.c MX, MY, MENU_W, MENU_H */

const config = (cdjview, more = "") => `${RELEASE.replace("view = player", cdjview === "off" ? "view = player" : "view = cdj view").replace(/^cdjview_layout = .*$/m, `cdjview_layout = ${cdjview}`).replace("splash = explode", "splash = off")}\n${more}`;
const start = async (cdjview, more) => { const engine = await boot("", { config: config(cdjview, more) }); engine.step(7500); return engine; };      /* the line that names the keys is gone by then */
const view = (engine) => engine.screenState().overlay;
const where = ({ x, y, w, h, alpha }) => ({ x, y, w, h, alpha });
const shown = (engine) => { const now = view(engine); return Boolean(now) && now.name === "cdjview"; };
/* The pixels of a part of the screen that differ between two pictures. */
const differ = (a, b, { x, y, w, h }) => {
  let n = 0;
  for (let row = y; row < y + h; row += 1) for (let column = x; column < x + w; column += 1) n += a.pixels[row * 800 + column] !== b.pixels[row * 800 + column];
  return n;
};
/* ExtendRR.txt changes while ExtendRR runs: the loader rewrites the file, the core reads it every 250 ms. "#bare" as in boot(): only its lines count. */
const setting = (engine, text) => { engine.menu._write(engine.menu.api.studio_config(), `#bare\n${text}`, engine.menu.api.studio_config_size()); engine.step(600); };
/* a settings file from before there was `view`: it has to go on working */
const live = (cdjview) => `tips = off\nwave = on\nbrowse = on\nmenu = on\nslip = on\njump = on\nsplash = off\ncdjview = ${cdjview}\n`;
const pause = (engine) => { for (const deck of [0, 1]) if (engine.decks[deck].playing) engine.player("play", deck); engine.step(500); };

test("the cdjview module is in menu.wasm exactly when it is in the source", async () => {
  assert.equal((await createMenu(bundled)).modules.includes("cdjview"), !skip);
});

test("CDJ View is off unless asked for, and then leaves no trace", { skip }, async () => {
  const engine = await start("off");
  assert.equal(view(engine), null);
  assert.deepEqual(logged(engine).filter((line) => /cdjview/i.test(line)), ["MODULE cdjview READY"]);
});

for (const mode of ["double", "single", "stacked", "vertical"]) {
  test(`cdjview = ${mode}: it takes the whole screen and moves about 20 times a second`, { skip }, async () => {
    const engine = await start(mode);
    assert.deepEqual(where(view(engine)), FULL);
    assert.equal(view(engine).name, "cdjview");
    let last = view(engine), frames = 0;
    for (let ms = 0; ms < 3000; ms += 15) {
      engine.step(15);
      const now = view(engine);
      if (differ(last, now, LANES)) frames += 1;
      last = now;
    }
    assert.ok(frames >= 55 && frames <= 61, `${frames} pictures in 3 s`);
  });
}

test("a paused deck stands still; a jump and a load show at once", { skip }, async () => {
  const engine = await start("double");
  pause(engine);
  const still = view(engine);
  engine.step(2000);
  assert.equal(differ(still, view(engine), FULL), 0);
  engine.menu.player.setPosition(0, 120000);
  engine.step(75);
  const jumped = view(engine);
  assert.ok(differ(still, jumped, LANES) > 5000, "both panes show deck 1");
  assert.ok(differ(still, jumped, OVER1) > 50, "the position line moved");
  assert.equal(differ(still, jumped, HEAD1), 0);
  engine.load(0, 101);
  engine.step(1000);
  assert.ok(differ(jumped, view(engine), HEAD1) > 200, "another title");
});

test("CDJ View follows the setting live: double, single, stacked, vertical, off", { skip }, async () => {
  const engine = await boot("", { config: live("off") });
  engine.step(1000);
  assert.equal(view(engine), null);
  setting(engine, live("double"));
  assert.ok(shown(engine));
  engine.step(7500); pause(engine);                  /* the line that names the keys is gone by then */
  const double = view(engine);
  setting(engine, live("single"));
  assert.ok(differ(double, view(engine), LANES) > 10000, "another layout");
  const single = view(engine);
  setting(engine, live("stacked"));
  assert.ok(differ(double, view(engine), LANES) > 10000 && differ(single, view(engine), LANES) > 10000, "and a third");
  const stacked = view(engine);
  setting(engine, live("vertical"));
  assert.ok([double, single, stacked].every((other) => differ(other, view(engine), LANES) > 10000), "and a fourth");
  setting(engine, live("double"));
  assert.equal(differ(double, view(engine), FULL), 0, "and back, exactly");
  setting(engine, live("off"));
  assert.equal(view(engine), null);
  assert.ok(logged(engine).includes("CDJVIEW_OFF"), "its memory is given back");
});

test("it makes way for the player's own screens and returns", { skip }, async () => {
  const engine = await start("double");
  for (const [name, open, close] of [
    ["BROWSE", () => press(engine, KEY.BROWSE), () => press(engine, KEY.BROWSE)],
    ["TAG LIST", () => press(engine, KEY.TAG_LIST), () => press(engine, KEY.TAG_LIST)],
    ...(songInfo ? [] : [["INFO", () => press(engine, KEY.INFO), () => press(engine, KEY.BACK)]]),
    ["UTILITY", () => { openMenu(engine); assert.ok(menuRow(engine, "UTILITY")); press(engine, KEY.KNOB); }, () => press(engine, KEY.MENU)],      /* MENU there is the stock one's; that ours comes back: sim-keyrule.test.js */
  ]) {
    open(); engine.step(400);
    assert.equal(engine.screenState().stockScreen, name);
    assert.equal(view(engine), null, `${name}: the stock screen is free`);
    close(); engine.step(400);
    assert.equal(engine.screenState().stockScreen, "play");
    assert.ok(shown(engine), `back after ${name}`);
  }
});

test("the menu opens over it, see-through, while the decks go on; closing leaves nothing behind", { skip }, async () => {
  const engine = await start("double");
  openMenu(engine);
  assert.equal(engine.snapshot().overlay, "menu");
  const open = view(engine);
  assert.deepEqual(where(open), FULL, "one picture: the menu is painted into it");
  engine.step(200);
  assert.ok(differ(open, view(engine), { ...LANES, w: MENU.x }) > 1000, "deck 1 still scrolls beside the menu");
  pause(engine);
  engine.step(200);
  const under = view(engine);
  press(engine, KEY.BACK);
  engine.step(100);
  assert.equal(engine.snapshot().overlay, "cdjview");
  const clean = view(engine);
  assert.ok(differ(under, clean, MENU) > 20000);
  assert.equal(differ(under, clean, FULL), differ(under, clean, MENU), "nothing outside the menu's rectangle changed");
  openMenu(engine); press(engine, KEY.BACK); engine.step(100);
  assert.equal(differ(clean, view(engine), FULL), 0);
});

test("a readout is said in its bottom line, and the ExtendRR browser takes the plane while it is open", { skip }, async () => {
  const engine = await start("double", "browser = mods\n");
  pause(engine);
  const clean = view(engine);
  for (let page = 0; page < 3; page += 1) press(engine, KEY.BEAT_JUMP, 1);
  engine.step(60);
  assert.equal(engine.snapshot().overlay, "cdjview", "no box over the picture");
  assert.ok(differ(clean, view(engine), { x: 0, y: 455, w: 800, h: 25 }) > 300);
  engine.step(1700);
  assert.equal(differ(clean, view(engine), FULL), 0);
  press(engine, KEY.BROWSE);
  engine.step(100);
  assert.deepEqual(where(view(engine)), { x: 0, y: 0, w: 800, h: 310, alpha: 255 }, "over the stock deck strip, as without CDJ View");
  engine.step(1000);
  press(engine, KEY.BACK);
  engine.step(400);
  assert.equal(differ(clean, view(engine), FULL), 0);
});

test("Waveform: STOCK is one blue wave here too, 3-BAND brings the colours back, and wave = off starts with it", { skip }, async () => {
  const engine = await start("double"); pause(engine);
  for (const deck of [0, 1]) engine.menu.player.setPosition(deck, 60000);
  engine.step(600); const colour = view(engine), empty = { ...colour, pixels: new Uint16Array(colour.pixels.length) };
  assert.ok(differ(colour, empty, LANES) > 20000);
  openMenu(engine); assert.equal(menuSet(engine, "Waveform", -4), "STOCK"); press(engine, KEY.MENU); engine.step(9000);
  const blue = view(engine), amber = (v) => v.pixels.reduce((n, p) => n + (p >> 11 > 20 && (p & 31) < 14 && (p >> 5 & 63) > 30 && (p >> 5 & 63) < 48), 0);
  assert.ok(differ(colour, blue, LANES) > 5000 && amber(blue) < amber(colour) / 4, "STOCK: blue in place of the three colours");
  withShift(engine, () => press(engine, KEY.BACK)); engine.step(6000); assert.equal(view(engine), null);
  withShift(engine, () => press(engine, KEY.BROWSE)); engine.step(9000);
  assert.equal(differ(blue, view(engine), FULL), 0, "switched on again while the player is on STOCK: read again, still blue");
  openMenu(engine); assert.equal(menuSet(engine, "Waveform", 1), "3-BAND"); press(engine, KEY.MENU); engine.step(9000);
  assert.equal(differ(colour, view(engine), FULL), 0, "3-BAND again: the picture from before");
  const off = await boot("", { config: config("double").replace(/^wave = on$/m, "wave = off") }); off.step(7500); pause(off);
  for (const deck of [0, 1]) off.menu.player.setPosition(deck, 60000);
  off.step(600); assert.ok(shown(off)); assert.equal(differ(blue, view(off), LANES), 0, "wave = off: the blue ones");
});

test("both decks empty: the PLAY screen is still up, so it shows two empty screens", { skip }, async () => {
  const engine = await start("double");
  assert.ok(shown(engine));
  for (const deck of [0, 1]) { engine.menu.loadDeck(deck, null); engine.menu.loadWave(deck, null); }
  for (const deck of engine.decks) { deck.track = null; deck.playing = false; deck.analysis = null; }
  engine.step(1000);
  const empty = view(engine);
  assert.ok(shown(engine));
  engine.step(1000);
  assert.equal(differ(empty, view(engine), FULL), 0);
});

test("what the deck has set shows: hot cues, a loop, quantize, sync and the tempo range", { skip }, async () => {
  const engine = await start("double");
  pause(engine);
  const deck = engine.decks[0];
  const changed = (part, change) => { const was = view(engine); change(); engine.step(200); return differ(was, view(engine), part); };
  const TEMPO1 = { x: 156, y: 304, w: 108, h: 58 }, BPM1 = { x: 270, y: 304, w: 122, h: 58 }, LAMPS1 = { x: 330, y: 366, w: 62, h: 24 };
  assert.ok(changed(OVER1, () => { deck.hotCues[0] = 60000; deck.hotCues[3] = 120000; }) > 300, "A and D over the overview");
  assert.ok(changed(HEAD1, () => { deck.loop = { inMs: deck.positionMs - 500, outMs: deck.positionMs + 1500, active: true, beats: 4 }; }) > 200, "LOOP 4");
  assert.ok(changed(LAMPS1, () => { deck.quantize = !deck.quantize; }) > 50, "Q");
  assert.equal(changed(BPM1, () => { deck.sync = !deck.sync; }), 0, "deck 1 is the master: it says MASTER, whatever its SYNC is");
  assert.ok(changed({ x: 400, y: 304, w: 400, h: 58 }, () => { engine.decks[1].sync = !engine.decks[1].sync; }) > 100, "SYNC of deck 2");
  assert.ok(changed(TEMPO1, () => { deck.range = 3; }) > 50, "WIDE");
});

test("single: one deck across the screen, and DECK 1/2 swaps it", { skip }, async () => {
  const engine = await start("single");
  pause(engine);
  const one = view(engine);
  engine.player("deck-select"); engine.step(600);
  const two = view(engine);
  assert.ok(differ(one, two, HEAD1) > 100 && differ(one, two, LANES) > 10000, "deck 2 has the screen");
  engine.player("deck-select"); engine.step(600);
  assert.equal(differ(one, view(engine), FULL), 0, "and deck 1 again, the same picture");
  engine.load(1, engine.decks[0].track.id); engine.step(600);
  assert.equal(engine.screenState().activeDeck, 1, "a load on deck 2 brings deck 2 up");
  assert.ok(differ(one, view(engine), LANES) > 10000);
});

test("each extra can be switched on, in every layout, and is gone again exactly", { skip }, async () => {
  const engine = await boot("", { config: live("double") });
  engine.step(7500); pause(engine);
  for (const layout of ["double", "single", "stacked", "vertical"]) {
    const both = layout === "stacked" || layout === "vertical";
    setting(engine, live(layout));
    const whole = view(engine);
    for (const [part, least] of [["cdjview_other = on", both ? 0 : 5000], ["cdjview_phrase = on", both ? 0 : 2000], ["cdjview_bars = on", 50], ["cdjview_bars = beats", 20], ["cdjview_zoom = near", 5000], ["cdjview_zoom = far", 5000], ["cdjview_zoom = 1 bar", 5000], ["cdjview_zoom = 64 bars", 5000], ["cdjview_zoom = whole song", 5000]]) {      /* stacked and vertical: both waveforms are there anyway, and phrases only colour the overview of a track that has them */
      setting(engine, `${live(layout)}${part}\n`);
      assert.ok(differ(whole, view(engine), FULL) >= least, `${layout}, ${part}`);
      if (part === "cdjview_bars = beats") { const beats = view(engine); setting(engine, `${live(layout)}cdjview_bars = on\n`); assert.ok(differ(beats, view(engine), FULL) >= 20, `${layout}: 4 8 16 32 are not the bar numbers`); }
      setting(engine, live(layout));
      assert.equal(differ(whole, view(engine), FULL), 0, `${layout}, ${part}: and back`);
    }
  }
});

const STEPS = ["1 bar", "2 bars", "4 bars", "8 bars", "16 bars", "32 bars", "64 bars", "whole song"];
test("the knob zooms CDJ View from 1 bar to the whole song, stops at both ends, and the setting follows", { skip }, async () => {
  for (const [layout, own] of [["double", 2], ["stacked", 3], ["single", 3], ["vertical", 2]]) {
    const engine = await start(layout);
    pause(engine);
    const normal = view(engine), zoom = engine.zoom, seen = [];
    const step = (way) => { turn(engine, way); engine.step(2500); return view(engine); };      /* until the readout is gone again */
    for (let i = own - 1; i >= 0; i -= 1) {
      seen[i] = step(1);
      assert.ok(logged(engine).some((line) => line.startsWith(`SETTING cdjview_zoom = ${STEPS[i]}`)), `${layout}: ${STEPS[i]}`);
    }
    assert.equal(differ(seen[0], step(1), FULL), 0, `${layout}: no closer than that`);
    for (let i = 1; i < STEPS.length; i += 1) {
      const now = step(-1);
      assert.ok(logged(engine).some((line) => line.startsWith(`SETTING cdjview_zoom = ${STEPS[i]}`)), `${layout}: ${STEPS[i]}`);
      if (i < own) assert.equal(differ(seen[i], now, FULL), 0, `${layout}: ${STEPS[i]} is the same picture as before`);
      if (i === own) assert.equal(differ(normal, now, FULL), 0, `${layout}: that is what it shows by itself`);
      assert.ok(i === own || differ(normal, now, FULL) > 3000, `${layout}: ${STEPS[i]} is another picture`);
      seen[i] = now;
    }
    assert.equal(differ(seen[STEPS.length - 1], step(-1), FULL), 0, `${layout}: there is no more than the whole song`);
    assert.equal(engine.zoom, zoom, "the player's own zoom is where it was");
  }
});
test("words of an older ExtendRR.txt keep working and are written in full", { skip }, async () => {
  for (const [layout, word, full] of [["stacked", "near", "4 bars"], ["stacked", "far", "16 bars"], ["double", "near", "2 bars"], ["vertical", "far", "8 bars"], ["single", "32", "32 bars"], ["stacked", "song", "whole song"], ["stacked", "closest", "normal"]]) {
    const engine = await boot("", { config: `${live(layout)}cdjview_zoom = ${word}\n` });
    engine.step(1500);
    assert.ok(logged(engine).some((line) => line.startsWith(`SETTING cdjview_zoom = ${full}`)), `${layout} ${word}`);
  }
});

test("TIME MODE and the memory cues of Studio's decks are in the view, as on the player's own screen", { skip }, async () => {
  const engine = await start("stacked");
  pause(engine); engine.step(7000);
  const red = (picture) => { let n = 0; for (let y = 44; y < 70; y += 1) for (let x = 52; x < 796; x += 1) n += picture.pixels[y * 800 + x] === (31 << 11 | 18 << 5 | 8); return n; };
  const before = structuredClone(view(engine)); assert.ok(red(before) > 12, `memory cues over deck 1's song (${red(before)} points)`);
  engine.player("time-mode"); engine.player("release", 0, "time-mode"); engine.step(3000);
  const after = structuredClone(view(engine));
  assert.ok(differ(before, after, { x: 336, y: 2, w: 148, h: 40 }) > 60 && differ(before, after, { x: 336, y: 414, w: 148, h: 40 }) > 60, "both decks' time is another one");
  assert.equal(differ(before, after, { x: 0, y: 44, w: 800, h: 180 }), 0, "and nothing else");
  engine.player("time-mode"); engine.player("release", 0, "time-mode"); engine.step(3000);
  assert.equal(differ(before, view(engine), FULL), 0, "and back");
  engine.decks[0].memoryCues = []; engine.step(1000); assert.equal(red(view(engine)), 0, "no memory cues, no marks");
});

test("Screenshot: a short soft flash over the view after it is taken, then a sign says where it is", { skip }, async () => {
  const engine = await start("stacked"); pause(engine); engine.step(7000);
  const green = (picture) => { let n = 0; for (let y = 100; y < 140; y += 1) for (let x = 620; x < 780; x += 1) n += picture.pixels[y * 800 + x] >> 5 & 63; return n / 6400; };      /* right of the menu */
  const before = structuredClone(view(engine)), dark = green(before);
  openMenu(engine); assert.ok(menuRow(engine, "Screenshot")); press(engine, KEY.KNOB);
  let lit = 0, most = 0, early = 0;
  for (let i = 0; i < 100; i += 1) { engine.step(20); const shot = engine.seen.some((event) => event.type === "screenshot"), more = green(view(engine)) - dark; if (more > 2) { if (shot) lit += 20; else early += 20; most = Math.max(most, more); } }
  assert.equal(early, 0, "nothing before the picture is taken"); assert.ok(lit >= 100 && lit <= 400, `${lit} ms`); assert.ok(most < 12, `never bright (${most.toFixed(1)} of 63)`);
  const words = engine.menu.texts().map((text) => text.text); assert.ok(words.includes("Saved: ExtendRR_LOG/screenshots/shot-1.png"), words.join(" | "));
  engine.step(7000); assert.equal(differ(before, view(engine), FULL), 0, "and the view is as it was");
});
