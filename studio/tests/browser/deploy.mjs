/*
 * Browser check: the site as a static host would publish it. Serves a copy of
 * a clean checkout below a subpath, as GitHub Pages does, with no network, and
 * opens every section. The runner fails it on any missing file, page error or
 * request to another host.
 */
import assert from "node:assert/strict";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { execFileSync } from "node:child_process";
import { REPO_ROOT, startStaticServer } from "../static-server.mjs";
import { allowErrors } from "./helpers.mjs";

/** A source without a feature table: Studio asks for it once, and shows groups. */
const NO_TABLE = !fs.existsSync(path.join(REPO_ROOT, "source/src/core/features.c"));

export const title = "deploy (packaged site, two builds under a subpath, no network)";

export default async function deploy({ browser }) {
  const root = fs.mkdtempSync(path.join(os.tmpdir(), "extendrr-studio-site-"));
  let server;
  try {
    const packageSite = (...args) => execFileSync(process.execPath, [path.join(REPO_ROOT, "studio/tools/pack-site.mjs"), "--source", REPO_ROOT, "--out", root, ...args]);
    packageSite("--label", "Release test");
    packageSite("--preview", "test", "--label", "Preview test");
    for (const base of [root, path.join(root, "previews/test")]) {
      const archive = path.join(base, "studio/source.tar.gz");
      const entries = execFileSync("tar", ["-tzf", archive], { encoding: "utf8" }).split("\n");
      for (const name of ["studio/wasm/build-menu.sh", "studio/wasm/player.c", "studio/wasm/include/pthread.h", "source/third_party/xz/upstream/ui/pixel_font.h", "source/third_party/tjpgd/tjpgd.c", "source/build.sh", "source/tools/pack_autoexec.py", "source/tools/gen_ui_font.py", "source/config/ExtendRR.txt", "LICENSE"]) assert.ok(entries.includes(name), `source archive contains ${name}`);
      assert.ok(!entries.some((entry) => /(?:^|\/)\.build\/|\.key$|\.UPD$|\.wasm$|source\/work\//.test(entry)), "source archive excludes private and generated material");
      assert.deepEqual(execFileSync("tar", ["-xOf", archive, "studio/wasm/player.c"]), fs.readFileSync(path.join(REPO_ROOT, "studio/wasm/player.c")));
    }
    server = await startStaticServer({ root, base: "/ExtendRR/" });
    const page = await browser.newPage({ viewport: { width: 1280, height: 800 } });
    page.setDefaultTimeout(20000);
    const missing = [];
    page.on("response", (response) => { if (response.status() >= 400 && !(NO_TABLE && response.url().endsWith("/core/features.c"))) missing.push(response.url()); });
    // Offline, Install falls back to the saved release list: the real one, which is empty until this repository has a release.
    const saved = JSON.parse(fs.readFileSync(path.join(root, "studio/js/releases.json"), "utf8")).releases;
    const fallback = `Studio could not reach GitHub${saved.length ? ". Showing the release list saved with Studio." : ", and the release list saved with Studio is empty."}`;
    allowErrors(page, /ERR_INTERNET_DISCONNECTED|api\.github\.com/);
    await page.route("https://api.github.com/**", (route) => route.abort("internetdisconnected"));
    const ready = {
      discover: () => page.locator(".feature-wall a").first().waitFor(),
      learn: () => page.locator("#manual-root h2").first().waitFor(),
      "learn/lessons": () => page.locator("#feature-directory-root .feature-group").first().waitFor({ state: "attached" }),
      "learn/manual": () => page.locator("#manual-root h2").first().waitFor(),
      simulate: () => page.waitForFunction(() => window.extendrrSimulator?.engine),
      configure: () => page.locator(".xrr-cp-summary").getByText(/^No changes from /).waitFor(),
      install: () => page.getByText(fallback, { exact: true }).waitFor(),
      stems: () => page.locator("#stems-root .tool").waitFor(),
      "video/set": () => page.locator("#setvideo-root .tool").waitFor(),
      "video/clip": () => page.locator("#clip-root .drop-zone").waitFor(),
      "learn/tips": () => page.locator("#tips-root h2").first().waitFor(),
      telemetry: () => page.locator("#telemetry-root .drop-zone").waitFor(),
      diagnose: () => page.locator("[data-extendrr-diagnostics]").waitFor(),
    };
    for (const [route, wait] of Object.entries(ready)) {
      await page.goto("about:blank");
      await page.goto(`${server.url}#${route}`, { waitUntil: "load" });
      await wait();
      assert.deepEqual(await page.evaluate(() => [...document.images].filter((image) => image.complete && image.currentSrc && !image.naturalWidth).map((image) => image.src)), [], `${route}: images load`);
    }
    await page.goto(`${server.url}#simulate`);
    const picker = page.getByRole("combobox", { name: "ExtendRR version" });
    await picker.locator("option[value^=http]").last().waitFor({ state: "attached" });
    const preview = await picker.locator("option[value^=http]").last().getAttribute("value");
    await picker.selectOption(preview);
    await page.waitForURL("**/previews/test/studio/#emulate");
    await ready.simulate();
    await picker.locator("option[value^=http]").last().waitFor({ state: "attached" });
    const release = await picker.locator("option[value^=http]").last().getAttribute("value");
    await picker.selectOption(release);
    await page.waitForURL(`${server.url}#emulate`);
    await ready.simulate();
    await page.getByRole("link", { name: "Licences and notices" }).click();
    const source = page.getByRole("link", { name: "Download matching source" });
    await source.waitFor();
    assert.equal((await page.request.get(new URL(await source.getAttribute("href"), page.url()).href)).ok(), true);
    await page.keyboard.press("Escape");
    await page.waitForLoadState("networkidle");
    assert.deepEqual(missing, [], "every file the site asks for is in the checkout");
    await page.close();
  } finally {
    await server?.close();
    fs.rmSync(root, { recursive: true, force: true });
  }
}
