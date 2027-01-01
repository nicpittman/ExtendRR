/*
 * ExtendRR Studio, Telemetry: made-up sessions. A script says what the hands do; a small player writes down the same records
 * as the recorder would (source/src/mods/telemetry/telemetry.c), as the bytes of a real file. For the tests, whose right
 * answers are in the script, and for trying the page without a file. No page here.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { KIND, KNOB, NOTE, STATE, crc32 } from "./session-file.js";

const STEP = 50;                           // ms, as the recorder while something plays
const word = (kind, deck, value) => (kind | (deck << 5) | ((value & 0xffffff) << 8)) >>> 0;

export function random(seed) { let s = seed >>> 0 || 1; return () => { s ^= s << 13; s ^= s >>> 17; s ^= s << 5; s >>>= 0; return s / 4294967296; }; }

/* low, mid and high of a kind of section, as a whole evening of house music would have them */
const SOUND = [[95, 60, 35], [105, 18, 34], [70, 75, 58], [12, 70, 22], [98, 52, 36], [48, 66, 30], [128, 74, 62], [104, 22, 32]];
/** 400 columns of low, mid and high for a made-up song: its sections, a build-up before each chorus, and some unrest. */
export function madeUpWave({ bpm, lengthMs, phrases }, seed) {
  const rnd = random(seed * 7919 + 13), out = [], n = 400, beatOf = (i) => ((i + 0.5) / n) * (lengthMs / 60000) * (bpm || 120), swing = 3 + rnd() * 4;
  for (let i = 0; i < n; i++) {
    const beat = beatOf(i), k = phrases.findLastIndex((p) => p[0] <= beat), kind = k < 0 ? 0 : phrases[k][1], next = phrases[k + 1], into = next ? (beat - (k < 0 ? 0 : phrases[k][0])) / (next[0] - (k < 0 ? 0 : phrases[k][0])) : 0;
    const build = kind === 2 || (kind === 3 && next?.[1] === 6) ? 0.55 + 0.55 * into : 1, bar = Math.floor(beat / 16), wave = 1 + 0.09 * Math.sin(bar * swing) + 0.07 * (rnd() - 0.5) * 2, dip = beat % 32 > 30 && kind !== 3 ? 0.62 : 1;
    SOUND[kind < 8 ? kind : 0].forEach((v, b) => out.push(Math.max(2, Math.min(255, Math.round(v * wave * (b ? build * (1 + (rnd() - 0.5) * 0.35) : dip * (kind === 2 ? 1 - 0.7 * into * (next?.[1] === 6 ? 1 : 0) : 1)))))));
  }
  return out;
}

export class MadeUpSession {
  constructor({ id = 1, curves = 0 } = {}) { this.id = id; this.curves = curves; this.songs = []; this.todo = []; this.records = []; }

  /** song: { title, artist, file, bpm, key (1..24), lengthMs, phrases: [[beat, kind]], wave: true = a made-up waveform } -> its number */
  song({ title = "", artist = "", file = "a.mp3", bpm = 0, key = 0, lengthMs = 300000, phrases = [], wave = false }) {
    this.songs.push({ title, artist, file, bpm, key, lengthMs, phrases, wave });
    return this.songs.length;
  }
  add(t, run) { this.todo.push({ t, n: this.todo.length, run }); return this; }
  load(t, d, song) { return this.add(t, (p) => p.load(d, song)); }
  play(t, d, place = null) { return this.add(t, (p) => { const k = p.deck[d]; if (place !== null) k.place = place; k.play = 1; k.touched = true; }); }
  stop(t, d) { return this.add(t, (p) => { p.deck[d].play = 0; }); }
  /** which: KNOB.*; deck 0 for the cross fader; over: ms the hand takes */
  turn(t, d, which, to, over = 0) { return this.add(t, (p) => { p.hands = p.hands.filter((h) => h.d !== d || h.which !== which); p.hands.push({ d, which, to, from: p.knob[d][which].is, t, over }); }); }
  fader(t, d, to, over) { return this.turn(t, d, KNOB.FADER, to, over); }
  low(t, d, to, over) { return this.turn(t, d, KNOB.LOW, to, over); }
  cross(t, to, over) { return this.turn(t, 0, KNOB.CROSS, to, over); }
  /** a key pressed and let go: its number, see read_session.py */
  key(t, d, id) { return this.add(t, (p) => p.put(KIND.KEY, d, id | (d << 20))).add(t + 100, (p) => p.put(KIND.KEY, d, id | (d << 20) | (2 << 16))); }
  jump(t, d, place) { return this.add(t, (p) => { const k = p.deck[d]; p.put(KIND.JUMP, d, k.place); k.place = place; k.touched = true; }); }
  loop(t, d, length) { return this.add(t, (p) => { const k = p.deck[d]; k.loop = length ? { from: k.place, length } : null; if (length) p.put(KIND.LOOP, d, length); }); }
  /** a nudge: the song moves by ms */
  jog(t, d, ms) { return this.add(t, (p) => { p.deck[d].place += ms; p.put(KIND.TURN, d, Math.round(ms * 3) & 0xffff); }); }
  rate(t, d, percent) { return this.add(t, (p) => { p.deck[d].rate = percent / 100; }); }
  sync(t, d, on) { return this.add(t, (p) => { p.deck[d].sync = on; }); }
  note(t, what) { return this.add(t, (p) => { if (what === NOTE.ON) { for (const d of [1, 2]) p.deck[d].said = {}; p.on = true; } p.put(KIND.NOTE, 0, what); if (what === NOTE.OFF || what === NOTE.FULL) p.on = false; }); }

