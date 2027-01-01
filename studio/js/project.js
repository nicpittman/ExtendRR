/*
 * ExtendRR Studio: what this project is called, who made it and where it lives. The only place for all three.
 *   A new home: change HOME, then run "npm run releases" (js/releases.json is the list of that repository) and the tests:
 *   they name what else still has the old address (NOTICES.txt).
 *   The name is ExtendRR since 24 December 2026.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */

/** GitHub owner/repository of this version: its releases, its source, its manual. */
export const HOME = "nicpittman/ExtendRR";
export const HOME_URL = `https://github.com/${HOME}`;

/** Where it comes from. This stays, whatever the home is. */
export const ORIGIN = Object.freeze({ name: "RRMODS", by: "Johan Li", url: "https://github.com/DJJohanLi/RRMODS" });

export const NAMES = Object.freeze({
  now: Object.freeze({ name: "ExtendRR", credit: "ExtendRR by Nic Pittman (pco2.io), built on RRMODS by Johan Li and contributors" }),
});
export const PROJECT = NAMES.now;

/** ExtendRR has a repository of its own. Until HOME is changed, HOME is that of the original project, and no page says that ExtendRR's code is there. */
export const hasHome = (home = HOME_URL) => home !== ORIGIN.url;

const LINKS = { home: HOME_URL, help: `${HOME_URL}/blob/HEAD/CONTRIBUTING.md`, origin: ORIGIN.url };
/**
 * Fill the page: data-project="name|credit" gets the words, data-project-link="home|help|origin" the address;
 * data-project-show="home|no-home" shows only with, or only without, a repository of ExtendRR.
 */
export function showProject(root) {
  for (const node of root.querySelectorAll("[data-project]")) node.textContent = PROJECT[node.dataset.project];
  for (const node of root.querySelectorAll("[data-project-link]")) node.href = LINKS[node.dataset.projectLink];
  for (const node of root.querySelectorAll("[data-project-show]")) node.hidden = (node.dataset.projectShow === "home") !== hasHome();
}
