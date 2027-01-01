/* One screen at a time: the setting `view`, the menu's Screen row in both looks, the two keys, and settings files from
 * before there was `view`. Skipped without VJ View. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, hasModule, logged, menuRow, openMenu, press, turn, withShift, KEY, RELEASE } from "./fixtures/sim.mjs";

const skip = hasModule("visualiser") && hasModule("cdjview") ? false : "this version of ExtendRR has no VJ View";
const start = async (lines = "", release = RELEASE) => { const engine = await boot("", { config: `${release.replace("splash = explode", "splash = off")}\n${lines}` }); engine.step(1500); return engine; };
const older = RELEASE.replace(/^(view|cdjview_layout|vj_picture) = .*$/gm, "");
const up = (engine) => { const o = engine.screenState().overlay; return Boolean(o) && o.w === 800 && o.h === 480; };
const last = (engine, start_) => logged(engine).filter((line) => line.startsWith(start_)).at(-1)?.slice(start_.length).replace(/ \(MODS menu.*/, "").trim();
const says = (engine) => last(engine, "SETTING view =");
const scene = (engine) => logged(engine).filter((line) => /^VISUALISER \w+$/.test(line)).at(-1)?.split(" ")[1];
const picture = (engine) => (up(engine) ? last(engine, "CDJVIEW_SHOWN") : "player");
const value = (engine, label) => { assert.ok(menuRow(engine, label), label); return engine.snapshot().menu.value; };
const choose = (engine, label, want) => {
  assert.ok(menuRow(engine, label), label);
  const now = () => engine.snapshot().menu.value.replace(/^< | >$/g, "");      /* the original look puts these round a choice */
  press(engine, KEY.KNOB); engine.step(100);
  for (const way of [1, -1]) for (let i = 0; i < 24 && engine.snapshot().menu.editing && now() !== want; i += 1) turn(engine, way);
  assert.equal(now(), want); if (engine.snapshot().menu.editing) press(engine, KEY.KNOB);      /* two choices: the first press was it */
  engine.step(700);
};
const reopen = (engine) => { if (!engine.snapshot().menu.open) { openMenu(engine); engine.step(100); } };
const leave = (engine) => { if (engine.snapshot().menu.open) { openMenu(engine); engine.step(500); } };
const shifted = (engine, key) => { withShift(engine, () => press(engine, key)); engine.step(700); };

for (const style of ["original", "professional"]) test(`${style} menu: Screen is one choice, with Instant settings the menu closes for a view, and it never says two are on`, { skip }, async () => {
  const engine = await start(`menu_style = ${style}\ninstant_settings = on\n`);
  openMenu(engine); assert.equal(value(engine, "Screen"), "STOCK");
  for (const [want, shows, says_] of [["CDJ VIEW", "stacked", "cdj view"], ["VJ VIEW", "visualiser", "vj view"], ["CDJ VIEW", "stacked", "cdj view"], ["STOCK", "player", "player"]]) {
    reopen(engine); choose(engine, "Screen", want);
    assert.equal(picture(engine), shows); assert.equal(says(engine), says_);
    assert.equal(engine.snapshot().menu.open, want === "STOCK", `${want}: the menu`);
    reopen(engine); assert.equal(value(engine, "Screen"), want);
  }
  assert.ok(!logged(engine).some((line) => /^SETTING (cdjview|visualiser) =/.test(line)), "the older settings are never written");
});

test("a layout or a picture in ExtendRR.txt switches nothing on; taken in the menu with Instant settings it shows itself, and is still there when the view comes again", { skip }, async () => {
  const engine = await start("cdjview_layout = single\nvj_picture = tunnel\ninstant_settings = on\n", older);
  assert.equal(last(engine, "CDJVIEW_SHOWN"), undefined); assert.equal(says(engine), undefined);
  openMenu(engine); choose(engine, "Picture", "KALEIDO"); assert.equal(scene(engine), "kaleido"); assert.ok(!engine.snapshot().menu.open, "to see it");
  reopen(engine); choose(engine, "Layout", "DOUBLE"); assert.equal(picture(engine), "double"); assert.equal(says(engine), "cdj view");
  reopen(engine); choose(engine, "Screen", "STOCK"); reopen(engine); choose(engine, "Screen", "CDJ VIEW"); assert.equal(picture(engine), "double");
  reopen(engine); choose(engine, "Screen", "VJ VIEW"); assert.equal(scene(engine), "kaleido");
  reopen(engine); choose(engine, "Screen", "STOCK"); reopen(engine); choose(engine, "Screen", "VJ VIEW"); assert.equal(scene(engine), "kaleido", "off and on again");
});

