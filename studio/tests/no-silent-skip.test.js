/* A test that skips itself says that this version has no such feature. That must be true: 47 tests (song list, guide, tour, Up Next) skipped for days,
 * because they looked for their C file in source/build.sh after the list had moved to source/src/generated_sources.sh.
 * Whoever takes a module or a file out takes its tests out too, or the name here.
 *
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import { hasModule, hasSource } from "./fixtures/sim.mjs";

const here = new URL("./", import.meta.url), own = "no-silent-skip.test.js";
const files = fs.readdirSync(here).filter((name) => name.endsWith(".test.js") && name !== own).map((name) => [name, fs.readFileSync(new URL(name, here), "utf8")]);
const asked = (word) => files.flatMap(([name, text]) => [...text.matchAll(new RegExp(`\\b${word}\\("([^"]+)"\\)`, "g"))].map((found) => [name, found[1]]));

test("every module and every C file that a test asks for is in this checkout: nothing skips itself unseen", () => {
  const modules = asked("hasModule"), sources = asked("hasSource");
  assert.ok(modules.length > 30 && sources.length > 10, `the names were found in the tests: ${modules.length} and ${sources.length}`);
  assert.deepEqual([...modules.filter(([, name]) => !hasModule(name)), ...sources.filter(([, name]) => !hasSource(name))], []);
});

test("no test looks for a C file in build.sh: the list is in src/generated_sources.sh, hasSource() reads it", () => {
  assert.deepEqual(files.filter(([, text]) => /\.test\(source\("\.\.\/build\.sh"\)\)/.test(text)).map(([name]) => name), []);
});
