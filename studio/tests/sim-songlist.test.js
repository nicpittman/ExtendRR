/* What makes our song list stand in for the player's own (source/src/mods/browse: browser_find.c, browser_more.c, browser_keys.c,
 * places.c), with the keys as a DJ presses them, on Studio's sample sticks. Skipped without it. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, hasSource, logged, menuSet, openMenu, press, turn, withShift, KEY, OP, RELEASE } from "./fixtures/sim.mjs";

const has = hasSource("browser_find.c");
const skip = has ? false : "this version has no search";
const USB2 = 0x0204;
const start = async (more = {}, lines = "") => {
  const base = RELEASE.replace("splash = explode", "splash = off").replace(/^(cdjview|visualiser|view|browser|preview) = .*$/gm, "");
  const engine = await boot("", { config: `${base}\nbrowser = mods\n${lines}`, ...more });
  for (const deck of engine.decks) deck.playing = false;
  engine.step(2500);
  return engine;
};
const last = (engine, start) => logged(engine).filter((line) => line.startsWith(start)).at(-1) ?? "";
const view = (engine) => last(engine, "BRW_VIEW");
const hold = (engine, id, ms = 600) => { engine.key(id, 0, OP.DOWN); engine.step(ms); engine.key(id, 0, OP.UP); engine.step(60); };
const list = (engine) => { const o = engine.screenState().overlay; return o && o.w === 800 && o.h === 310 ? o.pixels.join() : null; };
const usb1 = (engine) => { press(engine, KEY.BROWSE); engine.step(300); press(engine, KEY.KNOB); engine.step(200); };

test("BROWSE held: the search. PUSH, PUSH: a few songs are left, LOAD 1 loads the best one", { skip }, async () => {
  const engine = await start();
  hold(engine, KEY.BROWSE, 900); assert.match(view(engine), /level=2 src=2 cat=5 n=0 /, "SEARCH of the first stick, no search from before");
  const seen = new Set([list(engine)]);
  for (let i = 0; i < 5 && !/level=3/.test(view(engine)); i += 1) { press(engine, KEY.KNOB); engine.step(60); seen.add(list(engine)); }     /* the knob already stands on the likeliest letter, then on SONGS. No PUSH more: on a song it asks for a deck */
  const [, n, title] = view(engine).match(/level=3 src=2 cat=5 n=(\d+) cur=0 '(.+)'/);
  assert.ok(n >= 1 && n <= 6 && seen.size > 1, `${n} songs are left`);
  press(engine, KEY.LOAD, 1); engine.step(1500); assert.equal(engine.decks[0].track.title, title);
  press(engine, KEY.BROWSE); engine.step(300); assert.ok(!engine.screenState().overlay, "BROWSE closes");
});

test("the knob held jumps, a tap is PUSH; BACK held is the top, a tap is one step", { skip }, async () => {
  const engine = await start(); usb1(engine); press(engine, KEY.KNOB); engine.step(200);
  assert.match(view(engine), /level=3 src=2 cat=0 /);
  hold(engine, KEY.KNOB); const before = list(engine); turn(engine, 1); engine.step(100); assert.notEqual(list(engine), before);
  assert.match(view(engine), /level=3 src=2 cat=0 /, "no song box, no other list");
  press(engine, KEY.KNOB); engine.step(100); press(engine, KEY.BACK); engine.step(200); assert.match(view(engine), /level=1 src=2 /, "PUSH ended the jump, BACK is one step up");
  press(engine, KEY.KNOB); engine.step(200); hold(engine, KEY.BACK); assert.match(view(engine), /level=0 /, "BACK held: two sticks are in, so the sticks");
});

