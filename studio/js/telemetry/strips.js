/*
 * ExtendRR Studio, Telemetry: every song of the evening as its whole track: which part of it could be heard in the room, which only
 * ran with its fader down, where it came in and went out, its jumps and loops, and where SYNC was on. No page here.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 *
 * How it is measured: 5 times a second, the place in the song (timeline.js placeAt: the last place that was written down, and the
 * tempo since) and whether the faders let more than 5 % through (HEARD). In a loop the place goes round inside the loop. The place is
 * right to about 0.1 s. Whether the headphone CUE was on is not in the file: "not in the room" is all that can be said.
 */
import { HEARD, at, above, placeAt, upTo } from "./timeline.js";
import { PHRASES } from "./session-file.js";

const STEP = 200, OFF = 600;               // ms: how often is looked, and how far off the way the place must be for a new stretch
const COLUMNS = 400;
const MIN_HEARD = 1500;                    // a stretch shorter than this is a fader that twitched
const IN_A_ROW = 4000, SMALL = 500;        // SEARCH held down jumps every 0.5 to 3 s; a jump of less than half a second is a nudge
const NEAR_KEY = 500;                      // a jump belongs to the key that was pressed at most this long before

/* The keys that can make a song jump (source/tools/telemetry/read_session.py has all of them) */
const KEY = { CUE: 0x4102, PADS: [0x4117, 0x4118, 0x4119, 0x411a], HOT_CUE: 0x4112, BEAT_LOOP: 0x4113, BEAT_JUMP: 0x4114, SLIP_LOOP: 0x4115, SEARCH: [0x411f, 0x4120], CALL: [0x4322, 0x4323], TRACK: [0x4211, 0x4212] };
const MODES = [KEY.HOT_CUE, KEY.BEAT_LOOP, KEY.BEAT_JUMP, KEY.SLIP_LOOP];
/** What a hand did to make the song jump there: a word, or "" when no key was near. */
function byWhat(k, t) {
  for (let i = upTo(k.keys.t, t + 100) - 1; i >= 0 && t - k.keys.t[i] < NEAR_KEY; i--) {
    const v = k.keys.v[i];
    if (v === KEY.CUE) return "CUE"; if (KEY.SEARCH.includes(v)) return "search"; if (KEY.CALL.includes(v)) return "memory cue"; if (KEY.TRACK.includes(v)) return "track search";
    if (KEY.PADS.includes(v)) { let m = i; while (m >= 0 && !MODES.includes(k.keys.v[m])) m--; return m >= 0 && k.keys.v[m] === KEY.BEAT_JUMP ? "beat jump" : m >= 0 && k.keys.v[m] !== KEY.HOT_CUE ? "pad" : "hot cue"; }
  }
  return "";
}

/** The loops of a load: [{ t, end, from, length, rounds }]. from: the first place written inside it. */
function loopsOf(k, load, end) {
  return above(k.looping, 0.5, end).filter((x) => x.from >= load.from && x.from < (load.to ?? end)).flatMap((x) => {
    const length = at(k.loop, x.from + 300, 0), stop = Math.min(x.to, load.to ?? end), i = upTo(k.places.t, x.from - 80), inside = [];
    for (let n = i; n < k.places.t.length && k.places.t[n] <= stop && inside.length < 40; n++) inside.push(k.places.v[n]);
    if (!length || !inside.length) return [];
    const high = Math.max(...inside), from = Math.max(0, Math.min(Math.min(...inside), Math.max(inside[0], high - length)));
    return [{ t: x.from, end: stop, from, length, rounds: Math.max(1, Math.round(((stop - x.from) * (1 + at(k.rate, x.from))) / length)) }];
  });
}

