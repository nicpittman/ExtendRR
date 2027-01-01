/* Credits: the whole licence can be read on the player, word for word as in the files, and only BACK leaves it.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { boot, press, menuRow, source, SHIPPED, KEY, OP } from "./fixtures/sim.mjs";

const file = (name) => readFileSync(new URL(`../../${name}`, import.meta.url), "utf8");
/** The words of a text without its layout: Markdown's marks, the rules between sections and the line ends are the file's, not the licence's. */
const words = (text) => text.replace(/source\//g, "").replace(/[`*#<>|_\-=[\]()]+/g, " ").split(/\s+/).map((word) => word.replace(/^[;:,.]+|[;:,.]+$/g, "")).filter(Boolean);
const parts = (name) => {
  const all = source("mods/menu/licence_text.c"), from = all.indexOf(`${name}[] = {`), text = all.slice(from, all.indexOf("\n};", from));
  assert.ok(from > 0, name);
  return [...text.matchAll(/\{ '[HST]',((?:\s*"(?:[^"\\]|\\.)*")+) \}/g)].map((m) => [...m[1].matchAll(/"((?:[^"\\]|\\.)*)"/g)].map((s) => JSON.parse(`"${s[1]}"`)).join(""));
};
const start = async (change = (text) => text) => { const e = await boot("", { config: change(SHIPPED.replace("splash = explode", "splash = off")), asIs: true }); e.step(1500); return e; };
const page = (e) => e.snapshot().menu.page, shown = (e) => e.menu.texts().map((t) => t.text).join(" ");
const turn = (e, n) => { e.key(KEY.KNOB, 0, OP.TURN, n); e.step(60); };
const open = async (change) => { const e = await start(change); press(e, KEY.MENU); assert.ok(menuRow(e, "Credits")); press(e, KEY.KNOB); e.step(300); assert.equal(page(e), "credits"); return e; };

test("the licence on the player is LICENSE, word for word", () => {
  assert.deepEqual(words(parts("xrr_licence").join(" ")), words(file("LICENSE")));
});

test("and every word of THIRD_PARTY_NOTICES.md is in the second one", () => {
  const have = new Set(words(parts("xrr_licences_other").join(" "))), missing = words(file("THIRD_PARTY_NOTICES.md").replace(/^# .*$/m, "")).filter((word) => !have.has(word));
  assert.deepEqual(missing, []);
});

for (const [size, change] of [["the whole screen", (text) => text], ["the small menu", (text) => text.replace(/^menu_size = .*$/m, "menu_size = small")]]) {
  test(`${size}: PUSH opens it, TURN goes to its end, PUSH goes on to the others and the names, BACK leaves`, async () => {
    const e = await open(change); assert.ok(shown(e).includes("Nic Pittman (pco2.io)"));
    press(e, KEY.KNOB); e.step(300); assert.match(shown(e), /GNU GENERAL PUBLIC LICENSE/); assert.match(shown(e), /(^| )0 %/);
    for (let i = 0; i < 1500 && !shown(e).includes("100 %"); i++) turn(e, 1);
    assert.match(shown(e), /100 %/); assert.match(shown(e), /lgpl|why-not/i);
    assert.deepEqual(e.menu.texts().filter((t) => t.cut).map((t) => t.text), []);
    e.step(15000); assert.equal(page(e), "credits", "nobody reads a licence in five seconds");
    press(e, KEY.KNOB); e.step(300); assert.match(shown(e), /work of others/);
    press(e, KEY.BACK); e.step(300); assert.equal(page(e), "credits"); assert.ok(shown(e).includes("Nic Pittman"));
    press(e, KEY.BACK); e.step(300); assert.equal(page(e), "help");
  });
}
