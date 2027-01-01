/* The lessons that go through the MODS menu, step by step on Studio's player: every step can be done with the controls it
 * names, so a lesson never waits for something the menu no longer does.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { PROGRAMS, stepFor } from "../js/lessons.js";
import { boot, press, openMenu, turn, KEY, RELEASE, SHIPPED } from "./fixtures/sim.mjs";

const DO = {                                                   /* the first control a step names -> what the hand does, until it is done */
  shift: (engine) => openMenu(engine),
  menu: (engine) => press(engine, KEY.MENU),
  knob: (engine) => press(engine, KEY.KNOB),
  back: (engine) => press(engine, KEY.BACK),
  encoder: (engine, n) => turn(engine, n < 60 ? 1 : -1),
  browse: (engine) => press(engine, KEY.BROWSE),
};
const TRIES = { shift: 1, menu: 1, knob: 1, back: 6, encoder: 120, browse: 1 };
const overlay = (engine) => ({ ...engine.snapshot(), overlay: engine.snapshot().menu.overlay });

const KEYS = [["MENU alone is ours, as shipped", SHIPPED, "menu"], ["screen_keys = stock", RELEASE, "shift,menu"]];
const LESSONS = Object.entries(PROGRAMS).filter(([, all]) => all[0].controls.join() === "menu");
test("the lessons that begin with MENU are here", () => assert.ok(LESSONS.length >= 7, LESSONS.map(([id]) => id).join()));
for (const [name, config, first] of KEYS) for (const [id, steps] of LESSONS) {
  test(`lesson ${id}, ${name}: every step in the menu can be done`, async () => {
    const engine = await boot("", { config: config.replace("splash = explode", "splash = off"), asIs: config === SHIPPED });
    engine.step(1500);
    assert.equal(stepFor(steps[0], engine.snapshot()).controls.join(), first);
    for (const stage of steps) {
      const { text, controls, done } = stepFor(stage, engine.snapshot());
      const hand = controls[0];
      if (!done || !DO[hand]) break;                           /* the last ones are on the decks */
      for (let n = 0; n < TRIES[hand] && !done(overlay(engine)); n += 1) { DO[hand](engine, n); engine.step(200); }
      assert.ok(done(overlay(engine)), text);
    }
  });
}
