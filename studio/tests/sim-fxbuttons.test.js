/* The row BUTTONS of the FX page (source/src/mods/beatx/fx_btn.c) and MY BANK of the Color FX (mods/colorfx): what the unit's own effect
 * buttons play, seen and changed on the page.
 *
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import { createHash } from "node:crypto";
import { screenPixels } from "../tools/png.mjs";
import { boot, hasModule, press, turn, withShift, logged, KEY, OP, RELEASE, openMenu, menuRow } from "./fixtures/sim.mjs";
import { MENU_PAGES } from "../sim/menu-host.js";

const there = fs.existsSync(new URL("../../source/src/mods/beatx/fx_btn.c", import.meta.url));
const skip = hasModule("fxpage") && hasModule("colorfx") && there ? false : "this version of ExtendRR has no row BUTTONS";
const start = async (lines = "") => { const e = await boot("", { config: `${RELEASE.replace("splash = explode", "splash = off")}\n${lines}` }); e.step(9000); return e; };
const page = (e) => { withShift(e, () => press(e, KEY.COLOR_ECHO, 1)); e.step(700); };
const rows = (e, n) => { withShift(e, () => { for (let i = 0; i < Math.abs(n); i += 1) turn(e, Math.sign(n)); }); e.step(300); };
const push = (e) => { press(e, KEY.KNOB); e.step(200); };
const to = (e, d) => { for (let i = 0; i < Math.abs(d); i += 1) turn(e, Math.sign(d)); e.step(150); };
/* the tile i of the row BUTTONS: it is the last row, its last tile the end of all */
const tile = (e, i) => { rows(e, 12); to(e, 12); to(e, i - 7); };
const pad = (e, i, ms = 60) => { e.key(KEY.PAD1 + (i & 3), (i >> 2) + 1, OP.DOWN); e.step(ms); e.key(KEY.PAD1 + (i & 3), (i >> 2) + 1, OP.UP); e.step(300); };
const said = (e, re) => logged(e).filter((l) => re.test(l)).length;
const last = (e, re) => logged(e).filter((l) => re.test(l)).at(-1) ?? "";
const open = (e) => /^FX page/.test(e.screenState().overlay?.name ?? "");
/* what a button plays, by its slot: 1 FILTER, 2 NOISE, 3 DUB ECHO, 4 PITCH */
const plays = (e) => [3, 4, 2, 1].map((slot) => e.menu.colorFxName(slot));

test("the row is the last one, and tells what each button plays; a bank stays what it is when a button of it is changed", { skip }, async () => {
  const e = await start(); page(e); tile(e, 0); assert.ok(open(e));
  const before = plays(e);
  push(e); to(e, 1); push(e);                                               /* DUB ECHO: the next one */
  assert.match(last(e, /^FX_PAGE buttons:/), /The DUB ECHO button now plays .+\. Saved in MY BANK/);
  const now = plays(e); assert.notEqual(now[0], before[0]); assert.deepEqual(now.slice(1), before.slice(1), "the others are as they were");
  assert.ok(open(e), "the page stays");
});

test("BACK leaves it as it was and the page open; TURN moves nothing else meanwhile; the page closed: as it was, too", { skip }, async () => {
  const e = await start(); page(e); tile(e, 0);
  const before = plays(e), n = said(e, /^FX_PAGE buttons:/);
  push(e); to(e, 3); press(e, KEY.BACK); e.step(300);
  assert.ok(open(e)); assert.deepEqual(plays(e), before); assert.equal(said(e, /^FX_PAGE buttons:/), n);
  push(e); to(e, 2); page(e); e.step(300); assert.ok(!open(e)); assert.deepEqual(plays(e), before);
  page(e); assert.ok(open(e)); press(e, KEY.BACK); e.step(300); assert.ok(!open(e), "and BACK is BACK again");
});

