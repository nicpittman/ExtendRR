/*
 * ExtendRR Studio, Telemetry, "How to improve": at most three things to work on in one set, each with the mixes where it happened and what to
 * try. Then the best mix, how close the beats were, and folded away what the hands did and the way through the keys.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { h } from "../dom.js";
import { answer, card, fold, folds, terms } from "./frame.js";
import { BEST, best, corrections, hands, keyRoad, phrases, ready, timing } from "./learn.js";
import { keyStep } from "./mixes.js";
import { songName } from "./numbers.js";
import { keyName } from "./session-file.js";
import { stripsOf } from "./strips.js";
import { chart, describe, readout, s, text, ticks } from "./svg.js";
import { points, tally } from "./verdict.js";
import { TERMS, notes } from "./view-one.js";
import { clock, keyText, lasted, plural, short } from "./words.js";

const FEW = 3, ROW = 46, TOP = 20;
const BY = { hand: "by hand", SYNC: "with SYNC" };

/** One dot for each mix on an axis of milliseconds, by hand and with SYNC apart; the line is the middle one. A click opens the mix. */
export function drawTiming(box, r, t, onMix) {
  const W = box.clientWidth, L = 78, name = (side) => songName(r.line.songs.get(side.song), side.song), groups = ["hand", "SYNC"].map((by) => ({ by, dots: t.dots.filter((x) => x.by === by), middle: by === "hand" ? t.hand : t.sync })).filter((g) => g.dots.length);
  const steps = ticks(Math.max(10, ...t.dots.map((x) => x.ms))), max = steps.at(-1), x = (v) => L + (v / max) * (W - L - 12), H = TOP + groups.length * ROW, parts = [], marks = [];
  const clean = Math.min(max, BEST.apart); parts.push(s("rect", { x: x(0), y: 0, width: x(clean) - x(0), height: H, class: "good" }), text(x(0) + 8, 14, `clean: ${BEST.apart} ms or less`));
  for (const v of steps) parts.push(s("line", { x1: x(v), x2: x(v), y1: 0, y2: H, class: "grid" }), text(x(v), H + 17, v === max ? `${v} ms` : v, { class: "num", "text-anchor": v === max ? "end" : "middle" }));
  groups.forEach((g, i) => {
    const y = TOP + i * ROW + ROW / 2, placed = []; parts.push(text(0, y + 4, BY[g.by], { class: "row t" }));
    if (g.middle.n >= FEW) parts.push(s("line", { x1: x(g.middle.middle), x2: x(g.middle.middle), y1: y - 17, y2: y + 17, class: "middle" }));
    for (const d of [...g.dots].sort((a, b) => a.ms - b.ms)) {
      const X = x(d.ms), level = [0, -1, 1, -2, 2].find((n) => !placed.some((p) => p.n === n && X - p.X < 11)) ?? 0, Y = y + level * 8, m = r.changes[d.index]; placed.push({ X, n: level });
      marks.push([s("g", { class: "hit" }, s("circle", { cx: X, cy: Y, r: 9, class: "area-hit" }), s("circle", { cx: X, cy: Y, r: 5, class: `dot ${g.by === "hand" ? "own" : "held"}` })), () => [X, Y + 12], [{ value: `${Math.round(d.ms)} ms apart`, label: BY[g.by] }, { deck: m.from.deck, label: name(m.from) }, { deck: m.to.deck, label: name(m.to) }], d.index]);
    }
  });
  box.replaceChildren(chart(W, H + 22, "Distance between the beats, one dot for each mix", ...parts, ...marks.map((m) => m[0])));
  const tip = readout(box);
  for (const [node, where, rows, index] of marks) { describe(node, tip, where, rows); node.setAttribute("role", "button"); node.addEventListener("click", () => onMix(index)); node.addEventListener("keydown", (event) => { if (event.key === "Enter" || event.key === " ") { event.preventDefault(); onMix(index); } }); }
}

const numbers = (list) => { const n = [...new Set(list)]; return n.length ? `on No. ${n.slice(0, 6).join(", ")}${n.length > 6 ? ` and ${n.length - 6} more` : ""}` : ""; };
/** Habits as [{ name, value, note }]. What did not happen is not listed, except where nothing is the good news. */
export function habits(r, strips) {
  const p = phrases(r), c = corrections(r), w = ready(r), did = hands(r, strips), out = [], on = (key) => numbers(did.songs.filter((x) => x[key]).map((x) => x.strip.nr)), add = (name, value, note = "") => out.push({ name, value, note });
  if (p.known) add("Phrases aligned", `${p.line} of ${p.known}`, [p.half ? `${p.half} half a phrase off` : "", p.other ? `${p.other} by another number of beats` : "", p.all > p.known ? `${p.all - p.known} not known` : ""].filter(Boolean).join(", "));
  if (c.mixes) add("Corrections during mixes", c.n ? plural(c.n, "time") : "never", c.n ? [`${c.none} of ${plural(c.mixes, "mix", "mixes")} without`, c.early ? `${c.early} in the first 16 beats` : "", c.jog && c.tempo ? `${c.jog} with the jog wheel, ${c.tempo} with the TEMPO slider` : c.jog ? "by jog" : "by tempo"].filter(Boolean).join(", ") : "");
  if (w.n >= FEW) add("Next song loaded", `${lasted(w.middle)} before it started`, `the middle one${lasted(w.low) === lasted(w.high) ? "" : `; half of them between ${lasted(w.low)} and ${lasted(w.high)}`}`);
  if (did.loops) add("Loops", plural(did.loops, "loop"), on("loops"));
  if (did.cues) add("Jumps to a cue", plural(did.cues, "jump"), on("cues"));
  if (did.beatJumps) add("Beat jumps", plural(did.beatJumps, "jump"), on("beatJumps"));
  if (did.search) add("SEARCH while audible", plural(did.search, "time"), on("search"));
  if (did.colour.times) add("Color FX", plural(did.colour.times, "time"), `${plural(Math.round(did.colour.seconds), "second")} together, ${on("colourTimes")}`);
  if (did.beatFx.times) add("Beat FX", plural(did.beatFx.times, "time"), `${plural(Math.round(did.beatFx.seconds), "second")} together${on("beatFx") ? `, ${on("beatFx")}` : ""}`);
  return out;
}

