/* UP NEXT in the song list (src/mods/browse/upnext.c): SHIFT + TAG TRACK queues the song under the cursor, SHIFT + TAG LIST
 * shows the queue and leads back, a song that was heard leaves it, and BROWSE only closes the list.
 * Skipped without it. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, hasSource, hasModule, logged, press, turn, withShift, source, KEY, RELEASE } from "./fixtures/sim.mjs";

const TAG_TRACK = 0x420b;
const has = hasModule("setlist") && hasSource("upnext.c") && /EV_BTAG/.test(source("mods/menu/menu.c"));
const skip = has ? false : "this version of ExtendRR has no UP NEXT";
const start = async () => {
  const base = RELEASE.replace("splash = explode", "splash = off").replace(/^(cdjview|visualiser|view|browser) = .*$/gm, "");
  const engine = await boot("", { config: `${base}\nbrowser = mods\n` });
  for (const deck of engine.decks) deck.playing = false;
  engine.step(2500);
  return engine;
};
const shifted = (engine, id) => { withShift(engine, () => press(engine, id)); engine.step(300); };
const last = (engine, start) => logged(engine).filter((line) => line.startsWith(start)).at(-1) ?? "";
const count = (engine, start) => logged(engine).filter((line) => line.startsWith(start)).length;

test("queue two songs, look at them, take one out", { skip }, async () => {
  const engine = await start();
  press(engine, KEY.BROWSE); engine.step(300); press(engine, KEY.KNOB); engine.step(200); press(engine, KEY.KNOB); engine.step(300);
  const first = last(engine, "BRW_VIEW").match(/cur=0 '(.*)'/)[1];
  shifted(engine, TAG_TRACK); assert.match(last(engine, "UPNEXT"), /added: 1 in the queue/);
  turn(engine, 1); engine.step(100); shifted(engine, TAG_TRACK); assert.match(last(engine, "UPNEXT"), /added: 2 in the queue/);
  press(engine, TAG_TRACK); engine.step(300); assert.match(last(engine, "UPNEXT"), /taken out: 1 in the queue/, "alone it does the same"); press(engine, TAG_TRACK); engine.step(300); assert.match(last(engine, "UPNEXT"), /added: 2 in the queue/);
  shifted(engine, KEY.TAG_LIST); assert.ok(last(engine, "BRW_VIEW").includes(`cat=16 n=2 cur=0 '${first}'`), last(engine, "BRW_VIEW"));
  shifted(engine, TAG_TRACK); assert.match(last(engine, "UPNEXT"), /taken out: 1 in the queue/);
  shifted(engine, KEY.TAG_LIST); assert.match(last(engine, "BRW_VIEW"), /level=3 src=2 cat=0 .* cur=1 /, "once more: back where it was pressed");
  press(engine, KEY.BROWSE); engine.step(300); assert.ok(!engine.screenState().overlay, "BROWSE closes the list");
  assert.equal(count(engine, "BRW_OPEN_KEY"), 1);
});

test("SHIFT + TURN moves the song in it, as in the tag list; PUSH loads it as in every list, and Move this song in its LIST MENU takes it in the hand", { skip }, async () => {
  const engine = await start(); press(engine, KEY.BROWSE); engine.step(300); press(engine, KEY.KNOB); engine.step(200); press(engine, KEY.KNOB); engine.step(300);
  for (let i = 0; i < 3; i += 1) { shifted(engine, TAG_TRACK); turn(engine, 1); engine.step(100); }
  shifted(engine, KEY.TAG_LIST); const titles = () => engine.menu.texts().filter((t) => t.x === 42 && t.y > 50 && t.y < 150 && t.h === 16).sort((a, b) => a.y - b.y).map((t) => t.text), [a, b, c] = titles(); assert.ok(a && b && c && new Set([a, b, c]).size === 3);
  const step = (by) => { withShift(engine, () => turn(engine, by)); engine.step(300); }, cur = () => last(engine, "BRW_VIEW").match(/cur=(\d+) /)[1];
  step(1); assert.deepEqual([titles(), cur()], [[b, a, c], "1"], "one place down, and the cursor goes with it"); step(1); assert.deepEqual([titles(), cur()], [[b, c, a], "2"]); step(1); assert.deepEqual(titles(), [b, c, a], "no further than the end");
  step(-1); assert.deepEqual([titles(), cur()], [[b, a, c], "1"], "and up");
  engine.decks[0].playing = false; engine.decks[1].playing = true; const before = count(engine, "BRW_LOAD"); press(engine, KEY.KNOB); engine.step(600); assert.equal(count(engine, "BRW_LOAD"), before, "3 decks: PUSH asks first"); press(engine, KEY.KNOB); engine.step(600); assert.match(last(engine, "BRW_LOAD deck="), /^BRW_LOAD deck=1 /); assert.ok(count(engine, "BRW_LOAD") > before, "PUSH loads it on the deck that is free"); assert.deepEqual(titles(), [b, a, c], "and moves nothing");
  press(engine, KEY.MENU); engine.step(300); for (let i = 0; i < 20 && !engine.menu.texts().some((t) => t.text === "Move this song"); i += 1) { turn(engine, 1); engine.step(60); }        /* it comes into view at the foot, under the cursor */
  press(engine, KEY.KNOB); engine.step(200); turn(engine, 1); engine.step(200); press(engine, KEY.KNOB); engine.step(300); assert.deepEqual(titles(), [b, c, a], "Move this song: TURN, PUSH");
});

test("a song that was heard leaves the queue, a loaded one does not", { skip }, async () => {
  const engine = await start(), deck = engine.decks[0];
  press(engine, KEY.BROWSE); engine.step(300); press(engine, KEY.KNOB); engine.step(200); press(engine, KEY.KNOB); engine.step(300);
  turn(engine, 3); engine.step(100); shifted(engine, TAG_TRACK); turn(engine, 1); engine.step(100); shifted(engine, TAG_TRACK);
  shifted(engine, KEY.TAG_LIST); press(engine, KEY.LOAD, 1); engine.step(3000); assert.match(last(engine, "BRW_VIEW"), /cat=16 n=2 /, "loaded: it keeps its place");
  deck.playing = true; for (let i = 0; i < 25; i += 1) { if (deck.positionMs > 60000) deck.positionMs = 1000; engine.step(1000); }
  assert.match(last(engine, "UPNEXT"), /1 played: 1 left in the queue/); assert.match(last(engine, "BRW_VIEW"), /cat=16 n=1 /);
});
