/*
 * ExtendRR Studio: the Configure section. Owns the panel's state (the parsed
 * ExtendRR.txt and the baseline it is compared with), the groups, Find, import,
 * export and reset. At first the page shows the starting points and a short list
 * (config-quick.js); "All features and settings", Find and an address such as
 * #configure/waveform open the rest. The rest is a list of features with their settings
 * (config-features.js), or, for an older source without that table, the groups of
 * config-groups.js. Rows, Color FX banks and Review live in config-rows.js,
 * config-banks.js and config-review.js; help text in config-groups.js. Settings the schema lacks are described by
 * config-derived.js, so a new ExtendRR module shows up by itself. Reads only
 * local files and the repository files Studio is served with.
 */
import {
  SETTINGS_SCHEMA, SETTING_ORDER, parseConfig, serializeConfig, validateConfig, settingValue, effectiveConfig,
} from "./config.js";
import { installProblem } from "./config-install.js";
import { CONFIG_GROUPS, BANK_KEYS, fileNotes } from "./config-groups.js";
import { derivedWarnings, deriveSetting, extraKeys } from "./config-derived.js";
import { parseReadme } from "./config-details.js";
import { loadDefaults, loadReleaseConfig, prepareExport } from "./config-io.js";
import { knownRow, syncRow, unknownRow, renderDetails } from "./config-rows.js";
import { buildBanks, syncBanks } from "./config-banks.js";
import { buildReview, changesOf, confirmDialog, renderReview } from "./config-review.js";
import { loadSourceSettings } from "./config-source.js";
import { loadPlayerLimits } from "./player-limits.js";
import { fetchManual, fetchText, loadReadme } from "./repo-files.js";
import { el, download, routeLink } from "./dom.js";
import { LEAVE_OUT, loadFeatureTable, plainName, readLeaveOut, settingOwner } from "./feature-table.js";
import { matchingPoint } from "./starting-points.js";
import { buildQuick, fillQuick, syncQuick } from "./config-quick.js";
import { buildFeatureList, buildJumps, buildStartingPoints, filterFeatures, openFeature, sortRows, startName, syncFeatures } from "./config-features.js";

const RELEASE_NAME = "the release file";
/** Which feature has a small picture: made by tools/feature-pictures.mjs from the emulator's own screens. */
const PICTURES = new URL("../assets/features/pictures.json", import.meta.url);

/** Settings that an older file says with another name: there the default needs its line (BEFORE[] in source/src/core/xrr_core.c). */
const OLDER_NAMES = { view: ["cdjview", "visualiser"], cdjview_layout: ["cdjview"], vj_picture: ["visualiser"], cdjview_look: ["cdjview_waves"], instant_sample: ["lizard"], preview: ["listen"] };

const own = (object, key) => Object.prototype.hasOwnProperty.call(object, key);
const plural = (count, word) => `${count} ${word}${count === 1 ? "" : "s"}`;

export class ConfigPanel {
  /**
   * onChange(values, panel) receives effectiveConfig(): every known key, as the player will read it.
   * onInstall(), when given, adds "Install with these settings" to Review.
   */
  constructor(container, { onChange, onInstall, fetch: fetchImpl } = {}) {
    if (!container?.append) throw new TypeError("ConfigPanel needs a DOM container");
    this.onChange = onChange;
    this.onInstall = onInstall;
    this.state = null;
    this.baseline = null; // { name, state, text }: what Changed markers and Review compare against
    this.defaults = null; // every setting and its default (source/config/defaults.txt), parsed: what "Back to default" gives
    this.table = null; // { features, rows, groups } of the C source (feature-table.js), or null: then the page has groups
    this.pictures = {}; // feature name -> file in assets/features/
    this.releaseText = null; // the one page we ship: what Configure starts from and exports
    this.fullText = null; // the list of every setting, with its comments
    this.notes = new Map(); // what ExtendRR.txt's own comments say about each key
    this.source = new Map(); // what the ExtendRR C source reads (config-source.js), once loaded
    this.rows = new Map(); // key -> { row, input, kind, changedEl, timingEl, keyEl, search, known }
    this.banks = new Map(); // bank key -> { line, summary, changedEl, selects, raw, search }
    this.groups = new Map(); // group id -> { box, rows, extra, more, summary, title }
    this.root = el("section", { class: "xrr-config-panel", "aria-label": "ExtendRR configuration editor" });
    container.append(this.root);
    this._build();
    this.readme = null;
    this.ready = this._loadRelease(fetchImpl);
    this.readmeReady = this._loadReadme(fetchImpl);
    this.sourceReady = null;            // the promise of _needSource(), once somebody opened more than the short list
    this.fetchImpl = fetchImpl;
  }

