/* One thing, one name, everywhere: the player's list of features (source/src/core/features.c) and its menu (settings.c)
 * against ExtendRR.txt, the manual (README.md, which Discover and Learn are made from), and what Studio writes by hand.
 * Every failure names the place where something is missing. A checkout without features.c skips what needs it.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import { manualText } from "./fixtures/manual.mjs";
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import { parseFeatures, parseMenuRows, settingOwner } from "../js/feature-table.js";
import { ONLY_EVERYTHING, STARTING_POINTS, undecided } from "../js/starting-points.js";
import { parseConfig } from "../js/config.js";
import { SOURCE_ONLY_KEYS, SOURCE_ONLY_MODULES, fileNotes } from "../js/config-groups.js";
import { parseReadme } from "../js/config-details.js";
import { FEATURES, featureById, placeFeatures } from "../js/features.js";
import { learnIndex } from "../js/readme.js";
import { HOME, HOME_URL, NAMES, ORIGIN } from "../js/project.js";
import { settingsVersion } from "../js/releases.js";

const ROOT = new URL("../../", import.meta.url);
const read = (path) => fs.readFileSync(new URL(path, ROOT), "utf8");
const has = (path) => fs.existsSync(new URL(path, ROOT));
const README = manualText(), RELEASE = read("source/config/ExtendRR.txt"), FULL = read("source/config/defaults.txt"), MODULES = read("source/src/core/modules.c");
const skip = has("source/src/core/features.c") ? false : "this checkout has no source/src/core/features.c";
const features = skip ? [] : parseFeatures(read("source/src/core/features.c"));
const rows = parseMenuRows(read("source/src/mods/menu/settings.c"));
const docs = parseReadme(README), notes = fileNotes(FULL);
/** Named there; of a row of numbered ones (sample_1 to sample_8) one is enough. */
const inManual = (key) => docs.table.has(key) || new RegExp(`\`${key.replace(/\d$/, "\\d")}(?:\`| =)`).test(README);
/** For the workshop: they are in the source, not in defaults.txt or the manual, on purpose. */
const BENCH = new Set([...SOURCE_ONLY_KEYS, ...SOURCE_ONLY_MODULES, "stemprobe", "browse_fb0", "joglog"]);
const list = (items) => items.map((item) => `\n  ${item}`).join("");

test("every setting of the MODS menu is in defaults.txt and in the manual", { skip }, () => {
  const missing = [];
  for (const { key, label, page } of rows) {
    if (!key || BENCH.has(key)) continue;
    if (!notes.has(key) && !Object.hasOwn(parseConfig(FULL), key)) missing.push(`${key} (${page} > ${label}): a line in source/config/defaults.txt, or "# ${key} = ..." as an example`);
    if (!inManual(key)) missing.push(`${key} (${page} > ${label}): a row in the table "Settings" of FEATURES.md`);
  }
  assert.equal(missing.length, 0, `Missing:${list([...new Set(missing)])}`);
});

test("every line of defaults.txt is in the manual and belongs to a feature", { skip }, () => {
  const owner = settingOwner(features, rows), missing = [];
  for (const key of Object.keys(parseConfig(FULL))) {
    if (BENCH.has(key)) continue;
    if (!inManual(key)) missing.push(`${key}: a row in the table "Settings" of FEATURES.md`);
    if (!owner(key)) missing.push(`${key}: name it in the line of its feature in source/src/core/features.c, so that Configure can show it there`);
  }
  assert.equal(missing.length, 0, `Missing:${list(missing)}`);
});

test("every feature is in the manual, and so in Discover and Learn", { skip }, () => {
  const cards = learnIndex(README).flatMap((group) => group.cards), missing = [];
  for (const { name, label, modules, keys } of features) {
    if (!name || modules.every((module) => BENCH.has(module) || ONLY_EVERYTHING.slice(ONLY_EVERYTHING.indexOf("slipprobe")).includes(module))) continue;
    const said = cards.some((card) => card.title.toLowerCase().includes(label.toLowerCase())
      || docs.sections.some((section) => section.id === card.id && ([...modules, ...keys].some((key) => new RegExp(`\`${key}(?:\`| =)`).test(section.raw)) || section.raw.includes(label))));
    if (!said) missing.push(`${label}: a "### ${label}" part in FEATURES.md, or its name or setting in the part it is told in`);
  }
  assert.equal(missing.length, 0, `Missing:${list(missing)}`);
});

