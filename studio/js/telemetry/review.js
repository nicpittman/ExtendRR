/*
 * ExtendRR Studio, Telemetry: one mix step by step, and beside another one: an axis in beats, what the hands did in order, and every number
 * with the sentence that says how it was measured. It says what happened, never whether it was good. No page here.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { RULES, tempoStep } from "./mixes.js";
import { identity, songName } from "./numbers.js";
import { PHRASES, keyName } from "./session-file.js";
import { above, at, beatsBetween, placeAt, upTo } from "./timeline.js";
import { clock, place, plural, short, signed } from "./words.js";

export const ROOM = { beats: 32, seconds: 15 };      // shown before and after the mix
export const MOVE = { least: 0.12, restMs: 1200 };   // a knob that goes at least so far (1 = its whole way) is a move; so long at rest ends it
const ARRIVED = 0.9;                                 // of the highest place a fader has in the mix
const partName = (name, none) => (name === "Full" ? "full part" : name || none);      // "in its Full" is no English
const NEAR = 4;                                      // beats: closer to a part than this, and the part is what is told
const other = (d) => 3 - d;

/* ---- the axis: beats of the old song, after the mix those of the new one; seconds when a song has no beat grid ---- */
/** -> { unit, of(ms) -> beats or seconds since the mix began, ms(x) back again, from, to: the window, length: of the mix } */
export function axisOf(r, m, beats = m.beats !== null) {
  const line = r.line, x = line.decks[m.from.deck], y = line.decks[m.to.deck], count = (a, b) => (b <= a ? 0 : a >= m.end ? beatsBetween(y, a, b) ?? beatsBetween(x, a, b) : beatsBetween(x, a, b) ?? beatsBetween(y, a, b));
  const seconds = { unit: "seconds", of: (t) => (t - m.at) / 1000, ms: (v) => m.at + v * 1000, length: m.ms / 1000 };
  let axis = seconds;
  if (beats && m.beats !== null) {
    const a = Math.max(0, m.at - 120000), b = Math.min(line.end, m.end + 120000), cuts = new Set([a, m.at, m.end, b]);
    for (const s of [x.tempo, y.tempo]) for (let i = upTo(s.t, a); i < s.t.length && s.t[i] < b; i++) cuts.add(s.t[i]);
    const times = [...cuts].sort((p, q) => p - q), sums = [0]; for (let i = 1; i < times.length; i++) { const n = count(times[i - 1], times[i]); if (!(n > 0)) { sums.length = 0; break; } sums.push(sums[i - 1] + n); }
    const between = (v, from, to) => { const i = Math.max(1, Math.min(from.length - 1, upTo(from, v))), share = (v - from[i - 1]) / (from[i] - from[i - 1] || 1); return to[i - 1] + share * (to[i] - to[i - 1]); };
    if (sums.length > 1) { const zero = between(m.at, times, sums); axis = { unit: "beats", of: (t) => between(t, times, sums) - zero, ms: (v) => between(v + zero, sums, times), length: between(m.end, times, sums) - zero }; }
  }
  const room = ROOM[axis.unit]; return { ...axis, from: Math.max(axis.of(0), -room), to: Math.min(axis.of(line.end), axis.length + room) };
}

/* ---- the hands ---- */
/** Moves of one knob that begin after a and not after b: [{ from, to, was, now }]. One that comes back to where it was before it rested is told by its farthest place (`far`). */
export function movesOf(s, a, b, otherwise = 0) {
  const out = []; let open = null;
  const close = () => { if (!open) return; const far = Math.abs(open.high - open.was) >= Math.abs(open.low - open.was) ? open.high : open.low; if (Math.abs(open.now - open.was) >= MOVE.least) out.push({ from: open.from, to: open.to, was: open.was, now: open.now }); else if (Math.abs(far - open.was) >= MOVE.least) out.push({ from: open.from, to: open.to, was: open.was, now: open.now, far }); open = null; };
  for (let i = upTo(s.t, a); i < s.t.length; i++) {
    const t = s.t[i], v = s.v[i], was = i ? s.v[i - 1] : otherwise; if (open && t - open.to > MOVE.restMs) close();
    if (!open) { if (t > b) break; open = { from: t, to: t, was, now: v, high: v, low: v }; } else Object.assign(open, { to: t, now: v, high: Math.max(open.high, v), low: Math.min(open.low, v) });
  }
  close(); return out;
}

