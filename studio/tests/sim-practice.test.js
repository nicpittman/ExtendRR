/* Beatmatching practice (src/mods/practice) through the production C, on Studio's player: a whole round, that the BPM and
 * tempo numbers go away and come back, on the player's own screen and in CDJ View, and what the screen says meanwhile.
 * Skipped without the module. */
import test from "node:test";
import assert from "node:assert/strict";
import { createHash } from "node:crypto";
import { boot, hasModule, logged, press, shift, turn, menuRow, openMenu, KEY, RELEASE } from "./fixtures/sim.mjs";

const skip = hasModule("practice") ? false : "this version of ExtendRR has no practice module";
const start = async (lines) => {
  const keys = `practice|splash|${lines.split("\n").map((line) => line.split(" = ")[0]).filter(Boolean).join("|")}`;
  const engine = await boot("", { config: `${RELEASE.replace(new RegExp(`^(${keys}) = .*$`, "gm"), "")}\nsplash = off\n${lines}` });
  engine.step(1500);
  for (const deck of engine.decks) { deck.playing = false; deck.sync = false; deck.loop = null; }
  engine.step(200);
  return engine;
};
const exit = (engine) => { shift(engine, true, 1); press(engine, KEY.BACK); shift(engine, false, 1); engine.step(200); };
const has = (engine, pattern) => logged(engine).some((line) => pattern.test(line));
/** Deck 2 exactly on a beat of deck 1, with deck 1's tempo. */
const match = (engine) => {
  const [a, b] = engine.decks;
  b.tempo = (engine.snapshot().decks[0].bpm / b.track.bpm - 1) * 100 / [6, 10, 16, 100][b.range];
  const beat = (a.positionMs - a.analysis.firstBeatMs) / a.analysis.beatMs;
  b.positionMs = b.analysis.firstBeatMs + (8 + beat - Math.floor(beat)) * b.analysis.beatMs;
};

test("off: no session, and every number shows", { skip }, async () => {
  const engine = await start("practice = off\n");
  assert.ok(!has(engine, /^PRACTICE on/));
  assert.equal(engine.screenState().numbersOff, 0);
});

test("a round: the numbers go, matched by ear it locks, the score comes, the numbers are back", { skip }, async () => {
  const engine = await start("practice = 1\n");
  const [a, b] = engine.decks;
  a.playing = true; b.range = 1; b.tempo = 0.9;
  assert.ok(has(engine, /^PRACTICE on, level 1/));
  engine.step(3000);
  assert.equal(engine.screenState().numbersOff, 31, "both BPM, both tempo and the Beat FX BPM are blank");
  b.playing = true;                                                     /* 9 % off: a round starts at least 0.5 % apart */
  engine.step(1500);
  assert.ok(has(engine, /^PRACTICE round: level 1, deck 2 against deck 1/));
  match(engine);
  engine.step(20000);
  assert.ok(has(engine, /^PRACTICE done: level 1, \d+ points/), logged(engine).filter((line) => /PRACTICE/.test(line)).join("\n"));
  assert.equal(engine.screenState().numbersOff, 0);
  openMenu(engine); engine.step(300);
  assert.ok(engine.snapshot().menu.open && !has(engine, /^PRACTICE off after/), "SHIFT + MENU is the menu, as everywhere; it goes on");
  openMenu(engine); engine.step(300); exit(engine);
  assert.ok(has(engine, /^PRACTICE off after/) && has(engine, /^SETTING practice = off/), "SHIFT + BACK ends it, and the menu says so");
});

/* On the PLAY screen: a line between the waveforms, a cover over both, the result in a small box. */
const box = (engine) => { const o = engine.screenState().overlay; return o && `${o.w} x ${o.h} at ${o.x},${o.y}`; };
const LINE = "536 x 18 at 132,142", COVER = "536 x 268 at 132,18", RESULT = "512 x 104 at 146,168";
const picture = (engine) => createHash("sha256").update(engine.screenState().overlay.pixels).digest("hex");
const choose = (engine, level) => {
  openMenu(engine); assert.ok(menuRow(engine, "Beatmatching")); press(engine, KEY.KNOB);      /* on what counts now: OFF, and a push alone starts nothing */
  assert.equal(engine.snapshot().menu.choice, 0);
  for (let i = 0; i < level; i += 1) { turn(engine, 1); engine.step(60); }
  press(engine, KEY.KNOB); engine.step(300);
};

