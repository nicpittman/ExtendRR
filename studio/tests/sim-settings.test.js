/* The settings behind More... in the MODS menu, through the production C: every row does what
 * it says while the player runs, off is the player's own behaviour with nothing
 * left held, and both looks of the menu show the same state. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, press, shift, withShift, openMenu, menuRow, menuSet, hasModule, turn, logged, RELEASE, KEY, OP } from "./fixtures/sim.mjs";
import { MENU_PAGES } from "../sim/menu-host.js";
import { loaderSettings } from "../js/config-io.js";

const start = async (lines = "", config = RELEASE) => {
  const engine = await boot("", { config: `${config}\nsplash = off\n${lines}` });
  engine.step(1500);
  return engine;
};
const state = (engine) => engine.snapshot().menu;
const openSettings = (engine) => { if (engine.snapshot().overlay !== "menu") openMenu(engine); };
const go = (engine, label) => { openSettings(engine); assert.ok(menuRow(engine, label), label); };      /* a choice that a view shows closed it */
const flip = (engine, label) => { go(engine, label); press(engine, KEY.KNOB); engine.step(600); return state(engine).value; };
/* the AUX knob and the mic EQ knobs: a switch each, or a choice where a version has two uses for them; true = PARAMETER, FX EQ */
const AUX = "AUX knob", MIC_EQ = hasModule("riser") ? "Mic EQ knobs" : "FX EQ";
const ON = { "AUX knob": "COLOR FX", "Mic EQ knobs": "FX EQ" };
const put = (engine, label, on) => {
  if (!ON[label]) assert.equal(flip(engine, label), on ? "ON" : "OFF", label);
  else { openSettings(engine); assert.equal(menuSet(engine, label, on ? 1 : -2), on ? ON[label] : "STOCK", label); engine.step(600); }
};
const close = (engine) => {
  for (let i = 0; i < 20 && engine.snapshot().overlay === "menu"; i += 1) press(engine, KEY.BACK);
  assert.notEqual(engine.snapshot().overlay, "menu", `20 x BACK: the menu is still open on page ${engine.snapshot().menu.page}`);
};

test("every on / off row switches while the player runs, and back; Info and the log say so", async () => {
  const engine = await start("cpu_log = on\ndebug = on\n");
  openSettings(engine);
  const rows = [...new Set(MENU_PAGES.slice(3).flatMap((_, i) => engine.menu.menuIds(3 + i)).filter(Boolean))];      /* the groups */
  let switched = 0;
  for (const label of rows) {
    go(engine, label);
    const was = state(engine).value;
    if (was !== "ON") continue;
    if (label === "Song map" || label === "Stems") continue;                                     /* Both are multi-choice rows with their own tests. */
    const now = flip(engine, label);
    if (now === "ON") { assert.ok(["Splash", "Color FX banks"].includes(label), `${label} only counts in ExtendRR.txt`); continue; }
    assert.equal(now, "OFF", label);
    assert.equal(flip(engine, label), "ON", label);
    switched += 1;
  }
  assert.ok(switched >= 9, `${switched} rows switched`);
  const log = logged(engine);
  for (const [, name] of log.map((line) => /^MODULE (\w+) PAUSED/.exec(line)).filter(Boolean)) assert.ok(log.includes(`MODULE ${name} ON again`), name);
  if (rows.includes("Menu")) { go(engine, "Menu"); assert.match(state(engine).value, /FULL SCREEN|SMALL/, "the menu cannot switch itself off"); }
});

test("Autoplay under Loading and under Player settings is one setting", async () => {
  const engine = await start(), pages = ["loading", "player settings"].map((name) => MENU_PAGES.indexOf(name));
  const text = () => pages.map((p) => engine.menu._string(engine.menu.api.studio_menu_page_value(p, engine.menu.menuRows(p).indexOf("Autoplay"))));
  const [was] = text(); assert.deepEqual(text(), [was, was]);
  openSettings(engine); const now = flip(engine, "Autoplay"); assert.notEqual(now, was); engine.step(400);
  assert.deepEqual(text(), [now, now]);
});