test("an effect is on one button only: two change places", { skip }, async () => {
  const e = await start(); openMenu(e);
  const row = (label) => { assert.ok(menuRow(e, label, "effects"), label); return e.snapshot().menu.value; };
  row("Color FX"); push(e); for (let i = 0; i < 9 && e.snapshot().menu.value !== "MY BANK"; i += 1) to(e, 1);      /* the four rows are there only while MY BANK plays */
  assert.equal(e.snapshot().menu.value, "MY BANK"); push(e);
  assert.deepEqual(["DUB ECHO plays", "PITCH plays", "NOISE plays", "FILTER plays"].map(row), ["FILTER ECHO", "CRUSH", "SWEEP", "VOWEL"], "as shipped");
  row("NOISE plays"); push(e);                                              /* SWEEP -> through the list to CRUSH */
  for (let i = 0; i < 14 && e.snapshot().menu.value !== "CRUSH"; i += 1) to(e, -1);
  for (let i = 0; i < 14 && e.snapshot().menu.value !== "CRUSH"; i += 1) to(e, 1);
  assert.equal(e.snapshot().menu.value, "CRUSH"); push(e);
  assert.equal(row("NOISE plays"), "CRUSH"); assert.equal(row("PITCH plays"), "SWEEP", "PITCH has what NOISE had");
});

test("MY BANK by the menu; a cell of another bank plays and MY BANK is back when it is off", { skip }, async () => {
  const e = await start(); page(e); tile(e, 7);
  push(e); to(e, 9); push(e);                                               /* the last tile: the bank */
  assert.match(last(e, /^FX_PAGE buttons:/), /MY BANK/);
  const mine = plays(e); assert.equal(new Set(mine).size, 4);
  rows(e, -12); to(e, -12); rows(e, 1); to(e, 3); push(e); e.step(400);      /* GATE COMP, the last COLOR FX of the second row: FILTER of bank 2, not in MY BANK */
  assert.match(last(e, /^FX_PAGE Color FX/), /Color FX \d$/); assert.notDeepEqual(plays(e), mine, "its bank is there while it sounds");
  push(e); e.step(600); assert.match(last(e, /^FX_PAGE Color FX/), /off$/);
  assert.deepEqual(plays(e), mine, "MY BANK is on the buttons again");
  rows(e, 1); to(e, -2); push(e); e.step(400);                              /* CRUSH under it, two to the left: MY BANK has it on PITCH */
  assert.match(last(e, /^FX_PAGE Color FX/), /Color FX 4$/); assert.deepEqual(plays(e), mine, "one that MY BANK has: its own button plays it");
});

test("a pad plays what its tile says, held for as long as it is held, and the switch's places too", { skip }, async () => {
  const e = await start(); page(e); rows(e, 12);
  pad(e, 0); assert.match(last(e, /^FX_PAGE Color FX/), /Color FX 3$/); pad(e, 0); assert.match(last(e, /^FX_PAGE Color FX/), /off$/);
  pad(e, 3, 900); assert.match(last(e, /^FX_PAGE Color FX/), /off$/, "held: off when it is let go");
  pad(e, 5); assert.equal(e.menu.fx().on, 1, "REVERB"); pad(e, 5); assert.equal(e.menu.fx().on, 0);
});

test("the switch's place takes another effect, and the setting says so", { skip }, async () => {
  const e = await start(); page(e); tile(e, 5); push(e); to(e, 1); push(e);
  assert.match(last(e, /^FX_PAGE buttons:/), /REVERB on the BEAT FX switch now plays TRANS/); assert.match(last(e, /^SETTING beatfx_reverb/), /= trans /);
  push(e); to(e, -1); push(e); assert.match(last(e, /^SETTING beatfx_reverb/), /= stock /, "its own again is STOCK");
});

test("Lock settings: the row shows what the buttons play and changes nothing; the pads still play", { skip }, async () => {
  const e = await start("club_lock = locked\n"); page(e); tile(e, 1); const before = plays(e);
  push(e); to(e, 3); push(e); tile(e, 5); push(e); to(e, 2); push(e); pad(e, 7);
  assert.deepEqual(plays(e), before); assert.equal(said(e, /^FX_PAGE buttons:/), 0, "nothing was changed"); assert.equal(said(e, /^SETTING (beatfx_|colorfx_my)/), 0);
  pad(e, 0); assert.match(last(e, /^FX_PAGE Color FX/), /Color FX \d$/, "playing is not a setting");
});

