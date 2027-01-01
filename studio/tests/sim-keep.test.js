/* Songs play on without the stick (source/src/mods/keep) in Studio: the module's own copy, its hooks on the way out of a stick and
 * its words, on wasm/keep_host.c; what a stock player does with the other decks (sim/sticks.js). */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, KEY, SHIPPED, press, menuRow } from "./fixtures/sim.mjs";

const start = async (lines = "keep_songs = on", says = "clear") => {
  const engine = await boot("", { rescue: true, config: SHIPPED.replace(/^keep_songs = .*$/m, lines).replace(/^rescue_says = .*$/m, `rescue_says = ${says}`).replace(/^splash = .*$/m, "splash = off"), asIs: true, tips: false });
  engine.log = []; engine.texts = [];
  engine.on((event) => { if (event.type === "log") engine.log.push(event.line); if (event.type === "explain") engine.texts.push(event.text); });
  return engine;
};
const KEPT = { NOT: 0, COPY: 1, WHOLE: 2, ALONE: 3 }, COPIED_MS = 6000;
const logged = (engine, words) => engine.log.some((line) => words.test(line));

test("a song is copied in the background: first the deck that plays, then the one that stands, all of both", async () => {
  const engine = await start();
  engine.step(400);
  assert.ok(engine.snapshot().keep.includes(KEPT.COPY), `being copied: ${engine.snapshot().keep}`);
  engine.step(COPIED_MS);
  assert.deepEqual(engine.snapshot().keep, [KEPT.WHOLE, KEPT.WHOLE], "nobody else wants the memory: the one that stands has all of its song, too, before PLAY");
  const done = engine.log.filter((line) => /KEEP deck \d: in memory/.test(line)).map((line) => /deck (\d)/.exec(line)[1]);
  assert.deepEqual(done, ["1", "2"], "the deck that plays was first");
  assert.ok(logged(engine, /KEEP deck 1: in memory, 2048 KB/), engine.log.filter((line) => /KEEP/.test(line)).join("\n"));
  engine.player("play", 1); engine.step(COPIED_MS); assert.deepEqual(engine.snapshot().keep, [KEPT.WHOLE, KEPT.WHOLE], "and it stays when it plays");
  assert.deepEqual(engine.snapshot().notSimulated.filter((name) => name === "keep_songs"), []);
});

test("the stick is pulled: the song plays on past the stock loop, and the player says so", async () => {
  const engine = await start();
  engine.step(COPIED_MS);
  const before = engine.snapshot().decks[0].elapsedMs;
  engine.player("stick", 0, 0);
  engine.step(20000);
  const { decks, keep, sticks } = engine.snapshot();
  assert.deepEqual(sticks, [false, true]);
  assert.deepEqual(keep, [KEPT.ALONE, KEPT.ALONE]);
  assert.ok(decks[0].playing && Math.abs(decks[0].elapsedMs - before - 20000) < 100 && !decks[0].loop, `it is at ${decks[0].elapsedMs}, was at ${before}`);
  assert.ok(decks[1].loaded, "the deck that stood keeps its song too");
  assert.ok(logged(engine, /KEEP deck 1 plays on, step 1: its stick \(USB1\) goes/));
  assert.match(engine.texts.join(" "), /USB 1 was removed: both songs are in memory/);
  engine.player("stick", 0, 1);
  engine.step(1000);
  assert.deepEqual(engine.snapshot().sticks, [true, true]);
  assert.ok(engine.snapshot().decks[0].playing);
});

test("another song on a deck that plays from memory: its own copy, the old one goes", async () => {
  const engine = await start();
  engine.step(COPIED_MS);
  engine.player("stick", 0, 0); engine.step(500);
  engine.load(0, 201); engine.step(500); engine.player("play", 0); engine.step(COPIED_MS);
  assert.equal(engine.snapshot().keep[0], KEPT.WHOLE);
  engine.load(0, 101);
  assert.equal(engine.snapshot().decks[0].title, "Test Tone Sunrise", "a song of the stick that is out can not be loaded");
  assert.match(engine.texts.at(-1), /Blue Hour was removed/);
});

