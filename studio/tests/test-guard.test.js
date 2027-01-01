/* The tests' own safety (fixtures/guard.mjs, tools/run-tests.mjs): a check that fails on a whole screen says so in a few words, and no test can fill the memory.
 * Copyright (C) 2026 Nic Pittman and contributors.
 * GPL-3.0-or-later.
 */
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { spawnSync } from "node:child_process";
import { large, MOST_ENTRIES } from "./fixtures/guard.mjs";
import { chosen, jobs } from "../tools/run-tests.mjs";

const failure = (run) => { try { run(); } catch (error) { return error; } return null; };
const screen = (change = 0) => { const pixels = new Uint16Array(800 * 480).fill(7); for (let i = 0; i < change; i += 1) pixels[i * 3 + 5] = 9; return pixels; };

test("two screens that differ: a short error, quickly, with where they part", () => {
  const before = process.memoryUsage.rss(), start = performance.now();
  const error = failure(() => assert.deepEqual(screen(1000), screen(), "the same picture"));
  assert.ok(error instanceof assert.AssertionError);
  assert.match(error.message, /^the same picture: .*1000 of 384000 differ, the first at 5: 9, expected 7$/m);
  assert.ok(!large(error.actual) && !large(error.expected), "the error does not carry the pictures along");
  assert.ok(performance.now() - start < 2000 && process.memoryUsage.rss() - before < 200 * 1048576);
});

test("a view where none should be, long texts and the opposite checks are short as well", () => {
  const view = { name: "cdjview", w: 800, h: 480, pixels: screen() };
  assert.match(failure(() => assert.equal(view, null)).message, /the picture cdjview \(800 x 480\) is not null/);
  assert.match(failure(() => assert.equal(screen().join(), screen(1).join())).message, /1 of 767999 differ/);
  assert.match(failure(() => assert.notDeepEqual(screen(), screen())).message, /is the same as/);
  assert.equal(failure(() => { assert.deepEqual(screen(), screen()); assert.notDeepEqual(screen(), screen(1)); assert.deepEqual({ view }, { view: structuredClone(view) }); }), null, "large values that are right pass");
});

test("small values keep Node's own error, and an error of one's own is thrown as it is", () => {
  const error = failure(() => assert.deepEqual({ a: [1, 2] }, { a: [1, 3] }));
  assert.match(error.message, /strictly deep-equal/); assert.deepEqual(error.actual, { a: [1, 2] });
  const own = new RangeError("mine");
  assert.equal(failure(() => assert.deepEqual(screen(1), screen(), own)), own);
  assert.ok(!large(Array(MOST_ENTRIES).fill(0)) && large(Array(MOST_ENTRIES + 1).fill(0)));
  const ring = { name: "ring" }; ring.self = ring; assert.ok(!large(ring), "a value that holds itself ends");
});

test("a test that never gives way and takes all the memory is stopped, and says so", () => {
  const folder = fs.mkdtempSync(path.join(os.tmpdir(), "extendrr-guard-")), file = path.join(folder, "runaway.test.js");
  try {
    fs.writeFileSync(file, `const all = []; for (;;) all.push(new Uint8Array(1 << 22).fill(1));\n`);
    const env = { ...process.env, STUDIO_TEST_MB: "300" }; delete env.NODE_TEST_CONTEXT;
    const run = spawnSync(process.execPath, ["--import", new URL("./fixtures/guard.mjs", import.meta.url).href, file], { env, encoding: "utf8", timeout: 60000 });
    assert.notEqual(run.status, 0); assert.match(run.stderr, /MEMORY: runaway\.test\.js took \d+ MB, the limit is 300 MB/);
  } finally { fs.rmSync(folder, { recursive: true, force: true }); }
});

test("files side by side: by the memory and the processors, never none", () => {
  assert.equal(jobs({ processors: 8, memoryMb: 2048 }), 1);
  assert.equal(jobs({ processors: 8, memoryMb: 8192 }), 5);
  assert.equal(jobs({ processors: 4, memoryMb: 65536 }), 3);
  assert.equal(jobs({ processors: 1, memoryMb: 1024 }), 1);
  assert.deepEqual(chosen(["cdj", "tests/menu.test.js"], ["cdjview.test.js", "menu.test.js", "x.test.js", "cdj.mjs"]), ["cdjview.test.js", "menu.test.js"]);
});
