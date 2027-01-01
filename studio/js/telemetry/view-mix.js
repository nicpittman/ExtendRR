/*
 * ExtendRR Studio, Telemetry: one mix, opened: its drawing with the replay, and beside it what was measured.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { h } from "../dom.js";
import { drawMix } from "./draw-session.js";
import { songName } from "./numbers.js";
import { facts, short } from "./words.js";

const SPEEDS = [1, 4, 16];

/** onTime(ms or null): where the replay is, for the evening on top. links: more buttons. -> { node, draw(), destroy() } */
export function viewMix(r, m, { onTime = () => {}, links = [] } = {}) {
  const songs = r.line.songs, name = (side) => songName(songs.get(side.song), side.song), state = { eq: false, speed: 4, t: null, frame: 0, mix: null };
  const draw = h("div", { class: "tele-draw" }), title = `${name(m.from)} to ${name(m.to)}`;
  const play = h("button", { type: "button", class: "tele-play", onclick: () => (state.frame ? stop() : start()) });
  const speed = h("button", { type: "button", class: "tele-chip", title: "Speed of the replay", onclick: () => { state.speed = SPEEDS[(SPEEDS.indexOf(state.speed) + 1) % SPEEDS.length]; label(); } });
  const eq = h("button", { type: "button", class: "tele-chip", onclick: () => { state.eq = !state.eq; label(); chart(); } }, "EQ and FX");
  const label = () => { play.textContent = state.frame ? "❚❚ Pause" : "▶ Replay"; speed.textContent = `${state.speed}x`; speed.setAttribute("aria-label", `Speed of the replay: ${state.speed} times`); eq.setAttribute("aria-pressed", String(state.eq)); };
  const list = h("dl", {}, facts(m, songs).flatMap((f) => [h("dt", {}, f.song ? h("span", { title: f.song, text: short(f.song, 34) }) : null, f.song ? ` ${f.name}` : f.name), h("dd", {}, f.value, f.note ? h("small", { text: f.note }) : null)]));
  const node = h("div", { class: "tele-mix" }, h("div", {}, h("div", { class: "tele-row" }, h("h3", { title, text: `${short(name(m.from), 60)} to ${short(name(m.to), 60)}` }), h("div", { class: "tele-tools" }, ...links, eq, speed, play)), draw), h("div", { class: "tele-facts" }, list));

  function start() {
    if (state.t >= state.mix.to - 200) state.t = state.mix.from;
    let last = null;
    const step = (now) => {
      if (last !== null) state.t = Math.min(state.mix.to, state.t + Math.min(100, now - last) * state.speed);
      last = now; state.mix.move(state.t); onTime(state.t, true);
      if (state.t >= state.mix.to) stop(); else state.frame = requestAnimationFrame(step);
    };
    state.frame = requestAnimationFrame(step); label();
  }
  function stop() { cancelAnimationFrame(state.frame); state.frame = 0; label(); }
  function chart() {
    state.mix = drawMix(draw, r, m, { eq: state.eq });
    const go = (t, withReadout) => { state.t = Math.max(state.mix.from, Math.min(state.mix.to, t)); state.mix.move(state.t, withReadout); onTime(state.t, false); };
    go(state.t ?? (m.kind === "mix" ? m.at + m.ms * 0.7 : m.at), false);
    const svg = state.mix.svg;
    svg.addEventListener("pointermove", (event) => { if (!state.frame) go(state.mix.timeAt(event), true); });
    svg.addEventListener("pointerdown", (event) => go(state.mix.timeAt(event), true));
    svg.addEventListener("pointerleave", () => state.mix.hide()); svg.addEventListener("blur", () => state.mix.hide());
    svg.addEventListener("keydown", (event) => {
      const by = event.shiftKey ? 10000 : 1000, to = { ArrowRight: state.t + by, ArrowUp: state.t + by, ArrowLeft: state.t - by, ArrowDown: state.t - by, Home: state.mix.from, End: state.mix.to }[event.key];
      if (to !== undefined) go(to, true); else if (event.key === " ") { if (state.frame) stop(); else start(); } else return;
      event.preventDefault();
    });
  }
  label();
  return { node, draw: chart, showAt(t) { state.t = t; chart(); }, destroy() { stop(); onTime(null); } };
}
