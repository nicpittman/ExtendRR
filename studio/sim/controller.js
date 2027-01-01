/* The simulated XDJ-RR top panel, laid out after the Operating Instructions'
 * part diagrams: deck section (p.11), browse section (p.16), mixer/effect
 * section (p.23) with the front panel's mic and headphones. Compressed so the
 * jog and screen can be large: SEARCH sits above the jog, MASTER LEVEL at the
 * foot of the Beat FX. Builds the controls (controls.js) and lights them from a
 * snapshot. Original drawing; no Pioneer graphics or logos.
 * Copyright (C) 2026 Nic Pittman.
 * GPL-3.0-or-later.
 */
import { CURVES, KEY, PANEL, STOCK_FX, FX_CHANNELS, AUX_POSITIONS, MIC_POSITIONS } from "./input.js";
import { createNowTags } from "./now-tags.js";
import { PAD_MODE_KEYS } from "./engine.js";
import { h } from "../js/dom.js";

/* Sound Color FX buttons as the panel labels them, in colorfx.c's bank order,
 * with their keys (colorfx.c BANK_KEY; it looks at channel 1's). */
const COLOR_BUTTONS = [["D.ECHO", KEY.COLOR_ECHO], ["PITCH", KEY.COLOR_PITCH], ["NOISE", KEY.COLOR_NOISE], ["FILTER", KEY.COLOR_FILTER]];
/* The platter turns one revolution per 1.8 s (manual p.13). */
const JOG_REVOLUTION_MS = 1800;
/* CUE stays lit this long after the cue point while playing. */
const CUE_LIT_MS = 50;
/* The second page's name on each pad mode button (manual p.14-16). */
const PAD_PAGES = { "hot-cue": "HOT CUE", "beat-loop": "BEAT LOOP", "slip-loop": "SLIP LOOP", "beat-jump": "BEAT JUMP" };

/* A control that also has a long press: the engine times it, so its release is sent too. */
const longPress = (action) => ({ down: action, up: "release", upValue: action });

/* One deck (manual p.11). Loop, search and cue-memory buttons sit in a row
 * above the jog; SHIFT at the jog's lower left; CUE and PLAY at the bottom left
 * beside the pad modes and pads; VINYL, SYNC, MASTER, TEMPO RANGE, MASTER TEMPO
 * and the tempo slider in a column on the right. */
