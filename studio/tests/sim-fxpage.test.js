/* The FX page over the whole screen (source/src/mods/beatx/fx_full.c) and the line that says an effect is on while the page is closed (fx_sign.c). */
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import { boot, hasModule, press, turn, withShift, logged, KEY, RELEASE } from "./fixtures/sim.mjs";

const skip = hasModule("fxpage") ? false : "this version of ExtendRR has no FX page";
const start = async (view, lines = "") => { const e = await boot("", { config: `${RELEASE.replace("splash = explode", "splash = off").replace(/^view = .*$/m, `view = ${view}`)}\n${lines}` }); e.step(9000); return e; };
const over = (e) => e.screenState().overlay;
const FULL = "fx_page_size = full screen\nfx_more = off\n";
const page = (e) => { withShift(e, () => press(e, KEY.COLOR_ECHO, 1)); e.step(700); };
const steps = (e, n) => { for (let i = 0; i < Math.abs(n); i += 1) turn(e, Math.sign(n)); };
const push = (e) => { press(e, KEY.KNOB); e.step(600); };
const both = (e) => { withShift(e, () => press(e, KEY.KNOB)); e.step(600); };      /* SHIFT + PUSH: beside what is on */
/* the tiles that are green: row and column of the page as it ships */
const Y = [59, 103, 164, 225, 286];
const lit = (e) => { const o = over(e), on = []; Y.forEach((y, r) => { for (let c = 0; c < 4; c += 1) { const p = o.pixels[(y + 20) * o.w + 12 + c * 125 + 5]; if (((p >> 5) & 63) * 4 > (p >> 11) * 8 + 24 && ((p >> 5) & 63) * 4 > (p & 31) * 8 + 24) on.push(4 * r + c); } }); return on; };
const chosen = (e) => logged(e).filter((l) => /FX_PAGE chosen/.test(l)).at(-1) ?? "";

