/* ExtendRR itself, compiled to WebAssembly (studio/wasm), on Studio's simulated
 * player. This wrapper only moves bytes: keys, panel switches, deck state and
 * virtual time in; the overlay plane, settings, lights and log lines out. All
 * ExtendRR behaviour is the C code, and so is every table read here (modules,
 * settings, Beat FX names, brake times), so none of them can drift from it.
 * Copyright (C) 2026 Nic Pittman.
 * GPL-3.0-or-later.
 */

import { loadSampleLibrary } from "./library.js";

export const MENU_WASM_URL = new URL("../wasm/menu.wasm", import.meta.url);

/* The menu thread on the device wakes every 15 ms (menu.c, menu_thread). */
export const MENU_TICK_MS = 15;
/* The C clock runs this far ahead of Studio's: ExtendRR uses 0 for "no time". */
const CLOCK_OFFSET_MS = 1;

/* Settings that are on/off; -1 from the C (the module is not running) reads as off. */
const BOOLEAN_SETTINGS = ["beatFxOn", "colorFxOn", "waveform", "playheadLeft", "eq600", "slipAfterLoad", "needleLock", "browserMods", "tagList"];
/* menu.c g_page: look.h PG_, then the five of tree.h. A page added later is "page 11" and so on. */
export const MENU_PAGES = ["main", "info", "more", "cdj view", "vj view", "tempo and practice", "decks", "effects", "display", "logs and tests", "auto", "eq and knobs", "jog adjust", "player settings", "sample pad", "look inside", "terminal", "tests", "live log", "warnings", "credits", "guide", "performance", "movie list", "set preflight", "track memory", "profiles", "buttons", "eq style", "file browser", "songs", "pads and cues", "fun", "safety", "help", "screens", "speed", "start picture", "song rescue", "loading", "extra decks", "fx page settings", "this menu", "screen off and sleep", "list columns", "waveforms and colours"];
/* studio_switch (player_fx.c): the panel switches and knobs without a key ID. */
const SWITCH = { effect: 0, on: 1, channel: 2, aux: 3, mic: 4, micHigh: 5, micLow: 6, fader1: 7, fader2: 8, cross: 9, high1: 10, mid1: 11, low1: 12, high2: 13, mid2: 14, low2: 15, record: 16, phones1: 17, phones2: 18, mixing: 19, phonesLevel: 20, curve: 21, trim1: 22, trim2: 23 };
/* studio_fx (player_fx.c): what the Beat FX panel shows. */
const FX_FIELDS = ["shown", "type", "on", "button", "ms", "percent", "isPercent", "quantize", "channel", "bpm100", "tapped", "between", "level", "colorFx"];
/* studio_deck_state (player.c): what ExtendRR set on a deck. */
const DECK_FIELDS = ["slip", "reverse", "brake", "brakeOnTouch", "brakeOnRelease"];
/* studio_deck3 (glue/deckc.c): mode 0 off, 1 headphones, 2 in the mix; hands: 1 = the left side works Deck 3; song: it has one; plays;
 * volume: the crossfader is its volume; eq: MIC EQ is its EQ; page: the mixer (1) or the lesson (2) is on the screen; right: the crossfader is silent at its right end;
 * ms: where its song is; one: FADER 1 is its volume while the hands are on it, and volume says how that stands; wait: FADER 1 waits, 1 up, 2 down, 5 all the way
 * down to Deck 3's place, 3 up, 4 down to deck 1's; fourWait: the same of FADER 2 with decks 4 and 2;
 * shown: visible decks (2, 3 or 4), not the engine's hidden-ready count; room and room4: each extra deck's routed output in the model. */
const DECK3_FIELDS = ["mode", "hands", "song", "plays", "volume", "eq", "page", "right", "ms", "one", "wait", "knob", "four", "fourHands", "fourVolume", "fourWait", "shown", "room", "room4", "id"];
/* studio_groove (glue/groove.c): state 0 off, 1 ready (SLIP LOOP held opens it), 2 it runs; panel: the knob is its own; pads: 1 deck 1's, 2 deck 2's;
 * step 0..31 of two bars, -1 none; live, parts: a bit for HATS, CLAP, PERC, KICK: heard now, chosen; key 0..23, -1 none; room: % of it in the mix. */