function deck(c, channel) {
  const d = channel - 1;
  const btn = (label, extra) => c.button({ label, ...extra });
  const group = (caption, ...rows) => h("div", { class: `xdj-group xdj-group-${caption.toLowerCase()}` }, h("span", { class: "hw-caption", text: caption }), rows);
  const pair = (...buttons) => h("div", { class: "xdj-pair" }, buttons);
  return h("section", { class: `xdj-deck xdj-deck-${channel}`, "aria-label": `Deck ${channel}` },
    h("div", { class: "xdj-deck-top" },
      group("LOOP",
        pair(btn("IN", { title: "LOOP IN / 4BEAT (hold 1 s: a 4-beat loop)", ...longPress("loop-in"), deck: d, class: "is-small", control: `loop-in-${channel}` }),
          btn("OUT", { title: "LOOP OUT", down: "loop-out", deck: d, class: "is-small" })),
        btn("RELOOP/EXIT", { down: "reloop", deck: d, class: "is-small is-wide" }),
        pair(btn("◀", { aria: "Previous cue, or halve the loop", title: "CUE/LOOP CALL ◀, LOOP 1/2X: halves an active loop. Without a loop: previous stored cue. SHIFT + ◀: opens and closes the FX page", down: "call", value: -1, up: "release", upValue: "call-back", deck: d, class: "is-small", control: `call-left-${channel}` }),
          btn("▶", { aria: "Next cue, or double the loop", title: "CUE/LOOP CALL ▶, LOOP 2X: doubles an active loop. Without a loop: next stored cue. SHIFT + ▶: opens and closes the Groovebox if it is on. Hold on a song in the list: LISTEN", down: "call", value: 1, up: "release", upValue: "call", deck: d, class: "is-small", control: `call-right-${channel}` }))),
      group("SEARCH",
        pair(btn("|◀◀", { aria: "Start of the song, then the previous song", title: "TRACK SEARCH: start of the song, then the previous song", down: "track-search", value: -1, deck: d, class: "is-small" }),
          btn("▶▶|", { aria: "Next track", title: "TRACK SEARCH: next song", down: "track-search", value: 1, deck: d, class: "is-small" })),
        pair(btn("◀◀", { aria: "Search backward (hold)", title: "SEARCH: hold to scan back", down: "search", up: "search", value: -1, upValue: 0, deck: d, class: "is-small" }),
          btn("▶▶", { aria: "Search forward (hold)", title: "SEARCH: hold to scan forward", down: "search", up: "search", value: 1, upValue: 0, deck: d, class: "is-small" }))),
      group("CUE",
        btn("DELETE", { key: KEY.CUE_DELETE, channel, control: "delete", class: "is-small is-wide", title: "CUE/LOOP MEMORY DELETE (ExtendRR: SHIFT + DELETE = reverse)" }),
        btn("MEMORY", { key: KEY.CUE_MEMORY, channel, control: "memory", class: "is-small is-wide", title: "CUE/LOOP MEMORY (ExtendRR: SHIFT + MEMORY = slip)" }))),
    h("div", { class: "xdj-jog-area" }, c.jog({ channel, keys: { turn: KEY.JOG, touch: KEY.JOG_TOUCH } })),
    btn("SHIFT", { key: KEY.SHIFT, channel, control: `shift shift-${channel}`, class: "is-shift xdj-shift", title: "SHIFT (keyboard: hold Shift)" }),
    h("div", { class: "xdj-deck-right" },
      btn("VINYL", { key: KEY.VINYL, channel, control: `vinyl-${channel}`, class: "is-small" }),
      btn("SYNC", { title: "SYNC / INST.DOUBLES (hold 1 s: loads the song of the other deck at the same position). ExtendRR: SHIFT + SYNC = Automix or Radio on, then its window. Hold: off", ...longPress("sync"), value: "held", deck: d, class: "is-small", control: `sync-${channel}` }),
      btn("MASTER", { down: "master", deck: d, class: "is-small", control: `master-${channel}` }),
      btn("TEMPO RANGE", { title: "TEMPO ±6/±10/±16/WIDE", down: "tempo-range", deck: d, class: "is-small" }),
      btn("MASTER TEMPO", { title: "MASTER TEMPO. With Tempo glide on, SHIFT + MASTER TEMPO: to the original BPM of the song. Again: back", down: "master-tempo", deck: d, class: "is-small", control: `mt-${channel}` }),
      c.fader({ label: "TEMPO", title: `Deck ${channel} TEMPO slider`, vertical: true, min: -1, max: 1, value: 0, action: "tempo", deck: d, control: `tempo-${channel}` })),
    h("div", { class: "xdj-deck-bottom" },
      h("div", { class: "xdj-transport" },
        btn("CUE", { title: `Deck ${channel} CUE`, down: "cue-down", up: "cue-up", deck: d, class: "is-round is-cue", control: `cue-${channel}` }),
        btn("▶/❚❚", { title: `Deck ${channel} PLAY/PAUSE. With Launch on bar on, SHIFT + PLAY: starts with the next bar of the other deck`, aria: `Deck ${channel} play or pause`, down: "play", deck: d, class: "is-round is-play", control: `play-${channel}` })),
      h("div", { class: "xdj-performance" },
        h("div", { class: "xdj-pad-modes" }, Object.entries(PAD_MODE_KEYS).map(([mode, key]) =>
          btn(PAD_PAGES[mode], { key, channel, class: "is-mode", title: `${PAD_PAGES[mode]} (press again: ${PAD_PAGES[mode]}2)`, control: mode === "beat-jump" ? `${mode} jump-${channel}` : `${mode} ${mode}-${channel}` }))),
        h("div", { class: "xdj-pads", "data-control": "pads" }, [0, 1, 2, 3].map((pad) =>
          btn(String(pad + 1), { key: KEY.PAD1 + pad, channel, class: "is-pad", aria: `Deck ${channel} pad ${pad + 1}`, control: `pad-${channel}-${pad + 1}` }))))));
}

