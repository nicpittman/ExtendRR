/* CDJ View says what a deck does: SLIP, reverse, the page of the beat jumps; and the Beat FX value. Song info goes when a deck
 * is touched. Skipped without CDJ View and the MODS menu that hands it the readouts. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, hasModule, logged, press, shift, source, turn, withShift, KEY, OP } from "./fixtures/sim.mjs";

const skip = hasModule("cdjview") && /xrr_said/.test(source("mods/menu/menu_says.c")) ? false : "this version of ExtendRR has no CDJ View with these signs";
const start = async (lines = "") => {
  const engine = await boot(`view = cdj view\ncdjview_layout = double\n${lines}`); engine.step(1000);
  for (const deck of [0, 1]) if (engine.decks[deck].playing) engine.player("play", deck);
  engine.step(4000); return engine;                              /* the line of the start is gone, nothing moves */
};
const shot = (engine) => { const o = engine.screenState().overlay; assert.ok(o && o.w === 800 && o.h === 480, "CDJ View"); return Uint16Array.from(o.pixels); };
const HEAD1 = [0, 0, 396, 44], HEAD2 = [404, 0, 396, 44], BAR = [0, 456, 800, 24];
/** The changed pixels inside one of the places; any elsewhere fails. */
const changed = (a, b, places, what) => places.map(([x0, y0, w, h], at) => {
  let n = 0;
  for (let i = 0; i < a.length; i += 1) {
    if (a[i] === b[i]) continue;
    const x = i % 800, y = Math.floor(i / 800), inside = (p) => x >= p[0] && x < p[0] + p[2] && y >= p[1] && y < p[1] + p[3];
    if (inside([x0, y0, w, h])) n += 1; else if (!at) assert.ok(places.some(inside), `${what}: also at ${x},${y}`);
  }
  return n;
});

test("SHIFT + MEMORY: SLIP stands beside that deck's title until it is off again", { skip }, async () => {
  for (const [layout, ...heads] of [["double", HEAD1, HEAD2], ["stacked", [0, 0, 340, 44], [0, 412, 340, 44]], ["vertical", HEAD1, HEAD2]]) for (const deck of [0, 1]) {
    const engine = await start(`slip = on\ncdjview_layout = ${layout}\n`), a = shot(engine);
    withShift(engine, () => press(engine, KEY.CUE_MEMORY, deck + 1), deck + 1); engine.step(400);
    const [n] = changed(a, shot(engine), [heads[deck]], `${layout}, deck ${deck + 1}`); assert.ok(n > 60 && n < 700, `an outline and four letters, ${n} pixels`);
    withShift(engine, () => press(engine, KEY.CUE_MEMORY, deck + 1), deck + 1); engine.step(400);
    assert.deepEqual(shot(engine), a);
  }
});

test("SLIP is filled while the deck slips, and REV stands beside it while it runs backwards", { skip }, async () => {
  const engine = await start("slip = on\n"), violet = (px) => { let n = 0; for (let y = 0; y < 44; y += 1) for (let x = 200; x < 396; x += 1) n += px[y * 800 + x] === 0xbc5f; return n; };
  withShift(engine, () => press(engine, KEY.CUE_MEMORY, 1)); engine.step(400); const armed = violet(shot(engine));
  engine.player("play", 0); engine.step(300);
  const amber = (px) => { let n = 0; for (let y = 0; y < 44; y += 1) for (let x = 200; x < 396; x += 1) n += px[y * 800 + x] === 0xfdc5; return n; };
  assert.equal(amber(shot(engine)), 0);
  shift(engine, true, 1); engine.key(KEY.CUE_DELETE, 1, OP.DOWN); engine.step(400);
  const held = shot(engine); assert.ok(amber(held) > 200, `REV, ${amber(held)} pixels`); assert.ok(violet(held) > armed + 200, `filled: ${violet(held)}, before ${armed}`);
  engine.key(KEY.CUE_DELETE, 1, OP.UP); shift(engine, false, 1); engine.step(400);
  const after = shot(engine); assert.equal(amber(after), 0); assert.equal(violet(after), armed);
});

