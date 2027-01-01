/*
 * ExtendRR Studio, the story of a log: what one wants to know first. One sentence and a few figures, at most five places worth a
 * look with why and what to do, and two runs side by side. A good evening must come out as good: what the player's own tests do
 * on purpose (a full core) is never a warning here, and what was not measured is said to be not measured. Pure.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { since } from "../diagnostics-words.js";
import { moduleRefused } from "../diagnostics-parse.js";

const plural = (n, one, many = `${one}s`) => `${n.toLocaleString("en")} ${n === 1 ? one : many}`;
export const lasted = (ms) => { const m = Math.round(ms / 60000); return ms < 90000 ? plural(Math.round(ms / 1000), "second") : m < 100 ? plural(m, "minute") : `${Math.floor(m / 60)} h ${m % 60} min`; };
/** From here on a core has no room for a burst; so little memory ends in trouble; so slow is a stick that songs may stall on. */
const FULL = 92, SCARCE_MB = 40, SLOW_LOAD_MS = 12000, SLOW_RATE = 4, SLOW_WAIT_MS = 1000, BEFORE_MS = 10000;
const RANK = { error: 3, warning: 2, note: 1 };
const where = (s) => (!s ? "" : s.what === "stock" ? "on the stock screen" : s.what === "arcade" ? `in the arcade${s.name === "RR Arcade" ? "" : ` (${s.name})`}` : s.what === "menu" ? "in the menu" : `in ${s.name}${s.detail ? ` ${s.detail}` : ""}`);

/** The screen in front at a moment. */
export const screenAt = (run, t) => { let a = 0, b = run.screens.length - 1; while (a < b) { const m = (a + b + 1) >> 1; if (run.screens[m].from <= t) a = m; else b = m - 1; } return run.screens[a] ?? null; };
/** The last thing of a sorted list that began at or before t, or null. */
export const lastAt = (list, t, key = "t") => { let a = -1, b = list.length - 1; while (a < b) { const m = (a + b + 1) >> 1; if (list[m][key] <= t) a = m; else b = m - 1; } return a < 0 ? null : list[a]; };
/** Parts of ExtendRR that take only idle time never keep the player from anything: they do not count as busy. */
const real = (run, c, core) => Math.max(0, (core ? c.b : c.a) - c.workers.reduce((sum, w) => sum + (w.core === core && run.idle.has(w.tag) ? w.p : 0), 0));
const top = (run, c) => Math.max(real(run, c, 0), real(run, c, 1));
/** Full for a reason nobody asked for: the tests fill the processor on purpose, and the first half minute reads everything. */
const quietTime = (run, c) => !c.test && c.from > run.began + 30000;

/** [{ id, name, value, text, level, t, filter }]: the figures on top, each with a place to go to. */
export function figures(run) {
  const list = [], add = (id, name, value, text, more = {}) => list.push({ id, name, value, text, level: "good", ...more });
  add("ran", "Ran", lasted(run.to), run.began > 1000 ? `ExtendRR from ${since(run.began)} on` : "", { level: "plain", t: 0, number: run.to });
  const measured = run.sound.reduce((s, x) => s + x.s, 0), near = run.sound.reduce((s, x) => s + (x.near ?? 0), 0), bad = run.events.find((e) => e.level === "error" && /dropped out|output had stopped/.test(e.text)) ?? null;
  add("sound", "Sound", run.gaps ? plural(run.gaps, "gap") : measured ? "No gap" : "Not measured", run.gaps ? "you may have heard it" : measured ? `in the ${lasted(measured * 1000)} it was measured${near ? `, ${plural(near, "block")} close` : ""}` : "the log has no line about it", { level: run.gaps ? "error" : measured ? "good" : "plain", t: bad?.t ?? run.sound[0]?.t, number: run.gaps });
  const falls = run.falls.filter((f) => !f.caught), held = run.falls.length - falls.length;
  if (run.falls.length) add("crash", "Crashes", String(run.falls.length), falls.length ? `at ${since(falls[0].t)}` : "only an ExtendRR screen, the player continued", { level: falls.length ? "error" : "warning", t: (falls[0] ?? run.falls[0]).t, number: run.falls.length, held });
  else add("crash", "Crashes", "None", "", { number: 0 });
  const refused = run.modules.filter(moduleRefused), on = run.modules.filter((m) => !moduleRefused(m) && !["OFF", "LEFT OUT"].includes(m.state));
  if (run.modules.length) add("mods", "Mods", String(on.length), refused.length ? `${refused.length} refused` : "none refused", { level: refused.length ? "error" : "good", t: run.began, filter: "start", number: on.length });
  const cpu = run.cpu.filter((c) => quietTime(run, c));
  if (cpu.length) { const c = cpu.reduce((a, b) => (top(run, b) > top(run, a) ? b : a)), n = Math.round(top(run, c)), full = fullest(run); add("cpu", "Busiest", `${n} %`, `core ${real(run, c, 0) >= real(run, c, 1) ? 1 : 2} at ${since(c.from)}`, { level: full ? "warning" : "good", t: c.from, number: n }); }
  if (run.memory.length) { const m = run.memory.reduce((a, b) => (b.left < a.left ? b : a)); add("memory", "Memory", `${m.left} MB`, `free at the lowest point, ${since(m.t)}`, { level: m.left < SCARCE_MB ? "warning" : "good", t: m.t, number: m.left }); }
  const songs = run.songs[1].length + run.songs[2].length, warnings = run.events.filter((e) => e.level === "warning" && e.kind === "messages");
  add("songs", "Songs", String(songs), "loaded", { level: "plain", filter: "songs", number: songs });
  add("keys", "Buttons and knobs", run.hands.length.toLocaleString("en"), "", { level: "plain", filter: "keys", number: run.hands.length });
  add("warnings", "Warnings", warnings.length ? String(warnings.length) : "None", "", { level: warnings.length ? "warning" : "good", filter: "messages", t: warnings[0]?.t, number: warnings.length });
  return list;
}

