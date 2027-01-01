/* HISTORY in the MODS browser (src/mods/browse/browser_history.c, src/mods/setlist): a song that was heard for 20
 * seconds is on it, with its set time, loads from there, and has a tick in the other lists. No file is written.
 * Below it, where the library reads them, the lists the player keeps on the stick.
 * Skipped without it. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, hasSource, hasModule, logged, menuRow, openMenu, press, turn, source, KEY, RELEASE } from "./fixtures/sim.mjs";

const skip = hasModule("setlist") && hasSource("browser_history.c") ? false : "this version of ExtendRR has no HISTORY";
const start = async (lines) => {
  const base = RELEASE.replace("splash = explode", "splash = off").replace(/^(set_list|cdjview|visualiser|view|browser) = .*$/gm, "");
  const engine = await boot("", { config: `${base}\nbrowser = mods\n${lines}` });
  engine.step(2500);
  return engine;
};
const steps = (engine, seconds) => { for (let i = 0; i < seconds; i += 1) { for (const deck of engine.decks) if (deck.positionMs > 60000) deck.positionMs = 1000; engine.step(1000); } };
const views = (engine) => logged(engine).filter((line) => line.startsWith("BRW_VIEW"));
const list = (engine) => { const o = engine.screenState().overlay; return o && o.w === 800 && o.h === 310 ? o.pixels.join() : null; };

/** from the category row: into THIS SESSION, past the stick's own lists if there are any */
const session = (engine) => { press(engine, KEY.KNOB); engine.step(200); if (/level=2 src=2 cat=4 /.test(views(engine).at(-1))) { press(engine, KEY.KNOB); engine.step(200); } };

for (const setting of ["on", "off"]) test(`set_list = ${setting}: what was heard is on the list, newest first`, { skip }, async () => {
  const engine = await start(`set_list = ${setting}\n`), [a, b] = engine.decks, titles = [a, b].map((deck) => deck.track.title);
  press(engine, KEY.BROWSE); engine.step(300); press(engine, KEY.KNOB); engine.step(200);
  turn(engine, 4); engine.step(100); session(engine);
  assert.match(views(engine).at(-1), /level=3 src=2 cat=4 n=0 /, "nothing yet");
  a.playing = true; b.playing = false; steps(engine, 15); assert.match(views(engine).at(-1), / n=0 /, "15 seconds are not enough");
  steps(engine, 10); assert.ok(views(engine).at(-1).includes(`n=1 cur=0 '${titles[0]}'`), views(engine).at(-1));
  b.playing = true; steps(engine, 25); a.playing = false;
  assert.ok(/ n=2 /.test(views(engine).at(-1)), "the second one, while the first still plays");
  turn(engine, -9); engine.step(100); assert.notEqual(list(engine), null);
  press(engine, KEY.LOAD, 1); engine.step(1500);
  assert.ok(logged(engine).some((line) => line.startsWith("BRW_LOAD deck=1 confirmed")), "LOAD works from there");
  assert.equal(engine.decks[0].track.title, titles[1]);
  assert.equal(engine.seen.filter((event) => event.type === "text-file").length, 0, "nothing is written");
});

/** lit points left of the title, row by row: a deck's block has far more of them than a tick */
const marks = (engine) => {
  const p = engine.screenState().overlay.pixels, n = p.length / (800 * 310), at = (x, y) => p.slice((y * 800 + x) * n, (y * 800 + x + 1) * n).join();
  return Array.from({ length: 8 }, (_, r) => { const top = 87 + r * 28; let lit = 0; for (let y = top; y < top + 25; y += 1) for (let x = 5; x < 40; x += 1) lit += at(x, y) !== at(2, top); return lit; });        /* below the filters */
};
test("a played song has a tick in the track list", { skip }, async () => {
  const engine = await start(""), deck = engine.decks[0];
  engine.decks[1].playing = false; deck.playing = false;
  press(engine, KEY.BROWSE); engine.step(300); press(engine, KEY.KNOB); engine.step(200); press(engine, KEY.KNOB); engine.step(500);
  const blocks = marks(engine).filter(Boolean); assert.ok(blocks.every((lit) => lit > 150), `only the decks' blocks: ${blocks}`);
  for (let i = 0; i < 3; i += 1) {                /* three songs from the list, two of them heard */
    press(engine, KEY.LOAD, 1); engine.step(1500); deck.playing = i < 2; steps(engine, i < 2 ? 25 : 1); deck.playing = false; turn(engine, 1); engine.step(500);
  }
  const ticks = marks(engine).filter((lit) => lit > 10 && lit < 80);
  assert.equal(ticks.length, 2, `rows ${marks(engine)}`);
});

test("All mods off: nothing is noted meanwhile", { skip: skip || (/xrr_mods_on/.test(source("core/xrr.h")) ? false : "no All mods row") }, async () => {
  const engine = await start("mods = off\n"), deck = engine.decks[0];
  engine.decks[1].playing = false; deck.playing = true; steps(engine, 30); deck.playing = false;
  openMenu(engine); assert.ok(menuRow(engine, "All mods")); press(engine, KEY.KNOB); engine.step(600); press(engine, KEY.BACK); engine.step(600);
  assert.ok(logged(engine).some((line) => line.startsWith("ALL_MODS ON")));
  press(engine, KEY.BROWSE); engine.step(400); press(engine, KEY.KNOB); engine.step(300); turn(engine, 4); session(engine);
  assert.match(views(engine).at(-1), /level=3 src=2 cat=4 n=0 /);
  deck.playing = true; steps(engine, 25); assert.match(views(engine).at(-1), / n=1 /, "from then on it is");
});

const lists = !skip && /BRW_LIB_MORE 1/.test(source("mods/browse/browse_int.h"));
test("the player's own lists on the stick, below this session, newest first", { skip: lists ? false : "this version does not read them" }, async () => {
  const engine = await start("");
  for (const deck of engine.decks) deck.playing = false;
  press(engine, KEY.BROWSE); engine.step(300); press(engine, KEY.KNOB); engine.step(200); turn(engine, 4); engine.step(100); press(engine, KEY.KNOB); engine.step(200);
  assert.match(views(engine).at(-1), /level=2 src=2 cat=4 n=3 cur=0 'THIS SESSION'/);
  turn(engine, 1); engine.step(100); press(engine, KEY.KNOB); engine.step(200);
  const [, n, first] = views(engine).at(-1).match(/level=3 src=2 cat=4 n=(\d+) cur=0 '(.+)'/); assert.ok(n >= 2, "its songs");
  press(engine, KEY.LOAD, 1); engine.step(1500); assert.equal(engine.decks[0].track.title, first, "LOAD works from there");
  press(engine, KEY.BACK); engine.step(200); assert.match(views(engine).at(-1), /level=2 src=2 cat=4 n=3 cur=1 'HISTORY 002'/, "BACK: the lists, on the same one");
  assert.equal(engine.seen.filter((event) => event.type === "text-file").length, 0, "nothing is written");
});
