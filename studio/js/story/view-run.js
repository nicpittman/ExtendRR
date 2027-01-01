/*
 * ExtendRR Studio, the story of a log: one run on the page: the first look, the time line with the moment under it, and everything that
 * happened. They follow each other: a click in one of them shows the same moment in the others.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { since } from "../diagnostics-words.js";
import { h } from "../dom.js";
import { timeline } from "../timeline-view.js";
import { actionText } from "./keys.js";
import { lanesOf } from "./lanes.js";
import { listView } from "./view-list.js";
import { momentView } from "./view-moment.js";
import { topView } from "./view-top.js";

/** A place that was asked for is shown with this much around it; a key this near to the pointer is meant. */
const AROUND_MS = 120000, NEAR_PX = 7;
const smooth = () => (matchMedia("(prefers-reduced-motion: reduce)").matches ? "auto" : "smooth");

/** Fills `box`. raw(nr) -> a line of the log; at: the first moment, on the log's clock; notice: a node under the first look. -> { at(), goTo(t), destroy() } */
export function runView(box, run, { raw, at = null, notice = null }) {
  const { axis, lanes, hands } = lanesOf(run), moment = momentView(run); let cursor = at ?? run.falls[0]?.t ?? run.began;
  const set = (t, follow = false) => { cursor = Math.max(axis.from, Math.min(axis.to, t)); view.cursor(cursor, follow); moment.pin(cursor); };
  function goTo(t, event) {
    set(t); if (AROUND_MS < axis.to - axis.from) view.show(t - AROUND_MS / 2, t + AROUND_MS / 2);
    if (event) list.show(event); else list.near(t);
    view.node.scrollIntoView({ block: "center", behavior: smooth() });
  }
  /** What the pointer is on, in words. */
  function readout(t, item) {
    const now = t ?? item?.t ?? item?.from ?? cursor; moment.show(now);
    if (item?.group) return [{ value: since(item.from), label: `to ${since(item.to)}: ${item.group.length} entries. Click to see them` }, ...item.group.slice(0, 5).map((p) => ({ tone: p.tone, value: since(p.t), label: p.name }))];
    const v = view.view(), key = item ? null : hands.at(now, ((v.to - v.from) / Math.max(1, view.node.clientWidth)) * NEAR_PX);
    if (key) return [{ tone: `st-${key.place}`, value: since(key.t), label: actionText(key) }];
    if (!item) return [{ value: since(now), label: "" }];
    return item.t !== undefined ? [{ tone: item.tone, value: since(item.t), label: item.name }] : [{ value: since(now), label: item.data?.card?.result || [item.name, item.more].filter(Boolean).join(", ") || item.label }];
  }
  const view = timeline({
    label: "Log on a timeline", from: axis.from, to: axis.to, lanes, clock: since, least: 8000, readout,
    onPick(item) {
      const d = item.data ?? {}, t = item.t ?? item.from, event = d.event ?? (d.card ? run.events.find((x) => x.card === d.card.id) : d.song ? run.events.find((x) => x.song === d.song) : null);
      set(t); view.pick(item.id, false); if (event) list.show(event); else list.near(t);
    },
    onTime(t) { set(t); view.pick(null, false); list.near(t); },
  });
  const list = listView(run, raw, {
    go(t, event, opened) { set(t, true); view.pick(`e${event.id}`); const v = view.view(), half = (v.to - v.from) / 2; if (opened && (t < v.from || t > v.to)) view.show(t - half, t + half); },
  });
  view.node.addEventListener("pointerleave", moment.back); view.node.addEventListener("focusout", moment.back);
  box.replaceChildren(...[topView(run, { go: goTo, filter: (kind) => list.filter(kind) }), notice, h("section", { class: "st-time st-card-box", "aria-label": "Timeline" }, view.node, moment.node), list.node].filter(Boolean));
  hands.follow(); set(cursor); if (at !== null) goTo(at, null);
  return { at: () => cursor, goTo, destroy() { for (const part of [view, hands, list]) part.destroy(); box.replaceChildren(); } };
}
