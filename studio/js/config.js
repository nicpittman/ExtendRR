/* ExtendRR Studio: dependency-free ExtendRR.txt parser, schema and serializer.
 * Owns SETTINGS_SCHEMA (types, values, timing), FIRMWARE_DEFAULTS, MODULE_KEYS,
 * the loader's rules and validation. Pure; works in browsers and Node.
 *
 * A parsed state holds only the settings that are written in the file (plus
 * any the user sets). Values are strings, so importing and exporting never
 * loses numeric formatting or unknown settings. The parsed layout is kept as
 * non-enumerable metadata so unchanged lines are exported byte for byte.
 *
 * This schema is an overlay, not a gate: a key it lacks is kept, offered and
 * installed with what config-derived.js reads from ExtendRR.txt and the C source.
 *
 * FIRMWARE_DEFAULTS is what ExtendRR does when a key is omitted. For every
 * setting of source/config/defaults.txt that is the value there: it is built in
 * (core/shipped.h), so ExtendRR.txt can be one page. tests/config.test.js compares them.
 */

import { playerLimits } from "./player-limits.js";

export const COLOR_FX_EFFECTS = Object.freeze([
  "crush", "sweep", "space", "noiseplus", "pitchplus", "jet",
  "gatecomp", "filterecho", "tremolo", "zip", "classicsweep", "vowel",
]);
export const COLOR_FX_BUTTONS = Object.freeze(["dubecho", "pitch", "noise", "filter"]);

const DEFAULT_BUTTON = Object.freeze({
  crush: "pitch", sweep: "noise", space: "dubecho", noiseplus: "noise",
  pitchplus: "pitch", jet: "filter", gatecomp: "filter", filterecho: "dubecho",
  tremolo: "dubecho", zip: "pitch", classicsweep: "noise", vowel: "filter",
});
const EFFECT_SET = new Set(COLOR_FX_EFFECTS);
const BUTTON_SET = new Set(COLOR_FX_BUTTONS);

/**
 * When a setting takes effect on the player.
 * live: polled after the stick is reinserted; insertion: the loader acts on
 * every insertion; conditional: on reinsertion while no ExtendRR view is open;
 * on-open: read when the menu is next shown; restart: read once, at the first
 * insertion after power-on. A live MODS menu control is separate from the file.
 */
const LIVE = "live";
const RESTART = "restart";
const INSERT = "insertion";
const CONDITIONAL = "conditional";
const ON_OPEN = "on-open";

function field(category, label, type, reload, description, extra = {}) {
  return Object.freeze({ category, label, type, reload, description, ...extra });
}
const onOff = (category, label, reload, description, extra) =>
  field(category, label, "boolean", reload, description, extra);
const bank = (label) => field("Color FX", label, "bank", LIVE,
  "Four effect and button pairs. A button that is not listed stays stock.");

const EQ_LABELS = { stock: "Stock", djm600: "DJM600 (+12 dB; watch master level)", wide: "WIDE", precise: "PRECISE", sub: "SUB", custom: "CUSTOM" };

