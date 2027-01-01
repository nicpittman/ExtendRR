/* Configure: ExtendRR.txt parsing, firmware defaults, export. Reads source/ only. */
import { manualText } from "./fixtures/manual.mjs";
import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import {
  FIRMWARE_DEFAULTS, MODULE_KEYS, OFF_WHEN_UNCLEAR, SETTING_ORDER, SETTINGS_SCHEMA, effectiveConfig, getLoaderReport,
  parseConfig, serializeConfig, settingValue, unsafeConfigReason, validateConfig, valueProblem,
} from "../js/config.js";
import { loadReleaseConfig, prepareExport } from "../js/config-io.js";
import { installProblem } from "../js/config-install.js";
import { FIRST_LIMITS, limitsFromSource, playerLimits } from "../js/player-limits.js";
import {
  BANK_KEYS, CONFIG_GROUPS, HELP, TIMING, bankSummary, fileNotes, groupForSection,
} from "../js/config-groups.js";
import { MANUAL_ROUTE, liveMenuPaths, matchSection, parseReadme, settingDetails } from "../js/config-details.js";
import { deriveSetting, extraKeys } from "../js/config-derived.js";
import { parseSource } from "../js/config-source.js";
import { renderMarkdown } from "../js/markdown.js";

const SOURCE = new URL("../../source/", import.meta.url);
const RELEASE_TEXT = fs.readFileSync(new URL("config/ExtendRR.txt", SOURCE), "utf8");
/** Every setting, its default and its comments; RELEASE_TEXT is one page of it. */
const FULL_TEXT = fs.readFileSync(new URL("config/defaults.txt", SOURCE), "utf8");
const readSource = (path) => fs.readFileSync(new URL(`src/${path}`, SOURCE), "utf8");
const sourceFiles = (dir) => fs.readdirSync(new URL(`src/${dir}/`, SOURCE), { recursive: true })
  .filter((name) => name.endsWith(".c")).map((name) => readSource(`${dir}/${name}`));

test("bug 1: the release ExtendRR.txt round-trips byte for byte, and one edit changes one line", () => {
  const state = parseConfig(RELEASE_TEXT);
  assert.equal(serializeConfig(state), RELEASE_TEXT);
  assert.equal(validateConfig(state).valid, true);
  state.flac = "off";
  const before = RELEASE_TEXT.split("\n");
  const after = serializeConfig(state).split("\n");
  assert.equal(after.length, before.length);
  const changed = after.filter((line, index) => line !== before[index]);
  assert.deepEqual(changed, ["flac = off                   # FLAC playback: on / off"]);
});

test("bug 1: exporting with no edits gives the release file; nothing exports an empty file", () => {
  const exported = prepareExport(parseConfig(RELEASE_TEXT));
  assert.equal(exported.text, RELEASE_TEXT);
  assert.equal(exported.filename, "ExtendRR.txt");
  assert.match(prepareExport(null).error, /No settings are loaded/);
  assert.match(prepareExport(parseConfig("")).error, /empty/);
  assert.match(prepareExport(parseConfig("# only a comment\n")).error, /empty/);
  const loader = prepareExport(parseConfig(RELEASE_TEXT), { loaderCopy: true });
  assert.equal(loader.text, getLoaderReport(RELEASE_TEXT).text);
});

test("bug 1: the release file loader never falls back to an empty file", async () => {
  const response = (status, body) => async () => ({ ok: status === 200, status, text: async () => body });
  assert.equal(await loadReleaseConfig(response(200, RELEASE_TEXT)), RELEASE_TEXT);
  await assert.rejects(loadReleaseConfig(response(404, "")), /HTTP 404/);
  await assert.rejects(loadReleaseConfig(response(200, "")), /was empty/);
  await assert.rejects(loadReleaseConfig(async () => { throw new Error("offline"); }), /offline/);
});

