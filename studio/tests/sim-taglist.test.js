/* TAG LIST in the song list (src/mods/browse/taglist_page.c), as shipped: TAG TRACK tags, held it queues; TAG LIST shows the list, held UP
 * NEXT; on the decks TAG TRACK tags the loaded song. Studio has no stick to save it on (source/tests/host_taglist_test.c has all of that).
 * TAGLIST_PICS=<folder>: the pictures, as raw RGB565 with their size in the name. */
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import { boot, logged, press, turn, withShift, KEY, SHIPPED } from "./fixtures/sim.mjs";

const start = async (more = "") => {
  const engine = await boot("", { config: `${SHIPPED.replace("splash = explode", "splash = off")}\n${more}`, asIs: true });
  for (const deck of engine.decks) deck.playing = false;
  engine.step(3000);
  return engine;
};
const last = (engine, begin) => logged(engine).filter((line) => line.startsWith(begin)).at(-1) ?? "";
const count = (engine, begin) => logged(engine).filter((line) => line.startsWith(begin)).length;
const tap = (engine, id) => { press(engine, id); engine.step(300); };
const hold = (engine, id, ms = 900) => { press(engine, id, 0, ms); engine.step(300); };
const songs = (engine) => { tap(engine, KEY.BROWSE); tap(engine, KEY.KNOB); tap(engine, KEY.KNOB); };
const picture = (engine, name) => {
  const o = engine.screenState().overlay;
  if (process.env.TAGLIST_PICS && o) fs.writeFileSync(`${process.env.TAGLIST_PICS}/${name}-${o.w}x${o.h}.raw`, Buffer.from(o.pixels.buffer, o.pixels.byteOffset, o.pixels.byteLength));
};

test("TAG TRACK tags, TAG LIST shows the list, both held are UP NEXT", async () => {
  const engine = await start(); songs(engine);
  const first = last(engine, "BRW_VIEW").match(/cur=0 '(.*)'/)[1];
  tap(engine, KEY.TAG_TRACK); assert.match(last(engine, "TAGLIST"), /added: 1 songs/); assert.equal(count(engine, "UPNEXT added"), 0); picture(engine, "tagged");
  turn(engine, 1); tap(engine, KEY.TAG_TRACK); assert.match(last(engine, "TAGLIST"), /added: 2 songs/);
  turn(engine, 1); hold(engine, KEY.TAG_TRACK); assert.match(last(engine, "UPNEXT"), /added: 1 in the queue/); assert.match(last(engine, "TAGLIST"), /added: 2 songs/, "held it does not tag");
  tap(engine, KEY.TAG_LIST); assert.ok(last(engine, "BRW_VIEW").includes(`cat=17 n=2 cur=0 '${first}'`), last(engine, "BRW_VIEW")); picture(engine, "list");
  withShift(engine, () => { turn(engine, 1); engine.step(200); }); assert.ok(last(engine, "BRW_VIEW").includes(`cat=17 n=2 cur=1 '${first}'`), "SHIFT + turn moves it");
  tap(engine, KEY.TAG_LIST); assert.match(last(engine, "BRW_VIEW"), /cat=0 .* cur=2 /, "once more: back");
  hold(engine, KEY.TAG_LIST); assert.match(last(engine, "BRW_VIEW"), /cat=16 n=1 /); tap(engine, KEY.BACK); assert.match(last(engine, "BRW_VIEW"), /cat=0 .* cur=2 /, "one BACK");
  tap(engine, KEY.TAG_LIST); tap(engine, KEY.TAG_TRACK); assert.match(last(engine, "TAGLIST"), /taken off: 1 songs/);
  tap(engine, KEY.MENU); picture(engine, "menu"); tap(engine, KEY.BACK);
  const n = count(engine, "BRW_CLOSED"); tap(engine, KEY.BROWSE); assert.equal(count(engine, "BRW_CLOSED"), n + 1, "BROWSE closes it");
});

test("on the decks: TAG LIST opens and closes it, TAG TRACK tags the loaded song", async () => {
  const engine = await start();
  tap(engine, KEY.TAG_LIST); assert.match(last(engine, "BRW_VIEW"), /cat=17 n=0/); picture(engine, "empty"); tap(engine, KEY.TAG_LIST); assert.match(last(engine, "BRW_CLOSED"), /UP NEXT|TAG LIST/);
  songs(engine); press(engine, KEY.LOAD, 1); engine.step(4000); tap(engine, KEY.BROWSE); const loads = last(engine, "BRW_LOAD"); assert.match(loads, /deck=1/);
  tap(engine, KEY.TAG_TRACK); engine.step(700); assert.match(last(engine, "TAGLIST"), /added: 1 songs/); picture(engine, "deck");
  tap(engine, KEY.TAG_LIST); assert.ok(last(engine, "BRW_VIEW").includes(`cat=17 n=1 cur=0 ${loads.match(/'.*?'/)?.[0] ?? ""}`), last(engine, "BRW_VIEW"));
});

test("tag_list = up next: both keys are for UP NEXT, and nothing of the tag list is there", async () => {
  const engine = await start("tag_list = up next\n"); songs(engine);
  tap(engine, KEY.TAG_TRACK); assert.match(last(engine, "UPNEXT"), /added: 1 in the queue/); assert.equal(count(engine, "TAGLIST"), 0);
  tap(engine, KEY.TAG_LIST); assert.match(last(engine, "BRW_VIEW"), /cat=16 n=1 /);
});
