/* CDJ View > Hide: the BPM, the key or both are not drawn; the setting is live and says so in its row. The picture itself is compared here:
 * what changes is the place of that number, and nothing else. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, press, turn, openMenu, menuRow, logged, KEY } from "./fixtures/sim.mjs";

const start = async (value) => { const engine = await boot(`view = cdj view\ncdjview_layout = stacked\ncdjview_hide = ${value}\n`); engine.step(3000); return engine; };
/* light pixels in deck 1's two places: the BPM box and the key beside it (STACKED) */
const light = (engine, x0, x1) => { const api = engine.menu.api, px = new Uint16Array(api.memory.buffer, api.studio_view_px(), 800 * 480); let n = 0;
  for (let y = 18; y < 40; y += 1) for (let x = x0; x < x1; x += 1) { const c = px[y * 800 + x]; if ((c >> 11) > 24 || ((c >> 5) & 63) > 40) n += 1; } return n; };
const both = (engine) => ({ bpm: light(engine, 640, 732), key: light(engine, 750, 798) });

test("the BPM, the key or both are not drawn, and nothing is drawn less otherwise", async () => {
  const all = both(await start("nothing")), bpm = both(await start("bpm")), key = both(await start("key")), none = both(await start("bpm and key")), odd = both(await start("everything"));
  const says = JSON.stringify({ all, bpm, key, none, odd });
  assert.ok(all.bpm > 300 && all.key > 60, says);
  assert.ok(bpm.bpm < all.bpm / 2 && bpm.key === all.key, says);
  assert.ok(key.bpm === all.bpm && key.key === 0, says);
  assert.ok(none.bpm === bpm.bpm && none.key === 0, says);
  assert.deepEqual(odd, all, "a word nobody knows hides nothing");
});

test("the row Hide goes through its values and back while the view runs", async () => {
  const engine = await start("nothing"), before = both(engine);
  const choose = (steps) => {
    openMenu(engine); assert.ok(menuRow(engine, "Hide", "display"), "there is a row"); press(engine, KEY.KNOB); for (let i = 0; i < Math.abs(steps); i += 1) turn(engine, Math.sign(steps)); press(engine, KEY.KNOB); engine.step(300);
    const word = engine.snapshot().menu.value; for (let i = 0; i < 4 && engine.snapshot().menu.open; i += 1) { press(engine, KEY.BACK); engine.step(200); } engine.step(1500); return word;
  };
  assert.equal(choose(3), "BPM AND KEY"); assert.equal(both(engine).key, 0);
  assert.equal(choose(-3), "NOTHING"); assert.deepEqual(both(engine), before);
});
