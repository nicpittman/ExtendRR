/*
 * ExtendRR Studio, the story of a log: everything that happened as a list of sentences. A narrow strip at the left edge has the
 * colours of the time line: the screen, deck 1, deck 2. Search, choose kinds, open a row for its raw lines. Only the rows near
 * the window are in the page, so a hundred thousand of them scroll as well as fifty.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { since } from "../diagnostics-words.js";
import { h } from "../dom.js";
import { screenAt } from "./look.js";
import { understood } from "./story.js";

/** kind -> [chip, where the kind belongs to in the time line's colours] */
const KINDS = [["songs", "Songs"], ["keys", "Keys"], ["screens", "Screens"], ["effects", "Effects"], ["settings", "Settings"], ["messages", "Messages"], ["tests", "Tests"], ["machine", "Processor and memory"], ["start", "Start"], ["technical", "Internal"], ["raw", "Not explained"]];
const SIZE = 60, ROW_PX = 28, RAW_MOST = 60, WAIT_MS = 140;
const number = (n) => n.toLocaleString("en");
/** Song names are set apart in the sentence; everything is only ever set as text. */
const say = (text) => text.split(/(«[^»]*»)/).filter(Boolean).map((part) => (part.startsWith("«") ? h("b", { text: part.slice(1, -1) }) : part));

