/*
 * Auto screen off (source/src/mods/sleep) in Studio's emulator: its rows, and the module itself with the real black picture. There is no light to dim here:
 * that half is proven in source/tests/harness_sleep.c.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import assert from "node:assert/strict";
import test from "node:test";
import { MENU_PAGES } from "../sim/menu-host.js";
import { SETTINGS_SCHEMA } from "../js/config.js";
import { boot, press, turn, openMenu, menuRow, logged, KEY, OP } from "./fixtures/sim.mjs";

const menu = (engine) => engine.snapshot().menu, over = (engine) => engine.screenState().overlay;
const black = (engine) => { const o = over(engine); return Boolean(o && o.w === 800 && o.h === 480 && o.alpha === 255 && o.pixels.every((c) => c === 0)); };
const still = async (lines) => { const engine = await boot(lines); for (const deck of [0, 1]) if (engine.decks[deck].playing) engine.player("play", deck); engine.step(100); return engine; };      /* the emulator starts with a playing deck */
const pass = (engine, seconds) => { for (let i = 0; i < seconds * 10; i += 1) engine.step(100); };
const open = (engine) => { if (!menu(engine).open) { openMenu(engine); engine.step(300); } };
const TIMES = ["STOCK", "NEVER", "1 MIN", "2 MIN", "5 MIN", "10 MIN", "20 MIN", "30 MIN", "1 HOUR", "2 HOURS", "5 HOURS", "12 HOURS"];

test("Screen saver is the first row of Screen off and sleep, with its choices, and next to it the two of the player", async () => {
  const engine = await boot(); open(engine);
  assert.ok(menuRow(engine, "Screen saver", "screen off and sleep")); const rows = engine.menu.menuRows(MENU_PAGES.indexOf("screen off and sleep")).filter(Boolean), at = rows.indexOf("Screen saver");
  assert.equal(at, 0, `row ${at} of the page: ${rows.slice(0, 8)}`); assert.deepEqual(rows.slice(at, at + 5), ["Screen saver", "ExtendRR sleep", "Stock power off", "Stock screen saver", "Auto power off"]);
  assert.equal(menu(engine).value, "STOCK", "as shipped: the player's own");
  press(engine, KEY.KNOB); turn(engine, -20); const seen = [menu(engine).value];
  for (let i = 0; i < 16; i += 1) { turn(engine, 1); if (menu(engine).value !== seen.at(-1)) seen.push(menu(engine).value); }
  assert.deepEqual(seen, TIMES); press(engine, KEY.KNOB); engine.step(1500);
  assert.ok(logged(engine).some((line) => /^SETTING screen_off = 12 hours /.test(line)), "PUSH takes it"); assert.ok(logged(engine).some((line) => /^SLEEP the screen goes off after 720 min without a touch$/.test(line)), "and the module follows");
  for (const label of ["Stock screen saver", "Power off by itself"]) assert.ok(menuRow(engine, label, "screen off and sleep"), `${label} is on Screen off and sleep`);
});

test("custom sleep and stock power-off are explicit and safe by default", async () => {
  const engine = await still(); open(engine);
  assert.ok(menuRow(engine, "ExtendRR sleep", "screen off and sleep"));
  assert.ok(menuRow(engine, "Stock power off", "screen off and sleep"));
  assert.equal(SETTINGS_SCHEMA.custom_sleep.values.includes("off"), true);
  assert.equal(SETTINGS_SCHEMA.stock_power_off.values.join("/"), "block/allow");
});

test("ExtendRR sleep follows black, keeps the mods loaded, and playback wakes it", async () => {
  const engine = await still("saver_time = off\nscreen_off = 1 min\nscreen_off_minute_ms = 1000\ncustom_sleep = 1 min\nview = cdj view\n");
  const was = over(engine); assert.ok(was && !black(engine), "CDJ View is up before the first timer");
  pass(engine, 2); assert.equal(black(engine), true, "the existing screensaver runs first");
  assert.equal(logged(engine).some((line) => line.startsWith("SLEEP ExtendRR sleep: picture work")), false, "not before the second timer");
  pass(engine, 2);
  for (let i = 0; i < 60 && !logged(engine).some((line) => line === "SLEEP ExtendRR sleep: picture work and lights dark, REC lit; mods and playback stay on"); i += 1) pass(engine, 1);
  assert.ok(logged(engine).some((line) => line === "SLEEP ExtendRR sleep: picture work and lights dark, REC lit; mods and playback stay on"), `the second stage starts after black, at the module's next one-second look: ${logged(engine).filter((line) => /SLEEP|DEBUG|STUDIO sleep/.test(line)).join(" | ")}`);
  assert.equal(black(engine), true);
  assert.equal(black(engine), true); assert.equal(engine.snapshot().modules.sleep, 1, "the mod remains loaded");
  pass(engine, 15); assert.equal(black(engine), true, "it stays black without a repeated setup");
  engine.player("play", 0); pass(engine, 2);
  assert.equal(black(engine), false, "playback wakes the screen");
  assert.ok(logged(engine).some((line) => line === "SLEEP ExtendRR sleep ends: the lights are drawn anew"), "and the checked LED chain is released");
  assert.ok(engine.decks[0].playing); assert.ok(over(engine));
  pass(engine, 25); assert.equal(black(engine), false, "playback continues to win");
});

