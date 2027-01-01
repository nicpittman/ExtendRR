/*
 * ExtendRR Studio, Telemetry: beat matching practice, the points of each round. The player writes every round into its log (practice.c, also
 * without a session), so this card is there as soon as a log has a round in it.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { h } from "../dom.js";
import { barUp, chart, describe, readout, s, text } from "./svg.js";
import { plural } from "./words.js";

const LINE = /^\s*(\d+) tid=\d+ (.*)$/, LOADED = /^(?:extendrr|rrmod[sx]) .* loaded pid=/i;
const DONE = /^PRACTICE done: level (\d+), (\d+) points \(time (\d+), tempo (\d+), beats (\d+), corrections (\d+), one (\d+)\)(?:; lock (\d+) ms, tempo ([+-]?\d+) ppm, worst (\d+) us)?/;
/** What the points are for, and how many there are of each (bm_core.h, struct bm_score). */
export const PARTS = [
  { key: "time", name: "Beats together quickly", of: 25, tip: "Match the tempo first, by ear in the headphones, then push the beats together." },
  { key: "tempo", name: "Same tempo", of: 25, tip: "Listen for some beats which song is ahead, then move the TEMPO slider a little." },
  { key: "beats", name: "Beats stay together", of: 25, tip: "If they drift again, correct the tempo, not the jog wheel." },
  { key: "corrections", name: "Few corrections", of: 15, tip: "Push the jog wheel once, then listen before the next push." },
  { key: "one", name: "On the ONE", of: 10, tip: "Press PLAY on the first beat of a bar." },
];
const LAST = 5, SHOWN = 40;

/** A log's text -> its rounds [{ on, t, level, points, time, tempo, beats, corrections, one, lockMs, worstMs }]; on: when the player was switched on, t: when the round ended, both on its own clock. */
export function readPractice(log) {
  const rounds = []; let on = 0;
  for (const raw of String(log).split("\n")) {
    const m = LINE.exec(raw); if (!m) continue;
    if (LOADED.test(m[2])) { on = Number(m[1]); continue; }
    const x = DONE.exec(m[2]); if (!x) continue;
    const [level, points, time, tempo, beats, corrections, one] = x.slice(1, 8).map(Number);
    if (points > 100 || level < 1) continue;                                     // a damaged line
    rounds.push({ on, t: Number(m[1]), level, points, time, tempo, beats, corrections, one, lockMs: x[8] === undefined ? null : Number(x[8]), worstMs: x[10] === undefined ? null : Number(x[10]) / 1000 });
  }
  return rounds;
}
/** Adds rounds that are not in the list yet: every save writes the whole log once more. */
export function keepRounds(list, more) {
  const same = (a, b) => a.on === b.on && a.t === b.t && a.points === b.points && a.level === b.level;
  for (const x of more) if (!list.some((y) => same(x, y))) list.push(x);
  return list;
}
/** The rounds in the time of one session (analyse() with a log), or none. */
export const roundsIn = (r, rounds) => (r.log ? rounds.filter((x) => x.t >= r.log.start && x.t <= r.log.start + r.line.end && x.on <= r.log.start) : []);

const middle = (list) => { const a = [...list].sort((x, y) => x - y), n = a.length; return n ? (a[(n - 1) >> 1] + a[n >> 1]) / 2 : 0; };
/** -> { n, best, first, last, parts: [{ name, of, middle, tip }], weak } of the newest level: what the last rounds say. */
export function practiceNumbers(rounds) {
  const level = rounds.at(-1).level, now = rounds.filter((x) => x.level === level), last = now.slice(-LAST), top = Math.max(...rounds.map((x) => x.level));
  const parts = PARTS.map((p) => ({ ...p, middle: middle(last.map((x) => x[p.key])) }));
  const weak = parts.reduce((a, b) => (b.middle / b.of < a.middle / a.of ? b : a));
  return { n: rounds.length, best: Math.max(...now.map((x) => x.points)), level, top, last: Math.round(middle(last.map((x) => x.points))), of: last.length, before: now.length >= 2 * LAST ? Math.round(middle(now.slice(-2 * LAST, -LAST).map((x) => x.points))) : null,
    parts, weak: weak.middle / weak.of < 0.8 ? weak : null };
}

