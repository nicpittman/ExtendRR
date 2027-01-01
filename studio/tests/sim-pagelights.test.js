/* The lamps of the top row and of the sources on the simulated player, with the settings as shipped, so with pagelights on: its
 * own ModeIndicator, our correction of its words, and what the panel in the browser lights. Not the glow, nor the
 * player's own timing: that needs a real one. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, press, withShift, menuSet, logged, hasModule, turn, SHIPPED, KEY } from "./fixtures/sim.mjs";

const start = async (lights = "") => {
  const e = await boot("", { config: SHIPPED.replace("splash = explode", "splash = off").replace(/^pagelights = .*$/m, lights || "$&"), asIs: true });
  e.step(3000);
  return e;
};
const tap = (e, key) => { press(e, key); e.step(700); };
const stock = (e, key) => { withShift(e, () => press(e, key)); e.step(700); };
const lit = (e) => Object.entries(e.snapshot().lights.pages).filter(([, on]) => on).map(([button]) => button).join(" ");
const is = (e, want, what) => assert.equal(lit(e), want, what);
const skip = !hasModule("pagelights");

test("our list, TAG LIST, INFO and menu light as the player's own pages do", { skip }, async () => {
  const e = await start();
  assert.equal(e.snapshot().moduleStates.pagelights, 1);
  assert.deepEqual(e.menu.blocked, new Set());
  is(e, "", "the decks");
  tap(e, KEY.BROWSE); is(e, "browse", "the first page, both sticks");
  tap(e, KEY.KNOB); is(e, "browse usb1", "the stick in USB 1");
  tap(e, KEY.KNOB); is(e, "browse rekordbox usb1", "its songs: rekordbox plays the one under the cursor in the headphones");
  tap(e, KEY.INFO); is(e, "browse info rekordbox usb1", "their details");
  tap(e, KEY.TAG_LIST); assert.ok(!lit(e).includes("info"), "TAG LIST, empty: no details are drawn");
  tap(e, KEY.TAG_LIST); tap(e, KEY.TAG_TRACK); tap(e, KEY.TAG_LIST); is(e, "taglist info rekordbox", "a song's details over TAG LIST");
  tap(e, KEY.TAG_LIST); is(e, "browse info rekordbox usb1", "and back");
  tap(e, KEY.BROWSE); is(e, "", "closed");
  tap(e, KEY.MENU); is(e, "menu", "our menu");
  tap(e, KEY.MENU); is(e, "", "closed");
  assert.ok(["PAGE_LIGHT BROWSE USB1", "PAGE_LIGHT TAG LIST INFO", "PAGE_LIGHT MENU", "PAGE_LIGHT stock"].every((line) => logged(e).includes(line)));
});

test("rekordbox is lit only while there is a song that it could play: not in an empty TAG LIST, on the sticks' page or on the decks", { skip }, async () => {
  const e = await start(); is(e, ""); tap(e, KEY.BROWSE); is(e, "browse"); tap(e, KEY.BROWSE);
  tap(e, KEY.TAG_LIST); assert.ok(e.menu.texts().some(({ text }) => text === "NOTHING TAGGED YET")); is(e, "taglist");
});

test("the player's own pages, a question on top, All mods OFF: the player's own lamps", { skip }, async () => {
  const e = await start();
  stock(e, KEY.BROWSE); is(e, "browse usb1", "SHIFT + BROWSE: the player's list");
  tap(e, KEY.BROWSE); is(e, "", "closed");
  tap(e, KEY.MENU); e.menu.says(3, 42); e.step(700); is(e, "", "its question is on top of our menu");
  e.menu.says(3, 0); e.step(700); is(e, "menu", "answered");
  menuSet(e, "All mods"); e.step(700); assert.ok(logged(e).some((line) => /^MENU_SET All mods -> OFF rc=0/.test(line)));
  is(e, "", "OFF: the decks' own, dark");
});

test("no line about it: on by itself. pagelights = off: all dark under our pages", { skip }, async () => {
  const none = await start("# no line");
  assert.equal(none.snapshot().moduleStates.pagelights, 1);
  const e = await start("pagelights = off");
  tap(e, KEY.BROWSE); tap(e, KEY.KNOB); is(e, "", "our list");
  tap(e, KEY.BROWSE); tap(e, KEY.MENU); is(e, "", "our menu");
});
