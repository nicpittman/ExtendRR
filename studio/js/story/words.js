/*
 * ExtendRR Studio, the story of a log: one line -> what it says in words. The first word of a line chooses its rules, so a log of a
 * million lines is read in seconds. Lines no rule knows are shown as they stand; a new part of ExtendRR needs nothing here to be
 * seen, and one line in a words-*.js to be nicely said. Pure.
 *
 * describe(text) -> { kind, rank, text, level, group, names, go, uses, known }
 *   kind    start songs keys screens settings effects messages machine tests technical raw
 *   rank    1 belongs in the story, 2 close up, 3 only on demand (measurements, inner work)
 *   level   note, warning or error when it wants a look
 *   group   lines of the same group that follow each other are one thing ("read 4 waveforms")
 *   names   words that came from the music on the stick, to be taken out of a report
 *   go      what the time line does with it (story.js)
 *   uses    keys whose press this line is the answer to: they are not told twice
 *   known   "own" words of its own, "common" by the rule that every part follows, "" none: the raw line is shown
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { classifyLine } from "../diagnostics-rules.js";
import { FEATURES } from "./words-features.js";
import { MACHINE } from "./words-machine.js";
import { NEWER } from "./words-newer.js";
import { SCREENS } from "./words-screens.js";

const RULES = new Map(Object.entries({ ...SCREENS, ...MACHINE, ...FEATURES }));
for (const [tag, rules] of Object.entries(NEWER)) RULES.set(tag, [...rules, ...(RULES.get(tag) ?? [])]);
/* what older logs say: the names before December 2026 (OLD_NAME) */
for (const [was, is] of [["rrmods", "extendrr"], ["rrmodx", "extendrr"], ["LIZARD", "INSTANT_SAMPLE"]]) if (RULES.has(is)) RULES.set(was, RULES.get(is));      // OLD_NAME
/** The first word: a tag in capitals, or the core's own "extendrr". Some tags stand before a colon. */
const TAG = /^([A-Za-z][A-Za-z0-9_]*)(?::|\b)\s*/;
const CRASH = /^(?:CRASH signal|HANGS)\b/;

/** What every part writes in the same way (source/AGENTS.md): X_READY, X_REFUSED, X_FAILED, X_STAT, X_SKIPPED. */
const COMMON = [
  [/^([A-Z0-9_]+?)_CPU worker: SCHED_IDLE,/, (part, tag) => ({ kind: "start", rank: 3, text: `${part} runs only in idle time.`, group: "workers", go: { idle: tag.toLowerCase() } })],
  [/^([A-Z0-9_]+?)_CPU worker:/, (part) => ({ kind: "start", rank: 3, text: `${part} runs with normal priority.`, group: "workers" })],
  [/^(OBS_IF_\w+|\w+ @0x)/, () => ({ kind: "technical", rank: 3, text: "Layers of the screen.", group: "obs" })],
  [/^([A-Z0-9_]+?)_(?:REFUSED|FAILED)\b/, (part) => ({ kind: "messages", rank: 1, level: "warning", text: `${part}: it found something unexpected on the player and did not start. That feature is stock.` })],
  [/^([A-Z0-9_]+?)_SKIPPED\b/, (part) => ({ kind: "messages", rank: 1, level: "note", text: `${part}: one step was skipped.` })],
  [/^([A-Z0-9_]+?)_READY\b/, (part) => ({ kind: "start", rank: 3, text: `${part} is ready.` })],
  [/^([A-Z0-9_]+?)_STAT\b/, (part) => ({ kind: "technical", rank: 3, text: `Counts of ${part}.`, group: "stat" })],
];
const PART = { WAVE: "3-band waveform", BROWSE: "ExtendRR song library", STEMS: "Stems", COVER: "Covers", RRFX: "Beat FX", CFX: "Color FX", BFX: "Beat FX", MIX: "Mixer", MIX_FX: "Beat FX channel", MIX_EQ: "Channel EQ", CDJVIEW: "CDJ View", SLIP_CTL: "SLIP and REV", KEYS: "Key names", PARAM: "AUX knob", JUMP: "Beat jumps", MENU: "The menu", BRW: "ExtendRR song list", FXEQ: "FX EQ" };
const partName = (tag) => PART[tag] ?? tag.replace(/_/g, " ").toLowerCase().replace(/^./, (c) => c.toUpperCase());

for (const tag of ["DS_DFB", "DS_LAYER", "LAYER0_W0"]) RULES.set(`OBS_IF_${tag}`, [[/^/, () => ({ kind: "technical", rank: 3, text: "Layers of the screen.", group: "obs" })]]);
const RAW = (text) => ({ kind: "raw", rank: 2, text, known: "" });
const REFUSED = /\bREFUSED\b|\brefused:|\bnot stock\b|\bfailed\b|\bgave up\b/;

export function describe(text) {
  if (CRASH.test(text)) return { kind: "messages", rank: 1, level: "error", text: "", known: "own", go: { fall: true } };
  const tag = TAG.exec(text); if (!tag) return RAW(text);
  const rules = RULES.get(tag[1]);
  if (rules) {
    const rest = text.slice(tag[0].length);
    for (const [pattern, words] of rules) {
      const m = pattern.exec(rest); if (!m) continue;
      const said = words(m); if (!said) break;
      if (!said.level && REFUSED.test(rest) && said.rank === 3) { const why = classifyLine(text); if (why && (why.level === "warning" || why.level === "error")) return { ...said, kind: "messages", rank: 1, level: why.level, text: why.meaning, known: "own" }; }
      said.known = "own"; return said;
    }
  }
  for (const [pattern, words] of COMMON) { const m = pattern.exec(text); if (m) return { ...words(partName(m[1]), m[1]), known: "common" }; }
  if (REFUSED.test(text)) { const why = classifyLine(text); if (why) return { kind: "messages", rank: 1, level: why.level === "error" ? "error" : why.level === "warning" ? "warning" : "note", text: `${partName(tag[1])}: ${why.meaning}`, known: "common" }; }
  return RAW(text);
}
/** Whether the words files have rules for this first word. For the test that counts the source's lines. */
export const hasRules = (tag) => RULES.has(tag);
