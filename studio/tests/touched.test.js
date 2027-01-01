/* make quick: which test files a change touches (tools/touched.mjs). In doubt a test is touched. */
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import { parts, why } from "../tools/touched.mjs";

const T = "studio/tests/";
const MADE_UP = {
  [`${T}a.test.js`]: 'import { a } from "../js/a.js";\nconst page = fs.readFileSync(new URL("../index.html", import.meta.url));',
  [`${T}b.test.js`]: 'import { a } from "../js/a.js";\nfor (const name of fs.readdirSync(folder)) look(name);',
  [`${T}c.test.js`]: 'const { late } = await import("../js/b.js");',
  "studio/js/a.js": 'import { b } from "./b.js";', "studio/js/b.js": "", "studio/js/c.js": "",
};
const reason = (name, changed) => why(`${T}${name}`, changed, parts(`${T}${name}`, (file) => { if (!(file in MADE_UP)) throw new Error("not there"); return MADE_UP[file]; }));

test("a test is touched by itself and by all it imports, however far down", () => {
  assert.equal(reason("a.test.js", `${T}a.test.js`), "changed");
  assert.equal(reason("a.test.js", "studio/js/b.js"), "uses studio/js/b.js");
  assert.equal(reason("c.test.js", "studio/js/b.js"), "uses studio/js/b.js");
  assert.equal(reason("c.test.js", "studio/js/c.js"), null);
});

test("by a file that it names, and in doubt by every file", () => {
  assert.match(reason("a.test.js", "studio/index.html"), /names index\.html/);
  assert.equal(reason("a.test.js", "README.md"), null);
  assert.match(reason("b.test.js", "README.md"), /^not sure/);
});

test("what every test runs through touches all of them", () => {
  for (const name of fs.readdirSync(new URL("./", import.meta.url)).filter((file) => file.endsWith(".test.js"))) {
    assert.ok(why(T + name, "studio/tests/fixtures/guard.mjs"), name);
    if (name.startsWith("sim-")) assert.ok(why(T + name, "studio/wasm/menu.wasm") && why(T + name, "studio/tests/fixtures/sim.mjs"), name);
  }
});
