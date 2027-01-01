/* The names on the stick: ExtendRR.txt for ExtendRR, RRMODS.txt for the releases of RRMODS and for sticks from before the name.
 * Made-up release ZIPs and an in-memory stick; js/releases.js has the rule. */
import { HOME_URL } from "../js/project.js";
import test from "node:test";
import assert from "node:assert/strict";
import { planInstall, validatePlan } from "../js/install-plan.js";
import { confirmInstall, inspectUsbRoot } from "../js/install-usb.js";
import { verifyReleaseZip } from "../js/release-verify.js";
import { mergeCatalog, parseGithubReleases, parseManifest, productOf, releaseName, releasePolicy, settingsRead } from "../js/releases.js";
import { folderChoices } from "../js/diagnostics-words.js";
import { buildManifest } from "../tools/update-releases.mjs";
import { makeZip, modxFiles, releaseFiles, sha256 } from "./fixtures/make-zip.js";

const NOW = new Date("2026-12-25T00:00:00Z");
const PAGE = `${HOME_URL}/releases`;
/** What GitHub says of a release whose ZIP has this name. */
const onGithub = (version, product, zip) => ({
  tag_name: `v${version}`, name: `v${version}`, draft: false, prerelease: false, published_at: "2026-12-25T00:00:00Z", body: "For firmware 1.08.",
  assets: [{ name: `${product}-v${version}.zip`, size: zip.length, digest: `sha256:${sha256(zip)}`, browser_download_url: `${PAGE}/download/v${version}/${product}-v${version}.zip` }],
});
const OURS = makeZip(modxFiles()), THEIRS = makeZip(releaseFiles());
const [ours, theirs] = mergeCatalog(parseGithubReleases([onGithub("1.2.0", "ExtendRR", OURS), onGithub("1.1.0", "RRMODS", THEIRS)]), null);

/** A stick with only top-level files and, for the backup, folders. */
function stick(entries) {
  const files = new Map(Object.entries(entries)), folders = new Map();
  const missing = (name) => { throw new DOMException(name, "NotFoundError"); };
  return {
    files, folders,
    async getFileHandle(name, { create }) {
      if (!files.has(name) && !create) missing(name);
      return {
        async getFile() { return new File([files.get(name) ?? ""], name, { lastModified: 1 }); },
        async createWritable() { let next = ""; return { async write(data) { next = new TextDecoder().decode(data); }, async close() { files.set(name, next); }, async abort() {} }; },
      };
    },
    async getDirectoryHandle(name, { create }) { if (!folders.has(name)) { if (!create) missing(name); folders.set(name, stick({})); } return folders.get(name); },
  };
}
/** As js/install.js does it: what is kept and what is written, then the write itself. */
async function install(root, record, zip, { keep = true, configText } = {}) {
  const release = await verifyReleaseZip(zip, { release: releasePolicy(record) });
  const inspection = await inspectUsbRoot(root);
  const existing = Object.fromEntries(Object.entries(inspection.files).map(([name, file]) => [name, file.exists]));
  const kept = keep && configText === undefined ? settingsRead(release.settings, existing) : null;
  const plan = planInstall({ existing, configText, preserveConfig: kept !== null, version: release.version, product: productOf(release.settings), settingsFile: kept ?? release.settings, now: NOW });
  assert.deepEqual(validatePlan(plan).errors, []);
  let said;
  const result = await confirmInstall(root, plan, {
    confirm: (manifest) => { said = manifest.operations.map((op) => op.description); return true; }, fullUsbBackup: true,
    releaseFiles: release.files, releaseIntegrity: release.sha256, inspection, inspectionToken: inspection.token,
  });
  assert.equal(result.ok, true);
  return said;
}
const BACKUP = "20261225T000000Z";

test("a release says itself what its settings file is called, by its ZIP's name or its saved file list", async () => {
  assert.deepEqual([ours.zip.name, ours.installable, releaseName(ours)], ["ExtendRR-v1.2.0.zip", true, "ExtendRR 1.2.0"]);
  assert.deepEqual([theirs.zip.name, theirs.installable, releaseName(theirs)], ["RRMODS-v1.1.0.zip", true, "RRMODS 1.1.0"]);
  assert.ok(ours.entries.includes("ExtendRR.txt") && !ours.entries.includes("RRMODS.txt"));
  assert.ok(theirs.entries.includes("RRMODS.txt") && !theirs.entries.includes("ExtendRR.txt"));
  assert.equal((await verifyReleaseZip(OURS, { release: releasePolicy(ours) })).settings, "ExtendRR.txt");
  assert.equal((await verifyReleaseZip(THEIRS, { release: releasePolicy(theirs) })).settings, "RRMODS.txt");
  const { manifest } = await buildManifest({ api: [onGithub("1.2.0", "ExtendRR", OURS)], zips: new Map([["ExtendRR-v1.2.0.zip", OURS]]) });
  assert.deepEqual(manifest.releases[0].firmware, { min: "1.08", max: "1.08", source: "the ExtendRR.txt in its ZIP" });
  assert.equal(mergeCatalog(null, parseManifest(manifest))[0].zip.url, `${PAGE}/download/v1.2.0/ExtendRR-v1.2.0.zip`);
  const offline = await buildManifest({ api: null, zips: new Map([["ExtendRR-v1.2.0.zip", OURS]]) });
  assert.equal(offline.manifest.releases[0].zip.name, "ExtendRR-v1.2.0.zip");
});

