/* The DJ's own playlists (source/src/mods/browse/mine.c, mine_page.c), with the keys as a DJ presses them, on Studio's sample sticks. What is
 * on the stick afterwards: source/tests/host_mine_test.c. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, hasSource, logged, press, turn, KEY, SHIPPED } from "./fixtures/sim.mjs";

const skip = hasSource("mine_page.c") ? false : "this version has no playlists of one's own";
const start = async () => {
  const engine = await boot("", { config: SHIPPED.replace("splash = explode", "splash = off"), asIs: true });
  for (const deck of engine.decks) deck.playing = false;
  engine.step(3500); return engine;
};
const push = (engine, id = KEY.KNOB) => { press(engine, id); engine.step(300); };
const slow = (engine, d) => { engine.step(400); turn(engine, d); engine.step(60); };
const at = (engine) => { const line = logged(engine).filter((text) => text.startsWith("BRW_VIEW")).at(-1) ?? ""; const m = line.match(/level=(\d+) src=(\d+) cat=(\d+) n=(\d+) cur=(\d+) '(.*)'/); assert.ok(m, line); return { level: +m[1], cat: +m[3], n: +m[4], name: m[6] }; };
const MY = 18;
/* below "Make a playlist of it" stand eight rows; then the first ready name */
const make = (engine) => { push(engine, KEY.MENU); for (let i = 0; i < 33; i += 1) turn(engine, i < 24 ? 1 : -1); push(engine); push(engine); };

test("a playlist becomes one of one's own with MENU, and it is on the first page", { skip }, async () => {
  const engine = await start(); push(engine, KEY.BROWSE); push(engine); slow(engine, 1); push(engine); push(engine);
  const list = at(engine); assert.equal(list.level, 3); assert.ok(list.n > 3);
  make(engine); assert.ok(logged(engine).some((line) => line.includes("PLAYLISTS 'PLAYLIST 1' made")), "the first name");
  assert.deepEqual(at(engine), list, "the list stays in view");
  for (let i = 0; i < 6 && at(engine).level > 0; i += 1) push(engine, KEY.BACK);
  for (let i = 0; i < 4; i += 1) slow(engine, -1);      /* over the map, the best matches and the songs with stems */
  push(engine); assert.equal(at(engine).cat, MY); assert.equal(at(engine).level, 2); assert.equal(at(engine).name, "PLAYLIST 1");
  push(engine); assert.equal(at(engine).level, 3); assert.equal(at(engine).n, list.n, "all its songs"); assert.equal(at(engine).name, list.name);
  push(engine, KEY.BACK); push(engine, KEY.BACK); assert.equal(at(engine).level, 0); assert.equal(at(engine).name, "MY PLAYLISTS", "BACK leads back");
});

test("TAG TRACK, TAG LIST and the first page are as before without one", { skip }, async () => {
  const engine = await start(); push(engine, KEY.BROWSE); assert.equal(at(engine).name, "USB1"); const rows = at(engine).n;
  push(engine); slow(engine, 1); push(engine); push(engine); press(engine, KEY.TAG_TRACK); engine.step(600); press(engine, KEY.TAG_LIST); engine.step(800);
  assert.equal(at(engine).cat, 17); assert.equal(at(engine).n, 1); push(engine, KEY.BACK);
  for (let i = 0; i < 6 && at(engine).level > 0; i += 1) push(engine, KEY.BACK);
  assert.equal(at(engine).n, rows); assert.ok(!logged(engine).some((line) => line.startsWith("PLAYLISTS")));
});
