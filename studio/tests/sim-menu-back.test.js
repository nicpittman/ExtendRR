/* The menu leads on and leads back: a choice that cannot be says what has to change and PUSH goes to that row; after a game MENU opens the first page as always, or the row of the game with menu_opens = last place.
 * GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, hasModule, logged, menuRow, press, turn, withShift, SHIPPED, KEY } from "./fixtures/sim.mjs";

const start = async (lines) => {
  const keys = lines.split("\n").map((line) => line.split(" = ")[0]).concat("splash").join("|");
  const e = await boot("", { config: `${SHIPPED.replace(new RegExp(`^(${keys}) = .*$`, "gm"), "")}\nsplash = off\n${lines}\n`, asIs: true, tips: false }); e.step(2500);
  return e;
};
const at = (e) => e.snapshot().menu;
const menu = (e) => { press(e, KEY.MENU); e.step(600); };

test("VJ VIEW with 4 decks enabled and only two playing", { skip: !hasModule("deckc") || !hasModule("visualiser") }, async () => {
  const e = await start("deckc = mix\ndeckc_decks = 4 decks\nview = cdj view"); menu(e);
  assert.ok(menuRow(e, "Screen", "main")); assert.equal(at(e).value, "CDJ VIEW");
  press(e, KEY.KNOB); turn(e, 1); press(e, KEY.KNOB); e.step(200);
  assert.equal(at(e).value, "VJ VIEW");
});

for (const opens of ["first page", "last place"]) test(`a game started from the menu, menu_opens = ${opens}: MENU afterwards opens ${opens === "first page" ? "on the first page" : "on the same row"}`, { skip: hasModule("arcade") ? false : "no arcade in this ExtendRR" }, async () => {
  const e = await start(`view = cdj view\nmenu_opens = ${opens}`); menu(e); const top = at(e);
  assert.ok(menuRow(e, "RR Arcade")); const was = opens === "first page" ? top : at(e); press(e, KEY.KNOB); e.step(1500); assert.equal(at(e).open, false);
  withShift(e, () => press(e, KEY.BACK)); e.step(1500); assert.ok(logged(e).some((line) => /^ARCADE closed/.test(line)), "the arcade is over"); menu(e);
  assert.deepEqual([at(e).open, at(e).page, at(e).row, at(e).label], [true, was.page, was.row, was.label]);
});