test("fx_page_size = full screen: the page takes the whole screen; PUSH is just that one, SHIFT + PUSH joins what is on where the two can, again is off", { skip }, async () => {
  const e = await start("cdj view", FULL); page(e); assert.equal(over(e)?.name, "FX page, full screen"); assert.deepEqual(lit(e), []);
  steps(e, -40); push(e); assert.match(chosen(e), /DELAY/); assert.deepEqual(lit(e), [0]);
  steps(e, 1); push(e); assert.deepEqual(lit(e), [1], "just that one"); steps(e, -1); push(e); assert.deepEqual(lit(e), [0]);
  steps(e, 9); both(e); assert.match(chosen(e), /DELAY\+GATE/); assert.deepEqual(lit(e), [0, 9]);
  steps(e, -8); both(e); assert.match(chosen(e), /ECHO\+GATE/); assert.deepEqual(lit(e), [1, 9], "the player has one of its own at a time");
  assert.ok(logged(e).some((l) => /DELAY is off: only one stock effect at a time/.test(l)));
  push(e); assert.deepEqual(lit(e), [9]); steps(e, 8); push(e); assert.deepEqual(lit(e), []);
  steps(e, -8); push(e); steps(e, 2); both(e); assert.deepEqual(lit(e), [1, 3], "ECHO and REVERB: ours plays the second one"); assert.match(chosen(e), /ECHO\+SPACE/); push(e); assert.deepEqual(lit(e), [1]);
});
test("a COLOR FX goes on beside the Beat FX, ALL OFF ends everything", { skip }, async () => {
  const e = await start("cdj view", FULL); page(e); steps(e, -40); push(e); steps(e, 9); both(e); steps(e, 5); push(e); assert.deepEqual(lit(e), [0, 9, 14], "three");
  steps(e, 5); push(e); assert.deepEqual(lit(e), []);
  steps(e, -5); push(e); assert.deepEqual(lit(e), [14]); press(e, KEY.FX_ON ?? 0x448b); e.step(700); assert.deepEqual(lit(e), [], "FX ON/OFF ends what the page switched on");
});
test("closed with an effect on, every screen says so; off, and the line is gone", { skip }, async () => {
  for (const view of ["vj view", "cdj view", "player"]) {
    const e = await start(view, FULL); page(e); steps(e, -40); steps(e, 14); push(e); page(e); e.step(4000); assert.equal(over(e)?.name, "effect sign", `${view}: COLOR FX NOISE`);
    page(e); assert.deepEqual(lit(e), [14]); push(e); assert.deepEqual(lit(e), [], "it stands on the one that sounds"); page(e); e.step(700); assert.notEqual(over(e)?.name, "effect sign", `${view}: off`);
  }
  const e = await start("vj view", FULL); page(e); steps(e, -40); push(e); page(e); assert.equal(over(e)?.name, "effect sign", "VJ View has no Beat FX of its own");
});
test("as it ships both decks stay above it, with all effects in sight (sim-fxall.test.js)", { skip }, async () => { const e = await start("cdj view"); page(e); assert.equal(over(e)?.name, "FX page"); assert.match(RELEASE, /^fx_page_size = all effects$/m); });
/* the small page's place: a view of ours takes it into its own picture, so its dark tiles are looked for there */
const top = (e) => {
  const o = over(e); if (o?.name !== "FX page") return null; if (o.w === 796) return o.y;
  return [45, 290].find((y) => [2, 3, 4, 5].every((c) => o.pixels[(y + 10) * o.w + 2 + 108 + c * 114 + 20] === ((27 >> 3) << 11 | (35 >> 2) << 5 | 51 >> 3))) ?? -1;
};
test("the small page lies over the deck that does not play, where one deck is above the other", { skip }, async () => {
  const only = (e, deck) => { for (const d of [0, 1]) if (e.decks[d].playing !== (d === deck)) e.player("play", d); e.step(1500); };
  const at = (e) => { page(e); const y = top(e); page(e); return y; };
  for (const [layout, first, second] of [["stacked", 290, 45], ["double", 290, 290]]) {
    const e = await start("cdj view", `fx_page_size = small\ncdjview_layout = ${layout}\n`);
    only(e, 0); assert.equal(at(e), first, `${layout}: deck 1 plays`); only(e, 1); assert.equal(at(e), second, `${layout}: deck 2 plays`);
    only(e, 0); page(e); only(e, 1); assert.equal(top(e), first, "it does not jump while it is open");
  }
});
test("the row with seven more: NOISE RISER is its last tile on the small page, beside NOISE UP on the full one; SHIFT + turn goes by rows", { skip }, async () => {
  let e = await start("cdj view", "fx_page_size = small\nfx_more = on\n"); page(e); steps(e, -40); steps(e, 18); push(e); assert.match(chosen(e), /NOISE RISER/);
  const row = (n) => withShift(e, () => steps(e, n));
  row(1); push(e); row(-1); both(e); assert.match(chosen(e), /RISER\+TREMOLO/, "down to BACKSPIN, the third; up again to the third of the row, and it joins");
  row(-1); both(e); assert.match(chosen(e), /ROLL\+/, "and one up is ROLL");
  e = await start("cdj view", `${FULL}fx_more = on\n`); page(e); steps(e, -40); steps(e, 14); push(e); assert.match(chosen(e), /NOISE RISER/);
});
const panels = fs.existsSync(new URL("../../source/src/mods/menu/callkeys.c", import.meta.url));
test("TRACK MARK hides the page and brings it back, SHIFT + CUE/LOOP CALL < opens it at that deck's half", { skip: skip || (panels ? false : "this version of ExtendRR has no keys for its panels") }, async () => {
  const MARK = 0x0409, CALL = 0x4323, e = await start("cdj view", "fx_page_size = small\ncdjview_layout = stacked\n");
  for (const d of [0, 1]) if (e.decks[d].playing) e.player("play", d); e.step(1500);
  withShift(e, () => press(e, CALL, 1)); e.step(700); assert.equal(over(e)?.name, "FX page"); assert.equal(top(e), 45, "deck 1's key, nobody plays: its half");
  steps(e, -40); push(e); assert.match(chosen(e), /DELAY/);
  withShift(e, () => press(e, MARK)); e.step(700); assert.notEqual(over(e)?.name, "FX page", "hidden");
  withShift(e, () => press(e, MARK)); e.step(700); assert.equal(over(e)?.name, "FX page", "there again");
  withShift(e, () => press(e, CALL, 2)); e.step(700); assert.notEqual(over(e)?.name, "FX page", "it is up: the key hides it");
  withShift(e, () => press(e, CALL, 2)); e.step(700); assert.equal(top(e), 290, "deck 2's key: its half");
  push(e); withShift(e, () => press(e, MARK)); e.step(700); withShift(e, () => press(e, MARK)); e.step(700); assert.notEqual(over(e)?.name, "FX page", "nothing of it is on: TRACK MARK is Player settings again");
});
