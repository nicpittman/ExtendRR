/*
 * ExtendRR Studio, Telemetry: songs over many sessions: the ones played most, and the ones whose mixes by hand are further apart than
 * the rest. The same song on another stick has another number, so its names say which one it is. No page here.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { identity, mixesOf, songName, spread } from "./numbers.js";
import { stripsOf } from "./strips.js";

/** trouble: so many mixes by hand with a song, so much further apart than all mixes by hand, and at least so many ms. */
export const HARD = { mixes: 3, times: 1.6, ms: 15 };

const kept = new WeakMap();                // the strips of a session cost some ms and are asked for more than once
export const stripsFor = (r) => { if (!kept.has(r.line)) kept.set(r.line, stripsOf(r)); return kept.get(r.line); };

/** -> [{ name, artist, bpm, key, times, sessions, share (middle), heardMs (all together) }], the one in most sessions first */
export function mostPlayed(sessions) {
  const found = new Map();
  for (const r of sessions) for (const x of stripsFor(r)) {
    const song = r.line.songs.get(x.song), id = identity(song); if (!id || !x.heard.length || x.to - x.from < 30000) continue;
    const p = found.get(id) ?? { name: songName(song, x.song), artist: song.title ? song.artist : "", bpm: song.bpm, key: song.key, times: 0, in: new Set(), shares: [], heardMs: 0 };
    p.times++; p.in.add(r.id); p.shares.push(x.share); p.heardMs += x.heard.reduce((n, y) => n + y.to - y.from, 0); found.set(id, p);
  }
  return [...found.values()].map(({ in: seen, shares, ...p }) => ({ ...p, sessions: seen.size, share: spread(shares).middle })).sort((a, b) => b.sessions - a.sessions || b.times - a.times || b.heardMs - a.heardMs || a.name.localeCompare(b.name));
}

/** The mixes by hand that say how close the beats were: over all, and for songs that lie well above. { all: { n, middle }, songs: [{ name, n, middle }] } */
export function hardSongs(sessions) {
  const by = new Map(), values = [];
  for (const r of sessions) for (const m of mixesOf([r])) {
    if (m.sync?.by !== "hand" || m.apart?.typical == null) continue;
    values.push(m.apart.typical);
    for (const side of [m.from, m.to]) { const song = r.line.songs.get(side.song), id = identity(song); if (!id) continue; const p = by.get(id) ?? { name: songName(song, side.song), values: [] }; p.values.push(m.apart.typical); by.set(id, p); }
  }
  const all = spread(values), songs = [...by.values()].map((p) => ({ name: p.name, n: p.values.length, middle: spread(p.values).middle })).filter((p) => p.n >= HARD.mixes && p.middle >= HARD.ms && p.middle >= all.middle * HARD.times);
  return { all, songs: songs.sort((a, b) => b.middle - a.middle).slice(0, 6) };
}

/** How the mixes were matched, over all sessions: { hand, sync }, each { n (mixes), ...spread of the timing }. */
export function matched(sessions) {
  const mixes = mixesOf(sessions), of = (by) => { const some = mixes.filter((m) => m.sync?.by === by); return { ...spread(some.map((m) => m.apart.typical)), mixes: some.length }; };
  return { hand: of("hand"), sync: of("SYNC") };
}