  /** The C source is several hundred files, and only the full list needs it: fetched when that opens. */
  _needSource() { return this.sourceReady ||= this.ready.then(() => this._loadSource(this.fetchImpl)); }

  /** Show or fold every feature and setting. */
  openAll(open = true) {
    this.allOpen = open;
    this.allButton.setAttribute("aria-expanded", String(open));
    this.groupsBox.hidden = !this.enabled || !(open || this.filtering);
    if (open) this._needSource();
  }

  /** Rows for modules that are only in the C source so far. Runs last: the page is usable without it. */
  async _loadSource(fetchImpl) {
    this.source = await loadSourceSettings(fetchImpl);
    if (!this.state || !this.source.size) return;
    this._extraRows();
    this._sync();
    this._filter();
  }

  async _loadRelease(fetchImpl) {
    this.status.textContent = "Loading the release settings…";
    [this.table, this.pictures] = await Promise.all([loadFeatureTable(fetchImpl),
      fetchText(PICTURES, fetchImpl ? { fetchImpl } : {}).then(JSON.parse).catch(() => ({}))]);
    this._layout();
    try {
      [this.releaseText] = await Promise.all([loadReleaseConfig(fetchImpl), loadPlayerLimits(fetchImpl)]);
    } catch (error) {
      if (!this.state) {
        this.loadError.textContent = `${error.message} Import your ExtendRR.txt to edit it.`;
        this.loadError.hidden = false;
        this.status.textContent = "";
      }
      return;
    }
    this.fullText = await loadDefaults(fetchImpl, this.releaseText);
    this.defaults = parseConfig(this.fullText);
    if (this.state) return; // the user imported a file while this was loading
    this._load(this.releaseText, this.table ? startName(this, this.defaults) : RELEASE_NAME);
    this.status.textContent = "";
  }

  /** The manual, for Details. Optional: without it Details still work from the schema and ExtendRR.txt. */
  async _loadReadme(fetchImpl) {
    try {
      this.readme = parseReadme(await (fetchImpl ? fetchManual({ fetchImpl }) : loadReadme()));
    } catch {
      this.readme = parseReadme("");
    }
    for (const key of this.rows.keys()) renderDetails(this, key);
  }

  /* ---------------------------------------------------------------- build */

