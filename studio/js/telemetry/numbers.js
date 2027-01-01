/*
 * ExtendRR Studio, Telemetry: numbers over many sessions. Every one comes with how many mixes it rests on, and what was
 * left out and why. Middle values and the middle half, not averages: a few very long mixes would pull an average away.
 * There is no score. No page here.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { PHRASES } from "./session-file.js";

export const TREND = { sessions: 6, mixes: 5, pairs: 3 };        // a change needs so many sessions with so many mixes each; a pair so many sessions

/** Value below which a share q of the sorted values lies, between two of them in proportion. */
export function quantile(sorted, q) {
  if (!sorted.length) return null;
  const at = (sorted.length - 1) * q, i = Math.floor(at);
  return i + 1 < sorted.length ? sorted[i] + (sorted[i + 1] - sorted[i]) * (at - i) : sorted[i];
}
/** values (null = not known) -> { n, missing, middle, low, high }: low to high is the middle half. */
export function spread(values) {
  const known = values.filter((v) => v !== null && Number.isFinite(v)).sort((a, b) => a - b);
  return { n: known.length, missing: values.length - known.length, middle: quantile(known, 0.5), low: quantile(known, 0.25), high: quantile(known, 0.75) };
}

/** What can be followed over time: one number for each mix, or null. */
export const MEASURES = {
  apart: { name: "Beats apart by hand", unit: "ms", of: (m) => (m.sync?.by === "SYNC" ? null : m.apart.typical) },
  synced: { name: "With SYNC", unit: "ms", of: (m) => (m.sync?.by === "SYNC" ? m.apart.typical : null) },
  length: { name: "Length", unit: "beats", of: (m) => (m.begun || m.unfinished ? null : m.beats) },
  bass: { name: "Bass swap", unit: "beats", of: (m) => (m.bass?.swapped ? m.bass.took : null) },
  tempo: { name: "Tempo step", unit: "%", of: (m) => (m.tempo ? Math.abs(m.tempo.percent) : null) },
  key: { name: "Key step", unit: "steps", of: (m) => m.key?.steps ?? null },
};

/* Two-sided 95 % of Student's t, for 4 to 30 sessions less two; from there on 1.96 and a little. */
const T95 = [2.776, 2.571, 2.447, 2.365, 2.306, 2.262, 2.228, 2.201, 2.179, 2.16, 2.145, 2.131, 2.12, 2.11, 2.101, 2.093, 2.086, 2.08, 2.074, 2.069, 2.064, 2.06, 2.056, 2.052, 2.048];
const t95 = (free) => T95[free - 4] ?? 1.96 + 2.5 / free;

/**
 * Does it change from session to session? A straight line through the sessions' middle values; every session counts once,
 * because the mixes of one evening are not independent of each other. low to high: where the change from the first to the
 * last session lies with 95 % (if the sessions scatter about the line evenly). clear: 0 is not in it.
 * middles: one number for each session with enough mixes, in order. null = too few sessions to say anything.
 */
export function trend(middles) {
  const n = middles.length;
  if (n < TREND.sessions) return null;
  const mx = (n - 1) / 2, my = middles.reduce((a, b) => a + b, 0) / n;
  let xx = 0, xy = 0;
  middles.forEach((y, x) => { xx += (x - mx) ** 2; xy += (x - mx) * (y - my); });
  const slope = xy / xx, rest = middles.reduce((a, y, x) => a + (y - my - slope * (x - mx)) ** 2, 0);
  const off = t95(n - 2) * Math.sqrt(rest / (n - 2) / xx), all = n - 1;
  return { change: slope * all, low: (slope - off) * all, high: (slope + off) * all, clear: slope - off > 0 || slope + off < 0, sessions: n };
}