test("a module that did not start stays off; a setting the file changes counts again", async () => {
  const off = RELEASE.replace("jump = on", "jump = off");
  const engine = await start("", off);
  openSettings(engine);
  assert.equal(flip(engine, "Beat jump 3 + 4"), "OFF");
  assert.equal(engine.snapshot().moduleStates.jump, 0);
  put(engine, MIC_EQ, false);
  const insert = (text) => { engine.menu._write(engine.menu.api.studio_config(), loaderSettings(text), engine.menu.api.studio_config_size()); engine.step(600); };
  insert(`${off}\nsplash = off\n# another note\n`);
  assert.equal(engine.snapshot().modules.fxeq, 0, "the same fxeq line: the menu's choice stays");
  insert(`${off.replace("fxeq = on", "fxeq = off")}\nsplash = off\n`);
  assert.equal(engine.snapshot().modules.fxeq, 0);
  insert(`${off}\nsplash = off\n`);
  assert.equal(engine.snapshot().modules.fxeq, 1, "the file changed it: the file counts");
});

test("slip = off lets go of SLIP and reverse, gives the brake time back, and its keys are the player's", async () => {
  const engine = await start();
  const [deck] = engine.decks;
  const { brake1 } = engine.settings;
  withShift(engine, () => press(engine, KEY.CUE_MEMORY, 1));
  withShift(engine, () => { engine.key(KEY.AUX_LEVEL, 0, OP.ABSOLUTE, 600); engine.step(300); });
  assert.notEqual(engine.settings.brake1, brake1);
  shift(engine, true); engine.key(KEY.CUE_DELETE, 1, OP.DOWN); engine.step(200);
  assert.deepEqual([deck.slip, deck.reverse], [true, true]);
  openSettings(engine);
  flip(engine, "SLIP and REV");
  assert.deepEqual([deck.slip, deck.reverse], [false, false]);
  const log = logged(engine).filter((line) => /^SLIP_CTL .*slip = off/.test(line));
  assert.equal(log.length, 2);
  assert.match(log[0], new RegExp(`brake value ${brake1} `));
  engine.key(KEY.CUE_DELETE, 1, OP.UP); shift(engine, false);
  close(engine);
  withShift(engine, () => press(engine, KEY.CUE_MEMORY, 1));
  assert.equal(deck.slip, false);
  openMenu(engine);
  for (const label of ["SLIP after load", "Brake mode", "Brake deck 1"]) { go(engine, label); assert.equal(state(engine).value, "N/A", label); }
});

test("jump = off leaves page 4, stems = off gives the full mix, and neither comes back by a pad", async () => {
  const engine = await start();
  for (let i = 0; i < 4; i += 1) press(engine, KEY.BEAT_JUMP, 2);
  assert.equal(engine.snapshot().decks[1].jumpPage, 4);
  engine.key(KEY.BEAT_LOOP, 1, OP.DOWN); engine.step(600); engine.key(KEY.BEAT_LOOP, 1, OP.UP); engine.step(15);
  press(engine, KEY.PAD1, 1);
  assert.equal(engine.snapshot().decks[0].stems & 3, 3, "stems pads on, vocal muted");
  openSettings(engine);
  flip(engine, "Beat jump 3 + 4");
  assert.equal(menuSet(engine, "Stems", -1), "OFF"); engine.step(600);
  assert.ok(engine.snapshot().decks[1].jumpPage < 3);
  assert.equal(engine.snapshot().decks[0].stems, 0);
  close(engine);
  for (let i = 0; i < 4; i += 1) press(engine, KEY.BEAT_JUMP, 2);
  assert.ok(engine.snapshot().decks[1].jumpPage < 3);
  engine.key(KEY.BEAT_LOOP, 1, OP.DOWN); engine.step(600); engine.key(KEY.BEAT_LOOP, 1, OP.UP); engine.step(15);
  assert.equal(engine.snapshot().decks[0].stems, 0);
  openSettings(engine);
  assert.equal(menuSet(engine, "Stems", 1), "ON");
  engine.step(1200); // Allow the simulated bank to finish opening after re-enabling stems.
  close(engine);
  engine.key(KEY.BEAT_LOOP, 1, OP.DOWN); engine.step(600); engine.key(KEY.BEAT_LOOP, 1, OP.UP); engine.step(15);
  assert.equal(engine.snapshot().decks[0].stems & 1, 1, "on again: the track loaded all along has its stems");
});