test("after its time without a touch the screen is black, and a touch brings back what was there", async () => {
  const engine = await still("saver_time = off\nscreen_off = 1 min\nview = cdj view\n"); pass(engine, 5);
  const was = over(engine); assert.ok(was && !black(engine), "CDJ View");
  pass(engine, 45); assert.equal(black(engine), false, "not before"); pass(engine, 20); assert.equal(black(engine), true, "after a minute");
  pass(engine, 30); assert.equal(black(engine), true, "it stays black");
  press(engine, KEY.KNOB, 0); engine.step(300); const now = over(engine);
  assert.equal(black(engine), false); assert.deepEqual([now.w, now.h, now.alpha], [was.w, was.h, was.alpha], "CDJ View again");
  assert.ok(logged(engine).some((line) => /^SLEEP the screen is back after \d+ s: a touch$/.test(line)));
});

test("a menu box comes back in its place, and the row under the cursor is the same", async () => {
  const engine = await still("saver_time = off\nscreen_off = 1 min\n"); pass(engine, 2); open(engine); menuRow(engine, "Screen saver", "screen off and sleep"); const { x, y, w, h } = over(engine);
  assert.ok(w < 800); pass(engine, 70); assert.equal(black(engine), true);
  engine.key(0x4408, 0, OP.ABSOLUTE, 100); engine.key(0x4408, 0, OP.ABSOLUTE, 101); pass(engine, 2); assert.equal(black(engine), true, "a knob that trembles by one step is no touch");
  engine.key(0x4408, 0, OP.ABSOLUTE, 600); engine.step(300); const now = over(engine);
  assert.deepEqual([now.x, now.y, now.w, now.h], [x, y, w, h]); assert.equal(menu(engine).label, "Screen saver");
});

test("it stays on while a deck plays, and with STOCK and NEVER ExtendRR never makes it black", async () => {
  let engine = await still("saver_time = off\nscreen_off = 1 min\n"); engine.player("play", 0); engine.step(100); assert.ok(engine.decks[0].playing); pass(engine, 90); assert.equal(black(engine), false, "a deck plays");
  engine.player("play", 0); pass(engine, 70); assert.equal(black(engine), true, "a minute after it stopped");
  engine.player("play", 0); pass(engine, 2); assert.equal(black(engine), false, "it plays again");
  for (const value of ["stock", "never", "off"]) { engine = await still(`screen_off = ${value}\n`); pass(engine, 400); assert.equal(over(engine), null, value); }
});

test("a picture first, then black; a touch brings back what was there at any time", async () => {
  const engine = await still("screen_off = 1 min\nsaver_time = 2 min\nview = cdj view\n"); pass(engine, 5);
  const colours = () => new Set(over(engine)?.pixels ?? []).size, moves = () => { const a = [...over(engine).pixels]; pass(engine, 2); return over(engine).pixels.some((c, i) => c !== a[i]); };
  pass(engine, 62); assert.equal(black(engine), false); assert.ok(colours() > 50 && moves(), "a picture that moves"); assert.ok(logged(engine).some((line) => /^SLEEP the screen saver after 60 s without a touch: aurora, light 2$/.test(line)));
  pass(engine, 125); assert.equal(black(engine), true, "black after two minutes of it");
  press(engine, KEY.KNOB, 0); engine.step(400); assert.equal(black(engine), false, "back"); assert.ok(over(engine), "CDJ View");
  pass(engine, 65); assert.ok(logged(engine).filter((line) => /^SLEEP the screen saver after/.test(line)).length === 2, "and again"); engine.player("play", 0); pass(engine, 2);
  assert.ok(logged(engine).some((line) => /^SLEEP the screen saver ends after \d+ s: a (touch|deck)/.test(line)), "PLAY ends it and plays"); assert.ok(engine.decks[0].playing);
});

test("the rows of the saver are there only while Screen saver is on a time, and the last two only with a picture", async () => {
  const SAVER = ["Saver time", "Saver picture", "Saver brightness"], rows = (engine) => { open(engine); menuRow(engine, "Screen saver", "screen off and sleep"); return engine.menu.menuRows(MENU_PAGES.indexOf("screen off and sleep")).filter((r) => SAVER.includes(r)); };
  for (const [set, want] of [["stock", []], ["never", []], ["5 min", SAVER], ["5 min\nsaver_time = off", SAVER.slice(0, 1)]]) assert.deepEqual(rows(await still(`screen_off = ${set}\n`)), want, set);
});

