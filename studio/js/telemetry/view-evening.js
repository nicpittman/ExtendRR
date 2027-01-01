/*
 * ExtendRR Studio, Telemetry: the parts of one evening that are a table: every change of song in numbers, and the songs in order to copy.
 * And the sentence about what else ran in between (from the log). Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { h } from "../dom.js";
import { setList, setText } from "./evening.js";
import { songName } from "./numbers.js";
import { clock, countText, plural, row, short } from "./words.js";

/** "Headroom test 0:12 to 0:16" and so on, or null. Its times are the ones under the bars. */
export function between(log) {
  if (!log) return null;
  const parts = log.stretches.map((x) => `${x.what} ${clock(x.from, true)} to ${clock(x.to, true)}${x.out ? " (not counted)" : ""}`);
  const each = new Map(); for (const x of log.said) each.set(x.what, [...(each.get(x.what) ?? []), x.t]);                  // the same words again and again are told once
  const list = [...each], said = list.slice(0, 4).map(([what, times]) => `player message "${short(what, 60)}" ${times.length > 1 ? `${times.length} times, first ` : ""}at ${clock(times[0], true)}`);
  if (list.length > 4) said.push(`and ${plural(list.length - 4, "more message")}`);
  for (const x of log.fell) said.push(`the screen ${x.what} stopped at ${clock(x.t, true)}`);
  if (log.crashed) said.push("the player stopped at the end: see Diagnose");
  return parts.length + said.length ? h("p", { class: "tele-sub tele-between", text: `${[...parts, ...said].join("; ")}.` }) : null;
}

const COLUMNS = [["No."], ["At"], ["From"], ["To"], ["Length", "length"], ["Bass swap", "bass"], ["Tempo", "tempo"], ["Key", "key"], ["Beats apart", "apart"], ["Matched", "by"]];
/** Every change of song; a click opens it in the set. null without one. */
export function changesTable(r, onMix) {
  if (!r.changes.length) return null;
  const name = (side) => songName(r.line.songs.get(side.song), side.song);
  const line = (m, i) => { const cells = row(m); return h("tr", { onclick: () => onMix(i) }, h("td", {}, h("button", { type: "button", "aria-label": `Show transition ${i + 1}` }, i + 1)), h("td", { text: clock(m.at) }), ...[m.from, m.to].map((side) => h("td", { class: "song", title: name(side), text: name(side) })), ...COLUMNS.slice(4).map(([, key]) => h("td", { class: "r", text: cells[key] }))); };
  return h("div", { class: "tele-table" }, h("div", { class: "tele-scroll" }, h("table", {}, h("thead", {}, h("tr", {}, COLUMNS.map(([label, key]) => h("th", { scope: "col", class: key ? "r" : null, text: label })))), h("tbody", {}, r.changes.map(line)))), h("p", { class: "tele-sub", text: countText(r) }));
}

export function setTable(r) {
  const list = setList(r), status = h("span", { class: "tele-copied", role: "status" });
  const copy = h("button", { type: "button", class: "tele-chip", onclick: async () => {
    try { await navigator.clipboard.writeText(setText(r, list)); status.textContent = "Copied"; } catch { status.textContent = "This browser cannot copy. Select the list and copy it"; }
  } }, "Copy as text");
  const start = list[0]?.t ?? 0, line = (x) => { const song = r.line.songs.get(x.song); return h("tr", {}, h("td", { text: clock(x.t - start, true) }), h("td", { class: "song", title: songName(song, x.song) }, songName(song, x.song), song?.artist ? h("small", { text: ` ${song.artist}` }) : null), h("td", { class: "r", text: x.bpm ? x.bpm.toFixed(1) : "" }), h("td", { class: "r", text: x.key })); };
  if (!list.length) return null;
  return h("div", {}, h("div", { class: "tele-row" }, h("p", { class: "tele-sub", text: `${plural(list.length, "song")} audible for 30 seconds or more. Times start with the first song, as in a set list for a recording.` }), h("div", { class: "tele-tools" }, status, copy)),
    h("div", { class: "tele-scroll tele-songlist" }, h("table", {}, h("thead", {}, h("tr", {}, [["At"], ["Song"], ["BPM", "r"], ["Key", "r"]].map(([label, c]) => h("th", { scope: "col", class: c, text: label })))), h("tbody", {}, list.map(line)))));
}
