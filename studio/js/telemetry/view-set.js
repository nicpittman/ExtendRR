/*
 * ExtendRR Studio, Telemetry: the set, song by song: every song as its whole track, lit where the room heard it, and between two songs
 * the mix with one short verdict and a band from the part that went out to the part that came in. A click opens the mix with the number
 * behind its verdict, or more about the song, in its place.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { h } from "../dom.js";
import { stretch } from "../timeline-view.js";
import { keyName } from "./session-file.js";
import { hands } from "./learn.js";
import { songName } from "./numbers.js";
import { wholePaths } from "./shape.js";
import { sectionsOf, storyOf } from "./strips.js";
import { s } from "./svg.js";
import { viewMix } from "./view-mix.js";
import { verdict } from "./verdict.js";
import { clock, place, plural } from "./words.js";

const MANY = 24, FIRST = 12;               // with more songs than MANY only the FIRST ones are there until asked for
const H = 100, round = (v) => Math.round(v * 100) / 100;
let bands = 0;

/** The whole track of a strip. longest: ms that take the full width, so that all tracks of the page have one scale. */
export function track(r, strip, shape, longest, mixes) {
  const song = r.line.songs.get(strip.song), pc = (ms) => `${round((ms / longest) * 100)}%`, at = (a, b) => `left:${pc(a)};width:${pc(Math.max(0, b - a))}`, sections = sectionsOf(song);
  const arc = (x, up) => { const a = (x.from / strip.lengthMs) * 1000, b = (x.to / strip.lengthMs) * 1000; return { d: `M${round(a)} 24Q${round((a + b) / 2)} ${up} ${round(b)} 24`, class: "w-jump" }; };
  const jumps = strip.jumps.filter((j) => j.heard && Math.abs(j.to - j.from) > 3000);
  const words = [`${songName(song, strip.song)}: heard ${strip.heard.map((x) => `${place(x.from)} to ${place(x.to)}`).join(", ") || "not at all"} of ${place(strip.lengthMs)}`, ...sections.filter((q) => q.kind).map((q) => `${q.name} from ${place(q.from)}`)].join(". ");
  return h("div", { class: `tele-track tl-d${strip.deck}`, role: "img", "aria-label": words },
    h("div", { class: "tele-wave", style: `width:${pc(strip.lengthMs)}` }, stretch(strip.lengthMs, H, ...wholePaths(strip, shape, H)), ...mixes.map((x) => h("i", { class: "tele-both", style: `left:${round((x.from / strip.lengthMs) * 100)}%;width:${round(((x.to - x.from) / strip.lengthMs) * 100)}%` }))),
    jumps.length ? h("div", { class: "tele-arcs", style: `width:${pc(strip.lengthMs)}` }, stretch(1000, 26, ...jumps.map((j) => arc(j, 2)))) : null,
    ...strip.loops.filter((x) => x.length < strip.lengthMs / 3).map((x) => h("i", { class: "tele-loop", style: at(x.from, x.from + x.length), title: `Loop at ${place(x.from)}, ${plural(x.rounds, "time")}` })),
    ...strip.sync.map((x) => h("i", { class: "tele-sync", style: at(x.from, x.to) })),
    ...sections.map((q) => h("i", { class: `tele-sec k${q.kind}`, style: at(q.from, q.to) }, h("b", { text: q.name }))),
    ...(sections.length ? [] : [h("i", { class: "tele-sec k0", style: at(0, strip.lengthMs) }, h("b", { text: "no phrases in this song" }))]));
}

/** The band from the part of the old song to the part of the new one. a, b, c, d: shares of the width, 0..1. */
function band(a, b, c, d, from, to) {
  const id = `tele-band-${++bands}`, X = (v) => round(v * 1000), wide = (x, y) => (y - x < 0.004 ? [x - 0.002, x + 0.002] : [x, y]);
  [a, b] = wide(a, b); [c, d] = wide(c, d);
  const svg = s("svg", { viewBox: "0 0 1000 40", preserveAspectRatio: "none", "aria-hidden": "true" });
  svg.append(s("defs", {}, s("linearGradient", { id, x1: "0", x2: "0", y1: "0", y2: "1" }, s("stop", { offset: "0", class: `stop-d${from}` }), s("stop", { offset: "1", class: `stop-d${to}` }))),
    s("path", { d: `M${X(a)} 0C${X(a)} 24 ${X(c)} 16 ${X(c)} 40L${X(d)} 40C${X(d)} 16 ${X(b)} 24 ${X(b)} 0Z`, fill: `url(#${id})` }));
  return svg;
}

