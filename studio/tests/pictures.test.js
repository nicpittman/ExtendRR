/* Every feature has a picture of its screen, in Configure and in Learn, and it is the whole screen (800 x 480).
 * One is missing or old: node studio/tools/feature-pictures.mjs makes them all in about 20 seconds. */
import { manualText } from "./fixtures/manual.mjs";
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import { parseFeatures } from "../js/feature-table.js";
import { FEATURES } from "../js/features.js";
import { largeSize } from "../js/lightbox.js";
import { learnIndex } from "../js/readme.js";

const at = (path) => new URL(`../../${path}`, import.meta.url), folder = "studio/assets/features/";
const pictures = JSON.parse(fs.readFileSync(at(`${folder}pictures.json`), "utf8"));
const HOW = "run node studio/tools/feature-pictures.mjs (its SCENES and ALSO say how a screen is reached and what a heading shows)";

test("each picture is there, and is the player's whole screen", () => {
  for (const file of new Set(Object.values(pictures))) {
    const png = fs.readFileSync(at(folder + file));
    assert.deepEqual([png.readUInt32BE(16), png.readUInt32BE(20)], [800, 480], `${file}: ${HOW}`);
  }
});

test("no feature is without one", { skip: fs.existsSync(at("source/src/core/features.c")) ? false : "this checkout has no source/src/core/features.c" }, () => {
  const names = parseFeatures(fs.readFileSync(at("source/src/core/features.c"), "utf8")).map(({ name }) => name || "menu");
  assert.deepEqual(names.filter((name) => !pictures[name]), [], `Configure: ${HOW}`);
  const cards = learnIndex(manualText()).filter((group) => group.id).flatMap((group) => group.cards).map((card) => card.id.replace(/-experimental$/, ""));
  assert.deepEqual(cards.filter((id) => !pictures[id] && !pictures[id.replaceAll("-", " ")]), [], `Learn: ${HOW}`);
  assert.deepEqual(FEATURES.filter(({ picture }) => picture && !pictures[picture]).map(({ id }) => id), [], `Discover (js/features.js): ${HOW}`);
});

test("one style sheet says how wide a picture is, and every picture of the page has its size before it loads", () => {
  const css = fs.readdirSync(at("studio/css/")).filter((name) => name !== "pictures.css").map((name) => [name, fs.readFileSync(at(`studio/css/${name}`), "utf8")]);
  const other = css.flatMap(([name, text]) => [...text.matchAll(/[^{}]*\.picture\b(?!-)[^{}]*\{[^}]*\b(?:max-)?width:[^}]*\}/g)].map(([rule]) => `${name}: ${rule.trim()}`));
  assert.deepEqual(other, [], "css/pictures.css has the widths, for all pages at once");
  const page = fs.readFileSync(at("studio/index.html"), "utf8"), tags = page.match(/<img [^>]*>/g) ?? [];
  assert.ok(tags.length > 3);
  assert.deepEqual(tags.filter((tag) => !/ width="\d+" height="\d+"/.test(tag)), [], "without a size the text jumps while it loads");
  const large = page.match(/<a [^>]*data-lightbox[^>]*>/g) ?? [];
  assert.deepEqual(large.filter((tag) => !/data-title="[^"]+" data-text="[^"]+"/.test(tag)), [], "the large view has a title and one line of text");
});

test("the large view: a screen in whole multiples of the display's pixels, never too small to read", () => {
  const screen = { width: 800, height: 480 }, poster = { width: 1280, height: 1580 };
  assert.deepEqual(largeSize(screen, { width: 1400, height: 790 }), { width: 800, height: 480, drag: false, crisp: true });
  assert.deepEqual(largeSize(screen, { width: 2500, height: 1200 }), { width: 1600, height: 960, drag: false, crisp: true });
  assert.deepEqual(largeSize(screen, { width: 1400, height: 790 }, 2), { width: 1200, height: 720, drag: false, crisp: true }, "two display pixels to one: half steps are whole there");
  assert.deepEqual(largeSize(screen, { width: 600, height: 700 }), { width: 600, height: 360, drag: false, crisp: false }, "a little too large: it is made to fit");
  assert.deepEqual(largeSize(screen, { width: 370, height: 700 }, 3), { width: 800, height: 480, drag: true, crisp: true }, "a phone upright: whole, to be dragged");
  assert.deepEqual(largeSize(poster, { width: 2500, height: 3000 }), { width: 1280, height: 1580, drag: false, crisp: false }, "others never larger than they are");
});
