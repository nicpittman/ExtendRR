/* Whatever fills the screen (CDJ View, every picture of VJ View), the player stays a player: menus, lists and the MODS
 * browser open over it and it is back after them, and a track can be loaded and cued from there. Skipped without VJ View. */
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import { boot, hasModule, logged, openMenu, press, shift, turn, withShift, KEY, OP, RELEASE } from "./fixtures/sim.mjs";

const skip = hasModule("visualiser") && hasModule("cdjview") ? false : "this version of ExtendRR has no VJ View";
const songInfo = fs.existsSync(new URL("../../source/src/mods/browse/browser_info.c", import.meta.url));
const VIEWS = ["cdjview = double", "cdjview = single", ...["auto", "aurora", "lasers", "pulsar", "kaleido", "tunnel", "terrain", "swarm", "ring", "wormhole", "vortex", "prism", "nebula", "ripple", "hyper", "hive", "julia", "crystal", "lizard", "party"].map((name) => `visualiser = ${name}${name === "lizard" ? "\nvj_lizard = on" : ""}`)];
const start = async (view, more = "") => {
  const engine = await boot("", { config: `${RELEASE.replace("splash = explode", "splash = off").replace(/^(cdjview|visualiser|browser) = .*$/gm, "")}\n${view}\n${more}` });
  engine.decks[0].playing = true; engine.step(1500);
  return engine;
};
const pixels = (engine) => { const o = engine.screenState().overlay; return o && o.w === 800 && o.h === 480 ? o.pixels : null; };
const up = (engine, what) => assert.ok(pixels(engine), what);
const hold = (engine, id) => { engine.key(id, 0, OP.DOWN); engine.step(1100); engine.key(id, 0, OP.HOLD ?? 1); engine.step(60); engine.key(id, 0, OP.UP); engine.step(400); };
const open = (engine) => engine.snapshot().menu.open;

for (const view of VIEWS) {
  test(`${view}: every menu and list works as without it`, { skip }, async () => {
    const engine = await start(view); up(engine, "it shows");
    openMenu(engine); engine.step(200); assert.ok(open(engine), "SHIFT + MENU"); up(engine, "around the menu");
    const at = engine.snapshot().menu.label; turn(engine, 1); engine.step(100); assert.notEqual(engine.snapshot().menu.label, at, "the knob is the menu's");
    turn(engine, -1); openMenu(engine); engine.step(300); assert.ok(!open(engine)); up(engine, "after the menu");
    hold(engine, KEY.INFO); assert.ok(open(engine), "INFO held"); press(engine, KEY.BACK); engine.step(400); assert.ok(!open(engine)); up(engine, "and the player saw nothing of that INFO");
    for (const [name, key] of [["MENU", KEY.MENU], ["BROWSE", KEY.BROWSE], ["TAG LIST", KEY.TAG_LIST]]) {
      assert.equal(engine.key(key, 0, OP.DOWN), false, `${name} reaches the player`); engine.step(30); assert.equal(engine.key(key, 0, OP.UP), false, `${name}'s release too`); engine.step(400);
      press(engine, key); engine.step(500); up(engine, `after ${name}`);
    }
    press(engine, KEY.BACK); engine.step(500); up(engine, "BACK alone names the way out"); assert.equal(engine.menu.stockScreen(), "play", "and does not open the player's list");
    press(engine, KEY.INFO); engine.step(400);
    if (songInfo) { assert.equal(engine.menu.stockScreen(), "play", "a tap of INFO is the view's: both songs over it"); up(engine, "around them"); press(engine, KEY.INFO); engine.step(400); press(engine, KEY.INFO); }
    else { assert.equal(engine.menu.stockScreen(), "INFO", "a tap of INFO is the player's"); assert.ok(pixels(engine) === null); press(engine, KEY.INFO); }
    engine.step(500); up(engine, "after INFO");
    assert.ok(!logged(engine).some((line) => line.startsWith("CDJVIEW_KEY")), "none of this was a key of the view");
    const out = () => { shift(engine, true); hold(engine, KEY.BACK); shift(engine, false); assert.ok(!open(engine), "SHIFT + BACK held is no menu"); };
    out(); if (view.startsWith("visualiser") || songInfo) { up(engine, "INFO has left its box open (VJ View: its settings), that goes first"); out(); }
    assert.ok(pixels(engine) === null, "it leaves, as a short one does");
  });

  test(`${view}: browse, load and cue the next track`, { skip }, async () => {
    const engine = await start(view, "browser = mods\n"), before = engine.decks[1].track.title;
    engine.decks[1].playing = false; engine.step(500);
    press(engine, KEY.BROWSE); engine.step(400); assert.ok(pixels(engine) === null, "the list has the screen");
    press(engine, KEY.KNOB); press(engine, KEY.KNOB); turn(engine, 1); press(engine, KEY.LOAD, 2); engine.step(2000);
    assert.notEqual(engine.decks[1].track.title, before, "loaded");
    if (!pixels(engine)) { for (let i = 0; i < 4 && !pixels(engine); i += 1) { press(engine, KEY.BACK); engine.step(500); } }
    up(engine, "and the view is back"); assert.ok(engine.decks[0].playing, "deck 1 never stopped");
    for (const [name, key] of [["jog", KEY.JOG_TOUCH], ["pad 1", KEY.PAD1], ["CUE memory", KEY.CUE_MEMORY], ["HOT CUE", KEY.HOT_CUE], ["LOAD", KEY.LOAD]]) {
      assert.equal(engine.key(key, 2, OP.DOWN), false, `${name} of deck 2 is the player's`); engine.key(key, 2, OP.UP); engine.step(60);
    }
    const strip = () => Buffer.from(pixels(engine).buffer, pixels(engine).byteOffset, pixels(engine).byteLength).subarray((480 - 34) * 1600).toString("base64");
    engine.step(1500);
    if (view.startsWith("visualiser")) { const still = strip(); engine.player("track-search", 1, 1); engine.step(2500); assert.notEqual(strip(), still, "the strip shows what is on deck 2 now"); }
  });
}

test("SHIFT + BROWSE and SHIFT + BACK are the player's while its own list is up", { skip }, async () => {
  const engine = await start("visualiser = terrain");
  press(engine, KEY.BROWSE); engine.step(500); assert.ok(pixels(engine) === null);
  withShift(engine, () => press(engine, KEY.BACK)); engine.step(600);
  assert.ok(!logged(engine).some((line) => line.startsWith("CDJVIEW_KEY")));
});
