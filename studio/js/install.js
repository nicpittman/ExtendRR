/*
 * ExtendRR Studio: the Install section. Manual steps first, then an optional
 * assisted copy in browsers with File System Access. The version picker is
 * release-picker.js; the checks behind every write are release-verify.js
 * (ZIP), install-plan.js (what may change) and install-usb.js (the write and
 * read-back). Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { stickProblem } from "./stick-access.js";
import { installProblem, shortFileNote, tooLarge } from "./config-install.js";
import { getLoaderReport } from "./config.js";
import { download as saveFile, el, routeLink } from "./dom.js";
import { ROOT_FILES, planInstall } from "./install-plan.js";
import { confirmInstall, inspectUsbRoot } from "./install-usb.js";
import { FIRST_LIMITS, loadPlayerLimits, playerLimits } from "./player-limits.js";
import { ReleaseMismatchError, verifyReleaseZip } from "./release-verify.js";
import { SETTINGS_FILES, productOf, releaseName, releasePolicy, settingsFileOf, settingsRead, zipOnSite } from "./releases.js";
import { TEST_MODES, testModeOf, withTestMode } from "./test-mode.js";
import { MAX_ZIP } from "./zip.js";

function recoveryView(title, error, recovery) {
  const list = (items) => el("ul", {}, items.map((item) => el("li", { text: item })));
  return el("div", { class: "notice error", role: "alert" }, [
    el("strong", { text: title }),
    error ? el("p", { text: error }) : null,
    recovery.changed.length ? el("p", { text: "Files changed at the top level of the stick:" }) : null,
    recovery.changed.length ? list(recovery.changed) : null,
    recovery.uncertain.length ? el("p", { text: `Not confirmed, may be partly written: ${recovery.uncertain.join(", ")}` }) : null,
    recovery.backups.length ? el("p", { text: `Checked backups: ${recovery.backups.join(", ")}` }) : null,
    el("p", { text: "What to do now:" }),
    el("ol", {}, recovery.steps.map((step) => el("li", { text: step }))),
  ]);
}

/** What the settings file of the chosen release is called: RRMODS.txt in the releases of RRMODS, else ExtendRR.txt. */
const settingsName = (picker) => settingsFileOf(picker.release?.entries) ?? SETTINGS_FILES[0];
/** That name in a sentence of the page; it follows the version that is chosen. */
function settingsWord(picker) {
  const node = el("span", { text: settingsName(picker) });
  picker.subscribe(() => { node.textContent = settingsName(picker); });
  return node;
}

/** A settings file as text. One that is too long for this version is not read. */
async function settingsText(file, limits) {
  const long = tooLarge(file.size, limits);
  if (long) throw new Error(long);
  return file.text();
}

/** Why a ZIP did not match, naming the release it does match when Studio knows it. */
function mismatchMessage(error, chosen, picker) {
  const other = error instanceof ReleaseMismatchError ? picker.findBySha(error.sha256) : null;
  if (other && other !== chosen) return `This ZIP is ${releaseName(other)}, not ${chosen.version}. Choose ${other.tag} in the version list above, or choose the ${chosen.zip.name} file.`;
  return error.message;
}

/** How much of its settings file the chosen release reads: its own numbers, the source's when it is that version, else the smallest there have been. */
export const limitsOf = (record, sourceVersion) => record?.limits ?? (record && record.version === sourceVersion ? playerLimits() : FIRST_LIMITS);

/**
 * Release ZIP and configuration choice for the version chosen in picker.
 * getConfig() returns Configure's { text, changes, problem } or null; it is
 * read live, so the latest edits are what gets verified and planned.
 * Calls onVerified({ files, sha256, configText, sourceText, configFile, fromConfigure, testMode, version }) or onChange().
 * sourceText: the chosen settings as they were read; configText: with the test mode that was chosen here. testMode: that choice when
 * no settings were chosen, so that a file already on the stick can keep everything but this line.
 */
