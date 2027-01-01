/*
 * ExtendRR Studio, Telemetry: the records of a session as things that can be asked: what was on a deck at a time, how
 * loud, where in the song, at what tempo. Times are ms since the session began. No page here.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { KIND, KNOB, NOTE, PHRASES, STATE, deckOf, kindOf, signed16, valueOf } from "./session-file.js";
import { through } from "./curves.js";

/** Values that hold until the next one: { t: [ms], v: [value] }. */
export const steps = () => ({ t: [], v: [] });
const push = (s, t, v) => { const n = s.t.length; if (n && s.v[n - 1] === v) return; if (n && s.t[n - 1] === t) s.v[n - 1] = v; else { s.t.push(t); s.v.push(v); } };
/** How many of the sorted times are not later than t. */
export function upTo(times, t) {
  let a = 0, b = times.length;
  while (a < b) { const m = (a + b) >> 1; if (times[m] <= t) a = m + 1; else b = m; }
  return a;
}
export const at = (s, t, otherwise = 0) => { const i = upTo(s.t, t); return i ? s.v[i - 1] : otherwise; };

const DECKS = [1, 2];
export const HEARD = 0.05;                 // of what TRIM at 12 o'clock and open faders let through

/**
 * session (readSession) -> timeline. decks[1] and decks[2]: loads [{ from, to, song }] (number of a song; `to` is null while
 * it is still there), level, bass (0..1 and more), hand (the channel fader and
 * what the cross fader leaves of it, 0..1), fader, hi, mid, low, color, colorFx, play, looping, sync, master, tempo (BPM), places, turns, rates,
 * jumps (v = the place it left), keys (presses only, v = the key's number). keys of the whole player: line.keys.
 * beats: { t, apart (1/1000 beat, + = deck 2 is ahead) }, only the reliable ones. known: [{ from, to }]: when it was recording.
 */
export function buildTimeline(session) {
  const deck = () => ({ loads: [], level: steps(), bass: steps(), fader: steps(), hi: steps(), mid: steps(), low: steps(), color: steps(), colorFx: steps(), hand: steps(), play: steps(), looping: steps(), sync: steps(), master: steps(), tempo: steps(), rate: steps(), loop: steps(),
    places: { t: [], v: [] }, turns: { t: [], v: [] }, jumps: { t: [], v: [] }, keys: { t: [], v: [] }, slides: [], knobs: { [KNOB.FADER]: 0, [KNOB.TRIM]: 0.5, [KNOB.LOW]: 0.5 }, state: 0, on: false });
  const decks = { 1: deck(), 2: deck() }, beats = { t: [], apart: [] }, known = [], crossFader = steps(), beatFx = steps(), beatFxKind = steps(), keys = { t: [], v: [] };
  let cross = 0.5, curves = 0x2100, from = session.n ? 0 : null, last = 0;

  const sound = (t, d) => {
    const k = decks[d], level = k.on && k.state & STATE.PLAY ? through(k.knobs[KNOB.FADER], k.knobs[KNOB.TRIM], cross, curves, d) : 0;
    push(k.level, t, level);
    push(k.bass, t, level * Math.min(1, k.knobs[KNOB.LOW] / 0.5));
    push(k.hand, t, k.knobs[KNOB.FADER] * Math.min(1, through(1, 0.5, cross, curves, d)));
  };
  const end = (t) => {                     // from here on nothing is known
    if (from === null) return;
    known.push({ from, to: t });
    from = null;
    for (const d of DECKS) { const k = decks[d]; k.on = false; k.state = 0; sound(t, d); const load = k.loads.at(-1); if (load && load.to === null) { load.to = t; load.cut = true; } push(k.play, t, 0); }
  };

  for (let i = 0; i < session.n; i++) {
    const t = session.ms[i], v = session.v[i], kind = kindOf(v), d = deckOf(v), x = valueOf(v), k = decks[d];
    last = Math.max(last, t);
    if (kind === KIND.NOTE) {
      const what = x & 255;
      if (what === NOTE.FULL || what === NOTE.OFF) end(t);
      if (what === NOTE.ON && from === null) from = t;
      continue;
    }
    if (from === null) from = t;
    if (kind === KIND.KNOB && (x & 255) === KNOB.CROSS) { cross = (x >> 8) / 1000; push(crossFader, t, cross); for (const e of DECKS) sound(t, e); continue; }
    if (kind === KIND.CURVES) { curves = x; for (const e of DECKS) sound(t, e); continue; }
    if (kind === KIND.BEAT) { if (x >> 16 & 1) { beats.t.push(t); beats.apart.push(signed16(x)); } continue; }
    if (kind === KIND.BEAT_FX) { push(beatFx, t, x >> 8 & 1); push(beatFxKind, t, x & 255); continue; }
    if (kind === KIND.KEY) { if (!(x >> 16 & 15)) { const to = k ? k.keys : keys; to.t.push(t); to.v.push(x & 0xffff); } continue; }
    if (!k) continue;                      // a deck of the mod's own: not known here yet
    if (kind === KIND.KNOB) {
      const which = x & 255, position = (x >> 8) / 1000;
      const line = { [KNOB.FADER]: k.fader, [KNOB.HI]: k.hi, [KNOB.MID]: k.mid, [KNOB.LOW]: k.low, [KNOB.COLOR]: k.color }[which];
      if (line) push(line, t, position);
      if (!(which in k.knobs)) continue;
      k.knobs[which] = position;
      sound(t, d);
    } else if (kind === KIND.LOAD) {
      const load = k.loads.at(-1);
      if (load && load.to === null) load.to = t;
      if (x) k.loads.push({ from: t, to: null, song: x });
      k.on = x !== 0;
      k.state = 0;
      push(k.play, t, 0); push(k.looping, t, 0);
      sound(t, d);
    } else if (kind === KIND.STATE) {
      k.state = x;
      push(k.play, t, x & STATE.PLAY ? 1 : 0); push(k.looping, t, x & STATE.LOOP ? 1 : 0); push(k.sync, t, x & STATE.SYNC ? 1 : 0); push(k.master, t, x & STATE.MASTER ? 1 : 0);
      sound(t, d);
    } else if (kind === KIND.COLOR_FX) push(k.colorFx, t, x & 255);
    else if (kind === KIND.PLACE) { k.places.t.push(t); k.places.v.push(x); } else if (kind === KIND.TEMPO) push(k.tempo, t, x / 100);
    else if (kind === KIND.LOOP) push(k.loop, t, x);
    else if (kind === KIND.JUMP) { k.jumps.t.push(t); k.jumps.v.push(x); }
    else if (kind === KIND.RATE) { push(k.rate, t, signed16(x) / 10000); k.slides.push({ t, sync: (k.state & STATE.SYNC) !== 0 }); }
    else if (kind === KIND.TURN && signed16(x)) { k.turns.t.push(t); k.turns.v.push(signed16(x)); }
  }
  const stop = session.complete && !session.endedFull ? Math.max(last, session.lengthMs) : last;
  end(stop);
  return { decks, beats, known, crossFader, beatFx, beatFxKind, keys, end: stop, songs: session.songs };
}

