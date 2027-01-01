/*
 * ExtendRR Studio, the story of a log: the first look: one sentence, a few figures that lead to their place, at most five places
 * worth a look, and two runs side by side.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { since } from "../diagnostics-words.js";
import { h } from "../dom.js";
import { compare, figures, lookHere, verdict } from "./look.js";

const WORD = { error: "Needs a look", warning: "Worth a look", good: "No problems found" };

/** go(t, event or null) shows a moment; filter(kind) shows a kind in the list. */
export function topView(run, { go, filter }) {
  const v = verdict(run), here = lookHere(run), numbers = figures(run);
  const figure = (f) => { const to = f.filter || f.t !== undefined; return h(to ? "button" : "div", { class: `st-figure st-${f.level}`, ...(to ? { type: "button", title: f.filter ? "Show them in the list" : `Go to ${since(f.t)}`, onclick: () => { if (f.filter) filter(f.filter); if (f.t !== undefined && !f.filter) go(f.t, null); } } : {}) }, h("small", { text: f.name }), h("strong", { text: f.value }), h("span", { text: f.text })); };
  return h("div", { class: `st-top st-${v.level}` },
    h("div", { class: "st-verdict" }, h("i", { "aria-hidden": "true" }), h("div", {}, h("small", { text: WORD[v.level] }), h("h2", { text: v.text, "data-story-verdict": v.level }))),
    h("div", { class: "st-figures" }, ...numbers.map(figure)),
    here.length ? h("div", { class: "st-here" }, h("h3", { text: "Check this" }), h("ol", {}, ...here.map((x) => h("li", { class: `st-${x.level}` },
      h("button", { type: "button", class: "st-go", onclick: () => go(x.t, x.event), title: "Show on the timeline" }, since(x.t)),
      h("div", {}, h("strong", { text: x.title }), x.plain ? null : h("p", { text: x.why }), x.todo ? h("p", { class: "st-todo", text: x.todo }) : null,
        x.before?.length ? h("details", {}, h("summary", { text: "The 10 seconds before" }), h("ul", {}, ...x.before.map((e) => h("li", {}, h("b", { text: since(e.t) }), ` ${e.text.replace(/[«»]/g, "")}`)))) : null))))) : null);
}

/** Two runs: a table of the figures, the better one marked. */
export function compareView(a, b, names) {
  const mark = (f, better) => h("td", { class: better ? "st-better" : "" }, h("strong", { text: f.value }), f.text ? h("span", { text: ` ${f.text}` }) : null);
  return h("div", { class: "st-compare" }, h("h3", { text: "Two logs side by side" }), h("div", { class: "st-table" }, h("table", {}, h("thead", {}, h("tr", {}, h("th", {}), ...names.map((n) => h("th", { scope: "col", text: n })))),
    h("tbody", {}, h("tr", {}, h("th", { scope: "row", text: "Version" }), ...[a, b].map((r) => h("td", { text: r.build || "unknown" }))), ...compare(a, b).map((r) => h("tr", {}, h("th", { scope: "row", text: r.name }), mark(r.a, r.better === "a"), mark(r.b, r.better === "b")))))));
}
