/*
 * Browser check: the picture system (css/pictures.css, js/picture.js, js/lightbox.js). On every page a player screen is
 * between 280 and 470 px wide, from a phone to a wide desktop, and any picture opens large with Enter, goes on with the
 * arrow keys, closes with Esc or a click and gives the focus back.
 */
import assert from "node:assert/strict";
import { fitsWidth } from "./helpers.mjs";

export const title = "pictures: one size on every page, and the large view";

const PAGES = { discover: ["#discover", 3], learn: ["#learn/features", 3], configure: ["#configure/all", 3], manual: ["#learn/manual", 1] };

export default async function pictures({ browser, base }) {
  for (const width of [1440, 1100, 390]) {
    const page = await browser.newPage({ viewport: { width, height: 844 } });
    for (const [name, [hash, most]] of Object.entries(PAGES)) {
      await page.goto(base + hash, { waitUntil: "domcontentloaded" });
      if (name === "manual") await page.getByRole("button", { name: "Open all chapters" }).click();
      const seen = page.locator("main [data-view]:not([hidden]) .picture:visible");
      await seen.nth(name === "manual" ? 0 : 1).waitFor();      // the manual has one, the poster
      const boxes = await seen.evaluateAll((nodes) => nodes.map((node) => { const box = node.getBoundingClientRect(); return { x: Math.round(box.x), y: Math.round(box.y), width: Math.round(box.width), tall: node.classList.contains("is-tall"), opening: Boolean(node.closest(".hero-device, .show-card")) }; }));
      assert.deepEqual(boxes.filter((box) => !box.tall && (box.width < 280 || box.width > (box.opening ? 650 : 470))), [], `${name} at ${width}: a picture beside or below its text is 280 to 470 px wide, the one beside the opening words up to 640`);
      const row = Math.max(...boxes.map((box) => boxes.filter((other) => other.y === box.y).length));
      assert.ok(row <= most, `${name} at ${width}: ${row} pictures in a row`);
      assert.ok(await fitsWidth(page), `${name} fits ${width} px`);
    }
    await page.close();
  }

  const page = await browser.newPage({ viewport: { width: 1280, height: 800 } });
  await page.goto(`${base}#learn/features`, { waitUntil: "domcontentloaded" });
  const cards = page.locator("#feature-directory-root .picture"), words = page.locator("#lightbox-title"), large = page.locator(".lightbox-image");
  const titleOf = (index) => cards.nth(index).getAttribute("data-title");
  await cards.nth(1).focus();
  await page.keyboard.press("Enter");
  assert.equal(await words.textContent(), await titleOf(1));
  await page.waitForFunction(() => document.querySelector(".lightbox-image").naturalWidth === 800);
  assert.deepEqual(await large.evaluate((node) => [node.offsetWidth, node.offsetHeight]), [800, 480], "a player screen in its own size");
  await page.keyboard.press("ArrowRight");
  assert.equal(await words.textContent(), await titleOf(2));
  await page.keyboard.press("ArrowLeft");
  await page.keyboard.press("Escape");
  await page.locator("dialog.lightbox").waitFor({ state: "hidden" });
  assert.equal(await page.evaluate(() => document.activeElement.dataset.title), await titleOf(1), "the focus is back on the picture");
  // In Configure too, where the card itself has a button of its own; a click on the large picture closes it.
  await page.goto(`${base}#configure/all`, { waitUntil: "domcontentloaded" });
  const picture = page.locator('[data-feature="tips"] .picture');
  await picture.click();
  await large.click();
  await page.locator("dialog.lightbox").waitFor({ state: "hidden" });
  assert.equal(await page.locator('[data-feature="tips"] .xrr-cf-open').getAttribute("aria-expanded"), "false", "the picture does not open the settings");
  await page.close();
}
