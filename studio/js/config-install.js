/*
 * ExtendRR Studio: the one check a settings file must pass before Install writes
 * it to a stick. Used when a ZIP is verified, when the install is planned and
 * again right before the first write. Export and preview only warn about the
 * player's limits; here a setting that would not arrive as written stops the
 * install, including unfamiliar keys. Pure.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { playerLimits } from "./player-limits.js";
import { compareVersions, settingsVersion } from "./releases.js";
import {
  SETTINGS_SCHEMA, SETTING_ORDER, getLoaderReport, parseConfig, settingValue, unsafeConfigReason, OFF_WHEN_UNCLEAR,
  validateConfig,
} from "./config.js";

/** Color FX reads each bank into 96 bytes (mods/colorfx/colorfx.c:581). */
const BANK_MAX_CHARS = 95;

/** Unknown keys, lowercase, with the value the file gives them last. */
const unknownValues = (state) => new Map(Object.entries(state)
  .filter(([key]) => !Object.hasOwn(SETTINGS_SCHEMA, key.toLowerCase())).map(([key, value]) => [key.toLowerCase(), value]));

/**
 * Settings the player would not read as the file says: [{ key, reason }].
 * reason is "lines" (past what the loader copies), "bytes" (past the core's read),
 * "characters" (the loader's filter changes the line) or "length".
 */
function lostSettings(source, limits) {
  const full = parseConfig(source);
  const copied = getLoaderReport(String(source), limits).text;                  // what the loader puts in RAM
  const inRam = parseConfig(copied);
  const read = parseConfig(copied.slice(0, limits.bytes));     // what the core reads of it
  const everyLine = parseConfig(String(source).split("\n").map((line) => getLoaderReport(line, limits).text.trimEnd()).join("\n"));
  const lost = [];
  for (const key of SETTING_ORDER) {
    const want = settingValue(full, key);
    // The loader itself reads rrfx_select from its copy, in lowercase only (autoexec.in.sh:144).
    const got = key === "rrfx_select" ? loaderSelection(copied) : settingValue(read, key);
    if (want !== got) {
      const reason = settingValue(everyLine, key) !== want || (key === "rrfx_select" && settingValue(inRam, key) === want) ? "characters"
        : settingValue(inRam, key) !== want ? "lines" : "bytes";
      lost.push({ key, reason });
    } else if (SETTINGS_SCHEMA[key].type === "bank" && bankText(read, copied, key).length > BANK_MAX_CHARS) lost.push({ key, reason: "length" });
  }
  const [wanted, filtered, ram, core] = [full, everyLine, inRam, read].map(unknownValues);
  for (const key of wanted.keys()) {
    const want = wanted.get(key);
    if (filtered.get(key) !== want) lost.push({ key, reason: "characters" });
    else if (ram.get(key) !== want) lost.push({ key, reason: "lines" });
    else if (core.get(key) !== want) lost.push({ key, reason: "bytes" });
  }
  return lost;
}

function loaderSelection(copied) {
  const values = [...copied.matchAll(/^ *rrfx_select *= *(.*)$/gm)].map((match) => match[1].replaceAll(" ", "").toLowerCase());
  return values.at(-1) ?? "";
}

function bankText(state, copied, key) {
  if (!Object.hasOwn(state, key)) return "";
  return [...copied.matchAll(new RegExp(`^ *${key} *= *(.*?) *$`, "gim"))].at(-1)?.[1] ?? "";
}

const REASONS = {
  lines: (limits) => `would be lost. The player copies only the first ${limits.lines} setting lines. Remove lines you do not need.`,
  bytes: (limits) => `would be lost or shortened. The player reads only the first ${limits.bytes} bytes. Shorten the file.`,
  characters: (limits) => `would change, because the player drops some characters in the name or value. Use lowercase names and A-Z, 0-9, _ , ; . ${/-$/.test(limits.characters) ? "- " : ""}and spaces.`,
  length: () => `would be shortened. The player reads ${BANK_MAX_CHARS} characters of one bank. Remove spare spaces.`,
};