  _build() {
    this.fileInput = el("input", {
      type: "file", accept: ".txt,text/plain", hidden: true, "aria-label": "Import ExtendRR.txt",
      on: { change: () => this._importFile() },
    });
    // Hands these settings to Install; app.js supplies onInstall. Install re-reads them when it verifies and plans.
    this.installButton = el("button", {
      type: "button", class: "button primary", text: "Install with these settings →", hidden: typeof this.onInstall !== "function",
      on: { click: () => this.onInstall?.() },
    });
    this.exportButton = el("button", {
      type: "button", class: "button secondary", text: "Export ExtendRR.txt", on: { click: () => this.exportFile() },
    });
    this.resetButton = el("button", {
      type: "button", class: "button secondary", text: "Reset to release", on: { click: () => this._confirmReset() },
    });
    this.changeText = el("span");
    this.reviewLink = el("button", {
      type: "button", class: "xrr-cp-link", text: "Review", on: { click: () => this._openReview() },
    });
    this.changeSummary = el("p", { class: "xrr-cp-summary", role: "status" }, [this.changeText, " ", this.reviewLink]);
    const toolbar = el("div", { class: "xrr-cp-toolbar", role: "group", "aria-label": "Configuration actions" }, [
      this.changeSummary, this.installButton, this.exportButton,
      el("button", { type: "button", class: "button secondary", text: "Import file", on: { click: () => this.fileInput.click() } }),
      this.resetButton, this.fileInput,
    ]);
    const links = el("p", { class: "xrr-cp-links" }, [
      routeLink("Preview screen →", "simulate"),
      el("span", { class: "xrr-cp-note", text: "The emulator starts with these settings." }),
    ]);
    this.loadError = el("p", { class: "notice warning", role: "alert", hidden: true });
    this.status = el("p", { class: "xrr-cp-status", role: "status", "aria-live": "polite" });
    this.messages = el("div", { class: "xrr-cp-messages", "aria-live": "polite" });

    this.find = el("input", {
      id: "xrr-cp-find", type: "search", autocomplete: "off", spellcheck: false,
      placeholder: "Name, button or word, such as waveform", on: { input: () => this._filter(), focus: () => this._needSource() },
    });
    this.findStatus = el("span", { class: "xrr-cp-find-status", "aria-live": "polite" });
    const findBox = el("div", { class: "xrr-cp-find", role: "search" }, [
      el("label", { htmlFor: "xrr-cp-find", text: "Find a setting" }), this.find, this.findStatus,
    ]);

    this.pointsBox = el("div");
    this.allButton = el("button", {
      type: "button", class: "xrr-cq-all", text: "All features and settings", "aria-expanded": "false", "aria-controls": "xrr-cp-all",
      on: { click: () => this.openAll(!this.allOpen) },
    });
    this.groupsBox = el("div", { id: "xrr-cp-all", class: "xrr-cp-groups" });
    this.noMatch = el("p", { class: "xrr-cp-note", hidden: true });

    this.root.append(
      this.pointsBox, this.loadError, this.status, this.messages, buildQuick(this),
      el("div", { class: "xrr-cq-more" }, [this.allButton, findBox]), this.noMatch, this.groupsBox, toolbar, links, buildReview(this),
    );
    this._setEnabled(false);
  }

  /** Every place a setting can be in: the features of this source, or the groups when it has no table of them. */
  _layout() {
    const other = {
      id: "other", title: "Other settings", main: [], more: [], advanced: true,
      note: "Advanced and experimental settings, including modules found in the C source but not in ExtendRR.txt. Studio keeps unfamiliar settings unchanged.",
    };
    if (this.table) {
      this.owner = settingOwner(this.table.features, this.table.rows);
      this.menuRows = new Map(this.table.rows.filter((row) => row.key).map((row) => [row.key, row]));
      this.pointsBox.replaceChildren(buildStartingPoints(this));
      this.groupsBox.classList.add("is-features");
      this.quickBox.after(this._buildGroup(CONFIG_GROUPS.find(({ id }) => id === "tests")));      // its one row belongs to no feature: it stays in view
      this.groupsBox.append(...buildFeatureList(this), this._buildGroup(other));
      this.allButton.textContent = `All ${this.table.features.length - 1} features and their settings`;
      this.groupsBox.prepend(buildJumps(this.groupsBox));
      for (const key of SETTING_ORDER) {
        if ((BANK_KEYS.includes(key) && key !== "colorfx") || this.rows.has(key)) continue;
        const group = this.groups.get(`feature-${this.owner(key)?.name}`) ?? this.groups.get("other");
        group.rows.append(knownRow(this, key, group.title));
        if (key === "colorfx") group.rows.append(buildBanks(this));
      }
      this.resetButton.textContent = "Undo my changes";
      return;
    }
    for (const group of CONFIG_GROUPS) this.groupsBox.append(this._buildGroup(group));
    this.groupsBox.append(this._buildGroup(other));
    // Any schema key not placed in a group still gets a row, so nothing is ever hidden.
    const placed = new Set(CONFIG_GROUPS.flatMap((group) => [...group.main, ...group.more]));
    for (const key of SETTING_ORDER) {
      if (!placed.has(key) && !BANK_KEYS.includes(key)) this.groups.get("other").rows.append(knownRow(this, key, "Other"));
    }
  }