const GROOVE_FIELDS = ["state", "panel", "pads", "step", "live", "parts", "key", "room", "field", "chord", "fader", "open", "synth", "sound"];
/* studio_stock_screen (player.c), with the names on the player's buttons. */
const STOCK_SCREENS = ["play", "BROWSE", "TAG LIST", "INFO", "UTILITY"];
const TRACK_LOADED = 18;             /* a deck's load record (decks.h): 18 loaded, 1 empty */
const TRACK_EMPTY = 1;
const THIRD_PLACE = 2;              /* studio_wave_bands (library_host.c): 0 and 1 are the decks */
const PAGE = 65536;

/** A log line without the device prefix ("<ms> tid=<tid> "), as xrr_core.c's xrr_log writes it. */
export const logMessage = (line) => line.replace(/^-?\d+ tid=\d+ /, "");

const decoder = new TextDecoder();
const encoder = new TextEncoder();

/** ExtendRR' code called something Studio's player does not have. module: its name, or null when unknown. */
export class ModuleFault extends Error {
  constructor(module, cause) {
    super(module ? `${module} needs something Studio does not have` : `ExtendRR stopped: ${cause.message}`);
    this.module = module;
  }
}

/** Compile menu.wasm bytes once; every StudioMenu made from the module starts from pristine memory. */
export async function compileMenu(bytes) {
  return bytes instanceof WebAssembly.Module ? bytes : WebAssembly.compile(bytes);
}

/**
 * One running ExtendRR. The C code calls back into Studio through `player`:
 *   beatJump(deck, beats) -> whether there was room, setPosition(deck, ms),
 *   loaded(deck, trackId): the browser loaded a track.
 * Screenshots ExtendRR takes are collected and handed out by takeScreenshots().
 */
export async function createMenu(module) {
  let menu;
  const imports = {
    studio: {
      screenshot: (number) => menu._screenshots.push({ number }),
      fb0: (at) => (menu.stockPicture?.(new Uint16Array(menu.api.memory.buffer, at, 800 * 480)) === false ? 0 : 1),      /* the player's own screen, for the start animation */
      beat_jump: (deck, beats) => (menu.player?.beatJump(deck, beats) ? 1 : 0),
      beat_loop: (deck, beats) => menu.player?.beatLoop(deck, beats),
      set_position: (deck, ms) => menu.player?.setPosition(deck, ms),
      deck_play: (deck) => menu.player?.play(deck),
      deck_pause: (deck) => menu.player?.pause(deck),
      set_slider: (deck, value) => menu.player?.setSlider(deck, value),
      get_slider: (deck) => menu.player?.slider(deck) ?? 0,
      brw_loaded: (deck, id) => menu.player?.loaded(deck, id >>> 0),
      deckdemo_song: (x, turn) => (menu.player?.demoSong?.(x, turn) ? 1 : 0),
      set_master_tempo: (deck, on) => menu.player?.masterTempo?.(deck, Boolean(on)),
      set_sync: (deck, on) => menu.player?.sync?.(deck, Boolean(on)),
      track_analysis: (kind, id) => menu.player?.analysis?.(kind, id >>> 0),
    },
  };
  const { exports: api } = await WebAssembly.instantiate(module, imports);
  menu = new StudioMenu(api);
  return menu;
}

/* The pages of memory that are not all zero, so a reboot need not keep 40 MB. */
function keepMemory(buffer) {
  const kept = [];
  for (let at = 0; at < buffer.byteLength; at += PAGE) {
    if (new Uint32Array(buffer, at, PAGE / 4).some((word) => word !== 0)) kept.push({ at, bytes: new Uint8Array(buffer, at, PAGE).slice() });
  }
  return kept;
}

