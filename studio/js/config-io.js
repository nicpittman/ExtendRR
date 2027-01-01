/*
 * ExtendRR Studio: Configure's file in and out. Loads the release ExtendRR.txt and
 * prepares the two exports (the full file and the loader copy). Pure, so Node
 * tests run them; the panel (config-panel.js) does the downloading.
 */
import { playerLimits } from "./player-limits.js";
import { loaderRefusal } from "./config-install.js";
import { getLoaderReport, serializeConfig, validateConfig } from "./config.js";
import { DEFAULTS_CONFIG_URL, RELEASE_CONFIG_URL, fetchText } from "./repo-files.js";

/** Fetch the release ExtendRR.txt. Throws a plain-language error instead of returning an empty file. */
export async function loadReleaseConfig(fetchImpl, url = RELEASE_CONFIG_URL) {
  const text = await fetchText(url, { name: "the release ExtendRR.txt", fetchImpl, cache: "no-store" });
  if (!getLoaderReport(text).lineCount) throw new Error("The release ExtendRR.txt was empty.");
  return text;
}

/** The list of every setting and its default. A source without that list (before 0.9.2) had all of them in its ExtendRR.txt: release. */
export async function loadDefaults(fetchImpl, release) {
  const text = await fetchText(DEFAULTS_CONFIG_URL, { name: "the list of all settings", fetchImpl, cache: "no-store" }).catch(() => "");
  return getLoaderReport(text).lineCount ? text : release;
}

/**
 * Text to save, or an error message. The full export keeps comments and
 * order; the loader copy is exactly what the player copies to RAM.
 */
export function prepareExport(state, { loaderCopy = false } = {}) {
  if (!state) return { error: "No settings are loaded yet. Import an ExtendRR.txt first." };
  const validation = validateConfig(state);
  if (!validation.valid) return { error: `Fix these settings before exporting: ${validation.errors.join(" ")}` };
  const text = serializeConfig(state);
  const report = getLoaderReport(text);
  if (!report.lineCount) return { error: "These settings are empty. Studio will not export an empty ExtendRR.txt." };
  const refused = loaderRefusal(text);
  if (refused) return { error: refused };
  return loaderCopy
    ? { filename: "ExtendRR-loader.txt", text: report.text, lines: report.lineCount }
    : { filename: "ExtendRR.txt", text, lines: report.lineCount };
}

/** The effective settings read by the core after the loader has filtered the file. */
export function loaderSettings(text) {
  return getLoaderReport(String(text)).text.slice(0, playerLimits().bytes);
}

/** Loader settings with modules switched on or off by name. The file's other lines for them stay out of the way. */
export function withModules(settings, modules = {}) {
  const names = Object.keys(modules);
  if (!names.length) return settings;
  const kept = settings.split("\n").filter((line) => line && !names.includes(line.split("=")[0].trim().toLowerCase()));
  return `${[...kept, ...names.map((name) => `${name} = ${modules[name] ? "on" : "off"}`)].join("\n")}\n`.slice(0, playerLimits().bytes);
}

/**
 * rrfx_select: the Beat FX to start with, as a type 1..8, or 0. names: the C
 * code's effect names by type. The loader takes a number or a name; with
 * anything else it stops before ExtendRR starts (RRFX_SELECT_INVALID).
 */
export function beatFxRequest(settings, names) {
  const value = settings.split("\n").map((line) => /^ *rrfx_select *= *(.*)$/.exec(line)?.[1]).filter((found) => found != null).at(-1)?.replace(/ /g, "").toUpperCase();
  if (!value) return 0;
  const type = /^[1-8]$/.test(value) ? Number(value) : names.findIndex((name, index) => index && name.toUpperCase() === value);
  return Math.max(0, type);
}
