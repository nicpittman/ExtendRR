/* Test helper: the simulator without a page. Boots the bundled menu.wasm
 * (ExtendRR' own C code) under StudioEngine on the virtual clock. */
import "./guard.mjs";                                          // short errors and a memory limit, before anything else
import assert from "node:assert/strict";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { spawnSync } from "node:child_process";
import { REPO_ROOT } from "../static-server.mjs";
import { compileMenu, createMenu, logMessage, MENU_PAGES } from "../../sim/menu-host.js";
import { StudioEngine, KEY, OP } from "../../sim/engine.js";
import { limitsFromSource, setPlayerLimits } from "../../js/player-limits.js";

/** Every setting as it ships: our screens, the menu in full screen. */
export const SHIPPED = fs.readFileSync(new URL("../../../source/config/defaults.txt", import.meta.url), "utf8");
/** config/ExtendRR.txt, the one page on the stick: the player does the same with it (sim-short-file.test.js). */
export const PAGE = fs.readFileSync(new URL("../../../source/config/ExtendRR.txt", import.meta.url), "utf8");
/** The same with every test (Test mode Developer, its logs off), the player's own PLAY screen, its own song list and the small menu: what most tests start from (sim-start.test.js has SHIPPED). */
export const RELEASE = SHIPPED.replace("view = cdj view", "view = player").replace("test_profile = standard", "test_profile = developer\ndebug = off\ncpu_log = off\nlog_usb = off").replace("menu_size = full screen", "menu_size = small").replace("browser = mods", "browser = stock").replace("screen_keys = extendrr", "screen_keys = stock").replace("list_foot = extendrr", "list_foot = stock").replace("tag_list = extendrr", "tag_list = up next");
const asBefore = (lines) => `${/^\s*tag_list *=/m.test(lines) ? "" : "tag_list = up next\n"}${/^\s*(view|cdjview|visualiser) *=/m.test(lines) ? "" : "view = player\n"}${/^\s*menu_size *=/m.test(lines) ? "" : "menu_size = small\n"}${/^\s*browser *=/m.test(lines) ? "" : "browser = stock\n"}${/^\s*screen_keys *=/m.test(lines) ? "" : "screen_keys = stock\n"}${/^\s*list_foot *=/m.test(lines) ? "" : "list_foot = stock\n"}`;
export const bundled = await compileMenu(fs.readFileSync(new URL("../../wasm/menu.wasm", import.meta.url)));
/** The C source, by path under source/src. */
export const source = (path) => fs.readFileSync(new URL(`../../../source/src/${path}`, import.meta.url), "utf8");
setPlayerLimits(limitsFromSource(source("loader/autoexec.in.sh"), source("core/xrr_core.c")));     // as the page does at its start
export const hasModule = (name) => new RegExp(`&xrr_mod_${name}\\b`).test(source("core/modules.c"));
/** Is that C file (its name, "best.c") in the library that is built? From the list that build.sh takes: tools/gen_modules.py writes it out of each module.json. */
const BUILT = source("generated_sources.sh").match(/src\/\S+?\.c\b/g) ?? [];
assert.ok(BUILT.length > 100, "source/src/generated_sources.sh names the C files; without them every test that asks hasSource() would skip itself");
export const hasSource = (file) => BUILT.some((path) => path.endsWith(`/${file}`));
export const hasSettingsPage = () => fs.readdirSync(new URL("../../../source/src/mods/menu/", import.meta.url)).some((name) => /\bPG_SET\b/.test(source(`mods/menu/${name}`)));
/** A booted engine. config: extra lines after "splash = off"; or { config } for the whole file. engine.seen: every event.
 * Without a word on the screen, the menu's size or the keys it starts as ExtendRR did before `start`: the player's PLAY screen and song list, the small
 * menu, SHIFT + MENU for ours (sim-keyrule.test.js has the rule as shipped). asIs: only what the file says, and what we
 * ship for a setting without a line. Else only the lines count (bare), so a test has just the modules it asks for.
 * tips: true = with the tips as they are there (they come by themselves, so everywhere else they are off; TIPS=on in the environment: in all). */
export async function boot(lines = "", { config = `splash = off\n${lines}`, asIs = false, module = bundled, tips = asIs || process.env.TIPS === "on", rescue = asIs, ...reset } = {}) {
  config = asIs ? config : asBefore(config) + config;
  if (!asIs && !/^[ \t]*test_profile[ \t]*=/m.test(config)) config = `test_profile = developer\ndebug = off\ncpu_log = off\nlog_usb = off\n${config}`;      /* every test is there, its logs stay off: sim-test-mode.test.js */
  config = `log_names = on\n${config.replace(/^log_names = .*$/gm, "")}`;      /* the made-up songs by name: the tests read them in the log */
  if (!rescue) config = `rescue_says = silent\nrescue_list = off\n${config.replace(/^rescue_(says|list) = .*$/gm, "")}`;      /* its small sign and its folder come by themselves: sim-keep.test.js */
  const engine = new StudioEngine(await createMenu(module));
  engine.seen = [];
  engine.on((event) => engine.seen.push(event));
  return engine.reset({ bare: !asIs, config: tips ? config : `tips = off\n${config.replace(/^tips = .*$/gm, "")}`, ...reset });
}

