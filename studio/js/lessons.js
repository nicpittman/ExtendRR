/* Simulator lessons: step-by-step programs shown at the top of the Hints
 * panel. Each step names the controls to highlight (their data-control names,
 * see sim/controller.js) and, for practice steps, a done(snapshot) test that
 * advances it. Walkthroughs of hardware-only behaviour have no done() and use
 * the Next button. A lesson id must also be a feature id (js/features.js).
 * Copyright (C) 2026 Nic Pittman.
 * GPL-3.0-or-later.
 */
import { featureById } from "./features.js";
import { h } from "./dom.js";

const step = (text, controls, done, hint = "") => ({ text, controls, done, hint });
const menuOpen = (s) => s.overlay === "menu";
/* Steps read the simulator snapshot: menu state comes from the production
 * menu.c (row label, page, editing, choice), the rest from the deck models. */
/* MENU alone is ours, or with Screen buttons on STOCK (screen_keys) SHIFT + MENU: withShift is that step the other way round. */
const open = {
  ...step("Press MENU.", ["menu"], menuOpen, "Click MENU above the screen, or press M on the keyboard while the emulator has focus."),
  withShift: step("Hold either SHIFT and press MENU.", ["shift", "menu"], menuOpen,
    "With a mouse, switch on HOLD, click SHIFT, then MENU. On a keyboard, hold Shift and press M while the emulator has focus."),
};
/** The step as it is done with the keys as they are now (snapshot.screenKeys). */
export const stepFor = (stage, snapshot) => (stage?.withShift && snapshot?.screenKeys === "stock" ? stage.withShift : stage);
const row = (label) => step(`Turn the browse knob to ${label}.`, ["encoder"],
  (s) => s.overlay === "menu" && s.menu.label === label,
  "Scroll over the browse knob, drag around it, or press the arrow keys.");
const push = (text, done) => step(text, ["knob"], done, "Press PUSH in the centre of the browse knob.");
const back = step("Press BACK until the PLAY screen appears.", ["back"], (s) => s.overlay !== "menu");
/* a row that opens a page; page: the name of that page in the player's own log, where it is not the row's */
const group = (label, page = label.toLowerCase()) => [row(label), push(`Push to open ${label}.`, (s) => s.menu.page === page)];
const chooseValue = (name, choice, changed) => [
  push("Push to open the choice.", (s) => s.menu.editing),
  step(`Turn the browse knob until ${name} is shown.`, ["encoder"], (s) => s.menu.editing && s.menu.choice === choice),
  push(`Push to set ${name}.`, (s) => !s.menu.editing && changed(s)),
];

/* one page further than the groups: the rows with the picture of the EQ below them */
const eqStyle = [step("Turn the browse knob to EQ and knobs.", ["encoder"], (s) => s.menu.label === "EQ and knobs"), push("Push to open EQ and knobs.", (s) => s.menu.page === "eq and knobs"),
  row("EQ style"), push("Push to open its page, with the large curve.", (s) => s.menu.page === "eq style"),
  step("Turn the browse knob to SUB: the curve changes.", ["encoder"], (s) => s.menu.label === "SUB"), push("Push to set SUB.", (s) => s.menu.label === "SUB ON")];

export const PROGRAMS = {
  mods: [open, ...group("Setup and help", "help"), ...group("Info"),
    step("Press BACK twice to return to the first page.", ["back"], (s) => s.menu.page === "main"), back],
  "beat-fx": [open, row("Beat FX"), ...chooseValue("BANK 2", 1, (s) => s.settings.beatFxType === 6), back,
    step("Press Beat FX ON/OFF: the Beat FX panel shows Delay.", ["fx-on"], (s) => s.fx.on)],
  "color-fx": [open, row("Color FX"), ...chooseValue("bank 2", 2, (s) => s.settings.colorFxBank === 1), back],
  waveform: [open, ...group("Screen", "display"), row("Waveform colour"), ...chooseValue("STOCK", 0, (s) => !s.settings.waveform),
    ...group("ExtendRR or STOCK", "screens"), row("Playhead"), ...chooseValue("LEFT", 1, (s) => s.settings.playheadLeft), back],
  keys: [open, ...group("Screen", "display"), row("Key names"), ...chooseValue("Camelot", 1, (s) => s.settings.keyNotation === 1), back],
  browser: [open, ...group("Browse and songs", "songs"), row("Song list"), ...chooseValue("ExtendRR", 1, (s) => s.settings.browserMods), back,
    step("Press BROWSE to open the sample USB library.", ["browse"], (s) => s.overlay === "browser"),
    step("Push to open USB 1, push TRACK, turn to a song, then press LOAD 2.", ["encoder", "knob", "load"])],
  mixer: [open, ...group("FX and EQ", "effects"), ...eqStyle, back],
  jump: [
    step("Press Deck 1 BEAT JUMP until page 3 is shown.", ["jump-1"], (s) => s.decks[0].padMode === "beat-jump" && s.decks[0].jumpPage === 3,
      "Each press of BEAT JUMP moves to the next page. Pages 3 and 4 come from ExtendRR."),
    step("Press Deck 1 pad 2 to jump forward 16 beats.", ["pad-1-2"], (s) => s.decks[0].last === "JUMP +16"),
  ],
  aux: [step("Move the AUX switch to OFF.", ["aux-select"], (s) => s.panel["aux-select"] === 0), step("Turn AUX TRIM. It adjusts the selected Color FX on both channels. Centre is the stock character.", ["aux-knob", "color-knob"])],
  slip: [step("Hold SHIFT and press MEMORY on a deck to switch Slip on. The playhead turns yellow.", ["shift", "memory"], (s) => s.decks.some((deck) => deck.slip),
    "With a mouse, switch on HOLD, click SHIFT, then MEMORY."),
    step("With Slip on, hold SHIFT + DELETE to play backwards.", ["shift", "delete"], (s) => s.decks.some((deck) => deck.reverse)),
    step("Release DELETE. The song continues where it would be without reverse.", ["delete"], (s) => s.decks.every((deck) => !deck.reverse))],
  stems: [step("Hold Deck 1 BEAT LOOP for half a second. The STEMS page opens. The sample track has stems. On the player, prepare them first.", ["beat-loop-1"], (s) => s.decks[0].stems & 1),
    step("Press pad 1 to switch the voice off. Studio plays no sound.", ["pad-1-1"], (s) => s.decks[0].stems & 2),
    step("Pads 2 and 3 switch melody and drums. Hold one and turn the knob for its level. Press pad 4 to hear the full song.", ["pad-1-4"], (s) => s.decks[0].stems & 16)],
  flac: [step("When ExtendRR has loaded, insert the music stick (again). The FLAC files then appear in the folders.", ["browse"]),
    step("Select the song and load it on a paused deck.", ["encoder", "load"])],
  stock: [step("Power the player off. Power it on again to load the stock software.", []),
    step("Let the player boot before inserting the ExtendRR stick again.", [])],
};

