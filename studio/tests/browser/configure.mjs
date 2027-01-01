/*
 * Browser check: Configure. Short top level, keyboard switches, Details,
 * Review, Find, Color FX bank editing, import and unknown keys. With a feature
 * table in the source: starting points, included or not, and what needs what.
 */
import assert from "node:assert/strict";
import fs from "node:fs";
import { openAll, repoFile, settingRow, startedFrom } from "./helpers.mjs";

/** Without the table the page asks for it once and shows groups instead. */
const TABLE = fs.existsSync(new URL("../../../source/src/core/features.c", import.meta.url));

/** The feature list: what is included, what a starting point does, and that one feature takes others with it. */
async function features(page) {
  const summary = page.locator(".xrr-cp-summary"), feature = (name) => page.locator(`[data-feature="${name}"]`);
  const names = await page.locator("[data-feature]").evaluateAll((nodes) => nodes.map((node) => node.dataset.feature));
  assert.ok(names.length > 20 && names[0] === "core", names.join());
  assert.equal(await feature("core").getByRole("switch", { name: /^Include/ }).count(), 0, "the core cannot be left out");
  const included = () => page.locator('.xrr-cf-include[aria-checked="true"]').count();
  const leaveOut = () => page.getByRole("textbox", { name: "Raw ExtendRR.txt preview", includeHidden: true }).inputValue().then((text) => /^leave_out\s*=\s*(.*)$/m.exec(text)?.[1] ?? "");
  const counts = {};
  for (const title of ["ESSENTIALS", "DJ", "EVERYTHING"]) {
    await page.locator(".xrr-cf-point", { hasText: title }).first().click();
    await summary.getByText(`No changes from ${title}.`).waitFor();
    counts[title] = await included();
  }
  assert.ok(counts.ESSENTIALS < counts.DJ && counts.DJ < counts.EVERYTHING, JSON.stringify(counts));
  assert.equal(counts.EVERYTHING, names.length - 1);
  // Taking one out changes one line of the file, is shown as a change, and comes back with one press.
  const arcade = feature("arcade").getByRole("switch", { name: /^Include/ });
  await arcade.click();
  await summary.getByText("1 change from EVERYTHING.").waitFor();
  assert.match(await leaveOut(), /\barcade\b/);
  await arcade.click();
  await summary.getByText("No changes from EVERYTHING.").waitFor();
}

export const title = "configure (switches, Details, Review, Find, banks, import)";