/* Browse section (manual p.16): BROWSE, TAG LIST, INFO and MENU above the
 * screen and DECK1/2 at its top right; rekordbox, MIDI, USB 1, USB 2, USB STOP,
 * TIME MODE and QUANTIZE down its left; BACK and TAG TRACK over the rotary
 * selector, LOAD 1 and 2 below it, on its right. mixerToggle: Big screen's
 * disclosure for the mixer (not a player control; hidden in the full layout). */
function browseSection(c, screen, mixerToggle) {
  const btn = (label, key, extra = {}) => c.button({ label, key, control: label.toLowerCase().replace(/\s+/g, ""), ...extra });
  const source = (label, key, extra = {}) => btn(label, key, { class: "is-small is-source", control: `source ${label.toLowerCase().replace(/\s+/g, "")}`, ...extra });
  const knob = c.selector({ key: KEY.KNOB, push: { label: "PUSH", class: "hw-encoder-push", control: "knob", title: "Browse knob: PUSH" } });
  const section = h("section", { class: "xdj-browse", "aria-label": "Browse section" },
    h("div", { class: "xdj-browse-top" },
      btn("BROWSE", KEY.BROWSE, { title: "BROWSE (SEARCH)" }), btn("TAG LIST", KEY.TAG_LIST),
      btn("INFO", KEY.INFO), btn("MENU", KEY.MENU, { title: "MENU (UTILITY)" }),
      mixerToggle),
    c.button({ label: "DECK 1/2", ...longPress("deck-select"), value: "held", class: "is-small xdj-deck-select", title: "DECK 1/2: selects the deck for the screen controls (ExtendRR with Deck 3 on: the left side controls deck 1 or Deck 3. Hold: mixer for all three decks)", control: "deck-select" }),
    h("div", { class: "xdj-browse-left" },
      source("rekordbox", KEY.SOURCE_FIRST + 1, { title: "rekordbox (PRO DJ LINK)" }),
      source("MIDI", KEY.SOURCE_FIRST),
      source("USB 1", KEY.SOURCE_FIRST + 2),
      source("USB 2", KEY.SOURCE_LAST),
      btn("USB STOP", KEY.USB_STOP, { class: "is-small is-source", title: "USB STOP: hold for over 2 s before you remove a stick (the player has one for each USB port)" }),
      h("div", { class: "xdj-spring" }),
      c.button({ label: "TIME", aria: "TIME MODE", ...longPress("time-mode"), class: "is-mini", title: "TIME MODE / AUTO CUE: elapsed or remaining time, with SHIFT only for this deck. Hold 1 s for AUTO CUE", control: "time-mode" }),
      h("span", { class: "hw-caption", text: "TIME MODE / AUTO CUE" }),
      c.button({ label: "Q", aria: "QUANTIZE", down: "quantize", class: "is-mini is-quantize", title: "QUANTIZE (with SHIFT: only this deck)", control: "quantize" }),
      h("span", { class: "hw-caption", text: "QUANTIZE" }),
      h("div", { class: "sim-sticks", role: "group", "aria-label": "USB sticks (Studio buttons)" }, [0, 1].map((n) =>
        c.button({ label: `Remove USB ${n + 1}`, down: "stick", deck: n, class: "is-source is-hand", control: `stick-${n + 1}`, title: `Remove the stick from USB ${n + 1}, or insert it again (a Studio button, not on the player)` })))),
    h("div", { class: "xdj-screen" }, screen),
    h("div", { class: "xdj-browse-right" },
      h("div", { class: "xdj-pair" },
        btn("BACK", KEY.BACK, { class: "is-small" }),
        btn("TAG TRACK", KEY.TAG_TRACK, { class: "is-small", title: "TAG TRACK/REMOVE (no tag list in Studio). In the ExtendRR song list: tags the song. Hold: Up Next", control: "tagtrack" })),
      knob,
      h("div", { class: "xdj-group" }, h("span", { class: "hw-caption", text: "LOAD" }),
        h("div", { class: "xdj-pair" }, btn("1", KEY.LOAD, { channel: 1, control: "load", aria: "LOAD 1", class: "is-small" }),
          btn("2", KEY.LOAD, { channel: 2, control: "load", aria: "LOAD 2", class: "is-small" })))));
  section.encoder = knob;
  return section;
}

