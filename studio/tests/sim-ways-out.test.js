/* Out of every screen (source/src/mods/menu/home.c): the player's own list lies under ours and knows nothing of it. From wherever
 * somebody is, two presses of BROWSE or one SHIFT + BACK show the decks, and with Song list = ExtendRR nobody gets the player's list
 * who did not ask for it. The simulated player's screens go where the player's own code sends them (wasm/player.c), and come late.
 *
 * WALKS=<n> SEED=<n>: more, or one walk again.
 *
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import { boot, press, withShift, openMenu, menuRow, menuSet, turn, logged, hasModule, RELEASE, KEY, OP } from "./fixtures/sim.mjs";
import { SAMPLE_LIBRARY } from "../sim/library.js";

const here = fs.existsSync(new URL("../../source/src/mods/menu/home.c", import.meta.url)) || process.env.WAYS_OUT;
const skip = !here ? "this version of ExtendRR has no home.c" : hasModule("browse") && hasModule("cdjview") ? false : "no song list or no views";
const SLOW = 90, SETTLE = 560, USB1 = 0x0203, USB2 = 0x0204, TAG_TRACK = 0x420b, VIEWS = ["player", "cdj view", "vj view"];
const start = async (list, view = "player", more = "") => {
  const engine = await boot("", { config: `${RELEASE.replace("splash = explode", "splash = off").replace(/^(cdjview|visualiser|browser|view) = .*$/gm, "")}\nbrowser = ${list}\nview = ${view}\n${more}` });
  engine.decks[0].playing = true; engine.step(1500); engine.menu.api.studio_stock_slow(SLOW);
  return engine;
};
const tap = (engine, key, channel = 0, ms = 60) => { press(engine, key, channel, ms); engine.step(SETTLE); };
const withShiftTap = (engine, key) => { withShift(engine, () => tap(engine, key)); engine.step(SETTLE); };
const top = (engine) => engine.snapshot().overlay;
/* what somebody sees: "decks" (the player's PLAY screen, or a view that shows them), "ours", "menu", or the player's own screen */
const seen = (engine) => {
  if (engine.snapshot().menu.open) return top(engine) === "browser" ? "ours" : "menu";
  if (engine.menu.api.studio_stock_menu()) return "the player's menu";
  if (engine.menu.api.studio_lent()) return "a game";
  const at = engine.menu.stockScreen(); return at === "play" ? "decks" : `the player's ${at}`;
};
const OPEN = {                                                        /* ways to get somewhere */
  "nothing": () => {},
  "the player's list by a source button": (e) => tap(e, USB1),
  "TAG LIST": (e) => tap(e, KEY.TAG_LIST),
  "INFO": (e) => tap(e, KEY.INFO),
  "UTILITY": (e) => tap(e, KEY.MENU, 0, 700),
  "the player's menu": (e) => tap(e, KEY.MENU),
  "the player's menu over its list": (e) => { tap(e, USB1); tap(e, KEY.MENU); },
  "ours": (e) => tap(e, KEY.BROWSE),
  "ours over TAG LIST": (e) => { tap(e, KEY.TAG_LIST); tap(e, KEY.BROWSE); },
  "ours over INFO": (e) => { tap(e, KEY.INFO); tap(e, KEY.BROWSE); },
  "ours over UTILITY": (e) => { tap(e, KEY.MENU, 0, 700); tap(e, KEY.BROWSE); },
  "Up Next": (e) => withShiftTap(e, KEY.TAG_LIST),
  "Up Next over the player's list": (e) => { tap(e, USB2); withShiftTap(e, KEY.TAG_LIST); },
  "deep in ours": (e) => { tap(e, KEY.BROWSE); for (let i = 0; i < 3; i += 1) tap(e, KEY.KNOB); },
  "the arcade": (e) => { openMenu(e); menuSet(e, "RR Arcade", 1); e.step(1500); },
  "the menu": (e) => { openMenu(e); e.step(SETTLE); },
  "the menu over the player's list": (e) => { tap(e, USB1); openMenu(e); e.step(SETTLE); },
  "the menu over ours": (e) => { tap(e, KEY.BROWSE); openMenu(e); e.step(SETTLE); },
};

for (const list of ["mods", "stock"]) for (const view of VIEWS) {
  test(`Song list ${list}, ${view}: from each place at most two BROWSE, or one SHIFT + BACK, bring the decks`, { skip }, async () => {
    for (const [name, go] of Object.entries(OPEN)) for (const way of ["BROWSE", "SHIFT + BACK"]) {
      const engine = await start(list, view); go(engine); const from = seen(engine), did = [];
      if (way === "BROWSE") for (let i = 0; i < 2; i += 1) { tap(engine, KEY.BROWSE); did.push(seen(engine)); } else { withShiftTap(engine, KEY.BACK); did.push(seen(engine)); }
      assert.ok(did.includes("decks"), `${name} (${from}), ${way}: ${did.join(", ")}`);
      if (way === "SHIFT + BACK") { withShiftTap(engine, KEY.BACK); assert.equal(seen(engine), "decks", `${name}: once more changes nothing`); }
    }
  });
}

