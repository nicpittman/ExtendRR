/*
 * Browser check: what Configure leaves out does not exist in the emulator either: the same ExtendRR.txt starts the same C core.
 * Needs a source with a feature table (source/src/core/features.c); without one there is nothing to leave out.
 */
import assert from "node:assert/strict";
import fs from "node:fs";
import { mockReleases } from "./helpers.mjs";

export const title = "left out (a starting point in Configure, the emulator, Diagnose)";

export default async function leftOut({ browser, base }) {
  if (!fs.existsSync(new URL("../../../source/src/core/features.c", import.meta.url))) return;
  const page = await browser.newPage({ viewport: { width: 1280, height: 900 } });
  page.setDefaultTimeout(15000);
  await mockReleases(page);
  await page.goto(`${base}#configure`);
  const point = (title) => page.locator(".xrr-cf-point", { hasText: title }).first();
  await point("ESSENTIALS").click();
  await page.locator(".xrr-cp-summary").getByText("No changes from ESSENTIALS.").waitFor();
  await page.locator("[data-feature='core'] .xrr-cf-open").waitFor({ state: "attached" });
  const wanted = await page.locator(".xrr-cf-include").evaluateAll((nodes) => nodes.filter((node) => node.getAttribute("aria-checked") === "true").map((node) => node.closest("[data-feature]").dataset.feature));
  await page.locator('#primary-nav [data-route="simulate"]').click();
  await page.waitForFunction(() => window.extendrrSimulator?.engine);
  await page.getByRole("button", { name: "Open in Diagnose" }).click();
  const text = await page.locator('[data-extendrr-summary][data-origin="simulator"]').textContent();
  const line = /Not included \(leave_out\): ([^.]*)\./.exec(text)?.[1].split(", ") ?? [];
  assert.ok(line.includes("arcade") && line.includes("demo") && line.includes("radio"), `left out: ${line.join()}`);
  assert.ok(wanted.length > 3 && !line.includes("menu") && !line.includes("cdjview") && !line.includes("wave"), `included: ${wanted.join()}`);
  assert.doesNotMatch(text, /\barcade · (?:ON|READY|OFF)\b/);
  await page.close();
}
