/* The FX page WITH DECKS (source/src/mods/beatx/fx_deck.c, fx_bank.c, fx_pads.c): both decks above, the effects as 8 tiles for the 8 pads.
 *
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import { boot, hasModule, press, turn, withShift, shift, logged, KEY, OP, RELEASE } from "./fixtures/sim.mjs";

const there = fs.existsSync(new URL("../../source/src/mods/beatx/fx_deck.c", import.meta.url));
const skip = hasModule("fxpage") && there ? false : "this version of ExtendRR has no FX page with decks";
const start = async (view, lines = "") => { const e = await boot("", { config: `${RELEASE.replace("splash = explode", "splash = off").replace(/^view = .*$/m, `view = ${view}`)}\nfx_page_size = with decks\nfx_more = off\n${lines}` }); e.step(9000); return e; };
const over = (e) => e.screenState().overlay;
const page = (e) => { withShift(e, () => press(e, KEY.COLOR_ECHO, 1)); e.step(700); };
const key = (pad) => [KEY.PAD1 + (pad & 3), (pad >> 2) + 1];
const down = (e, pad) => { const mine = e.key(...key(pad), OP.DOWN); e.step(60); return mine; };
const up = (e, pad) => { const mine = e.key(...key(pad), OP.UP); e.step(300); return mine; };
const tap = (e, pad) => { const mine = down(e, pad); e.step(60); return up(e, pad) && mine; };
const bank = (e, n) => { withShift(e, () => { for (let i = 0; i < n; i += 1) turn(e, 1); }); e.step(200); };
const chosen = (e) => logged(e).filter((l) => /FX_PAGE chosen/.test(l)).at(-1)?.replace(/.*chosen: /, "") ?? "";
/* a picture of the whole plane: the page's own place in it is 2, 290 in every view */
const at = (o, x, y) => o.pixels[(y - (o.h === 480 ? 0 : o.y)) * o.w + x - (o.w === 800 ? 0 : o.x)];
const green = (p) => ((p >> 5) & 63) * 4 > (p >> 11) * 8 + 40 && ((p >> 5) & 63) * 4 > (p & 31) * 8 + 40;
const lit = (e) => { e.step(150); const o = over(e); return [0, 1, 2, 3, 4, 5, 6, 7].filter((i) => { let n = 0; for (let y = 322; y < 372; y += 5) for (let x = 0; x < 80; x += 1) n += green(at(o, 18 + i * 98 + x, y)) ? 1 : 0; return n > 200; }); };
/* both sides' pads are effects: the light sign at the top left is as wide as "PADS = EFFECTS" */
const sign = (e) => { const o = over(e); let n = 0; for (let x = 10; x < 260; x += 1) n += at(o, x, 296) >> 11 > 24 ? 1 : 0; return n; };
const VIEWS = [["cdj view", "cdjview_layout = stacked\n"], ["cdj view", "cdjview_layout = double\n"], ["cdj view", "cdjview_layout = single\n"], ["cdj view", "cdjview_layout = vertical\n"], ["vj view", ""], ["player", ""]];

