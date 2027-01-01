/* MODS menu > More > Effects > EQ and knobs, with the real menu and its keys. What it does to the sound is measured on the bench.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, press, openMenu, menuRow, menuSet, turn, shift, logged, RELEASE, KEY } from "./fixtures/sim.mjs";

const start = async (more = "") => { const e = await boot("", { config: `${RELEASE.replace("splash = explode", "splash = off").replace(/^mixer = .*$/m, "")}\nmixer = on\n${more}` }); e.step(1500); return e; };
const menu = (e) => e.snapshot().menu;
const row = (e, label = "EQ style") => { if (!menu(e).open) openMenu(e); assert.ok(menuRow(e, label, "eq and knobs"), label); e.step(300); };
const value = (e, label) => { row(e, label); return menu(e).value; };
const texts = (e) => e.menu.texts().map((text) => text.text);
const says = (e, words) => texts(e).join(" ").includes(words);
const asked = (e) => logged(e).filter((line) => line.startsWith("MIX_EQ_ASKED ")).map((line) => line.slice(13));
const picture = (e) => [...e.screenState().overlay.pixels].join();
/* the page EQ style: to that style, and PUSH takes it. The row's value after BACK */
const NAMES = ["STOCK", "SUB", "WIDE", "PRECISE", "+12 DB", "OWN"], on = (e) => menu(e).label.replace(/ ON$/, "");
const page = (e) => { if (menu(e).page !== "eq style") { row(e); press(e, KEY.KNOB); e.step(200); } assert.equal(menu(e).page, "eq style"); };
const to = (e, name) => { page(e); if (on(e) === "OWN" && menu(e).label.endsWith(" ON")) press(e, KEY.BACK); for (let i = 0; i < 12 && on(e) !== name; i += 1) turn(e, Math.sign(NAMES.indexOf(name) - NAMES.indexOf(on(e)))); e.step(100); assert.equal(on(e), name); };
const back = (e) => { for (let i = 0; i < 3 && menu(e).page === "eq style"; i += 1) press(e, KEY.BACK); e.step(300); return menu(e).value; };
const take = (e, name) => { to(e, name); if (!menu(e).label.endsWith(" ON")) press(e, KEY.KNOB); e.step(300); return back(e); };
const chord = (e) => { shift(e, true); press(e, KEY.MENU); shift(e, false); e.step(400); };

test("the styles: TURN only looks, PUSH takes it, PUSH again is the player's own EQ, and again back; it stops at the ends", async () => {
  const e = await start(); row(e); assert.equal(menu(e).value, "STOCK");
  e.player("eq-low-1", 0, 0); e.step(100); page(e);
  for (const name of NAMES.slice(1)) { turn(e, 1); assert.equal(menu(e).label, name); } turn(e, 1); assert.equal(menu(e).label, "OWN"); assert.deepEqual(asked(e), []);
  for (let i = 0; i < 7; i += 1) turn(e, -1); assert.equal(menu(e).label, "STOCK ON"); turn(e, 1); press(e, KEY.KNOB); e.step(2500); assert.equal(menu(e).label, "SUB ON");
  press(e, KEY.KNOB); e.step(300); assert.equal(menu(e).label, "SUB"); press(e, KEY.KNOB); e.step(300); assert.equal(menu(e).label, "SUB ON"); assert.equal(back(e), "SUB");
  assert.equal(take(e, "+12 DB"), "+12 DB"); assert.equal(take(e, "STOCK"), "STOCK");
  assert.deepEqual(asked(e).map((line) => line.split(":")[0]), ["SUB", "STOCK", "SUB", "DJM600", "STOCK"]);
  assert.match(asked(e)[0], /EQ CURVE is EQ; knobs of 255, LOW MID HIGH: deck 1 0 128 128, deck 2 128 128 128/);
});

test("a style is drawn before it is taken, and BACK leaves everything as it was", async () => {
  const e = await start(); e.player("eq-low-1", 0, 200); row(e); const own = picture(e);
  page(e); turn(e, 1); e.step(200); assert.ok(says(e, "Grey: STOCK") && says(e, "100 Hz")); assert.deepEqual(asked(e), []);
  assert.equal(back(e), "STOCK"); assert.equal(picture(e), own); assert.deepEqual(asked(e), []);
});

test("OWN: TURN moves the border of the knob touched last, one push is the player's own EQ, BACK is back to the styles", async () => {
  const e = await start(); to(e, "OWN"); assert.ok(says(e, "250 Hz") && says(e, "2200 Hz")); press(e, KEY.KNOB); e.step(2500); assert.equal(menu(e).label, "OWN ON");
  turn(e, -1); turn(e, -1); e.step(2500); assert.ok(says(e, "200 Hz") && says(e, "2200 Hz"));
  e.player("eq-high-1", 0, 100); e.step(200); turn(e, 1); e.step(2500); assert.ok(says(e, "200 Hz") && says(e, "2500 Hz"));
  assert.equal(logged(e).filter((line) => line.startsWith("MIX_EQ_BUILT CUSTOM: LOW 200 Hz, MID 900 Hz") && line.includes("HIGH 2500 Hz")).length, 1);
  press(e, KEY.KNOB); e.step(2500); assert.equal(menu(e).label, "OWN"); assert.match(asked(e).at(-1), /^STOCK/); press(e, KEY.KNOB); e.step(2500); assert.equal(menu(e).label, "OWN ON");
  press(e, KEY.BACK); assert.equal(menu(e).page, "eq style"); turn(e, -1); assert.equal(menu(e).label, "+12 DB"); assert.equal(back(e), "OWN");
  page(e); assert.ok(says(e, "200 Hz") && says(e, "2500 Hz"), "what one set is there again"); turn(e, 1); e.step(2500); assert.ok(says(e, "2800 Hz"), "and TURN moves it at once");
});

