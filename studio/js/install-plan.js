/*
 * ExtendRR Studio: the install plan. Which operations an install may perform on
 * a USB root, the checks an untrusted plan must pass, and the plain sentences
 * the user confirms and the recovery steps after a stopped install.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 * Only root autoexec.bin and one settings file, ExtendRR.txt or (releases of RRMODS, older sticks) RRMODS.txt,
 * plus named backups, are ever targets.
 * Pure; works in browsers and Node.
 */
import { getLoaderReport } from "./config.js";
import { installProblem } from "./config-install.js";
import { playerLimits } from "./player-limits.js";
import { SETTINGS_FILES, productOf, versionOf } from "./releases.js";

/** The names Studio looks for at the root of a stick. */
export const ROOT_FILES = Object.freeze(["autoexec.bin", ...SETTINGS_FILES]);
/** The two that a plan is about. */
export const planFiles = (plan) => ["autoexec.bin", plan.settingsFile];
const BACKUP_DIR = /^ExtendRR_BACKUP\/\d{8}T\d{6}Z$/;

const timestamp = (now) => (now instanceof Date ? now : new Date(now ?? Date.now()))
  .toISOString().replace(/[-:]/g, "").replace(/\.\d{3}Z$/, "Z");

/**
 * Plan only explicit operations. existing maps root names to a truthy value
 * when the file exists. settingsFile: the name of the settings file this plan writes or keeps; the one it does not
 * name stays on the stick as it is. product: the release's name in the review, when that is not the settings file's. configText: custom settings, null to keep the
 * existing ones, or undefined for the release copy. A custom config with any
 * installProblem is refused. version: the verified release's version; limits: how much of the settings it reads.
 */
export function planInstall({ existing = {}, configText, preserveConfig = false, remove = false, now = new Date(), version, settingsFile = "RRMODS.txt", product = productOf(settingsFile), limits = playerLimits() } = {}) {
  if (!SETTINGS_FILES.includes(settingsFile)) throw new Error(`Not a settings file: ${settingsFile}`);
  const files = planFiles({ settingsFile });
  if (!versionOf(version)) throw new Error(`Not an ExtendRR version: ${version}`);
  if (configText != null && typeof configText !== "string") throw new TypeError("configText must be a string when supplied.");
  if (typeof configText === "string") {
    const reason = installProblem(configText, limits);
    if (reason) throw new Error(reason);
  }
  for (const name of Object.keys(existing)) {
    if (!ROOT_FILES.includes(name)) throw new Error(`Unknown install target in existing: ${name}`);
  }
  if (remove !== false && remove !== true && !Array.isArray(remove)) {
    throw new TypeError("remove must be false, true, or an array of known file names.");
  }
  if (Array.isArray(remove) && new Set(remove).size !== remove.length) throw new Error("Duplicate remove entries are not allowed.");
  const has = (name) => existing[name] != null && existing[name] !== false;
  const backupDir = `ExtendRR_BACKUP/${timestamp(now)}`;
  const operations = files.filter(has).map((name) => ({ op: "backup", path: `${backupDir}/${name}`, source: name }));
  if (operations.length) operations.unshift({ op: "create", path: backupDir, kind: "directory" });
  const removing = remove === true || (Array.isArray(remove) && remove.length > 0);
  const preserve = preserveConfig || configText === null;
  if (preserve && !has(settingsFile)) throw new Error(`Cannot keep a missing ${settingsFile}.`);
  const toDelete = new Set(remove === true ? files : Array.isArray(remove) ? remove : []);
  for (const name of toDelete) if (!files.includes(name)) throw new Error(`Refusing to delete ${name}.`);
  for (const name of files) {
    const write = !removing && (name === "autoexec.bin" || !preserve);
    if (toDelete.has(name)) operations.push({ op: "delete", path: name });
    else if (write) operations.push({ op: "write", path: name, source: "release", ...(name === settingsFile ? { text: configText ?? null } : {}) });
    else operations.push({ op: "noop", path: name, reason: preserve && name === settingsFile ? "keep existing configuration" : "unchanged" });
  }
  return {
    version: versionOf(version), product, settingsFile, limits,
    preserveConfig: preserve,
    backupDir: operations[0]?.op === "create" ? backupDir : null,
    operations,
  };
}

