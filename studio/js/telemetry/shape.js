/*
 * ExtendRR Studio, Telemetry: what a song looks like. When the session has the song's small waveform it is the song's
 * own; without it its sections are the shape, as flat steps, so that nobody takes them for a waveform. No page here.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { at } from "./timeline.js";
import { sectionsOf } from "./strips.js";

/** How high a section stands, by its kind: 1 intro, 2 up, 3 down, 4 verse, 5 bridge, 6 chorus, 7 outro, 8 full, 9 break, 10 build, 0 not known. */
export const HEIGHT = [0.5, 0.36, 0.62, 0.42, 0.56, 0.5, 0.92, 0.36, 0.92, 0.42, 0.62];
const PLAIN = 400;                         // columns of a shape made of sections, as many as a waveform has

/** song -> { n, real, low, mid, high }: n columns over the whole song, each 0..1, together at most 1. real: it is a waveform. */
export function shapeOf(song) {
  const wave = song?.wave;
  if (wave?.n) {
    let most = 1; for (let i = 0; i < wave.n; i++) most = Math.max(most, wave.low[i] + wave.mid[i] + wave.high[i]);
    const of = (list) => Float32Array.from(list, (v) => v / most);
    return { n: wave.n, real: true, low: of(wave.low), mid: of(wave.mid), high: of(wave.high) };
  }
  const sections = sectionsOf(song), length = song?.lengthMs || 1, low = new Float32Array(PLAIN).fill(HEIGHT[0]);
  for (const s of sections) low.fill(HEIGHT[s.kind] ?? HEIGHT[0], Math.floor((s.from / length) * PLAIN), Math.ceil((s.to / length) * PLAIN));
  return { n: PLAIN, real: false, low, mid: new Float32Array(PLAIN), high: new Float32Array(PLAIN) };
}
/** The shape's height at a place of the song, 0..1. */
export const heightAt = (shape, share) => { const i = Math.max(0, Math.min(shape.n - 1, Math.floor(share * shape.n))); return shape.low[i] + shape.mid[i] + shape.high[i]; };

const px = (v) => Math.round(v * 10) / 10;
/**
 * An area as a path. xs: n + 1 edges of the columns; top and base: heights 0..1 for each column (base may be a number); H: the
 * drawing's height. middle: mirrored about its middle, else it stands on the ground. Columns with a height of 0 are left out.
 */
export function area(xs, top, base, H, middle = false) {
  const n = top.length, b = typeof base === "number" ? () => base : (i) => base[i], up = middle ? (v) => px(H / 2 - (v * H) / 2) : (v) => px(H - v * H), down = middle ? (v) => px(H / 2 + (v * H) / 2) : null;
  let d = "";
  for (let i = 0; i < n;) {
    if (!(top[i] > b(i))) { i++; continue; }
    let j = i; while (j < n && top[j] > b(j)) j++;
    let there = "", back = "";
    for (let k = i; k < j; k++) { there += `${k === i ? "M" : "L"}${px(xs[k])} ${up(top[k])}L${px(xs[k + 1])} ${up(top[k])}`; }
    for (let k = j - 1; k >= i; k--) back += middle && !b(k) ? `L${px(xs[k + 1])} ${down(top[k])}L${px(xs[k])} ${down(top[k])}` : `L${px(xs[k + 1])} ${up(b(k))}L${px(xs[k])} ${up(b(k))}`;
    d += `${there}${back}Z`; i = j;
  }
  return d;
}
/** For waveforms: the same with slanted sides instead of steps, one point for each column. */
export function smooth(xs, top, base, H, middle = false) {
  const n = top.length, b = typeof base === "number" ? () => base : (i) => base[i], X = (k) => px((xs[k] + xs[k + 1]) / 2), up = middle ? (v) => px(H / 2 - (v * H) / 2) : (v) => px(H - v * H), down = middle ? (v) => px(H / 2 + (v * H) / 2) : up;
  let d = "";
  for (let i = 0; i < n;) {
    if (!(top[i] > b(i))) { i++; continue; }
    let j = i; while (j < n && top[j] > b(j)) j++;
    let there = `M${px(xs[i])} ${up(top[i])}`, back = "";
    for (let k = i; k < j; k++) there += `L${X(k)} ${up(top[k])}`;
    there += `L${px(xs[j])} ${up(top[j - 1])}`;
    const low = (k) => (middle ? down(b(k) || top[k]) : up(b(k)));
    back += `L${px(xs[j])} ${low(j - 1)}`; for (let k = j - 1; k >= i; k--) back += `L${X(k)} ${low(k)}`; back += `L${px(xs[i])} ${low(i)}`;
    d += `${there}${back}Z`; i = j;
  }
  return d;
}
const edges = (n, from, to) => Float64Array.from({ length: n + 1 }, (_, i) => from + ((to - from) * i) / n);
const paths = (shape, xs, columns, H, middle, prefix) => {
  const draw = shape.real ? smooth : area, a = columns.low, ab = a.map((v, i) => v + columns.mid[i]), abc = ab.map((v, i) => v + columns.high[i]);
  if (!shape.real) return [{ d: draw(xs, a, 0, H, middle), class: `${prefix} w-plain` }];
  return [{ d: draw(xs, abc, 0, H, middle), class: `${prefix} w-high` }, { d: draw(xs, ab, 0, H, middle), class: `${prefix} w-mid` }, { d: draw(xs, a, 0, H, middle), class: `${prefix} w-low` }];
};

