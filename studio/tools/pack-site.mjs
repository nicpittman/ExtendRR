/* Package static Studio snapshots for CI artifacts or Pages. Only public
 * site inputs are copied. A preview is a whole checkout's site, so its WASM,
 * defaults, C descriptions and manual stay together.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { execFileSync } from "node:child_process";
import { createHash } from "node:crypto";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { parseArgs } from "node:util";
import { isPrivatePath, resolvePublicFile, resolveBuildSourceFile, builtToolFiles } from "./site-files.mjs";
import { settingsVersion } from "../js/releases.js";
import { readFolder } from "./update-releases.mjs";

const here = fileURLToPath(new URL("../../", import.meta.url));
const { values } = parseArgs({ options: {
  out: { type: "string" }, source: { type: "string" }, label: { type: "string" }, preview: { type: "string" },
} });
if (!values.out) throw new Error("Usage: node studio/tools/pack-site.mjs --out <directory> [--source <checkout>] [--label <name>] [--preview <id>]");
const output = path.resolve(values.out);
const source = path.resolve(values.source || here);
const git = (...args) => execFileSync("git", ["-C", source, ...args], { encoding: "utf8" }).trim();
let revision = null, sourceUrl = null, inGit = false;
try {
  // the top folder has to be this one: a source archive unpacked inside another project is not that project's commit
  inGit = fs.realpathSync(git("rev-parse", "--show-toplevel")) === fs.realpathSync(source);
  if (inGit) revision = git("rev-parse", "HEAD");
  try {
    const remote = /^(?:https:\/\/github\.com\/|git@github\.com:)([\w.-]+)\/([\w.-]+?)(?:\.git)?$/.exec(git("remote", "get-url", "origin"));
    if (remote) sourceUrl = `https://github.com/${remote[1]}/${remote[2]}/tree/${revision}`;
  } catch { /* A local checkout may have no origin. */ }
} catch { /* A source archive has no Git metadata. */ }
const commit = revision?.slice(0, 7) || "uncommitted";
const dirty = inGit ? Boolean(git("status", "--porcelain", "--", ".", ":(exclude)studio/wasm/menu.wasm", ":(exclude)studio/wasm/clip.wasm")) : true;
const preview = values.preview;
if (preview && !/^[a-zA-Z0-9][a-zA-Z0-9_-]*$/.test(preview)) throw new Error("The preview ID must be a simple directory name");
const relativeRoot = preview ? `previews/${preview}` : "";
const target = path.join(output, relativeRoot);
if (fs.existsSync(target) && fs.readdirSync(target).length) throw new Error(`Output directory already contains files: ${target}`);
if (preview && !fs.existsSync(path.join(output, "studio/builds.json"))) throw new Error("Package the main site before adding a preview");

const walk = (dir, prefix = "") => fs.readdirSync(dir, { withFileTypes: true }).flatMap((entry) => {
  const relative = `${prefix}${entry.name}`;
  if (entry.isDirectory()) {
    if (isPrivatePath(relative)) return [];
    return walk(path.join(dir, entry.name), `${relative}/`);
  }
  return entry.isFile() ? [relative] : [];                    // a link is never followed
});
const files = new Set(inGit
  ? git("ls-files", "-z", "--cached", "--others", "--exclude-standard").split("\0")
  : walk(source));                                            // a source archive has no index