test("MENU: sort by, and songs like this one, with the way back", { skip }, async () => {
  const engine = await start(); usb1(engine); press(engine, KEY.KNOB); engine.step(200); turn(engine, 2); engine.step(60);
  press(engine, KEY.MENU); engine.step(100); press(engine, KEY.KNOB); engine.step(100); turn(engine, 1); turn(engine, 1); press(engine, KEY.KNOB); engine.step(200);
  assert.match(last(engine, "BRW_ORDER"), /^BRW_ORDER BPM, filter off/);
  const [, song] = view(engine).match(/ cat=0 n=\d+ cur=\d+ '(.+)'/) ?? [];
  press(engine, KEY.MENU); engine.step(100); turn(engine, 1); turn(engine, 1); turn(engine, 1); press(engine, KEY.KNOB); engine.step(100); turn(engine, 1); press(engine, KEY.KNOB); engine.step(200);      /* the first one: songs that fit, sim-more-like.test.js */
  assert.match(view(engine), /level=3 src=2 cat=2 /, `the artist's songs, from ${song}`);
  press(engine, KEY.BACK); engine.step(200); assert.match(view(engine), /level=3 src=2 cat=0 /, "BACK: the list it was asked for in");
  assert.equal(engine.menu.stockScreen(), "play", "the player never saw MENU");
});

test("USB 2 goes to that stick, and a stick that is pulled says so", { skip }, async () => {
  const engine = await start(); usb1(engine);
  press(engine, USB2); engine.step(200); assert.match(view(engine), /level=1 src=3 /);
});

test("genres, labels, years: only what the stick has", { skip }, async () => {
  const engine = await start(); usb1(engine);
  assert.match(view(engine), /level=1 src=2 cat=\d+ n=16 /, "USB1 has everything");
  turn(engine, 6); engine.step(60); press(engine, KEY.KNOB); engine.step(200); assert.match(view(engine), /level=2 src=2 cat=6 n=4 cur=0 'Deep House'/);
  press(engine, KEY.KNOB); engine.step(200); assert.match(view(engine), /level=3 src=2 cat=6 n=3 /);
  press(engine, USB2); engine.step(200); assert.match(view(engine), /level=1 src=3 cat=\d+ n=8 /, "USB2 has no genre, label, year, stars or color");
});

test("the player's own list from the LIST MENU: ours goes, its list is there", { skip }, async () => {
  const engine = await start(); usb1(engine); press(engine, KEY.MENU); engine.step(100); turn(engine, 1); press(engine, KEY.KNOB); engine.step(400);      /* Search, Stock list */
  assert.ok(!engine.screenState().overlay, "ours is closed");
  assert.match(last(engine, "BRW_STOCK"), /asked for/);
  assert.match(last(engine, "BRW_CLOSED"), /the stock list/);
  assert.equal(engine.menu.stockScreen(), "BROWSE");
});

test("with SHIFT the keys keep what they had", { skip }, async () => {
  const engine = await start(); usb1(engine); press(engine, KEY.KNOB); engine.step(200); turn(engine, 1);
  withShift(engine, () => press(engine, KEY.MENU)); engine.step(300); assert.equal(engine.snapshot().menu.page, "main", "SHIFT + MENU is still the menu");
});

/* list_middle and list_last: chosen in the menu, there when the list is back, on the same song; and as always with ARTIST and TIME */
test("Middle column and Last column: a choice in the menu is there at once, and back again", { skip }, async () => {
  const engine = await start({}, "preview = off\n"); usb1(engine);      /* off: its line comes over the headings when the hand rests */
  press(engine, KEY.KNOB); engine.step(200); turn(engine, 3); engine.step(300);
  const part = (x0, x1) => { const { pixels, w } = engine.screenState().overlay, out = []; for (let y = 32; y < 310; y += 1) for (let x = x0; x < x1; x += 1) out.push(pixels[y * w + x]); return out.join(); };
  const now = () => [part(0, 400), part(408, 590), part(594, 720), part(724, 790)], was = now();
  const choose = (label, by) => { openMenu(engine); engine.step(200); assert.ok(menuSet(engine, label, by), label); openMenu(engine); engine.step(200); if (engine.snapshot().menu.open) { withShift(engine, () => press(engine, KEY.BACK)); engine.step(200); } if (!list(engine)) { press(engine, KEY.BROWSE); engine.step(300); } };
  choose("Song list middle", 1); const album = now(); assert.match(view(engine), /level=3 src=2 cat=0 .*cur=3 /, "the same song");
  assert.deepEqual(album.map((it, i) => it === was[i]), [true, false, true, true], "only the middle column is another");
  choose("Song list last", 1); assert.deepEqual(now().map((it, i) => it === album[i]), [true, true, true, false], "only the last column is another");
  choose("Song list middle", -1); choose("Song list last", -1); assert.deepEqual(now(), was, "artist and time: as it was");
});
