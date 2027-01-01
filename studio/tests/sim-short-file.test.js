/* The one page we ship and the full list of defaults (source/config) are the same to the player: its own code, in the emulator,
 * reads each of them, and shows, loads and logs the same. Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { KEY, PAGE, SHIPPED, boot, logged, press, turn } from "./fixtures/sim.mjs";

/** Start, both decks, the menu and the song list: the states on the way, everything the player drew and every line of its log. */
async function run(config) {
  const engine = await boot("", { config, asIs: true }), states = [];
  const mark = (ms) => { engine.step(ms); states.push(JSON.stringify(engine.snapshot())); };
  mark(6000);
  engine.player("play", 0); engine.player("play", 1); mark(1500);
  press(engine, KEY.MENU); mark(400); turn(engine, 3); mark(200); press(engine, KEY.MENU); mark(300);
  press(engine, KEY.BROWSE); mark(500); press(engine, KEY.KNOB); mark(400); turn(engine, 2); mark(500); press(engine, KEY.BROWSE); mark(1500);
  return { states, events: engine.seen.map((event) => event.type ?? ""), log: logged(engine).filter((line) => !/settings [0-9a-f]{8}/.test(line)), modules: engine.snapshot().moduleStates };
}

test("the page, the full list and a single line start the same player; a line that differs does not", async () => {
  const full = await run(SHIPPED);
  assert.ok(Object.values(full.modules).filter((state) => state === 1).length >= 30, "most features are on");
  for (const [name, config] of [["the page", PAGE], ["one line", "tips = first time only\n"]]) {
    const other = await run(config);
    assert.deepEqual(other.modules, full.modules, `${name}: the same features`);
    assert.deepEqual(other.log.filter((line) => !full.log.includes(line)), [], `${name}: the same log`);
    assert.deepEqual(full.log.filter((line) => !other.log.includes(line)), [], `${name}: the same log`);
    other.states.forEach((state, i) => assert.ok(state === full.states[i], `${name}: another state at step ${i}`));
    assert.deepEqual(other.events, full.events, `${name}: the same events`);
  }
  const without = await run(`${PAGE}\nslip = off\n`);
  assert.notDeepEqual(without.modules, full.modules, "this test sees one feature that is off");
});