  _buildGroup(group) {
    const headingId = `xrr-cp-group-${group.id}`;
    const rows = el("div", { class: "xrr-cp-rows" });
    for (const key of group.main) {
      rows.append(knownRow(this, key, group.title));
      if (key === "colorfx") rows.append(buildBanks(this));
    }
    const extra = el("div", { class: "xrr-cp-rows", dataset: { extra: "" } });
    let more = null;
    let summary = null;
    if (group.more.length) {
      summary = el("summary", { text: "More options" });
      more = el("details", { class: "xrr-cp-more" }, [
        summary, el("div", { class: "xrr-cp-rows" }, group.more.map((key) => knownRow(this, key, group.title))),
      ]);
    }
    const note = group.note ? el("p", { class: "xrr-cp-group-note", text: group.note }) : null;
    const heading = el("h2", { id: headingId, text: group.title });
    let box;
    if (group.advanced) {
      summary = el("summary", {}, heading);
      box = el("details", { class: "xrr-cp-group is-advanced", dataset: { group: group.id } }, [summary, note, rows, extra]);
    } else {
      box = el("section", { class: "xrr-cp-group", "aria-labelledby": headingId, dataset: { group: group.id } },
        [heading, note, rows, extra, more]);
    }
    if (group.id === "other") box.classList.add("is-other");
    this.groups.set(group.id, { box, rows, extra, more, summary, title: group.title, advanced: !!group.advanced });
    return box;
  }

  /** The value a row shows: what the file sets, else the player's default where known. */
  valueOf(key) {
    const entry = this.rows.get(key);
    if (own(SETTINGS_SCHEMA, key)) return settingValue(this.state, key);
    return String(own(this.state, key) ? this.state[key] : this.defaultOf(key) ?? entry?.spec.fallback ?? this.source.get(key.toLowerCase())?.fallback ?? "");
  }

  /** The group box for a derived setting. A new "# --- Section ---" in ExtendRR.txt gets a group of its own. */
  groupFor(spec) {
    const owner = this.table && this.groups.get(`feature-${this.owner(spec.key)?.name}`);
    if (owner || this.table) return owner || this.groups.get("other");
    if (this.groups.has(spec.group) && (spec.group !== "other" || !spec.section)) return this.groups.get(spec.group);
    const id = `file-${spec.section.toLowerCase().replace(/[^a-z0-9]+/g, "-")}`;
    if (!this.groups.has(id)) {
      const box = this._buildGroup({ id, title: spec.section, main: [], more: [] });
      this.groupsBox.insertBefore(box, this.groupsBox.querySelector(".is-advanced"));
    }
    return this.groups.get(id);
  }

  _switchOn(key) { return settingValue(this.state, key) === "on"; }

  _toggleColorFx() {
    const value = settingValue(this.state, "colorfx");
    this._set("colorfx", value === "off" ? this.previousColorFx || "stock" : "off");
  }

  _openReview() {
    this.review.open = true;
    renderReview(this);
    this.review.scrollIntoView({ block: "start" });
    this.reviewSummary.focus();
  }

  /* ----------------------------------------------------------------- state */

  /** The starting point that includes what these settings include, or null. */
  pointOf() { return this.table && this.state ? matchingPoint(this.state, this.table.features) : null; }

  changeCount() { return this.state ? changesOf(this).length : 0; }

  /** What a setting is without a line, in the row's words, or null when nothing says it. */
  defaultOf(key) {
    if (!this.defaults) return null;
    if (own(SETTINGS_SCHEMA, key)) return settingValue(this.defaults, key);
    return own(this.defaults, key) ? String(this.defaults[key]) : this.rows.get(key)?.spec.fallback ?? null;
  }
  /** Is it in the list of every setting? Then it needs no line. */
  hasDefault(key) { return Boolean(this.defaults) && own(this.defaults, key.toLowerCase()); }

