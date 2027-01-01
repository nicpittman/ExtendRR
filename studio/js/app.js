/*
 * ExtendRR Studio: the application shell. Hash routing (#<section>/<detail>/<more>),
 * lazy mounting of each section into its root in index.html, keyboard focus on
 * navigation, and the few hand-offs between sections (Configure to Simulate and
 * Install, simulator logs to Diagnose, DJ Telemetry to Set video). Sections keep their in-memory state
 * across navigation. No runtime dependencies or backend.
 *
 * The first page is the project's landing page: it is in index.html and needs only the
 * small files imported here. The code of a section is fetched when somebody opens it
 * (tests/first-screen.test.js keeps it so).
 */
import { installLightbox } from "./lightbox.js";
import { escapeHtml, isLocal, routeHash } from "./dom.js";
import { clearPreferences } from "./preferences.js";
import { showProject } from "./project.js";
import { RELEASE_CONFIG_URL, allSettingsText, fetchText, releaseConfigText } from "./repo-files.js";

const HOME_TITLE = document.title;   // the first page keeps the title that index.html gives it
const $ = (selector) => document.querySelector(selector);
const mounted = {};   // page -> what its mount function returned
const opening = {};   // page -> the promise of its code and its mount
const styles = {};    // name -> the promise of css/<name>.css
let lesson;
let lastPath;
let lastPage;
let showing = Promise.resolve();   // the last navigation, until its section is ready
let configEdited = false;
let versions;
let configChosen = false;   // the user pressed "Install with these settings" in Configure

/**
 * The pages, in the order of the menu: one for each section, and "section/part" for the parts of Learn and Video. root: the
 * element a page mounts into; load: its code, fetched the first time it is shown, with its styles (css/<name>.css); mount: called
 * once with what load gave, and with working(on) for a long job; versions: it has the version selector. Without load there is
 * nothing to fetch. What a mount returns may have leave(): it stops sound and preview when another page is shown.
 */
const SECTIONS = {
  discover: {},
  "learn/manual": { root: "#manual-root", load: () => import("./manual.js"), mount: (root, { mountManual }) => mountManual(root) },
  "learn/guide": { root: "#guide-root", load: () => import("./guide.js"), mount: (root, { mountGuide }) => mountGuide(root) },
  "learn/tips": { root: "#tips-root", styles: ["tips"], load: () => import("./tips-page.js"), mount: (root, { openTips }) => openTips(root) },
  "learn/lessons": { root: "#feature-directory-root", load: () => import("./features.js"), mount: (root, { mountFeatureDirectory }) => mountFeatureDirectory(root) },
  simulate: { root: "#simulator-root", load: () => Promise.all([import("../sim/ui.js"), import("./player-limits.js")]), mount: mountSimulate, versions: true },
  configure: { root: "#config-root", load: () => import("./config-panel.js"), mount: mountConfigure, versions: true },
  install: { root: "#install-root", load: () => Promise.all([import("./install.js"), import("./stick-sounds-panel.js"), import("./releases.js"), import("./download-box.js")]), mount: mountInstallSection, versions: true },
  stems: { root: "#stems-root", styles: ["tools", "stems"], load: () => import("./stems/dist/page.js"), mount: (root, { mountStems }, working) => mountStems(root, { working }),
    missing: "In a copy of the source code, run npm run build:stems in the folder studio first." },
  "video/set": { root: "#setvideo-root", styles: ["tools", "setvideo"], load: () => import("./setvideo/page.js"), mount: async (root, { mountSetVideo }, working) => (window.extendrrSetVideo = await mountSetVideo(root, { working })) },
  "video/clip": { root: "#clip-root", styles: ["tools", "clips"], load: () => import("./clip-page.js"), mount: (root, { mountClips }, working) => (window.extendrrClips = mountClips(root, { working })) },
  diagnose: { root: "#diagnostics-root", styles: ["tools", "timeline-view", "diagnose", "story"], load: () => import("./diagnostics.js"), mount: (root, { mountDiagnostics }) => mountDiagnostics(root, { openSession: openLogSession }) },
  telemetry: { root: "#telemetry-root", styles: ["tools", "timeline-view", "telemetry", "telemetry-set", "telemetry-review"], load: () => import("./telemetry/page.js"), mount: (root, { mountTelemetry }) => mountTelemetry(root, { openLog: openSessionLog, makeVideo: openSetVideo }) },
};
/** Sections that are only their parts -> the part that opens first. */
const FIRST_PART = { learn: "learn/manual", video: "video/set" };

