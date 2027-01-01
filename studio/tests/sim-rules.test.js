/* One set of rules for every menu, page, panel and view: who has understood one of them knows them all.
 *
 *   TURN goes through a list or changes a value     PUSH does what is chosen; an ON/OFF row switches at once
 *   BACK is one step                                SHIFT + BACK closes all that lies over the decks, the view stays
 *   the button that opens a thing closes it         nothing goes away by itself, and music never stops because of a screen
 *   the foot: "TURN: ...   PUSH: ...   BACK: destination"  each button in the table (source/src/mods/menu/buttons.c) does what it says
 *
 * The walk finds the pages and rows by itself, and the buttons in the table: a new one is tried without a word here. Through the production C.
 * What the simulator has no sound or part for is named in ELSEWHERE; the emulator's modes try it.
 *
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import { boot, press, turn, withShift, shift, menuRow, source, logged, hasModule, SHIPPED, KEY, OP } from "./fixtures/sim.mjs";
import { MENU_PAGES } from "../sim/menu-host.js";

const WORDS = true;                               /* true once every part's feet have the words of these rules */
const ID = { TURN: KEY.KNOB, PUSH: KEY.KNOB, BACK: KEY.BACK, MENU: 0x020a, BROWSE: 0x0208, "TAG TRACK": 0x420b, "TAG LIST": 0x0209, INFO: 0x0205, "TRACK MARK": 0x0409, "USB 1/2": 0x0203,
  LOAD: 0x4310, PLAY: 0x4101, MEMORY: 0x4125, DELETE: 0x4124, "MASTER TEMPO": 0x4108, SYNC: 0x410a, VINYL: 0x4104, PADS: 0x4117, "SAMPLE PADS": 0x4117, MASTER: 0x4111, "HOT CUE": 0x4112, "BEAT LOOP": 0x4113, "SLIP LOOP": 0x4115,
  "CUE/LOOP CALL <": 0x4323, "CUE/LOOP CALL >": 0x4322, "COLOR FX": 0x50a3, SHIFT: KEY.SHIFT, "LEVEL/DEPTH": 0x448e, AUX: 0x4408, "CH SELECT": 0x4490, "FX ON/OFF": 0x448b, "BEAT < >": 0x4491, "DECK 1/2": 0x420e, REC: 0x0401 };
const ON_A_DECK = new Set(["LOAD", "PLAY", "MEMORY", "DELETE", "MASTER TEMPO", "SYNC", "VINYL", "PADS", "SAMPLE PADS", "MASTER", "HOT CUE", "BEAT LOOP", "SLIP LOOP", "CUE/LOOP CALL <", "CUE/LOOP CALL >", "COLOR FX", "SHIFT"]);
const BEAT = [[0x4491, 0], [0x4492, 0]], SHIFTS = [[KEY.SHIFT, 1], [KEY.SHIFT, 2]], KNOBS = new Set(["LEVEL/DEPTH", "AUX"]);

