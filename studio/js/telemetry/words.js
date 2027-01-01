/*
 * ExtendRR Studio, Telemetry: the page's words and numbers as text. No page here, so that every sentence can be tested.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { PHRASES, keyName } from "./session-file.js";
import { MEASURES, TREND, songName } from "./numbers.js";

const two = (n) => String(n).padStart(2, "0");
export const plural = (n, one, many = `${one}s`) => `${n.toLocaleString("en")} ${n === 1 ? one : many}`;
/** a place in a song: 4:39 */
export const place = (ms) => { const s = Math.max(0, Math.floor(ms / 1000)); return `${Math.floor(s / 60)}:${two(s % 60)}`; };
/** a time in the session: 1:44, with seconds 0:42:50 */
export const clock = (ms, seconds = false) => { const s = Math.max(0, Math.floor(ms / 1000)), m = Math.floor(s / 60); return `${Math.floor(m / 60)}:${two(m % 60)}${seconds ? `:${two(s % 60)}` : ""}`; };
/** how long something took, for a sentence: 40 minutes, 1 hour 10 minutes, 35 seconds */
export const lasted = (ms) => { const s = Math.round(ms / 1000), m = Math.round(s / 60), hours = Math.floor(m / 60); return s < 90 ? plural(s, "second") : m < 60 ? plural(m, "minute") : `${plural(hours, "hour")}${m % 60 ? ` ${plural(m % 60, "minute")}` : ""}`; };
export const signed = (v, digits = 0) => { const t = Math.abs(v).toFixed(digits); return `${Number(t) === 0 ? "" : v > 0 ? "+" : "-"}${t}`; };
/** a name in at most so many letters */
export const short = (name, n) => (name.length > n ? `${name.slice(0, n - 1).trimEnd()}…` : name);
const lower = (kind) => (PHRASES[kind] === "Full" ? "full part" : PHRASES[kind].toLowerCase());
const phrases = (side) => (!side.phraseFrom ? "" : side.phraseFrom === side.phraseTo || !side.phraseTo ? `in its ${lower(side.phraseFrom)}` : `${lower(side.phraseFrom)} into the ${lower(side.phraseTo)}`);
const range = (side) => (side.from === null || side.to === null ? "not known" : `${place(side.from)} to ${place(side.to)}`);
const beatsText = (n) => plural(Math.max(1, Math.round(n)), "beat");

export function keyText(step) {
  if (!step) return "";
  if (step.steps === 0) return "same";
  if (step.relative) return "relative";
  return step.steps > 2 ? "far" : plural(step.steps, "step");
}
const HOW = { cut: "cut", next: "one after another" };
/** For the table: one change as text. */
export const row = (m) => ({
  length: m.kind !== "mix" ? HOW[m.kind] : m.beats === null ? plural(Math.round(m.ms / 1000), "second") : beatsText(m.beats),
  bass: m.kind !== "mix" || !m.bass ? "" : m.bass.swapped ? beatsText(m.bass.took) : "none",
  tempo: m.tempo ? `${signed(m.tempo.percent, 1)} %` : "", key: keyText(m.key),
  apart: m.kind !== "mix" ? "" : m.apart.loose ? "not matched" : m.apart.typical === null ? "" : `${Math.round(m.apart.typical)} ms`, by: m.kind !== "mix" ? "" : m.sync.by === "hand" ? "by hand" : "SYNC",
});

/** the tempo both ran at, where it is not simply the old song's own */
const close = (a, b) => Math.abs(a - b) < 0.05;
const played = (m) => (!m.heard || (close(m.heard.before, m.tempo.before) && (close(m.heard.percent, 0) || close(m.heard.after, m.tempo.after))) ? "" : close(m.heard.percent, 0) ? `, both at ${m.heard.before.toFixed(1)}` : `, heard ${m.heard.before.toFixed(1)} to ${m.heard.after.toFixed(1)}`);

