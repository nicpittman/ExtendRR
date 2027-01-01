/*
 * The pictures of README.md and Studio (images/): the preview, which is also what a shared link shows, the four panels, the poster and the control chart. Everything on them is
 * ExtendRR's own: the screens are those of tools/feature-pictures.mjs (the emulator, with its made-up songs), the rest is drawn here.
 *   STUDIO_PLAYWRIGHT=<.../playwright/index.mjs> node studio/tools/readme-pictures.mjs [--font <Inter.ttf>]
 * Needs Chrome and Playwright, as tests/browser-check.mjs does; without --font the letters are the computer's own. Run it again after
 * feature-pictures.mjs. Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";
import { parseArgs } from "node:util";

const { values } = parseArgs({ options: { font: { type: "string" } } });
const ROOT = fileURLToPath(new URL("../../", import.meta.url));
const CHROME = [process.env.STUDIO_CHROME, "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome", "/usr/bin/google-chrome", "/usr/bin/chromium"].find((file) => file && fs.existsSync(file));
const VERSION = /^#define XRR_VERSION\s+"([^"]+)"/m.exec(fs.readFileSync(path.join(ROOT, "source/src/core/xrr.h"), "utf8"))[1];
const screen = (name) => {
  const file = path.join(ROOT, "studio/assets/features", `${name}.png`);
  if (!fs.existsSync(file)) throw new Error(`No screen ${name}: run feature-pictures.mjs first`);
  return pathToFileURL(file).href;
};

/** Screen, name, how to get there: the poster. */
const POSTER = [
  ["deck-3", "Three decks", "PUSH on a song"], ["song-list", "Song list", "BROWSE"], ["fx-page", "Effects on one page", "SHIFT + COLOR FX"],
  ["stems", "Stems", "BEAT LOOP"], ["songs-with-stems", "Songs with stems", "Stems page"], ["cdj-view", "CDJ View", "SHIFT + TURN"],
  ["vj-view", "VJ View", "SHIFT + TURN"], ["deck-4-a-fourth-song", "Four decks", "Number of decks"], ["groovebox", "Groovebox", "hold SLIP LOOP"],
  ["automix", "Automix", "Menu"], ["keep-songs", "Song rescue", "The stick came out"], ["sample-pad", "Sample pad", "hold HOT CUE"],
  ["menu", "Menu", "MENU"], ["arcade", "RR Arcade", "Menu > Fun"], ["flac", "FLAC files", "BROWSE"],
];
const PANELS = [
  ["deck-4-a-fourth-song", "Up to four decks", "Each with its own waveform, cues and SYNC"], ["cdj-view", "New deck screens", "Large waveforms, phase meter, four layouts"],
  ["fx-page", "Every effect on the pads", "All 8 Beat FX and 16 Color FX"], ["stems", "Stems", "Mute vocals, melody or drums"],
];
const LOGO = pathToFileURL(path.join(ROOT, "images/extendrr-logo-for-dark.svg")).href;
/** What a key does: the control chart. The same words as config/START-HERE.txt and the table in README.md. */
const CONTROLS = [
  [["MENU"], "The menu"], [["SHIFT", "MEMORY"], "Slip on, off"],
  [["BROWSE"], "Your songs"], [["SHIFT", "DELETE"], "Reverse"],
  [["SHIFT", "TURN"], "Another screen"], [["SHIFT", "AUX knob"], "Vinyl brake time"],
  [["hold SHIFT"], "What SHIFT does with every button"], [["SHIFT", "LEVEL/DEPTH"], "Any Beat FX time"],
  [["SHIFT", "COLOR FX"], "Effects on one page"], [["SHIFT", "LOAD"], "Load on Deck 3, in the song list"],
  [["SHIFT", "BACK"], "Close. Again: the stock decks"], [["hold both SHIFT"], "ExtendRR off or on"],
];
const keys = (list) => list.map((key) => `<kbd>${key}</kbd>`).join("<i>+</i>");
const CREDIT = "by <b>Nic Pittman</b> (pco2.io), built on RRMODS by Johan Li and contributors";
const STYLE = `
  ${values.font ? `@font-face { font-family: Letters; font-weight: 100 900; src: url("${pathToFileURL(path.resolve(values.font)).href}"); }` : ""}
  * { box-sizing: border-box; margin: 0; }
  body { width: 1280px; background: #0b1118; color: #eef1f3; font: 400 18px/1.4 ${values.font ? "Letters, " : ""}system-ui, sans-serif; }
  h1 { font-weight: 800; letter-spacing: -.03em; line-height: 1; } b { font-weight: 650; color: #eef1f3; }
  .dim { color: #98a3ad; } img { display: block; border: 1px solid #3a444d; border-radius: 6px; } img.logo { border: 0; border-radius: 0; }
  kbd { font: 650 17px/1 ${values.font ? "Letters, " : ""}system-ui, sans-serif; display: inline-block; padding: 9px 11px; background: #262d34; border: 1px solid #46515b; border-bottom-width: 3px; border-radius: 7px; }
  i { font-style: normal; color: #6c7780; margin: 0 7px; }`;