export const SETTINGS_SCHEMA = Object.freeze({
  rrfx: onOff("Beat FX", "Beat FX: all 8", RESTART, "The menu switch is separate from this setting."),
  rrfx_select: field("Beat FX", "Beat FX on insertion", "select", INSERT,
    "Optional: selects a Beat FX each time you insert the stick (1-8 or a name).", {
      values: ["", "1", "2", "3", "4", "5", "6", "7", "8",
        "reverb", "trans", "roll", "flanger", "echo", "delay", "spiral", "pitch"],
      labels: {
        "": "No automatic selection", 1: "1 · Reverb", 2: "2 · Trans", 3: "3 · Roll", 4: "4 · Flanger",
        5: "5 · Echo", 6: "6 · Delay", 7: "7 · Spiral", 8: "8 · Pitch",
      },
    }),
  fxtime: onOff("Beat FX", "Beat FX time", RESTART, "SHIFT + LEVEL/DEPTH."),
  beatx: field("Beat FX", "Beat FX extra", "select", RESTART,
    "The first extra effect. Changes in the menu do not change this file.", {
      values: ["on", "off", "backspin", "revroll"],
      labels: { on: "On (none selected)", off: "Off", backspin: "Backspin", revroll: "Rev Roll" },
    }),

  colorfx: field("Color FX", "Color FX bank 1", "bank", LIVE,
    "Bank 1 list, stock, or off. Memory used by Color FX is freed only at power-off.", { primaryBank: true }),
  colorfx_bank2: bank("Color FX bank 2"),
  colorfx_bank3: bank("Color FX bank 3"),
  colorfx_bank4: bank("Color FX bank 4"),
  parameter: onOff("Color FX", "AUX knob: COLOR FX", RESTART, "With the AUX switch OFF, the AUX knob changes each Color FX."),

  slip: onOff("Decks", "SLIP and REV", RESTART, "SHIFT deck controls and the Deck settings page."),
  slipkeep: onOff("Decks", "SLIP after load", RESTART, "You can change it in the menu."),
  wave: onOff("Decks", "Waveform: 3-BAND", RESTART, "You can change it in Menu > Screen > Waveform colour."),
  wave_look: field("Decks", "Waveform colour", "select", RESTART, "You can change it in Menu > Screen > Waveform colour. Needs Waveform: 3-BAND.", {
    values: ["rekordbox", "3-band", "bass", "loudness"], labels: { rekordbox: "REKORDBOX: as set for the stick", "3-band": "3-BAND: blue bass, amber mids, white highs", bass: "BASS: kick and bass stand out", loudness: "LOUDNESS: brighter = louder" },
  }),
  wave_overview: onOff("Decks", "Overview: 3-BAND", RESTART, "Needs Waveform: 3-BAND."),
  screen: onOff("Decks", "Playhead can move", RESTART, "Adds the row menu > Screen > ExtendRR or STOCK > Playhead."),
  playhead: field("Decks", "Playhead", "select", RESTART,
    "You can change it in Menu > Screen > ExtendRR or STOCK > Playhead.", {
      values: ["left", "centre"], labels: { left: "Left", centre: "Centre (stock)" },
    }),
  jump: onOff("Decks", "Beat jump 3 + 4", RESTART, "Press BEAT JUMP again on page 2."),
  stems: onOff("Decks", "Stems", RESTART, "Cannot run together with stemprobe."),
  flac: onOff("Decks", "FLAC", RESTART, "If a FLAC file is missing in a folder, insert the music stick again."),
  keys: field("Decks", "Key names", "select", RESTART,
    "Menu > Screen > Key names also changes loaded songs.", {
      values: ["exported", "camelot", "classic", "openkey", "off"],
      labels: { exported: "As exported", camelot: "Camelot", classic: "Classic", openkey: "Open Key", off: "Off" },
    }),

  mixer: onOff("Mixer", "Mixer", RESTART, "Channel EQ, and Beat FX on MIC / AUX."),
  eqcurve: field("Mixer", "Channel EQ", "select", RESTART, "You can change it in Menu > FX and EQ > EQ and knobs.", {
    values: ["stock", "djm600", "wide", "precise", "sub", "custom"], labels: EQ_LABELS,
  }),
  eqcurve2: field("Mixer", "Channel EQ, deck 2", "select", RESTART, "You can change it in Menu > FX and EQ > EQ and knobs.", {
    values: ["", "stock", "djm600", "wide", "precise", "sub", "custom"], labels: { "": "As deck 1", ...EQ_LABELS },
  }),
  eq_from: field("Mixer", "Custom EQ: based on", "select", RESTART, "The style that sets the widths of the bands.", {
    values: ["stock", "wide", "precise", "sub"], labels: EQ_LABELS,
  }),
  eq_low: field("Mixer", "Custom EQ: LOW up to (Hz)", "integer", RESTART, "60-400 Hz. The nearest step is used.", { min: 60, max: 400 }),
  eq_mid: field("Mixer", "Custom EQ: MID centre (Hz)", "integer", RESTART, "400-2500 Hz. The nearest step is used.", { min: 400, max: 2500 }),
  eq_high: field("Mixer", "Custom EQ: HIGH from (Hz)", "integer", RESTART, "1500-6000 Hz. The nearest step is used.", { min: 1500, max: 6000 }),
  fxeq: onOff("Mixer", "Mic EQ knobs: FX EQ", RESTART, "With MIC off, the MIC EQ knobs change the sound of the effects."),
  fxeq_low_hz: field("Mixer", "FX EQ low shelf (Hz)", "integer", RESTART,
    "40-2000 Hz. Must be below the high shelf.", { min: 40, max: 2000 }),
  fxeq_high_hz: field("Mixer", "FX EQ high shelf (Hz)", "integer", RESTART,
    "500-16000 Hz. Must be above the low shelf.", { min: 500, max: 16000 }),

  menu: onOff("Browser", "Menu", RESTART, "MENU opens it. With Screen buttons on STOCK: SHIFT + MENU, or hold INFO for half a second. The power-on picture needs it too."),
  menu_alpha: field("Browser", "See-through", "integer", ON_OPEN, "0-255 (255 is solid).", { min: 0, max: 255 }),
  screen_off: field("Browser", "Screen saver", "select", LIVE, "A picture, then a black screen, when nobody touches the player and nothing plays. Any touch brings the screen back.", {
    values: ["stock", "never", "1 min", "2 min", "5 min", "10 min", "20 min", "30 min", "1 hour", "2 hours", "5 hours", "12 hours"],
    labels: { stock: "Stock screen saver, which only dims", never: "Never: the screen stays on", "1 min": "1 minute", "2 min": "2 minutes", "5 min": "5 minutes", "10 min": "10 minutes", "20 min": "20 minutes", "30 min": "30 minutes" },
  }),
  saver_time: field("Browser", "Saver time", "select", LIVE, "With Screen saver on a time: the picture is shown, or the screen dimmed, for so long before it goes black.", {
    values: ["off", "1 min", "2 min", "5 min", "10 min", "20 min", "30 min", "1 hour", "2 hours", "5 hours", "12 hours", "always"],
    labels: { off: "None: black at once", "1 min": "1 minute", "2 min": "2 minutes", "5 min": "5 minutes", "10 min": "10 minutes", "20 min": "20 minutes", "30 min": "30 minutes", always: "Always: never black" },
  }),
  saver_picture: field("Browser", "Saver picture", "select", LIVE, "None only dims what is on the screen. Aurora is calm. The others move to a demo song that is not heard. Auto changes automatically.", {
    values: ["none", "auto", "aurora", "lasers", "party", "pulsar", "kaleido", "tunnel", "terrain", "swarm", "ring", "wormhole", "vortex", "prism", "nebula", "ripple", "hyper", "hive", "julia", "crystal"], labels: { none: "None: only dimmed", julia: "Fractal" },
  }),
  saver_light: field("Browser", "Saver brightness", "select", LIVE, "How bright the screen is meanwhile, never brighter than its own Brightness.", {
    values: ["1", "2", "3", "4", "5", "same"], labels: { 1: "1 (dark)", 5: "5 (bright)", same: "Unchanged" },
  }),
  custom_sleep: field("Browser", "ExtendRR sleep", "select", LIVE, "With the screen saver, or later: all lights go out but REC / WAKE UP. The mods stay loaded.", {
    values: ["off", "at once", "1 min", "2 min", "5 min", "10 min", "20 min", "30 min"], labels: { off: "Off: the lights stay on", "at once": "At once, with the screen saver" },
  }),
  stock_power_off: field("Browser", "Stock power off", "select", LIVE, "BLOCK prevents stock power-down while ExtendRR is loaded. ALLOW can lose the mods at power-down.", {
    values: ["block", "allow"], labels: { block: "Block (default)", allow: "Allow: power-down removes ExtendRR" },
  }),
  splash: field("Browser", "Splash", "select", RESTART, "The picture shown when ExtendRR has loaded. Any button ends it. Needs the menu.", {
    values: ["explode", "transform", "page turn", "load", "simple", "instant"], labels: { explode: "Explode", transform: "Transform", "page turn": "Page turn", load: "Load", simple: "Simple", instant: "Instant" },
  }),
  splash_length: field("Browser", "Splash length", "select", RESTART, "The length of the full-screen picture.", {
    values: ["short", "normal", "long"], labels: { short: "Short (3 s)", normal: "Normal (4 s)", long: "Long (5 s)" },
  }),
  splash_playing: field("Browser", "Splash in a set", "select", RESTART, "It does not affect the sound.", {
    values: ["full", "simple", "none"], labels: { full: "The same picture", simple: "The small card", none: "None" },
  }),
  splash_shift: onOff("Browser", "Splash with both SHIFT", LIVE, "A short picture when both SHIFT buttons switch all mods on again. Off: a small box says so."),
  browse: onOff("Browser", "Read USB library", RESTART, "Off: no ExtendRR song list, song info, Radio or Screenshot. It never writes to your rekordbox library."),
  browser: field("Browser", "Song list", "select", CONDITIONAL, "ExtendRR needs Read USB library (browse = on).", {
    values: ["stock", "mods"], labels: { stock: "Stock", mods: "ExtendRR" },
  }),
  list_middle: field("Browser", "Middle column", "select", LIVE, "The column after the title in the ExtendRR song list. Best matches and This session keep their own columns.", {
    values: ["artist", "album", "label", "genre", "comment"], labels: { artist: "Artist", album: "Album", label: "Label", genre: "Genre", comment: "Comment" },
  }),
  list_last: field("Browser", "Last column", "select", LIVE, "The column after the key in the ExtendRR song list. A song without the value has an empty cell.", {
    values: ["time", "rating", "year", "plays", "date added", "color"], labels: { time: "Time", rating: "Rating", year: "Year", plays: "Plays", "date added": "Date added", color: "Color" },
  }),

  test_profile: field("Tests", "Test mode", "select", RESTART, "Which tests there are on the player. You find them in Menu > Advanced > Tests. No test starts automatically.", {
    values: ["standard", "support", "developer"], labels: { standard: "Standard: the quick tests", support: "Support: also the long tests", developer: "Developer: every test, and the logs are on" },
  }),
  log_usb: onOff("Diagnostics", "Log to USB", LIVE, "Saves the log on the stick every 5 seconds. A new file for each start, and after 1 MB."),
  cpu_log: onOff("Diagnostics", "CPU log", LIVE, "Leave off unless collecting a bug report."),
  debug: onOff("Diagnostics", "Debug log", LIVE, "Leave off unless collecting a bug report."),
  stemprobe: onOff("Diagnostics", "Stems probe (research only)", RESTART, "Research capture. Conflicts with stems = on."),
  browse_fb0: field("Diagnostics", "Screenshot fb0 override", "text", LIVE,
    "For the test bench only. Leave blank so screenshots use /dev/fb0.", { productionRisk: true }),
});

