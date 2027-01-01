/* Browser check: one app. Old addresses land in their section with what stood behind ? and #, every section has the same frame, styles of one
 * section leave the others alone, a session goes from DJ Telemetry to Set video, fetch stays the browser's own after Stems. */
import assert from "node:assert/strict";
import { fitsWidth, phonePage, repoFile } from "./helpers.mjs";

export const title = "one app (old addresses, one frame, all sections in one visit)";

export default async function oneApp({ browser, base }) {
  const page = await browser.newPage({ viewport: { width: 1280, height: 900 } });
  await page.route("https://api.github.com/**", (route) => route.fulfill({ status: 200, contentType: "application/json", body: "[]" }));
  for (const [old, hash, part] of [["clips.html", "#video/clip", "#clip-root"], ["setvideo.html", "#video/set", "#setvideo-root"], ["stems.html", "#stems", "#stems-root"], ["tips.html", "#learn/tips", "#tips-root"]]) {
    await page.goto(new URL(`${old}?songs=3`, base).href);
    await page.waitForURL((url) => url.hash === hash && url.search === "?songs=3" && !url.pathname.endsWith(".html"));
    await page.locator(`${part} > *`).first().waitFor();
    assert.equal(await page.locator("#primary-nav a.active").count(), 1, `${old}: in the menu`);
  }
  const tip = await page.locator("#tips-root [id]").nth(3).getAttribute("id");
  await page.goto("about:blank"); await page.goto(new URL(`tips.html#${tip}`, base).href);
  await page.waitForURL((url) => url.hash === `#learn/tips/${tip}`);
  await page.waitForFunction((id) => { const top = document.getElementById(id)?.getBoundingClientRect().top; return top >= 0 && top < innerHeight; }, tip);

  /* every section in one visit: the frame and the heading look the same wherever one comes from */
  await page.goto("about:blank"); await page.goto(`${base}#discover`); await page.waitForLoadState("networkidle");
  await page.evaluate(() => { window.ownFetch = window.fetch; });
  const frame = () => page.evaluate(() => {
    const look = (node) => { const s = getComputedStyle(node), box = node.getBoundingClientRect(); return [s.color, s.font, s.backgroundColor, Math.round(box.left), Math.round(box.height)].join(" "); };
    return [document.querySelector("header"), document.querySelector("footer")].map(look);
  });
  const h1 = () => page.evaluate(() => { const node = [...document.querySelectorAll("h1")].find((x) => x.offsetParent); const s = getComputedStyle(node); return [s.fontSize, s.fontWeight, s.color, Math.round(node.getBoundingClientRect().left)].join(" "); });
  const first = await frame(), headings = {};
  const go = async (route) => { await page.evaluate((to) => { location.hash = to; }, route); await page.waitForFunction((to) => document.querySelector(`[data-view="${to.split("/")[0] === "emulate" ? "simulate" : to.split("/")[0]}"]`)?.offsetParent, route); await page.waitForFunction(() => [...document.querySelectorAll("main h1")].some((x) => x.offsetParent)); await page.waitForLoadState("networkidle"); };
  for (const route of ["learn/lessons", "learn/tips", "stems", "video/set", "video/clip", "diagnose", "telemetry", "configure", "install"]) {
    await go(route); headings[route] = await h1();
    assert.deepEqual(await frame(), first, `${route}: the same header and footer`);
    assert.equal(await page.evaluate(() => [...document.querySelectorAll("main h1")].filter((x) => x.offsetParent).length), 1, `${route}: one heading`);
  }
  assert.deepEqual([...new Set(Object.values(headings))].length, 1, `one kind of heading: ${JSON.stringify(headings)}`);
  await page.waitForFunction(() => globalThis.Flac); assert.equal(await page.evaluate(() => window.fetch === window.ownFetch), true, "Stems leaves fetch alone");

  /* from a session in DJ Telemetry to its video, with nothing chosen twice */
  await go("telemetry");
  await page.locator("#telemetry-root .drop-zone input").last().setInputFiles({ name: "session-7.rrt", mimeType: "", buffer: repoFile("studio/tests/fixtures/telemetry-recorder.rrt") });
  await page.getByRole("button", { name: "Make a video of it" }).click();
  await page.waitForURL(/#video\/set$/); await page.locator("#setvideo-root .sv-songs tbody tr").first().waitFor();

  /* a file dropped beside a drop zone does not open in the browser instead of Studio */
  assert.equal(await page.evaluate(() => document.querySelector("header").dispatchEvent(new DragEvent("drop", { bubbles: true, cancelable: true, dataTransfer: new DataTransfer() }))), false);
  await page.close();

  const phone = await phonePage(browser);
  for (const route of ["learn/tips", "stems", "video/set", "video/clip", "telemetry"]) {
    await phone.goto("about:blank"); await phone.goto(`${base}#${route}`, { waitUntil: "networkidle" });
    assert.ok(await fitsWidth(phone), `${route}: fits a phone`);
  }
  await phone.close();
}
