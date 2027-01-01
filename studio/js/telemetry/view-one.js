/*
 * ExtendRR Studio, Telemetry, "How it went": one set. The answer in a line, the evening on a time line, and what was played of each song with a
 * verdict on every mix between them. All other numbers and the list to copy fold out at the end.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { answer, fold, folds, gently, terms } from "./frame.js";
import { AGAIN } from "./evening.js";
import { BEST } from "./learn.js";
import { h } from "../dom.js";
import { DEFINITION } from "./mixes.js";
import { shapeOf } from "./shape.js";
import { stripsOf } from "./strips.js";
import { answerOf } from "./verdict.js";
import { between, changesTable, setTable } from "./view-evening.js";
import { viewSet } from "./view-set.js";
import { evening, figures } from "./view-top.js";
import { clock, lasted, plural } from "./words.js";

/** What is not as it should be with this recording, in words. */
export function notes({ session, line }) {
  const out = [];
  if (session.endedFull) out.push(`The recorder was full at ${clock(line.end)}. Later data is missing.`);
  if (session.damage.length) out.push(`Parts of this file are damaged or missing (${session.damage.join("; ")}). This page shows only the complete parts.`);
  if (session.keysLost) out.push(`${plural(session.keysLost, "key press or release", "key presses and releases")} could not be recorded.`);
  if (session.thinned) out.push("This was a long or busy session, so small movements of faders and knobs were left out. All button presses are included.");
  return out;
}

/** What the words of a set mean; the same on "How to improve". */
export const TERMS = [
  ["Clean", `the beats at most ${BEST.apart} ms apart, no two basses for ${AGAIN.basses} beats, no far keys for ${AGAIN.farBeats} beats. From ${BEST.apart} to ${AGAIN.apart} ms a mix is nearly clean. A mix beyond one of these limits is worth another try. The file cannot show whether the mix sounded good.`],
  ["A mix", `${DEFINITION} A faster change is a cut. If the new song starts after the old one has stopped, there is no overlap.`],
  ["Beats apart", "the median in the mix, measured between the two beat grids. An inaccurate grid changes the result."],
  ["By hand", "SYNC was never on between loading the new song and the end of the mix. One press of SYNC sets tempo and beats, so the mix then counts as a mix with SYNC."],
  ["Phrases aligned", "in the middle of the mix the phrases of both songs start on the same beat, counted in 32 beats. This needs the songs' phrases from rekordbox."],
  ["Tempo and key of a transition", "the original values of the songs, without the slider. The BPM at the top includes the slider."],
];

/** toLog(ms) or null: opens the log of this session at that moment. onReview(index of a change): that mix step by step. */
export function viewOne(body, r, { toLog = null, onReview = null } = {}) {
  const strips = stripsOf(r), shapes = new Map(strips.map((x) => [x.song, null])); for (const n of shapes.keys()) shapes.set(n, shapeOf(r.line.songs.get(n)));
  const links = (ms) => (toLog ? [h("button", { type: "button", class: "tele-chip", onclick: () => toLog(ms) }, "In the log")] : []), index = (strip) => `s${strips.indexOf(strip)}`, heard = strips.filter((x) => x.heard.length).length;
  const mood = h("button", { type: "button", class: "tele-chip", "aria-pressed": "false", onclick: () => mood.setAttribute("aria-pressed", String(!view.node.classList.toggle("tele-plain"))) }, "Energy and tempo");
  const view = evening(r, strips, shapes, { tools: [h("h2", { text: "The set" }), mood], onSong: (strip) => set.song(strip), onMix: (i) => set.mix(i) });
  view.node.classList.add("tele-plain");
  const set = viewSet(r, strips, shapes, { links, tools: [], onReview, onTime: (t, follow) => view.cursor(t, follow), onSong: (strip) => { view.pick(index(strip), true); view.node.scrollIntoView({ block: "center", behavior: gently() }); }, onMix: (i) => view.pick(i === null ? null : `m${i}`, i !== null) });
  body.replaceChildren(...notes(r).map((text) => h("p", { class: "tele-note", text })), answer(answerOf(r), `${plural(heard, "song")} in ${lasted(r.line.end)}. Click a mix for details.`),
    h("section", { class: "tele-card tele-over", "aria-label": "The set" }, view.node), set.node,
    folds(fold("More numbers of this set", figures(r, strips)), fold("All transitions in numbers", changesTable(r, (i) => set.mix(i))), fold("Tests, games and practice", between(r.log)), fold("Set list to copy", setTable(r)), fold("Definitions", terms(TERMS))));
  return { draw() { set.draw(); }, showMix(i) { set.mix(i); }, showAt(ms) { view.cursor(ms, true); view.node.scrollIntoView({ block: "center" }); }, destroy() { set.destroy(); view.destroy(); } };
}
