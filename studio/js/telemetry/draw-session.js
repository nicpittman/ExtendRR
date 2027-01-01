/*
 * ExtendRR Studio, Telemetry: the drawing of one change of song: phrases, faders, bass, beats apart and, when asked for, EQ and FX.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { PHRASES } from "./session-file.js";
import { RULES } from "./mixes.js";
import { songName } from "./numbers.js";
import { above, at, phraseAt, placeAt, upTo } from "./timeline.js";
import { clock, place, signed } from "./words.js";
import { chart, fit, readout, s, stepFor, text } from "./svg.js";

/** What the drawing shows: the mix with some room before and after it. */
export function windowOf(line, m) {
  const before = Math.min(Math.max(m.ms * 0.27, 12000), 60000), after = Math.min(Math.max(m.ms * 0.42, 16000), 90000);
  return [Math.max(0, m.at - before), Math.min(line.end, m.end + after)];
}
/** Points of a step line, as a hand makes it: slanted while it moves, level while it rests. */
function points(line, a, b, from = 0) {
  const out = [[a, at(line, a, from)]];
  for (let i = upTo(line.t, a); i < line.t.length && line.t[i] <= b; i++) {
    if (line.t[i] - out.at(-1)[0] > 400) out.push([line.t[i] - 100, out.at(-1)[1]]);
    out.push([line.t[i], line.v[i]]);
  }
  out.push([b, out.at(-1)[1]]);
  return out;
}
/** What a deck's song does in the window: when it starts and stops there, and its phrases as stretches. */
function laneOf(r, side, a, b) {
  const deck = r.line.decks[side.deck], load = r.songs.find((p) => p.deck === side.deck && p.song === side.song && p.from <= side.end && p.to >= side.at)?.load, song = r.line.songs.get(side.song);
  const until = Math.min(b, load.to ?? r.line.end), runs = above(deck.play, 0.5, r.line.end).filter((p) => p.to > Math.max(a, load.from) && p.from < until);
  const from = Math.max(a, load.from, runs[0]?.from ?? 0), stop = Math.min(until, runs.at(-1)?.to ?? until), phrases = [];
  for (let t = from; t < stop; t += (b - a) / 800) {
    const kind = phraseAt(song, placeAt(deck, load, t)), last = phrases.at(-1);
    if (last?.kind === kind) last.to = t; else { if (last) last.to = t; phrases.push({ kind, from: t, to: t }); }
  }
  if (phrases.length) phrases.at(-1).to = stop;
  const bars = phrases.map((p) => ({ ...p, name: p.kind ? PHRASES[p.kind] : song?.phrases.length ? "" : "no phrases" }));
  if (stop < until) { const p = placeAt(deck, load, stop); bars.push({ from: stop, to: until, name: p === null ? "stopped" : song && p >= song.lengthMs - 1000 ? `song ends ${place(song.lengthMs)}` : `stopped at ${place(p)}` }); }
  return { ...side, k: deck, load, songOf: song, from, until, bars, name: songName(song, side.song) };
}

