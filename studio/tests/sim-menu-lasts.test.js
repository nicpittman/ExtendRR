/* The line at the foot of the menu says how long a choice lasts, while a value is chosen: what the player saves is "set and save", what
 * ExtendRR changes counts "until power off". The small menu has no room for that and says "set"; both have room for the exception.
 *
 * Copyright (C) 2026 Nic Pittman and contributors. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, press, openMenu, menuRow, source, RELEASE, SHIPPED, KEY } from "./fixtures/sim.mjs";

const NOT_STOCK = { "Songs start at": "loading", "Screen saver": "screen off and sleep" };      /* two rows that are ExtendRR's stand among those of the player: each has to say how long it lasts */
const FULL = SHIPPED.replace("screen_keys = extendrr", "screen_keys = stock");
const start = async (config) => { const engine = await boot("", { config: config.replace("splash = explode", "splash = off") }); engine.step(1500); openMenu(engine); engine.step(300); return engine; };
/** What stands after PUSH at the foot while a value of this row is chosen; null: PUSH chose at once, or opened something. */
const foot = (engine, label, page) => {
  assert.ok(menuRow(engine, label, page), label); press(engine, KEY.KNOB); engine.step(200);
  if (!engine.snapshot().menu.editing) { press(engine, KEY.KNOB); engine.step(200); return null; }      /* a switch goes back */
  const hints = engine.menu.texts().filter(({ text }) => /^(TURN|PUSH|BACK): /.test(text)).sort((a, b) => a.x - b.x);
  press(engine, KEY.BACK); engine.step(100);
  hints.forEach((hint, i) => assert.ok(!hint.cut && (!i || hint.x >= hints[i - 1].x + hints[i - 1].w + 12), `${label}: ${hints.map(({ text }) => text).join("  ")}`));
  return hints.find(({ text }) => text.startsWith("PUSH: ")).text;
};

for (const [size, config, ours] of [["full", FULL, "PUSH: set until power off"], ["small", RELEASE, "PUSH: set"]]) {
  test(`${size}: every value of the player's own settings is saved, and the two of ExtendRR's beside them are not`, async () => {
    const engine = await start(config); let saved = 0;
    for (const label of ["Quantize", "Load hot cues", "Auto cue level", "EQ curve", "Fader curve", "Master level", "Headphones", "Brightness", ...Object.keys(NOT_STOCK)]) {
      const says = foot(engine, label, NOT_STOCK[label] ?? "player settings");
      if (says === null) continue;
      assert.equal(says, NOT_STOCK[label] ? ours : "PUSH: set and save", label); saved += !NOT_STOCK[label];
    }
    assert.ok(saved >= 5, `${saved}`);
  });
  test(`${size}: what ExtendRR changes lasts until power off, Beat FX until its switch is moved`, async () => {
    const engine = await start(config);
    for (const [label, page] of [["Screen", "main"], ["Song list", "songs"], ["All screens", "display"]]) assert.equal(foot(engine, label, page), ours, label);
    assert.equal(foot(engine, "Beat FX now", "effects"), "PUSH: set");
  });
}
test("the rows that are saved are the ones whose help says so", () => {
  const rows = [...source("mods/menu/settings.c").matchAll(/^ *\{ "([^"]+)", *"([^"]+)",.*\bLIVE\((LV_\w+)/gm)], saves = /^LV_(PLAYER|AUTOPLAY|ACUE1|ACUE2)$/;
  assert.ok(rows.length > 40);
  assert.deepEqual(rows.filter(([line, , , live]) => /Stays after power off|not after power off/.test(line) !== saves.test(live)).map(([, group, label]) => `${group}/${label}`), []);
});
