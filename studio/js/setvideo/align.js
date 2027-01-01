/*
 * ExtendRR Studio, set video: where in a session a recording begins. Three witnesses, the best first: the player's log (it names the
 * file), REC pressed twice as far apart as the recording is long, and the sound itself: what faders, LOW and the phrases of the songs let
 * expect, laid over what is in the recording. No page here.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { at, phraseAt, placeAt } from "../telemetry/timeline.js";
import { PER_SECOND } from "./bands.js";

/** How much bass and how much sound a phrase has, of 1: "", Intro, Up, Down, Verse, Bridge, Chorus, Outro. */
const BASS = [0.8, 0.75, 0.5, 0.25, 0.8, 0.45, 1, 0.75], ALL = [0.8, 0.65, 0.75, 0.55, 0.8, 0.65, 1, 0.65];

/** What the session lets expect, so many times a second: { low, all }. */
export function expected(line, rate) {
  const n = Math.floor((line.end / 1000) * rate), low = new Float32Array(n), all = new Float32Array(n);
  for (const d of [1, 2]) {
    const k = line.decks[d];
    for (const load of k.loads) {
      const song = line.songs.get(load.song), to = Math.min(n, Math.ceil(((load.to ?? line.end) / 1000) * rate));
      for (let i = Math.ceil((load.from / 1000) * rate); i < to; i++) {
        const t = (i / rate) * 1000, level = Math.min(1.2, at(k.level, t));
        if (!level) continue;
        const kind = song?.phrases.length ? phraseAt(song, placeAt(k, load, t)) : 0;
        low[i] += Math.min(1.2, at(k.bass, t)) * BASS[kind]; all[i] += level * ALL[kind];
      }
    }
  }
  return { low, all };
}
/** The same from the recording's bands. */
export function measured(bands, rate) {
  const entries = Math.floor(bands.length / 3), n = Math.floor((entries / PER_SECOND) * rate), each = PER_SECOND / rate, low = new Float32Array(n), all = new Float32Array(n);
  for (let i = 0; i < n; i++) {
    let a = 0, b = 0; const from = Math.floor(i * each), to = Math.min(entries, Math.floor((i + 1) * each));
    for (let e = from; e < to; e++) { a += bands[3 * e]; b += bands[3 * e] * 0.6 + bands[3 * e + 1] + bands[3 * e + 2] * 0.6; }
    low[i] = a / (to - from) / 127; all[i] = b / (to - from) / 127;
  }
  return { low, all };
}

/** Only what changes: each value less the mean of the minute around it. */
function changes(x, rate) {
  const half = Math.round(30 * rate), n = x.length, sum = new Float64Array(n + 1), out = new Float32Array(n);
  for (let i = 0; i < n; i++) sum[i + 1] = sum[i] + x[i];
  for (let i = 0; i < n; i++) { const a = Math.max(0, i - half), b = Math.min(n, i + half + 1); out[i] = x[i] - (sum[b] - sum[a]) / (b - a); }
  return out;
}
const squares = (x) => { const s = new Float64Array(x.length + 1); for (let i = 0; i < x.length; i++) s[i + 1] = s[i] + x[i] * x[i]; return s; };

/** How alike a (session) and b (recording) are when b begins at step `shift` of a, -1 to 1. */
function alike(a, b, sa, sb, shift) {
  const from = Math.max(0, -shift), to = Math.min(b.length, a.length - shift);
  if (to <= from) return 0;
  let sum = 0;
  for (let i = from; i < to; i++) sum += a[i + shift] * b[i];
  return sum / (Math.sqrt((sa[to + shift] - sa[from + shift]) * (sb[to] - sb[from])) + 1e-9);
}

/** The place where the recording fits the session best: { from (seconds of the session), score, next (score of the best other place) }. */
export function bySound(line, bands, { low = -Infinity, high = Infinity } = {}) {
  const search = (rate, from, to) => {
    const e = expected(line, rate), m = measured(bands, rate), pairs = ["low", "all"].map((k) => { const a = changes(e[k], rate), b = changes(m[k], rate); return [a, b, squares(a), squares(b)]; });
    const [[a, b]] = pairs, least = Math.min(a.length, b.length) * 0.6, out = [];
    for (let s = Math.max(Math.ceil(from * rate), Math.ceil(least - b.length)); s <= Math.min(to * rate, a.length - least); s++) out.push({ from: s / rate, score: pairs.reduce((n, p) => n + alike(...p, s), 0) / 2 });
    return out;
  };
  const coarse = search(1, low, high).sort((x, y) => y.score - x.score), top = coarse[0];
  if (!top) return null;
  const fine = search(10, top.from - 1.5, top.from + 1.5).reduce((x, y) => (y.score > x.score ? y : x), top);
  return { from: fine.from, score: fine.score, next: coarse.find((c) => Math.abs(c.from - top.from) > 12)?.score ?? 0 };
}

/**
 * set: fromSession(), bands and seconds of the recording, file: its name -> { from, how: "log" | "rec" | "sound" | "begin", sure }.
 * from: the second of the session in which the recording begins (below 0: the recording began before the session).
 */
export function findBeginning(set, bands, seconds, file = "") {
  const close = (r) => Math.abs((r.to ?? set.seconds) - r.from - seconds), fits = (list) => list.filter((r) => close(r) < 4).sort((x, y) => close(x) - close(y))[0];
  const told = set.recordings.filter((r) => r.file.toLowerCase() === file.toLowerCase());
  const log = fits(told) ?? fits(set.recordings), rec = fits(set.presses.slice(0, -1).map((from, i) => ({ from, to: set.presses[i + 1] })));
  const near = rec ?? log;
  if (near) {                              /* a second or two can be between the key and the file: the sound says how much, if it is clear about it */
    const heard = bySound(set.line, bands, { low: near.from - 3, high: near.from + 3 });
    return { from: heard && heard.score > 0.5 ? heard.from : near.from, how: rec ? "rec" : "log", sure: true };
  }
  const heard = bySound(set.line, bands);
  if (heard && heard.score > 0.25) return { from: heard.from, how: "sound", sure: heard.score > 0.4 && heard.score - heard.next > 0.1, score: heard.score, next: heard.next };
  return { from: Math.max(0, set.songs[0].t - 1), how: "begin", sure: false };
}
