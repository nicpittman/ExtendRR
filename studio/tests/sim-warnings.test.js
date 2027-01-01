/* With warnings = off (sim-warn.test.js has it on). What the player has to say is never hidden: CDJ View and VJ View show a deck's error themselves and make way for what is over
 * the whole screen; the MODS browser and the MODS menu close, and nothing of ours opens over it. The numbers are the player's own (source/src/platform/stockui.h);
 * that they are read from the right words is the bench's business (tests/harness_cdjview.c). */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, hasModule, logged, openMenu, press, KEY, RELEASE } from "./fixtures/sim.mjs";

const skip = hasModule("cdjview") ? false : "this version of ExtendRR has no CDJ View";
const vj = skip || (hasModule("visualiser") ? false : "this version of ExtendRR has no visualiser");
const SCREEN = 0, DECK = [1, 2];
const USB_ERROR = 201, REC_ERROR = 208, MOVE_SLIDER = 314, CANNOT_PLAY = 102, EMERGENCY_LOOP = 122, SYNC_ON = 119, NO_WORDS = 199;
const say = (engine, what, number) => { engine.menu.api.studio_says(what, number); engine.step(400); };
const start = async (lines) => { const engine = await boot("", { config: `${RELEASE.replace("splash = explode", "splash = off")}\nwarnings = off\n${lines}\n` }); engine.step(9000); return engine; };
const view = (engine) => engine.screenState().overlay;
const RED = 0xa000, red = (engine) => { const px = view(engine).pixels; let rows = 0; for (let y = 0; y < 90; y += 1) { let n = 0; for (let x = 0; x < 800; x += 1) n += px[y * 800 + x] === RED; rows += n > 300; } return rows; };

for (const [lines, off] of [["cdjview = double", skip], ["cdjview = single", skip], ["visualiser = aurora", vj], ["visualiser = tunnel\nvj_tracks = off", vj]]) {
  test(`${lines.replace("\n", ", ")}: a warning over the whole screen is the player's own, and the view is back after it`, { skip: off }, async () => {
    const engine = await start(lines); assert.ok(view(engine));
    for (const [at, number] of [[SCREEN, USB_ERROR], [SCREEN, REC_ERROR], [SCREEN, MOVE_SLIDER], [DECK[0], NO_WORDS]]) {
      say(engine, at, number); assert.ok(!view(engine), `message ${number} can be seen`);
      say(engine, at, 0); engine.step(600); assert.ok(view(engine), "and the view is back");
    }
  });
}

test("CDJ View: a deck's error is in that deck's own row", { skip }, async () => {
  const engine = await start("cdjview = double"); for (const deck of engine.decks) deck.playing = false; engine.step(3000);
  const half = (x0) => { const px = view(engine).pixels; let sum = 0; for (let y = 0; y < 480; y += 1) for (let x = x0; x < x0 + 400; x += 1) sum = (sum * 31 + px[y * 800 + x]) >>> 0; return sum; };
  const left = half(0), right = half(400);
  say(engine, DECK[1], CANNOT_PLAY); assert.ok(view(engine));
  assert.equal(half(0), left, "deck 1's half is as it was"); assert.notEqual(half(400), right);
  say(engine, DECK[1], 0); engine.step(600); assert.equal(half(400), right);
});

test("VJ View: a deck's error is on a red band, both decks' under each other; what is no error is not", { skip: vj }, async () => {
  const engine = await start("visualiser = terrain");
  assert.equal(red(engine), 0);
  say(engine, DECK[1], CANNOT_PLAY); assert.equal(red(engine), 40);
  say(engine, DECK[0], EMERGENCY_LOOP); assert.equal(red(engine), 80);
  say(engine, DECK[1], SYNC_ON); assert.equal(red(engine), 40);
  say(engine, DECK[0], 0); assert.equal(red(engine), 0);
});

test("the ExtendRR browser and the menu close for whatever the player says", { skip }, async () => {
  const engine = await start("browser = mods"), open = () => engine.snapshot().menu.open;
  press(engine, KEY.BROWSE); engine.step(400); assert.equal(view(engine)?.name ?? view(engine)?.overlay, "browser");
  say(engine, SCREEN, MOVE_SLIDER); assert.equal(open(), false); say(engine, SCREEN, 0);
  engine.step(700); assert.equal(open(), true, "it is back by itself"); say(engine, SCREEN, USB_ERROR); assert.equal(open(), false); say(engine, SCREEN, 0);
  openMenu(engine); assert.equal(open(), true); say(engine, SCREEN, MOVE_SLIDER); assert.equal(open(), false, "a notice is a box in the middle of the screen, under the menu"); say(engine, SCREEN, 0); engine.step(1500); assert.equal(open(), true, "and back");
  say(engine, SCREEN, USB_ERROR); assert.equal(open(), false); assert.ok(logged(engine).some((line) => /^MENU_WARNING the player shows message 201/.test(line)));
});