/* To try something out by its address: ?songs=600 puts a stick of so many made-up songs in, ?set=galaxy:islands,theme:dark starts with these settings. */
const MOST_SONGS = 5000;
function wishes() {
  const wish = new URL(location.href).searchParams;
  return { songs: Math.min(MOST_SONGS, Math.max(0, Math.trunc(Number(wish.get("songs"))) || 0)),
    sets: (wish.get("set") ?? "").split(",").map((one) => one.split(":")).filter(([key, value]) => /^\w+$/.test(key) && /^[\w.+-]+$/.test(value ?? "")) };
}

function mountSimulate(root, [{ mountSimulator }, { loadPlayerLimits }]) {
  // Boot from Configure's file once edited, else the release ExtendRR.txt, as a stick would.
  const { sets, songs } = wishes();
  const config = loadPlayerLimits().then(async () => sets.reduce((text, [key, value]) => `${text}\n${key} = ${value}\n`,      // the last line of a setting counts
    await (configEdited && mounted.configure ? mounted.configure.serialize() : releaseConfigText())));
  root.setAttribute("aria-busy", "true");           // until the C code and the controls can be used, or the page says why not
  const simulator = mountSimulator(root, {
    config,
    followConfig: configEdited || sets.length ? null : RELEASE_CONFIG_URL,
    library: songs ? import("../sim/library-made-up.js").then((made) => made.madeUpLibrary(songs)) : null,
    onOpenLog: openLogInDiagnose,
  });
  // A failed start is on the page already (sim/ui.js); it is not an unhandled error as well.
  const settled = () => root.setAttribute("aria-busy", "false");
  simulator.ready?.then(settled, settled);
  window.extendrrSimulator = simulator;      // for the browser check and the dev console
  return simulator;
}

function mountConfigure(root, { createConfigPanel }) {
  return createConfigPanel(root, {
    onChange() {
      configEdited = true;
      mounted.simulate?.applyConfig(mounted.configure.serialize());
      mounted.install?.refreshConfig();   // Install drops a verification made with older settings
    },
    onInstall: installWithConfigure,
  });
}

function mountInstallSection(root, [{ mountInstall }, { mountStickFiles, stopSound }, { settingsVersion }, { mountDownload }], working) {
  allSettingsText().then((text) => mountStickFiles(root, text, settingsVersion(text)), () => {});
  // Read live at verify and plan time: { text, changes, problem } from Configure, or null.
  const getConfig = () => (configEdited || configChosen ? mounted.configure?.installState() ?? null : null);
  const box = mountDownload($("#download-root"), { picker: versions, getConfig });
  const install = mountInstall(root, { picker: versions, working, getConfig });
  return { ...install, refreshConfig() { box.refresh(); install.refreshConfig(); }, leave: stopSound };
}

/** Configure's "Install with these settings": show Install with Configure's file chosen. */
async function installWithConfigure() {
  configChosen = true;
  await navigate("install");
  versions?.useSourceRelease().then(() => mounted.install?.useConfigure());
}

/** The simulator's "Open in Diagnose": show Diagnose and analyse the simulated extendrr_log.txt there. */
async function openLogInDiagnose(text) {
  await navigate("diagnose");
  return mounted.diagnose?.loadLog(text, { source: "simulator" });
}

/** From a mix in DJ Telemetry to the log of that evening; at: the moment on the log's own clock. */
async function openSessionLog(text, { name, at }) {
  await navigate("diagnose");
  return mounted.diagnose?.loadLog(text, { source: "player", name, at, session: true });
}

/** Back the same way: from a moment in a log to its mix. files: what was chosen with the log, for a DJ Telemetry page that does not have the session yet. */
async function openLogSession({ name, at, files }) {
  await navigate("telemetry");
  const page = mounted.telemetry;
  if (!page || page.showAt({ name, at }) || !files.length) return;
  await page.openFiles(files);
  page.showAt({ name, at });
}

/** From a session in DJ Telemetry to its video: the session and its log are the set list. */
async function openSetVideo(files) {
  await navigate("video/set");
  return mounted["video/set"]?.take(files);
}

