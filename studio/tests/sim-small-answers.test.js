/* Small answers of the screen: PUSH on a row that cannot be used, the card "ON" when a key is pressed, a value with its unit.
 *
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, hasModule, press, withShift, logged, openMenu, menuRow, KEY, OP, RELEASE } from "./fixtures/sim.mjs";
import { screenPixels } from "../tools/png.mjs";

const plain = RELEASE.replace("splash = explode", "splash = off").replace(/^tips = .*$/m, "tips = off");
/* without the last lines of the whole menu: the clocks of both decks run there */
const pic = (e) => { const v = e.screenState().overlay, p = Buffer.from(screenPixels(v)); return p.subarray(0, v.h === 480 ? Math.floor(p.length * 400 / 480) : p.length).toString("base64"); };

for (const [style, size] of [["professional", "full"], ["professional", "small"], ["original", "small"]]) test(`${style}, ${size}: PUSH on a row that cannot be used makes its reason stand out for a moment`, { skip: !hasModule("clips") }, async () => {
  const e = await boot("", { config: `${plain.replace(/^menu_(style|size) = .*$/gm, "")}\nmenu_style = ${style}\nmenu_size = ${size}\n` }); e.step(9000);
  openMenu(e); assert.ok(menuRow(e, "Rickroll", "fun")); e.step(400); const before = pic(e);
  press(e, KEY.KNOB); e.step(300); const now = pic(e); assert.ok(logged(e).some((l) => /^MENU_PUSH Rickroll: not available/.test(l)));
  assert.notEqual(now, before, "one sees that PUSH was understood"); e.step(1600); assert.equal(pic(e), before, "and then it is as it was");
});

test("ExtendRR ON goes with the next key, ALL MODS OFF stays its time", async () => {
  const e = await boot("", { config: plain }); e.step(9000);
  const both = (ms) => { e.key(KEY.SHIFT, 1, OP.DOWN); e.key(KEY.SHIFT, 2, OP.DOWN); e.step(ms); e.key(KEY.SHIFT, 1, OP.UP); e.key(KEY.SHIFT, 2, OP.UP); };
  const name = () => e.screenState().overlay?.name ?? "";
  both(700); e.step(600); const off = name(); assert.match(off, /mods off/); press(e, KEY.CUE, 1); e.step(500); assert.equal(name(), off, "how to come back is said in full");
  e.step(4500); both(700); e.step(700); const on = name(); assert.match(on, /mods/); press(e, KEY.CUE, 1); e.step(400); assert.notEqual(name(), on, "no longer in the way");
});