/* SHIFT + a pad of the page: the banks of the buttons (0 .. 3) and of the switch (4 .. 7) */
const bank = (e, i) => { withShift(e, () => pad(e, i)); e.step(400); };
const cfx = (e) => Number(/buttons (?:BANK (\d)|MY BANK)$/.exec(last(e, /SHIFT \+ pad: COLOR FX/))?.[1] ?? 0);
const places = (e) => logged(e).filter((l) => /^BEATFX_PLACE/.test(l)).slice(-3).map((l) => l.split("= ")[1]);

test("SHIFT + a pad: another bank for the COLOR FX buttons, the same again MY BANK; for the Beat FX switch; no hot cue is touched", { skip }, async () => {
  const e = await start(); e.decks[0].hotCues[1] = 30000; page(e); const cues = [...e.decks[0].hotCues], names = [];
  for (const i of [1, 2, 3, 0]) { bank(e, i); assert.equal(cfx(e), i + 1); names.push(plays(e).join()); }
  assert.equal(new Set(names).size, 4, "four banks, four sets of effects"); assert.ok(open(e), "the page stays");
  bank(e, 0); assert.match(last(e, /SHIFT \+ pad/), /MY BANK/); assert.ok(!names.includes(plays(e).join())); bank(e, 2); assert.equal(plays(e).join(), names[1]);
  bank(e, 5); assert.deepEqual(places(e), ["Delay", "Spiral", "Trans"]); bank(e, 6); assert.match(last(e, /^BEATFX_PLACE beatfx_echo/), /Roll/); assert.match(last(e, /^BEATFX_PLACE beatfx_reverb/), /Pitch/); assert.match(last(e, /^BEATFX_PLACE beatfx_flanger/), /Filter/);
  bank(e, 7); assert.deepEqual(places(e), ["Rev roll", "Crush", "Trans gate"]); assert.match(last(e, /^FX_PAGE the BEAT FX switch/), /plays REV ROLL/); assert.equal(e.screenState().fx.type, 2, "the player stands on TRANS, and the page plays");
  bank(e, 4); assert.match(last(e, /^BEATFX_PLACE beatfx_echo/), /stock/); assert.match(last(e, /SHIFT \+ pad/), /switch STOCK/); assert.equal(e.screenState().fx.type, 5, "the player's own ECHO");
  assert.deepEqual([...e.decks[0].hotCues], cues, "nothing is deleted");
});

test("the menu has both banks too, and says what the pads chose; a place that is set in the menu is heard at once and becomes MY BANK", { skip }, async () => {
  const e = await start(); page(e); bank(e, 5); press(e, KEY.BACK); e.step(300); openMenu(e);
  const row = (label, on = "effects") => { assert.ok(menuRow(e, label, on), label); return e.snapshot().menu.value; };
  assert.equal(row("Beat FX", "main"), "BANK 2"); push(e); to(e, 1); push(e); e.step(400); assert.equal(row("Beat FX", "main"), "BANK 3"); assert.match(last(e, /^BEATFX_PLACE beatfx_echo/), /Roll/);
  assert.ok(!e.menu.menuIds(MENU_PAGES.indexOf("effects")).includes("REVERB plays"), "the three rows wait for MY BANK"); push(e); to(e, 2); push(e); e.step(400); assert.equal(row("Beat FX", "main"), "MY BANK"); assert.match(last(e, /^BEATFX_PLACE beatfx_echo/), /stock/);
  row("REVERB plays"); push(e); to(e, 1); push(e); e.step(600); assert.match(last(e, /^BEATFX_PLACE beatfx_reverb/), /Delay/); assert.equal(row("Beat FX", "main"), "MY BANK");
  assert.equal(row("Beat FX now"), "ECHO"); push(e); to(e, 1); push(e); e.step(600); assert.equal(e.screenState().fx.type, 6, "DELAY, whatever the bank has"); assert.equal(row("Beat FX", "main"), "MY BANK");
  assert.equal(e.key(KEY.SHIFT, 1, OP.DOWN), false); e.key(KEY.SHIFT, 1, OP.UP);
});

