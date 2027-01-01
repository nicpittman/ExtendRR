/*
 * ExtendRR Studio, the story of a log: the part of the report that tells what happened, for sending to others. No names: songs, lists
 * and files of the stick are taken out, and lines without words are only counted. Pure.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { since } from "../diagnostics-words.js";
import { figures, lookHere, verdict } from "./look.js";
import { describe } from "./words.js";

const MOST = 12, FROM_THE_STICK = /\b(?:BRW|BROWSE|LOAD|SAMPLES|CLIP|INSTANT_SAMPLE|COVER|SETLIST|STEM|PHRASES|LYRICS|RADIO|UPNEXT|AUTOMIX|TELEMETRY_SONG)/;
/** «Name» in a sentence -> "a song" */
export const nameless = (text) => String(text ?? "").replace(/«[^»]*»(?: by «[^»]*»)?/g, "a song");

/** One raw line without the words that came from the stick. */
export function withoutNames(line) {
  const text = line.replace(/^\s*\d+\s+tid=-?\d+\s+/, ""); let clean = line;
  for (const name of describe(text).names ?? []) if (name) clean = clean.split(name).join("[name]");
  if (FROM_THE_STICK.test(text)) clean = clean.replace(/'.*'/, "'[name]'").replace(/".*"/, '"[name]"');
  return clean.replace(/(?:\/[^/'"\r\n]+)*\/Contents\/[^'"\r\n]*/g, "[a song's file]");
}

/** Markdown lines. */
export function storyReport(run) {
  const lines = ["## What happened", "", verdict(run).text, ""], here = lookHere(run);
  for (const f of figures(run)) lines.push(`- ${f.name}: ${f.value}${f.text ? ` (${f.text})` : ""}`);
  lines.push("", "### Worth a look", "");
  if (!here.length) lines.push("Nothing.");
  for (const x of here) {
    lines.push(`- ${since(x.t)} ${nameless(x.title)}${x.plain ? "" : `: ${nameless(x.why)}`}`);
    for (const e of x.before ?? []) if (e.kind !== "raw") lines.push(`  - ${since(e.t)} ${nameless(e.text)}`);
  }
  if (run.tests.length) lines.push("", "### Tests", "");
  for (const c of run.tests) {
    lines.push(`- ${since(c.from)} ${c.title}: ${c.result || "no result"}`);
    for (const r of c.rows.slice(0, MOST)) lines.push(`  - ${[r.what, r.word, r.text].filter(Boolean).join(": ")}`);
  }
  lines.push("", `${run.lines} lines, ${run.unknown} not explained yet.`, "");
  return lines;
}