export class StudioMenu {
  constructor(api) {
    this.api = api;
    this.player = null;
    this.generation = 0;
    this.blocked = new Set();        /* modules whose code Studio cannot run; they still start as ON */
    this._screenshots = [];
    this._pristine = keepMemory(api.memory.buffer);
    this._logSeen = 0;
    /* Constant tables in the C code, read once. */
    const list = (count, at) => Array.from({ length: count }, (_, index) => at(index));
    this.modules = list(api.studio_module_count(), (i) => this._string(api.studio_module_name(i)));
    this.settingNames = list(api.studio_setting_count(), (i) => this._string(api.studio_setting_name(i)));
    this.rrfxNames = list(9, (i) => this._string(api.studio_rrfx_name(i)));      /* 0 "?", then types 1-8 */
    this.brakeSteps = list(api.studio_brake_steps(), (i) => api.studio_brake_step(i));
    this.logCapacity = api.studio_log_capacity();
    /** What ExtendRR.txt or modules.c says about each module, and whether it starts by default. */
    this.about = Object.fromEntries(this.modules.map((name, i) => [name, { text: this._string(api.studio_module_about(i)), default: api.studio_module_default(i) }]));
  }

  _bytes() { return new Uint8Array(this.api.memory.buffer); }

  _string(pointer) {
    const bytes = this._bytes();
    let end = pointer;
    while (bytes[end]) end += 1;
    return decoder.decode(bytes.subarray(pointer, end));
  }

  /* Write a NUL-terminated string into a C buffer of `capacity` bytes. */
  _write(pointer, text, capacity) {
    const bytes = encoder.encode(String(text));
    if (bytes.length >= capacity) throw new Error(`Text of ${bytes.length} bytes is larger than the ${capacity - 1} ExtendRR reads`);
    const memory = this._bytes();
    memory.set(bytes, pointer);
    memory[pointer + bytes.length] = 0;
  }

  /* Run C code; a trap becomes a ModuleFault that names the module. */
  _run(call) {
    try { return call(); } catch (error) {
      if (!(error instanceof WebAssembly.RuntimeError)) throw error;
      throw new ModuleFault(this.modules[this.api.studio_fault()] ?? null, error);
    }
  }

  _restore() {
    const memory = this._bytes();
    memory.fill(0);
    for (const { at, bytes } of this._pristine) memory.set(bytes, at);
    this.generation += 1;            /* anything cached in WASM memory is gone */
    this._logSeen = 0;
    this._screenshots = [];
    for (const name of this.blocked) this.api.studio_block(this.modules.indexOf(name));
  }

  /**
   * Boot: the player from its just-loaded memory with `library` on its sticks,
   * then ExtendRR with this ExtendRR.txt text (as the loader hands it over). stock:
   * the player as shipped. request: a Beat FX type 1..8 to start with
   * (rrfx_select), 0 none. A module whose start needs something Studio does not
   * have is blocked and the boot starts over, so the others always run.
   */
  start({ config = "", request = 0, library = null, now = 0, stats = null, stock = false } = {}) {
    for (;;) {
      this._restore();
      if (library) loadSampleLibrary(this.api, this.api.memory, library);
      this._write(this.api.studio_config(), config, this.api.studio_config_size());
      this._write(this.api.studio_request(), request ? `${request}\n` : "", this.api.studio_request_size());
      if (stats) this.setStats(stats);
      try { this._run(() => this.api.studio_start(Math.floor(now) + CLOCK_OFFSET_MS, stock ? 1 : 0)); return; } catch (error) {
        if (!(error instanceof ModuleFault) || !error.module || this.blocked.has(error.module)) throw error;
        this.blocked.add(error.module);
      }
    }
  }

  /**
   * Info's sample numbers, served to menu.c as /proc files (wasm/host.c):
   * { cpu: % of one core, load: 1-minute load, freeMB, cacheMB, buffersMB }.
   * Missing fields keep their value. Studio cannot measure a player.
   */
  setStats({ cpu, load, freeMB, cacheMB, buffersMB } = {}) {
    const whole = (value, scale = 1) => (Number.isFinite(value) && value >= 0 ? Math.min(2 ** 31 - 1, Math.round(value * scale)) : -1);
    this.api.studio_proc(whole(cpu), whole(load, 100), whole(freeMB), whole(cacheMB), whole(buffersMB));
  }