/** Jumps while it ran: [{ t, end, from, to, by, heard }]. SEARCH held down is a row of small ones: that is one jump, from t to end. */
function jumpsOf(k, load, end, loops) {
  const out = [];
  for (let i = upTo(k.jumps.t, load.from); i < k.jumps.t.length && k.jumps.t[i] < end; i++) {
    const t = k.jumps.t[i]; let next = upTo(k.places.t, t); if (next && k.places.t[next - 1] === t && Math.abs(k.places.v[next - 1] - k.jumps.v[i]) >= SMALL) next--;      // written in the same look
    if (!at(k.play, t) || next >= k.places.t.length || k.places.t[next] - t > 2000) continue;       // looking for the start is no jump
    const from = k.jumps.v[i], to = k.places.v[next], by = byWhat(k, t), last = out.at(-1);
    if (loops.some((x) => t > x.t + 200 && t < x.end && to >= x.from - 200 && to <= x.from + x.length + 200)) continue;
    if (last && (last.by === "search" || !last.by) && (by === "search" || !by) && t - last.end < IN_A_ROW && (to > from) === (last.to > last.from)) { last.end = t; last.to = to; last.by ||= by; continue; }
    out.push({ t, end: t, from, to, by, heard: at(k.level, t) > HEARD });
  }
  return out.filter((j) => Math.abs(j.to - j.from) >= SMALL);
}

/** What a load played, in order: [{ t0, t1, p0, p1, heard, loop }], times of the session and places in the song. */
function stretches(line, k, load, loops) {
  const out = [], end = load.to ?? line.end;
  for (const run of above(k.play, 0.5, line.end)) {
    const a = Math.max(run.from, load.from), b = Math.min(run.to, end);
    let last = null;
    for (let t = a; t < b; t += STEP) {
      const loop = loops.find((x) => t >= x.t && t < x.end) ?? null, free = placeAt(k, load, t); if (free === null) { last = null; continue; }
      const p = loop ? loop.from + (((t - loop.t) * (1 + at(k.rate, t))) % loop.length) : free, heard = at(k.level, t) > HEARD, to = Math.min(b, t + STEP), step = (to - t) * (1 + at(k.rate, t));
      if (last && last.heard === heard && last.loop === loop && (loop || Math.abs(p - last.p1) < OFF)) { last.t1 = to; last.p1 = loop ? Math.max(last.p1, Math.min(loop.from + loop.length, p + step)) : p + step; }
      else { last = { t0: t, t1: to, p0: loop ? loop.from : p, p1: p + step, heard, loop }; out.push(last); }
    }
  }
  return out;
}

/** How far the faders let each of COLUMNS parts of the song through, 0..1: the loudest time counts, where a part was heard twice. */
function levelOf(k, room, lengthMs) {
  const out = new Float32Array(COLUMNS);
  for (const x of room) for (let t = x.t0 + STEP / 2; t < x.t1; t += STEP) {
    const p = x.loop ? x.p0 + ((t - x.loop.t) % x.loop.length) : x.p0 + ((t - x.t0) / (x.t1 - x.t0)) * (x.p1 - x.p0), i = Math.floor((p / lengthMs) * COLUMNS);
    if (i >= 0 && i < COLUMNS) out[i] = Math.max(out[i], Math.min(1, at(k.level, t)));
  }
  return out;
}
/** Pieces that touch or overlap become one, in order of the place: [{ from, to }]. */
export function union(pieces, gap = 0) {
  const out = [];
  for (const x of [...pieces].sort((a, b) => a.from - b.from)) { const last = out.at(-1); if (last && x.from <= last.to + gap) last.to = Math.max(last.to, x.to); else out.push({ ...x }); }
  return out;
}

/** Where SYNC was on while it ran, as places. */
function syncOf(k, all, lengthMs) {
  const on = above(k.sync, 0.5, Infinity);
  return union(all.flatMap((x) => on.filter((s) => s.from < x.t1 && s.to > x.t0).map((s) => { const p = (t) => (x.loop ? x.p0 : x.p0 + ((t - x.t0) / (x.t1 - x.t0)) * (x.p1 - x.p0)); return { from: Math.max(0, p(Math.max(x.t0, s.from))), to: Math.min(lengthMs, x.loop ? x.p1 : p(Math.min(x.t1, s.to))) }; })), 500).filter((x) => x.to - x.from > 1000);      // not the crumbs of a search
}