/** One bar for each round, the newest at the right; where the level changes, its name stands below. */
export function drawPractice(box, rounds) {
  const list = rounds.slice(-SHOWN), W = box.clientWidth, H = 130, L = 34, step = Math.min(44, (W - L) / list.length), w = Math.min(24, step - 4), Y = (v) => 8 + H - (v / 100) * H, parts = [], marks = [];
  for (const v of [0, 50, 100]) parts.push(s("line", { x1: L, x2: W, y1: Y(v), y2: Y(v), class: v ? "grid" : "base" }), text(L - 8, Y(v) + 4, v, { class: "num", "text-anchor": "end" }));
  let free = -1;                                                                 // where the last name of a level ends
  list.forEach((x, i) => {
    const X = L + i * step + (step - w) / 2, height = Math.max(3, (x.points / 100) * H);
    if ((!i || list[i - 1].level !== x.level) && X > free) { parts.push(text(X, H + 26, `Level ${x.level}`, { class: "row" })); free = X + 58; }
    marks.push([s("g", { class: "hit" }, s("rect", { x: L + i * step, y: 0, width: step, height: H + 8, class: "area-hit" }), s("path", { d: barUp(X, H + 8, w, height), class: "bar" })), () => [X + w / 2, Math.max(0, Y(x.points) - 12)],
      [{ value: plural(x.points, "point"), label: `level ${x.level}` }, ...PARTS.map((p) => ({ value: `${x[p.key]} of ${p.of}`, label: p.name.toLowerCase() })),
        x.lockMs === null ? null : { value: `${Math.round(x.lockMs / 1000)} s`, label: "until the beats were together" }, x.worstMs === null ? null : { value: `${Math.round(x.worstMs)} ms`, label: "apart at most after that" }].filter(Boolean)]);
  });
  box.replaceChildren(chart(W, H + 32, `Points of ${plural(list.length, "round")} of practice`, ...parts, ...marks.map((m) => m[0])));
  const tip = readout(box); for (const m of marks) describe(m[0], tip, m[1], m[2]);
}

/** -> { node, draw() }, or null without a round. */
export function practiceCard(rounds) {
  if (!rounds.length) return null;
  const n = practiceNumbers(rounds), box = h("div", { class: "tele-draw" }), up = n.before === null ? 0 : n.last - n.before;
  const words = [`${plural(n.n, "round")}${n.top > 1 ? `, up to level ${n.top}` : ""}. On level ${n.level}: best ${n.best}, ${n.of > 1 ? `the last ${n.of} rounds ${n.last} in the middle` : `the last one ${n.last}`}`, up > 3 ? `, ${up} more than the ${LAST} before` : up < -3 ? `, ${-up} fewer than the ${LAST} before` : "", "."].join("");
  const node = h("section", { class: "tele-card tele-practice" }, h("h2", { text: "Beatmatching practice" }), h("p", { class: "tele-sub", text: words }), h("div", { class: "tele-two" }, h("div", {}, box,
    n.weak ? h("p", { class: "tele-sub" }, h("b", { text: `Practise this most: ${n.weak.name.toLowerCase()}. ` }), n.weak.tip) : null),
    h("dl", { class: "tele-habits" }, n.parts.map((p) => h("div", {}, h("dt", { text: p.name }), h("dd", {}, h("b", { text: `${Math.round(p.middle)} of ${p.of}` })))))));
  return { node, draw() { drawPractice(box, rounds); } };
}
/** For the made-up evening: a log's lines, [ms, words], of seven rounds from that moment on. */
export function madeUpPractice(from) {
  const lines = [[from, "PRACTICE on, level 1 (SHIFT + BACK ends it)"]];
  [[1, 9, 14, 12, 6, 0], [1, 14, 15, 17, 6, 10], [1, 19, 21, 20, 9, 10], [2, 11, 16, 15, 6, 10], [2, 15, 18, 19, 9, 0], [2, 18, 17, 21, 12, 10], [2, 21, 22, 22, 9, 10]].forEach(([level, ...p], i) => {
    const t = from + (i + 1) * 21000, sum = p.reduce((a, b) => a + b, 0);
    lines.push([t, `PRACTICE done: level ${level}, ${sum} points (time ${p[0]}, tempo ${p[1]}, beats ${p[2]}, corrections ${p[3]}, one ${p[4]}); lock ${40000 - p[0] * 1300} ms, tempo +${2500 - p[1] * 95} ppm, worst ${40000 - p[2] * 1400} us, drift +900 us, corrections ${7 - i} + 1, lost 0, bar 0`]);
  });
  return [...lines, [from + 155000, "PRACTICE off after 155 s: 7 rounds, 640 points, best 84"]];
}
