#!/usr/bin/env node
/*
 * ExtendRR Studio: all Node tests, with as many files side by side as this computer has room for.
 *
 *   node tools/run-tests.mjs                 every tests/*.test.js
 *   node tools/run-tests.mjs cdjview menu    the files with one of these words in their name
 *
 * STUDIO_TEST_JOBS=<n>          files side by side (default: by processors and memory)
 * STUDIO_TEST_MB=<megabytes>    the most one file may take before it is stopped (tests/fixtures/guard.mjs)
 *
 * Copyright (C) 2026 Nic Pittman and contributors.
 * GPL-3.0-or-later.
 */
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { spawn } from "node:child_process";
import { fileURLToPath, pathToFileURL } from "node:url";

const studio = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..");
const FILE_MB = 700;                                    /* what the largest file takes, with room to spare */

/** Files side by side: one processor stays free, and half of the memory stays with everything else. */
export function jobs({ processors = os.availableParallelism(), memoryMb = memory() } = {}) {
  return Math.max(1, Math.min(processors - 1, Math.floor(memoryMb / 2 / FILE_MB)));
}

/** This computer's memory, or the container's share of it. */
function memory() {
  const own = os.totalmem(), share = process.constrainedMemory?.() || own;
  return Math.min(own, share) / 1048576;
}

/** The test files with one of these words in their name; all of them without a word. */
export function chosen(words, names = fs.readdirSync(path.join(studio, "tests"))) {
  const files = names.filter((name) => name.endsWith(".test.js")).sort();
  const wanted = words.map((word) => path.basename(word).replace(/\.test\.js$/, ""));
  return wanted.length ? files.filter((name) => wanted.some((word) => name.includes(word))) : files;
}

if (process.argv[1] && import.meta.url === pathToFileURL(fs.realpathSync(process.argv[1])).href) {
  const files = chosen(process.argv.slice(2)), side = Number(process.env.STUDIO_TEST_JOBS) || jobs();
  if (!files.length) { console.error(`No test file with ${process.argv.slice(2).join(" or ")} in its name.`); process.exit(2); }
  console.log(`${files.length} test files, ${side} side by side.`);
  const guard = pathToFileURL(path.join(studio, "tests/fixtures/guard.mjs")).href;
  const run = spawn(process.execPath, ["--import", guard, "--test", `--test-concurrency=${side}`, ...files.map((name) => path.join("tests", name))], { cwd: studio, stdio: "inherit" });
  for (const signal of ["SIGINT", "SIGTERM"]) process.on(signal, () => run.kill(signal));
  run.on("exit", (code, signal) => process.exit(signal ? 1 : code));
}
