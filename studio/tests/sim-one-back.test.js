/* One BACK is one thing: whatever box of ours is on the screen, BACK takes that one away (or goes back one page in it), and nothing else
 * opens, changes or moves: not our list or menu, no stock screen, not the view, its layout or its zoom, no setting. The key comes to every
 * module that listens (core/xrr_core.c), so each box is tried with all the others there. Through the production C.
 *
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, press, turn, menuRow, withShift, logged, SHIPPED, KEY, OP } from "./fixtures/sim.mjs";

const start = async (view, more) => {
  const keys = ["splash", "view", ...more.map((line) => line.split(" = ")[0])];
  const lines = SHIPPED.replace(new RegExp(`^(${keys.join("|")}) = .*$`, "gm"), "");
  const engine = await boot("", { config: `${lines}\nsplash = off\nview = ${view}\n${more.join("\n")}\n`, asIs: true });
  engine.decks[0].playing = engine.decks[1].playing = true; engine.step(5000); engine.menu.api.studio_stock_slow(90); return engine;
};
const openMenu = (engine) => { press(engine, KEY.MENU); engine.step(300); };      /* as shipped the key alone is ours */
const both = (engine) => { for (const op of [OP.DOWN, OP.UP]) { engine.key(KEY.BEAT_LEFT, 0, op); engine.key(KEY.BEAT_RIGHT, 0, op); engine.step(500); } };
const row = (name, turns = 0) => (engine) => { openMenu(engine); assert.ok(menuRow(engine, name), name); press(engine, KEY.KNOB); for (let i = 0; i < turns; i += 1) turn(engine, 1); if (turns) press(engine, KEY.KNOB); engine.step(2500); };
const lent = (engine) => engine.menu.api.studio_lent();
const BOX = {                                     /* what opens it, settings it needs; stays: BACK is no key of that box, and does nothing at all */
  "FX page, small": { open: both, set: ["fx_page_size = small"] },
  "FX page, full screen": { open: both, set: ["fx_page_size = full screen"] },
  "song info": { open: (engine) => { press(engine, KEY.INFO); engine.step(500); }, views: ["cdj view"], stays: true },
  "Automix window": { open: (engine) => { withShift(engine, () => engine.player("sync", 0)); engine.step(2500); }, set: ["automix_key = on"] },
  "RR Arcade": { open: row("RR Arcade"), is: lent },
  "Demo": { open: row("Demo", 1), is: lent },
  "our song list": { open: (engine) => { press(engine, KEY.BROWSE); engine.step(500); } },
  "the menu": { open: (engine) => { openMenu(engine); engine.step(500); } },
};
/* what is on the screen but for the box: the stock screen, our menu or list, the view with its layout and zoom, what was set or said */
const around = (engine) => ({ stock: engine.menu.api.studio_stock_menu() ? "menu" : engine.menu.stockScreen(), menu: engine.snapshot().menu.open });
const LOUD = /^(SETTING|BRW_OPEN|MENU_OPEN|MENU_SET|CDJVIEW_(ZOOM|LAYOUT|KEY|VIEW)|VISUAL_(KEY|PICTURE|VIEW)|HOME|AUTOMIX off)/;

for (const view of ["cdj view", "vj view", "player"]) test(`${view}: one BACK takes away the box that is up, and does nothing else`, async () => {
  const bad = [], tried = [];
  for (const [name, box] of Object.entries(BOX)) {
    if (box.views && !box.views.includes(view)) continue;
    const engine = await start(view, box.set ?? []), bare = engine.snapshot().overlay, plain = JSON.stringify(engine.menu.settings?.() ?? "");
    box.open(engine); const up = engine.snapshot().overlay;
    if (box.is ? !box.is(engine) : up === bare && !box.stays) { bad.push(`${name}: nothing opened (${up})`); continue; }
    const n = logged(engine).length; press(engine, KEY.BACK, 0, 60); engine.step(900);
    const now = around(engine), said = logged(engine).slice(n), loud = said.filter((line) => LOUD.test(line)); tried.push(`${name} [${up} > ${engine.snapshot().overlay}]`);
    if (now.stock !== "play" || now.menu) bad.push(`${name}: ${JSON.stringify(now)}`);
    if (!box.stays && (box.is ? box.is(engine) : engine.snapshot().overlay === up)) bad.push(`${name}: still up (${up})`);
    if (loud.length) bad.push(`${name}: ${loud.slice(0, 3).join(" | ")}`);
    if (JSON.stringify(engine.menu.settings?.() ?? "") !== plain) bad.push(`${name}: a setting changed`);
  }
  assert.deepEqual(bad, [], tried.join(", "));
  if (process.env.SHOW) console.log(view, tried.join(", "));
});
