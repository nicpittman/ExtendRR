/* The MODS menu's pages, through the production C, in both looks: the first page's order and where the cursor starts,
 * every row of every page used with every choice it has (nothing test6's menu could set is gone), and how few
 * movements it takes to change the screen. A row whose module is not in this version is not there. */
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import { boot, press, openMenu, menuRow, menuSet, withShift, shift, turn, logged, hasModule, RELEASE, KEY, OP, source } from "./fixtures/sim.mjs";
import { MENU_PAGES } from "../sim/menu-host.js";

const LOOKS = ["professional", "original"], VIEWS = hasModule("cdjview") && hasModule("visualiser");
const start = async (lines = "") => {
  const mine = lines.split("\n").map((line) => line.split(" = ")[0]).filter(Boolean);
  const engine = await boot("", { config: `${RELEASE.replace("splash = explode", "splash = off").replace(new RegExp(`^(${["view", ...mine].join("|")}) = .*$`, "gm"), "")}\n${lines}` });
  engine.step(1500);
  return engine;
};
const menu = (engine) => { const now = engine.snapshot().menu; return { ...now, label: now.id }; };
const rowsOf = (engine, page) => engine.menu.menuIds(MENU_PAGES.indexOf(page)).filter(Boolean);      /* by the names of settings.c, which the log has too */
const reopen = (engine) => { if (!menu(engine).open) { engine.step(500); openMenu(engine); engine.step(100); } };
const hold = (engine) => { engine.key(KEY.INFO, 0, OP.DOWN); engine.step(600); engine.key(KEY.INFO, 0, OP.UP); engine.step(100); };

/* Row of the first page -> what it needs. In this order; then the groups, under ALL SETTINGS. The Original look stays as it was released, without Player settings. */
const FIRST = [["Screen", "cdjview"], ["Number of decks", "deckc"], ["Style", "cdjview"], ["Beat FX", "rrfx"], ["Color FX", "colorfx"], ["Loading"], ["All mods"]];
const GROUPS = [["Display"], ["Songs"], ["Decks"], ["Pads and cues"], ["Effects"], ["Auto"], ["Safety"], ["Fun"], ["Player settings"], ["Help"], ["Logs and tests"]];

for (const look of LOOKS) test(`${look}: the first page, always in this order, what changes in a set on one screen, and the cursor starts on top`, async () => {
  const engine = await start(`menu_style = ${look}\n`), there = (list) => list.filter(([label, module]) => (!module || hasModule(module)) && (look !== "original" || label !== "Player settings")).map(([label]) => label);
  openMenu(engine); const top = there(FIRST), first = [...top, ...there(GROUPS)];
  assert.deepEqual(rowsOf(engine, "main"), first);
  assert.ok(top.length <= 7 && top.at(-1) === "All mods", "the first page ends with All mods");
  assert.equal(menu(engine).label, first[0]);
  const seen = [menu(engine).label];
  for (let i = 0; i < 30; i += 1) { turn(engine, 1); if (menu(engine).label !== seen.at(-1)) seen.push(menu(engine).label); }
  assert.deepEqual(seen, first, "Style too, with no view on: it says why it is empty");
  assert.equal(menuSet(engine, "All mods"), "OFF"); engine.step(700);
  assert.deepEqual(rowsOf(engine, "main"), ["All mods", "Save log", "Info"]);
  press(engine, KEY.BACK); openMenu(engine); assert.deepEqual([menu(engine).label, menu(engine).value], ["All mods", "OFF"], "with the mods off: on the switch");
  press(engine, KEY.KNOB); engine.step(700); assert.deepEqual(rowsOf(engine, "main"), first);
  if (!hasModule("deckc")) return;
  assert.ok(menuRow(engine, "Number of decks")); assert.equal(menu(engine).value, "3", "as shipped");
  for (const [by, decks] of [[1, "4"], [-2, "2"], [1, "3"]]) { assert.equal(menuSet(engine, "Number of decks", by), decks); engine.step(2500); assert.deepEqual(rowsOf(engine, "main"), first, `${decks} decks: the same page`); }
});

