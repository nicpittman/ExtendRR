/*
 * ExtendRR Studio, Telemetry: one mix step by step (Transition Review). Both decks on one time line in beats: the parts of the songs, faders,
 * bass, EQ, tempo and timing. Another mix can stand below it on the same beats. Then the numbers, each with how it was measured, and what
 * the hands did in order, both folded away. It is one level below a set: a mix leads here and "Back to the set" back.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { h } from "../dom.js";
import { stretch, timeline } from "../timeline-view.js";
import { answer, fold, folds, gently } from "./frame.js";
import { EDGE, allMixes, axisOf, besides, numbersOf, sideBySide, sideOf, stepsOf, tempoWay, wayOf } from "./review.js";
import { above, at, placeAt } from "./timeline.js";
import { verdict } from "./verdict.js";
import { place, plural, short, signed } from "./words.js";

const UNIT = 1000;                         // the time line counts in thousandths of a beat or second
const BEATS = [1, 2, 4, 8, 16, 32, 64, 128, 256, 512].map((n) => n * UNIT);
const FADER = 54, KNOB = 28, BASS = 20, TEMPO = 34, TIMING = 40, KNOBS = [["LOW", "low"], ["MID", "mid"], ["HI", "hi"], ["COLOR", "color"]];
const cap = (text) => `${text[0].toUpperCase()}${text.slice(1)}`, knob = (v) => (Math.abs(v - 0.5) <= 0.03 ? "0" : `${signed((v - 0.5) * 200)} %`);

/** The time line of one mix. scale: { from, to, tempo (percent), apart (ms) }, the same for both mixes, so that a line that is higher is more. */
function road(mix, axis, scale, { label, onAt, onView }) {
  const { r, m } = mix, { line } = r, sides = [m.from, m.to].map((side) => ({ ...sideOf(r, m, side, axis), deck: side.deck, load: side.load })), all = (scale.to - scale.from) * UNIT, X = (t) => (axis.of(t) - scale.from) * UNIT, V = (t) => axis.of(t) * UNIT;
  const path = (points, y) => points.map(([t, v], i) => `${i ? "L" : "M"}${X(t).toFixed(1)} ${y(v).toFixed(2)}`).join(""), both = (H) => ({ d: `M${X(m.at)} 0V${H}H${X(m.end)}V0Z`, class: "rev-both" }), level = (y) => ({ d: `M0 ${y}H${all}`, class: "rev-level" });
  const lines = (H, make, ...behind) => stretch(all, H, both(H), ...behind, ...sides.map((s) => ({ d: make(s), class: `rev-line rev-d${s.deck}` })).filter((x) => x.d));
  const bass = sides.flatMap((s, i) => above(s.k.bass, EDGE, line.end).map((p) => ({ from: Math.max(p.from, s.from), to: Math.min(p.to, s.to) })).filter((p) => p.to > p.from).map((p) => ({ d: `M${X(p.from)} ${i ? BASS / 2 + 1 : 2}H${X(p.to)}V${i ? BASS - 2 : BASS / 2 - 1}H${X(p.from)}Z`, class: `rev-bass rev-d${s.deck}` })));
  const color = sides.some((s) => wayOf(s.k.color, s.from, s.to, 0.5).some(([, v]) => Math.abs(v - 0.5) > 0.04)), apart = m.apart.loose ? [] : m.apart.series, tempo = sides.some((s) => tempoWay(r, m, s, s.from, s.to).length);
  const timing = () => { let d = "", last = -Infinity; for (const { t, ms } of apart) { d += `${t - last > 4000 ? "M" : "L"}${X(t).toFixed(1)} ${(TIMING / 2 - (ms / scale.apart) * (TIMING / 2 - 3)).toFixed(2)}`; last = t; } return d; };
  const steps = stepsOf(r, m, axis), marks = steps.filter((x) => x.kind === "beat" || x.kind === "deck"), fx = above(line.beatFx, 0.5, line.end).filter((p) => p.to > axis.ms(axis.from) && p.from < axis.ms(axis.to) && p.to - p.from >= 300);
  const lanes = [
    ...sides.map((s) => ({ name: `Deck ${s.deck}`, title: s.name, tone: `d${s.deck}`, class: "rev-deck", height: 26, items: s.parts.map((p, i) => ({ id: `${s.deck}.${i}`, from: V(p.from), to: V(p.to), name: p.name, label: `Deck ${s.deck}, ${p.name || "a song without parts"}, from beat ${Math.round(axis.of(p.from))}`, data: p })) })),
    { name: "Faders", title: "Fader and crossfader together: up is open", class: "rev-lane", height: FADER, shape: lines(FADER, (s) => path(wayOf(s.k.hand, s.from, s.to), (v) => FADER - 3 - v * (FADER - 6))) },
    { name: "Bass", title: "Audible bass", class: "rev-lane", height: BASS, shape: stretch(all, BASS, both(BASS), ...bass) },
    ...KNOBS.filter(([, key]) => key !== "color" || color).map(([name, key]) => ({ name, title: `${name}, the thin line is 12 o'clock`, class: "rev-lane", height: KNOB, shape: lines(KNOB, (s) => path(wayOf(s.k[key], s.from, s.to, 0.5), (v) => KNOB - 3 - v * (KNOB - 6)), level(KNOB / 2)) })),
    ...(tempo ? [{ name: "Tempo", title: `Tempo against the old song at the start of the mix: the lane is ${scale.tempo} % up and down`, class: "rev-lane", height: TEMPO, shape: lines(TEMPO, (s) => path(tempoWay(r, m, s, s.from, s.to), (v) => TEMPO / 2 - Math.max(-1, Math.min(1, v / scale.tempo)) * (TEMPO / 2 - 3)), level(TEMPO / 2)) }] : []),
    ...(apart.length ? [{ name: "Timing", title: `Distance between the beats: the lane is ${scale.apart} ms up and down, up = deck 2 is ahead`, class: "rev-lane", height: TIMING, shape: stretch(all, TIMING, both(TIMING), level(TIMING / 2), { d: timing(), class: "rev-line rev-apart" }) }] : []),
    ...(marks.length ? [{ name: "Hands", title: "Jog wheel, SYNC, loops, start and stop", class: "rev-lane", height: 24, points: marks.map((x, i) => ({ id: `p${i}`, t: V(x.t), name: x.text, tone: x.deck ? `d${x.deck}` : "quiet", label: `${unitText(axis, x.x)}, ${x.deck ? `deck ${x.deck}, ` : ""}${x.text}`, data: x })) }] : []),
    ...(fx.length ? [{ name: "Beat FX", class: "rev-lane", height: 18, items: fx.map((p, i) => ({ id: `f${i}`, from: Math.max(scale.from * UNIT, V(p.from)), to: Math.min(scale.to * UNIT, V(p.to)), name: "", label: "Beat FX on", data: p })) }] : []),
  ];
  const beats = axis.unit === "beats", clock = (v) => unitText(axis, v / UNIT), view = timeline({ label, from: scale.from * UNIT, to: scale.to * UNIT, lanes, clock, least: 8 * UNIT, ...(beats ? { steps: BEATS, tick: (v) => `${Math.round(v / UNIT)}` } : {}),
    onPick: (item) => onAt((item.from ?? item.t) / UNIT), onTime: (v) => onAt(v / UNIT), onView, readout: (v) => { if (v !== null) onAt(v / UNIT); return []; } });
  /** What both decks did at a beat, as cells. */
  function cells(v) {
    const t = axis.ms(v), i = apart.findLastIndex((x) => x.t <= t), ms = i >= 0 && t - apart[i].t < 2500 ? apart[i].ms : null;
    return [...sides.map((s) => {
      const here = t >= s.from - 1 && t <= s.to + 1, p = here ? placeAt(s.k, s.load, t) : null, part = s.parts.find((x) => t >= x.from && t <= x.to)?.name, eq = KNOBS.map(([name, key]) => [name, at(s.k[key], t, 0.5)]).filter(([, x]) => Math.abs(x - 0.5) > 0.03).map(([name, x]) => `${name} ${knob(x)}`).join(", "), plays = here && at(s.k.play, t);
      return h("div", { class: `rev-cell tl-d${s.deck}` }, h("small", { text: `Deck ${s.deck}` }), h("b", { text: !here ? "another song" : !plays ? "stopped" : [part, p === null ? "" : place(p)].filter(Boolean).join(" ") || "plays" }), h("span", { text: here ? `fader ${Math.round(at(s.k.hand, t, 0) * 100)} %${eq ? `, ${eq}` : ", EQ at 12 o'clock"}` : "" }), h("span", { text: here && at(s.k.tempo, t) ? `${at(s.k.tempo, t).toFixed(1)} BPM` : "" }));
    }), h("div", { class: "rev-cell" }, h("small", { text: "Beats apart" }), h("b", { text: ms === null ? "not measured" : `${Math.abs(Math.round(ms))} ms` }), h("span", { text: ms === null ? "only while both can be heard" : Math.round(ms) ? `deck ${ms > 0 ? 2 : 1} is ahead` : "together" }))];
  }
  return { ...view, cells, steps };
}
const unitText = (axis, v) => { const n = Math.round(v), a = Math.abs(n); return axis.unit === "beats" ? `beat ${n < 0 ? "-" : ""}${a}` : `${n < 0 ? "-" : ""}${Math.floor(a / 60)}:${String(a % 60).padStart(2, "0")}`; };

