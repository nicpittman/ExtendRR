/*
 * ExtendRR Studio: a time line with lanes, for anything that has a beginning and an end. Zoom, pan, a cursor through all lanes, and
 * things in the lanes that can be pointed at and walked through by keyboard. It knows nothing of what it shows: Telemetry gives
 * it songs, Diagnose the lines of a log. Look: css/timeline-view.css. Names may come from files: they are only ever set as text.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 *
 *   const view = timeline({ label, from, to, lanes, clock, ... });   box.append(view.node);
 *
 *   label      what it is, for screen readers                  from, to   the whole time, in ms (from = 0 if left out)
 *   lanes      from top to bottom, see below                   clock      (ms, withSeconds) -> text, for ruler and cursor
 *   least      the closest zoom shows so many ms (10,000)      tools      more buttons for the row on top
 *   steps      distances the ruler may have, in ms             tick       (ms) -> text of the ruler, where it is not the clock
 *   onPick     (item) it was clicked or Enter was pressed      onTime     (ms) an empty place was clicked
 *   readout    (ms, item or null) -> rows of the readout beside the pointer, [] = none. A row: { tone, value, label }
 *
 *   onView     (from, to) after a zoom, a pan or another width of the page
 *
 *   A lane: { name, title (long name), height (px), tone, class, names, items, points, shape }
 *   names      "above": each name has a line of its own over its box and may run on to the next one in the lane
 *   items      [{ id, from, to, name, more, nr, tone, class, shape, label, data }]: a box as wide as it lasted. name is cut where
 *              the box ends and stays in sight while its box does; `more` stands behind it where there is room; a box too short
 *              for a name shows nr. label: the whole thing in words, for screen readers. data: yours
 *   points     [{ id, t, name, tone, label, data }]: moments. Where they stand too close they become one mark with their
 *              number, and a click on that zooms in on them
 *   shape      something drawn behind, made with stretch(): an area or a line over the whole time
 *   tone       d1, d2 (the decks), ok, warn, bad, quiet, or a class of your own that sets --tone
 *
 *   view: { node, view() -> { from, to }, show(from, to), whole(), cursor(ms or null, follow), pick(id or null, inSight), destroy() }
 *   Keys: left and right go from thing to thing in a lane, up and down to the next lane, Enter opens, + and - zoom, 0 shows
 *   all, Shift + left and right move the view.
 */
import { h } from "./dom.js";

const SVG = "http://www.w3.org/2000/svg", SECOND = 1000, MINUTE = 60 * SECOND, HOUR = 60 * MINUTE;
const STEPS = [1, 2, 5, 10, 15, 30].map((n) => n * SECOND).concat([1, 2, 5, 10, 15, 30].map((n) => n * MINUTE), [1, 2, 4, 8].map((n) => n * HOUR));
const TICK = 92, NEAR = 15, EDGE = 10;     // pixels between two times of the ruler; points closer than this are one mark; so near the end a mark stands inside
const minutes = (ms) => { const s = Math.max(0, Math.floor(ms / 1000)), two = (n) => String(n).padStart(2, "0"); return `${Math.floor(s / 3600)}:${two(Math.floor(s / 60) % 60)}:${two(s % 60)}`; };

/** A drawing that is stretched to its box: width and height are its own units, so its x can be ms. Lines keep their thickness. */
export function stretch(width, height, ...paths) {
  const svg = document.createElementNS(SVG, "svg");
  svg.setAttribute("viewBox", `0 0 ${Math.max(1, width)} ${height}`); svg.setAttribute("preserveAspectRatio", "none"); svg.setAttribute("aria-hidden", "true"); svg.classList.add("tl-shape");
  for (const { d, class: name, style } of paths) {
    const path = document.createElementNS(SVG, "path");
    path.setAttribute("d", d); path.setAttribute("vector-effect", "non-scaling-stroke"); if (name) path.setAttribute("class", name); if (style) path.setAttribute("style", style);
    svg.append(path);
  }
  return svg;
}
/** The rows of a readout: also of use outside of the time line. */
export const readoutRows = (rows) => rows.map((r) => h("div", {}, r.tone ? h("i", { class: `tl-${r.tone}` }) : null, r.value ? h("b", { text: r.value }) : null, r.label ? h("span", { text: r.label }) : null));

