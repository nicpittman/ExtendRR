/* The first screen of Studio is the landing page of the project: it says what ExtendRR is, for which player, that it is a beta and
 * unofficial, who made it, and it has three ways on: try it, install it, its code on GitHub. It stays light: the code of the other sections comes when they are opened.
 * In a browser: tests/browser/landing.mjs.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { SETTINGS_SCHEMA } from "../js/config.js";
import { FIRST_SETTINGS } from "../js/config-quick.js";
import { parseFeatures, parseMenuRows, settingOwner } from "../js/feature-table.js";
import { HOME_URL, ORIGIN, hasHome, showProject } from "../js/project.js";
import { STARTING_POINTS, namedFeatures } from "../js/starting-points.js";
import { featureGroups, withWall } from "../tools/feature-wall.mjs";

const at = (name) => new URL(`../../${name}`, import.meta.url), read = (name) => fs.readFileSync(at(name), "utf8");
const html = read("studio/index.html"), page = html.slice(html.indexOf('data-view="discover"'), html.indexOf('data-view="learn"'));
const words = page.replace(/<[^>]+>/g, " ").replace(/\s+/g, " ");

test("the first page: what, for which player, beta, unofficial, who, and three buttons", () => {
  const hero = page.slice(page.indexOf('class="hero"'), page.indexOf("</figure>"));
  assert.equal(hero.match(/class="button /g).length, 3);
  assert.match(hero, /href="#emulate"[^>]*>Try it in your browser</); assert.match(hero, /href="#install"[^>]*>Put it on my player</);
  assert.ok(hero.includes(`href="${HOME_URL}" target="_blank" rel="noopener noreferrer">View on GitHub`), "the way to the code, also without JavaScript");
  assert.match(page.slice(page.indexOf('class="hero"'), page.indexOf("</figure>")).replace(/<[^>]+>/g, " "), /beta[^]*Decks 3 and 4 are experimental/, "what is not proven yet is said in the opening");
  for (const said of [/\bBeta\b/, /unofficial/, /Pioneer XDJ-RR with firmware 1\.08/, /Power off removes ExtendRR/, /stock settings that you change in its menu stay/,
    /Not affiliated with or endorsed by Pioneer DJ or AlphaTheta/, /ExtendRR by Nic Pittman \(pco2\.io\), built on RRMODS by Johan Li and contributors/]) assert.match(words, said);
  const shown = [...page.matchAll(/<input type="radio" name="show" value="(\w+)"/g)].map(([, name]) => name), css = read("studio/css/discover.css");
  assert.ok(shown.length >= 3 && shown.length <= 7, `${shown.length} sides of ExtendRR`); assert.equal(page.match(/name="show" value="\w+" checked/g).length, 1);
  assert.deepEqual([...page.matchAll(/class="show-card" data-show="(\w+)"/g)].map(([, name]) => name), shown, "each word has its picture");
  for (const name of shown) assert.ok(css.includes(`.show:has([value="${name}"]:checked) [data-show="${name}"]`), `css/discover.css shows ${name}`);
  assert.ok(words.split(" ").length < 1500, `${words.split(" ").length} words, with what is folded: the first page stays short`);
});

test("every feature of FEATURES.md is on the first page by name", () => {
  assert.ok(withWall(html, read("FEATURES.md")) === html, "FEATURES.md has changed: run node studio/tools/feature-wall.mjs");
  const all = featureGroups(read("FEATURES.md")).flatMap(({ features }) => features);
  assert.ok(all.length > 60, `${all.length} features`);
  const readme = read("README.md"); assert.deepEqual(all.filter(({ id, experimental }) => !readme.includes(`](FEATURES.md#${id})${experimental ? "\\*" : ""}`)).map(({ id }) => id), [], "README.md, Everything in it: each feature has a link there, the experimental ones a star"); assert.ok(all.some(({ experimental }) => experimental));
  assert.ok(featureGroups(read("FEATURES.md").replace("### FLAC", "### Loop roll (experimental)\n\nText.\n\n### FLAC")).flatMap(({ features }) => features).some(({ id, name, experimental }) => id === "loop-roll-experimental" && name === "Loop roll" && experimental), "a new one comes by itself");
});

test("what it promises in numbers is so", () => {
  const manual = read("FEATURES.md"), features = manual.slice(manual.indexOf("\n## Load and find"), manual.indexOf("\n## Settings:")).match(/^### /gm).length;
  const settings = read("source/config/defaults.txt").match(/^#? ?[a-z0-9_]+ = /gm).length;
  assert.match(words, /more than 60 features/i); assert.ok(features > 60, `${features} features in FEATURES.md`);
  assert.ok(settings > 200, `${settings} settings in defaults.txt`);
});

test("for search engines and shared links: short enough to be shown whole, one address, a picture that is there", () => {
  const one = (pattern) => { const found = [...html.matchAll(pattern)]; assert.equal(found.length, 1, String(pattern)); return found[0][1]; };
  const title = one(/<title>([^<]+)</g), says = one(/<meta name="description" content="([^"]+)"/g), site = one(/property="og:url" content="([^"]+)"/g);
  assert.ok(title.length <= 60, `${title.length} characters`); assert.ok(says.length <= 155, `${says.length} characters`); assert.match(title, /XDJ-RR mod/);
  const [, owner, name] = /github\.com\/([^/]+)\/([^/]+)$/.exec(HOME_URL);
  assert.equal(site, `https://${owner}.github.io/${name}/`, "GitHub Pages minds the capitals of the repository");
  assert.equal(one(/rel="canonical" href="([^"]+)"/g), `${site}studio/`); assert.ok(read("README.md").includes(`<a href="${site}">`));
  const picture = one(/property="og:image" content="([^"]+)"/g); assert.ok(picture.startsWith(site)); assert.ok(fs.existsSync(at(picture.slice(site.length))), picture);
  assert.equal(JSON.parse(one(/<script type="application\/ld\+json">([^]*?)<\/script>/g)).url, site);
});

test("the first page asks for little code: a section's own is fetched when it opens", () => {
  const seen = new Set(), queue = ["studio/js/app.js"];
  for (const name of queue) {
    if (seen.has(name)) continue;
    seen.add(name);
    for (const [, from] of read(name).replace(/\/\*[^]*?\*\//g, "").matchAll(/^(?:import|export)\b[^"']*?\bfrom\s+["']([^"']+)["']|^import\s+["']([^"']+)["']/gm)) queue.push(path.posix.join(path.posix.dirname(name), from));
  }
  const bytes = [...seen].reduce((sum, name) => sum + fs.statSync(at(name)).size, 0);
  assert.ok(seen.size <= 8 && bytes < 60_000, `${seen.size} files, ${bytes} bytes: import a section's code inside its load() in js/app.js (${[...seen].join(", ")})`);
});

test("the code of ExtendRR is linked once it has a repository, and never by the address of another project", () => {
  assert.equal(hasHome("https://github.com/someone/extendrr"), true);
  assert.equal(hasHome(ORIGIN.url), false);
  const node = (dataset) => ({ dataset, hidden: false }), nodes = [node({ projectShow: "home" }), node({ projectShow: "no-home" })];
  showProject({ querySelectorAll: (what) => (what === "[data-project-show]" ? nodes : []) });
  assert.deepEqual(nodes.map(({ hidden }) => hidden), [!hasHome(), hasHome()]);
  for (const [tag] of html.matchAll(/<a [^>]*data-project-link="(?:home|help)"[^>]*>/g)) if (/Code|help/.test(html.slice(html.indexOf(tag) + tag.length, html.indexOf(tag) + tag.length + 20))) assert.match(tag, /data-project-show="home"/);
});

test("the short list of Configure: settings that there are, and that every starting point includes", { skip: fs.existsSync(at("source/src/core/features.c")) ? false : "this checkout has no feature table" }, () => {
  const features = parseFeatures(read("source/src/core/features.c")), rows = parseMenuRows(read("source/src/mods/menu/settings.c")), full = read("source/config/defaults.txt");
  const owner = settingOwner(features, rows);
  assert.ok(FIRST_SETTINGS.length <= 10, "a short list");
  for (const key of FIRST_SETTINGS) {
    assert.ok(Object.hasOwn(SETTINGS_SCHEMA, key) || rows.some((row) => row.key === key), `${key}: no such setting`);
    assert.match(full, new RegExp(`^#? ?${key} = `, "m"), `${key} is in defaults.txt`);
    for (const point of STARTING_POINTS.filter(({ modules }) => modules)) {
      const feature = owner(key);
      assert.ok(!feature?.name || namedFeatures(point.modules, features).has(feature.name), `${key}: ${point.title} leaves ${feature?.label} out`);
    }
  }
});

test("README.md opens with the way to Studio: the logo and the line below it", () => {
  const readme = read("README.md"), first = readme.split("\n").slice(0, 50).join("\n");
  assert.equal(readme.match(/STUDIO-ADDRESS/g)?.length ?? 0, /github\.io/.test(first) ? 0 : 1, "one placeholder until the address is known, none after");
  const top = readme.slice(0, readme.indexOf("\n# ")), studio = "https://nicpittman.github.io/ExtendRR/";
  assert.equal(top.split(`<a href="${studio}">`).length, 3, "above the title: the logo and a line of words both lead to Studio");
  assert.match(top, /<b><a href="[^"]+">Open ExtendRR Studio<\/a><\/b>/);
  for (const said of [/firmware 1\.08/, /unofficial/i, /beta/i, /installs nothing/i, /by Nic Pittman \(\[?pco2\.io\b.*?\), built on \[RRMODS\]\(https:\/\/github\.com\/DJJohanLi\/RRMODS\) by Johan Li and contributors/]) assert.match(first, said);
});