const KNOBS = [["low", "LOW"], ["mid", "MID"], ["hi", "HI"], ["color", "COLOR"]];
const percent = (v) => `${Math.round(v * 100)} %`, turned = (v) => (Math.abs(v - 0.5) <= 0.03 ? "12 o'clock" : v <= 0.02 ? "all the way down" : v >= 0.98 ? "all the way up" : `${signed((v - 0.5) * 200)} %`);
const crossed = (v) => (v <= 0.02 ? "the left end" : v >= 0.98 ? "the right end" : Math.abs(v - 0.5) <= 0.03 ? "the middle" : `${Math.abs(Math.round((v - 0.5) * 200))} % to the ${v < 0.5 ? "left" : "right"}`);
const took = (axis, a, b) => { const n = axis.of(b) - axis.of(a); return n < 0.75 ? "at once" : `over ${axis.unit === "beats" ? plural(Math.round(n), "beat") : plural(Math.round(n), "second")}`; };

/** Beats from the beginning of the nearest part (phrase) of a song to a place in it, - = before it: { beats, name } or null. */
export function nearPhrase(song, p) {
  if (!song?.phrases.length || !(song.bpm > 0) || p === null) return null;
  const x = song.phrases.reduce((best, q) => (Math.abs(q.ms - p) < Math.abs(best.ms - p) ? q : best)); return { beats: Math.round(((p - x.ms) * song.bpm) / 60000), name: PHRASES[x.kind] ?? "" };
}

/** Everything that happened around the mix, in order: [{ t, x (on the axis), deck or 0, kind, text }]. kind: mix, fader, eq, color, fx, beat, deck. */
export function stepsOf(r, m, axis) {
  const { line } = r, a = axis.ms(axis.from), b = axis.ms(axis.to), out = [], add = (t, deck, kind, text) => { if (t >= a && t <= b) out.push({ t, x: axis.of(t), deck, kind, text }); };
  add(m.at, 0, "mix", m.begun ? "The recording starts here. Both songs are audible" : "Both songs are audible from here"); add(m.end, 0, "mix", m.unfinished ? "The recording ends here" : `Only deck ${m.to.deck} is audible from here`);
  if (m.bass?.swapped) add(m.bass.at, 0, "mix", `Deck ${m.to.deck} has the bass from here`);
  for (const side of [m.from, m.to]) {
    const d = side.deck, k = line.decks[d], from = Math.max(a, side.load.from), to = Math.min(b, side.load.to ?? line.end), each = (s, otherwise, tell) => { for (const x of movesOf(s, from, to, otherwise)) tell(x); };
    each(k.fader, 0, (x) => add(x.from, d, "fader", x.far === undefined ? `Fader from ${percent(x.was)} to ${percent(x.now)}, ${took(axis, x.from, x.to)}` : `Fader to ${percent(x.far)} and back, ${took(axis, x.from, x.to)}`));
    for (const [key, name] of KNOBS) each(k[key], 0.5, (x) => add(x.from, d, key === "color" ? "color" : "eq", x.far === undefined ? `${name} to ${turned(x.now)}, ${took(axis, x.from, x.to)}` : `${name} to ${turned(x.far)} and back, ${took(axis, x.from, x.to)}`));
    const flips = (s, on, off, kind) => { for (let i = upTo(s.t, from); i < s.t.length && s.t[i] <= to; i++) { const text = s.v[i] ? on(s.t[i]) : off(s.t[i]); if (text) add(s.t[i], d, kind, text); } };
    flips(k.play, (t) => { const p = placeAt(k, side.load, t); return p === null ? "Starts" : `Starts at ${place(p)}`; }, () => "Stops", "deck"); flips(k.looping, () => "Loop on", () => "Loop off", "deck"); flips(k.sync, () => "SYNC on", () => "SYNC off", "beat");
  }
  /* what the crossfader leaves of a deck: the same all through a move = it is switched off for this deck, or the move was too small to matter */
  const idle = (x) => [1, 2].every((d) => { const k = line.decks[d], left = []; for (const t of [x.from - 1, ...line.crossFader.t.filter((q) => q >= x.from && q <= x.to)]) { const open = at(k.fader, t); if (open > 0.05) left.push(at(k.hand, t) / open); } return left.length > 1 && Math.max(...left) - Math.min(...left) < 0.03; });
  for (const x of movesOf(line.crossFader, a, b, 0.5)) add(x.from, 0, "fader", `Crossfader to ${crossed(x.far ?? x.now)}${x.far === undefined ? "" : " and back"}, ${took(axis, x.from, x.to)}${idle(x) ? ": no change in the sound" : ""}`);
  for (const c of m.corrections) add(c.from, c.deck, "beat", `Beats moved by ${c.by.map((x) => (x === "jog" ? "the jog wheel" : "the tempo slider")).join(" and ")}`);
  for (const p of above(line.beatFx, 0.5, line.end)) { if (p.to - p.from < 300) continue; add(p.from, 0, "fx", `Beat FX on, for ${axis.unit === "beats" ? plural(Math.max(1, Math.round(axis.of(p.to) - axis.of(p.from))), "beat") : plural(Math.max(1, Math.round((p.to - p.from) / 1000)), "second")}`); }
  const order = { mix: 0 }; return out.sort((p, q) => p.t - q.t || (order[p.kind] ?? 1) - (order[q.kind] ?? 1) || p.deck - q.deck);
}