  /** "Back to default": the line goes, or has the default where the open file has a line for it. */
  _restore(key) {
    if (own(this.defaults, key)) { this._set(key, this.defaults[key]); return; }
    if (own(this.baseline.state, key) && this.defaultOf(key) !== null) { this._set(key, this.defaultOf(key)); return; }
    delete this.state[key];
    this._sync();
    this._notify();
  }

  /** What the user sets is written to the exported file. Its default needs no line, so the file stays short: a line the open file has stays. */
  _set(key, value) {
    if (!this.state) return;
    if (this._needsNoLine(key, String(value))) delete this.state[key];
    else this.state[key] = String(value);
    this._sync();
    this._notify();
  }

  _needsNoLine(key, value) {
    if (!this.defaults || !own(this.defaults, key) || own(this.baseline.state, key)) return false;
    if (OLDER_NAMES[key]?.some((name) => own(this.state, name))) return false;
    return value.trim().toLowerCase() === String(this.defaults[key]).toLowerCase();
  }

  _setEnabled(enabled) {
    for (const button of [this.exportButton, this.resetButton, this.loaderButton, this.installButton]) button.disabled = !enabled;
    this.enabled = enabled;
    this.groupsBox.hidden = !enabled || !(this.allOpen || this.filtering);
    this.pointsBox.hidden = this.quickBox.hidden = !enabled;
    this.allButton.disabled = !enabled;
    this.changeSummary.hidden = !enabled;
    this.find.disabled = !enabled;
  }

  _load(text, name) {
    this.state = parseConfig(text);
    this.baseline = { name, text, state: parseConfig(text) };
    this.notes = fileNotes(this.fullText);
    for (const [key, note] of fileNotes(text)) if (note.help || !this.notes.has(key)) this.notes.set(key, note);      // the DJ's own words first; the page we ship has short ones behind its lines
    this.previousColorFx = null;
    this._extraRows();
    this.loadError.hidden = true;
    this._setEnabled(true);
    this._sync();
    this._filter();
  }

  /** Rebuild the rows the schema does not cover: keys in the open file, the release file and the C source. */
  _extraRows() {
    for (const [key, entry] of this.rows) {
      if (entry.known) continue;
      entry.row.remove();
      this.rows.delete(key);
    }
    for (const [id, group] of this.groups) {
      if (!id.startsWith("file-")) continue;
      group.box.remove();
      this.groups.delete(id);
    }
    const written = Object.keys(this.state).filter((key) => !own(SETTINGS_SCHEMA, key.toLowerCase()));
    const spelled = new Set(written.map((key) => key.toLowerCase()));
    for (const key of [...written, ...extraKeys(this).filter((key) => !spelled.has(key))]) {
      const lower = key.toLowerCase();
      if (this.table && lower === LEAVE_OUT) continue;     // the list itself shows it
      unknownRow(this, key, deriveSetting(key, { shipped: this.defaults && own(this.defaults, lower) ? String(this.defaults[lower]) : null, note: this.notes.get(lower), source: this.source.get(lower), menu: this.menuRows?.get(lower), value: this.state[key] }));
    }
    if (this.table) sortRows(this);
    fillQuick(this);
  }

  _sync() {
    const validation = validateConfig(this.state);
    const derived = new Map([...this.rows].filter(([, entry]) => !entry.known).map(([key, entry]) => [key, entry.spec]));
    // Without the C source (it comes last) a word it knows could look wrong.
    for (const item of this.source.size ? derivedWarnings(this.state, derived) : []) validation.issues.push({ level: "warning", code: "DERIVED", ...item });
    const invalid = new Set(validation.issues.filter((item) => item.level === "error" && item.key).map((item) => item.key));
    const changes = changesOf(this);
    const changed = new Set(changes.map((change) => change.key));
    if (this.table) {
      const { unknown } = readLeaveOut(this.state[LEAVE_OUT], this.table.features);
      if (unknown.length) validation.issues.push({ level: "warning", code: "LEAVE_OUT", key: null, message: `leave_out names something this version does not have: ${unknown.join(", ")}. These names have no effect.` });
    }
    for (const [key, entry] of this.rows) syncRow(this, key, entry, changed.has(key), invalid.has(key));
    syncBanks(this, changed, invalid);
    syncQuick(this, changed, invalid);
    this._syncGroups(changed);
    if (this.table) syncFeatures(this, changed);
    if (this.table) this.resetButton.disabled = !changes.length;
    this.changeText.textContent = changes.length
      ? `${plural(changes.length, "change")} from ${this.baseline.name}.`
      : `No changes from ${this.baseline.name}.`;
    this.reviewLink.hidden = !changes.length;
    this._renderMessages(validation);
    renderReview(this);
  }

