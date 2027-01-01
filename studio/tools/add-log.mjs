#!/usr/bin/env node
// add-log.mjs -- ExtendRR: a copy of a player's logs without names, into logs/<player>/ of this repository (logs/README.md).
//   node studio/tools/add-log.mjs <log or folder> [another] ...     writes the cleaned copies, and says what it wrote
//   node studio/tools/add-log.mjs --check                           is everything in logs/ clean? (also tests/add-log.test.js)
// It reads what you name and writes only below logs/. It never writes over a file and sends nothing.
// Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { createAnonymiser } from "../js/diagnostics-anonymise.js";
import * as texts from "../js/diagnostics-texts.js";

export const LOGS = fileURLToPath(new URL("../../logs/", import.meta.url));
export const MOST = 4 << 20, MOST_PLAYER = 24 << 20;                                 // bytes: one file, one player's folder
const NAME = /^[\w.-]+-(?:saved_log|auto_log|log|crash|extendrr_log)(?:-\d+)?(?:-part\d+)?(?:_\d+)?\.txt$/, PLAYER = /^(?:~[0-9a-f]{4}|none)$/;
const KNOWN = /^(?:(?:saved_log|auto_log|log)-\d+(?:-part\d+)?|log|crash|extendrr_log)\.(?:txt|log)$/i;
const short = (text) => text.replace(/(FINGERPRINT player=~)[0-9a-f]{2}([0-9a-f]{4})\b/g, "$1$2");      // test17 wrote six digits: too many to share

/** Files of what was named: [path]. Only the logs of ExtendRR, not what else is on a stick. */
function find(name) {
  const at = fs.lstatSync(name);
  if (at.isDirectory()) return fs.readdirSync(name).sort().filter((f) => !f.startsWith(".")).flatMap((f) => find(path.join(name, f)));
  return at.isFile() && KNOWN.test(path.basename(name)) ? [name] : [];
}

/** All files at once, so that the same name gets the same label: [{ player, name, text }]. */
export function clean(files) {
  const anonymiser = createAnonymiser(texts);
  return files.map(({ name, text }) => {
    const all = anonymiser.text(short(text)), player = /FINGERPRINT player=(~[0-9a-f]{4})\b/.exec(all)?.[1] ?? (/FINGERPRINT player=none\b/.test(all) ? "none" : "");      /* none: that player has no network number */
    const build = /FINGERPRINT player=\S+ build=(v[\w.-]+)/.exec(all)?.[1] ?? /\bv\d+\.\d+\.\d+[a-z]?(?:-test\d+[a-z]?)?\b/.exec(all)?.[0] ?? "v0";
    return { player, name: `${build}-${path.basename(name).toLowerCase().replace(/\.log$/, ".txt")}`, text: all };
  });
}

/** What is wrong in a logs/ folder: [sentence]. A clean copy that is cleaned again stays as it is; a file with names in it does not. */
export function faults(root = LOGS) {
  const bad = [];
  for (const player of fs.readdirSync(root).sort()) {
    const dir = path.join(root, player);
    if (player === "README.md" || player === ".DS_Store") continue;
    if (!PLAYER.test(player) || !fs.lstatSync(dir).isDirectory()) { bad.push(`${player}: only README.md and a folder for each player (~a1b2) belong here`); continue; }
    let sum = 0;
    for (const file of fs.readdirSync(dir).sort()) {
      const full = path.join(dir, file), at = fs.lstatSync(full), where = `${player}/${file}`;
      if (file === ".DS_Store") continue;
      if (!at.isFile() || !NAME.test(file)) { bad.push(`${where}: not a file that add-log.mjs writes`); continue; }
      sum += at.size;
      if (at.size > MOST) { bad.push(`${where}: larger than ${MOST >> 20} MB`); continue; }
      const text = fs.readFileSync(full, "utf8"), [again] = clean([{ name: file, text }]);
      if (again.text !== text) { const n = text.split("\n").findIndex((l, i) => l !== again.text.split("\n")[i]); bad.push(`${where}: line ${n + 1} is not clean. Use add-log.mjs, do not copy a log by hand`); }
      else if (again.player !== player) bad.push(`${where}: this log is of the player ${again.player || "without a code"}`);
    }
    if (sum > MOST_PLAYER) bad.push(`${player}: more than ${MOST_PLAYER >> 20} MB for one player`);
  }
  return bad;
}

function main(names) {
  if (!names.length || names.includes("--help")) { console.log("usage: node studio/tools/add-log.mjs <log or folder> [another] ...   or   --check\nSee logs/README.md"); return names.length ? 0 : 2; }
  if (names[0] === "--check") { const bad = faults(); console.log(bad.join("\n") || "logs/: everything is clean"); return bad.length ? 1 : 0; }
  const missing = names.filter((n) => !fs.existsSync(n)); if (missing.length) { console.error(`There is no ${missing.join(", ")}`); return 2; }
  const files = names.flatMap(find); if (!files.length) { console.error("No log of ExtendRR in there. They are in the folder ExtendRR_LOG on the stick."); return 1; }
  let wrote = 0, old = 0; const room = {};
  for (const { player, name, text } of clean(files.map((f) => ({ name: f, text: fs.readFileSync(f, "utf8") })))) {
    if (!player) { old++; continue; }
    const size = Buffer.byteLength(text), dir = path.join(LOGS, player);
    room[player] ??= MOST_PLAYER - (fs.existsSync(dir) ? fs.readdirSync(dir).reduce((n, f) => n + fs.statSync(path.join(dir, f)).size, 0) : 0);
    if (size > MOST) { console.log(`left out   ${name}: larger than ${MOST >> 20} MB`); continue; }
    fs.mkdirSync(path.join(LOGS, player), { recursive: true });
    for (let n = 1; ; n++) {
      const to = path.join(LOGS, player, n > 1 ? name.replace(/\.txt$/, `_${n}.txt`) : name);
      if (fs.existsSync(to)) { if (fs.readFileSync(to, "utf8") !== text) continue; console.log(`there      logs/${player}/${path.basename(to)}`); break; }
      if (size > room[player]) { console.log(`left out   ${name}: ${player} has ${MOST_PLAYER >> 20} MB of logs already`); break; }
      room[player] -= size; fs.writeFileSync(to, text, { flag: "wx" }); console.log(`written    logs/${player}/${path.basename(to)}`); wrote++; break;
    }
  }
  if (old) console.log(`${old} left out: they do not say which player they are from. The logs of ExtendRR 0.9.2 and later do.`);
  console.log(`${wrote} written. Read them, then open a pull request. Your GitHub name will be on it.`);
  return 0;
}
if (process.argv[1] && fs.realpathSync(process.argv[1]) === fileURLToPath(import.meta.url)) process.exitCode = main(process.argv.slice(2));