for (const name of builtToolFiles(source)) files.add(name);   // ignored by Git, made by npm run build:stems
for (const name of files) {
  const from = resolvePublicFile(source, name);
  if (!from) continue;
  const to = path.join(target, name);
  fs.mkdirSync(path.dirname(to), { recursive: true });
  fs.copyFileSync(from, to);
}
for (const file of ["README.md", "FEATURES.md", "source/config/ExtendRR.txt", "source/config/defaults.txt", "studio/index.html", "studio/wasm/menu.wasm"]) {
  if (!fs.existsSync(path.join(target, file))) throw new Error(`Missing required site file ${file}`);
}
// The source archive (studio/source.tar.gz) has js/releases.json but not the ZIPs: a site packed from it offers them from GitHub, not from its own folder.
if (!inGit) {
  const file = path.join(target, "studio/js/releases.json"), list = JSON.parse(fs.readFileSync(file, "utf8")), gone = list.releases.filter((release) => release.here && !fs.existsSync(path.join(target, "releases", release.zip.name)));
  for (const release of gone) delete release.here;
  if (gone.length) fs.writeFileSync(file, `${JSON.stringify(list, null, 2)}\n`);
}
// The ZIPs in releases/ are the ones the page offers and checks: each has its checksum beside it, and js/releases.json knows that very file.
const offered = readFolder(path.join(target, "releases"));
const known = new Map(JSON.parse(fs.readFileSync(path.join(target, "studio/js/releases.json"), "utf8")).releases.filter((release) => release.here).map((release) => [release.zip.name, release.zip.sha256]));
for (const [name, data] of offered) if (known.get(name) !== createHash("sha256").update(data).digest("hex")) throw new Error(`studio/js/releases.json does not know releases/${name}: run npm run releases in studio/ first.`);
for (const name of known.keys()) if (!offered.has(name)) throw new Error(`studio/js/releases.json says that releases/${name} is there, and it is not: run npm run releases in studio/ first.`);
// Archive the actual public build inputs, including a copied Studio preview,
// so the corresponding source remains available even for an uncommitted snapshot.
const sourceArchive = "source.tar.gz";
const sourceFiles = [...files].filter((name) => resolveBuildSourceFile(source, name));
const gnuTar = /GNU tar/.test(execFileSync("tar", ["--version"], { encoding: "utf8" }));
const nobody = gnuTar ? ["--owner=root:0", "--group=wheel:0"] : ["--uid", "0", "--gid", "0", "--uname", "root", "--gname", "wheel"];   // not the name of whoever packs it
execFileSync("tar", [...nobody, "-czf", path.join(target, "studio", sourceArchive), "-C", source, "-T", "-"], {
  input: sourceFiles.join("\n") + "\n", env: { ...process.env, COPYFILE_DISABLE: "1" },
});
const version = settingsVersion(fs.readFileSync(path.join(target, "source/config/ExtendRR.txt"), "utf8")) || "current";
const label = `${values.label || (preview ? `Preview ${preview}` : `ExtendRR ${version}`)} · ${commit}${dirty ? " (working tree)" : ""}`;
const record = { label, commit, version, preview: Boolean(preview), sourceArchive, sourceUrl, dirty };
const write = (relative, object) => fs.writeFileSync(path.join(output, relative, "studio/builds.json"), `${JSON.stringify(object, null, 2)}\n`);
write(relativeRoot, { current: record, builds: [] });
fs.writeFileSync(path.join(output, ".nojekyll"), "");
// The public address is this folder, and the page is in studio/. Whoever shows a link without following it (a chat, a forum) reads this page: it has the same words and picture.
const shown = fs.readFileSync(path.join(source, "studio/index.html"), "utf8").match(/^ *<(?:title|link rel="canonical"|meta (?:name="(?:description|twitter:card)"|property="og:))[^\n]*$/gm) ?? [];
fs.writeFileSync(path.join(output, "index.html"), `<!doctype html>\n<html lang="en">\n<head>\n  <meta charset="utf-8">\n  <meta http-equiv="refresh" content="0; url=studio/">\n${shown.join("\n")}\n</head>\n<body><a href="studio/">Open ExtendRR</a></body>\n</html>\n`);

const roots = [""];
const previews = path.join(output, "previews");
if (fs.existsSync(previews)) {
  for (const dir of fs.readdirSync(previews, { withFileTypes: true })) {
    if (dir.isDirectory() && fs.existsSync(path.join(previews, dir.name, "studio/builds.json"))) roots.push(`previews/${dir.name}`);
  }
}
const builds = roots.map((root) => ({ root, ...JSON.parse(fs.readFileSync(path.join(output, root, "studio/builds.json"), "utf8")).current }));
for (const build of builds) {
  const { root, ...current } = build;
  write(root, { current, builds: builds.filter((other) => other.root !== root).map((other) => ({
    label: other.label, version: other.version,
    href: `${path.posix.relative(path.posix.join(root, "studio"), path.posix.join(other.root, "studio"))}/`,
  })) });
}

// What goes out is searched as it goes out: the site's files, and what comes out of each source archive.
// Only this run's archive is compared with this run's list: the main site and each preview have their own.
const python = process.env.PYTHON || "python3";
const guard = path.join(source, "source/tools/release_guard.py");
const playerText = path.join(source, "source/tools/player_text.py");
const runGate = (script, args) => execFileSync(python, ["-I", script, ...args], { stdio: "inherit" });
const scratch = fs.mkdtempSync(path.join(fs.realpathSync(os.tmpdir()), "extendrr-site-gate-"));
try {
  const extracted = [];
  for (const root of roots) {
    const archive = path.join(output, root, "studio", sourceArchive);
    if (!fs.existsSync(archive)) continue;
    const names = execFileSync("tar", ["-tzf", archive], { encoding: "utf8", maxBuffer: 64 * 1024 * 1024 }).split("\n").filter(Boolean).sort();
    const expected = [...sourceFiles].sort();
    if (root === relativeRoot && JSON.stringify(names) !== JSON.stringify(expected)) {
      const missing = expected.filter((name) => !names.includes(name));
      const extra = names.filter((name) => !expected.includes(name));
      throw new Error(`source archive does not match its staged file list (missing: ${missing.join(", ")}; extra: ${extra.join(", ")})`);
    }
    const unpack = path.join(scratch, `source-${extracted.length}`);
    fs.mkdirSync(unpack);
    execFileSync("tar", ["-xzf", archive, "-C", unpack]);
    extracted.push(unpack);
  }
  runGate(guard, [output, ...extracted]);
  runGate(playerText, ["check", output, ...extracted]);
} finally {
  fs.rmSync(scratch, { recursive: true, force: true });
}
console.log(`Packaged ${label} in ${target}`);