/** More than any version reads, for a version that does not say how much it takes. */
const READ_AT_MOST = 1 << 20;
const encoder = new TextEncoder();

/** Too long for this version, by the size alone: known before the file is read. */
export function tooLarge(size, limits = playerLimits()) {
  const most = limits.rawBytes ?? READ_AT_MOST;
  return size > most ? `The settings file has ${size} bytes. ExtendRR does not start if the file is larger than ${most} bytes. Shorten the file.` : "";
}

/**
 * Where the loader stops instead of starting ExtendRR because of the file as a whole, or "": SETTINGS_TOO_LARGE_REFUSED and
 * SETTINGS_EMPTY_REFUSED in loader/autoexec.in.sh. Every way out of Studio asks this one (tests/loader-limits.test.js runs both on the same files).
 */
export function loaderRefusal(source, limits = playerLimits()) {
  const text = String(source ?? "");
  const long = tooLarge(encoder.encode(text).length, limits);
  if (long) return long;
  return /^ *[A-Za-z0-9_]+ *=/m.test(getLoaderReport(text, limits).text) ? ""
    : "The settings file contains no setting, such as rrfx = on. ExtendRR does not start without one.";
}

/**
 * For the review: settings of a newer version than the one that is installed, which has no defaults built in. What the
 * short file leaves to its default would be off there. "" when there is nothing to say.
 */
export function shortFileNote(source, version, limits = playerLimits()) {
  const from = settingsVersion(source);
  if (limits.defaults || !from || compareVersions(from, version) <= 0) return "";
  const written = parseConfig(source), missing = OFF_WHEN_UNCLEAR.filter((key) => !Object.hasOwn(written, key));
  return missing.length ? `In ExtendRR ${version} a feature without a line in the settings file is off. This file has no line for: ${missing.join(", ")}. `
    + "To keep them on, use the settings of that release." : "";
}

/** Why this ExtendRR.txt must not go on a stick, in plain words, or "" when it may. limits: of the ExtendRR version it is for. */
export function installProblem(source, limits = playerLimits()) {
  const refused = tooLarge(encoder.encode(String(source ?? "")).length, limits) || unsafeConfigReason(source, limits) || loaderRefusal(source, limits);
  if (refused) return refused;
  const full = parseConfig(source);
  // The loader removes every space from rrfx_select. Compare its effective
  // value with the literal input, not Studio's normalized enum value.
  const requested = String(source).split("\n").map((line) => /^[ \t]*rrfx_select[ \t]*=[ \t]*(.*)$/.exec(line)?.[1].replace(/[ \t\r]+$/g, "")).filter((value) => value !== undefined).at(-1) ?? "";
  const copied = getLoaderReport(String(source), limits).text;
  const effective = loaderSelection(copied);
  const literal = requested.toLowerCase();
  const withoutSpaces = literal.replaceAll(" ", "");
  if (literal !== effective && withoutSpaces === effective) {
    return "rrfx_select: the loader removes every space, changing its value from \"" + literal + "\" to \"" + effective + "\". Use the exact value the player will read.";
  }
  const cleaned = requested.replace(new RegExp(`[^${limits.characters}]`, "g"), "").replaceAll(" ", "").toLowerCase();
  if (literal !== effective && cleaned === effective) {
    return "rrfx_select: the loader removes unsupported characters, changing its value from \"" + literal + "\" to \"" + effective + "\". Use the exact value the player will read.";
  }
  const { errors } = validateConfig(full);
  if (errors.length) return errors.join(" ");
  const lost = lostSettings(source, limits);
  return Object.keys(REASONS).map((reason) => {
    const keys = lost.filter((item) => item.reason === reason).map((item) => item.key);
    return keys.length ? `${keys.join(", ")}: ${keys.length === 1 ? "this setting" : "these settings"} ${REASONS[reason](limits)}` : "";
  }).filter(Boolean).join(" ");
}
