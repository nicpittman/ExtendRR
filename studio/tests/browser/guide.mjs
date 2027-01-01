/* Browser check: Learn's guide has the text of the player, its contents list and deep links; and it fits a phone. */
import assert from "node:assert/strict";

export const title = "guide (the player's own text, contents, deep link)";

export default async function guide({ browser, base }) {
  const reader = await browser.newPage();
  const state = (expression, arg) => reader.waitForFunction(expression, arg);
  await reader.goto(`${base}#learn/guide/cdj-view-zoom`, { waitUntil: "domcontentloaded" });
  await state(() => Math.abs(document.querySelector('[data-guide-id="cdj-view-zoom"]')?.getBoundingClientRect().top ?? 999) < 40);
  assert.equal(await reader.locator("#manual-root").isHidden() && await reader.locator("#learn-index").isHidden(), true);
  assert.equal(await reader.locator("#guide-root h2").count(), 12);
  await reader.locator('#guide-root [data-guide-id="cdj-view-zoom"]').getByText("MENU > Screen > CDJ View > Zoom").waitFor();
  await reader.locator("#guide-root .manual-toc").getByRole("link", { name: "Song list", exact: true }).click();
  await state(() => Math.abs(document.querySelector('[data-guide-id="song-list"]').getBoundingClientRect().top) < 40);
  assert.equal(new URL(reader.url()).hash, "#learn/guide/song-list");
  await reader.setViewportSize({ width: 390, height: 800 });
  assert.ok(await reader.evaluate(() => document.documentElement.scrollWidth <= innerWidth), "no sideways scrolling");
  await reader.close();
}