test("every VJ View picture can be the screen saver: it moves, in its own light, and a touch gives the light back", async () => {
  const names = SETTINGS_SCHEMA.saver_picture.values.filter((name) => name !== "none"), seen = new Set(); assert.ok(names.length > 18 && !names.includes("clip"));
  { const engine = await still("screen_off = 1 min\nscreen_off_minute_ms = 1000\nsaver_time = always\nsaver_picture = none\nsaver_light = 2\n"); pass(engine, 6);
    assert.ok(logged(engine).some((line) => line.startsWith("SLEEP the screen saver after") && line.includes(": what is there, dimmed, light 2")), "NONE: no picture"); assert.equal(over(engine), null); assert.equal(engine.menu.light(), 2);
    press(engine, KEY.KNOB, 0); engine.step(400); assert.equal(engine.menu.light(), 0, "and a touch gives the light back"); }
  for (const [i, name] of names.entries()) {
    const step = i % 6 === 5 ? "same" : String(1 + (i % 6)), engine = await still(`screen_off = 1 min\nscreen_off_minute_ms = 1000\nsaver_time = always\nsaver_picture = ${name}\nsaver_light = ${step}\n`); pass(engine, 6);
    assert.ok(logged(engine).some((line) => line.startsWith("SLEEP the screen saver after") && line.includes(`: ${name}, light ${step === "same" ? 0 : step}`)), name);
    const a = [...(over(engine)?.pixels ?? [])]; assert.ok(new Set(a).size > 8, `${name}: a picture`); pass(engine, 1); assert.ok(over(engine).pixels.some((c, k) => c !== a[k]), `${name} moves`);
    assert.equal(engine.menu.light(), step === "same" ? 0 : Number(step), `${name}: light ${step}`); seen.add(a.filter((c, k) => k % 97 === 0).join());
    press(engine, KEY.KNOB, 0); engine.step(400); assert.equal(engine.menu.light(), 0, `${name}: the player's own light`); assert.equal(over(engine), null, `${name}: the player's own screen`);
  }
  assert.ok(seen.size >= names.length - 1, `${seen.size} of ${names.length} differ`);
});

test("AT ONCE: with the black screen every lamp is dark but REC, and a touch brings them back", async () => {
  const engine = await still("saver_time = off\nscreen_off = 1 min\nscreen_off_minute_ms = 2000\ncustom_sleep = at once\nview = cdj view\n"); pass(engine, 1);
  const lit = () => { const on = []; for (let id = 0; id < 59; id += 1) for (const ch of [0, 1, 2]) if (engine.menu.led(id, ch)?.on) on.push(id); return [...new Set(on)]; };
  assert.ok(lit().some((id) => id !== 53), "lamps are on before"); pass(engine, 5); assert.equal(black(engine), true); pass(engine, 2); assert.deepEqual(lit(), [53], "only REC / WAKE UP");
  press(engine, KEY.KNOB, 0); engine.step(400); assert.equal(black(engine), false); assert.ok(lit().some((id) => id !== 53) && !lit().includes(53), "as before");
});

test("our menu makes way for the picture, and a touch brings it back on its row", async () => {
  const engine = await still("screen_off = 1 min\nscreen_off_minute_ms = 2000\nsaver_time = 1 hour\n"); open(engine); menuRow(engine, "Saver picture", "screen off and sleep"); pass(engine, 6);
  assert.equal(menu(engine).open, false); assert.ok(over(engine).w === 800 && new Set(over(engine).pixels).size > 50, "the picture");
  engine.key(0x4408, 0, OP.ABSOLUTE, 100); engine.key(0x4408, 0, OP.ABSOLUTE, 600); pass(engine, 1); assert.equal(menu(engine).open, true); assert.equal(menu(engine).label, "Saver picture");
});

test("AT ONCE: beside the picture the lamps are out as well, and it moves on", async () => {
  const engine = await still("saver_time = 1 hour\nscreen_off = 1 min\nscreen_off_minute_ms = 2000\ncustom_sleep = at once\nview = cdj view\n"); pass(engine, 6);
  const lit = () => { const on = new Set(); for (let id = 0; id < 59; id += 1) for (const ch of [0, 1, 2]) if (engine.menu.led(id, ch)?.on) on.add(id); return [...on]; };
  assert.equal(black(engine), false); const a = [...over(engine).pixels]; pass(engine, 2); assert.ok(over(engine).pixels.some((c, i) => c !== a[i]), "Aurora moves"); assert.deepEqual(lit(), [53], "only REC / WAKE UP");
  press(engine, KEY.KNOB, 0); engine.step(400); assert.ok(lit().length > 0 && !lit().includes(53), "a touch: as before");
});