  /** Info's lines as menu.c last formatted them (version, modules, CPU, load, RAM, see-through). */
  infoLines() {
    return Array.from({ length: this.api.studio_info_count() }, (_, index) => this._string(this.api.studio_info_line(index)));
  }

  /** A firmware key event. Returns true when ExtendRR keeps it from the player. */
  key(id, channel, op, value = 0) {
    return this._run(() => this.api.studio_key(id >>> 0, channel >>> 0, op >>> 0, value | 0)) === 1;
  }

  /** A panel switch or knob without a key ID (see SWITCH). */
  switch(name, value) { this._run(() => this.api.studio_switch(SWITCH[name], value | 0)); }

  /** One pass of every ExtendRR thread that is due at virtual time `now` (ms), then the panel and screen. */
  tick(now) { this._run(() => this.api.studio_tick(Math.floor(now) + CLOCK_OFFSET_MS)); }

  /* -------------------------------- decks ------------------------------- */
  /** AUTO CUE of the player: on = true / false sets it, nothing asks. ExtendRR switches it too (Autoplay). */
  autoCue(on) { return this.api.studio_auto_cue ? Boolean(this._run(() => this.api.studio_auto_cue(on === undefined ? -1 : Number(on)))) : on; }

  /** A song played to its end: true = AUTO PLAY MODE is on. */
  songEnd(index) { return Boolean(this._run(() => this.api.studio_song_end?.(index))); }

  /** Where Studio's deck is now (sim/deck.js deckForC). */
  deck(index, d) {
    this.api.studio_deck(index, d.playing ? 1 : 0, d.ms, d.totalMs, d.bpm, d.loop ? 1 : 0, d.padMode, d.jumpPage, d.loopPage, d.slipping ? 1 : 0);
    this.api.studio_deck_track(index, d.trackBpm, d.firstBeatMs, d.cueMs);
    if (!this.api.studio_deck_status || !d.hotCues) return;     /* an engine from before CDJ View, or a caller that gives only the transport */
    const beats = d.loopSpan?.beats || 0, whole = beats >= 1;
    this.api.studio_deck_status(index, d.range, (d.masterTempo ? 1 : 0) | (d.quantize ? 2 : 0) | (d.sync ? 4 : 0) | (d.master ? 8 : 0),
      d.loopSpan?.inMs ?? 0, d.loopSpan?.outMs ?? 0, whole ? beats : beats ? 1 : 0, whole || !beats ? 1 : Math.round(1 / beats));
    this.api.studio_deck_slip?.(index, d.slipMs ?? -1);
    this.api.studio_deck_bank?.(index, d.hotPage ? 1 : 0);
    this.api.studio_deck_time?.(index, d.elapsed ? 1 : 0);
    if (this.api.studio_deck_memory) for (let n = 0; n < 10; n += 1) this.api.studio_deck_memory(index, n, d.memoryCues?.[n] ?? -1);
    d.hotCues.forEach((ms, n) => this.api.studio_deck_hot(index, n, ms ?? -1));
  }

  /** The ranges of the TEMPO RANGE button's four positions, or null for an engine that cannot change them. */
  tempoRanges() { return this.api.studio_tempo_range ? [0, 1, 2, 3].map((row) => this.api.studio_tempo_range(row)) : null; }
  /** The range the player's screen is told: it has a picture for 6, 10, 16 and 100 only. */
  tempoShown(index) { return this.api.studio_tempo_shown ? this._run(() => this.api.studio_tempo_shown(index)) : null; }

  /** Numbers the player's screen leaves blank (practice): bits 1, 2 the decks' BPM, 4, 8 their tempo, 16 the Beat FX BPM. */
  numbersOff() { return this.api.studio_numbers_off ? this._run(() => this.api.studio_numbers_off()) : 0; }

  masterDeck(index) { this.api.studio_master_deck(index); }