/* ---- the numbers ---- */
/** From the moment a song can be heard until its fader has arrived (up), or from where it left its place until the song is gone (down). In ms, or null. */
export function fade(r, m, side, up) {
  const s = r.line.decks[side.deck].hand, a = m.at, b = m.end; let top = at(s, a); for (let i = upTo(s.t, a); i < s.t.length && s.t[i] <= b; i++) top = Math.max(top, s.v[i]); if (!(top > 0.05)) return null;
  const runs = above(s, top * ARRIVED - 1e-6, r.line.end).filter((x) => x.to > a && x.from <= b); if (!runs.length) return null;
  return up ? Math.max(0, runs[0].from - a) : Math.max(0, b - Math.min(b, runs.at(-1).to));
}

const HOW = {
  length: "The time in which both songs are audible.", left: "Position in the old song when the new song was first audible: beats from the start of the nearest part. The parts are rekordbox's phrases, or the parts that ExtendRR found from the sound (Full, Break, Build).", came: "The same for the new song.",
  up: "From the first moment the new song is audible until its fader and the crossfader are at 90 % of their highest position in this mix.", down: "From the moment the fader of the old song drops below 90 % of its highest position until the song is no longer audible.",
  bass: "The moment when the bass comes only from the new song and stays there. A song has bass when fader, TRIM and LOW let more than 30 % of it through.", both: "The time in which the bass of both songs was audible.",
  tempo: "The original tempos of the songs, without the slider. Half and double tempo count as the same.", heard: "The tempo in the room: the old song at the start of the mix, the new song at the end.", key: "Steps on the key wheel. 1A and 12A are neighbours, and so are 8A and 8B.",
  apart: "The median of all values in the mix, measured with the two beat grids. An inaccurate grid changes the result.", most: "The largest of these values.", corrected: "Corrections while both songs were audible: with the jog wheel, or with the TEMPO slider without SYNC. Moves less than 2 seconds apart count as one.",
  sync: "The part of the mix in which SYNC was on.", phrases: "In the middle of the mix: beats between the starts of the parts of both songs, counted in 32. 0 means aligned.", ready: "From loading the new song until it is audible.",
  moves: "Moves of faders, crossfader, EQ and COLOR in the mix: at least an eighth of the full range. A pause of 1.2 seconds ends a move.",
};
/**
 * [{ id, name, value, note, how, n (what can be compared, or null), unit, words: [more, less] }]. A number that is not known says so;
 * one that this mix cannot have is not in the list.
 */
