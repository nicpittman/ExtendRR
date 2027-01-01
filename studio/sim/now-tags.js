/* What the controls do right now, when ExtendRR gave them another job: small tags
 * on the drawn player and one sentence for the Hints panel. ExtendRR tells us
 * (engine.snapshot() .deck3 and .groove, wasm/glue/deckc.c and groove.c),
 * nothing here decides it. The tags are Studio's own, the player has no such
 * lights.
 * Copyright (C) 2026 Nic Pittman.
 * GPL-3.0-or-later.
 */
import { h } from "../js/dom.js";

/** Whose volume MIC EQ HI ("knob", as delivered), the crossfader or, with "one", FADER 1 is (menu-host.js DECK3_FIELDS "volume"). */
export const VOLUME = Object.freeze({ NOT: 0, LOCKED: 1, OPEN: 2 });
const RUNS = 2;                  /* GROOVE_FIELDS "state" */

const waits = (n, ours, real) => ["", `DECK ${ours}: FIRST UP`, `DECK ${ours}: FIRST DOWN`, `DECK ${real}: FIRST UP`, `DECK ${real}: FIRST DOWN`, `DECK ${ours}: FIRST ALL THE WAY DOWN`][n];      /* "wait" */

/** The extra decks: { side, volume, eq, fader, knobs, fader4, knobs4 }, "" = no tag. */
export function deck3Tags(deck3) {
  if (!deck3?.mode) return { side: "", volume: "", eq: "", fader: "", knobs: "", fader4: "", knobs4: "" };
  return {
    side: deck3.hands ? deck3.fourHands ? "LEFT SIDE: DECK 3, RIGHT SIDE: DECK 4" : "LEFT SIDE: DECK 3" : deck3.fourHands ? "RIGHT SIDE: DECK 4" : "",
    volume: deck3.one || deck3.knob ? "" : deck3.volume === VOLUME.OPEN ? "DECK 3 VOLUME" : deck3.volume === VOLUME.LOCKED ? `DECK 3: FIRST ALL THE WAY ${deck3.right ? "RIGHT" : "LEFT"}` : "",
    eq: deck3.knob ? deck3.volume === VOLUME.LOCKED ? "DECK 3: HI ALL THE WAY LEFT FIRST" : deck3.volume === VOLUME.OPEN ? deck3.four ? "DECK 3: HI = VOLUME, DECK 4: LOW = VOLUME" : "DECK 3: HI = VOLUME, LOW = BASS" : "" : deck3.eq ? "DECK 3 EQ" : "",
    fader: !deck3.one ? "" : waits(deck3.wait, 3, 1) || (deck3.volume === VOLUME.OPEN ? "DECK 3 VOLUME" : ""),
    knobs: deck3.one && deck3.hands && deck3.song ? "DECK 3 EQ" : "",
    fader4: !deck3.one || !deck3.four ? "" : waits(deck3.fourWait, 4, 2) || (deck3.mode === 2 && deck3.fourHands && deck3.four > 1 ? "DECK 4 VOLUME" : ""),
    knobs4: deck3.one && deck3.fourHands && deck3.four > 1 ? "DECK 4 EQ" : "",
  };
}

