/* The Hints panel: what you can do right now, what the highlighted MODS menu
 * row does, and "Show me" demos that press the real controls on the panel
 * (the same key events a hand would send), so the gesture can be watched.
 * To add a gesture, add an entry to GESTURES (see the comment there). A module
 * Studio has no entry for is listed with ExtendRR' own text.
 * Copyright (C) 2026 Nic Pittman.
 * GPL-3.0-or-later.
 */
import { h } from "../js/dom.js";
import { KEY, OP, PANEL } from "./input.js";
import { HOLD_MS, SAMPLE_NOTE } from "./engine.js";
import { otherModules, unknownRowHelp } from "./module-notes.js";
import { DECK3_GESTURES } from "./deck3-hints.js";
import { GROOVE_GESTURES } from "./groove-hints.js";
import { KEEP_GESTURES } from "./keep-hints.js";
import { deck3Now, grooveNow } from "./now-tags.js";

/* What a MODS menu row (source/src/mods/menu/settings.c) does, in a sentence. A row that is not here still
 * shows, with ExtendRR' own text for its module if there is one. */
export const ROW_HELP = {
  "Main screen": "CDJ VIEW and VJ VIEW fill the screen. STOCK is the stock PLAY screen. SHIFT + BACK closes the open screen. Again: STOCK.",
  Layout: "The layout of CDJ View: one deck above the other, side by side, one deck, or top to bottom. In VJ View this row selects the picture.",
  Beatmatching: "Practise matching two songs by ear, from 1 (easy) to 5. SYNC is off during practice. SHIFT + BACK ends it.",
  "Waveform colour": "3-BAND colours the waveform: blue lows, amber mids, white highs. BASS highlights the kick and the bass. LOUDNESS is one colour, brighter where the song is louder. STOCK is the stock waveform, which Studio draws in plain blue. REKORDBOX is the colour set in rekordbox for the stick, or 3-BAND if it has none, as in Studio. CDJ View uses the same setting.",
  "Beat FX": "What ECHO, REVERB and FLANGER on the Beat FX switch play. STOCK: as printed. BANK 2: DELAY, SPIRAL, TRANS. BANK 3: ROLL, PITCH, FILTER. BANK 4: REV ROLL, CRUSH, TRANS GATE. MY BANK: your own three, in the rows under Effects.",
  "Beat FX now": "One of the eight stock effects at once, until you move the Beat FX switch.",
  "Color FX": "What the four COLOR FX buttons play. STOCK and BANK 1: as printed. BANK 2: FILTER ECHO, PITCH+, NOISE+, GATE COMP. BANK 3: SPACE, CRUSH, SWEEP, JET. BANK 4: TREMOLO, ZIP, CLASSIC SWEEP, VOWEL. MY BANK: your own four. Holding a COLOR FX button for 1 s also selects a bank.",
  "Song list": "STOCK keeps the stock list. ExtendRR makes BROWSE open the ExtendRR song list.",
  "All screens": "ExtendRR: the screens, song list and menu of ExtendRR. STOCK: the stock screens. The other features still work. SHIFT + MENU opens the ExtendRR menu from there.",
  "Screen buttons": "MENU, BROWSE, TAG LIST and INFO. ExtendRR: alone they open the ExtendRR screens, with SHIFT the stock screens. STOCK: alone stock, with SHIFT ExtendRR.",
  "All mods": "OFF: the player is stock at once. ON: all your settings return.",
  "Replace Beat FX": "Adds Backspin or Reverse roll as an extra effect.",
  Playhead: "Moves both playheads to the centre or the left of the waveform.",
  "Key names": "Shows keys as exported, Camelot, Classic or Open Key.",
  "Extra decks": "MIX: a third and fourth song, first in your headphones, then in the room with the fader. HEADPHONES: only you hear them. SHIFT + LOAD in the ExtendRR song list loads a song on Deck 3, and switches the extra decks on if they are off.",
  "VINYL changes": "THIS SIDE: VINYL swaps deck 1 and 3, or deck 2 and 4. BOTH SIDES: one press swaps both.",
  Groovebox: "Drums and chords over your song, in its tempo and key. Choose ON, then hold SLIP LOOP for half a second.",
  "Groovebox synth": "The sound of the chord pads of the Groovebox. AUTO: the sound of the kit. PAD: plays while you hold the pad. SUB: bass. ACID: a bass line. Also in the field SYNTH of the Groovebox.",
  "Keep songs": "Copies the song of each deck into memory, so it can continue if the stick is removed. Choose ON, wait a few seconds, then press Remove USB 1 on the player in Studio.",
  "Slip probe": "A research tool that acts on the decks. Do not use it.",
  "Save log": "On the player: saves a copy of the log on the ExtendRR stick. In Studio: use Save log under the log.",
  Info: `Version, running modules, CPU, load and free RAM of the player. ${SAMPLE_NOTE} For the timings of Studio, see Tools > Performance.`,
  Screenshot: "Saves a picture of the screen on the stick, in ExtendRR_LOG/screenshots. In Studio your browser downloads it.",
};