test("off, or not copied yet: the player does what it always did", async () => {
  for (const [lines, ms] of [["keep_songs = off", COPIED_MS], ["keep_songs = on", 100]]) {
    const engine = await start(lines);
    engine.step(ms);
    engine.player("stick", 0);
    engine.step(8000);
    const { decks } = engine.snapshot();
    assert.ok(decks[0].playing && decks[0].loop?.active, `${lines}: deck 1 loops`);
    assert.equal(decks[1].loaded, false, `${lines}: deck 2 stood and is empty`);
    engine.player("reloop", 0);
    assert.ok(engine.snapshot().decks[0].loop.active, "RELOOP does not end the player's emergency loop");
    engine.player("stick", 0); engine.load(0, 102); engine.step(500);
    assert.equal(engine.snapshot().decks[0].loop, null);
  }
});

test("the stock player loses the stick too, and a new start puts it back in", async () => {
  const engine = await start();
  engine.setMode("stock"); engine.step(500);
  engine.player("stick", 0);
  assert.ok(engine.snapshot().decks[0].loop.active);
  assert.doesNotMatch(engine.texts.at(-1), /Keep songs/);
  engine.setMode("mods"); engine.step(300);
  assert.deepEqual(engine.snapshot().sticks, [true, true]);
});

/* Where the small disk stands in CDJ View (STACKED), deck 1: so many of its dots are white, amber */
const disk = (engine) => {
  const { pixels, w } = engine.screenState().overlay, n = { white: 0, amber: 0 };
  for (let y = 24; y < 40; y += 1) for (let x = 54; x < 72; x += 1) { const v = pixels[y * w + x]; if (v === 0xffff) n.white += 1; if (v === 0xfdc5) n.amber += 1; }
  return n;
};
const says = (engine) => engine.menu.texts().map(({ text }) => text).join(" ");

test("the small disk fills, is amber while the stick is out, and white words say it", async () => {
  const engine = await start();
  engine.step(COPIED_MS); const whole = disk(engine);
  assert.ok(whole.white > 60 && !whole.amber, JSON.stringify(whole));
  engine.player("stick", 0, 0); engine.step(2000); const out = disk(engine);
  assert.ok(out.amber > 60 && !out.white, JSON.stringify(out));
  engine.player("stick", 0, 1); engine.step(3000);
  assert.ok(logged(engine, /KEEP deck 1: its stick is in again, with the same file: the deck stays on its memory/), engine.log.filter((line) => /KEEP/.test(line)).join("\n"));
  assert.deepEqual(engine.snapshot().keep, [KEPT.ALONE, KEPT.ALONE], "and never goes back by itself");
});

test("silent: no disk and no words, and the song plays on all the same", async () => {
  const engine = await start("keep_songs = on", "silent");
  engine.step(COPIED_MS); assert.deepEqual(disk(engine).amber, 0);
  engine.player("stick", 0, 0); engine.step(2000);
  assert.equal(disk(engine).amber, 0); assert.deepEqual(engine.snapshot().keep, [KEPT.ALONE, KEPT.ALONE]);
});

test("Menu > Safety > Song rescue: each deck's song and the memory it takes", async () => {
  const engine = await start();
  engine.step(COPIED_MS); press(engine, KEY.MENU); engine.step(400);
  assert.ok(menuRow(engine, "Keep songs", "song rescue"), "the page is there"); engine.step(700);
  assert.match(says(engine), /Messages.*Also with all mods off.*Quick restart.*Folder in the song list/);
  assert.ok(engine.snapshot().menu.page === "song rescue");
});

test("all mods off: Song rescue goes on with one small sign on the player's own screen; with Rescue in stock OFF there is nothing", async () => {
  const both = (engine) => { for (const c of [1, 2]) engine.key(KEY.SHIFT, c, 0); engine.step(560); for (const c of [2, 1]) engine.key(KEY.SHIFT, c, 1); engine.step(6000); };
  for (const [stock, sign] of [["on", "song rescue sign"], ["off", undefined]]) {
    const engine = await boot("", { rescue: true, config: SHIPPED.replace(/^rescue_stock = .*$/m, `rescue_stock = ${stock}`) });
    engine.log = []; engine.on((event) => { if (event.type === "log") engine.log.push(event.line); });
    engine.decks[0].playing = true; engine.step(COPIED_MS); both(engine);
    assert.ok(logged(engine, /BOTH_SHIFT.*OFF/)); assert.equal(engine.screenState().overlay?.name, sign, `rescue_stock = ${stock}`);
    if (sign) { const { w, h } = engine.screenState().overlay; assert.ok(w * h < 3000, `it is small: ${w} x ${h}`); }
    engine.player("stick", 0, 0); engine.step(8000); assert.equal(engine.snapshot().keep[0] === KEPT.ALONE, stock === "on");
  }
});
