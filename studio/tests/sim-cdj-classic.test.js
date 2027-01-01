/* CDJ View without waveforms: CLASSIC (cdjview_look = classic), and VERTICAL's phase meter, which stands between the two
 * waveforms. Through the production C on Studio's player. Skipped without CDJ View's CLASSIC. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, hasModule, logged, openMenu, menuRow, menuSet, press, source, turn, withShift, KEY } from "./fixtures/sim.mjs";

const skip = hasModule("cdjview") && /cdjview_look/.test(source("mods/menu/settings.c")) ? false : "this version of ExtendRR has no CLASSIC";
const start = async (lines = "", playing = false) => {
  const engine = await boot(`view = cdj view\n${lines}`); engine.step(1000);
  for (const deck of [0, 1]) if (engine.decks[deck].playing !== playing) engine.player("play", deck);
  engine.step(4000); return engine;
};
const shot = (engine) => { const o = engine.screenState().overlay; assert.ok(o && o.w === 800 && o.h === 480, "CDJ View"); return Uint16Array.from(o.pixels); };
const count = (px, [x0, y0, w, h], is) => { let n = 0; for (let y = y0; y < y0 + h; y += 1) for (let x = x0; x < x0 + w; x += 1) n += is(px[y * 800 + x]) ? 1 : 0; return n; };
const differ = (a, b, box = [0, 0, 800, 480]) => { let n = 0; const [x0, y0, w, h] = box; for (let y = y0; y < y0 + h; y += 1) for (let x = x0; x < x0 + w; x += 1) n += a[y * 800 + x] !== b[y * 800 + x] ? 1 : 0; return n; };
/** A colour of a waveform: clearly blue, or clearly orange. White, grey and slate are neither. */
const coloured = (c) => { const r = (c >> 11) << 3, b = (c & 31) << 3; return Math.abs(r - b) > 90; };
const light = (c) => (c >> 11) > 26 && (c & 31) > 26;

test("CLASSIC in every layout: large light digits, hardly any colour", { skip }, async () => {
  for (const layout of ["stacked", "double", "single", "vertical"]) {
    const engine = await start(`cdjview_layout = ${layout}\n`), a = shot(engine);
    openMenu(engine); assert.equal(menuSet(engine, "Deck look", 1), "CLASSIC"); if (engine.snapshot().menu.open) withShift(engine, () => press(engine, KEY.MENU));
    engine.step(1200); const b = shot(engine), all = [0, 0, 800, 456];
    assert.ok(count(a, all, coloured) > 8000, `${layout}: a waveform before, ${count(a, all, coloured)} pixels`);
    assert.ok(count(b, all, coloured) < count(a, all, coloured) / 4, `${layout}: ${count(b, all, coloured)} coloured pixels, before ${count(a, all, coloured)}`);
    assert.ok(count(b, all, light) > 4000, `${layout}: ${count(b, all, light)} light pixels`);
  }
});

test("nothing changes for who does not choose it", { skip }, async () => {
  const a = shot(await start("cdjview_layout = double\n")), b = shot(await start("cdjview_layout = double\ncdjview_look = waveforms\n"));
  assert.equal(differ(a, b), 0);
});

test("a file from before with cdjview_waves = classic is CLASSIC, and the menu says so; a cdjview_look beside it decides", { skip }, async () => {
  const now = shot(await start("cdjview_layout = double\ncdjview_look = classic\n")), engine = await start("cdjview_layout = double\ncdjview_waves = classic\n");
  assert.equal(differ(now, shot(engine)), 0); openMenu(engine); assert.ok(menuRow(engine, "Deck look")); assert.equal(engine.snapshot().menu.value, "CLASSIC");
  const both = await start("cdjview_layout = double\ncdjview_waves = classic\ncdjview_look = waveforms\n"); assert.ok(differ(now, shot(both)) > 20000);
});

test("CLASSIC runs with the song: time, ring and beats move, and PUSH, then TURN, takes the next layout", { skip }, async () => {
  const engine = await start("cdjview_layout = double\ncdjview_look = classic\n", true), a = shot(engine);
  engine.step(400); assert.ok(differ(a, shot(engine)) > 300, "it moves");
  press(engine, KEY.KNOB); engine.step(300); turn(engine, 1); engine.step(600); assert.match(logged(engine).filter((line) => line.startsWith("CDJVIEW_SET")).at(-1) ?? "", /single/);
  const c = shot(engine); assert.ok(count(c, [0, 0, 800, 456], light) > 4000, "CLASSIC there too");
});

test("turning says that there is no waveform, and keeps the zoom for later", { skip }, async () => {
  const engine = await start("cdjview_layout = double\ncdjview_look = classic\n"), a = shot(engine);
  turn(engine, 2); engine.step(200); const b = shot(engine); assert.ok(differ(a, b, [0, 456, 800, 24]) + differ(a, b, [0, 0, 800, 456]) > 100, "it says so");
  assert.equal(logged(engine).filter((line) => /^CDJVIEW_ZOOM/.test(line)).length, 0); engine.step(4000); assert.equal(differ(a, shot(engine)), 0, "and the message goes");
});

test("VERTICAL: the phase meter stands between the two waveforms, and nothing of it is at the top", { skip }, async () => {
  for (const look of ["waveforms", "classic"]) for (const meter of ["slide", "step"]) {
    const lines = `cdjview_layout = vertical\ncdjview_look = ${look}\n`, on = shot(await start(`${lines}cdjview_meter = ${meter}\n`)), off = shot(await start(`${lines}cdjview_meter = off\n`));
    assert.ok(differ(on, off, [386, 46, 28, 340]) > 1500, `${look}, ${meter}: in the middle`);
    if (look === "waveforms") assert.ok(count(on, [100, 46, 280, 12], coloured) > 0, "the waveform goes up to the top");
  }
});

test("with the FX page open both decks above it have their waveforms, as with Deck look WAVEFORMS, and all of their rows", { skip }, async () => {
  const above = async (look) => { const engine = await start(`fx_page = on\nfx_page_size = with decks\ncdjview_layout = double\ncdjview_look = ${look}\n`); withShift(engine, () => press(engine, KEY.COLOR_ECHO, 1)); engine.step(1500); return shot(engine).slice(0, 289 * 800); };
  const waves = await above("waveforms"), classic = await above("classic");
  assert.ok(count(waves, [0, 0, 800, 289], coloured) > 4000, "waveforms above the page"); assert.equal(waves.filter((pixel, i) => pixel !== classic[i]).length, 0, "the same picture");
});
