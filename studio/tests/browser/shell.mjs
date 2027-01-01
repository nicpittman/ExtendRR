/* Browser check: the shell loads on Discover, the landing page, with its artwork. */
import assert from "node:assert/strict";
import { mockSavedList } from "./helpers.mjs";

export const title = "shell (Discover, title, artwork)";

export default async function shell({ page, base }) {
  await mockSavedList(page);      // the steps after this one need releases that Studio has no source of
  await page.goto(`${base}#discover`, { waitUntil: "networkidle" });
  assert.match(await page.title(), /^ExtendRR: free XDJ-RR mod/);
  assert.equal(await page.locator('[data-view="discover"]').isVisible(), true);
  await page.waitForFunction(() => document.querySelector(".hero-device img").naturalWidth > 0);
}
