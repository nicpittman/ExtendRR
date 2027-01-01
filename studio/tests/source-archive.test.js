/*
 * The source archive of a packaged site (tools/pack-site.mjs, source.tar.gz): is everything in it that the build scripts take? The list
 * comes from the scripts themselves and from the #include lines, so a new file that is left out is found here.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import assert from "node:assert/strict";
import { execFileSync, spawnSync } from "node:child_process";
import fs from "node:fs";
import path from "node:path";
import test from "node:test";
import { fileURLToPath } from "node:url";
import zlib from "node:zlib";
import { isPublicSiteFile, resolveBuildSourceFile } from "../tools/site-files.mjs";

const ROOT = fileURLToPath(new URL("../../", import.meta.url));
const read = (file) => fs.readFileSync(path.join(ROOT, file), "utf8");
const inside = (file) => Boolean(resolveBuildSourceFile(ROOT, file));
const isFile = (file) => fs.statSync(path.join(ROOT, file), { throwIfNoEntry: false })?.isFile() ?? false;
const below = (dir, fits) => !fs.existsSync(path.join(ROOT, dir)) ? [] : fs.readdirSync(path.join(ROOT, dir), { recursive: true }).map((file) => `${dir}/${String(file).split(path.sep).join("/")}`).filter((file) => fits.test(file) && isFile(file));
/** A path of a script, with its * filled in. */
const expand = (name) => name.includes("*") ? below(path.posix.dirname(name).replace(/\/[^/]*\*.*$/, ""), new RegExp(`^${name.replace(/[.+]/g, "\\$&").replaceAll("*", "[^/]*")}$`)) : isFile(name) ? [name] : [];

