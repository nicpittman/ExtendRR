/* Configure calls a choice what the player's menu calls it, also where ExtendRR.txt has another word (js/config-derived.js choiceWord).
 * Compared with the menu itself: the C code in menu.wasm. Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { choiceWord, deriveSetting } from "../js/config-derived.js";
import { parseMenuRows } from "../js/feature-table.js";
import { KEY, SHIPPED, boot, menuRow, press, source } from "./fixtures/sim.mjs";

const rows = parseMenuRows(source("mods/menu/settings.c"));

test("the view's choices are Stock, CDJ View and VJ View, as on the player", () => {
  const menu = rows.find((row) => row.key === "view"), spec = deriveSetting("view", { menu, value: "cdj view" });
  assert.deepEqual(spec.values.map((value) => spec.labels[value]), ["Stock", "CDJ View", "VJ View"]);
  assert.equal(spec.values[0], "player", "the word in the file stays");
});

test("every word that differs from the file is the one the player's menu shows", async () => {
  for (const [key, label] of [["view", "View"], ["vj_tracks", "Songs in VJ View"], ["club_lock", "Lock settings"]]) {
    const row = rows.find((one) => one.key === key);
    for (const value of row.choices) {
      const e = await boot("", { config: `${SHIPPED.replace(new RegExp(`^#? ?${key} = .*$`, "gm"), "").replace(/^splash = .*$/m, "splash = instant")}\n${key} = ${value}\n`, asIs: true, tips: false });
      e.step(1500); press(e, KEY.MENU); e.step(400);
      assert.ok(menuRow(e, label) || menuRow(e, row.label), `${key}: its row is in the menu`); e.step(300);
      const texts = e.menu.texts().map(({ text }) => text.trim());
      assert.ok(texts.includes(choiceWord(key, value).toUpperCase()), `${key} = ${value}: ${choiceWord(key, value)}, the menu has ${texts.join(" / ")}`);
    }
  }
});
