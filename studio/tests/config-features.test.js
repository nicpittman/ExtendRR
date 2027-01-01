/* Configure's list of features: what is left out with what, the starting points, and the one line in ExtendRR.txt.
 * The table is the player's own (source/src/core/features.c); a checkout without it is tried with the small one below.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import {
  LEAVE_OUT_MAX, dependents, leaveOutValue, leftOut, loadFeatureTable, parseFeatures, parseMenuRows, readLeaveOut, settingOwner, shownRows, withNeeds,
} from "../js/feature-table.js";
import { STARTING_POINTS, matchingPoint, pointLeavesOut, pointText } from "../js/starting-points.js";
import { featureAreas } from "../js/feature-areas.js";
import { getLoaderReport, parseConfig } from "../js/config.js";
import { deriveSetting, extraKeys } from "../js/config-derived.js";
import { fileNotes } from "../js/config-groups.js";
import { limitsFromSource } from "../js/player-limits.js";

const read = (path) => fs.readFileSync(new URL(`../../source/${path}`, import.meta.url), "utf8");
const RELEASE = read("config/ExtendRR.txt");
const LIMITS = limitsFromSource(read("src/loader/autoexec.in.sh"), read("src/core/xrr_core.c"));
const SAMPLE = `const xrr_feature xrr_features[] = {
    { "", "Menu", "menu", "menu_size", "", "The menu" },
    { "cdj view", "CDJ View", "cdjview", "", "waveform", "Both decks" },
    { "vj view", "VJ View", "visualiser", "vj_pads", "cdj view", "Pictures \\"over\\" the screen" },
    { "waveform", "Waveform", "wave", "phrases", "", "Three colours" },
    { "song list", "Song list", "browse", "browser", "", "The list" },
    { "radio", "Radio", "radio", "radio_play", "song list", "Goes on by itself" },
    { "tempo glide", "Tempo glide", "tempo_glide", "", "", "Slowly back" },
};
`;
const ROWS = `static const setting SET[] = {
    { "MODS",     "More...",   "",            "",              "",        NULL,         "All other settings", LIVE(LV_MORE) },
    { "Display",  "Menu",      "menu_size",   "full screen|small", "full screen", NULL, "Large, or a box", NULL },
    { "Tempo and practice", "Tempo glide", "tempo_glide", "off|8|16", "off", "tempo_glide", "Back in this many beats", NULL },
    { "Tempo and practice", "Own tempo range", "tempo_own", "off|1-100", "off", "tempo_glide", "In percent", NULL },
};
`;
const features = parseFeatures(SAMPLE), rows = parseMenuRows(ROWS);
const real = fs.existsSync(new URL("../../source/src/core/features.c", import.meta.url))
  ? { features: parseFeatures(read("src/core/features.c")), rows: parseMenuRows(read("src/mods/menu/settings.c")) } : null;
const menu = real && shownRows(real.rows, read("src/mods/menu/tree_order.h"));
const tables = [["small table", features, rows], ...(real ? [["the player's own table", real.features, real.rows]] : [])];

test("the table: one feature a line, its lists, and what a quote inside a sentence is", () => {
  assert.equal(features.length, 7);
  assert.deepEqual({ ...features[2] }, { name: "vj view", label: "VJ View", modules: ["visualiser"], keys: ["vj_pads"], needs: ["cdj view"], what: 'Pictures "over" the screen' });
  assert.deepEqual(rows[1], { page: "Display", label: "Menu", key: "menu_size", choices: ["full screen", "small"], fallback: "full screen", module: null, help: "Large, or a box" });
});

test("left out: with everything that needs it; brought back: with everything it needs", () => {
  assert.deepEqual([...leftOut(["waveform"], features)], [["waveform", ""], ["cdj view", "waveform"], ["vj view", "cdj view"]]);
  assert.deepEqual(dependents("waveform", features).sort(), ["cdj view", "vj view"]);
  assert.deepEqual(withNeeds("vj view", features).sort(), ["cdj view", "vj view", "waveform"]);
  assert.deepEqual([...leftOut([], features)], []);
  // Read as the player does: capitals, spaces, - and _ do not count; the core and unknown words are said.
  assert.deepEqual(readLeaveOut("VJ_View, tempo-glide,nothing", features), { chosen: ["vj view", "tempo glide"], unknown: ["nothing"] });
  assert.deepEqual(readLeaveOut("none", features), { chosen: [], unknown: [] });
  assert.deepEqual(readLeaveOut("Lizard_Assistant, morph, vj view", features), { chosen: ["vj view"], unknown: [] }, "features that are gone: no complaint");
  assert.equal(leaveOutValue([], features), "none");
});

for (const [name, list, menu] of tables) test(`starting points, ${name}: written to ExtendRR.txt and read again they are the same`, () => {
  const chosen = new Set();
  for (const point of STARTING_POINTS) {
    const text = pointText(point, RELEASE, list), state = parseConfig(text);
    assert.equal(matchingPoint(state, list)?.id, point.id);
    if (state.leave_out) {
      assert.ok(state.leave_out.length <= LEAVE_OUT_MAX, `leave_out has ${state.leave_out.length} characters, the player reads ${LEAVE_OUT_MAX}`);
      assert.match(getLoaderReport(text, LIMITS).text, new RegExp(`^leave_out = ${state.leave_out}$`, "m"), "the loader copies it as it is");
    }
    assert.deepEqual(getLoaderReport(text, LIMITS).warnings, []);
    // Nothing but that line is another one than in the release file.
    const before = parseConfig(RELEASE);
    for (const key of Object.keys(state)) if (key !== "leave_out") assert.equal(state[key], before[key], key);
    chosen.add(pointLeavesOut(point, list).length);
    // What is in brings what it needs.
    const out = leftOut(pointLeavesOut(point, list), list);
    assert.equal(out.size, pointLeavesOut(point, list).length, `${point.title} leaves out something that others in it need`);
  }
  assert.equal(chosen.size, STARTING_POINTS.length, "three different sets");
  assert.ok(pointLeavesOut(STARTING_POINTS[0], list).length > pointLeavesOut(STARTING_POINTS[1], list).length, "ESSENTIALS is the smaller one");
  assert.deepEqual(pointLeavesOut(STARTING_POINTS[2], list), []);
  assert.equal(featureAreas(list, menu).flatMap((area) => area.features).length, list.length - 1, "each has one heading, the core has none");
});

test("the headings are the groups of the player's menu, in its order", { skip: !real }, () => {
  assert.deepEqual(menu.groups, ["Screen", "Browse and songs", "Decks", "Pads, stems and cues", "FX and EQ", "Radio and Automix", "Safety", "Fun", "Player settings", "Setup and help", "Advanced"]);
  const areas = featureAreas(real.features, menu.rows, menu.groups), under = (name) => areas.find((area) => area.features.some((feature) => feature.name === name))?.title;
  assert.equal(areas.flatMap((area) => area.features).length, real.features.length - 1); assert.deepEqual(areas.map(({ title }) => title), [...menu.groups, "Everything else"].filter((title) => areas.some((area) => area.title === title)));
  assert.deepEqual(["waveform", "stems", "radio", "eq style", "deck test", "arcade"].map(under), ["Screen", "Pads, stems and cues", "Radio and Automix", "FX and EQ", "Advanced", "Fun"]);
  assert.equal(menu.rows.find(({ key }) => key === "menu_size").label, "Menu size", "and a setting has the name it has there");
});

test("every setting is at its feature, and one of the core or of nobody is not lost", () => {
  const owner = settingOwner(features, rows);
  assert.equal(owner("phrases").name, "waveform");
  assert.equal(owner("tempo_own").name, "tempo glide", "through the module of its row in the menu");
  assert.equal(owner("menu_size").name, "");
  assert.equal(owner("a_new_one"), null);
});

test("a setting of the menu's table takes its name, choices and default from there", () => {
  const row = (key) => rows.find((entry) => entry.key === key);
  const glide = deriveSetting("tempo_glide", { menu: row("tempo_glide") });
  assert.deepEqual([glide.label, glide.type, glide.values, glide.fallback], ["Tempo glide", "select", ["off", "8", "16"], "off"]);
  const own = deriveSetting("tempo_own", { menu: row("tempo_own") });
  assert.deepEqual([own.values[0], own.values[1], own.values.at(-1), own.open], ["off", "1", "100", true]);
  const keys = extraKeys({ notes: fileNotes(""), source: new Map([["bench_only", {}], ["new_module", { module: true }]]), menuRows: new Map([["tempo_own", {}]]) });
  assert.deepEqual(keys.sort(), ["new_module", "tempo_own"], "with the menu's table, a source-only module gets an experimental row but an internal setting does not");
});

test("the settings of December are in Configure as those before them: at their feature, with the menu's own name, choices and default", { skip: !real }, () => {
  const owner = settingOwner(real.features, real.rows), extra = extraKeys({ notes: fileNotes(read("config/defaults.txt")), menuRows: new Map(real.rows.filter((row) => row.key).map((row) => [row.key, row])) });
  for (const [key, label, values, fallback] of [
    ["spin_beats", "Backspin length", ["1 beat", "2 beats", "4 beats"], "2 beats"],
    ["rev_key", "Reverse button", ["slip hold", "hold", "press"], "slip hold"],
    ["fx_out", "An effect ends by", ["cut", "echo out", "backspin"], "echo out"],
    ["movies", "Movies", ["off", "on"], "off"],
    ["instant_settings", "Instant settings", ["off", "on"], "off"],
  ]) {
    assert.ok(extra.includes(key), `${key} has a row`);
    const row = real.rows.find((entry) => entry.key === key), spec = deriveSetting(key, { menu: row });
    assert.equal(spec.label, label);
    assert.equal(spec.fallback, fallback, key);
    assert.deepEqual(spec.type === "select" ? spec.values : ["off", "on"], values, key);
    assert.ok(owner(key), `${key} is at a feature or in the core`);
  }
});

test("without the table (an older source) there is none, and Configure shows its groups", async () => {
  assert.equal(await loadFeatureTable(async () => ({ ok: false, status: 404, text: async () => "" })), null);
});