  /** The step the screen saver has set the light to; 0 = as the player has it. */
  light() { return this.api.studio_light ? this.api.studio_light() : 0; }

  /** The deck DECK 1/2 has chosen: CDJ View's single layout shows it. */
  activeDeck(index) { this.api.studio_active_deck?.(index); }

  /** A track put on a deck without the browser, or null for an empty deck. */
  loadDeck(index, track) { this._run(() => this.api.studio_deck_load(index, track ? TRACK_LOADED : TRACK_EMPTY, track?.source ?? 0, track?.id ?? 0)); }

  /** The analysis of the track now on the deck, for both waveforms (tracks.js). */
  loadWave(index, analysis) {
    const count = analysis?.count ?? 0;
    const pointer = this.api.studio_wave_bands(index, count);
    if (count) this._bytes().set(analysis.bands, pointer);
    this.api.studio_wave_grid?.(index, analysis?.beats ?? 0, analysis?.firstBeatMs ?? 0, analysis?.beatMs ?? 0);
    for (const [beat, kind] of analysis?.phrases ?? []) this.api.studio_wave_phrase?.(index, beat, kind);
    this.api.studio_wave_ready(index, count);
    if (index < THIRD_PLACE) this.api.studio_wave_changed(index);
  }

  /** The analysis of a track on neither deck, for who reads its files (Deck 3): [ms, colour] of its hot cues beside it. */
  thirdSong(analysis, hotCues = []) {
    this.loadWave(THIRD_PLACE, analysis);
    hotCues.forEach(([ms, rgb], n) => this.api.studio_wave_cue?.(n, ms, rgb));
  }

  /** The deck demo's song on deck 3 + x, with its analysis (tracks.js): positions and pictures only. */
  demoSong(x, track, analysis) {
    const { api } = this;
    [track.title, track.artist, track.exportedKey].forEach((text, what) => { this._write(api.studio_dd_text(), text ?? "", 128); api.studio_dd_set(x, what); });
    api.studio_dd_set(x, track.id);
    const pointer = api.studio_dd_bands(x, analysis.count, analysis.normalization);
    if (pointer) this._bytes().set(analysis.bands, pointer);
    api.studio_dd_grid(x, Math.round(track.bpm * 100), track.seconds * 1000, analysis.beats, analysis.firstBeatMs, analysis.beatMs);
  }

  /** What ExtendRR set on the deck: slip, reverse, brake value and when it applies, its beat jump page (0 = stock). */
  deckState(index) {
    const state = Object.fromEntries(DECK_FIELDS.map((name, what) => [name, this.api.studio_deck_state(index, what)]));
    return { ...state, jumpPage: this.api.studio_jump_page(index), stems: this.api.studio_stems(index), pad: this.api.studio_deck_pad_mode(index) };
  }

  /** The stock screen a key opened: "play", or one Studio does not draw. */
  /** 1 = MENU alone opens the menu; 0 = it is the player's (screen_keys = stock, all mods off): there holding INFO opens it. */
  keyAlone(id) { return this.api.studio_key_alone ? this.api.studio_key_alone(id) === 1 : this.screenKeys() === "extendrr"; }
  menuKeyOurs() { return this.api.studio_screen_keys?.() === 1; }
  stockScreen() { return STOCK_SCREENS[this.api.studio_stock_screen()]; }

  /** The player's own menu window is up, over whichever stock screen that is. */
  stockMenu() { return Boolean(this.api.studio_stock_menu()); }

  endReverse(index) { this.api.studio_deck_end_reverse(index); }

  /** The key text on the play screen, as keys.c writes it. */
  deckKey(index) { return this._string(this.api.studio_deck_key(index)); }

  /** Brake time in ms for a brake value 0..255, from the simulated player's table. */
  brakeMs(value) { return this.api.studio_vsa_ms(value); }

  /** The pads' own lights: "", "on" or "blink" for each of a deck's four. */
  padLights(index, lights) { this.api.studio_pads?.(index, lights.reduce((bits, light, pad) => bits | (light === "blink" ? 2 : light ? 1 : 0) << (2 * pad), 0)); }

