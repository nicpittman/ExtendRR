/* CUE/LOOP CALL < and > and TRACK MARK on our panels (source/src/platform/panels.c, mods/menu/callkeys.c), with the panels this build has.
 * What the parts do alone is tests/host_panel_test.c's. Through the production C.
 *
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, hasModule, logged, press, openMenu, menuRow, showDeck3, withShift, shift, source, KEY, OP, RELEASE, SHIPPED } from "./fixtures/sim.mjs";

const CALL = { "<": 0x4323, ">": 0x4322 }, TRACK_MARK = 0x0409;
const has = (file) => { try { return /xrr_panel_add/.test(source(file)); } catch { return false; } };
const fx = has("mods/beatx/fx_play.c") ? false : "the FX page of this build is no panel yet";
const start = async (lines = "") => { const engine = await boot("", { config: `${RELEASE.replace("splash = explode", "splash = off")}\n${lines}` }); engine.step(3000); return engine; };
const name = (engine) => engine.screenState().overlay?.name ?? "";
/* 1 = the player did not see the press */
const tap = (engine, id, channel = 0) => { const kept = engine.key(id, channel, OP.DOWN); engine.step(40); engine.key(id, channel, OP.UP); engine.step(500); return kept; };

for (const view of ["cdj view", "player"]) test(`${view}: SHIFT + CALL < opens the FX page and hides it, on both decks; without SHIFT and with call_keys = stock it is stock`, { skip: fx }, async () => {
  const engine = await start(`view = ${view}\nfx_page = on\nscreen_keys = extendrr\n`), before = name(engine);
  for (const deck of [1, 2]) {
    withShift(engine, () => assert.equal(tap(engine, CALL["<"], deck), true)); assert.match(name(engine), /FX/); withShift(engine, () => assert.equal(tap(engine, CALL["<"], deck), true)); assert.doesNotMatch(name(engine), /FX p/);
    assert.equal(tap(engine, CALL["<"], deck), false, "alone: the stock call"); assert.doesNotMatch(name(engine), /FX p/);
  }
  assert.equal(name(engine), before);
  const stock = await start(`view = ${view}\nfx_page = on\ncall_keys = stock\n`); assert.equal(tap(stock, CALL["<"], 1), false); withShift(stock, () => assert.equal(tap(stock, CALL["<"], 1), false));
});

test("the menu makes way for the panel, and SHIFT + CALL > is stock while the Groovebox is off", { skip: fx }, async () => {
  const engine = await start("view = cdj view\nfx_page = on\ngroove = off\n"); withShift(engine, () => assert.equal(tap(engine, CALL[">"], 1), false));
  openMenu(engine); assert.equal(engine.snapshot().menu.open, true); withShift(engine, () => tap(engine, CALL["<"], 1)); assert.equal(engine.snapshot().menu.open, false); assert.match(name(engine), /FX/);
});

test("the row CUE/LOOP CALL is in Display and says what the keys do; without a panel the keys and TRACK MARK are what they were", async () => {
  const engine = await start("view = cdj view\nfx_page = off\ngroove = off\nscreen_keys = extendrr\n");
  for (const key of ["<", ">"]) assert.equal(tap(engine, CALL[key], 1), false);
  assert.equal(tap(engine, TRACK_MARK), true, "Player settings");
  const menu = await start("view = cdj view\n"); openMenu(menu); assert.equal(menu.snapshot().menu.open, true);
  assert.ok(menuRow(menu, "CUE/LOOP CALL"), JSON.stringify(menu.snapshot().menu).slice(0, 400)); assert.equal(menu.snapshot().menu.value, "EXTENDRR");
});

/* Studio's drawn CUE/LOOP CALL buttons (engine.player "call") with the settings as shipped and the Groovebox on: SHIFT + the key is ours, alone it is the player's */
const drawn = async (lines = "") => {
  const keys = ["splash", "groove", ...lines.split("\n").map((line) => line.split(" = ")[0]).filter(Boolean)].join("|");
  const engine = await boot("", { config: `${SHIPPED.replace(new RegExp(`^(${keys}) = .*$`, "gm"), "")}\nsplash = off\ngroove = on\n${lines}\n`, asIs: true, tips: false });
  engine.step(3000);
  return engine;
};
const both = { skip: fx || (hasModule("groove") ? false : "no Groovebox in this ExtendRR") };
const call = (engine, deck, value, ms = 60) => { engine.player("call", deck, value); engine.step(ms); engine.player("release", deck, value < 0 ? "call-back" : "call"); engine.step(500 - ms); };
const ours = (engine, deck, value) => withShift(engine, () => call(engine, deck, value), deck + 1);
const PANELS = [[-1, "FX page"], [1, "groovebox"]];

