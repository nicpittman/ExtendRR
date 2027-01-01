/* What Configure writes is short: the page we ship, and a line for each setting that is not at its default. An older, longer
 * file keeps every line, every comment and every name Studio does not know.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import { ConfigPanel } from "../js/config-panel.js";
import { parseConfig, serializeConfig } from "../js/config.js";
import { loadDefaults } from "../js/config-io.js";

const read = (name) => fs.readFileSync(new URL(`../../source/config/${name}`, import.meta.url), "utf8");
const PAGE = read("ExtendRR.txt"), FULL = read("defaults.txt");
const SETTINGS = Object.entries(parseConfig(FULL));

/** Configure's own way of keeping settings, without its page. */
function configure(text) {
  const panel = Object.create(ConfigPanel.prototype);
  Object.assign(panel, { state: parseConfig(text), baseline: { state: parseConfig(text) }, defaults: parseConfig(FULL), rows: new Map(), source: new Map(), _sync() {}, _notify() {} });
  return { panel, set: (key, value) => panel._set(key, value), back: (key) => panel._restore(key), get: (key) => panel.valueOf(key), text: () => serializeConfig(panel.state) };
}
/** Another value than the default. "off" is an older word for the splash "instant" and is written as that. */
const otherThan = (key, value) => (key === "splash" ? "simple" : value === "off" ? "on" : "off");
const linesNotIn = (text, base) => { const had = new Set(base.split("\n")); return text.split("\n").filter((line) => line && !had.has(line)); };

test("the page and the list of defaults say the same", () => {
  assert.ok(SETTINGS.length >= 186);
  assert.ok(PAGE.split("\n").length <= 45, "ExtendRR.txt is one page");
  for (const [key, value] of Object.entries(parseConfig(PAGE))) assert.equal(value, parseConfig(FULL)[key], key);
});

test("every setting: Configure shows its default without a line, writes one line when it differs, and none when it is back", () => {
  for (const [key, value] of SETTINGS) {
    const c = configure(PAGE);
    assert.equal(c.get(key), value, `${key} without a line`);
    const other = otherThan(key, value);
    c.set(key, other);
    const added = linesNotIn(c.text(), PAGE);
    assert.equal(added.length, 1, `${key}: one line`); assert.match(added[0], new RegExp(`^${key} = ${other}\\b`));
    c.back(key);
    assert.equal(c.text(), PAGE, `${key}: back to default leaves the page as it was`);
    c.set(key, other); c.set(key, value);
    assert.equal(c.text(), PAGE, `${key}: the default chosen by hand needs no line either`);
  }
});

test("a full file of before, unknown lines and comments: everything stays, and only the line that changes changes", () => {
  const own = `# My gig stick\n${FULL}\n# from a friend\nfuture_thing = 7   # keep\n`;
  for (const [key, value] of SETTINGS) {
    const c = configure(own), other = otherThan(key, value);
    c.set(key, other);
    const changed = linesNotIn(c.text(), own);
    assert.equal(changed.length, 1, key); assert.match(changed[0], new RegExp(`^${key} = ${other}\\b`));
    assert.equal(c.text().split("\n").length, own.split("\n").length, `${key}: no line is added or lost`);
    c.back(key);
    assert.equal(c.text(), own, `${key}: its line has the default again`);
  }
});

test("a setting that an older line answers keeps its own line, also at the default", () => {
  const c = configure("# old\nmenu = on\nvisualiser = on\n");
  c.set("view", "cdj view");
  assert.match(c.text(), /^view = cdj view$/m);
});

test("a source without the list of defaults: its ExtendRR.txt has them all", async () => {
  assert.equal(await loadDefaults(async () => ({ ok: false, status: 404 }), "rrfx = on\n"), "rrfx = on\n");
  assert.equal(await loadDefaults(async () => ({ ok: true, status: 200, text: async () => FULL }), PAGE), FULL);
});