test("SHIFT held: the page shows the banks; let go, or SHIFT + TURN: the effects", { skip }, async () => {
  const e = await start(); page(e); const see = () => createHash("sha1").update(screenPixels(e.screenState().overlay)).digest("hex");
  const effects = see(); e.key(KEY.SHIFT, 1, OP.DOWN); e.step(100); assert.equal(see(), effects, "a quick SHIFT shows nothing"); e.step(300); const banks = see(); assert.notEqual(banks, effects);
  pad(e, 1); assert.notEqual(see(), banks, "the other bank is the white one"); turn(e, 1); e.step(100); const row = see(); e.step(500); assert.equal(see(), row, "SHIFT is used for TURN: no banks");
  e.key(KEY.SHIFT, 1, OP.UP); e.step(300); assert.ok(open(e)); e.key(KEY.SHIFT, 1, OP.DOWN); e.step(400); const again = see(); e.key(KEY.SHIFT, 1, OP.UP); e.step(300); assert.notEqual(see(), again);
});

/* What the three places of the switch bring in each bank, by the player's own type and by what the page plays in its place */
const move = (e, type) => { e.menu.switch("effect", type); e.step(500); };
test("the switch moved in every bank: what is heard is what the bank says, FX ON or OFF as it was", { skip }, async () => {
  const e = await start(), ours = (from) => logged(e).slice(from).filter((l) => /^FX_PAGE the BEAT FX switch plays/.test(l)).map((l) => l.split("plays ")[1]);
  const HEARD = [[[5, "ECHO"], [1, "REVERB"], [4, "FLANGER"]], [[6, "DELAY"], [7, "SPIRAL"], [2, "TRANS"]], [[3, "ROLL"], [8, "PITCH"], [2, "FILTER", 1]], [[2, "REV ROLL", 1], [2, "CRUSH", 1], [2, "TRANS GATE", 1]]];
  press(e, KEY.FXON); e.step(300); openMenu(e); assert.ok(menuRow(e, "Beat FX", "main"));
  for (const [bank, places] of HEARD.entries()) {
    if (bank) { push(e); to(e, 1); push(e); e.step(600); }
    for (const [i, [type, name, page]] of places.entries()) {
      const from = logged(e).length; move(e, [5, 1, 4][i]);
      assert.equal(e.screenState().fx.type, type, `bank ${bank}, ${name}`); assert.deepEqual(ours(from), page ? [name] : [], name); assert.ok(e.screenState().fx.on, "FX stays ON");
    }
  }
  push(e); to(e, -3); push(e); e.step(600); assert.equal(e.screenState().fx.type, 4, "STOCK: the switch stands at FLANGER");
  const from = logged(e).length; move(e, 5); assert.equal(logged(e).slice(from).filter((l) => /^SELECT_APPLIED/.test(l)).length, 0, "at STOCK nothing of ours follows the switch");
});

test("a file with one of the three starts with MY BANK; with the FX page off its four are not promised", { skip }, async () => {
  const e = await start("beatfx_reverb = crush\n"); openMenu(e); assert.ok(menuRow(e, "Beat FX", "main")); assert.equal(e.snapshot().menu.value, "MY BANK"); assert.equal(e.screenState().fx.type, 5, "ECHO stays: nothing was set there");
  const off = await start("beatfx_echo = crush\nfx_page = off\n"); assert.equal(off.screenState().fx.type, 5, "without the page: the position's own"); assert.equal(said(off, /^SELECT_APPLIED/), 0);
});

test("a held COLOR FX button: what is in the bank stands on the screen for four seconds", { skip }, async () => {
  const e = await start("view = cdj view\n"); const sign = () => e.screenState().overlay?.name === "bank sign";
  assert.ok(!sign()); e.menu.set("colorFxBank", 2); e.step(400); assert.ok(sign(), "it says so"); e.step(4500); assert.ok(!sign(), "and goes");
  openMenu(e); e.menu.set("colorFxBank", 1); e.step(400); press(e, KEY.BACK); e.step(300); assert.ok(!sign(), "the menu has said it");
});