const wait = (ms) => new Promise((resolve) => setTimeout(resolve, ms));

/* Demo pacing, in real ms: long enough to watch, past each hold threshold. */
const PRESS_MS = 350;            /* a lit press (ui.press) */
const TAP_MS = 180;              /* a tap's DOWN to UP */
const TAP_GAP_MS = 120;          /* after a tap */
const PAST_HOLD_MS = 150;        /* a hold demo holds this much past its threshold */
const SHIFT_1 = '.xdj-deck-1 [data-control~="shift"]';
const BEAT_ARROWS = '[data-control="beat-left"], [data-control="beat-right"]';

const INFO_HOLD_MS = 500;        /* menu.c INFO_HOLD_MS */
const STOCK_LEFT_MS = 300;       /* a stock screen that was left: keyrule.c waits LEFT_MS before its keys are ours again */

/** MENU, or INFO held where MENU is the player's own key (screen_keys = stock, all mods off). Also the toolbar's "Open menu". */
export async function openMenu(ui) {
  const { engine } = ui.api, at = engine.snapshot();
  if (at.menu.open) return;
  if (at.screenKeys === "extendrr" && (engine.menu.stockScreen() !== "play" || engine.menu.stockMenu())) {      /* a stock screen opened with SHIFT: SHIFT + BACK leaves it first */
    await withShift(ui, '[data-control="back"]', () => ui.tap('[data-control="back"]', KEY.BACK, 0));
    await wait(STOCK_LEFT_MS);
  }
  const alone = engine.menu.menuKeyOurs(), key = alone ? KEY.MENU : KEY.INFO, control = `[data-control="${alone ? "menu" : "info"}"]`;
  ui.light(control, true);
  ui.key(key, 0, OP.DOWN);
  await wait(alone ? TAP_MS : INFO_HOLD_MS + PAST_HOLD_MS);
  ui.key(key, 0, OP.UP);
  ui.light(control, false);
}

/* Hold SHIFT on deck 1 while run() works another control. */
async function withShift(ui, selector, run) {
  ui.light(`${SHIFT_1}, ${selector}`, true);
  ui.key(KEY.SHIFT, 1, OP.DOWN);
  await wait(TAP_MS);
  await run();
  ui.key(KEY.SHIFT, 1, OP.UP);
  ui.light(`${SHIFT_1}, ${selector}`, false);
}
async function sweep(ui, id, from, to, step) {
  for (let value = from; value <= to; value += step) { ui.key(id, 0, OP.ABSOLUTE, value); await wait(60); }
}

/* Gestures: what ExtendRR adds on top of the stock controls. Optional help: a
 * module without one is listed under them with ExtendRR' own text.
 *   title, how   the list entry (plain, short, no em dashes); how may be a function of ours: MENU, BROWSE, TAG LIST and INFO
 *                alone are ours (the key rule, screen_keys), not with SHIFT
 *   module       the ExtendRR.txt module name; the entry greys out while it is off
 *   run(ui)      optional "Show me": press controls with ui.press / ui.tap /
 *                ui.key / ui.player, lighting them with ui.light
 *   wakes        true: the gesture itself switches the module on, so it is never greyed out
 *   off          what to say while the module is off, when the menu switches it on
 *   lesson       optional lesson id (js/lessons.js) for a "Lesson" link */