const TAKEAWAYS = {
  mods: "On the player, MENU opens and closes the ExtendRR menu, and SHIFT + MENU opens the stock menu. With Screen buttons on STOCK, use SHIFT + MENU for the ExtendRR menu, or hold INFO for half a second.",
  "beat-fx": "On the player, hold both BEAT arrows: the FX page opens, with one of the eight effects on each pad. Tap a pad to switch its effect on, tap it again to switch it off. To use two effects together, hold one pad and tap another.",
  "color-fx": "On the player, hold D.ECHO, PITCH, NOISE or FILTER for one second to switch to bank 1, 2, 3 or 4.",
  waveform: "Use MENU → Screen → Waveform colour or MENU → Screen → ExtendRR or STOCK → Playhead. These choices change the display.",
  keys: "Use MENU → Screen → Key names. The pitch of the song does not change.",
  browser: "Set MENU → Browse and songs → Song list to ExtendRR, then press BROWSE. LOAD 1 or LOAD 2 loads the highlighted song on a paused deck.",
  mixer: "Use MENU → FX and EQ for EQ and knobs and for Beat FX channel routing.",
  jump: "Beat Jump page 3 provides ±16 and ±32. The next page provides ±64 and ±128.",
  aux: "AUX OFF makes AUX TRIM the shared PARAMETER control.",
  slip: "SHIFT + MEMORY toggles Slip. SHIFT + DELETE controls reverse.",
  stems: "Hold BEAT LOOP on a song with prepared stems. Pad 4 returns to the full mix.",
  flac: "Insert your music stick when ExtendRR has loaded, then find and load the FLAC file.",
  stock: "To return to stock, switch the player off and on without the stick.",
};

export function startLesson(simulator, id, { onExit } = {}) {
  const stages = PROGRAMS[id];
  const feature = featureById(id);
  if (!stages || !feature) return null;
  const { root, container } = simulator;
  const button = (text, onclick) => h("button", { type: "button", text, onclick });
  const title = h("h2", { text: feature.title });
  const instructions = h("p", { "aria-live": "polite" });
  const progress = h("p");
  const hintText = h("p");
  let index = 0;
  let completed = false;
  const next = button("Next", () => { index += 1; show(); });
  const now = () => stepFor(stages[index], simulator.snapshot?.());
  const hint = button("Hint", () => { hintText.textContent = now()?.hint || ""; });
  const restart = button("Restart", () => reset());
  const exit = button("Exit lesson", onExit);
  const panel = h("section", { class: "studio-tutorial", "data-lesson": id, "aria-label": feature.title },
    title, progress, instructions, h("div", { class: "lesson-actions" }, next, hint, restart, exit), hintText);
  const unhighlight = () => root.querySelectorAll(".tutorial-highlight").forEach((node) => node.classList.remove("tutorial-highlight"));
  const highlight = () => {
    unhighlight();
    for (const control of now()?.controls || []) {
      root.querySelectorAll(`[data-control~="${control}"]`).forEach((node) => {
        const details = node.closest("details");
        if (details) details.open = true;
        node.classList.add("tutorial-highlight");
      });
    }
  };
  const show = () => {
    highlight();
    const current = now();
    completed = !current;
    progress.textContent = completed ? "Complete" : `${feature.interactive ? "Practice" : "Walkthrough"} · ${index + 1} of ${stages.length}`;
    instructions.textContent = completed ? TAKEAWAYS[id] : current.text;
    hintText.textContent = "";
    hint.hidden = completed || !current.hint;
    next.hidden = completed || Boolean(current.done);
  };
  const reset = () => {
    simulator.setMode?.("mods");
    simulator.reset();
    index = 0;
    show();
  };
  let gone = false;
  Promise.resolve(simulator.ready).then(() => {      // the C code may still be loading
    if (gone) return;
    simulator.setLayout("full");
    simulator.showHints?.();
    reset();
    (simulator.lessonSlot || container).prepend(panel);
  }, () => {});
  const unsubscribe = simulator.subscribe((snapshot) => {
    if (!completed && stages[index].done?.(snapshot)) {
      index += 1;
      show();
    }
  });
  return { id, destroy() {
    gone = true;
    unsubscribe();
    unhighlight();
    panel.remove();
  } };
}