export function numbersOf(r, m, axis = axisOf(r, m)) {
  const out = [], beats = axis.unit === "beats", span = (ms, a = m.at) => (ms === null ? null : beats ? Math.max(0, axis.of(a + ms) - axis.of(a)) : ms / 1000), amount = (n) => plural(Math.round(n), axis.unit.slice(0, -1));
  const add = (id, name, value, { note = "", n = null, unit = "", words = ["more", "less"] } = {}) => out.push({ id, name, value, note, how: HOW[id], n: n === null || !Number.isFinite(n) ? null : n, unit, words }), timed = (id, name, n, words, note, none) => (n === null ? add(id, name, "not known", { note }) : add(id, name, none && Math.round(n) === 0 ? none : amount(n), { n, unit: axis.unit, words, note }));
  const old = r.line.songs.get(m.from.song), fresh = r.line.songs.get(m.to.song), b = m.bass, bars = Math.round(axis.length) / 4;
  timed("length", "Length", axis.length, ["longer", "shorter"], beats ? `${bars >= 1 && Number.isInteger(bars) ? `${plural(bars, "bar")}, ` : ""}${plural(Math.round(m.ms / 1000), "second")}` : "a song without a beat grid");
  for (const [id, name, side, song] of [["left", "Old song at the start", m.from, old], ["came", "New song at the start", m.to, fresh]]) {
    const x = nearPhrase(song, side.from), where = side.from === null ? "" : `at ${place(side.from)}`;
    const part = x && Math.abs(x.beats) > NEAR && side.phraseFrom ? partName(PHRASES[side.phraseFrom]) : "", next = x ? partName(x.name, x.beats < 0 ? "next part" : "part") : "", by = x ? `${plural(Math.abs(x.beats), "beat")} ${x.beats < 0 ? "before" : "into"} ${part && x.beats > 0 ? "it" : `its ${next}`}` : "";
    if (!x) add(id, name, side.from === null ? "not known" : place(side.from), { note: "a song without phrases" }); else if (part) add(id, name, `in its ${part}`, { note: `${where}, ${by}` }); else add(id, name, x.beats === 0 ? `on its ${next}` : by, { note: where });
  }
  timed("up", "New song up", span(fade(r, m, m.to, true)), ["slower", "faster"], "", "at once"); const down = fade(r, m, m.from, false); timed("down", "Old song down", down === null ? null : beats ? axis.length - axis.of(m.end - down) : down / 1000, ["slower", "faster"], "", "at once");
  if (!b) add("bass", "Bass changed", "not known"); else if (!b.swapped) add("bass", "Bass changed", b.togetherBeats >= 1 ? "not by LOW" : "by the faders", { note: b.togetherBeats >= 1 ? "both basses ran together until a fader ended it" : "" }); else timed("bass", "Bass changed", Math.max(0, axis.of(b.at)), ["later", "earlier"], `after the start, the swap took ${amount(Math.max(1, beats ? b.took : (b.took * m.ms) / 1000 / (m.beats || 1)))}`);
  if (b && beats) timed("both", "Both basses", b.togetherBeats, ["longer", "shorter"], "", "never together");
  if (m.tempo) add("tempo", "Tempo of the songs", Math.abs(m.tempo.percent) < 0.05 ? "the same" : `${signed(m.tempo.percent, 1)} %`, { note: `${m.tempo.before.toFixed(1)} to ${m.tempo.after.toFixed(1)} BPM` }); else add("tempo", "Tempo of the songs", "not known", { note: "a song without a beat grid" });
  if (m.heard) add("heard", "Tempo in the room", `${m.heard.before.toFixed(1)} to ${m.heard.after.toFixed(1)}`, { note: Math.abs(m.heard.percent) < 0.05 ? "BPM, no change" : `BPM, ${signed(m.heard.percent, 1)} %` });
  if (m.key) add("key", "Key", `${keyName(old.key)} to ${keyName(fresh.key)}`, { note: m.key.steps === 0 ? "the same key" : m.key.relative ? "its relative key" : `${plural(m.key.steps, "step")} apart`, n: m.key.steps, unit: "steps", words: ["further", "closer"] }); else add("key", "Key", "not known", { note: "a song without a key" });
  if (m.apart.loose) add("apart", "Beats apart", "not matched", { note: `the tempos were ${m.apart.loose.toFixed(1)} % apart, so the beats drifted apart` });
  else if (m.apart.typical === null) add("apart", "Beats apart", "not known", { note: "not enough data: no beat grid, a loop or SLIP" });
  else { add("apart", "Beats apart", `${Math.round(m.apart.typical)} ms`, { note: plural(m.apart.n, "reading"), n: m.apart.typical, unit: "ms", words: ["further", "closer"] }); add("most", "Beats apart at most", `${Math.round(m.apart.most)} ms`, { n: m.apart.most, unit: "ms", words: ["further", "closer"] }); }
  add("corrected", "Beats moved by hand", m.corrections.length ? plural(m.corrections.length, "time") : "never", { n: m.corrections.length, unit: "times" });
  add("sync", "SYNC", m.sync.by === "hand" ? "never on" : m.sync.before !== null ? "off" : m.sync.share < 0.01 ? "for a moment" : `${Math.round(m.sync.share * 100)} % of the mix`, { note: m.sync.before !== null ? "it was on before the mix" : m.sync.decks.length ? `on deck ${m.sync.decks.join(" and ")}` : "", n: m.sync.by === "hand" ? 0 : m.sync.share * 100, unit: "%" });
  if (m.off !== null) add("phrases", "Parts of both songs", m.off === 0 ? "aligned" : `${plural(m.off, "beat")} off`, { n: m.off, unit: "beats", words: ["further", "closer"] });
  const inside = [m.from, m.to].flatMap((side) => { const k = r.line.decks[side.deck]; return [[k.fader, 0], ...KNOBS.map(([key]) => [k[key], 0.5])]; }), moves = [...inside, [r.line.crossFader, 0.5]].reduce((n, [s, v]) => n + movesOf(s, m.at - 1, m.end, v).length, 0);
  add("moves", "Control moves", moves ? plural(moves, "time") : "none", { n: moves, unit: "times" });
  add("ready", "New song on its deck", clockLike(m.ready), { note: "before it could be heard", n: m.ready / 1000, unit: "seconds", words: ["longer", "shorter"] });
  return out;
}
const clockLike = (ms) => (ms < 90000 ? plural(Math.round(ms / 1000), "second") : `${place(ms)} minutes`);