/** How SYNC ran in a mix, for the small line below it. */
export function syncText(m) {
  const x = m.sync, decks = x.decks.length ? `deck ${x.decks.join(" and ")}` : "", beat = m.beats && x.off !== null ? ` at beat ${Math.round(((x.off - m.at) / m.ms) * m.beats)}` : "";
  if (x.by === "hand") return "SYNC was never on";
  if (x.before !== null) return `${decks}, off ${x.before < 1000 ? "just" : plural(Math.round(x.before / 1000), "second")} before the mix`;
  return `${decks}, ${x.share > 0.985 ? "all the way" : `for ${Math.max(1, Math.round(x.share * 100))} % of it`}${x.off !== null ? `, off${beat}` : ""}`;
}
/** The list beside a mix: [{ song (its name, when the row is about one), name, value, note }]. */
export function facts(m, songs) {
  const old = songs.get(m.from.song), fresh = songs.get(m.to.song), rows = [], add = (name, value, note = "", song) => rows.push({ song, name, value, note });
  const seconds = plural(Math.round(m.ms / 1000), "second"), part = m.unfinished ? ", not finished when the session was saved" : m.begun ? ", started before the recording" : "";
  if (m.kind === "mix") {
    add("Length", m.beats === null ? seconds : beatsText(m.beats), (m.beats === null ? "no beat grid" : seconds) + part);
    add("left", range(m.from), phrases(m.from), songName(old, m.from.song));
    add("came in", range(m.to), phrases(m.to), songName(fresh, m.to.song));
    const b = m.bass;
    if (!b) add("Bass swap", "not known");
    else if (!b.swapped) add("Bass swap", "none", b.togetherBeats >= 1 ? `both basses for ${beatsText(b.togetherBeats)}` : "by the faders");
    else add("Bass swap", `beat ${Math.max(0, Math.round(b.beat))}`, `took ${beatsText(b.took)}${b.silentBeats >= 2 ? `, without bass for ${Math.round(b.silentBeats)}` : ""}`);
  } else {
    add("Length", HOW[m.kind], m.silentMs >= 500 ? `${(m.silentMs / 1000).toFixed(1)} seconds of silence` : "");
    add("left", m.from.from === null ? "not known" : `at ${place(m.from.from)}`, m.from.phraseFrom ? `in its ${lower(m.from.phraseFrom)}` : "", songName(old, m.from.song));
    add("came in", m.to.from === null ? "not known" : `at ${place(m.to.from)}`, m.to.phraseFrom ? `in its ${lower(m.to.phraseFrom)}` : "", songName(fresh, m.to.song));
  }
  add("Tempo", m.tempo ? `${signed(m.tempo.percent, 1)} %` : "not known", m.tempo ? `${m.tempo.before.toFixed(1)} to ${m.tempo.after.toFixed(1)}${played(m)}` : "a song without a beat grid");
  const k = m.key, way = !k ? "" : k.steps === 0 ? "the same key" : k.relative ? "its relative key" : k.steps === 1 ? `one step ${k.up ? "up" : "down"}` : `${k.steps} steps apart`;
  add("Key", k ? `${keyName(old.key)} to ${keyName(fresh.key)}` : "not known", k ? way : "a song without a key");
  if (m.kind === "mix") {
    if (m.apart.loose) add("Beats apart", "not matched", `the tempos were ${m.apart.loose.toFixed(1)} % apart, so the beats drifted apart`);
    else add("Beats apart", m.apart.typical === null ? "not known" : `${Math.round(m.apart.typical)} ms`, m.apart.typical === null ? "not enough data: no beat grid, a loop or SLIP" : `${Math.round(m.apart.most)} ms at most`);
    const n = m.corrections.length, by = [...new Set(m.corrections.flatMap((c) => c.by))];
    add("Corrected", n ? plural(n, "time") : "never", n ? `by ${by.join(" and ")}` : "");
    add("Matched", m.sync.by === "hand" ? "by hand" : "with SYNC", syncText(m));
    if (m.off !== null) add("Phrases", m.off === 0 ? "aligned" : beatsText(m.off), m.off === 0 ? "" : m.off === 16 ? "off: half a phrase" : "off");
  }
  return rows;
}

export function countText(r) {
  const n = r.changes.length, of = (kind) => r.changes.filter((c) => c.kind === kind).length, cuts = of("cut"), next = of("next"), tested = r.changes.filter((c) => c.during).length, extra = [];
  const kinds = [plural(of("mix"), "mix", "mixes"), cuts ? plural(cuts, "cut") : "", next ? `${next} without overlap` : ""].filter(Boolean);
  if (tested) extra.push(`${plural(tested, "transition")} during a test or practice`);
  if (r.visits) extra.push(`${plural(r.visits, "time")} a song was audible for a short time while the other song continued`);
  if (r.doubles) extra.push(plural(r.doubles, "double"));
  return `${plural(n, "transition")}: ${kinds.length > 1 ? `${kinds.slice(0, -1).join(", ")} and ${kinds.at(-1)}` : kinds[0]}.${cuts + next ? " Only a mix has a length, a bass swap and a timing." : ""}${extra.length ? ` Not counted: ${extra.join(", ")}.` : ""}`;
}

