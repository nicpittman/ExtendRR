/* The player's menu as Studio reads it (js/menu-tree.js): every row of the table has a place, and every way that README.md, ExtendRR.txt, the
 * guide's and Studio's own texts write leads to a row. After a merge: node studio/tools/menu-paths.mjs. Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import { menuTree, parseTreeOrder, GONE } from "../js/menu-tree.js";
import { FILES, loadMenu, moved, rewrite, wrongWays } from "../tools/menu-paths.mjs";

const HOME = new URL("../../", import.meta.url), read = (file) => fs.readFileSync(new URL(file, HOME), "utf8");
const menu = loadMenu(), { rows, tree } = menu;

test("every row of settings.c has a place in the menu; a new one stands at the end of its group", (t) => {
  const placed = new Set(tree.pages.flatMap((page) => page.rows.map(({ row }) => row)));
  assert.deepEqual(rows.filter((row) => !placed.has(row)).map(({ page, label }) => `${page}/${label}`), GONE);
  const named = new Set(parseTreeOrder(read("source/src/mods/menu/tree_order.h")).filter(({ what }) => what === "ROW").map(({ id }) => id));
  t.diagnostic(`no line in tree_order.h yet: ${rows.filter(({ page, label, key }) => !named.has(key) && !named.has(`${page}/${label}`) && !GONE.includes(`${page}/${label}`)).map(({ page, label }) => `${page}/${label}`).join(", ") || "none"}`);
  for (const page of tree.pages) assert.equal(new Set(page.rows.map(({ row }) => row)).size, page.rows.length, `${page.title}: a row twice`);
});

test("the ways that the texts write lead to a row", () => {
  /* diagnostics-texts.js is made from the log lines (tools/log-texts.mjs): it has them as they are, with quotes and signs around them */
  const js = fs.readdirSync(new URL("studio/js", HOME)).filter((file) => file.endsWith(".js")).map((file) => `studio/js/${file}`);
  for (const file of [...FILES, ...js.filter((name) => !/menu-tree|story|config-details|diagnostics-texts/.test(name)), "studio/sim/hints.js"]) assert.deepEqual(wrongWays(read(file), menu), [], file);
});

test("the old way is rewritten, and a second time changes nothing", () => {
  const now = rewrite("**Menu > More > Display > Keys**: x. More > Effects > EQ and knobs > EQ curve, menu > More > Tempo and practice > Tempo glide: 16", menu);
  assert.equal(now, "**Menu > Screen > Key names**: x. Menu > FX and EQ > EQ and knobs > EQ curve, menu > Decks > Tempo and practice > Tempo glide: 16"); assert.equal(rewrite(now, menu), now);
});

test("a way of an earlier order becomes the way of the same row now", () => {
  const before = { rows, tree: menuTree('AT(PG_MAIN, "")\nROW("MODS/Waveform", "Waveform colour", NULL)\nROW("More.../Effects", "Effects", NULL)\nAT(PG_FX, "More.../Effects")\nROW("Effects/EQ and knobs", NULL, NULL)', rows) };
  assert.equal(moved("Menu > Waveform colour: BASS, or **MENU > Effects > EQ and knobs > AUX knob**", before, menu), "Menu > Screen > Waveform colour: BASS, or **MENU > FX and EQ > EQ and knobs > AUX knob**");
});
