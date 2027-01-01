/* Browser check: Stems. It loads without fetching a model, names the
 * licence-checked models, accepts a batch of local files, fits a phone and never
 * asks for an upload. */
import assert from "node:assert/strict";
import { fitsWidth, phonePage } from "./helpers.mjs";

export const title = "Stems (local USB stem maker, batch files, local downloads, phone)";

export default async function stems({ browser, base }) {
  const page = await browser.newPage({ viewport: { width: 1280, height: 800 } });
  await page.goto(`${base}#discover`);
  await page.getByRole("radio", { name: "Stems", exact: true }).check();
  await page.getByRole("link", { name: "Make stems for your own songs" }).click();
  await page.waitForURL(/#stems$/);
  await page.getByRole("heading", { name: "Make stems for your songs" }).waitFor();
  await page.locator("#stems-model option").first().waitFor({ state: "attached" });
  const models = await page.locator("#stems-model option").allTextContents();
  assert.equal(models.length, 2, "the two licence-checked models");
  assert.ok(models.every((m) => m.includes("MIT")), "each says its weight licence");
  assert.ok(models.some((m) => m.startsWith("SCNet ")), "SCNet is the default option");
  assert.equal(await page.locator("#stems-model").inputValue(), "scnet");
  assert.equal(await page.locator("#stems-format").inputValue(), "flac", "FLAC, not the huge WAV bank, is the default");
  assert.ok(await page.getByText("songs are not uploaded").isVisible());
  assert.equal(await page.locator("#stems-convert").isDisabled(), true, "no folder/songs: no conversion");
  assert.equal(await page.locator("#stems-pick").isEnabled(), true);
  assert.equal(await page.locator("#stems-pick-files").isEnabled(), true);
  assert.equal(await page.locator("#stems-add-files").isEnabled(), true);
  await page.locator("#stems-file-input").setInputFiles([
    { name: "batch-one.mp3", mimeType: "audio/mpeg", buffer: Buffer.from([1, 2, 3]) },
    { name: "batch-two.flac", mimeType: "audio/flac", buffer: Buffer.from([4, 5, 6]) },
    { name: "notes.txt", mimeType: "text/plain", buffer: Buffer.from("not audio") },
  ]);
  assert.equal(await page.locator("#stems-local-rows tr").count(), 2, "the multi-file picker accepts a batch");
  assert.match(await page.locator("#stems-local-summary").textContent(), /2 files added/);
  assert.equal(await page.locator("#stems-convert").isDisabled(), true, "player banks need a USB library match");
  assert.equal(await page.locator("#stems-download").isEnabled(), true, "one or more local files can be downloaded without a USB");
  await page.evaluate(() => {
    const data = new DataTransfer();
    data.items.add(new File([new Uint8Array([7])], "drop-one.wav", { type: "audio/wav" }));
    data.items.add(new File([new Uint8Array([8])], "drop-two.m4a", { type: "audio/mp4" }));
    const drop = document.querySelector("#stems-drop");
    drop.dispatchEvent(new DragEvent("drop", { bubbles: true, cancelable: true, dataTransfer: data }));
  });
  await page.waitForFunction(() => document.querySelectorAll("#stems-local-rows tr").length === 4);
  assert.match(await page.locator("#stems-local-summary").textContent(), /4 files added/);
  assert.equal(await page.locator("#stems-convert").isDisabled(), true, "local files still need a library match");
  assert.equal(await page.locator("#stems-download").isEnabled(), true, "the whole batch can be downloaded without a USB");
  await page.close();

  const phone = await phonePage(browser);
  await phone.goto(`${base}#stems`);
  await phone.getByRole("heading", { name: "Make stems for your songs" }).waitFor(); await phone.locator("#stems-root .tool").waitFor();
  assert.ok(await fitsWidth(phone), "a phone: nothing sticks out");
  await phone.close();
}