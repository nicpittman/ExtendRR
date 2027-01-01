/* Release list: GitHub parsing, saved-list fallback, defaults and the manifest generator. No network. */
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import {
  DEFAULT_ENTRIES, FIRMWARE_DOWNLOAD, cleanNotes, compareVersions, downloadUrl, firmwareNote, loadCatalog, mergeCatalog,
  parseGithubReleases, parseManifest, pickDefault, releasePolicy, settingsNote, settingsVersion,
} from "../js/releases.js";
import { verifyReleaseZip } from "../js/release-verify.js";
import { buildManifest, describeZip, readFolder } from "../tools/update-releases.mjs";
import { makeZip, modxFiles, releaseFiles, sha256 } from "./fixtures/make-zip.js";
import { API, SAVED as SAVED_JSON, ZIPS } from "./fixtures/releases.mjs";
import { HOME_URL } from "../js/project.js";

const read = (path) => fs.readFileSync(new URL(path, import.meta.url));
const API_URL = "https://api.test/releases";
const MANIFEST_URL = "https://site.test/js/releases.json";

/** A fetch stand-in: route URL → { status, body, headers } or an Error to throw. */
function fakeFetch(routes) {
  const calls = [];
  const fetchImpl = async (url) => {
    calls.push(url);
    const route = routes[url];
    if (route instanceof Error || route === undefined) throw route ?? new TypeError("Failed to fetch");
    return {
      ok: route.status >= 200 && route.status < 300, status: route.status,
      headers: new Map(Object.entries(route.headers ?? {})), json: async () => structuredClone(route.body),
    };
  };
  return { fetchImpl, calls };
}

