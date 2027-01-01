/*
 * ExtendRR Studio, set video: what is on the picture at a moment: which song, how far it has come in, what comes next, a mix, the first
 * and the last card. Times are seconds of the recording. paint.js draws what is said here. No page here.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 *
 * film: { name, dj, length, songs: [{ at, over, title, artist, bpm, key }], mixes: [{ from, to }], lines (deckLines() or null), offset, ... }
 * at = first heard, over = from here on it is the song. lines: in ms of the session; a moment of the recording is there at t + offset.
 */
import { at as valueAt } from "../telemetry/timeline.js";

export const CARD = { first: 6, last: 9, fade: 1.1 }, COME = 1.4, GO = 0.6, AHEAD = 16, DECK_AFTER = 1.5;
export const ease = (x) => { const v = Math.min(1, Math.max(0, x)); return v * v * (3 - 2 * v); };

/** songs (t, over ...) and how the list lies on the recording -> songs with at and over, only those that begin inside it. */
export function lay(songs, mixes, offset, length) {
  const placed = songs.map((s) => ({ ...s, at: s.t - offset, over: (s.over ?? s.t) - offset })).filter((s) => s.over < length - 1), begun = placed.filter((s) => s.over <= 0).length;
  const out = placed.slice(Math.max(0, begun - 1)).map((s) => ({ ...s, at: Math.max(0, s.at), over: Math.max(0, s.over) }));
  if (out.length && out[0].over < 20) out[0].at = out[0].over = 0;           /* a breath before the first song is no song without a name */
  return { songs: out, mixes: mixes.map((m) => ({ ...m, from: m.from - offset, to: m.to - offset })).filter((m) => m.to > 0 && m.from < length) };
}

/** The number of the song at a moment, -1 = before the first. */
export function songAt(songs, t) { let n = -1; while (n + 1 < songs.length && songs[n + 1].over <= t) n++; return n; }

/** How much of song n is in the sound, for the pictures: 0 to 1. The songs beside it have the rest. */
export function share(film, n, t) {
  const edge = (k) => {                    /* the change to song k: 0 before, 1 after */
    if (k <= 0) return 1;
    if (k >= film.songs.length) return 0;
    const { over } = film.songs[k], mix = film.mixes.find((m) => m.from <= over && m.to >= over), from = mix ? mix.from : over - 3, to = mix ? mix.to : over + 3;
    return ease((t - from) / Math.max(1, to - from));
  };
  return Math.min(edge(n), 1 - edge(n + 1));
}

/** What a deck did at a moment, from the session: { deck, title, artist, level (0 to 1), bass, play }. */
function decksAt(film, t) {
  if (!film.lines) return null;
  const ms = (t + film.offset) * 1000;
  return film.lines.decks.map((d, i) => {
    const load = d.loads.findLast((l) => l.from <= ms && (l.to === null || l.to > ms)), song = load && film.lines.songs.get(load.song), play = valueAt(d.play, ms);
    return { deck: i + 1, title: song?.title ?? "", artist: song?.artist ?? "", level: play ? Math.min(1, valueAt(d.level, ms)) : 0, bass: play ? Math.min(1, valueAt(d.bass, ms)) : 0, play };
  });
}

/**
 * -> { t, part (0 to 1 of the set), song, come (0 to 1: how far its name has come in), gone (the one before, on its way out, or null), next (or null),
 *      nextCome, decks (or null), decksCome, first, last (cards, 0 to 1), dark (0 to 1: the picture goes out at the very end) }
 */
export function planAt(film, t) {
  const { songs, length } = film, n = songAt(songs, t), song = songs[n] ?? null, after = songs[n + 1] ?? null, since = song ? t - song.over : 0;
  const quick = film.short ? 0.45 : 1, end = film.until ?? length, begin = film.begin ?? 0;
  const first = film.cards === false ? 0 : 1 - ease((t - begin - CARD.first * quick) / CARD.fade), last = film.cards === false ? 0 : ease((t - (end - CARD.last * quick)) / CARD.fade);
  const mix = film.mixes.find((m) => t >= m.from - 0.5 && t <= m.to + DECK_AFTER);
  let next = null, nextCome = 0;
  if (after) {
    const own = film.mixes.find((m) => m.from <= after.over && m.to >= after.over), from = Math.min(own ? own.from : after.at, after.over - (own ? 0 : AHEAD));
    if (t >= from) { next = after; nextCome = Math.min(ease((t - from) / COME), 1 - ease((t - after.over + GO) / GO)); }
  }
  return {
    t, part: length ? Math.min(1, Math.max(0, t / length)) : 0, index: n, song, come: song ? ease((since - (n ? GO * 0.6 : 0)) / COME) : 0,
    gone: n > 0 && since < GO ? { song: songs[n - 1], left: 1 - ease(since / GO) } : null, next, nextCome,
    decks: mix ? decksAt(film, t) : null, decksCome: mix ? Math.min(ease((t - mix.from + 0.5) / 1), 1 - ease((t - mix.to) / DECK_AFTER)) : 0, first, last,
    dark: ease((t - (end - 1.2)) / 1.1),
  };
}

const two = (n) => String(n).padStart(2, "0");
export const clock = (t, long = false) => { const s = Math.max(0, Math.floor(t)), h = Math.floor(s / 3600); return h || long ? `${h}:${two(Math.floor(s / 60) % 60)}:${two(s % 60)}` : `${two(Math.floor(s / 60))}:${two(s % 60)}`; };
export const nameOf = (song) => (song.artist ? `${song.artist} - ${song.title}` : song.title);

/** The text under the video: name, songs with chapters. YouTube wants the first at 00:00, at least three, and 10 seconds or more for each. */
export function description(film) {
  const long = film.length >= 3600, rows = [];
  let last = -10;
  for (const [i, s] of film.songs.entries()) { const t = i ? Math.floor(s.at) : 0; if (i && t - last < 10) { rows[rows.length - 1] += ` / ${nameOf(s)}`; continue; } rows.push(`${clock(t, long)} ${nameOf(s)}`); last = t; }
  const head = [film.dj && film.name ? `${film.name}, mixed by ${film.dj}` : film.name || film.dj].filter(Boolean);
  return [...head, ...(head.length ? [""] : []), ...rows].join("\n");
}
