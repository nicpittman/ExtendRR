/*
 * ExtendRR Studio, Telemetry: finds the changes from one song to the next and measures them. No page here.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 *
 * What counts (the page shows the same in plain words, DEFINITION):
 *   heard     the deck plays, and fader, cross fader and TRIM together let more than 5 % through
 *   a mix     two different songs are both heard for at least 4 beats, and after it the new one goes on
 *   a cut     the new song takes over at once, from the other deck
 *   next      one song after another: the old one had stopped before, for a second to 30, or it was on the same deck
 *   left out  a song that came and went while the other one played on (visits), the same song on both decks (doubles),
 *             a song after more than 30 seconds of silence (it did not follow anything)
 * A fader that dips for less than 4 beats does not end a stretch. A song that is away for less than 32 beats is still in
 * the same mix. The mix lasts from the first stretch of 4 beats to the end of the last one.
 */
import { lineUp, readyFor, syncIn } from "./mix-more.js";
import { HEARD, above, at, beatsBetween, buildTimeline, phraseAt, placeAt, upTo } from "./timeline.js";

export const RULES = { mixBeats: 4, awayBeats: 32, silenceMs: 30000, restMs: 1000, bass: 0.3, swapBeats: 16, together: 2000, readings: 5, loose: 1 };
export const DEFINITION = "both songs play and both can be heard for at least 4 beats. A song counts as heard when fader, crossfader and TRIM together let more than 5 % of it through.";
const NO_TEMPO = 120;                      // BPM taken for lengths when the song has no beat grid: then a mix has seconds only

const other = (d) => 3 - d;
/** beats at the tempo of this deck, else of the other one, else as if at 120 BPM */
const beats = (line, d, a, b) => beatsBetween(line.decks[d], a, b) ?? beatsBetween(line.decks[other(d)], a, b) ?? ((b - a) * NO_TEMPO) / 60000;
function closeGaps(line, d, ranges, limit) {
  const out = [];
  for (const r of ranges) { const last = out.at(-1); if (last && beats(line, d, last.to, r.from) < limit) last.to = r.to; else out.push({ ...r }); }
  return out;
}
const overlap = (a, b) => a.flatMap((x) => b.map((y) => ({ from: Math.max(x.from, y.from), to: Math.min(x.to, y.to) }))).filter((r) => r.to > r.from).sort((x, y) => x.from - y.from);

/** Each time a song was in the set: { deck, load, song, from, to, runs, last }. last = the recording ended while it could be heard. */
function presences(line) {
  const all = [];
  for (const d of [1, 2]) {
    const heard = above(line.decks[d].level, HEARD, line.end);
    for (const load of line.decks[d].loads) {
      const to = load.to ?? line.end;
      const runs = closeGaps(line, d, heard.filter((r) => r.from < to && r.to > load.from).map((r) => ({ from: Math.max(r.from, load.from), to: Math.min(r.to, to) })), RULES.mixBeats);
      for (const p of closeGaps(line, d, runs, RULES.awayBeats)) {
        const stop = line.known.find((k) => p.to >= k.from && p.to <= k.to)?.to;
        all.push({ deck: d, load, song: load.song, from: p.from, to: p.to, last: p.to === stop, runs: runs.filter((r) => r.from >= p.from && r.to <= p.to) });
      }
    }
  }
  return all.sort((a, b) => a.from - b.from || a.to - b.to);
}