function releaseChooser({ onVerified, onChange, getConfig, picker }) {
  const zip = el("input", { type: "file", accept: ".zip,application/zip", required: true });
  const config = el("input", { type: "file", accept: ".txt,text/plain" });
  const useEditor = el("input", { type: "checkbox" });
  const useLabel = el("label", { class: "check-field" }, [useEditor, " Use the configuration from Configure"]);
  const mode = el("select", {}, TEST_MODES.map(({ value, purpose }) => el("option", { value, text: purpose })));
  const modeLabel = el("label", { class: "file-field" }, ["This stick is ", mode]);
  let modeChosen = false;                        // only a choice made here is written: a file keeps its own line without one
  const source = el("div", { class: "config-source", "aria-live": "polite", hidden: true });
  const verify = el("button", { type: "button", class: "button secondary", text: "Verify release" });
  const saveConfig = el("button", { type: "button", class: "button secondary" }, ["Download ", settingsWord(picker)]);
  let cached;
  const output = el("p", { class: "status-line", "aria-live": "polite" });
  let revision = 0;
  let seenText = getConfig?.()?.text;
  const clear = () => { revision += 1; output.textContent = ""; onChange(); };

  /** The line in the chosen settings; For playing while nothing is chosen. */
  async function showMode() {
    modeLabel.hidden = picker.release?.version !== picker.sourceVersion;      // an older version has no such setting
    if (modeLabel.hidden) modeChosen = false;
    if (modeChosen) return;
    const file = useEditor.checked ? null : config.files?.[0];
    const text = useEditor.checked ? getConfig?.()?.text : file && !tooLarge(file.size) ? await file.text().catch(() => "") : "";
    if (!modeChosen) mode.value = testModeOf(text);
  }

  /** Show or hide the Configure option, and say plainly which settings Install will use. */
  function showSource() {
    const editor = picker.release?.version === picker.sourceVersion ? getConfig?.() ?? null : null;
    showMode();
    useLabel.hidden = !editor;
    if (!editor) useEditor.checked = false;
    source.hidden = !useEditor.checked;
    if (!useEditor.checked) return;
    const releaseOnly = el("button", { type: "button", class: "link-button", text: `Use the ${settingsName(picker)} of the release`, on: { click: useRelease } });
    source.replaceChildren(
      el("p", {}, [
        el("strong", { text: `Using your settings from Configure (${editor.changes ? `${editor.changes} change${editor.changes === 1 ? "" : "s"}` : "no changes"}).` }), " ",
        routeLink("Edit in Configure →", "configure"), " · ", releaseOnly,
      ]),
      editor.problem ? el("p", { class: "notice error", role: "alert", text: `These settings cannot be installed. ${editor.problem}` }) : "",
    );
  }
  function useRelease() {
    useEditor.checked = false;
    modeChosen = false;
    config.value = "";
    clear();
    showSource();
  }
  zip.addEventListener("change", clear);
  mode.addEventListener("change", () => { modeChosen = true; clear(); });
  config.addEventListener("change", () => { modeChosen = false; if (config.files?.[0]) useEditor.checked = false; clear(); showSource(); });
  useEditor.addEventListener("change", () => { modeChosen = false; clear(); showSource(); });
  showSource();
  async function prepare({ exportConfig = false } = {}) {
    if (!exportConfig) clear();
    const current = revision;
    const chosen = picker.release;
    verify.disabled = saveConfig.disabled = true;
    output.textContent = exportConfig ? `Preparing ${settingsName(picker)}…` : "Checking release files…";
    try {
      if (!chosen) throw new Error("Choose an ExtendRR version at the top of this page first.");
      if (!chosen.installable) throw new Error(chosen.problem);
      await loadPlayerLimits();
      let verified;
      try {
        if (zip.files?.[0]) {
          if (zip.files[0].size > MAX_ZIP) throw new Error(`ZIP is too large (limit ${MAX_ZIP} bytes).`);
          verified = await verifyReleaseZip(await zip.files[0].arrayBuffer(), { release: releasePolicy(chosen) });
        } else if (cached?.record === chosen) {
          verified = cached.verified;
        } else {
          // Published snapshots include the original release ZIPs. Use those bytes
          // directly, with the same digest and entry checks as an imported file.
          const response = await fetch(zipOnSite(chosen));
          if (!response.ok) throw new Error(`Download ${chosen.zip.name} and choose it under "Use a downloaded file" to continue.`);
          verified = await verifyReleaseZip(await response.arrayBuffer(), { release: releasePolicy(chosen) });
          cached = { record: chosen, verified };
        }
      } catch (error) {
        throw new Error(mismatchMessage(error, chosen, picker), { cause: error });
      }
      const editor = useEditor.checked ? getConfig?.() : null;
      if (useEditor.checked && !editor) throw new Error(`Configure has no settings to use. Open Configure, or use the ${verified.settings} of the release.`);
      const configFile = editor ? null : config.files?.[0] ?? null;
      const limits = limitsOf(chosen, picker.sourceVersion);
      const sourceText = editor ? editor.text : configFile ? await settingsText(configFile, limits) : undefined;
      if (current !== revision) return;
      const own = new TextDecoder().decode(verified.files[verified.settings]);
      const chosenMode = modeChosen && !modeLabel.hidden ? mode.value : null;
      const wanted = chosenMode ? withTestMode(sourceText ?? own, chosenMode) : sourceText;
      const configText = sourceText === undefined && wanted === own ? undefined : wanted;
      const problem = installProblem(configText ?? own, limits);
      if (problem) {
        output.textContent = `Verified ${productOf(verified.settings)} ${verified.version} SHA-256. This configuration cannot be used: ${problem}`;
        return;
      }
      if (exportConfig) {
        saveFile(verified.settings, configText ?? verified.files[verified.settings]);
        output.textContent = `Downloaded ${verified.settings} for ${productOf(verified.settings)} ${verified.version}. Copy it to the top level of the stick.`;
        return;
      }
      output.textContent = `Verified ${productOf(verified.settings)} ${verified.version} SHA-256. ${configText === undefined
        ? `Ready to copy the release files. If the stick already has an ${verified.settings}, Studio keeps your file by default.`
        : "Ready to copy your settings."}`;
      onVerified({ ...verified, configText, sourceText, configFile, limits, fromConfigure: Boolean(editor), testMode: sourceText === undefined ? chosenMode : null });
    } catch (error) {
      if (current === revision) output.textContent = error.message;
    } finally { verify.disabled = saveConfig.disabled = false; }
  }
  verify.addEventListener("click", () => prepare());
  saveConfig.addEventListener("click", () => prepare({ exportConfig: true }));
  const element = el("div", { class: "form-stack" }, [
    useLabel,
    source,
    modeLabel,
    el("div", { class: "button-row" }, [saveConfig, verify]),
    el("details", { class: "install-file-options" }, [
      el("summary", { text: "Use a downloaded file or import settings" }),
      el("label", { class: "file-field" }, ["Release ZIP ", zip]),
      el("label", { class: "file-field" }, ["Optional ", settingsWord(picker), " ", config]),
    ]),
    output,
  ]);
  return {
    element,
    reset() { clear(); showSource(); },
    /** Configure changed: a verification made with older settings is dropped. */
    refreshConfig() {
      const next = getConfig?.()?.text;
      if (next !== seenText && useEditor.checked) clear();
      seenText = next;
      showSource();
    },
    /** Choose Configure's settings, as its "Install with these settings" button asks. */
    useConfigure() {
      config.value = "";
      modeChosen = false;
      useEditor.checked = picker.release?.version === picker.sourceVersion && Boolean(getConfig?.());
      clear();
      showSource();
    },
  };
}

