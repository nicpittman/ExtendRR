/* SNAPSHOTS (source/src/mods/beatx/fx_snap.c), a bank of the FX page: an empty pad keeps what is on, one push brings it back.
 *
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import { boot, hasModule, press, turn, withShift, logged, KEY, OP, RELEASE } from "./fixtures/sim.mjs";

const there = fs.existsSync(new URL("../../source/src/mods/beatx/fx_snap.c", import.meta.url));
const skip = hasModule("fxpage") && there ? false : "this version of ExtendRR has no snapshots";
const start = async (lines = "") => { const e = await boot("", { config: `${RELEASE.replace("splash = explode", "splash = off")}\n${lines}` }); e.step(9000); return e; };
const page = (e) => { withShift(e, () => press(e, KEY.COLOR_ECHO, 1)); e.step(700); };
const pad = (e, i, op) => e.key(KEY.PAD1 + (i & 3), (i >> 2) + 1, op);
const down = (e, i) => { pad(e, i, OP.DOWN); e.step(60); };
const up = (e, i) => { pad(e, i, OP.UP); e.step(700); };
const tap = (e, i) => { down(e, i); up(e, i); };
const bank = (e, n) => { withShift(e, () => { for (let i = 0; i < Math.abs(n); i += 1) turn(e, Math.sign(n)); }); e.step(200); };
const DELAY = 4, ECHO = 5;                                             /* deck 2's pads: BEAT FX is the right half */
const snaps = (e) => { bank(e, 9); bank(e, -1); };                    /* the last bank is BUTTONS, the one before it ours */
const said = (e) => logged(e).filter((l) => /FX_PAGE/.test(l)).map((l) => l.replace(/.*FX_PAGE /, ""));
const last = (e, re) => said(e).filter((l) => re.test(l)).at(-1) ?? "";
const fx = (e) => { const f = e.menu.fx(); return { on: f.on === 1, beat: f.button, percent: f.percent }; };

test("nothing is on: nothing is kept, and the page says why", { skip }, async () => {
  const e = await start(); page(e); snaps(e); tap(e, 0);
  assert.match(last(e, /snapshot 1/), /Nothing is on: start/);
});
test("ECHO and TRANS GATE kept on a pad; off; one push brings both back, one more takes them away", { skip }, async () => {
  const e = await start(); page(e); tap(e, ECHO); bank(e, 2); turn(e, 1); withShift(e, () => press(e, KEY.KNOB)); e.step(400); const both = last(e, /chosen/); assert.match(both, /ECHO\+GATE/);
  snaps(e); tap(e, 0); assert.match(last(e, /snapshot 1/), /Saved: ECHO \+ TRANS GATE/);
  tap(e, 0); assert.match(last(e, /snapshot 1/), /over: as before/); assert.equal(fx(e).on, false, "all of it is off");
  const n = said(e).length; tap(e, 0); assert.match(last(e, /snapshot 1/), /called back/); assert.ok(said(e).slice(n).some((l) => /chosen: ECHO\+GATE/.test(l)), "both again"); assert.equal(fx(e).on, true);
});
test("held: on until the pad is let go, then what was before is back", { skip }, async () => {
  const e = await start(); page(e); tap(e, ECHO); snaps(e); tap(e, 2); bank(e, -9); tap(e, ECHO); tap(e, DELAY); assert.match(last(e, /chosen/), /DELAY/);
  snaps(e); down(e, 2); e.step(600); assert.match(last(e, /chosen/), /ECHO/); up(e, 2); assert.match(last(e, /chosen/), /DELAY/, "DELAY as before"); assert.equal(fx(e).on, true);
});
test("BEAT comes back with it", { skip }, async () => {
  const e = await start(); page(e); tap(e, ECHO); const was = fx(e).beat; press(e, KEY.BEAT_RIGHT); press(e, KEY.BEAT_RIGHT); e.step(400); const kept = fx(e).beat; assert.notEqual(kept, was);
  snaps(e); tap(e, 0); tap(e, 0); press(e, KEY.BEAT_LEFT); press(e, KEY.BEAT_LEFT); press(e, KEY.BEAT_LEFT); e.step(400); assert.notEqual(fx(e).beat, kept);
  tap(e, 0); e.step(900); assert.equal(fx(e).beat, kept, "as it was kept");
});
test("a loop is kept too: it starts on the deck that is heard, and ends with a second push; a loop of the DJ's own is left alone", { skip }, async () => {
  const e = await start(); const d = e.decks[0]; if (!d.playing) e.player("play", 0); e.step(3000);
  page(e); tap(e, ECHO); e.menu.player.beatLoop(0, 2); e.step(200); snaps(e); tap(e, 3); assert.match(last(e, /snapshot 4/), /ECHO.*LOOP 2/);
  tap(e, 3); assert.equal(d.loop.active, false, "out of the loop"); assert.equal(fx(e).on, false);
  tap(e, 3); assert.equal(d.loop.active, true); assert.equal(d.loop.beats, 2); assert.equal(fx(e).on, true);
  e.menu.player.beatLoop(0, 4); e.step(200); tap(e, 3); assert.equal(fx(e).on, false); assert.equal(d.loop.active, true, "the DJ made it another one: it goes on");
});
test("SHIFT + PUSH empties a pad, what sounds goes on", { skip }, async () => {
  const e = await start(); page(e); tap(e, ECHO); snaps(e); tap(e, 0); withShift(e, () => press(e, KEY.KNOB)); e.step(300);
  assert.equal(fx(e).on, true); tap(e, 0); assert.match(last(e, /snapshot 1/), /Saved: ECHO/, "it saves again");
});