const seconds = (n) => plural(Math.round(n), "second");
/** More about one song: only what there is. [[name, words]] */
function more(r, strip, did, story) {
  const beat = 60000 / (r.line.songs.get(strip.song)?.bpm || 0), out = [], list = (x) => x.map((y) => `${place(y.from)} to ${place(y.to)}`).join(", ");
  if (story) out.push(["Summary", story]);
  out.push(["Heard", `${list(strip.heard)}, of ${place(strip.lengthMs)}`]);
  if (strip.silent.length) out.push(["Played with the fader down", list(strip.silent)]);
  out.push(["Before on this deck", strip.from - strip.load.from < 1000 ? "loaded at that moment" : `for ${place(strip.from - strip.load.from)}`]);
  const jumps = strip.jumps.map((j) => `${j.by || "jump"} ${place(j.from)} to ${place(j.to)}`); if (jumps.length) out.push(["Jumps", `${jumps.slice(0, 6).join(", ")}${jumps.length > 6 ? ` and ${jumps.length - 6} more` : ""}`]);
  const loops = strip.loops.map((x) => `${Number.isFinite(beat) && x.length / beat >= 0.9 ? plural(Math.round(x.length / beat), "beat") : `${(x.length / 1000).toFixed(1)} s`} at ${place(x.from)}, ${plural(x.rounds, "time")}`); if (loops.length) out.push(["Loops", loops.slice(0, 4).join("; ")]);
  if (strip.sync.length) out.push(["SYNC was on", list(strip.sync)]);
  if (did?.colourTimes) out.push(["Color FX", `${plural(did.colourTimes, "time")}, ${seconds(did.colour)} together`]);
  if (did?.beatFx) out.push(["Beat FX", `switched on ${plural(did.beatFx, "time")}`]);
  return out;
}

