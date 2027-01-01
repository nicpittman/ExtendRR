/* TRACK > and TRACK < for a song from our list (mods/autoplay/track_keys.c), in Studio. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, press, turn, logged, SHIPPED, KEY, OP } from "./fixtures/sim.mjs";

const NEXT = 0x4211, PREV = 0x4212;
const start = async () => {                     /* deck 1: the third song of all songs on the stick */
  const e = await boot("", { config: SHIPPED.replace("splash = explode", "splash = off"), asIs: true }); e.step(1500);
  e.decks[0].playing = false; e.step(100);
  press(e, KEY.BROWSE); press(e, KEY.KNOB); press(e, KEY.KNOB); turn(e, 2); press(e, KEY.LOAD, 1); e.step(1500);
  return e;
};
const id = (e) => e.decks[0].track.id;
const key = (e, k, wait = 1500) => { const kept = e.key(k, 1, OP.DOWN); e.step(40); assert.equal(e.key(k, 1, OP.UP), kept, "the release goes where the press went"); e.step(wait); return kept; };

test("TRACK > is the next song of the list, TRACK < near the start the one before", async () => {
  const e = await start(), third = id(e);
  assert.ok(key(e, NEXT)); const fourth = id(e); assert.notEqual(fourth, third);
  assert.ok(key(e, PREV)); assert.equal(id(e), third);
  assert.ok(key(e, PREV)); const second = id(e); assert.ok(![third, fourth].includes(second));
  assert.ok(key(e, PREV)); const first = id(e); assert.ok(![second, third, fourth].includes(first));
  assert.equal(key(e, PREV), false, "nothing before the first one: the player's"); assert.equal(id(e), first);
  assert.ok(key(e, NEXT)); assert.equal(id(e), second);
});

test("in the song TRACK < is the player's: its start", async () => {
  const e = await start(), third = id(e); e.decks[0].positionMs = 60000; e.step(100);
  assert.equal(key(e, PREV), false); assert.equal(id(e), third);
});

test("three quick presses are three songs on, and only the last is loaded after the first", async () => {
  const e = await start(), third = id(e), loads = () => logged(e).filter((l) => l.startsWith("BRW_LOAD") && l.includes("asked the player")).length, n = loads();
  for (let i = 0; i < 3; i += 1) key(e, NEXT, 60);
  e.step(4000); const sixth = id(e); assert.equal(loads() - n, 2);
  for (let i = 0; i < 3; i += 1) key(e, PREV); assert.equal(id(e), third); assert.notEqual(sixth, third);
});

test("a song that came another way: the player's", async () => {
  const e = await start();
  e.menu.api.studio_deck_load(1, 18, 2, 999); e.step(300); assert.equal(e.key(NEXT, 2, OP.DOWN), false); e.key(NEXT, 2, OP.UP);
});