const LANE = 144, FADER = 62, KNOBS = [["HI", "hi"], ["MID", "mid"], ["LOW", "low"], ["COLOR", "color"]];
const turnText = (v) => signed((v - 0.5) * 200);
/** -> { from, to, move(t, withReadout) }: move puts the line of the replay to a time. */
export function drawMix(box, r, m, { eq = false } = {}) {
  const [a, b] = windowOf(r.line, m), W = box.clientWidth, L = W < 560 ? 48 : 62, x = (t) => L + ((t - a) / (b - a)) * (W - L), parts = [], dots = [], mix = m.kind === "mix";
  const span = { at: m.at, end: m.end }, lanes = [m.from, m.to].map((side) => laneOf(r, { deck: side.deck, song: side.song, at: side === m.from && !mix ? m.at - m.silentMs - 1 : span.at, end: span.end }, a, b));
  const line = (pts, y) => pts.map(([t, v], i) => `${i ? "L" : "M"}${x(t).toFixed(1)} ${y(v).toFixed(1)}`).join("");
  if (mix) parts.push(s("rect", { x: x(m.at), y: 22, width: x(m.end) - x(m.at), height: 346, class: "both" }));      // as high as the drawing: set below
  lanes.forEach((lane, i) => {
    const y = i * LANE, top = y + 48, base = top + FADER, Y = (v) => base - v * FADER, c = `d${lane.deck}`, crossed = points(lane.k.hand, a, b).some(([t, v]) => Math.abs(v - at(lane.k.fader, t, 0)) > 0.02);
    parts.push(s("rect", { x: 0, y, width: 2, height: 14, rx: 1, class: c }), text(10, y + 12, fit(lane.name, W - 10, 15), { class: "name" }));
    for (const p of lane.bars) { const w = x(p.to) - x(p.from) - 2, fits = p.name.length * 6.8 + 12 < w; if (w > 1 && (fits || p.kind !== undefined)) parts.push(s("rect", { x: x(p.from), y: y + 22, width: w, height: 17, rx: 3, class: "phrase" }), text(x(p.from) + 8, y + 35, fits ? p.name : "", { class: "t" })); }
    const pts = points(lane.k.hand, lane.from, lane.until), way = line(pts, Y);
    parts.push(s("line", { x1: L, x2: W, y1: base, y2: base, class: "axis" }), s("path", { d: `${way}L${x(lane.until).toFixed(1)} ${base}L${x(lane.from).toFixed(1)} ${base}Z`, class: "area" }), s("path", { d: way, class: `line ${c}` }));
    parts.push(text(0, top + 12, "fader"), crossed ? text(0, top + 27, "+ cross") : null, text(0, base + 17, "bass"));
    for (const p of above(lane.k.bass, RULES.bass, r.line.end)) { const f = Math.max(p.from, lane.from), t = Math.min(p.to, lane.until); if (t > f) parts.push(s("rect", { x: x(f), y: base + 8, width: Math.max(1, x(t) - x(f)), height: 9, rx: 3, class: "bar" })); }
    dots.push({ node: s("circle", { r: 5, class: `dot ${c}` }), lane, y: (t) => Y(at(lane.k.hand, t, 0)) });
  });
  const apart = beatsApart(r.line, m, lanes, x, W, L);
  parts.push(...apart.parts);
  let bottom = 366;
  if (eq) { const more = knobLanes(r.line, lanes, a, b, x, W, L, line); parts.push(...more.parts); dots.push(...more.dots); bottom = more.bottom; }
  if (mix) parts[0].setAttribute("height", bottom - 20);
  const step = stepFor([1, 2, 5, 10, 20, 30, 60, 120, 300, 600].map((n) => n * 1000), (W - L) / (b - a), 90);
  for (let t = Math.ceil(a / step) * step; x(t) < W - 44; t += step) parts.push(text(x(t), bottom, clock(t, true), { class: "num" }));
  const head = s("line", { y1: 18, y2: bottom - 16, class: "head" }), svg = chart(W, bottom + 4, "", ...parts, head, ...dots.map((d) => d.node));
  box.replaceChildren(svg);

  const tip = readout(box), said = (t) => {
    const rows = [{ value: clock(t, true) }];
    for (const lane of lanes) {
      if (t < lane.from || t > lane.until) continue;
      const p = placeAt(lane.k, lane.load, t), kind = phraseAt(lane.songOf, p), k = lane.k;
      rows.push({ deck: lane.deck, value: p === null ? "" : place(p), label: `${kind ? `${PHRASES[kind]}, ` : ""}fader ${Math.round(at(k.hand, t, 0) * 100)} %` }, { label: KNOBS.map(([name, key]) => `${name} ${turnText(at(k[key], t, 0.5))}`).join("  ") });
    }
    if (at(r.line.beatFx, t, 0)) rows.push({ label: "Beat FX on" });
    const ms = apart.at(t); if (ms !== null) rows.push({ value: `${Math.abs(Math.round(ms))} ms`, label: Math.round(ms) ? `apart, deck ${ms > 0 ? 2 : 1} ahead` : "apart" });
    return rows;
  };
  svg.setAttribute("tabindex", "0"); svg.setAttribute("role", "slider"); svg.setAttribute("aria-label", "Position in this transition"); svg.setAttribute("aria-valuemin", 0); svg.setAttribute("aria-valuemax", Math.round((b - a) / 1000));
  const move = (t, withReadout) => {
    const X = x(t), rows = said(t); head.setAttribute("x1", X); head.setAttribute("x2", X);
    for (const d of dots) { const on = t >= d.lane.from && t <= d.lane.until; d.node.classList.toggle("off", !on); if (on) { d.node.setAttribute("cx", X); d.node.setAttribute("cy", d.y(t)); } }
    svg.setAttribute("aria-valuenow", Math.round((t - a) / 1000)); svg.setAttribute("aria-valuetext", rows.map((q) => [q.value, q.label].filter(Boolean).join(" ")).join(", "));
    if (withReadout) tip.show(X, 176, rows); else tip.hide();
  };
  return { svg, from: a, to: b, move, hide: () => tip.hide(), timeAt: (event) => Math.max(a, Math.min(b, a + ((event.clientX - svg.getBoundingClientRect().left - L) / (W - L)) * (b - a))) };
}

