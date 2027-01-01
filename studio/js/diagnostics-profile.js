/*
 * ExtendRR Studio: the performance profile (Tools > Tests > Performance profile) in extendrr_log.txt. The player writes one fact a line:
 * PROFILE_<WHAT> name=value name="a value with blanks" ... (source/src/mods/profile/pf_run.c). The newest run counts. "Find savings"
 * (pf_save.c) writes the same kind of lines and begins with kind=savings: a run of its own. Pure.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { proof } from "./diagnostics-lines.js";

const WORD = /([a-z_0-9]+)=(?:"([^"]*)"|(\S+))/g;
/** "PROFILE_STEP nr=3 name="A B" s=8.0" -> { what: "STEP", nr: 3, name: "A B", s: 8 }, or null. Numbers become numbers, a list stays text. */
export function profileLine(text) {
  const what = /^PROFILE_([A-Z]+) (?=[a-z_0-9]+=)/.exec(text)?.[1];
  if (!what) return null;
  const fact = { what };
  for (const [, name, quoted, plain] of text.matchAll(WORD)) if (name !== "what") fact[name] = quoted ?? (/^-?\d+(\.\d+)?$/.test(plain) ? Number(plain) : plain); else fact.kind = quoted ?? plain;
  return fact;
}

/** The newest profile: { build, how, measured, of, steps: [{ name, busy, mhz, sound, screen }], summary, clock, evidence }, or null. how is null when this log ends before it did. */
export function readProfile(entries) {
  let run = null, ours = true;
  for (const entry of entries) {
    const fact = profileLine(entry.text);
    if (!fact) continue;
    if (fact.what === "BEGIN" && fact.kind === "savings") { ours = false; continue; }
    if (fact.what === "BEGIN") { ours = true; run = { build: fact.build ?? "", how: null, measured: 0, of: 0, steps: [], summary: [], clock: null, madeUp: false, evidence: proof(entry) }; continue; }
    if (!run || !ours) continue;
    const step = run.steps.find(({ nr }) => nr === fact.nr);
    if (fact.what === "STEP") run.steps.push({ nr: fact.nr, name: fact.name ?? "", busy: [fact.busy0 ?? null, fact.busy1 ?? null], mhz: fact.mhz || null, sound: null, screen: null });
    else if (fact.what === "SOUND" && step) step.sound = { meanUs: fact.mean_us, longestUs: fact.longest_us, gapUs: fact.gap_us };
    else if (fact.what === "SCREEN" && step) step.screen = { perSecond: fact.a_second, ms: fact.ms };
    else if (fact.what === "SUMMARY") run.summary.push({ level: fact.look ? "warning" : "good", text: fact.text ?? "" });
    else if (fact.what === "CLOCK" && fact.mhz) run.clock = { mhz: fact.mhz, low: fact.low || null, high: fact.high || null };
    else if (fact.what === "END") Object.assign(run, { how: fact.how ?? "", measured: fact.steps ?? 0, of: fact.of ?? 0 });
  }
  if (run) run.madeUp = run.summary.some(({ text }) => /^Made up: Studio/.test(text));
  return run;
}

const share = (n) => (n === null ? "?" : `${Math.round(n)} %`);
/** As rows for the page and the report: { level, title, text, evidence }. */
export function profileRows(run) {
  if (!run) return [];
  const { evidence } = run;
  const ended = { done: "", stopped: "It was stopped. ", "song ended": "A song ended. ", "no two songs": "It needs two songs that play. ", "sound came late": "It stopped to prevent a gap in the sound. ", "nobody there": "The PLAY screen was not open. " }[run.how];
  const rows = [{
    level: run.how === null ? "note" : run.how === "sound came late" || run.summary.some(({ level }) => level === "warning") ? "warning" : run.how === "done" ? "good" : "note", title: "Performance profile", evidence,
    text: run.how === null ? "It started, but its end is not in this log." : `${ended ?? `${run.how}. `}${run.measured} of ${run.of} screens. ${run.summary.map(({ text }) => text.replace(/[.\s]*$/, ".")).join(" ")}`,
  }];
  if (run.steps.length) {
    rows.push({ level: "note", title: "Profile, screen by screen", evidence, text: run.steps.map(({ name, busy, screen, sound }) => `${name}: core 1 ${share(busy[0])}, core 2 ${share(busy[1])}${screen ? `, ${screen.perSecond} frames per second` : ""}${sound ? `, a block ${sound.meanUs} us` : ""}`).join("; ") });
  }
  return rows;
}

