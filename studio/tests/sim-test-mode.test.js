/* test_profile in ExtendRR.txt (source/src/core/features.c): which tests there are. What a mode does not have is not started and not named anywhere;
 * a change in the menu counts from the next power-on. Then Studio's own part: the same line in Configure and Install.
 * Threads and changed code: source/tests/harness_testmode.c. How the player saves the line: source/tests/host_saveline_test.c.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, source, logged, menuRow, openMenu, press, turn, KEY, RELEASE, SHIPPED } from "./fixtures/sim.mjs";
import { parseConfig, serializeConfig, settingValue, DEVELOPER_ON, SETTINGS_SCHEMA } from "../js/config.js";
import { TEST_MODES, testModeOf, withTestMode } from "../js/test-mode.js";
import { STARTING_POINTS, pointText } from "../js/starting-points.js";
import { parseFeatures } from "../js/feature-table.js";

const LINE = /^test_profile = standard$/m;
const BASE = RELEASE.replace(/^test_profile = developer\ndebug = off\ncpu_log = off\nlog_usb = off$/m, "test_profile = standard");      // what ships, with SHIFT + MENU for the menu
const file = (line, more = "") => `${BASE.replace(LINE, line).replace("splash = explode", "splash = off")}\n${more}`;
const start = async (line, more) => { const e = await boot("", { config: file(line, more), asIs: true, tips: false }); e.step(1500); return e; };
const said = (e, pattern) => logged(e).filter((line) => pattern.test(line));
const at = (e) => e.snapshot().menu.label;
const MODULES = { support: ["headroom", "prof", "profile"], developer: ["decktest", "deckdemo", "gfxtest", "slipprobe", "stemprobe", "ledtest", "observe", "pmwatch", "joglog", "inject_audit"] };
const QUICK = ["Stick speed", "Screen speed", "Sound path", "Lights", "Controls"], LONG = ["Full hands-on", "Headroom test", "Performance profile", "Find savings"];
/** The lines of the Tests page, from the first one. */
function lines(e) {
  openMenu(e); assert.ok(menuRow(e, "Tests")); press(e, KEY.KNOB); e.step(100);
  const list = () => {
    for (let i = 0; i < 25; i += 1) turn(e, -1);
    const names = [at(e)];
    for (let i = 0; i < 25; i += 1) { turn(e, 1); if (at(e) !== names.at(-1)) names.push(at(e)); }
    return names;
  };
  const seen = list();
  for (let i = 0; i < 25 && at(e) !== "One test at a time"; i += 1) turn(e, -1);      /* and the second list behind it */
  if (at(e) === "One test at a time") { press(e, KEY.KNOB); seen.push(...list()); }
  for (let i = 0; i < 6 && e.snapshot().menu.open; i += 1) press(e, KEY.BACK);
  return seen;
}
const started = (e) => new Set(said(e, /^MODULE \S+ (ON|READY|OFF|REFUSED)/).map((line) => line.split(" ")[1]));

async function check(line, mode, more = "") {
  const e = await start(line, more), on = started(e), seen = lines(e), what = line || "no line";
  const support = mode !== "standard", developer = mode === "developer";
  assert.equal(said(e, new RegExp(`^TEST_PROFILE ${mode}, settings [0-9a-f]{8}$`)).length, 1, what);
  for (const name of ["headroom", "profile"]) assert.equal(on.has(name), support, `${what}: ${name}`);
  if (!support) assert.deepEqual(MODULES.support.filter((name) => on.has(name)), [], what);
  if (!developer) assert.deepEqual(MODULES.developer.filter((name) => on.has(name)), [], what); else assert.ok(MODULES.developer.some((name) => on.has(name)), what);
  assert.deepEqual(said(e, /^MODULE \S+ LEFT OUT/).map((text) => text.split(" ")[1]).filter((name) => ![...support ? [] : MODULES.support, ...developer ? [] : MODULES.developer].includes(name)), [], what);
  assert.deepEqual(seen.slice(0, 2), ["Quick check", support ? "Full check, hands off" : "Controls"], what);
  for (const name of QUICK) assert.ok(seen.includes(name), `${what}: ${name}`);
  for (const name of LONG) assert.equal(seen.includes(name), support, `${what}: ${name}`);
  assert.equal(seen.includes("Deck test"), developer, what);
  assert.equal(said(e, /^(TESTS start|HEADROOM run|PROFILE_BEGIN|DECKTEST|GFX_TEST|FULLCHECK_START)/).length, 0, `${what}: nothing starts by itself`);
  return e;
}

test("the three modes: each has its own modules and lines", async () => { for (const { value } of TEST_MODES) await check(`test_profile = ${value}`, value); });

