/*
 * ExtendRR Studio: the guide of the player as a page (Learn > Guide, #learn/guide/<chapter or entry>). Every word comes from
 * the player's own table, see guide-table.js. Browser only.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { el, routeLink } from "./dom.js";
import { loadGuide } from "./guide-table.js";

const ROUTE = "learn/guide/";

const textOf = (lines) => lines.map(({ button, words }) => (button ? el("p", { class: "guide-step" }, [el("strong", { text: button }), ` ${words}`]) : el("p", { text: words })));
const partOf = (title, lines) => (lines.length ? [el("h4", { text: title }), ...textOf(lines)] : []);
const wayOf = ({ path, key, choices }) => el("p", { class: "guide-way" }, [
  el("strong", { text: path }), choices.length > 1 && choices.length < 12 ? `  ${choices.join(", ")}` : "",
  key ? el("a", { href: `#configure/${key}`, dataset: { route: `configure/${key}` }, class: "guide-key", text: key, title: "Open in Configure" }) : null,
]);

function entryOf(entry) {
  return el("section", { dataset: { guideId: entry.id } }, [
    el("h3", { text: entry.title }), ...textOf(entry.what), ...partOf("Use it", entry.use), ...partOf("Switch off or close", entry.out),
    ...(entry.ways.length ? [el("h4", { text: "In the menu" }), ...entry.ways.map(wayOf)] : []),
  ]);
}

export function mountGuide(container) {
  const contents = el("details", { class: "manual-toc-details", open: matchMedia("(min-width: 900px)").matches }, el("summary", { text: "Contents" }));
  const article = el("article", { class: "manual-body md guide-body", "aria-busy": "true" }, el("p", { class: "loading-panel", text: "Loading the guide…" }));
  container.append(el("div", { class: "manual" }, [
    el("div", { class: "manual-bar" }, el("span", { text: "The same text is on the player: MENU > Setup and help > Guide" })),
    el("div", { class: "manual-layout" }, [el("nav", { class: "manual-toc", "aria-label": "Guide contents" }, contents), article]),
  ]));
  let ready = false, pending = "";
  const find = (id) => [...article.querySelectorAll("[data-guide-id]")].find((node) => node.dataset.guideId === id) ?? null;
  const loading = loadGuide().then((guide) => {
    contents.append(el("ol", {}, guide.map((chapter) => el("li", {}, [
      routeLink(chapter.name, ROUTE + chapter.id, null),
      el("ol", {}, chapter.entries.map((entry) => el("li", {}, routeLink(entry.title, ROUTE + entry.id, null)))),
    ]))));
    article.replaceChildren(el("h1", { text: "Guide" }), ...guide.flatMap((chapter) => [
      el("h2", { text: chapter.name, dataset: { guideId: chapter.id } }), el("p", { class: "guide-lead", text: chapter.what }), ...chapter.entries.map(entryOf),
    ]));
    ready = true;
    if (pending) find(pending)?.scrollIntoView({ block: "start" });
  }).catch((error) => article.replaceChildren(el("div", { class: "notice warning" }, [
    el("strong", { text: "The guide could not load." }), el("p", { text: `${error.message} Start Studio from the main folder of the repository, so that it can read the source folder.` }),
  ]))).finally(() => article.setAttribute("aria-busy", "false"));
  container.addEventListener("click", (event) => {         /* a link to where one is already scrolls too */
    const link = event.target.closest(`a[data-route^="${ROUTE}"]`);
    if (link) find(link.dataset.route.slice(ROUTE.length))?.scrollIntoView({ block: "start" });
  });
  return { ready: loading, show(id) { if (!ready) { pending = id; return null; } return id ? find(id) : null; } };
}