export const SETTING_ORDER = Object.freeze(Object.keys(SETTINGS_SCHEMA));

/**
 * What ExtendRR does when a key is missing from ExtendRR.txt: the value of
 * source/config/defaults.txt, or, for a key that is not in that list, what the
 * code does (path relative to source/src/).
 */
export const FIRMWARE_DEFAULTS = Object.freeze({
  rrfx: "on",
  rrfx_select: "",         // loader/autoexec.in.sh:144 (empty: no request)
  fxtime: "on",
  beatx: "on",
  colorfx: "stock",
  colorfx_bank2: "filterecho dubecho, pitchplus pitch, noiseplus noise, gatecomp filter",
  colorfx_bank3: "space dubecho, crush pitch, sweep noise, jet filter",
  colorfx_bank4: "tremolo dubecho, zip pitch, classicsweep noise, vowel filter",
  parameter: "on",
  slip: "on",
  slipkeep: "on",          // mods/slip/slip.c:390 xrr_cfg_on("slipkeep", 1)
  wave: "on",
  wave_look: "rekordbox",
  wave_overview: "on",     // mods/wave/wave.c:578 xrr_cfg_on("wave_overview", 1)
  screen: "on",
  playhead: "left",
  jump: "on",
  stems: "on",
  flac: "on",
  keys: "exported",        // mods/keys/keys.c:519 (def_on 1), value "exported" at keys.c:493
  mixer: "on",
  eqcurve: "stock",
  eqcurve2: "",            // mods/mixer/mixer.c:453 (missing: as deck 1)
  eq_from: "stock",
  eq_low: "250",
  eq_mid: "1000",
  eq_high: "2200",
  fxeq: "on",
  fxeq_low_hz: "250",      // mods/fxeq/fxeq.c:301
  fxeq_high_hz: "2500",    // mods/fxeq/fxeq.c:302
  menu: "on",
  menu_alpha: "235",
  screen_off: "10 min",
  saver_time: "1 hour",
  saver_picture: "aurora",
  saver_light: "2",
  custom_sleep: "at once",
  stock_power_off: "block",
  splash: "explode",
  splash_length: "long",
  splash_playing: "full",
  splash_shift: "on",
  browse: "on",
  browser: "mods",
  list_middle: "artist",
  list_last: "time",
  test_profile: "standard",
  log_usb: "off",          // mods/menu/logusb.c xrr_cfg_on("log_usb", 0)
  cpu_log: "off",          // core/xrr_cpu.c:251 xrr_cfg_on("cpu_log", 0)
  debug: "off",            // core/xrr_core.c:317 xrr_cfg_on("debug", 0)
  stemprobe: "off",        // mods/stems/stemprobe.c:426 (def_on 0)
  browse_fb0: "",          // mods/browse/probe.c:94 (blank: /dev/fb0)
});

