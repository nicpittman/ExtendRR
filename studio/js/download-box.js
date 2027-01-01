/*
 * ExtendRR Studio: the download at the top of Install. One large button for the chosen version, and under it the settings file, the checksums and older versions.
 * The ZIP comes from the folder releases/ of this site, else from the release on GitHub (js/releases.js). Only a release with a published SHA-256 has a button.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. Browser only.
 */
import { download as saveFile, el, routeLink } from "./dom.js";
import { RELEASE_CONFIG_URL } from "./repo-files.js";
import { HOME_URL, hasHome } from "./project.js";
import { RELEASES_FOLDER, downloadUrl, settingsFileOf } from "./releases.js";

const SHOWN = 5;      // older versions; all others are on the release page
export const size = (bytes) => (bytes == null ? "" : bytes < 1e5 ? `${Math.max(1, Math.round(bytes / 1000))} KB` : `${(bytes / 1e6).toFixed(1)} MB`);
/** A link that saves: a browser would show a text file. */
const saves = (text, href, className) => el("a", { class: className, href, download: "", rel: "noopener", text });
const away = (text, href) => el("a", { class: "text-link", href, target: "_blank", rel: "noopener noreferrer", text });

/** What stands there without a file to offer. */
function nothing(picker) {
  const asked = picker.catalogue, page = hasHome() ? away("The release page ↗", `${HOME_URL}/releases`) : "";
  if (!asked) return el("p", { class: "download-none", text: "Looking for the newest version…" });
  if (picker.releases.length) return el("p", { class: "download-none" }, ["Studio cannot check this version, so there is no button for it. Choose another one below."]);
  return el("p", { class: "download-none" }, asked.reached ? [el("strong", { text: "Not out yet." }), " Until then, ", routeLink("try it in your browser", "simulate"), "."] : ["Studio could not ask GitHub for the newest version. ", page]);
}

/** picker: release-picker.js. getConfig(): { text, changes, problem } from Configure, or null. Returns { refresh() } for when those settings have changed. */
export function mountDownload(container, { picker, getConfig }) {
  function files(record) {
    const own = settingsFileOf(record.entries), mine = getConfig?.() ?? null;
    const links = [];
    if (record.version === picker.sourceVersion) {
      links.push(saves(`${own}, default settings`, RELEASE_CONFIG_URL.href, "text-link"));
      links.push(mine && !mine.problem ? el("button", { type: "button", class: "link-button", text: `${own}, my settings from Configure`, on: { click: () => saveFile(own, getConfig().text) } }) : routeLink("Choose my own settings", "configure"));
    }
    links.push(record.here ? saves("Checksums", new URL("SHA256SUMS.txt", RELEASES_FOLDER).href, "text-link") : away("Checksum and release page ↗", record.page));
    return links;
  }
  function refresh() {
    const record = picker.release, href = downloadUrl(record);
    if (!href) { container.replaceChildren(el("section", { class: "panel download-box" }, nothing(picker))); return; }
    const older = picker.releases.filter((other) => other !== record && downloadUrl(other));
    container.replaceChildren(el("section", { class: "panel download-box", "aria-label": "Download" }, [
      el("div", { class: "download-main" }, [
        saves(`Download ${record.zip.name}`, href, "button primary download-button"),
        el("p", { class: "download-about", text: [`Version ${record.version}${record.prerelease || record.version.startsWith("0.") ? " (beta)" : ""}`, size(record.zip.bytes), "firmware 1.08 only"].filter(Boolean).join(" · ") }),
      ]),
      el("ul", { class: "download-more" }, files(record).map((link) => el("li", {}, link))),
      older.length ? el("details", { class: "more-block" }, [el("summary", { text: "Other versions" }), el("ul", {}, older.slice(0, SHOWN).map((other) => el("li", {}, [saves(other.zip.name, downloadUrl(other), "text-link"), ` ${size(other.zip.bytes)}`])))]) : null,
    ].filter(Boolean)));
  }
  picker.subscribe(refresh);
  picker.watch(refresh);
  return { refresh };
}
