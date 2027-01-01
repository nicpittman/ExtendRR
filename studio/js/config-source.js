/*
 * ExtendRR Studio: settings and modules the ExtendRR C source reads, found by
 * reading the source files this site is served with. It lets Configure offer a
 * module that is not in ExtendRR.txt yet, such as an experimental one. Loaded in
 * the background after Configure has started; without it nothing is missing but
 * those rows. Parsing is pure. Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { SOURCE_URL, fetchText } from "./repo-files.js";

const MODULE = /const xrr_module xrr_mod_(\w+)\s*=\s*\{([^}]*)\}/g;
const field = (body, name, positional) => {
  const named = new RegExp(`\\.${name}\\s*=\\s*([^,]+)`).exec(body)?.[1];
  const value = named ?? (body.trimStart().startsWith(".") ? undefined : positional.exec(body)?.[1]);
  return value?.replace(/^"|"$/g, "").trim();
};
const SWITCH = /xrr_cfg_on\(\s*"(\w+)"\s*,\s*([01])\s*\)/g;
const NUMBER = /\bnum\(\s*"(\w+)"\s*,\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*\)/g;   // key, default, lowest, highest (fxeq.c)
const TEXT = /xrr_cfg\(\s*"(\w+)"/g;
const COMPARED = /\bstrcmp\(\s*\w+\s*,\s*"(\w+)"\s*\)/g;

/** The library's own C files, from build.sh's SRCS list or its generated include. */
export function sourceFiles(buildScript) {
  return [...String(buildScript ?? "").matchAll(/^SRCS="([^"]+)"/gm)]
    .flatMap((match) => match[1].split(/\s+/))
    .filter((file) => /^src\/[\w./-]+\.c$/.test(file) && !file.includes("..") && file !== "$SRCS");
}

/** A comment without the development build IDs in it, such as "(d35)". */
const tidy = (comment) => comment.replace(/\s*\([^)]*\bd\d+\w*[^)]*\)/g, "").replace(/\s+/g, " ").trim();

/**
 * Map(key -> { key, module, type, fallback, min, max, values, comment, file })
 * from C texts (Map or object of file name -> text). type is "boolean",
 * "integer" or "text"; fallback is the value an absent line has, or null;
 * readAsText is set when the code also reads the value itself, not just on/off.
 */
export function parseSource(files) {
  const found = new Map();
  const all = [...(files instanceof Map ? files : Object.entries(files))];
  const purpose = new Map(all.flatMap(([, code]) => [...code.matchAll(/extern const xrr_module xrr_mod_(\w+);\s*\/\*\s*(?:[\w/]+:\s*)?(.*?)\s*\*\//g)]
    .map((match) => [match[1], tidy(match[2])])));
  const add = (key, facts) => found.set(key, { key, module: false, type: "text", fallback: null, values: [], comment: "", ...found.get(key), ...facts });
  for (const [file, code] of all) {
    for (const [, id, body] of code.matchAll(MODULE)) {
      const key = field(body, "name", /^\s*"(\w+)"/);
      const on = field(body, "def_on", /^\s*"\w+"\s*,\s*([01])\b/) ?? "0";
      if (key && on !== undefined) add(key, { module: true, type: "boolean", fallback: on === "1" ? "on" : "off", comment: purpose.get(id) ?? "", file });
    }
  }
  for (const [file, code] of all) {
    for (const line of code.split("\n")) {
      const comment = tidy(/\/\*\s*(.*?)\s*\*\/\s*$/.exec(line)?.[1] ?? "");
      const facts = (key) => ({ file: found.get(key)?.file ?? file, comment: found.get(key)?.comment || comment });
      for (const [, key, on] of line.matchAll(SWITCH)) if (!found.get(key)?.module) add(key, { type: "boolean", fallback: on === "1" ? "on" : "off", ...facts(key) });
      for (const [, key, fallback, min, max] of line.matchAll(NUMBER)) add(key, { type: "integer", fallback, min: Number(min), max: Number(max), ...facts(key) });
      for (const [, key] of line.matchAll(TEXT)) {
        const values = [...line.matchAll(COMPARED)].map((match) => match[1]);
        add(key, { readAsText: true, values: [...new Set([...(found.get(key)?.values ?? []), ...values])], ...facts(key) });
      }
    }
  }
  return found;
}

/** The generated module/source index, when this checkout has one. */
export function parseModuleIndex(text) {
  const data = typeof text === "string" ? JSON.parse(text) : text;
  if (data?.version !== 1 || !Array.isArray(data.modules) || !Array.isArray(data.sources)) throw new Error("not an ExtendRR module index");
  return data;
}

/** Fetch and parse the C source. Resolves to an empty Map when it is not served with the site. */
export async function loadSourceSettings(fetchImpl) {
  const options = fetchImpl ? { fetchImpl } : {};
  try {
    const buildText = await fetchText(new URL("build.sh", SOURCE_URL), options).catch(() => "");
    const indexText = await fetchText(new URL("src/core/modules.json", SOURCE_URL), options).catch(() => null);
    if (indexText) {
      const index = parseModuleIndex(indexText);
      const found = new Map(index.modules.map((module) => [module.key, { key: module.key, module: true, type: "boolean", fallback: module.default ? "on" : "off", values: [], comment: module.description, file: "src/core/modules.json" }]));
      const files = [...new Set([...index.sources, ...sourceFiles(buildText)])];
      const texts = await Promise.all(files.map((file) => fetchText(new URL(file, SOURCE_URL), options).then((text) => [file, text], () => [file, ""])));
      for (const [key, entry] of parseSource(new Map(texts))) if (!found.has(key)) found.set(key, entry);
      return found;
    }
    const files = sourceFiles(buildText);
    const texts = await Promise.all(files.map((file) => fetchText(new URL(file, SOURCE_URL), options).then((text) => [file, text], () => [file, ""])));
    return parseSource(new Map(texts));
  } catch {
    return new Map();
  }
}
