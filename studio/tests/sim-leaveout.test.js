/* leave_out in ExtendRR.txt: a feature that is left out is not in the menu, on the SHIFT sheet or in a help line, holds no key, and the rest is as before.
 * What it costs in memory, threads and changed code is measured on the bench (source/tests/harness_leaveout.c).
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, source, press, openMenu, turn, shift, logged, RELEASE, KEY, OP } from "./fixtures/sim.mjs";
import { MENU_PAGES } from "../sim/menu-host.js";

const FEATURES = [...source("core/features.c").matchAll(/^ {4}\{ "([^"]*)", "([^"]*)", "([^"]*)", "([^"]*)", "([^"]*)", /gm)].map(([, name, label, modules, keys, needs]) => ({ name, label, modules: modules.split("|"), keys: keys.split("|"), needs: needs.split("|").filter(Boolean) })).filter((f) => f.name);
/* all of it on, so that what is left out has something to leave behind */
const ALL_ON = `${RELEASE.replace("splash = explode", "splash = off").replace(/^view = .*$/m, "view = cdj view")}
gate_cue = on\nhotcue_protect = on\nlaunch_bar = on\ntempo_glide = 16\ntempo_guard = 30\npad_lights = beat\ntempo_ranges = 4,8,16,50\ntelemetry = on\ninstant_sample = on\nbar_numbers = on\nset_list = on\nmixer = on\nkeep_songs = on\n`;
/* how a feature is spoken of, where its label alone would miss it or find too much */
const SAYS = { performance: /CPU and temperature|How busy the player is, and|, and how busy it is/, tests: /Full check|\bProfile\b/, demo: /(?<!deck )\bdemo\b/i, "song list": /song list of ExtendRR|ExtendRR song list|Library reader|Up Next/i, arcade: /arcade|\bgames?\b/i, "instant sample": /instant sample/i, waveform: /3-BAND/i, playhead: /playhead/i, keys: /\bKeys\b.*written/i, "beat fx": /one of these eight/i,
  "beat fx extra": /BACKSPIN|REV ROLL/i, "color fx": /bank of others/i, "mic eq knobs": /(?<!NOISE )RISER|FX EQ/, "eq style": /EQ style|\bSUB\b|\+12 DB/, slip: /\bslip\b(?! loop)|reverse|brake/i, stems: /stems|mute vocal/i,
  "set list": /set list|set clock|set timer/i, "bar numbers": /own waveforms: each bar/i, probes: /probe/i, "tempo ranges": /tempo ranges?|TEMPO RANGE/ };
const spoken = (f) => SAYS[f.name] ?? new RegExp(f.label.replace(/[+]/g, "\\+"), "i");
/** What goes with these names: all that needs one of them. */
const gone = (names) => { const out = new Set(names); for (let more = true; more;) { more = false; for (const f of FEATURES) if (!out.has(f.name) && f.needs.some((n) => out.has(n))) { out.add(f.name); more = true; } } return FEATURES.filter((f) => out.has(f.name)); };
const texts = (e) => e.menu.texts().map((t) => t.text);
/* one text after the other, those of one row apart from the next: a help line of two lines is one sentence, two rows of the menu are not */
const spokenAll = (e) => e.menu.texts().map((t, i, all) => (i && t.y - all[i - 1].y > 0 && t.y - all[i - 1].y < 25 && t.x === all[i - 1].x ? " " : " | ") + t.text).join("");

/** Every page by its keys: [page, label, all that is written there]. A row that the cursor cannot reach or an empty page is a fault. */
function walk(e) {
  const seen = [], menu = () => e.snapshot().menu;
  const page = () => {
    const here = menu().page, rows = e.menu.menuRows(MENU_PAGES.indexOf(here)).filter(Boolean), kinds = [];
    if (["info", "credits", "guide", "buttons", "jog adjust", "tests", "live log", "terminal", "performance", "look inside", "file browser", "sample pad", "set preflight", "track memory", "profiles"].includes(here)) return;      /* no rows: another file fills them */
    assert.ok(rows.length, `${here} is empty`);
    for (let i = 0; i < rows.length; i += 1) turn(e, -1);
    for (const label of rows) { assert.equal(menu().label, label, `${here}: ${rows.join(", ")}`); seen.push([here, label, spokenAll(e)]); kinds.push(menu().value); turn(e, 1); }
    for (let i = 0; i < rows.length; i += 1) turn(e, -1);
    for (let i = 0; i < rows.length; i += 1) { if (kinds[i] === ">" && rows[i] !== "Terminal") {      /* BACK is a step back there */ press(e, KEY.KNOB); assert.notEqual(menu().page, here, rows[i]); page(); press(e, KEY.BACK); assert.deepEqual([menu().page, menu().label], [here, rows[i]]); } turn(e, 1); }
  };
  openMenu(e); e.step(100); page(); for (let i = 0; i < 20 && menu().open; i += 1) press(e, KEY.BACK);
  assert.ok(!menu().open, `20 x BACK: the menu is still open on page ${menu().page}`);
  return seen;
}
/* which key goes to the mods and not to the player: alone and with SHIFT, for both decks */
const KEYS = Object.entries(KEY).filter(([name]) => name !== "SHIFT");
function kept(e) {
  const out = new Set();
  for (const held of [false, true]) for (const [name, id] of KEYS) for (const deck of [1, 2]) {
    if (held) shift(e, true); const a = e.key(id, deck, OP.DOWN); e.step(20); const b = e.key(id, deck, OP.UP); if (held) shift(e, false); e.step(40);
    if (a || b) out.add(`${held ? "SHIFT + " : ""}${name} ${deck}`);
    for (let i = 0; i < 20 && e.snapshot().menu.open; i += 1) press(e, KEY.BACK);
    assert.ok(!e.snapshot().menu.open, `20 x BACK after ${name}: the menu is still open on page ${e.snapshot().menu.page}`);
  }
  return out;
}
const run = async (names) => { const e = await boot("", { config: `${names.length ? `leave_out = ${names.join(", ")}\n` : ""}${ALL_ON}`, asIs: true }); e.step(1200); return e; };
const whole = await run([]), before = walk(whole);

