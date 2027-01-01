/* Keeps a test from filling the computer's memory. Loaded by fixtures/sim.mjs and by tools/run-tests.mjs, so it also holds when one file is run by hand.
 *
 * 1. Short errors. When node:assert fails it lists both values line by line and compares the lines. For one 800 x 480 screen that takes over 6 GB
 *    within a second. Here two large values are compared without a list, and the error says how many places differ and where the first one is.
 * 2. A limit. A second thread watches the memory of the whole process, also while a test never gives way, and ends the process over the limit.
 *    STUDIO_TEST_MB=<megabytes> sets another limit, 0 none.
 * Copyright (C) 2026 Nic Pittman and contributors.
 * GPL-3.0-or-later.
 */
import assert from "node:assert/strict";
import { syncBuiltinESMExports } from "node:module";
import { isDeepStrictEqual } from "node:util";
import { Worker, isMainThread } from "node:worker_threads";

export const MOST_ENTRIES = 2000, MOST_LETTERS = 20000, LIMIT_MB = 1536;

/** More entries or letters than an error message can hold? Stops looking as soon as it is. */
export function large(value) {
  let entries = 0, letters = 0;
  const seen = new Set();
  const look = (one) => {
    if (typeof one === "string") letters += one.length;
    else if (one && typeof one === "object" && !seen.has(one)) {
      seen.add(one);
      if (ArrayBuffer.isView(one) || one instanceof ArrayBuffer) entries += one.length ?? one.byteLength;
      else if (one instanceof Map || one instanceof Set) { entries += one.size; if (entries <= MOST_ENTRIES) for (const part of one instanceof Map ? one.entries() : one) if (look(part)) break; }
      else { const keys = Object.keys(one); entries += keys.length; if (entries <= MOST_ENTRIES) for (const key of keys) if (look(one[key])) break; }
    }
    return entries > MOST_ENTRIES || letters > MOST_LETTERS;
  };
  return look(value);
}

/** What a large value is, in a few words. */
function short(value) {
  if (!large(value)) return value;
  if (typeof value === "string") return `a text of ${value.length} letters`;
  if (Array.isArray(value) || ArrayBuffer.isView(value)) return `${value.constructor.name} of ${value.length ?? value.byteLength}`;
  if (value.pixels) return `the picture ${value.name ?? ""} (${value.w} x ${value.h})`;
  return `${value.constructor?.name ?? "Object"} with ${Object.keys(value).slice(0, 8).join(", ")}`;
}

/** Where two large values part: only for texts and lists, which is what pictures are. */
function parting(a, b) {
  const listed = (one) => typeof one === "string" || Array.isArray(one) || (ArrayBuffer.isView(one) && one.length !== undefined);
  if (!listed(a) || !listed(b) || typeof a !== typeof b) return "";
  const length = Math.max(a.length, b.length);
  let places = 0, first = -1;
  for (let i = 0; i < length; i += 1) if (a[i] !== b[i] && !isDeepStrictEqual(a[i], b[i])) { places += 1; if (first < 0) first = i; }
  const at = (one) => (typeof one === "string" ? JSON.stringify(one.slice(first, first + 40)) : String(short(one[first])).slice(0, 80));
  return places ? `; ${places} of ${length} differ, the first at ${first}: ${at(a)}, expected ${at(b)}` : "";
}

const CHECKS = {
  equal: [Object.is, "is not"], notEqual: [(a, b) => !Object.is(a, b), "is the same as"],
  deepEqual: [isDeepStrictEqual, "is not"], notDeepEqual: [(a, b) => !isDeepStrictEqual(a, b), "is the same as"],
};
const ALSO = { equal: "strictEqual", notEqual: "notStrictEqual", deepEqual: "deepStrictEqual", notDeepEqual: "notDeepStrictEqual" };

for (const [name, [holds, words]] of Object.entries(CHECKS)) {
  const original = assert[name];
  if (original.short) continue;                                       /* loaded twice */
  const check = function (actual, expected, message) {
    if (arguments.length < 2 || !(large(actual) || large(expected))) return original.apply(assert, arguments);
    if (holds(actual, expected)) return undefined;
    if (message instanceof Error) throw message;
    const said = `${message ? `${message}: ` : ""}${String(short(actual)).slice(0, 200)} ${words} ${String(short(expected)).slice(0, 200)}${name === "equal" || name === "deepEqual" ? parting(actual, expected) : ""}`;
    throw new assert.AssertionError({ message: said, actual: short(actual), expected: short(expected), operator: ALSO[name], stackStartFn: check });
  };
  check.short = true;
  assert[name] = check; assert[ALSO[name]] = check;
}
syncBuiltinESMExports();

const limit = Number(process.env.STUDIO_TEST_MB ?? LIMIT_MB);
/* NODE_TEST_CONTEXT: a test file under node --test. The process that only starts the files is left alone. */
if (isMainThread && limit > 0 && !globalThis.studioTestGuard && (process.env.NODE_TEST_CONTEXT || /\.test\.js$/.test(process.argv[1] ?? ""))) {
  const watch = `
    const { workerData } = require("node:worker_threads"), fs = require("node:fs");
    setInterval(() => {
      const mb = process.memoryUsage.rss() / 1048576;
      if (mb < workerData.limit) return;
      try { fs.writeSync(2, "MEMORY: " + workerData.file + " took " + Math.round(mb) + " MB, the limit is " + workerData.limit + " MB. Stopped. STUDIO_TEST_MB=<megabytes> sets another limit.\\n"); } catch {}
      process.kill(process.pid, "SIGKILL");
    }, 50);`;
  const file = (process.argv[1] ?? "a test").split(/[\\/]/).pop();
  globalThis.studioTestGuard = new Worker(watch, { eval: true, workerData: { limit, file }, stdout: false, stderr: false });
  globalThis.studioTestGuard.unref();
}