test("over every view: the page has the lower part, both decks the upper one; closed, the view is as it was", { skip }, async () => {
  for (const [view, lines] of VIEWS) {
    const name = `${view} ${lines.trim()}`, e = await start(view, lines); for (const d of [0, 1]) if (e.decks[d].playing) e.player("play", d); e.step(2500);
    const before = view === "cdj view" ? Uint16Array.from(over(e).pixels) : null;
    page(e); assert.equal(over(e)?.name, "FX page", name); assert.deepEqual(lit(e), [], name); assert.ok(sign(e) > 100, `${name}: PADS = EFFECTS`);
    if (view !== "player") for (const rows of [[0, 140], [150, 288]]) { const o = over(e); let n = 0; for (let y = rows[0]; y < rows[1]; y += 1) for (let x = 0; x < 800; x += 1) n += at(o, x, y) ? 1 : 0; assert.ok(n > 9000, `${name}: a deck in rows ${rows}: ${n}`); }
    assert.ok(tap(e, 1), name); assert.equal(chosen(e), "ECHO", name); assert.deepEqual(lit(e), [1], name); assert.ok(tap(e, 1)); assert.deepEqual(lit(e), [], name);
    press(e, KEY.BACK); e.step(3600); /* after BACK the way out is named for 3 s */ assert.ok(!/^FX/.test(over(e)?.name ?? ""), name);
    if (before) { const now = over(e).pixels; let n = 0; for (let i = 0; i < 800 * 458; i += 1) n += now[i] !== before[i] ? 1 : 0; assert.ok(n < 400, `${name}: ${n} pixels are left over`); }
  }
});
test("a pad: at once; again: off; held: off when let go; SHIFT + TURN: the next eight; the last pad there ends all", { skip }, async () => {
  const e = await start("cdj view"); page(e);
  assert.ok(down(e, 0)); assert.equal(chosen(e), "DELAY"); assert.deepEqual(lit(e), [0], "while it is down"); assert.ok(up(e, 0)); assert.deepEqual(lit(e), [0], "a short press: it stays");
  assert.ok(down(e, 5)); e.step(600); assert.deepEqual(lit(e), [5], "ROLL in its place"); up(e, 5); assert.deepEqual(lit(e), [0], "held: over when let go, and DELAY is back");
  tap(e, 3); assert.deepEqual(lit(e), [3], "REVERB: just that one"); bank(e, 1); assert.deepEqual(lit(e), []); tap(e, 2); assert.equal(chosen(e), "TRANS GATE"); assert.deepEqual(lit(e), [2], "TRANS GATE: just that one");
  down(e, 3); assert.deepEqual(lit(e), [3], "FILTER held: just that one"); e.step(500); up(e, 3); assert.deepEqual(lit(e), [2], "let go: as before"); tap(e, 7); assert.deepEqual(lit(e), []);
});
test("two pads at once: what one sees is what is on, and nothing stays that was held", { skip }, async () => {
  const e = await start("cdj view"); page(e); bank(e, 1);
  down(e, 2); e.step(100); down(e, 4); e.step(500); assert.deepEqual(lit(e), [2, 4], "TRANS GATE and CRUSH"); up(e, 2); assert.deepEqual(lit(e), [4]); up(e, 4); assert.deepEqual(lit(e), []);
});
test("one held and another tapped, or two together: both stay; two of the player's own too; the held one has the knob and BEAT", { skip }, async () => {
  const e = await start("cdj view"); page(e); down(e, 1); e.step(500); tap(e, 3); up(e, 1); assert.deepEqual(lit(e), [1, 3], "ECHO and REVERB"); assert.match(chosen(e), /ECHO\+SPACE/, "ours plays the REVERB");
  tap(e, 1); assert.deepEqual(lit(e), [3]); assert.equal(chosen(e), "REVERB", "alone it is the player's own"); tap(e, 3); assert.deepEqual(lit(e), []);
  down(e, 1); down(e, 4); up(e, 1); up(e, 4); assert.deepEqual(lit(e), [1, 4], "ECHO and TRANS together"); const before = chosen(e), look = () => Uint16Array.from(over(e).pixels).slice(0);
  const on = look(); down(e, 4); e.step(400); for (let i = 0; i < 6; i += 1) turn(e, -1); e.step(200); up(e, 4); assert.deepEqual(lit(e), [1, 4], "set while it was held: it stays"); assert.equal(chosen(e), before, "TURN chose nothing");
  const now = look(); let n = 0; for (let y = 355; y < 374; y += 1) for (let x = 410; x < 500; x += 1) n += now[(y - (over(e).h === 480 ? 0 : over(e).y)) * over(e).w + x - (over(e).w === 800 ? 0 : over(e).x)] !== on[(y - (over(e).h === 480 ? 0 : over(e).y)) * over(e).w + x - (over(e).w === 800 ? 0 : over(e).x)] ? 1 : 0; assert.ok(n > 20, "70 % stands on its tile");
  const beat = e.menu.fx().button; down(e, 4); e.step(400); press(e, KEY.BEAT_RIGHT); e.step(100); up(e, 4); assert.equal(e.menu.fx().button, beat, "BEAT went to the gate's pattern, not to the player"); down(e, 1); e.step(400); press(e, KEY.BEAT_RIGHT); e.step(100); up(e, 1); assert.notEqual(e.menu.fx().button, beat, "with ECHO held it is the player's own"); assert.deepEqual(lit(e), [1, 4]);
});
test("fx_tap = stack: a tap adds to what is on", { skip }, async () => {
  const e = await start("cdj view", "fx_tap = stack\n"); page(e); tap(e, 1); tap(e, 3); assert.deepEqual(lit(e), [1, 3]); tap(e, 0); assert.deepEqual(lit(e), [0, 3], "DELAY in ECHO's place"); tap(e, 3); tap(e, 0); assert.deepEqual(lit(e), []);
});
test("the lights of the pads are the tiles': dim to be pressed, green on, white what goes with the held one, the mode buttons dark; given back: the player's", { skip }, async () => {
  const DIM = 0x222427, GREEN = 0x28ff50, WHITE = 0xffffff, e = await start("cdj view"); e.decks[0].hotCues[2] = 30000; page(e); e.step(3000);
  const all = () => { e.step(100); const l = e.lights().decks; return [0, 1].flatMap((d) => l[d].pads.map((on, i) => (on ? l[d].padColours[i] : 0))); }, modes = (d) => Object.values(e.lights().decks[d].modes).filter(Boolean).length;
  assert.deepEqual(all(), Array(8).fill(DIM), "nothing is on: all can be pressed"); assert.equal(modes(0) + modes(1), 0);
  tap(e, 1); assert.deepEqual(all(), [DIM, GREEN, DIM, DIM, DIM, DIM, DIM, DIM]); down(e, 1); e.step(500); assert.deepEqual(all(), [DIM, DIM, DIM, WHITE, WHITE, DIM, WHITE, DIM], "its pad pressed: ECHO is off at once; REVERB, TRANS and FLANGER can go with it"); tap(e, 6); up(e, 1); assert.deepEqual(all(), [DIM, GREEN, DIM, DIM, DIM, DIM, GREEN, DIM]);
  
  tap(e, 1); tap(e, 6); down(e, 0); e.step(600); const seen = new Set(); for (let i = 0; i < 20; i += 1) seen.add(all()[0]); assert.deepEqual([...seen].sort(), [DIM, GREEN].sort(), "held, and it plays: it flashes"); up(e, 0);
  press(e, KEY.HOT_CUE, 1); assert.deepEqual(all().slice(0, 4).map(Boolean), [false, false, true, false], "HOT CUE: its cues again"); assert.equal(modes(0), 1); assert.equal(modes(1), 0); press(e, KEY.BACK); e.step(500); assert.equal(modes(1), 1, "the page closed: all is the player's");
});
test("the page opens: a light runs once over all eight pads", { skip }, async () => {
  const e = await start("cdj view"), seen = new Set(), white = () => [0, 1].flatMap((d) => e.lights().decks[d].pads.map((on, i) => (on && e.lights().decks[d].padColours[i] === 0xffffff ? 4 * d + i : -1))).filter((i) => i >= 0);
  withShift(e, () => press(e, KEY.COLOR_ECHO, 1)); for (let i = 0; i < 100; i += 1) { e.step(25); const now = white(); assert.ok(now.length <= 2, "one or two at a time"); now.forEach((n) => seen.add(n)); }
  assert.deepEqual([...seen], [0, 1, 2, 3, 4, 5, 6, 7], "from the left to the right"); e.step(500); assert.deepEqual(white(), [], "once");
});
test("pressed, the page goes, let go: the effect ends, and no half of it reaches the player", { skip }, async () => {
  for (const way of [(e) => press(e, KEY.BACK), (e) => page(e), (e) => withShift(e, () => press(e, 0x0409))]) {
    const e = await start("cdj view"), deck = e.decks[0]; deck.hotCues[0] = 30000; const from = deck.positionMs; page(e);
    assert.ok(down(e, 0)); way(e); e.step(700); assert.notEqual(over(e)?.name, "FX page"); assert.ok(up(e, 0), "ours to the end"); e.step(500);
    assert.ok(logged(e).some((l) => /FX_PAGE off/.test(l)), "it is off"); assert.ok(deck.positionMs < from + 9000, "no hot cue");
    assert.equal(e.key(...key(0), OP.DOWN), false, "the next press is the player's"); e.key(...key(0), OP.UP); e.step(50); assert.ok(deck.positionMs >= 30000, "its hot cue");
  }
});
test("HOT CUE, BEAT LOOP, SLIP LOOP and BEAT JUMP give that side's pads back at once, opening the page takes them again; SHIFT + pad of a side that was given back is the player's", { skip }, async () => {
  const e = await start("cdj view"); page(e); const all = sign(e);
  for (const id of [KEY.HOT_CUE, KEY.BEAT_LOOP, KEY.SLIP_LOOP, KEY.BEAT_JUMP]) {
    press(e, id, 1); e.step(300); assert.notEqual(sign(e), all, "the sign says it"); assert.equal(e.key(...key(0), OP.DOWN), false); assert.equal(e.key(...key(0), OP.UP), false); assert.ok(tap(e, 4), "deck 2's are effects still"); tap(e, 4);
    page(e); page(e); assert.equal(sign(e), all); assert.ok(tap(e, 0)); tap(e, 0);
  }
  press(e, KEY.HOT_CUE, 1); e.step(300); shift(e, true); assert.equal(e.key(...key(1), OP.DOWN), false); assert.equal(e.key(...key(1), OP.UP), false); assert.equal(e.key(...key(5), OP.DOWN), true); e.key(...key(5), OP.UP); shift(e, false);
});
test("beat jump's own pages and the gate cue leave a pad alone that is an effect", { skip }, async () => {
  let e = await start("cdj view", "jump = on\n"), deck = e.decks[0]; for (let i = 0; i < 3; i += 1) { press(e, KEY.BEAT_JUMP, 1); e.step(100); }
  const jumps = () => logged(e).filter((l) => /^JUMP deck 1 .*[-+]\d+/.test(l) && !/page \d on/.test(l)).length; assert.equal(deck.padMode, "beat-jump"); tap(e, 1); const own = jumps(), turned = () => logged(e).filter((l) => /^JUMP deck 1 page/.test(l)).length, pages = turned();
  page(e); let from = deck.positionMs; assert.ok(tap(e, 1)); assert.equal(chosen(e), "ECHO"); assert.ok(Math.abs(deck.positionMs - from) < 1500, "no jump"); assert.equal(jumps(), own);
  press(e, KEY.BEAT_JUMP, 1); e.step(200); assert.equal(turned(), pages, "BEAT JUMP gives the pads back and turns no page");
  e = await start("cdj view", "gate_cue = on\n"); deck = e.decks[0]; deck.hotCues[0] = 30000; if (deck.playing) e.player("play", 0); e.step(1000); page(e);
  down(e, 0); assert.equal(e.key(KEY.PLAY, 1, OP.DOWN), false, "PLAY while the pad is held is the player's"); e.key(KEY.PLAY, 1, OP.UP); up(e, 0); assert.ok(!logged(e).some((l) => /^GATE deck/.test(l)), "and letting go stops nothing");
  press(e, KEY.BACK); e.step(300); if (deck.playing) e.player("play", 0); e.step(300); down(e, 0); assert.equal(e.key(KEY.PLAY, 1, OP.DOWN), true, "the page closed: the gate cue works as ever"); e.key(KEY.PLAY, 1, OP.UP); up(e, 0);
});
test("samples have deck 1's pads: they keep them, their names stand above the page, deck 2's are effects", { skip: skip || (hasModule("samples") ? false : "no sample pad") }, async () => {
  const e = await start("cdj view", "sample_pad = on\n"); e.menu.api.studio_samples_stick(0); e.step(2500);
  e.key(KEY.HOT_CUE, 1, OP.DOWN); e.step(700); e.key(KEY.HOT_CUE, 1, OP.UP); e.step(100); press(e, KEY.BACK); e.step(300); page(e);
  tap(e, 0); assert.equal(chosen(e), "", "a sound, no effect"); assert.ok(e.menu.api.studio_samples() & 1); assert.ok(tap(e, 4)); assert.equal(chosen(e), "TRANS");
  const dots = (color) => { const o = over(e); let n = 0; for (let x = 10; x < 780; x += 1) n += at(o, x, 270) === color ? 1 : 0; return n; }, AMBER = (255 >> 3) << 11 | (190 >> 2) << 5, GREEN = (72 >> 3) << 11 | (236 >> 2) << 5 | 112 >> 3;
  assert.ok(dots(GREEN) > 50, "SAMPLES in the line above the page, green: one sounds"); e.step(2500); assert.ok(dots(AMBER) > 50, "and amber when it is over");
});
test("fx_pads = off: the page is there, the pads are the player's, the knob works it", { skip }, async () => {
  const e = await start("cdj view", "fx_pads = off\n"); page(e); assert.equal(e.key(...key(0), OP.DOWN), false); e.key(...key(0), OP.UP); e.step(300); assert.equal(chosen(e), "");
  turn(e, -1); press(e, KEY.KNOB); e.step(500); assert.notEqual(chosen(e), "");
});