/** The newest "Find savings": { build, how, savings, loads, yardstick, longest, facts, summary, evidence }, or null. how is null when this log ends before it did. */
export function readSavings(entries) {
  let run = null, ours = false;
  for (const entry of entries) {
    const fact = profileLine(entry.text);
    if (!fact) continue;
    if (fact.what === "BEGIN") {
      ours = fact.kind === "savings";
      if (ours) run = { build: fact.build ?? "", how: null, savings: [], loads: [], yardstick: null, longest: [], facts: [], summary: [], madeUp: false, evidence: proof(entry) };
      continue;
    }
    if (!ours) continue;
    if (fact.what === "SAVING") run.savings.push(fact);
    else if (fact.what === "LOAD") run.loads.push(fact);
    else if (fact.what === "GOOD") { const load = run.loads.find(({ nr }) => nr === fact.nr); if (load) load.sound = fact.sound; }
    else if (fact.what === "YARDSTICK") run.yardstick = fact.apart_percent ?? null;
    else if (fact.what === "LONG") run.longest.push(fact);
    else if (fact.what === "FACT") run.facts.push(fact);
    else if (fact.what === "SUMMARY") run.summary.push({ level: fact.look ? "warning" : "good", text: fact.text ?? "" });
    else if (fact.what === "END") run.how = fact.how ?? "";
  }
  if (run) run.madeUp = run.summary.some(({ text }) => /^Made up: Studio/.test(text));
  return run;
}
const proven = (s) => [0, 1].filter((c) => s[`proven${c}`] === 1);
const worth = (s) => (s.how === "not measured" ? -2 : proven(s).length ? proven(s).reduce((sum, c) => sum + s[`gain${c}`], 0) : -1);
/** One saving as text: "9.0 points of core 1, sound as good", "not proven", "not measured". A point is one hundredth of one core. */
export function savingText(s) {
  if (s.how === "not measured") return `Not measured. ${s.why ?? ""}`.trim();
  const cores = proven(s);
  if (!cores.length) return `Not proven. Core 1 ${s.gain0} points, core 2 ${s.gain1} points. Equal quarters differed by ${s.spread0} and ${s.spread1}.`;
  return `${cores.map((c) => `${s[`gain${c}`]} points of core ${c + 1}`).join(", ")}. The sound was ${s.sound}.`;
}
/** As rows for the page and the report, the largest saving first. */
export function savingsRows(run) {
  if (!run) return [];
  const { evidence } = run, rows = [];
  const warns = run.summary.some(({ level }) => level === "warning");
  const texts = run.summary.filter(({ text }) => !run.savings.some(({ name }) => text.startsWith(`${name}: `)));       // the savings have rows of their own
  rows.push({ level: run.how === null ? "note" : run.how === "sound came late" || warns ? "warning" : run.how === "done" ? "good" : "note", title: "Find savings", evidence,
    text: run.how === null ? "It started, but its end is not in this log." : `${run.how === "done" ? "" : run.how === "sound came late" ? "It stopped to prevent a gap in the sound. " : run.how === "no two songs" ? "It needs two songs that play. " : "It was stopped. "}${texts.map(({ text }) => text.replace(/[.\s]*$/, ".")).join(" ")}`.trim() || "Done." });
  for (const s of [...run.savings].sort((a, b) => worth(b) - worth(a))) rows.push({ level: s.sound === "worse" ? "warning" : "note", title: `Saving, ${s.name}`, text: savingText(s), evidence });
  for (const l of run.loads) {
    const head = l.is === 0 || l.why ? `Not measured. ${l.why ?? ""}` : `Core 1 ${l.busy0} %, core 2 ${l.busy1} %. Sound block ${l.mean_us} us, longest ${l.longest_us} of 1,451 us, ${l.late} late. ${l.memory_mb} MB of memory left.`;
    rows.push({ level: l.is === 2 || l.sound === "worse" ? "warning" : "note", title: `Load ${l.nr}, ${l.name}`, text: `${head}${l.is === 2 ? " The sound got tight, so the test took the load away." : l.sound ? ` Compared with the player alone: ${l.sound}.` : ""}`.trim(), evidence });
  }
  if (run.longest.length) rows.push({ level: "note", title: "Longest sound blocks", text: run.longest.slice(0, 3).map((b) => `${b.us} us in ${b.in}: ${b.ran}`).join("; "), evidence });
  return rows;
}