test("the drawn CALL keys with SHIFT, as shipped: < is the FX page and > the Groovebox from either deck, the same key hides it, the song plays on", both, async () => {
  const engine = await drawn();
  for (const deck of [0, 1]) for (const [value, panel] of PANELS) {
    const { cueMs, playing, positionMs } = engine.decks[deck];
    ours(engine, deck, value); assert.equal(name(engine), panel, `deck ${deck + 1}`);
    assert.match(logged(engine).filter((line) => /^PANEL/.test(line)).at(-1), new RegExp(`^PANEL ${panel} with CUE/LOOP CALL, deck ${deck + 1}$`, "i"));
    ours(engine, deck, value); assert.notEqual(name(engine), panel, `deck ${deck + 1}: the same key again`);
    assert.deepEqual([engine.decks[deck].cueMs, engine.decks[deck].playing], [cueMs, playing]);
    assert.ok(Math.abs(engine.decks[deck].positionMs - positionMs - (playing ? 1000 : 0)) < 50, "no cue was called");
  }
});

test("the drawn CALL keys alone are stock: 1/2X and 2X in a loop, else the stored cues. With call_keys = stock also with SHIFT", both, async () => {
  const engine = await drawn(), stock = await drawn("call_keys = stock");
  for (const deck of [0, 1]) {
    const cues = (e) => e.decks[deck].memoryCues;
    for (const [e, run] of [[engine, (value) => call(engine, deck, value)], [stock, (value) => ours(stock, deck, value)]]) {
      const before = name(e);
      run(1); const at = cues(e).indexOf(e.decks[deck].positionMs); assert.ok(at > 0, "the next stored cue"); assert.equal(e.decks[deck].playing, false);
      run(-1); assert.equal(e.decks[deck].positionMs, cues(e)[at - 1], "the one before");
      e.player("loop-in", deck); e.step(1100); e.player("release", deck, "loop-in"); assert.equal(e.decks[deck].loop.beats, 4);
      call(e, deck, -1); assert.equal(e.decks[deck].loop.beats, 2); call(e, deck, 1); call(e, deck, 1); assert.equal(e.decks[deck].loop.beats, 8);
      assert.equal(name(e), before, "no panel came");
    }
  }
});

test("a drawn CALL key is held as long as the button: ExtendRR has its down and its up, also when Studio lets go of everything", both, async () => {
  const engine = await drawn(), sent = [], key = engine.menu.key.bind(engine.menu);
  engine.menu.key = (id, channel, op, value) => { if (id === KEY.CALL_PREV || id === KEY.CALL_NEXT) sent.push([id, channel, op]); return key(id, channel, op, value); };
  for (const [deck, value, id, up] of [[0, 1, KEY.CALL_NEXT, "call"], [1, -1, KEY.CALL_PREV, "call-back"]]) {
    shift(engine, true, deck + 1);      /* ours is held; the stock call acts on the press */
    engine.player("call", deck, value); engine.step(900); assert.deepEqual(sent.splice(0), [[id, deck + 1, OP.DOWN]], "still down");
    engine.player("release", deck, up); engine.player("release", deck, up); assert.deepEqual(sent.splice(0), [[id, deck + 1, OP.UP]], "one up");
    engine.player("call", deck, value); engine.releaseAll(); engine.player("release", deck, up); assert.deepEqual(sent.splice(0), [[id, deck + 1, OP.DOWN], [id, deck + 1, OP.CANCEL]]);
    shift(engine, false, deck + 1);
  }
});

test("a short CALL > that Preview gives back does what it does without Preview, on both decks, in a loop and out of one", { skip: hasModule("listen") ? false : "no Preview in this ExtendRR" }, async () => {
  for (const groove of ["off", "on"]) for (const deck of [0, 1]) for (const loop of [false, true]) {
    const ends = [];
    for (const listen of ["on", "off"]) {
      const engine = await drawn(`groove = ${groove}\npreview = ${listen}`), model = engine.decks[deck];
      if (loop) { engine.player("loop-in", deck); engine.step(1100); engine.player("release", deck, "loop-in"); }
      model.playing = false; press(engine, KEY.BROWSE); engine.step(300); press(engine, KEY.KNOB); engine.step(300); press(engine, KEY.KNOB); engine.step(600);
      call(engine, deck, 1); ends.push([model.positionMs, model.loop?.beats ?? 0, engine.menu.groove()?.panel ?? 0]);
    }
    assert.deepEqual(ends[0], ends[1], `groove ${groove}, deck ${deck + 1}, loop ${loop}`);
    if (loop) assert.equal(ends[0][1], 8); else assert.ok(ends[0][0] > 1000, "the next stored cue"); assert.equal(ends[0][2], 0, "no Groovebox");
  }
});

test("with Deck 3 in the hands the left CALL keys are Deck 3's, the right ones with SHIFT still open the FX page", { skip: fx || (hasModule("deckc") ? false : "no Deck 3 in this ExtendRR") }, async () => {
  const engine = await drawn("groove = off\ndeckc = mix"), panels = () => logged(engine).filter((line) => /^PANEL FX page with/.test(line)).length;
  showDeck3(engine); press(engine, KEY.VINYL, 1); engine.step(300); assert.equal(engine.menu.deck3().hands, 1);
  const { positionMs } = engine.decks[0];
  call(engine, 0, -1); call(engine, 0, 1); assert.equal(panels(), 0); assert.ok(engine.decks[0].playing && engine.decks[0].positionMs > positionMs, "deck 1 plays on");
  ours(engine, 1, -1); assert.equal(panels(), 1); assert.equal(name(engine), "FX page");
});