for (const style of ["original", "professional"]) {
  test(`${style} menu: a level chosen closes the menu and starts it`, { skip }, async () => {
    const engine = await start(`practice = off\nmenu_style = ${style}\n`);
    openMenu(engine); menuRow(engine, "Beatmatching"); press(engine, KEY.KNOB); press(engine, KEY.KNOB); engine.step(600);
    assert.ok(!has(engine, /^PRACTICE on/) && engine.snapshot().menu.open, "two pushes take OFF again"); press(engine, KEY.MENU); engine.step(500);
    choose(engine, 3);
    assert.ok(!engine.snapshot().menu.open, "it needs the screen"); engine.step(400);
    assert.ok(has(engine, /^PRACTICE on, level 3/));
    assert.equal(box(engine), LINE);
    exit(engine); engine.step(2500);
    assert.ok(has(engine, /^PRACTICE off after/));
    assert.equal(box(engine), null, "nothing of it stays on the screen");
    choose(engine, 3); engine.step(400);
    assert.equal(logged(engine).filter((line) => /^PRACTICE on, level 3/.test(line)).length, 2);
  });
}

test("level 1 leaves the waveforms on the screen, level 2 covers them; the result is a small box until BACK or PUSH, then the line", { skip }, async () => {
  for (const level of [1, 2]) {
    const engine = await start(`practice = ${level}\n`);
    const [a, b] = engine.decks;
    a.playing = true; b.range = 1; b.tempo = 0.9;
    engine.step(600);
    assert.equal(box(engine), LINE, "setting up: the waveforms are there to find the CUE point");
    b.playing = true; engine.step(1500);
    assert.equal(box(engine), level === 1 ? LINE : COVER);
    match(engine);
    for (let i = 0; i < 48 && !has(engine, /^PRACTICE done/); i += 1) engine.step(500);
    assert.ok(has(engine, new RegExp(`^PRACTICE done: level ${level}`)));
    engine.step(300); assert.equal(box(engine), RESULT);
    engine.step(60000); assert.equal(box(engine), RESULT, "it does not go by itself");
    const key = level === 1 ? KEY.BACK : KEY.KNOB; press(engine, key); engine.step(300);
    assert.equal(box(engine), LINE, "and the line keeps the points"); assert.equal(engine.menu.stockScreen(), "play", "the player got nothing of it"); assert.equal(engine.snapshot().menu.open, false);
    assert.ok(!has(engine, /^PRACTICE off after/) && !has(engine, /^BRW_OPEN/), "one key, one thing"); engine.step(3000); assert.equal(box(engine), LINE, "it stays away");
  }
});

test("from level 3 the screen does not give away that the beats are together", { skip }, async () => {
  const seen = [];
  for (const matched of [false, true]) {
    const engine = await start("practice = 3\n");
    const [a, b] = engine.decks;
    a.playing = true; b.range = 1; b.tempo = 0.9;
    engine.step(600);
    b.playing = true; engine.step(500);
    if (matched) match(engine);
    engine.step(9000);
    seen.push(picture(engine));
  }
  assert.equal(seen[0], seen[1]);
});

const noView = skip || (hasModule("cdjview") ? false : "no CDJ View");
const VIEW = "800 x 480 at 0,0";
const pixels = (engine, x0, y0, x1, y1, match) => { const o = engine.screenState().overlay; let n = 0;
  for (let y = y0; y < y1; y += 1) for (let x = x0; x < x1; x += 1) if (match(o.pixels[y * o.w + x])) n += 1; return n; };
const amber = (engine) => pixels(engine, 4, 459, 140, 480, (v) => v === ((255 >> 3) << 11 | (190 >> 2) << 5));      /* BEATMATCHING */