const names = (r, m) => [m.from, m.to].map((side) => short(songName(r.line.songs.get(side.song), side.song), 34)).join(" to ");
/** A mix as a button: when it was, which songs, and the number. */
const spot = (r, index, value, where, onMix) => h("li", {}, h("button", { type: "button", class: "tele-spot", onclick: () => onMix(index) }, h("time", { text: clock(r.changes[index].at) }), h("span", {}, h("b", { text: names(r, r.changes[index]) }), h("small", { text: value })), where ? h("small", { class: "tele-where", text: where }) : null));
function pointCard(r, x, i, onMix) {
  const [first, ...rest] = x.places.map((y) => spot(r, y.index, y.value, y.where, onMix));
  return h("li", { class: "tele-card" }, h("h3", {}, h("i", { "aria-hidden": "true", text: i + 1 }), x.title), h("p", { text: x.say }), h("p", { class: "tele-try" }, h("b", { text: "Try: " }), x.tip), h("ul", {}, first),
    rest.length ? h("details", {}, h("summary", { text: `${rest.length} more ${rest.length === 1 ? "place" : "places"}` }), h("ul", {}, rest)) : null);
}

function road(r, strips) {
  const k = keyRoad(r, strips), known = k.list.filter((x) => x.key); if (known.length < FEW) return null;
  const cells = k.list.map((x, i) => { const before = k.list[i - 1], step = before && x.key && before.key ? keyStep(before.key, x.key) : null, far = step ? step.steps > 1 : false;
    return h("li", { class: `${far ? "far" : ""}${x.key ? "" : " none"}`, title: songName(r.line.songs.get(x.song), x.song) }, i ? h("i", {}, far ? h("span", { text: keyText(step) === "far" ? `${step.steps} steps` : keyText(step) }) : null) : null, h("b", { text: x.key ? keyName(x.key) : "?" }), h("small", { text: `No. ${x.nr}` })); });
  return h("div", {}, h("p", { class: "tele-sub", text: `${k.fit} of ${plural(k.known, "change")} match: the same key, the relative key, or one step on the key wheel. A gap shows a larger step.` }), h("ol", { class: "tele-keys" }, cells));
}

/** onMix(index in r.changes): that mix in the set. more: cards of other parts, below the points. -> { draw(), destroy() } */
export function viewLearn(body, r, { onMix }) {
  const strips = stripsOf(r), t = timing(r), loose = r.changes.filter((m) => m.kind === "mix" && !m.during && m.apart.loose).length, box = h("div", { class: "tele-draw" }), list = habits(r, strips), few = (g, n) => (n && g.n < FEW ? `${plural(n, "mix", "mixes")} ${g === t.hand ? "by hand" : "with SYNC"}: too few for a median. ` : "");
  const some = points(r), top = best(r), { all, known } = tally(r), cap = (words) => `${words[0].toUpperCase()}${words.slice(1)}`;
  const words = some.length ? `${some.length === 1 ? "One thing" : `${["", "", "Two", "Three"][some.length]} things`} to practise${some.length === 1 ? "" : ", first"}: ${some[0].title[0].toLowerCase()}${some[0].title.slice(1)}` : known ? "No clear weakness: beats close together, one bass at a time, matching keys" : all ? "Not enough data for a recommendation" : "No mix in this set, so there is nothing to compare";
  body.replaceChildren(...notes(r).map((x) => h("p", { class: "tele-note", text: x })), answer(words, all ? `From ${plural(all, "mix", "mixes")}. Click a mix to see it in the set.` : ""),
    some.length ? h("ol", { class: "tele-points" }, some.map((x, i) => pointCard(r, x, i, onMix))) : "",
    top ? card("Your best mix", "The mix with the best overall result.", h("ul", { class: "tele-best" }, spot(r, top.index, cap(top.why.join(", ")), "", onMix))) : "",
    t.dots.length ? card("How close the beats were", `One dot for each mix. Further left is closer, and the line is the median. ${few(t.hand, t.all.hand)}${few(t.sync, t.all.sync)}${loose ? `${plural(loose, "mix", "mixes")} with tempos that did not match ${loose === 1 ? "is" : "are"} left out. ` : ""}SYNC aligns the beats automatically, so only the mixes by hand show your own beatmatching.`, box) : "",
    folds(fold("Your controls", list.length ? h("dl", { class: "tele-habits" }, list.map((x) => h("div", {}, h("dt", { text: x.name }), h("dd", {}, h("b", { text: x.value }), x.note ? h("small", { text: x.note }) : null)))) : null), fold("Keys of the set", road(r, strips)), fold("Definitions", terms(TERMS))));
  return { draw() { if (t.dots.length) drawTiming(box, r, t, onMix); }, destroy() {} };
}
