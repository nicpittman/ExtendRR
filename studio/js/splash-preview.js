/*
 * ExtendRR Studio: the splash screen in Configure (settings splash, splash_length, splash_playing): play it, stop it, go through it one picture
 * at a time. No film: a player of its own starts with the settings as they are now, and the player's C code (source/src/mods/splash) draws it, as
 * in the Emulator. Going back means starting again up to that picture. Nothing is loaded before the first press.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { el } from "./dom.js";
import { loadPlayerLimits } from "./player-limits.js";

export const RATE = 30;                          /* pictures a second */
const TICK = 1000 / RATE, MOST = 14 * RATE, AFTER = RATE;

/** Whether what is on the screen is the splash screen: all of the screen, or the small card. */
const isUp = (engine) => engine.menu.film || engine.screenState().overlay?.name === "splash";

/**
 * One start of a player, picture by picture. start(): a StudioEngine just switched on. drawn(engine): called after each step.
 * at: the picture it is on. first, last: where the splash screen begins and is over; both 0 when none comes.
 */
export class SplashRun {
  constructor(start, drawn = () => {}) { this.start = start; this.drawn = drawn; this.at = 0; this.first = 0; this.last = 0; }

  _on() { this.engine.step(TICK * (this.at + 1) - this.passed); this.passed += TICK * (this.at + 1) - this.passed; this.at += 1; this.drawn(this.engine); }

  /** Start it, find out from where to where the picture is, and stand on its first one (or some way into the start when there is none). */
  measure() {
    this.engine = this.start(); this.at = this.passed = this.first = this.last = 0; this.drawn(this.engine);
    while (this.at < MOST) {
      this._on();
      const up = isUp(this.engine);
      if (up && !this.first) this.first = this.at;
      if (!up && this.first) { this.last = this.at; break; }
      if (!this.first && this.at > 3 * RATE) break;
    }
    if (!this.first) return this;
    return this.go(this.first);
  }

  /** The end of what can be seen: a moment after it is over. */
  get end() { return this.first ? this.last + AFTER : this.at; }

  go(to) {
    const want = Math.max(0, Math.min(this.end, Math.round(to)));
    if (want < this.at) { this.engine = this.start(); this.at = 0; this.passed = 0; this.drawn(this.engine); }
    while (this.at < want) this._on();
    return this;
  }

  /** What stands beside it. */
  get words() {
    if (!this.first) return "No picture: the player's screen, then yours.";
    const seconds = (n) => (n / RATE).toFixed(1);
    return this.at >= this.last ? `Over after ${seconds(this.last - this.first)} s` : `${seconds(Math.max(0, this.at - this.first))} of ${seconds(this.last - this.first)} s`;
  }
}

/** The box under the setting "Splash". config(): ExtendRR.txt as it is in Configure now. */
export function splashPreview(config) {
  const canvas = el("canvas", { width: 800, height: 480, role: "img", "aria-label": "The player's screen while the splash runs", hidden: true });
  const say = el("span", { class: "xrr-cp-note", role: "status", text: "Drawn by the same code as on the player, with your current settings." });
  const slider = el("input", { type: "range", min: 0, max: 100, step: 1, value: 0, class: "xrr-cp-range", "aria-label": "Place in the splash", disabled: true });
  const with_ = el("select", { "aria-label": "What the player does at that moment" }, [
    el("option", { value: "none", text: "No song is loaded" }), el("option", { value: "song", text: "A song plays" })]);
  const button = (text, press, label = text) => el("button", { type: "button", class: "button secondary", text, "aria-label": label, on: { click: press } });
  let run = null, made = "", parts = null, playing = 0, from = 0, began = 0;

  const show = () => {
    say.textContent = run.words; slider.min = run.first || 0; slider.max = run.end; slider.value = run.at; slider.disabled = !run.first;
    play.textContent = playing ? "Stop" : "Play";
  };
  async function ready() {                       /* true: it stands at its beginning, made again because something is different now */
    const want = `${with_.value}\n${config()}`;
    if (run && made === want) return false;
    if (!parts) {
      say.textContent = "Starting a player…";
      await loadPlayerLimits();                  /* how much of ExtendRR.txt a player reads */
      const [host, player, screen, wave, deck] = await Promise.all(["menu-host", "engine", "screen", "wave", "deck"].map((name) => import(`../sim/${name}.js`)));
      const answer = await fetch(new URL("../wasm/menu.wasm", import.meta.url));
      if (!answer.ok) throw new Error(`menu.wasm: ${answer.status}`);
      const menu = await host.createMenu(await host.compileMenu(await answer.arrayBuffer())), view = new screen.PlayScreen(canvas, new wave.Waveforms(menu));
      menu.stockPicture = (out) => view.stockPicture(out);
      parts = { menu, view, engine: new player.StudioEngine(menu), loadTrack: deck.loadTrack };
    }
    made = want;
    run = new SplashRun(() => {
      parts.engine.reset({ config: `${config()}\ntips = off\n` });
      if (with_.value === "none") parts.engine.decks.forEach((deck, index) => { parts.loadTrack(deck, null); parts.menu.loadDeck(index, null); parts.menu.loadWave(index, null); });
      return parts.engine;
    }, (engine) => parts.view.draw(engine.screenState()));
    run.measure(); canvas.hidden = false;
    return true;
  }
  const stop = () => { cancelAnimationFrame(playing); playing = 0; };
  function tick(now) {
    if (!canvas.isConnected || canvas.offsetParent === null) { stop(); show(); return; }      /* the page was left */
    began ||= now; run.go(from + (now - began) * RATE / 1000);
    playing = run.at >= run.end ? 0 : requestAnimationFrame(tick); show();
  }
  const guard = (work) => async () => {
    play.disabled = back.disabled = on.disabled = large.disabled = true;
    try { await work(); show(); } catch (error) { say.textContent = `The preview needs Studio's player, and it did not start (${error.message}).`; }
    play.disabled = back.disabled = on.disabled = false; large.disabled = canvas.hidden;
  };
  const step = (by) => guard(async () => { stop(); if (!(await ready())) run.go(Math.max(run.first, run.at + by)); });
  const play = button("Play", guard(async () => {
    if (playing) { stop(); return; }
    if (!(await ready()) && run.at >= run.end) run.go(run.first);
    from = run.at; began = 0; playing = requestAnimationFrame(tick);
  }));
  const back = button("‹", step(-1), "One picture back"), on = button("›", step(1), "One picture on");
  slider.addEventListener("input", () => { stop(); run?.go(Number(slider.value)); if (run) show(); });
  const large = button("Full screen", () => (document.fullscreenElement ? document.exitFullscreen() : canvas.requestFullscreen())?.catch?.(() => {}));
  large.hidden = !document.fullscreenEnabled; large.disabled = true;
  return el("div", { class: "xrr-cp-splash" }, [canvas, el("div", { class: "xrr-cp-splash-keys" }, [play, back, on, slider, with_, large]), say]);
}