test("Song list = ExtendRR: BROWSE and BACK never show the player's list by themselves", { skip }, async () => {
  for (const view of VIEWS) {
    const engine = await start("mods", view);
    for (let i = 0; i < 4; i += 1) { tap(engine, KEY.BROWSE); assert.equal(seen(engine), i % 2 ? "decks" : "ours", `${view}, press ${i + 1}`); }
    openMenu(engine); engine.step(SETTLE); tap(engine, KEY.BROWSE); assert.equal(seen(engine), "ours", "with the menu open"); tap(engine, KEY.BROWSE); assert.equal(seen(engine), "decks");
    if (view !== "player") { tap(engine, KEY.BACK); assert.equal(seen(engine), "decks", "BACK in a view only says how to leave it"); }
    withShiftTap(engine, KEY.BACK); assert.equal(seen(engine), "decks"); withShiftTap(engine, KEY.BACK); assert.equal(seen(engine), "decks", "on the PLAY screen it does nothing");
    for (let i = 0; i < 12; i += 1) press(engine, KEY.BROWSE, 0, 30);      /* fast */
    engine.step(600); assert.match(seen(engine), /ours|decks/);
  }
});

test("a song loaded, a warning and a stick that goes: the list closes or stays, and BROWSE is still ours", { skip }, async () => {
  const engine = await start("mods", "vj view");
  tap(engine, KEY.BROWSE); for (let i = 0; i < 4 && seen(engine) === "ours"; i += 1) tap(engine, KEY.KNOB);
  tap(engine, KEY.LOAD, 2); if (seen(engine) === "ours") tap(engine, KEY.BROWSE); assert.equal(seen(engine), "decks");
  tap(engine, KEY.BROWSE); engine.menu.api.studio_says(0, 201); engine.step(SETTLE); assert.equal(seen(engine), "ours", "a warning is told in our strip, the list stays"); engine.menu.api.studio_says(0, 0); engine.step(SETTLE);
  tap(engine, KEY.BROWSE); assert.equal(seen(engine), "decks"); tap(engine, KEY.BROWSE); assert.equal(seen(engine), "ours");
});

test("all mods off: every key is the player's; on again with its list up: no circle", { skip }, async () => {
  const engine = await start("mods", "player", "mods = off\n");
  tap(engine, KEY.BROWSE); assert.equal(seen(engine), "the player's BROWSE"); withShiftTap(engine, KEY.BACK); assert.equal(seen(engine), "the player's BROWSE", "BACK is the player's BACK");
  openMenu(engine); assert.ok(menuRow(engine, "All mods")); press(engine, KEY.KNOB); engine.step(1500); withShift(engine, () => press(engine, KEY.MENU)); engine.step(SETTLE);
  assert.equal(seen(engine), "the player's BROWSE"); tap(engine, KEY.BROWSE); assert.equal(seen(engine), "decks"); tap(engine, KEY.BROWSE); assert.equal(seen(engine), "ours"); tap(engine, KEY.BROWSE); assert.equal(seen(engine), "decks");
});

test("24 December, on the player: the arcade, TAG TRACK, BACK, INFO, and then BROWSE again and again", { skip: skip || (hasModule("arcade") ? false : "no arcade") }, async () => {
  for (const view of VIEWS) {
    const engine = await start("mods", view), openArcade = () => { openMenu(engine); menuSet(engine, "RR Arcade", 1); engine.step(1500); };
    openArcade(); assert.equal(seen(engine), "a game");
    for (const key of [TAG_TRACK, KEY.BACK]) {      /* BACK on the first page is the way out, so it comes last */
      assert.ok(engine.key(key, 0, OP.DOWN), "not for the player under it"); engine.step(60); engine.key(key, 0, OP.UP); engine.step(SETTLE); }
    assert.equal(engine.menu.stockScreen(), "play", "BACK opened its list here"); tap(engine, KEY.INFO);
    for (let i = 0; i < 6; i += 1) { tap(engine, KEY.BROWSE); assert.equal(seen(engine), i % 2 ? "decks" : "ours", `${view}, press ${i + 1}`); }
    /* and with the player's list there all the same */
    openArcade(); withShiftTap(engine, KEY.BACK); assert.equal(seen(engine), "decks", "SHIFT + BACK out of a game"); tap(engine, USB1); assert.equal(seen(engine), "the player's BROWSE");
    tap(engine, KEY.BROWSE); assert.equal(seen(engine), "decks"); tap(engine, KEY.BROWSE); assert.equal(seen(engine), "ours"); tap(engine, KEY.BROWSE); assert.equal(seen(engine), "decks");
  }
});