export default async function configure({ page }) {
  await page.locator('#primary-nav [data-route="configure"]').click();
  await page.locator(".xrr-config-panel").waitFor();
  assert.equal(await page.locator(".xrr-config-panel").isVisible(), true);
  // Short top level: diagnostics stay collapsed under Advanced.
  const summary = page.locator(".xrr-cp-summary");
  const review = page.locator("details.xrr-cp-panel");
  assert.equal(await review.evaluate((node) => node.open), false, "the raw text is one step away");
  await review.evaluate((node) => { node.open = true; });
  await page.waitForFunction(() => document.querySelector('#extendrr-release-version option[value="v1.0.0"]')?.disabled);
  await summary.getByText(/^No changes from /).waitFor();
  assert.equal(await page.locator(".xrr-cf-start").count(), TABLE ? 1 : 0);
  assert.equal(await page.locator("#xrr-cp-all").isVisible(), false, "the short list first");
  await openAll(page);
  if (TABLE) await features(page);
  else assert.equal(await page.locator("details.is-advanced").evaluate((details) => details.open), false);
  const start = await startedFrom(page);
  assert.equal(await page.locator('.xrr-cp-field[data-key="prof"]').isVisible(), false);
  // A switch works from the keyboard and marks only its own row as changed, in plain words.
  const waveRow = await settingRow(page, "wave"), waveName = "Waveform: 3-BAND";
  const waveSwitch = waveRow.getByRole("switch");
  assert.equal(await waveSwitch.getAttribute("aria-label") ?? waveName, waveName);
  await waveSwitch.focus();
  await page.keyboard.press("Space");
  assert.equal(await waveSwitch.getAttribute("aria-checked"), "false");
  await summary.getByText(`1 change from ${start}.`).waitFor();
  assert.equal(await page.locator(".xrr-cp-field.is-changed").count(), 1);
  assert.match(await page.locator('.xrr-cp-field[data-key="wave"] .xrr-cp-timing').textContent(), /^Applies the next time/);
  assert.doesNotMatch(await page.locator(".xrr-cp-groups").innerText(), /restart/i);
  // Details: closed by default; opens inline from the keyboard with the line, default and a manual link.
  assert.equal(await page.locator(".xrr-cp-details:visible").count(), 0);
  const waveDetails = page.getByRole("button", { name: `Details about ${waveName}` });
  await waveDetails.focus();
  await page.keyboard.press("Enter");
  assert.equal(await waveDetails.getAttribute("aria-expanded"), "true");
  const wavePanel = page.locator("#xrr-cp-wave-details");
  await wavePanel.getByText("Read more in the manual", { exact: false }).waitFor();
  const waveText = await wavePanel.innerText();
  assert.match(waveText, /wave = off/);
  assert.match(waveText, /Menu > Screen > Waveform colour/);
  assert.ok(waveText.includes(`The player uses "${/^wave = (\w+)$/m.exec(repoFile("source/config/defaults.txt").toString())[1]}"`), "without the line: the default the player has built in");
  assert.equal(await wavePanel.getByRole("link").getAttribute("data-route"), "learn/manual/3-band-waveforms");
  await page.keyboard.press("Enter");
  assert.equal(await waveDetails.getAttribute("aria-expanded"), "false");
  assert.equal(await wavePanel.isHidden(), true);
  await summary.getByRole("button", { name: "Review" }).click();
  await page.locator(".xrr-cp-changes").getByText("Waveform: 3-BAND · on (player default) → off", { exact: true }).waitFor();      // ExtendRR.txt has no line of it as shipped
  await page.getByText("Review changes and raw text", { exact: true }).click();
  // Find a setting opens the "More options" that holds it, and closes it again when cleared.
  const find = page.getByRole("searchbox", { name: "Find a setting" });
  await find.fill("see-through");
  assert.deepEqual(await page.locator(".xrr-cp-field:visible").evaluateAll((rows) => rows.map((row) => row.dataset.key)), ["menu_alpha"]);
  await find.fill("");
  await page.waitForFunction(() => !document.querySelector('.xrr-cp-field[data-key="menu_alpha"]').checkVisibility());
  // Color FX banks are one line each; Edit opens the per-button editor.
  if (TABLE) await page.locator("[data-feature]", { has: page.locator('.xrr-cp-bank-line[data-key="colorfx_bank2"]') }).locator(".xrr-cf-open").click();
  const bank2 = page.locator('.xrr-cp-bank-line[data-key="colorfx_bank2"]');
  assert.equal(await bank2.locator(".xrr-cp-bank-summary").textContent(), "Filter echo, Pitch+, Noise+, Gate comp");
  assert.equal(await page.locator('.xrr-cp-bank-line[data-key="colorfx"] .xrr-cp-bank-summary').textContent(), "Stock");
  await bank2.locator("summary").click();
  await page.getByRole("combobox", { name: "Bank 2, Dub echo button" }).selectOption("crush");
  assert.equal(await bank2.locator(".xrr-cp-bank-summary").textContent(), "Crush, Pitch+, Noise+, Gate comp");
  await summary.getByText(`2 changes from ${start}.`).waitFor();
  await page.getByLabel("Import ExtendRR.txt").setInputFiles({
    name: "ExtendRR.txt", mimeType: "text/plain", buffer: Buffer.from("# personal\nmenu_alpha = 123\nfuture_key = keep\n"),
  });
  await page.getByText(/Imported\. The file stays on this computer/).waitFor();
  await page.getByText("Review changes and raw text", { exact: true }).click();
  await page.waitForFunction(() => document.querySelector('[aria-label="Raw ExtendRR.txt preview"]').value.includes("future_key"));
  assert.match(await page.getByRole("textbox", { name: "Raw ExtendRR.txt preview" }).inputValue(), /# personal[\s\S]*future_key = keep/);
  // A key Studio does not know still gets a row, and stays in the file.
  assert.equal(await page.locator('.xrr-cp-field.is-unknown[data-key="future_key"]').count(), 1);
}
