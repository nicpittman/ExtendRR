/*
 * ExtendRR Studio, Telemetry: the drawings over many sessions: lengths, bars for kinds of things, and one dot per session.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { MEASURES, TREND } from "./numbers.js";
import { DIGITS, plural } from "./words.js";
import { barRight, barUp, chart, describe, readout, s, text, ticks } from "./svg.js";

const mixes = (n) => plural(n, "mix", "mixes");

export function drawLengths(box, l) {
  const W = box.clientWidth, H = 150, n = l.bars.length, bw = W / n, w = Math.min(24, bw - 4), most = Math.max(1, ...l.bars.map((b) => b.n)), parts = [s("line", { x1: 0, x2: W, y1: H, y2: H, class: "base" })], marks = [];
  l.bars.forEach((b, i) => {
    if (!b.n) return;
    const x = i * bw + 2, height = Math.max(3, (b.n / most) * (H - 22)), open = i === n - 1 && l.longest >= b.beats + 4, label = open ? `${b.beats - 4} beats and more` : `${Math.max(0, b.beats - 4)} to ${b.beats + 4} beats`;
    marks.push([s("g", { class: "hit" }, s("rect", { x: i * bw, y: 0, width: bw, height: H, class: "area-hit" }), s("path", { d: barUp(x, H, w, height), class: "bar" })), () => [x + w / 2, Math.max(0, H - height - 10)], [{ value: mixes(b.n), label }]]);
    if (b.n === most) parts.push(text(x + w / 2, H - height - 6, b.n, { class: "t num", "text-anchor": "middle", "pointer-events": "none" }));
  });
  const last = (128 / 8) * bw + 2 + w / 2 < W - 60;
  for (let b = 0; b <= 128; b += 32) if (last || b < 128) parts.push(text((b / 8) * bw + 2 + w / 2, H + 18, b, { class: "num", "text-anchor": "middle" }));
  parts.push(text(W, H + 18, last ? "beats" : "128 beats", { "text-anchor": "end" }));
  box.replaceChildren(chart(W, H + 24, "Length of the mixes in beats", ...parts, ...marks.map((m) => m[0])));
  const tip = readout(box); for (const m of marks) describe(m[0], tip, m[1], m[2]);
}

export function drawBars(box, rows) {
  const W = box.clientWidth, L = Math.min(150, W * 0.42), most = Math.max(1, ...rows.map((r) => r.n)), room = W - L - 44, all = rows.reduce((n, r) => n + r.n, 0);
  box.replaceChildren(chart(W, rows.length * 30, rows.map((r) => `${r.name} ${r.n}`).join(", "), ...rows.flatMap((r, i) => {
    const w = r.n ? Math.max(3, (r.n / most) * room) : 0, y = i * 30;
    return [text(0, y + 14, r.name, { class: "t row" }), w ? s("path", { d: barRight(L, y + 2, w, 16), class: "bar" }, s("title", {}, `${r.name}: ${mixes(r.n)}, ${Math.round((100 * r.n) / all)} %`)) : null, text(L + w + 8, y + 14, r.n, { class: "t num row" })];
  })));
}

/** One dot per session. labels: what stands below each. Hollow: too few mixes to count in the sentence above it. */
export function drawOver(box, over, measure, labels) {
  const W = box.clientWidth, H = 150, L = 44, shown = over.points.filter((p) => p.n), d = DIGITS[measure], unit = MEASURES[measure].unit, marks = [], parts = [];
  if (!shown.length) { box.replaceChildren(); return; }
  const scale = ticks(Math.max(...shown.map((p) => (p.n >= TREND.mixes ? p.high : p.middle)), 10 ** -d)), Y = (v) => 8 + H - (v / scale.at(-1)) * H, step = (W - L) / over.points.length, every = Math.ceil(66 / step);
  for (const v of scale) parts.push(s("line", { x1: L, x2: W, y1: Y(v), y2: Y(v), class: v ? "grid" : "base" }), text(L - 10, Y(v) + 4, v, { class: "num", "text-anchor": "end" }));
  over.points.forEach((p, i) => {
    const x = L + step * (i + 0.5), enough = p.n >= TREND.mixes;
    if (i % every === 0) parts.push(text(x, H + 27, labels[i], { "text-anchor": "middle" }), text(x, H + 43, step * every > 60 ? mixes(p.n) : p.n, { class: "num", "text-anchor": "middle" }));
    if (!p.n) return;
    marks.push([s("g", { class: "hit" }, s("rect", { x: x - Math.max(12, step / 2), y: 0, width: Math.max(24, step), height: H + 8, class: "area-hit" }),
      enough ? s("rect", { x: x - 5, y: Y(p.high), width: 10, height: Math.max(2, Y(p.low) - Y(p.high)), rx: Math.min(4, Math.max(1, (Y(p.low) - Y(p.high)) / 2)), class: "bar half" }) : null, s("circle", { cx: x, cy: Y(p.middle), r: enough ? 6 : 5, class: `dot ${enough ? "most" : "few"}` })),
    () => [x, Math.max(0, Y(p.middle) - 20)], [{ value: `${p.middle.toFixed(d)} ${unit}`, label: "middle mix" }, enough ? { value: `${p.low.toFixed(d)} to ${p.high.toFixed(d)}`, label: "middle half" } : { label: "too few to count" }, { value: mixes(p.n), label: labels[i] }]]);
  });
  box.replaceChildren(chart(W, H + 48, `${MEASURES[measure].name} for each session`, ...parts, ...marks.map((m) => m[0])));
  const tip = readout(box); for (const m of marks) describe(m[0], tip, m[1], m[2]);
}
