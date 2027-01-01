/* The visualiser (src/mods/visual) in Studio: from both menus, on the real tracks of the demo stick,
 * and that it makes way. What a scene looks like is source/tests/visual_test.c's job. Skipped without the module. */
import test from "node:test";
import assert from "node:assert/strict";
import { createHash } from "node:crypto";
import { boot, hasModule, press, openMenu, turn, menuRow, withShift, shift, logged, KEY, RELEASE } from "./fixtures/sim.mjs";

const skip = hasModule("visualiser") ? false : "this version of ExtendRR has no visualiser";
const start = async (lines = "") => { const engine = await boot("", { config: `${RELEASE.replace("splash = explode", "splash = off")}\n${lines}` }); engine.step(1500); return engine; };
const view = (engine) => engine.screenState().overlay;
const hash = (engine) => createHash("sha256").update(view(engine).pixels).digest("hex");
const settings = (engine, key) => logged(engine).filter((line) => line.startsWith(`SETTING ${key} = `)).map((line) => line.split(" = ")[1].replace(/ \(.*/, ""));
const exit = (engine) => { withShift(engine, () => press(engine, KEY.BACK)); engine.step(700); };
const full = (engine) => { const now = view(engine); return Boolean(now) && now.w === 800 && now.h === 480; };

for (const style of ["original", "professional"]) {
  test(`${style} menu: Screen switches it on, Style goes through the scenes`, { skip }, async () => {
    const engine = await start(`menu_style = ${style}\ninstant_settings = on\n`);
    openMenu(engine);
    assert.ok(menuRow(engine, "Screen"));
    press(engine, KEY.KNOB); engine.step(100); turn(engine, 1); turn(engine, 1); press(engine, KEY.KNOB); engine.step(600);
    assert.equal(settings(engine, "view").at(-1), "vj view");
    assert.ok(full(engine) && logged(engine).includes("VISUALISER aurora"), "no picture chosen yet: AURORA");
    assert.ok(!engine.snapshot().menu.open, "the menu is gone by itself"); openMenu(engine); engine.step(100);
    assert.ok(menuRow(engine, "Style")); press(engine, KEY.KNOB); engine.step(100); turn(engine, 1);
    for (const scene of ["lasers", "party", "pulsar", "kaleido", "tunnel", "terrain", "swarm", "ring", "wormhole", "vortex", "prism", "nebula", "ripple", "hyper", "hive", "julia", "crystal"]) {
      press(engine, scene === "lasers" ? KEY.KNOB : KEY.BEAT_RIGHT); engine.step(600); assert.ok(!engine.snapshot().menu.open, "taken: the menu is gone, and each BEAT > is the next picture");
      assert.ok(logged(engine).includes(`VISUALISER ${scene}`), `${scene}\n${logged(engine).filter((line) => /VISUAL|SETTING/.test(line)).join("\n")}`);
    }
    assert.ok(full(engine));
  });
}

test("it moves with the music, makes way for BROWSE and comes back; stopped decks leave the night sky", { skip }, async () => {
  const engine = await start("visualiser = auto\n");
  for (const deck of engine.decks) deck.playing = true;
  engine.step(500);
  assert.ok(full(engine));
  const seen = new Set();
  for (let i = 0; i < 20; i += 1) { engine.step(100); seen.add(hash(engine)); }
  assert.ok(seen.size >= 18, `${seen.size} different pictures in 2 s`);
  press(engine, KEY.BROWSE); engine.step(400);
  assert.ok(!full(engine), "the player's browse list is up");
  press(engine, KEY.BROWSE); engine.step(600);
  assert.ok(full(engine), "back by itself");
  for (const deck of engine.decks) deck.playing = false;
  engine.step(4000);
  assert.ok(full(engine));
});

test("the knob changes the picture while it shows, and only then", { skip }, async () => {
  const engine = await start("visualiser = terrain\n");
  assert.ok(full(engine));
  const chosen = () => settings(engine, "vj_picture");
  for (let i = 0; i < 19; i += 1) { turn(engine, 1); engine.step(600); }
  assert.deepEqual(chosen(), ["terrain", "swarm", "ring", "wormhole", "vortex", "prism", "nebula", "ripple", "hyper", "hive", "julia", "crystal", "auto", "aurora", "lasers", "party", "pulsar", "kaleido", "tunnel", "terrain"]);
  turn(engine, -1); engine.step(600);
  assert.equal(chosen().at(-1), "tunnel", "and back");
  openMenu(engine); turn(engine, 1); engine.step(600);
  assert.equal(chosen().length, 21, "the knob is the menu's while that is open");
});

test("LIZARD: only once it is switched on in Fun does the knob find it, after AURORA; an older file with a picture that is gone shows AURORA", { skip }, async () => {
  const chosen = (engine) => settings(engine, "vj_picture").at(-1), next = (engine, by) => { turn(engine, by); engine.step(600); return chosen(engine); };
  const engine = await start("visualiser = aurora\n"); assert.equal(next(engine, 1), "lasers", "as shipped"); assert.equal(next(engine, -1), "aurora");
  openMenu(engine); assert.ok(menuRow(engine, "Lizard", "fun")); assert.equal(engine.snapshot().menu.value, "OFF"); press(engine, KEY.KNOB); engine.step(300); assert.equal(engine.snapshot().menu.value, "ON");
  openMenu(engine); engine.step(600); assert.equal(next(engine, 1), "lizard"); assert.ok(logged(engine).includes("VISUALISER lizard") && full(engine)); assert.equal(next(engine, 1), "lasers"); assert.equal(next(engine, -1), "lizard");
  openMenu(engine); assert.ok(menuRow(engine, "Lizard", "fun")); press(engine, KEY.KNOB); engine.step(300); openMenu(engine); engine.step(1000); assert.equal(chosen(engine), "aurora", "switched off while it shows");
  for (const word of ["lava", "lizard"]) { const old = await start(`view = vj view\nvj_picture = ${word}\n`); assert.ok(logged(old).includes("VISUALISER aurora"), word); assert.ok(full(old)); }
});

/* The tracks in VJ View are one row: FULL (the decks below the picture), MINI (their waveforms) and OFF */
for (const [name, key, channel] of [["TRACK MARK", 0x0409, 0]]) test(`${name} in VJ View: FULL, MINI, none, and FULL again, and the row Tracks says the same`, { skip }, async () => {
  const engine = await start("visualiser = aurora\nscreen_keys = extendrr\n"), row = () => { press(engine, KEY.MENU); engine.step(300); assert.ok(menuRow(engine, "Tracks", "vj view")); const { value } = engine.snapshot().menu; press(engine, KEY.MENU); engine.step(600); return value; };
  const decks = () => logged(engine).filter((line) => /^VJ_DECKS (on|off)$/.test(line)).at(-1)?.slice(9) ?? "off";
  assert.equal(row(), "MINI", "as shipped");
  for (const want of ["OFF", "FULL", "MINI", "OFF", "FULL"]) { press(engine, key, channel); engine.step(900); assert.deepEqual([row(), decks()], [want, want === "FULL" ? "on" : "off"]); assert.ok(full(engine)); }
});

test("INFO: a small panel with the settings on the picture; it changes them, and goes with INFO or by itself", { skip }, async () => {
  const engine = await start("visualiser = lasers\n");
  for (const deck of engine.decks) deck.playing = false;
  engine.step(5000);
  const white = () => { const { pixels } = view(engine); let n = 0; for (let y = 92; y < 230; y += 1) for (let x = 494; x < 786; x += 1) n += pixels[y * 800 + x] > 0xef00; return n; };
  assert.ok(white() < 2000, `no panel yet (${white()})`);
  press(engine, KEY.INFO); engine.step(400);
  assert.ok(white() > 4000, `the chosen row stands on white (${white()})`);
  press(engine, KEY.BEAT_RIGHT); engine.step(300); press(engine, KEY.BEAT_RIGHT); engine.step(300);
  assert.deepEqual(settings(engine, "vj_sense").slice(-2), ["high", "max"], "it opens on the sensitivity, BEAT > takes the next");
  press(engine, KEY.KNOB); engine.step(200); press(engine, KEY.BEAT_RIGHT); engine.step(300);
  const tracks = () => [settings(engine, "vj_tracks").at(-1), settings(engine, "vj_decks").at(-1)]; assert.deepEqual(tracks(), ["on", "on"], "PUSH takes the next setting, Tracks: MINI, and then FULL");
  assert.equal(settings(engine, "vj_picture").at(-1), "lasers", "neither changes the picture meanwhile");
  turn(engine, -1); engine.step(600); assert.deepEqual(tracks(), ["on", "off"], "TURN changes the marked setting too: MINI"); turn(engine, -1); engine.step(600);
  assert.deepEqual([settings(engine, "vj_sense").at(-1), settings(engine, "vj_tracks").at(-1), settings(engine, "vj_picture").at(-1)], ["max", "off", "lasers"], "and OFF, and no other picture comes while the panel is there");
  press(engine, KEY.INFO); engine.step(400); assert.ok(white() < 2000, "INFO again takes it away"); turn(engine, 1); engine.step(600); assert.equal(settings(engine, "vj_picture").at(-1), "party", "then TURN is the next picture again"); turn(engine, -1); engine.step(5000);
  press(engine, KEY.INFO); engine.step(400); assert.ok(white() > 4000); engine.step(9000); assert.ok(white() > 4000, "left alone it stays");
  withShift(engine, () => press(engine, KEY.BACK)); engine.step(400); assert.ok(white() < 2000, "SHIFT + BACK closes it"); assert.ok(full(engine), "and the view stays");
});

test("SHIFT + BACK leaves it and switches it off, SHIFT + BROWSE brings it back; BACK alone changes nothing", { skip }, async () => {
  for (const below of ["off", "double"]) {
    const engine = await start(`visualiser = aurora\ncdjview = ${below}\n`);
    assert.ok(full(engine)); engine.step(7000);
    assert.ok(engine.key(KEY.BACK, 0, 0), "BACK alone: kept, the player would open its list"); engine.key(KEY.BACK, 0, 2); engine.step(400); assert.ok(full(engine), "changes nothing");
    exit(engine);
    assert.equal(view(engine), null, "the player's own screen, also with CDJ View on");
    assert.equal(settings(engine, "view").at(-1), "player", "and the menu says STOCK");
    openMenu(engine); engine.step(200); assert.ok(engine.snapshot().menu.open); openMenu(engine); engine.step(300);
    withShift(engine, () => press(engine, KEY.BROWSE)); engine.step(700);
    assert.ok(full(engine), "back in the pictures"); assert.equal(settings(engine, "view").at(-1), "vj view");
    assert.ok(!logged(engine).some((line) => line.startsWith("CDJVIEW_SHOWN double")), "CDJ View never came in between");
  }
});

test("SHIFT + BACK leaves on the press, also when it is held, and never opens the menu", { skip }, async () => {
  const engine = await start("visualiser = skyline\n"); assert.ok(logged(engine).includes("VISUALISER pulsar"), "SKYLINE is gone: PULSAR took its place, also for an older file");
  shift(engine, true); engine.key(KEY.BACK, 0, 0); engine.step(500); assert.ok(!full(engine)); engine.step(700); engine.key(KEY.BACK, 0, 1); engine.step(100); engine.key(KEY.BACK, 0, 2); shift(engine, false); engine.step(400);
  assert.ok(!engine.snapshot().menu.open); assert.ok(!full(engine)); assert.equal(logged(engine).filter((line) => line.startsWith("CDJVIEW_KEY")).length, 1);
});

test("BACK in the menu over it closes the menu, not the pictures", { skip }, async () => {
  const engine = await start("visualiser = aurora\n");
  openMenu(engine); engine.step(200); assert.ok(engine.snapshot().menu.open);
  press(engine, KEY.BACK); engine.step(500);
  assert.ok(!engine.snapshot().menu.open); assert.ok(full(engine));
  assert.ok(!logged(engine).some((line) => line.startsWith("CDJVIEW_KEY")), "the pictures stay");
});

test("a line names the keys for the first 3 seconds, not again after the knob; aurora shows with nothing playing", { skip }, async () => {
  const engine = await start("visualiser = aurora\nvj_tracks = off\n");
  for (const deck of engine.decks) deck.playing = false;
  engine.step(1000);
  const lit = () => { const { pixels } = view(engine); let n = 0; for (let i = 8 * 800; i < 26 * 800; i += 1) n += pixels[i] >> 11 > 28 && (pixels[i] & 31) > 28; return n; };
  assert.ok(lit() > 300, `it is there (${lit()})`);
  engine.step(3000); assert.ok(lit() < 20, "it goes by itself");
  assert.ok(new Set(view(engine).pixels).size > 100, "the northern lights");
  turn(engine, 1); engine.step(1500); assert.ok(lit() < 20, "not again for another picture"); exit(engine); withShift(engine, () => press(engine, KEY.BROWSE)); engine.step(1000); assert.ok(lit() > 300, "again when it comes back");
});

test("a sign that is up when INFO opens the settings goes: it would lie on the rows", { skip }, async () => {
  const engine = await start("view = vj view\n"); engine.step(9000); for (const deck of engine.decks) deck.playing = true; engine.step(600);
  const pixels = () => view(engine).pixels, box = () => { const p = pixels(); let n = 0; for (let y = 205; y < 238; y += 1) for (let x = 694; x < 800; x += 1) { const c = p[y * 800 + x]; if ((c >> 11) > 24 && (c >> 5 & 63) > 34 && (c & 31) < 12) n += 1; } return n; };
  turn(engine, 1); engine.step(300); assert.equal(settings(engine, "vj_picture").length, 1, "TURN: the next picture, and its name as a sign"); const signed = engine.screenState().overlay?.name, up = box();
  press(engine, KEY.INFO); engine.step(400); assert.ok(logged(engine).some((line) => /FXTIME_READOUT .*settings of VJ View/.test(line)), `${signed} ${up}: the sign is gone`);
});
