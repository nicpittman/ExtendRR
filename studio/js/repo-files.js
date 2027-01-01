/*
 * ExtendRR Studio: the repository files Studio reads at runtime: README.md, the
 * release source/config/ExtendRR.txt with the list of every default (defaults.txt) and, for Configure, the C source. Studio is
 * served from the repository root, so all sit two folders above js/. Every
 * section fetches them through here; fetchImpl is injectable so Node tests never
 * touch the network.
 */

import { joinManual } from "./manual-text.js";

export const README_URL = new URL("../../README.md", import.meta.url);
export const FEATURES_URL = new URL("../../FEATURES.md", import.meta.url);
export const SOURCE_URL = new URL("../../source/", import.meta.url);
export const RELEASE_CONFIG_URL = new URL("config/ExtendRR.txt", SOURCE_URL);
/** Every setting with its explanation and its default. ExtendRR.txt is one page of it, and what has no line there has the value of this list. */
export const DEFAULTS_CONFIG_URL = new URL("config/defaults.txt", SOURCE_URL);

/** Text of a file, or a plain-language error: "Could not load <name> (HTTP 404)." */
export async function fetchText(url, { name = String(url), fetchImpl = (...args) => globalThis.fetch(...args), cache } = {}) {
  let response;
  try {
    response = await fetchImpl(url, cache ? { cache } : undefined);
  } catch (error) {
    throw new Error(`Could not load ${name} (${error.message}).`);
  }
  if (!response.ok) throw new Error(`Could not load ${name} (HTTP ${response.status}).`);
  return response.text();
}

let readme;
/** README.md and FEATURES.md as one text. An older package has only the first, with everything in it. */
export const fetchManual = async (options = {}) => {
  const [text, more] = await Promise.all([fetchText(README_URL, { ...options, name: "README.md" }), fetchText(FEATURES_URL, { ...options, name: "FEATURES.md" }).catch(() => "")]);
  return joinManual(text, more);
};
/** The manual, fetched once per page and shared by Learn, the manual and Configure. A failed fetch can be retried. */
export function loadReadme() {
  readme ||= fetchManual().catch((error) => { readme = null; throw error; });
  return readme;
}

/** The release ExtendRR.txt, or "" when it cannot load. For callers that work without it. */
export const releaseConfigText = () => fetchText(RELEASE_CONFIG_URL, { name: "the release ExtendRR.txt" }).catch(() => "");
/** The list of every setting. A source without it had all of them in its ExtendRR.txt. */
export const allSettingsText = () => fetchText(DEFAULTS_CONFIG_URL, { name: "the list of all settings" }).catch(releaseConfigText);