test("ExtendRR on an empty stick writes ExtendRR.txt and nothing under the older name", async () => {
  const root = stick({});
  const said = await install(root, ours, OURS);
  assert.deepEqual([...root.files.keys()].sort(), ["ExtendRR.txt", "autoexec.bin"]);
  assert.ok(said.includes("Create autoexec.bin with the verified ExtendRR 1.2.0 copy.") && said.includes("Create ExtendRR.txt with the ExtendRR 1.2.0 release settings."));
  assert.deepEqual([...root.folders.keys()], [], "nothing to back up");
});

test("ExtendRR on an older stick keeps its RRMODS.txt, which the loader goes on reading", async () => {
  const root = stick({ "autoexec.bin": "old", "RRMODS.txt": "menu = on\n", "song.mp3": "la" });
  const said = await install(root, ours, OURS);
  assert.deepEqual(Object.fromEntries(root.files), { "autoexec.bin": "binary", "RRMODS.txt": "menu = on\n", "song.mp3": "la" });
  assert.ok(said.includes("Leave RRMODS.txt unchanged (keep your settings)."));
  assert.deepEqual(Object.fromEntries(root.folders.get("ExtendRR_BACKUP").folders.get(BACKUP).files), { "autoexec.bin": "old", "RRMODS.txt": "menu = on\n" });
});

test("new settings on an older stick go to ExtendRR.txt; its RRMODS.txt stays as it is", async () => {
  const root = stick({ "autoexec.bin": "old", "RRMODS.txt": "menu = off\n" });
  await install(root, ours, OURS, { configText: "menu = on\n" });
  assert.deepEqual(Object.fromEntries(root.files), { "autoexec.bin": "binary", "RRMODS.txt": "menu = off\n", "ExtendRR.txt": "menu = on\n" });
});

test("both files on the stick: ExtendRR.txt is the one that is kept", async () => {
  const root = stick({ "RRMODS.txt": "menu = off\n", "ExtendRR.txt": "menu = on\n" });
  const said = await install(root, ours, OURS);
  assert.ok(said.includes("Leave ExtendRR.txt unchanged (keep your settings).") && !said.some((line) => line.includes("RRMODS.txt")));
  assert.deepEqual([root.files.get("RRMODS.txt"), root.files.get("ExtendRR.txt")], ["menu = off\n", "menu = on\n"]);
});

test("a release of RRMODS gets RRMODS.txt, also on a stick that has ExtendRR.txt: its loader reads nothing else", async () => {
  const root = stick({ "autoexec.bin": "old", "ExtendRR.txt": "menu = on\n" });
  const said = await install(root, theirs, THEIRS);
  assert.match(root.files.get("RRMODS.txt"), /rrfx = on/);
  assert.equal(root.files.get("ExtendRR.txt"), "menu = on\n");
  assert.ok(said.includes("Create RRMODS.txt with the RRMODS 1.1.0 release settings."));
  // A plan that keeps ExtendRR.txt for it would start the player without mods: refused before anything is written.
  const release = await verifyReleaseZip(THEIRS, { release: releasePolicy(theirs) });
  const again = stick({ "ExtendRR.txt": "menu = on\n" }), inspection = await inspectUsbRoot(again);
  const plan = planInstall({ existing: { "ExtendRR.txt": true }, preserveConfig: true, version: "1.1.0", settingsFile: "ExtendRR.txt", now: NOW });
  await assert.rejects(confirmInstall(again, plan, { confirm: () => true, fullUsbBackup: true, releaseFiles: release.files, releaseIntegrity: release.sha256, inspection, inspectionToken: inspection.token }),
    /plan is for ExtendRR\.txt, but this version would read no settings/);
  assert.deepEqual([...again.files.keys()], ["ExtendRR.txt"]);
  assert.throws(() => planInstall({ version: "1.1.0", settingsFile: "other.txt" }), /Not a settings file/);
});

test("Diagnose finds the logs in both folders of a whole stick, the new folder first", () => {
  const of = (...paths) => folderChoices(paths.map((path) => ({ path })));
  assert.deepEqual(of("RRMODS_LOG/attempt-3/log.txt", "RRMODS_LOG/attempt-3/extendrr_log.txt").choices.map((x) => [x.label, x.log.path, x.core.path]),
    [["Load attempt 3", "RRMODS_LOG/attempt-3/log.txt", "RRMODS_LOG/attempt-3/extendrr_log.txt"]], "an older folder alone");
  const { choices, crash } = of("USB/RRMODS_LOG/log-9.txt", "USB/RRMODS_LOG/crash.txt", "USB/ExtendRR_LOG/log-1.txt", "USB/ExtendRR_LOG/attempt-1/log.txt", "USB/ExtendRR_LOG/attempt-1/extendrr_log.txt", "USB/song.mp3");
  assert.deepEqual(choices.map((x) => x.label), ["Log 1", "Load attempt 1", "Log 9, from RRMODS_LOG"]);
  assert.equal(crash.path, "USB/RRMODS_LOG/crash.txt");
  assert.equal(of("USB/RRMODS_LOG/crash.txt", "USB/ExtendRR_LOG/crash.txt").crash.path, "USB/ExtendRR_LOG/crash.txt");
});