/** The longest stretch with a full core, or null: { from, to, core, most, by }. */
function fullest(run) {
  let best = null, now = null;
  for (const c of run.cpu) {
    if (!quietTime(run, c) || top(run, c) < FULL) { now = null; continue; }
    if (!now) now = { from: c.from, to: c.t, most: c, n: 0 }; now.to = c.t; now.n++; if (top(run, c) > top(run, now.most)) now.most = c;
    if (!best || now.to - now.from >= best.to - best.from) best = now;
  }
  if (!best || (best.to - best.from < 15000 && top(run, best.most) < 97)) return null;
  const c = best.most, core = real(run, c, 0) >= real(run, c, 1) ? 0 : 1, by = c.workers.filter((w) => (w.core === null || w.core === core) && !run.idle.has(w.tag)).sort((a, b) => b.p - a.p).slice(0, 2);
  return { ...best, core: core + 1, by };
}

/** What happened in the 10 s before a moment, newest last. */
export const before = (run, t, ms = BEFORE_MS) => run.events.filter((e) => e.t <= t && Math.max(e.t, e.to) >= t - ms && e.rank < 3 && !e.fall).slice(-6);

/** At most five places: [{ level, title, why, todo, t, event }]. */
export function lookHere(run) {
  const list = [], add = (level, title, why, todo, t, event = null, more = {}) => list.push({ level, title, why, todo, t, event, ...more });
  for (const f of run.falls) add(f.caught ? "warning" : "error", `${f.title} at ${since(f.t)}`, `It was ${where(f.where)}. ${f.event.text.replace(/^[^.]*\. /, "")}`.trim(), f.caught ? "To use this screen again, switch the player off and on. Please send the report below." : "Please send the report below, with crash.txt from the folder ExtendRR_LOG.", f.t, f.event, { before: before(run, f.t) });
  if (run.gaps) { const e = run.events.find((x) => /dropped out/.test(x.text)); add("error", plural(run.gaps, "gap") + " in the sound", "The next block of sound was late, so you may have heard a gap.", "Check the processor load just before the gap. Switch off the busy feature and try again.", e?.t ?? run.sound.find((s) => s.gaps)?.t ?? run.from, e ?? null); }
  const refused = run.modules.filter(moduleRefused);
  if (refused.length) { const e = run.events.find((x) => x.level === "error" && /did not start/.test(x.text)); add("error", `${refused.map((m) => m.name).slice(0, 3).join(", ")} did not start`, "It found something unexpected on the player and did not start. That feature is stock.", "Usually the firmware is wrong or a second mod is loaded. Switch the player off and on and insert the stick again. If the problem remains, send the report.", e?.t ?? run.began, e ?? null); }
  const full = fullest(run);
  if (full) add("warning", `Core ${full.core} was full for ${Math.round((full.to - full.from) / 1000)} s`, `${Math.round(top(run, full.most))} % busy${full.by.length ? `, mostly ${full.by.map((w) => `${w.name} (${w.p} %)`).join(" and ")}` : ""}.`, full.core === 1 ? "Core 1 draws the stock screen, which then moves less smoothly. The sound uses core 2." : "The sound and Master Tempo use core 2. If this happens often, switch off the features that were on at that time.", full.from);
  const least = run.memory.reduce((a, b) => (!a || b.left < a.left ? b : a), null);
  if (least && least.left < SCARCE_MB) add("warning", `Only ${least.left} MB of memory left`, "With less memory the player can stop.", "Leave out features that you do not use (leave_out in ExtendRR.txt). Stems and Color FX banks need the most memory.", least.t);
  const slow = run.sticks.filter((s) => s.load > SLOW_LOAD_MS || (s.rate && s.rate < SLOW_RATE) || s.slow > SLOW_WAIT_MS);
  if (slow.length) { const s = slow.reduce((a, b) => ((b.load ?? b.slow ?? 0) > (a.load ?? a.slow ?? 0) ? b : a)); add("warning", "A slow stick", s.load ? `A song on deck ${s.deck} needed ${Math.round(s.load / 1000)} s to load.` : s.rate && s.rate < SLOW_RATE ? `It read only ${s.rate} MB per second.` : `One read took ${s.slow} ms.`, "Try another stick, or use the other slot. An almost full stick is slower.", s.t); }
  const seen = new Set(), told = run.events.filter((e) => e.kind === "messages" && !e.fall && (e.level === "error" || e.level === "warning") && !/did not start: it found|dropped out/.test(e.text) && !seen.has(e.text) && seen.add(e.text));
  for (const e of told) { const text = e.text.replace(/\.$/, ""), [, title, rest] = /^(.*?\w)[:.] (.*)$/.exec(text) ?? [null, text, ""]; add(e.level, title, rest ? `${rest}.` : "", "", e.t, e, { plain: !rest }); }
  for (const c of run.tests) if (c.level === "warning" || c.level === "error") add("note", `${c.title}: check the result`, c.result || c.rows.find((r) => r.level)?.text || "", "The test entry at that time shows all results.", c.to, null, { card: c });
  return list.sort((a, b) => RANK[b.level] - RANK[a.level]).slice(0, 5);
}