export const GESTURES = [
  {
    title: "Open the menu", module: "menu",
    how: (ours) => (ours ? "Press MENU. SHIFT + MENU opens the stock menu." : "Hold SHIFT and press MENU, or hold INFO for half a second. MENU alone opens the stock menu."),
    run: openMenu,
  },
  {
    title: "Choose one of 8 Beat FX", how: "Press SHIFT + a COLOR FX button, or hold both BEAT ◀ ▶ for a moment. The FX page opens, with one of the 8 effects on each pad. Tap a pad: only this effect. Tap it again: off. Hold one pad and tap another: both effects. The same buttons close the page.", module: "fx_page",
    run: async (ui) => {
      const bothBeats = async () => {
        ui.light(BEAT_ARROWS, true);
        ui.key(KEY.BEAT_LEFT, 0, OP.DOWN); ui.key(KEY.BEAT_RIGHT, 0, OP.DOWN);
        await wait(HOLD_MS.beatChord + PAST_HOLD_MS);
        ui.key(KEY.BEAT_LEFT, 0, OP.UP); ui.key(KEY.BEAT_RIGHT, 0, OP.UP);
        ui.light(BEAT_ARROWS, false);
      };
      await bothBeats();
      await wait(600);
      ui.light(".hw-encoder", true); ui.key(KEY.KNOB, 0, OP.TURN, 1); await wait(160); ui.light(".hw-encoder", false);
      await wait(600);
      await ui.tap('[data-control="knob"]', KEY.KNOB, 0);
      await wait(1200);
      await bothBeats();
    },
  },
  {
    title: "Free Beat FX time", how: "Hold SHIFT and turn LEVEL/DEPTH: the screen shows the time in ms.", module: "fxtime",
    run: (ui) => withShift(ui, '[data-control="level-depth"]', () => sweep(ui, KEY.LEVEL_DEPTH, 512, 700, 24)),
  },
  {
    title: "Switch Color FX bank", how: "Hold a SOUND COLOR FX button for one second: D.ECHO = bank 1 … FILTER = bank 4.", module: "colorfx",
    run: async (ui) => {
      ui.light('[data-control~="color-fx-1"]', true);
      ui.key(KEY.COLOR_PITCH, 1, OP.DOWN);
      await wait(HOLD_MS.colorBank + PAST_HOLD_MS);
      ui.key(KEY.COLOR_PITCH, 1, OP.UP);
      ui.light('[data-control~="color-fx-1"]', false);
    },
  },
  {
    title: "Color FX PARAMETER knob", how: "With the AUX switch on OFF, AUX TRIM changes the character of the active Color FX. Studio plays no sound, so it only writes a log line.", module: "parameter",
  },
  {
    title: "EQ for the effects", how: "With the MIC switch on OFF, the MIC knobs HI and LOW set the EQ of the effects. Studio plays no sound, so it only writes a log line.", module: "fxeq",
  },
  {
    title: "Beat FX on MIC or AUX", how: "Hold SHIFT and move CH SELECT: left is MIC, middle is AUX. The effect panel shows the channel.", module: "mixer",
    run: (ui) => withShift(ui, '[data-control="fx-channel"]', async () => { ui.player("fx-channel", 0, 0); await wait(PRESS_MS); }),
  },
  {
    title: "Slip and reverse", how: "SHIFT + MEMORY switches SLIP on, and the playhead turns yellow. With SLIP on, hold SHIFT + DELETE to play backwards.", module: "slip",
    run: async (ui) => {
      if (!ui.api.engine.decks[0].slip) await withShift(ui, '.xdj-deck-1 [data-control~="memory"]', () => ui.tap('.xdj-deck-1 [data-control~="memory"]', KEY.CUE_MEMORY, 1));
      await wait(400);
      await withShift(ui, '.xdj-deck-1 [data-control~="delete"]', async () => {
        ui.key(KEY.CUE_DELETE, 1, OP.DOWN); await wait(1200); ui.key(KEY.CUE_DELETE, 1, OP.UP);
      });
    },
  },
  {
    title: "Vinyl brake and start", how: "Hold SHIFT and turn AUX TRIM, then press PLAY. Fully left: instant. Most brake times in Studio are estimates.", module: "slip",
    run: async (ui) => {
      await withShift(ui, '[data-control="aux-knob"]', () => sweep(ui, KEY.AUX_LEVEL, 512, 896, 48));
      ui.player("play", 0);
    },
  },
  {
    title: "Beat Jump pages 3 and 4", how: "Press BEAT JUMP three times for page 3 (±16, ±32 beats), four for page 4, then a pad.", module: "jump",
    run: async (ui) => {
      for (let i = 0; i < 3; i += 1) { await ui.tap('.xdj-deck-1 [data-control~="beat-jump"]', KEY.BEAT_JUMP, 1); await wait(250); }
      await ui.tap('[data-control~="pad-1-2"]', KEY.PAD1 + 1, 1);
    },
  },
  {
    title: "Stems page", how: "Hold BEAT LOOP for half a second, then switch voice, melody and drums with pads 1 to 3. Hold a pad and turn the knob: its level. Pad 4: full song. Studio plays no sound.", module: "stems",
    run: async (ui) => {
      const button = '.xdj-deck-1 [data-control~="beat-loop"]';
      ui.light(button, true);
      ui.key(KEY.BEAT_LOOP, 1, OP.DOWN); await wait(700); ui.key(KEY.BEAT_LOOP, 1, OP.UP);
      ui.light(button, false);
      await wait(400);
      await ui.tap('[data-control~="pad-1-1"]', KEY.PAD1, 1);
    },
  },
  {
    title: "ExtendRR song list", how: "Set Menu > Browse and songs > Song list to ExtendRR. Then BROWSE opens the list, PUSH opens a folder, and LOAD 1 or 2 loads the song on a paused deck.", module: "browse",
    lesson: "browser",
  },
  {
    title: "Player CPU and memory (Info)", how: `Menu > Setup and help > Info shows the version, running modules, CPU, load and RAM. ${SAMPLE_NOTE}`, module: "menu",
    run: async (ui) => {
      await openMenu(ui);
      const at = () => ui.api.engine.snapshot().menu;
      for (let i = 0; i < 8 && at().page !== "main"; i += 1) await ui.tap('[data-control="back"]', KEY.BACK, 0);      /* it opens where it was left */
      for (const label of ["Setup and help", "Info"]) {
        for (let i = 0; i < 80 && at().label !== label; i += 1) {      /* down to the last row, then up */
          ui.light(".hw-encoder", true); ui.key(KEY.KNOB, 0, OP.TURN, i < 40 ? 1 : -1); await wait(80); ui.light(".hw-encoder", false);
        }
        if (at().label !== label) return;
        await ui.tap('[data-control="knob"]', KEY.KNOB, 0);
      }
    },
  },
  ...DECK3_GESTURES,
  ...GROOVE_GESTURES,
  ...KEEP_GESTURES,
  { title: "Screenshot", how: "SHIFT + REC, or Menu > Advanced > Screenshot. The player saves a PNG on the stick, in ExtendRR_LOG/screenshots. In Studio your browser downloads it.", module: "browse" },
];

