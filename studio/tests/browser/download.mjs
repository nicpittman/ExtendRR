/*
 * Browser check: the download at the top of Install, with no release, one, two, and one that Studio cannot check. The ZIPs are made up.
 * The list comes from fixtures, never the live network.
 */
import assert from "node:assert/strict";
import { HOME_URL } from "../../js/project.js";
import { buildManifest } from "../../tools/update-releases.mjs";
import { makeZip, modxFiles, sha256 } from "../fixtures/make-zip.js";
import { OWN, fitsWidth } from "./helpers.mjs";

export const title = "download (no release, one, two, a wrong checksum, phone)";

const named = (version) => `ExtendRR-v${version}.zip`;
const zipOf = (version) => Buffer.from(makeZip(modxFiles({ "ExtendRR.txt": `# ExtendRR v${version} settings for the Pioneer XDJ-RR (firmware 1.08).\nrrfx = on\n` })));
const github = (version, zip, digest = sha256(zip)) => ({ tag_name: `v${version}`, name: `v${version}`, published_at: "2027-01-05T10:00:00Z", body: "For firmware 1.08.",
  assets: [{ name: named(version), size: zip.length, digest: `sha256:${digest}`, browser_download_url: `${HOME_URL}/releases/download/v${version}/${named(version)}` }] });

export default async function download({ browser, base }) {
  /** Install with these releases on GitHub and these ZIPs in releases/. */
  const open = async (live, folder = [], width = 1280) => {
    const page = await browser.newPage({ viewport: { width, height: 800 }, acceptDownloads: true }); page.setDefaultTimeout(10000);
    const zips = new Map(folder.map((version) => [named(version), zipOf(version)])), { manifest } = await buildManifest({ zips, here: new Set(zips.keys()) });
    await page.route("https://api.github.com/**", (route) => route.fulfill({ status: 200, contentType: "application/json", headers: { "access-control-allow-origin": "*" }, body: JSON.stringify(live) }));
    await page.route("**/studio/js/releases.json", (route) => route.fulfill({ status: 200, contentType: "application/json", body: JSON.stringify(manifest) }));
    for (const [name, body] of zips) await page.route(new URL(`../releases/${name}`, base).href, (route) => route.fulfill({ status: 200, contentType: "application/zip", body }));
    await page.goto(`${base}#install`, { waitUntil: "domcontentloaded" });
    await page.waitForFunction(() => document.querySelector(".release-source")?.textContent.match(/GitHub/) && !/Checking/.test(document.querySelector(".release-source").textContent));
    return { page, box: page.locator("#download-root"), zips };
  };
  const button = (box) => box.locator(".download-button");

  const none = await open([]);
  await none.box.getByText("Not out yet. Until then, try it in your browser.").waitFor();
  assert.equal(await button(none.box).count(), 0, "no dead button");
  await none.page.close();

  const one = await open([], [OWN]);
  await button(one.box).waitFor();
  assert.equal(await button(one.box).textContent(), `Download ${named(OWN)}`);
  assert.equal(await button(one.box).getAttribute("href"), new URL(`../releases/${named(OWN)}`, base).href, "from this site");
  assert.match(await one.box.textContent(), new RegExp(`Version ${OWN.replaceAll(".", "\\.")}.* KB . firmware 1\\.08 only`));
  assert.ok(await page_top(one.page), "above the version and the steps");
  assert.deepEqual(await one.box.locator(".download-more li").allTextContents(), ["ExtendRR.txt, default settings", "Choose my own settings", "Checksums"]);
  assert.equal(await one.box.getByText("Other versions").count(), 0);
  const coming = one.page.waitForEvent("download"); await button(one.box).click(); assert.equal((await coming).suggestedFilename(), named(OWN));
  await one.page.getByRole("button", { name: "Verify release" }).click(); await one.page.getByText(new RegExp(`Verified ExtendRR ${OWN} SHA-256`)).waitFor();
  /* with settings of Configure: the same place offers them */
  await one.page.evaluate(() => { location.hash = "#configure"; }); await one.page.getByRole("button", { name: "Install with these settings" }).first().click();
  const mine = one.page.waitForEvent("download"); await one.box.getByRole("button", { name: "ExtendRR.txt, my settings from Configure" }).click(); assert.equal((await mine).suggestedFilename(), "ExtendRR.txt");
  await one.page.close();

  const two = await open([github("99.0.0", zipOf("99.0.0")), github(OWN, zipOf(OWN))], [OWN], 390);
  await button(two.box).waitFor();
  await two.page.getByLabel("ExtendRR version").selectOption("v99.0.0");
  assert.equal(await button(two.box).getAttribute("href"), `${HOME_URL}/releases/download/v99.0.0/${named("99.0.0")}`, "not in the folder: GitHub's");
  await two.box.getByText("Other versions").click();
  assert.equal(await two.box.getByRole("link", { name: named(OWN) }).getAttribute("href"), new URL(`../releases/${named(OWN)}`, base).href);
  assert.ok(await fitsWidth(two.page), "fits a phone");
  await two.page.close();

  const wrong = await open([github(OWN, zipOf(OWN), "0".repeat(64))], [OWN]);
  await wrong.box.getByText(/Studio cannot check this version/).waitFor();
  assert.equal(await button(wrong.box).count(), 0, "two checksums for one file: no button");
  await wrong.page.close();
}
const page_top = (page) => page.evaluate(() => { const top = (selector) => document.querySelector(selector).getBoundingClientRect().top; return top("#download-root") < top(".release-picker") && top(".release-picker") < top("[data-extendrr-install]"); });