  /** "More options" and Advanced say how many changes they hold, so nothing changed is out of sight. */
  _syncGroups(changed) {
    for (const [id, group] of this.groups) {
      const inside = (container) => [...(container?.querySelectorAll("[data-key]") || [])]
        .filter((node) => changed.has(node.dataset.key)).length;
      if (group.more) {
        const count = inside(group.more);
        group.summary.textContent = count ? `More options · ${plural(count, "change")}` : "More options";
      }
      if (group.advanced) {
        const count = inside(group.box);
        group.summary.firstChild.textContent = count ? `${group.title} · ${plural(count, "change")}` : group.title;
      }
      if (id === "other") group.box.hidden = !group.rows.children.length && !group.extra.children.length;
    }
  }

  /* ------------------------------------------------------------------ find */

  _filter() {
    const words = this.find.value.trim().toLowerCase().split(/\s+/).filter(Boolean);
    const filtering = this.filtering = words.length > 0;
    this.quickBox.hidden = filtering || !this.enabled;
    this.groupsBox.hidden = !this.enabled || !(filtering || this.allOpen);
    const allDetails = [...this.groupsBox.querySelectorAll("details.xrr-cp-more, details.is-advanced")];
    if (filtering && !this.savedOpen) this.savedOpen = new Map(allDetails.map((details) => [details, details.open]));
    const hit = (text) => words.every((word) => text.includes(word));
    let matches = 0;
    for (const entry of this.rows.values()) {
      const show = !filtering || hit(entry.search);
      entry.row.hidden = !show;
      if (filtering && show) matches += 1;
    }
    for (const [key, bank] of this.banks) {
      const show = !filtering || hit(`${bank.search} ${bank.summary.textContent}`.toLowerCase())
        || (key === "colorfx" && !this.rows.get("colorfx").row.hidden);
      bank.line.hidden = !show;
      if (filtering && show && !this.bankBox.hidden) matches += 1;
    }
    const found = this.table ? filterFeatures(this, words) : null;
    for (const [id, group] of this.groups) {
      if (id.startsWith("feature-")) continue;
      const visible = [...group.box.querySelectorAll(".xrr-cp-field, .xrr-cp-bank-line")].some((node) => !node.hidden);
      group.box.classList.toggle("is-filtered-out", filtering && !visible);
    }
    for (const details of allDetails) {
      if (filtering) details.open = [...details.querySelectorAll(".xrr-cp-field")].some((node) => !node.hidden);
      else if (this.savedOpen) details.open = this.savedOpen.get(details) ?? false;
    }
    if (!filtering) this.savedOpen = null;
    if (found) matches = found.features + found.settings;
    this.findStatus.textContent = !filtering ? "" : !found ? `${plural(matches, "setting")} found.`
      : `${[found.features ? plural(found.features, "feature") : "", found.settings ? plural(found.settings, "setting") : ""].filter(Boolean).join(" and ") || "Nothing"} found.`;
    this.noMatch.textContent = `No setting matches "${this.find.value.trim()}". Try a shorter word.`;
    this.noMatch.hidden = !filtering || matches > 0;
  }

  /* -------------------------------------------------------------- messages */