test("a plain BACK leaves nothing, it says for 3 s which keys do; not while the menu is up", { skip }, async () => {
  for (const view of ["cdj view", "vj view"]) {
    const engine = await start(`view = ${view}\nvj_picture = tunnel\n`); engine.step(3000);
    for (const deck of [0, 1]) if (engine.decks[deck].playing) engine.player("play", deck);
    engine.step(4000);
    const white = () => { const o = engine.screenState().overlay; assert.ok(o && o.w === 800 && o.h === 480, view); let n = 0; for (let i = 0; i < (view === "vj view" ? 34 : 480) * 800; i += 1) { const v = o.pixels[i]; if ((v >> 11) > 29 && (v >> 5 & 63) > 59 && (v & 31) > 29) n += 1; } return n; };
    const quiet = white(), said = () => Math.abs(white() - quiet) > 150;
    engine.step(500); assert.ok(!said(), `${view}: the line of the start is gone`);
    press(engine, KEY.BACK); engine.step(100); assert.ok(said(), `${view}: named again`);
    engine.step(3200); assert.ok(!said(), `${view}: for 3 s`);
    openMenu(engine); press(engine, KEY.BACK); engine.step(200); assert.equal(engine.snapshot().menu.open, false); assert.ok(!said(), `${view}: that BACK was the menu's`);
    shifted(engine, KEY.BACK); assert.ok(!up(engine));
  }
});

test("SHIFT + BACK leaves, SHIFT + BROWSE goes to the last view and back, and the menu follows", { skip }, async () => {
  const engine = await start();
  shifted(engine, KEY.BROWSE); assert.ok(!up(engine), "no view was on yet");
  if (engine.snapshot().view === "browser") press(engine, KEY.BROWSE);
  const it = await start("view = cdj view\n");
  assert.equal(picture(it), "stacked");
  shifted(it, KEY.BACK); assert.equal(picture(it), "player"); assert.equal(says(it), "player");
  shifted(it, KEY.BROWSE); assert.equal(picture(it), "stacked"); assert.equal(says(it), "cdj view");
  openMenu(it); choose(it, "Screen", "VJ VIEW"); leave(it);
  for (let i = 0; i < 3; i += 1) {
    shifted(it, KEY.BROWSE); assert.equal(picture(it), "player"); assert.equal(says(it), "player");
    shifted(it, KEY.BROWSE); assert.equal(picture(it), "visualiser"); assert.equal(says(it), "vj view");
  }
  openMenu(it); choose(it, "Screen", "STOCK"); leave(it);
  shifted(it, KEY.BROWSE); assert.equal(picture(it), "visualiser", "switched off in the menu: the key still knows the last view");
});

test("All mods OFF: the player's own screen, no key brings a view, and ON brings it back", { skip }, async () => {
  const engine = await start("view = vj view\n");
  openMenu(engine); choose(engine, "All mods", "OFF"); openMenu(engine); engine.step(500);
  assert.ok(!up(engine)); shifted(engine, KEY.BROWSE); assert.ok(!up(engine));
  if (engine.menu.stockScreen() !== "play") press(engine, KEY.BROWSE);      /* it was a plain BROWSE for the player */
  openMenu(engine); choose(engine, "All mods", "ON"); openMenu(engine); engine.step(700);
  assert.equal(picture(engine), "visualiser");
});

test("settings files from before: cdjview and visualiser still switch a view on", { skip }, async () => {
  for (const [lines, shows, view, more] of [
    ["cdjview = double", "double", "cdj view"], ["cdjview = single", "single", "cdj view"], ["cdjview = both", "double", "cdj view"], ["cdjview = on", "stacked", "cdj view"], ["view = cdj view", "stacked", undefined], ["visualiser = aurora", "visualiser", "vj view", "aurora"],
    ["visualiser = tunnel", "visualiser", "vj view", "tunnel"], ["visualiser = on", "visualiser", "vj view", "auto"], ["visualiser = liquid", "visualiser", "vj view", "aurora"],
    ["cdjview = off\nvisualiser = off", "player", undefined], ["cdjview = single\nvisualiser = ring", "visualiser", "vj view", "ring"],
  ]) for (const release of [older, RELEASE]) {                  /* the whole older file, and the older line in a new one */
    const engine = await start(`${lines}\n`, release);
    assert.equal(picture(engine), shows, lines); assert.equal(says(engine), view, lines);
    if (more) assert.equal(scene(engine), more, lines);
    assert.equal(logged(engine).some((line) => line.startsWith("CDJVIEW_OLD cdjview and visualiser are both on")), /single\nvis/.test(lines), "both on is said in the log, and only that");
  }
  const named = await start("cdjview = single\nvisualiser = ring\nview = cdj\n", older);
  assert.equal(picture(named), "single", "a view line that names one decides"); assert.equal(says(named), "cdj view");
  assert.ok(logged(named).some((line) => /^CDJVIEW_OLD .* its view line decides: cdj view/.test(line)));
});
