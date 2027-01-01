/*
 * ExtendRR Studio, Telemetry: what an evening says about the hands: the timing with SYNC and by hand, the best mix and the ones to go over
 * again, phrases, corrections, effects, loops and jumps, the way through the keys. Every number says how many it rests on. There is no score.
 * No page here. Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { AGAIN, goOver } from "./evening.js";
import { spread } from "./numbers.js";
import { above, at } from "./timeline.js";
import { plural } from "./words.js";

const mixesOf = (r) => r.changes.map((m, index) => ({ m, index })).filter(({ m }) => m.kind === "mix" && !m.during);
/** Timing apart for SYNC and by hand: { hand, sync, dots: [{ index, ms, by }], all }; each group { n, middle, low, high }; all: with the mixes that have no timing. */
export function timing(r) {
  const mixes = mixesOf(r), dots = mixes.filter(({ m }) => m.apart.typical !== null).map(({ m, index }) => ({ index, ms: m.apart.typical, by: m.sync.by })), of = (by) => spread(dots.filter((x) => x.by === by).map((x) => x.ms)), count = (by) => mixes.filter(({ m }) => m.sync.by === by).length;
  return { hand: of("hand"), sync: of("SYNC"), dots, all: { hand: count("hand"), sync: count("SYNC") } };
}

export const BEST = { beats: 16, apart: 15, step: 1, swap: 4 };
/** The mix of the evening in which most things came together: { index, why: [words] } or null. At least 16 beats long, and nothing on the list of mixes to go over again. */
export function best(r) {
  const again = new Set(goOver(r).map((x) => x.index)), all = [];
  for (const { m, index } of mixesOf(r)) {
    if (again.has(index) || m.begun || m.unfinished || !(m.beats >= BEST.beats) || m.apart.typical === null) continue;
    const why = [], apart = m.apart.typical;
    if (apart <= BEST.apart) why.push(`beats ${Math.round(apart)} ms apart${m.sync.by === "hand" ? ", by hand" : ""}`);
    if (m.off === 0) why.push("phrases aligned");
    if (m.bass?.swapped && m.bass.took <= BEST.swap && m.bass.togetherBeats < AGAIN.basses) why.push(`bass swapped in ${plural(Math.max(1, Math.round(m.bass.took)), "beat")}`);
    if (m.key && m.key.steps <= BEST.step) why.push(m.key.steps ? "keys one step apart" : "the same key");
    if (why.length) all.push({ index, why, rank: why.length + (m.sync.by === "hand" ? 0.5 : 0) - apart / 100 });
  }
  return all.sort((a, b) => b.rank - a.rank || a.index - b.index)[0] ?? null;
}

/** Phrases: { known, line: mixes in line, half: 16 beats off, other }. */
export function phrases(r) {
  const known = mixesOf(r).map(({ m }) => m.off).filter((x) => x !== null);
  return { known: known.length, all: mixesOf(r).length, line: known.filter((x) => x === 0).length, half: known.filter((x) => x === 16).length, other: known.filter((x) => x !== 0 && x !== 16).length };
}
/** Corrections: how many, by what, and how many of them in the first 16 beats of their mix. */
export function corrections(r) {
  const mixes = mixesOf(r), all = mixes.flatMap(({ m }) => m.corrections.map((c) => ({ c, m }))), early = all.filter(({ c, m }) => m.beats && ((c.from - m.at) / m.ms) * m.beats <= 16).length;
  return { n: all.length, mixes: mixes.length, none: mixes.filter(({ m }) => !m.corrections.length).length, early, jog: all.filter(({ c }) => c.by.includes("jog")).length, tempo: all.filter(({ c }) => c.by.includes("tempo")).length };
}
/** How long the next song had been on its deck: only where something else could be heard until then. */
export const ready = (r) => spread(r.changes.filter((c) => !c.during).map((c) => c.ready));

/** What the hands did, song by song: [{ song, strip, cues: n, search, beatJumps, loops, colour: seconds, colourTimes }], and the Beat FX of the whole player. */
export function hands(r, strips) {
  const beatFx = above(r.line.beatFx, 0.5, r.line.end).filter((x) => x.to - x.from >= 300), songs = [];
  for (const strip of strips) {
    if (!strip.heard.length) continue;
    const k = r.line.decks[strip.deck], a = strip.from, b = strip.to, by = (what) => strip.jumps.filter((j) => j.by === what && j.heard).length, turned = [];
    for (let i = 0; i < k.color.t.length; i++) { const t = k.color.t[i], end = k.color.t[i + 1] ?? b; if (end > a && t < b && Math.abs(k.color.v[i] - 0.5) > 0.04 && at(k.colorFx, t, 0)) { const last = turned.at(-1), from = Math.max(a, t), to = Math.min(b, end); if (last && from - last.to < 1000) last.to = to; else turned.push({ from, to }); } }
    songs.push({ song: strip.song, strip, cues: by("hot cue") + by("CUE") + by("memory cue"), search: by("search"), beatJumps: by("beat jump"), loops: strip.loops.length, colourTimes: turned.length, colour: turned.reduce((n, x) => n + x.to - x.from, 0) / 1000,
      beatFx: beatFx.filter((x) => x.from < b && x.to > a && x.from >= a).length });
  }
  const sum = (key) => songs.reduce((n, x) => n + x[key], 0);
  return { songs, beatFx: { times: beatFx.length, seconds: beatFx.reduce((n, x) => n + x.to - x.from, 0) / 1000 }, colour: { times: sum("colourTimes"), seconds: sum("colour") }, cues: sum("cues"), loops: sum("loops"), beatJumps: sum("beatJumps"), search: sum("search") };
}

/** The keys in the order of the set: [{ key, song, step (to it), t }], and how many steps fit (0 or 1). */
export function keyRoad(r, strips) {
  const list = strips.filter((x) => x.heard.length && x.to - x.from >= 30000).map((x) => ({ song: x.song, nr: x.nr, key: r.line.songs.get(x.song)?.key || 0 })), steps = r.changes.filter((c) => !c.during && c.key).map((c) => c.key.steps);
  return { list, known: steps.length, fit: steps.filter((n) => n <= 1).length };
}
