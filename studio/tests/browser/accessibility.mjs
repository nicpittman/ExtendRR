/*
 * Browser check: the emulator is announced as busy until it can be used, its rotary selector and jogs can be used with the keyboard
 * and by a screen reader, and every address of the emulator, old or new, bare or typed over another one, leads to it.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import assert from "node:assert/strict";
import { KEY, OP } from "../../sim/input.js";

export const title = "accessibility (busy, rotary selector and jog by keyboard, the emulator's addresses)";

export default async function accessibility({ browser, base }) {
  const page = await browser.newPage({ viewport: { width: 1280, height: 800 } });
  page.setDefaultTimeout(15000);
  let release;
  const gate = new Promise((resolve) => { release = resolve; });
  await page.route("**/wasm/menu.wasm", async (route) => { await gate; await route.continue(); });
  await page.goto(`${base}#emulate`, { waitUntil: "domcontentloaded" });
  const root = page.locator("#simulator-root"), busy = () => root.getAttribute("aria-busy");
  await page.waitForFunction(() => Boolean(window.extendrrSimulator));
  assert.equal(await busy(), "true", "busy while the C code is on its way");
  release();
  await page.waitForFunction(() => window.extendrrSimulator.engine && document.querySelector("#simulator-root").getAttribute("aria-busy") === "false");

  await page.evaluate(() => {
    const engine = window.extendrrSimulator.engine, key = engine.key.bind(engine);
    window.sentKeys = [];
    engine.key = (...args) => { window.sentKeys.push(args); return key(...args); };
  });
  const sent = async () => { await page.waitForTimeout(50); return page.evaluate(() => window.sentKeys.splice(0)); };
  await page.locator(".hw-encoder").focus();
  await page.keyboard.press("ArrowRight");
  assert.deepEqual((await sent()).map(([id, , op, value]) => [id, op, value]), [[KEY.KNOB, OP.TURN, 1]]);
  await page.locator(".hw-jog").first().focus();
  await page.keyboard.press("ArrowRight");
  assert.deepEqual((await sent()).map(([id, deck, op]) => [id, deck, op]), [[KEY.JOG, 1, OP.TURN]]);

  const top = page.locator('[data-control="jog-touch-1"]'), touch = [[KEY.JOG_TOUCH, 1, OP.DOWN], [KEY.JOG_TOUCH, 1, OP.UP]];
  const touches = async () => (await sent()).map((key) => key.slice(0, 3));
  await top.focus();
  await page.keyboard.down("Enter");
  assert.equal(await top.getAttribute("aria-pressed"), "true");
  await page.keyboard.up("Enter");
  assert.deepEqual(await touches(), touch, "Enter: one touch, and no PUSH");
  await top.evaluate((node) => node.click());
  assert.deepEqual(await touches(), touch, "a screen reader's click: one touch");
  await page.evaluate(() => document.activeElement.blur());
  await top.click();
  assert.deepEqual(await touches(), touch, "the mouse: one touch");
  await page.keyboard.press("ArrowDown");
  assert.deepEqual((await sent()).map(([id, , op, value]) => [id, op, value]), [[KEY.KNOB, OP.TURN, 1]], "after a click on the jog the arrow keys are still the rotary selector's");

  const there = async (hash) => {
    await page.waitForFunction(() => location.hash === "#emulate");
    assert.equal(await page.locator('[data-view="simulate"]').isVisible(), true, `${hash} shows the emulator`);
    assert.equal(await page.locator('[data-view="discover"]').isVisible(), false, `${hash} does not show Discover`);
  };
  for (const hash of ["#emulate", "#emulator", "#simulate"]) {
    await page.goto("about:blank");
    await page.goto(`${base}${hash}`, { waitUntil: "domcontentloaded" }); await there(`opened, ${hash}`);
    await page.reload({ waitUntil: "domcontentloaded" }); await there(`loaded again, ${hash}`);
    await page.evaluate(() => { location.hash = "#learn"; });
    await page.locator('[data-view="learn"]').waitFor();
    await page.evaluate((to) => { location.hash = to; }, hash); await there(`typed over #learn, ${hash}`);
    await page.goBack(); await page.waitForFunction(() => location.hash === "#learn");
    await page.goForward(); await there(`back and forward, ${hash}`);
  }
  await page.close();
}