/** The song's sections: phrases of one kind in a row are one. nth: the how manieth of its kind. [{ kind, name, from, to, nth }] */
export function sectionsOf(song) {
  const out = [], seen = {};
  for (const p of song?.phrases ?? []) {
    if (p.ms >= song.lengthMs) continue;
    const kind = p.kind < PHRASES.length ? p.kind : 0, last = out.at(-1); if (last?.kind === kind) continue;
    if (last) last.to = p.ms;
    seen[kind] = (seen[kind] ?? 0) + 1; out.push({ kind, name: PHRASES[kind], from: p.ms, to: song.lengthMs, nth: seen[kind] });
  }
  if (out.length) out[0].from = Math.min(out[0].from, 0);
  return out;
}

/**
 * r (analyse()) -> [{ deck, load, song (number), lengthMs, stretches, heard, silent: [{ from, to }] places, level: how far the faders
 * let each 1/400 of the song through, share (0..1 of the song that could
 * be heard), first, last (places), jumps, loops, sync: places, from, to (times; when it could be heard), again: the song was heard before, nr: the how manieth that was heard }], in order
 * of time, one for each time a song was on a deck and ran.
 */
export function stripsOf(r) {
  const { line } = r, out = [], known = new Set();
  for (const d of [1, 2]) for (const load of line.decks[d].loads) {
    const k = line.decks[d], loops = loopsOf(k, load, line.end), all = stretches(line, k, load, loops), end = load.to ?? line.end, song = line.songs.get(load.song);
    if (!all.length) continue;
    const jumps = jumpsOf(k, load, end, loops), searching = (x) => jumps.some((j) => j.end > j.t && x.t0 >= j.t - STEP && x.t1 <= j.end + STEP);
    const room = all.filter((x) => x.heard && x.t1 - x.t0 >= MIN_HEARD && !searching(x)), lengthMs = song?.lengthMs || Math.max(...all.map((x) => x.p1)), clip = (list) => union(list.map((x) => ({ from: Math.max(0, Math.min(x.p0, lengthMs)), to: Math.min(x.p1, lengthMs) })).filter((x) => x.to > x.from), 300);
    const heard = clip(room);
    out.push({ deck: d, load, song: load.song, lengthMs, stretches: all, heard, silent: clip(all.filter((x) => !x.heard)), share: heard.reduce((n, x) => n + x.to - x.from, 0) / lengthMs,
      first: room.length ? room[0].p0 : null, last: room.length ? Math.min(lengthMs, room.at(-1).p1) : null, from: room[0]?.t0 ?? null, to: room.at(-1)?.t1 ?? null, jumps, loops,
      level: levelOf(k, room, lengthMs), sync: syncOf(k, all, lengthMs), again: false });
  }
  out.sort((a, b) => (a.from ?? a.stretches[0].t0) - (b.from ?? b.stretches[0].t0));
  let nr = 0;
  for (const x of out) if (x.heard.length) { x.nr = ++nr; x.again = known.has(x.song); known.add(x.song); }
  return out;
}

const ORDINAL = ["", "first", "second", "third", "fourth", "fifth", "sixth"];
/** What was done with the song, in short sentences: what was left out, and where it was left. [] when it has no phrases and ran through. */
export function storyOf(strip, song) {
  if (!strip.heard.length) return ["not in the room"];
  const sections = sectionsOf(song), out = [], share = (s) => strip.heard.reduce((n, x) => n + Math.max(0, Math.min(x.to, s.to) - Math.max(x.from, s.from)), 0) / Math.max(1, s.to - s.from);
  const of = (s) => { const many = sections.filter((x) => x.kind === s.kind).length; return `the ${many > 1 && ORDINAL[s.nth] ? `${ORDINAL[s.nth]} ` : ""}${s.name.toLowerCase()}${[2, 3, 8].includes(s.kind) ? " part" : ""}`; };
  const between = sections.filter((s) => s.kind && s.from >= strip.first - 500 && s.to <= strip.last + 500 && s.to - s.from > 5000 && share(s) < 0.2);
  if (between.length) out.push(`skipped ${between.length > 2 ? `${between.length} sections` : between.map(of).join(" and ")}`);
  if (strip.last >= strip.lengthMs - 4000) out.push("to its end");
  else { const next = sections.find((s) => s.kind === 6 && s.from > strip.last - 2000), now = sections.findLast((s) => s.from <= strip.last - 2000); if (next) out.push(`left before ${of(next)}`); else if (now?.kind) out.push(`left in ${of(now)}`); }
  return out;
}