test("mixer, fxtime, PARAMETER, FX EQ and browse off are the player's own, at once", async () => {
  const engine = await start("eqcurve = djm600\n");
  withShift(engine, () => { engine.player("fx-channel", 0, 0); engine.step(15); });
  assert.deepEqual([engine.fxView().channel, engine.settings.eq600], ["MIC", true]);
  for (const v of [512, 900]) { engine.key(KEY.AUX_LEVEL, 0, OP.ABSOLUTE, v); engine.player("mic-high", 0, v); engine.step(200); }   // a knob counts from its centre on
  openSettings(engine);
  for (const label of ["Beat FX time", AUX, MIC_EQ, "Mixer", "Read USB library"]) put(engine, label, false);
  assert.notEqual(engine.fxView().channel, "MIC");
  const log = () => logged(engine).join("\n");
  assert.match(log(), /PARAM_LIVE AUX knob = nothing: .*amount=\+0\.000, stock Color FX get 0\.500/);
  assert.match(log(), /EQ.*STOCK|stock EQ/i);
  close(engine);
  const before = engine.fxView();
  withShift(engine, () => { for (let v = 512; v <= 800; v += 16) { engine.key(KEY.LEVEL_DEPTH, 0, OP.ABSOLUTE, v); engine.step(15); } });
  assert.equal(engine.fxView().ms, before.ms);
  openMenu(engine);
  for (const label of ["EQ style", "Beat FX channel", "Screenshot", "Song list"]) { go(engine, label); assert.equal(state(engine).value, "N/A", label); }
  openSettings(engine);
  for (const label of ["Mixer", AUX, "Read USB library"]) put(engine, label, true);
  assert.equal(engine.settings.eq600, true, "the EQ as it was");
  assert.match(log(), /PARAM_LIVE AUX knob = PARAMETER: waiting: turn AUX to the centre once/);
  const from = logged(engine).length;
  for (const v of [512, 900]) engine.key(KEY.AUX_LEVEL, 0, OP.ABSOLUTE, v);
  engine.step(1200);
  assert.ok(logged(engine).slice(from).some((line) => /^PARAM_KNOB .*amount=\+0\.[5-9]/.test(line)), "from its centre on");
});

test("menu_style and the see-through value count at once; a file without menu_style shows Professional", async () => {
  const engine = await start("", RELEASE.replace(/^menu_style = .*$/m, ""));
  const style = () => engine.menu._string(engine.menu.api.studio_menu_style());
  assert.equal(style(), "professional");
  openSettings(engine); go(engine, "Menu style");
  const picture = () => engine.screenState().overlay.pixels.join();
  const first = picture();
  press(engine, KEY.KNOB); turn(engine, 1); if (state(engine).value.includes("PROF")) turn(engine, -1); press(engine, KEY.KNOB); engine.step(50);
  assert.equal(style(), "original");
  assert.notEqual(picture(), first);
  press(engine, KEY.KNOB); turn(engine, 1); if (state(engine).value.includes("ORIG")) turn(engine, -1); press(engine, KEY.KNOB); engine.step(50);
  assert.equal(picture(), first, "and back, to the pixel");
  go(engine, "See-through");
  press(engine, KEY.KNOB); turn(engine, -1); press(engine, KEY.KNOB); engine.step(50);
  assert.equal(engine.screenState().overlay.alpha, 255, "one step from the default 235: solid");
  assert.equal(state(engine).page, "this menu", "still where it was");
});
