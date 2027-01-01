/* BROWSE, BACK and MENU pressed quickly one after the other, in every order: while ours opens or closes none of them may reach the
 * stock player, whose own list or menu nobody asked for would open. Through the production C (menu.c, keyrule.c, home.c), with stock
 * screens that come as late as on a unit.
 *
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, withShift, press, logged, SHIPPED, KEY, OP } from "./fixtures/sim.mjs";

const KEYS = { BROWSE: KEY.BROWSE, BACK: KEY.BACK, MENU: KEY.MENU }, NAMES = Object.keys(KEYS), GAPS = [50, 100, 150], HOLDS = [30, 70];
const orders = NAMES.flatMap((a) => NAMES.flatMap((b) => NAMES.flatMap((c) => NAMES.map((d) => [a, b, c, d]))));
const stock = (engine) => (engine.menu.api.studio_stock_menu() ? "menu" : engine.menu.stockScreen());
const start = async (view, size) => {
  const engine = await boot("", { config: SHIPPED.replace("splash = explode", "splash = off").replace(/^view = .*$/m, `view = ${view}`).replace(/^menu_size = .*$/m, `menu_size = ${size}`), asIs: true });
  engine.decks[0].playing = true; engine.step(5000); engine.menu.api.studio_stock_slow(90); return engine;
};

/* Presses `order`, a new key every `gap` ms, each held for `hold`: two keys may overlap, one key cannot go down twice. Returns the first
 * stock screen that shows, or "" */
function quickly(engine, order, gap, hold) {
  const held = (name, i) => (order[i + 1] === name ? Math.min(hold, gap - 20) : hold);
  const events = order.flatMap((name, i) => [[i * gap, KEYS[name], OP.DOWN], [i * gap + held(name, i), KEYS[name], OP.UP]]).sort((a, b) => a[0] - b[0]);
  const end = events.at(-1)[0] + 900; let at = 0;
  for (const [when, key, op] of [...events, [end, 0, 0]]) {
    while (at < when) { engine.step(10); at += 10; if (stock(engine) !== "play") return `${stock(engine)} at ${at} ms`; }
    if (key) engine.key(key, 0, op);
  }
  return "";
}

for (const [view, size] of [["cdj view", "full"], ["player", "full"], ["cdj view", "small"]]) test(`${view}, ${size} menu: BROWSE, BACK and MENU in every order, 50 to 150 ms apart: the stock list and the stock menu never open`, async () => {
  const engine = await start(view, size), bad = []; assert.equal(stock(engine), "play");
  for (const gap of GAPS) for (const hold of HOLDS) for (const order of orders) {
    const what = quickly(engine, order, gap, hold); if (what) bad.push(`${order.join(" ")} every ${gap} ms, held ${hold}: ${what}`);
    withShift(engine, () => press(engine, KEY.BACK, 0, 40)); engine.step(900);
    if (stock(engine) !== "play" || engine.snapshot().menu.open) { bad.push(`${order.join(" ")} every ${gap}: SHIFT + BACK did not lead to the decks`); break; }
  }
  assert.deepEqual(bad.slice(0, 8), [], `${bad.length} of ${orders.length * GAPS.length * HOLDS.length}; ${logged(engine).slice(-6).join(" | ").slice(0, 600)}`);
});