/** What the hands do with Deck 3 now, or "". */
export function deck3Now(deck3) {
  if (!deck3?.mode) return "";
  if (!deck3.song) return "Deck 3 is on and empty. Select a song in the ExtendRR song list, hold SHIFT and press LOAD 1.";
  if (!deck3.hands) return "Deck 3 has a song. Press VINYL on the left side: that side then controls Deck 3.";
  const mix = deck3.mode < 2 ? "You hear Deck 3 only in the headphones. For the room, set Menu > Decks > Extra decks > Extra decks play in to MIX."
    : deck3.knob ? deck3.volume === VOLUME.LOCKED ? "Turn MIC EQ HI all the way left once. It is then the volume of Deck 3."
      : deck3.four ? "MIC EQ HI is the volume of Deck 3 and MIC EQ LOW that of Deck 4, while MIC is OFF. The faders and the EQ stay with decks 1 and 2."
      : "MIC EQ HI is the volume of Deck 3 and MIC EQ LOW its bass, while MIC is OFF. FADER 1 and the EQ stay with deck 1."
    : deck3.one ? deck3.volume === VOLUME.LOCKED ? deck3.wait === 5 ? "Move FADER 1 all the way down once. It is then the volume of Deck 3." : "FADER 1 works again when you move it to the volume of Deck 3."
      : deck3.four ? "While a side works its extra deck, its fader, EQ, TRIM and headphones CUE belong to Deck 3 or Deck 4. Decks 1 and 2 do not change."
      : "FADER 1 is the volume, HI, MID and LOW of channel 1 are the EQ, and CUE 1 switches the headphones. Deck 1 does not change."
    : deck3.volume === VOLUME.OPEN ? "The crossfader is the volume of Deck 3, MIC EQ LOW and HI are its bass and highs."
      : deck3.volume === VOLUME.LOCKED ? "Move the crossfader to its silent end once. It is then the volume of Deck 3."
        : "To let the room hear Deck 3, set X-FADER CURVE on the front panel to THRU. The crossfader is then the volume of Deck 3.";
  return `The left side controls Deck 3: ${deck3.plays ? "PLAY stops it" : "PLAY starts it on the beat of the MASTER deck"}, the jog wheel bends the tempo, the pads are the hot cues and loops. ${mix}`;
}

/** The Groovebox: { drums, chords, knob }, "" = no tag. */
export function grooveTags(groove) {
  if (groove?.state !== RUNS) return { drums: "", chords: "", knob: "" };
  return { drums: groove.pads & 1 ? "PADS: HATS, CLAP, PERC, KICK" : "", chords: groove.pads & 2 ? "PADS: CHORDS" : "", knob: groove.panel ? "GROOVEBOX" : "" };
}

const heardWhere = ({ fader, open, room }) => {
  if (fader) return open ? `The room hears it: it uses the fader, EQ and Color FX of deck ${fader}.` : `It uses the fader of deck ${fader}, which is closed. Open the fader, and the room hears it.`;
  return room ? "The room hears it." : "You hear it only in the headphones. With OUT the room hears it, directly or on the fader of the free deck.";
};

/** What the hands do with the Groovebox now, or "". */
export function grooveNow(groove) {
  if (groove?.state !== RUNS) return groove?.state ? "The Groovebox is ready: hold SLIP LOOP for half a second, or press SHIFT + CUE/LOOP CALL ▶." : "";
  const pads = groove.pads ? "The pads of deck 1 are HATS, CLAP, PERC and KICK. The pads of deck 2 are chords in the key of the song. A part starts with the next bar. " : "The pads are stock again. Hold SLIP LOOP to use them for the Groovebox. ";
  return `${pads}${groove.panel ? "TURN changes the marked field, PUSH goes to the next one, BACK hides the panel." : "TRACK MARK shows the panel again."} ${heardWhere(groove)}`;
}

/** Put the tags on the panel. Returns update(snapshot). */
export function createNowTags(element) {
  const tag = (selector, where = "") => {
    const node = h("span", { class: `sim-now-tag ${where}`, role: "status" });
    node.hidden = true;
    element.querySelector(selector)?.append(node);
    return node;
  };
  const nodes = {
    side: tag(".xdj-deck-1"), volume: tag(".xdj-crossfader"), fader: tag(".xdj-f1"), knobs: tag(".xdj-ch1"), fader4: tag(".xdj-f2"), knobs4: tag(".xdj-ch2"), eq: tag('.xdj-front [data-control="mic"]'),
    drums: tag(".xdj-deck-1", "is-low"), chords: tag(".xdj-deck-2", "is-low"), knob: tag(".xdj-browse-right"),
  };
  let shown = "";
  return ({ deck3, groove }) => {
    const tags = { ...deck3Tags(deck3), ...grooveTags(groove) }, key = Object.values(tags).join("|");
    if (key === shown) return;
    shown = key;
    for (const [name, text] of Object.entries(tags)) { nodes[name].textContent = text; nodes[name].hidden = !text; }
  };
}