/** The bass: when the new song has it for good, when the old one has lost it, and whether LOW did that or only the faders. */
function bassSwap(line, from, to, a, b) {
  const old = line.decks[from.deck], fresh = line.decks[to.deck], limit = b + 60000 * 16 / (at(fresh.tempo, b) || NO_TEMPO);
  const runs = (d, p) => closeGaps(line, d, above(line.decks[d].bass, RULES.bass, line.end).filter((r) => r.to > p.from && r.from < Math.max(p.to, limit)), RULES.mixBeats);
  const oldRun = runs(from.deck, from).filter((r) => r.from <= b).at(-1), newRun = runs(to.deck, to).find((r) => r.to >= b && r.from <= limit);   // the one it has when the mix is over, or gets soon after
  if (!oldRun || !newRun) return null;
  const out = Math.min(oldRun.to, from.to), into = Math.max(newRun.from, to.from);
  /* the hand on LOW: from where it left its place to where it arrived. null = the faders did it */
  const turned = (k, moment, down) => {
    if (at(k.level, down ? moment : moment - 1) <= RULES.bass) return null;
    const i = upTo(k.low.t, moment), rel = (n) => Math.min(1, (n >= 0 ? k.low.v[n] : 0.5) / 0.5), start = down ? (x) => x >= 0.9 : (x) => x <= 0.1, done = down ? (x) => x <= 0.1 : (x) => x >= 0.9;
    let s = i - 1, e = i - 1;
    if (s < 0) return null;
    while (s > 0 && !start(rel(s - 1)) && k.low.t[s] - k.low.t[s - 1] < RULES.together) s--;
    while (!done(rel(e)) && e + 1 < k.low.t.length && k.low.t[e + 1] - k.low.t[e] < RULES.together) e++;
    return { from: Math.min(k.low.t[s], moment), to: Math.max(k.low.t[e], moment) };
  };
  const hands = [turned(old, out, true), turned(fresh, into, false)].filter(Boolean), both = Math.max(0, out - into);
  /* one hand alone, and the fader of the other song much later: that is no swap, both basses ran together (or none did) */
  if (!hands.length || (hands.length === 1 && beats(line, from.deck, Math.min(out, into), Math.max(out, into)) > RULES.swapBeats)) return { swapped: false, togetherBeats: beats(line, from.deck, into, into + both) };
  const start = Math.min(out, into, ...hands.map((x) => x.from)), end = Math.max(out, into, ...hands.map((x) => x.to)), moment = Math.max(out, into);
  return { swapped: true, at: moment, beat: beats(line, from.deck, a, moment), took: beats(line, from.deck, start, end), togetherBeats: beats(line, from.deck, into, into + both), silentBeats: beats(line, from.deck, out, Math.max(out, into)) };
}

const middle = (sorted) => (sorted.length ? (sorted[(sorted.length - 1) >> 1] + sorted[sorted.length >> 1]) / 2 : null);
/**
 * How far the beats were apart: { typical, most, n, series: [{ t, ms }], loose }, + = the deck 2 is ahead.
 * loose: the tempos were more than 1 % apart for more than half of it (so many %), else null. Then the beats run past each other all
 * the time, and a middle value of that says nothing: typical and most are null.
 */
function apart(line, a, b, d) {
  const i = upTo(line.beats.t, a - 1), n = upTo(line.beats.t, b), series = [];
  for (let k = i; k < n; k++) { const bpm = at(line.decks[d].tempo, line.beats.t[k]); if (bpm > 0) series.push({ t: line.beats.t[k], ms: (line.beats.apart[k] * 60) / bpm }); }
  const sizes = series.map((x) => Math.abs(x.ms)).sort((x, y) => x - y), known = sizes.length >= RULES.readings;
  const steps = Array.from({ length: 21 }, (_, k) => a + ((k + 0.5) / 21) * (b - a)).map((t) => Math.abs(tempoStep(at(line.decks[d].tempo, t), at(line.decks[other(d)].tempo, t))?.percent ?? 0)).sort((x, y) => x - y);
  const loose = steps[10] > RULES.loose ? steps[10] : null;
  return { series, n: sizes.length, typical: known && loose === null ? middle(sizes) : null, most: known && loose === null ? sizes.at(-1) : null, loose };
}

/** Hands that moved a beat while both could be heard: turns of a jog wheel, or of the tempo without SYNC, less than 2 s apart are one. */
function corrections(line, a, b) {
  const all = [];
  for (const d of [1, 2]) {
    const k = line.decks[d];
    k.turns.t.forEach((t) => { if (t > a && t <= b) all.push({ t, by: "jog", deck: d }); });
    k.slides.forEach(({ t, sync }) => { if (t > a && t <= b && !sync) all.push({ t, by: "tempo", deck: d }); });
  }
  all.sort((x, y) => x.t - y.t);
  const groups = [];
  for (const x of all) { const g = groups.at(-1); if (g && x.t - g.to < RULES.together) { g.to = x.t; if (!g.by.includes(x.by)) g.by.push(x.by); } else groups.push({ from: x.t, to: x.t, by: [x.by], deck: x.deck }); }
  return groups;
}