const isRoute = (path) => [path.split("/")[0]].some((route) => Object.hasOwn(SECTIONS, route) || Object.hasOwn(FIRST_PART, route));
/** The page of an address. #learn/reference/<section> is an older way to the manual; #learn/features and #learn/<feature> are in the lessons. */
function pageOf(path) {
  const [route, detail] = path.split("/"), part = `${route}/${detail === "reference" ? "manual" : detail}`;
  if (Object.hasOwn(SECTIONS, part)) return part;
  return route === "learn" && detail ? "learn/lessons" : FIRST_PART[route] ?? route;
}

function currentPath() {
  const path = location.hash.slice(1).replace(/^emulat(?:e|or)(?=\/|$)/, "simulate");
  if (path === "main" && lastPath) return lastPath;   // the skip link's target, not a section
  return isRoute(path) ? path : "discover";
}

/**
 * Move keyboard and screen-reader focus to what a navigation showed: the
 * heading or card it points at, the simulator (its shortcuts need focus), else
 * the section's title. Never on the first load.
 */
function focusView(route, target) {
  const view = $(`[data-view="${route}"]`), part = view.querySelector("[data-part]:not([hidden])");
  let element = target;
  if (route === "simulate" && mounted.simulate?.root) {
    element = mounted.simulate.root;
    element.setAttribute("role", "group");
    element.setAttribute("aria-labelledby", "simulate-title");
  }
  element ||= part?.matches('[role="region"]') ? part : (part ?? view).querySelector("h1");      // the manual and the guide bring their own title
  if (!element) return;
  if (!element.matches("a, button, input, select, textarea, [tabindex]")) element.tabIndex = -1;
  element.focus({ preventScroll: true });
}

function closeMenu() {
  $("#primary-nav").classList.remove("open");
  $(".nav-toggle").setAttribute("aria-expanded", "false");
  more(false);
}
/** The pages under More. On a phone they stand in the menu like the others (css/base.css). */
function more(open) {
  $(".nav-more").classList.toggle("open", open);
  $(".nav-more > button").setAttribute("aria-expanded", String(open));
}

function navigate(path) {
  if (!isRoute(path)) path = "discover";
  if (currentPath() !== path) history.pushState(null, "", routeHash(path));
  if (path === lastPath && !(path.includes("/") && pageOf(path) !== path)) toTop();      // the page that is open already: its beginning
  return renderRoute();
}

/** The version selector, one for the three sections that have it. */
async function versionPicker() {
  const { releasePicker } = await import("./release-picker.js");
  versions ||= releasePicker({ allowBuildChange: () => !configEdited || window.confirm("Switch source builds? Download any edited settings you want to keep before switching.") });
}

/** The styles of a page, once; base.css and those of the first pages are in index.html. */
const style = (name) => styles[name] ||= new Promise((resolve, reject) => {
  const link = document.createElement("link");
  link.rel = "stylesheet";
  link.href = new URL(`../css/${name}.css`, import.meta.url).href;
  link.onload = resolve;
  link.onerror = () => { delete styles[name]; link.remove(); reject(new Error(`css/${name}.css did not load`)); };
  document.head.append(link);
});

/** Fetch the code of a page and mount it, once. A failed fetch is tried again at the next visit. */
function open(route) {
  const section = SECTIONS[route];
  if (!section.load) return Promise.resolve();
  return opening[route] ||= (async () => {
    const root = $(section.root);
    let code;
    try {
      [code] = await Promise.all([section.load(), section.versions ? versionPicker() : null, ...(section.styles ?? []).map(style)]);
    } catch (error) {
      console.warn(`Could not load ${route}`, error);
      delete opening[route];
      root.innerHTML = `<div class="notice warning"><strong>This page did not load.</strong><p>Check the connection, then open the page again.</p>${section.missing && isLocal() ? `<p>${section.missing}</p>` : ""}</div>`;
      root.removeAttribute("aria-busy");
      return;
    }
    if (section.versions) placeVersions(route);       // before the section reads which version is chosen
    root.replaceChildren();
    try {
      const made = section.mount(root, code, (on) => working(route, on));
      mounted[route] = made instanceof Promise ? await made : made;
    } catch (error) {
      console.error(`Could not initialize ${route}`, error);
      root.innerHTML = `<div class="notice warning"><strong>This tool could not start.</strong><p>${escapeHtml(error.message)}</p><p>The other pages of Studio still work.</p></div>`;
    }
  })();
}

/** The version selector stands at the top of the section on screen; in the emulator, in its toolbar once that is there. */
function placeVersions(route) {
  if (!versions || currentPath().split("/")[0] !== route) return;
  $(SECTIONS[route].root).before(versions.element);
  versions.setMode(route);
  if (route !== "simulate") return;
  mounted.simulate?.ready?.then(() => {
    if (currentPath().split("/")[0] === "simulate") mounted.simulate.root.querySelector(".sim-toolbar")?.prepend(versions.element);
  }).catch(() => {});
}

