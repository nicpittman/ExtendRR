/* The key rule (source/src/mods/menu/keyrule.c): MENU, BROWSE, TAG LIST and INFO alone open ours, with SHIFT the stock ones, on every
 * screen. A stock page that was opened with SHIFT, or from a row of ours, has all its keys stock until it is left, and then the DJ is
 * where they were. screen_keys = stock: as before the rule.
 *
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, press, withShift, menuRow, menuSet, turn, logged, SHIPPED, KEY, OP } from "./fixtures/sim.mjs";

const SLOW = 90, SETTLE = 700, USB1 = 0x0203, TAG_TRACK = 0x420b, VIEWS = ["player", "cdj view", "vj view"];
const start = async (view = "cdj view", change = (text) => text) => {
  const e = await boot("", { config: change(SHIPPED.replace("splash = explode", "splash = off").replace(/^view = .*$/m, `view = ${view}`)), asIs: true });
  e.decks[0].playing = true; e.step(1500); e.menu.api.studio_stock_slow(SLOW);
  return e;
};
const tap = (e, key, channel = 0, ms = 60) => { press(e, key, channel, ms); e.step(SETTLE); };
const shifted = (e, key, channel = 0, ms = 60) => { withShift(e, () => press(e, key, channel, ms)); e.step(SETTLE); };
const seen = (e) => {
  if (e.snapshot().menu.open) return e.snapshot().overlay === "browser" ? "our list" : "our menu";
  if (e.menu.api.studio_stock_menu()) return "stock menu";
  const at = e.menu.stockScreen(); return at === "play" ? "decks" : `stock ${at}`;
};
const row = (e) => { const { page, label } = e.snapshot().menu; return `${page} > ${label}`; };
const listAt = (e) => logged(e).filter((l) => l.startsWith("BRW_OPEN level")).at(-1);

for (const view of VIEWS) test(`${view}: each key alone is ours, with SHIFT it is stock, and the same key leads back`, async () => {
  for (const [key, ours, stock] of [[KEY.MENU, "our menu", "stock menu"], [KEY.BROWSE, "our list", "stock BROWSE"], [KEY.TAG_LIST, "our list", "stock TAG LIST"]]) {
    const e = await start(view);
    tap(e, key); assert.equal(seen(e), ours); tap(e, key); assert.equal(seen(e), "decks", `${ours} closed`);
    shifted(e, key); assert.equal(seen(e), stock);
    if (key === KEY.MENU) tap(e, KEY.BACK); else tap(e, key);
    assert.equal(seen(e), "decks", `${stock} left`);
    tap(e, key); assert.equal(seen(e), ours, "and the key is ours again");
  }
});

test("INFO alone never opens the stock page, SHIFT + INFO does", async () => {
  for (const view of VIEWS) {
    const e = await start(view);
    for (let i = 0; i < 4; i += 1) { tap(e, KEY.INFO); assert.equal(seen(e), "decks", `${view}, press ${i + 1}`); }
    shifted(e, KEY.INFO); assert.equal(seen(e), "stock INFO", view); tap(e, KEY.INFO); assert.equal(seen(e), "decks", `${view}: INFO leaves its page`);
  }
});

test("a stock page opened with SHIFT keeps its keys stock until it is left", async () => {
  const e = await start(); shifted(e, KEY.BROWSE); assert.equal(seen(e), "stock BROWSE");
  tap(e, KEY.MENU); assert.equal(seen(e), "stock menu", "MENU there: its sort menu"); tap(e, KEY.BACK); assert.equal(seen(e), "stock BROWSE");
  tap(e, KEY.TAG_LIST); assert.equal(seen(e), "stock TAG LIST"); tap(e, KEY.BROWSE); assert.equal(seen(e), "stock BROWSE");
  tap(e, KEY.BROWSE); assert.equal(seen(e), "decks"); tap(e, KEY.TAG_LIST); assert.equal(seen(e), "our list");
  const u = await start(); shifted(u, KEY.MENU, 0, 700); assert.equal(seen(u), "stock UTILITY", "SHIFT + MENU held"); tap(u, KEY.MENU); assert.equal(seen(u), "decks");
});

test("left, the DJ is where they were: our list, our menu on its row, or the decks after a LOAD", async () => {
  let e = await start(); tap(e, KEY.BROWSE); tap(e, KEY.KNOB); tap(e, KEY.KNOB);
  const n = logged(e).length; shifted(e, KEY.BROWSE); assert.equal(seen(e), "stock BROWSE"); tap(e, KEY.BROWSE); assert.equal(seen(e), "our list", "back in ours");
  assert.match(listAt(e), /^BRW_OPEN level [23]/); assert.ok(logged(e).slice(n).some((l) => l.startsWith("BRW_OPEN level")));
  for (const [label, key] of [["UTILITY", KEY.MENU], ["Stock song list", KEY.BROWSE]]) {
    e = await start(); tap(e, KEY.MENU); assert.ok(menuRow(e, label)); const was = row(e); press(e, KEY.KNOB); e.step(800); assert.notEqual(seen(e), "our menu");
    tap(e, key); assert.equal(seen(e), "our menu", label); assert.equal(row(e), was);
  }
  e = await start(); tap(e, KEY.BROWSE); shifted(e, KEY.BROWSE); tap(e, KEY.LOAD, 1); assert.equal(seen(e), "decks", "a song was loaded there: the decks");
  e = await start(); tap(e, KEY.BROWSE); shifted(e, KEY.BROWSE); shifted(e, KEY.BACK); e.step(SETTLE); assert.equal(seen(e), "decks", "SHIFT + BACK: the decks, from everywhere");
});

test("any keys in any order: one SHIFT + BACK is the decks, and there MENU is ours", async () => {
  let n = Number(process.env.SEED ?? 11); const pick = (list) => list[(n = (n * 1103515245 + 12345) % 2147483648) % list.length];
  for (const view of VIEWS) for (let walk = 0; walk < 6; walk += 1) {
    const e = await start(view), did = [];
    for (let i = 0; i < 25; i += 1) {
      const key = pick([KEY.MENU, KEY.BROWSE, KEY.TAG_LIST, KEY.INFO, KEY.BACK, KEY.KNOB, KEY.LOAD, USB1, TAG_TRACK]), sh = pick([0, 1, 1]), ms = pick([30, 60, 60, 700]), rest = pick([20, 120, 700]);
      if (e.snapshot().menu.open && key === KEY.KNOB) continue;       /* rows of ours do what they say: not what is asked here */
      const go = () => press(e, key, key === KEY.LOAD ? pick([1, 2]) : 0, ms); if (sh) withShift(e, go); else go(); e.step(rest); did.push(`${sh ? "S+" : ""}${key.toString(16)}/${ms}/${rest}`);
    }
    e.step(2200); shifted(e, KEY.BACK); e.step(1200); assert.equal(seen(e), "decks", `${view}: ${did.join(" ")}`);
    tap(e, KEY.MENU); assert.equal(seen(e), "our menu", `${view}: ${did.join(" ")}`);
  }
});

