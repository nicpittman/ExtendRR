/* Studio reads the module declarations and device sources ExtendRR really has.
 * No generated fixture may hide drift between the registry, C and Configure.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { loadSourceSettings, parseSource, sourceFiles, parseModuleIndex } from "../js/config-source.js";
import { resolvePublicFile } from "../tools/site-files.mjs";

const ROOT = new URL("../../", import.meta.url);
const read = (path) => fs.readFileSync(new URL(path, ROOT), "utf8");

test("module declarations accept production positional and designated forms", () => {
  const parsed = parseSource({
    "old.c": 'const xrr_module xrr_mod_old = { "old_key", 1, init, poll, 1 };',
    "new.c": 'const xrr_module xrr_mod_new = { .name = "new_key", .def_on = 0, .dynamic = 1 };',
    "mixed.c": 'const xrr_module xrr_mod_mixed = { .dynamic = 1, .name = "mixed_key", .def_on = 1 };',
    "zero.c": 'const xrr_module xrr_mod_zero = { .name = "zero_key", .init = init, .poll = poll, .dynamic = 1 };',
  });
  for (const [key, fallback] of [["old_key", "on"], ["new_key", "off"], ["mixed_key", "on"], ["zero_key", "off"]]) {
    assert.equal(parsed.get(key)?.module, true, key);
    assert.equal(parsed.get(key)?.fallback, fallback, key);
  }
});

test("source discovery includes every device SRCS assignment", () => {
  const files = sourceFiles('SRCS="src/core/a.c src/mods/one/one.c"\nSRCS="$SRCS src/mods/two/two.c"\n');
  assert.deepEqual(files, ["src/core/a.c", "src/mods/one/one.c", "src/mods/two/two.c"]);
});

test("the generated module index is the canonical Studio contract", () => {
  const index = parseModuleIndex(read("source/src/core/modules.json"));
  const registry = [...read("source/src/core/modules.c").matchAll(/^\s*&xrr_mod_(\w+),/gm)].map((match) => match[1]);
  assert.deepEqual(index.modules.map((module) => module.id), registry);
  const buildSources = [...read("source/src/generated_sources.sh").matchAll(/^SRCS="\$SRCS ([^"]+)"$/gm)].map((match) => match[1]);
  assert.deepEqual(index.sources, buildSources);
  for (const module of index.modules) assert.ok([0, 1].includes(module.default), module.id);
});

test("every registered module resolves to its real descriptor and default", () => {
  const registry = read("source/src/core/modules.c");
  const symbols = [...registry.matchAll(/^\s*&xrr_mod_(\w+),/gm)].map((match) => match[1]);
  const files = read("source/src/generated_sources.sh") ? sourceFiles(read("source/src/generated_sources.sh")) : sourceFiles(read("source/build.sh"));
  const parsed = parseSource(new Map(files.map((file) => [file, read(`source/${file}`)])));
  const descriptors = new Map();
  for (const file of files) for (const match of read(`source/${file}`).matchAll(/const xrr_module xrr_mod_(\w+)\s*=\s*\{([^;]+)\};/gs)) descriptors.set(match[1], match[2]);
  const field = (body, name, at) => {
    const parts = body.split(",").map((part) => part.trim());
    return (new RegExp(`\\.${name}\\s*=\\s*([^,]+)`).exec(body)?.[1] ?? (parts[0]?.startsWith(".") ? undefined : parts[at]))?.replace(/^"|"$/g, "").trim();
  };
  const missing = [];
  for (const symbol of symbols) {
    const body = descriptors.get(symbol);
    if (!body) { missing.push(`${symbol}: no descriptor`); continue; }
    const key = field(body, "name", 0), fallback = (field(body, "def_on", 1) ?? "0") === "1" ? "on" : "off";
    if (!parsed.get(key)?.module) missing.push(`${symbol}: ${key} is not a Studio module`);
    else if (parsed.get(key).fallback !== fallback) missing.push(`${symbol}: ${key} defaults to ${parsed.get(key).fallback}, not ${fallback}`);
  }
  assert.deepEqual(missing, []);
  assert.ok(symbols.length > 40, "read the actual registry, not an empty match");
});

test("Configure gets the settings of the source through the site's own list of files, not only from the folder", async () => {
  const root = fileURLToPath(ROOT);
  const through = (allowed) => async (url) => {
    const name = path.relative(root, fileURLToPath(url)).split(path.sep).join("/"), file = allowed(name);
    return file ? { ok: true, status: 200, text: async () => fs.readFileSync(file, "utf8") } : { ok: false, status: 404 };
  };
  const site = await loadSourceSettings(through((name) => resolvePublicFile(root, name)));
  const folder = await loadSourceSettings(through((name) => { const file = path.join(root, name); return fs.existsSync(file) ? file : null; }));
  assert.ok(site.size > 200, `only ${site.size} settings reach the page`);
  assert.deepEqual([...folder.keys()].filter((key) => !site.has(key) && !/^source\/tests/.test(folder.get(key).file ?? "")), [], "the site leaves out a file that has settings");
});