/** The line of how far the beats are apart, as long as both decks play. Up is the deck that is ahead for most of it. */
function beatsApart(line, m, lanes, x, W, L) {
  const from = Math.max(lanes[0].from, lanes[1].from), to = Math.min(lanes[0].until, lanes[1].until), k = line.decks[m.from.deck], pts = [], parts = [], zero = 326;
  for (let i = upTo(line.beats.t, from - 1); i < line.beats.t.length && line.beats.t[i] <= to; i++) { const t = line.beats.t[i], bpm = at(k.tempo, t); if (bpm > 0 && at(lanes[0].k.play, t) && at(lanes[1].k.play, t)) pts.push([t, (line.beats.apart[i] * 60) / bpm]); }
  const none = { parts, at: () => null };
  if (pts.length || m.kind === "mix") parts.push(text(0, zero - 14, "beats"), text(0, zero + 1, "apart"));
  if (!pts.length) { if (m.kind === "mix") parts.push(text(L, zero - 6, "not known: no beat grid, a loop or slip")); return none; }
  const high = Math.max(0, ...pts.map((p) => p[1])), low = Math.max(0, ...pts.map((p) => -p[1])), up = high >= low ? 1 : -1, over = Math.max(high, low), under = Math.min(high, low), scale = Math.min(0.9, 30 / Math.max(over + (under > 3 ? under : 0), 1));
  const base = under > 3 ? zero - under * scale : zero, Y = (v) => Math.min(zero + 3, base - v * up * scale), ahead = up > 0 ? 2 : 1;
  parts.push(s("line", { x1: L, x2: W, y1: base, y2: base, class: "axis" }), text(W, base - 5, "0 ms", { class: "num", "text-anchor": "end" }));
  let way = "", last = -Infinity;
  for (const [t, v] of pts) { way += `${t - last > 2500 ? "M" : "L"}${x(t).toFixed(1)} ${Y(v).toFixed(1)}`; last = t; }
  parts.push(s("path", { d: way, class: "line apart" }));
  const inside = pts.filter(([t]) => t >= m.at && t <= m.end), most = inside.reduce((p, q) => (!p || Math.abs(q[1]) > Math.abs(p[1]) ? q : p), null), end = pts.at(-1);
  if (most && m.kind === "mix" && Math.round(Math.abs(most[1]))) { const X = x(most[0]), left = X > L + 70; parts.push(text(left ? X - 6 : X + 6, Math.max(286, Y(most[1]) - 7), `${Math.round(Math.abs(most[1]))} ms`, { class: "t num", "text-anchor": left ? "end" : "start" })); }
  if (x(end[0]) + 130 < W) parts.push(text(x(end[0]) + 8, base - 8, `deck ${ahead} ahead${under > 3 ? " is up" : ""}`));
  let free = -Infinity;
  for (const c of m.corrections) { const X = x(c.from), word = c.by.join(", "); if (X < free) continue; parts.push(s("path", { d: `M${(X - 5).toFixed(1)} ${zero + 15}h10l-5 -8z`, class: "mark" })); if (X + 14 + word.length * 7 < W) parts.push(text(X + 10, zero + 15, word)); free = X + 16 + word.length * 7; }
  return { parts, at(t) { const i = upTo(pts.map((p) => p[0]), t) - 1; return i >= 0 && t - pts[i][0] < 2500 ? pts[i][1] : null; } };
}

/** HI, MID, LOW and COLOR of both songs, and Beat FX, on the same time axis. The thin line is 12 o'clock. */
function knobLanes(line, lanes, a, b, x, W, L, path) {
  const parts = [text(W, 378, "thin line: 12 o'clock", { "text-anchor": "end" })], dots = []; let y = 366;
  for (const lane of lanes) {
    parts.push(s("rect", { x: 0, y, width: 2, height: 14, rx: 1, class: `d${lane.deck}` }), text(10, y + 12, fit(lane.name, W - 10, 15), { class: "name" })); y += 20;
    for (const [name, key] of KNOBS) { const top = y, Y = (v) => top + 21 - v * 18; parts.push(text(0, y + 16, name), s("line", { x1: L, x2: W, y1: Y(0.5), y2: Y(0.5), class: "axis" }), s("path", { d: path(points(lane.k[key], lane.from, lane.until, 0.5), Y), class: `line thin d${lane.deck}` })); dots.push({ node: s("circle", { r: 4, class: `dot d${lane.deck}` }), lane, y: (t) => Y(at(lane.k[key], t, 0.5)) }); y += 25; }
    y += 10;
  }
  parts.push(text(0, y + 11, "Beat FX"));
  const on = above(line.beatFx, 0.5, line.end).filter((p) => p.to > a && p.from < b);
  for (const p of on) parts.push(s("rect", { x: x(Math.max(a, p.from)), y: y + 3, width: Math.max(2, x(Math.min(b, p.to)) - x(Math.max(a, p.from))), height: 9, rx: 3, class: "fx" }));
  if (!on.length) parts.push(text(L, y + 11, "off"));
  return { parts, dots, bottom: y + 40 };
}