/** Stretches in which a step value is above a limit: [{ from, to }]. */
export function above(s, limit, end) {
  const out = [];
  for (let i = 0; i < s.t.length; i++) {
    const on = s.v[i] > limit, open = out.at(-1);
    if (on && (!open || open.to !== null)) out.push({ from: s.t[i], to: null });
    if (!on && open && open.to === null) open.to = s.t[i];
  }
  if (out.length && out.at(-1).to === null) out.at(-1).to = end;
  return out.filter((r) => r.to > r.from);
}

/** How many beats a deck played or would have played from a to b. null = its tempo is not known. */
export function beatsBetween(deck, a, b) {
  let sum = 0, i = upTo(deck.tempo.t, a), t = a, bpm = i ? deck.tempo.v[i - 1] : deck.tempo.v[0];
  if (!(bpm > 0)) return null;
  for (; i < deck.tempo.t.length && deck.tempo.t[i] < b; i++) { sum += (deck.tempo.t[i] - t) * bpm; t = deck.tempo.t[i]; bpm = deck.tempo.v[i] || bpm; }
  return (sum + (b - t) * bpm) / 60000;
}

/** Place in the deck's song at a time, in ms, or null. In a loop it can be wrong by up to the loop's length. */
export function placeAt(deck, load, time) {
  const i = upTo(deck.places.t, time) - 1;
  if (i < 0 || deck.places.t[i] < load.from) return null;
  const move = (a, b) => {                 // only while it plays
    let sum = 0;
    for (let k = upTo(deck.play.t, a) - 1, t = a; t < b; k++) { const to = Math.min(b, deck.play.t[k + 1] ?? Infinity); if (deck.play.v[k]) sum += to - t; t = to; }
    return sum * (1 + at(deck.rate, a));
  };
  const t0 = deck.places.t[i], t1 = deck.places.t[i + 1] ?? null, on = deck.places.v[i] + move(t0, time);
  if (!at(deck.looping, time) || t1 === null || t1 > (load.to ?? Infinity) || deck.places.v[i + 1] >= deck.places.v[i] + move(t0, t1) - 200) return on;
  return time - t0 < t1 - time ? on : Math.max(0, deck.places.v[i + 1] - move(time, t1));
}

/** The song's phrase at a place: a number of PHRASES, or 0 when the song has none. */
export function phraseAt(song, place) {
  if (!song?.phrases.length || place === null) return 0;
  let kind = song.phrases[0].kind;
  for (const p of song.phrases) if (p.ms <= place + 250) kind = p.kind;       // a fader that goes up a moment before a phrase means that phrase
  return kind < PHRASES.length ? kind : 0;
}
