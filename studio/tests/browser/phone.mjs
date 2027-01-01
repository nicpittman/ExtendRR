/*
 * Browser check: phone width and the missing-WASM notice. Without menu.wasm
 * the simulator says so and the rest of Studio works; Configure, the
 * simulator and a manual deep link fit 390 px without sideways scrolling.
 */
import assert from "node:assert/strict";
import fs from "node:fs";
import { allowErrors, fitsWidth, openAll, phonePage } from "./helpers.mjs";

/** With a feature table in the source the rows stand inside their feature. The page asks for it first, so counting features here is too early. */
const TABLE = fs.existsSync(new URL("../../../source/src/core/features.c", import.meta.url));

export const title = "phone layout and missing-WASM notice";

export default async function phone({ browser, base }) {
  // Without menu.wasm the simulator says so plainly; the rest of Studio keeps working.
  const fallback = await phonePage(browser);
  // The browser logs the 404 itself; Studio must not add an unhandled error to it (D02).
  allowErrors(fallback, /status of 404 .*menu\.wasm/);
  await fallback.route("**/wasm/menu.wasm", (route) => route.fulfill({ status: 404 }));
  await fallback.goto(`${base}#simulate`, { waitUntil: "domcontentloaded" });
  await fallback.getByText(/The emulator could not start/).waitFor();
  await fallback.locator(".nav-toggle").click();
  await fallback.locator('#primary-nav [data-route="configure"]').click();
  await fallback.locator(".xrr-config-panel").waitFor();
  await openAll(fallback);
  const banks = fallback.locator('.xrr-cp-bank-line[data-key="colorfx_bank4"]');
  if (TABLE) await fallback.locator("[data-feature]", { has: banks }).locator(".xrr-cf-open").click();
  await banks.locator("summary").click();
  if (TABLE) {
    for (const name of ["cdj view", "song list"]) await fallback.locator(`[data-feature="${name}"] .xrr-cf-open`).click();
  } else {
    await fallback.locator('[data-group="mixer"] .xrr-cp-more summary').click();
    await fallback.locator("details.is-advanced > summary").click();
  }
  await fallback.getByRole("button", { name: "Details about Color FX banks" }).click();
  await fallback.locator("#xrr-cp-colorfx-details dl").waitFor();
  assert.ok(await fitsWidth(fallback), "Configure fits 390 px with editors open");
  await fallback.close();

  // Phone width: the controller stacks without sideways scrolling.
  const phone = await phonePage(browser);
  phone.setDefaultTimeout(30000);
  await phone.goto(`${base}#simulate`, { waitUntil: "domcontentloaded" });
  await phone.waitForFunction(() => window.extendrrSimulator?.engine);
  assert.ok(await fitsWidth(phone), "no sideways scroll at 390 px");
  await phone.close();

  // A deep link into the manual scrolls to its section on a phone, just below the Contents box
  // that stays at the top, without sideways scrolling.
  const reader = await phonePage(browser);
  reader.setDefaultTimeout(30000);
  await reader.goto(`${base}#learn/manual/settings-extendrrtxt`, { waitUntil: "domcontentloaded" });
  await reader.waitForFunction(() => {
    const top = document.querySelector('[data-heading-id="settings-extendrrtxt"]')?.getBoundingClientRect().top ?? -99;
    const bar = document.querySelector(".manual-toc")?.getBoundingClientRect().bottom ?? Infinity;
    return top >= bar - 1 && top < bar + 40;
  });
  assert.ok(await fitsWidth(reader), "manual fits 390 px");
  await reader.close();
}
