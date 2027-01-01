/* SHIFT held shows what it does; SHIFT + the browse knob switches the screen (source/src/mods/menu/shift.c). The names on the
 * sheet are in its table only, so this file never repeats them.
 *
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import { boot, press, shift, withShift, openMenu, menuRow, turn, logged, hasModule, RELEASE, KEY, OP } from "./fixtures/sim.mjs";

const skip = fs.existsSync(new URL("../../source/src/mods/menu/shift.c", import.meta.url)) ? false : "this version of ExtendRR has no SHIFT sheet";
const views = !skip && hasModule("cdjview") ? false : "this version of ExtendRR has no views";
const PAD = 0x4117;
const start = async (more = "") => {
  const engine = await boot("", { config: `${RELEASE.replace("splash = explode", "splash = off").replace(/^(cdjview|visualiser|browser|view) = .*$/gm, "")}\n${more}` });
  engine.decks[0].playing = true; engine.step(1500);
  return engine;
};
const plane = (engine) => { const o = engine.screenState().overlay; return o ? `${o.x},${o.y} ${o.w}x${o.h}` : null; };
const isView = (engine) => { const o = engine.screenState().overlay; return !!o && o.w === 800 && o.h === 480; };
const said = (engine, what) => logged(engine).filter((line) => line.startsWith(what));
const keys = (engine) => Number(/(\d+) keys/.exec(said(engine, "SHIFT_SHEET").at(-1) ?? "0 keys")[1]);
const hold = (engine, ms = 800, channel = 1) => { shift(engine, true, channel); engine.step(ms); };
const letGo = (engine, channel = 1) => { shift(engine, false, channel); engine.step(60); };

test("SHIFT held for 0.6 s: a sheet, gone when it is let go; a shorter one and a combination show nothing", { skip }, async () => {
  const engine = await start();
  hold(engine, 500); assert.equal(plane(engine), null, "not yet"); engine.step(200); assert.ok(plane(engine), "now");
  assert.ok(keys(engine) >= 3); letGo(engine); assert.equal(plane(engine), null);
  hold(engine, 800, 2); assert.ok(plane(engine), "deck 2's SHIFT too"); letGo(engine, 2); assert.equal(plane(engine), null);
  hold(engine, 100); press(engine, PAD, 1); engine.step(1500); assert.equal(plane(engine), null, "another key first: a combination"); letGo(engine);
  hold(engine); assert.ok(plane(engine)); engine.key(PAD, 1, OP.DOWN); engine.step(60); assert.equal(plane(engine), null, "a key while it is there: gone"); engine.key(PAD, 1, OP.UP); engine.step(900);
  assert.equal(plane(engine), null, "and not again before SHIFT is let go"); letGo(engine);
  hold(engine, 25000); assert.equal(plane(engine), null, "a SHIFT that is never let go does not leave it there"); letGo(engine);
});

test("only what is on stands on the sheet, and shift_help = off means none", { skip }, async () => {
  const count = async (more) => { const engine = await start(more); hold(engine); const n = keys(engine); letGo(engine); return n; };
  const all = await count("");
  assert.equal(all - await count("slip = off\n"), 3, "MEMORY, DELETE and AUX"); assert.equal(all - await count("fxtime = off\n"), 1);
  assert.equal(await count("launch_bar = on\n") - all, 1); assert.equal(await count("tempo_glide = 16\n") - all, 1);
  const none = await start("shift_help = off\n"); hold(none, 2000); assert.equal(plane(none), null); letGo(none);
  assert.equal(await count("mods = off\n"), 1, "all mods off: only the way to the menu");
  for (const view of ["player", "cdj view", "vj view"]) {
    const engine = await start(`launch_bar = on\ntempo_glide = 16\nview = ${view}\n`); hold(engine);
    const o = engine.screenState().overlay; if (view === "player") assert.ok(o.y >= 0 && o.y + o.h <= 302 && o.x >= 0 && o.x + o.w <= 800, `${view}: above the times`); letGo(engine);
    assert.deepEqual(said(engine, "SHIFT_NO_ROOM"), []);
  }
});

test("LOAD to Deck 3 stands over the list, VINYL only while an extra deck runs, and a panel keeps the knob", { skip: skip || (hasModule("deckc") && hasModule("browse") && hasModule("beatx") ? false : "no extra decks, list or FX page") }, async () => {
  const words = (engine) => { hold(engine); const t = engine.menu.texts().filter((x) => !x.wide || x.text).map((x) => x.text); letGo(engine); return t; };
  const over = async (more) => { const engine = await start(`browser = mods\npreview = off\n${more}`); press(engine, KEY.BROWSE); engine.step(300); press(engine, KEY.KNOB); engine.step(300); press(engine, KEY.KNOB); engine.step(600); return words(engine); };
  assert.ok((await over("deckc_decks = 3 decks\n")).includes("Load on Deck 3")); assert.ok(!(await over("deckc_decks = 2 decks\n")).includes("Load on Deck 3"));
  assert.ok(!words(await start("deckc = off\n")).includes("Vinyl mode")); assert.ok(words(await start("deckc = mix\n")).includes("Vinyl mode"));
  const page = await start("view = cdj view\ntips = off\n"); hold(page); const before = keys(page); letGo(page);
  withShift(page, () => press(page, KEY.COLOR_ECHO, 1)); page.step(1500); const sheets = said(page, "SHIFT_SHEET").length, before_ = page.menu.texts().map((t) => t.text).join(); hold(page); assert.ok(before > 1); assert.equal(said(page, "SHIFT_SHEET").length, sheets, "the FX page stays: its last line says what SHIFT does there"); assert.ok(before_.includes("ECHO") && page.menu.texts().map((t) => t.text).join().includes("ECHO")); letGo(page);
});

test("over the song list it says what SHIFT does there", { skip: skip || (hasModule("browse") ? false : "no song list") }, async () => {
  const engine = await start("browser = mods\npreview = off\n"); press(engine, KEY.BROWSE); engine.step(300); press(engine, KEY.KNOB); engine.step(300); press(engine, KEY.KNOB); engine.step(600);
  const before = [...engine.screenState().overlay.pixels];
  hold(engine); assert.match(said(engine, "SHIFT_SHEET").at(-1) ?? "", /over the song list/); assert.deepEqual(said(engine, "SHIFT_NO_ROOM"), []);
  letGo(engine); engine.step(200); assert.deepEqual([...engine.screenState().overlay.pixels], before, "let go: the list as it was");
});

test("it gives way to the menu, and nothing of it opens over the menu", { skip }, async () => {
  const engine = await start();
  hold(engine); assert.ok(plane(engine)); press(engine, KEY.MENU); engine.step(100); assert.ok(engine.snapshot().menu.open); letGo(engine);
  const menu = plane(engine); hold(engine, 1500); assert.equal(plane(engine), menu, "the menu stays as it is"); letGo(engine);
  withShift(engine, () => press(engine, KEY.MENU)); engine.step(300); assert.equal(plane(engine), null);
  openMenu(engine); assert.ok(menuRow(engine, "SHIFT help")); press(engine, KEY.KNOB); press(engine, KEY.BACK); press(engine, KEY.BACK); press(engine, KEY.BACK); engine.step(300);
  assert.equal(plane(engine), null); hold(engine, 1500); assert.equal(plane(engine), null, "switched off in the menu"); letGo(engine);
});

test("SHIFT + turn: STOCK, CDJ VIEW, VJ VIEW; it stops at the ends, the first step always leads to another screen, and it opens when SHIFT is let go", { skip: views }, async () => {
  const engine = await start(), screen = () => said(engine, "SHIFT_SCREEN").at(-1);
  const go = (detents) => { hold(engine, 40); for (let i = 0; i < Math.abs(detents); i += 1) turn(engine, Math.sign(detents)); const box = plane(engine); letGo(engine); engine.step(1200); return box; };
  assert.ok(!isView(engine));
  assert.ok(go(1)); assert.ok(isView(engine)); assert.match(screen(), /CDJ VIEW rc=0 \(SHIFT let go\)/);
  if (hasModule("visualiser")) { go(5); assert.match(screen(), /VJ VIEW rc=0/); assert.ok(isView(engine)); }
  go(-9); assert.match(screen(), /STOCK rc=0/); assert.ok(!isView(engine), "the player's own screen again");
  go(-1); assert.match(screen(), hasModule("visualiser") ? /VJ VIEW rc=0 \(SHIFT let go\)/ : /CDJ VIEW rc=0 \(SHIFT let go\)/, "to the left on STOCK: around, never nothing"); assert.ok(isView(engine));
  go(1); assert.match(screen(), /STOCK rc=0 \(SHIFT let go\)/, "and to the right on the last one"); assert.ok(!isView(engine));
  hold(engine, 40); turn(engine, 1); press(engine, KEY.KNOB); engine.step(800); assert.match(screen(), /CDJ VIEW rc=0 \(PUSH\)/); assert.ok(isView(engine), "PUSH takes it too"); letGo(engine);
  const n = said(engine, "SHIFT_SCREEN").length;
  hold(engine, 40); turn(engine, -1); press(engine, PAD, 1); letGo(engine); engine.step(600);
  assert.equal(said(engine, "SHIFT_SCREEN").length, n, "another key: nothing is changed"); assert.ok(isView(engine));
});

test("a key that a view keeps for itself counts too: pads in VJ VIEW with SHIFT show no sheet", { skip: views || (hasModule("visualiser") ? false : "no VJ View") }, async () => {
  const engine = await start("view = vj view\n"); assert.ok(isView(engine));
  hold(engine, 200); press(engine, PAD, 1); engine.step(1500); assert.equal(said(engine, "SHIFT_SHEET").length, 0); letGo(engine);
  hold(engine); assert.equal(said(engine, "SHIFT_SHEET").length, 1); letGo(engine); engine.step(300); assert.ok(isView(engine), "and the view is back");
});

test("in the player's own lists the knob is the player's, with SHIFT too", { skip: views }, async () => {
  const engine = await start("browser = stock\n");
  hold(engine, 40); assert.equal(engine.key(KEY.KNOB, 0, OP.TURN, 1), true, "on the PLAY screen it is ours"); engine.step(40); turn(engine, -1); letGo(engine); engine.step(500);
  press(engine, KEY.BROWSE); engine.step(300); assert.notEqual(engine.menu.stockScreen(), "play");
  hold(engine, 40); assert.equal(engine.key(KEY.KNOB, 0, OP.TURN, 1), false); engine.step(60); assert.equal(plane(engine), null); letGo(engine);
});
