/* Studio and the loader must refuse the same settings files. The loader's own lines (loader/autoexec.in.sh) run here on the same files as
 * Studio's check. Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import assert from "node:assert/strict";
import { execFileSync } from "node:child_process";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import test, { after } from "node:test";
import { installProblem, loaderRefusal, tooLarge } from "../js/config-install.js";
import { prepareExport } from "../js/config-io.js";
import { getLoaderReport, parseConfig } from "../js/config.js";
import { planInstall } from "../js/install-plan.js";
import { FIRST_LIMITS, limitsFromSource, setPlayerLimits, validLimits } from "../js/player-limits.js";

const source = (name) => fs.readFileSync(new URL(`../../source/${name}`, import.meta.url), "utf8");
const LOADER = source("src/loader/autoexec.in.sh"), SHIPPED = source("config/ExtendRR.txt");
const limits = limitsFromSource(LOADER, source("src/core/xrr_core.c"));
setPlayerLimits(limits);
const dir = fs.mkdtempSync(path.join(os.tmpdir(), "extendrr-limits-"));
after(() => fs.rmSync(dir, { recursive: true, force: true }));

/** The loader's lines for the settings, from the script itself, with finish() as its last word. */
const lines = /^head -c \$\(\(SETTINGS_MAX_BYTES[\s\S]*?^mv -f "\$CFG\.tmp" "\$CFG".*$/m.exec(LOADER)?.[0];
const script = `${/^SETTINGS_MAX_BYTES=\d+/m.exec(LOADER)?.[0]}\nusb=${JSON.stringify(dir)}; TXT=in.txt; CFG=${JSON.stringify(path.join(dir, "config"))}\nfinish() { echo "$1"; exit 0; }\n${lines}\necho READS\n`;
function loader(content) {
  fs.rmSync(path.join(dir, "config"), { force: true });
  fs.writeFileSync(path.join(dir, "in.txt"), content);
  const said = execFileSync("/bin/sh", ["-c", script], { encoding: "utf8", env: { ...process.env, LC_ALL: "C" } }).trim();
  return { said, config: said === "READS" ? fs.readFileSync(path.join(dir, "config"), "utf8").replace(/^#for .*\n/, "") : null };      /* its first line only says whose settings they are */
}
const most = limits.rawBytes, padded = (bytes) => `rrfx = on\n#${"x".repeat(bytes - 11)}`;

test("LL1: the lines of the loader are still where this test looks for them, and it says how much it takes", () => {
  assert.ok(lines?.includes("SETTINGS_TOO_LARGE_REFUSED") && lines.includes("SETTINGS_EMPTY_REFUSED"));
  assert.ok(most > SHIPPED.length);
});

const FILES = {
  "the file that ships": SHIPPED, "one setting": "rrfx = on\n", "no line end": "rrfx = on", "Windows line ends": "# hello\r\nrrfx = on\r\n",
  "a word without =": "please read this\nrrfx = on\n", "a long comment": `# ${"y".repeat(5000)}\nrrfx = on\n`, "spaces before it": "   rrfx = on\n",
  "exactly as much as it takes": padded(most), "one byte more": padded(most + 1), "letters of two bytes, one byte too many": `rrfx = on\n#${"é".repeat((most - 11) / 2)}é`,
  "nothing": "", "only line ends": "\n\n\r\n", "only comments": "# rrfx = on\n# splash = on\n", "a text": "Dear diary,\nnothing here.\n", "only an =": "=\n = \n== on\n", "a name of other letters": "é = on\n",
  "a setting behind a #": "#rrfx = on\n", "a tab for a name": "\t= on\n", "a comment with a line separator in it": "# a\u2028rrfx = on\n",
};
test("LL2: every file the loader refuses Studio refuses, and every one it takes Studio takes", () => {
  const seen = new Set();
  for (const [name, text] of Object.entries(FILES)) {
    const { said, config } = loader(text), refused = loaderRefusal(text, limits);
    seen.add(said);
    assert.equal(said !== "READS", refused !== "", `${name}: the loader says ${said}, Studio says "${refused}"`);
    if (config !== null) assert.equal(getLoaderReport(text, limits).text, config, `${name}: the same settings arrive`);
    if (refused) assert.notEqual(installProblem(text, limits), "", name);
  }
  assert.deepEqual([...seen].sort(), ["READS", "SETTINGS_EMPTY_REFUSED", "SETTINGS_TOO_LARGE_REFUSED"]);
});

test("LL3: the same answer on every way out: the download, the plan for a stick, and before a file is even read", () => {
  const long = `${SHIPPED}\n#${"x".repeat(most)}\n`;
  assert.match(prepareExport(parseConfig(long)).error ?? "", /does not start if/);
  assert.throws(() => planInstall({ version: "1.2.0", configText: long, limits }), /does not start if/);
  assert.throws(() => planInstall({ version: "1.2.0", configText: "# nothing\n", limits }), /no setting/);
  assert.equal(tooLarge(most, limits), "");
  assert.match(tooLarge(most + 1, limits), new RegExp(`larger than ${most}`));
  assert.equal(prepareExport(parseConfig(SHIPPED)).error, undefined);
});

test("LL4: a version that does not say how much it takes still has its other limits", () => {
  assert.equal(validLimits(FIRST_LIMITS).rawBytes, undefined);
  assert.equal(limitsFromSource(LOADER.replace(/^SETTINGS_MAX_BYTES=.*$/m, ""), source("src/core/xrr_core.c")).rawBytes, undefined);
  assert.deepEqual(validLimits({ ...limits }), limits);
  for (const rawBytes of [0, -1, 1.5, "131072", null]) assert.equal(validLimits({ ...limits, rawBytes }), null);
  assert.equal(loaderRefusal(padded(most + 1), FIRST_LIMITS), "");
});
