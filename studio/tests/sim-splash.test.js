/* The power-on picture (source/src/mods/splash): explode = the screen comes apart into points, they are the name, and that into what comes next;
 * transform = it folds into a waveform instead; page turn = a beam of light crosses it; load = out of the dark, no picture of the screen is needed; simple = the small card, instant = none. It begins and ends without a jump, and what a hand does comes first. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, press, shift, openMenu, menuRow, logged, RELEASE, SHIPPED as FILE, KEY, OP } from "./fixtures/sim.mjs";
const SHIPPED = FILE.replace(/^rescue_stock = .*$/m, "rescue_stock = off");
           /* with all mods off, songs in memory have a small sign on the stock screen: sim-keep.test.js */

const N = 800 * 480;
const same = (a, b) => a.length === b.length && a.every((value, i) => value === b[i]);
const bright = (px) => { let sum = 0; for (const c of px) sum += (c >> 11) * 2 + (c >> 5 & 63) * 2 + (c & 31); return sum / px.length / 219 * 100; };      /* 0 to 100 */
/** The player's own screen under all this, made up: two waveforms and a few boxes. */
const STOCK = Uint16Array.from({ length: N }, (_, i) => {
  const x = i % 800, y = Math.floor(i / 800);
  if (y > 40 && y < 300) return Math.abs(y - 170) < 20 + (x * 37 % 90) ? 0x3d9f : 0;
  return (x >> 5) % 5 === 0 && y % 40 < 14 ? 0xc618 : 0;
});
const start = async (config, reset = {}) => {
  const engine = await boot("", { config, asIs: true, ...reset });
  engine.menu.stockPicture = (out) => out.set(STOCK);
  return engine;
};
const over = (engine) => engine.screenState().overlay;
const film = (engine) => (engine.menu.film ? over(engine) : null);
/** What the eye gets: the overlay over the player's own screen. */
const seen = (engine) => {
  const o = over(engine);
  if (!o) return STOCK;
  if (o.w !== 800 || o.h !== 480) return null;
  if (o.alpha === 255) return o.pixels;
  return o.pixels.map((c, i) => { const s = STOCK[i], m = (a, b) => (a * o.alpha + b * (255 - o.alpha)) / 255 | 0; return m(c >> 11, s >> 11) << 11 | m(c >> 5 & 63, s >> 5 & 63) << 5 | m(c & 31, s & 31); });
};
const begin = (engine, most = 60) => { for (let i = 0; i < most && !film(engine); i += 1) engine.step(20); assert.ok(film(engine), "the start picture comes"); };
const views = { "cdj view": "CDJ View", "vj view": "VJ View", player: "the stock screen" };

for (const kind of ["explode", "transform", "page turn", "load"]) for (const [view, name] of Object.entries(views)) test(`${kind}, to ${name}: no jump at either end, no flash, no black`, async () => {
  const engine = await start(SHIPPED.replace(/^view = .*$/m, `view = ${view}`).replace(/^splash = .*$/m, `splash = ${kind}`));
  let last = STOCK, most = 0, step = 0, pictures = 0;
  begin(engine); assert.ok(same(seen(engine), STOCK), "its first picture is what the screen shows");
  const light = Math.max(bright(STOCK), 22);
  for (let i = 0; i < 300 && film(engine); i += 1) {
    const now = seen(engine); most = Math.max(most, bright(now)); if (!same(now, last)) pictures += 1;
    let far = 0; for (let k = 0; k < N; k += 7) far += Math.abs((now[k] >> 5 & 63) - (last[k] >> 5 & 63)); step = Math.max(step, far / (N / 7) / 63 * 100);
    last = Uint16Array.from(now); engine.step(17);
  }
  assert.ok(pictures > 60, `${pictures} pictures`);
  assert.ok(most < light * 1.5, `the brightest is ${most.toFixed(1)}, the screen before ${bright(STOCK).toFixed(1)}`);
  assert.ok(step < 25, `the most that changed from one look to the next: ${step.toFixed(1)}`);
  const after = seen(engine); let far = 0; for (let k = 0; k < N; k += 1) far += Math.abs((after[k] >> 5 & 63) - (last[k] >> 5 & 63)) > 6;
  assert.ok(far < N * 0.06, `${far} dots differ between its last picture and what comes: only what moves`);
  if (view === "player") assert.ok(!over(engine), "nothing of ours stays over it");
  else assert.equal(over(engine)?.w, 800, `${name} is there without a gap`);
  engine.step(100);
  assert.ok(logged(engine).some((line) => /^SPLASH shown \d+x\d+ at \d+,\d+: ExtendRR v[\d.]+[a-z]?, \d+ modules loaded, \d+ refused/.test(line)));
  assert.ok(logged(engine).some((line) => /^SPLASH hidden after \d+ ms \(it is over\)/.test(line)));
  assert.equal(logged(engine).filter((line) => /^MENU_FB1 set 800x480/.test(line)).length, 1, "the screen gets one mode, once");
});