/** On when the line is missing, and off when a file has a value there that is neither on nor off (xrr_cfg_on: the module's own def_on). */
export const OFF_WHEN_UNCLEAR = Object.freeze(["colorfx", "parameter", "slip", "wave", "screen", "jump", "stems", "flac", "mixer", "fxeq", "browse"]);

/** On with test_profile = developer while the file has no line about them (core/features.c xrr_profile_rows, xrr_profile_on). */
export const DEVELOPER_ON = Object.freeze(["log_usb", "cpu_log", "debug"]);

/** Keys that switch a whole module on or off (core/modules.c). */
export const MODULE_KEYS = Object.freeze([
  "rrfx", "colorfx", "menu", "fxtime", "mixer", "jump", "wave", "screen", "fxeq",
  "parameter", "keys", "beatx", "flac", "browse", "slip", "stemprobe", "stems",
]);

const META = Symbol("extendrr.studio.config.document");
const own = (object, key) => Object.prototype.hasOwnProperty.call(object, key);
const known = (key) => own(SETTINGS_SCHEMA, key);
const text = (value) => String(value == null ? "" : value);
const setOwn = (object, key, value) =>
  Object.defineProperty(object, key, { value, writable: true, enumerable: true, configurable: true });

function issue(list, level, key, code, message) {
  list.push({ level, key: key || null, code, message });
}

