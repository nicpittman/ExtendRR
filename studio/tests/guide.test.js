/* The guide in Studio is the player's: js/guide-table.js reads source/src/mods/guide/guide_text.c. Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import { parseGuide, loadGuide } from "../js/guide-table.js";
import { parseMenuRows } from "../js/feature-table.js";
import { menuTree } from "../js/menu-tree.js";

const read = (file) => fs.readFileSync(new URL(`../../source/src/mods/${file}`, import.meta.url), "utf8");
const text = read("guide/guide_text.c"), menu = read("menu/settings.c"), buttons = read("menu/buttons.c"), order = read("menu/tree_order.h"), features = fs.readFileSync(new URL("../../source/src/core/features.c", import.meta.url), "utf8"), guide = parseGuide(text, menu, buttons, order, features);
const entries = guide.flatMap((chapter) => chapter.entries);

test("a small table: strings in pieces, comments, features, ways", () => {
  const code = 'const guide_chapter xrr_guide_chapters[] = {\n { "A", "one" }, { "B", "none" },\n { 0 }\n};\nconst guide_entry xrr_guide_text[] = {\n /* { "x" } */\n { "A", "T, \\"q\\"", "", "More.../Info",\n "One.\\n" "Two {More.../Info}.", "* SHIFT + A: does it.\\n[radio] Plain.\\n[FLAC] is the badge, not a feature tag.\\n{No/Row} is not there.", "" },\n { "A", "Gone", "", "No/Row", "x.", "", "" },\n { 0 }\n};';
  const [chapter, ...others] = parseGuide(code, menu, "", order, features);
  assert.deepEqual([others.length, chapter.entries.length, chapter.entries[0].title], [0, 1, 'T, "q"']);
  assert.deepEqual(chapter.entries[0].what.map(({ words }) => words), ["One.", "Two MENU > Setup and help > Info."]);
  assert.deepEqual(chapter.entries[0].use, [{ button: "SHIFT + A", words: "does it." }, { button: "", words: "Plain." }]);
});
test("the player's guide: every chapter and every entry of it", () => {
  assert.equal(guide.length, 12); assert.deepEqual([guide[0].name, guide[0].entries.length, guide[1].name], ["I want to ...", 12, "Start here"]);
  assert.equal(guide[0].entries[0].use[2].button, "HOLD BROWSE", "a button by what it does");
  const inFile = (text.match(/^ {4}\{ "[^"]+", "[^"]+", "[^"]*", "[^"]*",/gm) ?? []).length;
  assert.ok(entries.length > 80 && entries.length <= inFile, `${entries.length} of ${inFile}`);
  assert.equal(new Set(entries.map(({ id }) => id)).size, entries.length, "an address for each");
  assert.ok(entries.some(({ title, what }) => title === "Show the file type" && what.some(({ words }) => words.includes("Shows [FLAC] beside the title"))), "the literal [FLAC] badge stays in the guide");
  assert.ok(entries.some(({ title, use }) => title === "Put an effect on it" && use.some(({ button }) => button === "SHIFT + COLOR FX")), "[fx page] remains a feature tag");
  for (const entry of entries) for (const { button, words } of [...entry.what, ...entry.use, ...entry.out]) assert.ok(words && !/[{}\\]|^\*/.test(button + words.replaceAll("[FLAC]", "FLAC")), `${entry.title}: ${words}`);
});
test("the way to a row is the player's", () => {
  const { path } = menuTree(order, parseMenuRows(menu));
  assert.equal(path("CDJ View/Zoom"), "MENU > Screen > CDJ View > Zoom"); assert.equal(path("Auto/Change"), "MENU > Radio and Automix > Transition", "under the name that stands there");
  assert.equal(path("EQ and knobs/EQ curve"), "MENU > FX and EQ > EQ and knobs > EQ curve");
  assert.equal(path("MODS/Screen"), "MENU > View"); assert.equal(path("No/Row"), null);
});
test("it cannot load: an error in words", async () => {
  await assert.rejects(loadGuide(async () => ({ ok: false, status: 404 })), /Could not load guide\/guide_text\.c \(HTTP 404\)/);
});