  /** An LED: null when nobody sets it, else { on, blinkMs }. channel 0 = mixer. */
  led(id, channel) {
    const state = this.api.studio_led(id, channel);
    return state < 0 ? null : { on: (state & 255) !== 0, blinkMs: (state & 255) === 2 ? state >> 8 : 0 };
  }

  /** The colour of an LED that is lit, 0xRRGGBB; 0 where nobody gave it one. */
  ledColour(id, channel) { return this.api.studio_led_rgb?.(id, channel) ?? 0; }

  /* -------------------------------- views ------------------------------- */
  fx() { return Object.fromEntries(FX_FIELDS.map((name, what) => [name, this.api.studio_fx(what)])); }

  colorFxName(slot) {
    const pointer = this.api.studio_color_fx_name?.(slot);
    return pointer ? this._string(pointer) : "";
  }

  /** Screenshots ExtendRR took since the last call ({ number }: shot-N.raw). */
  /** Deck 3 as ExtendRR has it (wasm/glue/deckc.c), or null without that module: see DECK3_FIELDS. */
  deck3() { return this.api.studio_deck3 ? Object.fromEntries(DECK3_FIELDS.map((name, what) => [name, this.api.studio_deck3(what)])) : null; }

  /** The Groovebox (wasm/glue/groove.c), or null without that module: see GROOVE_FIELDS. */
  groove() { return this.api.studio_groove ? Object.fromEntries(GROOVE_FIELDS.map((name, what) => [name, this.api.studio_groove(what)])) : null; }

  /** A hand pulls the stick of that kind (2 = USB 1, 3 = USB 2) or puts it in: the decks that keep their song, bit 0 = deck 1. */
  stick(kind, there) { return this._run(() => this.api.studio_stick?.(kind, there ? 1 : 0) ?? 0); }
  emergencyBeats() { return this.api.studio_stick_loop?.() ?? 4; }

  /** The player's own words: place 0 over the screen, 1 / 2 over that deck; number 0 = gone. */
  says(place, number) { this.api.studio_says(place, number); }

  /** Each deck's song in memory (source/src/mods/keep/keep.h): 0 not, 1 being copied, 2 whole, 3 its stick is gone. */
  keep() { return [0, 1].map((index) => this.api.studio_keep?.(index) ?? 0); }

  /** Text files ExtendRR wrote to a stick since the last call: { name, text }. */
  takeTexts() {
    const count = this.api.studio_saves ? this.api.studio_saves() : 0, fresh = count > (this._saves ?? 0);
    this._saves = count;
    return fresh ? [{ name: this._string(this.api.studio_saved_name()), text: this._string(this.api.studio_saved_text()) }] : [];
  }

  takeScreenshots() { const shots = this._screenshots; this._screenshots = []; return shots; }

  /** Goes up whenever the overlay plane may have changed. */
  get viewChanges() { return this.api.studio_view_changes(); }

  /** The start animation has the whole screen (source/src/mods/splash). */
  get film() { return Boolean(this.api.studio_film?.()); }

  /** The overlay plane, or null. pixels is a copy: it survives later calls and memory growth. */
  view() {
    const { api } = this;
    if (!api.studio_view_on()) return null;
    const w = api.studio_view_w();
    const h = api.studio_view_h();
    return {
      name: this._string(api.studio_view_name()),
      x: api.studio_view_x(), y: api.studio_view_y(), w, h,
      alpha: api.studio_view_alpha(),
      pixels: new Uint16Array(api.memory.buffer, api.studio_view_px(), w * h).slice(),
    };
  }

  /** Each module: 1 ON, 2 READY (started, not wanted), 0 OFF, as the boot log says. */
  moduleStates() { return Object.fromEntries(this.modules.map((name, i) => [name, this.api.studio_module_state(i)])); }

  /** The modules that are ON but whose code Studio does not run. */
  notSimulated() { return this.modules.filter((_, i) => !this.api.studio_module_simulated(i)); }

