/* Automix (More > Auto, Next song: MANUAL) in Studio: from one song to the next, a hand, its keys, its page. When it mixes and how it sounds is
 * tested in source/tests/host_automix_test.c. Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, press, turn, openMenu, menuRow, withShift, hasModule, logged, RELEASE, KEY } from "./fixtures/sim.mjs";

const start = async (more = "") => {
  const keys = ["automix.*", "radio", ...more.split("\n").map((line) => line.split(" = ")[0]).filter(Boolean)].join("|");
  const engine = await boot("", { config: `${RELEASE.replace("splash = explode", "splash = off").replace("browser = stock", "browser = mods").replace(new RegExp(`^(${keys}) = .*$`, "gm"), "")}\n${more}` });
  engine.step(2500);
  return engine;
};
const said = (engine, pattern) => logged(engine).filter((line) => pattern.test(line)).length;
const play = (engine) => { const deck = engine.decks[0]; deck.positionMs = 0; deck.playing = true; engine.step(3000); };
const top = (engine) => engine.screenState().overlay?.name;      /* what is drawn over the player's own screen */
const until = (engine, what, seconds) => { for (let i = 0; i < seconds * 5; i += 1) { if (what()) return true; engine.step(200); } return what(); };
const page = (engine) => { openMenu(engine); assert.ok(menuRow(engine, "Change", "auto")); engine.step(600); };
const choose = (engine, label, detents) => { assert.ok(menuRow(engine, label, "auto"), label); press(engine, KEY.KNOB); turn(engine, detents); press(engine, KEY.KNOB); engine.step(1500); };
const says = (engine, label) => (menuRow(engine, label, "auto") ? engine.snapshot().menu.value : null);
const shut = (engine) => { for (let i = 0; i < 4 && engine.snapshot().menu.open; i += 1) { press(engine, KEY.BACK); engine.step(200); } };
const skip = hasModule("automix") ? false : "no automix module";

test("as delivered it is off, and one SHIFT + SYNC starts Automix, with no visit to the menu", { skip }, async () => {
  const engine = await start(); play(engine); engine.step(1500); assert.deepEqual([top(engine) === "automix", said(engine, /AUTOMIX on/)], [false, 0]);
  withShift(engine, () => engine.player("sync", 0)); engine.step(3000);
  assert.equal(engine.decks[0].sync, false, "not the player's SYNC"); assert.ok(said(engine, /AUTOMIX on by SHIFT \+ SYNC/) > 0);
});
test("SHIFT + SYNC = OFF: it is the player's", { skip }, async () => {
  const engine = await start("automix_key = off\n"); play(engine);
  withShift(engine, () => engine.player("sync", 0)); engine.step(3000);
  assert.equal(engine.decks[0].sync, true);
  assert.deepEqual([top(engine) === "automix", said(engine, /AUTOMIX (on|ready)/)], [false, 0]);
});

test("switched on in the menu it mixes to deck 2 and back to deck 1", { skip }, async () => {
  const engine = await start("automix_style = quick\n"), [one, two] = engine.decks;
  play(engine); page(engine);
  assert.deepEqual([engine.snapshot().menu.label, engine.snapshot().menu.value], ["Transition", "MANUAL"]);
  choose(engine, "Change", 1); choose(engine, "Change", 1);
  assert.equal(says(engine, "Change"), "MIX");
  shut(engine); engine.step(1000);
  assert.equal(top(engine), "automix");
  one.positionMs = one.track.seconds * 1000 - 90000;
  const before = one.track.id;
  assert.ok(until(engine, () => one.playing && two.playing, 90), "deck 2 starts while deck 1 plays");
  assert.ok(until(engine, () => !one.playing, 60), "deck 1 is stopped after the mix");
  assert.equal(two.playing, true);
  assert.ok(until(engine, () => one.track.id !== before, 20), "the next song comes on deck 1");
  assert.equal(said(engine, /AUTOMIX mix: deck 1 to 2, 8 bars/), 1);
});

test("a hand on PLAY in the middle of a mix has it at once; SHIFT + BACK is only a way out, SHIFT + SYNC held ends it", { skip }, async () => {
  const engine = await start("automix = on\nautomix_style = quick\n"), [one, two] = engine.decks;
  play(engine); one.positionMs = one.track.seconds * 1000 - 90000;
  assert.ok(until(engine, () => one.playing && two.playing, 90)); engine.step(3000);
  engine.key(KEY.PLAY, 2, 0); engine.key(KEY.PLAY, 2, 2); engine.step(500);
  assert.equal(said(engine, /AUTOMIX yours \(1, 6\)/), 1);
  assert.equal(top(engine), "automix");
  withShift(engine, () => press(engine, KEY.BACK)); engine.step(300);
  assert.equal(said(engine, /AUTOMIX off/), 0);
  withShift(engine, () => { engine.player("sync", 1, "held"); engine.step(1000); engine.player("release", 1, "sync"); }); engine.step(300);
  assert.equal(said(engine, /AUTOMIX off by SHIFT \+ SYNC/), 1);
  engine.step(20000);
  assert.notEqual(top(engine), "automix");
  withShift(engine, () => engine.player("sync", 0)); engine.step(500);
  assert.equal(said(engine, /AUTOMIX on by SHIFT \+ SYNC/), 1, "and SHIFT + SYNC switches it on again");
});

