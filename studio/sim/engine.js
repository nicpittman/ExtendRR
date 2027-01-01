/* The simulated XDJ-RR running ExtendRR, on a virtual clock.
 *
 * Firmware key events go to ExtendRR' own C code first (menu-host.js), through the
 * key stream it hooks on the unit; what no module keeps goes on to the player.
 * The player's mixer section (Beat FX, Color FX, mic and AUX) is C too
 * (wasm/player_fx.c), because ExtendRR patches it. The decks are JavaScript
 * (deck.js, pads.js): their state is pushed to the C before every call, and
 * what ExtendRR did to them is taken over after it. Controls without a known
 * firmware key ID (PLAY, CUE, TEMPO, SYNC, loops) drive the decks directly.
 * Deterministic: the clock moves in fixed steps of STEP_MS, whatever the page's
 * frame rate, so the same inputs at the same virtual times give the same state.
 *
 * Copyright (C) 2026 Nic Pittman.
 * GPL-3.0-or-later.
 */
import { KEY, OP, keyName, FX_BEATS, FX_CHANNEL_NAMES, PANEL, PANEL_MAX, PANEL_SEND } from "./input.js";
import { MENU_TICK_MS, ModuleFault } from "./menu-host.js";
import * as Deck from "./deck.js";
import * as Pads from "./pads.js";
import { loaderSettings, withModules, beatFxRequest } from "../js/config-io.js";
import { otherModules } from "./module-notes.js";
import { SAMPLE_LIBRARY } from "./library.js";
import { analyse } from "./tracks.js";
import { moveStick, stickIsOut, endEmergency } from "./sticks.js";
import { explainKey, explainAction, explainHold } from "./explain.js";

/* How long a press is held before something happens, in ms. */
export const HOLD_MS = Object.freeze({
  player: 330,        /* the player sends HOLD: 330 ms is menu.c's figure for MENU; ESTIMATE for the other keys */
  colorBank: 1000,    /* a Color FX button picks its bank (colorfx.c BANK_HOLD_MS): for the demo only */
  beatChord: 300,     /* both Beat arrows open the FX page (fx_play.c BOTH_MS): for the demo only */
  stock: 1000,        /* the player's own long presses: "over 1 second" (manual p.12-18) */
});

/* Waveform zoom, in waveform entries per screen column: powers of two. The
 * manual does not say which way zooms in; Studio zooms in clockwise. */
const ZOOM = Object.freeze({ min: 1, max: 16, start: 2 });

/* The pad-mode buttons, in panel order, and the firmware keys they send. */
export const PAD_MODE_KEYS = Object.freeze({
  "hot-cue": KEY.HOT_CUE, "beat-loop": KEY.BEAT_LOOP, "slip-loop": KEY.SLIP_LOOP, "beat-jump": KEY.BEAT_JUMP,
});
const PAD_MODE_OF_KEY = Object.fromEntries(Object.entries(PAD_MODE_KEYS).map(([mode, key]) => [key, mode]));
const PAD_LED = 17;                  /* Pad1-Pad4 = 17-20 (xrr.h) */
/* The top row and the sources (rr108.h, A_MODE_IND): [LED, channel] by the button's name on the panel */
const PAGE_LED = Object.freeze({ browse: [33, 0], taglist: [34, 0], info: [35, 0], menu: [36, 0], rekordbox: [32, 0], midi: [31, 0], usb1: [30, 1], usb2: [30, 2] });
const MODE_LED = Object.freeze({ "hot-cue": 13, "beat-loop": 14, "slip-loop": 15, "beat-jump": 16 });

/* The mixer section's key IDs: 0x44.. (AUX, Beat FX) and 0x50.. (Color FX). */
const isMixerKey = (id) => id >> 8 === 0x44 || id >> 8 === 0x50;
/* Controls without a key ID that also have a long press (manual p.13, 16, 17). */
const LONG_PRESS = new Set(["time-mode", "sync", "loop-in"]);
const MAX_EVENTS = 2000;
const SLIDE_STEP = 64;             /* of 1023 in one clock tick (15 ms): end to end in a quarter of a second */
const ONE_BUTTON = new Set(["record", "phones-1", "phones-2"]);
/* The colours of the sample tracks' hot cues A to E */
const HOT_CUE_COLOURS = [0x28e214, 0xe0641b, 0xe62828, 0x305aff, 0xc8c8c8];
const STEP_MS = 5;                   /* the decks move this often; the C code runs every MENU_TICK_MS, three steps */

/* Info's sample CPU (% of one core), load and RAM in MB: Studio cannot measure
 * a player. Where the defaults come from: "files" in wasm/host.c. */
export const SAMPLE_STATS = Object.freeze({ cpu: 95, load: 1, freeMB: 6, cacheMB: 110, buffersMB: 130 });
export const SAMPLE_NOTE = "CPU, load and RAM here are sample values. Studio cannot measure a player.";

export class StudioEngine {
  /** menu: a StudioMenu (menu-host.js). */
  constructor(menu) {
    this.mode = "mods";
    this.stats = { ...SAMPLE_STATS };
    this.listeners = new Set();
    this.setMenu(menu);
    this.reset();
  }

