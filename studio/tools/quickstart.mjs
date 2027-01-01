/*
 * ExtendRR Studio: the quickstart on the first page is docs/QUICKSTART.md, so the two always say the same.
 *
 *   node studio/tools/quickstart.mjs            writes it into studio/index.html, between its two marks
 *   node studio/tools/quickstart.mjs --check    says whether it is up to date
 *
 * It stands in the page and is not fetched: the first screen stays light, and it is there without JavaScript.
 * Each "## 1. Title" is a card. "## Back to stock" has no number: it is the wide card below them.
 * tests/quickstart.test.js holds the page to the file. Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import fs from "node:fs";
import { fileURLToPath, pathToFileURL } from "node:url";
import { escapeHtml } from "../js/dom.js";
import { renderMarkdown } from "../js/markdown.js";

const ROOT = new URL("../../", import.meta.url);
const START = "<!-- quickstart: from docs/QUICKSTART.md, by tools/quickstart.mjs. Change it there. -->", END = "<!-- /quickstart -->";

/** Where a link of the file leads in Studio. Anything else fails: a link that leads nowhere here must not be written. */
export function routeOf(target) {
  const [, page, id] = /^\.\.\/(README|FEATURES)\.md#([\w-]+)$/.exec(target) ?? [];
  if (!id) throw new Error(`docs/QUICKSTART.md links to ${target}: only headings of README.md and FEATURES.md have a place in Studio`);
  return id.startsWith("install") ? "install" : `learn/manual/${id}`;
}
const link = (route, words) => `<a class="text-link" href="#${escapeHtml(route)}" data-route="${escapeHtml(route.replace(/^emulate/, "simulate"))}">${words}</a>`;

/** One part of the file: { title, words, picture, links }, each as HTML. A line that is nothing but a link stands at the foot of the card. */
function part(source) {
  const [head, ...rest] = source.split("\n"), [, number = "", title] = /^(?:(\d+)\. )?(.+)$/.exec(head.trim());
  const links = [], pictures = [], words = [];
  for (const block of rest.join("\n").split(/\n\s*\n/).map((text) => text.trim()).filter(Boolean)) {
    const only = /^\[([^\]]+)\]\(([^)]+)\)$/.exec(block), here = /^<!-- Studio: (\S+) \| (.+) -->$/.exec(block), image = /^!\[([^\]]+)\]\(\.\.\/studio\/([^)]+)\)$/.exec(block);
    if (only) links.push(link(routeOf(only[2]), escapeHtml(only[1])));
    else if (here) links.push(link(here[1], escapeHtml(here[2])));
    else if (image) pictures.push(image);
    else words.push(renderMarkdown(block).html.replace(/<a href="([^"]+)">([^]*?)<\/a>/g, (_, target, text) => link(routeOf(target), text)).replace(/\n\s*/g, " "));
  }
  if (pictures.length > 1) throw new Error(`docs/QUICKSTART.md, "${title}": one picture for a step`);
  const picture = pictures.map(([, says, file]) => { const text = escapeHtml(says); return `<a class="picture" href="./${file}" data-lightbox data-title="${escapeHtml(title)}" data-text="${text}" aria-label="${escapeHtml(title)}: show a larger picture" aria-haspopup="dialog"><img src="./${file}" width="800" height="480" alt="" loading="lazy" decoding="async"></a>`; }).join("");
  return { number, title: escapeHtml(title), words, picture, links };
}

/** The quickstart as the HTML of the first page. */
export function quickstartHtml(source) {
  const [opening, ...parts] = source.replace(/\r\n?/g, "\n").split(/^## /m), intro = renderMarkdown(opening.replace(/^# .*\n/, "")).html.replace(/\n/g, " ");
  const all = parts.map(part), steps = all.filter(({ number }) => number), after = all.filter(({ number }) => !number);
  if (!steps.length || steps.some(({ number }, index) => Number(number) !== index + 1)) throw new Error("docs/QUICKSTART.md: the steps are numbered 1, 2, 3 ...");
  const body = ({ words, links }, pad) => [...words, links.length ? `<p class="quick-links">${links.join(" ")}</p>` : ""].filter(Boolean).map((line) => `${pad}${line}`).join("\n");
  return [
    `        <div class="quick-intro">${intro}</div>`,
    `        <ol class="picture-cards quick-steps">`,
    ...steps.map((step) => [
      `          <li class="picture-card" value="${step.number}">`,
      `            <div class="feature-copy"><h3><span class="quick-number">${step.number}</span> ${step.title}</h3>`,
      `${step.words.map((line) => `              ${line}`).join("\n")}</div>`,
      ...(step.picture ? [`            ${step.picture}`] : []),
      ...(step.links.length ? [`            <div class="feature-end">${step.links.join(" ")}</div>`] : []),
      `          </li>`,
    ].join("\n")),
    `        </ol>`,
    ...after.map((item) => [`        <div class="panel quick-after">`, `          <h3>${item.title}</h3>`, body(item, "          "), `        </div>`].join("\n")),
  ].join("\n");
}

/** index.html with the quickstart of the file between its marks. */
export function withQuickstart(page, source) {
  const from = page.indexOf(START), to = page.indexOf(END);
  if (from < 0 || to < from) throw new Error("studio/index.html has lost the marks of the quickstart");
  return `${page.slice(0, from + START.length)}\n${quickstartHtml(source)}\n        ${page.slice(to)}`;
}

if (process.argv[1] && import.meta.url === pathToFileURL(fs.realpathSync(process.argv[1])).href) {
  const file = fileURLToPath(new URL("studio/index.html", ROOT)), page = fs.readFileSync(file, "utf8");
  const next = withQuickstart(page, fs.readFileSync(new URL("docs/QUICKSTART.md", ROOT), "utf8"));
  if (process.argv.includes("--check")) { console.log(next === page ? "The quickstart is up to date." : "docs/QUICKSTART.md has changed: run node studio/tools/quickstart.mjs"); process.exit(next === page ? 0 : 1); }
  fs.writeFileSync(file, next);
  console.log(next === page ? "The quickstart was up to date." : "studio/index.html has the quickstart of docs/QUICKSTART.md.");
}
