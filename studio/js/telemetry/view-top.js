/*
 * ExtendRR Studio, Telemetry: the evening as in a music program: both decks with the songs in their real shape, the mixes between them,
 * bright where one is worth another try, what else ran, and energy and tempo as one quiet line; and the key figures of a set.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { h } from "../dom.js";
import { stretch, timeline } from "../timeline-view.js";
import { asideOf } from "./aside.js";
import { keyName } from "./session-file.js";
import { setList } from "./evening.js";
import { keyRoad, phrases, timing } from "./learn.js";
import { songName, spread } from "./numbers.js";
import { clipPaths, energyOf } from "./shape.js";
import { sectionsOf } from "./strips.js";
import { verdict } from "./verdict.js";
import { at, placeAt } from "./timeline.js";
import { clock, lasted, place, plural, short } from "./words.js";

const FEW = 3;                             // a middle value of fewer mixes than this is none

/** The figures that are worth the first line. Only what the file carries. [{ value, label, how }] */
export function figuresOf(r, strips) {
  const heard = strips.filter((x) => x.heard.length), mixes = r.changes.filter((c) => c.kind === "mix" && !c.during), t = timing(r), p = phrases(r), k = keyRoad(r, strips), bpm = setList(r).map((x) => x.bpm).filter(Boolean), out = [];
  const length = spread(mixes.map((m) => (m.begun || m.unfinished ? null : m.beats)));
  out.push({ value: plural(heard.length, "song"), label: `in ${lasted(r.line.end)}`, how: "Audible songs, counted each time you played them. The time is from the start of the recording to its end." });
  out.push({ value: plural(mixes.length, "mix", "mixes"), label: length.n >= FEW ? `usually ${Math.round(length.middle)} beats long` : "both songs heard together", how: "Both songs are audible for at least 4 beats. The length is the median of all mixes." });
  if (t.hand.n >= FEW) out.push({ value: `${Math.round(t.hand.middle)} ms apart`, label: `beats, ${plural(t.hand.n, "mix", "mixes")} by hand`, how: "Median distance between the beats while both songs were audible. By hand: SYNC was never on between loading the new song and the end of the mix." });
  if (t.sync.n >= FEW) out.push({ value: `${Math.round(t.sync.middle)} ms apart`, label: `beats, ${plural(t.sync.n, "mix", "mixes")} with SYNC`, how: "The same for mixes in which SYNC was on, at least for a moment." });
  else if (t.all.sync && t.hand.n < FEW) out.push({ value: `${t.all.hand} and ${t.all.sync}`, label: "mixes by hand and with SYNC", how: "With SYNC: it was on between loading the new song and the end of the mix, at least for a moment." });
  if (p.known >= FEW) out.push({ value: `${p.line} of ${p.known}`, label: "mixes with aligned phrases", how: "In the middle of the mix the phrases of both songs start on the same beat, counted in 8 bars." });
  if (k.known >= FEW) out.push({ value: `${k.fit} of ${k.known}`, label: "keys fit the one before", how: "The same key, the relative key, or one step on the key wheel." });
  if (bpm.length > 1) { const a = Math.min(...bpm).toFixed(0), b = Math.max(...bpm).toFixed(0); out.push({ value: a === b ? a : `${a} to ${b}`, label: "BPM", how: "The tempo of each song in the middle of its playing time, including the slider." }); }
  return out;
}
export const figures = (r, strips) => h("dl", { class: "tele-figs" }, figuresOf(r, strips).map((x) => h("div", { title: x.how }, h("dt", { text: x.label }), h("dd", { text: x.value }))));

/** What is known about a song and one time it was played, as rows of a readout. */
export function songRows(r, strip) {
  const song = r.line.songs.get(strip.song), about = [song?.bpm ? `${song.bpm.toFixed(1)} BPM` : "", keyName(song?.key)].filter(Boolean).join(", ");
  return [{ tone: `d${strip.deck}`, value: songName(song, strip.song), label: song?.title ? song.artist : "" }, about ? { value: about, label: "" } : null,
    strip.heard.length ? { value: `${clock(strip.from, true)} to ${clock(strip.to, true)}`, label: "in the set" } : { label: "It played with the fader down, so it was not audible" },
    strip.heard.length ? { value: `${Math.round(strip.share * 100)} %`, label: `of the song, ${place(strip.first)} to ${place(strip.last)} of ${place(strip.lengthMs)}` } : null].filter(Boolean);
}
const now = (r, strip, t) => {
  const k = r.line.decks[strip.deck], x = strip.stretches.find((y) => t >= y.t0 && t < y.t1); if (!x) return null;
  const p = placeAt(k, strip.load, t), song = r.line.songs.get(strip.song), section = p === null ? null : sectionsOf(song).findLast((q) => q.from <= p + 250);
  return { p, words: [p === null ? "" : place(p), section?.kind ? section.name.toLowerCase() : "", x.heard ? (at(k.hand, t, 1) < 0.97 ? `fader ${Math.round(at(k.hand, t, 0) * 100)} %` : "") : "not in the room", at(k.sync, t) ? "SYNC" : ""].filter(Boolean).join(", ") };
};
export const mixWords = (m) => (m.kind === "cut" ? "cut" : m.kind === "next" ? "one after another" : [m.beats === null ? plural(Math.round(m.ms / 1000), "second") : plural(Math.max(1, Math.round(m.beats)), "beat"), m.apart.loose ? "not matched" : m.apart.typical === null ? "" : `${Math.round(m.apart.typical)} ms apart`, m.apart.loose ? "" : m.sync.by === "hand" ? "by hand" : "SYNC"].filter(Boolean).join(" · "));

const mixSaid = (m) => { const v = verdict(m); return v.number ? `${v.word}, ${v.number}` : v.word; };

