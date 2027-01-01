/* Studio is one app: index.html has every section with one header, menu and footer; the pages of their own that it once had only lead old addresses
 * to their section. In a browser: tests/browser/one-app.mjs.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import { isPublicSiteFile } from "../tools/site-files.mjs";

const at = (name) => new URL(`../${name}`, import.meta.url), read = (name) => fs.readFileSync(at(name), "utf8");
const html = read("index.html"), app = read("js/app.js");
const table = app.slice(app.indexOf("const SECTIONS = {"), app.indexOf("\n};", app.indexOf("const SECTIONS = {")));
const pages = [...table.matchAll(/^ {2}(?:"([\w/]+)"|(\w+)): \{/gm)].map(([, quoted, plain]) => quoted ?? plain);
const OLD = { "clips.html": "video/clip", "setvideo.html": "video/set", "stems.html": "stems", "tips.html": "learn/tips" };

test("one page: the other HTML files are only old addresses, and each leads to a page that is there", () => {
  assert.deepEqual(fs.readdirSync(at("")).filter((name) => name.endsWith(".html")).sort(), ["index.html", ...Object.keys(OLD)].sort());
  for (const [name, page] of Object.entries(OLD)) {
    const text = read(name);
    assert.ok(isPublicSiteFile(`studio/${name}`), name); assert.ok(pages.includes(page), page);
    assert.match(text, new RegExp(`<a href="\\./#${page}">`), name);
    assert.match(text, /default-src 'none'; script-src 'self'; /, name); assert.equal(text.match(/<script/g).length, 1, name); assert.ok(text.length < 1000, `${name} only leads on`);
  }
  assert.ok(isPublicSiteFile("studio/js/old-address.js"));
  for (const file of [html, app]) assert.doesNotMatch(file, /(?:clips|setvideo|stems|tips)\.html/, "inside Studio the ways go to the sections");
});

test("every page has its place, its way in and its styles", () => {
  assert.ok(pages.length >= 13, `${pages.length} pages read from SECTIONS`);
  for (const [, id] of table.matchAll(/root: "#([\w-]+)"/g)) assert.equal(html.split(`id="${id}"`).length, 2, `#${id} is there once`);
  for (const [, list] of table.matchAll(/styles: \[([^\]]*)\]/g)) for (const [, name] of list.matchAll(/"([\w-]+)"/g)) assert.ok(fs.existsSync(at(`css/${name}.css`)) && isPublicSiteFile(`studio/css/${name}.css`), `css/${name}.css`);
  const ways = new Set([...html.matchAll(/data-route="([\w/-]+)"/g)].map(([, route]) => route));
  for (const page of pages) assert.ok(ways.has(page), `a link leads to ${page}`);
  const menu = html.slice(html.indexOf('id="primary-nav"'), html.indexOf("</nav>", html.indexOf('id="primary-nav"')));
  const sections = [...html.matchAll(/data-view="(\w+)"/g)].map(([, name]) => name);
  assert.deepEqual([...menu.matchAll(/data-route="(\w+)"/g)].map(([, name]) => name), sections, "the menu has the sections, in the order of the page");
  for (const name of ["header", "footer"]) assert.equal(html.match(new RegExp(`<${name}\\b`, "g")).length, 1, `one ${name}`);
});

test("one policy for all: no section adds an address of its own", () => {
  const policy = html.match(/http-equiv="Content-Security-Policy" content="([^"]+)"/)[1], hosts = [...policy.matchAll(/https:\/\/[^\s;]+/g)].map(([host]) => host);
  assert.match(policy, /default-src 'none'/); assert.doesNotMatch(policy, /'unsafe-eval'|script-src[^;]*'unsafe-inline'|\shttps:[\s;]/);
  assert.deepEqual(hosts.filter((host) => !/github(?:usercontent)?\.com$|(?:^https:\/\/|\.)(?:huggingface\.co|hf\.co)$/.test(host)), [], "GitHub for the releases, huggingface.co for the model of Stems, no more");
});

test("one question before closing, and no page has frame code of its own", () => {
  const all = (dir) => fs.readdirSync(at(dir), { withFileTypes: true }).flatMap((entry) => (entry.isDirectory() ? (["dist", "vendor"].includes(entry.name) ? [] : all(`${dir}/${entry.name}`)) : entry.name.endsWith(".js") ? [`${dir}/${entry.name}`] : []));
  for (const name of all("js").filter((file) => file !== "js/app.js")) assert.doesNotMatch(read(name), /"beforeunload"|onbeforeunload/, `${name}: tell Studio with working(on)`);
});