/* Mixer and effects (manual p.23-24), with the front panel's mic and
 * headphones under them. What only changes sound (TRIM, COLOR, levels,
 * headphones, meters) is drawn but not simulated, so it is dimmed. */
function mixer(c) {
  const meter = () => h("span", { class: "hw-meter is-visual", title: "Level meter · Visual only: not simulated", "aria-hidden": "true" });
  const strip = (n) => h("div", { class: `xdj-channel xdj-ch${n}`, "aria-label": `Channel ${n}` },
    c.knob({ label: "TRIM", class: "is-small", action: `trim-${n}`, control: `trim-${n}`, title: `Channel ${n} TRIM (used by Trim helper of ExtendRR. Studio plays no sound)` }), c.knob({ label: "HI", class: "is-small", action: `eq-high-${n}`, control: `eq-high-${n}`, title: `Channel ${n} EQ HI (VJ View follows it; Studio plays no sound)` }),
    c.knob({ label: "MID", class: "is-small", action: `eq-mid-${n}`, control: `eq-mid-${n}`, title: `Channel ${n} EQ MID (VJ View follows it; Studio plays no sound)` }), c.knob({ label: "LOW", class: "is-small", action: `eq-low-${n}`, control: `eq-low-${n}`, title: `Channel ${n} EQ LOW (VJ View follows it; Studio plays no sound)` }),
    c.knob({ label: "COLOR", class: "is-color", control: "color-knob" }));
  const fader = (n) => h("div", { class: `xdj-fader xdj-f${n}` }, c.fader({ label: `CH ${n}`, title: `Channel ${n} fader (used by the red line in CDJ View, VJ View and the set list${n === 1 ? ". Volume of Deck 3 while the left side controls Deck 3" : ""})`, vertical: true, max: 1023, value: 1023, action: `fader-${n}`, control: `fader-${n}` }), meter());
  const small = (label, extra = {}) => c.knob({ label, class: "is-small", ...extra });
  return h("section", { class: "xdj-mixer", id: "xdj-mixer", "aria-label": "Mixer and effects" },
    h("div", { class: "xdj-mixer-left" },
      c.switch({ label: "AUX", options: AUX_POSITIONS, value: 0, action: "aux-select", control: "aux-select" }),
      c.knob({ label: "AUX TRIM", key: KEY.AUX_LEVEL, control: "aux-knob", title: "AUX TRIM (ExtendRR: Color FX PARAMETER with AUX on OFF; SHIFT + AUX TRIM: vinyl brake)" }),
      h("span", { class: "hw-caption", text: "SOUND COLOR FX" }),
      h("div", { class: "xdj-color-fx", "data-control": "color-fx" }, COLOR_BUTTONS.map(([label, key], index) =>
        c.button({ label, key, channel: 1, class: "is-small is-color-fx", control: `color-fx color-fx-${index}`, title: `SOUND COLOR FX ${label} (ExtendRR: hold 1 s for bank ${index + 1})` })))),
    strip(1), strip(2), fader(1), fader(2),
    h("div", { class: "xdj-crossfader" }, c.fader({ label: "", title: "Crossfader (used by CDJ View, VJ View and the set list). With Volume of 3/4 on CROSSFADER LEFT or RIGHT and the CURVE switch on THRU: volume of Deck 3", max: 1023, value: 512, action: "crossfader", control: "crossfader" })),
    h("div", { class: "xdj-mixer-right" },
      h("span", { class: "hw-caption", text: "BEAT FX" }),
      h("div", { class: "xdj-pair" },
        c.button({ label: "◀ AUTO", key: KEY.BEAT_LEFT, aria: "BEAT left", title: "BEAT ◀ (with SHIFT: AUTO BPM)", control: "beat-left", class: "is-small" }),
        c.button({ label: "TAP ▶", key: KEY.BEAT_RIGHT, aria: "BEAT right", title: "BEAT ▶ (with SHIFT: tap the BPM)", control: "beat-right", class: "is-small" })),
      c.switch({ label: "EFFECT", options: STOCK_FX.map(([name]) => name), value: 0, action: "fx-switch", control: "fx-switch" }),
      c.switch({ label: "CH SELECT", options: FX_CHANNELS.map(([name]) => name), value: 2, action: "fx-channel", control: "fx-channel", title: "Beat FX channel (ExtendRR: with SHIFT, 1 = MIC and 2 = AUX)" }),
      c.knob({ label: "LEVEL/DEPTH", key: KEY.LEVEL_DEPTH, control: "level-depth", title: "LEVEL/DEPTH (ExtendRR: SHIFT + LEVEL/DEPTH = free Beat FX time)" }),
      c.button({ label: "ON/OFF", down: "fx-on", class: "is-round is-fx", control: "fx-on", title: "Beat FX ON/OFF" }),
      c.button({ label: "REC", down: "record", class: "is-small", control: "record", title: "Record: press to start, press again to stop (ExtendRR: recording time in CDJ View, and the set list). Studio records no sound" }),
      c.knob({ label: "MASTER LEVEL", class: "is-small" })),
    h("div", { class: "xdj-front", "aria-label": "Front panel" },
      h("div", { class: "xdj-front-group", "data-control": "mic" }, h("span", { class: "hw-caption", text: "MIC" }),
        c.switch({ label: "", options: MIC_POSITIONS, value: 0, action: "mic-switch", control: "mic-switch", title: "MIC: OFF, ON or TALK OVER (ExtendRR: OFF makes HI and LOW the FX EQ)" }),
        small("LEVEL"), small("HI", { action: "mic-high", control: "mic-high", title: "MIC EQ HI (ExtendRR, while MIC is OFF: highs of Deck 3, or the FX EQ)" }),
        small("LOW", { action: "mic-low", control: "mic-low", title: "MIC EQ LOW (ExtendRR, while MIC is OFF: bass of Deck 3, or the FX EQ)" })),
      h("div", { class: "xdj-front-group" }, h("span", { class: "hw-caption", text: "PHONES" }),
        [1, 2].map((ch) => c.button({ label: `CUE ${ch}`, down: `phones-${ch}`, class: "is-small", control: `phones-${ch}`, title: `HEADPHONES CUE ${ch}: channel ${ch} in the headphones (shown in the mixer of Deck 3. Studio plays no sound)` })),
        small("MIXING", { action: "phones-mixing", control: "phones-mixing", title: "HEADPHONES MIXING: CUE or MASTER (Studio plays no sound)" }), small("LEVEL", { action: "phones-level", control: "phones-level", title: "HEADPHONES LEVEL (Studio plays no sound)" })),
      h("div", { class: "xdj-front-group" }, c.switch({ label: "X-FADER CURVE", options: CURVES, value: PANEL["crossfader-curve"], action: "crossfader-curve", control: "crossfader-curve", title: "CROSS FADER CURVE. THRU: the crossfader has no effect on decks 1 and 2. With Volume of 3/4 on CROSSFADER LEFT or RIGHT it is then the volume of Deck 3" }))));
}