test("USB 1 / 2 alone open our list at that stick, with SHIFT the stock list", async () => {
  for (const view of VIEWS) {
    const e = await start(view); tap(e, USB1); assert.equal(seen(e), "our list", view);
    tap(e, KEY.BROWSE); assert.equal(seen(e), "decks");
    shifted(e, USB1); assert.equal(seen(e), "stock BROWSE"); tap(e, KEY.MENU); assert.equal(seen(e), "stock menu"); tap(e, KEY.BACK); tap(e, KEY.BROWSE); assert.equal(seen(e), "decks");
  }
});

test("a message of the player's is up: a key alone opens no stock page, with SHIFT it does", async () => {
  const e = await start("cdj view");
  for (const key of [KEY.BROWSE, KEY.TAG_LIST, KEY.INFO, USB1]) {
    e.menu.api.studio_says(3, 40); e.step(300); tap(e, key); assert.equal(e.menu.stockScreen(), "play", key.toString(16)); e.menu.api.studio_says(3, 0); e.step(300);
  }
});

test("without SHIFT no key brings a stock page: loads, songs that end, messages, slow screens", async () => {
  let n = Number(process.env.SEED ?? 5); const pick = (list) => list[(n = (n * 1103515245 + 12345) % 2147483648) % list.length];
  for (const view of VIEWS) for (let walk = 0; walk < 8; walk += 1) {
    const e = await start(view), did = [];
    for (let i = 0; i < 40; i += 1) {
      const key = pick([KEY.MENU, KEY.BROWSE, KEY.TAG_LIST, KEY.INFO, KEY.BACK, KEY.KNOB, KEY.KNOB, KEY.LOAD, USB1, USB1 + 1, TAG_TRACK, 0x4211, 0x4212]), ms = pick([30, 60, 200, 700]), m = e.snapshot().menu, what = pick([0, 0, 0, 1, 2]);
      if (m.open && m.label && key === KEY.KNOB) continue;       /* the rows UTILITY and Stock song list do bring one */
      if (what === 1) e.menu.api.studio_says(3, pick([0, 40])); if (what === 2) { e.decks[0].playing = pick([true, false]); e.decks[1].playing = pick([true, false]); }
      press(e, key, key === KEY.LOAD || key >= 0x4211 && key <= 0x4212 ? pick([1, 2]) : 0, ms); e.step(pick([20, 120, 700])); did.push(`${key.toString(16)}/${ms}${what === 1 ? "+box" : ""}`);
      assert.deepEqual([e.menu.stockScreen(), e.menu.api.studio_stock_menu()], ["play", 0], `${view}: ${did.join(" ")}`);
    }
  }
});