test("the manual says no choice a setting does not have, and names every one it has", { skip }, () => {
  const wrong = [];
  for (const { key, choices, label } of rows) {
    const row = docs.table.has(key) ? README.split("\n").find((line) => line.startsWith("|") && line.split("|")[1].includes(`\`${key}\``)) : null;
    if (!row || (row.split("|")[1].match(/`/g) ?? []).length > 2) continue;                 // several settings in one row: not to be told apart
    const words = choices.filter((choice) => /^[a-z][a-z0-9 ]*$/.test(choice));
    const named = (text) => [...text.matchAll(/`([^`]+)`/g)].map((match) => match[1]).filter((word) => /^[a-z][a-z0-9 ]*$/.test(word));
    const cell = row.split("|").slice(2).join("|"), said = named(cell);
    if (words.length < 3) continue;
    for (const word of named(cell.split(":")[0])) if (!choices.includes(word)) wrong.push(`${key} (${label}): FEATURES.md names "${word}", the menu does not have it`);
    for (const word of words) if (!said.includes(word)) wrong.push(`${key} (${label}): FEATURES.md does not name "${word}"`);
  }
  assert.equal(wrong.length, 0, `Put right:${list(wrong)}`);
});

test("starting points: each feature is decided about, and each word in the lists is a module", { skip }, () => {
  assert.deepEqual(undecided(features).map(({ label }) => label), [], "studio/js/starting-points.js: put its module into ESSENTIALS, DJ or ONLY_EVERYTHING");
  const known = new Set(features.flatMap((feature) => feature.modules));
  const words = [...STARTING_POINTS.flatMap((point) => point.modules ?? []), ...ONLY_EVERYTHING];
  assert.deepEqual([...new Set(words)].filter((word) => !known.has(word)), [], "studio/js/starting-points.js names modules no feature has: gone, or called something else");
});

test("what Discover shows by hand is still in the manual", () => {
  const cards = learnIndex(README).flatMap((group) => group.cards).map((card) => ({ id: card.id, text: card.title }));
  const places = placeFeatures(cards);
  for (const feature of FEATURES) assert.ok(feature.destination || places.get(feature.id).length || /install|troubleshooting/.test(feature.heading.join()), `js/features.js "${feature.id}": README.md has no part for it any more`);
  assert.ok(featureById("mods"));
});

test("one version: the source, ExtendRR.txt and the manual", () => {
  const version = /#define XRR_VERSION\s+"([^"]+)"/.exec(read("source/src/core/xrr.h"))[1];
  const settings = settingsVersion(RELEASE);                                // "1.2.0-test10" for a test build of 1.2.0
  assert.ok(settings?.startsWith(version), `the first line of source/config/ExtendRR.txt says ${settings}, the source ${version}`);
  assert.equal(settingsVersion(FULL), settings, "defaults.txt says the same version");
  const said = /^# .*?v(\d+\.\d+\.\d+[\w.-]*)/m.exec(README)?.[1];
  assert.ok(said && version.startsWith(said), `README.md's title says ${said}, the source ${version}`);
});

/** Words of older versions: [pattern, what it is called now]. The player's own is "Stock", our list "the RRMODS song list". */
const OLD_WORDS = [
  [/MODS browser/i, "ExtendRR song list"], [/stock browser/i, "the stock song list"], [/\bskyline\b/i, "nothing: this picture is gone"],
  [/SHIFT \+ MENU > /, "MODS menu > "], [/RRMODS Next|RRMODS-next|RRMODS X\b|RRMODX/, "ExtendRR"] /* OLD_NAME */,
];
test("one word for one thing: nothing Studio writes uses an old one", () => {
  /* diagnostics-texts.js: the log lines of the player as they are (tools/log-texts.mjs), old names too. Studio reads them, it never shows them */
  const found = [];
  const files = ["studio/index.html", "studio/README.md", ...["studio/js", "studio/js/telemetry"].flatMap((dir) => fs.readdirSync(new URL(`${dir}/`, ROOT)).filter((name) => name.endsWith(".js") && name !== "diagnostics-texts.js").map((name) => `${dir}/${name}`))];
  for (const file of files) read(file).split("\n").forEach((line, index) => {
    if (/\bmanual: \[|\bFORMER = |OLD_NAME/.test(line)) return;                    // titles the manual had
    const text = line.replace(/^\s*(?:\*|\/\/|\/\*).*$/, "").replace(/\/\*.*?\*\//g, "").replace(/\s\/\/ .*$/, "");
    for (const [pattern, now] of OLD_WORDS) if (pattern.test(text)) found.push(`${file}:${index + 1} "${pattern.exec(text)[0]}": now ${now}`);
  });
  assert.equal(found.length, 0, `Old words:${list(found)}`);
});

test("one home, one name, one credit: only js/project.js says them", () => {
  const files = ["index.html", ...["js", "js/telemetry", "sim", "tools"].flatMap((dir) => fs.readdirSync(new URL(`studio/${dir}/`, ROOT)).filter((name) => /\.m?js$/.test(name)).map((name) => `${dir}/${name}`))].filter((file) => file !== "js/project.js");
  const elsewhere = files.filter((file) => read(`studio/${file}`).includes(ORIGIN.url) || (file === "index.html" ? read(`studio/${file}`).replaceAll(`href="${HOME_URL}"`, "") : read(`studio/${file}`)).includes(HOME));   // the page has the address of the code itself too: search engines follow it
  assert.deepEqual(elsewhere, [], "take HOME, HOME_URL or ORIGIN from js/project.js");
  assert.equal(JSON.parse(read("studio/js/releases.json")).repository, HOME, "js/releases.json is the list of another repository: npm run releases");
  assert.ok(read("studio/NOTICES.txt").includes(HOME_URL), `studio/NOTICES.txt: the address of the source code is ${HOME_URL}`);
  assert.ok(read("THIRD_PARTY_NOTICES.md").length > 1000);
  for (const { name, credit } of Object.values(NAMES)) assert.ok(credit.startsWith(name) && credit.includes("Johan Li"), "the credit names the project and who it comes from");
  assert.equal(NAMES.now.credit, "ExtendRR by Nic Pittman (pco2.io), built on RRMODS by Johan Li and contributors", "the words Nic has said yes to");
});
