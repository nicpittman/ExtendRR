/* More > Tests and the performance profile (source/src/mods/tests, source/src/mods/profile) from the menu, on Studio's player: the page, its cards,
 * every small test with made-up numbers, BACK at every point, and Diagnose reading what the profile wrote.
 * Skipped for a version of ExtendRR without the page. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, hasModule, logged, menuRow, openMenu, press, turn, KEY, OP, RELEASE } from "./fixtures/sim.mjs";
import { parseDiagnostics } from "../js/diagnostics-parse.js";

const skip = hasModule("tests") ? false : "this version of ExtendRR has no Tests page";
const start = async (lines = "") => { const engine = await boot("", { config: `${RELEASE.replace("splash = explode", "splash = off")}\nheadroom_step_ms = 1500\n${lines}` }); engine.step(1500); return engine; };
const has = (engine, pattern) => logged(engine).filter((line) => pattern.test(line)).length;
const at = (engine) => { const { open, page, label } = engine.snapshot().menu; return open ? [page, label] : null; };
const box = (engine) => engine.screenState().overlay?.name ?? "";
const last = (engine, key) => logged(engine).filter((line) => line.startsWith(`SETTING ${key} = `)).at(-1)?.replace(/ \(.*/, "").split(" = ")[1];
const begin = (engine, label, turns = 0) => {
  openMenu(engine); assert.ok(menuRow(engine, label), label); press(engine, KEY.KNOB); assert.match(at(engine)[1], /^card 1$/, `${label} has a card`);
  for (let i = 0; i < turns; i += 1) turn(engine, 1);
  press(engine, KEY.KNOB); engine.step(400); assert.equal(at(engine), null, "the menu closes");
};

test("the page: each test in one line, PUSH opens its card, BACK goes one step back, nothing begins by itself", { skip }, async () => {
  const engine = await start(); openMenu(engine);
  const lines = ["Quick check", "Full check, hands off", "Full hands-on", "Controls", "One test at a time", "Look inside"], one = ["Stick speed", "Screen speed", "Sound path", "Lights", "Headroom test", "Deck test", "Performance profile", "Find savings"];
  assert.ok(menuRow(engine, lines[0])); const seen = [at(engine)[1]];
  for (let i = 0; i < 20; i += 1) { turn(engine, 1); if (at(engine)[1] !== seen.at(-1)) seen.push(at(engine)[1]); }
  assert.deepEqual(seen.filter((name) => lines.includes(name)), lines);
  for (const name of [...lines.slice(0, 4), ...one]) { assert.ok(menuRow(engine, name)); press(engine, KEY.KNOB); assert.equal(at(engine)[1], "card 1"); press(engine, KEY.BACK); assert.deepEqual(at(engine), ["tests", name]); }
  assert.ok(menuRow(engine, "Look inside")); press(engine, KEY.KNOB); assert.equal(at(engine)[0], "look inside"); press(engine, KEY.BACK); assert.deepEqual(at(engine), ["tests", "Look inside"], "a tool comes back to its line");
  press(engine, KEY.BACK); assert.deepEqual(at(engine), ["logs and tests", "Tests"]);
  assert.equal(has(engine, /^(TESTS start|PROFILE_|HEADROOM )/), 0);
});

test("the small tests run to a result, and PUSH and BACK close it", { skip }, async () => {
  const engine = await start();
  for (const [name, result] of [["Stick speed", /^TESTS_RESULT Stick speed: OK\. .*made up for Studio/], ["Screen speed", /^TESTS_RESULT Screen speed: OK\. 19\.\d frames/], ["Sound path", /^TESTS_RESULT Sound path: OK\. no gap\. /]]) {
    begin(engine, name); engine.step(33000);
    assert.equal(has(engine, result), 1, name); assert.equal(box(engine), "tests box");
    if (name === "Sound path") { engine.key(KEY.KNOB, 0, OP.DOWN); engine.key(KEY.KNOB, 0, OP.UP); } else press(engine, KEY.BACK);
    engine.step(600); assert.notEqual(box(engine), "tests box");
  }
  begin(engine, "Sound path"); engine.step(3000); press(engine, KEY.BACK); engine.step(500); assert.equal(has(engine, /^TESTS_RESULT Sound path: not tested\. stopped/), 1, "BACK stops it");
});