/* ---- both SHIFT keys: all mods off, and back ---- */
const both = (engine, ms = 560) => { for (const c of [1, 2]) engine.key(KEY.SHIFT, c, OP.DOWN); engine.step(ms); for (const c of [2, 1]) engine.key(KEY.SHIFT, c, OP.UP); engine.step(100); };
const threw = (engine) => logged(engine).filter((line) => line.startsWith("BOTH_SHIFT")).map((line) => /ON|OFF/.exec(line)[0]);

test("both SHIFT keys for half a second: the player as it was, from everywhere, and once more all is back", { skip }, async () => {
  for (const view of VIEWS) for (const [name, go] of Object.entries(OPEN)) {
    const engine = await start("mods", view); go(engine); const under = engine.menu.stockScreen(); both(engine);
    assert.deepEqual(threw(engine), ["OFF"], name); assert.ok(!engine.snapshot().menu.open, name); assert.equal(engine.screenState().overlay?.name, "mods off", `${name}: it says so`);
    engine.step(4500); assert.ok(!engine.screenState().overlay, `${name}, ${view}: nothing of ours is left`); assert.ok(!engine.menu.api.studio_lent()); assert.equal(engine.menu.stockScreen(), under, "the player's own screen as it was");
    for (const key of [KEY.BACK, TAG_TRACK]) assert.equal(engine.key(key, 0, OP.DOWN), false, "every key is the player's"); engine.key(KEY.BACK, 0, OP.UP); engine.key(TAG_TRACK, 0, OP.UP); engine.step(SETTLE);
    if (engine.menu.stockScreen() !== "play") for (let i = 0; i < 2 && engine.menu.stockScreen() !== "play"; i += 1) tap(engine, KEY.BROWSE);
    both(engine); assert.deepEqual(threw(engine), ["OFF", "ON"]); assert.equal(engine.screenState().overlay?.name, "mods on"); engine.step(5000);
    assert.equal(engine.screenState().overlay !== null, view !== "player", `${name}: ${view} is back`); tap(engine, KEY.BROWSE); assert.equal(seen(engine), "ours");
  }
});

test("both SHIFT keys: not by accident", { skip }, async () => {
  const engine = await start("mods", "cdj view"), down = (...c) => c.forEach((x) => engine.key(KEY.SHIFT, x, OP.DOWN)), up = (...c) => c.forEach((x) => engine.key(KEY.SHIFT, x, OP.UP));
  both(engine, 440); down(1); engine.step(3000); up(1); down(2); engine.step(300); down(1); engine.step(300); up(1, 2); engine.step(300); assert.deepEqual(threw(engine), [], "too short, one alone, both together too short");
  const other = [[KEY.PAD1, 1, OP.DOWN], [KEY.PLAY, 1, OP.DOWN], [KEY.JOG, 1, OP.TURN], [KEY.JOG_TOUCH, 2, OP.DOWN], [KEY.KNOB, 0, OP.TURN], [KEY.AUX_LEVEL, 0, OP.ABSOLUTE], [KEY.LEVEL_DEPTH, 0, OP.ABSOLUTE], [KEY.TAG_LIST, 0, OP.DOWN]];
  for (const [id, c, op] of other) for (const when of ["before", "between", "after"]) {
    const it = await start("mods"), key = () => { it.key(id, c, op, 300); it.step(20); if (op === OP.DOWN) it.key(id, c, OP.UP); };
    it.key(KEY.SHIFT, 1, OP.DOWN); it.step(50); if (when === "before") key(); it.key(KEY.SHIFT, 2, OP.DOWN); it.step(100); if (when !== "before") key(); it.step(when === "after" ? 3000 : 900); assert.deepEqual(threw(it), [], `${id.toString(16)} ${when}`);
    for (const x of [1, 2]) it.key(KEY.SHIFT, x, OP.UP); it.step(300); if (it.snapshot().menu.open) tap(it, KEY.BROWSE); both(it); assert.deepEqual(threw(it), ["OFF"], "let go and held again: it works");
  }
  down(1, 2); engine.step(6000); assert.deepEqual(threw(engine), ["OFF"], "held for ever: once"); up(1); down(1); engine.step(2000); up(1, 2); assert.equal(threw(engine).length, 2, "one let go and pressed again counts as a new hold");
});