const FEW = 5;                             // fewer than this: no middle value
export function lengthText(l) {
  const left = [];
  if (l.cuts) left.push(plural(l.cuts, "cut")); if (l.next) left.push(`${plural(l.next, "song")} without overlap`); if (l.tested) left.push(`${plural(l.tested, "transition")} during a test or practice`); if (l.cutOff) left.push(`${plural(l.cutOff, "mix", "mixes")} not completely recorded`);
  if (l.missing > l.cutOff) left.push(`${plural(l.missing - l.cutOff, "mix", "mixes")} without a beat grid`);
  const text = l.n < FEW ? `${plural(l.n, "mix", "mixes")}: too few for a median.` : `${plural(l.n, "mix", "mixes")}. Median ${Math.round(l.middle)} beats, half of them between ${Math.round(l.low)} and ${Math.round(l.high)}.`;
  return `${text}${left.length ? ` ${left.join(", ")} left out.` : ""}`;
}
const others = (n, one, many) => (n ? ` ${n === 1 ? one : many.replace("N", n)}` : "");
export const placesText = (p) => `${plural(p.n, "mix", "mixes")}.${others(p.missing, "The old song of the other one has no phrases.", "The old songs of the other N have no phrases.")}`;
export const keysText = (k) => `${plural(k.n, "mix", "mixes")}.${others(k.missing, "The other one has a song without a key.", "The other N have a song without a key.")}`;

const ABOUT = {
  apart: "Milliseconds between the beats while both songs are audible, in mixes without SYNC.", synced: "The same for mixes with SYNC, which aligns the beats automatically.", length: "Number of beats in which both songs are audible.",
  bass: "Beats from the first to the last move of LOW, in mixes with a bass swap.", tempo: "Difference between the original tempos of the songs in per cent.", key: "Steps on the key wheel. 0 is the same key.",
};
export const DIGITS = { apart: 0, synced: 0, length: 0, bass: 1, tempo: 1, key: 1 };
/** -> { about, change }: what the dots are, and the one sentence that says whether anything changes. */
export function trendText(measure, over) {
  const about = `${ABOUT[measure]} Dot: median of the session. Bar: the middle half.`, t = over.trend, unit = MEASURES[measure].unit, d = DIGITS[measure];
  if (!t) return { about, change: `Too few sessions to show a trend: ${over.enough || "none"} with at least ${TREND.mixes} such mixes, ${TREND.sessions} are needed.` };
  const where = `somewhere between ${signed(t.low, d)} and ${signed(t.high, d)} ${unit}`;
  return { about, change: t.clear ? `Clear change from first to last session: ${where}.` : `No clear change from first to last session: ${where}.` };
}

const MONTHS = ["January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"];
const day = (iso) => { const m = /^(\d{4})-(\d\d)-(\d\d)$/.exec(iso ?? ""); return m && MONTHS[m[2] - 1] ? { d: Number(m[3]), m: Number(m[2]) - 1 } : null; };
export const longDate = (iso) => { const x = day(iso); return x ? `${x.d} ${MONTHS[x.m]}` : "no date"; };
export const shortDate = (iso) => { const x = day(iso); return x ? `${x.d} ${MONTHS[x.m].slice(0, 3)}` : ""; };
/** October to December; one month alone; nothing without dates */
export function monthsText(isos) {
  const known = isos.filter((x) => day(x)).sort(); if (!known.length) return "no dates";
  const a = day(known[0]), b = day(known.at(-1));
  const years = [known[0], known.at(-1)].map((x) => x.slice(0, 4)), year = (i) => (years[0] === years[1] ? "" : ` ${years[i]}`);
  return a.m === b.m && !year(0) ? MONTHS[a.m] : `${MONTHS[a.m]}${year(0)} to ${MONTHS[b.m]}${year(1)}`;
}