export function timeline({ label, from = 0, to, lanes, clock = minutes, least = 10000, steps = STEPS, tick = null, tools = [], onPick = null, onTime = null, onView = null, readout = null }) {
  const all = Math.max(1, to - from), most = Math.max(1, all / Math.min(all, least)), pc = (ms) => `${((ms - from) / all) * 100}%`, tone = (t) => (t ? ` tl-${t}` : "");
  let zoom = 1, picked = null, atCursor = null, frame = 0, ticked = "", drag = null;

  const ruler = h("div", { class: "tl-ruler", "aria-hidden": "true" }), grid = h("div", { class: "tl-grid", "aria-hidden": "true" }), hover = h("div", { class: "tl-line tl-hover", hidden: true }), head = h("div", { class: "tl-line tl-head", hidden: true }), chip = h("span");
  head.append(chip);
  const items = new Map(), rows = lanes.map((lane) => {
    const row = h("div", { class: `tl-lane${lane.class ? ` ${lane.class}` : ""}${tone(lane.tone)}`, style: `height:${lane.height ?? 40}px` }), list = [];
    if (lane.shape) row.append(lane.shape);
    const above = lane.names === "above", sorted = [...(lane.items ?? [])].sort((a, b) => a.from - b.from);
    if (above) row.classList.add("tl-above");
    for (const [i, item] of sorted.entries()) {
      const short = item.nr ?? "", named = item.name || short !== "", room = above && named ? Math.max(item.to, sorted.slice(i + 1).find((x) => x.name)?.from ?? to) : item.to;
      const node = h("div", { class: `tl-item${item.class ? ` ${item.class}` : ""}${tone(item.tone ?? lane.tone)}`, role: "button", tabindex: "-1", "aria-label": item.label ?? item.name, style: `left:${pc(item.from)};width:${((room - item.from) / all) * 100}%` },
        h("div", { class: "tl-box", style: room > item.to ? `width:${((item.to - item.from) / (room - item.from)) * 100}%` : null }, item.shape ?? null),
        named ? h("span", { class: "tl-name" }, short !== "" ? h("i", { text: short }) : null, item.name ? h("b", { text: item.name }) : null, item.more ? h("small", { text: item.more }) : null) : null);
      items.set(item.id, { item, node, row: list }); list.push({ item, node, t: item.from });
      row.append(node);
    }
    return { lane, row, list, marks: [], points: [...(lane.points ?? [])].sort((a, b) => a.t - b.t) };
  });
  const wide = h("div", { class: "tl-wide" }, ruler, grid, ...rows.map((r) => r.row), hover, head), scroll = h("div", { class: "tl-scroll" }, wide), tip = h("div", { class: "tl-tip", hidden: true });
  const button = (text, title, run) => h("button", { type: "button", class: "tl-button", title, "aria-label": title, onclick: run }, text);
  const bar = h("div", { class: "tl-tools" }, ...tools, h("span", { class: "tl-gap" }), button("−", "Zoom out", () => by(1 / 1.6)), button("+", "Zoom in", () => by(1.6)), button("All", "Show everything", () => whole()));
  const heads = h("div", { class: "tl-heads" }, h("span", { class: "tl-ruler" }), ...lanes.map((lane) => h("span", { class: `tl-lane-name${tone(lane.tone)}`, style: `height:${lane.height ?? 40}px`, title: lane.title ?? lane.name }, lane.name ?? "")));
  const node = h("div", { class: "tl", role: "group", "aria-label": label }, bar, h("div", { class: "tl-body" }, heads, scroll, tip));

  const width = () => scroll.clientWidth || 1, timeAt = (clientX) => { const box = wide.getBoundingClientRect(); return Math.max(from, Math.min(to, from + ((clientX - box.left) / box.width) * all)); };
  const view = () => ({ from: from + (scroll.scrollLeft / (width() * zoom)) * all, to: from + ((scroll.scrollLeft + width()) / (width() * zoom)) * all });

  /* ---- zoom: only the width changes, every place inside is a share of it ---- */
  function set(next, at, x) {              // the time `at` stays x pixels from the left edge
    zoom = Math.max(1, Math.min(most, next)); wide.style.width = `${zoom * 100}%`;
    scroll.scrollLeft = ((at - from) / all) * width() * zoom - x;
    node.classList.toggle("tl-zoomed", zoom > 1.001); gather(); ruled(); seen();
  }
  const by = (factor) => { const v = view(), at = atCursor !== null && atCursor > v.from && atCursor < v.to ? atCursor : (v.from + v.to) / 2; set(zoom * factor, at, ((at - v.from) / (v.to - v.from)) * width()); };
  const show = (a, b) => { const span = Math.max(b - a, all / most); set(all / span, (a + b) / 2, width() / 2); };
  const whole = () => set(1, from, 0);

  let told = "";
  const seen = () => { const v = view(), key = `${v.from} ${v.to} ${width()}`; if (onView && key !== told) { told = key; onView(v.from, v.to); } };
  /* ---- the ruler: only what can be seen, and a little on both sides ---- */
  function ruled() {
    const pixels = (width() * zoom) / all, step = steps.find((s) => s * pixels >= (tick ? TICK / 2 : TICK)) ?? steps.at(-1), v = view(), pad = v.to - v.from, a = Math.max(from, v.from - pad), b = Math.min(to, v.to + pad), first = Math.ceil(a / step), last = Math.floor(b / step), key = `${step} ${first} ${last} ${zoom}`;
    if (key === ticked) return; ticked = key;
    const times = Array.from({ length: Math.max(0, last - first + 1) }, (_, i) => (first + i) * step);
    ruler.replaceChildren(...times.filter((t) => (to - t) * pixels > 44).map((t) => h("span", { style: `left:${pc(t)}`, text: tick ? tick(t) : clock(t, step < MINUTE) }))); grid.replaceChildren(...times.map((t) => h("i", { style: `left:${pc(t)}` })));
  }
  /* ---- points that stand too close are one mark ---- */
  function gather() {
    const pixels = (width() * zoom) / all;
    for (const r of rows) {
      if (!r.points.length) continue;
      const groups = [];
      for (const p of r.points) { const g = groups.at(-1); if (g && (p.t - g.at(-1).t) * pixels < NEAR && (p.t - g[0].t) * pixels < 4 * NEAR) g.push(p); else groups.push([p]); }
      if (groups.length === r.marks.length && groups.every((g, i) => g.length === r.marks[i].group.length)) continue;
      const focus = r.marks.some((m) => m.node === document.activeElement);
      for (const m of r.marks) m.node.remove();
      r.marks = groups.map((group) => {
        const one = group.length === 1 ? group[0] : null, worst = one ?? group.find((p) => p.tone === "bad") ?? group.find((p) => p.tone === "warn") ?? group[0], at = one ? one.t : (group[0].t + group.at(-1).t) / 2;
        const item = one ?? { id: null, group, t: at, from: group[0].t, to: group.at(-1).t, name: `${group.length}`, data: null };
        return { group, item, t: at, node: h("div", { class: `tl-point${tone(worst.tone ?? r.lane.tone)}${one ? "" : " tl-many"}${(to - at) * pixels < EDGE ? " tl-last" : (at - from) * pixels < EDGE ? " tl-first" : ""}${one?.class ? ` ${one.class}` : ""}`, role: "button", tabindex: "-1", style: `left:${pc(at)}`, "aria-label": one ? one.label ?? one.name : `${group.length} entries close together. Enter zooms in` }, one ? null : String(group.length)) };
      });
      r.row.append(...r.marks.map((m) => m.node)); if (focus) r.marks[0]?.node.focus({ preventScroll: true });
      for (const [id, x] of items) if (x.point && x.row === r) items.delete(id);
      for (const m of r.marks) if (m.item.id != null) items.set(m.item.id, { item: m.item, node: m.node, row: r, point: true });
    }
    reach();
  }

  /* ---- keyboard: one stop for Tab, then arrows ---- */
  const things = (r) => [...r.list, ...r.marks].sort((a, b) => a.t - b.t);
  const find = (target) => { const n = target.closest?.(".tl-item, .tl-point"); if (!n) return null; for (const [i, r] of rows.entries()) { const list = things(r), k = list.findIndex((x) => x.node === n); if (k >= 0) return { lane: i, list, k, thing: list[k] }; } return null; };
  function reach(on = null) {
    const every = rows.flatMap(things), stop = on ?? every.find((x) => x.node === document.activeElement) ?? every.find((x) => picked != null && x.item.id === picked) ?? every[0];
    for (const x of every) x.node.tabIndex = x === stop || x.node === stop?.node ? 0 : -1;
  }
  const go = (thing) => { if (!thing) return; reach(thing); thing.node.focus({ preventScroll: true }); inSight(thing.item.from ?? thing.t, thing.item.to ?? thing.t); };
  function inSight(a, b) {
    const v = view(), room = v.to - v.from; if (zoom <= 1 || (a >= v.from && b <= v.to) || (a < v.from && b > v.to)) return;
    const at = b - a > room ? a : (a + b) / 2 - room / 2; scroll.scrollLeft = ((at - from) / all) * width() * zoom;
  }
  const open = (thing) => { if (thing.item.group) { const pad = (thing.item.to - thing.item.from) * 0.4 + 1500; show(thing.item.from - pad, thing.item.to + pad); } else onPick?.(thing.item); };
  node.addEventListener("keydown", (event) => {
    if (event.target.closest("button, input, a") || event.altKey || event.metaKey || event.ctrlKey) return;
    const f = find(event.target), v = view(), pan = (n) => { scroll.scrollLeft += n * width() * 0.25; };
    if (event.key === "+" || event.key === "=") by(1.6); else if (event.key === "-") by(1 / 1.6); else if (event.key === "0") whole();
    else if (event.shiftKey && event.key === "ArrowRight") pan(1); else if (event.shiftKey && event.key === "ArrowLeft") pan(-1);
    else if (!f) return;
    else if (event.key === "Enter" || event.key === " ") open(f.thing); else if (event.key === "ArrowRight") go(f.list[f.k + 1]); else if (event.key === "ArrowLeft") go(f.list[f.k - 1]);
    else if (event.key === "Home") go(f.list[0]); else if (event.key === "End") go(f.list.at(-1));
    else if (event.key === "ArrowDown" || event.key === "ArrowUp") {
      const d = event.key === "ArrowDown" ? 1 : -1; let i = f.lane + d; while (rows[i] && !things(rows[i]).length) i += d;
      if (rows[i]) go(things(rows[i]).reduce((best, x) => (Math.abs(x.t - f.thing.t) < Math.abs(best.t - f.thing.t) ? x : best)));
    } else if (event.key === "Escape") { tip.hidden = true; return; } else return;
    event.preventDefault(); if (v.from !== view().from || v.to !== view().to) tip.hidden = true;
  });

  /* ---- pointer: readout, click, and dragging the view ---- */
  function say(t, item, x) {
    const lines = readout?.(t, item) ?? []; tip.hidden = !lines.length; if (!lines.length) return;
    tip.replaceChildren(...readoutRows(lines));
    const w = tip.offsetWidth, left = scroll.offsetLeft + x, room = scroll.offsetLeft + width();
    tip.style.left = `${Math.max(0, left + 16 + w > room ? left - 16 - w : left + 16)}px`;
  }
  const quiet = () => { hover.hidden = true; tip.hidden = true; };
  scroll.addEventListener("pointermove", (event) => {
    if (drag) { const moved = event.clientX - drag.x; if (Math.abs(moved) > 4) drag.moved = true; if (drag.moved) { scroll.scrollLeft = drag.left - moved; quiet(); } return; }
    if (event.pointerType === "touch") return;
    const t = timeAt(event.clientX); hover.hidden = false; hover.style.left = pc(t); say(t, find(event.target)?.thing.item ?? null, event.clientX - scroll.getBoundingClientRect().left);
  });
  scroll.addEventListener("pointerdown", (event) => { if (event.button === 0 && event.pointerType !== "touch") { drag = { x: event.clientX, left: scroll.scrollLeft, moved: false }; } });
  const drop = () => { const was = drag; drag = null; return was?.moved; };
  let dragged = false; const up = () => { dragged = Boolean(drop()); }; window.addEventListener("pointerup", up); window.addEventListener("pointercancel", up);
  scroll.addEventListener("pointerleave", quiet);
  wide.addEventListener("click", (event) => { if (dragged) { dragged = false; return; } const f = find(event.target); if (f) { reach(f.thing); open(f.thing); } else onTime?.(timeAt(event.clientX)); });
  node.addEventListener("focusin", (event) => { const f = find(event.target); if (f && event.target.matches(":focus-visible")) { const box = (f.thing.node.querySelector(".tl-box") ?? f.thing.node).getBoundingClientRect(), edge = scroll.getBoundingClientRect(); say(null, f.thing.item, Math.max(0, Math.min(width(), box.left + box.width / 2 - edge.left))); } });
  node.addEventListener("focusout", quiet);
  scroll.addEventListener("wheel", (event) => {
    if (!event.ctrlKey && !event.metaKey) return;      // fingers apart on a trackpad come as this
    event.preventDefault(); const t = timeAt(event.clientX); set(zoom * Math.exp(-event.deltaY * (event.deltaMode ? 0.05 : 0.008)), t, event.clientX - scroll.getBoundingClientRect().left); quiet();
  }, { passive: false });
  scroll.addEventListener("scroll", () => { if (!frame) frame = requestAnimationFrame(() => { frame = 0; ruled(); seen(); }); });
  const size = new ResizeObserver(() => { ticked = ""; gather(); ruled(); seen(); }); size.observe(scroll);

  function cursor(t, follow = false) {
    atCursor = t; head.hidden = t === null; if (t === null) return;
    head.style.left = pc(t); chip.textContent = clock(t, true); head.classList.toggle("tl-late", (t - from) / all > 0.93); head.classList.toggle("tl-early", (t - from) / all < 0.003);
    if (follow && zoom > 1) { const v = view(), room = v.to - v.from; if (t > v.to - room * 0.1 || t < v.from) scroll.scrollLeft = ((t - room * 0.1 - from) / all) * width() * zoom; }
  }
  function pick(id, see = true) {
    items.get(picked)?.node.classList.remove("tl-on"); picked = id; const x = items.get(id); reach();
    if (x) { x.node.classList.add("tl-on"); if (see) inSight(x.item.from ?? x.item.t, x.item.to ?? x.item.t); }
  }
  gather(); ruled();
  return { node, view, show, whole, cursor, pick, destroy() { size.disconnect(); cancelAnimationFrame(frame); window.removeEventListener("pointerup", up); window.removeEventListener("pointercancel", up); } };
}