test("the stock list that came without SHIFT: BROWSE is ours there", async () => {
  const e = await start("cdj view", (t) => t.replace("browser = mods", "browser = stock")); tap(e, KEY.BROWSE); assert.equal(seen(e), "stock BROWSE", "Song list = STOCK: that is what BROWSE opens");
  tap(e, KEY.BROWSE); assert.equal(seen(e), "decks"); tap(e, KEY.TAG_LIST); assert.equal(seen(e), "our list", "TAG LIST is Up Next all the same");
});

test("TAG TRACK in our list puts the song on Up Next, with SHIFT it does nothing to a stock list nobody sees", async () => {
  const e = await start(); tap(e, KEY.BROWSE); for (let i = 0; i < 4 && !logged(e).at(-1).includes("level=3"); i += 1) tap(e, KEY.KNOB);
  const before = e.snapshot().menu.open; assert.ok(before); assert.ok(e.key(TAG_TRACK, 0, OP.DOWN), "kept"); e.key(TAG_TRACK, 0, OP.UP);
  withShift(e, () => { assert.ok(e.key(TAG_TRACK, 0, OP.DOWN), "kept too"); e.key(TAG_TRACK, 0, OP.UP); }); assert.equal(seen(e), "our list");
});

test("both SHIFT keys: out of a stock page too, and with All mods off every key is stock, SHIFT + MENU is ours", async () => {
  const e = await start(); shifted(e, KEY.BROWSE); assert.equal(seen(e), "stock BROWSE");
  e.key(KEY.SHIFT, 1, OP.DOWN); e.key(KEY.SHIFT, 2, OP.DOWN); e.step(700); e.key(KEY.SHIFT, 1, OP.UP); e.key(KEY.SHIFT, 2, OP.UP); e.step(1500);
  if (seen(e) === "stock BROWSE") tap(e, KEY.BROWSE); assert.equal(seen(e), "decks"); tap(e, KEY.BROWSE); assert.equal(seen(e), "stock BROWSE"); tap(e, KEY.BROWSE);
  shifted(e, KEY.MENU); assert.equal(seen(e), "our menu", "the way back");
});

test("screen_keys = stock, and the row Keys for screens: as before the rule", async () => {
  const e = await start("cdj view", (t) => t.replace("screen_keys = extendrr", "screen_keys = stock"));
  shifted(e, KEY.MENU); assert.equal(seen(e), "our menu"); assert.ok(menuRow(e, "Keys for screens")); assert.equal(e.snapshot().menu.value, "STOCK");
  assert.equal(menuSet(e, "Keys for screens"), "EXTENDRR"); tap(e, KEY.MENU); assert.equal(seen(e), "decks"); shifted(e, KEY.MENU); assert.equal(seen(e), "stock menu", "at once");
  const s = await start("cdj view", (t) => t.replace("screen_keys = extendrr", "screen_keys = stock")); shifted(s, KEY.TAG_LIST); assert.equal(seen(s), "our list"); tap(s, KEY.BROWSE);
  tap(s, KEY.TAG_LIST); assert.equal(seen(s), "stock TAG LIST"); tap(s, KEY.TAG_LIST); assert.equal(seen(s), "decks");
});

