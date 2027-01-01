/*
 * ExtendRR Studio, Telemetry: three things to take home from one evening: the songs in order as a list to copy, the tempo from
 * song to song, and the mixes worth going over again, each with its reason and the places to load. No score. No page here.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { songName } from "./numbers.js";
import { keyName } from "./session-file.js";
import { at } from "./timeline.js";
import { clock, place, plural } from "./words.js";

export const HEARD_MS = 30000;             // a song counts as played from here on
/** What makes a mix worth another try. apart: from about 25 ms on two kicks are heard as two. */
export const AGAIN = { apart: 25, basses: 8, farBeats: 32, most: 3 };

/** The songs that were heard for at least 30 seconds, in order: [{ t, song (its number), deck, heardMs, bpm (as heard), key }]. The same one twice in a row is one. */
export function setList(r) {
  const out = [];
  const tested = (p) => r.log?.stretches.some((x) => x.out && p.from >= x.from && p.to <= x.to);
  for (const p of r.songs) {
    if (p.visit || p.to - p.from < HEARD_MS || tested(p)) continue;
    const last = out.at(-1), song = r.line.songs.get(p.song);
    if (last?.song === p.song) { last.heardMs = Math.max(last.t + last.heardMs, p.to) - last.t; continue; }
    out.push({ t: p.from, song: p.song, deck: p.deck, heardMs: p.to - p.from, bpm: at(r.line.decks[p.deck].tempo, (p.from + p.to) / 2, 0) || song?.bpm || null, key: song?.key ? keyName(song.key) : "" });
  }
  return out;
}
const named = (song, number) => (song?.artist && song.title ? `${song.artist} - ${song.title}` : songName(song, number));
/** To paste under a recording: the time since the first song, artist and title. */
export const setText = (r, list = setList(r)) => list.map((x) => `${clock(x.t - list[0].t, true)} ${named(r.line.songs.get(x.song), x.song)}`).join("\n");

/** The mixes to go over again, at most three: [{ index (in r.changes), reasons, where }]. The one with most reasons first, then the one furthest apart. */
export function goOver(r) {
  const all = [];
  r.changes.forEach((m, index) => {
    if (m.kind !== "mix" || m.during || m.begun || m.unfinished) return;
    const reasons = [], basses = m.bass?.togetherBeats ?? 0;
    if (m.apart.typical !== null && m.apart.typical >= AGAIN.apart) reasons.push(`the beats were ${Math.round(m.apart.typical)} ms apart`);
    if (basses >= AGAIN.basses) reasons.push(`both basses for ${plural(Math.round(basses), "beat")}`);
    if (m.key && m.key.steps > 2 && (m.beats ?? 0) >= AGAIN.farBeats) reasons.push(`keys ${m.key.steps} steps apart for ${plural(Math.round(m.beats), "beat")}`);
    if (reasons.length) all.push({ index, reasons, apart: m.apart.typical ?? 0, where: m.from.from === null || m.to.from === null ? "" : `Old song at ${place(m.from.from)}, new one at ${place(m.to.from)}` });
  });
  return all.sort((a, b) => b.reasons.length - a.reasons.length || b.apart - a.apart || a.index - b.index).slice(0, AGAIN.most);
}