  /** Run on this StudioMenu (e.g. a fresh build of the C code). Call reset() next. */
  setMenu(menu) {
    this.menu = menu;
    this.menu.player = {
      beatJump: (deck, beats) => this._jumped(deck, beats),
      beatLoop: (deck, beats) => (beats ? Deck.startLoop(this.decks[deck], beats) : Deck.endLoop(this.decks[deck])),
      setPosition: (deck, ms) => Deck.seek(this.decks[deck], ms),
      loaded: (deck, trackId) => this._loaded(deck, trackId),
      play: (deck) => { if (!this.decks[deck].playing) this._play(deck); },
      pause: (deck) => { if (this.decks[deck].playing) this._play(deck); },
      pause: (deck) => { this.decks[deck].playing = false; },
      setSlider: (deck, value) => Deck.setTempo(this.decks[deck], value),
      slider: (deck) => this.decks[deck].slider ?? this.decks[deck].tempo,
      demoSong: (x, turn) => this._demoSong(x, turn),
      masterTempo: (deck, on) => { this.decks[deck].masterTempo = on; },
      sync: (deck, on) => { this.decks[deck].sync = on; },
      analysis: (kind, id) => this._analysis(kind, id),
    };
  }

  /**
   * Start over: a fresh boot with this ExtendRR.txt text. modules: switch some on
   * (1) or off (0) whatever the file says; mode: "mods" or "stock"; stats:
   * Info's sample numbers. bare, for tests: a setting without a line has no value
   * at all (xrr_core.c); everywhere else it is what we ship.
   */
  reset({ config = this.configText ?? "", bare = this.bare ?? false, modules = this.overrides ?? {}, stats = null, mode = this.mode, library = this.library ?? SAMPLE_LIBRARY } = {}) {
    this.library = library;
    this.configText = config;
    this.bare = bare;
    this.overrides = { ...modules };
    this.mode = mode;
    if (stats) this.stats = { ...SAMPLE_STATS, ...stats };
    this.time = 0;
    this.owed = 0;                     /* real time not yet stepped: less than STEP_MS */
    this.timing = { stepMs: 0, menuMs: 0 };
    this.events = [];
    this.pressed = new Map();          // `${id}:${ch}` -> { id, ch, at, held, holdSent }
    this.longPress = new Map();        // `${action}:${deck}` -> { action, deck, at, done }
    this.syncKept = new Set();         // decks whose SYNC ExtendRR has and which is still down
    this.callKept = new Set();         // the same for CUE/LOOP CALL: deck * 2, + 1 for >
    this.deckHeld = false;             // DECK 1/2 is down
    this.activeDeck = 0;
    this.masterDeck = 0;
    this.autoCue = true;               /* ESTIMATE: the manual does not give the setting a new player has */
    this.zoom = ZOOM.start;
    this.knobMode = "zoom";            /* the play screen's rotary selector: "zoom" or "grid" (GRID ADJUST) */
    this.decks = [Deck.createDeck(), Deck.createDeck()];
    Deck.loadTrack(this.decks[0], library.tracks[2], { playing: true });
    Deck.loadTrack(this.decks[1], library.tracks[4]);
    this.panel = { ...PANEL };
    this.panelChanges = (this.panelChanges ?? 0) + 1;      /* the drawn switches and knobs follow (controller.js) */
    this._boot();
    this.emit("reset", {});
    return this;
  }

  get stock() { return this.mode === "stock"; }

  /* Start the C code: MODS boots ExtendRR.txt as the loader hands it over;
   * STOCK is the player as shipped, so ExtendRR is not loaded at all. The decks
   * and the panel stay as they are. */
  _boot() {
    const settings = (this.bare ? "#bare\n" : "") + withModules(loaderSettings(this.configText), this.overrides);
    this.pressed.clear();
    this.longPress.clear();
    this.callKept.clear();
    this.shift = [false, false, false];
    this.stopped = null;
    this.sticks = [true, true];        /* both are in (sticks.js) */
    this.looping = [false, false];     /* decks in the player's own EMERGENCY LOOP */
    this.menu.start({ config: settings, request: beatFxRequest(settings, this.menu.rrfxNames), library: this.library, now: this.time, stats: this.stats, stock: this.stock });
    this.decks.forEach((deck, index) => this._deckLoaded(index, deck.track));
    this.slid = this.panel.crossfader;
    this._toC();
    for (const [name, send] of Object.entries(PANEL_SEND)) if (this.panel[name] !== PANEL[name]) this._call(() => send(this.menu, this.panel[name]));
    for (const [name, key] of [["level", KEY.LEVEL_DEPTH], ["aux", KEY.AUX_LEVEL]]) {
      if (this.panel[name] !== PANEL[name]) this._call(() => this.menu.key(key, 0, OP.ABSOLUTE, this.panel[name]));
    }
    this._fromC();
  }

  /** Switch between the stock player and ExtendRR, keeping the decks where they are. */
  setMode(mode) {
    const next = mode === "stock" ? "stock" : "mods";
    if (next === this.mode) return;
    this.releaseAll();
    this.mode = next;
    this._boot();
    this.emit("mode", { mode: next });
  }