/** Build the panel around `screen` (the canvas). update(snapshot, panelChanges) lights the buttons. */
export function createController(controls, screen) {
  const mixerToggle = h("button", { type: "button", class: "xdj-mixer-toggle", text: "MIXER", "aria-expanded": "false", "aria-controls": "xdj-mixer",
    title: "Show the mixer and Beat FX controls", onclick: () => {
      const open = element.classList.toggle("is-mixer-open");
      mixerToggle.setAttribute("aria-expanded", String(open));
    } });
  const browse = browseSection(controls, screen, mixerToggle);
  const element = h("div", { class: "xdj" },
    deck(controls, 1), h("div", { class: "xdj-centre" }, browse, mixer(controls)), deck(controls, 2));
  /* The panel never changes after this, so each selector is looked up once. */
  const found = new Map();
  const nodes = (selector) => {
    if (!found.has(selector)) found.set(selector, [...element.querySelectorAll(selector)]);
    return found.get(selector);
  };
  /* A dim light is seen brighter than its number says. "" = white, or none of its own */
  const lightColour = (rgb) => {
    if (!rgb || rgb === 0xffffff) return "";
    const parts = [rgb >> 16, rgb >> 8 & 255, rgb & 255], dim = Math.max(...parts) < 128;
    return `rgb(${parts.map((v) => (dim ? Math.round(255 * (v / 255) ** 0.45) : v)).join(" ")})`;
  };
  const lit = (selector, on) => { for (const node of nodes(selector)) node.classList.toggle("is-lit", Boolean(on)); };
  const place = (control, value) => { for (const node of nodes(`[data-control="${control}"]`)) if (node.place) node.place(value); else node.value = String(value); };
  const jogs = nodes(".hw-jog"), tags = createNowTags(element);
  let placed = null;
  return {
    element,
    encoder: browse.encoder,
    place,                             /* turn or move one drawn control: (control, value) */
    /** Turn each jog's platter with its deck. */
    spin(decks) {
      decks.forEach((deck, index) => jogs[index]?.style.setProperty("--jog-angle", `${(deck.positionMs / JOG_REVOLUTION_MS * 360) % 360}deg`));
    },
    /** panelChanges: the engine's count of fresh boots; then switches and knobs move to where it has them. */
    update(state, panelChanges) {
      if (placed !== panelChanges) {
        placed = panelChanges;
        for (const name of ["fx-switch", "fx-channel", "aux-select", "mic-switch", "mic-high", "mic-low", "fader-1", "fader-2", "crossfader", "trim-1", "trim-2", "eq-high-1", "eq-mid-1", "eq-low-1", "eq-high-2", "eq-mid-2", "eq-low-2",
          "phones-mixing", "phones-level", "crossfader-curve"]) place(name, state.panel[name]);
        place("level-depth", state.panel.level);
        place("aux-knob", state.panel.aux);
        for (const ch of [1, 2]) for (const node of nodes(`[data-control="tempo-${ch}"]`)) node.value = "0";
      }
      state.decks.forEach((deck, index) => {
        const ch = index + 1;
        const lights = state.lights.decks[index];
        lit(`[data-control~="play-${ch}"]`, deck.playing);
        lit(`[data-control~="cue-${ch}"]`, deck.loaded && (!deck.playing || deck.elapsedMs < deck.cueMs + CUE_LIT_MS));
        lit(`[data-control~="sync-${ch}"]`, deck.sync);
        lit(`[data-control~="master-${ch}"]`, state.masterDeck === index);
        lit(`[data-control~="mt-${ch}"]`, deck.masterTempo);
        lit(`[data-control~="vinyl-${ch}"]`, deck.vinyl);
        for (const mode of Object.keys(PAD_MODE_KEYS)) {
          lit(`.xdj-deck-${ch} [data-control~="${mode}"]`, lights.modes[mode]);
          const page = deck.padMode !== mode ? 1 : mode === "beat-jump" ? deck.jumpPage : deck.padPage;
          const text = page > 1 ? `${PAD_PAGES[mode]}${page}` : PAD_PAGES[mode];
          for (const label of nodes(`.xdj-deck-${ch} [data-control~="${mode}"] .hw-label`)) if (label.textContent !== text) label.textContent = text;
        }
        lights.pads.forEach((on, pad) => {
          const name = lightColour(lights.padColours[pad]);
          lit(`[data-control~="pad-${ch}-${pad + 1}"]`, on);
          for (const node of nodes(`[data-control~="pad-${ch}-${pad + 1}"]`)) if (node.dataset.colour !== name) { node.dataset.colour = name; node.style.setProperty("--pad", name || "#fff"); }
        });
        lit(`[data-control~="shift-${ch}"]`, state.shift[ch]);
      });
      state.sticks.forEach((there, n) => {
        const text = there ? `Remove USB ${n + 1}` : `Insert USB ${n + 1}`;
        for (const label of nodes(`[data-control="stick-${n + 1}"] .hw-label`)) if (label.textContent !== text) label.textContent = text;
        for (const node of nodes(`[data-control="stick-${n + 1}"]`)) node.classList.toggle("is-out", !there);
      });
      lit('[data-control="quantize"]', state.quantize);
      lit('[data-control="fx-on"]', state.fx.on);
      lit('[data-control="record"]', state.panel.record);
      for (const ch of [1, 2]) lit(`[data-control="phones-${ch}"]`, state.panel[`phones-${ch}`]);
      tags(state);
      state.lights.colorFx.forEach((on, index) => lit(`[data-control~="color-fx-${index}"]`, on));
      for (const [button, on] of Object.entries(state.lights.pages)) lit(`.xdj-browse [data-control~="${button}"]`, on);
    },
  };
}