test("SHIFT + SYNC: from the line to the window and back, held it is off; on the player's screen, in CDJ View and in VJ View", { skip }, async () => {
  for (const view of ["player", "cdj view", "vj view"]) for (const what of ["automix", "radio"]) {
    const engine = await start(`view = ${view}\ncdjview_layout = stacked\nautomix = ${what === "automix" ? "on" : "off"}\nradio = ${what === "radio" ? "on" : "off"}\n`), where = `${what}, ${view}`;
    const sync = (deck, ms) => { withShift(engine, () => { engine.player("sync", deck, "held"); engine.step(ms); engine.player("release", deck, "sync"); }); engine.step(400); };
    play(engine);
    assert.ok(until(engine, () => top(engine) === "radio line", 30), `${where}: folds by itself`);
    engine.step(600); sync(0, 80); assert.equal(top(engine), "automix", `${where}: the window`);
    engine.step(600); sync(1, 80); assert.equal(top(engine), "radio line", `${where}: put away`);
    assert.equal(said(engine, /AUTOMIX (Radio )?off/), 0, `${where}: still on`);
    engine.step(600); sync(1, 1000); assert.equal(said(engine, /AUTOMIX (Radio )?off by SHIFT \+ SYNC/), 1, `${where}: held, off`);
    assert.deepEqual([engine.decks[0].sync, engine.decks[1].sync, engine.decks[0].playing], [false, false, true], `${where}: the player got none of it`);
  }
});

const both = { skip: skip || (hasModule("radio") ? false : "no radio module") };
test("one page, two questions: RADIO comes with the Change of the settings, each row leaves the other as it is, and it runs on", both, async () => {
  const engine = await start("automix_key = on\n"), [one, two] = engine.decks, first = one.track.id;
  play(engine); page(engine);
  assert.deepEqual([says(engine, "Next song"), says(engine, "Change"), menuRow(engine, "Play", "auto")], ["MANUAL", "MANUAL", false], "off, and Radio's rows are not there");
  choose(engine, "Next song", 1);
  assert.deepEqual([says(engine, "Next song"), says(engine, "Change"), says(engine, "Play")], ["RADIO", "MIX", "SAME VIBE"]);
  engine.step(6000); assert.deepEqual([one.playing, two.playing], [true, false], "it loads, and starts nothing at once");
  choose(engine, "Change", -1); choose(engine, "Change", -1); assert.deepEqual([says(engine, "Next song"), says(engine, "Change")], ["RADIO", "MANUAL"]);
  shut(engine); engine.step(4000);
  one.positionMs = one.track.seconds * 1000 - 3000; engine.step(15000);
  assert.deepEqual([one.playing, two.playing, said(engine, /AUTOMIX (Radio )?off/)], [false, false, 0], "the song is out, and nothing starts by itself");
  engine.player("play", 1); engine.step(12000);
  assert.deepEqual([two.playing, one.playing, one.track.id !== first], [true, false, true], "PLAY on deck 2, and another one is loaded on deck 1");
  openMenu(engine); choose(engine, "Change", 1); assert.deepEqual([says(engine, "Next song"), says(engine, "Change")], ["RADIO", "JUST START"]); shut(engine);
  two.positionMs = two.track.seconds * 1000 - 12000; engine.step(8000); assert.equal(one.playing, false, "not before the end");
  assert.ok(until(engine, () => one.playing && !two.playing, 15), "at the end the next one starts");
  openMenu(engine); choose(engine, "Next song", -1); assert.deepEqual([says(engine, "Next song"), says(engine, "Change"), menuRow(engine, "Play", "auto")], ["MANUAL", "JUST START", false]);
  assert.equal(said(engine, /AUTOMIX (Radio )?off/), 0, "one engine: it ran on through all of it");
  choose(engine, "Change", -1); assert.deepEqual([says(engine, "Change"), said(engine, /AUTOMIX off/) > 0], ["MANUAL", true], "MANUAL twice is off");
  shut(engine); withShift(engine, () => engine.player("sync", 0)); engine.step(1500);
  assert.equal(said(engine, /AUTOMIX on by SHIFT \+ SYNC/), 1); openMenu(engine); assert.equal(says(engine, "Change"), "JUST START", "SHIFT + SYNC: on as it was last");
});

