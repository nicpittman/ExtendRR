/* LISTEN in the song list (src/mods/listen): CUE/LOOP CALL > held is the song in the headphones, TURN meanwhile jumps through it, let go is the
 * end. Studio makes no sound: listen_host.c lets the time pass. Sound, file and the master are source/tests/host_listen_test.c, harness_listen.c.
 * LISTEN_PICS=<folder>: the pictures, as raw RGB565 with their size in the name. */
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import { boot, logged, press, turn, withShift, KEY, OP, SHIPPED } from "./fixtures/sim.mjs";

const CALL = 0x4322;
const start = async (more = "") => {
  const engine = await boot("", { config: `${SHIPPED.replace("splash = explode", "splash = off")}\n${more}`, asIs: true });
  for (const deck of engine.decks) deck.playing = false;
  engine.step(3000);
  return engine;
};
const last = (engine, begin) => logged(engine).filter((line) => line.startsWith(begin)).at(-1) ?? "";
const tap = (engine, id) => { press(engine, id); engine.step(300); };
const songs = (engine) => { tap(engine, KEY.BROWSE); tap(engine, KEY.KNOB); tap(engine, KEY.KNOB); engine.step(6000); };     /* the first keys' line is gone again */
const picture = (engine, name) => {
  const o = engine.screenState().overlay;
  if (process.env.LISTEN_PICS && o) fs.writeFileSync(`${process.env.LISTEN_PICS}/${name}-${o.w}x${o.h}.raw`, Buffer.from(o.pixels.buffer, o.pixels.byteOffset, o.pixels.byteLength));
};
const pixels = (engine, y, h) => { const o = engine.screenState().overlay; return Buffer.from(o.pixels.slice(y * o.w, (y + h) * o.w).buffer).toString("base64"); };
/* row r of the list: all its pixels, as text. With the filters above the songs (browser_home.c; not in the original look) the songs start lower and stand closer */
const sourceList = ["build.sh", "src/generated_sources.sh"].map((name) => fs.readFileSync(new URL(`../../source/${name}`, import.meta.url), "utf8")).join("\n");
const FILTERS = /browser_home\.c/.test(sourceList);
const row = (engine, r = 0) => { const [y, step] = FILTERS && !engine.original ? [86, 28] : [54, 32]; return pixels(engine, y + r * step, step - 1); };
const heads = (engine) => pixels(engine, 32, 20);

for (const look of ["professional", "original"]) test(`${look}: held it is shown, TURN jumps through the song, let go is the end`, async () => {
  const engine = await start(`menu_style = ${look}\n`); engine.original = look === "original"; songs(engine);
  const before = row(engine), top = heads(engine), second = row(engine, 1); picture(engine, "list");
  engine.key(CALL, 1, OP.DOWN); engine.step(900); const held = row(engine); picture(engine, "held");
  assert.notEqual(held, before, "the row says PREVIEW"); assert.equal(row(engine, 1), second, "the next one is as it was");
  const hands = heads(engine); if (look === "professional") assert.notEqual(hands, top, "what TURN and LET GO do stands where the headings were");
  engine.step(3000); assert.notEqual(row(engine), held, "its time goes on");
  turn(engine, 2); engine.step(400); picture(engine, "turned"); assert.equal(row(engine, 1), second, "TURN does not move the cursor");
  engine.key(CALL, 1, OP.UP); engine.step(400); assert.equal(row(engine), before, "let go: the row is as before"); const names = heads(engine); 
  if (look !== "professional") assert.equal(names, top, "and the headings");
  else { assert.notEqual(names, hands, "and the headings"); assert.notEqual(names, top, "before, the cursor rested: how to do it stood there"); engine.step(5000); assert.equal(heads(engine), names, "who has used it is not told again"); }
  turn(engine, 1); engine.step(400); const one = row(engine, 1); assert.notEqual(one, second, "TURN is the cursor's again");
  engine.key(CALL, 2, OP.DOWN); engine.step(600); assert.notEqual(row(engine, 1), one, "the right side's key too"); tap(engine, KEY.BROWSE); engine.key(CALL, 2, OP.UP); tap(engine, KEY.BROWSE); assert.match(last(engine, "BRW_VIEW"), /cur=1 /); assert.equal(row(engine, 1), one, "the list closed and opened: gone");
  assert.equal(logged(engine).filter((line) => line.startsWith("BRW_LOAD")).length, 0, "no deck was touched");
});

