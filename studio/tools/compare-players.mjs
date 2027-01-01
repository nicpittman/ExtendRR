#!/usr/bin/env node
// compare-players.mjs -- ExtendRR: the measured numbers of several XDJ-RR side by side.
//   node studio/tools/compare-players.mjs <log or folder> [another player's log or folder] ...
// Each argument is one player: a log, or a folder with its logs (ExtendRR_LOG). Nothing is sent anywhere or written.
// Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
import { existsSync, readFileSync, readdirSync, statSync } from "node:fs";
import { basename, join } from "node:path";
import { benchCompare, benchTable } from "../js/bench-compare.js";
const names = process.argv.slice(2);
if (!names.length) { console.error("usage: node studio/tools/compare-players.mjs <log or folder of a player> [another] ..."); process.exit(2); }
const missing = names.filter((n) => !existsSync(n));      // a shell without a match hands over "logs/*/" itself: no player has a folder there yet
if (missing.length) { console.error(`There is no ${missing.join(", ")}. Name a log, or a folder with the logs of one player. logs/README.md says how to add one.`); process.exit(2); }
const files = (p) => statSync(p).isDirectory() ? readdirSync(p).sort().flatMap((f) => f.startsWith(".") ? [] : files(join(p, f))) : /\.(txt|log)$/i.test(p) ? [p] : [];
const players = names.map((n) => ({ name: basename(n).slice(0, 16), text: files(n).map((f) => readFileSync(f, "latin1")).join("\n") }));
console.log(benchTable(benchCompare(players)));
