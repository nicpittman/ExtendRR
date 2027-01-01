/*
 * ExtendRR Studio: Configure's three starting points. Each only says which features are included; every setting starts at the
 * value the release file has. Written by hand, because it is a decision: a feature the lists do not name is included in
 * EVERYTHING only, and tests/consistency.test.js asks where it belongs. The words are modules (source/src/core/modules.c),
 * whose names stay when a feature is called something else: a feature is in when one of its modules is. Pure.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { LEAVE_OUT, leaveOutValue, leftOut, readLeaveOut, withNeeds } from "./feature-table.js";
import { parseConfig, serializeConfig } from "./config.js";

const ESSENTIALS = ["cdjview", "wave", "browse", "keys", "screen", "flac", "warnings", "stock_rest", "screen_rest", "reverb_rest", "sound_guard", "safety_net", "tips", "pagelights"];
const DJ = [
  ...ESSENTIALS, "fx_page", "fx_more", "fx_chains", "rrfx", "beatx", "fxtime", "colorfx", "parameter", "fxeq", "riser", "mixer",
  "slip", "jump", "stems", "keep_songs", "hotcue_protect", "gate_cue", "song_start", "jogadjust", "launch_bar", "tempo_ranges", "tempo_glide", "tempo_guard", "trim_helper",
  "radio", "automix", "sample_pad", "practice", "bar_numbers", "set_list", "preflight", "track_memory", "preview",
];
/** Decided: these are not for everybody, so only EVERYTHING has them. */
export const ONLY_EVERYTHING = Object.freeze([
  "visualiser", "clips", "movies", "arcade", "demo", "instant_sample", "pad_lights", "deckdemo", "telemetry", "headroom", "prof", "decktest", "deckc", "groove", "tests", "profile",
  "fullcheck", "terminal", "monitor", "slipprobe", "stemprobe", "ledtest", "observe", "pmwatch", "joglog", "gfxtest", "inject_audit", "fast_load", "mtlight", "open_library",
]);

export const STARTING_POINTS = Object.freeze([
  { id: "essentials", title: "ESSENTIALS", modules: ESSENTIALS, text: "Screens, menu, song list, colour waveforms and warnings. No practice needed." },
  { id: "dj", title: "DJ", modules: DJ, text: "Essentials, plus effects, EQ, deck and tempo functions, Radio and practice." },
  { id: "everything", title: "EVERYTHING", modules: null, text: "All features, including visuals, games, the demo and the tests." },
].map(Object.freeze));
/** What a new user gets before they choose. */
export const PUBLIC_DEFAULT = "essentials";

/** The features a list of modules names. What they need comes with them. */
export function namedFeatures(modules, features) {
  const named = features.filter((feature) => feature.name && feature.modules.some((module) => modules.includes(module)));
  return new Set(named.flatMap(({ name }) => withNeeds(name, features)));
}

/** Features no list decides about: EVERYTHING has them, the other two do not. A test wants none. */
export const undecided = (features) => {
  const decided = [...DJ, ...ONLY_EVERYTHING];
  return features.filter(({ name, modules }) => name && !modules.some((module) => decided.includes(module)));
};

/** Names of the features a starting point leaves out. */
export function pointLeavesOut(point, features) {
  if (!point.modules) return [];
  const has = namedFeatures(point.modules, features);
  return features.filter(({ name }) => name && !has.has(name)).map(({ name }) => name);
}

/** ExtendRR.txt of a starting point: the release file with its `leave_out` line. */
export function pointText(point, releaseText, features) {
  const state = parseConfig(releaseText);
  const value = leaveOutValue(pointLeavesOut(point, features), features);
  if (value !== "none" || Object.hasOwn(state, LEAVE_OUT)) state[LEAVE_OUT] = value;
  return serializeConfig(state);
}

/** The starting point that includes exactly what this settings text includes, or null. */
export function matchingPoint(state, features) {
  const set = (chosen) => [...leftOut(chosen, features).keys()].sort().join("|");
  const now = set(readLeaveOut(state[LEAVE_OUT], features).chosen);
  return STARTING_POINTS.find((point) => set(pointLeavesOut(point, features)) === now) ?? null;
}