/** Copied as a whole, patched, and built from there (source/tools/xz_sync.sh). */
const XZ = below("source/third_party/xz", /\.(?:c|h|patch)$/);
/** Every path a script names, seen from the folder it works in. */
function named(script, from) {
  const found = new Set(XZ);
  for (const [name] of read(script).replace(/"?\$\{?(?:xz|test_dir\/xz|B\/xz)\}?"?\//gi, "/").matchAll(/(?:\.\.\/)*(?:[\w.-]+\/)*[\w.*-]+\.(?:c|h|py|sh|mjs|txt|md|patch|json)\b/g)) for (const file of expand(path.posix.normalize(`${from}/${name}`))) found.add(file);
  return found;
}
/** Those files, and all they include. */
function withIncludes(files) {
  const todo = [...files], all = new Set();
  const places = ["source/src", "source", "source/third_party/xz/upstream", "studio/wasm", "studio/wasm/include"];
  while (todo.length) {
    const file = todo.pop();
    if (all.has(file)) continue;
    all.add(file);
    if (!/\.[ch]$/.test(file)) continue;
    for (const [, name] of read(file).matchAll(/^\s*#\s*include\s+["<]([\w./-]+)[">]/gm)) {
      const hit = [path.posix.dirname(file), ...places].map((dir) => path.posix.normalize(`${dir}/${name}`)).find(isFile);
      if (hit) todo.push(hit);                       /* the others are the compiler's own */
    }
  }
  return all;
}
const missing = (files) => [...files].filter((file) => !inside(file)).sort();

test("SA1: all that Studio's three wasm files are built from is in the source archive", () => {
  const scripts = ["studio/wasm/build-menu.sh", "studio/wasm/build-clip.sh", "studio/wasm/build-vj.sh"];
  const files = new Set([...scripts, "studio/wasm/generate.mjs", ...below("studio/wasm", /\.(?:c|h|sh|mjs)$/), ...below("source/src", /\.[ch]$/)]);
  for (const script of scripts) for (const file of named(script, "studio/wasm")) files.add(file);
  const all = withIncludes(files);
  for (const name of ["source/third_party/tjpgd/tjpgd_impl.c", "source/third_party/tjpgd/tjpgd.c", "source/third_party/tjpgd/tjpgd.h", "source/tools/clip/movie_enc.c", "source/third_party/xz/upstream/ui/layered_wave.c"]) assert.ok(all.has(name), `the build takes ${name}`);
  assert.deepEqual(missing(all), []);
  assert.ok(XZ.filter((file) => file.endsWith(".patch")).length >= 3, "with the patches");
});

test("SA2: and all that source/build.sh takes for the player: the library, the loader, the packer, the tests", () => {
  const files = named("source/build.sh", "source");
  for (const script of [...files].filter((file) => file.endsWith(".sh"))) for (const file of named(script, "source")) files.add(file);
  // module.json is a manifest per source folder, not a shell wildcard for named().
  const manifests = below("source/src", /\/module\.json$/);
  assert.ok(manifests.length > 0, "the per-folder module manifests are named");
  const all = withIncludes(new Set([...files, ...manifests]));
  for (const name of ["source/src/loader/rbp_inject.c", "source/src/loader/autoexec.in.sh", "source/tools/pack_autoexec.py", "source/tests/harness.c", "source/src/platform/stocktext_read.c", "source/third_party/dr_libs/dr_flac.h",
    "source/tools/gen_modules.py", "source/src/generated_sources.sh", "source/src/core/modules.json", "source/src/core/module.json"]) assert.ok(all.has(name), `the build takes ${name}`);
  assert.deepEqual(missing(all), []);
});

test("SA3: the generators of the fonts, pictures and licence pages, and every licence", () => {
  const made = new Set();
  for (const file of [...below("source/src", /\.[ch]$/), "THIRD_PARTY_NOTICES.md"]) for (const [name] of read(file).matchAll(/tools\/gen_\w+\.py/g)) made.add(`source/${name}`);
  assert.ok(made.size >= 5, [...made].join(" "));
  assert.deepEqual([...made].filter((file) => !isFile(file)), [], "a file says it was made by a generator that is not there");
  assert.deepEqual(missing([...made, ...below("source/tools", /gen_\w+\.py$/)]), []);
  assert.deepEqual(missing(["LICENSE", "THIRD_PARTY_NOTICES.md", "studio/NOTICES.txt", "source/LICENSE", "source/THIRD_PARTY_NOTICES.md", ...below("source/third_party", /\/LICENSE$/), ...below("source/src", /\/LICENSE$/)]), []);
});

test("SA4: a key, the firmware, built files and private folders never go in", () => {
  const never = ["source/aes256.key", "source/tools/aes256.key", "source/tests/my-key.txt", "source/XDJRR.UPD", "source/tests/XDJRR.UPD", "source/tests/rbp", "source/src/rbp", "source/build/autoexec.bin", "source/build/autoexec.sh",
    "source/work/notes.txt", "source/runtime/libc.so.6", "source/tests/libc.so.6", "source/private/a.c", "source/tests/sample1.wav", "source/tests/film.rrv", "source/.key/a.c", "studio/wasm/menu.wasm", "RRMODS-v1.1.1.zip", "work/a.md", "_plans/a.md",
    "source/tests/private/leak.c", "source/src/work/leak.c", "source/src/build/leak.c", "source/tests/runtime/leak.c", "source/tests/rootfs1/leak.c", "source/tests/pdj/leak.c", "studio/js/node_modules/leak.js", "studio/tests/other.rrt", "source/src/abi/rr108.h.orig", "source/src/core/xrr.h.rej", "rig/rig.c", "join/a.py"];
  const root = fs.mkdtempSync(path.join(fs.realpathSync(process.env.TMPDIR || "/tmp"), "extendrr-archive-"));
  try {
    for (const file of [...never, "source/tests/ok.c"]) { fs.mkdirSync(path.dirname(path.join(root, file)), { recursive: true }); fs.writeFileSync(path.join(root, file), "x"); }
    assert.ok(resolveBuildSourceFile(root, "source/tests/ok.c"));
    assert.deepEqual(never.filter((file) => resolveBuildSourceFile(root, file)), []);
    assert.deepEqual(never.filter((file) => isPublicSiteFile(file) && !/^studio\/wasm|\.zip$/.test(file)), []);
  } finally { fs.rmSync(root, { recursive: true, force: true }); }
});

test("SA5: what somebody needs who takes the source from there: how to help, the made-up recording the tests read, the exception of GCC", () => {
  assert.deepEqual(missing(["README.md", "CONTRIBUTING.md", "AGENTS.md", "ARCHITECTURE.md", "FEATURES.md", "DEVELOPMENT.md", "ROADMAP.md", "TESTING.md", "PERFORMANCE.md", "EXTENDING.md", "logs/README.md", "HARDWARE.md", "SECURITY.md", "SUPPORT.md", "CHANGELOG.md", "source/AGENTS.md", "studio/AGENTS.md", "docs/DECK-3-ONE-PAGE.md", "docs/DECK-TEST-ONE-PAGE.md", "docs/QUICKSTART.md", "docs/README.md", "studio/tests/fixtures/telemetry-recorder.rrt", "source/src/loader/GCC-RUNTIME-EXCEPTION-3.1.txt",
    "Makefile", "studio/package.json", "studio/package-lock.json", "studio/docs/stems.md", "source/tests/fake_g2d_arm.S", "source/tests/docker/Dockerfile"]), []);
  assert.ok(["AGENTS.md", "CONTRIBUTING.md", "Makefile", "studio/package-lock.json"].every((file) => !isPublicSiteFile(file)), "with the source, not as pages of the site");
});

/** Who packed it: every name and number in the archive's headers. */
function owners(archive) {
  const data = zlib.gunzipSync(fs.readFileSync(archive)), found = new Set();
  for (let at = 0; at + 512 <= data.length && data[at];) {
    const field = (from, size) => data.toString("latin1", at + from, at + from + size).replace(/[\0 ].*$/s, "");
    found.add([Number.parseInt(field(108, 8), 8), Number.parseInt(field(116, 8), 8), field(265, 32), field(297, 32)].join(" "));
    at += 512 + Math.ceil(Number.parseInt(field(124, 12), 8) / 512) * 512;
  }
  return [...found];
}
const pack = (source, out, ...more) => spawnSync(process.execPath, [path.join(source, "studio/tools/pack-site.mjs"), "--source", source, "--out", out, ...more], { encoding: "utf8" });
const list = (archive) => execFileSync("tar", ["-tzf", archive], { encoding: "utf8" }).split("\n").filter(Boolean).sort();
const canPack = ["tar", "python3", "patch", "sha256sum"].every((command) => spawnSync("sh", ["-c", `command -v ${command}`]).status === 0) && isFile("studio/wasm/menu.wasm");

test("SA6: packed, taken apart in an empty folder, and packed again from there; then a preview with other files beside it", { skip: canPack ? false : "tar, python3, patch, sha256sum or menu.wasm is missing" }, () => {
  const root = fs.mkdtempSync(path.join(fs.realpathSync(process.env.TMPDIR || "/tmp"), "extendrr-pack-"));
  try {
    const site = path.join(root, "site"), unpacked = path.join(root, "unpacked"), again = path.join(root, "again");
    const first = pack(ROOT, site);
    assert.equal(first.status, 0, first.stderr.slice(-600));
    const archive = path.join(site, "studio/source.tar.gz"), names = list(archive);
    assert.deepEqual(owners(archive), ["0 0 root wheel"], "nobody's name on this computer");
    fs.mkdirSync(unpacked);
    execFileSync("tar", ["-xzf", archive, "-C", unpacked]);
    // the XZ parts are checked against their list of checksums before anything is built: one file left out and nobody can build it
    execFileSync("sh", ["tools/xz_sync.sh", "prepare", path.join(root, "xz")], { cwd: path.join(unpacked, "source"), stdio: "pipe" });

    // the map of the repository is right there too: test_host.sh asks for it, and what it names is in the archive
    execFileSync("sh", ["tools/check_repo_guide.sh"], { cwd: path.join(unpacked, "source"), stdio: "pipe" });

    // no Git there, so no .gitignore: private folders stay out all the same
    fs.mkdirSync(path.join(unpacked, "source/tests/private"));
    fs.writeFileSync(path.join(unpacked, "source/tests/private/leak.c"), "x");
    fs.copyFileSync(path.join(ROOT, "studio/wasm/menu.wasm"), path.join(unpacked, "studio/wasm/menu.wasm"));
    const second = pack(unpacked, again);
    assert.equal(second.status, 0, second.stderr.slice(-600));
    assert.deepEqual(list(path.join(again, "studio/source.tar.gz")), names, "the same files as the first time");
    assert.deepEqual(JSON.parse(fs.readFileSync(path.join(again, "studio/builds.json"), "utf8")).current.commit, "uncommitted");

    // a preview is another state of the source: the main site's archive has its own list
    fs.rmSync(path.join(unpacked, "source/tests/private"), { recursive: true });
    fs.writeFileSync(path.join(unpacked, "source/tests/only_in_the_preview.c"), "/* */\n");
    const preview = pack(unpacked, site, "--preview", "next");
    assert.equal(preview.status, 0, preview.stderr.slice(-600));
    assert.deepEqual(list(path.join(site, "previews/next/studio/source.tar.gz")).filter((name) => !names.includes(name)), ["source/tests/only_in_the_preview.c"]);

    // and what may not go out stops it, also when it is only in the source archive
    fs.writeFileSync(path.join(unpacked, "source/tests/only_in_the_preview.c"), `/* /Us${"ers"}/somebody/x.c */\n`);
    const refused = pack(unpacked, path.join(root, "third"));
    assert.notEqual(refused.status, 0);
    assert.match(refused.stdout + refused.stderr, /only_in_the_preview\.c: a path of somebody's computer/);
  } finally { fs.rmSync(root, { recursive: true, force: true }); }
});