test("DECK 1/2 goes through both decks, deck 1 and deck 2; each has its own style, and both again the one that is taken", async () => {
  const e = await start(); page(e); press(e, KEY.DECK_SELECT); press(e, KEY.DECK_SELECT); e.step(200); to(e, "WIDE"); press(e, KEY.KNOB); e.step(2500);
  assert.match(asked(e).at(-1), /^WIDE \(deck 2\)/); assert.equal(back(e), "STOCK / WIDE");
  page(e); assert.equal(menu(e).label, "WIDE ON", "it opens on the deck shown last"); press(e, KEY.DECK_SELECT); assert.equal(menu(e).label, "STOCK"); to(e, "SUB"); press(e, KEY.KNOB); e.step(2500); assert.equal(back(e), "SUB");
});

test("in the centre it says that nothing is to be heard; a knob that is turned stands there in words", async () => {
  const e = await start(); row(e); assert.ok(says(e, "All styles sound the same with the knobs in the centre"));
  e.player("eq-low-1", 0, 0); e.player("eq-high-2", 0, 1023); e.step(200); assert.ok(!says(e, "All styles sound the same")); assert.ok(texts(e).includes("-26") && texts(e).includes("+6"));
  assert.equal(menuSet(e, "EQ curve", 1), "ISOLATOR"); e.step(200); assert.ok(texts(e).includes("OUT") && !texts(e).includes("-26"));
});

test("SUB leaves the player's EQ curve alone and says why nothing is heard; ISOLATOR sets SUB back, and leaves +12 DB", async () => {
  const e = await start(); row(e);
  const none = (label) => { row(e, label); return says(e, "No effect now: EQ curve is on ISOLATOR"); };
  assert.equal(menuSet(e, "EQ curve", 1), "ISOLATOR"); assert.equal(take(e, "SUB"), "SUB"); assert.equal(value(e, "EQ curve"), "ISOLATOR", "only the DJ changes it, for it stays after power off"); assert.ok(none("EQ style"), texts(e).join(" "));
  assert.equal(menuSet(e, "EQ curve", -1), "EQUALIZER"); assert.equal(value(e, "EQ style"), "SUB"); assert.ok(!none("EQ style"));
  assert.equal(menuSet(e, "EQ curve", 1), "ISOLATOR"); assert.equal(value(e, "EQ style"), "STOCK");
  take(e, "+12 DB"); assert.equal(value(e, "EQ curve"), "ISOLATOR"); menuSet(e, "EQ curve", -1); menuSet(e, "EQ curve", 1); assert.equal(value(e, "EQ style"), "+12 DB");
});

test("the AUX and mic rows say what to do next, until the knob works", async () => {
  const e = await start("parameter = on\nfxeq = on\n"); e.player("aux-select", 0, 1); e.key(KEY.AUX_LEVEL, 0, 1, 900); row(e, "AUX knob"); assert.equal(value(e, "AUX knob"), "COLOR FX"); e.step(600);
  const first = texts(e).join(" "); assert.match(first, /No effect (now|yet): /);
  e.player("aux-select", 0, 0); e.step(400); e.key(KEY.AUX_LEVEL, 0, 1, 900); e.step(400); assert.ok(says(e, "turn the AUX knob to the centre once"), texts(e).join(" "));
  e.key(KEY.AUX_LEVEL, 0, 1, 512); e.step(400); assert.ok(says(e, "On now"), texts(e).join(" "));
});

test("a style from ExtendRR.txt is shown by its name, and its page begins there", async () => {
  const e = await start("eqcurve = wide\n"); row(e); assert.equal(menu(e).value, "WIDE"); page(e); assert.equal(menu(e).label, "WIDE ON"); assert.equal(back(e), "WIDE");
  assert.equal(take(e, "SUB"), "SUB");
  const two = await start("eqcurve = wide\neqcurve2 = sub\n"); row(two); assert.equal(menu(two).value, "WIDE / SUB");
});

test("closed with SHIFT + MENU it opens on this page again, or on the first row", async () => {
  for (const [opens, at] of [["last place", "eq and knobs"], ["first page", "main"]]) {
    const e = await start(`menu_opens = ${opens}\n`);
    row(e); chord(e); assert.equal(menu(e).open, false); chord(e); assert.deepEqual([menu(e).open, menu(e).page], [true, at]);
  }
});

test("turning an EQ knob keeps the page up and moves its curve; nothing closes it by time", async () => {
  const e = await start(); row(e); const before = picture(e);
  for (let s = 0; s < 30; s += 1) { e.player("eq-low-1", 0, 512 - 15 * (s + 1)); e.step(1000); }
  assert.ok(menu(e).open, "in use for 30 s"); assert.notEqual(picture(e), before);
  e.step(120000); assert.ok(menu(e).open);
});