/** The whole card. links(ms) -> more buttons for a moment; onTime: the replay; onSong(strip): show it in the evening. */
export function viewSet(r, strips, shapes, { onTime, onSong, onMix, onReview = null, links, tools }) {
  const heard = strips.filter((x) => x.heard.length), longest = Math.max(1, ...heard.map((x) => x.lengthMs)), of = (load) => heard.find((x) => x.load === load), did = hands(r, strips), rows = h("div", { class: "tele-set" }), nodes = new Map(), doors = new Map();
  let open = null, all = heard.length <= MANY;

  function row(strip) {
    const song = r.line.songs.get(strip.song), i = strips.indexOf(strip), box = h("div", { class: "tele-more", id: `tele-song-${i}`, hidden: true }), story = storyOf(strip, song).concat(strip.again ? "played again" : []).join(", ");
    const mixes = r.changes.filter((c) => c.kind === "mix").flatMap((c) => (c.from.load === strip.load ? [{ from: c.from.from ?? 0, to: c.from.to ?? 0 }] : c.to.load === strip.load ? [{ from: c.to.from ?? 0, to: c.to.to ?? 0 }] : [])).filter((x) => x.to > x.from);
    const name = h("button", { type: "button", class: "tele-song", "aria-expanded": "false", "aria-controls": box.id, onclick: () => {
      const was = box.hidden; box.hidden = !was; node.classList.toggle("is-open", was); name.setAttribute("aria-expanded", String(was));
      if (was && !box.firstChild) box.append(h("dl", {}, more(r, strip, did.songs.find((x) => x.strip === strip), story).map(([a, b]) => h("div", {}, h("dt", { text: a }), h("dd", { text: b })))), h("div", { class: "tele-tools" }, h("button", { type: "button", class: "tele-chip", onclick: () => onSong(strip) }, "Show in the set"), ...links(strip.from)));
    } }, h("b", { title: songName(song, strip.song), text: songName(song, strip.song) }), h("span", { text: [song?.title ? song.artist : "", song?.bpm ? song.bpm.toFixed(0) : "", keyName(song?.key)].filter(Boolean).join(" · ") }));
    const node = h("div", { class: "tele-one" }, h("div", { class: "tele-no" }, h("b", { text: String(strip.nr) }), h("span", { text: clock(strip.from) })), name, track(r, strip, shapes.get(strip.song), longest, mixes),
      h("div", { class: "tele-part" }, h("b", { text: `${Math.round(strip.share * 100)} %` }), strip === heard[0] ? h("span", { text: "heard" }) : null));
    nodes.set(strip, node);
    return [node, box];
  }
  function between(m, i, strip, before) {
    const near = before && m.from.load === before.load, pc = (v) => (v ?? 0) / longest, box = h("div", { class: "tele-open", id: `tele-mix-${i}`, hidden: true });
    const v = verdict(m), length = m.kind !== "mix" ? "" : m.beats === null ? seconds(m.ms / 1000) : plural(Math.max(1, Math.round(m.beats)), "beat"), words = [v.word, v.number, m.during ?? length].filter(Boolean).join(", ");
    const door = h("button", { type: "button", class: `tele-link${m.kind === "mix" ? "" : " tele-bare"}`, "aria-expanded": "false", "aria-controls": box.id, "aria-label": `${words}, from ${songName(r.line.songs.get(m.from.song), m.from.song)} to ${songName(r.line.songs.get(m.to.song), m.to.song)}`, onclick: () => toggle(i) },
      h("span", { class: `is-${v.tone}`, title: v.why }, near ? "" : `from No. ${of(m.from.load)?.nr ?? "?"}: `, h("b", { text: v.word }), [v.number, m.during ?? length].filter(Boolean).map((x) => `  ${x}`).join(" ·")), near ? band(pc(m.from.from), pc(m.from.to), pc(m.to.from), pc(m.to.to), m.from.deck, m.to.deck) : null);
    doors.set(i, { door, box, m });
    return [door, box];
  }
  function toggle(i, to = null) {
    const was = open?.i === i; if (open) { const d = doors.get(open.i); open.mix.destroy(); if (d) { d.door.setAttribute("aria-expanded", "false"); d.box.hidden = true; d.box.replaceChildren(); } open = null; }
    if (was && to === null) { onMix(null); return; }
    const d = doors.get(i); if (!d) return;
    open = { i, mix: viewMix(r, d.m, { onTime, links: [...(onReview && d.m.kind === "mix" && !d.m.during ? [h("button", { type: "button", class: "tele-chip", onclick: () => onReview(i) }, "Step by step")] : []), ...links(d.m.at)] }) }; d.box.hidden = false; d.box.append(h("p", { class: "tele-why" }, h("b", { text: `${verdict(d.m).word}. ` }), verdict(d.m).why), open.mix.node); d.door.setAttribute("aria-expanded", "true"); open.mix.draw(); if (to !== null) open.mix.showAt(to); onMix(i);
  }
  function build() {
    const some = all ? heard : heard.slice(0, FIRST); rows.replaceChildren(); nodes.clear(); doors.clear(); if (open) { open.mix.destroy(); open = null; }
    some.forEach((strip, k) => { r.changes.forEach((m, i) => { if (m.to.load === strip.load) rows.append(...between(m, i, strip, some[k - 1])); }); rows.append(...row(strip)); });
    if (!all) rows.append(h("button", { type: "button", class: "button secondary tele-all", onclick: () => { all = true; build(); nodes.get(heard[FIRST])?.querySelector("button").focus(); } }, `Show all ${heard.length} songs`));
  }
  build();
  const some = heard.some((x) => shapes.get(x.song)?.real), light = (node) => { node.classList.add("tele-lit"); setTimeout(() => node.classList.remove("tele-lit"), 1600); };
  const reveal = (node) => { const box = node.getBoundingClientRect(); if (box.top < 0 || box.top > innerHeight * 0.75) node.scrollIntoView({ block: "center", behavior: matchMedia("(prefers-reduced-motion: reduce)").matches ? "auto" : "smooth" }); };
  const node = h("section", { class: "tele-card tele-songs", "aria-labelledby": "tele-songs-title" }, h("div", { class: "tele-row" }, h("h2", { id: "tele-songs-title", text: "Song by song" }), h("div", { class: "tele-tools" }, ...tools)),
    h("p", { class: "tele-sub" }, `Each strip is a whole song. The bright part was audible. Click a song or a mix for details. `, heard.length && !some ? "The height shows the type of section: chorus high, intro and down low." : null), rows);
  if (!heard.length) rows.append(h("p", { class: "tele-none", text: "No song was audible in this session." }));
  return { node, draw() { open?.mix.draw(); },
    song(strip) { if (!nodes.has(strip)) { all = true; build(); } const n = nodes.get(strip); if (n) { reveal(n); light(n); } },
    mix(i, t = null) { if (!doors.has(i)) { all = true; build(); } if (open?.i !== i || t !== null) toggle(i, t ?? null); const d = doors.get(i); if (d) reveal(d.door); },
    destroy() { open?.mix.destroy(); open = null; } };
}