/** The scale both mixes share: the window, and round limits for tempo and timing. */
export function scaleOf(list) {
  const up = (v, steps) => steps.find((x) => x >= v) ?? steps.at(-1), tempo = Math.max(...list.flatMap(({ mix: { r, m }, axis }) => [m.from, m.to].flatMap((side) => { const s = sideOf(r, m, side, axis); return tempoWay(r, m, side, s.from, s.to).map(([, v]) => Math.abs(v)); })), 0), apart = Math.max(...list.flatMap(({ mix: { m } }) => (m.apart.loose ? [] : m.apart.series.map((x) => Math.abs(x.ms)))), 0);
  return { from: Math.min(...list.map((x) => x.axis.from)), to: Math.max(...list.map((x) => x.axis.to)), tempo: up(tempo, [1, 2, 4, 6, 10, 16, 25, 50]), apart: up(apart, [10, 20, 50, 100, 150, 250]) };
}

const heading = ({ r, m, names }, where) => h("div", { class: "rev-head" }, h("h2", {}, ...names.flatMap((name, i) => [i ? h("span", { class: "rev-to", text: " to " }) : null, h("span", { class: `rev-name tl-d${[m.from, m.to][i].deck}`, title: name, text: short(name, 60) })])), where ? h("p", { class: "tele-sub", text: where(r) }) : null);
function numbersTable(rows, two) {
  const cell = (x) => h("td", {}, x ? h("b", { text: x.value }) : h("span", { text: "not in this mix" }), x?.note ? h("small", { text: x.note }) : null);
  return h("table", { class: `rev-numbers${two ? " rev-two" : ""}` }, h("thead", {}, h("tr", {}, h("th", { scope: "col", text: "What" }), h("th", { scope: "col", text: "This mix" }), two ? h("th", { scope: "col", text: "The other" }) : null, two ? h("th", { scope: "col", text: "Difference" }) : null)),
    h("tbody", {}, rows.map((x) => h("tr", {}, h("th", { scope: "row" }, h("b", { text: x.name }), h("small", { text: x.how })), cell(x.one), two ? cell(x.two) : null, two ? h("td", { class: "rev-by", text: x.by }) : null))));
}