test("the rekordbox button plays the song under the cursor until a second press, on the decks it is the player's", async () => {
  const REKORDBOX = 0x0202, engine = await start(), says = () => engine.menu.texts().some(({ text }) => text === "PREVIEW");      /* platform/input.h */
  assert.equal(engine.key(REKORDBOX, 0, OP.DOWN), false, "no list: the player's"); engine.key(REKORDBOX, 0, OP.UP); engine.step(300);
  songs(engine); assert.ok(!says()); tap(engine, REKORDBOX); engine.step(3000); assert.ok(says(), "let go, it plays on"); tap(engine, REKORDBOX); assert.ok(!says());
  tap(engine, REKORDBOX); assert.ok(says()); tap(engine, KEY.BACK); assert.ok(!says(), "BACK ends it"); assert.match(last(engine, "BRW_VIEW"), /level=3 /, "and does nothing else");
  assert.equal(logged(engine).filter((line) => line.startsWith("BRW_LOAD")).length, 0, "no deck was touched");
});

test("a short press is what it was: the player's own, and LISTEN is not seen", async () => {
  const engine = await start(), keys = (e) => logged(e).filter((line) => line.startsWith("LISTEN")).length; songs(engine); const before = row(engine), top = heads(engine);
  for (const [ms, side, which] of [[60, 1, 0], [240, 2, 0], [400, 1, 0], [300, 1, 2]]) {
    engine.menu.api.studio_listen(which); engine.key(CALL, side, OP.DOWN);
    for (let t = 0; t < ms; t += 20) { engine.step(20); assert.equal(row(engine), before, `${ms} ms: not a word of it`); assert.equal(heads(engine), top); }
    assert.equal(engine.key(CALL, side, OP.UP), false, "let go: the player has it"); engine.step(600); assert.equal(row(engine), before); assert.equal(keys(engine), 0);
  }
  /* the button on Studio's panel, with deck 1 in a loop: short = 2X as ever, held = LISTEN and the loop stays */
  engine.menu.api.studio_listen(0); tap(engine, KEY.BROWSE); engine.decks[0].playing = true; engine.player("loop-in", 0); engine.player("release", 0, "loop-in"); engine.step(1000); engine.player("loop-out", 0); engine.step(100); engine.decks[0].playing = false; tap(engine, KEY.BROWSE);
  const long = () => engine.decks[0].loop.beats, was = long(), hold = (ms) => { engine.player("call", 0, 1); engine.step(ms); const shown = row(engine); engine.player("release", 0, "call"); engine.step(200); return shown; };
  assert.ok(was > 0); hold(150); assert.equal(long(), 2 * was, "short: twice as long"); assert.notEqual(hold(900), row(engine), "held: PREVIEW"); assert.equal(long(), 2 * was, "and the loop is as it was");
});

test("why there is nothing to hear is said, and off is off", async () => {
  const engine = await start(); songs(engine); const before = row(engine), seen = new Set([before]);
  for (const [which, name] of [[10, "waits"], [11, "mixing"], [12, "level"]]) {
    engine.menu.api.studio_listen(which); engine.key(CALL, 1, OP.DOWN); engine.step(1500); picture(engine, name);
    assert.ok(!seen.has(row(engine)), `${name}: it says so`); seen.add(row(engine)); engine.key(CALL, 1, OP.UP); engine.step(300); assert.equal(row(engine), before);
  }
  for (const why of [1, 2, 4]) { engine.menu.api.studio_listen(why); engine.key(CALL, 1, OP.DOWN); engine.step(700); picture(engine, `not-${why}`); assert.equal(row(engine), before, "no PREVIEW"); engine.key(CALL, 1, OP.UP); engine.step(3500); }
  engine.menu.api.studio_listen(0); withShift(engine, () => { engine.key(CALL, 1, OP.DOWN); engine.step(500); assert.equal(row(engine), before, "with SHIFT it is the player's own"); engine.key(CALL, 1, OP.UP); });
  const off = await start("preview = off\n"); songs(off); const was = row(off); off.key(CALL, 1, OP.DOWN); off.step(900); assert.equal(row(off), was, "preview = off"); off.key(CALL, 1, OP.UP);
});
