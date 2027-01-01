/* INFO (source/src/mods/menu/menu_keys.c info_key): a tap is the player's own INFO, holding it for half a second opens the
 * MODS menu, never both, and no press of it is ever lost or stuck. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, press, openMenu, menuSet, shift, logged, explained, KEY, OP } from "./fixtures/sim.mjs";

const start = async (lines = "") => { const engine = await boot(lines); engine.step(1500); return engine; };
const down = (engine) => engine.key(KEY.INFO, 0, OP.DOWN), up = (engine) => engine.key(KEY.INFO, 0, OP.UP);
const stock = (engine) => engine.menu.stockScreen(), open = (engine) => engine.snapshot().menu.open;
const says = (engine, pattern) => logged(engine).filter((line) => pattern.test(line)).length;

test("a tap: nothing until it is let go, then the player has press and release, once", async () => {
  for (const ms of [30, 57, 243, 480]) {
    const engine = await start();
    assert.ok(down(engine), "kept until it is known"); engine.step(ms); assert.equal(stock(engine), "play");
    up(engine); assert.equal(stock(engine), "INFO", `${ms} ms`); assert.ok(!open(engine)); assert.match(explained(engine).join(), /INFO shows the stock track details/);
    engine.step(1500); assert.ok(!open(engine), "and no menu later"); assert.equal(says(engine, /^MENU_KEY INFO tap of \d+ ms: handed to the player/), 1);
    down(engine); engine.step(60); up(engine); assert.equal(stock(engine), "play", "the next tap closes it again: exactly one press each");
  }
});

test("held for half a second: only the menu, the player sees nothing of it", async () => {
  const engine = await start();
  down(engine); engine.step(480); assert.ok(!open(engine)); engine.step(60); assert.ok(open(engine)); assert.equal(stock(engine), "play");
  assert.ok(up(engine), "nor the release"); engine.step(500); assert.equal(stock(engine), "play"); assert.ok(open(engine), "and it stays open");
  assert.equal(says(engine, /^MENU_KEY INFO held \d+ ms: opens the menu/), 1); assert.equal(says(engine, /handed to the player/), 0);
  down(engine); engine.step(30); assert.equal(engine.snapshot().menu.page, "guide", "INFO with the menu open: the guide about that row"); up(engine); engine.step(100); assert.equal(stock(engine), "play", "and does nothing else"); shift(engine, true); press(engine, KEY.BACK); shift(engine, false); engine.step(100); assert.ok(!open(engine));
  down(engine); engine.step(60); up(engine); assert.equal(stock(engine), "INFO", "the next one is a tap again");
});

test("never stuck, never lost: no release, two presses, another key, SHIFT + MENU while it is held", async () => {
  let engine = await start();
  down(engine); engine.step(100); down(engine); assert.equal(stock(engine), "INFO", "a press after one that was never let go: the first is handed over"); engine.step(60); up(engine);
  assert.equal(stock(engine), "play", "and the second as well"); engine.step(1000); assert.ok(!open(engine));
  engine = await start();
  down(engine); engine.step(3000); assert.ok(open(engine), "never let go: the menu, as for any hold"); press(engine, KEY.BACK); assert.ok(!open(engine)); engine.step(1000); assert.ok(!open(engine), "and it does not come back");
  down(engine); engine.step(60); up(engine); assert.equal(stock(engine), "INFO", "the next tap works");
  engine = await start();
  down(engine); engine.step(100); assert.ok(!press(engine, KEY.TAG_LIST)); assert.equal(stock(engine), "TAG LIST", "another key is the player's at once"); engine.step(60); up(engine); engine.step(60); assert.equal(says(engine, /^MENU_KEY INFO tap of/), 1); assert.equal(stock(engine), "TAG LIST", "the tap comes too: in its lists the player shows the song's details there");
  engine = await start();
  down(engine); engine.step(100); openMenu(engine); assert.ok(open(engine)); up(engine); engine.step(300);
  assert.ok(says(engine, /^MENU_KEY INFO tap of/) === 1 && stock(engine) === "INFO", "SHIFT + MENU in between: INFO was still a tap");
});

test("straight to the player at once: SHIFT + INFO, and All mods off, where holding it opens the menu as well", async () => {
  const engine = await start();
  shift(engine, true); assert.ok(!down(engine)); engine.step(900); assert.equal(says(engine, /^MENU_KEY INFO straight to the player \(SHIFT\)/), 1); assert.ok(!open(engine)); assert.ok(!up(engine)); shift(engine, false);
  assert.equal(stock(engine), "INFO", "the player never asks for SHIFT"); press(engine, KEY.INFO); assert.equal(stock(engine), "play");
  openMenu(engine); assert.equal(menuSet(engine, "All mods"), "OFF"); engine.step(700); press(engine, KEY.BACK); engine.step(100); assert.ok(!open(engine));
  assert.ok(!down(engine), "with the mods off nothing waits"); assert.equal(stock(engine), "INFO"); engine.step(60); up(engine); engine.step(900); assert.ok(!open(engine)); press(engine, KEY.INFO);
  down(engine); engine.step(600); assert.ok(open(engine), "held: the menu, to switch them on again"); up(engine);
  press(engine, KEY.KNOB); engine.step(700); press(engine, KEY.BACK); engine.step(100); if (stock(engine) === "INFO") press(engine, KEY.INFO);
  assert.ok(down(engine), "on again: it waits again"); engine.step(60); up(engine); assert.equal(stock(engine), "INFO");
});

test("All mods switched off while INFO is held: the press is still settled", async () => {
  const engine = await start();
  down(engine); engine.step(100); engine.menu._write(engine.menu.api.studio_config(), "#bare\nsplash = off\nmods = off\n", engine.menu.api.studio_config_size()); engine.step(250);
  up(engine); assert.equal(stock(engine), "INFO"); engine.step(900); assert.ok(!open(engine));
});

test("menu = off: INFO is the player's, without a wait", async () => {
  const engine = await start("menu = off\n");
  assert.ok(!down(engine)); assert.equal(stock(engine), "INFO"); engine.step(900); assert.ok(!up(engine)); assert.equal(engine.snapshot().overlay, "none");
});
