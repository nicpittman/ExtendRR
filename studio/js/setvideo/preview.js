/*
 * ExtendRR Studio, set video: the preview: any place of the film at once, and playing from there with the sound of the recording. It
 * draws with the same code as the file.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { h } from "../dom.js";
import { SHAPES } from "./looks.js";
import { Painter } from "./paint.js";
import { clock, planAt } from "./plan.js";

const EVERY = 30;                          // ms between two pictures while it plays

/** film() -> the film now; parts() -> { vj, image, wave, bands } */
export function preview({ film, parts }) {
  const canvas = h("canvas", { class: "tool-screen sv-screen", width: 1280, height: 720, role: "img", "aria-label": "Preview of the video" }), audio = new Audio();
  const play = h("button", { class: "button secondary", type: "button", disabled: true, onclick: () => (running ? stop() : start()) }, "Play");
  const where = h("input", { type: "range", min: 0, max: 0, step: "any", value: 0, disabled: true, "aria-label": "Position in the set", oninput: () => show(Number(where.value)) });
  const time = h("output", {}, "00:00"), node = h("div", { class: "tool-card" }, canvas, h("div", { class: "tool-play" }, play, where, time));
  let place = 0, running = false, waiting = false, painter = null, address = null, long = 0, last = 0;
  audio.preload = "auto"; audio.onended = () => stop();

  function draw() {
    const f = film(), size = SHAPES[f.shape], width = f.shape === "tall" ? 540 : 1280;
    if (painter?.shape !== f.shape || painter.look !== f.look) {
      canvas.width = width; canvas.height = Math.round((width * size.h) / size.w); canvas.classList.toggle("tall", f.shape === "tall");
      painter = new Painter(canvas.getContext("2d", { alpha: false }), width, f.shape, f.look);
    }
    const { vj, image, wave, bands } = parts(), pixels = f.ground === "vj" && vj ? vj.picture(f, place, f.scene) : null;
    painter.draw(f, planAt(f, place), { vj: pixels, image, wave, bands });
    time.textContent = `${clock(place, long >= 3600)} / ${clock(long, long >= 3600)}`; where.value = place;
  }
  /** With the next picture of the screen, however often it is asked. */
  function soon() { if (waiting || running) return; waiting = true; requestAnimationFrame(() => { waiting = false; if (!running) draw(); }); }
  function show(t) { place = Math.min(long, Math.max(0, t)); if (running) audio.currentTime = place; soon(); }
  function step(now) {
    if (!running) return;
    if (now - last >= EVERY) { last = now; place = Math.min(long, audio.currentTime); draw(); }
    requestAnimationFrame(step);
  }
  async function start() {
    if (!address) return;
    audio.currentTime = place >= long - 0.2 ? 0 : place;
    await audio.play(); running = true; play.textContent = "Stop"; requestAnimationFrame(step);
  }
  function stop() { if (!running) return; running = false; audio.pause(); play.textContent = "Play"; }
  function open(blob) { stop(); if (address) URL.revokeObjectURL(address); address = blob ? URL.createObjectURL(blob) : null; if (blob) audio.src = address; else audio.removeAttribute("src"); place = 0; play.disabled = where.disabled = !blob; }
  return { node, start, stop, show, soon, open, place: () => place, length(s) { long = s; where.max = s; }, /** Names or colours changed: what was kept is not right any more. */ again() { painter?.forget(); parts().vj?.jump(); soon(); } };
}