test("buttons end the picture, jogs, knobs and faders leave it running", async () => {
  for (const [what, act, did] of [
    ["PLAY", (e) => { e.player("play", 0); e.step(20); }, (e, was) => e.decks[0].playing !== was],
    ["jog", (e) => { e.key(KEY.JOG_TOUCH, 1, OP.DOWN); e.key(KEY.JOG, 1, OP.TURN, 10); e.step(20); e.key(KEY.JOG_TOUCH, 1, OP.UP); }],
    ["a turn", (e) => { e.key(KEY.KNOB, 0, OP.TURN, 1); e.step(20); }],
    ["LEVEL/DEPTH", (e) => { e.key(KEY.LEVEL_DEPTH ?? 0x448e, 0, OP.ABSOLUTE, 100); e.step(5); assert.ok(film(e), "where it stands is no move"); e.key(KEY.LEVEL_DEPTH ?? 0x448e, 0, OP.ABSOLUTE, 600); e.step(20); }],
  ]) {
    const engine = await start(SHIPPED); begin(engine); engine.step(900); assert.ok(film(engine), what);
    const was = engine.decks[0].playing; act(engine);
    if (did) assert.ok(did(engine, was), `${what} did what it does`);
    if (!did) {
      assert.ok(film(engine), `${what} leaves it running`);
      engine.step(6000);
    }
    assert.ok(!film(engine), `${what} ends it`); assert.equal(over(engine)?.w, 800, "and CDJ View is there");
    engine.step(4000); assert.ok(!film(engine), "it does not come back");
  }
});

test("both SHIFT held: off at once, no picture for it", async () => {
  const engine = await start(SHIPPED); begin(engine); engine.step(600);
  shift(engine, true, 1); shift(engine, true, 2); engine.step(40); assert.ok(!film(engine), "the first of them has ended it");
  for (let i = 0; i < 30; i += 1) { engine.step(20); assert.ok(!film(engine)); }
  shift(engine, false, 1); shift(engine, false, 2);
  for (let i = 0; i < 230; i += 1) { engine.step(20); assert.ok(!film(engine)); }
  assert.ok(!over(engine), "the stock screen"); assert.ok(!logged(engine).some((line) => /All mods/.test(line) && /^SPLASH/.test(line)));
});

test("simple is the small card, in the look of the menu; instant is nothing; on and off of an older file", async () => {
  const card = async (lines) => { const e = await start(`${SHIPPED.replace(/^(splash|menu_style|view) = .*$/gm, "")}\nview = player\n${lines}`); let got = null; for (let i = 0; i < 60; i += 1) { e.step(20); assert.ok(!film(e)); if (over(e)?.name === "splash" && over(e).alpha === 255) got ??= over(e); } return got; };
  const ours = await card("splash = simple\n"), original = await card("splash = simple\nmenu_style = original\n");
  assert.deepEqual([ours.w, ours.h], [400, 208]); assert.deepEqual([original.w, original.h], [384, 172], "the Original one is as it was");
  for (const word of ["instant", "off", "no", "0"]) assert.ok(!(await card(`splash = ${word}\n`)), word);
  for (const word of ["explode", "", "transform", "professional", "on", "yes", "load", "page turn", "page_turn"]) {      /* no line is the delivered one */
    const e = await start(`${SHIPPED.replace(/^splash = .*$/m, "")}\n${word && `splash = ${word}`}\n`); for (const deck of e.decks) deck.playing = false; begin(e);
    assert.ok(logged(e).some((line) => /^SPLASH_FILM begins: ([\w ]+), the name after/.exec(line)?.[1] === (word === "explode" || !word ? "explode" : word === "load" ? word : word.startsWith("page") ? "page turn" : "transform")), word);
  }
  assert.match(SHIPPED, /^splash = explode$/m, "the settings file says so too"); assert.match(SHIPPED, /^menu_style = professional$/m);
});

