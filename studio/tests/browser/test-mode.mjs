/*
 * Browser check: Test mode in Configure and in Install. Configure shows it as a setting of its own; Install asks what the stick is
 * for, starts on "For playing" and writes that one line, also into a settings file that is on the stick already. The folder is the
 * page's private file system, as in usb-write.mjs.
 */
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { OWN, mockReleases, mockSavedList, ownZip } from "./helpers.mjs";

export const title = "test mode (Configure's setting, Install's choice, one line on the stick)";
const MINE = "# my stick\r\nrrfx = on\r\ntest_profile = standard\r\nmenu = on\r\n";

export default async function testMode({ browser, base }) {
  const page = await browser.newPage({ viewport: { width: 1280, height: 800 } });
  const picture = async (name, node) => { if (process.env.STUDIO_PICTURES) { fs.mkdirSync(process.env.STUDIO_PICTURES, { recursive: true }); await node.scrollIntoViewIfNeeded(); await page.screenshot({ path: path.join(process.env.STUDIO_PICTURES, `${name}.png`) }); } };
  page.setDefaultTimeout(20000);
  await mockReleases(page); await mockSavedList(page);

  // Configure
  await page.goto(`${base}#configure`, { waitUntil: "domcontentloaded" });
  const row = page.locator('.xrr-cp-field[data-key="test_profile"]');
  await row.waitFor();
  assert.equal(await row.count(), 1);
  assert.equal(await row.locator("select").inputValue(), "standard");
  assert.equal(await row.locator("xpath=ancestor::details").count(), 0, "it is in view, behind nothing");
  await picture("studio-configure", row);
  await row.locator("select").selectOption("developer");
  await page.locator(".xrr-cp-summary").getByText(/^1 change from /).waitFor();
  await picture("studio-configure-developer", row);
  await page.getByLabel("Find a setting").fill("test mode");
  assert.equal(await row.isVisible(), true, "Find finds it");
  await page.getByLabel("Find a setting").fill("");
  await row.getByRole("button", { name: /Back to default/ }).click();
  await page.locator(".xrr-cp-summary").getByText(/^No changes from /).waitFor();

  // Install, with a stick that has settings
  await page.locator('#primary-nav [data-route="install"]').click();
  await page.waitForFunction(() => document.querySelector("#extendrr-release-version:not([disabled])"));
  const mode = page.getByLabel("This stick is"), version = page.getByLabel("ExtendRR version");
  await version.selectOption("v1.1.0");
  assert.equal(await mode.isVisible(), false, "a version without the setting has no such choice");
  await version.selectOption(`v${OWN}`);
  assert.equal(await mode.inputValue(), "standard", "For playing comes first");
  await page.evaluate(async (text) => {
    const root = await navigator.storage.getDirectory(), write = async (name, value) => { const stream = await (await root.getFileHandle(name, { create: true })).createWritable(); await stream.write(value); await stream.close(); };
    await write("autoexec.bin", "an older release"); await write("ExtendRR.txt", text);
    window.showDirectoryPicker = async () => root;
  }, MINE);
  const onStick = () => page.evaluate(async () => (await (await (await navigator.storage.getDirectory()).getFileHandle("ExtendRR.txt")).getFile()).text());
  await page.getByLabel("Release ZIP", { exact: true }).setInputFiles({ name: `ExtendRR-v${OWN}.zip`, mimeType: "application/zip", buffer: ownZip() });
  const verify = page.getByRole("button", { name: "Verify release" }), choose = page.getByRole("button", { name: "Choose the stick and review the changes" });
  await page.locator("details.panel", { hasText: "Optional: let Studio copy the files" }).evaluate((details) => { details.open = true; });
  await page.getByLabel(/I have backed up the entire USB stick/).check();
  const review = async () => { await verify.click(); await page.getByText(new RegExp(`Verified ExtendRR ${OWN.replaceAll(".", "\\.")} SHA-256`)).waitFor(); await choose.click(); await page.getByRole("button", { name: "Write these changes" }).waitFor(); };

  await review();      // nothing chosen: the file stays as it is
  await page.getByText("Settings the player will read", { exact: true }).click();
  await page.getByText("Existing ExtendRR.txt on this stick", { exact: true }).waitFor();
  await page.getByRole("button", { name: "Cancel" }).click();

  await mode.selectOption("developer");
  assert.equal(await choose.isDisabled(), true, "another choice drops the verification");
  await picture("studio-install", mode);
  await review();
  await page.getByText("Settings the player will read", { exact: true }).click();
  await page.getByText("Existing ExtendRR.txt on this stick, with another test mode", { exact: true }).waitFor();
  assert.equal(await onStick(), MINE, "nothing is written before the confirmation");
  await page.getByRole("button", { name: "Write these changes" }).click();
  await page.getByText(/files written and checked/).waitFor();
  assert.equal(await onStick(), MINE.replace("test_profile = standard", "test_profile = developer"), "one line, and not one byte more");

  // Without a file on the stick to keep: the release's own settings with that line
  const saved = page.waitForEvent("download");
  await page.getByRole("button", { name: "Download ExtendRR.txt" }).click();
  const text = fs.readFileSync(await (await saved).path(), "utf8");
  assert.deepEqual(text.match(/^test_profile *=.*$/gm), ["test_profile = developer"]);
  await page.close();
}
