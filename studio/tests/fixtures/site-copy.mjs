/*
 * Test helper: a temporary copy of the files a clean checkout would hold (what
 * Git tracks or would add), and a made-up ExtendRR feature to put into it. The
 * repository itself is only read.
 */
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { execFileSync } from "node:child_process";
import { REPO_ROOT } from "../static-server.mjs";
import { builtToolFiles } from "../../tools/site-files.mjs";

/** Repository files as a clean checkout has them: ignored build output and local tools are left out. */
export function checkoutFiles() {
  const list = execFileSync("git", ["ls-files", "-z", "--cached", "--others", "--exclude-standard"], { cwd: REPO_ROOT, encoding: "utf8", maxBuffer: 1 << 26 });
  return [...new Set([...list.split("\0"), ...builtToolFiles(REPO_ROOT)])].filter((name) => name && fs.statSync(path.join(REPO_ROOT, name), { throwIfNoEntry: false })?.isFile());
}

/** Copy the checkout to a new temporary folder. Returns { root, remove() }. */
export function copySite() {
  const root = fs.mkdtempSync(path.join(os.tmpdir(), "extendrr-studio-"));
  for (const name of checkoutFiles()) {
    const target = path.join(root, name);
    fs.mkdirSync(path.dirname(target), { recursive: true });
    fs.copyFileSync(path.join(REPO_ROOT, name), target);
  }
  return { root, remove: () => fs.rmSync(root, { recursive: true, force: true }) };
}

const FEATURES_C = "source/src/core/features.c";
const LOOPER_C = `#include "xrr.h"
static int start(void) {
    const char *size = xrr_cfg("looper_size");
    int mix = num("looper_mix", 40, 0, 100);
    int on = xrr_cfg_on("looper_debug", 0);   /* bench: log every loop */
    return xrr_cfg_on("looper", 1);
}
const xrr_module xrr_mod_looper = { .name = "looper", .def_on = 1, .init = start };
`;
const HIDDEN_C = `#include "xrr.h"
const xrr_module xrr_mod_phaser = { .name = "phaser", .init = start };
`;

/**
 * Add a made-up release to a copy: a module with settings in ExtendRR.txt, an
 * experimental module that is only in the C source, a README section, a
 * feature-table row and a RESULT. Nothing under studio/ changes.
 */
export function addMadeUpFeature(root) {
  const edit = (name, change) => {
    const file = path.join(root, name);
    const before = fs.readFileSync(file, "utf8");
    const after = change(before);
    if (after === before) throw new Error(`addMadeUpFeature: ${name} has changed shape; adjust tests/fixtures/site-copy.mjs`);
    fs.writeFileSync(file, after);
  };
  const add = (name, text) => {
    fs.mkdirSync(path.dirname(path.join(root, name)), { recursive: true });
    fs.writeFileSync(path.join(root, name), text);
  };
  add("source/src/mods/looper/looper.c", LOOPER_C);
  add("source/src/mods/phaser/phaser.c", HIDDEN_C);
  if (fs.existsSync(path.join(root, "source/src/generated_sources.sh"))) {
    const indexPath = path.join(root, "source/src/core/modules.json");
    const index = JSON.parse(fs.readFileSync(indexPath, "utf8"));
    for (const [id, key, source] of [["looper", "looper", "src/mods/looper/looper.c"], ["phaser", "phaser", "src/mods/phaser/phaser.c"]]) {
      index.modules.push({ id, key, default: id === "looper" ? 1 : 0, description: id === "phaser" ? "a phaser on the mic" : `the ${id} experiment`, order: Math.max(...index.modules.map((module) => module.order)) + 10, note: "" });
      index.sources.push(source);
      fs.writeFileSync(path.join(root, `source/src/mods/${id}/module.json`), JSON.stringify({ version: 1, modules: [{ id, key, default: id === "looper" ? 1 : 0, description: id === "phaser" ? "a phaser on the mic" : `the ${id} experiment`, order: index.modules.at(-1).order, note: "" }], sources: [source], source_positions: { [source]: index.sources.length - 1 } }, null, 2) + "\n");
    }
    fs.writeFileSync(indexPath, JSON.stringify(index, null, 2) + "\n");
    execFileSync("python3", ["-I", path.join(root, "source/tools/gen_modules.py")], { cwd: root });
  } else edit("source/build.sh", (text) => text.replace(/^SRCS="/m, 'SRCS="src/mods/looper/looper.c src/mods/phaser/phaser.c '));
  // Where the source has a feature table, the module gets its line there, as a new module does.
  if (fs.existsSync(path.join(root, FEATURES_C))) {
    edit(FEATURES_C, (text) => text.replace(/^    \{ 0 \}$/m, '    { "looper", "Looper", "looper", "looper_size|looper_mix", "", "Hold a pad to repeat the last beats" },\n    { 0 }'));
  }
  edit("source/src/core/modules.c", (text) => text.replace(/^extern const xrr_module/m,
    "extern const xrr_module xrr_mod_phaser;    /* src/mods/phaser: a phaser on the mic */\nextern const xrr_module"));
  edit("source/config/defaults.txt", (text) => `${text.trimEnd()}

# --- Looper ---
# Loop roll: hold a pad to repeat the last beats. on / off
looper = on
# Loop length: short / medium / long
looper_size = medium
# How much of the loop you hear, 0-100
looper_mix = 40
`);
  execFileSync("python3", ["-I", path.join(root, "source/tools/gen_shipped.py")], { cwd: root });
  edit("FEATURES.md", (text) => text
    .replace(/^## Settings/m, "### Loop roll\n\nHold a pad to repeat the last beats. Let go to carry on.\n\n## Settings")
    .replace(/^\| Feature \|.*\n\|[-|]+\n/m, "$&| **Loop roll** | SHIFT + hold a pad |\n")
    .replace(/^\|\s*RESULT\s*\|.*\n\|[-| :]+\|\n/m, (head) => `${head}| \`LOOPER_WAIT\` | The looper waits for a beat. |\n`));
}
