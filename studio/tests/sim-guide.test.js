/* The guide in the MODS menu (source/src/mods/guide): in through its row, through all of it, out again, and it opens where it was left.
 * The text itself: source/tests/host_guide_test.c. Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { boot, press, menuRow, turn, SHIPPED, KEY } from "./fixtures/sim.mjs";

const openMenu = (e) => press(e, KEY.MENU);          /* as delivered: plain MENU is ours (screen_keys) */

const start = async (more = "") => { const e = await boot("", { config: `${SHIPPED.replace("splash = explode", "splash = off")}\n${more}`, asIs: true }); e.step(1500); return e; };
const menu = (e) => e.snapshot().menu;
const page = (e) => says(e).replace(/^.*? (?=\d+ of \d+ [A-Z])/, "");          /* without the decks at the bottom of the menu, whose time goes on */
const says = (e) => e.menu.texts().map((text) => text.text).join(" ");
const open = (e) => { openMenu(e); assert.ok(menuRow(e, "Guide", "help")); press(e, KEY.KNOB); e.step(300); assert.equal(menu(e).page, "guide"); };
const step = (e, n) => { turn(e, n); e.step(100); };
const down = (e, n) => { for (let i = 0; i < n; i++) step(e, 1); };          /* the first page: "I want to ...", then the chapters */
const push = (e) => { press(e, KEY.KNOB); e.step(100); };

for (const size of ["", "menu_size = small\n"]) test(`the guide, ${size ? "small" : "whole screen"}: chapters, what is in one, a text, and back`, async () => {
  const e = await start(size); open(e);
  assert.match(says(e), /1 of 12 Guide I want to \.\.\. One job each: which buttons Start here/);
  push(e); assert.match(says(e), /1 of 12 I want to \.\.\. Find a song BROWSE Mix two songs Put an effect on it SHIFT \+ COLOR FX Change the screen SHIFT \+ TURN /, "the twelve jobs, each with its button");
  push(e); assert.ok(says(e).includes("HOLD BROWSE"), "its text, with the button of the table");
  press(e, KEY.BACK); e.step(100); assert.match(says(e), /1 of 12 I want to/); press(e, KEY.BACK); e.step(100); assert.match(says(e), /1 of 12 Guide/); down(e, 1);
  for (const chapter of ["Start here", "The keys", "CDJ View", "Song list"]) assert.ok(says(e).includes(chapter), chapter);
  push(e); assert.ok(says(e).includes("What ExtendRR is") && says(e).includes("Everything off at once"));
  push(e); assert.ok(says(e).includes("adds screens") && says(e).includes("USE IT"));
  push(e); assert.ok(says(e).includes("Six things to try first"), "PUSH: the next one");
  press(e, KEY.BACK); e.step(100); press(e, KEY.BACK); e.step(100); assert.equal(menu(e).page, "guide");
  press(e, KEY.BACK); e.step(100); assert.deepEqual([menu(e).page, menu(e).label], ["help", "Guide"]);
});

for (const opens of ["first page", "last place"]) test(`it stays open while somebody reads, and opens again where it was${opens === "last place" ? ", with menu_opens = last place at once" : ""}`, async () => {
  const e = await start(`menu_opens = ${opens}\n`); open(e); down(e, 2); push(e); step(e, 1); push(e);
  const was = page(e); assert.ok(was.includes("The keys"));
  e.step(60000); assert.equal(menu(e).page, "guide", "a minute without a key"); assert.ok(menu(e).open);
  press(e, KEY.MENU); e.step(300); assert.equal(menu(e).open, false);
  if (opens === "last place") { openMenu(e); e.step(300); } else open(e); assert.equal(page(e), was);
});

test("what it says now is what is set", async () => {
  const e = await start("cdjview_zoom = 4 bars"); open(e); down(e, 3); push(e); step(e, 1); push(e);
  assert.ok(says(e).includes("CDJ View") && says(e).includes("MENU > Screen > CDJ View > Zoom") && says(e).includes("Now: 4 BARS"), says(e));
});

test("left out of the build: not in the guide", async () => {
  const e = await start("leave_out = radio, automix, arcade, vj view"); open(e);
  assert.ok(!says(e).includes("VJ View")); const seen = []; push(e); push(e);
  for (let last = ""; last !== page(e);) { last = page(e); seen.push(last); push(e); }
  assert.ok(seen.length > 50, `${seen.length}`);
  for (const word of ["Automix", "Radio", "Arcade", "VJ View"]) assert.ok(!seen.some((text) => text.includes(word)), `${word}: ${seen.find((text) => text.includes(word))}`);
});
