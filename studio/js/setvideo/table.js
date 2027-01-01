/*
 * ExtendRR Studio, set video: the songs as a table to correct or to type in. It changes the list it is given and says so with changed().
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { h } from "../dom.js";
import { clock } from "./plan.js";
import { seconds } from "./setlist-text.js";

/** get() -> { songs, offset }; now() -> the place of the preview in seconds; go(seconds); changed(). -> { node, draw } */
export function songTable({ get, now, go, changed }) {
  const sort = (songs) => songs.sort((a, b) => a.t - b.t);
  const place = (song, t) => { song.t = t; delete song.over; delete song.guessed; sort(get().songs); changed(); draw(); };
  const body = h("tbody"), node = h("div", { class: "tool-table sv-songs" },
    h("table", {}, h("thead", {}, h("tr", {}, ["Starts at", "Artist", "Title", "BPM", "Key", ""].map((x) => h("th", { scope: "col" }, x)))), body),
    h("button", { class: "button secondary", type: "button", onclick: add }, "Add a song here"));
  function add() {
    const { songs, offset } = get(), song = { t: (songs.length ? now() : 0) + offset, title: "", artist: "", bpm: 0, key: "" };
    songs.push(song); place(song, song.t);
    body.children[songs.indexOf(song)].querySelector(".sv-artist").focus();
  }
  function row(song, n) {
    const { songs, offset } = get(), at = clock(song.t - offset, song.t - offset >= 3600);
    const field = (what, label, value, act) => h("td", {}, h("input", { type: "text", value: String(value), "aria-label": `${label} of song ${n + 1}`, class: `sv-${what}`, spellcheck: "false", autocomplete: "off", onchange: ({ target }) => act(target) }));
    const words = (what, label) => field(what, label, song[what], (target) => { song[what] = target.value.trim(); changed(); });
    const button = (text, label, act) => h("button", { type: "button", title: label, "aria-label": `${label}: song ${n + 1}`, onclick: act }, text);
    return h("tr", { class: song.guessed ? "guessed" : null },
      field("t", "Start", at, (target) => { const t = seconds(target.value); if (t === null) target.value = at; else place(song, t + offset); }), words("artist", "Artist"), words("title", "Title"),
      field("bpm", "BPM", song.bpm || "", (target) => { song.bpm = Math.max(0, Number(target.value.replace(",", ".")) || 0); changed(); }), words("key", "Key"),
      h("td", { class: "sv-row" }, button("Show", "Go to this position", () => go(Math.max(0, (song.over ?? song.t) - offset))), button("Here", "Start at the preview position", () => place(song, now() + offset)),
        button("Remove", "Remove", () => { songs.splice(songs.indexOf(song), 1); changed(); draw(); })));
  }
  function draw() { body.replaceChildren(...get().songs.map(row)); }
  return { node, draw };
}