  _renderMessages(validation) {
    this.messages.replaceChildren(...validation.issues.map((item) => el("p", {
      class: `notice ${item.level === "error" ? "error" : "warning"}`,
      role: item.level === "error" ? "alert" : null,
      text: `${item.level === "error" ? "Error" : "Warning"}: ${item.key ? `${SETTINGS_SCHEMA[item.key]?.label || this.rows.get(item.key)?.spec.label || item.key}: ` : ""}${item.message}`,
    })));
  }

  _notify() {
    if (typeof this.onChange === "function") this.onChange(effectiveConfig(this.state), this);
  }

  /* ------------------------------------------------------- import, export */

  _confirmReset() {
    if (this.table) {
      confirmDialog(this.root, `Go back to ${this.baseline.name}? Your changes since then will be lost.`, () => {
        this.openText(this.baseline.text, this.baseline.name);
        this.status.textContent = `${this.baseline.name} is loaded again.`;
      });
      return;
    }
    confirmDialog(this.root, "Replace the current settings with the release ExtendRR.txt? Unsaved changes will be lost.", async () => {
      if (!this.releaseText) {
        try {
          this.releaseText = await loadReleaseConfig();
          this.fullText = await loadDefaults(undefined, this.releaseText);
          this.defaults = parseConfig(this.fullText);
        } catch (error) {
          this.status.textContent = error.message;
          return;
        }
      }
      this._load(this.releaseText, RELEASE_NAME);
      this.status.textContent = "Reset to the release settings.";
      this._notify();
    });
  }

  /** Open settings text as the new start. */
  openText(text, name) {
    this._load(text, name);
    this._notify();
  }

  /** The row of a setting or the line of a feature, opened and in view; before the page is ready, as soon as it is. */
  show(id) {
    if (!this.state) { this.ready.then(() => { if (this.state) this.show(id)?.scrollIntoView({ block: "start" }); }); return null; }
    this.openAll();
    if (id === "all") return this.groupsBox;
    const name = [...(this.items?.keys() ?? [])].find((feature) => feature && plainName(feature) === plainName(id));
    if (name) return openFeature(this, name);
    const row = [...this.root.querySelectorAll("[data-key]")].find((entry) => entry.dataset.key === id);
    if (row?.closest("details")) row.closest("details").open = true;
    if (row && this.table) openFeature(this, this.owner(id)?.name);
    return row ?? null;
  }

  importText(text, name = "the imported file") {
    this._load(text, name);
    this._needSource();
    this.status.textContent = "Imported. The file stays on this computer. Comments, line order and unknown settings are kept.";
    this._notify();
    return this.state;
  }

  async _importFile() {
    const file = this.fileInput.files?.[0];
    if (!file) return;
    try {
      this.importText(await file.text(), `the imported ${file.name}`);
    } catch (error) {
      this.status.textContent = `Import failed: ${error.message}`;
    } finally {
      this.fileInput.value = "";
    }
  }

  /** Download only; no network or persistent storage is used. */
  exportFile({ loaderCopy = false } = {}) {
    const result = prepareExport(this.state, { loaderCopy });
    if (result.error) {
      this.status.textContent = result.error;
      return null;
    }
    download(result.filename, result.text);
    this.status.textContent = loaderCopy
      ? `Saved ${result.filename}: the ${result.lines} lines the loader copies, without comments.`
      : `Saved ${result.filename}. Comments, order and unknown settings are kept.`;
    return result;
  }

  /**
   * What Install needs: { text, changes, problem }. problem is why these settings
   * cannot be written to a stick (installProblem in config-install.js), else "".
   */
  installState() {
    if (!this.state) return null;
    const text = serializeConfig(this.state);
    const problem = installProblem(text);
    return { text, changes: this.changeCount(), problem };
  }

  getState() { return this.state; }
  validate() {
    return this.state ? validateConfig(this.state) : { valid: false, errors: ["No settings loaded."], warnings: [], issues: [] };
  }
  serialize() { return this.state ? serializeConfig(this.state) : ""; }
  destroy() { this.root.remove(); }
}

/** Mount Configure in container. callbacks.onChange runs on every edit. */
export function createConfigPanel(container, callbacks) {
  return new ConfigPanel(container, callbacks);
}