  /** Let go of everything still pressed (focus lost, the page left). */
  releaseAll() {
    for (const deck of [0, 1]) { if (this.decks[deck].cuePreview) this.player("cue-up", deck); if (this.decks[deck].scan) this.player("search", deck, 0); }
    for (const { action, deck } of [...this.longPress.values()]) this.player("release", deck, action);
    for (const { id, ch } of [...this.pressed.values()]) this.key(id, ch, OP.CANCEL);
    for (const deck of this.syncKept) { this._toC(); this._call(() => this.menu.key(KEY.SYNC, deck + 1, OP.CANCEL, 0)); this._fromC(); }
    this.syncKept.clear();
    for (const press of [...this.callKept]) this._callUp(press >> 1, press & 1 ? 1 : -1, OP.CANCEL);
    if (this.deckHeld) { this.deckHeld = false; this.key(KEY.DECK_SELECT, 0, OP.CANCEL); }
  }

  /**
   * Change Info's sample CPU, load and RAM (Developer tools). Kept across
   * reboots; an input, so recordings replay it at the same virtual time.
   */
  setStats(values) {
    const changed = Object.fromEntries(Object.entries(values).filter(([name, value]) => name in SAMPLE_STATS && Number.isFinite(value) && value >= 0));
    Object.assign(this.stats, changed);
    this.menu.setStats(changed);
    this.emit("stats", changed);
  }

  on(listener) { this.listeners.add(listener); return () => this.listeners.delete(listener); }

  emit(type, data = {}) {
    const event = { type, time: this.time, ...data };
    this.events.push(event);
    if (this.events.length > MAX_EVENTS) this.events.splice(0, this.events.length - MAX_EVENTS);
    for (const listener of this.listeners) listener(event);
  }

  drainEvents() { const out = this.events; this.events = []; return out; }

  get settings() { return this.menu.settings(); }

  /* ------------------------- to and from the C code ------------------------ */
  _toC() {
    const master = this.decks[this.masterDeck];
    this.menu.masterDeck(this.masterDeck);
    this.menu.activeDeck(this.activeDeck);
    this.menu.autoCue(this.autoCue);
    this.decks.forEach((deck, index) => { this.menu.deck(index, Deck.deckForC(deck, master)); this.menu.padLights(index, Pads.padLights(deck)); });
  }

  _fromC() {
    const ranges = this.menu.tempoRanges();
    this.numbersOff = this.menu.numbersOff();
    this.autoCue = this.menu.autoCue() ?? this.autoCue;
    this.decks.forEach((deck, index) => { deck.ranges = ranges; deck.shownRange = this.menu.tempoShown(index); });
    this.decks.forEach((deck, index) => {
      const state = this.menu.deckState(index);
      Deck.applyEngine(deck, state, state.brake ? this.menu.brakeMs(state.brake) : 0);
      /* stemctl puts the pad mode and the beat loop page back after its long press */
      if (state.pad !== undefined && deck.padMode === "beat-loop" && (state.pad & 255) !== 2) {
        deck.pages["beat-loop"] = (state.pad >> 8) + 1;
        deck.padMode = { 0: "hot-cue", 1: "hot-cue", 3: "slip-loop", 4: "beat-jump" }[state.pad & 255] ?? "hot-cue";
      }
    });
  }

  /* A call into ExtendRR. When its code needs something Studio does not have, the
   * module is left out (it still shows as ON) and ExtendRR starts again; the
   * decks play on. A fault nobody can be named for falls on the modules Studio
   * has never heard of, as the likely cause. */
  _call(call) {
    try { return call(); } catch (error) {
      if (!(error instanceof ModuleFault)) throw error;
      const { menu } = this;
      const suspects = (error.module ? [error.module] : otherModules(menu.moduleStates(), {}).map((other) => other.name)).filter((name) => !menu.blocked.has(name) && !menu.notSimulated().includes(name));
      if (!suspects.length) { this.stopped = error.message; this.mode = "stock"; this.emit("explain", { text: `${error.message}. Studio continues in STOCK mode. Reboot to try again.` }); }
      for (const name of suspects) menu.blocked.add(name);
      this._boot();
      if (suspects.length) this.emit("explain", { text: `${suspects.join(", ")}: Studio does not simulate this yet, so ExtendRR restarted without it.` });
      return undefined;
    }
  }

  /* ExtendRR' beat jump pages 3 and 4 (jump.c), through the player's own jump. */
  _jumped(index, beats) {
    const deck = this.decks[index];
    if (!Deck.jumpBeats(deck, beats)) return false;
    deck.last = `JUMP ${beats > 0 ? "+" : ""}${beats}`;
    this.emit("model", { what: `Deck ${index + 1} ${deck.last}` });
    return true;
  }

  _deckLoaded(index, track) {
    endEmergency(this, index);
    this.menu.loadDeck(index, track);
    this.menu.loadWave(index, this.decks[index].analysis);
  }

  /* A song played to its end. With AUTO PLAY MODE on, what is loaded there next starts by itself. */
  _ended(index) {
    const deck = this.decks[index];
    deck.ended = false;
    this._toC();
    this._call(() => { deck.goesOn = true; deck.goesOn = this.menu.songEnd(index) && deck.goesOn; });
  }

