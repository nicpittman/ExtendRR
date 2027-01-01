/*
 * Browser check: moving around without a mouse. The skip link keeps the section
 * on screen, navigation moves focus to what it shows, Escape closes the phone
 * menu, every section has the footer, and saved preferences can be cleared.
 */
import assert from "node:assert/strict";
import { phonePage } from "./helpers.mjs";

export const title = "navigation (skip link, focus, Escape, footer, clear preferences)";

const focused = (page) => page.evaluate(() => {
  const node = document.activeElement;
  return node.id || node.className || node.tagName;
});

export default async function navigation({ browser, base }) {
  const page = await browser.newPage({ viewport: { width: 1280, height: 800 } });
  page.setDefaultTimeout(10000);
  await page.goto(`${base}#diagnose`, { waitUntil: "networkidle" });
  assert.equal(await focused(page), "BODY", "the first load does not move focus");
  // The skip link goes to the content of the section on screen, not to Discover.
  await page.keyboard.press("Tab");
  await page.keyboard.press("Enter");
  assert.equal(await focused(page), "main");
  assert.equal(new URL(page.url()).hash, "#diagnose");
  assert.equal(await page.locator('[data-view="diagnose"]').isVisible(), true);
  // Navigation moves focus to the new section's title, a deep link to its target, Back too.
  const go = async (route) => {
    const link = page.locator(`#primary-nav [data-route="${route}"]`);
    if (!await link.isVisible()) await page.getByRole("button", { name: "More", exact: true }).press("Enter");
    await link.press("Enter");
  };
  await go("learn");
  assert.equal(await focused(page), "manual-root");
  await page.locator("#manual-root h2").first().waitFor();
  await page.getByRole("link", { name: "Lessons", exact: true }).press("Enter");
  assert.equal(await focused(page), "learn-title");
  await page.getByRole("link", { name: "the manual", exact: true }).press("Enter");
  assert.equal(await focused(page), "manual-root");
  await page.goBack();
  assert.equal(await focused(page), "learn-title");
  // "Learn" again, far down in the manual: back to its beginning.
  await go("learn");
  await page.getByRole("button", { name: "Open all chapters" }).click();
  await page.evaluate(() => document.querySelector('[data-heading-id="stems"]').scrollIntoView({ behavior: "instant" }));
  await page.waitForFunction(() => scrollY > 3000 && location.hash === "#learn/manual/stems");
  await go("learn");
  await page.waitForFunction(() => scrollY === 0 && location.hash === "#learn");
  // The simulator gets focus itself: its keyboard shortcuts only work inside it.
  await go("simulate");
  await page.waitForFunction(() => window.extendrrSimulator?.engine);
  assert.equal(await page.evaluate(() => document.activeElement === window.extendrrSimulator.root), true);
  await page.keyboard.press("m");         // MENU alone is ours, with SHIFT it is the player's
  await page.waitForFunction(() => window.extendrrSimulator.snapshot().overlay === "menu");
  // More opens and closes by the keyboard, and the focus stays with it.
  const more = page.getByRole("button", { name: "More", exact: true });
  await more.press("Enter"); assert.equal(await more.getAttribute("aria-expanded"), "true"); await page.locator("#nav-more a").first().focus();
  await page.keyboard.press("Escape"); assert.equal(await more.getAttribute("aria-expanded"), "false"); assert.equal(await more.evaluate((node) => node === document.activeElement), true);
  // Every section shows the notices and what is stored.
  const footer = page.locator(".site-footer");
  for (const route of ["discover", "learn", "simulate", "configure", "install", "stems", "video", "diagnose", "telemetry"]) {
    if (route === "install") await page.route("https://api.github.com/**", (handler) => handler.fulfill({ status: 200, contentType: "application/json", body: "[]" }));
    await go(route);
    assert.equal(await footer.isVisible(), true, `${route} has the footer`);
  }
  const notices = await page.request.get(new URL(await footer.getByRole("link", { name: "Licences and notices" }).getAttribute("href"), base).href);
  assert.match(await notices.text(), /MIT License/);
  await footer.getByRole("link", { name: "Licences and notices" }).click();
  const licenceDialog = page.getByRole("dialog", { name: "Licences and notices" });
  await licenceDialog.getByText(/MIT License/).waitFor();
  await page.keyboard.press("Escape");
  assert.equal(await licenceDialog.count(), 0);
  await page.evaluate(() => { localStorage.setItem("extendrr-studio-hints", "off"); localStorage.setItem("unrelated", "keep"); });
  await footer.getByRole("button", { name: "Clear saved preferences" }).click();
  await footer.getByText(/^Cleared\./).waitFor();
  assert.deepEqual(await page.evaluate(() => Object.keys(localStorage)), ["unrelated"]);
  await page.close();

  const phone = await phonePage(browser);
  await phone.goto(`${base}#discover`, { waitUntil: "domcontentloaded" });
  const toggle = phone.locator(".nav-toggle");
  await toggle.click();
  await phone.locator("#primary-nav").getByRole("link", { name: "Install" }).focus();
  await phone.keyboard.press("Escape");
  assert.equal(await phone.locator("#primary-nav").isVisible(), false);
  assert.equal(await toggle.evaluate((node) => node === document.activeElement), true, "focus returns to the menu button");
  await phone.close();
}
