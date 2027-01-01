#!/usr/bin/env node
/*
 * ExtendRR Studio: writes js/diagnostics-texts.js, the texts the mods and the loader write into a log, from their source. "Anonymise
 * logs" keeps a line only as far as it is one of these texts (js/diagnostics-anonymise.js). Run it before a release: node tools/log-texts.mjs.
 * With an old list nothing goes wrong: a line it does not know loses its words and keeps its numbers.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { hash } from "../js/diagnostics-anonymise.js";

const SOURCE = fileURLToPath(new URL("../../source/src/", import.meta.url));
const OUT = fileURLToPath(new URL("../js/diagnostics-texts.js", import.meta.url));
const STRING = '"(?:[^"\\\\\\n]|\\\\.)*"';
const ESCAPES = { n: "\n", t: "\t", r: "\r", "\\": "\\", '"': '"', "'": "'" };

function plain(literal) {                                   // a C string as the bytes it means, read as UTF-8
  const text = literal.replace(/\\(?:x([0-9a-fA-F]{1,2})|([0-7]{1,3})|(.))/g, (all, hex, octal, one) => hex || octal ? `\u0000${Number.parseInt(hex ?? octal, hex ? 16 : 8)}\u0000` : ESCAPES[one] ?? "");
  const bytes = text.split("\u0000").flatMap((part, i) => i % 2 ? [Number(part) & 255] : [...new TextEncoder().encode(part)]);
  return new TextDecoder().decode(Uint8Array.from(bytes));
}
const files = (dir) => fs.readdirSync(dir, { withFileTypes: true }).flatMap((e) => e.isDirectory() ? files(path.join(dir, e.name)) : /\.[ch]$/.test(e.name) ? [path.join(dir, e.name)] : []);

export function logTexts() {
  const formats = new Set(["RRMODS=%s BUILD=%s", "RRMODX=%s BUILD=%s",      // OLD_NAME: the first line of older logs
    "VJ_PACE draws %s picture (%s, busy %d %%)", "SETTING %s"]), words = new Set();      // up to test16; the loader writes these lines with sed, not with log "..."
  const add = (format) => { for (const line of format.split("\n")) if (/^(?:[A-Za-z_]{2}|%s[ :=]+[^%]*[a-z(])/.test(line)) formats.add(line); };       // "%s: %d" would fit any line
  for (const file of files(SOURCE)) {
    const code = fs.readFileSync(file, "utf8").replace(/\/\*[\s\S]*?\*\//g, " ").replace(/^\s*#\s*include.*$/gm, "");
    for (const [found] of code.matchAll(new RegExp(`(?:${STRING}\\s*)+`, "g"))) {
      const text = plain([...found.matchAll(new RegExp(STRING, "g"))].map(([s]) => s.slice(1, -1)).join(""));
      if (!text.includes("%") && text.trim()) words.add(text.trim());
      if (/^[A-Z][A-Z0-9_]{2,}[ :=].*%/.test(text)) add(text);                 // a line that is put together first and logged later
    }
    // xrr_log("..." NAME "...", what goes in): a name between two pieces is a piece nobody knows here
    for (const [, call] of code.matchAll(new RegExp(`\\b(?:(?:xrr_log|logmsg|printf)\\s*\\(|say\\(&?s,)\\s*((?:${STRING}|[A-Za-z_]\\w*|\\s)+)[,)]`, "g"))) {
      if (!call.startsWith('"')) continue;
      add([...call.matchAll(new RegExp(`${STRING}|[A-Za-z_]\\w*`, "g"))].map(([s]) => s.startsWith('"') ? plain(s.slice(1, -1)) : "%s").join(""));
    }
  }
  const loader = fs.readFileSync(path.join(SOURCE, "loader/autoexec.in.sh"), "utf8").replace(/^\s*#.*$/gm, "");
  for (const [, text] of loader.matchAll(/\blog "((?:[^"\\]|\\.)*)"/g)) add(text.replaceAll("%", "%%").replace(/\$\((?:[^()]|\([^()]*\))*\)|\$\{[^}]*\}|\$\w+|\$\?|@\w+@/g, "%s").replace(/\\(.)/g, "$1"));
  for (const [word] of (loader + ["rbp_inject.c", "inject_call.h"].map((name) => fs.readFileSync(path.join(SOURCE, "loader", name), "utf8")).join("")).matchAll(/(?<![A-Za-z0-9])[A-Z][A-Z0-9]*(?:_[A-Z0-9]+)+(?![a-z])/g)) words.add(word);
  for (const [, word] of loader.matchAll(/\b(?:finish|refuse|RESULT=)\s*([A-Z][A-Z0-9_]*)/g)) words.add(word);
  const settings = fs.readFileSync(path.join(SOURCE, "../config/defaults.txt"), "utf8");
  for (const [, key] of settings.matchAll(/^#? *([a-z][a-z0-9_]*) *=/gm)) words.add(key);               // the name of a setting, never what somebody set
  return { formats: [...formats].sort(), words: [...new Set([...words].map(hash))].sort((a, b) => a - b) };
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  const { formats, words } = logTexts(), bytes = Buffer.from(Uint32Array.from(words).buffer).toString("base64");
  // a quote inside a text is written as a number: a text with from '%s' is no import (tests/site.test.js reads this file too)
  fs.writeFileSync(OUT, `/* Written by tools/log-texts.mjs from the source of the mods and the loader. Do not edit.\n * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */\n`
    + `/** Every text that goes into a log, as printf has it. */\nexport const FORMATS = ${JSON.stringify(formats).replaceAll('","', '",\n"').replaceAll('\\"', "\\u0022").replaceAll("'", "\\u0027")};\n`
    + `/** A number (hash) for each word and sentence the program itself has: 32 bits each, little end first, base64. */\nexport const WORDS = "${bytes}";\n`);
  console.log(`${formats.length} texts, ${words.length} words, ${fs.statSync(OUT).size} bytes`);
}