/** How the first differs from the second, in words that do not judge: "8 beats longer", "the same", or "" when it cannot be said. */
export function difference(one, two) {
  if (!one || !two || one.n === null || two.n === null || one.unit !== two.unit) return "";
  const by = Math.round(one.n) - Math.round(two.n), unit = one.unit, n = Math.abs(by); if (!by) return "the same";
  if (unit === "times") return `${n} ${by > 0 ? "more" : "fewer"}`; if (unit === "%") return by > 0 ? "more of the mix" : "less of the mix";      // "2 times less" and "69 % more" say something else
  return `${unit === "ms" ? `${n} ${unit}` : plural(n, unit === "steps" ? "step" : unit.slice(0, -1))} ${one.words[by > 0 ? 0 : 1]}`;
}
/** Two mixes line by line: [{ id, name, how, one, two (a number of numbersOf or null), by }]. The axis of both must have the same unit. */
export function sideBySide(one, two) {
  const ids = [...new Set([...one, ...two].map((x) => x.id))], find = (list, id) => list.find((x) => x.id === id) ?? null, order = Object.keys(HOW);
  return ids.sort((a, b) => order.indexOf(a) - order.indexOf(b)).map((id) => { const p = find(one, id), q = find(two, id), x = p ?? q; return { id, name: x.name, how: x.how, one: p, two: q, by: difference(p, q) }; });
}