test("while a song plays: full, simple or none, and the name arrives on its beat", async () => {
  const at = async (word) => { const e = await start(`${SHIPPED}\nsplash_playing = ${word}\n`); assert.ok(e.decks[0].playing || e.decks[1].playing); let what = ""; for (let i = 0; i < 60; i += 1) { e.step(20); what ||= film(e) ? "film" : over(e)?.name === "splash" ? "card" : ""; } return [what, e]; };
  const [full, engine] = await at("full"); assert.equal(full, "film"); assert.ok(logged(engine).some((line) => /^SPLASH_FILM begins: .* a beat every ms: \d+/.test(line)));
  assert.equal((await at("simple"))[0], "card"); assert.equal((await at("none"))[0], "");
  assert.match(FILE, /^splash_playing = full$/m, "as shipped: the whole picture when the stick goes in, also in a set"); const shipped = await start(FILE); begin(shipped);
});

test("the length: short, normal, long", async () => {
  const took = async (word) => { const e = await start(`${SHIPPED}\nsplash_length = ${word}\n`); for (const deck of e.decks) deck.playing = false; begin(e); let ms = 0; while (film(e) && ms < 9000) { e.step(20); ms += 20; } return ms; };
  const [short, normal, long] = [await took("short"), await took("normal"), await took("long")];
  assert.ok(short > 2500 && short < 3300 && normal > 3600 && normal < 4400 && long > 4600 && long < 5060, `${short}, ${normal}, ${long}`);
});

test("All mods in the menu: off and on again, each with a shorter one, and the switch itself comes first", async () => {
  const engine = await start(SHIPPED.replace("splash = explode", "splash = explode\nmenu_rows = on")); begin(engine); engine.step(5000);
  const flip = (open) => {
    open(engine); engine.step(200); assert.ok(menuRow(engine, "All mods")); engine.step(100);
    const menu = Uint16Array.from(seen(engine)); engine.key(KEY.KNOB, 0, OP.DOWN); engine.step(16); assert.ok(film(engine)); assert.ok(same(film(engine).pixels, menu), "it begins with the menu, as it is on the screen"); engine.key(KEY.KNOB, 0, OP.UP);
  };
  const run = () => { let ms = 0; engine.step(300); assert.ok(!engine.snapshot().menu.open); for (; film(engine) && ms < 5000; ms += 20) engine.step(20); return ms; };
  flip((e) => press(e, KEY.MENU)); engine.step(17); assert.ok(logged(engine).some((line) => /^MENU_SET All mods -> OFF rc=0/.test(line)), "switched, before any picture that moves"); begin(engine, 5);
  const off = run(); assert.ok(off > 800 && off < 1700, `${off} ms`); assert.ok(!over(engine), "the stock screen");
  engine.step(500); flip(openMenu); begin(engine, 5); const on = run(); assert.ok(on > 1500 && on < 3000, `${on} ms`); assert.equal(over(engine)?.w, 800, "CDJ View is back");
});

test("Info, PUSH: once more, also with instant", async () => {
  const engine = await start(SHIPPED.replace("splash = explode", "splash = instant")); engine.step(2500);
  press(engine, KEY.MENU); engine.step(200);
  assert.ok(menuRow(engine, "Info")); press(engine, KEY.KNOB); engine.step(100); press(engine, KEY.KNOB); begin(engine, 40);
});