function check(e, names) {
  const out = gone(names), seen = walk(e), what = names.join(", "), bad = [];
  const modules = new Set(out.flatMap((f) => f.modules));
  for (const [page, label, all] of seen) for (const f of out) if (spoken(f).test(all) && !(label === "Groovebox" && f.name === "demo")) bad.push(`${page} > ${label} speaks of ${f.name}: ${all.match(spoken(f))[0]}`);
  for (const [page, label] of seen) if (!before.some(([p, l]) => p === page && l === label) && label !== "Save log" && label !== "Info" && !["Radio", "Automix", "Autoplay", "This menu", "Pads and cues"].includes(label)) bad.push(`${page} > ${label} was not there before`);
  shift(e, true); e.step(900); const sheet = spokenAll(e); shift(e, false); e.step(100);
  for (const f of out) if (spoken(f).test(sheet)) bad.push(`the SHIFT sheet speaks of ${f.name}`);
  assert.deepEqual([...new Set(bad)], [], what);
  for (const name of modules) assert.ok(!logged(e).some((line) => new RegExp(`^MODULE ${name} (ON|READY)`).test(line)), `${what}: ${name} was started`);
}

test("the table: names are unlike, and what a feature needs is there", () => {
  assert.ok(FEATURES.length > 30); assert.equal(new Set(FEATURES.map((f) => f.name)).size, FEATURES.length);
  for (const f of FEATURES) for (const need of f.needs) assert.ok(FEATURES.some((other) => other.name === need), `${f.name} needs ${need}`);
});

test("an old file with what is gone since: it loads, and nobody complains", async () => {
  const e = await boot("", { config: `leave_out = lizard assistant, morph, demo\nlizard_assistant = sassy\nmorph = on\nmidiso = on\nmidiso_style = v10\n${ALL_ON}`, asIs: true }); e.step(1500);
  assert.deepEqual(logged(e).filter((line) => /there is no feature|assistant|morph|midiso|REFUSED/i.test(line)), []); assert.ok(logged(e).some((line) => /LEAVE_OUT 1 features: demo/i.test(line)), logged(e).filter((line) => /LEAVE_OUT/.test(line)).join());
});

test("each feature alone", async () => { for (const f of FEATURES) check(await run([f.name]), [f.name]); });

test("all of them: the menu, the player's settings and Save log are left, and no key is held but the menu's and the way out", async () => {
  const e = await run(FEATURES.map((f) => f.name)); check(e, FEATURES.map((f) => f.name));
  const rows = walk(e).map(([page, label]) => `${page} > ${label}`);
  for (const row of ["main > All mods", "player settings > UTILITY", "help > Save log", "this menu > Menu size", "help > Credits"]) assert.ok(rows.includes(row), `${row} in ${rows.join(", ")}`);
  const held = kept(e); assert.deepEqual([...held].filter((name) => !/MENU|INFO|SHIFT \+ BACK/.test(name)), []);
});

test("groups by chance, and the same names written in another way", async () => {
  let seed = 7; const rnd = (n) => (seed = (seed * 1103515245 + 12345) % 2147483648) % n;
  for (let r = 0; r < 24; r += 1) { const names = FEATURES.filter(() => rnd(1000) < [120, 300, 500, 800][r % 4]).map((f) => f.name); if (names.length) check(await run(names), names); }
  const e = await boot("", { config: `leave_out = VJ_View,  Lizard , nonsense\n${ALL_ON}`, asIs: true }); e.step(1200);
  const rows = walk(e).map(([, label]) => label); assert.ok(!rows.includes("Instant Sample") && !rows.includes("VJ View"));
  assert.ok(logged(e).some((line) => /nonsense/.test(line)), "the log names what it does not know");
});

test("no key is held that was not held before", async () => {
  const all = kept(await run([]));
  for (const f of FEATURES) { const more = [...kept(await run([f.name]))].filter((name) => !all.has(name)); assert.deepEqual(more, [], f.name); }
});
