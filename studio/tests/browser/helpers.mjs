/*
 * ExtendRR Studio browser check: helpers the step files share. A step file
 * exports `title` and a default async function(ctx); ctx is
 * { browser, page, base } and page is the one 1280 x 800 page the steps share,
 * so a step may rely on the state of the steps it names in NEEDS
 * (tests/browser-check.mjs). Open other pages with browser.newPage or
 * phonePage: the runner watches them for errors. A step cannot skip.
 */
import { API, SAVED } from "../fixtures/releases.mjs";
import fs from "node:fs";
import { settingsVersion } from "../../js/releases.js";
import { HOME_URL } from "../../js/project.js";
import { makeZip, modxFiles, sha256 } from "../fixtures/make-zip.js";

/** Unfold "All features and settings" of Configure, which is closed at first. */
export async function openAll(page) {
  await page.locator(".xrr-cf-point, .xrr-cp-group").first().waitFor();
  const folded = page.locator('.xrr-cq-all[aria-expanded="false"]');
  if (await folded.count()) await folded.click();
}

/**
 * Bring the row of a setting into sight on Configure and return it. A source with a feature table (source/src/core/features.c)
 * has its rows inside their feature, one without has them in groups.
 */
export async function settingRow(page, key) {
  await openAll(page);
  const row = page.locator(`.xrr-cp-field[data-key="${key}"]`);
  await row.evaluate((node) => {
    const open = node.closest("[data-feature]")?.querySelector(".xrr-cf-open[aria-expanded=false]");
    open?.click();
    const more = node.closest("details.xrr-cp-more");
    if (more) more.open = true;
  });
  await row.waitFor();
  return row;
}
/** What Configure compares with: "the release file" or the name of a starting point. */
export const startedFrom = async (page) => /from (.+)\.$/.exec(await page.locator(".xrr-cp-summary").getByText(/changes? from .+\.$|No changes from .+\.$/).textContent())[1];

/** Page -> patterns of errors a step causes on purpose. The runner reads it. */
export const allowedErrors = new WeakMap();
export const allowErrors = (page, ...patterns) => allowedErrors.set(page, [...(allowedErrors.get(page) ?? []), ...patterns]);

/** The version of this checkout, and a made-up release of it: Configure's settings can be installed with no other. */
export const OWN = settingsVersion(repoFile("source/config/ExtendRR.txt").toString());
export const ownZip = () => Buffer.from(makeZip(modxFiles()));
/** A made-up version before every other one: the settings of this checkout are newer than it, whatever its version is. */
export const OLDEST = "0.0.1";
function madeUpRelease(version) {
  const tag = `v${version}`, zip = ownZip(), page = `${HOME_URL}/releases`;
  return {
    tag_name: tag, name: tag, draft: false, prerelease: true, created_at: "2026-12-24T00:00:00Z", published_at: "2026-12-24T00:00:00Z", html_url: `${page}/tag/${tag}`, body: "Made up for this check.",
    assets: [{ name: `ExtendRR-${tag}.zip`, size: zip.length, digest: `sha256:${sha256(zip)}`, browser_download_url: `${page}/download/${tag}/ExtendRR-${tag}.zip` }],
  };
}

/** Answer GitHub's release API on a page from the fixture, with the oldest version behind it; a version of this checkout that is not in it is put in front. */
export const mockReleases = (page) => page.route("https://api.github.com/**", (route) => {
  const list = [...structuredClone(API), madeUpRelease(OLDEST)];
  if (!list.some((release) => release.tag_name === `v${OWN}`)) list.unshift(madeUpRelease(OWN));
  return route.fulfill({ status: 200, contentType: "application/json", body: JSON.stringify(list) });
});

/**
 * Give a page the made-up saved list instead of js/releases.json, which has only what this repository has published: maybe nothing.
 * Studio reads it once, so call this before the page opens. The deploy step uses the real one.
 */
export const mockSavedList = (page) => page.route("**/studio/js/releases.json", (route) => route.fulfill({ status: 200, contentType: "application/json", body: JSON.stringify(SAVED) }));

/** The simulator, as the page exposes it on window.extendrrSimulator. */
export function sim(page) {
  const snap = () => page.evaluate(() => window.extendrrSimulator.snapshot());
  const until = (test, arg) => page.waitForFunction(test, arg);
  const control = (name) => page.locator(`[data-control~="${name}"]`).first();
  const encoder = page.locator(".hw-encoder");
  /** Turn the rotary selector one detent per time, with the scroll wheel. */
  const scroll = async (times) => { for (let i = 0; i < times; i += 1) { await encoder.hover(); await page.mouse.wheel(0, 100); } };
  return { snap, until, control, scroll };
}

/** A section by the menu, also one that stands under More. */
export async function goTo(page, route) {
  const link = page.locator(`#primary-nav [data-route="${route}"]`);
  if (!await link.isVisible()) await page.getByRole("button", { name: "More", exact: true }).click();
  await link.click();
}

/** A file in tests/fixtures/. */
export function fixture(name) { return fs.readFileSync(new URL(`../fixtures/${name}`, import.meta.url)); }

/** A file at the repository root, such as a release ZIP. */
export function repoFile(name) { return fs.readFileSync(new URL(`../../../${name}`, import.meta.url)); }

/** A phone-sized page (390 x 844, touch). Close it at the end of the step. */
export async function phonePage(browser) {
  const page = await browser.newPage({ viewport: { width: 390, height: 844 }, hasTouch: true, isMobile: true });
  page.setDefaultTimeout(10000);
  return page;
}

/** True when the document is no wider than the window: no sideways scrolling. */
export const fitsWidth = (page) => page.evaluate(() => document.documentElement.scrollWidth <= innerWidth);
