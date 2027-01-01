/*
 * ExtendRR Studio, the story of a log: one moment in words, under the time line: what was on the screen, which songs, what was
 * pressed last, how busy the player was. It follows the pointer, and stays at the cursor when the pointer is gone.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { since } from "../diagnostics-words.js";
import { h } from "../dom.js";
import { actionText, SHIFT } from "./keys.js";
import { lastAt, screenAt } from "./look.js";

const ago = (ms) => (ms < 1500 ? "just now" : ms < 90000 ? `${Math.round(ms / 1000)} s before` : `${Math.round(ms / 60000)} min before`);
const first = (s) => s.charAt(0).toUpperCase() + s.slice(1);
/** Numbers of the processor stand for the 10 to 60 s before their line. */
const cpuAt = (run, t) => run.cpu.find((c) => c.from <= t && c.t >= t) ?? null;

/** [{ name, tone, value, more }] of a moment. Pure. */
export function moment(run, t, hands = run.hands.filter((a) => a.id !== SHIFT)) {
  const rows = [], screen = run.opened && t < run.began ? null : screenAt(run, t);
  rows.push({ name: "Screen", tone: `st-${screen?.what ?? "before"}`, value: screen ? screen.name : "The player starts", more: screen?.detail ?? "" });
  for (const deck of [1, 2]) {
    const song = run.songs[deck].find((s) => s.from <= t && s.to >= t), play = run.plays[deck].find((p) => p.from <= t && p.to >= t);
    rows.push({ name: `Deck ${deck}`, tone: `d${deck}`, value: song ? song.name : "Empty", more: !song ? "" : play ? `${play.guess ? "probably plays" : "plays"} since ${since(play.from)}` : run.exact || (run.paired && t >= run.knownFrom && t <= run.knownTo) ? "does not play" : "" });
  }
  const key = lastAt(hands, t), fx = run.effects.find((f) => f.from <= t && f.to >= t), cpu = cpuAt(run, t), mem = lastAt(run.memory, t);
  rows.push({ name: "Last buttons", tone: key ? `st-${key.place}` : "quiet", value: key ? first(actionText(key)) : run.hands.length ? "None yet" : "Not in this log", more: key ? ago(t - Math.min(t, key.to)) : "" });
  if (fx) rows.push({ name: "Effect", tone: "st-fx", value: fx.name, more: `on since ${since(fx.from)}` });
  rows.push({ name: "Cores 1 and 2", tone: "st-menu", value: cpu ? `${Math.round(cpu.a)} % and ${Math.round(cpu.b)} %` : "Not measured here", more: cpu ? cpu.workers.slice(0, 2).map((w) => `${w.name} ${Math.round(w.p)} %`).join(", ") : "" });
  if (mem) rows.push({ name: "Memory", tone: "st-list", value: `${mem.left} MB free`, more: "" });
  return rows;
}

export function momentView(run) {
  const time = h("b", { class: "st-when" }), cells = h("div", { class: "st-cells" }), node = h("div", { class: "st-moment", "aria-live": "off" }, time, cells), hands = run.hands.filter((a) => a.id !== SHIFT);
  let shown = -Infinity, pinned = 0;
  function show(t) {
    if (Math.abs(t - shown) < 40) return; shown = t; time.textContent = since(t);
    cells.replaceChildren(...moment(run, t, hands).map((r) => h("div", { class: `tl-${r.tone}` }, h("small", { text: r.name }), h("strong", { text: r.value, title: r.value }), h("span", { text: r.more, title: r.more }))));
  }
  return { node, show, pin(t) { pinned = t; show(t); }, back: () => show(pinned) };
}