/**
 * One mix, one level below its set. state: { mix: { id } or null, beside: id or null }, kept by the caller. nameOf(session) -> text. toLog(session) -> (ms) => ... or null.
 * onEvening(session, index of the change): that mix in its session. -> { draw(), destroy(), showAt() }
 */
export function viewReview(body, sessions, nameOf, state, { toLog = () => null, onEvening = () => {} } = {}) {
  const list = allMixes(sessions), box = h("div", { class: "rev" }); let roads = [];
  const named = (x) => (sessions.length > 1 ? nameOf(sessions[x.session]) : ""), done = () => { for (const x of roads) x.destroy(); roads = []; };
  if (!list.length) { body.replaceChildren(h("p", { class: "tele-note", text: "There is no mix in these sessions: no two songs were audible together for 4 beats." })); return { draw() {}, destroy() {}, showAt() {} }; }
  const choose = (label, value, none, onchange) => {
    const groups = new Map(); for (const x of list) groups.set(x.session, [...(groups.get(x.session) ?? []), x]);
    const options = (some) => some.map((x) => h("option", { value: x.id, selected: x.id === value, text: x.title })), select = h("select", { "aria-label": label, onchange: () => onchange(select.value) }, none ? h("option", { value: "", selected: !value, text: none }) : null, sessions.length > 1 ? [...groups].map(([s, some]) => h("optgroup", { label: nameOf(sessions[s]) }, options(some))) : options(list));
    return h("label", { class: "rev-pick" }, h("span", { text: label }), select);
  };

  function render() {
    done(); const mix = list.find((x) => x.id === state.mix) ?? list[0], other = list.find((x) => x.id === state.beside && x !== mix) ?? null; state.mix = mix.id; state.beside = other?.id ?? null;
    const shown = [mix, other].filter(Boolean), beats = shown.every((x) => x.m.beats !== null && axisOf(x.r, x.m).unit === "beats"), some = shown.map((x) => ({ mix: x, axis: axisOf(x.r, x.m, beats) })), scale = scaleOf(some), k = list.indexOf(mix), log = toLog(mix.r);
    const go = (id) => { state.mix = id; if (state.beside === id) state.beside = null; render(); }, beside = (id) => { state.beside = id || null; render(); }, chip = (text, run, off = false) => h("button", { type: "button", class: "tele-chip", disabled: off, onclick: run }, text);
    const moment = some.map(() => h("div", { class: "rev-cells" })), slide = h("input", { type: "range", min: Math.ceil(scale.from), max: Math.floor(scale.to), step: 1, value: 0, "aria-label": beats ? "Beat of the mix" : "Second of the mix", oninput: () => show(Number(slide.value)) }), now = h("output", { class: "rev-now" });
    const lanes = [beats ? "Counted in beats from the point where both songs are first audible." : "Counted in seconds from the point where both songs are first audible, because one song has no beat grid.", "Shaded: both songs are audible.", `Tempo: ${scale.tempo} % up and down, against the old song at the start.`, some.some((x) => !x.mix.m.apart.loose && x.mix.m.apart.series.length) ? `Timing: ${scale.apart} ms up and down, up is deck 2 ahead.` : ""], legend = lanes.filter(Boolean).join(" ");
    let zooming = false;
    roads = some.map(({ mix: x, axis }, i) => road(x, axis, scale, { label: `Mix of ${x.names[0]} into ${x.names[1]}`, onAt: (v) => show(v), onView: (a, b) => { if (zooming || roads.length < 2) return; zooming = true; roads[1 - i]?.show(a, b); zooming = false; } }));
    function show(v) {
      const w = Math.max(scale.from, Math.min(scale.to, v)); slide.value = String(Math.round(w)); now.textContent = cap(unitText(some[0].axis, w)); slide.setAttribute("aria-valuetext", now.textContent);
      roads.forEach((x, i) => { x.cursor(w * UNIT); const inside = w >= some[i].axis.from - 0.5 && w <= some[i].axis.to + 0.5; moment[i].replaceChildren(...(inside ? x.cells(w) : [h("p", { class: "tele-sub", text: "No recording at this position." })])); });
    }
    const card = (i) => h("section", { class: "tele-card rev-card", "aria-label": i ? "The other mix" : "This mix" }, heading(some[i].mix, () => [named(some[i].mix), i ? "the other mix" : "", `${some[i].mix.title.split("  ")[0]} into the session`].filter(Boolean).join(", ")), roads[i].node, i ? null : h("div", { class: "rev-slide" }, now, slide), moment[i], i ? null : h("p", { class: "tele-sub rev-legend", text: legend }));
    const rows = sideBySide(numbersOf(mix.r, mix.m, some[0].axis), other ? numbersOf(other.r, other.m, some[1].axis) : []), near = besides(list, mix);
    const happened = (i) => h("ol", { class: "rev-steps" }, roads[i].steps.map((x) => h("li", { class: `rev-k-${x.kind}` }, h("button", { type: "button", onclick: () => { show(x.x); roads[i].node.scrollIntoView({ block: "center", behavior: gently() }); } }, h("time", { text: unitText(some[i].axis, x.x) }), h("i", { class: x.deck ? `tl-d${x.deck}` : "", "aria-hidden": "true" }), h("span", {}, x.deck ? h("small", { text: `Deck ${x.deck}  ` }) : null, x.text)))));
    const v = verdict(mix.m), pickers = h("div", { class: "rev-picks" }, choose("Mix", mix.id, "", go), choose("Compare with", other?.id ?? "", "no other mix", beside), near.length ? h("div", { class: "rev-near" }, near.map((x) => chip(`${cap(x.why)}${x.mix.session === mix.session ? "" : `, ${nameOf(sessions[x.mix.session])}`}`, () => beside(x.mix.id)))) : null);
    const picks = fold("Another mix, or two mixes side by side", pickers), open = box.querySelector(".rev-choose .tele-fold")?.open || Boolean(other); picks.open = open;
    box.replaceChildren(...[
      h("div", { class: "rev-ways" }, chip("← Back to the set", () => onEvening(mix.session, mix.index)), chip("Previous", () => go(list[k - 1].id), k === 0), chip("Next", () => go(list[k + 1].id), k === list.length - 1), log ? chip("In the log", () => log(mix.m.at)) : null),
      answer(`${v.word}${v.number ? `, ${v.number}` : ""}`, v.why), card(0), other ? card(1) : null, h("div", { class: "tele-folds rev-choose" }, picks),
      folds(fold(other ? "Both mixes in numbers" : "The mix in numbers", h("div", {}, h("p", { class: "tele-sub", text: `Calculated from the recording of the player: faders, knobs, tempo and beat grids. The numbers cannot show whether the mix sounded good.${other ? " The last column shows the difference between the two mixes." : ""}` }), h("div", { class: "rev-scroll" }, numbersTable(rows, Boolean(other))))),
        fold("Timeline of the mix", h("div", {}, h("p", { class: "tele-sub", text: `${beats ? "At beat 0 both songs are first audible." : "At 0:00 both songs are first audible. Without a beat grid the page counts in seconds."} Click a line to see it above.` }), h("div", { class: other ? "rev-both-steps" : "" }, some.map((x, i) => h("div", {}, other ? h("h3", { text: i ? "The other mix" : "This mix" }) : null, happened(i)))))))].filter(Boolean));
    show(0);
  }
  body.replaceChildren(box); render();
  return { draw() {}, showAt() {}, destroy: done };
}
export const mixCount = (sessions) => plural(allMixes(sessions).length, "mix", "mixes");
