/* MODS menu > All mods, through the production C: OFF is the player's own behaviour in every module, ON brings
 * back exactly what was set, in both looks of the menu. Skipped for a version of ExtendRR without the switch. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, press, openMenu, menuRow, turn, logged, source, RELEASE, KEY } from "./fixtures/sim.mjs";

const skip = /\bxrr_mods_on\b/.test(source("core/xrr.h")) ? false : "this version of ExtendRR has no main switch";
const MINE = "splash = off\nkeys = camelot\nplayhead = left\neqcurve = djm600\nbrowser = mods\ncolorfx = crush pitch\n";
const start = async (lines = "") => {
  const engine = await boot("", { config: `${RELEASE}\n${MINE}${lines}` });
  engine.step(1500);
  return engine;
};
const menu = (engine) => engine.snapshot().menu;
/** The main list as it reads: every row with its value. */
function list(engine) {
  const rows = [];
  for (let i = 0; i < 30; i += 1) turn(engine, -1);
  for (let last = ""; menu(engine).label !== last; turn(engine, 1)) { last = menu(engine).label; rows.push([last, menu(engine).value]); }
  return rows;
}
function flip(engine) {
  assert.ok(menuRow(engine, "All mods"));
  press(engine, KEY.KNOB);
  engine.step(600);
  return menu(engine).value;
}

for (const style of ["original", "professional"]) test(`All mods off and on again, ${style}`, { skip }, async () => {
  const engine = await start(`menu_style = ${style}\n`);
  openMenu(engine);
  assert.notEqual(menu(engine).label, "All mods", "never opens on the main switch");
  const before = list(engine);
  assert.equal(flip(engine), "OFF");
  assert.deepEqual(list(engine), [["All mods", "OFF"], ["Save log", "SAVE"], ["Info", ">"]]);
  assert.equal(flip(engine), "ON");
  assert.deepEqual(list(engine), before);
});

test("off: each module says so, and the keys are the player's", { skip }, async () => {
  const engine = await start();
  openMenu(engine);
  flip(engine);
  press(engine, KEY.BACK);
  const log = logged(engine);
  for (const name of ["fxtime", "mixer", "jump", "fxeq", "parameter", "flac", "browse", "slip", "stems"]) assert.ok(log.includes(`MODULE ${name} PAUSED (its hooks do what the player does)`), name);
  for (const line of [/^MENU_RRFX OFF/, /^MENU_CFX OFF/, /^MENU_WAVE stock/, /^KEYS notation -> AS EXPORTED/]) assert.ok(log.some((text) => line.test(text)), String(line));
  const opened = log.filter((text) => text.startsWith("BRW_OPEN_KEY")).length;
  press(engine, KEY.BROWSE);
  engine.step(300);
  assert.equal(logged(engine).filter((text) => text.startsWith("BRW_OPEN_KEY")).length, opened, "BROWSE is the player's");
});

test("mods = off in ExtendRR.txt: stock until the menu turns it on", { skip }, async () => {
  const engine = await start("mods = off\n");
  assert.ok(logged(engine).includes("ALL_MODS OFF: everything is the player's own"));
  openMenu(engine);
  assert.deepEqual([menu(engine).label, menu(engine).value], ["All mods", "OFF"]);
  press(engine, KEY.KNOB);
  engine.step(600);
  assert.equal(menu(engine).value, "ON");
  assert.ok(Object.fromEntries(list(engine))["Color FX"] === "BANK 1");
});

test("mods = off: no Color FX of ours goes in, not even when the stick has another set; ON installs them", { skip }, async () => {
  const engine = await start("mods = off\ncolorfx_bank2 = sweep noise\n"), cfx = () => logged(engine).filter((line) => /^CFX_(REQUEST|INSTALL|BANKS)/.test(line)).length;
  engine.step(1500);
  assert.equal(cfx(), 0, "nothing requested or installed");
  engine.key(KEY.COLOR_PITCH, 1, 0); engine.step(1300); engine.key(KEY.COLOR_PITCH, 1, 2); engine.step(300);
  assert.ok(!logged(engine).some((line) => /^CFX_BANK /.test(line)), "holding a Color FX button chooses no bank");
  openMenu(engine); press(engine, KEY.KNOB); engine.step(1200);
  assert.ok(cfx() > 0, "on: as set");
});