export function listView(run, raw, { go }) {
  const kinds = new Set(), counts = new Map(); for (const e of run.events) counts.set(e.kind, (counts.get(e.kind) ?? 0) + 1);
  let every = false, words = "", shown = [], blocks = [], open = null, timer = 0;
  const box = h("div", { class: "st-list", role: "list", "aria-label": "What happened", tabindex: "-1" }), count = h("p", { class: "st-count", "aria-live": "polite" }), foot = h("p", { class: "st-foot" });
  const search = h("input", { type: "search", placeholder: "Search", "aria-label": "Search in the story and in the raw lines", oninput: () => { clearTimeout(timer); timer = setTimeout(() => { words = search.value.trim().toLowerCase(); build(); }, WAIT_MS); } });
  const chips = KINDS.filter(([k]) => counts.has(k)).map(([k, name]) => { const chip = h("button", { type: "button", class: `st-chip st-k-${k}`, "aria-pressed": "false", onclick: () => { if (kinds.has(k)) kinds.delete(k); else kinds.add(k); press(); build(); } }, h("i", { "aria-hidden": "true" }), name, h("small", { text: number(counts.get(k)) })); chip.dataset.kind = k; return chip; });
  const press = () => { for (const c of chips) c.setAttribute("aria-pressed", String(kinds.has(c.dataset.kind))); };

  function strip(e) {
    const s = screenAt(run, e.t), deck = (d) => { const song = run.songs[d].some((x) => x.from <= e.t && x.to > e.t); return h("i", { class: song ? `tl-d${d}${run.plays[d].some((x) => x.from <= e.t && x.to > e.t) ? " st-on" : ""}` : "" }); };
    return h("span", { class: "st-strip", "aria-hidden": "true" }, h("i", { class: `st-on tl-st-${run.opened && e.t < run.began ? "before" : s?.what ?? "stock"}` }), deck(1), deck(2));
  }
  function cardOf(e) {
    const c = run.tests[e.card]; if (!c) return null;
    return h("div", { class: `st-card${c.level === "warning" ? " st-warning" : ""}` }, h("strong", { text: c.title }), h("span", { text: `${since(c.from)} to ${since(c.to)}${c.stopped ? ", stopped" : ""}` }), c.result ? h("p", { text: c.result }) : null,
      c.rows.length ? h("dl", {}, ...c.rows.flatMap((r) => [h("dt", { text: r.what || "Result" }), h("dd", { class: r.level ? `st-${r.level}` : "" }, r.word ? h("b", { text: `${r.word} ` }) : null, r.text)])) : null);
  }
  const lines = (e) => { const all = [...new Set(e.lines)], pre = h("pre", { text: all.slice(0, RAW_MOST).map((nr) => `${nr}  ${raw(nr).trim()}`).join("\n") }); return h("div", { class: "st-raw" }, h("small", { text: all.length > RAW_MOST ? `The first ${RAW_MOST} of ${number(all.length)} lines of the log, with their numbers` : `${all.length === 1 ? "The line" : `The ${all.length} lines`} of the log, with ${all.length === 1 ? "its number" : "their numbers"}` }), pre); };
  function row(e) {
    const on = open === e.id, card = e.card !== undefined ? cardOf(e) : null;
    const node = h("div", { class: `st-row st-k-${e.kind}${e.level ? ` st-${e.level}` : ""}${e.rank > 1 ? " st-quiet" : ""}${on ? " st-open" : ""}`, role: "listitem" },
      h("button", { type: "button", class: "st-line", "aria-expanded": String(on) }, strip(e), h("time", { text: since(e.t) }), h("i", { class: "st-dot", "aria-hidden": "true" }), h("span", { class: "st-say" }, ...(e.text ? say(e.text) : [e.kind])), e.by ? h("small", { text: e.by }) : null), card, on ? lines(e) : null);
    node.dataset.id = String(e.id); return node;
  }

  /* ---- blocks: a block far from the window is empty and keeps its height ---- */
  const fill = (b) => { if (b.full) return; b.full = true; b.node.replaceChildren(...b.events.map(row)); b.node.style.height = ""; };
  const empty = (b) => { if (!b.full || b.node.contains(document.activeElement)) return; const high = b.node.offsetHeight; b.full = false; b.node.replaceChildren(); b.node.style.height = `${high}px`; };
  const watch = new IntersectionObserver((list) => { for (const { target, isIntersecting } of list) { const b = blocks[Number(target.dataset.nr)]; if (b?.node === target) (isIntersecting ? fill : empty)(b); } }, { root: box, rootMargin: "900px 0px" });
  const found = (e) => e.text.toLowerCase().includes(words) || e.by?.toLowerCase().includes(words) || e.lines.some((nr) => raw(nr).toLowerCase().includes(words));
  function build() {
    shown = run.events.filter((e) => (kinds.size ? kinds.has(e.kind) : every || words || e.rank < 3) && (!words || found(e)));
    watch.disconnect(); blocks = [];
    for (let i = 0; i < shown.length; i += SIZE) { const events = shown.slice(i, i + SIZE), node = h("div", { class: "st-block", style: `height:${events.length * ROW_PX}px` }); node.dataset.nr = String(blocks.length); blocks.push({ node, events, full: false }); }
    box.replaceChildren(...blocks.map((b) => b.node), ...(shown.length ? [] : [h("p", { class: "st-none", text: words ? "No entry contains these words." : "This log has no entries of this kind." })]));
    box.scrollTop = 0; if (blocks[0]) fill(blocks[0]); for (const b of blocks) watch.observe(b.node);
    count.textContent = words || kinds.size ? `${number(shown.length)} of ${number(run.events.length)}` : "";
  }

  const place = (index) => { const b = blocks[Math.floor(index / SIZE)]; if (!b) return null; fill(b); return b.node.children[index % SIZE] ?? null; };
  function bring(index, focus) {
    const node = place(index); if (!node) return null; const top = node.getBoundingClientRect().top - box.getBoundingClientRect().top + box.scrollTop, high = box.clientHeight;
    if (focus !== "near" || top < box.scrollTop || top > box.scrollTop + high - 40) box.scrollTop = Math.max(0, top - high * 0.35);
    return place(index);
  }
  const redraw = (id) => { const index = shown.findIndex((e) => e.id === id); const node = index >= 0 && blocks[Math.floor(index / SIZE)].full ? place(index) : null; if (node) { const focus = node.contains(document.activeElement), next = row(shown[index]); node.replaceWith(next); if (focus) next.querySelector(".st-line").focus({ preventScroll: true }); } };
  function choose(id) { const was = open; open = open === id ? null : id; if (was !== null) redraw(was); if (open !== null) redraw(open); }

  box.addEventListener("click", (event) => {
    const line = event.target.closest(".st-line"); if (!line) return; const id = Number(line.parentElement.dataset.id), e = run.events[id]; choose(id); go(e.t, e, open === id);
  });
  box.addEventListener("keydown", (event) => {
    const step = { ArrowDown: 1, ArrowUp: -1, PageDown: 12, PageUp: -12 }[event.key], line = event.target.closest(".st-line"); if (!step || !line) return;
    event.preventDefault(); const at = shown.findIndex((e) => e.id === Number(line.parentElement.dataset.id)), to = Math.max(0, Math.min(shown.length - 1, at + step)); bring(to, "near")?.querySelector(".st-line").focus({ preventScroll: true });
  });

  const share = understood(run), inner = run.events.length - run.events.filter((e) => e.rank < 3).length;
  const more = h("button", { type: "button", class: "text-link st-more", "aria-pressed": "false", onclick: () => { every = !every; more.setAttribute("aria-pressed", String(every)); more.textContent = label(); build(); } }), label = () => (every ? "Show the story only" : `Show everything, also ${number(inner)} measurements and internal steps`); more.textContent = label();
  foot.append(`${number(run.lines)} lines, ${run.unknown ? `${(Math.floor(share * 1000) / 10).toFixed(1)} % explained. ${number(run.unknown)} ${run.unknown === 1 ? "line is" : "lines are"} not explained yet and ${run.unknown === 1 ? "is" : "are"} shown as in the log. ` : "all explained. "}${run.cut ? "The last line is not complete: the end of the log may be missing. " : ""}${run.odd ? `${number(run.odd)} ${run.odd === 1 ? "line has" : "lines have"} an impossible time and ${run.odd === 1 ? "is" : "are"} shown in the order of the log. ` : ""}`, more);
  build();
  return {
    node: h("section", { class: "st-story", "aria-label": "Everything that happened" }, h("div", { class: "st-tools" }, h("h3", { text: "Everything that happened" }), search, count), h("div", { class: "st-chips", role: "group", "aria-label": "Only these kinds" }, ...chips), box, foot),
    /** Shows one event, opened; clears the filters when they hide it. */
    show(e) { let at = shown.indexOf(e); if (at < 0) { kinds.clear(); words = search.value = ""; press(); if (e.rank === 3) { every = true; more.textContent = label(); } build(); at = shown.indexOf(e); } if (open !== e.id) choose(e.id); bring(at); },
    /** Brings a moment into sight. */
    near(t) { let a = 0, b = shown.length; while (a < b) { const m = (a + b) >> 1; if (shown[m].t <= t) a = m + 1; else b = m; } const node = bring(Math.max(0, a - 1)); if (node) { box.querySelector(".st-here-now")?.classList.remove("st-here-now"); node.classList.add("st-here-now"); } },
    filter(kind) { kinds.clear(); if (kind) kinds.add(kind); press(); build(); box.scrollIntoView({ block: "nearest" }); },
    destroy() { watch.disconnect(); clearTimeout(timer); },
  };
}
