/*
 * ExtendRR Studio, the story of a log: the lane of the hands. Thousands of keys and knob movements: far out one sees how much was
 * done, close up every single key with its name. Drawn on one canvas as wide as the window
 * and only what can be seen, so an hour of keys costs as much as a minute. The time line stretches the lane; this one follows it.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { h } from "../dom.js";
import { actionName, HELD_MS, SHIFT } from "./keys.js";

/** Closer than this many pixels for each key on average: heaps instead of names. */
const NAMES_PX = 34, HEAP_PX = 5, FONT = "11px Inter, ui-sans-serif, system-ui, sans-serif", ROWS = 3;
const PLACES = ["d1", "d2", "browse", "mixer"];
const short = (a) => `${actionName(a).replace(/ on deck \d$/, "").replace(/^top of the wheel$/, "touch").replace(/^browse knob$/, a.steps ? `turn ${a.steps}` : "push")}${a.n > 1 && !a.steps ? ` ×${a.n}` : ""}`;

/** actions: run.hands, sorted by time. axis: { from, to }. -> { node, paint(), at(t, ms) -> the action nearest to t within ms } */
export function handsLane(actions, axis) {
  const canvas = h("canvas", { "aria-hidden": "true" }), node = h("div", { class: "st-dense" }, canvas), all = axis.to - axis.from, list = actions.filter((a) => a.id !== SHIFT);
  let frame = 0, tones = null;
  const first = (t) => { let a = 0, b = list.length; while (a < b) { const m = (a + b) >> 1; if (list[m].t < t) a = m + 1; else b = m; } return a; };
  function paint() {
    frame = 0; const scroll = node.closest(".tl-scroll"); if (!scroll || !scroll.clientWidth) return;
    const width = scroll.clientWidth, height = node.clientHeight, ratio = window.devicePixelRatio || 1, whole = node.clientWidth || width, px = whole / all, from = axis.from + scroll.scrollLeft / px, to = from + width / px;
    if (canvas.width !== Math.round(width * ratio) || canvas.height !== Math.round(height * ratio)) { canvas.width = Math.round(width * ratio); canvas.height = Math.round(height * ratio); canvas.style.width = `${width}px`; canvas.style.height = `${height}px`; }
    if (!tones) { const css = getComputedStyle(node); tones = Object.fromEntries([...PLACES, "text", "heap"].map((name) => [name, css.getPropertyValue(`--st-${name}`).trim() || "#7d919e"])); }
    const c = canvas.getContext("2d"); c.setTransform(ratio, 0, 0, ratio, 0, 0); c.clearRect(0, 0, width, height);
    const a = Math.max(0, first(from) - 40), b = first(to), seen = b - a, x = (t) => (t - from) * px;
    if (seen * NAMES_PX > width) {                                        // far out: heaps
      const bins = new Map(); let most = 4;
      for (let i = a; i < b; i++) { const k = Math.floor(((list[i].t - axis.from) * px) / HEAP_PX); const n = (bins.get(k) ?? 0) + 1; bins.set(k, n); if (n > most) most = n; }
      c.fillStyle = tones.heap; for (const [k, n] of bins) { const high = Math.max(1.5, Math.sqrt(n / most) * (height - 3)); c.fillRect(k * HEAP_PX - (from - axis.from) * px, height - 1 - high, HEAP_PX - 1, high); }
      return;
    }
    c.font = FONT; c.textBaseline = "middle"; const free = new Array(ROWS).fill(-Infinity), row = height / ROWS;
    for (let i = a; i < b; i++) {
      const k = list[i], left = x(k.t), long = Math.max(3, x(Math.max(k.to, k.t + (k.held >= HELD_MS ? k.held : 0))) - left), text = short(k), wide = c.measureText(text).width + 14;
      let r = free.findIndex((end) => end <= left); const named = r >= 0; if (!named) r = i % ROWS; else free[r] = left + Math.max(wide, long) + 4;
      const y = r * row; c.fillStyle = tones.heap; c.globalAlpha = 0.25; if (long > 4) c.fillRect(left, y + 2, long, row - 4); c.globalAlpha = 1; c.fillStyle = tones[k.place]; c.fillRect(left, y + 2, 2, row - 4);
      if (named) { c.fillStyle = tones.text; c.fillText(text, left + 7, y + row / 2 + 0.5); }
    }
  }
  const ask = () => { if (!frame) frame = requestAnimationFrame(paint); };
  let off = () => {};
  /** Call it once the time line is on the page. */
  const follow = () => { const scroll = node.closest(".tl-scroll"); if (!scroll) return; const size = new ResizeObserver(ask); size.observe(node); scroll.addEventListener("scroll", ask, { passive: true }); off = () => { size.disconnect(); scroll.removeEventListener("scroll", ask); cancelAnimationFrame(frame); }; ask(); };
  const at = (t, ms) => { let best = null; for (let i = Math.max(0, first(t - ms) - 1); i < list.length && list[i].t <= t + ms; i++) { const k = list[i], away = t < k.t ? k.t - t : Math.max(0, t - k.to); if (away <= ms && (!best || away < best.away)) best = { k, away }; } return best?.k ?? null; };
  return { node, paint: ask, follow, at, destroy: () => off() };
}