/** Energy as an area and tempo as a line, both without a scale: they say where it went up and down; the numbers stand in the readout. */
function mood(r, strips, shapes, end) {
  const H = 100, e = energyOf(r, strips, shapes), list = setList(r).filter((x) => x.bpm), low = Math.min(...list.map((x) => x.bpm)), high = Math.max(...list.map((x) => x.bpm)), wide = Math.max(4, high - low), Y = (v) => 50 - ((v - (low + high) / 2) / wide) * 72;
  let d = `M0 ${H}`, p = ""; for (const x of e) d += `L${Math.min(end, x.t)} ${(H - x.v * 92).toFixed(1)}`;
  list.forEach((x, i) => { const y = Y(x.bpm).toFixed(1); p += `${i ? "L" : "M"}${x.t} ${y}L${list[i + 1]?.t ?? Math.min(end, x.t + x.heardMs)} ${y}`; });
  return { shape: stretch(end, H, { d: `${d}L${end} ${H}Z`, class: "w-energy" }, ...(p ? [{ d: p, class: "w-tempo" }] : [])), labels: list.filter((x, i) => !i || x.bpm.toFixed(0) !== list[i - 1].bpm.toFixed(0)).map((x) => ({ ...x, y: Y(x.bpm) })) };
}

/** -> the time line; its node goes into the page. onSong(strip), onMix(index in r.changes). */
export function evening(r, strips, shapes, { onSong, onMix, tools }) {
  const end = Math.max(1, r.line.end), H = 100, name = (n) => songName(r.line.songs.get(n), n);
  const songItem = (x) => { const c = clipPaths(r, x, shapes.get(x.song), H), song = r.line.songs.get(x.song), room = x.heard.length > 0; return { id: `s${strips.indexOf(x)}`, from: c.from, to: c.to, nr: room ? x.nr : "", name: room ? short(name(x.song), 90) : "", more: song?.title ? song.artist : "", class: room ? "" : "tele-aside", data: { strip: x }, shape: stretch(c.to - c.from, H, ...c.paths),
    label: songRows(r, x).map((q) => [q.value, q.label].filter(Boolean).join(" ")).join(", ") }; };
  const mixes = r.changes.map((m, i) => ({ id: `m${i}`, from: m.at, to: Math.max(m.end, m.at + 1), class: `${m.kind !== "mix" ? "tele-dot" : `tele-is-${verdict(m).tone}`}${m.during ? " tele-aside" : ""}`, data: { mix: i }, label: `${mixSaid(m)}, ${name(m.from.song)} to ${name(m.to.song)}` }));
  const beside = asideOf(r), m = mood(r, strips, shapes, end);
  const lanes = [{ name: "Deck 1", tone: "d1", names: "above", height: 92, items: strips.filter((x) => x.deck === 1).map(songItem) }, { name: "Mixes", title: "All mixes. A bright one is worth another try", class: "tele-mixes", height: 16, items: mixes },
    { name: "Deck 2", tone: "d2", names: "above", height: 92, items: strips.filter((x) => x.deck === 2).map(songItem) }];
  if (beside.items.length) lanes.push({ name: "Also", title: "Tests, games and practice", class: "tele-also", height: 18, items: beside.items });
  if (beside.points.length) lanes.push({ name: "Said", title: "Player messages", class: "tele-also", height: 18, points: beside.points });
  lanes.push({ name: "Energy, BPM", title: "Energy of the audible part of the songs, and the tempo", class: "tele-mood", height: 44, shape: m.shape });
  const readout = (t, item) => {
    const rows = t === null ? [] : [{ value: clock(t, true) }], data = item?.data ?? {};
    if (data.mix !== undefined) { const c = r.changes[data.mix]; rows.push({ value: mixSaid(c), label: c.kind === "mix" && !c.during ? mixWords(c) : "" }, { tone: `d${c.from.deck}`, label: name(c.from.song) }, { tone: `d${c.to.deck}`, label: name(c.to.song) }); return rows; }
    if (item && !data.strip) { rows.push({ value: item.name, label: item.label ?? "" }); return rows; }
    if (data.strip) { rows.push(...songRows(r, data.strip)); const n = t === null ? null : now(r, data.strip, t); if (n?.words) rows.push({ label: `Here: ${n.words}` }); return rows; }
    for (const x of strips) { const n = now(r, x, t); if (n) rows.push({ tone: `d${x.deck}`, value: short(name(x.song), 48), label: n.words }); }
    const song = m.labels.findLast((x) => x.t <= t); if (song) rows.push({ value: `${song.bpm.toFixed(1)} BPM` });
    return rows;
  };
  const view = timeline({ label: `The set, ${plural(strips.filter((x) => x.heard.length).length, "song")}. Left and right: next song. Up and down: mixes and the other deck. Enter: open.`, to: end, lanes, clock, tools, readout,
    onView: () => spaced(), onPick: (item) => (item.data?.mix !== undefined ? onMix(item.data.mix) : item.data?.strip ? onSong(item.data.strip) : null) });
  const lane = view.node.querySelector(".tele-mood"), bpm = m.labels.map((x) => ({ t: x.t, node: h("span", { class: "tele-bpm", style: `left:${(x.t / end) * 100}%;top:${Math.max(16, x.y)}%`, "aria-hidden": "true", text: x.bpm.toFixed(0) }) }));
  lane.append(...bpm.map((x) => x.node));
  /* a number only where there is room for it: with the zoom come more of them */
  function spaced() { const wide = lane.clientWidth || 1; let last = -Infinity; for (const x of bpm) { const at_ = (x.t / end) * wide, fits = at_ - last > 30; x.node.hidden = !fits; if (fits) last = at_; } }
  return view;
}