test("in VJ View the window stands over the picture, and says who is on and what is next", both, async () => {
  const engine = await start("view = vj view\nradio = on\nauto_change = by hand\nautomix_key = on\n"), [one, two] = engine.decks;
  play(engine); engine.step(12000);
  withShift(engine, () => engine.player("sync", 0)); engine.step(600);
  assert.equal(top(engine), "automix"); assert.deepEqual([one.playing, two.playing], [true, false]);
  press(engine, KEY.KNOB); engine.step(8000); assert.deepEqual([one.playing, two.playing], [true, false], "PUSH from habit starts no mix: nothing is chosen until TURN");
  turn(engine, 1); press(engine, KEY.KNOB); assert.ok(until(engine, () => one.playing && two.playing, 60), "MIX NOW mixes this once");
});

test("BACK folds the window and does nothing else: Automix goes on, the view stays, with SHIFT too; TRACK MARK brings it back", { skip }, async () => {
  for (const view of ["player", "cdj view", "vj view"]) for (const shifted of [false, true]) {
    const engine = await start(`view = ${view}\nscreen_keys = extendrr\nautomix = on\n`), where = `${view}${shifted ? ", SHIFT" : ""}`, back = () => (shifted ? withShift(engine, () => press(engine, KEY.BACK)) : press(engine, KEY.BACK));
    play(engine); engine.step(15000); withShift(engine, () => engine.player("sync", 0)); engine.step(600); assert.equal(top(engine), "automix", where);
    const stock = engine.menu.stockScreen(), under = engine.snapshot().overlay; back(); engine.step(500);
    assert.deepEqual([top(engine), said(engine, /AUTOMIX off/), engine.menu.stockScreen(), engine.snapshot().menu.open, said(engine, /CDJVIEW_KEY SHIFT \+ BACK/)], ["radio line", 0, stock, false, 0], `${where}: the line (${under})`);
    if (view === "player") continue;
    engine.key(0x0409, 0, 0); engine.step(40); engine.key(0x0409, 0, 2); engine.step(500); assert.equal(top(engine), "automix", `${where}: TRACK MARK`);
  }
});

test("the page says beside its title whether it is on", { skip }, async () => {
  const engine = await start("menu_size = full screen\n"); play(engine); page(engine);
  const title = () => engine.menu.texts().filter((text) => text.y < 52 && text.x < 460).map((text) => text.text).join(" ");
  assert.match(title(), /Radio and Automix OFF/); choose(engine, "Change", 1); assert.match(title(), /Radio and Automix ON/); choose(engine, "Change", -1); assert.match(title(), /Radio and Automix OFF/);
});

test("the settings in ExtendRR.txt are the words of the menu", { skip }, async () => {
  const engine = await start("automix = on\nautomix_style = cut\nautomix_next = matches\nautomix_key = on\n");
  page(engine);
  for (const [label, value] of [["Next song", "MANUAL"], ["After Up Next", "MATCHES"], ["Change", "MIX"], ["Mix", "CUT"], ["SHIFT + SYNC", "ON"]]) { assert.ok(menuRow(engine, label, "auto"), label); assert.equal(engine.snapshot().menu.value, value); }
});

test("the row says what happens next and which button changes it, whole, in the small menu", both, async () => {
  const help = (engine) => engine.menu.texts().filter((text) => text.wide === 400 && text.y >= 239 && text.y < 290).sort((a, b) => a.y - b.y || a.x - b.x).map((text) => text.text + (text.cut ? " CUT" : "")).join(" ");
  for (const [way, says] of [
    ["mix", "On: the next song is mixed in automatically. SHIFT + SYNC: MIX NOW or WAIT"],
    ["just start", "On: the next song starts when this one ends. SHIFT + SYNC and MIX NOW: earlier"],
    ["manual", "On: the next song is loaded. Press PLAY on that deck, or SHIFT + SYNC and MIX NOW"],
  ]) {
    const engine = await start(`radio = on\nauto_change = ${way}\nautomix_key = on\n`); play(engine); engine.step(12000);
    openMenu(engine); assert.ok(menuRow(engine, "Next song", "auto")); engine.step(300);
    assert.equal(help(engine), says);
  }
});

test("the window's last step, SETTINGS, opens the menu on its page; the song and the plan stay", { skip }, async () => {
  const engine = await start("automix = on\n"); play(engine); engine.step(20000);
  withShift(engine, () => engine.player("sync", 0)); engine.step(800); const plays = engine.decks.map((deck) => deck.playing), next = said(engine, /AUTOMIX next: /);
  for (let i = 0; i < 6; i += 1) turn(engine, 1); engine.step(300); press(engine, KEY.KNOB); engine.step(600);
  assert.deepEqual([engine.snapshot().menu.open, engine.snapshot().menu.page, engine.snapshot().menu.label], [true, "auto", "Next song"]);
  assert.deepEqual([engine.decks.map((deck) => deck.playing), said(engine, /AUTOMIX next: /)], [plays, next]);
  withShift(engine, () => press(engine, KEY.BACK)); engine.step(600); assert.equal(engine.snapshot().menu.open, false); assert.equal(said(engine, /AUTOMIX off/), 0);
});