/** 8A to 9A = 1, 8A to 8B = 1 (relative), 8A to 9B = 2. null = one of them has no key. */
export function keyStep(from, to) {
  if (!from || !to) return null;
  const turn = Math.abs(((from - 1) % 12) - ((to - 1) % 12)), way = Math.min(turn, 12 - turn), letter = (from > 12) !== (to > 12);
  return { steps: way + (letter ? 1 : 0), relative: way === 0 && letter, up: ((to - from) % 12 + 12) % 12 <= 6 };
}
/** From one tempo to another. Half and double count as the same tempo. */
export function tempoStep(before, after) {
  if (!(before > 0 && after > 0)) return null;
  const by = [1, 0.5, 2].map((f) => (after * f) / before - 1).reduce((x, y) => (Math.abs(y) < Math.abs(x) - 1e-9 ? y : x));
  return { before, after, percent: by * 100 };
}

function measure(line, from, to, kind, a, b) {
  const x = line.decks[from.deck], y = line.decks[to.deck], old = line.songs.get(from.song), fresh = line.songs.get(to.song);
  const side = (deck, p, song, t, u) => { const i = placeAt(deck, p.load, t), o = placeAt(deck, p.load, u); return { deck: p.deck, song: p.song, load: p.load, from: i, to: o, phraseFrom: phraseAt(song, i), phraseTo: phraseAt(song, o) }; };
  const timed = beatsBetween(x, a, b) ?? beatsBetween(y, a, b), mix = kind === "mix";
  return {
    kind, at: a, end: b, from: side(x, from, old, mix ? a : Math.min(from.to, a) - 1, mix ? b : Math.min(from.to, a) - 1), to: side(y, to, fresh, a + (mix ? 0 : 1), b + (mix ? 0 : 1)),
    begun: from.first && a === from.from, unfinished: mix && from.last && to.last,       // the recording began or ended in the middle of it
    ms: b - a, beats: mix ? timed : null, silentMs: mix ? 0 : Math.max(0, to.from - from.to),
    bass: mix ? bassSwap(line, from, to, a, b) : null,
    tempo: tempoStep(old?.bpm, fresh?.bpm),          // the songs' own tempos, as the key: with matched beats what is heard does not change
    heard: tempoStep(at(x.tempo, Math.min(a, from.to - 1)), at(y.tempo, Math.max(b, to.from + 1000), at(y.tempo, line.end))),
    key: keyStep(old?.key, fresh?.key), apart: mix ? apart(line, a, b, from.deck) : null, corrections: mix ? corrections(line, a, b) : [],
    sync: mix ? syncIn(line, to.load.from, a, b) : null, off: mix ? lineUp(line, from, to, old, fresh, a, b) : null, ready: readyFor(to),
  };
}

/** timeline -> { changes: [mix, cut or next, in order], songs: [presence], visits, doubles, fresh: songs that followed on nothing }. */
export function findMixes(line) {
  const songs = presences(line), changes = [];
  let visits = 0, doubles = 0, fresh = 0;
  for (const p of songs) p.first = line.known.some((k) => k.from === p.from || p.from - k.from < 300);
  for (const p of songs) {
    const beside = songs.filter((q) => q !== p && !q.visit && q.deck !== p.deck && (q.from < p.from || (q.from === p.from && songs.indexOf(q) < songs.indexOf(p))) && q.to > p.from).at(-1);
    if (beside) {
      const runs = overlap(p.runs, beside.runs).filter((r) => beats(line, beside.deck, r.from, r.to) >= RULES.mixBeats - 0.01);
      const same = p.song === beside.song;
      if (same) { doubles += runs.length > 0; if (p.to < beside.to) p.visit = true; continue; }
      if (p.to < beside.to || (p.to === beside.to && !p.last)) { p.visit = true; visits += runs.length > 0; continue; }
      changes.push(runs.length ? measure(line, beside, p, "mix", runs[0].from, runs.at(-1).to) : measure(line, beside, p, "cut", p.from, p.from));
      continue;
    }
    const before = songs.filter((q) => q !== p && !q.visit && q.to <= p.from && q.from < p.from).sort((x, y) => x.to - y.to).at(-1);
    const together = before && line.known.some((k) => before.to >= k.from && p.from <= k.to && before.to < k.to);
    if (!before || !together || p.from - before.to > RULES.silenceMs) { fresh++; continue; }
    if (before.song !== p.song) changes.push(measure(line, before, p, before.deck === p.deck || p.from - before.to >= RULES.restMs ? "next" : "cut", p.from, p.from));
  }
  return { changes, songs, visits, doubles, fresh };
}

/** A session file's content -> everything the page needs of it. */
export function analyse(session) {
  const line = buildTimeline(session);
  return { id: session.id, session, line, ...findMixes(line) };
}