const start = async (view, more = []) => {
  const lines = ["splash = off", "tips = off", `view = ${view}`, ...more], keys = lines.map((line) => line.split(" = ")[0]);
  const engine = await boot("", { config: `${SHIPPED.replace(new RegExp(`^(${keys.join("|")}) = .*$`, "gm"), "")}\n${lines.join("\n")}\n`, asIs: true });
  engine.decks[0].playing = true; engine.step(3000); engine.menu.api.studio_stock_slow(90); return engine;
};
/** One button, as the table writes it: tapped, held, with SHIFT, held with SHIFT, both at once. true: the player under us did not get it. */
const use = (engine, how, key) => {
  if (key === "HOLD both SHIFT") return use(engine, "BOTH", "SHIFT");      /* as the table shows it */
  const id = ID[key], deck = ON_A_DECK.has(key) ? 1 : 0; let kept = false; assert.ok(id, `no number for ${key}`);
  const go = (ms) => {
    if (key === "TURN") { kept = engine.key(id, 0, OP.TURN, 1); engine.step(60); return; }
    if (KNOBS.has(key)) { for (const value of [200, 700]) { kept = engine.key(id, 0, OP.ABSOLUTE, value); engine.step(60); } return; }
    kept = engine.key(id, deck, OP.DOWN); engine.step(ms); engine.key(id, deck, OP.UP); engine.step(30);
  };
  if (how === "BOTH") for (const op of [OP.DOWN, OP.UP]) { for (const [one, side] of key === "SHIFT" ? SHIFTS : BEAT) kept = engine.key(one, side, op); engine.step(600); }
  else if (how.startsWith("SHIFT")) { shift(engine, true); engine.step(30); go(how === "SHIFT" ? 60 : 1600); shift(engine, false); }
  else go(how === "HOLD" ? 1600 : 60);
  engine.step(700); return kept;
};
const menu = (engine) => engine.snapshot().menu, over = (engine) => engine.screenState().overlay?.name ?? "";
const lent = (engine) => Boolean(engine.menu.api.studio_lent()), stock = (engine) => (engine.menu.api.studio_stock_menu() ? "MENU" : engine.menu.stockScreen());
/** What somebody sees, in one line. */
const seen = (engine) => { const at = menu(engine), name = over(engine); return lent(engine) ? "a game or film" : at.open && name !== "browser" ? `menu, ${at.page}` : at.open ? "our song list" : stock(engine) !== "play" ? `stock ${stock(engine)}` : name; };
const out = (engine) => { withShift(engine, () => press(engine, KEY.BACK, 0, 60)); engine.step(700); };
const back = (engine) => { press(engine, KEY.BACK, 0, 60); engine.step(300); };
const setting = (engine, name) => { const found = logged(engine).filter((line) => line.startsWith(`SETTING ${name} = `)).at(-1); return found?.slice(`SETTING ${name} = `.length).replace(/ \(.*$/, ""); };

/* ------------------------------ the words of the foot ------------------------------ */
const FOOT = /^(TURN|PUSH|BACK|SHIFT \+ BACK|HOLD PUSH): (.*)$/, ORDER = ["TURN", "PUSH", "BACK", "SHIFT + BACK"];
const PARENTS = {
  "eq and knobs": "FX and EQ", "fx page settings": "FX and EQ", "eq style": "EQ and knobs", "start picture": "screen", "screen off and sleep": "screen", "waveforms and colours": "screen", "screens": "screen", "vj view": "screen",
  "song rescue": "safety", "warnings": "safety", "set preflight": "browse and songs", "track memory": "browse and songs", "list columns": "browse and songs", "extra decks": "decks", "tempo and practice": "decks", "sample pad": "pads, stems and cues",
  "tests": "advanced", "file browser": "advanced", "speed": "advanced", "performance": "performance", "this menu": "setup and help", "profiles": "setup and help",
  "live log": "tests", "look inside": "tests",
  "info": "setup and help", "guide": "setup and help", "buttons": "setup and help", "credits": "setup and help",
};
const ENDS = /^(back|end the (film|game|demo|lesson)|end this game|stop the (test|check)|no|skip it|all games)$/;      /* where BACK ends or answers something it says so */
const feet = (engine, where, bad) => {
  if (!WORDS) return;
  const lines = new Map(); for (const { text, y, x } of engine.menu.texts()) { const found = FOOT.exec(text); if (found) lines.set(y, [...(lines.get(y) ?? []), { x, key: found[1], says: found[2] }]); }
  for (const line of lines.values()) {
    const keys = line.sort((a, b) => a.x - b.x).map((part) => part.key).filter((key) => ORDER.includes(key));
    if (keys.some((key, i) => i && ORDER.indexOf(key) < ORDER.indexOf(keys[i - 1]))) bad.add(`${where}: the foot has the order ${keys.join(", ")}`);
    const current = menu(engine);
    const parent = current.page === "main" ? "decks" : PARENTS[current.page] ?? "menu";
    for (const { key, says } of line) {
      if (key === "BACK" && current.open && over(engine) !== "browser") {
        const expected = current.editing ? "cancel" : parent;
        if (says !== expected) bad.add(`${where}: BACK says "${says}", expected "${expected}"`);
      } else if ((key === "BACK" && !ENDS.test(says)) || (key === "SHIFT + BACK" && !/^(out|start the song|end it)$/.test(says))) bad.add(`${where}: "${key}: ${says}"`);
    }
  }
};

/* ------------------------------ every page of the menu ------------------------------ */
const FIXED = /^(Set in \S+\.txt|Off since power-on|Off with|Only at power-on)/;      /* a row that cannot switch now says why */
const LESSON = "Deck 3 lesson";             /* it closes the menu and goes on until BACK: started and ended in sim-menu-tidy.test.js */
const NO_WAY_OUT = new Set(["Grid adjust", LESSON]);       /* a mode of the player itself; the simulator has it, but not its way out (HOLD PUSH) */
const KEEPS_BACK = new Set(["terminal"]);          /* BACK goes back in its lines first */
for (const size of ["full screen", "small"]) test(`menu, ${size}: on every page BACK is one step, SHIFT + BACK and MENU end at the decks, ON/OFF switches with one PUSH`, async (t) => {
  const engine = await start("cdj view", [`menu_size = ${size}`]), bad = new Set(), been = new Set(), song = engine.decks[0]; let rows = 0;
  const open = () => { for (let i = 0; i < 4 && !menu(engine).open && stock(engine) !== "play"; i += 1) out(engine);      /* a row may open a stock page */
    if (!menu(engine).open) { press(engine, KEY.MENU); engine.step(300); } };
  const names = (page) => engine.menu.menuRows(MENU_PAGES.indexOf(page)).filter(Boolean);
  open(); assert.equal(menu(engine).page, "main");
  const walk = (page, way) => {
    been.add(page); feet(engine, page, bad);
    for (const label of names(page)) {
      if (song.playing && song.positionMs > 300000) song.positionMs = 60000;      /* the walk takes longer than the song: it must stop for no other reason */
      if (process.env.WALK) console.log(`${page} > ${label}, before: ${seen(engine)} ${over(engine)} view=${setting(engine, "view")}`);
      for (let i = 0; i < 8 && (menu(engine).page !== page || !menu(engine).open); i += 1) { open(); if (menu(engine).page === page) break; go(way); }
      assert.equal(menu(engine).page, page, `could not get back to ${page}`); if (!menuRow(engine, label, page, true)) { bad.add(`${page}: no way to ${label}`); continue; }
      if (NO_WAY_OUT.has(label)) continue; const was = menu(engine).value; rows += 1; feet(engine, `${page} > ${label}`, bad);
      if (was === ">") {
        press(engine, KEY.KNOB); engine.step(400); const next = menu(engine).page;
        if (!menu(engine).open || next === page) { bad.add(`${page} > ${label}: ">" opened no page`); continue; }
        if (!KEEPS_BACK.has(next)) { back(engine); const now = menu(engine); if (now.page !== page || now.label !== label || !now.open) bad.add(`${next}: BACK went to ${seen(engine)} > ${now.label}, not to ${page} > ${label}`); }
        if (been.has(next)) continue;
        for (const [name, leave] of [["SHIFT + BACK", out], ["MENU", (e) => { press(e, KEY.MENU, 0, 60); e.step(700); }]]) {
          if (menu(engine).open) out(engine); const under = setting(engine, "view");      /* a row of a view's page may have changed the view */
          go([...way, label]); if (menu(engine).page !== next) { bad.add(`${next}: not opened again (${seen(engine)})`); break; }
          leave(engine); if (menu(engine).open || stock(engine) !== "play" || setting(engine, "view") !== under) { bad.add(`${next}: ${name} left ${seen(engine)}, view = ${setting(engine, "view")}, not ${under}`); if (menu(engine).open) out(engine); }
        }
        go([...way, label]); if (menu(engine).page === next) walk(next, [...way, label]);
      } else if (was === "ON" || was === "OFF") {
        press(engine, KEY.KNOB); engine.step(200); const now = menu(engine);
        if (now.editing) { const more = new Set(); for (let i = 0; i < 6; i += 1) { more.add(menu(engine).value); turn(engine, i < 3 ? 1 : -1); } if ([...more].every((one) => /^(ON|OFF)$/.test(one))) bad.add(`${page} > ${label}: only ${[...more].join(" and ")}, and PUSH opened a choice`); back(engine); if (menu(engine).value !== was) bad.add(`${page} > ${label}: BACK out of the choice: ${menu(engine).value}, was ${was}`); continue; }
        if (now.open && now.label === label && !/^(ON|OFF)\b/.test(now.value) && now.value !== "N/A") bad.add(`${page} > ${label}: ${was}, after PUSH "${now.value}"`);
        if (now.open && now.label === label && now.value === was && !engine.menu.texts().some(({ text }) => FIXED.test(text))) bad.add(`${page} > ${label}: PUSH did not switch ${was}, and nothing says why`);
        if (label === "All mods") { press(engine, KEY.KNOB); engine.step(1500); } else if (now.open && now.label === label && now.value !== was) { press(engine, KEY.KNOB); engine.step(200); if (menu(engine).open && menu(engine).value !== was) bad.add(`${page} > ${label}: PUSH twice is not what it was`); }
      } else if (was !== "N/A" && was !== "-") {
        press(engine, KEY.KNOB); engine.step(200);
        if (!menu(engine).open || !menu(engine).editing) continue;      /* what is no choice does something, and says so */
        turn(engine, 1); feet(engine, `${page} > ${label}, open`, bad); back(engine); const now = menu(engine);
        if (!now.open || now.editing || now.label !== label || now.value !== was) bad.add(`${page} > ${label}: BACK out of the choice: ${now.value}, was ${was}`);
      }
      if (lent(engine)) out(engine);
    }
  };
  const go = (way) => { for (let i = 0; i < 24 && (!menu(engine).open || menu(engine).page !== "main"); i += 1) { if (menu(engine).open) back(engine); else open(); } for (const label of way) { if (!menuRow(engine, label, menu(engine).page, true)) return; press(engine, KEY.KNOB); engine.step(400); } };
  walk("main", []);
  go([]); const last = seen(engine); back(engine); if (last !== "menu, main" || menu(engine).open) bad.add(`BACK on the first page: from ${last} to ${seen(engine)}`);
  assert.deepEqual([...bad], []); assert.ok(song.playing, "the song plays on"); assert.ok(been.size > 12, [...been].join(", ")); t.diagnostic(`${been.size} pages, ${rows} rows`);
});

/* ------------------------------ panels, views and boxes ------------------------------ */
const is = (file, word) => { try { return source(file).includes(word); } catch { return false; } }, panels = is("platform/panels.c", "xrr_panel_mark");
const THINGS = {                                  /* the button that opens it and closes it again; is: how to see it; locks: a game or film ends with BACK */
  "the menu": { by: ["TAP", "MENU"], is: /^menu/ },
  "the song list": { by: ["TAP", "BROWSE"], is: /^our song list/ },
  "the tagged songs, or Up Next": { by: ["TAP", "TAG LIST"], is: /^our song list/, deep: true },      /* BACK goes up through the list's levels */
  "INFO": { by: ["TAP", "INFO"], is: /^song info/, views: ["cdj view"], back: "stays" },
  "FX page with decks": { by: ["BOTH", "BEAT < >"], is: /^FX/, set: ["fx_page_size = with decks"] },
  "FX page, small": { by: ["BOTH", "BEAT < >"], is: /^FX/, set: ["fx_page_size = small"] },
  "FX page, full screen": { by: ["BOTH", "BEAT < >"], is: /^FX/, set: ["fx_page_size = full screen"] },
  "FX page by CUE/LOOP CALL": { by: ["SHIFT", "CUE/LOOP CALL <"], is: /^FX/, close: false, skip: !panels || !is("mods/beatx/fx_play.c", "xrr_panel_add") },
  "FX page by SHIFT + COLOR FX": { by: ["SHIFT", "COLOR FX"], is: /^FX/, close: false },
  "the Auto window": { by: ["SHIFT", "SYNC"], is: /^automix/i, set: ["automix_key = on"], skip: !is("mods/automix/automix.c", "Auto window"), back: /^radio line/, runs: true },      /* BACK folds it into its line, Automix goes on */
};
for (const view of ["cdj view", "vj view"]) test(`${view}: panels and lists: the button that opened it closes it, BACK is one step, SHIFT + BACK ends at the decks, nothing goes by itself`, async (t) => {
  const bad = new Set(), tried = [];
  for (const [name, thing] of Object.entries(THINGS)) {
    if (thing.skip || (thing.views && !thing.views.includes(view))) continue;
    const fresh = async () => { const engine = await start(view, thing.set ?? []); return { engine, decks: seen(engine) }; };
    const open = (engine) => { use(engine, ...thing.by); return thing.is.test(seen(engine)); };
    { const { engine, decks } = await fresh();
      if (!open(engine)) { bad.add(`${name}: ${thing.by.join(" ")} showed ${seen(engine)}`); continue; } tried.push(name); feet(engine, name, bad);
      engine.step(60000); if (!thing.is.test(seen(engine))) bad.add(`${name}: gone by itself within a minute (${seen(engine)})`);
      if (thing.close !== false) { for (let i = 0; i < (thing.taps ?? 1) && thing.is.test(seen(engine)); i += 1) use(engine, ...thing.by); if (thing.is.test(seen(engine))) bad.add(`${name}: ${thing.by.join(" ")} does not close it`); else if (!thing.runs && seen(engine) !== decks) bad.add(`${name}: closed, but there is ${seen(engine)}`); }
      if (!engine.decks[0].playing) bad.add(`${name}: the song stopped`); }
    { const { engine, decks } = await fresh(); open(engine); back(engine); if (thing.back instanceof RegExp) { if (!thing.back.test(seen(engine))) bad.add(`${name}: BACK showed ${seen(engine)}`); }
      else if (thing.back === "stays" || thing.deep) { if (!thing.is.test(seen(engine)) && seen(engine) !== decks) bad.add(`${name}: BACK showed ${seen(engine)}`); }
      else if (seen(engine) !== decks) bad.add(`${name}: BACK left ${seen(engine)}`); if (!engine.decks[0].playing) bad.add(`${name}: BACK stopped the song`); }
    { const { engine, decks } = await fresh(); open(engine); out(engine); if (!thing.runs && seen(engine) !== decks) bad.add(`${name}: SHIFT + BACK left ${seen(engine)}, not ${decks}`); if (!engine.decks[0].playing) bad.add(`${name}: SHIFT + BACK stopped the song`); }
  }
  assert.deepEqual([...bad], []); t.diagnostic(tried.join(", "));
});

test("a game or a film: the player's keys are locked, SHIFT + BACK is out, the song plays on", { skip: hasModule("arcade") ? false : "no arcade" }, async () => {
  const engine = await start("cdj view"), decks = seen(engine); press(engine, KEY.MENU); engine.step(300); assert.ok(menuRow(engine, "RR Arcade")); press(engine, KEY.KNOB); if (menu(engine).editing) { turn(engine, 1); press(engine, KEY.KNOB); } engine.step(2500);
  assert.equal(seen(engine), "a game or film"); assert.equal(use(engine, "TAP", "PLAY"), true, "PLAY is locked"); out(engine); assert.equal(seen(engine), decks); assert.ok(engine.decks[0].playing);
});

/* ------------------------------ the table of the buttons ------------------------------ */
const table = is("mods/menu/buttons.c", "btn_all") ? [...source("mods/menu/buttons.c").matchAll(/^\s*(?:SH\(C_\w+,\s*\w+|ONE\(BT_(\w+)),\s*AT_(\w+),\s*IF_(\w+),\s*"([^"]*)",\s*"([^"]*)",\s*(NULL|"[^"]*"),\s*(NULL|"[^"]*")\)/gm)]
  .map(([, how = "SHIFT", at, holds, key, what, set]) => ({ how, at, holds, key, what, set: set === "NULL" ? "" : set.slice(1, -1) })).filter((entry) => entry.at !== "NONE") : [];
const page = (name) => ({ engine }) => menu(engine).open && menu(engine).page === name, shows = (what) => ({ engine }) => what.test(seen(engine)), said = (what) => ({ lines }) => lines.some((line) => what.test(line)), ours = ({ kept }) => kept;
const list = shows(/^our song list/);
/* what the words mean, seen from outside. The key: the button and its words as they are in the table */
const MEANS = {
  "SHIFT TAG TRACK: Add to Up Next": ours, "SHIFT LOAD: Load on Deck 3": ours, "SHIFT TURN: Switch screen": said(/^SETTING view = /), "SHIFT PUSH: Settings line": ours, "SHIFT MENU: The menu": page("main"), "SHIFT MENU: Stock menu": shows(/^stock MENU/),
  "SHIFT BROWSE: Stock list": shows(/^stock BROWSE/), "SHIFT TAG LIST: Up Next": list, "SHIFT TAG LIST: Stock tags": shows(/^stock TAG LIST/), "SHIFT INFO: Stock info": shows(/^stock INFO/),
  "SHIFT MEMORY: Slip": said(/^SLIP_CTL .*slip mode OFF -> ON/), "SHIFT DELETE: Reverse": said(/^SLIP_CTL .*reverse OFF -> ON/), "SHIFT AUX: Brake time": said(/^SLIP_BRAKE/), "SHIFT LEVEL/DEPTH: Beat FX time": ours,
  "SHIFT SYNC: Automix, Radio": said(/^SETTING (automix|auto_change|radio) = /), "SHIFT PADS: Picture, HOLD: save": said(/^SETTING vj_picture = /), "SHIFT COLOR FX: FX page": shows(/^FX/),
  "TAP TURN: Move, or change a value": ours, "TAP PUSH: Choose, open or start": ours, "SHIFT TURN: The next heading": ours, "TAP BACK: One step back": ours, "SHIFT BACK: Close, again: stock decks": ours, "TAP TURN: Zoom the waveforms": said(/^SETTING cdjview_zoom = /), "TAP PUSH: Settings, on Layout": ours, "TAP PUSH: Settings, on Tracks": ours, "TAP TURN: Another picture": said(/^SETTING vj_picture = /), "HOLD PUSH: Grid adjust": said(/GRID ADJUST/), "HOLD PUSH: Jump by letters": ours, "HOLD BACK: Back to the top": ours,
  "SHIFT VINYL: Vinyl mode": ({ kept }) => !kept, "SHIFT REC: Screenshot": said(/^BROWSE_SHOT .* written/),      /* the first is the player's own button: without SHIFT it changes the deck */
  "TAP MENU: The menu": page("main"), "HOLD INFO: The menu": page("main"), "TAP MENU: List menu": ours, "HOLD MENU: The main menu": page("main"), "SHIFT BROWSE: The song list": list, "SHIFT USB 1/2: The songs of that stick": list, "SHIFT INFO: The loaded songs": shows(/^song info/), "HOLD MENU: Player settings": ({ engine }) => /^(quick|player) settings$/.test(menu(engine).page), "HOLD MENU: Player settings": page("player settings"),
  "TAP BROWSE: The song list": list, "HOLD BROWSE: Search": list, "HOLD BROWSE: Search only the open list": list, "TAP USB 1/2: The songs of that stick": list, "TAP TAG LIST: The tagged songs": list, "HOLD TAG LIST: Up Next": list, "TAP TAG LIST: Up Next": list, "HOLD TAG TRACK: Add to Up Next": ours, "TAP TAG TRACK: Add to Up Next": ours,
  "TAP INFO: The loaded songs": shows(/^song info/), "TAP INFO: Settings of the picture": ours, "TAP INFO: Song details": said(/^BRW_INFO on/), "TAP INFO: The guide to this row": page("guide"),
  "TAP TRACK MARK: Hide or show the panel, or the settings line": ours, "TAP TRACK MARK: The panel, or Tracks: full, mini, off": said(/^SETTING vj_(tracks|decks) = /),
  "BOTH BEAT < >: FX page": shows(/^FX/), "SHIFT CUE/LOOP CALL <: FX page": shows(/^FX/), "SHIFT_HOLD SYNC: Automix, Radio off": said(/^AUTOMIX off/),
  "TAP BEAT LOOP: Stems page, its pads": said(/^STEMS_CTL .*mode on/), "HOLD SHIFT: What SHIFT does here": said(/^SHIFT_SHEET \d+ keys/), "TAP HOLD both SHIFT: All mods off, again: on": said(/^SETTING mods = off/),
  "HOLD CUE/LOOP CALL >: Preview in the headphones": ours,      /* what it shows, and that a short press is the player's: sim-listen.test.js */
};
/* not in the simulator: no part for it, or a sound; the mode of tests/harness.c that has it */
const ELSEWHERE = { "SHIFT TEMPO: Deck 3 headphones": "host dcrun G39, deckc Q1 to Q5", "TAP VINYL: Extra deck of that side, and back": "sim-deck3.test.js, sim-deck4.test.js", "TAP MIC EQ: Extra decks, on MIC KNOBS": "sim-deck3.test.js, dcown", "TAP BEAT JUMP: Again: jumps of 16 to 128 beats": "jump", "HOLD PAD: Play while held, deck stopped": "gate", "TAP TRACK SEARCH <: Song in memory: to its start": "host_keepjump_test.c", "HOLD PUSH: Grid is off: onto the kicks": "host_gridcheck_test.c, while the strip says so", "SHIFT TURN: Song map: the other way": "sim-songmap.test.js", "SHIFT PLAY: Start on the bar": "launch", "SHIFT MASTER TEMPO: Original BPM": "glide", "SHIFT CH SELECT: FX on MIC/AUX": "mixer", "SHIFT FX ON/OFF: Backspin, or end": "fxpage", "SHIFT MASTER: Rickroll": "roll, with a clip on the stick", "SHIFT INFO: Instant sample": "lizard, while it is on",
  "TAP PADS: Effects, while the FX page is open": "sim-fxdeck.test.js", "HOLD HOT CUE: Sample pads, again: CATCH": "sim-samples.test.js and sim-catch.test.js, with sounds on the stick", "SHIFT HOT CUE: Stop all CATCH loops": "sim-catch.test.js, while one plays", "SHIFT SLIP LOOP: End the Groovebox": "sim-groove.test.js, while it runs", "HOLD SLIP LOOP: Groovebox": "groove", "HOLD COLOR FX: Another bank of effects": "cfx", "SHIFT CUE/LOOP CALL >: Groovebox": "groove", "TAP BEAT < >: List menu, Sort by: next order": "sim-beat-sort.test.js, in a list of songs",
  "TAP FADER 1: Deck 3, after VINYL": "sim-deck3.test.js, deckc_left", "TAP EQ 1, TRIM 1: Deck 3, after VINYL": "deckc_left", "TAP PHONES CUE 1: Deck 3, when the left side controls it": "sim-deck3.test.js, deckc_left",
  "TAP DECK 1/2: Choose deck 1, 2, 3 or 4": "deckc", "SHIFT LOAD 2: Deck 4, with 4 DECKS": "sim-deck4.test.js", "HOLD DECK 1/2: Mixer for all decks": "deckc", "HOLD SYNC: Move the Deck 3 song to deck 1 or 2": "deckc", "TAP TAG TRACK: Tag the song": "crate", "TAP TRACK MARK: Filters, again: the songs": "sim-songlist-here.test.js, in a list of songs", "TAP TRACK MARK: Song map, again: the list": "sim-galaxy.test.js", "HOLD TRACK MARK: Filters, on the map: arrange": "sim-galaxy.test.js" };
const FIRST = { "SHIFT_HOLD SYNC: Automix, Radio off": ["SHIFT", "SYNC"] };      /* so that there is something to switch off */
const ON = { deckc: "mix", automix_key: "on", stems: "on", slip: "on", fxtime: "on", fx_page: "on", call_keys: "extendrr" };
test("every button in the table does what it says", { skip: table.length ? false : "this version has no table of the buttons" }, async (t) => {
  const bad = [], named = new Set(); let done = 0;
  for (const entry of table) {
    const name = `${entry.how} ${entry.key}: ${entry.what}`; named.add(name);
    if (ELSEWHERE[name]) continue;
    if (!MEANS[name]) { bad.push(`${name}: this test does not know what it means`); continue; }
    if (entry.set === "call_keys" && !(panels && is("mods/beatx/fx_play.c", "xrr_panel_add"))) continue;
    const engine = await start(entry.at === "VJ" ? "vj view" : "cdj view", [...(entry.holds === "STOCK" ? ["screen_keys = stock"] : entry.holds === "OTHER" ? ["menu_screen = stock", "info_screen = stock", "tag_list = stock", "browser = stock"] : []), ...(ON[entry.set] ? [`${entry.set} = ${ON[entry.set]}`] : [])]);
    if (entry.at === "LIST") { press(engine, entry.holds === "STOCK" ? KEY.BROWSE : ID.BROWSE); engine.step(900); if (!/^our song list/.test(seen(engine))) continue; } if (entry.at === "MENU") { press(engine, KEY.MENU); engine.step(400); }
    if (FIRST[name]) use(engine, ...FIRST[name]);
    const before = logged(engine).length, kept = use(engine, entry.how, entry.key);
    if (!MEANS[name]({ engine, kept, lines: logged(engine).slice(before) })) bad.push(`${name}: ${kept ? "ours" : "stock"}, ${seen(engine)}, ${logged(engine).slice(before).slice(0, 3).join(" | ")}`); else done += 1;
  }
  for (const name of [...Object.keys(MEANS), ...Object.keys(ELSEWHERE)]) if (!named.has(name) && !/^HOLD MENU/.test(name)) bad.push(`${name}: not in the table any more`);
  assert.deepEqual(bad, []); t.diagnostic(`${done} tried, ${Object.keys(ELSEWHERE).length} elsewhere`);
});

/* ------------------------------ one state, by button and in the menu ------------------------------ */
test("what a button changed shows in the menu, and what the menu changed the button knows", async () => {
  const value = (engine, row, where) => { press(engine, KEY.MENU); engine.step(400); assert.ok(menuRow(engine, row, where), row); const it = menu(engine).value; press(engine, KEY.MENU); engine.step(400); return it; };
  const set = (engine, row, detents) => { press(engine, KEY.MENU); engine.step(400); assert.ok(menuRow(engine, row), row); press(engine, KEY.KNOB); if (menu(engine).editing) { turn(engine, detents); press(engine, KEY.KNOB); } engine.step(1200); if (menu(engine).open) { press(engine, KEY.MENU); engine.step(400); } };
  const screen = await start("cdj view"), first = value(screen, "Screen"); use(screen, "SHIFT", "TURN"); const second = value(screen, "Screen"); assert.notEqual(second, first, "Screen, by SHIFT + TURN"); assert.equal(second, setting(screen, "view")?.toUpperCase());
  set(screen, "Screen", -1); assert.equal(value(screen, "Screen"), first, "and back in the menu"); use(screen, "SHIFT", "TURN"); assert.equal(value(screen, "Screen"), second, "the button goes on from there");
  const all = await start("cdj view"); assert.equal(value(all, "All mods"), "ON"); use(all, "BOTH", "SHIFT"); assert.equal(setting(all, "mods"), "off"); use(all, "BOTH", "SHIFT"); assert.equal(setting(all, "mods"), "on"); assert.equal(value(all, "All mods"), "ON");
});

/* ------------------------------ the words, everywhere in the source ------------------------------ */
const NOT_OURS = /\bKNOB:|\bKnob:|KNOB PUSH|KNOB TURN|PUSH KNOB|PUSH the knob|\bPress BACK|\bHold PUSH\b|\b(?:Turn|Push|Back|Info|Menu): |BACK: (?:EXIT|CLOSE|LEAVE|END|close|leave|exit|hide|not now)\b|BACK (?:exits|leaves)\b|^(?:go back|go up|leave it|a step back)$|\b(?:TURN|PUSH|BACK|INFO|BROWSE|TRACK MARK): [A-Z]{4,}/;
const NAMES = ["PUSH on Info:", "SNAP GRID CUE", "TURN: AUTO is", "TURN: AUTO =", "TURN: HEADPHONES", "TURN: STOP, PHONES", "UNTIL BACK:"];      /* a page, a stock item, values, a title */
test("the keys are named consistently: TURN, PUSH, BACK, SHIFT + BACK", { skip: WORDS ? false : "the parts have their own words until they are joined" }, () => {
  const root = new URL("../../source/src/", import.meta.url), bad = [];
  for (const file of fs.readdirSync(root, { recursive: true }).filter((name) => name.endsWith(".c") && !/third_party|credits_text|licence_text/.test(name))) {
    const text = fs.readFileSync(new URL(file, root), "utf8").replace(/\/\*[\s\S]*?\*\//g, (it) => it.replace(/[^\n]/g, " "));
    text.split("\n").forEach((line, i) => { if (/xrr_log|LOG\(/.test(line)) return; for (const [, words] of line.matchAll(/"((?:[^"\\]|\\.)*)"/g)) if (NOT_OURS.test(words) && !NAMES.some((name) => words.includes(name))) bad.push(`${file}:${i + 1} "${words}"`); });
  }
  assert.deepEqual(bad, []);
});

/* The sheet under SHIFT says what TAG TRACK and TAG LIST do now: with our tag list, and with tag_list = up next (words12.py puts it in) */
const TAGS = fs.existsSync(new URL("../../source/src/mods/browse/taglist_page.c", import.meta.url));
for (const tags of ["extendrr", "up next"]) test(`SHIFT held, tag_list = ${tags}: the sheet has the right words for TAG TRACK and TAG LIST, and room for all`, { skip: !WORDS || !TAGS ? "no tag list in this tree" : false }, async () => {
  const engine = await boot("", { config: SHIPPED.replace(/^(splash|tips|tag_list) = .*$/gm, "") + `\nsplash = off\ntips = on\ntag_list = ${tags}\n`, asIs: true }); engine.decks[0].playing = true; engine.step(3000);
  const says = (key) => { shift(engine, true); engine.step(900); const all = engine.menu.texts().map((t) => t.text); shift(engine, false); engine.step(400); const at = all.indexOf(key); return at < 0 ? "" : all[at + 1]; }, ours = tags !== "up next";
  assert.equal(says("TAG LIST"), ours ? "Tagged songs" : "Up Next", "decks");
  press(engine, KEY.BROWSE); engine.step(700);
  for (const level of ["places", "tracks", "songs"]) {
    assert.equal(says("TAG TRACK"), ours ? "Tag or untag" : "Add to Up Next", level); assert.equal(says("HOLD TAG TRACK"), ours ? "To Up Next" : "", level); assert.equal(says("HOLD TAG LIST"), ours ? "Up Next" : "", level);
    if (level !== "songs") { press(engine, KEY.KNOB); engine.step(400); }
  }
  assert.ok(!logged(engine).some((line) => /SHIFT_NO_ROOM/.test(line)), "all of it has room");
});
