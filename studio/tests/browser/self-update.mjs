/*
 * Browser check: a made-up ExtendRR feature, added to a temporary copy of the
 * repository, shows up in Configure, Learn, Discover and Diagnose with no edit
 * under studio/ (tests/fixtures/site-copy.mjs, addMadeUpFeature).
 */
import assert from "node:assert/strict";
import { goTo } from "./helpers.mjs";
import fs from "node:fs";
import { addMadeUpFeature, copySite } from "../fixtures/site-copy.mjs";
import { startStaticServer } from "../static-server.mjs";

export const title = "self-update (a new module, setting and README section need no Studio edit)";

export default async function selfUpdate({ browser }) {
  const site = copySite();
  let server;
  try {
    addMadeUpFeature(site.root);
    server = await startStaticServer({ root: site.root });
    const page = await browser.newPage({ viewport: { width: 1280, height: 800 } });
    page.setDefaultTimeout(10000);
    await page.goto(`${server.url}#configure/all`, { waitUntil: "domcontentloaded" });
    // With a feature table the new line is a feature that can be left out; without one the new "Looper" section
    // of ExtendRR.txt is a group of its own. Both have a switch, a choice and a number.
    const table = fs.existsSync(`${site.root}/source/src/core/features.c`);
    await page.locator("details.xrr-cp-panel").evaluate((node) => { node.open = true; });
    const group = table ? page.locator('[data-feature="looper"]') : page.locator(".xrr-cp-group", { has: page.getByRole("heading", { name: "Looper", exact: true }) });
    await group.waitFor();
    if (table) {
      const include = group.getByRole("switch", { name: "Include Looper" }), raw = page.locator('[aria-label="Raw ExtendRR.txt preview"]');
      await include.click(); assert.match(await raw.inputValue(), /\nleave_out = looper\n/);
      await include.click(); assert.doesNotMatch(await raw.inputValue(), /leave_out = .*looper/);
      await group.locator(".xrr-cf-open").click();
    }
    const size = group.getByRole("combobox", { name: "Loop length" });
    assert.deepEqual(await size.locator("option").allTextContents(), ["Short", "Medium", "Long"], "the words of the file, written as Studio shows a choice");
    assert.deepEqual(await size.locator("option").evaluateAll((options) => options.map((option) => option.value)), ["short", "medium", "long"], "the file gets its own words");
    await size.selectOption("long");
    await group.getByRole("spinbutton", { name: "How much of the loop you hear" }).waitFor();
    await group.getByRole("switch", { name: "Loop roll" }).click();
    // The experimental module is only in the C source: off, under Advanced/Other settings, and not in the file
    // until it is switched on. It has no feature card of its own, but it still needs a row in either layout.
    const phaser = page.locator('.xrr-cp-field[data-key="phaser"]');
    await phaser.waitFor({ state: "attached" });
    const other = page.locator("details.xrr-cp-group", { has: phaser });
    if (!await other.evaluate((node) => node.open)) await other.locator(":scope > summary").click();
    await phaser.getByText(/may be experimental/).waitFor();
    assert.equal(await phaser.getByRole("switch").getAttribute("aria-checked"), "false");
    await phaser.getByRole("switch").click();
    await page.waitForFunction(() => document.querySelector('[aria-label="Raw ExtendRR.txt preview"]').value.includes("phaser = on"));
    const raw = await page.getByRole("textbox", { name: "Raw ExtendRR.txt preview" }).inputValue();
    assert.match(raw, /\nlooper = off\n/);
    assert.match(raw, /\nlooper_size = long\n/);
    assert.match(raw, /\nphaser = on\n/);
    if (process.env.STUDIO_SCREENSHOT) await page.screenshot({ path: process.env.STUDIO_SCREENSHOT.replace(/\.png$/, "-self-update.png"), fullPage: true });

    await page.locator('#primary-nav [data-route="learn"]').click();
    await page.getByRole("link", { name: "Lessons", exact: true }).click();
    const card = page.locator('#feature-directory-root [data-feature-id="loop-roll"]');
    await page.getByText("All features, with pictures", { exact: true }).click();
    await card.getByText("Hold a pad to repeat the last beats. Let go to carry on.").waitFor();
    await card.getByRole("link", { name: "Read in the manual" }).click();
    await page.locator('#manual-root [data-heading-id="loop-roll"]').waitFor();
    await page.locator('#primary-nav [data-route="discover"]').click();

    await goTo(page, "diagnose");
    const root = page.locator("[data-extendrr-diagnostics]");
    await root.locator("label", { hasText: "Choose files" }).locator("input").setInputFiles({
      name: "extendrr_log.txt", mimeType: "text/plain",
      buffer: Buffer.from("1000 tid=2 extendrr v9.9.9 (v9.9.9) loaded pid=2 is_msg_thread=0\n1001 tid=2 MODULE looper ON\n1002 tid=2 CORE_READY\n2000 tid=2 LOOPER could not find the beat\n"),
    });
    // The story has a line of a mod it has never heard of as it is, and finds it; the part for support lists the mod and the line.
    await root.locator(".st-story").getByRole("searchbox").fill("looper could");
    await root.locator(".st-story .st-line").getByText("LOOPER could not find the beat").waitFor();
    await root.locator(".st-fold").first().evaluate((node) => { node.open = true; });
    const summary = page.locator("[data-extendrr-summary]");
    await summary.getByText("looper · ON").waitFor();
    await summary.getByText("Not recognised", { exact: true }).waitFor();
    await page.close();
  } finally {
    await server?.close();
    site.remove();
  }
}