  /** Plays the script to its end -> the records. */
  run(end) {
    const knob = (is) => ({ is, said: null, wrote: 0, last: is, moved: 0 });
    const player = {
      t: 0, on: true, hands: [], out: [],
      knob: { 0: { [KNOB.CROSS]: knob(0.5) }, 1: { 1: knob(0), 2: knob(0.5), 3: knob(0.5), 4: knob(0.5), 5: knob(0.5), 6: knob(0.5) }, 2: { 1: knob(0), 2: knob(0.5), 3: knob(0.5), 4: knob(0.5), 5: knob(0.5), 6: knob(0.5) } },
      deck: { 1: { song: 0, said: {} }, 2: { song: 0, said: {} } },
      put(kind, d, value) { if (this.on) this.out.push([this.t, word(kind, d, value)]); },
      load(d, song) { this.deck[d] = { song, place: 0, play: 0, rate: this.deck[d].rate ?? 0, sync: false, loop: null, said: {} }; },
    };
    const todo = [...this.todo].sort((a, b) => a.t - b.t || a.n - b.n);
    player.put(KIND.CURVES, 0, this.curves);
    for (let i = 0; player.t <= end; player.t += STEP) {
      for (; i < todo.length && todo[i].t <= player.t; i++) todo[i].run(player);
      this.#hands(player);
      for (const d of [1, 2]) this.#deck(player, d);
      this.#beats(player);
    }
    this.records = player.out;
    this.lengthMs = end;
    return this;
  }
  #hands(p) {
    if (p.hands.length || !p.t) p.moved = p.t;
    if (p.t - p.moved > 600) return;       // every knob rests, and has been written where it rests
    for (const h of p.hands) p.knob[h.d][h.which].is = h.over ? h.from + (h.to - h.from) * Math.min(1, (p.t - h.t) / h.over) : h.to;
    p.hands = p.hands.filter((h) => p.t < h.t + h.over);
    for (const d of [0, 1, 2]) for (const [which, k] of Object.entries(p.knob[d])) {      // tc_knob_feed
      const now = Math.round(k.is * 1000), by = Math.abs(now - k.said);
      if (now !== k.last) { k.last = now; k.moved = p.t; }
      const rests = p.t - k.moved >= 300 && (by >= 4 || now === 0 || now === 1000);
      if (k.said !== null && (!by || p.t - k.wrote < 100 || (by < 16 && !rests))) continue;
      k.said = now; k.wrote = p.t;
      p.put(KIND.KNOB, d, Number(which) | (now << 8));
    }
  }
  #deck(p, d) {
    const k = p.deck[d], said = k.said, song = this.songs[k.song - 1];
    if (said.song !== k.song) { if (k.song || said.song) p.put(KIND.LOAD, d, k.song); said.song = k.song; if (k.song) { p.put(KIND.PLACE, d, k.place); said.place = p.t; } }
    if (!song) return;
    if (k.play && k.place >= song.lengthMs) k.play = 0;
    const state = (k.play ? STATE.PLAY : 0) | (k.loop ? STATE.LOOP : 0) | (k.sync ? STATE.SYNC : 0), tempo = Math.round(song.bpm * (1 + k.rate) * 100), rate = Math.round(k.rate * 10000);
    if (state !== said.state) { if ((state ^ said.state) & STATE.PLAY) k.touched = true; p.put(KIND.STATE, d, state); said.state = state; }
    if (tempo !== (said.tempo ?? 0)) { p.put(KIND.TEMPO, d, tempo); said.tempo = tempo; }
    if (rate !== (said.rate ?? 0)) { p.put(KIND.RATE, d, rate & 0xffff); said.rate = rate; }
    if (k.touched || (k.play && p.t - said.place >= 5000)) { p.put(KIND.PLACE, d, Math.max(0, Math.round(k.place))); said.place = p.t; k.touched = false; }
    if (k.play) k.place += STEP * (1 + k.rate);
    if (k.loop) while (k.place >= k.loop.from + k.loop.length) k.place -= k.loop.length;
  }
  #beats(p) {
    const [a, b] = [1, 2].map((d) => ({ k: p.deck[d], bpm: this.songs[p.deck[d].song - 1]?.bpm }));
    if (!a.k.play || !b.k.play || !a.bpm || !b.bpm || p.t % 1000) return;
    const by = (b.k.place * b.bpm - a.k.place * a.bpm) / 60000, part = Math.round((by - Math.round(by)) * 1000);
    p.put(KIND.BEAT, 0, (part & 0xffff) | (a.k.loop || b.k.loop ? 0 : 1 << 16));
  }

  /** The bytes of the file. */
  bytes({ complete = true, endedFull = false, version = "made-up data" } = {}) {
    const parts = [], text = (s) => { const b = new TextEncoder().encode(s).slice(0, 255); return [b.length, ...b]; };
    const chunk = (name, body) => {
      const b = new Uint8Array(body.length + 12), v = new DataView(b.buffer);
      b.set([...name].map((x) => x.charCodeAt(0))); v.setUint32(4, body.length, true); b.set(body, 8);
      v.setUint32(body.length + 8, crc32(b.subarray(0, body.length + 8)), true);
      parts.push(b);
    };
    const head = new Uint8Array(28 + version.length), h = new DataView(head.buffer);
    h.setUint16(0, 1, true); h.setUint16(2, 8, true);
    [this.id, this.lengthMs, this.records.length, this.songs.length, 0].forEach((x, i) => h.setUint32(4 + 4 * i, x, true));
    h.setUint16(26, endedFull ? 1 : 0, true); head.set(new TextEncoder().encode(version), 28);
    chunk("RRT1", head);
    this.songs.forEach((s, i) => {
      const body = new Uint8Array([...new Uint8Array(20 + 4 * s.phrases.length), ...text(s.title), ...text(s.artist), ...text(s.file)]), v = new DataView(body.buffer);
      v.setUint16(0, i + 1, true); v.setUint8(2, 1); v.setUint8(3, s.key); v.setUint16(4, Math.round(s.bpm * 100), true); v.setUint16(6, s.phrases.length, true); v.setUint32(8, s.lengthMs, true); v.setUint32(12, i + 1, true);
      s.phrases.forEach(([beat, kind], k) => v.setUint32(20 + 4 * k, (Math.round((beat * 60000) / s.bpm) | (kind << 24)) >>> 0, true));
      chunk("SONG", body);
    });
    this.songs.forEach((s, i) => {
      if (!s.wave) return;
      const columns = madeUpWave(s, i + 1), body = new Uint8Array(4 + columns.length), v = new DataView(body.buffer);
      v.setUint16(0, i + 1, true); v.setUint16(2, columns.length / 3, true); body.set(columns, 4); chunk("WAVE", body);
    });
    for (let i = 0; i < this.records.length; i += 512) {
      const some = this.records.slice(i, i + 512), body = new Uint8Array(some.length * 8), v = new DataView(body.buffer);
      some.forEach(([ms, x], k) => { v.setUint32(8 * k, ms, true); v.setUint32(8 * k + 4, x, true); });
      chunk("EVTS", body);
    }
    if (complete) chunk("DONE", new Uint8Array(0));
    const all = new Uint8Array(parts.reduce((n, b) => n + b.length, 0));
    let at = 0;
    for (const b of parts) { all.set(b, at); at += b.length; }
    return all;
  }
}
