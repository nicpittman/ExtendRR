/* What Studio can say about a ExtendRR module. Studio's own demos and help name
 * the modules in KNOWN_MODULES; any other module, such as a new or experimental
 * one, is shown with the text ExtendRR itself has for it (ExtendRR.txt or
 * modules.c, read when the C code is built). Nothing to add here for it.
 * Copyright (C) 2026 Nic Pittman.
 * GPL-3.0-or-later.
 */
export const NOT_SIMULATED = "Studio does not simulate this yet.";
/* The ones that stay on the player, and why, in a sentence for the DJ. */
const ONLY_THE_PLAYER = Object.freeze({
  flac: "This feature changes only the sound, and Studio plays no sound.",
  telemetry: "This feature saves your set on the stick. Studio has no stick. The DJ Telemetry page shows the files from your player.",
  joglog: "This feature records the movement of a real jog wheel. Studio has only a drawn jog wheel.",
  log_usb: "This feature saves the log on the stick. In Studio the log is below the player, with a Save button.",
  decktest: "This test measures your player. Studio cannot show real values.",
  gfxtest: "This test measures the player's screen and its graphics chip. Studio has neither.",
  fullcheck: "This test measures your player and asks you to press every button once. Studio cannot show real values.",
});

/* Modules Studio has a demo or help for (hints.js, explain.js). */
export const KNOWN_MODULES = Object.freeze(new Set(["rrfx", "colorfx", "menu", "fxtime", "mixer", "jump", "wave", "screen", "fxeq", "parameter", "keys", "beatx", "browse", "slip", "stems", "deckc", "groove", "keep_songs"]));

/**
 * The modules that run but have no demo: [{ name, text }], text with ExtendRR'
 * own words when there are some. about: menu.about; notSimulated: names whose
 * code Studio cannot run.
 */
export function otherModules(modules, about, notSimulated = []) {
  return Object.keys(modules).filter((name) => modules[name] && (!KNOWN_MODULES.has(name) || (notSimulated.includes(name) && name !== "stems")))
    .map((name) => ({ name, text: [about[name]?.text, notSimulated.includes(name) ? ONLY_THE_PLAYER[name] ?? NOT_SIMULATED : "This feature runs in Studio, but there is no demo yet."].filter(Boolean).join(" ") }));
}

/** Help for a MODS menu row Studio has no sentence for, from the module of that name if there is one. */
export function unknownRowHelp(label, about) {
  const words = label.toLowerCase().replace(/[^a-z0-9]/g, "");
  const name = Object.keys(about).find((module) => words.includes(module.replace(/[^a-z0-9]/g, "")));
  return [name && about[name].text, "Studio has no help for this row yet."].filter(Boolean).join(" ");
}