test("a readout stands in the bottom line with its deck, not over the other deck, and goes after 1.5 s", { skip }, async () => {
  const engine = await start("jump = on\n"), a = shot(engine), one = [];
  for (const deck of [0, 1]) {
    for (let i = 0; i < 4 && !logged(engine).some((line) => line.startsWith(`JUMP deck ${deck + 1} page 3 on`)); i += 1) { press(engine, KEY.BEAT_JUMP, deck + 1); engine.step(1700); }
    press(engine, KEY.BEAT_JUMP, deck + 1); engine.step(200);        /* page 4 */
    const b = shot(engine), [n] = changed(a, b, [BAR, HEAD1, HEAD2], "JUMP 64/128"); assert.ok(n > 400, `JUMP 64/128 for deck ${deck + 1}: ${n} pixels`);
    one.push(b); engine.step(1800);
  }
  assert.ok(changed(one[0], one[1], [BAR, HEAD1, HEAD2], "")[0] > 400, "deck 1's and deck 2's look different");
  assert.equal(changed(a, shot(engine), [BAR, HEAD1, HEAD2], "after it")[0], 0);
});

test("the Beat FX value is in the bottom line, and SHIFT + LEVEL/DEPTH changes it there", { skip }, async () => {
  const engine = await start("rrfx = on\nfxtime = on\n"); const a = shot(engine);
  engine.key(KEY.LEVEL_DEPTH, 0, OP.ABSOLUTE, 300); engine.step(100);
  withShift(engine, () => { engine.key(KEY.LEVEL_DEPTH, 0, OP.ABSOLUTE, 500); engine.step(200); }); engine.step(2600);
  const n = changed(a, shot(engine), [BAR], "the value")[0]; assert.ok(n > 40, `${n} pixels`);
});

test("song info over the view goes at the first PLAY, CUE, LOAD or touch of a jog wheel, and not for the knob", { skip: skip || (source("mods/cdjview/cdjview_info.c").includes("cdjv_info_done") && hasModule("browse") ? false : "no song info") }, async () => {
  for (const [name, key, op] of [["PLAY", KEY.PLAY], ["CUE", KEY.CUE], ["LOAD", KEY.LOAD], ["jog", KEY.JOG_TOUCH]]) {
    const engine = await start("browse = on\n"), on = () => logged(engine).filter((line) => line.startsWith("CDJVIEW_INFO")).at(-1);
    press(engine, KEY.INFO); engine.step(400); assert.equal(on(), "CDJVIEW_INFO on", name);
    turn(engine, 1); engine.step(300); assert.equal(on(), "CDJVIEW_INFO on", "the knob is for the waveform");
    press(engine, key, 1); engine.step(400); assert.match(on(), /^CDJVIEW_INFO off/, name);
  }
});

test("the settings line: TRACK MARK, then TURN changes the value, PUSH takes the next setting, and the zoom rests until it is closed", { skip }, async () => {
  const engine = await start("screen_keys = extendrr\n"), said = (key) => logged(engine).filter((line) => line.startsWith(`SETTING ${key} = `)).map((line) => line.split(" = ")[1].split(" (")[0]);
  const go = (what) => { what(); engine.step(1200); return shot(engine); }, mark = () => press(engine, 0x0409);
  const a = shot(engine), line = go(mark); assert.ok(changed(a, line, [BAR], "the line")[0] > 1500);
  go(() => turn(engine, -1)); assert.equal(said("cdjview_meter").at(-1), "step", "TURN left: the value before");
  go(() => turn(engine, -1)); const off = said("cdjview_meter").length; go(() => turn(engine, -1)); assert.deepEqual([said("cdjview_meter").at(-1), said("cdjview_meter").length], ["off", off], "and it stops at the end");
  go(() => turn(engine, 1)); assert.deepEqual(go(() => turn(engine, 1)), line, "back at SLIDE, the same picture: nothing has zoomed"); assert.equal(said("cdjview_zoom").length, 0);
  const last = () => logged(engine).filter((line) => line.startsWith("CDJVIEW_QUICK ")).at(-1); go(() => press(engine, KEY.KNOB)); go(() => turn(engine, 1)); go(() => turn(engine, -1)); assert.match(last(), /^CDJVIEW_QUICK (Waveform colour|Sections): /, "PUSH: the next setting, and TURN is its");
  go(mark); go(() => turn(engine, 1)); assert.equal(said("cdjview_zoom").length, 1, "closed: the knob zooms again");
});
