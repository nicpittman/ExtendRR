/*
 * ExtendRR Studio: the test mode of a settings file (test_profile, source/src/core/features.c): which tests ExtendRR has on the player.
 * Configure has it as one setting; Install asks what the stick is for and writes the same line. Only that line changes. Pure.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { parseConfig, serializeConfig } from "./config.js";

export const TEST_MODE = "test_profile";
/** value: as in ExtendRR.txt. purpose: Install's words. */
export const TEST_MODES = Object.freeze([
  { value: "standard", title: "Standard", purpose: "For playing" },
  { value: "support", title: "Support", purpose: "For support: also the long tests" },
  { value: "developer", title: "Developer", purpose: "For testing and development: every test, and the logs are on" },
].map(Object.freeze));

/** The mode the player takes from this text. A missing or unknown word is standard. */
export function testModeOf(text) {
  const state = parseConfig(String(text ?? "")), key = Object.keys(state).find((name) => name.toLowerCase() === TEST_MODE);
  return TEST_MODES.find(({ value }) => value === String(state[key] ?? "").trim().toLowerCase())?.value ?? "standard";
}

/** The same text with this mode. Everything else stays as it is; unchanged when the player would take the same from it. */
export function withTestMode(text, value) {
  if (!TEST_MODES.some((mode) => mode.value === value)) throw new Error(`There is no test mode "${value}".`);
  if (testModeOf(text) === value) return text;
  const state = parseConfig(text);
  state[TEST_MODE] = value;
  return serializeConfig(state);
}