test("load: a waveform of its own at power-on; once more from Info it is the song's that plays", async () => {
  const lines = (e) => logged(e).filter((line) => /^SPLASH_FILM \d+ pictures/.test(line));
  const e = await start(SHIPPED.replace("splash = explode", "splash = load")); begin(e); e.step(880); const own = Uint16Array.from(film(e).pixels); assert.ok(bright(own) > 0.5, "there is one"); e.step(5000);
  assert.match(lines(e)[0], /, its own waveform$/);
  press(e, KEY.MENU); e.step(200); assert.ok(menuRow(e, "Info")); press(e, KEY.KNOB); e.step(100); press(e, KEY.KNOB); begin(e, 40); e.step(880);
  assert.ok(!same(film(e).pixels, own)); e.step(5000); assert.match(lines(e)[1], /, the song's waveform$/);
});

test("load over a view of ours: that goes dark first, step by step, and the player's own screen is never seen", async () => {
  const engine = await start(SHIPPED.replace("splash = explode", "splash = load")); begin(engine); engine.step(5000);
  press(engine, KEY.MENU); engine.step(200); assert.ok(menuRow(engine, "Info")); press(engine, KEY.KNOB); engine.step(100); press(engine, KEY.KNOB);
  let last = 0; for (let i = 0; i < 40 && !film(engine); i += 1) { engine.step(8); last = over(engine)?.w === 800 ? bright(over(engine).pixels) : last; }
  assert.ok(film(engine)); let steps = 0, most = 0;
  for (let i = 0; i < 40; i += 1) { assert.equal(over(engine).alpha, 255); const now = bright(film(engine).pixels); if (now < last - 0.1) steps += 1; most = Math.max(most, last - now); last = now; engine.step(8); }
  assert.ok(steps >= 5, `${steps} steps`); assert.ok(last < 3, `dark: ${last}`);
});

test("no plane, no memory or no picture of the screen: the small card, or straight to the view", async () => {
  const engine = await start(SHIPPED); let card = false; engine.menu.stockPicture = () => false;
  for (let i = 0; i < 300; i += 1) { engine.step(20); assert.ok(!film(engine)); card ||= over(engine)?.name === "splash"; }
  assert.ok(card, "the small card in its place"); assert.equal(over(engine)?.w, 800, "then CDJ View");
  assert.ok(logged(engine).some((line) => /^SPLASH_FILM not shown: no picture of the screen\. The small card/.test(line)));
});

test("both SHIFT: mods off says so in a box at once, mods on again has the short picture; splash_shift = off, instant and simple: the box", async () => {
  const hold = (e) => { e.key(KEY.SHIFT, 1, OP.DOWN); e.key(KEY.SHIFT, 2, OP.DOWN); e.step(760); }, go = (e) => { e.key(KEY.SHIFT, 2, OP.UP); e.key(KEY.SHIFT, 1, OP.UP); };
  const box = (e) => over(e)?.w >= 460 && over(e).w <= 464 && over(e).h === 78;
  const throwTwice = async (config) => { const e = await start(config); e.step(9000); hold(e); assert.ok(!film(e), "OFF: no film"); assert.ok(box(e), "the box"); go(e); e.step(5200); assert.equal(over(e), null, "the stock player"); hold(e); return e; };
  const e = await throwTwice(SHIPPED); assert.ok(film(e), "ON: the film, while they are still held"); e.key(KEY.SHIFT, 1, OP.DOWN); e.step(100); assert.ok(film(e), "the player says SHIFT again: no touch");
  go(e); e.step(300); assert.ok(film(e), "nor is letting go"); e.step(5000); assert.ok(!film(e)); assert.equal(over(e)?.w, 800, "CDJ View is back"); assert.ok(logged(e).some((l) => /^SPLASH shown with All mods ON$/.test(l)));
  const t = await throwTwice(SHIPPED); go(t); t.step(200); assert.ok(film(t)); press(t, KEY.PLAY, 1); t.step(200); assert.ok(!film(t), "a button ends it and does its job");
  const again = await throwTwice(SHIPPED); go(again); again.step(200); assert.ok(film(again)); hold(again); assert.ok(!film(again), "both SHIFT during it: off again"); assert.ok(box(again));
  for (const other of [`${SHIPPED}\nsplash_shift = off\n`, SHIPPED.replace("splash = explode", "splash = instant"), SHIPPED.replace("splash = explode", "splash = simple")]) { const b = await throwTwice(other); assert.ok(!film(b), "no film"); go(b); b.step(900); assert.ok(over(b), "our view is back"); }
});