  /* The MODS browser loaded a track: the C side has its record already. */
  _loaded(index, trackId) {
    const track = this.library.tracks.find((item) => item.id === trackId);
    if (!track) return;
    endEmergency(this, index);
    Deck.loadTrack(this.decks[index], track, { playing: this.decks[index].goesOn === true });
    this.decks[index].goesOn = false;
    this.activeDeck = index;           /* firmware: LOAD and a track search make it the active deck */
    this.menu.loadWave(index, this.decks[index].analysis);
    this.emit("load", { deck: index + 1, title: track.title });
  }

  /* The deck demo wants a song for deck 3 + x: one that is on no deck, the nearest in tempo to what plays first. */
  _demoSong(x, turn) {
    const bpm = (this.decks.find((deck) => deck.playing) ?? this.decks[0]).track?.bpm ?? 124;
    const free = this.library.tracks.filter((track) => !this.decks.some((deck) => deck.track?.id === track.id)).sort((a, b) => Math.abs(a.bpm - bpm) - Math.abs(b.bpm - bpm));
    const track = free[turn % Math.max(1, Math.min(free.length, 6))];
    if (track) this.menu.demoSong(x, track, analyse(track));
    return Boolean(track);
  }

  /* Somebody reads the files of a track that is on neither deck (Deck 3): its analysis, with hot cues where its parts begin. */
  _analysis(kind, id) {
    const track = this.library.tracks.find((item) => item.source === kind && item.id === id), found = track && analyse(track);
    if (found) this.menu.thirdSong(found, found.cues.map((ms, n) => [ms, HOT_CUE_COLOURS[n]]));
  }

  /** Load a sample track onto a deck without the browser (TRACK SEARCH, instant doubles). */
  load(index, trackId, options = {}) {
    const track = this.library.tracks.find((item) => item.id === trackId);
    if (!track) return;
    if (stickIsOut(this, track)) { this.emit("explain", { text: `The stick with ${track.title} was removed. Insert it again first.` }); return; }
    Deck.loadTrack(this.decks[index], track, options);
    this.activeDeck = index;
    this._deckLoaded(index, track);
    this.emit("load", { deck: index + 1, title: track.title });
  }

  /* ----------------------------- the clock ------------------------------ */
  /** Advance virtual time by ms, in whole steps (the rest waits for the next call). */
  step(ms) {
    const started = performance.now();
    let menuMs = 0;
    this.owed += Math.max(0, Number(ms) || 0);
    while (this.owed >= STEP_MS) {
      this.owed -= STEP_MS;
      this.time += STEP_MS;
      const master = this.decks[this.masterDeck];
      this.decks.forEach((deck, index) => { if (Deck.stepDeck(deck, STEP_MS, master)) this.menu.endReverse(index); });
      this.decks.forEach((deck, index) => { if (deck.ended) this._ended(index); });
      this._holds();
      if (this.time % MENU_TICK_MS) continue;
      const tick = performance.now();
      this._slide();
      this._toC();
      this._call(() => this.menu.tick(this.time));
      this._fromC();
      menuMs += performance.now() - tick;
    }
    this.timing.stepMs = performance.now() - started;
    this.timing.menuMs = menuMs;
    for (const line of this.menu.drainLog()) this.emit("log", { line });
    for (const shot of this.menu.takeScreenshots()) this.emit("screenshot", shot);
    for (const file of this.menu.takeTexts()) this.emit("text-file", file);
  }

  /* A click on the drawn crossfader is there at once, a hand is not: while it is Deck 3's volume it slides, since ExtendRR
   * takes a leap for a fader that was never read (dc_cross.h). */
  _slide() {
    const to = this.panel.crossfader, by = Math.max(-SLIDE_STEP, Math.min(SLIDE_STEP, to - this.slid));
    if (!by) return;
    this.slid += by;
    this._call(() => PANEL_SEND.crossfader(this.menu, this.slid));
  }

  _holds() {
    for (const press of [...this.pressed.values()]) {
      const held = this.time - press.at;
      /* No HOLD for a press ExtendRR kept (input.h), nor for the mixer section:
       * rrfx.c and colorfx.c take any later event as the release, and their
       * 1 s holds work on the unit. */
      if (!press.holdSent && !press.held && !isMixerKey(press.id) && held >= HOLD_MS.player) {
        press.holdSent = true;
        this.key(press.id, press.ch, OP.HOLD, 0, { auto: true });
      }
      if (press.held || press.longSent || held < HOLD_MS.stock) continue;
      press.longSent = true;
      if (press.id === KEY.KNOB) this._toggleKnobMode();
      const text = explainHold(press.id, this);
      if (text) this.emit("explain", { text });
    }
    for (const press of this.longPress.values()) {
      if (press.done || this.time - press.at < HOLD_MS.stock) continue;
      press.done = true;
      this._longPress(press.action, press.deck);
    }
  }