test("a test that needs the player says so instead of nothing", { skip }, async () => {
  const engine = await start();
  for (const [row, name] of [["Full hands-on", "Full check"], ["Deck test", "Deck test"], ["Controls", "Controls"]]) {
    begin(engine, row); engine.step(800);
    assert.equal(has(engine, new RegExp(`^TESTS_RESULT ${name}: not tested\\. it needs the player`)), 1, name); assert.equal(box(engine), "tests box");
    press(engine, KEY.BACK); engine.step(600);
  }
});

test("the profile goes through every screen, puts the DJ's own back, says that its numbers are made up, and Diagnose reads it", { skip }, async () => {
  const engine = await start("view = cdj view\ncdjview_layout = single\n");
  begin(engine, "Performance profile"); assert.equal(has(engine, /^PROFILE_BEGIN/), 1); assert.equal(box(engine) === "tests line" || box(engine) === "cdjview", true, "one line at the top");
  engine.step(60000);
  assert.equal(has(engine, /^PROFILE_END how="done"/), 1); assert.ok(has(engine, /^PROFILE_STEP /) >= 6); assert.equal(has(engine, /^STUDIO every number of this profile is made up/), 1);
  assert.equal(last(engine, "view"), "cdj view"); assert.equal(last(engine, "cdjview_layout"), "single");
  press(engine, KEY.BACK); engine.step(600);
  const { tests } = parseDiagnostics({ extendrrLog: engine.seen.filter((event) => event.type === "log").map((event) => event.line).join("\n"), origin: "simulator" });
  assert.equal(tests.profile.how, "done"); assert.ok(tests.profile.steps.length >= 6); assert.equal(tests.profile.steps[0].name, "THE PLAYER ALONE");
});

test("Find savings: the savings, the load, one page with the largest first, made up here and said so; Diagnose has it as a table", { skip }, async () => {
  const engine = await start("view = cdj view\ncdjview_layout = single\nwave_quick = on\n");
  begin(engine, "Find savings"); engine.step(1500); assert.equal(has(engine, /^PROFILE_BEGIN form=1 kind=savings/), 1); engine.step(60000);
  assert.equal(has(engine, /^PROFILE_END how="done"/), 1); assert.equal(has(engine, /^PROFILE_SAVING key=/), 3); assert.equal(has(engine, /^STUDIO every number of this profile is made up/), 1); assert.equal(box(engine), "tests box");
  assert.equal(last(engine, "view"), "cdj view"); assert.equal(last(engine, "find_savings"), "off"); press(engine, KEY.BACK); engine.step(600);
  const { tests } = parseDiagnostics({ extendrrLog: engine.seen.filter((event) => event.type === "log").map((event) => event.line).join("\n"), origin: "simulator" });
  assert.equal(tests.profile, null); assert.equal(tests.savings.how, "done"); assert.equal(tests.savings.loads.length, 7); assert.equal(tests.savings.madeUp, true);
  begin(engine, "Find savings", 1); engine.step(2500); press(engine, KEY.BACK); engine.step(600);
  assert.equal(has(engine, /^PROFILE_END how="stopped"/), 1); assert.equal(last(engine, "view"), "cdj view"); engine.step(20000); assert.equal(has(engine, /^PROFILE_END/), 2, "it does not go on");
});

test("BACK stops the profile in the middle: the DJ's own screen is back, and it says stopped", { skip }, async () => {
  const engine = await start("view = cdj view\ncdjview_layout = single\n");
  begin(engine, "Performance profile", 1); engine.step(9000); press(engine, KEY.BACK); engine.step(600);
  assert.equal(has(engine, /^PROFILE_END how="stopped"/), 1); assert.equal(last(engine, "view"), "cdj view"); assert.equal(last(engine, "cdjview_layout"), "single");
  engine.step(20000); assert.equal(has(engine, /^PROFILE_END/), 1, "it does not go on");
});

test("the headroom test waits five minutes for two songs, at the real length of its steps", { skip }, async () => {      /* the other tests shorten the steps: with 15 s the wait did not fit in 32 bits and was 14 s */
  const engine = await boot("", { config: `${RELEASE.replace("splash = explode", "splash = off").replace(/^menu = .*$/m, "")}\nmenu = off\nheadroom = run\n` });
  const nobody = () => has(engine, /^HEADROOM .*nobody brought two songs/);
  engine.step(5000); assert.equal(has(engine, /^HEADROOM run: /), 1, "without the menu it starts at once");
  engine.step(240000); assert.equal(nobody(), 0, "after four minutes it still waits");
  engine.step(75000); assert.equal(nobody(), 1, "after five it ends, and says why");
});
