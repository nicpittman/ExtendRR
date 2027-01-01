/*
 * Browser check: Learn. Leaving Simulate pauses its clock; the feature search
 * finds a README card, and its lesson follows the production menu state.
 */
import assert from "node:assert/strict";
import { sim } from "./helpers.mjs";

export const title = "learn (directory search, paused clock, browser lesson)";

export default async function learn({ page }) {
  const { snap, control, scroll } = sim(page);

  // Pausing Simulate (another route) stops the clock.
  await page.locator('#primary-nav [data-route="learn"]').click();
  await page.locator("#manual-root h2").first().waitFor();                       // Learn opens with the manual, the lessons are its last tab
  assert.deepEqual(await page.locator('[aria-label="Learn"] .section-tabs a').allTextContents(), ["Manual", "Guide", "Buttons", "Lessons"]);
  assert.equal(await page.locator('.section-tabs [aria-current="page"]:visible').textContent(), "Manual");
  assert.equal(await page.locator("#manual-root h1").textContent(), "The manual");
  await page.getByRole("link", { name: "Lessons", exact: true }).click();
  await page.getByText("ExtendRR control chart", { exact: true }).click();
  await page.waitForFunction(() => document.querySelector(".guide-illustration img").naturalWidth > 0);
  const pausedTime = (await snap()).time;
  await page.getByRole("searchbox", { name: "Find a feature" }).fill("ExtendRR song list");
  const tutorial = page.locator('#feature-directory-root [data-feature-id="browser"]').getByRole("link", { name: "Try it →" });
  await tutorial.waitFor();
  await page.waitForTimeout(150);
  assert.equal((await snap()).time, pausedTime);

  // A lesson follows the production menu state. Song list starts on STOCK here: as shipped the choice is made already, and that step is over at once.
  const shipped = await page.evaluate(async () => (await fetch(new URL("../source/config/ExtendRR.txt", document.baseURI))).text());
  const applyConfig = (text) => page.evaluate((config) => window.extendrrSimulator.applyConfig(config), text);
  assert.match(shipped, /^browser = mods/m);
  await applyConfig(shipped.replace(/^browser = mods/m, "browser = stock"));
  await tutorial.click();
  const lesson = page.locator('[data-lesson="browser"]');
  assert.match(await lesson.textContent(), /1 of 10/);
  await lesson.getByText(/^Press MENU\.$/).waitFor();
  await lesson.getByRole("button", { name: "Hint" }).click();
  await lesson.getByText(/press M on the keyboard/).waitFor();
  await control("menu").focus();
  await page.keyboard.press("m");
  await lesson.getByText(/Turn the browse knob to Browse and songs/).waitFor();
  for (let i = 0; i < 20 && (await snap()).menu.label !== "Browse and songs"; i += 1) await scroll(1);
  await lesson.getByText(/Push to open Browse and songs/).waitFor();
  await control("knob").click();
  await lesson.getByText(/Turn the browse knob to Song list/).waitFor();
  for (let i = 0; i < 20 && (await snap()).menu.label !== "Song list"; i += 1) await scroll(1);
  await lesson.getByText(/Push to open the choice/).waitFor();
  await control("knob").click();
  await lesson.getByText(/until (?:ExtendRR|EXTENDRR) is shown/).waitFor();
  await scroll(1);
  await lesson.getByText(/Push to set (?:ExtendRR|EXTENDRR)/).waitFor();
  await control("knob").click();
  await lesson.getByText(/Press BACK until the PLAY screen appears/).waitFor();
  for (let i = 0; i < 5 && (await snap()).overlay === "menu"; i += 1) { await control("back").click(); await page.waitForTimeout(400); }      // page by page
  await lesson.getByText(/Press BROWSE/).waitFor();
  await control("browse").click();
  await lesson.getByText(/LOAD 2/).waitFor();
  assert.equal((await snap()).overlay, "browser");
  await lesson.getByRole("button", { name: "Exit lesson" }).click();

  // With Keys for screens on STOCK the same lesson begins with SHIFT + MENU, and its hint is HOLD.
  assert.doesNotMatch(shipped, /^screen_keys\b/m);
  await applyConfig(`${shipped}\nscreen_keys = stock\n`);
  await page.evaluate(() => { location.hash = "#emulate/browser"; });
  await lesson.getByText(/^Hold either SHIFT and press MENU\.$/).waitFor();
  await lesson.getByRole("button", { name: "Hint" }).click();
  await lesson.getByText(/switch on HOLD/).waitFor();
  assert.equal(await page.locator('.xdj-deck-1 [data-control~="shift"].tutorial-highlight').count(), 1);
  await lesson.getByRole("button", { name: "Exit lesson" }).click();
  await applyConfig(shipped);
}