for (const layout of ["stacked", "double", "single", "vertical"]) {
  test(`CDJ View ${layout}: it stays, its last line is practice's, tempo and from level 2 the waveforms are hidden`, { skip: noView }, async () => {
    const lit = (engine) => { const o = engine.screenState().overlay, h = layout === "stacked" ? [130, 226] : [80, 270], left = layout === "vertical" ? 140 : 60; let n = 0;
      for (let y = h[0]; y < h[1]; y += 1) for (let x = left; x < 380; x += 1) { const v = o.pixels[y * o.w + x]; if ((v & 31) > 20 && (v >> 11) < 12) n += 1; } return n; };
    for (const level of [1, 2]) {
      const engine = await start(`practice = ${level}\nview = cdj view\ncdjview_layout = ${layout}\n`);
      const [a, b] = engine.decks;
      a.playing = true; b.range = 1; b.tempo = 0.9; engine.step(4000);
      assert.equal(box(engine), VIEW, "CDJ View is still up");
      assert.ok(amber(engine) > 100, "BEATMATCHING in the last line");
      const before = lit(engine); assert.ok(before > 500, `the waveform is there before the round (${before})`);
      b.playing = true; engine.step(3000);
      assert.ok(has(engine, new RegExp(`^PRACTICE round: level ${level}`)));
      if (level === 1) assert.ok(lit(engine) > 500, "level 1: the waveform stays"); else assert.equal(lit(engine), 0, "level 2: no waveform");
      match(engine); for (let i = 0; i < 48 && !has(engine, /^PRACTICE done/); i += 1) engine.step(500);
      engine.step(400); assert.ok(lit(engine) > 500, "after the round it is back"); assert.equal(box(engine), VIEW);
      engine.step(12500); exit(engine); engine.step(1800);
      assert.ok(has(engine, /^PRACTICE off after/) && box(engine) === VIEW && amber(engine) === 0, "SHIFT + BACK ends practice, CDJ View stays");
      exit(engine); engine.step(600); assert.notEqual(box(engine), VIEW, "the next one leaves it");
    }
  });
}

test("CDJ View does not give a round away: from level 3 it looks the same, together or not", { skip: noView }, async () => {
  const seen = [];
  for (const tempo of [0.9, 0.4]) {                                     /* deck 2 at two tempos: nothing may tell which */
    const engine = await start("practice = 3\nview = cdj view\ncdjview_layout = stacked\n");
    const [a, b] = engine.decks;
    a.playing = true; b.range = 1; b.tempo = tempo; engine.step(600);
    b.playing = true; engine.step(6000);
    assert.ok(box(engine) === VIEW && has(engine, /^PRACTICE round: level 3/));
    const o = engine.screenState().overlay, keep = [];
    for (let y = 236; y < 396; y += 1) for (let x = 484; x < 800; x += 1) keep.push(o.pixels[y * o.w + x]);      /* deck 2: tempo, BPM, waveform */
    for (let y = 460; y < 480; y += 1) for (let x = 0; x < 800; x += 1) keep.push(o.pixels[y * o.w + x]);
    seen.push(createHash("sha256").update(Uint16Array.from(keep)).digest("hex"));
  }
  assert.equal(seen[0], seen[1]);
});

test("the knob is the level over CDJ View too, not the zoom", { skip: noView }, async () => {
  const engine = await start("practice = 1\nview = cdj view\n");
  engine.step(600); turn(engine, 1); engine.step(400);
  assert.ok(has(engine, /^SETTING practice = 2/) && !has(engine, /^SETTING cdjview_zoom/));
  exit(engine); engine.step(2000); turn(engine, 1); engine.step(400);
  assert.ok(has(engine, /^SETTING cdjview_zoom/), "after it the knob is the view's again");
});

