/* START-HERE.txt, the one screen beside autoexec.bin (source/config): it fits on a screen, it goes into the package, and it names the
 * buttons as the player's own table does. And whatever the guide and the tips call by "=..." is in that table.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import { buttonNames } from "../js/button-names.js";
import { EXTENDRR_ENTRIES } from "../js/releases.js";

const read = (file) => fs.readFileSync(new URL(`../../source/${file}`, import.meta.url), "utf8");
const text = read("config/START-HERE.txt"), named = buttonNames(read("src/mods/menu/buttons.c"));

test("one screen, plain letters", () => {
  const lines = text.trimEnd().split("\n");
  assert.ok(lines.length <= 45, `${lines.length} lines`); assert.ok(Math.max(...lines.map((line) => line.length)) <= 76);
  assert.match(text, /^[\x20-\x7e\n]*$/); assert.doesNotMatch(text, /RRMOD|--/);      /* no OLD_NAME */
});
test("the buttons are the player's", () => {
  for (const [does, button] of [["The song list", "BROWSE"], ["Switch screen", "SHIFT + TURN"], ["FX page", "SHIFT + COLOR FX"], ["What SHIFT does here", "HOLD SHIFT"],
    ["The menu", "MENU"], ["Close, again: stock decks", "SHIFT + BACK"], ["All mods off, again: on", "HOLD both SHIFT"]]) {
    assert.equal(named(does), button, does); assert.ok(text.includes(`\n  ${button} `), `START-HERE.txt: ${button}`);
  }
  assert.equal(named("No such thing"), null);
});
test("the guide and the tips ask for buttons that there are", () => {
  let asked = 0;
  for (const file of ["guide/guide_text.c", "tips/tips_text.c"]) for (const [, list] of read(`src/mods/${file}`).replace(/\/\*[\s\S]*?\*\//g, "").matchAll(/["{]=([^"}]+)["}]/g)) for (const does of list.split("|")) { asked += 1; assert.ok(named(does), `${file}: ${does}`); }
  assert.ok(asked > 30, `${asked}`);
});
test("it is in the package", () => assert.equal(read("tools/make_release_zip.sh").match(/START-HERE\.txt/g)?.length, 3));
test("Studio expects just the files that the package has", () => {
  const [, packed] = /^names = \(([^)]+)\)$/m.exec(read("tools/make_release_zip.sh"));
  assert.deepEqual([...packed.matchAll(/"([^"]+)"/g)].map(([, name]) => name), [...EXTENDRR_ENTRIES]);
});
