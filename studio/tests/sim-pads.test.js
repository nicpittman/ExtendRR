/* One press of a pad reaches one part. The sample pad with what else can have the pads, and the panel says whose they are
 * (source/src/mods/samples/smp_over.c).
 *
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import { boot, logged, press, turn, withShift, hasModule, KEY, SHIPPED } from "./fixtures/sim.mjs";
import { OP } from "../sim/input.js";

const page = fs.existsSync(new URL("../../source/src/mods/beatx/fx_deck.c", import.meta.url));
const skip = (...need) => { const no = ["samples", ...need].find((name) => name === "fx page" ? !page : !hasModule(name)); return no ? `this version of ExtendRR has no ${no}` : false; };
const start = async (lines) => {
  const names = lines.split("\n").map((line) => line.split(" = ")[0]).join("|");
  const engine = await boot("", { config: `${SHIPPED.replace("splash = explode", "splash = off").replace(new RegExp(`^(${names}) = .*$`, "gm"), "")}\n${lines}\n`, asIs: true, tips: false });
  engine.menu.api.studio_samples_stick(1); for (const deck of engine.decks) { deck.playing = true; deck.hotCues[0] = deck.hotCues[1] = 30000; } engine.step(12000); return engine;
};
const hold = (engine, id, deck) => { engine.key(id, deck, OP.DOWN); engine.step(700); engine.key(id, deck, OP.UP); engine.step(400); };
const samples = (engine) => { hold(engine, KEY.HOT_CUE, 1); hold(engine, KEY.HOT_CUE, 2); };
const fx = (engine) => { withShift(engine, () => press(engine, KEY.COLOR_ECHO, 1)); engine.step(900); };
const deck3 = (engine) => {                                      /* a song from the list, and the left side in its hands */
  press(engine, KEY.BROWSE); engine.step(700); press(engine, KEY.KNOB); engine.step(400); press(engine, KEY.KNOB); engine.step(400); turn(engine, 3); engine.step(300);
  engine.key(KEY.SHIFT, 1, OP.DOWN); press(engine, KEY.LOAD, 1); engine.key(KEY.SHIFT, 1, OP.UP); engine.step(1800); press(engine, KEY.BROWSE); engine.step(700);
};
/* who reacts to a pad of a side: each time the next one, a pad that has caught something answers with its loop */
const PARTS = { samples: /^CATCH pad/, effects: /^FX_PAGE chosen/, deck3: /^DECKC (?!cost|start)/ };
const who = (engine, deck) => {
  const pad = KEY.PAD1 + (engine.asked = ((engine.asked ?? 0) + 1) % 4), n = logged(engine).length, was = engine.menu.groove?.()?.parts, mine = engine.key(pad, deck, OP.DOWN); engine.step(60); engine.key(pad, deck, OP.UP); engine.step(2600);
  const lines = logged(engine).slice(n), parts = Object.keys(PARTS).filter((name) => lines.some((line) => PARTS[name].test(line)));
  if (was !== engine.menu.groove?.()?.parts) parts.push("groovebox"); if (!mine) parts.push("player"); return parts.join(" + ");
};
const has = (engine, word) => engine.menu.texts().some((text) => text.text.includes(word));

test("the FX page opened after the sample pad takes only the pads that are free, and says which", { skip: skip("fx page") }, async () => {
  const engine = await start("sample_pad = on\nview = cdj view"); hold(engine, KEY.HOT_CUE, 1); fx(engine);
  assert.ok(has(engine, "DECK 1 PADS: SAMPLES") && has(engine, "DECK 2 PADS") && !has(engine, "DECK 2 PADS:")); assert.deepEqual([who(engine, 1), who(engine, 2)], ["samples", "effects"]);
  press(engine, KEY.BACK); engine.step(500); assert.deepEqual([who(engine, 1), who(engine, 2)], ["samples", "player"]);
});
test("HOT CUE held on the FX page: that side's pads are the sample pad's", { skip: skip("fx page") }, async () => {
  const engine = await start("sample_pad = on\nview = cdj view"); fx(engine); hold(engine, KEY.HOT_CUE, 1);
  assert.ok(has(engine, "DECK 1 PADS: SAMPLES") && has(engine, "DECK 2 PADS") && !has(engine, "DECK 2 PADS:")); assert.deepEqual([who(engine, 1), who(engine, 2)], ["samples", "effects"]);
});
test("Deck 3 in the hands has the left side, HOT CUE held gives it to the sample pad; never both", { skip: skip("deckc") }, async (t) => {
  const engine = await start("sample_pad = on\ndeckc = headphones\ngroove = off"); if (!engine.menu.deck3) return t.skip("Studio cannot say whose hands"); samples(engine); deck3(engine);
  assert.equal(engine.menu.deck3().hands, 1); assert.deepEqual([who(engine, 1), who(engine, 2)], ["deck3", "samples"]);
  hold(engine, KEY.HOT_CUE, 1); assert.ok(has(engine, "PADS = CATCH"), "both sides are now"); assert.equal(who(engine, 1), "samples");
});
test("the Groovebox takes no side that is samples", { skip: skip("groove") }, async (t) => {
  const engine = await start("sample_pad = on\ngroove = on\ndeckc = off"); if (!engine.menu.groove) return t.skip("Studio cannot say what the Groovebox plays"); hold(engine, KEY.HOT_CUE, 2); hold(engine, KEY.SLIP_LOOP, 1);
  assert.equal(who(engine, 1), "groovebox"); assert.equal(who(engine, 2), "samples");
});