/* ---- which mixes there are ---- */
/** The name of a mix on the page: it stays the same when the sessions are sorted anew. */
export const mixId = (r, index) => `${r.id}.${index}`;
/** All mixes of the sessions: [{ id, session (its place in the list), index (of the change), m, r, at, title, names: [old, new] }]. */
export function allMixes(sessions) {
  return sessions.flatMap((r, session) => r.changes.map((m, index) => ({ m, index })).filter(({ m }) => m.kind === "mix" && !m.during).map(({ m, index }) => { const names = [m.from, m.to].map((side) => songName(r.line.songs.get(side.song), side.song)); return { id: mixId(r, index), session, index, m, r, names, title: `${clock(m.at, true)}  ${short(names[0], 30)} to ${short(names[1], 30)}` }; }));
}
/** Mixes that are worth putting beside this one, the closest relation first: [{ mix, why }], each mix once. */
export function besides(list, mix, most = 5) {
  const id = (x, side) => identity(x.r.line.songs.get(x.m[side].song)), out = [], add = (x, why) => { if (x && x !== mix && !out.some((y) => y.mix === x)) out.push({ mix: x, why }); }, rest = list.filter((x) => x !== mix), from = id(mix, "from"), to = id(mix, "to");
  if (from && to) for (const x of rest) if (id(x, "from") === from && id(x, "to") === to) add(x, "the same two songs");
  if (from && to) for (const x of rest) if (id(x, "from") === to && id(x, "to") === from) add(x, "the same songs in the other order");
  if (to) for (const x of rest) if (id(x, "to") === to) add(x, "into the same song");
  if (from) for (const x of rest) if (id(x, "from") === from) add(x, "out of the same song");
  const here = list.filter((x) => x.session === mix.session), k = here.indexOf(mix); add(here[k - 1], "the one before"); add(here[k + 1], "the one after");
  return out.slice(0, most);
}

/* ---- what the drawing needs ---- */
/** A knob as the hand moves it: points [ms, value], slanted while it moves, level while it rests. */
export function wayOf(s, a, b, otherwise = 0) {
  const out = [[a, at(s, a, otherwise)]];
  for (let i = upTo(s.t, a); i < s.t.length && s.t[i] <= b; i++) { if (s.t[i] - out.at(-1)[0] > 400) out.push([s.t[i] - 100, out.at(-1)[1]]); out.push([s.t[i], s.v[i]]); }
  out.push([b, out.at(-1)[1]]); return out;
}
/** Where a deck has this song in the window, and the parts of the song that ran there: { from, to, parts: [{ from, to, kind, name }] }, times in ms. */
export function sideOf(r, m, side, axis) {
  const k = r.line.decks[side.deck], song = r.line.songs.get(side.song), a = Math.max(axis.ms(axis.from), side.load.from), b = Math.min(axis.ms(axis.to), side.load.to ?? r.line.end), parts = [];
  for (const run of above(k.play, 0.5, r.line.end)) {
    const from = Math.max(a, run.from), to = Math.min(b, run.to), step = Math.max(50, (b - a) / 600); if (to <= from) continue;
    for (let t = from; t < to; t += step) { const p = placeAt(k, side.load, t); let kind = 0; if (song?.phrases.length && p !== null) for (const x of song.phrases) if (x.ms <= p + 100) kind = x.kind; const last = parts.at(-1); if (last && last.kind === kind && last.to >= t - step - 1) last.to = Math.min(to, t + step); else parts.push({ from: t, to: Math.min(to, t + step), kind }); }
  }
  return { k, song, from: a, to: b, name: songName(song, side.song), parts: parts.map((p) => ({ ...p, name: PHRASES[p.kind] ?? "" })) };
}
/** Tempo of a deck against the old song at the start of the mix, in percent; half and double count as the same. */
export function tempoWay(r, m, side, from, to) {
  const k = r.line.decks[side.deck], zero = at(r.line.decks[m.from.deck].tempo, m.at) || at(r.line.decks[other(m.from.deck)].tempo, m.at); if (!(zero > 0)) return [];
  return wayOf(k.tempo, from, to).filter(([, v]) => v > 0).map(([t, v]) => [t, tempoStep(zero, v).percent]);
}
export const EDGE = RULES.bass;
