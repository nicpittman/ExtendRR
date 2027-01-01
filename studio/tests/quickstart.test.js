/* The quickstart: docs/QUICKSTART.md and the first page of Studio say the same, it stays short, and what it says is so: its buttons are in
 * the player's own table, its files are those of the package, and what one sees first is what ExtendRR.txt sets.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import { buttonNames } from "../js/button-names.js";
import { ROOT_FILES } from "../js/install-plan.js";
import { SUPPORTED_FIRMWARE } from "../js/releases.js";
import { plainText, renderMarkdown } from "../js/markdown.js";
import { quickstartHtml, routeOf, withQuickstart } from "../tools/quickstart.mjs";
import { manualText } from "./fixtures/manual.mjs";

const read = (name) => fs.readFileSync(new URL(`../../${name}`, import.meta.url), "utf8");
const source = read("docs/QUICKSTART.md"), page = read("studio/index.html"), html = quickstartHtml(source);

test("the first page has docs/QUICKSTART.md, word for word", () => {
  assert.ok(withQuickstart(page, source) === page, "docs/QUICKSTART.md or tools/quickstart.mjs has changed: run node studio/tools/quickstart.mjs");
  assert.equal(withQuickstart(page, source.replace("## 1. What you need", "## 1. What it takes")) === page, false, "a change is seen");
  assert.match(page.slice(0, page.indexOf('id="features-title"')), /href="#discover\/quickstart"/, "the opening leads to it");
  assert.throws(() => withQuickstart("<html></html>", source), /lost the marks/);
});

test("it stays short: a handful of steps, a few short lines each", () => {
  const steps = source.split(/^## /m).slice(1);
  assert.ok(steps.length <= 7, `${steps.length} parts`);
  for (const step of steps) {
    const words = plainText(step.replace(/<!--[^]*?-->|!\[.*\)/g, "")).split(/\s+/).filter(Boolean).length;
    assert.ok(words <= 65, `${step.split("\n")[0]}: ${words} words. Say it shorter, and link to the manual for the rest`);
  }
});

test("its buttons are the player's, and do what it says", () => {
  const named = buttonNames(read("source/src/mods/menu/buttons.c"));
  for (const [does, button] of [["The song list", "BROWSE"], ["The menu", "MENU"], ["Switch screen", "SHIFT + TURN"], ["FX page", "SHIFT + COLOR FX"], ["What SHIFT does here", "HOLD SHIFT"],
    ["Close, again: stock decks", "SHIFT + BACK"], ["All mods off, again: on", "HOLD both SHIFT"]]) {
    assert.equal(named(does), button, does); assert.ok(source.includes(`**${button}**`), button);
  }
});

test("the firmware, the files and the first screen are those that are shipped", () => {
  const settings = read("source/config/ExtendRR.txt");
  assert.ok(source.includes(`**firmware ${SUPPORTED_FIRMWARE}**`)); assert.match(source, /FAT32/);
  for (const file of ["autoexec.bin", "ExtendRR.txt"]) { assert.ok(ROOT_FILES.includes(file), file); assert.ok(source.includes(`\`${file}\``), file); }
  for (const line of [/^start = extendrr\b/m, /^view = cdj view\b/m, /^cdjview_layout = stacked\b/m, /^browser = mods\b/m]) assert.match(settings, line, "steps 4 and 5 describe the player as it is shipped");
  assert.match(source, /beta/); assert.match(source, /Only stock settings that you change in \*\*Player settings\*\* stay/);
});

test("every link leads somewhere, on GitHub and in Studio", () => {
  const ids = new Set(renderMarkdown(manualText()).headings.map(({ id }) => id));
  const routes = [...html.matchAll(/data-route="([^"]+)"/g)].map(([, route]) => route);
  assert.ok(routes.length >= 4);
  for (const route of routes) {
    if (route.startsWith("learn/manual/")) assert.ok(ids.has(route.slice("learn/manual/".length)), `${route}: the manual has no such heading`);
    else assert.match(route, /^(?:install|simulate(?:\/browser)?)$/);
  }
  for (const [, file] of source.matchAll(/\]\(\.\.\/([\w./-]+)/g)) assert.ok(fs.existsSync(new URL(`../../${file}`, import.meta.url)), file);
  assert.throws(() => routeOf("https://example.com/"), /no|only headings/);
});
