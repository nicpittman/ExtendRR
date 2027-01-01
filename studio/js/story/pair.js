/*
 * ExtendRR Studio, the story of a log: a log and the Telemetry session of the same evening. The session knows the songs' titles
 * and when each deck really played, so the time line takes both from there. They belong together when the log says that it
 * saved this file with as many records. Pure.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { readSession } from "../telemetry/session-file.js";
import { buildTimeline } from "../telemetry/timeline.js";

/** One look of the recorder may come this long before or after the log's line about the same song. */
const NEAR_MS = 12000;

/** sessions: [{ name, bytes }] -> the last one that this run saved and that can be read, or null. */
export function sessionOf(run, sessions) {
  if (run.recordsFrom === null) return null;
  const all = sessions.flatMap((s) => { try { return [{ ...s, read: readSession(s.bytes) }]; } catch { return []; } });       // a damaged file: the log stands alone
  for (const { file, records } of [...run.sessions].reverse()) { const own = all.filter((s) => s.read.n === records); if (own.length) return own.find((s) => s.name === file) ?? own[0]; }
  return all.find((s) => s.read.n === run.counted) ?? null;      // the log that is saved with a session ends just before the line that names it
}

/** Puts names and playing into the run. */
export function pair(run, { name, read }) {
  const line = buildTimeline(read), start = run.recordsFrom, end = Math.min(run.to, start + read.lengthMs), known = (l) => read.songs.get(l.song);
  for (const deck of [1, 2]) {
    const d = line.decks[deck], loads = d.loads.map((l) => ({ from: start + l.from, to: start + (l.to ?? read.lengthMs), song: known(l) })).filter((l) => l.song?.title);
    for (const s of run.songs[deck]) { const l = loads.find((x) => Math.abs(x.from - s.from) < NEAR_MS); if (l) { s.name = l.song.title; s.artist = l.song.artist ?? ""; } }
    const plays = run.plays[deck].filter((p) => p.from < start || p.from > end); let on = null;
    d.play.t.forEach((t, i) => { if (d.play.v[i]) on ??= start + t; else if (on !== null) { plays.push({ from: on, to: start + t }); on = null; } });
    if (on !== null) plays.push({ from: on, to: end });
    if (!run.exact) run.plays[deck] = plays.sort((a, b) => a.from - b.from);
  }
  for (const e of run.events) if (e.song) e.text = `«${e.song.name}»${e.song.artist ? ` by «${e.song.artist}»` : ""} was loaded on deck ${e.song.deck}${e.song.usb > 0 ? ` from USB ${e.song.usb}` : ""}.`;
  run.paired = name; run.knownFrom = start; run.knownTo = end; return run;
}