/** Parse a Color FX list. An omitted button uses the effect's default slot. */
export function parseColorFxBank(value, { primary = false } = {}) {
  const raw = text(value).trim().toLowerCase();
  const assignments = Object.fromEntries(COLOR_FX_BUTTONS.map((button) => [button, "stock"]));
  const result = { valid: true, value: "stock", assignments, entries: [], error: "" };
  const fail = (error) => Object.assign(result, { valid: false, error });
  if (!raw || raw === "stock") return result;
  if (primary && (raw === "off" || raw === "no")) {
    result.value = "off";
    return result;
  }
  if (primary && (raw === "on" || raw === "yes")) {
    result.value = "crush pitch, sweep noise";
    result.entries = [{ effect: "crush", button: "pitch" }, { effect: "sweep", button: "noise" }];
    Object.assign(result.assignments, { pitch: "crush", noise: "sweep" });
    return result;
  }
  const used = new Set();
  const entries = [];
  for (const part of raw.split(/[;,]/)) {
    if (!part.trim()) continue; // the module ignores repeated or trailing separators
    const words = part.trim().replace(/=/g, " ").split(/\s+/);
    if (words.length > 2 || !EFFECT_SET.has(words[0])) {
      return fail(`Invalid Color FX entry "${part.trim()}". Use "effect button" pairs.`);
    }
    const [effect] = words;
    const button = words[1] || DEFAULT_BUTTON[effect];
    if (!BUTTON_SET.has(button)) return fail(`Unknown Color FX button "${button}" for ${effect}.`);
    if (used.has(button)) return fail(`Color FX button "${button}" is assigned more than once.`);
    used.add(button);
    entries.push({ effect, button });
  }
  if (!entries.length) return fail("A Color FX bank needs effect/button pairs or stock.");
  entries.sort((a, b) => COLOR_FX_BUTTONS.indexOf(a.button) - COLOR_FX_BUTTONS.indexOf(b.button));
  result.entries = entries;
  for (const entry of entries) result.assignments[entry.button] = entry.effect;
  result.value = entries.map((entry) => `${entry.effect} ${entry.button}`).join(", ");
  return result;
}

/**
 * Why a value cannot be written on one "name = value" line, or "". The line
 * ends at a line break and its value at a "#" (autoexec.in.sh:138), so either
 * would turn the rest into something else.
 */
export function valueProblem(value) {
  if (/[\r\n\u2028\u2029]/.test(text(value))) return "A value cannot contain a line break.";
  if (text(value).includes("#")) return "A value cannot contain a #. ExtendRR.txt reads everything after it as a comment.";
  return /[\u0000\uFEFF]/.test(text(value)) ? "A value cannot contain hidden characters." : "";
}

