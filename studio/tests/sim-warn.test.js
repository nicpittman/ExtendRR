/* Whatever the player says is seen on every screen of ExtendRR (source/src/mods/warn): what only tells something stands in one strip over
 * our screen, in three grades; what asks or waits, and every number we do not know, brings the player's own picture to the front, and
 * then push and BACK are the player's. The table is the C file's own, so a new row is tested without an edit here. The numbers and
 * places of the words are the bench's business (tests/harness_warn.c), the queue is tests/host_warn_test.c's. */
import test from "node:test";
import assert from "node:assert/strict";
import { seek } from "../sim/deck.js";
import { boot, hasModule, source, logged, openMenu, menuRow, menuSet, press, shift, turn, withShift, KEY, OP, RELEASE } from "./fixtures/sim.mjs";

const skip = hasModule("warnings") && hasModule("cdjview") ? false : "this version of ExtendRR has no warnings of its own";
const INFO = 0, ATTENTION = 1, ERROR = 2;
const TABLE = skip ? [] : [...source("mods/warn/warn_text.c").matchAll(/\{ WT_(LINE|BOX|DECK),\s*(\d+), ([01]), (INFO|ATT|ERR),/g)].map(([, what, number, ours, grade]) => ({ what, number: Number(number), ours: ours === "1", grade: { INFO, ATT: ATTENTION, ERR: ERROR }[grade] }));
const OURS = TABLE.filter((m) => m.ours), ASKS = TABLE.filter((m) => !m.ours);
const PLACE = { LINE: 4, BOX: 3, DECK: 2 };
const put = (engine, m, on = true) => engine.menu.api.studio_says(PLACE[m.what], on ? m.number : 0);
const start = async (lines = "") => {
  const mine = lines.split("\n").map((line) => line.split(" = ")[0]).filter(Boolean);
  const engine = await boot("", { config: `${RELEASE.replace("splash = explode", "splash = off").replace(new RegExp(`^(${["view", ...mine].join("|")}) = .*$`, "gm"), "")}\n${lines}\n` });
  engine.step(9000); return engine;
};
const over = (engine) => engine.screenState().overlay;
/* the strip: a full line in one of the three colours, [grade, y], or null */
const COLOUR = [[232, 236, 240], [255, 190, 0], [255, 84, 72]].map(([r, g, b]) => ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
const strip = (engine) => {
  const o = over(engine); if (!o || o.w !== 800) return null;
  for (const [y, h] of [[0, 36], [456, 24]]) { if (y >= o.h) continue; const at = (y + 1) * 800, grade = COLOUR.indexOf(o.pixels[at]); if (grade < 0) continue; let same = 0; for (let x = 0; x < 800; x += 1) same += o.pixels[at + x] === COLOUR[grade] && o.pixels[(y + h - 2) * 800 + x] === COLOUR[grade]; if (same === 800) return [grade, y]; }
  return null;
};
const LIST = (engine) => { press(engine, KEY.BROWSE); engine.step(500); };
const ARCADE = (engine) => { openMenu(engine); assert.ok(menuRow(engine, "RR Arcade")); press(engine, KEY.KNOB); engine.step(2500); };
const FX = (engine) => { if (!over(engine)?.name?.startsWith("FX page")) withShift(engine, () => press(engine, KEY.COLOR_ECHO, 1)); engine.step(400); assert.match(over(engine)?.name ?? "", /^FX page/); };
/* name, settings, how to get there, where the strip is, does a deck's note stand at the deck itself */
const SCREENS = [
  ["CDJ View, stacked", "view = cdj view\ncdjview_layout = stacked", null, 456, true], ["CDJ View, double", "view = cdj view\ncdjview_layout = double", null, 456, true],
  ["CDJ View, single", "view = cdj view\ncdjview_layout = single", null, 456, true], ["CDJ View, vertical", "view = cdj view\ncdjview_layout = vertical", null, 456, true],
  ["VJ View", "view = vj view", null, 0, false], ["the menu over CDJ View", "view = cdj view", openMenu, 456, false], ["the menu over VJ View", "view = vj view", openMenu, 0, false],
  ["the song list", "view = cdj view\nbrowser = mods", LIST, 0, false], ["the song list over the player's own screen", "view = player\nbrowser = mods", LIST, 0, false],
  ...(hasModule("arcade") ? [["RR Arcade", "view = cdj view", ARCADE, 0, false]] : []), ...(hasModule("demo") ? [["the demo", "view = cdj view\ndemo = start", null, 456, false]] : []),
  ...(hasModule("fxpage") ? [["the small FX page over CDJ View", "view = cdj view", FX, 456, null], ["the FX page over the whole screen", "view = cdj view\nfx_page_size = full screen", FX, 0, false]] : []),
];
const open = (engine) => engine.snapshot().menu.open;
/* Over our song list only what cannot wait (warn_text.c, warn_text_now), and for six seconds */
const waits = (m) => m.grade < 2 && ![122, 306, 311, 312].includes(m.number);

for (const [name, lines, go, y, atDeck] of SCREENS) test(`${name}: everything the player says is in the strip, and our screen stays`, { skip }, async () => {
  const engine = await start(lines); go?.(engine); assert.equal(over(engine)?.w, 800, "our screen is up"); assert.equal(strip(engine), null, "nothing to say, no strip");
  const wasOpen = open(engine);
  for (const m of OURS) {
    if (name === "the demo" && m.what === "DECK" && m.grade > INFO) continue;                    /* it ends itself for a deck's error: below */
    if (wasOpen && !open(engine)) go(engine);                                             /* it closes by itself after a while without a key */
    put(engine, m); engine.step(250);
    if (go === LIST && waits(m)) assert.equal(strip(engine), null, `${m.number} can wait until the list is closed`);
    else if (atDeck && m.what === "DECK" && m.grade === INFO) assert.equal(strip(engine), null, `${m.number} stands at the deck`);
    else if (atDeck !== null || m.what !== "DECK" || m.grade > INFO) assert.deepEqual(strip(engine), [m.grade, y], `message ${m.number}`);
    engine.step(1200); assert.equal(over(engine)?.w, 800, `our screen stays for ${m.number}`); put(engine, m, false); engine.step(200); assert.equal(strip(engine), null, `${m.number} is over`);
  }
  assert.equal(logged(engine).filter((line) => /^MENU_WARNING/.test(line)).length, 0);
});

for (const [name, lines, go] of [...SCREENS, ["the menu over the player's own screen", "view = player", openMenu]]) test(`${name}: a question and a number we do not know are the player's, and so are push and BACK`, { skip }, async () => {
  const engine = await start(lines);
  for (const m of [...ASKS, { what: "LINE", number: 212 }, { what: "BOX", number: 331 }, { what: "BOX", number: 60000 }]) {
    if (go && !open(engine)) go(engine);
    assert.ok(over(engine), `${name} is up before ${m.number}`);
    put(engine, m); engine.step(500); assert.equal(over(engine), null, `${m.number}: nothing of ours is over it`); assert.equal(open(engine), false);
    for (const key of [KEY.KNOB, KEY.BACK]) { assert.equal(engine.key(key, 0, OP.DOWN), false, `${m.number}: ${key === KEY.BACK ? "BACK" : "push"} is the player's`); engine.step(30); engine.key(key, 0, OP.UP); engine.step(60); }
    assert.equal(engine.key(KEY.KNOB, 0, OP.TURN, 1), false, `${m.number}: the turn too`); assert.equal(over(engine), null, "and nothing came up with it");
    put(engine, m, false); engine.step(1600);
    if (name === "the demo") { engine.menu.api.studio_says(0, 0); return; }                  /* once is enough: a key has ended it */
  }
});

/* the same, with everything mixed: whatever stands, in any order, on any screen that is changed in between */
test("400 things in random order: a question is never under our picture, and what only tells something is never missing", { skip }, async () => {
  const engine = await start("view = cdj view\nbrowser = mods"); let seed = 20261224; const any = (n) => { seed = (Math.imul(seed, 1103515245) + 12345) >>> 0; return Math.floor((seed / 2 ** 32) * n); };
  const now = { LINE: null, BOX: null, DECK: null }, POOL = [...TABLE, { what: "LINE", number: 212, ours: false }, { what: "BOX", number: 777, ours: false }];
  let asked = 0, told = 0, covered = 0;
  for (let i = 0; i < 400; i += 1) {
    const what = ["LINE", "BOX", "DECK"][any(3)], m = any(5) < 3 ? POOL.filter((x) => x.what === what)[any(POOL.filter((x) => x.what === what).length)] : null;
    put(engine, m ?? { what, number: 0 }, Boolean(m)); now[what] = m;
    if (any(6) === 0) press(engine, KEY.BROWSE); else if (any(8) === 0) openMenu(engine); else if (any(8) === 0) withShift(engine, () => turn(engine, 1));
    engine.step(400 + any(1600));
    const asks = [now.LINE, now.BOX].some((x) => x && !x.ours), tells = [now.LINE, now.BOX, now.DECK].filter((x) => x?.ours && !(x.what === "DECK" && x.grade === INFO)), o = over(engine);
    if (asks) { asked += 1; assert.equal(o, null, `${i}: ${now.LINE?.number ?? "-"} / ${now.BOX?.number ?? "-"} is asked, and our ${o?.name} is over it`); }
    else if (o?.w === 800) { covered += 1; if ([now.LINE, now.BOX].some(Boolean) && o.name !== "browser") { told += 1; assert.ok(strip(engine), `${i}: ${tells.map((x) => x.number)} under our ${o.name}, and no strip`); } }
    else if (o && now.BOX) assert.fail(`${i}: our ${o.name} over the box ${now.BOX.number}`);
  }
  assert.ok(asked > 40 && told > 40 && covered > 110, `${asked} asked, ${told} told, ${covered} covered`);
});

test("a question that stood before: no menu, no list and no box of ours comes up over it", { skip }, async () => {
  for (const view of ["view = player", "view = cdj view"]) for (const on of ["on", "off"]) {
    const engine = await start(`${view}\nwarnings = ${on}\nbrowser = mods`);
    engine.menu.api.studio_says(3, 324); engine.step(400); assert.equal(over(engine), null);
    openMenu(engine); engine.step(400); assert.equal(over(engine), null, "SHIFT + MENU"); assert.equal(open(engine), false);
    engine.key(KEY.INFO, 0, OP.DOWN); engine.step(900); engine.key(KEY.INFO, 0, OP.UP); engine.step(200); assert.equal(over(engine), null, "INFO held");
    assert.equal(engine.key(KEY.BROWSE, 0, OP.DOWN), false, "BROWSE is the player's"); engine.key(KEY.BROWSE, 0, OP.UP); engine.step(400); assert.notEqual(over(engine)?.name, "browser");
    engine.key(KEY.BROWSE, 0, OP.DOWN); engine.key(KEY.BROWSE, 0, OP.UP);
    engine.menu.api.studio_says(3, 0); engine.step(700); openMenu(engine); engine.step(300); assert.equal(open(engine), true, "answered: the menu opens as always");
  }
});

test("warnings = off: every message brings the player's own picture to the front, on every screen", { skip }, async () => {
  for (const [name, lines, go] of SCREENS) {
    const engine = await start(`${lines}\nwarnings = off`);
    for (const m of [{ what: "LINE", number: 201 }, { what: "BOX", number: 314 }, { what: "BOX", number: 324 }]) {
      if (go && !open(engine)) go(engine);
      put(engine, m); engine.step(500); const o = over(engine); if (o?.name === "FX page" && m.what === "LINE") assert.ok(o.y >= 240, "the page is below the bar, the view above it is gone"); else assert.equal(o?.name ?? null, null, `${name}: ${m.number}`);      /* the name: a picture in the message takes all memory */
      put(engine, m, false); engine.step(1500); if (name === "the demo") break;
    }
  }
});

test("EMERGENCY LOOP names the deck and what to do, once, for as long as it holds; an error of the player goes before it", { skip }, async () => {
  const engine = await start("view = cdj view"), says = () => logged(engine).filter((line) => /^WARN the player says/.test(line));
  engine.menu.api.studio_says(2, 122); engine.menu.api.studio_says(3, 312); engine.step(300); assert.deepEqual(strip(engine), [ATTENTION, 456]);
  assert.deepEqual(says(), ["WARN the player says 122 on deck 2: EMERGENCY LOOP"], "the box says the same and is not told a second time");
  engine.step(60000); assert.deepEqual(strip(engine), [ATTENTION, 456]);
  engine.menu.api.studio_says(0, 205); engine.step(200); assert.deepEqual(strip(engine), [ERROR, 456]); engine.step(3000); engine.menu.api.studio_says(0, 0);
  engine.menu.api.studio_says(2, 122); engine.step(300); assert.deepEqual(strip(engine), [ATTENTION, 456]);
  engine.menu.api.studio_says(2, 0); engine.step(200); assert.equal(strip(engine), null);
});

test("the page Warnings: the switch for all of it and our own five, all on as they come", { skip }, async () => {
  const engine = await start("view = cdj view"); openMenu(engine);
  for (const [label, value] of [["Player messages", "ON"], ["Nothing loaded", "ON"], ["Recording room", "ON"], ["Master in the red", "ON"], ["Slow stick", "ON"], ["Plays, not heard", "OFF"], ["Player busy", "ON"]]) {
    assert.ok(menuRow(engine, label, "warnings"), label); assert.equal(engine.snapshot().menu.value, value, label);
    assert.equal(menuSet(engine, label), value === "ON" ? "OFF" : "ON", label); menuSet(engine, label); assert.equal(engine.snapshot().menu.value, value);
  }
});

test("NOTHING LOADED: at the end of a song with an empty deck beside it, on CDJ View and on the player's own screen; not with a song there", { skip }, async () => {
  for (const [lines, wanted] of [["view = cdj view\nwarn_next = on", true], ["view = player\nwarn_next = on", true], ["view = cdj view\nwarn_next = off", false], ["view = cdj view\nwarn_next = on\nfull = 1", false]]) {
    const engine = await start(lines), [a, b] = engine.decks;
    a.playing = true; b.playing = false; if (!/full/.test(lines)) { b.track = null; engine.menu.loadDeck(1, null); }
    engine.step(500); assert.equal(strip(engine), null, "with minutes to go: nothing");
    seek(a, a.track.seconds * 1000 - 25000); engine.step(3000);
    const o = over(engine), shown = o?.w === 800 ? strip(engine) !== null : o?.name === "warning line";
    assert.equal(Boolean(shown), wanted, lines);
  }
});

test("the box of the headroom test, the deck test and beatmatching: a question comes, and push and BACK are its answer; after it ours goes on", { skip }, async () => {
  const from = (label) => (engine) => { openMenu(engine); if (!menuRow(engine, label)) return false; press(engine, KEY.KNOB); engine.step(100); if (engine.snapshot().menu.page === "tests") press(engine, KEY.KNOB); else if (engine.snapshot().menu.editing) { turn(engine, 1); press(engine, KEY.KNOB); } engine.step(1200); return true; };
  for (const [name, lines, go] of [["headroom", "view = player", from("Headroom test")], ["headroom", "view = cdj view", from("Headroom test")], ["deck test", "view = player", from("Deck test")], ["beatmatching", "view = player\npractice = 1", null]]) {
    const engine = await start(lines); if (go && !go(engine)) continue;                      /* not in this version */
    if (open(engine)) { press(engine, KEY.BACK); engine.step(400); }
    const before = over(engine)?.name; if (!before) continue;
    const said = logged(engine).length; put(engine, { what: "BOX", number: 322 }); engine.step(400); { const o = over(engine); assert.ok(!o || o.y >= 202, `${name}: ${before} makes way: nothing of ours is on the player's box (y 132 to 200), but ${o?.name}`); }
    for (const key of [KEY.KNOB, KEY.BACK]) { assert.equal(engine.key(key, 0, OP.DOWN), false, `${name}: the player has it`); engine.step(30); assert.equal(engine.key(key, 0, OP.UP), false); engine.step(200); }
    assert.ok(!logged(engine).slice(said).some((line) => /^HEADROOM (run|not)|^DECKTEST (run|not)/i.test(line)), `${name}: neither started nor ended by it`);
    put(engine, { what: "BOX", number: 322 }, false); engine.step(900); assert.equal(over(engine)?.name, before, `${name} is back`);
  }
});
