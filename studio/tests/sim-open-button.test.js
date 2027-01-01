/* Studio's "Open MODS menu" button and its hint (sim/hints.js openMenu) open the menu whichever way the keys are set: with the
 * key rule SHIFT + MENU is the stock menu. What Studio says about the keys for a screen is what they do, for both values of screen_keys.
 *
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { GESTURES, keysNow, openMenu } from "../sim/hints.js";
import { boot, press, withShift, explained, SHIPPED, KEY } from "./fixtures/sim.mjs";

const KEYS_STOCK = SHIPPED.replace("screen_keys = extendrr", "screen_keys = stock");
/* the hints' helpers without a page: the clock runs while run(ui) waits in real time */
async function byHand(engine, run) {
  const key = (id, channel, op, value) => { engine.key(id, channel, op, value); engine.step(15); };
  const ui = { api: { engine }, key, light() {}, press: async (_selector, go) => go(), tap: async (_selector, id, channel) => { key(id, channel, 0); engine.step(60); key(id, channel, 2); engine.step(60); } };
  const clock = setInterval(() => engine.step(20), 15);
  try { await run(ui); engine.step(200); } finally { clearInterval(clock); }
}

for (const [name, config] of [["as shipped", SHIPPED], ["screen_keys = stock", SHIPPED.replace("screen_keys = extendrr", "screen_keys = stock")], ["start = stock", SHIPPED.replace("start = extendrr", "start = stock")]]) test(`the button opens the menu: ${name}`, async () => {
  const engine = await boot("", { config, asIs: true }); engine.step(5000);
  const key = (id, channel, op, value) => { engine.key(id, channel, op, value); engine.step(15); };
  const ui = { api: { engine }, key, light() {}, press: async (_selector, run) => run(), tap: async (_selector, id, channel) => { key(id, channel, 0); key(id, channel, 2); } };
  const clock = setInterval(() => engine.step(20), 15);
  try {
    await openMenu(ui); engine.step(200); assert.ok(engine.snapshot().menu.open); assert.equal(engine.menu.stockScreen(), "play");
    await openMenu(ui); engine.step(200); assert.ok(engine.snapshot().menu.open, "it was open: it stays");
  } finally { clearInterval(clock); }
});

test("as shipped: SHIFT + MENU is explained as the stock menu", async () => {
  const engine = await boot("", { config: SHIPPED, asIs: true }); engine.step(5000); withShift(engine, () => press(engine, KEY.MENU));
  assert.equal(engine.snapshot().menu.open, false); assert.match(explained(engine).join(), /SHIFT \+ MENU opens the stock menu/);
});

test("the button opens the menu from a stock screen that was opened with SHIFT, whose keys are all stock", async () => {
  for (const key of [KEY.MENU, KEY.BROWSE, KEY.TAG_LIST, KEY.INFO]) {
    const engine = await boot("", { config: SHIPPED, asIs: true }); engine.step(5000);
    withShift(engine, () => press(engine, key)); engine.step(300); assert.ok(engine.menu.stockMenu() || engine.menu.stockScreen() !== "play");
    await byHand(engine, openMenu); assert.equal(engine.snapshot().overlay, "menu"); assert.equal(engine.menu.stockScreen(), "play");
  }
});

test("Show me for Info ends on Info, whatever row the menu was left on", async () => {
  const demo = GESTURES.find((gesture) => gesture.title.includes("(Info)")), engine = await boot("", { config: SHIPPED, asIs: true }); engine.step(5000);
  for (const time of ["first", "again"]) {
    await byHand(engine, demo.run); assert.equal(engine.snapshot().menu.page, "info", time);
    press(engine, KEY.INFO); engine.step(300); assert.equal(engine.snapshot().menu.open, false);
  }
});

test("the line about the keys goes by the setting Tag list", async () => {
  for (const [value, tags] of [["extendrr", true], ["up next", false], ["stock", false]]) { const engine = await boot("", { config: SHIPPED.replace(/^tag_list = .*$/m, `tag_list = ${value}`), asIs: true }); engine.step(3000); assert.equal(engine.snapshot().settings.tagList, tags, value); }
  assert.match(keysNow(true, true, true, true, false), /TAG LIST your tagged songs\. Hold TAG LIST: Up Next\./); assert.match(keysNow(true, true, true, false, false), /TAG LIST Up Next\. With SHIFT/);
  assert.match(keysNow(true, true, true, false, true), /SHIFT \+ TAG LIST opens Up Next\.$/); assert.match(keysNow(false, true, true, true, false), /SHIFT \+ TAG LIST your tagged songs/);
});

