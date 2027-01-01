/*
 * ExtendRR Studio: the ExtendRR manual (Learn > Manual, #learn/manual/<heading-id>).
 * Fetches the repository's README.md at runtime, so it always matches the
 * release, and renders it with js/markdown.js. Setting names in it link to
 * Configure when the release ExtendRR.txt has them. Owns scrolling to a manual
 * heading, including keeping it in place while README images load. Browser only.
 */
import { el, routeLink } from "./dom.js";
import { SETTING_ORDER } from "./config.js";
import { featureById } from "./features.js";
import { HOME_URL, hasHome } from "./project.js";
import { trackContents } from "./manual-contents.js";
import { renderMarkdown } from "./markdown.js";
import { picture } from "./picture.js";
import { bestHeading } from "./readme.js";
import { README_URL, allSettingsText, loadReadme } from "./repo-files.js";

const REPO_WEB = `${HOME_URL}/`;
const ROUTE = "learn/manual/";
/** Pages for who works on ExtendRR: in the repository, not on this site (tools/site-files.mjs). */
export const REPO_ONLY = /^(?:(?:AGENTS|ARCHITECTURE|CHANGELOG|CONTRIBUTING|DEVELOPMENT|EXTENDING|HARDWARE|PERFORMANCE|ROADMAP|TESTING|SECURITY|SUPPORT)\.md(?:#|$)|docs\/[\w-]+\.md(?:#|$)|(?:logs|releases)\/README\.md$|images\/share\/$|source\/(?:src\/loader\/ORIGIN\.md)?$)/;

/** The README begins by saying what ExtendRR is. Who reads the manual here knows: a short title, then the first section. */
function startAtFirstSection(article) {
  const title = article.querySelector("h1"), first = article.querySelector("h2");
  if (!title || !first || title.parentNode !== first.parentNode) return;
  while (title.nextSibling && title.nextSibling !== first) title.nextSibling.remove();
  title.textContent = "The manual";
}

/** Each "## " of the manual as a chapter that opens. Only the first, the quickstart, is open: below it the page is a short list. */
function asChapters(article) {
  for (const heading of article.querySelectorAll(":scope > h2")) {
    const chapter = el("details", { class: "manual-chapter" }, el("summary"));
    heading.before(chapter);
    chapter.firstChild.append(heading);
    while (chapter.nextSibling && chapter.nextSibling.nodeName !== "H2") chapter.append(chapter.nextSibling);
    for (const line of chapter.querySelectorAll(":scope > hr")) line.remove();      // the chapters have lines of their own
  }
  const first = article.querySelector(":scope > .manual-chapter");
  if (first) first.open = true;
}

/** "I want to ...": the first chapter of the player's own guide, as links into it. Without the C source there is none. */
const loadJobs = () => import("./guide-table.js").then(({ loadGuide }) => loadGuide()).then(([first]) => first.entries, () => []);
function showJobs(article, entries) {
  if (entries.length) article.querySelector("h1")?.after(el("nav", { class: "manual-jobs", "aria-labelledby": "manual-jobs-title" }, [
    el("h2", { id: "manual-jobs-title", text: "What do you want to do?" }),
    el("ul", {}, entries.map((entry) => el("li", {}, routeLink(entry.title, `learn/guide/${entry.id}`, null)))),
  ]));
}

/** Section ids of the old hand-written guide, kept so #learn/reference/<id> links still land. */
export const REFERENCE_ALIASES = Object.freeze({
  "install-removal": "install-each-time-you-power-on",
  "first-use": "menu",
  "mods-menu": "menu",
  "extendrr-song-list": "extendrr-song-list",
  "beat-fx": "all-8-beat-fx",
  "color-fx": "color-fx-12-new-effects-in-4-banks",
  "slip-reverse-brake": "slip-mode-reverse-and-vinyl-brake",
  "waveform-playhead-jump": "3-band-waveforms",
  "stems-flac-keys": "stems",
  configuration: "settings-extendrrtxt",
});

/** The README heading id for a manual or reference route: a heading id, an alias, a feature id or the closest title. */
export function resolveHeading(id, headings) {
  if (!id) return null;
  const known = (candidate) => (headings.some((heading) => heading.id === candidate) ? candidate : null);
  return known(id) || known(REFERENCE_ALIASES[id]) || known(featureById(id)?.heading[0])
    || bestHeading(id.replace(/-/g, " "), headings.filter((heading) => heading.level > 1))?.id || null;
}

/** Turn `key` code spans that name a setting Configure offers into links to it. */
async function linkSettings(article) {
  const text = await allSettingsText();
  const keys = new Set([...SETTING_ORDER, ...[...text.matchAll(/^#?\s*([a-z][a-z0-9_]*)\s*=/gm)].map((match) => match[1])]);
  for (const code of article.querySelectorAll("code")) {
    if (!keys.has(code.textContent) || code.closest("a")) continue;
    const route = `configure/${code.textContent}`;
    code.replaceWith(el("a", { href: `#${route}`, dataset: { route }, title: "Open in Configure" }, code.cloneNode(true)));
  }
}

/** An image of the README, as a picture like all others. Its size is the one index.html gives for the same file, so that the text does not jump. */
function asPicture(image) {
  const known = [...document.querySelectorAll("img[width][height]")].find((other) => other.src === image.src);
  const node = picture({ src: image.src, title: image.alt, width: known?.getAttribute("width"), height: known?.getAttribute("height") });
  node.classList.toggle("is-tall", Number(known?.getAttribute("height")) > Number(known?.getAttribute("width")));
  image.replaceWith(node);
}

function tocList(headings) {
  const list = el("ol");
  let sub;
  for (const heading of headings) {
    if (heading.level !== 2 && heading.level !== 3) continue;
    const item = el("li", {}, routeLink(heading.text, ROUTE + heading.id, null));
    if (heading.level === 3 && list.lastElementChild) {
      if (!sub) list.lastElementChild.append(sub = el("ol"));
      sub.append(item);
    } else {
      list.append(item);
      sub = null;
    }
  }
  return list;
}

/** Mount the manual. Returns { element, ready, show(headingId) }. */
export function mountManual(container) {
  const wide = () => matchMedia("(min-width: 901px)").matches;
  const here = el("span", { class: "manual-toc-current" });
  const contents = el("details", { class: "manual-toc-details", open: wide() }, [
    el("summary", {}, ["Contents", here]),
  ]);
  const nav = el("nav", { class: "manual-toc", "aria-label": "Manual contents" }, contents);
  const article = el("article", { class: "manual-body md", "aria-busy": "true" }, [
    el("p", { class: "loading-panel", text: "Loading the manual…" }),
  ]);
  const root = el("div", { class: "manual" }, [
    el("div", { class: "manual-layout" }, [nav, article]),
  ]);
  container.append(root);

  let headings = null;
  let pending;
  const find = (id) => {
    const heading = headings && resolveHeading(id, headings);
    const node = heading ? [...article.querySelectorAll("[data-heading-id]")].find((other) => other.dataset.headingId === heading) : null;
    const chapter = node?.closest(".manual-chapter");
    if (chapter) chapter.open = true;
    return node;
  };
  // A README image that index.html does not know has no size, so it moves the target when it loads. Until the reader
  // scrolls, put the target back at the top whenever an earlier image finishes loading.
  let revealed = null;
  const reveal = (node) => {
    revealed = node;
    node?.scrollIntoView({ block: "start" });
  };
  article.addEventListener("load", (event) => {
    if (revealed && event.target.compareDocumentPosition(revealed) & Node.DOCUMENT_POSITION_FOLLOWING) {
      revealed.scrollIntoView({ block: "start" });
    }
  }, true);
  for (const type of ["wheel", "touchstart", "keydown"]) addEventListener(type, () => { revealed = null; }, { passive: true });

  // A link into the manual always scrolls, even when the address bar (kept in step while
  // reading, below) already names that section, or app.js has just shown it.
  root.addEventListener("click", (event) => {
    const link = event.target.closest(`a[data-route^="${ROUTE}"]`);
    if (!link) return;
    if (!wide()) contents.open = false;
    reveal(find(link.dataset.route.slice(ROUTE.length)));
  });

  // While reading, the address bar names the section in view, without a history entry or a
  // route change. A pinned deep link keeps its own address until the reader scrolls.
  const followHash = (id) => {
    if (revealed || !/^#learn(\/manual(\/|$)|$)/.test(location.hash)) return;
    const hash = id ? `#${ROUTE}${id}` : location.hash === "#learn" ? "#learn" : "#learn/manual";
    if (location.hash !== hash) history.replaceState(history.state, "", hash);
  };
  let spy = null;

  const ready = Promise.all([loadReadme(), loadJobs()])      // together, so that the text does not jump
    .then(([source, entries]) => {
      const rendered = renderMarkdown(source, { base: README_URL.href, repoWeb: hasHome() ? REPO_WEB : null, repoOnly: REPO_ONLY, anchorRoute: ROUTE, idPrefix: "manual-" });
      article.innerHTML = rendered.html;   // markdown.js escapes every piece of source text
      startAtFirstSection(article);
      for (const link of article.querySelectorAll("a")) if (link.pathname.endsWith("/docs/QUICKSTART.md")) link.replaceWith(routeLink(link.textContent, "discover/quickstart"));
        else if (link.pathname.endsWith("/releases/README.md")) link.replaceWith(routeLink(link.textContent, "install"));   // the first page has it
        else if (/\/(THIRD_PARTY_NOTICES\.md|LICENSE)$/.test(link.pathname) && !link.target) link.dataset.notices = link.pathname.endsWith("LICENSE") ? "GNU GPL, version 3" : "Third-party notices";   // app.js shows them as a page
        else if (link.pathname.endsWith("/source/README.md") && hasHome()) Object.assign(link, { href: `${REPO_WEB}blob/HEAD/source/README.md`, target: "_blank", rel: "noopener noreferrer" });   // GitHub shows it as a page
      for (const image of article.querySelectorAll("img")) asPicture(image);
      asChapters(article);
      const all = el("button", { type: "button", class: "link-button", text: "Open all chapters", on: { click() { for (const chapter of article.querySelectorAll(".manual-chapter")) chapter.open = true; } } });
      article.querySelector("h1")?.after(el("p", { class: "manual-all" }, all));
      showJobs(article, entries);
      article.addEventListener("toggle", () => spy?.refresh(), true);
      contents.append(tocList(rendered.headings));
      headings = rendered.headings;
      if (pending) reveal(find(pending));
      spy = trackContents({ article, nav, label: here, onChange: followHash });
      return linkSettings(article);
    })
    .catch((error) => {
      article.replaceChildren(el("div", { class: "notice warning" }, [
        el("strong", { text: "The manual could not load." }),
        el("p", { text: `${error.message} Start Studio from the main folder of the repository, so that it can read README.md.` }),
        ...(hasHome() ? [el("p", {}, el("a", { href: `${REPO_WEB}#readme`, target: "_blank", rel: "noopener noreferrer", text: "Read the manual on GitHub" }))] : []),
      ]));
    })
    .finally(() => article.setAttribute("aria-busy", "false"));

  return {
    element: root,
    ready,
    /**
     * The heading to scroll to, or null. Before the README loads, it scrolls once loading ends.
     * The caller scrolls; an image that loads above the heading afterwards puts it back on top.
     */
    show(id) {
      if (!headings) { pending = id; return null; }
      if (id && !wide()) contents.open = false;
      revealed = find(id);
      spy?.refresh();
      return revealed;
    },
  };
}