  /* ---------------------------- firmware keys --------------------------- */
  /**
   * One key event as uif::IKeyManager::onKey delivers it. Returns true when
   * ExtendRR kept it from the player. auto marks the HOLD the player itself
   * sends, so a recording does not replay it twice.
   */
  key(id, channel = 0, op = OP.DOWN, value = 0, { auto = false } = {}) {
    if (id === KEY.SHIFT && (channel === 1 || channel === 2)) this.shift[channel] = op === OP.DOWN || op === OP.HOLD;
    if (id === KEY.LEVEL_DEPTH && op === OP.ABSOLUTE) this.panel.level = value;
    if (id === KEY.AUX_LEVEL && op === OP.ABSOLUTE) this.panel.aux = value;
    const shifted = this._shifted(isMixerKey(id) ? 0 : channel);
    const was = { screen: this.menu.stockScreen(), menu: this.menu.stockMenu() };      /* the stock screen this press finds */
    this._toC();
    const held = Boolean(this._call(() => this.menu.key(id, channel, op, value)));
    this._fromC();
    const token = `${id}:${channel}`, kept = this.pressed.get(token)?.held;
    if (op === OP.DOWN) this.pressed.set(token, { id, ch: channel, at: this.time, held, holdSent: false });
    if (op === OP.UP || op === OP.CANCEL) this.pressed.delete(token);
    this.emit("key", { id, name: keyName(id), channel, op, value, held, ...(auto ? { auto } : {}) });
    if (!held && kept && op === OP.UP && PAD_MODE_OF_KEY[id]) this._player(id, channel, OP.DOWN, value);      /* the press waited in ExtendRR (sample pad): the player has both now */
    if (!held) this._player(id, channel, op, value);
    if (!held || id === KEY.AUX_LEVEL || id === KEY.TAG_LIST || id === KEY.INFO) {
      const text = explainKey(id, { engine: this, shifted, op, channel, held, kept, was });
      if (text) this.emit("explain", { text });
    }
    this._toC();
    return held;
  }

  /** Tap a key: DOWN then UP at the same virtual time. */
  tap(id, channel = 0) { this.key(id, channel, OP.DOWN); this.key(id, channel, OP.UP); }

  _shifted(channel) { return channel ? this.shift[channel] : this.shift[1] || this.shift[2]; }

  /* What the player's decks and screen do with a key ExtendRR left alone. Its
   * mixer section had the key already (wasm/player_fx.c). */
  _player(id, ch, op, value) {
    const deck = this.decks[ch - 1];
    const down = op === OP.DOWN;
    if (id === KEY.KNOB && op === OP.TURN) return this._turnKnob(value);
    if (!deck) return undefined;
    if (id === KEY.JOG && op === OP.TURN) return Deck.jog(deck, value);
    if (id === KEY.JOG_TOUCH && (down || op === OP.UP || op === OP.CANCEL)) return Deck.jogTouch(deck, down);
    if (id === KEY.VINYL && down) return Deck.toggleVinyl(deck);
    if (id === KEY.CUE_MEMORY && down) return this._did(ch, Deck.storeCue(deck) ? "CUE stored" : "");
    if (id === KEY.CUE_DELETE && down) return this._did(ch, Deck.deleteCue(deck) ? "CUE deleted" : "");
    const mode = PAD_MODE_OF_KEY[id];
    if (mode && down) return Pads.setPadMode(deck, mode);
    if (id >= KEY.PAD1 && id <= KEY.PAD4 && (down || op === OP.UP || op === OP.CANCEL)) {
      this._did(ch, Pads.pad(deck, id - KEY.PAD1, down, { shift: this._shifted(ch) }));
    }
    return undefined;
  }

  _did(ch, what) {
    if (!what) return;
    this.decks[ch - 1].last = what;
    this.emit("model", { what: `Deck ${ch} ${what}` });
  }

  /* The stock play screen's rotary selector (manual p.18, item s), when no
   * MODS view took the turn: ZOOM zooms both waveforms; GRID ADJUST would
   * move the active deck's beat grid, which Studio does not model. */
  _turnKnob(detents) {
    if (!detents) return;
    if (this.knobMode === "grid") {
      this.emit("explain", { text: "GRID ADJUST: turning moves the active deck's beat grid on the player. Grid adjust is not simulated. Hold the selector 1 s for ZOOM." });
      return;
    }
    const exponent = Math.log2(this.zoom) - Math.sign(detents) * Math.min(Math.abs(detents), 4);
    const zoom = 2 ** Math.max(Math.log2(ZOOM.min), Math.min(Math.log2(ZOOM.max), Math.round(exponent)));
    if (zoom === this.zoom) return;
    this.zoom = zoom;
    this.emit("model", { what: `ZOOM ${this.zoom} entries per column` });
  }

  _toggleKnobMode() {
    this.knobMode = this.knobMode === "zoom" ? "grid" : "zoom";
    this.emit("explain", { text: this.knobMode === "grid"
      ? "GRID ADJUST mode: on the player, turning moves the beat grid. Grid adjust is not simulated. Hold the browse knob 1 s again for ZOOM."
      : "ZOOM mode: turn the browse knob to zoom both waveforms in or out." });
  }