/** A value as the line can hold it. The panel refuses values with a valueProblem; this keeps any other caller from writing one. */
const lineValue = (value) => text(value).replace(/[\u0000\uFEFF]/g, "").replace(/[\r\n\u2028\u2029]+/g, " ").replace(/#.*$/, "").trim();

/** Lowercase and canonicalize a value the way the core will read it. */
function normalizeValue(key, value) {
  const spec = SETTINGS_SCHEMA[key];
  const raw = text(value).trim();
  const lower = raw.toLowerCase();
  if (!spec) return raw;
  if (spec.type === "boolean") {
    if (["on", "yes", "1", "true"].includes(lower)) return "on";
    if (["off", "no", "0", "false"].includes(lower)) return "off";
    return lower;
  }
  if (spec.type === "integer") return /^[0-9]+$/.test(lower) ? String(Number(lower)) : lower;
  if (spec.type === "bank") {
    const parsed = parseColorFxBank(lower, { primary: key === "colorfx" });
    return parsed.valid ? parsed.value : lower.replace(/\s+/g, " ");
  }
  if (key === "playhead" && lower === "center") return "centre";
  if (key === "splash") return ["on", "yes", "1", "true", "professional"].includes(lower) ? "transform" : ["off", "no", "0", "false"].includes(lower) ? "instant" : lower;      // files from before it had three choices
  return lower;
}

/** The value a known key has: written in the state, or the firmware default. */
export function settingValue(state, key) {
  if (own(state, key)) return normalizeValue(key, state[key]);
  return DEVELOPER_ON.includes(key) && settingValue(state, "test_profile") === "developer" ? "on" : FIRMWARE_DEFAULTS[key];
}

/**
 * Values the player will actually use, for every known key. Invalid on/off
 * values fall back to what the code asks xrr_cfg_on (core/xrr_core.c) for.
 * menu_alpha follows mods/menu/menu.c:603-607: digits only, capped at 255,
 * otherwise 235. The result is always safe to hand to the simulator.
 */
export function effectiveConfig(state) {
  const values = {};
  for (const key of SETTING_ORDER) {
    const value = settingValue(state || {}, key);
    const fallback = FIRMWARE_DEFAULTS[key];
    if (key === "menu_alpha") values[key] = /^[0-9]+$/.test(value) ? String(Math.min(255, Number(value))) : fallback;
    else if (SETTINGS_SCHEMA[key].type === "boolean") values[key] = value === "on" || value === "off" ? value : OFF_WHEN_UNCLEAR.includes(key) ? "off" : fallback;
    else values[key] = value;
  }
  return values;
}

/**
 * Parse without throwing on content. Keys are case-insensitive, values are
 * trimmed and lowercased by the real core, and the last duplicate wins.
 * The result holds only keys present in the text. Unknown keys keep their
 * original spelling. Use validateConfig() for content errors.
 */
export function parseConfig(source) {
  const input = text(source);
  const state = {};
  const meta = {
    entries: [],
    parsedValues: Object.create(null),
    issues: [],
    trailingNewline: /\n$/.test(input),
    newline: input.includes("\r\n") ? "\r\n" : "\n",
  };
  Object.defineProperty(state, META, { value: meta, writable: true, configurable: true, enumerable: false });
  const unknownSpelling = new Map();
  const lines = input.split("\n");
  lines.forEach((original, index) => {
    const entry = { original, line: index + 1, assignment: false, effective: false };
    meta.entries.push(entry);
    const content = index === 0 ? original.replace(/^﻿/, "") : original;
    const hash = content.indexOf("#");
    const code = (hash < 0 ? content : content.slice(0, hash)).replace(/\r/g, "");
    const match = /^[ \t]*([A-Za-z0-9_]+)[ \t]*=[ \t]*([^]*)$/.exec(code);
    if (!match) {
      if (code.trim() && code.includes("=")) {
        issue(meta.issues, "warning", null, "UNRECOGNIZED_ASSIGNMENT",
          `Line ${index + 1} is not a name = value line. Studio keeps it unchanged.`);
      }
      return;
    }
    const originalKey = match[1];
    const lowerKey = originalKey.toLowerCase();
    if (!known(lowerKey) && !unknownSpelling.has(lowerKey)) unknownSpelling.set(lowerKey, originalKey);
    const stateKey = known(lowerKey) ? lowerKey : unknownSpelling.get(lowerKey);
    const rawValue = match[2].replace(/[ \t\r]+$/g, "");
    const value = normalizeValue(lowerKey, rawValue).replace(/^rrmod[sx]$/i, "extendrr");      // OLD_NAME: "ours" in the settings of an older stick, as the player reads it (xrr_cfg)
    Object.assign(entry, { assignment: true, key: stateKey, normalizedKey: lowerKey, known: known(lowerKey), rawValue });
    setOwn(state, stateKey, value);
    meta.parsedValues[stateKey] = value;
    if (lowerKey === "rrfx_select" && originalKey !== lowerKey) {
      issue(meta.issues, "warning", lowerKey, "LOADER_KEY_CASE",
        "The loader only reads rrfx_select in lowercase. Write the key in lowercase.");
    }
  });
  // Only the last occurrence of a key (in any case) is effective.
  const last = new Map();
  meta.entries.forEach((entry, index) => { if (entry.assignment) last.set(entry.normalizedKey, index); });
  for (const [key, index] of last) {
    const entry = meta.entries[index];
    entry.effective = true;
    const count = meta.entries.filter((item) => item.assignment && item.normalizedKey === key).length;
    if (count > 1) {
      issue(meta.issues, "warning", entry.key, "DUPLICATE_SETTING",
        `${entry.key} occurs ${count} times; the last one, on line ${entry.line}, is used.`);
    }
  }
  return state;
}

function formatExistingAssignment(entry, value) {
  const original = entry.original.endsWith("\r") ? entry.original.slice(0, -1) : entry.original;
  const hash = original.indexOf("#");
  const comment = hash < 0 ? "" : original.slice(hash);
  const code = hash < 0 ? original : original.slice(0, hash);
  const match = /^(\uFEFF?[ \t]*[A-Za-z0-9_]+[ \t]*=[ \t]*)([^]*?)([ \t]*)$/.exec(code);
  const cr = entry.original.endsWith("\r") ? "\r" : "";
  if (!match) return `${entry.key} = ${value}${comment ? ` ${comment}` : ""}${cr}`;
  return `${match[1]}${value}${match[3] || (comment ? " " : "")}${comment}${cr}`;
}

/**
 * Serialize to text. For a parsed state, unchanged lines (comments, unknown
 * settings, duplicates and order) survive byte for byte and only the
 * effective last duplicate of an edited key is rewritten. Deleting a known
 * key from the state removes its line. Any other key set on the state is
 * appended, even when it equals the firmware default: what the user sets is
 * always written. Blank values are only appended for keys that were present.
 */
export function serializeConfig(state) {
  if (!state || typeof state !== "object" || Array.isArray(state)) {
    throw new TypeError("serializeConfig expects a settings object");
  }
  const meta = state[META];
  const output = [];
  const written = new Set();
  // Parsed lines keep their own "\r"; appended lines copy a CRLF file's style.
  const eol = meta?.newline === "\r\n" ? "\r" : "";
  const emptySource = !meta || (meta.entries.length === 1 && meta.entries[0].original === "");
  let trailingEmpty = false;
  if (meta && !emptySource) {
    for (const entry of meta.entries) {
      if (!entry.assignment || !entry.effective) {
        output.push(entry.original);
        continue;
      }
      const key = entry.key;
      written.add(key);
      if (entry.known && !own(state, key)) continue; // explicit deletion of a known key
      const value = entry.known ? normalizeValue(key, lineValue(state[key])) : own(state, key) ? lineValue(state[key]) : entry.rawValue;
      const unchanged = !own(state, key) || meta.parsedValues[key] === state[key];
      output.push(unchanged ? entry.original : formatExistingAssignment(entry, value));
    }
    // split("\n") leaves a final empty entry for a trailing newline. Keep it
    // last, not as a blank line in front of appended settings.
    trailingEmpty = meta.trailingNewline && output.at(-1) === "";
    if (trailingEmpty) output.pop();
  }
  for (const key of SETTING_ORDER) {
    if (written.has(key) || !own(state, key)) continue;
    const value = normalizeValue(key, lineValue(state[key]));
    if (value !== "") output.push(`${key} = ${value}${eol}`);
  }
  for (const key of Object.keys(state)) {
    if (!known(key.toLowerCase()) && !written.has(key)) output.push(`${key} = ${lineValue(state[key])}${eol}`);
  }
  if (!output.length) return "";
  return output.join("\n") + (trailingEmpty || emptySource ? "\n" : "");
}

const issueText = (item) => (item.key ? `${item.key}: ${item.message}` : item.message);

/** Return { valid, errors, warnings, issues }; errors and warnings are strings. */
export function validateConfig(state) {
  if (!state || typeof state !== "object" || Array.isArray(state)) {
    const issues = [{ level: "error", key: null, code: "INVALID_STATE", message: "Settings must be an object." }];
    return { valid: false, errors: [issues[0].message], warnings: [], issues };
  }
  const issues = [];
  const v = Object.fromEntries(SETTING_ORDER.map((key) => [key, settingValue(state, key)]));
  for (const key of SETTING_ORDER) {
    const spec = SETTINGS_SCHEMA[key];
    const value = v[key];
    if (spec.type === "boolean" && value !== "on" && value !== "off") {
      issue(issues, "error", key, "INVALID_BOOLEAN", `Expected on or off; received "${value}".`);
    } else if (spec.type === "select" && !spec.values.includes(value)) {
      const choices = spec.values.filter(Boolean).join(", ") + (spec.values.includes("") ? ", or blank" : "");
      issue(issues, "error", key, "INVALID_CHOICE", `Expected ${choices}; received "${value}".`);
    } else if (spec.type === "integer" && !/^[0-9]+$/.test(value)) {
      issue(issues, "error", key, "INVALID_INTEGER", `Expected a whole number from ${spec.min} to ${spec.max}; received "${value}".`);
    } else if (spec.type === "integer" && (Number(value) < spec.min || Number(value) > spec.max)) {
      issue(issues, "error", key, "OUT_OF_RANGE", `Expected ${spec.min}-${spec.max}; received "${value}".`);
    } else if (spec.type === "bank") {
      const parsed = parseColorFxBank(value, { primary: key === "colorfx" });
      if (!parsed.valid) issue(issues, "error", key, "INVALID_COLOR_BANK", parsed.error);
    }
  }
  const digits = (value) => /^[0-9]+$/.test(value);
  if (digits(v.fxeq_low_hz) && digits(v.fxeq_high_hz) && Number(v.fxeq_low_hz) >= Number(v.fxeq_high_hz)) {
    issue(issues, "error", "fxeq_low_hz", "FXEQ_FREQUENCY_ORDER",
      `Low shelf (${v.fxeq_low_hz} Hz) must be below high shelf (${v.fxeq_high_hz} Hz).`);
  }
  if (v.stemprobe === "on" && v.stems === "on") {
    issue(issues, "error", "stemprobe", "STEMPROBE_CONFLICT", "stemprobe = on stops stems from starting. Set stemprobe = off.");
    issue(issues, "error", "stems", "STEMPROBE_CONFLICT", "stems = on cannot run while stemprobe = on.");
  }
  if (v.browser === "mods" && v.browse !== "on") {
    issue(issues, "error", "browser", "BROWSER_REQUIRES_BROWSE", "The ExtendRR song list needs Read USB library (browse = on).");
    issue(issues, "error", "browse", "BROWSER_REQUIRES_BROWSE", "The ExtendRR song list (browser = mods) needs it on.");
  }
  if (v.browser === "mods" && v.menu !== "on") {
    issue(issues, "warning", "browser", "BROWSER_REQUIRES_MENU", "The ExtendRR song list also needs menu = on.");
  }
  if (v.browse_fb0 !== "") {
    issue(issues, "warning", "browse_fb0", "PRODUCTION_RISK", "For the test bench only. Leave it blank so screenshots use /dev/fb0.");
  }
  if (v.splash !== "instant" && v.menu !== "on") {
    issue(issues, "warning", "splash", "SPLASH_REQUIRES_MENU", "The power-on picture needs menu = on.");
  }
  if (v.colorfx === "off" && ["colorfx_bank2", "colorfx_bank3", "colorfx_bank4"].some((key) => v[key] !== "stock")) {
    issue(issues, "warning", "colorfx", "COLOR_BANKS_DISABLED", "colorfx = off turns banks 2-4 off too.");
  }
  if (v.rrfx_select && v.rrfx !== "on") {
    issue(issues, "warning", "rrfx_select", "RRFX_SELECTION_DISABLED", "rrfx = off, so the requested Beat FX is not available.");
  }
  if (v.eqcurve === "djm600" && v.mixer !== "on") {
    issue(issues, "warning", "eqcurve", "MIXER_DISABLED", "eqcurve has no effect while mixer = off.");
  }
  if (state[META]) issues.push(...state[META].issues);
  for (const warning of getLoaderReport(serializeConfig(state)).warnings) {
    issue(issues, "warning", null, warning.code, warning.message);
  }
  const errors = issues.filter((item) => item.level === "error").map(issueText);
  const warnings = issues.filter((item) => item.level === "warning").map(issueText);
  return { valid: errors.length === 0, errors, warnings, issues };
}

/**
 * What the loader copies to RAM (loader/autoexec.in.sh:140-142): CR and
 * comments removed, only the allowed characters kept, lines with "=" only, and
 * no more of them than limits.lines. `text` is that exact copy. limits are those
 * of the ExtendRR version the file is for (player-limits.js).
 */
export function getLoaderReport(input, limits = playerLimits()) {
  const source = typeof input === "string" ? input : serializeConfig(input);
  const candidates = [];
  const refused = new RegExp(`[^${limits.characters}]`, "g");
  let removedCharacters = 0;
  for (const original of source.replace(/\r/g, "").split("\n")) {
    const withoutComment = original.replace(/#.*/s, "");
    const line = withoutComment.replace(refused, "");
    removedCharacters += withoutComment.length - line.length;
    if (line.includes("=")) candidates.push(line);
  }
  const lines = candidates.slice(0, limits.lines);
  const droppedLines = candidates.slice(limits.lines);
  const loaderText = lines.length ? `${lines.join("\n")}\n` : "";
  const warnings = [];
  if (droppedLines.length) {
    warnings.push({
      code: "LOADER_LINE_LIMIT",
      message: `The loader copies only the first ${limits.lines} setting lines; ${droppedLines.length} more will be ignored.`,
    });
  }
  if (removedCharacters) {
    warnings.push({
      code: "LOADER_SANITIZED_CHARACTERS",
      message: `The loader removes ${removedCharacters} unsupported character(s). Allowed: ${limits.characters.trim()} and spaces. Tabs are removed.`,
    });
  }
  if (loaderText.length > limits.bytes) {
    warnings.push({
      code: "CORE_CONFIG_BYTE_LIMIT",
      message: `The cleaned settings are ${loaderText.length} bytes, but the core reads only the first ${limits.bytes}. Shorten the file.`,
    });
  }
  return {
    lineCount: lines.length,
    candidateLineCount: candidates.length,
    truncated: droppedLines.length > 0,
    droppedLines,
    removedCharacters,
    text: loaderText,
    warnings,
  };
}

const SWITCH_VALUES = new Set(["on", "off", "yes", "no", "1", "0", "true", "false"]);

/**
 * Reason a settings file must not be written to a stick, or "" when it is fine.
 * An empty file starts nothing. In a version without built-in defaults
 * (player-limits.js) a file that switches no module would leave most mods off. An
 * on/off key Studio does not know may be a newer module, so it counts as one.
 * config-install.js has the full check Install uses.
 */
export function unsafeConfigReason(source, { defaults = false } = {}) {
  const lines = getLoaderReport(text(source)).text.split("\n").filter(Boolean);
  if (!lines.length) return "This settings file has no settings. Studio will not write an empty settings file.";
  if (defaults) return "";
  const switches = lines.some((line) => {
    const [key, value = ""] = line.split("=").map((part) => part.trim().toLowerCase());
    return MODULE_KEYS.includes(key) || (key && !known(key) && SWITCH_VALUES.has(value));
  });
  if (switches) return "";
  return "This settings file does not switch any module on or off (for example rrfx = on), so most features would stay off. "
    + "Start from the release settings in Configure.";
}

/**
 * Settings whose value or presence differs between two states, for review.
 * Each entry: { key, label, before, after, wasWritten, isWritten }.
 */
export function diffConfig(before, after) {
  const changes = [];
  const unknown = new Set([...Object.keys(before), ...Object.keys(after)].filter((key) => !known(key.toLowerCase())));
  for (const key of [...SETTING_ORDER, ...unknown]) {
    const isKnown = known(key);
    const value = (state) => (isKnown ? settingValue(state, key) : own(state, key) ? text(state[key]) : "");
    const entry = {
      key,
      label: isKnown ? SETTINGS_SCHEMA[key].label : key,
      before: value(before),
      after: value(after),
      wasWritten: own(before, key),
      isWritten: own(after, key),
    };
    if (entry.before !== entry.after || entry.wasWritten !== entry.isWritten) changes.push(entry);
  }
  return changes;
}