test("bug 2a: the defaults for omitted keys are those of defaults.txt, else of the C source", () => {
  assert.deepEqual(Object.keys(FIRMWARE_DEFAULTS), SETTING_ORDER);
  const full = parseConfig(FULL_TEXT), shipped = SETTING_ORDER.filter((key) => Object.hasOwn(full, key));
  assert.ok(shipped.length >= 30, "defaults.txt parses into keys");
  for (const key of shipped) assert.equal(FIRMWARE_DEFAULTS[key], full[key], `${key}: copy the value of source/config/defaults.txt into FIRMWARE_DEFAULTS in js/config.js`);
  // The page says the same as the list wherever it has a line.
  for (const [key, value] of Object.entries(parseConfig(RELEASE_TEXT))) assert.equal(value, full[key], key);
  /** What the code itself falls back to: for a value that is neither on nor off, and for a key that is not in the list. */
  const inCode = (key) => (OFF_WHEN_UNCLEAR.includes(key) ? "off" : FIRMWARE_DEFAULTS[key]);
  // Module switches: xrr_cfg_on(m->name, m->def_on) in core/xrr_core.c.
  const modules = new Map();
  for (const code of sourceFiles("mods")) {
    for (const [, name, defOn] of code.matchAll(/const xrr_module xrr_mod_\w+ = \{ "(\w+)", (\d),/g)) modules.set(name, defOn === "1");
  }
  for (const key of MODULE_KEYS) {
    assert.ok(modules.has(key), `module ${key} is no longer in source/src/mods: remove it from js/config.js`);
    assert.equal(inCode(key) !== "off", modules.get(key), `${key}: its def_on belongs in OFF_WHEN_UNCLEAR in js/config.js`);
  }
  // Every xrr_cfg_on("key", default) for a known on/off key.
  const calls = [...sourceFiles("mods"), ...sourceFiles("core")].join("\n").matchAll(/xrr_cfg_on\("(\w+)", ([01])\)/g);
  let checked = 0;
  for (const [, key, fallback] of calls) {
    if (SETTINGS_SCHEMA[key]?.type !== "boolean") continue;
    assert.equal(inCode(key), fallback === "1" ? "on" : "off", `xrr_cfg_on("${key}", ${fallback}): it belongs in FIRMWARE_DEFAULTS or OFF_WHEN_UNCLEAR in js/config.js`);
    checked += 1;
  }
  assert.ok(checked >= 5);
  assert.equal(FIRMWARE_DEFAULTS.cpu_log, "off");
  assert.match(readSource("mods/menu/menu.c"), new RegExp(`g_alpha = ${FIRMWARE_DEFAULTS.menu_alpha};`));
  const fxeq = readSource("mods/fxeq/fxeq.c");
  assert.match(fxeq, new RegExp(`num\\("fxeq_low_hz", ${FIRMWARE_DEFAULTS.fxeq_low_hz},`));
  assert.match(fxeq, new RegExp(`num\\("fxeq_high_hz", ${FIRMWARE_DEFAULTS.fxeq_high_hz},`));
  assert.match(readSource("mods/keys/keys.c"), new RegExp(`char v\\[16\\] = "${FIRMWARE_DEFAULTS.keys}";`));
});

test("bug 2a: omitted keys read as what we ship", () => {
  const state = parseConfig("rrfx = on\n");
  assert.equal(settingValue(state, "cpu_log"), "off");
  assert.equal(settingValue(state, "wave"), "on");
  assert.equal(settingValue(state, "colorfx"), "stock");
  assert.equal(effectiveConfig(state).cpu_log, "off");
  assert.equal(Object.hasOwn(state, "cpu_log"), false, "parsed state holds only written keys");
});

test("bug 2b: a key the user sets is always written, even when it equals a default", () => {
  const state = parseConfig("# mine\nrrfx = on\n");
  state.cpu_log = "off";
  state.menu = "on"; // same as the firmware default
  assert.equal(serializeConfig(state), "# mine\nrrfx = on\nmenu = on\ncpu_log = off\n");
  const released = parseConfig(RELEASE_TEXT);
  released.keys = "exported"; // omitted in the release file; firmware default
  assert.match(serializeConfig(released), /\nkeys = exported\n$/);
  assert.equal(serializeConfig({ rrfx: "on", rrfx_select: "" }), "rrfx = on\n");
});

test("bug 7: menu_alpha handed to the simulator is always an integer from 0 to 255", () => {
  for (const value of ["abc", "", "999", "-5", "12.5", " 42 ", "0", "255", "1e3"]) {
    const alpha = Number(effectiveConfig({ menu_alpha: value }).menu_alpha);
    assert.ok(Number.isInteger(alpha) && alpha >= 0 && alpha <= 255, `${JSON.stringify(value)} -> ${alpha}`);
  }
  assert.equal(effectiveConfig({ menu_alpha: "999" }).menu_alpha, "255");
  assert.equal(effectiveConfig({ menu_alpha: "abc" }).menu_alpha, "235");
  assert.equal(validateConfig({ menu_alpha: "abc" }).valid, false);
  assert.equal(effectiveConfig({ wave: "maybe" }).wave, "off", "invalid on/off falls back like xrr_cfg_on");
});

test("round trips keep comments, unknown keys, duplicates and CRLF", () => {
  const input = "# Personal setup\nrrfx = on\ncustom_future = keep me\nmenu_alpha = 215\n";
  const state = parseConfig(input);
  assert.equal(state.custom_future, "keep me");
  assert.equal(serializeConfig(state), input);
  state.fxeq_low_hz = "3000";
  assert.equal(validateConfig(state).valid, false);
  const crlf = "rrfx = on\r\nmenu = on # note\r\n";
  const windows = parseConfig(crlf);
  assert.equal(serializeConfig(windows), crlf);
  windows.menu = "off";
  windows.debug = "on";
  assert.equal(serializeConfig(windows), "rrfx = on\r\nmenu = off # note\r\ndebug = on\r\n");
  // B04: spellings that differ only in case are one setting; the last line wins and an edit changes that line.
  const mixed = parseConfig("Future = one\nrrfx = on\nfuture = two\n");
  mixed[Object.keys(mixed).find((key) => key.toLowerCase() === "future")] = "three";
  assert.equal(serializeConfig(mixed), "Future = one\nrrfx = on\nfuture = three\n");
  const duplicate = parseConfig("menu = on\nMENU = off\n");
  assert.equal(settingValue(duplicate, "menu"), "off");
  assert.ok(validateConfig(duplicate).warnings.some((warning) => /occurs 2 times/.test(warning)));
  assert.equal(serializeConfig(parseConfig("rrfx = on")), "rrfx = on");
});

test("B05: what is set is what a reload reads: no value can end its line or start a comment", () => {
  const pieces = ["a", " ", "#", "\n", "\r", "\u0000", "\uFEFF", "\u2028", "=", ";", "rrfx = off", "é", "\t", "0"];
  for (let seed = 1; seed <= 400; seed += 1) {
    let n = seed * 7919;
    const value = Array.from({ length: 1 + (seed % 6) }, () => { n = (n * 1103515245 + 12345) % 2147483648; return pieces[n % pieces.length]; }).join("");
    for (const input of ["rrfx = on\nfuture = old # note\nmenu = on\n", "rrfx = on\r\nmenu = on\r\n", "\uFEFFfuture = old\nrrfx = on\nmenu = on\n"]) {
      const state = parseConfig(input);
      state.future = value;
      const output = serializeConfig(state);
      const again = parseConfig(output);
      assert.equal(settingValue(again, "rrfx"), "on", JSON.stringify(value));
      assert.equal(settingValue(again, "menu"), "on");
      assert.equal(serializeConfig(again), output, "a second round trip changes nothing");
      if (!valueProblem(value)) assert.equal((again.future ?? "").trim(), value.trim(), JSON.stringify(value));
      if (input.includes("# note")) assert.match(output, /# note\r?\n/, "the comment stays");
    }
  }
  assert.match(valueProblem("a # b"), /cannot contain a #/);
  assert.match(valueProblem("a\nrrfx = off"), /line break/);
  assert.equal(valueProblem("a = b; c"), "");
});

test("loader report: with nothing known, the first release's 40 lines and 2,047 bytes", () => {
  assert.deepEqual(playerLimits(), FIRST_LIMITS);
  assert.equal(getLoaderReport("rrfx = on\n".repeat(81)).lineCount, 40);
  const first = `future=${"x".repeat(2039)}\n`;
  assert.equal(first.length, 2047);
  assert.deepEqual(getLoaderReport(first).warnings, []);
  const report = getLoaderReport(`${first}rrfx=on\n`);
  assert.equal(report.lineCount, 2);
  assert.equal(report.warnings[0].code, "CORE_CONFIG_BYTE_LIMIT");
  assert.match(report.text, /rrfx=on\n$/);
});

test("limits come from the source of the version that is chosen: 120 lines arrive, 121 do not", () => {
  const limits = limitsFromSource(readSource("loader/autoexec.in.sh"), readSource("core/xrr_core.c"));
  assert.ok(limits, "the loader or the core no longer says how much it reads in a form js/player-limits.js knows: teach limitsFromSource() the new form");
  assert.ok(limits.lines >= 120 && limits.bytes >= 4095, "this version copies at least 120 lines and 4,095 bytes");
  assert.equal(getLoaderReport(RELEASE_TEXT, limits).warnings.length, 0, "the release's own ExtendRR.txt fits");
  assert.equal(installProblem(RELEASE_TEXT, limits), "");
  const written = getLoaderReport(RELEASE_TEXT, limits).lineCount;
  for (const total of [limits.lines - 10, limits.lines]) {
    const text = `${RELEASE_TEXT}${Array.from({ length: total - written }, (_, i) => `late_${i} = on\n`).join("")}`;
    assert.equal(getLoaderReport(text, limits).lineCount, total);
    assert.equal(installProblem(text, limits), "", `${total} setting lines are fine for this version`);
    assert.match(installProblem(text, FIRST_LIMITS), /late_\d+.*first 40 setting lines/, "and too many for v1.1.0");
  }
  // A line that is lost and says what we ship changes nothing, so it is one that says something else.
  const over = `rrfx = on\n${"x = on\n".repeat(limits.lines - 1)}stems = off\n`;
  assert.match(installProblem(over, limits), new RegExp(`stems: this setting would be lost.*${limits.lines} setting lines`));
  const long = `rrfx = on\nnote = ${"y".repeat(limits.bytes - 10)}\nmenu = off\n`;
  assert.match(installProblem(long, limits), new RegExp(`${limits.bytes} bytes`));
  // Older trees: 40 lines (the public one) and 80 (test8), 2,048 bytes in the core, no minus.
  const older = (lines) => limitsFromSource(`tr -cd 'A-Za-z0-9_=,;. \\n' \\\n    | grep '=' | head -n ${lines} > "$CFG.tmp"`, "static char g_cfg[2048];");
  assert.deepEqual(older(40), FIRST_LIMITS);
  assert.deepEqual(older(80), { ...FIRST_LIMITS, lines: 80 });
  assert.equal(limitsFromSource("a loader of some later time", "char file[4096];"), null);
  // The minus: kept by this loader, dropped by the older ones.
  assert.match(getLoaderReport("jog_adjust = -5\n", limits).text, /= -5/);
  assert.match(getLoaderReport("jog_adjust = -5\n").text, /= 5/);
});

const SPARE_LINES = 10;
test("ExtendRR.txt with everything in it stays 10 lines and 10 % of the bytes below what the player reads", () => {
  const limits = limitsFromSource(readSource("loader/autoexec.in.sh"), readSource("core/xrr_core.c"));
  const released = getLoaderReport(RELEASE_TEXT, limits);
  const say = (what, lines) => `${what} has ${lines} setting lines and the player reads ${limits.lines}. What comes after that is lost without a word `
    + `(the last lines first, "mods = off" among them). Raise "head -n ${limits.lines}" in source/src/loader/autoexec.in.sh, or take lines out of source/config/ExtendRR.txt.`;
  assert.ok(released.lineCount <= limits.lines - SPARE_LINES, say("ExtendRR.txt", released.lineCount));
  // Whoever writes every setting there is: also those the file only shows as an example, or does not have.
  const state = parseConfig(FULL_TEXT);
  const written = new Set(Object.keys(state).map((key) => key.toLowerCase()));
  for (const key of [...SETTING_ORDER, ...fileNotes(FULL_TEXT).keys()]) if (!written.has(key)) state[key] = "on";
  const all = getLoaderReport(serializeConfig(state), limits);
  assert.ok(all.lineCount <= limits.lines - SPARE_LINES, say("ExtendRR.txt with every setting written", all.lineCount));
  assert.ok(all.text.length <= limits.bytes * .9,
    `ExtendRR.txt with every setting written has ${all.text.length} bytes and the core reads ${limits.bytes}: make char file[] in source/src/core/xrr_core.c larger.`);
});

test("a settings file that is empty or switches no module is unsafe to write", () => {
  assert.match(unsafeConfigReason(""), /no settings/);
  assert.match(unsafeConfigReason("# comments only\n"), /no settings/);
  assert.match(unsafeConfigReason("menu_alpha = 123\nfuture_key = keep\n"), /does not switch any module/);
  assert.equal(unsafeConfigReason(RELEASE_TEXT), "");
  assert.equal(unsafeConfigReason("rrfx = on\n"), "");
  // With built-in defaults one line of any setting is enough; an empty file still is not.
  assert.equal(unsafeConfigReason("menu_alpha = 123\n", { defaults: true }), "");
  assert.match(unsafeConfigReason("# comments only\n", { defaults: true }), /no settings/);
});

/* ---------------------------------------------- Configure layout and drift */
/* A key missing from Studio's schema is fine: it gets a derived row (tests/self-update.test.js).
 * These fail only where Studio's own list is wrong, and say what to change. */

test("drift: every setting gets a row, and no value it offers is refused", () => {
  const placed = new Set([...CONFIG_GROUPS.flatMap((group) => [...group.main, ...group.more]), ...BANK_KEYS]);
  const notes = fileNotes(FULL_TEXT);
  assert.ok(notes.size >= 186, "the list of every setting parses into keys");
  for (const key of fileNotes(RELEASE_TEXT).keys()) assert.ok(notes.has(key), `${key} of ExtendRR.txt is in defaults.txt`);
  const extra = new Set(extraKeys({ notes }));
  for (const [key, note] of notes) {
    assert.ok(placed.has(key) || extra.has(key), `"${key}" has no row: add it to a group's main or more list in js/config-groups.js, or drop it from SETTINGS_SCHEMA in js/config.js.`);
    if (SETTINGS_SCHEMA[key]?.type !== "select") continue;
    const spec = deriveSetting(key, { note });
    const missing = spec.type === "select" ? spec.values.filter((value) => !SETTINGS_SCHEMA[key].values.includes(value)) : [];
    assert.deepEqual(missing, [], `defaults.txt offers ${key} = ${missing.join(" or ")}, which Configure and Install would refuse. Add it to SETTINGS_SCHEMA.${key}.values in js/config.js.`);
  }
});

test("drift: each setting in Studio's schema still exists in ExtendRR", () => {
  const source = parseSource(new Map(["mods", "core", "platform"].flatMap((dir) => sourceFiles(dir).map((code, index) => [`${dir}${index}`, code]))));
  const loader = readSource("loader/autoexec.in.sh");
  for (const key of SETTING_ORDER) {
    assert.ok(source.has(key) || loader.includes(key) || fileNotes(FULL_TEXT).has(key),
      `Configure offers "${key}", but neither defaults.txt nor the source reads it. Remove it from js/config.js and js/config-groups.js.`);
    const range = source.get(key);
    if (range?.type !== "integer") continue;
    assert.deepEqual([SETTINGS_SCHEMA[key].min, SETTINGS_SCHEMA[key].max], [range.min, range.max], `${key}: copy the C source's range into SETTINGS_SCHEMA in js/config.js.`);
  }
});

test("layout: every setting appears exactly once, with one plain sentence of help", () => {
  const seen = CONFIG_GROUPS.flatMap((group) => [...group.main, ...group.more]);
  assert.equal(new Set(seen).size, seen.length, "no setting is listed twice");
  const shown = new Set([...seen, ...BANK_KEYS]);
  for (const key of SETTING_ORDER) {
    assert.ok(shown.has(key), `${key} has a place in a group`);
    if (!BANK_KEYS.includes(key) || key === "colorfx") assert.ok(HELP[key], `${key} has help text in config-groups.js`);
  }
  const advanced = CONFIG_GROUPS.find((group) => group.advanced);
  const diagnostics = SETTING_ORDER.filter((key) => SETTINGS_SCHEMA[key].category === "Diagnostics");
  assert.deepEqual([...advanced.main].sort(), [...diagnostics].sort(), "diagnostics live only under Advanced");
  assert.match(advanced.note, /bug report/);
  for (const group of CONFIG_GROUPS.filter((item) => !item.advanced)) {
    assert.ok(group.main.length <= 6, `${group.title} keeps its top level short`);
  }
});

test("wording: timing is plain, never says restart, and no text uses an em dash", () => {
  for (const kind of new Set(SETTING_ORDER.map((key) => SETTINGS_SCHEMA[key].reload))) assert.ok(TIMING[kind], kind);
  const words = [...Object.values(TIMING), ...Object.values(HELP), ...CONFIG_GROUPS.map((group) => group.note || "")];
  for (const text of words) {
    assert.doesNotMatch(text, /restart/i, text);
    assert.doesNotMatch(text, /—/, text);
  }
});

test("Color FX banks read as one line each", () => {
  assert.equal(bankSummary("stock", { primary: true }), "Stock");
  assert.equal(bankSummary("off", { primary: true }), "Off");
  assert.equal(bankSummary("filterecho dubecho, pitchplus pitch, noiseplus noise, gatecomp filter"),
    "Filter echo, Pitch+, Noise+, Gate comp");
  assert.equal(bankSummary("crush pitch"), "Crush on Pitch. Other buttons stock.");
  assert.match(bankSummary("bogus"), /^Needs fixing/);
  const release = parseConfig(RELEASE_TEXT);
  assert.equal(bankSummary(settingValue(release, "colorfx_bank3")), "Space, Crush, Sweep, Jet");
});

test("unknown keys take their help and group from the file's own comments", () => {
  const notes = fileNotes("# --- Decks ---\n# Needle lock. on / off\nneedlelock = on\nmenu_alpha = 123\nfuture_key = keep\n"
    + "\n# --- Logging ---\n# trace = on\n");
  assert.deepEqual(notes.get("needlelock"), { section: "Decks", help: "Needle lock. on / off", value: "on", first: true, example: false });
  assert.equal(notes.get("future_key").help, "", "a comment does not leak onto unrelated keys below it");
  assert.equal(notes.get("trace").example, true, "commented-out examples count as keys");
  assert.equal(groupForSection(notes.get("needlelock").section), "decks");
  assert.equal(groupForSection("Logging (for bug reports)"), "advanced");
  assert.equal(groupForSection("Something new"), "other");
  const release = fileNotes(FULL_TEXT);
  assert.match(release.get("playhead").help, /Playhead/, "a shared comment covers keys it names");
  assert.match(release.get("colorfx_bank4").help, /switches the banks/, "and keys that share a prefix");
});

/* ------------------------------------------------------------ Details */

const README_TEXT = manualText();

test("details: every setting gets derived details, even with nothing hand-written or no manual", () => {
  const readme = parseReadme(README_TEXT);
  const notes = fileNotes(FULL_TEXT);
  for (const docs of [readme, null]) {
    for (const key of SETTING_ORDER) {
      const items = settingDetails(key, { readme: docs, note: notes.get(key) });
      const line = items.find((item) => item.label === "In ExtendRR.txt");
      assert.match(line.code, new RegExp(`^${key} = `), `${key} shows its ExtendRR.txt line`);
      assert.match(line.text, /^Allowed: .+\.$/, `${key} lists allowed values`);
      assert.ok(items.some((item) => item.label === "If the line is missing"), `${key} shows the player default`);
    }
  }
  // A key Studio has never heard of still gets its line, its file comment and a default note.
  const unknown = settingDetails("future_key", { readme, note: { help: "A new switch. on / off" }, value: "on" });
  assert.deepEqual(unknown.map((item) => item.label), ["Notes in ExtendRR.txt", "In ExtendRR.txt", "If the line is missing"]);
});

test("details: manual sections, live menu paths and needs are derived from README.md", () => {
  const readme = parseReadme(README_TEXT);
  const notes = fileNotes(FULL_TEXT);
  assert.ok(readme.menuItems.includes("Loading") && readme.menuItems.includes("FX and EQ"), "Menu items come from the README");
  const section = (key) => matchSection(key, readme, notes.get(key))?.text;
  for (const [key, heading] of [["rrfx", "All 8 Beat FX"], ["slipkeep", "Slip mode, reverse and vinyl brake"], ["fxeq", "FX EQ: EQ the effects, not the music"],
    ["eqcurve", "Channel EQ like a DJM-600"], ["mixer", "Beat FX on MIC or AUX"], ["keys", "Key notation"]]) {
    if (readme.sections.some((item) => item.text === heading)) assert.equal(section(key), heading); // a renamed heading is not a fault
  }
  assert.equal(section("debug"), undefined, "a weak one-word overlap is not a match");
  const detail = (key, label) => settingDetails(key, { readme, note: notes.get(key) }).find((item) => item.label === label);
  assert.match(detail("wave", "Change it on the player").text, /^[Mm]enu > Screen > Waveform colour[.,]/);
  assert.match(detail("eqcurve", "Change it on the player").text, /[Mm]enu > FX and EQ > EQ and knobs/);
  assert.match(detail("slip", "Controls").text, /SHIFT \+ MEMORY/);
  assert.ok(detail("stems", "Requirements and conflicts").lines.some((line) => /stemprobe/.test(line)));
  assert.ok(detail("splash", "Requirements and conflicts").lines.some((line) => /[Mm]enu/.test(line)));
  assert.match(detail("rrfx", "What it does").lines[0], /eight/);
  assert.deepEqual(liveMenuPaths("Switch live in the menu (Beat FX).", readme.menuItems), ["Menu > Beat FX"]);
});

test("details: manual links land on the in-site manual's heading ids", () => {
  const readme = parseReadme(README_TEXT);
  const ids = new Set(renderMarkdown(README_TEXT).headings.map((heading) => heading.id));
  const notes = fileNotes(RELEASE_TEXT);
  for (const key of SETTING_ORDER) {
    const link = settingDetails(key, { readme, note: notes.get(key) }).find((item) => item.link)?.link;
    assert.ok(link, `${key} links to the manual`);
    assert.ok(link.route.startsWith(MANUAL_ROUTE) && ids.has(link.route.slice(MANUAL_ROUTE.length)), `${key}: ${link.route}`);
  }
});