  /* --------------------- controls without a firmware ID ------------------ */
  /**
   * Panel actions: play, cue, sync, master, tempo, loops, switches. "release"
   * (value: the action) ends a press of a control that also has a long press.
   */
  player(action, index = 0, value) {
    const deck = this.decks[index];
    const master = this.decks[this.masterDeck];
    if (LONG_PRESS.has(action)) this.longPress.set(`${action}:${index}`, { action, deck: index, at: this.time, done: false });
    switch (action) {
    case "play": if (!this._first(KEY.PLAY, index)) this._play(index); break;
    case "cue-down": if (!this._first(KEY.CUE, index)) Deck.cueDown(deck); break;
    case "cue-up": Deck.cueUp(deck); break;
    case "tempo": deck.slider = Math.max(-1, Math.min(1, Number(value) || 0)); if (!this._first(KEY.TEMPO, index, deck.slider)) Deck.setTempo(deck, value); break;
    case "tempo-range": if (!this._deck3(KEY.TEMPO_RANGE, index)) Deck.nextRange(deck); break;
    case "master-tempo": if (!this._first(KEY.MASTER_TEMPO, index)) Deck.toggleMasterTempo(deck); break;
    case "sync": {                                                       /* value "held": the panel's button is down, "release" lets it go */
      const kept = value === "held" ? this._syncDown(index) : this._first(KEY.SYNC, index);
      if (kept) this.longPress.delete(`sync:${index}`); else if (!this._first(KEY.SYNC, index)) Deck.toggleSync(deck, master);
      break;      /* Beatmatching keeps it */
    }
    case "master": if (!this._deck3(KEY.MASTER, index)) this.masterDeck = index; break;
    case "loop-in": if (this._deck3(KEY.LOOP_IN, index)) this.longPress.delete(`loop-in:${index}`); else Deck.loopIn(deck); break;
    case "loop-out": if (!this._deck3(KEY.LOOP_OUT, index)) Deck.loopOut(deck); break;
    case "reloop": if (!this._deck3(KEY.RELOOP, index) && !this.looping[index]) Deck.reloopExit(deck); break;
    case "call": if (!this._callDown(index, Number(value) < 0 ? -1 : 1)) this._did(index + 1, Deck.callOrResize(deck, Number(value) < 0 ? -1 : 1)); break;
    case "quantize": this._shiftedDecks("quantize"); break;
    case "time-mode": break;                                            /* acts on release: its long press is AUTO CUE */
    case "deck-select": {
      const kept = this.key(KEY.DECK_SELECT);                           /* value "held": the panel's button is down, "release" lets it go */
      if (value === "held") this.deckHeld = true; else this.key(KEY.DECK_SELECT, 0, OP.UP);
      if (kept) break;
      if (this.decks[1 - this.activeDeck].track) this.activeDeck = 1 - this.activeDeck;
      break;                                                            /* firmware: only to a deck with a track */
    }
    case "search": Deck.search(deck, Number(value) && this._deck3(Number(value) < 0 ? KEY.SEARCH_REV : KEY.SEARCH_FWD, index) ? 0 : Math.sign(Number(value))); break;   /* hold ◀◀ / ▶▶ */
    case "track-search": if (!this._deck3(Number(value) < 0 ? KEY.TRACK_REV : KEY.TRACK_FWD, index)) this._trackSearch(index, Math.sign(Number(value))); break;
    case "stick": {                                                      /* index: USB 1 or 2; value 0 = pull it out, 1 = put it in, none = the other way */
      this._toC();
      const text = this._call(() => moveStick(this, index, value === undefined ? !this.sticks[index] : Boolean(value)));
      if (text) this.emit("explain", { text });
      break;
    }
    case "fx-on": this.tap(KEY.FXON); break;
    case "release": {
      if (value === "deck-select") { this.deckHeld = false; this.key(KEY.DECK_SELECT, 0, OP.UP); break; }
      if (value === "call" || value === "call-back") this._callUp(index, value === "call" ? 1 : -1);
      if (value === "sync" && this.syncKept.delete(index)) { this._toC(); this._call(() => this.menu.key(KEY.SYNC, index + 1, OP.UP, 0)); this._fromC(); }
      const press = this.longPress.get(`${value}:${index}`);
      this.longPress.delete(`${value}:${index}`);
      if (press && !press.done && value === "time-mode") this._shiftedDecks("elapsed");
      break;
    }
    default: {
      if (action === "phones-1" && this._deck3(KEY.PHONES_CUE, 0)) break;      /* CUE of channel 1 is Deck 3's with the hands on it */
      if (ONE_BUTTON.has(action)) value = this.panel[action] ? 0 : 1;      /* one button: on, off */
      if (!(action in PANEL_SEND)) throw new RangeError(`Unknown player action ${action}`);
      this.panel[action] = Math.max(0, Math.min(PANEL_MAX[action], Math.round(Number(value)) || 0));
      this._toC();
      if (action === "crossfader" && this.menu.deck3()?.volume && !this.menu.deck3().one && !this.menu.deck3().knob) break;      /* Deck 3's volume: _slide() */
      this._call(() => PANEL_SEND[action](this.menu, this.panel[action]));
      if (action === "crossfader") this.slid = this.panel.crossfader;
    }
    }
    this.emit("player", { action, deck: index + 1, value });
    const text = explainAction(action, { engine: this, deck, value });
    if (text) this.emit("explain", { text });
    this._toC();
  }