  /** A setting as the module reports it: -1 while the module is not running. */
  get(name) { return this._run(() => this.api.studio_get(this._settingIndex(name))); }

  settings() {
    const values = Object.fromEntries(this.settingNames.map((name) => [name, this.get(name)]));
    for (const name of BOOLEAN_SETTINGS) values[name] = values[name] > 0;
    return values;
  }

  /** Change a setting through the module's own setter, as the menu does. False when the module refused. */
  set(name, value) { return this._run(() => this.api.studio_set(this._settingIndex(name), Number(value) | 0)) >= 0; }

  _settingIndex(name) {
    const index = this.settingNames.indexOf(name);
    if (index < 0) throw new RangeError(`Unknown menu setting ${name}`);
    return index;
  }

  /** The rows of a menu page (MENU_PAGES) that are there now, from the top, as they are written there. */
  menuRows(page = 0) { return Array.from({ length: this.api.studio_menu_rows(page) }, (_, row) => this._string(this.api.studio_menu_label(page, row))); }
  /** The same rows by the names settings.c has for them: the log's words. */
  menuIds(page = 0) { return Array.from({ length: this.api.studio_menu_rows(page) }, (_, row) => this._string(this.api.studio_menu_id(page, row))); }

  /** What the menu's row of that name (settings.c's, which stays when the menu calls it something else) says now, in the menu's own words; "" while there is no such row. */
  rowValue(label) {
    for (let page = 0; page < MENU_PAGES.length; page += 1) {
      const row = this.menuIds(page).indexOf(label);
      if (row >= 0) return this._string(this.api.studio_menu_page_value(page, row));
    }
    return "";
  }

  /** All mods is on. */
  modsOn() { return this.rowValue("All mods") === "ON"; }

  /**
   * The key rule (source/src/mods/menu/keyrule.c): "extendrr" = MENU, BROWSE, TAG LIST, INFO, TAG TRACK alone are ours and with SHIFT
   * stock; "stock" = the other way round, or nobody asks (All mods off, menu = off).
   */
  screenKeys() {
    const stock = (row) => ["STOCK", ""].includes(this.rowValue(row));
    return this.moduleStates().menu === 1 && this.modsOn() && !stock("All screens") && !stock("Keys for screens") ? "extendrr" : "stock";
  }

  /** What the menu shows, for lessons and the text transcript. */
  state() {
    const { api } = this;
    const open = Boolean(api.studio_menu_open());
    const row = api.studio_menu_row();
    const number = api.studio_menu_page();
    const page = MENU_PAGES[number] ?? `page ${number + 1}`;
    const label = this._string(api.studio_menu_label(number, row));
    return {
      open,
      overlay: open ? (api.studio_menu_mode() ? "browser" : "menu") : api.studio_view_on() ? this._string(api.studio_view_name()) : "none",
      page,
      row,
      label,
      id: this._string(api.studio_menu_id(number, row)) || label,      /* settings.c's name for it: the log's, and the same whatever the menu calls it */
      value: this._string(api.studio_menu_page_value(number, row)),
      editing: Boolean(api.studio_menu_editing()),
      choice: api.studio_menu_choice(),
      ...(open && page === "info" ? { info: this.infoLines() } : {}),
    };
  }

  /** New log lines since the last call, in extendrr_log.txt form (the C ring keeps the latest logCapacity). */
  drainLog() {
    const { api } = this;
    const count = api.studio_log_count();
    const first = Math.max(this._logSeen, count - this.logCapacity);
    const lines = [];
    for (let index = first; index < count; index += 1) lines.push(this._string(api.studio_log_line(index)));
    this._logSeen = count;
    return lines;
  }

  /** Every text on the pictures drawn with source/src/ui: how wide its picture is, where it stands, whether it was cut. */
  texts() {
    return Array.from({ length: this.api.studio_texts() }, (_, index) => {
      const [wide, x, y, w, h, cut, ...text] = this._string(this.api.studio_text(index)).split("|");
      return { wide: +wide, x: +x, y: +y, w: +w, h: +h, cut: cut === "1", text: text.join("|") };
    });
  }
}