/** Validate an untrusted plan, including every backup destination. */
export function validatePlan(plan) {
  const errors = [];
  if (!Array.isArray(plan?.operations)) return { valid: false, errors: ["Plan must contain an operations array."] };
  if (typeof plan.version !== "string" || versionOf(plan.version) !== plan.version) errors.push("Plan must name one ExtendRR version, such as 1.1.0.");
  if (plan.preserveConfig !== undefined && typeof plan.preserveConfig !== "boolean") errors.push("preserveConfig must be boolean.");
  const settings = plan.settingsFile, files = planFiles(plan);
  if (!SETTINGS_FILES.includes(settings)) errors.push("Plan must name its settings file, ExtendRR.txt or RRMODS.txt.");
  const configOps = plan.operations.filter((op) => op?.path === settings && ["write", "noop"].includes(op.op));
  if (plan.preserveConfig === true && (configOps.length !== 1 || configOps[0].op !== "noop")) {
    errors.push(`preserveConfig requires an unchanged ${settings}.`);
  }
  if (plan.backupDir !== null && !BACKUP_DIR.test(plan.backupDir || "")) errors.push("Invalid plan backup directory.");
  const dirs = new Set();
  const destinations = new Set();
  const changed = new Set();
  let backupCount = 0;
  for (const op of plan.operations) {
    if (!op || !["create", "write", "backup", "delete", "noop"].includes(op.op)) {
      errors.push("Unknown operation.");
      continue;
    }
    const path = op.path;
    if (typeof path !== "string" || path.includes("\\") || path.includes("..") || path.startsWith("/")) errors.push(`Unsafe path: ${path}`);
    const parts = typeof path === "string" ? path.split("/") : [];
    if ((op.op === "create" || op.op === "backup") && changed.size) errors.push("Complete every backup before modifying the USB root.");
    if (op.op === "create") {
      if (op.kind !== "directory" || path !== plan.backupDir || !BACKUP_DIR.test(path)) errors.push(`Invalid backup directory: ${path}`);
      else if (dirs.has(path)) errors.push(`Duplicate directory operation: ${path}`);
      else dirs.add(path);
    } else if (op.op === "backup") {
      backupCount++;
      if (path !== `${plan.backupDir}/${op.source}` || !files.includes(parts[2]) || op.source !== parts[2]) {
        errors.push(`Invalid backup: ${path}`);
      } else if (!dirs.has(plan.backupDir)) {
        errors.push(`Backup directory must be created first: ${path}`);
      }
    } else if (!files.includes(path)) {
      errors.push(`Only root autoexec.bin and ${settings} are allowed: ${path}`);
    }
    if (op.op === "delete" && ("recursive" in op || changed.has(path))) {
      errors.push("Deletion must be explicit, non-recursive and cannot follow a write.");
    }
    if (op.op === "write") {
      if (op.source !== "release" || changed.has(path)) errors.push(`Invalid or repeated write: ${path}`);
      if (path === "autoexec.bin" && op.text != null) errors.push("autoexec.bin comes only from the verified release, never from the plan.");
      if (path === settings && op.text !== null && typeof op.text !== "string") {
        errors.push(`${settings} must specify custom text or null for the verified packaged config.`);
      }
    }
    if (["write", "backup", "delete"].includes(op.op)) {
      if (destinations.has(path)) errors.push(`Duplicate operation: ${path}`);
      destinations.add(path);
      if (op.op !== "backup") changed.add(path);
    }
    if (op.op === "noop" && changed.has(path)) errors.push(`Noop cannot follow a change: ${path}`);
  }
  if (dirs.size !== (backupCount ? 1 : 0) || (backupCount > 0 && plan.backupDir === null)) {
    errors.push("Backup directory and operations do not agree.");
  }
  for (const name of files) {
    const states = plan.operations.filter((op) => op?.path === name && ["write", "delete", "noop"].includes(op.op));
    if (states.length !== 1) errors.push(`Exactly one write/delete/noop operation is required for ${name}.`);
  }
  return { valid: errors.length === 0, errors };
}

/** One plain sentence per operation, for the review the user confirms. */
export function describeOperation(op, plan) {
  const backedUp = (name) => plan.operations.some((item) => item.op === "backup" && item.source === name);
  if (op.op === "create") return `Create the backup folder ${op.path}.`;
  if (op.op === "backup") return `Copy ${op.source} to ${op.path} and check the copy.`;
  if (op.op === "delete") return `Delete ${op.path} from the top level of the stick.`;
  if (op.op === "noop") return `Leave ${op.path} unchanged${op.reason === "keep existing configuration" ? " (keep your settings)" : ""}.`;
  const verb = backedUp(op.path) ? "Replace" : "Create";
  if (op.path === "autoexec.bin") return `${verb} autoexec.bin with the verified ${plan.product} ${plan.version} copy.`;
  if (op.text == null) return `${verb} ${op.path} with the ${plan.product} ${plan.version} release settings.`;
  return `${verb} ${op.path} with your settings (${getLoaderReport(op.text, plan.limits).lineCount} setting lines).`;
}

/**
 * What changed and how to undo it, after a stopped or unverified install.
 * completed: operations that finished; failed: the one that threw, if any;
 * unverified: root files whose read-back failed or could not be done.
 */
export function describeRecovery(plan, completed, failed = null, unverified = []) {
  const touched = (op) => op && (op.op === "write" || op.op === "delete");
  const changed = completed.filter(touched).map((op) => op.path);
  const uncertain = [...new Set([...(touched(failed) ? [failed.path] : []), ...unverified])];
  const backups = completed.filter((op) => op.op === "backup").map((op) => op.path);
  const backedUp = new Set(completed.filter((op) => op.op === "backup").map((op) => op.source));
  const affected = [...new Set([...changed, ...uncertain])];
  const steps = ["Do not use this stick in the player yet."];
  if (!affected.length) {
    steps.push("No files at the top level of the stick were changed.");
    if (plan.backupDir) steps.push(`You can delete the folder ${plan.backupDir}; it may contain incomplete copies.`);
  } else {
    const restore = affected.filter((name) => backedUp.has(name));
    const created = affected.filter((name) => !backedUp.has(name));
    if (restore.length) {
      steps.push(`Copy ${restore.join(" and ")} from ${plan.backupDir} back to the top level of the stick, replacing the changed files.`);
    }
    if (created.length) {
      const them = created.length > 1 ? "them" : "it";
      steps.push(`${created.join(" and ")} did not exist before. Delete ${them} from the top level of the stick.`);
    }
    steps.push("If anything else is wrong, restore your full USB backup.");
  }
  steps.push("Safely eject the stick before unplugging it.");
  return { changed, uncertain, backups, backupDir: plan.backupDir, steps };
}
