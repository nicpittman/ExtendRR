/* Public files shared by the development server and snapshot packager. */
import fs from "node:fs";
import path from "node:path";

const safePath = (file) => !file.split("/").some((part) => !part || part.startsWith("."));
const PRIVATE_PARTS = new Set(["work", "build", "node_modules", "private", "private-inputs", "runtime", "pdj", ".git"]);
const PRIVATE_PREFIXES = ["rootfs", "imagedata", "RRFX_UI_V"];
/** Folders that never go out. In a checkout .gitignore keeps them away; an unpacked source archive has no Git. */
export const isPrivatePath = (file) => file.split("/").some((part) => PRIVATE_PARTS.has(part) || PRIVATE_PREFIXES.some((prefix) => part.startsWith(prefix)));

/** Build-made files that a Git-based package must still publish after its build step. */
export const BUILT_TOOL_DIRS = ["studio/js/stems/dist", "studio/js/stems/vendor"];
export function builtToolFiles(root) {
  const out = [];
  const walk = (absolute, relative) => {
    if (!fs.existsSync(absolute)) return;
    for (const entry of fs.readdirSync(absolute, { withFileTypes: true })) {
      const child = `${relative}/${entry.name}`;
      if (entry.isDirectory()) walk(path.join(absolute, entry.name), child);
      else if (entry.isFile()) out.push(child);
    }
  };
  for (const dir of BUILT_TOOL_DIRS) walk(path.join(root, dir), dir);
  return out.sort();
}

export function isPublicSiteFile(file) {
  if (!safePath(file) || isPrivatePath(file)) return false;
  return /^(?:README\.md|FEATURES\.md|LICENSE|THIRD_PARTY_NOTICES\.md|releases\/(?:SHA256SUMS\.txt|ExtendRR-v\d+\.\d+\.\d+\.zip))$/.test(file)      // source/tools/check_public.py lets the same names in
    || /^images\/[\w./-]+\.(?:png|jpg|jpeg|webp|svg)$/i.test(file)
    || /^studio\/(?:index\.html|clips\.html|tips\.html|setvideo\.html|stems\.html|README\.md|CONTRIBUTING\.md|NOTICES\.txt|builds\.json|wasm\/(?:menu|clip|vj)\.wasm)$/.test(file)
    || /^studio\/(?:js|sim|css|assets)\/[\w./-]+\.(?:js|mjs|css|json|svg|png|webp|woff2)$/.test(file)
    || /^studio\/js\/stems\/vendor\/libflac\.min\.js\.mem$/.test(file)
    || /^studio\/js\/stems\/dist\/wasm\/[\w.-]+\.(?:wasm|mjs)$/.test(file)
    || /^studio\/js\/stems\/dist\/licenses\/[\w.-]+$/.test(file)
    || file === "studio/js/stems/THIRD_PARTY.md"
    || /^studio\/docs\/(?:ARCHITECTURE|SIGNED-MANIFEST)\.md$/.test(file)
    || /^source\/(?:build\.sh|README\.md|LICENSE|THIRD_PARTY_NOTICES\.md|config\/(?:ExtendRR|defaults)\.txt)$/.test(file)
    || file === "source/src/core/modules.json"             // js/config-source.js: which modules and files there are. Without it Configure knows no default and no choice from the source
    || file === "source/src/loader/autoexec.in.sh"          // js/player-limits.js reads how much of ExtendRR.txt it copies
    || /^source\/src\/[\w./-]+\.[ch]$/.test(file);
}

/** What goes into source.tar.gz: all that is needed to build Studio's wasm files and the library for the player again, both of them.
 * Not in it, and never: the key, the firmware and the player's libraries, which source/build.sh asks for (tests/source-archive.test.js). */
function isBuildSource(file) {
  if (/^(?:studio|source|source\/third_party\/xz\/upstream\/pdb)\/\.git(?:ignore|attributes)$/.test(file)) return !isPrivatePath(file);
  if (isPrivatePath(file)) return false;
  if (file === "studio/tests/fixtures/telemetry-recorder.rrt") return true;          /* the one synthetic .rrt: made-up songs, release_guard knows it */
  if (!safePath(file) || /\.(?:wasm|zip)$/.test(file) || /key[^/]*\.txt$/i.test(file)) return false;
  if (BUILT_TOOL_DIRS.some((dir) => file.startsWith(`${dir}/`))) return false;              /* rebuilt by npm run build:stems */
  return isPublicSiteFile(file)
    || /^(?:Makefile|studio\/(?:AGENTS\.md|package(?:-lock)?\.json|docs\/stems\.md|dev-(?:menu|server)\.mjs)|source\/tests\/docker\/Dockerfile)$/.test(file)
    || /^studio\/(?:wasm|tests|tools)\/[\w./-]+\.(?:c|h|mjs|js|sh|json|txt|md)$/.test(file)
    || /^(?:AGENTS|ARCHITECTURE|CONTRIBUTING|DEVELOPMENT|EXTENDING|HARDWARE|PERFORMANCE|ROADMAP|TESTING|SECURITY|SUPPORT|CHANGELOG|docs\/(?:DECK-(?:3|TEST)-ONE-PAGE|QUICKSTART|README|TECHNICAL-NOTES|TESTS-AND-LOGS)|(?:logs|releases)\/README|source\/AGENTS)\.md$/.test(file)       /* for who works on it: with the source, not on the site */
    || /^source\/(?:src|tests|tools|third_party|config)\/[\w./-]+\.(?:c|h|S|py|sh|md|txt|html|patch|lock|list|sums|json)$/.test(file)
    || /^source\/(?:src\/loader|third_party\/\w+)\/LICENSE$/.test(file);
}

/** Reject symlinks, including parent folders. */
function resolveRegularFile(root, relative) {
  const base = fs.realpathSync(root);
  const file = path.join(base, relative);
  try {
    return fs.realpathSync(file) === file && fs.statSync(file).isFile() ? file : null;
  } catch (error) {
    if (["ENOENT", "ENOTDIR", "ELOOP"].includes(error.code)) return null;
    throw error;
  }
}

export const resolvePublicFile = (root, relative) => isPublicSiteFile(relative) ? resolveRegularFile(root, relative) : null;
export const resolveBuildSourceFile = (root, relative) => isBuildSource(relative) ? resolveRegularFile(root, relative) : null;