/* [key, what it says alone, what it says with SHIFT]; "" = ours has the press, and shows it. */
const SAYS = {
  "as shipped": [SHIPPED, "extendrr", [
    [KEY.MENU, "", /^SHIFT \+ MENU opens the stock menu.* MENU alone opens the ExtendRR menu\.$/],
    [KEY.BROWSE, "", /^SHIFT \+ BROWSE opens the stock list.* BROWSE alone opens the ExtendRR song list\.$/],
    [KEY.TAG_LIST, "", /^SHIFT \+ TAG LIST opens the stock tag list.* TAG LIST alone opens your tagged songs. Hold: Up Next\.$/],
    [KEY.INFO, "", /^SHIFT \+ INFO shows the stock track details.* INFO alone shows the loaded songs/],
    [KEY.SOURCE_FIRST + 2, "", /^SHIFT \+ USB 1 opens the stock list.* USB 1 alone opens it in the ExtendRR song list/],
  ]],
  "screen_keys = stock": [KEYS_STOCK, "stock", [
    [KEY.MENU, /^MENU opens the stock menu.* For the ExtendRR menu, press SHIFT \+ MENU\.$/, ""],
    [KEY.TAG_LIST, /^TAG LIST opens the stock tag list.* SHIFT \+ TAG LIST opens your tagged songs. Hold: Up Next\.$/, ""],
    [KEY.INFO, "", /^INFO shows the stock track details.* Hold INFO for half a second to open the [Mm]enu\.$/],
  ]],
  "Song list = STOCK": [SHIPPED.replace(/^browser = mods/m, "browser = stock"), "extendrr", [
    [KEY.BROWSE, /^BROWSE opens the stock list.* SHIFT \+ BROWSE opens the ExtendRR song list\.$/, ""],
    [KEY.SOURCE_FIRST + 2, /^USB 1 opens the stock list.* SHIFT \+ USB 1 opens it in the ExtendRR song list/, ""],
  ]],
  "Menu, Song info and Tag list = STOCK": [SHIPPED.replace(/^(menu_screen|info_screen|tag_list) = .*$/gm, "$1 = stock"), "extendrr", [
    [KEY.MENU, /^MENU opens the stock menu.* For the ExtendRR menu, press SHIFT \+ MENU\.$/, ""],
    [KEY.TAG_LIST, /^TAG LIST opens the stock tag list.* SHIFT \+ TAG LIST opens Up Next\.$/, ""],
    [KEY.INFO, /^INFO shows the stock track details.* SHIFT \+ INFO shows the loaded songs/, ""],
  ]],
};
for (const [name, [config, keys, rows]] of Object.entries(SAYS)) test(`what a key says is what it does: ${name}`, async () => {
  for (const [key, alone, shifted] of rows) for (const [says, hand] of [[alone, (engine) => press(engine, key, 0, 60)], [shifted, (engine) => withShift(engine, () => press(engine, key, 0, 60))]]) {
    const engine = await boot("", { config, asIs: true }); engine.step(5000); assert.equal(engine.snapshot().screenKeys, keys);
    engine.seen.length = 0; hand(engine); engine.step(300);
    const text = explained(engine).join(), stock = engine.menu.stockMenu() || engine.menu.stockScreen() !== "play";
    if (says) assert.match(text, says); else assert.equal(text, "", `${key.toString(16)}: ours`);
    assert.equal(stock, Boolean(says), `${key.toString(16)}: ${text}`);
    if (!stock) continue;
    engine.seen.length = 0; press(engine, key, 0, 60); engine.step(300);
    if (key < KEY.SOURCE_FIRST || key > KEY.SOURCE_LAST) assert.match(explained(engine).join(), / closes /, "the same key leaves it");
  }
});

/* menu.c back_key: with the key rule on and no view that shows (the full-screen page covers it), BACK goes on to open our song list. */
test("BACK on the FX page closes the page and opens nothing", async () => {
  const engine = await boot("", { config: SHIPPED, asIs: true }); engine.step(5000);
  for (const op of [0, 2]) { engine.key(KEY.BEAT_LEFT, 0, op); engine.key(KEY.BEAT_RIGHT, 0, op); engine.step(500); }
  assert.match(engine.snapshot().overlay, /^FX page/);
  press(engine, KEY.BACK, 0, 60); engine.step(500); assert.equal(engine.snapshot().menu.open, false, engine.snapshot().overlay);
});

/* menu.c info_key: INFO is only a tap while MENU alone is ours. With Menu = STOCK a hold opens the menu, as with screen_keys = stock. */
test("INFO held opens the menu exactly when MENU alone is the player's", async () => {
  const hold = (engine) => { engine.key(KEY.INFO, 0, 0); engine.step(700); const open = engine.snapshot().menu.open; engine.key(KEY.INFO, 0, 2); engine.step(300); return open; };
  for (const [name, config, opens] of [["as shipped", SHIPPED, false], ["Menu = STOCK", SHIPPED.replace(/^menu_screen = .*$/m, "menu_screen = stock"), true], ["screen_keys = stock", KEYS_STOCK, true]]) {
    const engine = await boot("", { config, asIs: true }); engine.step(5000);
    assert.equal(hold(engine), opens, name);
  }
});