/** The whole song, 0 to its end in ms: the dim shape, and over it, lit, what could be heard, as high as the faders let it through. */
export function wholePaths(strip, shape, H, middle = false) {
  const xs = edges(shape.n, 0, strip.lengthMs), pick = (list) => list.map((v, i) => v * strip.level[Math.min(strip.level.length - 1, Math.floor((i * strip.level.length) / shape.n))]);
  return [...paths(shape, xs, shape, H, middle, "w-dim"), ...paths(shape, xs, { low: pick(shape.low), mid: pick(shape.mid), high: pick(shape.high) }, H, middle, "w-lit")];
}
/** The song as it ran on the evening's clock, from its first to its last moment on the deck. LOW takes the bass out of the lit shape. */
export function clipPaths(r, strip, shape, H, middle = true) {
  const from = strip.stretches[0].t0, to = strip.stretches.at(-1).t1, n = Math.max(2, Math.min(420, Math.round((to - from) / 800))), xs = edges(n, 0, to - from), k = r.line.decks[strip.deck];
  const make = () => ({ low: new Float32Array(n), mid: new Float32Array(n), high: new Float32Array(n) }), dim = make(), lit = make();
  let s = 0;
  for (let i = 0; i < n; i++) {
    const t = from + ((i + 0.5) / n) * (to - from); while (s < strip.stretches.length - 1 && strip.stretches[s].t1 <= t) s++;
    const x = strip.stretches[s]; if (t < x.t0 || t >= x.t1) continue;
    const p = x.p0 + (x.loop ? ((t - x.t0) * (1 + at(k.rate, t))) % x.loop.length : ((t - x.t0) / Math.max(1, x.t1 - x.t0)) * (x.p1 - x.p0)), c = Math.max(0, Math.min(shape.n - 1, Math.floor((p / strip.lengthMs) * shape.n)));
    const level = x.heard ? Math.min(1, at(k.level, t)) : 0, bass = Math.min(1, at(k.low, t, 0.5) / 0.5);
    for (const b of ["low", "mid", "high"]) { dim[b][i] = shape[b][c]; lit[b][i] = shape[b][c] * level * (b === "low" && shape.real ? bass : 1); }
  }
  return { from, to, paths: [...paths(shape, xs, dim, H, middle, "w-dim"), ...paths(shape, xs, lit, H, middle, "w-lit")] };
}

/** The energy of the evening: how high the shapes stand where they ran, times what the faders let through, over about 20 s. [{ t, v }] */
export function energyOf(r, strips, shapes, step = 4000) {
  const n = Math.max(1, Math.ceil(r.line.end / step)), sum = new Float32Array(n), out = [];
  for (const strip of strips) for (const x of strip.stretches) {
    if (!x.heard) continue;
    const k = r.line.decks[strip.deck], shape = shapes.get(strip.song);
    for (let i = Math.floor(x.t0 / step); i < n && i * step < x.t1; i++) { const a = Math.max(x.t0, i * step), b = Math.min(x.t1, (i + 1) * step), t = (a + b) / 2, p = x.loop ? x.p0 : x.p0 + ((t - x.t0) / Math.max(1, x.t1 - x.t0)) * (x.p1 - x.p0); if (b > a) sum[i] += ((b - a) / step) * heightAt(shape, p / strip.lengthMs) * Math.min(1, at(k.level, t)); }
  }
  for (let i = 0; i < n; i++) { let s = 0, m = 0; for (let j = Math.max(0, i - 2); j <= Math.min(n - 1, i + 2); j++) { s += sum[j]; m++; } out.push({ t: (i + 0.5) * step, v: Math.min(1, s / m) }); }
  return out;
}