/* Which keys open what is ours. ours: they do it alone (the key rule); list: our song list is there; listOurs: BROWSE opens it;
 * tags: TAG LIST is the tagged songs, held Up Next (tag_list = extendrr), else it is Up Next; tagStock: that screen is on STOCK. */
export const keysNow = (ours, list, listOurs, tags, tagStock) => {
  if (!list) return ours ? "MENU opens the menu, SHIFT + MENU the stock menu." : "SHIFT + MENU opens the menu, MENU alone the stock menu.";
  const what = tags ? "your tagged songs" : "Up Next", held = tags ? " Hold TAG LIST: Up Next." : "";
  if (!ours) return `SHIFT + MENU opens the menu and SHIFT + TAG LIST ${what}. Without SHIFT they open the stock screens.`;
  if (tagStock) return `MENU opens the menu${listOurs ? " and BROWSE the ExtendRR song list" : ""}. With SHIFT they open the stock screens. SHIFT + TAG LIST opens Up Next.`;
  return `MENU opens the menu${listOurs ? ", BROWSE the ExtendRR song list" : ""} and TAG LIST ${what}.${held} With SHIFT they open the stock screens.`;
};

/* What the rotary selector does, by what the menu's row Main screen says. */
const SELECTOR = {
  STOCK: "On this screen, TURN zooms both waveforms. Hold PUSH for one second to switch between ZOOM and GRID ADJUST (not simulated).",
  "CDJ VIEW": "In CDJ View, TURN zooms the waveforms and PUSH opens the settings, on Layout. SHIFT + BACK opens the stock screen.",
  "VJ VIEW": "In VJ View, TURN shows the next picture and PUSH opens the settings. SHIFT + BACK opens the stock screen.",
};