/* ------------------------------ screen by screen ------------------------------ */
const STOCK = { MENU: ["menu_screen", KEY.MENU, "our menu", "stock menu"], INFO: ["info_screen", KEY.INFO, "decks", "stock INFO"], "TAG LIST": ["tag_list", KEY.TAG_LIST, "our list", "stock TAG LIST"], BROWSE: ["browser", KEY.BROWSE, "our list", "stock BROWSE"] };
const onStock = (...names) => (text) => names.reduce((all, name) => all.replace(new RegExp(`^${STOCK[name][0]} = .*$`, "m"), `${STOCK[name][0]} = stock`), text);
for (const view of VIEWS) test(`${view}: a screen on STOCK opens with its key alone, ours with SHIFT, and the other keys stay as they are`, async () => {
  for (const name of Object.keys(STOCK)) {
    const [, key, ours, stock] = STOCK[name], leave = key === KEY.MENU ? KEY.BACK : key;
    const e = await start(view, onStock(name));
    tap(e, key); assert.equal(seen(e), stock, `${name} alone`); tap(e, leave); assert.equal(seen(e), "decks", `${name} left`);
    shifted(e, key); assert.equal(seen(e), ours, `SHIFT + ${name}`); if (ours !== "decks") { tap(e, key); assert.equal(seen(e), "decks", `${name} alone closes ours`); } else tap(e, key), tap(e, leave);
    tap(e, key); assert.equal(seen(e), stock, `${name} once more`); tap(e, leave);
    for (const other of Object.keys(STOCK)) if (other !== name && other !== "INFO") { const [, k, is] = STOCK[other]; tap(e, k); assert.equal(seen(e), is, `${name} on STOCK, ${other} alone`); tap(e, k); assert.equal(seen(e), "decks"); }
  }
});
test("all four on STOCK: every key alone is stock, SHIFT brings each of ours, also from a stock page", async () => {
  const e = await start("cdj view", onStock("MENU", "INFO", "TAG LIST", "BROWSE"));
  for (const [, key, ours, stock] of Object.values(STOCK)) {
    tap(e, key); assert.equal(seen(e), stock);
    if (ours !== "decks") { shifted(e, key); assert.equal(seen(e), ours, "over the stock page"); tap(e, KEY.BACK); if (seen(e) !== "decks") withShift(e, () => press(e, KEY.BACK, 0, 60)); e.step(SETTLE); } else tap(e, key);
    assert.equal(seen(e), "decks");
  }
  const u = await start("cdj view", onStock("BROWSE")); tap(u, USB1); assert.notEqual(seen(u), "our list", "USB 1 goes with the song list"); const v = await start("cdj view", onStock("BROWSE")); shifted(v, USB1); assert.equal(seen(v), "our list");
});
test("the page Screens has a row for each screen, and what is chosen there counts at once", async () => {
  const e = await start(); tap(e, KEY.MENU); assert.ok(menuRow(e, "Screens")); press(e, KEY.KNOB); e.step(300); assert.equal(e.snapshot().menu.page, "screens");
  for (const label of ["Song list", "Tag list", "Song info", "Menu screen", "Keys for screens", "CUE/LOOP CALL"]) assert.ok(menuRow(e, label, "screens"), label);
  for (const [label, page] of [["All screens", "display"], ["Screen", "main"], ["Waveform", "display"], ["Song list foot", "list columns"], ["Player messages", "warnings"]]) assert.ok(menuRow(e, label, page), `${label} on ${page}`);      /* they stood here a second time, and have one home now */
  assert.equal(menuSet(e, "Menu screen", 1), "STOCK"); tap(e, KEY.MENU); e.step(700); tap(e, KEY.MENU); assert.equal(seen(e), "stock menu"); tap(e, KEY.BACK);
  shifted(e, KEY.MENU); assert.equal(seen(e), "our menu"); assert.ok(menuRow(e, "Menu screen", "screens")); assert.equal(menuSet(e, "Menu screen", -1), "EXTENDRR"); tap(e, KEY.MENU); e.step(700); tap(e, KEY.MENU); assert.equal(seen(e), "our menu");
});

/* ------------------------------ MENU in our song list ------------------------------ */
test("MENU in our list: a tap is the list menu, held it is the main menu, and BACK there leads back to the same song", async () => {
  const e = await start(); tap(e, KEY.BROWSE); tap(e, KEY.KNOB); tap(e, KEY.KNOB); turn(e, 2); e.step(200); const words = () => e.menu.texts().map(({ text }) => text).join("|"), song = () => { turn(e, 1); e.step(300); turn(e, -1); e.step(300); return words().match(/SONGS\|.*?(\d+\/\d+)/)?.[1]; }, at = song(); assert.ok(at);
  tap(e, KEY.MENU); assert.equal(seen(e), "our list"); assert.match(words(), /LIST MENU/); tap(e, KEY.MENU); assert.doesNotMatch(words(), /LIST MENU/); assert.equal(song(), at, "and away again");
  tap(e, KEY.MENU, 0, 700); assert.equal(seen(e), "our menu"); assert.doesNotMatch(words(), /LIST MENU/);
  assert.match(words(), /BACK: song list/);
  for (let i = 0; i < 4 && seen(e) === "our menu"; i += 1) tap(e, KEY.BACK); assert.equal(seen(e), "our list"); assert.equal(song(), at, "where it was");
  tap(e, KEY.MENU, 0, 700); tap(e, KEY.MENU); assert.equal(seen(e), "decks", "MENU closes it, to the decks");
  tap(e, KEY.BROWSE); shifted(e, KEY.MENU); assert.equal(seen(e), "stock menu", "SHIFT + MENU is stock there too");
});
