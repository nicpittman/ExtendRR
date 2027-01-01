#!/usr/bin/env node
/*
 * ExtendRR Studio: which test files a change touches. Used by `make quick` (source/tools/test.sh).
 *
 *   printf '%s\n' studio/js/config.js README.md | node tools/touched.mjs      names of the changed files, from the root of the repository
 *
 * Prints one line for each test file: its name, a tab, and why. A test is touched when the changed file
 *   1. is the test, or anything it imports, however far down (also import("...") and new URL("...", import.meta.url));
 *   2. is named in it or in a helper of the tests that it imports: "features.c" is enough, whatever the path before it;
 *   3. may be read by it without its name standing there: the test, or its helper, lists folders, starts programs or puts names together.
 * 3 is the case of doubt: those run for every change that is not covered by 1 or 2 alone. What fixtures/sim.mjs does only when asked counts only for tests that ask.
 *
 * Copyright (C) 2026 Nic Pittman and contributors.
 * GPL-3.0-or-later.
 */
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "../..");
const IMPORTED = /(?:\bfrom\s*|\bimport\s*\(?\s*|\bnew URL\(\s*)["'`](\.{1,2}\/[^"'`$]*)["'`]/g;
/* reads a folder, starts a program, or has a path that is worked out while it runs (also through source() of fixtures/sim.mjs) */
const DOUBT = /\bsource\(\s*[^"'\s)]|\breaddir(?:Sync)?\b|\b(?:spawn|spawnSync|execFile|execFileSync|execSync|fork)\b|\b(?:readFile|readFileSync|existsSync|createReadStream|statSync)\(\s*(?!new URL\(\s*["'][^"']*["']|["'])/;

/* Only the name of the root is taken from the test server, and it is not started. */
const ONLY_ROOT = /^import \{ REPO_ROOT \} from ["'][^"']*static-server\.mjs["'];?$/m;

/** Every test runs through these. */
const ALL = ["studio/tests/fixtures/guard.mjs", "studio/tools/run-tests.mjs", "studio/package.json"];

/** Every file under the root that a test is made of. */
export function parts(file, read = (name) => fs.readFileSync(path.join(ROOT, name), "utf8")) {
  const seen = new Map(), look = (name) => {
    if (seen.has(name)) return;
    let text; try { text = read(name); } catch { return; }             /* a folder, or not there: not something it is made of */
    seen.set(name, text);
    if (/\.m?js$/.test(name)) for (const [, to] of text.matchAll(IMPORTED)) look(path.posix.join(path.posix.dirname(name), to));
  };
  look(file); return seen;
}

/** The parts of the shared helper that only some tests use, each with what it is called. The rest of it reads files by their name. */
const ASKED = [/^export const hasSettingsPage[^\n]*\n/m, /^export async function buildMenu[\s\S]*?\n}\n/m];
const helper = (text, test) => ASKED.reduce((left, one) => { const name = /export (?:const|async function) (\w+)/.exec(one.exec(left)?.[0] ?? "")?.[1]; return name && !new RegExp(`\\b${name}\\b`).test(test) ? left.replace(one, "") : left; }, text);

/** Why this change touches this test, or null. */
export function why(test, changed, seen = parts(test)) {
  if (ALL.includes(changed)) return `${changed} is part of every test`;
  if (seen.has(changed)) return changed === test ? "changed" : `uses ${changed}`;
  const server = [...seen.values()].some((text) => /static-server\.mjs["']/.test(text.replace(ONLY_ROOT, "")));
  const own = [...seen].filter(([name]) => /^studio\/(tests|tools)\//.test(name) && (server || !name.endsWith("/static-server.mjs"))).map(([name, text]) => [name, name === test ? text : helper(text, seen.get(test))]);
  const base = path.posix.basename(changed), named = own.find(([, text]) => text.includes(base));
  if (named) return `${named[0]} names ${base}`;
  const doubt = own.find(([, text]) => DOUBT.test(text.replace(/^import .*$/gm, "").replace(/^export const source = .*$/m, "")));
  return doubt ? `not sure: ${doubt[0]} may read ${changed}` : null;
}

if (process.argv[1] && import.meta.url === pathToFileURL(fs.realpathSync(process.argv[1])).href) {
  const changed = fs.readFileSync(0, "utf8").split("\n").filter(Boolean);
  for (const name of fs.readdirSync(path.join(ROOT, "studio/tests")).filter((file) => file.endsWith(".test.js")).sort()) {
    const test = `studio/tests/${name}`, seen = parts(test), reason = changed.map((file) => why(test, file, seen)).filter(Boolean).sort((a, b) => a.startsWith("not sure") - b.startsWith("not sure"))[0];
    if (reason) console.log(`${name}\t${reason}`);
  }
}