test("the knob changes the level in a session; a round keeps its own and the next one has it", { skip }, async () => {
  const engine = await start("practice = 1\n");
  const [a, b] = engine.decks;
  a.playing = true; b.range = 1; b.tempo = 0.9;
  engine.step(1000);
  turn(engine, 1); engine.step(200); turn(engine, 1); engine.step(400);
  assert.ok(has(engine, /^SETTING practice = 3/));
  b.playing = true; engine.step(1500);
  assert.ok(has(engine, /^PRACTICE round: level 3/));
  turn(engine, -1); engine.step(400);
  assert.ok(has(engine, /^SETTING practice = 2/) && !has(engine, /^PRACTICE void/), "the round goes on");
  a.playing = b.playing = false; engine.step(7000);                       /* both stopped: the round is over after 2 s */
  a.playing = true; engine.step(1000);
  b.positionMs += 5000; b.playing = true; engine.step(1500);
  assert.ok(has(engine, /^PRACTICE round: level 2/), logged(engine).filter((line) => /PRACTICE/.test(line)).join("\n"));
  for (let i = 0; i < 9; i += 1) { turn(engine, 1); engine.step(100); }
  assert.equal(logged(engine).filter((line) => line.startsWith("SETTING practice = ")).at(-1).split(" ")[3], "5", "it stops at 5");
  exit(engine); engine.step(500);
  const settings = () => logged(engine).filter((line) => line.startsWith("SETTING practice")).length, before = settings();
  turn(engine, -1); engine.step(300);
  assert.equal(settings(), before, "after the session the knob is the player's");
  assert.ok(has(engine, /^PRACTICE off after/) && logged(engine).filter((line) => /^PRACTICE on/.test(line)).length === 1, "and it does not start again");
});

test("SYNC does nothing while it runs and the line has a word for it; what is on can still be switched off", { skip }, async () => {
  const engine = await start("practice = 2\n"), [, b] = engine.decks;
  engine.step(3000); const before = picture(engine);
  engine.player("sync", 1); engine.step(300);
  assert.equal(b.sync, false); const joke = picture(engine); assert.notEqual(joke, before, "NICE TRY");
  assert.ok(has(engine, /^PRACTICE SYNC on deck 2: kept from the player/));
  engine.step(3000); assert.notEqual(picture(engine), joke, "only for a moment");
  b.sync = true; engine.step(300); engine.player("sync", 1); engine.step(100); assert.equal(b.sync, false, "it was on: off it goes");
  exit(engine); engine.step(500); engine.player("sync", 1); assert.equal(b.sync, true, "no session: the player's again");
});

test("over VJ View: the picture goes on, the line is at its foot, and from level 2 on the strip goes while a round runs", { skip }, async () => {
  const engine = await start("practice = 2\nview = vj view\nvj_picture = tunnel\n"), [a, b] = engine.decks;
  const pixels = () => engine.screenState().overlay.pixels, rows = (p, q, y0, y1) => { let n = 0; for (let i = y0 * 800; i < y1 * 800; i += 1) n += p[i] !== q[i]; return n; };
  const dark = (y0, y1) => { const p = pixels(); let n = 0; for (let y = y0; y < y1; y += 1) for (let x = 4; x < 796; x += 1) n += p[y * 800 + x] === 0; return n; };
  a.playing = true; engine.step(3000);
  assert.equal(engine.screenState().overlay.w, 800, "VJ View is up"); assert.ok(has(engine, /^CDJVIEW_SHOWN visualiser/));
  assert.ok(dark(459, 480) > 12000, "the last line is Beatmatching's");
  const one = Uint16Array.from(pixels()); engine.step(300); assert.ok(rows(one, pixels(), 60, 400) > 20000, "the picture moves");
  const ahead = () => { const p = pixels(); let n = 0; for (let y = 420; y < 456; y += 1) n += p[y * 800 + 234] === 0xffff; return n; };      /* the strip's playhead */
  assert.ok(ahead() > 20, "both tracks along the bottom"); b.range = 1; b.tempo = 0.9; b.playing = true; engine.step(2500);
  assert.ok(has(engine, /^PRACTICE round: level 2/)); assert.ok(ahead() < 8, "by ear: they are gone");
  exit(engine); engine.step(3500); assert.ok(ahead() > 20 && engine.screenState().overlay.w === 800, "off: they are back, and so is the whole picture");
});