const LEGEND = [
  ["Blue, amber and white waveform", "The 3-band waveform from ExtendRR (wave), in CDJ-3000 colours: blue lows outside, amber mids, white highs in the centre. Studio draws the stock waveform in plain blue. The player has more colour settings."],
  ["Red and white ticks", "The stock beat grid: red marks each bar."],
  ["Orange number by “Bars”", "Stock (manual p.17, “Beat count down”): bars and beats from the play position to the nearest stored cue. It shows --.- in white when there is no cue ahead."],
  ["Panel on the right", "The stock Beat FX panel. With ExtendRR it can name all eight effects."],
  ["ZOOM and GRID under it", "Stock (manual p.18): what TURN does here. The bright word shows the mode. Hold PUSH for 1 s to change it."],
  ["Box over the waveform", "Drawn by ExtendRR over the stock screen: menu, song list, power-on picture or a short message. menu_alpha sets the transparency."],
];

/* What nobody can know without measuring a player. */
const ESTIMATES = [
  "Brake and spin-up times, apart from instant, about 0.33 s and about 5.5 s.",
  "The shortest and longest Beat FX times, and the steps of the Reverb setting.",
  "How long a button is held before the player sends HOLD (330 ms is known for MENU only).",
  "The positions of switches and settings when the player starts.",
  "Search speed, jog bend, the on-air mark and the end-of-track flash speed.",
  "The Beat FX BPM: Studio uses the tempo of the deck on that channel.",
  "The panel is drawn more compact than the player. On the player, SEARCH is in the left column above SHIFT and MASTER LEVEL is at the top right of the mixer.",
  "Track numbers, the CPU, load and RAM values in Info, and the song library are examples.",
];

/* Lesson links: ids from js/lessons.js PROGRAMS (a test checks them). */
export const LESSONS = [["mods", "Open the menu"], ["beat-fx", "Beat FX"], ["color-fx", "Color FX banks"], ["waveform", "Waveform and playhead"],
  ["keys", "Key notation"], ["browser", "ExtendRR song list"], ["mixer", "Mixer"], ["jump", "Beat Jump pages"], ["slip", "Slip and reverse"]];

export class HintsPanel {
  constructor(api) {
    this.api = api;
    this.busy = false;
    this.now = h("div", { class: "hint-now", "aria-live": "polite" });
    this.list = h("ol", { class: "hint-list" });
    this.others = h("div", { class: "hint-others" });
    this.lessonSlot = h("div", { class: "hint-lesson" });
    this.element = h("aside", { class: "sim-hints", "aria-label": "Hints" },
      this.lessonSlot,
      this.now,
      h("h3", { text: "ExtendRR features" }), this.list, this.others,
      h("details", { class: "hint-more" }, h("summary", { text: "What's on the screen?" }),
        h("dl", {}, LEGEND.flatMap(([term, text]) => [h("dt", { text: term }), h("dd", { text })]))),
      h("details", { class: "hint-more" }, h("summary", { text: "What is estimated in Studio?" }),
        h("ul", {}, ESTIMATES.map((text) => h("li", { text })))),
      h("details", { class: "hint-more" }, h("summary", { text: "Guided lessons" }),
        h("ul", {}, LESSONS.map(([id, title]) => h("li", {}, h("a", { href: `#emulate/${id}`, text: title }))))));
    this.stateKey = "";
  }

  /* Helpers the demos use: press a control visibly while sending its events. */
  light(selector, on) { this.api.root.querySelectorAll(selector).forEach((node) => node.classList.toggle("is-demo", on)); }
  key(id, channel, op, value = 0) { this.api.engine.key(id, channel, op, value); }
  player(action, deck, value) {
    this.api.engine.player(action, deck, value);
    if (action in PANEL) this.api.place?.(action, this.api.engine.panel[action]);      /* the drawn one moves too */
  }
  async press(selector, fn) { this.light(selector, true); fn(); await wait(PRESS_MS); this.light(selector, false); }
  async tap(selector, id, channel) {
    this.light(selector, true);
    this.key(id, channel, OP.DOWN);
    await wait(TAP_MS);
    this.key(id, channel, OP.UP);
    this.light(selector, false);
    await wait(TAP_GAP_MS);
  }

  async demo(gesture) {
    if (this.busy) return;
    this.busy = true;
    this.element.classList.add("is-busy");
    try { await gesture.run(this); } finally { this.busy = false; this.element.classList.remove("is-busy"); }
  }

