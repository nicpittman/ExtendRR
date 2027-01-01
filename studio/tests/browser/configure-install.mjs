/*
 * Browser check: Configure's "Install with these settings". Install chooses
 * Configure's file, says so, refuses an unsafe one with the reason, follows
 * later edits (dropping an older verification) and plans ExtendRR.txt with the
 * custom text. The USB folder is an empty in-memory stand-in and the review is
 * cancelled, so nothing is written. Runs after the install step, whose GitHub
 * fixture route and chosen ZIP it reuses.
 */
import assert from "node:assert/strict";
import { OWN, ownZip, settingRow, startedFrom } from "./helpers.mjs";

export const title = "configure to install (Install with these settings, live edits, unsafe file, plan)";

const source = (page) => page.locator(".config-source");

async function installFromConfigure(page) {
  await page.locator('#primary-nav [data-route="configure"]').click();
  await page.locator("details.xrr-cp-panel").evaluate((details) => { details.open = true; });
  await page.getByRole("button", { name: "Install with these settings →" }).click();
  assert.equal(new URL(page.url()).hash, "#install");
  assert.equal(await page.getByLabel("Use the configuration from Configure").isChecked(), true);
}

export default async function configureInstall({ page }) {
  const configure = page.locator(".xrr-config-panel");

  // The configure step left an imported file that switches no module. This version has its defaults built in, so the file will do.
  await installFromConfigure(page);
  await source(page).getByText(/Using your settings from Configure \((?:\d+ changes?|no changes)\)/).waitFor();
  assert.equal(await source(page).getByRole("alert").count(), 0);
  // A file without any setting starts nothing: Install shows why it cannot be used.
  await page.locator('#primary-nav [data-route="configure"]').click();
  await page.getByLabel("Import ExtendRR.txt").setInputFiles({ name: "ExtendRR.txt", mimeType: "text/plain", buffer: Buffer.from("# only a comment\n") });
  await installFromConfigure(page);
  await source(page).getByRole("alert").getByText(/cannot be installed\. This settings file has no settings\. Studio will not write an empty settings file\./).waitFor();

  // Back to the release settings plus one change.
  await page.locator('#primary-nav [data-route="configure"]').click();
  const everything = page.locator(".xrr-cf-point", { hasText: "EVERYTHING" });
  await (await everything.count() ? everything : page.getByRole("button", { name: "Reset to release" })).click();
  // A starting point asks only when something would be lost: an imported file is unchanged.
  if (!await everything.count()) await page.getByRole("button", { name: "Confirm" }).click();
  await configure.locator(".xrr-cp-summary").getByText(/^No changes from /).waitFor();
  const start = await startedFrom(page);
  await (await settingRow(page, "wave")).getByRole("switch").click();
  await configure.locator(".xrr-cp-summary").getByText(`1 change from ${start}.`).waitFor();
  await installFromConfigure(page);
  await source(page).getByText("Using your settings from Configure (1 change).").waitFor();
  assert.equal(await source(page).getByRole("alert").count(), 0);
  const zipInput = page.getByLabel("Release ZIP", { exact: true });
  await zipInput.setInputFiles({ name: `ExtendRR-v${OWN}.zip`, mimeType: "application/zip", buffer: ownZip() });
  await page.getByRole("button", { name: "Verify release" }).click();
  await page.getByText(`Verified ExtendRR ${OWN} SHA-256. Ready to copy your settings`).waitFor();

  // A later edit in Configure reaches Install and drops the older verification.
  await page.locator('#primary-nav [data-route="configure"]').click();
  await (await settingRow(page, "automix")).getByRole("switch").click();
  await page.locator('#primary-nav [data-route="install"]').click();
  await source(page).getByText("Using your settings from Configure (2 changes).").waitFor();
  assert.equal(await page.getByText(/Ready to copy your settings/).count(), 0, "the older verification is gone");
  await page.locator("details.panel", { hasText: "Optional: let Studio copy the files" }).evaluate((details) => { details.open = true; });
  const choose = page.getByRole("button", { name: "Choose the stick and review the changes" });
  assert.equal(await choose.isDisabled(), true);

  // Verify again and plan against an empty stand-in folder: ExtendRR.txt is written from Configure's text.
  await page.getByRole("button", { name: "Verify release" }).click();
  await page.getByText(/Ready to copy your settings/).waitFor();
  await page.evaluate(() => {
    const missing = async () => { throw new DOMException("Not on this stick", "NotFoundError"); };
    window.showDirectoryPicker = async () => ({ kind: "directory", name: "USB", getFileHandle: missing, getDirectoryHandle: missing });
  });
  await page.getByLabel(/I have backed up the entire USB stick/).check();
  await choose.click();
  const manifest = page.locator("[data-extendrr-install] .notice.warning ol");
  await manifest.getByText(/^Create ExtendRR\.txt with your settings \(\d+ setting lines\)\.$/).waitFor();
  // B03: an edit while the review is open takes the question away, so old settings cannot be confirmed.
  await page.locator('#primary-nav [data-route="configure"]').click();
  await page.locator('.xrr-cp-field[data-key="automix"] [role="switch"]').click();
  await page.locator('#primary-nav [data-route="install"]').click();
  await page.getByText(/this review was closed\. Nothing was changed on the stick/).waitFor();
  assert.equal(await manifest.count(), 0);
  await page.getByRole("button", { name: "Verify release" }).click();
  await page.getByText(/Ready to copy your settings/).waitFor();
  await choose.click();
  await manifest.getByText(/^Create ExtendRR\.txt with your settings/).waitFor();
  assert.doesNotMatch(await manifest.textContent(), /release settings/);
  await page.getByRole("button", { name: "Cancel" }).click();
  await page.getByText("Cancelled. Nothing was changed.").waitFor();

  // One click goes back to the release's own ExtendRR.txt.
  await source(page).getByRole("button", { name: "Use the ExtendRR.txt of the release" }).click();
  assert.equal(await page.getByLabel("Use the configuration from Configure").isChecked(), false);
  assert.equal(await source(page).isHidden(), true);
}