export const press = (engine, id, channel = 0, ms = 30) => { engine.key(id, channel, OP.DOWN); engine.step(ms); engine.key(id, channel, OP.UP); engine.step(15); };
export const shift = (engine, on, channel = 1) => engine.key(KEY.SHIFT, channel, on ? OP.DOWN : OP.UP);
export const withShift = (engine, run, channel = 1) => { shift(engine, true, channel); run(); shift(engine, false, channel); engine.step(15); };
export const openMenu = (engine) => withShift(engine, () => press(engine, KEY.MENU));
export const turn = (engine, detents) => { engine.key(KEY.KNOB, 0, OP.TURN, detents); engine.step(30); };
/* Pages that are part of another one now (source/src/mods/menu/tree_impl.h): a test may still ask for them. */
const PAGE_NOW = { "more": null };
/** Onto a row of the menu by its name, as it is written there or as settings.c has it, wherever it is: on this page, or behind the doors to it. false: no such row now. */
export const menuRow = (engine, label, where, written = false) => {      /* where: that page only, for a label two pages have; written: as it is written there, for "Screen", which is a page and also what settings.c calls the row Main screen */
  const at = () => engine.snapshot().menu, page = where in PAGE_NOW ? PAGE_NOW[where] : where;
  const names = !written && MENU_PAGES.some((name, number) => (!page || name === page) && engine.menu.menuIds(number).includes(label)) ? "menuIds" : "menuRows";      /* what the menu calls "Layout" on its first page is "Style" there */
  const place = (name, row) => engine.menu[row === label ? names : "menuIds"](MENU_PAGES.indexOf(name)).indexOf(row);
  const walk = (row) => {                                     /* up to the first row, or down */
    const to = place(at().page, row);
    for (let i = 0; i < 80 && to >= 0 && at().row !== to; i += 1) turn(engine, Math.sign(to - at().row));
    return to >= 0 && at().row === to;
  };
  const home = () => { for (let i = 0; i < 20 && at().page !== "main"; i += 1) press(engine, KEY.BACK); assert.equal(at().page, "main", `20 x BACK, looking for ${label}: open ${at().open}, still on page ${at().page}`); };
  const go = (name) => {                                      /* to that page, from the first one. false: no door to it now (All mods is off) */
    const door = (from) => engine.menu.menuIds(MENU_PAGES.indexOf(from)).find((row) => row.toLowerCase() === name);
    if (at().page === name || name === "main") return true;
    const from = MENU_PAGES.find((other) => door(other));
    if (!from || !go(from) || !walk(door(from))) return false;
    press(engine, KEY.KNOB); return true;
  };
  if (place(at().page, label) >= 0 && (!page || at().page === page)) return walk(label);
  const found = MENU_PAGES.find((name) => name !== "info" && (!page || name === page) && place(name, label) >= 0);
  if (!found && place("logs and tests", "Tests") < 0) return false;
  home(); if (!go(found ?? "tests")) return false;
  if (found) return walk(label);
  const seek = (name) => { for (const way of [1, -1]) for (let i = 0; i < 40 && at().label !== name; i += 1) turn(engine, way); return at().label === name; };
  if (seek(label)) return true;                               /* a line of the Tests page: PUSH opens its card, PUSH again starts it */
  if (!seek("One test at a time")) return false;
  press(engine, KEY.KNOB); return seek(label);                /* or of its second list */
};
/** That row pushed; if that opened its chooser, turned by `detents` (0: to the other of two) and pushed again. Returns what it says then. */
export const menuSet = (engine, label, detents = 0) => {
  if (!menuRow(engine, label)) return null;
  press(engine, KEY.KNOB);
  const at = () => engine.snapshot().menu;
  if (at().editing) {
    const was = at().choice;
    if (!detents) { turn(engine, 1); if (at().choice === was) turn(engine, -1); }
    for (let i = 0; i < Math.abs(detents); i += 1) turn(engine, Math.sign(detents));
    press(engine, KEY.KNOB);
  }
  return engine.snapshot().menu.value;
};
/** Deck 3 is ready from power-on and shown only with a song on it, or when the DJ takes a number of decks in the menu: here 3, taken again if it is there already (3 decks is the default). No control is Deck 3's before that. */
export const showDeck3 = (engine) => {
  if (engine.snapshot().screenKeys === "stock") openMenu(engine); else press(engine, KEY.MENU);
  engine.step(300); assert.ok(menuRow(engine, "Number of decks"));
  press(engine, KEY.KNOB); for (let i = 0; i < 4 && engine.snapshot().menu.choice !== 1; i += 1) turn(engine, Math.sign(1 - engine.snapshot().menu.choice));
  press(engine, KEY.KNOB); assert.equal(engine.snapshot().menu.value, "3");
  press(engine, KEY.BACK); engine.step(500); assert.equal(engine.menu.deck3().shown, 3);
};
/** ExtendRR' log so far, without the "<ms> tid=1" prefix. */
export const logged = (engine) => engine.seen.filter((event) => event.type === "log").map((event) => logMessage(event.line));
export const explained = (engine) => engine.seen.filter((event) => event.type === "explain").map((event) => event.text);
export { KEY, OP };

/**
 * Build menu.wasm from a checkout to a temporary file, never over its own
 * wasm/menu.wasm. { module, messages }, or { skip } without a wasm32 Clang and
 * wasm-ld or rust-lld.
 */
export async function buildMenu(root = REPO_ROOT) {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "extendrr-menu-"));
  try {
    const output = path.join(dir, "menu.wasm");
    const run = spawnSync("sh", [path.join(root, "studio/wasm/build-menu.sh")], { env: { ...process.env, STUDIO_WASM_OUTPUT: output }, encoding: "utf8" });
    if (run.status !== 0 && /Studio needs/.test(run.stderr ?? "")) return { skip: `WebAssembly toolchain unavailable: ${run.stderr.trim()}` };
    if (run.status !== 0) throw new Error(`The menu.wasm build failed:\n${run.stderr}`);
    return { module: await compileMenu(fs.readFileSync(output)), messages: run.stderr };
  } finally { fs.rmSync(dir, { recursive: true, force: true }); }
}
