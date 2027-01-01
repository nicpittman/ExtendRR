/*
 * Browser check: the landing page and the short list of Configure. The first screen brings the code of no other section, says what
 * ExtendRR is and has three ways on; what is folded opens, and every setting that the player has is still to be found in Configure.
 */
import assert from "node:assert/strict";
import { SETTINGS_SCHEMA } from "../../js/config.js";
import { HOME_URL } from "../../js/project.js";
import { FIRST_SETTINGS } from "../../js/config-quick.js";
import { fileNotes } from "../../js/config-groups.js";
import { parseFeatures, parseMenuRows } from "../../js/feature-table.js";
import { fitsWidth, openAll, phonePage, repoFile } from "./helpers.mjs";

export const title = "landing (light first screen, three buttons, all settings one step away)";

export default async function landing({ browser, base }) {
  for (const page of [await browser.newPage({ viewport: { width: 1440, height: 900 } }), await phonePage(browser)]) {
    const asked = [];
    page.on("request", (request) => asked.push(new URL(request.url()).pathname));
    await page.goto(`${base}`, { waitUntil: "networkidle" });
    assert.deepEqual(asked.filter((name) => /\.wasm$|README\.md$|\/sim\/.*\.js$|\/js\/(?:config|diagnostics|install|telemetry|story|features|stems|setvideo|clip|tips)\b/.test(name)), [], "the first screen needs none of these");
    const buttons = page.locator(".hero-actions a");
    assert.deepEqual(await buttons.allTextContents(), ["Try it in your browser", "Put it on my player", "View on GitHub ↗"]);
    const seen = async (node) => { const box = await node.boundingBox(); return box.y + box.height <= page.viewportSize().height; };
    assert.ok(await seen(buttons.nth(2)), "all three buttons are on the first screen");
    assert.equal(await buttons.nth(2).getAttribute("href"), HOME_URL);
    const github = page.locator(".header-github"); assert.ok(await github.isVisible()); assert.equal(await github.getAttribute("href"), HOME_URL);
    assert.ok(await fitsWidth(page));
    // The link to the quickstart leads to it, and it prints alone.
    const quick = page.locator("#quickstart");
    assert.equal(await quick.locator(".quick-steps > li").count(), 6);
    assert.equal(await quick.locator(".quick-steps").isVisible(), false, "folded, until somebody wants all of it");
    await page.getByRole("link", { name: /New here\?/ }).click();
    await page.waitForFunction(() => Math.abs(document.querySelector("#quickstart").getBoundingClientRect().top) < 60);
    assert.equal(new URL(page.url()).hash, "#discover/quickstart");
    await page.locator("#quick-whole > summary").click();
    await page.emulateMedia({ media: "print" });
    assert.ok(await quick.isVisible()); assert.equal(await page.locator(".hero").isVisible(), false); assert.equal(await page.locator(".site-header").isVisible(), false);
    await page.emulateMedia({ media: "screen" });
    // One word, one picture; the arrow keys go through them.
    const shown = page.locator(".show-card:visible");
    for (const name of ["Songs", "Fun"]) { await page.getByRole("radio", { name, exact: true }).check(); assert.equal(await shown.count(), 1); }
    assert.match(await shown.textContent(), /RR Arcade/); await page.keyboard.press("ArrowLeft"); assert.match(await shown.textContent(), /Stems on the pads/);
    assert.ok(await page.locator(".feature-wall a").count() > 60); assert.ok(await fitsWidth(page));
    await buttons.nth(1).click();
    await page.getByRole("heading", { name: "Put it on your stick" }).waitFor();
    assert.equal(new URL(page.url()).hash, "#install");
    await page.close();
  }

  const page = await browser.newPage({ viewport: { width: 1280, height: 900 } });
  const code = [];
  page.on("request", (request) => { if (/\/source\/src\/.*\.c$/.test(request.url())) code.push(request.url()); });
  await page.goto(`${base}#configure`, { waitUntil: "networkidle" });
  const shown = await page.locator("[data-quick]").evaluateAll((rows) => rows.map((row) => row.dataset.quick));
  assert.deepEqual(shown, [...FIRST_SETTINGS]);
  assert.ok(code.length < 10, `the short list needs no more of the C source than the tables: ${code.length} files`);
  // Both rows of a setting follow each other, and it counts as one change.
  await page.locator('[data-quick="tips"] select').selectOption("off");
  await page.locator(".xrr-cp-summary").getByText(/^1 change from /).waitFor();
  assert.equal(await page.locator('.xrr-cp-field[data-key="tips"] select').inputValue(), "off");
  await openAll(page);
  // Every feature of the player and every setting of its menu and its file has its row, whatever is folded.
  const rows = new Set(await page.locator(".xrr-config-panel [data-key]").evaluateAll((nodes) => nodes.map((node) => node.dataset.key.toLowerCase())));
  const cards = new Set(await page.locator("[data-feature]").evaluateAll((nodes) => nodes.map((node) => node.dataset.feature)));
  const read = (name) => repoFile(`source/${name}`).toString();
  const wanted = new Set([...fileNotes(read("config/defaults.txt")).keys(), ...parseMenuRows(read("src/mods/menu/settings.c")).map((row) => row.key), ...Object.keys(SETTINGS_SCHEMA)]);
  assert.deepEqual([...wanted].filter((key) => key && key !== "leave_out" && !rows.has(key.toLowerCase())), [], "settings that Configure no longer reaches");
  assert.deepEqual(parseFeatures(read("src/core/features.c")).map(({ name }) => name || "core").filter((name) => !cards.has(name)), [], "features that Configure no longer reaches");
  assert.ok(await page.locator('[data-feature="arcade"]').isVisible());
  // Find looks through all of it, open or not; an address opens it too.
  await page.locator(".xrr-cq-all").click();
  await page.getByLabel("Find a setting").fill("arcade");
  assert.ok(await page.locator('[data-feature="arcade"]').isVisible());
  assert.equal(await page.locator("[data-quick]").first().isVisible(), false);
  await page.goto("about:blank");
  await page.goto(`${base}#configure/eq_low`);
  await page.locator('.xrr-cp-field[data-key="eq_low"]').waitFor();
  await page.close();
}
