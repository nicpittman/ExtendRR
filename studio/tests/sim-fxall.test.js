/* The FX page with ALL EFFECTS in sight (source/src/mods/beatx/fx_all.c), as it ships: COLOR FX at the left on deck 1's pads, BEAT FX at the
 * right on deck 2's, a row for each eight, and the pads play the row that is twice as high.
 *
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import { boot, hasModule, press, turn, withShift, logged, KEY, OP, RELEASE } from "./fixtures/sim.mjs";

const there = fs.existsSync(new URL("../../source/src/mods/beatx/fx_all.c", import.meta.url));
const skip = hasModule("fxpage") && there ? false : "this version of ExtendRR has no FX page with all effects";
const start = async (view, lines = "", release = RELEASE) => { const e = await boot("", { config: `${release.replace("splash = explode", "splash = off").replace(/^view = .*$/m, `view = ${view}`)}\nfx_more = on\n${lines}` }); e.step(9000); return e; };
const over = (e) => e.screenState().overlay;
const page = (e) => { withShift(e, () => press(e, KEY.COLOR_ECHO, 1)); e.step(1300); };
const down = (e, i) => { const mine = e.key(KEY.PAD1 + (i & 3), (i >> 2) + 1, OP.DOWN); e.step(60); return mine; };
const up = (e, i) => { e.key(KEY.PAD1 + (i & 3), (i >> 2) + 1, OP.UP); e.step(400); };
const tap = (e, i) => { const mine = down(e, i); up(e, i); return mine; };
const rows = (e, n) => { withShift(e, () => { for (let i = 0; i < Math.abs(n); i += 1) turn(e, Math.sign(n)); }); e.step(300); };
const at = (o, x, y) => o.pixels[(y - (o.h === 480 ? 0 : o.y)) * o.w + x - (o.w === 800 ? 0 : o.x)];
const green = (p) => ((p >> 5) & 63) * 4 > (p >> 11) * 8 + 40 && ((p >> 5) & 63) * 4 > (p & 31) * 8 + 40, light = (p) => (p >> 11) > 24 && (p & 31) > 24;
const X = (i) => 2 + 96 + i * 86 + (i > 3 ? 5 : 0), LOW = 18, HIGH = 38, TOP = 290 + 20;
const top = (row, high) => TOP + row * (LOW + 3) + (row > high ? HIGH - LOW : 0);
/* the row the pads play: the high one, with PADS before it; -1 = one of the others, alone on the page */
const high = (e) => { const o = over(e); for (let r = 0; r < 5; r += 1) if (light(at(o, 2 + 10, top(r, r) + 3)) && light(at(o, 2 + 84, top(r, r) + 34))) return r; return -1; };
/* the green tiles, as "row.place" from 0; the last lines of a tile have no letters */
const lit = (e) => { e.step(200); const o = over(e), on = [], h = high(e); for (let r = 0; r < 5; r += 1) for (let i = 0; i < 8; i += 1) { let n = 0; for (let x = 6; x < 78; x += 1) n += green(at(o, X(i) + x, top(r, h) + (r === h ? HIGH - 5 : LOW - 3))) ? 1 : 0; if (n > 30) on.push(`${r}.${i}`); } return on.join(" "); };
const last = (e, re) => logged(e).filter((l) => re.test(l)).at(-1) ?? "";
const beat = (e) => e.menu.fx().on === 1;
/* COLOR FX 0 .. 3, BEAT FX 4 .. 7: row 0 DUB ECHO PITCH NOISE FILTER, DELAY ECHO SPIRAL REVERB; 2 .. SPACE CRUSH SWEEP JET, REV ROLL BACKSPIN GATE TREMOLO; 4 CUT, ECHO OUT, -, ALL OFF, SPACE NOISE UP RISER PHONE */
const NOISE = 2, ECHO = 5, REVERB = 7;