const PAGES = {
  "extendrr-preview": [640, `
    <div style="position:absolute;left:64px;top:84px;width:520px"><img class="logo" src="${LOGO}" style="width:390px">
      <h1 style="font-size:60px;line-height:1.06;margin:52px 0 24px">Your XDJ-RR, completely overhauled.</h1>
      <p style="font-size:25px;line-height:1.4" class="dim">Up to four decks, stems, FLAC, 24 effects and new screens. Free, from a USB stick.</p></div>
    <p style="position:absolute;left:64px;bottom:60px;font-size:24px;font-weight:650;color:#4fc3ff">Power off = stock</p>
    <img src="${screen("deck-4-a-fourth-song")}" style="position:absolute;left:624px;top:52px;width:600px"><img src="${screen("stems")}" style="position:absolute;left:760px;top:330px;width:464px;box-shadow:0 0 0 8px #0b1118">`],
  "extendrr-four-panels": [1120, `
    <div style="padding:48px 56px 0;display:flex;justify-content:space-between;align-items:center"><img class="logo" src="${LOGO}" style="width:290px">
      <p style="font-size:22px" class="dim">Your XDJ-RR, completely overhauled. <b style="color:#4fc3ff">Power off = stock.</b></p></div>
    <div style="padding:36px 56px 0;display:grid;grid-template-columns:repeat(2,1fr);gap:34px 28px">${PANELS.map(([file, name, says]) => `<div><img src="${screen(file)}" style="width:100%"><p style="margin-top:14px"><b style="font-size:27px;font-weight:750;letter-spacing:-.02em">${name}</b><br><span class="dim" style="font-size:19px">${says}</span></p></div>`).join("")}</div>`],
  "extendrr-features": [1700, `
    <div style="padding:60px 64px 0;display:flex;justify-content:space-between;align-items:flex-end"><div style="display:flex;align-items:baseline;gap:20px"><img class="logo" src="${LOGO}" style="width:400px"><span class="dim" style="font-size:28px">v${VERSION}</span></div>
      <p style="text-align:right" class="dim">Everything runs from a USB stick, in RAM.<br><b>Power off = stock.</b> Nothing is installed.</p></div>
    <div style="padding:40px 64px 0;display:grid;grid-template-columns:repeat(3,1fr);gap:30px 26px">${POSTER.map(([file, name, how]) => `<div><img src="${screen(file)}" style="width:100%"><p style="display:flex;justify-content:space-between;align-items:baseline;margin-top:10px"><b style="font-size:21px">${name}</b><span class="dim" style="font-size:15px">${how}</span></p></div>`).join("")}</div>
    <p class="dim" style="position:absolute;left:64px;bottom:44px">${CREDIT}</p><p class="dim" style="position:absolute;right:64px;bottom:44px">Made-up songs, drawn by the player's emulator</p>`],
  "extendrr-controls": [640, `
    <div style="padding:52px 64px 0"><h1 style="font-size:56px">What the buttons do</h1></div>
    <div style="padding:30px 64px 0;display:grid;grid-template-columns:1fr 1fr;column-gap:56px">${CONTROLS.map(([list, does]) => `<div style="display:flex;justify-content:space-between;align-items:center;height:66px;border-bottom:1px solid #2d353c"><span>${keys(list)}</span><span style="font-size:19px;font-weight:600">${does}</span></div>`).join("")}</div>
    <p class="dim" style="position:absolute;left:64px;bottom:40px">Hold SHIFT to see what the buttons do on the current screen. Power off = stock.</p>`],
};

const { chromium } = await import(process.env.STUDIO_PLAYWRIGHT ? pathToFileURL(path.resolve(process.env.STUDIO_PLAYWRIGHT)).href : "playwright");
const browser = await chromium.launch({ executablePath: CHROME }), work = fs.mkdtempSync(path.join(os.tmpdir(), "extendrr-pictures-"));
try {
  for (const [name, [height, body]] of Object.entries(PAGES)) {
    const html = path.join(work, `${name}.html`), page = await browser.newPage({ viewport: { width: 1280, height } });
    fs.writeFileSync(html, `<!doctype html><meta charset="utf-8"><style>${STYLE} body { height: ${height}px; position: relative; overflow: hidden; }</style>${body}`);
    await page.goto(pathToFileURL(html).href);
    await page.evaluate(() => document.fonts.ready);
    if (await page.evaluate(() => [...document.images].some((image) => !image.naturalWidth) || document.documentElement.scrollWidth > innerWidth)) throw new Error(`${name}: a picture is missing, or it does not fit`);
    await page.screenshot({ path: path.join(ROOT, "images", `${name}.png`) });
    await page.close(); console.log(`images/${name}.png 1280 x ${height}`);
  }
} finally { await browser.close(); fs.rmSync(work, { recursive: true, force: true }); }