  /** Refresh from a snapshot (a few times a second). Rebuilds only on change. */
  update(snapshot) {
    const { menu, modules, mode } = snapshot, ours = snapshot.screenKeys === "extendrr";
    const key = [mode, ours, snapshot.view, snapshot.settings.browserMods, menu.overlay, menu.page, menu.label, menu.value, menu.editing, snapshot.settings.colorFxOn, Object.values(modules).join(""), snapshot.notSimulated.join(), deck3Now(snapshot.deck3), grooveNow(snapshot.groove)].join("|");
    if (key === this.stateKey) return;
    this.stateKey = key;
    this.now.replaceChildren(...this.describe(snapshot));
    if (mode === "stock") {
      this.list.replaceChildren(h("li", { class: "is-off", text: "STOCK is active: the player without ExtendRR. Switch to MODS to try these features." }));
      this.others.replaceChildren();
      return;
    }
    this.list.replaceChildren(...GESTURES.filter((gesture) => gesture.module in modules).map((gesture) => {
      const on = (!gesture.module || modules[gesture.module] || gesture.wakes) && (gesture.module !== "colorfx" || snapshot.settings.colorFxOn);
      return h("li", { class: on ? "" : "is-off" },
        h("strong", { text: gesture.title }),
        h("span", { text: on ? (typeof gesture.how === "function" ? gesture.how(ours) : gesture.how) : gesture.off ?? `Off in this ExtendRR.txt (${gesture.module}). Turn it on in Configure.` }),
        on && gesture.run ? h("button", { type: "button", class: "hint-show", text: "Show me", onclick: () => this.demo(gesture) }) : null,
        on && gesture.lesson ? h("a", { class: "hint-show", href: `#emulate/${gesture.lesson}`, text: "Lesson" }) : null);
    }));
    const others = otherModules(modules, this.api.engine.menu.about, snapshot.notSimulated);
    this.others.replaceChildren(...(others.length ? [h("h3", { text: "Also running" }),
      h("ul", { class: "hint-list" }, others.map(({ name, text }) => h("li", {}, h("strong", { text: name }), h("span", { text }))))] : []));
  }

  describe({ menu, mode, modules, settings, screenKeys, view, deck3, groove }) {
    if (mode === "stock") return [h("p", { text: "This is the player without ExtendRR. Switch to MODS above to see what changes on the same decks." })];
    if (menu.overlay === "menu" && menu.page !== "info") {
      return [
        h("h3", { text: "You are in the menu" }),
        h("p", { text: menu.editing ? "TURN to choose a value, then PUSH to set it." : `TURN to move. PUSH changes the highlighted row. ${menu.page === "main" ? "BACK closes the menu." : "BACK: one level up."}` }),
        h("p", { class: "hint-row" }, h("strong", { text: `${menu.label}: ${menu.value || "›"}` }), ` ${ROW_HELP[menu.label] ?? unknownRowHelp(menu.label, this.api.engine.menu.about)}`),
      ];
    }
    if (menu.overlay === "menu") return [h("h3", { text: `Menu · ${menu.page}` }), h("p", { text: "BACK: one level up." })];
    if (menu.overlay === "browser") return [h("h3", { text: "You are in the ExtendRR song list" }), h("p", { text: "TURN: move. PUSH: open. BACK: one level up. LOAD 1 or LOAD 2 loads the selected song on a paused deck. Hold BROWSE to search, press MENU to sort, HOLD PUSH and TURN to jump by letters." })];
    return [h("h3", { text: "Try it" }),
      h("p", { text: "Use the panel like the player: click the buttons, drag the jog wheels and knobs, scroll over the selector." }),
      ...[["Deck 3", deck3Now(deck3)], ["Groovebox", grooveNow(groove)]].filter(([, text]) => text).map(([name, text]) => h("p", { class: "hint-row" }, h("strong", { text: name }), ` ${text}`)),
      h("p", { text: SELECTOR[view] ?? SELECTOR.STOCK }),
      ...(modules.menu ? [h("p", { text: keysNow(screenKeys === "extendrr", modules.browse && view, settings.browserMods, settings.tagList, !this.api.engine.menu.keyAlone(KEY.TAG_LIST)) })] : []),
      h("p", { class: "hint-tip" }, h("kbd", { text: "Shift" }), " on your keyboard holds SHIFT while you click. For other pairs, switch on ", h("strong", { text: "HOLD" }), ": a clicked button stays down until you click it again.")];
  }
}
