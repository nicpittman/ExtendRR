/* INFO in the MODS browser (src/mods/browse/browser_info.c): a tap puts the panel on or off and the list stays
 * where it is, holding it opens the MODS menu, and nothing of it reaches the player. Skipped without the panel. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, hasSource, logged, press, turn, source, KEY, OP, RELEASE } from "./fixtures/sim.mjs";

const skip = hasSource("browser_info.c") && /xrr_browser_info_tap/.test(source("mods/menu/menu_keys.c")) ? false : "this version of ExtendRR has no INFO panel";
const W = 800, H = 310, X = 500;
const start = async (style) => {
  const engine = await boot("", { config: `${RELEASE.replace("splash = explode", "splash = off").replace(/^(cdjview|visualiser|view|browser|menu_style) = .*$/gm, "")}\nbrowser = mods\nmenu_style = ${style}\n` });
  engine.step(2500);
  press(engine, KEY.BROWSE); engine.step(300);
  press(engine, KEY.KNOB); engine.step(200); press(engine, KEY.KNOB); engine.step(200);        /* USB1, TRACK */
  return engine;
};
const list = (engine) => { const o = engine.screenState().overlay; return o && o.w === W && o.h === H ? o.pixels : null; };
/** columns x0..x1 below the title line, as one string */
const part = (engine, x0, x1) => { const p = list(engine), out = []; for (let y = 32; y < H; y += 1) out.push(p.slice((y * W + x0) * (p.length / W / H), (y * W + x1) * (p.length / W / H)).join()); return out.join(); };
const whole = (engine) => part(engine, 0, W);
/** true = kept from the player */
const tap = (engine, ms = 120) => { const down = engine.key(KEY.INFO, 0, OP.DOWN); engine.step(ms); const up = engine.key(KEY.INFO, 0, OP.UP); engine.step(120); return down && up; };
/** the knob rests: the line with the playlists has come */
const rest = (engine) => { engine.step(450); return part(engine, X, W); };
const opened = (engine) => logged(engine).filter((line) => line.startsWith("BRW_CLOSED")).length;

for (const style of ["professional", "original"]) {
  test(`${style}: INFO shows the song beside the list and hides it again`, { skip }, async () => {
    const engine = await start(style), before = whole(engine);
    assert.ok(before);
    assert.ok(tap(engine), "the press is ours"); assert.ok(list(engine), "the list stays"); assert.equal(opened(engine), 0);
    assert.ok(logged(engine).includes("BRW_INFO on"));
    const first = rest(engine); assert.notEqual(whole(engine), before);
    assert.ok(tap(engine)); assert.equal(whole(engine), before, "the second tap: exactly as before");
    assert.ok(logged(engine).includes("BRW_INFO off")); assert.ok(tap(engine)); assert.equal(rest(engine), first);
    const songs = new Set([first]);
    for (let i = 0; i < 5; i += 1) { turn(engine, 1); engine.step(60); songs.add(part(engine, X, W)); }
    assert.equal(songs.size, 6, "every song has its own panel");
    turn(engine, -5); assert.equal(rest(engine), first, "and it is the same one when the knob is back");
    turn(engine, 3); engine.step(60); press(engine, KEY.LOAD, 2); engine.step(1200);
    assert.ok(logged(engine).some((line) => line.startsWith("BRW_LOAD deck=2 confirmed")), "LOAD works beside it");
    turn(engine, -3); engine.step(5000);
    press(engine, KEY.BACK); engine.step(200); assert.notEqual(part(engine, X, W), first, "a category: something else"); press(engine, KEY.KNOB); engine.step(200);
    press(engine, KEY.BROWSE); engine.step(400); assert.equal(list(engine), null); press(engine, KEY.BROWSE); engine.step(400);
    assert.equal(rest(engine), first, "closed and opened: still on, the same song");
  });

  test(`${style}: holding INFO in the list opens the menu, the panel stays as it was`, { skip }, async () => {
    const engine = await start(style);
    assert.ok(tap(engine, 900), "nothing of it is the player's");
    assert.ok(engine.snapshot().menu.open && !list(engine), "the menu"); assert.ok(!logged(engine).some((line) => line.startsWith("BRW_INFO")));
  });
}

test("INFO outside our list is not the list's", { skip }, async () => {
  const engine = await start("professional");
  press(engine, KEY.BROWSE); engine.step(400); assert.equal(list(engine), null);
  tap(engine); assert.ok(!logged(engine).some((line) => line.startsWith("BRW_INFO")));
});