for (const look of LOOKS) test(`${look}: the first menu page shows the mod version, whole and beside its own title`, async () => {
  const version = source("core/xrr.h").match(/^#define XRR_VERSION\s+"([^"]+)"/m)[1];
  const engine = await start(`menu_style = ${look}\nmenu_size = small\n`);
  openMenu(engine);
  const versionTexts = engine.menu.texts().filter(({ text }) => text === `v${version}`);
  if (look === "original") {
    /* Its 5x7 pixel font deliberately does not go through src/ui's text recorder: the native Original-look pixels cover it. */
    assert.equal(versionTexts.length, 0);
    return;
  }
  assert.deepEqual(versionTexts.map(({ text, cut }) => [text, Boolean(cut)]), [[`v${version}`, false]]);
  assert.ok(versionTexts[0].x > 0 && versionTexts[0].x + versionTexts[0].w < versionTexts[0].wide);
  menuRow(engine, "Menu size");
  menuSet(engine, "Menu size", 1);
  menuRow(engine, "Screen", "main");
  const again = engine.menu.texts().filter(({ text }) => text === `v${version}`);
  assert.deepEqual(again.map(({ text, cut }) => [text, Boolean(cut)]), [[`v${version}`, false]]);
});

for (const size of ["small", "full screen"]) test(`${size}: the title names both pages and BACK names the next step`, async () => {
  const engine = await start(`menu_style = professional\nmenu_size = ${size}`);
  openMenu(engine);
  const check = (parent, page, back) => {
    engine.step(300);
    const texts = engine.menu.texts();
    const header = texts.filter(t => t.y < 32).sort((a, b) => a.x - b.x);
    if (parent) assert.deepEqual(header.slice(0, 2).map(t => t.text.toLowerCase()), [parent, page]);
    const hint = texts.find(t => t.text.startsWith("BACK: "));
    assert.equal(hint?.text, `BACK: ${back}`);
    assert.ok(!hint.cut && hint.x + hint.w <= hint.wide);
  };
  check(null, "menu", "decks");
  assert.ok(menuRow(engine, "Tests", "logs and tests"));
  check("menu", "advanced", "menu");
  press(engine, KEY.KNOB);
  check("advanced", "tests", "advanced");
  press(engine, KEY.BACK);
  assert.equal(menu(engine).page, "logs and tests");
  assert.ok(menuRow(engine, "Menu style", "this menu"));
  press(engine, KEY.KNOB);
  check("setup and help", "menu and tips", "cancel");
  press(engine, KEY.BACK);
  check("setup and help", "menu and tips", "setup and help");
  press(engine, KEY.INFO);
  check("menu and tips", "guide", "menu and tips");
  press(engine, KEY.BACK);
  assert.deepEqual([menu(engine).page, menu(engine).label], ["this menu", "Menu style"]);
  assert.ok(menuRow(engine, "Screen", "main"));
  press(engine, KEY.INFO);
  check("menu", "guide", "menu");
  press(engine, KEY.BACK);
  assert.deepEqual([menu(engine).page, menu(engine).label], ["main", "Screen"]);
});

test("Loading shows the player's settings and opens its controls", async () => {
  const engine = await start(""); openMenu(engine);
  assert.ok(menuRow(engine, "Loading", "main"));
  assert.match(engine.menu.texts().map(({ text }) => text).join(" "), /Autoplay (ON|OFF), Load lock (ON|OFF)/);
  press(engine, KEY.KNOB);
  assert.deepEqual(rowsOf(engine, "loading"), ["Autoplay", "Load lock", "Songs start at", "Hot cue load", "Auto cue deck 1", "Auto cue deck 2", "Auto cue level", "Trim helper"]);
  press(engine, KEY.BACK);
  assert.equal(menu(engine).label, "Loading");
});

/* What belongs to the screen you are in is one press away, and BACK leads to where you came from */
for (const look of LOOKS) test(`${look}: the settings of the view that is on stand on the first page, below Style`, { skip: !VIEWS && "this version has no views" }, async () => {
  for (const [view, door, other] of [["cdj view", "CDJ View", "VJ View"], ["vj view", "VJ View", "CDJ View"]]) {
    const engine = await start(`menu_style = ${look}\nview = ${view}\n`); openMenu(engine);
    const rows = rowsOf(engine, "main"); assert.deepEqual(rows.slice(0, 4), ["Screen", "Number of decks", "Style", door]); assert.ok(!rows.includes(other), "the other one is not here"); const below = rowsOf(engine, "display"); assert.ok(below.includes(door) && below.includes(other), "Screen has both");
    for (let i = 0; i < 3; i += 1) turn(engine, 1); assert.equal(menu(engine).row, 3); press(engine, KEY.KNOB); assert.equal(menu(engine).page, view);
    press(engine, KEY.BACK); assert.deepEqual([menu(engine).page, menu(engine).row], ["main", 3]);
    assert.ok(menuRow(engine, door, "display")); press(engine, KEY.KNOB); assert.equal(menu(engine).page, view); press(engine, KEY.BACK);
    assert.deepEqual([menu(engine).page, menu(engine).row], ["display", below.indexOf(door)], "through the one in Screen: back to that one");
  }
});

test("MENU held opens Player settings, and BACK there leads to its row", async () => {
  const engine = await start("menu_style = professional\n"); openMenu(engine); withShift(engine, () => press(engine, KEY.MENU)); engine.step(300);
  shift(engine, true); engine.key(KEY.MENU, 0, OP.DOWN); shift(engine, false); engine.step(600); engine.key(KEY.MENU, 0, OP.UP); engine.step(100);
  assert.deepEqual([menu(engine).open, menu(engine).page], [true, "player settings"]); press(engine, KEY.BACK); assert.deepEqual([menu(engine).page, menu(engine).label], ["main", "Player settings"]);
});
for (const opens of ["first page", "last place"]) test(`HOLD MENU is a visit, menu_opens = ${opens}: the next MENU opens ${opens === "first page" ? "on the first page" : "where the menu was before"}`, async () => {
  const engine = await start(`menu_opens = ${opens}\n`), at = () => [menu(engine).page, menu(engine).label], top = rowsOf(engine, "main")[0];
  const visit = () => { shift(engine, true); engine.key(KEY.MENU, 0, OP.DOWN); shift(engine, false); engine.step(600); engine.key(KEY.MENU, 0, OP.UP); engine.step(100); assert.equal(menu(engine).page, "player settings"); press(engine, KEY.MENU); engine.step(300); };
  visit(); openMenu(engine); assert.deepEqual(at(), ["main", top], "never opened before: on top");
  menuRow(engine, "Zoom"); const was = opens === "first page" ? ["main", top] : at(); press(engine, KEY.MENU); engine.step(300);
  visit(); visit(); openMenu(engine); assert.deepEqual(at(), was, "also after two visits");
  press(engine, KEY.MENU); engine.step(300); openMenu(engine); assert.deepEqual(at(), was);
});

/* As shipped the menu always opens at its top, whatever closed it and wherever it was. What goes back to its place is only the menu that made way for a page of the player's */
for (const look of LOOKS) test(`${look}: as shipped MENU opens on the first page, on its first row, wherever the menu was left`, async () => {
  const engine = await start(`menu_style = ${look}\n`), at = () => [menu(engine).page, menu(engine).label], top = ["main", rowsOf(engine, "main")[0]];
  openMenu(engine); assert.deepEqual(at(), top); assert.ok(menuRow(engine, "Menu opens")); assert.equal(menu(engine).value, "FIRST PAGE"); press(engine, KEY.MENU); engine.step(300);
  for (const [label, page] of [["Keys", "display"], ["Zoom", "cdj view"], ["Menu style", "this menu"], ["Fun", "main"]]) for (const open of [openMenu, hold]) {
    openMenu(engine); assert.ok(menuRow(engine, label, page), label); press(engine, KEY.MENU); engine.step(300); assert.equal(menu(engine).open, false);
    open(engine); engine.step(100); assert.deepEqual(at(), top, `${label}, ${open === hold ? "INFO held" : "SHIFT + MENU"}`); press(engine, KEY.MENU); engine.step(300);
  }
});

test("the menu that made way for a page of the player's comes back in its place, the next MENU opens on top again", async () => {
  const engine = await start("screen_keys = extendrr\n"), at = () => [menu(engine).page, menu(engine).label], tap = () => { press(engine, KEY.MENU); engine.step(400); };
  tap(); assert.ok(menuRow(engine, "UTILITY", "player settings")); const was = at(); press(engine, KEY.KNOB); engine.step(1000);
  assert.deepEqual([menu(engine).open, engine.menu.stockScreen()], [false, "UTILITY"], "the player's own page has the screen");
  tap(); engine.step(1200); assert.deepEqual([menu(engine).open, ...at()], [true, ...was]); tap(); assert.equal(menu(engine).open, false);
  tap(); assert.deepEqual([menu(engine).open, ...at()], [true, "main", rowsOf(engine, "main")[0]]);
});

/* menu_opens = last place. Closed by itself or by a key, and opened again: the same page and row, so the next change is one press away */
for (const look of LOOKS) test(`${look}: menu_opens = last place: the menu opens again where it was left, and on its first page once that is set`, async () => {
  const engine = await start(`menu_style = ${look}\nmenu_opens = last place\n`), at = () => [menu(engine).page, menu(engine).label], top = rowsOf(engine, "main")[0];
  const again = (label, why, close = () => press(engine, KEY.MENU)) => {
    const was = (menuRow(engine, label), at());
    assert.equal(was[1], label); close(); engine.step(300);
    if (menu(engine).open) press(engine, KEY.MENU);
    assert.equal(menu(engine).open, false, why); engine.step(300); hold(engine);
    assert.deepEqual(at(), was, why);
  };
  openMenu(engine); assert.deepEqual(at(), ["main", top], "the first time: on top");
  const source = () => { press(engine, KEY.SOURCE_LAST - 1); engine.step(300); press(engine, KEY.BROWSE); },      /* and out of the player's list again */
     load = () => { press(engine, KEY.LOAD, 1); engine.step(300); assert.equal(menu(engine).open, true, "LOAD leaves it"); };
  again("Keys", "after a LOAD", load); again("Zoom", "a source button closed it", source); again("Beat FX", "BACK closed it", () => press(engine, KEY.BACK)); again("Screenshot", "five minutes later", () => { press(engine, KEY.MENU); engine.step(320000); });
  press(engine, KEY.BACK); assert.deepEqual(at(), ["main", "Logs and tests"], "BACK goes up as usual");
  if (VIEWS) {
    again("Screen", "a view closed it", () => { press(engine, KEY.KNOB); turn(engine, 1); press(engine, KEY.KNOB); });
    assert.equal(menu(engine).value, "CDJ VIEW"); press(engine, KEY.KNOB); turn(engine, -1); press(engine, KEY.KNOB); engine.step(300);
    assert.equal(menu(engine).value, "STOCK", "the second change: press, turn, press");
    menuSet(engine, "Screen", 2); engine.step(500); hold(engine); assert.equal(menuRow(engine, "Style"), true); press(engine, KEY.BACK);
    withShift(engine, () => press(engine, KEY.BACK)); engine.step(500); hold(engine); assert.deepEqual(at(), ["main", "Screen"], "return to Screen when Style is unavailable");
  }
  if (hasModule("practice")) { again("Beatmatching", "practice closed it", () => { press(engine, KEY.KNOB); turn(engine, 1); press(engine, KEY.KNOB); }); assert.equal(menuSet(engine, "Beatmatching", -5), "OFF"); }
  again("Keys", "before All mods");
  menuSet(engine, "All mods"); engine.step(700); assert.equal(menu(engine).value, "OFF"); again("All mods", "with the mods off"); press(engine, KEY.KNOB); engine.step(700);
  assert.deepEqual([menu(engine).label, menu(engine).value], ["All mods", "ON"]); again("Keys", "and on again");
  assert.equal(menuSet(engine, "Menu opens"), "FIRST PAGE"); press(engine, KEY.MENU); engine.step(300); hold(engine); assert.deepEqual(at(), ["main", top], "FIRST PAGE");
  assert.equal(menuSet(engine, "Menu opens"), "LAST PLACE"); press(engine, KEY.MENU); engine.step(300); hold(engine); assert.deepEqual(at(), ["this menu", "Menu opens"], "and LAST PLACE again");
});

/* What test6's menu could set (Settings, Extras and the pages behind them; Needle Lock did nothing and is gone, so is the picture LAVA, LIZARD has a row of its own in Fun, and CDJ View always has its phase meter), by its name in ExtendRR.txt; cdjview and
 * visualiser are view, cdjview_layout and vj_picture now. And its rows that were no setting by name. */
const TEST6 = {
  menu_style: "original|professional", menu_alpha: "255|235|215|195|175|155|135", playhead: "centre|left", fxtime: "off|on", parameter: "off|on", fxeq: "off|on",
  slip: "off|on", jump: "off|on", stems: "off|on", flac: "off|on", keep_songs: "off|on", mixer: "off|on", browse: "off|on", cpu_log: "off|on", log_usb: "off|on", debug: "off|on",
  view: "player|cdj view|vj view", cdjview_layout: "stacked|double|single|vertical", cdjview_other: "off|on", cdjview_phrase: "off|on", cdjview_meter: "off|slide", cdjview_zoom: "normal|1 bar|2 bars|4 bars|8 bars|16 bars|32 bars|64 bars|whole song",
  vj_sense: "low|normal|high|max", vj_picture: "auto|aurora|lasers|pulsar|kaleido|tunnel|terrain|swarm|ring|wormhole|vortex|prism|nebula|ripple|hyper|hive|julia|crystal", vj_tracks: "off|on", vj_decks: "off|on", vj_lizard: "off|on", vj_pads: "playing|deck1|deck2|off", bar_numbers: "off|on",
  tempo_ranges: "off|4,8,16,50|3,6,10,16|8,16,32,100", tempo_own: "off|1|100", set_list: "off|on", set_timer: "off|on|30|45|60|90|120", launch_bar: "off|on",
  tempo_glide: "off|8|16|32|64", tempo_guard: "off|10|30|60", pad_lights: "off|beat|chase|show|colour", practice: "off|1|2|3|4|5", headroom: "run", mods: "off|on",
};
const MODULE = { tempo_own: "tempo_ranges", set_timer: "set_list", playhead: "screen", practice: "practice", headroom: "headroom" };
const has = (key) => (/^(view|cdjview_)/.test(key) ? hasModule("cdjview") : /^vj_/.test(key) ? hasModule("visualiser") : /^(menu_|cpu_|debug|mods)/.test(key) || hasModule(MODULE[key] ?? key));
const TEST6_LIVE = {
  "Number of decks": ["2", "3", "4"], "Beat FX": ["STOCK", "BANK 2", "BANK 3", "BANK 4", "MY BANK"], "Beat FX now": ["STOCK", "REVERB", "TRANS", "ROLL", "FLANGER", "ECHO", "DELAY", "SPIRAL", "PITCH"], "Color FX": ["STOCK", "BANK 1", "BANK 2", "BANK 3", "BANK 4"], Waveform: ["STOCK", "3-BAND", "BASS", "LOUDNESS"],
  "Song list": ["STOCK", "EXTENDRR"], "All screens": ["EXTENDRR", "STOCK"], "Replace Beat FX": ["OFF", "BACKSPIN", "REV ROLL"], Keys: ["AS EXPORTED", "CAMELOT", "CLASSIC", "OPEN KEY"],
  "SLIP after load": ["OFF", "ON"], "Brake mode": ["TOUCH & RELEASE", "TOUCH", "RELEASE"], "Brake deck 1": 12, "Brake deck 2": 12,
  "EQ style": ["STOCK", "SUB", "WIDE", "PRECISE", "+12 DB", "OWN"], "EQ curve": ["EQUALIZER", "ISOLATOR"],
  "Beat FX channel": ["SWITCH", "MIC", "AUX"],
};
/** Every choice of the row, each once: a switch by pushing twice, a longer list one by one in its chooser. */
function useAll(engine, label) {
  if (label === "Lock settings") return;       // LOCKED, and no other row changes any more: sim-clublock.test.js
  const go = () => { reopen(engine); assert.ok(menuRow(engine, label), `${label} is reached`); };
  go(); press(engine, KEY.KNOB); engine.step(30);
  if (!menu(engine).editing && menu(engine).page !== "eq style") { engine.step(400); go(); press(engine, KEY.KNOB); engine.step(400); return; }
  if (menu(engine).page === "eq style") {                                      /* its values are on a page: PUSH takes the one under the knob */
    for (let i = 0; i < 6; i += 1) { if (!menu(engine).label.endsWith(" ON")) press(engine, KEY.KNOB); engine.step(2500); if (menu(engine).label === "OWN ON") press(engine, KEY.BACK); turn(engine, 1); }
    turn(engine, -5); for (let i = 0; i < 6; i += 1) turn(engine, -1); press(engine, KEY.KNOB); engine.step(2500); return;
  }
  const at = () => menu(engine).choice, far = (way, by = 1) => { for (let last = -1; at() !== last;) { last = at(); turn(engine, way * by); } };
  far(1, 10); far(1); const top = at();
  for (let k = 0; k <= top; k += top > 20 && k && k < top ? top - k : 1) {
    if (!menu(engine).editing) { go(); press(engine, KEY.KNOB); engine.step(30); }
    for (let i = 0; i < 100 && at() !== k; i += 1) turn(engine, at() > k ? (at() - k > 5 ? -10 : -1) : (k - at() > 5 ? 10 : 1));
    assert.equal(at(), k, "100 turns: not there");
    press(engine, KEY.KNOB); engine.step(400);
  }
  if (menu(engine).editing) press(engine, KEY.BACK);
}
for (const look of LOOKS) test(`${look}: nothing is lost: every setting and action of test6's menu, at most group, row`, async (t) => {
  let engine = await start(`menu_style = ${look}\n`);
  let rows = 0;
  for (const page of MENU_PAGES) {
    if (page === "info") continue;
    for (const label of rowsOf(engine, page)) {
      if (["All mods", "Screenshot", "Menu style", "Read USB library", "Save log"].includes(label) || label === "Info" || (label !== "EQ style" && MENU_PAGES.includes(label.toLowerCase()))) continue;
      if (label === "Style") continue;                       /* another row stands there: below */
      useAll(engine, label); rows += 1;
      reopen(engine); if (page === "main" && label === "Screen") { menuSet(engine, "Screen", -3); }
      if (page === "auto" && label === "Next song") {        /* RADIO now: its own rows are there instead of ME's */
        for (const own of ["Play", "Order", "Key", "Songs"].filter((name) => rowsOf(engine, page).includes(name))) { useAll(engine, own); rows += 1; }
        reopen(engine); assert.equal(menuSet(engine, "Next song", -1), "MANUAL");
      }
    }
  }
  const first = logged(engine); engine = await start(`menu_style = ${look}\n`);      /* every row used once fills a power-on's log (LOG_SHORT): the rest in a new one */
  for (const label of ["Read USB library", "Menu style"]) useAll(engine, label);
  for (const page of ["main", "logs and tests"]) assert.ok(rowsOf(engine, page).length);
  menuRow(engine, "Save log"); press(engine, KEY.KNOB); assert.equal(menu(engine).value, "NOT IN STUDIO");
  menuRow(engine, "Info"); press(engine, KEY.KNOB); assert.equal(menu(engine).page, "info"); press(engine, KEY.BACK); assert.equal(menu(engine).page, "help");
  if (hasModule("browse")) { menuRow(engine, "Screenshot"); press(engine, KEY.KNOB); engine.step(1500); assert.ok(engine.seen.some((event) => event.type === "screenshot")); assert.ok(!menu(engine).open); }
  reopen(engine); useAll(engine, "All mods");
  if (hasModule("tests")) { reopen(engine); assert.ok(menuRow(engine, "Headroom test")); press(engine, KEY.KNOB); press(engine, KEY.KNOB); engine.step(600); press(engine, KEY.BACK); engine.step(600); }      /* its card on the Tests page */
  const log = new Set([...first, ...logged(engine)]), missing = [];
  for (const [key, values] of Object.entries(TEST6)) if (has(key)) for (const value of values.split("|")) if (!log.has(`SETTING ${key} = ${value} (MODS menu, until power off)`)) missing.push(`${key} = ${value}`);
  for (const [label, values] of Object.entries(TEST6_LIVE)) {
    const said = [...new Set([...log].filter((line) => line.startsWith(`MENU_SET ${label} -> `) && line.endsWith(" rc=0")).map((line) => line.slice(`MENU_SET ${label} -> `.length, -5)))];
    if (typeof values === "number" ? said.length !== values : values.some((value) => !said.includes(value))) missing.push(`${label}: only ${said.join(", ")}`);
  }
  assert.deepEqual(missing, []);
  t.diagnostic(`${rows} rows used, ${[...log].filter((line) => /^(SETTING|MENU_SET)/.test(line)).length} different changes`);
});

for (const look of LOOKS) test(`${look}: a change of screen: hold INFO, press, turn, press, and with Instant settings it is there`, { skip: !VIEWS && "this version has no views" }, async (t) => {
  const engine = await start(`menu_opens = last place\nmenu_style = ${look}\nvj_picture = tunnel\ninstant_settings = on\n`);
  const full = () => { const o = engine.screenState().overlay; return Boolean(o && o.w === 800 && o.h === 480); };
  let events = 0;
  const did = (run) => { events += 1; run(); };
  hold(engine); assert.equal(menu(engine).label, "Screen");
  did(() => press(engine, KEY.KNOB)); did(() => turn(engine, 1)); did(() => turn(engine, 1)); assert.ok(menu(engine).open && !full(), "looking at the choices changes nothing");
  did(() => press(engine, KEY.KNOB)); engine.step(400);
  assert.ok(!menu(engine).open && full(), "the menu is gone and the picture is there");
  t.diagnostic(`${events} knob events from the open menu to VJ View`); assert.equal(events, 4);
  assert.ok(logged(engine).some((line) => /^MENU_VISIT \d+ ms, 2 turns, 2 presses, 1 changes; opened by INFO hold, closed by /.test(line)));
  assert.ok(logged(engine).some((line) => /^MENU_PATH Menu > Screen \d+\.\d s PUSH, Menu > Screen \d+\.\d s PUSH$/.test(line)), "and where it was spent");
  hold(engine); assert.deepEqual([menu(engine).label, menu(engine).value], ["Screen", "VJ VIEW"]);
  assert.ok(menuRow(engine, "Style")); assert.equal(menu(engine).value, "TUNNEL"); assert.equal(menuSet(engine, "Style", 1), "TERRAIN"); engine.step(300); assert.ok(!menu(engine).open && full(), "to see it"); hold(engine); assert.equal(menu(engine).label, "Style");
  assert.equal(menuSet(engine, "Screen", -1) === null, false); engine.step(400); assert.ok(!menu(engine).open && full());
  hold(engine); menuRow(engine, "Style"); assert.equal(menu(engine).value, "STACKED"); assert.equal(menuSet(engine, "Style"), "DOUBLE"); engine.step(300); hold(engine);
  menuSet(engine, "Screen", 1); engine.step(400); hold(engine); menuRow(engine, "Style"); assert.equal(menu(engine).value, "TERRAIN", "each view has its own"); press(engine, KEY.BACK);
  withShift(engine, () => press(engine, KEY.BACK)); engine.step(500); assert.ok(!full(), "SHIFT + BACK");
  hold(engine); assert.deepEqual([menu(engine).label, menu(engine).value], ["Screen", "STOCK"]);
});


test("Performance: every saving is a switch, ON as shipped, and says its default; none is needed for the others", async () => {
  const engine = await start(); openMenu(engine);
  assert.deepEqual(rowsOf(engine, "speed"), ["Rest the screen", "VJ View by chip", "Stock screen", "Quick waveform", "Rest the REVERB", "Performance", "Performance line"].filter((label) => rowsOf(engine, "speed").includes(label)));
  for (const [label, key] of [["Rest the screen", "screen_rest"], ["VJ View by chip", "graphics_chip"], ["Stock screen", "stock_covered"], ["Quick waveform", "wave_quick"], ["Rest the REVERB", "reverb_rest"]]) {
    if (!rowsOf(engine, "speed").includes(label)) continue;
    menuRow(engine, label); assert.equal(menu(engine).value, "ON", `${label} is on as shipped`);
    press(engine, KEY.KNOB); engine.step(200); assert.equal(menu(engine).value, "OFF", `${label}: one PUSH`); assert.ok(logged(engine, key), key);
    press(engine, KEY.KNOB); engine.step(200); assert.equal(menu(engine).value, "ON");
  }
});

test("SHIFT + TURN goes to the next heading of a long page and back, and never past its ends", async () => {
  const engine = await start("menu_style = professional\n"); openMenu(engine); menuRow(engine, "Fader curve", "player settings");      /* the longest page there is now */
  const at = () => menu(engine).label, far = (by) => { withShift(engine, () => turn(engine, by)); engine.step(60); return at(); };
  const rows = rowsOf(engine, "player settings"), first = rows[0], seen = [];
  for (let i = 0; i < 12; i += 1) far(-1);
  assert.equal(at(), first);
  for (let i = 0; i < 12; i += 1) { const was = at(); if (far(1) === was) break; seen.push(at()); }
  assert.ok(rows.length >= 18 && seen.length >= 4 && seen.length <= 6, `few steps for ${rows.length} rows: ${seen.join(", ")}`);
  assert.equal(seen.at(-1), rows.at(-1)); assert.deepEqual([...seen].sort((a, b) => rows.indexOf(a) - rows.indexOf(b)), seen, "from the top down");
  const back = far(-1); assert.ok(rows.indexOf(back) < rows.length - 1);
});