/* `during`: it was in a test of the mod (from-log.js), so it says nothing about how somebody mixes. */
const all = (sessions, kind) => sessions.flatMap((s) => s.changes.filter((c) => c.kind === kind && !c.during));
export const mixesOf = (sessions) => all(sessions, "mix");
const count = (items, keyOf) => { const m = new Map(); for (const x of items) { const k = keyOf(x); m.set(k, (m.get(k) ?? 0) + 1); } return m; };

export function overTime(sessions, measure) {
  const points = sessions.map((s) => ({ session: s, ...spread(mixesOf([s]).map(MEASURES[measure].of)) })), enough = points.filter((p) => p.n >= TREND.mixes);
  return { points, trend: trend(enough.map((p) => p.middle)), enough: enough.length };
}

/** Bars of 8 beats around 8, 16, 24 ...; the last one takes everything from its lower edge on. */
export function lengths(sessions, bars = 18) {
  const mixes = mixesOf(sessions), values = mixes.map(MEASURES.length.of), whole = spread(values), out = Array.from({ length: bars }, (_, i) => ({ beats: i * 8, n: 0 }));
  for (const v of values) if (v !== null) out[Math.min(bars - 1, Math.round(v / 8))].n++;
  return { ...whole, bars: out, longest: Math.max(0, ...values.filter((v) => v !== null)), cuts: all(sessions, "cut").length, next: all(sessions, "next").length, tested: sessions.reduce((n, s) => n + s.changes.filter((c) => c.during).length, 0),
    cutOff: mixes.filter((m) => m.begun || m.unfinished).length };
}
/** In which phrase of the old song the new one comes in. */
export function places(sessions) {
  const mixes = mixesOf(sessions), known = mixes.filter((m) => !m.begun && m.from.phraseFrom), by = count(known, (m) => m.from.phraseFrom);
  return { n: known.length, missing: mixes.length - known.length, rows: [...by].map(([kind, n]) => ({ name: PHRASES[kind], n })).sort((a, b) => b.n - a.n || a.name.localeCompare(b.name)) };
}
export function keySteps(sessions) {
  const mixes = mixesOf(sessions), known = mixes.filter((m) => m.key), by = count(known, (m) => Math.min(3, m.key.steps));
  return { n: known.length, missing: mixes.length - known.length, rows: ["Same key", "One step or relative", "Two steps", "Further"].map((name, i) => ({ name, n: by.get(i) ?? 0 })) };
}

export const songName = (song, number) => song?.title || song?.file || `Song ${number}`;
/* The same song on another stick has another number: its names say that it is the same. */
export const identity = (song) => (song ? JSON.stringify(song.title ? [song.title, song.artist] : [song.file]).toLowerCase() : null);
/** Pairs mixed in at least 3 sessions, in this order of the two songs. */
export function pairs(sessions) {
  const found = new Map();
  for (const s of sessions) for (const m of mixesOf([s])) {
    const a = s.session.songs.get(m.from.song), b = s.session.songs.get(m.to.song);
    if (!a || !b) continue;
    const key = `${identity(a)} ${identity(b)}`, p = found.get(key) ?? { from: songName(a), to: songName(b), sessions: new Set(), beats: [], apart: [] };
    p.sessions.add(s.id); p.beats.push(MEASURES.length.of(m)); p.apart.push(m.apart.typical); found.set(key, p);
  }
  return [...found.values()].filter((p) => p.sessions.size >= TREND.pairs).map((p) => ({ from: p.from, to: p.to, sessions: p.sessions.size, length: spread(p.beats), apart: spread(p.apart) }))
    .sort((a, b) => b.sessions - a.sessions || a.from.localeCompare(b.from));
}

/** The same session saved twice has one id: the one that has more counts. -> { sessions, dropped } */
export function unique(sessions) {
  const by = new Map();
  for (const s of sessions) { const have = by.get(s.id); if (!have || s.line.end > have.line.end || (s.line.end === have.line.end && s.session.n > have.session.n)) by.set(s.id, s); }
  return { sessions: sessions.filter((s) => by.get(s.id) === s), dropped: sessions.length - by.size };
}