test("no line, an empty one and a word that is none are standard, and the log says so", async () => {
  await check("", "standard"); await check("test_profile =", "standard");
  const e = await check("test_profile = developr", "standard");
  assert.equal(said(e, /^TEST_PROFILE there is no "developr"/).length, 1);
});

test("the logs are on with developer alone, and a line in the file counts more", async () => {
  const debug = async (line, more) => said(await start(line, more), /^DEBUG_KEYLOG on/i).length;
  assert.equal(await debug("test_profile = standard"), 0); assert.equal(await debug("test_profile = support"), 0);
  assert.equal(await debug("test_profile = developer"), 1); assert.equal(await debug("test_profile = developer", "debug = off"), 0);
});

test("a change in the menu does nothing until the next power-on", async () => {
  const e = await start("test_profile = standard"), was = lines(e);
  openMenu(e); assert.ok(menuRow(e, "Test mode", "logs and tests")); press(e, KEY.KNOB); e.step(100); turn(e, 1); turn(e, 1); press(e, KEY.KNOB); e.step(400);
  assert.match(e.menu.texts().map((t) => t.text).join(" "), /DEVELOPER/);
  assert.equal(said(e, /^SETTING test_profile = developer/).length, 1);
  for (let i = 0; i < 6 && e.snapshot().menu.open; i += 1) press(e, KEY.BACK);
  e.step(3000); assert.deepEqual(lines(e), was, "the same tests");
  assert.equal(said(e, /^MODULE (gfxtest|decktest|headroom) (ON|READY)/).length, 0); assert.equal(said(e, /^TESTS start/).length, 0);
});

test("with leave_out both count, and neither names the other", async () => {
  for (const { value } of TEST_MODES) {
    const e = await start(`test_profile = ${value}`, "leave_out = arcade, headroom test"), on = started(e);
    assert.ok(!on.has("arcade") && !on.has("headroom"), value);
    assert.equal(said(e, /^LEAVE_OUT 2 features: RR Arcade, Headroom test/).length, 1, value);
    assert.equal(lines(e).includes("Headroom test"), false, value);
  }
  const e = await start("test_profile = developer", "leave_out = tests"); openMenu(e); assert.ok(menuRow(e, "Test mode", "logs and tests"), "the row stays without the Tests page"); assert.ok(!started(e).has("tests"));
});

/* ---- Studio's own part ---- */
test("Studio reads the mode as the player does", () => {
  for (const { value } of TEST_MODES) assert.equal(testModeOf(file(`test_profile = ${value}`)), value);
  for (const odd of ["", "test_profile =", "test_profile = developr", "# test_profile = developer"]) assert.equal(testModeOf(file(odd)), "standard", odd);
  assert.equal(testModeOf("TEST_PROFILE = Support\n"), "support"); assert.equal(testModeOf("test_profile = support\ntest_profile = developer\n"), "developer"); assert.equal(testModeOf(undefined), "standard");
  assert.deepEqual(TEST_MODES.map(({ value }) => value), SETTINGS_SCHEMA.test_profile.values);
});

test("Studio writes one line and leaves the rest of the file as it is", () => {
  const other = (text) => text.split("\n").filter((line) => !/^test_profile/.test(line));
  for (const text of [SHIPPED, SHIPPED.replace(/\n/g, "\r\n"), "# mine\nmods = on", "mods = on\n"]) for (const { value } of TEST_MODES) {
    const next = withTestMode(text, value);
    assert.equal(testModeOf(next), value); if (testModeOf(text) === value) assert.equal(next, text);
    const [a, b] = [other(text), other(next)].map((list) => list.map((line) => line.replace(/\r$/, "")).filter(Boolean));
    assert.deepEqual(b, a, value);
  }
  assert.throws(() => withTestMode(SHIPPED, "all"), /no test mode/);
});

test("the logs that developer brings are the C table's, and Configure shows them on", () => {
  const list = /^    \{ 2, .*"([a-z_|]+)" \},$/m.exec(source("core/features.c"))[1].split("|");
  assert.deepEqual([...DEVELOPER_ON].sort(), list.filter((key) => key !== "gfxtest").sort());
  const state = parseConfig(SHIPPED); for (const key of DEVELOPER_ON) assert.equal(settingValue(state, key), "off", key);
  state.test_profile = "developer"; for (const key of DEVELOPER_ON) assert.equal(settingValue(state, key), "on", key);
  state.debug = "off"; assert.equal(settingValue(state, "debug"), "off");
  assert.equal(testModeOf(serializeConfig(state)), "developer");
});

test("what ships and every starting point are standard", () => {
  assert.equal(SHIPPED.match(/^test_profile *=.*$/gm).join(), "test_profile = standard");
  const features = parseFeatures(source("core/features.c"));
  for (const point of STARTING_POINTS) assert.equal(testModeOf(pointText(point, SHIPPED, features)), "standard", point.id);
});
