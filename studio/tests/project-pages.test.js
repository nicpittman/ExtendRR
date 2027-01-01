/* The pages for people who help: README.md, CONTRIBUTING.md, ARCHITECTURE.md, AGENTS.md, SUPPORT.md, SECURITY.md. Every link leads
 * somewhere, the way to report privately is written in one place, and nothing private is in them.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { headingIds, plainText } from "../js/markdown.js";

const ROOT = new URL("../../", import.meta.url).pathname, read = (name) => fs.readFileSync(path.join(ROOT, name), "utf8");
const PAGES = ["README.md", "docs/README.md", "docs/QUICKSTART.md", "CONTRIBUTING.md", "ARCHITECTURE.md", "AGENTS.md", "SUPPORT.md", "SECURITY.md", "ROADMAP.md", "TESTING.md", "CHANGELOG.md", "source/README.md", "source/AGENTS.md", "studio/README.md", "studio/CONTRIBUTING.md", "studio/AGENTS.md", "studio/docs/ARCHITECTURE.md"];
const prose = (text) => text.replace(/```[^]*?```/g, "").replace(/`[^`\n]*`/g, "").replace(/<!--[^]*?-->/g, "");

/** The addresses that a site for Markdown gives to the headings of a page. */
function anchors(name) {
  const id = headingIds();
  return new Set([...read(name).replace(/```[^]*?```/g, "").matchAll(/^#{1,6} (.+)$/gm)].map(([, title]) => id(plainText(title))));
}

test("every link between the pages leads to a file, and to a heading that it has", () => {
  const wrong = [];
  for (const page of PAGES) {
    for (const [, target] of prose(read(page)).matchAll(/\]\(([^)\s]+)\)/g)) {
      if (/^(?:https?:|mailto:)/.test(target) || target.startsWith("../../issues") || target.startsWith("../../releases")) continue;
      const [file, anchor] = target.split("#"), to = file ? path.posix.join(path.posix.dirname(page), file) : page;
      if (!fs.existsSync(path.join(ROOT, to))) wrong.push(`${page}: ${target}: no such file`);
      else if (anchor && to.endsWith(".md") && !anchors(to).has(anchor)) wrong.push(`${page}: ${target}: no such heading`);
    }
  }
  assert.deepEqual(wrong, []);
});

test("one way in, one place for tests, one place for the private report", () => {
  const help = read("CONTRIBUTING.md");
  assert.equal(help.match(/^## Tests$/gm)?.length, 1, "one heading Tests, which the other pages link to");
  assert.match(help, /^## Change one thing and see it in ten minutes$/m);
  for (const page of ["ARCHITECTURE.md", "AGENTS.md"]) { assert.match(read(page), /\]\(CONTRIBUTING\.md/); assert.doesNotMatch(read(page), /^## .*\bRun the tests\b/m); }
  assert.ok((read("SECURITY.md").match(/PRIVATE-REPORT/g)?.length ?? 0) <= 1);
  assert.match(read("SECURITY.md"), /Report a vulnerability/);
  assert.match(read("SUPPORT.md"), /\(SECURITY\.md\)/);
  assert.match(read("README.md").split("\n").slice(0, 50).join("\n"), /\(SUPPORT\.md\)[^]*\(CONTRIBUTING\.md\)[^]*\(ARCHITECTURE\.md\)[^]*\(SECURITY\.md\)/);
});

test("no address of a person, no path of a computer, no em dash", () => {
  for (const page of ["README.md", "docs/README.md", "docs/QUICKSTART.md", "FEATURES.md", "CONTRIBUTING.md", "ARCHITECTURE.md", "DEVELOPMENT.md", "EXTENDING.md", "ROADMAP.md", "TESTING.md", "PERFORMANCE.md", "HARDWARE.md", "logs/README.md", "AGENTS.md", "SUPPORT.md", "SECURITY.md"]) {
    const text = read(page);
    assert.doesNotMatch(text, /[\w.+-]+@[\w-]+\.[a-z]{2,}/i, page); assert.doesNotMatch(text, /\/Users\/|\/home\/\w|_plans|_build\d/, page); assert.doesNotMatch(text, /\u2014/, page);
  }
});