  _play(index) {
    const deck = this.decks[index], master = this.decks[this.masterDeck];
    Deck.play(deck);
    if (deck.playing && !master.playing) this.masterDeck = index;
  }

  /* A deck's button (a press and its release) or its TEMPO slider goes to ExtendRR first; true = kept from the player. */
  _first(id, index, slider) {
    this._toC();
    const send = (op, value) => Boolean(this._call(() => this.menu.key(id, index + 1, op, value)));
    const held = slider === undefined ? send(OP.DOWN, 0) : send(OP.ABSOLUTE, new Int32Array(new Float32Array([slider]).buffer)[0]);
    if (slider === undefined) send(OP.UP, 0);
    this._fromC();
    return held;
  }

  /* The keys that only Deck 3 needs go to ExtendRR while the left side works Deck 3, and else to the player alone, as before there was a
   * Deck 3 in Studio. So what other mods do with them on the player (next songs from our list, clips) is not shown here. CUE/LOOP CALL
   * is not one of them: it always goes to ExtendRR first, as on the player (_callDown). */
  _deck3(id, index) { return index === 0 && this.menu.deck3()?.hands === 1 && this._first(id, index); }

  /* CUE/LOOP CALL < (dir -1) and > (1). True = ExtendRR kept the press (the FX page, the Groovebox, LISTEN while it is held), and it is let go
   * with "release" "call-back" or "call". If ExtendRR gives it back then, it was a short press, and the player has it now. */
  _callDown(index, dir) {
    const press = index * 2 + (dir > 0 ? 1 : 0);
    if (this.callKept.has(press)) this._callUp(index, dir, OP.CANCEL);
    const kept = this._callKey(index, dir, OP.DOWN);
    if (kept) this.callKept.add(press); else this._callKey(index, dir, OP.UP);
    return kept;
  }

  _callUp(index, dir, op = OP.UP) {
    if (!this.callKept.delete(index * 2 + (dir > 0 ? 1 : 0))) return;
    if (!this._callKey(index, dir, op) && op === OP.UP) this._did(index + 1, Deck.callOrResize(this.decks[index], dir));
  }

  _callKey(index, dir, op) {
    this._toC();
    const kept = Boolean(this._call(() => this.menu.key(dir < 0 ? KEY.CALL_PREV : KEY.CALL_NEXT, index + 1, op, 0)));
    this._fromC();
    return kept;
  }

  _syncDown(index) {
    this._toC();
    const kept = Boolean(this._call(() => this.menu.key(KEY.SYNC, index + 1, OP.DOWN, 0)));
    if (kept) this.syncKept.add(index); else this._call(() => this.menu.key(KEY.SYNC, index + 1, OP.UP, 0));
    this._fromC();
    return kept;
  }

  /* QUANTIZE and TIME MODE: both decks, or with SHIFT that deck alone (manual p.17). */
  _shiftedDecks(field) {
    const only = [0, 1].filter((index) => this.shift[index + 1]);
    const decks = only.length ? only : [0, 1];
    const next = !this.decks[decks[0]][field];
    for (const index of decks) this.decks[index][field] = next;
  }

  _longPress(action, index) {
    const deck = this.decks[index];
    if (action === "time-mode") {
      this.autoCue = !this.autoCue;
      this.emit("explain", { text: `AUTO CUE ${this.autoCue ? "on" : "off"}. It sets the cue at the first sound of a song. The sample songs in Studio have no silence to skip.` });
    }
    if (action === "loop-in") { Deck.fourBeatLoop(deck); this._did(index + 1, "LOOP 4 BEAT"); }
    if (action === "sync") {
      const other = this.decks[1 - index];
      if (!other.track) return;
      this.load(index, other.track.id, { playing: other.playing, positionMs: other.positionMs });
      deck.sync = true;
      this._did(index + 1, "INSTANT DOUBLES");
    }
  }

  /* TRACK SEARCH (manual p.12): back goes to the start of the track first, then
   * to the track before. The list ends where it ends. */
  _trackSearch(index, direction) {
    const deck = this.decks[index];
    if (!deck.track || (direction < 0 && !Deck.toStart(deck))) return;
    const list = this.library.tracks.filter((track) => track.source === deck.track.source);
    const next = list[list.findIndex((track) => track.id === deck.track.id) + direction];
    if (next) this.load(index, next.id, { playing: deck.playing });
  }

  /* -------------------------------- views ------------------------------- */
  fxView() {
    const fx = this.menu.fx();
    return {
      name: this.menu.rrfxNames[fx.shown] ?? "?",
      activeName: this.menu.rrfxNames[fx.type] ?? "?",
      type: fx.type, on: Boolean(fx.on), channel: FX_CHANNEL_NAMES[fx.channel] ?? "?",
      bpm: fx.bpm100 / 100, tapped: Boolean(fx.tapped), bpmOff: Boolean(this.numbersOff & 16),
      value: fx.isPercent ? String(fx.percent) : FX_BEATS[fx.button], unit: fx.isPercent ? "%" : "BEAT", ms: fx.isPercent ? null : fx.ms,
      between: Boolean(fx.between), quantize: Boolean(fx.quantize) && this.decks.some((deck) => deck.quantize), colorFx: fx.colorFx,
      level: fx.level, colorFxName: this.menu.colorFxName(fx.colorFx),
    };
  }

