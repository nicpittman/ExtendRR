/*
 * Browser check: the settings file that Configure writes is one page. It starts as the page we ship, gets one line for a setting that
 * is not on it, and loses that line again with the default. Every row shows the player's default, also without a line.
 */
import assert from "node:assert/strict";
import { parseConfig } from "../../js/config.js";
import { openAll, repoFile } from "./helpers.mjs";

export const title = "short file (one page out, one line for each change, defaults without a line)";

export default async function shortFile({ browser, base }) {
  const PAGE = repoFile("source/config/ExtendRR.txt").toString(), FULL = parseConfig(repoFile("source/config/defaults.txt").toString());
  const page = await browser.newPage({ viewport: { width: 1280, height: 900 } });
  await page.goto(`${base}#configure`, { waitUntil: "networkidle" });
  await openAll(page);
  await page.locator("details.xrr-cp-panel").evaluate((node) => { node.open = true; });      // the text is written when it is seen
  const raw = page.locator('[aria-label="Raw ExtendRR.txt preview"]');
  const text = () => raw.evaluate((node) => node.value);
  await page.waitForFunction(() => document.querySelector('[aria-label="Raw ExtendRR.txt preview"]').value);
  const rows = (await text()).replace(/^leave_out = .*\n/m, "").trimEnd();
  assert.equal(rows, PAGE.trimEnd(), "untouched: the page we ship, and what the starting point leaves out");
  // The rows show what the player does without a line: switches and choices.
  const wrong = await page.locator(".xrr-cp-field[data-key]").evaluateAll((nodes, full) => nodes.flatMap((node) => {
    const key = node.dataset.key, toggle = node.querySelector('[role="switch"]'), select = node.querySelector("select");
    const shown = toggle ? (toggle.getAttribute("aria-checked") === "true" ? "on" : "off") : select?.value;
    return shown === undefined || full[key] === undefined || shown === full[key] ? [] : [`${key}: ${shown}, not ${full[key]}`];
  }), { ...FULL, colorfx: "on" });      // its row is a switch: on is the stock assignment
  assert.deepEqual(wrong, []);
  assert.equal(Object.hasOwn(parseConfig(PAGE), "slip"), false, "slip is on, and not on the page");
  const slip = page.locator('.xrr-cp-field[data-key="slip"]').locator('[role="switch"]');      // its card is folded
  await slip.evaluate((node) => node.click());
  assert.match(await text(), /^slip = off$/m);
  await slip.evaluate((node) => node.click());
  assert.doesNotMatch(await text(), /^slip = /m);
  await page.close();
}
