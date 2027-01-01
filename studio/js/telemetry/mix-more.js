/*
 * ExtendRR Studio, Telemetry: three more things about one mix: whether SYNC held the beats together, whether the phrases of both songs
 * lay in line, and how long the new song had been ready. No page here.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { at, placeAt, upTo } from "./timeline.js";

export const LINE = 32;                    // beats, 8 bars: the length that phrases are made of

/**
 * SYNC and one mix from a to b; the new song was loaded at `loaded`. -> { by, share, decks, off, before }
 *   by      "hand": it was never on between the load and the end of the mix. "SYNC": it was, if only for a moment: one touch sets tempo and beats,
 *           and they stay together by themselves afterwards, so the timing of such a mix says nothing about an ear
 *   share   0..1 of the mix in which it was on;  decks: where;  off: ms at which it went off for good inside the mix, or null
 *   before  it was on before the mix only: so many ms before it went off, else null
 * SYNC does something on the deck that follows only: on the MASTER deck it is just a light.
 */
export function syncIn(line, loaded, a, b) {
  const start = Math.min(loaded, a), cuts = new Set([start, a, b]), held = [], decks = new Set();
  for (const d of [1, 2]) for (const s of [line.decks[d].sync, line.decks[d].master]) for (let i = upTo(s.t, start); i < s.t.length && s.t[i] < b; i++) cuts.add(s.t[i]);
  const followers = (t) => [1, 2].filter((d) => { const k = line.decks[d], other = line.decks[3 - d]; return at(k.sync, t) && !(at(k.master, t) && !at(other.master, t)); });
  const times = [...cuts].sort((x, y) => x - y);
  for (let i = 0; i + 1 < times.length; i++) { const on = followers(times[i]); if (on.length) { on.forEach((d) => decks.add(d)); held.push({ from: times[i], to: times[i + 1] }); } }
  const last = held.at(-1), share = held.reduce((n, x) => n + Math.max(0, x.to - Math.max(a, x.from)), 0) / Math.max(1, b - a);
  return { by: held.length ? "SYNC" : "hand", share, decks: [...decks].sort(), off: last && last.to < b && last.to > a ? last.to : null, before: last && last.to <= a ? a - last.to : null };
}

const beatsPast = (song, p) => { let edge = null; for (const x of song.phrases) if (x.ms <= p + 60) edge = x.ms; return edge === null ? null : ((p - edge) * song.bpm) / 60000; };
/**
 * Do the phrases of both songs begin together? Measured once, in the middle of the mix: beats since the last phrase began, in both songs, and the
 * difference on a circle of 32 beats. -> beats, 0 = in line, 16 = half a phrase off; null = no phrases, no grid, a loop, or one song at half the tempo.
 */
export function lineUp(line, x, y, old, fresh, a, b) {
  if (!old?.phrases.length || !fresh?.phrases.length || !(old.bpm > 0 && fresh.bpm > 0)) return null;
  const t = (a + b) / 2, k = line.decks[x.deck], q = line.decks[y.deck], ta = at(k.tempo, t), tb = at(q.tempo, t);
  if (!(ta > 0 && tb > 0) || Math.abs(ta / tb - 1) > 0.2 || at(k.looping, t) || at(q.looping, t)) return null;
  const p = placeAt(k, x.load, t), r = placeAt(q, y.load, t); if (p === null || r === null) return null;
  const one = beatsPast(old, p), two = beatsPast(fresh, r); if (one === null || two === null) return null;
  const by = (((one - two) % LINE) + LINE) % LINE, off = Math.round(Math.min(by, LINE - by));
  return off;
}

/** How long the song stood on its deck before it could be heard, in ms. */
export const readyFor = (y) => Math.max(0, y.from - y.load.from);