  /* A light as it is now: a blinking one is on for a period, then off for one. */
  _lit(light) { return Boolean(light?.on) && (!light.blinkMs || Math.floor(this.time / light.blinkMs) % 2 === 0); }

  /** What is lit on the panel. ExtendRR' lights (pads, BEAT JUMP, Color FX) are the C code's. */
  lights() {
    return {
      decks: this.decks.map((deck, index) => {
        const stock = Pads.padLights(deck);
        return {
          modes: Object.fromEntries(Object.entries(MODE_LED).map(([mode, id]) => [mode, this._lit(this.menu.led(id, index + 1))])),
          pads: stock.map((light, pad) => {
            const led = this.menu.led(PAD_LED + pad, index + 1);
            return led ? this._lit(led) : this._lit({ on: Boolean(light), blinkMs: light === "blink" ? 250 : 0 });
          }),
          padColours: stock.map((_, pad) => this.menu.ledColour(PAD_LED + pad, index + 1)),
        };
      }),
      colorFx: [41, 42, 43, 38].map((id) => this._lit(this.menu.led(id, 0))),      /* D.ECHO, PITCH, NOISE, FILTER (xrr.h) */
      pages: Object.fromEntries(Object.entries(PAGE_LED).map(([button, [id, channel]]) => [button, this._lit(this.menu.led(id, channel))])),
    };
  }

  /** Everything the play screen needs for one frame. */
  screenState() {
    const master = this.decks[this.masterDeck];
    return {
      decks: this.decks.map((deck, index) => ({ ...Deck.deckView(deck, master), key: deck.track ? this.menu.deckKey(index) : "" })),
      analyses: this.decks.map((deck) => deck.analysis),
      numbersOff: this.numbersOff,
      playheadLeft: this.menu.get("playheadLeft") > 0,
      waveform: this.menu.get("waveform"),                                /* -1 stock, 0 stock by choice, 1 3-band */
      zoom: this.zoom, knobMode: this.knobMode, autoCue: this.autoCue,
      activeDeck: this.activeDeck, masterDeck: this.masterDeck,
      fx: this.fxView(), time: this.time,
      stockScreen: this.menu.stockScreen(),
      overlay: this.menu.view(),
    };
  }

  /** Changes whenever the next frame would look different. */
  screenKey() {
    const parts = [this.menu.generation, this.menu.viewChanges, this.menu.stockScreen(), this.zoom, this.knobMode, this.autoCue, this.activeDeck, this.masterDeck,
      this.menu.get("playheadLeft"), this.menu.get("waveform"), JSON.stringify(this.menu.fx())];
    this.decks.forEach((deck, index) => parts.push(this.menu.deckKey(index), JSON.stringify({ ...deck, track: deck.track?.id, analysis: 0 })));
    if (this.decks.some((deck) => deck.track)) parts.push(Math.floor(this.time / 250));     /* blinking lights and flashing bars */
    return parts.join("|");
  }

  /** A JSON-friendly summary for lessons, the transcript and tests. */
  snapshot() {
    const menu = this.menu.state();
    const states = this.menu.moduleStates();
    const running = (name) => ({ colorfx: "colorFxOn", wave: "waveform", keys: "keyNotation" })[name];
    return {
      time: this.time, mode: this.mode,
      view: this.stock ? "STOCK" : this.menu.rowValue("Screen"),        /* STOCK, CDJ VIEW, VJ VIEW */
      screenKeys: this.stock ? "stock" : this.menu.screenKeys(),      /* whose MENU, BROWSE, TAG LIST and INFO alone are now */
      overlay: menu.overlay, menu,
      settings: this.settings, moduleStates: states,
      /* 1 = it works now. A dynamic module can be READY and work (colorfx = stock) or not (wave = off): ask it. */
      modules: Object.fromEntries(Object.entries(states).map(([name, state]) => [name, Number(running(name) ? state > 0 && this.menu.get(running(name)) >= 0 : state === 1)])),
      notSimulated: this.menu.notSimulated(),
      shift: [...this.shift], autoCue: this.autoCue, quantize: this.decks.every((deck) => deck.quantize), elapsed: this.decks.some((deck) => deck.elapsed),
      activeDeck: this.activeDeck, masterDeck: this.masterDeck, numbersOff: this.numbersOff, zoom: this.zoom, knobMode: this.knobMode,
      decks: this.decks.map((deck, index) => ({ ...Deck.deckView(deck, this.decks[this.masterDeck]), stems: this.menu.deckState(index).stems })),
      fx: this.fxView(), panel: { ...this.panel }, lights: this.lights(), deck3: this.menu.deck3(), groove: this.menu.groove(), sticks: [...this.sticks], keep: this.menu.keep(),
      stats: { ...this.stats },
    };
  }
}

export { KEY, OP, loaderSettings };
