/* DECK 1/2 in CDJ View, with every mix of its settings: one press changes the picture, the next brings it back. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, RELEASE } from "./fixtures/sim.mjs";

const PARTS = ["cdjview_other", "cdjview_phrase", "cdjview_bars"];
const quiet = RELEASE.replace("splash = explode", "splash = off").replace(/^(cdjview\w*) = .*$/gm, "");
const view = (engine) => { const { overlay } = engine.screenState(); assert.equal(overlay?.name, "cdjview"); return overlay.pixels.slice(); };
const same = (a, b) => a.every((value, i) => value === b[i]);
const pause = (engine) => { for (const deck of [0, 1]) if (engine.decks[deck].playing) engine.player("play", deck); engine.step(2000); };
/* The part of the picture that says which deck is chosen: SINGLE the deck itself, the others the frame round its number. */
const differs = (a, b, x0, x1, y0, y1) => { for (let y = y0; y < y1; y += 1) for (let x = x0; x < x1; x += 1) if (a[y * 800 + x] !== b[y * 800 + x]) return true; return false; };

for (const layout of ["double", "single", "stacked", "vertical"]) for (const zoom of ["1 bar", "normal", "16 bars", "whole song"]) {
  test(`${layout}, zoom ${zoom}, every mix of parts`, async () => {
    for (let mix = 0; mix < 1 << PARTS.length; mix += 1) {
      const lines = PARTS.map((key, i) => `${key} = ${mix >> i & 1 ? "on" : "off"}`).join("\n");
      const engine = await boot("", { config: `${quiet}\ncdjview = ${layout}\ncdjview_zoom = ${zoom}\n${lines}\n` });
      engine.step(3000); pause(engine);
      const press = () => { engine.player("deck-select"); engine.step(400); return view(engine); };
      const one = view(engine), two = press(), again = press();
      const name = `${layout} ${zoom} ${lines.replace(/\n/g, ", ")}`;
      assert.ok(differs(one, two, 0, 44, 0, 44), `${name}: the deck's number shows the change`);
      if (layout === "single") assert.ok(differs(one, two, 44, 800, 0, 44), `${name}: the other deck's title`);
      else if (layout === "stacked") assert.ok(!differs(one, two, 50, 800, 0, 480), `${name}: both decks stay as they are`);
      else assert.ok(!differs(one, two, 50, 400, 50, 480), `${name}: both decks stay as they are`);
      assert.ok(same(again, one), `${name}: back again`);
    }
  });
}

test("DECK 1/2 does nothing while the other deck is empty, as on the player", async () => {
  const engine = await boot("", { config: `${quiet}\ncdjview = single\n`, load: false });
  engine.step(3000); pause(engine);
  const other = engine.decks.some((deck) => !deck.track), one = view(engine), chosen = engine.activeDeck;
  engine.player("deck-select"); engine.step(400);
  if (other) { assert.equal(engine.activeDeck, chosen); assert.ok(same(view(engine), one)); }
});