/** The element a route's detail points at, if any: a lesson, a feature card, a manual heading or a setting. */
async function routeTarget(path) {
  const [route, detail, more] = path.split("/");
  if (route === "simulate" && mounted.simulate && lesson?.id !== detail) {
    lesson?.destroy();
    lesson = null;
    if (detail) {
      const { startLesson } = await import("./lessons.js");
      if (currentPath() === `simulate/${detail}`) lesson = startLesson(mounted.simulate, detail, { onExit: () => navigate("simulate") });
    }
  }
  if (route === "discover" && detail === "features") return $("#all-features");
  if (route === "discover" && detail === "quickstart") return $("#quickstart");
  const page = pageOf(path);
  if (page === "learn/lessons") return detail === "lessons" ? null : mounted[page]?.show(detail) ?? null;
  if (page.startsWith("learn/")) return mounted[page]?.show(more) ?? null;
  if (route === "configure" && detail) return mounted.configure?.show(detail) ?? null;
  return null;
}

/** Show the section of the address at once, then its code, then the place in it. */
function renderRoute() {
  const path = currentPath();
  if (/^#(?:simulate|emulator)(?=\/|$)/.test(location.hash)) history.replaceState(history.state, "", routeHash(path));
  if (path === lastPath) return showing;
  const [route] = path.split("/"), page = pageOf(path);
  const firstLoad = !lastPath, samePage = page === lastPage;
  if (!samePage) mounted[lastPage]?.leave?.();
  lastPath = path;
  lastPage = page;
  for (const view of document.querySelectorAll("[data-view]")) view.hidden = view.dataset.view !== route;
  for (const part of document.querySelectorAll("[data-part]")) part.hidden = part.dataset.part !== page;
  for (const link of document.querySelectorAll("[data-route]")) {
    const active = link.dataset.route === (link.closest(".section-tabs") ? page : route);
    if (link.closest("#primary-nav")) link.classList.toggle("active", active);
    if (active) link.setAttribute("aria-current", "page");
    else link.removeAttribute("aria-current");
  }
  $(".nav-more > button").classList.toggle("active", Boolean($("#nav-more .active")));
  document.title = route === "discover" ? HOME_TITLE : `${$(page === route ? `#primary-nav [data-route="${route}"]` : `.section-tabs [data-route="${page}"]`).textContent} · ExtendRR Studio`;
  closeMenu();
  if (SECTIONS[page].versions) placeVersions(page);
  if (route === "install") mounted.install?.refreshConfig();
  mounted.simulate?.setActive(route === "simulate");
  if (!firstLoad) focusView(route, null);
  if (!samePage) toTop();
  return showing = arrive(path, route, firstLoad, samePage);
}
const toTop = () => window.scrollTo({ top: 0, behavior: "instant" });

/** The second half of a navigation: it ends early when another one has begun. */
async function arrive(path, route, firstLoad, samePage) {
  const before = document.activeElement;
  await open(pageOf(path));
  if (currentPath() !== path) return;
  mounted.simulate?.setActive(route === "simulate");
  if (route === "simulate") placeVersions(route);
  const target = await routeTarget(path);
  if (currentPath() !== path) return;
  const moved = document.activeElement !== before && document.activeElement !== document.body;   // the user is somewhere else already
  if (!firstLoad && !moved && (target || route === "simulate")) focusView(route, target);
  if (target) target.scrollIntoView({ block: "start" });
  else if (samePage) toTop();
}

/**
 * One rule for a job that takes long (a clip, a set video, stems, writing a stick): it goes on while another page is shown, its entry
 * in the menu says so, and the browser asks before the page is closed or loaded again.
 */
const jobs = new Set();
function working(page, on) {
  if (on) jobs.add(page); else jobs.delete(page);
  const routes = new Set([...jobs].map((job) => job.split("/")[0]));
  for (const link of document.querySelectorAll("#primary-nav a, .section-tabs a")) mark(link, link.closest(".section-tabs") ? jobs.has(link.dataset.route) : routes.has(link.dataset.route));
  mark($(".nav-toggle"), jobs.size > 0);
  mark($(".nav-more > button"), Boolean($("#nav-more .working")));
}
function mark(node, on) { node.classList.toggle("working", on); node.title = on ? "Still working" : ""; }
window.addEventListener("beforeunload", (event) => { if (jobs.size) event.preventDefault(); });
/* A file dropped beside the place for it would open instead of Studio, and what is on the pages would be lost. A file field takes drops itself. */
for (const type of ["dragover", "drop"]) window.addEventListener(type, (event) => {
  if (event.defaultPrevented || event.target.closest?.("input, textarea")) return;
  event.preventDefault();
  event.dataTransfer.dropEffect = "none";
});

document.addEventListener("click", (event) => {
  const link = event.target.closest("a[data-route]");
  if (!link) return;
  event.preventDefault();
  navigate(link.dataset.route);
});

$(".nav-toggle").addEventListener("click", () => {
  const open = $("#primary-nav").classList.toggle("open");
  $(".nav-toggle").setAttribute("aria-expanded", String(open));
});
$(".nav-more > button").addEventListener("click", () => more(!$(".nav-more").classList.contains("open")));
document.addEventListener("click", (event) => { if (!event.target.closest(".nav-more")) more(false); });
document.addEventListener("keydown", (event) => {
  if (event.key === "Escape" && $(".nav-more.open > button")) { more(false); $(".nav-more > button").focus(); return; }
  if (event.key !== "Escape" || !$("#primary-nav").classList.contains("open")) return;
  closeMenu();
  $(".nav-toggle").focus();
});
$(".skip-link").addEventListener("click", (event) => {
  event.preventDefault();   // #main is not a section: the address keeps naming the one on screen
  $("#main").focus();
  $("#main").scrollIntoView({ block: "start" });
});
showProject(document);
$("#clear-preferences").addEventListener("click", async () => {
  $("#preferences-status").textContent = await clearPreferences() ? "Cleared. Reload to see the defaults." : "The browser did not allow this.";
});
const noticesDialog = $("#notices-dialog");
/* A link with data-notices="<title>" opens its text here: a .md file as a page, not as its source. */
document.addEventListener("click", async (event) => {
  const link = event.target.closest?.("a[data-notices]");
  if (!link || event.ctrlKey || event.metaKey || event.shiftKey || event.altKey || !noticesDialog.showModal) return;
  event.preventDefault();
  const content = $("#notices-content"), page = link.pathname.endsWith(".md");
  $("#notices-title").textContent = link.dataset.notices; $("#notices-original").href = link.href;
  content.textContent = "Loading notices…"; content.classList.toggle("is-page", page);
  noticesDialog.showModal();
  try {
    const text = await fetchText(link.href, { name: "licence notices" });
    if (page) content.innerHTML = (await import("./markdown.js")).renderMarkdown(text.replace(/^# .*\n+/, "")).html;      // markdown.js escapes every piece of source text
    else content.textContent = text;
  } catch (error) { content.textContent = error.message; }
  try {
    const { current } = JSON.parse(await fetchText(new URL("../builds.json", import.meta.url)));
    if (current?.sourceArchive === "source.tar.gz") {
      $("#source-archive").href = "./source.tar.gz";
      $("#build-source").hidden = false;
      if (/^https:\/\/github\.com\/[\w.-]+\/[\w.-]+\/tree\/[a-f0-9]{40}$/i.test(current.sourceUrl)) {
        $("#source-revision").href = current.sourceUrl;
        $("#source-revision").textContent = current.dirty ? "Base source revision" : "Source revision";
        $("#source-revision").hidden = false;
      }
    }
  } catch { /* An unpackaged local checkout has no generated source archive. */ }
});
$("#close-notices").addEventListener("click", () => noticesDialog.close());
/* The version is not worth a wait: it comes when the page has nothing else to do. */
const whenIdle = globalThis.requestIdleCallback ?? ((task) => setTimeout(task, 300));
window.addEventListener("load", () => whenIdle(async () => {
  const [text, { settingsVersion }] = await Promise.all([releaseConfigText(), import("./releases.js")]);
  const version = settingsVersion(text);
  if (version) $(".version-tag").textContent = `v${version}`;
  $(".version-tag").hidden = !version;
}));
window.addEventListener("popstate", renderRoute);
window.addEventListener("hashchange", renderRoute);
window.addEventListener("beforeprint", () => { $("#quick-whole").open = true; });
$("#print-quickstart").addEventListener("click", () => window.print());      // css/discover.css prints the quickstart alone
installLightbox();
renderRoute();

export { navigate };
