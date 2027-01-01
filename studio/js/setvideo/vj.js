/*
 * ExtendRR Studio, set video: the pictures of VJ View behind the film. wasm/vj.wasm is the mod's own C (source/src/mods/visual), unchanged;
 * here it learns what plays: the bands of the recording, cut into songs, so that each song has its own colours and drops.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { PER_SECOND } from "./bands.js";
import { share, songAt } from "./plan.js";

export const VJ_WIDTH = 800, VJ_HEIGHT = 480;
const TAIL = 12;                           // seconds a song goes on after the next one took over
const STAY = 110;                          // about so many seconds one picture stays
/** Pictures of VJ View in the order a film shows them: neighbours differ. The lizard comes only when it is asked for. */
const ORDER = ["terrain", "tunnel", "aurora", "vortex", "ring", "nebula", "hive", "swarm", "kaleido", "wormhole", "crystal", "lasers", "ripple", "julia", "prism", "pulsar", "hyper"];

/** Where the picture changes: with every song, and in a long one between two phrases of 32 beats -> seconds, the first is 0. */
export function changes(film, beats = []) {
  const out = [0];
  film.songs.forEach((s, i) => {
    const end = film.songs[i + 1]?.over ?? film.length, n = Math.min(20, Math.max(1, Math.round((end - s.over) / STAY))), beat = beats[i]?.sure ? beats[i] : null, phrase = beat && (32 * 60) / beat.bpm;
    for (let k = i ? 0 : 1; k < n; k++) { let t = s.over + (k * (end - s.over)) / n; if (k && phrase) t = s.at + beat.first + Math.round((t - s.at - beat.first) / phrase) * phrase; if (t > out.at(-1) + 20 && t < end) out.push(t); else if (!k) out.push(s.over); }
  });
  return out;
}

/** Where each song lies in the bands: [{ from, to }] in entries. */
export function stretches(film, entries) {
  return film.songs.map((s, i) => {
    const next = film.songs[i + 1], mix = next && film.mixes.find((m) => m.from <= next.over && m.to >= next.over);
    const from = Math.min(entries, Math.floor(s.at * PER_SECOND)), to = next ? Math.min(entries, Math.ceil((Math.max(next.over + TAIL, mix ? mix.to + 2 : 0)) * PER_SECOND)) : entries;
    return { from, to: Math.max(from, to) };
  });
}

export class Vj {
  /** where: a WebAssembly.Module, or the bytes or address of vj.wasm */
  static async load(where) {
    const module = where instanceof WebAssembly.Module ? where : await WebAssembly.compile(where instanceof Uint8Array ? where : await (await fetch(where)).arrayBuffer());
    const vj = new Vj();
    vj.c = (await WebAssembly.instantiate(module, {})).exports; vj.c.reset(); vj.last = null;
    return vj;
  }
  names() { const out = []; for (let i = 0; i < this.c.scenes(); i++) { const b = new Uint8Array(this.c.memory.buffer, this.c.name(i), 32); out.push(String.fromCharCode(...b.subarray(0, b.indexOf(0)))); } return out; }

  /** The recording's bands and the beat of each song ({ bpm, first } or null). */
  hear(film, bands, beats = []) {
    const entries = Math.floor(bands.length / 3), parts = stretches(film, entries), lists = parts.map((p, i) => { const b = beats[i]; return b?.sure ? Math.floor((((p.to - p.from) / PER_SECOND - b.first) * b.bpm) / 60) : 0; });
    const from = (this.c.room(bands.length + 16 + 8 * lists.reduce((n, x) => n + Math.max(0, x), 0)) + 7) & ~7;
    if (from < 16) throw new Error("There is not enough memory for a recording of this length.");
    new Uint8Array(this.c.memory.buffer).set(bands, from);
    let at = (from + bands.length + 7) & ~7;
    this.parts = parts.map((p, i) => {
      const n = Math.max(0, lists[i]), b = beats[i], words = new Uint32Array(this.c.memory.buffer, at, n * 2), out = { ...p, bands: from + 3 * p.from, beats: at, nbeats: n, bpm: Math.round((b?.sure ? b.bpm : film.songs[i].bpm || 0) * 100) };
      for (let k = 0; k < n; k++) words[2 * k] = Math.round((b.first + (k * 60) / b.bpm) * 1000);
      at += n * 8;
      return out;
    });
    this.changes = changes(film, beats); this.order ??= ORDER.map((x) => this.names().indexOf(x)).filter((x) => x > 0);
    this.generation = (this.generation ?? 0) + 1; this.whole = { from: 0, to: entries, bands: from, beats: 0, nbeats: 0, bpm: 0 }; this.last = null;
  }

  /** The next picture stands for itself: nothing of the one before goes on in it. */
  jump() { this.last = null; }
  /** The picture at a moment -> its pixels, 800 x 480 RGBA (valid until the next one). scene 0: another one for every song. After a jump it runs up for a second first. */
  picture(film, t, scene = 0) {
    if (this.last === null || t < this.last || t - this.last > 0.5) { this.c.reset(); for (let k = 30; k > 0; k--) this.#one(film, Math.max(0, t - k / 30), scene, Math.round((t - k / 30) * 1000) + 60000); }
    this.last = t;
    return this.#one(film, t, scene, Math.round(t * 1000) + 60000);
  }
  #one(film, t, scene, now) {
    if (!scene) scene = this.order[Math.max(0, this.changes.findLastIndex((x) => x <= t)) % this.order.length];
    const n = songAt(film.songs, t), memory = this.c.memory.buffer, said = new Uint32Array(memory, this.c.said(), 16);
    said.fill(0);
    const say = (deck, part, level, gen) => {
      const pos = Math.round(t * 44100) - part.from * 294, count = part.to - part.from;
      if (pos < 0 || count < PER_SECOND || pos > count * 294) return;
      said.set([part.bands, count, part.beats, part.nbeats, pos, Math.round(level * 256), part.bpm, gen], deck * 8);
    };
    if (n < 0) say(0, this.whole, 1, 9000 + this.generation);
    for (const k of [n - 1, n, n + 1]) if (k >= 0 && k < this.parts.length) { const level = share(film, k, t); if (level > 0) say(k & 1, this.parts[k], level, k + 1 + 1000 * this.generation); }
    this.shown = this.c.frame(now >>> 0, scene, 7);
    return new Uint8ClampedArray(memory, this.c.pixels(), VJ_WIDTH * VJ_HEIGHT * 4);
  }
}