/** Why a verified release and its settings are out of date, or "". Read right before the first write. */
async function outOfDate(release, { isCurrent, getConfig, backedUp }) {
  // A file changed on disk since it was chosen no longer reads, or reads differently.
  const text = release.configFile ? await settingsText(release.configFile, release.limits).catch(() => null) : release.sourceText;
  if (text !== release.sourceText) return "The chosen settings file changed. Choose it and verify again.";
  if (!isCurrent()) return "The release or configuration changed. Verify it again.";
  if (release.fromConfigure && getConfig?.()?.text !== release.sourceText) return "Your settings changed in Configure. Verify the release again to use them.";
  return backedUp() ? "" : "Back up the entire USB stick and tick the box first.";
}

/**
 * The manifest review. show(manifest) resolves true only when the user presses
 * the confirm button; close() takes the question away, as a no.
 */
function manifestReview(container) {
  let answer = null;
  const finish = (value) => { container.replaceChildren(); answer?.(value); answer = null; };
  return {
    close: () => finish(false),
    show: (manifest) => new Promise((resolve) => {
      answer = resolve;
      const write = el("button", { type: "button", class: "button primary", text: "Write these changes", on: { click: () => finish(true) } });
      container.replaceChildren(el("div", { class: "notice warning" }, [
        el("strong", { text: `Review the changes to the selected stick (${manifest.product} ${manifest.version})` }),
        el("p", { text: `Destination folder: ${manifest.targetName || "Selected folder"}` }),
        el("ol", {}, manifest.operations.map((op) => el("li", { text: op.description }))),
        manifest.settingsNote ? el("p", { text: manifest.settingsNote }) : null,
        el("details", {}, [el("summary", { text: "Settings the player will read" }),
          el("p", { text: manifest.settingsOrigin }),
          el("pre", { text: manifest.effectiveSettings || "No effective settings in this file." })]),
        el("p", { text: "Other files on the stick do not change. If something goes wrong, restore your full USB backup." }),
        el("div", { class: "button-row" }, [
          write,
          el("button", { type: "button", class: "button secondary", text: "Cancel", on: { click: () => finish(false) } }),
        ]),
      ]));
      write.focus();
    }),
  };
}