test("GitHub releases parse into versions, digests, dates and pre-release flags; drafts are skipped", () => {
  const records = parseGithubReleases(API);
  assert.deepEqual(records.map((r) => r.tag), ["v1.2.0-beta.1", "v1.1.0", "v1.0.0"]);
  const [beta, current, first] = records;
  assert.equal(beta.prerelease, true);
  assert.equal(current.zip.sha256, sha256(ZIPS.get("RRMODS-v1.1.0.zip")));
  assert.equal(current.zip.bytes, ZIPS.get("RRMODS-v1.1.0.zip").length);
  assert.equal(current.date, "2026-12-02");
  assert.equal(first.zip.name, "RRMODS-v1.0.0.zip", "the ZIP asset is chosen, not the loose README or LICENSE");
  assert.deepEqual(first.firmware, { min: "1.08", max: "1.08" });
  assert.equal(current.firmware, null, "v1.1.0's notes state no firmware, so none is claimed");
  assert.deepEqual(beta.firmware, { min: "1.08", max: "1.10" });
  assert.doesNotMatch(beta.notes, /!\[|example\.invalid|<img/);
  assert.match(beta.notes, /See the README\./);
  assert.throws(() => parseGithubReleases({ message: "Not Found" }), /unexpected release list/);
});

test("versions sort by semantic version, with a pre-release before its release", () => {
  assert.ok(compareVersions("1.10.0", "1.9.0") > 0);
  assert.ok(compareVersions("1.2.0-beta.1", "1.2.0") < 0);
  assert.ok(compareVersions("1.2.0-beta.2", "1.2.0-beta.10") < 0);
  assert.equal(cleanNotes("a\r\n\r\n\r\n<b>b</b> `c`"), "a\n\nb c");
});

test("the default is the newest stable release that can be verified", () => {
  const catalog = mergeCatalog(parseGithubReleases(API), parseManifest(SAVED_JSON));
  assert.deepEqual(catalog.map((r) => r.tag), ["v1.2.0-beta.1", "v1.1.0", "v1.0.0"]);
  assert.equal(pickDefault(catalog).tag, "v1.1.0", "a newer pre-release is listed but not chosen");
  const onlyPre = catalog.filter((r) => r.prerelease);
  assert.equal(pickDefault(onlyPre).tag, "v1.2.0-beta.1");
  const broken = catalog.map((r) => (r.tag === "v1.1.0" ? { ...r, installable: false } : r));
  assert.equal(pickDefault(broken).tag, "v1.0.0");
  assert.equal(pickDefault([]), null);
});

test("GitHub and the saved list are merged; the saved list adds file lists and firmware", () => {
  const catalog = mergeCatalog(parseGithubReleases(API), parseManifest(SAVED_JSON));
  const current = catalog.find((r) => r.tag === "v1.1.0");
  assert.equal(current.installable, true);
  assert.equal(current.shaFrom, "GitHub and Studio's saved list");
  assert.equal(current.entriesFrom, "manifest");
  assert.deepEqual(current.firmware, { min: "1.08", max: "1.08", source: "the RRMODS.txt in its ZIP" });
  const beta = catalog.find((r) => r.tag === "v1.2.0-beta.1");
  assert.equal(beta.entriesFrom, "default", "a release the saved list does not know expects the standard files");
  assert.deepEqual(beta.entries, [...DEFAULT_ENTRIES]);
  assert.equal(beta.shaFrom, "GitHub");
  assert.equal(beta.installable, false);
  assert.match(beta.problem, /firmware 1\.08 only/);
  assert.equal(firmwareNote(beta).warn, true);
  assert.match(firmwareNote(beta).text, /1\.08 to 1\.10, as stated in the release notes\. Studio supports firmware 1\.08 only/);
  assert.deepEqual(firmwareNote(current), { text: "Firmware: XDJ-RR 1.08, as stated in the RRMODS.txt in its ZIP.", warn: false });
  assert.equal(firmwareNote({ firmware: null }).warn, true);
});

test("a digest that disagrees between GitHub and the saved list, or is missing, makes a release uninstallable", () => {
  const api = structuredClone(API);
  api.find((r) => r.tag_name === "v1.1.0").assets[0].digest = `sha256:${"0".repeat(64)}`;
  delete api.find((r) => r.tag_name === "v1.0.0").assets.find((a) => a.name.endsWith(".zip")).digest;
  const catalog = mergeCatalog(parseGithubReleases(api), parseManifest(SAVED_JSON));
  const current = catalog.find((r) => r.tag === "v1.1.0");
  assert.equal(current.installable, false);
  assert.match(current.problem, /different SHA-256 values/);
  assert.equal(catalog.find((r) => r.tag === "v1.0.0").installable, true, "the saved digest stands in when GitHub omits one");
  const unknown = mergeCatalog(parseGithubReleases(api), []).find((r) => r.tag === "v1.0.0");
  assert.equal(unknown.installable, false);
  assert.match(unknown.problem, /No SHA-256 is published/);
  assert.equal(pickDefault(catalog).tag, "v1.0.0");
});

test("a digest mismatch blocks verification too", async () => {
  const api = structuredClone(API);
  api.find((r) => r.tag_name === "v1.1.0").assets[0].digest = `sha256:${"0".repeat(64)}`;
  const record = mergeCatalog(parseGithubReleases(api), null).find((r) => r.tag === "v1.1.0");
  await assert.rejects(verifyReleaseZip(makeZip(releaseFiles()), { release: releasePolicy(record) }), /size\/SHA-256 mismatch/);
});

test("loadCatalog uses GitHub when it answers", async () => {
  const { fetchImpl, calls } = fakeFetch({ [API_URL]: { status: 200, body: API }, [MANIFEST_URL]: { status: 200, body: SAVED_JSON } });
  const catalog = await loadCatalog({ fetchImpl, apiUrl: API_URL, manifestUrl: MANIFEST_URL });
  assert.equal(catalog.source, "github");
  assert.equal(catalog.message, "Release list from GitHub.");
  assert.equal(catalog.releases.length, 3);
  assert.deepEqual(calls.sort(), [API_URL, MANIFEST_URL].sort());
});

test("loadCatalog falls back to the saved list when rate-limited or offline", async () => {
  const limited = fakeFetch({
    [API_URL]: { status: 403, headers: { "x-ratelimit-remaining": "0" }, body: { message: "API rate limit exceeded" } },
    [MANIFEST_URL]: { status: 200, body: SAVED_JSON },
  });
  const catalog = await loadCatalog({ fetchImpl: limited.fetchImpl, apiUrl: API_URL, manifestUrl: MANIFEST_URL });
  assert.equal(catalog.source, "manifest");
  assert.match(catalog.message, /hourly request limit .* saved with Studio/);
  assert.deepEqual(catalog.releases.map((r) => r.tag), ["v1.1.0", "v1.0.0"]);
  assert.ok(catalog.releases.every((r) => r.installable && r.entriesFrom === "manifest"));
  assert.equal(pickDefault(catalog.releases).tag, "v1.1.0");

  const offline = fakeFetch({ [MANIFEST_URL]: { status: 200, body: SAVED_JSON } });
  const fallback = await loadCatalog({ fetchImpl: offline.fetchImpl, apiUrl: API_URL, manifestUrl: MANIFEST_URL });
  assert.equal(fallback.source, "manifest");
  assert.match(fallback.message, /could not reach GitHub/);

  const slow = { fetchImpl: (url, { signal } = {}) => (url === API_URL
    ? new Promise((_, reject) => signal.addEventListener("abort", () => reject(Object.assign(new Error("aborted"), { name: "AbortError" }))))
    : offline.fetchImpl(url)) };
  const timed = await loadCatalog({ ...slow, apiUrl: API_URL, manifestUrl: MANIFEST_URL, timeoutMs: 10 });
  assert.match(timed.message, /did not respond in time/);

  const nothing = await loadCatalog({ fetchImpl: fakeFetch({}).fetchImpl, apiUrl: API_URL, manifestUrl: MANIFEST_URL });
  assert.equal(nothing.source, "none");
  assert.deepEqual(nothing.releases, []);
  assert.match(nothing.message, /, and the saved release list did not load\.$/);
});

test("a saved list without releases is called empty, not one that did not load", async () => {
  const saved = { [MANIFEST_URL]: { status: 200, body: { ...SAVED_JSON, releases: [] } } };
  for (const [answers, reason] of [[{}, "Studio could not reach GitHub"], [{ [API_URL]: { status: 200, body: [] } }, "GitHub listed no releases"]]) {
    const catalog = await loadCatalog({ fetchImpl: fakeFetch({ ...answers, ...saved }).fetchImpl, apiUrl: API_URL, manifestUrl: MANIFEST_URL });
    assert.equal(catalog.source, "none");
    assert.equal(catalog.message, `${reason}, and the release list saved with Studio is empty.`);
  }
});

test("the version Configure's settings are for comes from RRMODS.txt's header; the note appears only for others", () => {
  assert.match(settingsVersion(read("../../source/config/ExtendRR.txt")), /^\d+\.\d+\.\d+/,
    "source/config/ExtendRR.txt no longer names its version in the first line (\"# ExtendRR v1.2.3 settings\"); fix settingsVersion in js/releases.js");
  assert.equal(settingsVersion("# ExtendRR v2.3.4-beta.1 settings for the Pioneer XDJ-RR\nrrfx = on\n"), "2.3.4-beta.1");
  assert.equal(settingsVersion("# ExtendRR v0.9.18b (private test build) settings\nrrfx = on\n"), "0.9.18b");
  assert.deepEqual(["0.9.19", "0.9.18c", "1.0.0", "0.9.18", "0.9.18b"].sort(compareVersions), ["0.9.18", "0.9.18b", "0.9.18c", "0.9.19", "1.0.0"], "a letter comes after the number without one");
  assert.equal(settingsVersion("rrfx = on\n"), null);
  assert.equal(settingsNote("1.1.0", null), null, "an unknown target claims nothing");
  assert.equal(FIRMWARE_DOWNLOAD.version, "1.08");
  assert.match(FIRMWARE_DOWNLOAD.url, /^https:\/\/support\.alphatheta\.com\//);
  assert.equal(settingsNote("1.1.0", "1.1.0"), null);
  assert.equal(settingsNote("1.0.0", "1.1.0"), "The settings in Configure and the emulator are for ExtendRR 1.1.0. ExtendRR 1.0.0 may ignore some of them.");
  assert.match(settingsNote("1.2.0-beta.1", "1.1.0"), /may have settings that Studio does not show yet/);
});

test("the generator rebuilds the saved list from API fixtures and the release ZIPs", async () => {
  const { manifest, warnings } = await buildManifest({ api: API, zips: ZIPS, previous: SAVED_JSON });
  assert.deepEqual(manifest.releases.map((r) => r.tag), ["v1.2.0-beta.1", "v1.1.0", "v1.0.0"]);
  const { releases: [beta, ...stable] } = manifest;
  assert.deepEqual(stable, SAVED_JSON.releases, "the saved list is exactly what the generator produces");
  assert.equal(beta.prerelease, true);
  assert.equal(beta.entries, undefined, "no ZIP, so no file list is invented");
  assert.deepEqual(beta.firmware, { min: "1.08", max: "1.10", source: "the release notes" });
  assert.ok(warnings.some((w) => /v1\.2\.0-beta\.1: ZIP not available/.test(w)));
  assert.equal(manifest.about.includes("Do not edit by hand"), true);

  // Without a ZIP, an unchanged digest keeps the file list recorded earlier.
  const reused = await buildManifest({ api: API, zips: new Map(), previous: SAVED_JSON });
  assert.deepEqual(reused.manifest.releases.slice(1), SAVED_JSON.releases);
});

test("the generator records a new release's own file list and firmware, and refuses a digest mismatch", async () => {
  const zip = makeZip(releaseFiles({ "CHANGELOG.md": "changes" }, "1.08"));
  const api = structuredClone(API);
  api.unshift({
    tag_name: "v1.3.0", name: "ExtendRR v1.3.0", draft: false, prerelease: false, published_at: "2027-01-05T10:00:00Z",
    html_url: `${HOME_URL}/releases/tag/v1.3.0`, body: "New things.",
    assets: [{ name: "RRMODS-v1.3.0.zip", size: zip.length, digest: `sha256:${sha256(zip)}`, browser_download_url: `${HOME_URL}/releases/download/v1.3.0/RRMODS-v1.3.0.zip` }],
  });
  const { manifest } = await buildManifest({ api, zips: new Map([...ZIPS, ["RRMODS-v1.3.0.zip", zip]]) });
  const added = manifest.releases[0];
  assert.equal(added.tag, "v1.3.0");
  assert.deepEqual(added.entries, [...DEFAULT_ENTRIES, "CHANGELOG.md"]);
  assert.deepEqual(added.firmware, { min: "1.08", max: "1.08", source: "the RRMODS.txt in its ZIP" });

  // That manifest then lets Install verify the new ZIP with its own allow-list.
  const record = mergeCatalog(null, parseManifest(manifest)).find((r) => r.tag === "v1.3.0");
  assert.equal((await verifyReleaseZip(zip, { release: releasePolicy(record) })).sha256, sha256(zip));
  assert.equal(pickDefault(mergeCatalog(parseGithubReleases(api), parseManifest(manifest))).tag, "v1.3.0");

  const tampered = new Map([...ZIPS, ["RRMODS-v1.3.0.zip", makeZip(releaseFiles({ "CHANGELOG.md": "other" }))]]);
  await assert.rejects(buildManifest({ api, zips: tampered }), /does not match the published .* Nothing was written/);
});

test("the generator works offline from the saved list and local ZIPs", async () => {
  const { manifest } = await buildManifest({ api: null, zips: ZIPS, previous: SAVED_JSON });
  assert.deepEqual(manifest.releases, SAVED_JSON.releases);
  const fresh = await buildManifest({ api: null, zips: ZIPS });
  assert.deepEqual(fresh.manifest.releases.map((r) => [r.tag, r.zip.sha256, r.date]),
    SAVED_JSON.releases.filter((r) => ZIPS.has(r.zip.name)).map((r) => [r.tag, r.zip.sha256, null]));
  const folder = makeZip({ "pkg/autoexec.bin": "b", "pkg/RRMODS.txt": "# no firmware here\nrrfx = on\n" });
  assert.deepEqual(await describeZip(folder), { entries: ["autoexec.bin", "RRMODS.txt"], folder: "pkg", firmware: null });
  await assert.rejects(describeZip(makeZip({ "a/autoexec.bin": "b", "a/b/RRMODS.txt": "x" })), /nested file/);
});

test("D06: only the ZIP named for its tag on the ExtendRR release page is ever used", () => {
  const download = `${HOME_URL}/releases/download/v1.1.0`;
  for (const [label, asset] of [
    ["another file name", { name: "RRMODS-v1.1.0-fixed.zip", browser_download_url: `${download}/RRMODS-v1.1.0-fixed.zip` }],
    ["another host", { browser_download_url: "https://example.invalid/RRMODS-v1.1.0.zip" }],
    ["another repository", { browser_download_url: "https://github.com/someone/RRMODS/releases/download/v1.1.0/RRMODS-v1.1.0.zip" }],
    ["another tag", { browser_download_url: `${download.replace("v1.1.0", "v1.0.0")}/RRMODS-v1.1.0.zip` }],
  ]) {
    const api = structuredClone(API);
    Object.assign(api.find((r) => r.tag_name === "v1.1.0").assets[0], asset);
    for (const saved of [null, parseManifest(SAVED_JSON)]) {
      const record = mergeCatalog(parseGithubReleases(api), saved).find((r) => r.tag === "v1.1.0");
      assert.equal(record.installable, false, label);
      assert.match(record.problem, /no (ExtendRR-v1\.1\.0\.zip or )?RRMODS-v1\.1\.0\.zip on its release page/);
    }
  }
  const api = structuredClone(API);
  api[2].html_url = "https://example.invalid/phish";
  assert.equal(parseGithubReleases(api).find((r) => r.tag === "v1.1.0").page, `${HOME_URL}/releases/tag/v1.1.0`);
  const saved = structuredClone(SAVED_JSON);
  saved.releases[0].zip.url = "https://example.invalid/RRMODS-v1.1.0.zip";
  assert.equal(parseManifest(saved)[0].zip.url, `${download}/RRMODS-v1.1.0.zip`, "the saved list cannot point elsewhere either");
});

test("a new release works from GitHub's data alone, with the standard file list", async () => {
  const zip = makeZip(releaseFiles());
  const api = [{
    tag_name: "v2.0.0", name: "ExtendRR v2.0.0", draft: false, prerelease: false, published_at: "2027-03-01T00:00:00Z", body: "For firmware 1.08.",
    assets: [{ name: "RRMODS-v2.0.0.zip", size: zip.length, digest: `sha256:${sha256(zip)}`, browser_download_url: `${HOME_URL}/releases/download/v2.0.0/RRMODS-v2.0.0.zip` }],
  }, ...API];
  const chosen = pickDefault(mergeCatalog(parseGithubReleases(api), parseManifest(SAVED_JSON)));
  assert.equal(chosen.tag, "v2.0.0");
  assert.equal((await verifyReleaseZip(zip, { release: releasePolicy(chosen) })).sha256, sha256(zip));
});

/* ---- the folder releases/ : a ZIP on this site, with its checksum beside it ---- */
const ownZip = (version) => makeZip(modxFiles({ "ExtendRR.txt": `# ExtendRR v${version} settings for the Pioneer XDJ-RR (firmware 1.08).\nrrfx = on\n` }));
const inFolder = (files, run) => {
  const folder = fs.mkdtempSync(path.join(os.tmpdir(), "extendrr-releases-"));
  try { for (const [name, data] of Object.entries(files)) fs.writeFileSync(path.join(folder, name), data); return run(folder); } finally { fs.rmSync(folder, { recursive: true, force: true }); }
};
const sums = (...zips) => zips.map(([name, data]) => `${sha256(data)}  ${name}\n`).join("");

test("releases/: none, one and two ZIPs, each with its checksum, and the page then offers those very files", async () => {
  assert.equal(readFolder(path.join(os.tmpdir(), "extendrr-no-such-folder")).size, 0);
  assert.equal(inFolder({ "README.md": "not out yet" }, readFolder).size, 0, "a folder without a ZIP needs no checksums");
  const a = ["ExtendRR-v0.9.2.zip", ownZip("0.9.2")], b = ["ExtendRR-v0.9.3.zip", ownZip("0.9.3")];
  for (const zips of [[a], [a, b]]) {
    const found = inFolder({ ...Object.fromEntries(zips), "SHA256SUMS.txt": sums(...zips), "other.zip": "no" }, readFolder);
    assert.deepEqual([...found.keys()].sort(), zips.map(([name]) => name));
    const { manifest } = await buildManifest({ zips: found, here: new Set(found.keys()) }), list = mergeCatalog(null, parseManifest(manifest));
    assert.equal(list.length, zips.length);
    for (const record of list) { assert.ok(record.installable, record.problem); assert.equal(downloadUrl(record), new URL(`../../releases/${record.zip.name}`, import.meta.url).href); }
    assert.equal((await verifyReleaseZip(found.get(list[0].zip.name), { release: releasePolicy(list[0]) })).version, zips.at(-1)[0].slice(10, 15));
  }
});

test("releases/: a wrong checksum or none stops it, and a ZIP that GitHub knows otherwise has no button", async () => {
  const name = "ExtendRR-v0.9.2.zip", zip = ownZip("0.9.2");
  assert.throws(() => inFolder({ [name]: zip }, readFolder), /SHA256SUMS\.txt has no line for ExtendRR-v0\.9\.2\.zip/);
  assert.throws(() => inFolder({ [name]: zip, "SHA256SUMS.txt": sums([name, ownZip("0.9.3")]) }, readFolder), /is not the file that releases\/SHA256SUMS\.txt names/);
  const saved = parseManifest((await buildManifest({ zips: new Map([[name, zip]]), here: new Set([name]) })).manifest);
  const live = (digest) => parseGithubReleases([{ tag_name: "v0.9.2", published_at: "2027-01-05T10:00:00Z", assets: [{ name, size: zip.length, digest, browser_download_url: `${HOME_URL}/releases/download/v0.9.2/${name}` }] }]);
  assert.equal(downloadUrl(mergeCatalog(live(`sha256:${sha256(zip)}`), saved)[0]), new URL(`../../releases/${name}`, import.meta.url).href);
  assert.equal(downloadUrl(mergeCatalog(live(`sha256:${"0".repeat(64)}`), saved)[0]), null, "two checksums for one file");
  assert.equal(downloadUrl(mergeCatalog(live(null), [])[0]), null, "no checksum, no button");
  assert.equal(downloadUrl(mergeCatalog(live(`sha256:${sha256(zip)}`), [])[0]), `${HOME_URL}/releases/download/v0.9.2/${name}`, "not in the folder: GitHub's");
  assert.equal(downloadUrl(null), null);
});
