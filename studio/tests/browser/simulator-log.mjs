/*
 * Browser check: the simulator's log goes straight to Diagnose. Simulate's
 * "Open in Diagnose" shows Diagnose with the simulated extendrr_log.txt, marked
 * as the simulator's, with its modules read as normal.
 */
import assert from "node:assert/strict";

export const title = "simulator log to Diagnose (Open in Diagnose, simulator label, modules)";

export default async function simulatorLog({ page }) {
  await page.locator('#primary-nav [data-route="simulate"]').click();
  await page.waitForFunction(() => window.extendrrSimulator?.engine);
  const open = page.getByRole("button", { name: "Open in Diagnose" });
  await open.waitFor();
  await open.click();
  assert.equal(new URL(page.url()).hash, "#diagnose");
  const summary = page.locator('[data-extendrr-summary][data-origin="simulator"]');
  await summary.waitFor({ state: "attached" });
  await page.locator("[data-extendrr-diagnostics] .st-fold").first().evaluate((node) => { node.open = true; });
  await summary.getByText("From Studio's emulator (simulated player).").waitFor();
  const text = await summary.textContent();
  assert.match(text, /\b[a-z_]+ · ON\b/, "loaded modules are listed");
  assert.match(text, /CORE_READY: found/);
  assert.match(text, /firmware not part of a simulated log/);
  assert.doesNotMatch(text, /Load failed|do not confirm startup/);
  assert.match(await page.locator("[data-extendrr-diagnostics]").textContent(), /Using the log from Studio's emulator \(\d+ lines\)/);
  await page.locator("[data-extendrr-diagnostics] .st-story .st-line").first().waitFor(); // the emulator's log is a story too
}