/* ---- all of it in any order ---- */
test("random walks: from any state at most two BROWSE or one SHIFT + BACK bring the decks", { skip }, async () => {
  const first = Number(process.env.SEED ?? 1), walks = Number(process.env.WALKS ?? (process.env.SEED ? 1 : 12));
  let checks = 0; const from = {};
  for (let seed = first; seed < first + walks; seed += 1) {
    let r = Math.imul(seed, 2654435761) >>> 0; const rnd = (n) => { r = (Math.imul(r, 1664525) + 1013904223) >>> 0; return Math.floor((r / 4294967296) * n); }, pick = (a) => a[rnd(a.length)];
    const engine = await start(rnd(4) ? "mods" : "stock", pick(VIEWS)), did = [], api = engine.menu.api;
    const mods = () => /ON\b/.test(logged(engine).filter((line) => /^MENU_SET All mods -> |^BOTH_SHIFT/.test(line)).at(-1) ?? "ON");      /* a push anywhere in the menu may have changed it */
    const key = (id, ch, op, v = 0) => engine.key(id, ch, op, v), quick = (id, c = 0, ms = 15 + rnd(90)) => { key(id, c, OP.DOWN); engine.step(ms); key(id, c, OP.UP); engine.step(rnd(3) ? 15 + rnd(60) : 200 + rnd(400)); };
    const MOVES = {
      browse: () => quick(KEY.BROWSE), "browse twice": () => { quick(KEY.BROWSE); quick(KEY.BROWSE); }, back: () => quick(KEY.BACK), taglist: () => quick(KEY.TAG_LIST), info: () => quick(KEY.INFO), "info held": () => quick(KEY.INFO, 0, 600),
      menu: () => quick(KEY.MENU), "menu held": () => quick(KEY.MENU, 0, 500), usb1: () => quick(USB1), usb2: () => quick(USB2), push: () => quick(KEY.KNOB), turn: () => key(KEY.KNOB, 0, OP.TURN, pick([1, -1, 1, 5])), load: () => quick(KEY.LOAD, 1 + rnd(2)),
      "loaded by the player": () => engine.load(rnd(2), pick(SAMPLE_LIBRARY.tracks).id), "tag track": () => quick(TAG_TRACK),
      "shift menu": () => withShift(engine, () => quick(KEY.MENU)), "shift taglist": () => withShift(engine, () => quick(KEY.TAG_LIST)), "shift browse": () => withShift(engine, () => quick(KEY.BROWSE)), "shift back": () => withShift(engine, () => quick(KEY.BACK), 1 + rnd(2)),
      "shift turn": () => withShift(engine, () => { engine.step(40); key(KEY.KNOB, 0, OP.TURN, pick([1, -1])); engine.step(40); }), "shift push": () => withShift(engine, () => quick(KEY.KNOB)), "shift held": () => withShift(engine, () => engine.step(900)),
      says: () => { api.studio_says(rnd(3), pick([200, 201, 306, 106])); engine.step(rnd(500)); for (const w of [0, 1, 2]) api.studio_says(w, 0); }, wait: () => engine.step(rnd(1500)),
      "both shift": () => both(engine, 300 + rnd(500)),
      mods: () => { openMenu(engine); if (engine.snapshot().menu.open && menuRow(engine, "All mods")) { press(engine, KEY.KNOB); engine.step(900); } },
      arcade: () => { openMenu(engine); if (engine.snapshot().menu.open) { menuSet(engine, "RR Arcade", 1); engine.step(600); } },
      "song list": () => { openMenu(engine); if (engine.snapshot().menu.open && menuRow(engine, "Song list")) { press(engine, KEY.KNOB); engine.step(200); } },
    };
    for (let n = 0; n < 220; n += 1) {
      const move = pick(Object.keys(MOVES)); did.push(move); MOVES[move](); engine.step(rnd(40));
      if (rnd(5)) continue;
      engine.step(SETTLE);
      if (engine.menu.blocked.size) assert.fail(`seed ${seed}: the code of ${[...engine.menu.blocked]} stopped`);
      const was = seen(engine), way = mods() && rnd(2) ? "SHIFT + BACK" : "BROWSE", got = []; from[was] = (from[was] ?? 0) + 1; checks += 1;
      if (way === "SHIFT + BACK") { withShiftTap(engine, KEY.BACK); got.push(seen(engine)); }
      else for (let i = 0; i < 2 && !got.includes("decks"); i += 1) { tap(engine, KEY.BROWSE); got.push(seen(engine)); }
      did.push(`[${way}]`);
      assert.ok(got.includes("decks"), `seed ${seed}, from ${was} by ${way}: ${got.join(", ")}. Last: ${did.slice(-14).join(", ")}`);
    }
    assert.deepEqual(logged(engine).filter((line) => /MENU_RELEASED/.test(line)), [], `seed ${seed}`);
  }
  if (process.env.WALKS) console.log(`${walks} walks, ${checks} checks, from: ${JSON.stringify(from)}`);
});
