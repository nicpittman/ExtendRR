/* A choice that only the screen can show is seen while the knob turns (source/src/mods/menu/tryout.h): PUSH keeps it, every other way
 * out puts back what was there. The large menu steps aside for it with instant_settings = on; without it, it stays and waits for PUSH.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, press, shift, turn, openMenu, menuRow, logged, RELEASE, KEY } from "./fixtures/sim.mjs";

const start = async (view, size, instant = size === "full screen" ? "on" : "off") => { const e = await boot("", { config: `${RELEASE.replace(/^view = .*$/m, `view = ${view}`).replace(/^menu_size = .*$/m, `menu_size = ${size}`).replace(/^instant_settings = .*$/m, `instant_settings = ${instant}`).replace("splash = explode", "splash = off")}\n`, asIs: true }); e.step(2500); return e; };
const set = (e, key) => logged(e).map((line) => new RegExp(`^SETTING ${key} = (.*) \\(MODS menu`).exec(line)?.[1]).filter(Boolean).at(-1);
const words = (e) => e.menu.texts().map((t) => t.text).join(" | "), menu = (e) => e.snapshot().menu;
const aside = (e) => /see the next one/.test(words(e)), whole = (e) => !aside(e) && /close/.test(words(e));      /* the strip; the menu with its rows */
const ROWS = [["cdj view", "Layout", "cdj view", "cdjview_layout", "stacked", "double"], ["cdj view", "Zoom", "cdj view", "cdjview_zoom", "normal", "1 bar"], ["vj view", "Picture", "vj view", "vj_picture", "aurora", "lasers"]];
const open = (e, label, page) => { openMenu(e); e.step(300); assert.ok(menuRow(e, label, page), label); press(e, KEY.KNOB); e.step(200); assert.ok(menu(e).editing, label); };

test("each step of the knob is on the screen at once, in both sizes; PUSH keeps it", async () => {
  for (const size of ["full screen", "small"]) for (const [view, label, page, key, , next] of ROWS) {
    const e = await start(view, size); open(e, label, page); assert.deepEqual([aside(e), whole(e)], size === "full screen" ? [true, false] : [false, true], `${label}, ${size}: ${words(e)}`);
    turn(e, 1); e.step(100); assert.equal(set(e, key), next, `${label}: seen before PUSH`);
    press(e, KEY.KNOB); e.step(400); assert.equal(set(e, key), next, "kept"); assert.ok(!menu(e).editing);
    e.step(3000); assert.equal(set(e, key), next);
  }
});

const OUT = { BACK: (e) => press(e, KEY.BACK), "SHIFT + BACK": (e) => { shift(e, true); press(e, KEY.BACK); shift(e, false); }, MENU: (e) => press(e, KEY.MENU), "MENU held": (e) => press(e, KEY.MENU, 0, 700), INFO: (e) => press(e, KEY.INFO), BROWSE: (e) => press(e, KEY.BROWSE), "TAG LIST": (e) => press(e, KEY.TAG_LIST),
  "both SHIFT": (e) => { shift(e, true, 1); shift(e, true, 2); e.step(700); shift(e, false, 1); shift(e, false, 2); } };
test("every other way out puts back what was there, and the whole menu is there again where it stays", async () => {
  for (const size of ["full screen", "small"]) for (const [name, out] of Object.entries(OUT)) for (const [view, label, page, key, was] of ROWS) {
    const e = await start(view, size), what = `${label}, ${size}, ${name}`; open(e, label, page); turn(e, 1); turn(e, 1); out(e); e.step(500);
    assert.equal(set(e, key), was, what);
    if (menu(e).open) { assert.ok(!menu(e).editing, what); assert.ok(whole(e), `${what}: ${words(e)}`); }
  }
});

test("the large menu stays where it is unless Instant settings is ON: the choice waits for PUSH, and the menu is still there after it", async () => {
  for (const [view, label, page, key, , next] of ROWS) {
    const e = await start(view, "full screen", "off"); open(e, label, page); assert.ok(whole(e), `${label}: ${words(e)}`);
    turn(e, 1); e.step(200); assert.equal(set(e, key), undefined, `${label}: nothing changes behind the menu`); assert.ok(whole(e));
    press(e, KEY.KNOB); e.step(1500); assert.equal(set(e, key), next, `${label}: PUSH sets it`); assert.ok(menu(e).open && !menu(e).editing && whole(e), `${label}: the menu stays`);
  }
});

test("without that view on the screen a choice waits for PUSH, as every other row does", async () => {
  for (const size of ["full screen", "small"]) {
    const e = await start("player", size); open(e, "Zoom", "cdj view"); turn(e, 1); e.step(200);
    assert.equal(set(e, "cdjview_zoom"), undefined); assert.ok(whole(e)); press(e, KEY.BACK); e.step(200); assert.equal(set(e, "cdjview_zoom"), undefined);
  }
  const e = await start("cdj view", "full screen"); openMenu(e); e.step(300); assert.ok(menuRow(e, "Picture", "vj view")); press(e, KEY.KNOB); turn(e, 1); e.step(200); assert.equal(set(e, "vj_picture"), undefined, "VJ View's row in CDJ View");
});