/** Install section: manual steps first, then an optional assisted write. working(on): the files are being written. */
export function mountInstall(container, { getConfig, picker, working = () => {} } = {}) {
  if (!container) throw new Error("mountInstall requires a browser container.");
  const problem = stickProblem(), supported = !problem;
  const fullBackup = el("input", { type: "checkbox" });
  const keepExisting = el("input", { type: "checkbox", checked: true });
  const choose = el("button", { type: "button", class: "button primary", text: "Choose the stick and review the changes", disabled: true });
  const reviewBox = el("div");
  const review = manifestReview(reviewBox);
  const status = el("div", { class: "status-line", "aria-live": "polite" });
  let pendingRelease = null;
  const chooser = releaseChooser({
    getConfig,
    picker,
    onChange() { pendingRelease = null; choose.disabled = true; status.replaceChildren(); review.close(); },
    onVerified(release) {
      pendingRelease = release;
      choose.disabled = !supported;
      status.textContent = `${productOf(release.settings)} ${release.version} verified. `
        + (supported ? "You can now choose the stick below." : "Follow the manual copy steps.");
    },
  });
  picker.subscribe(() => chooser.reset());
  keepExisting.addEventListener("change", () => review.close());
  choose.addEventListener("click", async () => {
    choose.disabled = true;
    status.replaceChildren();
    try {
      const release = pendingRelease;
      if (!release) throw new Error("Verify the release ZIP before choosing a USB stick.");
      if (!fullBackup.checked) throw new Error("Back up the entire USB stick and tick the box first.");
      const root = await globalThis.showDirectoryPicker({ mode: "readwrite" });
      const inspection = await inspectUsbRoot(root);
      const keep = keepExisting.checked;
      const recheck = () => keepExisting.checked !== keep ? "The choice to keep existing settings changed. Review again."
        : outOfDate(release, { isCurrent: () => pendingRelease === release, getConfig, backedUp: () => fullBackup.checked });
      const stale = await recheck();
      if (stale) throw new Error(stale);
      if (inspection.errors.length) throw new Error("Studio could not read the selected folder. Nothing was changed.");
      const existing = Object.fromEntries(ROOT_FILES.map((name) => [name, inspection.files[name].exists]));
      const kept = keep && release.sourceText === undefined ? settingsRead(release.settings, existing) : null;
      // The settings on the stick stay, but for the line of the test mode when one was chosen here.
      const keptText = kept === null ? null : await settingsText(await (await root.getFileHandle(kept, { create: false })).getFile(), release.limits);
      const changed = kept !== null && release.testMode && testModeOf(keptText) !== release.testMode ? withTestMode(keptText, release.testMode) : null;
      const chosenText = kept === null ? release.configText : changed ?? undefined;
      const plan = planInstall({
        existing, configText: chosenText, preserveConfig: kept !== null && changed === null,
        version: release.version, product: productOf(release.settings), settingsFile: kept ?? release.settings, limits: release.limits,
      });
      const configText = plan.preserveConfig ? keptText : chosenText ?? new TextDecoder().decode(release.files[release.settings]);
      const older = SETTINGS_FILES.find((name) => name !== plan.settingsFile && existing[name]);
      const settingsNote = [older ? `${older} on this stick does not change. This version reads ${plan.settingsFile}.` : "", shortFileNote(configText, release.version, release.limits)].filter(Boolean).join(" ");
      const settingsOrigin = plan.preserveConfig ? `Existing ${plan.settingsFile} on this stick` : changed !== null ? `Existing ${plan.settingsFile} on this stick, with another test mode` : release.configText != null ? `Your chosen ${plan.settingsFile}` : "Settings included in the verified release";
      const effectiveSettings = getLoaderReport(configText, release.limits).text.slice(0, release.limits.bytes);
      const settingsProblem = installProblem(configText, release.limits);
      if (settingsProblem) throw new Error(`${settingsProblem} Choose compatible settings before preparing the stick.`);
      const result = await confirmInstall(root, plan, {
        releaseFiles: release.files, releaseIntegrity: release.sha256, fullUsbBackup: fullBackup.checked,
        inspection, inspectionToken: inspection.token,
        confirm: async (manifest) => {
          const answer = await review.show({ ...manifest, targetName: root.name, settingsOrigin, settingsNote, effectiveSettings });
          if (answer) working(true);
          return answer;
        },
        recheck,
      });
      if (!result.confirmed) {
        status.textContent = pendingRelease === release ? "Cancelled. Nothing was changed."
          : "The release or configuration changed, so this review was closed. Nothing was changed on the stick. Verify again.";
      }
      else if (!result.ok) status.replaceChildren(recoveryView("The files were written, but the check failed.", result.errors.join(" "), result.recovery));
      else {
        status.replaceChildren(el("p", { class: "notice ok" }, [
          `${plan.product} ${plan.version} files written and checked. This does not prove that ExtendRR will load.`
            + " Safely eject, then follow step 4. ",
          routeLink("Check logs in Diagnose →", "diagnose"),
        ]));
      }
    } catch (error) {
      review.close();
      status.replaceChildren(error.recovery
        ? recoveryView("The installation is not complete.", error.message, error.recovery)
        : el("p", { class: "notice error", role: "alert", text: error.message }));
    } finally {
      working(false);
      choose.disabled = !pendingRelease || !supported;
    }
  });
  const phase = (title, open, children) => el("details", { class: "panel", open }, [el("summary", { text: title }), ...children]);
  const root = el("section", { class: "tool-panel", dataset: { extendrrInstall: "" } }, [
    phase("1. Check the player and back up your USB stick", true, [
      el("p", { text: "Confirm XDJ-RR firmware 1.08 in UTILITY and a FAT32 stick in your computer’s drive info. Studio cannot check either." }),
      el("p", { text: "Not FAT32? Formatting erases the stick, so copy your music off it first. Windows’ own window formats FAT32 only up to 32 GB." }),
      el("p", { text: "Back up the entire stick, including music. Test the prepared stick at home before you use it in a set." }),
    ]),
    phase("2. Choose your settings", true, [
      el("p", {}, ["The ZIP from the top of this page contains the default settings. ", routeLink("Edit settings in Configure →", "configure"), " then download ", settingsWord(picker), " here to copy your changes."]),
      el("p", { text: "Studio can verify the included ZIP directly. If you downloaded a different copy, choose it below to check that file." }),
      chooser.element,
    ]),
    phase("3. Copy the files to the stick", true, [
      el("p", { text: "Extract the ZIP and copy these two files to the top level of the stick that you backed up. Save copies of any existing ExtendRR files first." }),
      el("pre", {}, ["Top level of the stick/\n├── autoexec.bin\n└── ", settingsWord(picker)]),
      el("p", { text: "Check those exact names at the top level. Keep your music and other files where they are." }),
    ]),
    phase("Optional: let Studio copy the files", false, supported ? [
      el("p", { text: "Verify the release in step 2, then choose your stick. Studio backs up the two files and shows every change before writing." }),
      el("label", { class: "check-field" }, [keepExisting, " Keep existing ", settingsWord(picker), " unless I choose another configuration."]),
      el("label", { class: "check-field" }, [fullBackup, " I have backed up the entire USB stick and read the safety notes."]),
      el("div", { class: "button-row" }, choose),
      reviewBox, status,
    ] : [el("div", { class: "notice warning" }, [el("strong", { text: problem.title }), el("p", { text: `${problem.text} Or copy the files by hand, as in step 3.` })]), status]),
    phase("4. Load ExtendRR and confirm it started", true, [
      el("p", {
        text: "Eject the stick safely. Switch the player on and wait until it is ready, then insert the stick and wait until the player has read it. "
          + "Press MENU: the ExtendRR menu opens.",
      }),
      el("p", {
        text: "If it does not open, remove the stick and open the newest ExtendRR_LOG/attempt-N folder in Diagnose. "
          + "The player adds one such folder each time you insert the stick. You can delete ExtendRR_LOG at any time.",
      }),
      el("p", { text: "Return to stock by switching the player off and on without the stick." }),
      routeLink("Check logs in Diagnose →", "diagnose"),
    ]),
  ]);
  container.append(root);
  return { element: root, refreshConfig: chooser.refreshConfig, useConfigure: chooser.useConfigure, destroy: () => root.remove() };
}
