#!/usr/bin/env node
/* Every feature by name on Studio's first page, from the headings of FEATURES.md: a new "### " there is a new name here.
 *
 *   node studio/tools/feature-wall.mjs           writes the names between the marks in studio/index.html
 *   node studio/tools/feature-wall.mjs --check   says whether they are up to date
 *
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import fs from "node:fs";
import { fileURLToPath, pathToFileURL } from "node:url";
import { escapeHtml } from "../js/dom.js";
import { renderMarkdown } from "../js/markdown.js";

const ROOT = new URL("../../", import.meta.url), START = "<!-- features: from the headings of FEATURES.md, by tools/feature-wall.mjs. -->", END = "<!-- /features -->";

/** [{ title, features: [{ id, name, experimental }] }]: the sections with features, without installing and help. */
export function featureGroups(source) {
  const groups = [];
  const from = source.indexOf("\n## Load and find\n"), to = source.indexOf("\n## Settings:");
  if (from < 0 || to < from) throw new Error("FEATURES.md needs the headings 'Load and find' and 'Settings:'");
  for (const { level, id, text } of renderMarkdown(source.slice(from, to)).headings) {
    if (level === 2) groups.push({ title: text, features: [] });
    else if (level === 3) groups.at(-1).features.push({ id, name: text.replace(/ \(experimental\)$/, "").replace(/^ExtendRR /, "").replace(/: .*$/, "").replace(/^./, (letter) => letter.toUpperCase()), experimental: text.endsWith("(experimental)") });
  }
  return groups.filter(({ features }) => features.length);
}

export function wallHtml(source) {
  return featureGroups(source).map(({ title, features }) => [
    `          <div><h3>${escapeHtml(title)}</h3><ul>`,
    ...features.map(({ id, name, experimental }) => `            <li><a${experimental ? ' class="is-experimental" title="Experimental"' : ""} href="#learn/manual/${id}" data-route="learn/manual/${id}">${escapeHtml(name)}</a></li>`),
    `          </ul></div>`].join("\n")).join("\n");
}

/** index.html with the names between their marks. */
export function withWall(page, source) {
  const from = page.indexOf(START), to = page.indexOf(END);
  if (from < 0 || to < from) throw new Error("studio/index.html has lost the marks of the features");
  return `${page.slice(0, from + START.length)}\n${wallHtml(source)}\n          ${page.slice(to)}`;
}

if (process.argv[1] && import.meta.url === pathToFileURL(fs.realpathSync(process.argv[1])).href) {
  const file = fileURLToPath(new URL("studio/index.html", ROOT)), page = fs.readFileSync(file, "utf8");
  const next = withWall(page, fs.readFileSync(new URL("FEATURES.md", ROOT), "utf8"));
  if (process.argv.includes("--check")) { console.log(next === page ? "The features are up to date." : "FEATURES.md has changed: run node studio/tools/feature-wall.mjs"); process.exit(next === page ? 0 : 1); }
  fs.writeFileSync(file, next);
  console.log(next === page ? "The features were up to date." : "studio/index.html has the features of FEATURES.md.");
}