/** The first sentence: { level, text } */
export function verdict(run) {
  const f = Object.fromEntries(figures(run).map((x) => [x.id, x])), falls = run.falls.filter((x) => !x.caught), parts = [`Ran ${lasted(run.to)}.`];
  if (f.sound.level !== "plain") parts.push(run.gaps ? `Sound: ${plural(run.gaps, "gap")}.` : "Sound: no gap in the measured time.");
  const all = falls.length ? falls : run.falls; if (all.length) parts.push(`${falls.length ? (all.length === 1 ? "One crash" : `${all.length} crashes`) : all.length === 1 ? "One ExtendRR screen stopped" : `${all.length} ExtendRR screens stopped`} at ${since(all[0].t)} ${where(all[0].where)}.`); else parts.push("No crash.");
  if (f.mods) parts.push(`${f.mods.value} modules loaded, ${f.mods.text}.`);
  if (!run.opened) parts.push("The start is not in this log."); if (run.short) parts.push("The log was full, so later entries are missing.");
  const here = lookHere(run), level = here.some((x) => x.level === "error") ? "error" : here.some((x) => x.level === "warning") ? "warning" : "good";
  return { level, text: parts.join(" ") };
}

/** Two runs in figures: [{ name, a, b, better: "a" | "b" | "" }]. */
export function compare(a, b) {
  const x = figures(a), y = new Map(figures(b).map((f) => [f.id, f])), less = new Set(["sound", "crash", "cpu", "warnings"]), more = new Set(["memory"]);
  return x.filter((f) => y.has(f.id)).map((f) => { const g = y.get(f.id), d = f.number - g.number; return { name: f.name, a: f, b: g, better: !d || f.level === "plain" || g.level === "plain" ? "" : less.has(f.id) ? (d < 0 ? "a" : "b") : more.has(f.id) ? (d > 0 ? "a" : "b") : "" }; });
}
