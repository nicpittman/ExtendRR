/* Search in the list that is open, the filters on top of it, favourite playlists and the opening page (source/src/mods/browse: browser_here.c,
 * browser_chips.c, favs.c, browser_home.c), with the keys as a DJ presses them, on Studio's sample sticks. What is counted there:
 * source/tests/host_songlist2_test.c. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, hasSource, logged, press, turn, KEY, OP, RELEASE } from "./fixtures/sim.mjs";

const skip = hasSource("browser_home.c") ? false : "this version has no opening page";
const start = async () => {
  const base = RELEASE.replace("splash = explode", "splash = off").replace(/^(cdjview|visualiser|view|browser) = .*$/gm, "");
  const engine = await boot("", { config: `${base}\nbrowser = mods\n` });
  engine.step(3500);
  return engine;
};
const TRACKMARK = 0x0409;
/* the list as it was made last: a turn of the knob alone does not make one */
const view = (engine) => logged(engine).filter((line) => line.startsWith("BRW_VIEW")).at(-1) ?? "";
const push = (engine, id = KEY.KNOB) => { press(engine, id); engine.step(300); };
const slow = (engine, d) => { engine.step(400); turn(engine, d); engine.step(60); };
const hold = (engine, id, ms = 600) => { engine.key(id, 0, OP.DOWN); engine.step(ms); engine.key(id, 0, OP.UP); engine.step(100); };
const at = (engine) => { const m = view(engine).match(/level=(\d+) src=(\d+) cat=(\d+) n=(\d+) cur=(\d+) '(.*)'/); assert.ok(m, view(engine)); return { level: +m[1], src: +m[2], cat: +m[3], n: +m[4], cur: +m[5], name: m[6] }; };
/* the first playlist of USB1 */
const playlist = (engine) => {
  push(engine, KEY.BROWSE); push(engine); slow(engine, 1); push(engine); push(engine);
  assert.equal(at(engine).level, 3); assert.equal(at(engine).cat, 1); return at(engine);
};

test("BROWSE opens on USB1 as ever; above it SONG MAP, then BEST MATCHES, and BACK leads back to the page", { skip }, async () => {
  const engine = await start(); push(engine, KEY.BROWSE);
  assert.equal(at(engine).name, "USB1"); assert.equal(at(engine).level, 0);
  slow(engine, -1); slow(engine, -1); push(engine); assert.equal(at(engine).cat, 3, view(engine)); push(engine, KEY.BACK); assert.equal(at(engine).level, 0); assert.equal(at(engine).name, "BEST MATCHES");
  slow(engine, 1); slow(engine, 1); push(engine); assert.equal(at(engine).level, 1, "PUSH on USB1: what it has"); assert.equal(at(engine).src, 2);
});

test("HOLD BROWSE in a playlist searches there; BROWSE tapped closes the list", { skip }, async () => {
  const engine = await start(); const list = playlist(engine);
  hold(engine, KEY.BROWSE); assert.equal(at(engine).cat, 5); push(engine); engine.step(200);
  const found = at(engine); assert.ok(found.level === 3 && found.n >= 1 && found.n <= list.n + 1, `${found.n} of ${list.n}, and the row for all of the stick`);
  for (let i = 0; i < 6 && at(engine).cat === 5; i += 1) push(engine, KEY.BACK);
  assert.deepEqual(at(engine), list, "BACK: the playlist, on the same song");
  push(engine, KEY.BROWSE); assert.ok(!engine.screenState().overlay, "closed");
});

test("HOLD TRACK MARK, PUSH: a filter; BACK takes it off, and nothing else", { skip }, async () => {
  const engine = await start(); push(engine, KEY.BROWSE); push(engine); push(engine); const list = at(engine); assert.equal(list.level, 3);
  hold(engine, TRACKMARK); engine.step(200); push(engine); const cut = at(engine); assert.ok(cut.cat === list.cat && cut.n < list.n, `${cut.n} of ${list.n} songs fit the key`);
  push(engine, KEY.BACK); push(engine, KEY.BACK); assert.equal(at(engine).n, list.n, "all songs"); assert.equal(at(engine).level, 3);
  push(engine, KEY.BACK); assert.equal(at(engine).level, 1, "then what the stick has");
});

test("Favourite in the LIST MENU: the playlist is on the opening page, and opens from there", { skip }, async () => {
  const engine = await start(); const list = playlist(engine);
  push(engine, KEY.MENU); for (let i = 0; i < 30; i += 1) turn(engine, 1); for (let i = 0; i < 4; i += 1) slow(engine, -1); push(engine);      /* below it, with the stock tag list: Search in this list, Filters, Main menu, Song map */
  hold(engine, KEY.BACK); assert.equal(at(engine).level, 0); assert.equal(at(engine).name, "USB1"); assert.equal(at(engine).cur, 4, "below the favourite, SONGS WITH STEMS, BEST MATCHES and SONG MAP");
  for (let i = 0; i < 4; i += 1) slow(engine, -1); push(engine); assert.equal(at(engine).level, 3); assert.equal(at(engine).n, list.n);
  push(engine, KEY.BACK); assert.equal(at(engine).level, 0, "one BACK: the page");
});