test("in every view: both decks above, nothing on, closed and gone", { skip }, async () => {
  for (const view of ["cdj view", "vj view", "player"]) {
    const e = await start(view); page(e); assert.equal(over(e)?.name, "FX page", view); assert.equal(high(e), 0, view); assert.equal(lit(e), "", view);
    assert.ok(tap(e, ECHO), view); assert.equal(lit(e), "0.5", `${view}: ECHO`); assert.ok(beat(e)); tap(e, ECHO); assert.equal(lit(e), "", view); assert.ok(!beat(e));
    press(e, KEY.BACK); e.step(3600); assert.ok(!/^FX/.test(over(e)?.name ?? ""), view);
  }
});
test("COLOR FX at the left, BEAT FX at the right: one of each at once, and a tap on one side leaves the other alone; the bank comes along by itself", { skip }, async () => {
  const e = await start("cdj view"), stock = [3, 4, 2, 1]; page(e); tap(e, ECHO);
  tap(e, NOISE); assert.equal(lit(e), "0.2 0.5", "NOISE beside ECHO"); assert.match(last(e, /FX_PAGE Color FX/), new RegExp(`Color FX ${stock[2]}`));
  rows(e, 1); assert.equal(high(e), 1); tap(e, 2); assert.equal(lit(e), "0.5 1.2", "NOISE+ in place of NOISE"); assert.match(last(e, /MENU_CFX_BANK/), /1 -> 2/);
  tap(e, 7); assert.equal(lit(e), "1.2 1.7", "PITCH in place of ECHO, NOISE+ plays on"); tap(e, 7); rows(e, -1); tap(e, ECHO); rows(e, 1);
  tap(e, 2); assert.equal(lit(e), "0.5", "again: off, ECHO plays on"); rows(e, 2); assert.equal(high(e), 3); tap(e, 3); assert.equal(lit(e), "0.5 3.3", "VOWEL"); assert.match(last(e, /MENU_CFX_BANK/), /2 -> 4/);
  down(e, 1); e.step(500); assert.equal(lit(e), "0.5 3.1", "held"); up(e, 1); assert.equal(lit(e), "0.5", "over when let go");
});
test("one that takes the place of another on its side: the foot says so, and it goes again", { skip }, async () => {
  const e = await start("cdj view"); page(e); tap(e, ECHO); assert.ok(!answers(e), "the first one takes nobody's place"); tap(e, NOISE); assert.ok(!answers(e), "nor does the other side's");
  tap(e, REVERB); assert.ok(answers(e), "REVERB in place of ECHO"); assert.equal(lit(e), "0.2 0.7"); e.step(3200); assert.ok(!answers(e)); tap(e, 1); assert.ok(answers(e), "PITCH in place of NOISE"); assert.equal(lit(e), "0.1 0.7");
});
test("one pad is one effect, two pads are two; PUSH is as a pad, SHIFT + PUSH is both", { skip }, async () => {
  const e = await start("cdj view"); page(e); rows(e, 3);
  tap(e, 7); down(e, 6); assert.equal(lit(e), "3.6", "JET, from its press on: no VOWEL beside it"); up(e, 6); assert.equal(lit(e), "3.6"); tap(e, 6); rows(e, -1); tap(e, 7);
  down(e, 7); e.step(500); tap(e, 6); up(e, 7); assert.equal(lit(e), "2.6 2.7", "TREMOLO held, GATE tapped: both");
  press(e, KEY.KNOB); e.step(500); assert.equal(lit(e), "2.7", "PUSH on GATE, which is on: off"); rows(e, 1); turn(e, -1); press(e, KEY.KNOB); e.step(500); assert.equal(lit(e), "3.5", "PUSH: just CRUSH");
  turn(e, -1); withShift(e, () => press(e, KEY.KNOB)); e.step(500); assert.equal(lit(e), "3.4 3.5", "SHIFT + PUSH: FILTER beside it");
});
test("the last row ends things; the others stand alone on the page, one row further", { skip }, async () => {
  const e = await start("cdj view"); page(e); tap(e, ECHO); rows(e, 2); tap(e, 0); assert.equal(lit(e), "0.5 2.0"); rows(e, 2); assert.equal(high(e), 4); tap(e, 3); assert.equal(lit(e), "", "ALL OFF");
  tap(e, 4); assert.equal(lit(e), "4.4", "SPACE"); rows(e, 9); assert.match(over(e)?.name, /FX page/); assert.equal(high(e), -1, "no row of the effects"); rows(e, -9); assert.equal(high(e), 0); assert.equal(lit(e), "4.4", "and back again");
});
test("COLOR FX banks off: the player's four, and nothing that cannot be had", { skip }, async () => {
  const e = await start("cdj view", "", RELEASE.replace(/^colorfx_bank\d = .*$/gm, "")); page(e); tap(e, 0); assert.equal(lit(e), "0.0"); rows(e, 2); tap(e, 0); assert.equal(lit(e), "0.0", "an empty place does nothing");
});
/* what is on, in the right half of the line under the rows, or in both; and the foot: 1 = it is one strip, an answer to a press */
const line = (e, y0, y1, x0 = 4) => { const o = over(e); let h = 0; for (let y = y0; y < y1; y += 1) for (let x = x0; x < 796; x += 1) h = (h * 31 + at(o, x, y)) >>> 0; return `${o.name} ${h}`; };
const now = (e) => line(e, 434, 456, 404), colors = (e) => { const o = over(e); let h = 0; for (let y = 434; y < 456; y += 1) for (let x = 14; x < 66; x += 1) h = (h * 31 + at(o, x, y)) >>> 0; return h; };
const answers = (e) => (at(over(e), 792, 470) >> 11) + (at(over(e), 792, 470) & 31) > 8;
test("CUT and ECHO OUT with nothing on: the page says so for 3 seconds, and nothing else happens; CUT ends a COLOR FX too", { skip }, async () => {
  const e = await start("cdj view"); page(e); rows(e, 4); assert.ok(!answers(e));
  for (const [pad, name] of [[0, "CUT"], [1, "ECHO OUT"]]) {
    assert.ok(tap(e, pad)); assert.ok(answers(e), `${name}: an answer at the foot`); assert.match(last(e, /by its pad/), new RegExp(`FX_PAGE ${name} by its pad, nothing is on`)); assert.ok(!beat(e)); assert.equal(lit(e), "");
    e.step(3200); assert.ok(!answers(e), `${name}: gone again`);
  }
  rows(e, -4); tap(e, NOISE); assert.equal(lit(e), "0.2", "NOISE"); rows(e, 4); tap(e, 1); assert.ok(answers(e)); assert.match(last(e, /by its pad/), /ECHO OUT by its pad, only a COLOR FX is on/); assert.equal(lit(e), "0.2", "ECHO OUT is for a BEAT FX: NOISE stays, and the page says why");
  tap(e, 0); assert.equal(lit(e), "", "CUT: NOISE is off"); assert.ok(!answers(e));
});
test("ECHO OUT: its tile is green while the pad is held; a short press says that it wants to be held", { skip }, async () => {
  const e = await start("cdj view"); page(e); tap(e, ECHO); rows(e, 4); down(e, 1); e.step(300); assert.match(lit(e), /4\.1/); up(e, 1); assert.equal(lit(e), ""); assert.ok(!beat(e)); assert.ok(!answers(e), "held for long enough: nothing to say");
  rows(e, -4); tap(e, ECHO); rows(e, 4); tap(e, 1); assert.ok(!beat(e)); assert.ok(answers(e), "a short press");
});
test("SHIFT + FX ON/OFF is no BACKSPIN within a second after an effect has ended, and one again after it, also when it ended by ECHO OUT", { skip }, async () => {
  const e = await start("cdj view"), spins = () => logged(e).filter((l) => /FX_PAGE BACKSPIN with FX off/.test(l)).length, key = () => { withShift(e, () => press(e, 0x448b, 0, 80)); e.step(200); };
  page(e); tap(e, ECHO); assert.ok(beat(e)); tap(e, ECHO); assert.ok(!beat(e)); key(); assert.equal(spins(), 0, "right after it"); assert.ok(!beat(e), "and the player does not get the press: it would switch FX on"); e.step(1200); key(); assert.equal(spins(), 1, "a second later"); e.step(4000);
  tap(e, ECHO); rows(e, 4); down(e, 1); e.step(500); up(e, 1); assert.ok(!beat(e)); e.step(1500); key(); assert.equal(spins(), 2, "ECHO OUT was used: BACKSPIN is there all the same");
});
test("MANUAL pushed: TURN is how fast and chooses nothing, PUSH and it chooses again; BACK closes the page as ever", { skip }, async () => {
  const e = await start("cdj view"), tiles = () => line(e, 350, 430); page(e); rows(e, 2); tap(e, 6); rows(e, 3); assert.equal(high(e), -1, "the patterns of TRANS GATE, and the last of them, MANUAL, stands under its pad"); press(e, KEY.KNOB); e.step(400);
  const was = tiles(), first = now(e); turn(e, 2); e.step(300); const faster = now(e); assert.notEqual(faster, first, "the speed changed"); assert.equal(tiles(), was, "the cursor stayed");
  turn(e, -2); e.step(300); assert.equal(now(e), first, "and back"); press(e, KEY.KNOB); e.step(400); assert.match(over(e)?.name, /FX page/, "PUSH: the page stays"); turn(e, -1); e.step(300); assert.notEqual(tiles(), was, "TURN chooses again");
  press(e, KEY.BACK); e.step(400); assert.ok(!/^FX page/.test(over(e)?.name ?? ""), "BACK closes it");
});
test("which knob: LEVEL/DEPTH at the right, the COLOR knobs at the left, each beside what it plays", { skip }, async () => {
  const e = await start("cdj view"); page(e); tap(e, NOISE); const middle = colors(e), right = now(e);
  for (const deck of [1, 2]) { e.key(0x509c, deck, OP.ABSOLUTE, 900); e.step(300); assert.notEqual(colors(e), middle, `COLOR ${deck}`); assert.equal(now(e), right, "nothing of it at the right"); e.key(0x509c, deck, OP.ABSOLUTE, 512); e.step(300); assert.equal(colors(e), middle, "in the middle again"); }
  tap(e, ECHO); const echo = now(e), left = colors(e); e.key(KEY.LEVEL_DEPTH, 0, OP.ABSOLUTE, 300); e.step(300); assert.notEqual(now(e), echo, "LEVEL/DEPTH"); assert.equal(colors(e), left, "nothing of it at the left");
});
test("a COLOR FX that nobody hears: TURN A COLOR KNOB flashes until one is turned", { skip }, async () => {
  const e = await start("cdj view"); page(e); tap(e, NOISE); e.step(3200); const says = () => { const o = over(e); let n = 0; for (let y = 434; y < 456; y += 1) for (let x = 230; x < 396; x += 1) n += light(at(o, x, y)) ? 1 : 0; return n > 40; };
  const seen = new Set(); for (let i = 0; i < 12; i += 1) { e.step(150); seen.add(says()); } assert.equal(seen.size, 2, "it flashes"); e.key(0x509c, 1, OP.ABSOLUTE, 900); e.step(400); seen.clear(); for (let i = 0; i < 12; i += 1) { e.step(150); seen.add(says()); } assert.deepEqual([...seen], [false], "turned: quiet");
});
test("one side lent to somebody else: that half says so, and the other half plays on", { skip: skip || (hasModule("stems") ? false : "no stems") }, async () => {
  const e = await start("cdj view"); page(e); const head = () => line(e, 292, 308, 100), was = head(); press(e, KEY.HOT_CUE, 1); e.step(400); assert.notEqual(head(), was, "deck 1's pads are HOT CUE again"); tap(e, ECHO); assert.equal(lit(e), "0.5", "deck 2's play the BEAT FX"); assert.ok(!tap(e, NOISE), "deck 1's are the player's"); assert.equal(lit(e), "0.5");
});
