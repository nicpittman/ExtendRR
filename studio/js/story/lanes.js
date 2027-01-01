/*
 * ExtendRR Studio, the story of a log: a run -> the lanes of the time line (js/timeline-view.js), from top to bottom: what was on the
 * screen, both decks, the hands, effects, what was changed, messages, tests, the processor, memory and the sound.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { since } from "../diagnostics-words.js";
import { stretch } from "../timeline-view.js";
import { handsLane } from "./dense.js";
import { lasted } from "./look.js";

const LEVEL_TONE = { error: "bad", warning: "warn", note: "quiet", good: "ok" };
/** The time shown: from power-on, or from the first line when the beginning is not in the log. */
export const axisOf = (run) => { const from = run.opened ? 0 : run.began; return { from, to: Math.max(run.to, from + 1000) }; };
const plain = (text) => text.replace(/[«»]/g, "");

function screenLane(run) {
  const items = [];
  for (const [i, s] of run.screens.entries()) {
    const from = i === 0 && run.opened && run.began > 2000 ? run.began : s.from; if (s.to <= from) continue;
    items.push({ id: `s${i}`, from, to: s.to, name: s.name, more: s.detail, class: `tl-st-${s.what}`, label: `${s.name} ${s.detail}, ${since(from)} to ${since(s.to)}`, data: { screen: s } });
  }
  if (run.opened && run.began > 2000) items.unshift({ id: "before", from: 0, to: run.began, name: "The player starts", class: "tl-st-before", label: "The player starts, before ExtendRR", data: {} });
  return { name: "Screen", title: "Screens", height: 28, items };
}

function deckLane(run, deck) {
  const plays = run.plays[deck];
  const items = run.songs[deck].map((s, i) => {
    const to = Math.max(s.to, s.from + 1), own = plays.filter((p) => p.from < to && p.to > s.from), d = own.map((p) => { const a = Math.max(p.from, s.from) - s.from, b = Math.min(p.to, to) - s.from; return `M${a} 0H${b}V10H${a}Z`; }).join("");
    const ms = own.reduce((sum, p) => sum + Math.min(p.to, to) - Math.max(p.from, s.from), 0);
    return { id: `d${deck}${i}`, from: s.from, to, name: s.name, more: s.artist ?? "", shape: d ? stretch(to - s.from, 10, { d, class: run.exact || run.paired ? "st-plays" : "st-plays st-guess" }) : null, label: `Deck ${deck}: ${s.name}, ${since(s.from)} to ${since(to)}${ms ? `, played ${lasted(ms)}` : ""}`, data: { song: s, played: ms } };
  });
  return { name: `Deck ${deck}`, tone: `d${deck}`, height: 30, items, class: "st-deck" };
}

const event = (e, tone, name = plain(e.text)) => ({ id: `e${e.id}`, t: e.t, name, tone, label: `${since(e.t)} ${name}`, data: { event: e } });

/** An area under steps, for numbers of 0 to 100. */
function area(points, axis, value, high = 100) {
  let d = ""; for (const p of points) { const y = (high - Math.min(high, value(p))).toFixed(1), a = p.from - axis.from, b = p.t - axis.from; d += `M${a} ${high}V${y}H${b}V${high}Z`; }
  return d;
}

export function lanesOf(run) {
  const axis = axisOf(run), all = axis.to - axis.from, hands = handsLane(run.hands, axis), lanes = [screenLane(run), deckLane(run, 1), deckLane(run, 2)];
  if (run.hands.length) lanes.push({ name: "Hands", title: "Buttons, knobs and faders", height: 46, class: "st-hands", shape: hands.node });
  if (run.effects.length) lanes.push({ name: "Effects", title: "Beat FX in use", height: 24, items: run.effects.map((f, i) => ({ id: `f${i}`, from: f.from, to: f.to, name: f.name, class: "tl-st-fx", label: `${f.name}, on at ${since(f.from)} for ${lasted(f.to - f.from)}`, data: { effect: f } })) });
  const settings = run.events.filter((e) => e.kind === "settings" && e.rank === 1); if (settings.length) lanes.push({ name: "Changes", title: "Changed settings", height: 24, points: settings.map((e) => event(e, "ok")) });
  const said = run.events.filter((e) => e.kind === "messages" && e.rank < 3); if (said.length) lanes.push({ name: "Messages", title: "Messages, warnings and errors", height: 24, points: said.map((e) => event(e, LEVEL_TONE[e.level] ?? "quiet")) });
  if (run.tests.length) lanes.push({ name: "Tests", title: "Tests and practice on the player", height: 24, items: run.tests.map((c) => ({ id: `t${c.id}`, from: c.from, to: Math.max(c.to, c.from + 1000), name: c.title, more: c.word ?? "", tone: c.level === "warning" ? "warn" : null, class: "tl-st-tests", label: `${c.title}, ${since(c.from)}: ${c.result}`, data: { card: c } })) });
  if (run.cpu.length) lanes.push({ name: "Core 1", title: "Load of core 1: stock screen and buttons", height: 26, class: "st-core", shape: stretch(all, 100, { d: area(run.cpu, axis, (c) => c.a), class: "st-area" }, { d: `M0 50H${all}`, class: "st-half" }) }, { name: "Core 2", title: "Load of core 2: sound, Master Tempo and ExtendRR screens", height: 26, class: "st-core st-second", shape: stretch(all, 100, { d: area(run.cpu, axis, (c) => c.b), class: "st-area" }, { d: `M0 50H${all}`, class: "st-half" }) });
  if (run.memory.length > 1) { const most = Math.max(...run.memory.map((m) => m.left), 1), y = (m) => (100 - (m.left / most) * 88).toFixed(1); lanes.push({ name: "Memory", title: "Free memory", height: 20, class: "st-memory", shape: stretch(all, 100, { d: run.memory.map((m, i) => `${i ? "L" : "M"}${m.t - axis.from} ${y(m)}`).join(""), class: "st-line" }) }); }
  const sound = run.sound.filter((s) => s.s > 0); if (sound.length || run.gaps) lanes.push({ name: "Sound", title: "Sound measurement: green = no gap", height: 14, items: joined(sound).map((s, i) => ({ id: `a${i}`, from: s.from, to: s.to, name: "", tone: s.gaps ? "bad" : s.near ? "warn" : "ok", class: "st-sound", label: `Sound, ${since(s.from)} to ${since(s.to)}: ${s.gaps ? `${s.gaps} gaps` : "no gap"}`, data: { sound: s } })), points: run.events.filter((e) => e.level === "error" && /ran dry/.test(e.text)).map((e) => event(e, "bad")) });
  return { axis, lanes, hands };
}
/** Measurements that touch and say the same are one stretch. */
function joined(list) {
  const out = [];
  for (const s of list) { const from = Math.max(0, s.t - s.s * 1000), last = out.at(-1); if (last && from - last.to < 5000 && Boolean(last.gaps) === Boolean(s.gaps) && Boolean(last.near) === Boolean(s.near)) { last.to = s.t; last.gaps += s.gaps; } else out.push({ from, to: s.t, gaps: s.gaps, near: s.near ?? 0 }); }
  return out;
}
