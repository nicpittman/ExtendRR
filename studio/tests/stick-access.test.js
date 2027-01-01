/* What Studio says when a browser cannot open a USB stick (js/stick-access.js). Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import test from "node:test";
import assert from "node:assert/strict";
import { stickProblem } from "../js/stick-access.js";

const CHROME = "Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15_7) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/143.0.0.0 Safari/537.36";
const on = (userAgent, more = {}) => ({ isSecureContext: true, navigator: { userAgent }, ...more });

test("a browser that can open a stick gets no warning, Brave with it switched on too", () => {
  const can = { showDirectoryPicker() {} };
  assert.equal(stickProblem(on(CHROME, can)), null);
  assert.equal(stickProblem({ ...on(CHROME, can), navigator: { userAgent: CHROME, brave: {} } }), null);
});

test("every other one is named, with a browser that works", () => {
  const brave = stickProblem({ isSecureContext: true, navigator: { userAgent: CHROME, brave: {} } });
  assert.match(brave.title, /Brave/); assert.match(brave.text, /Chrome or Edge/); assert.match(brave.text, /brave:\/\/flags/);
  for (const [agent, name] of [["Mozilla/5.0 (Macintosh; rv:146.0) Gecko/20100101 Firefox/146.0", "Firefox"], ["Mozilla/5.0 (Macintosh) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/26.0 Safari/605.1.15", "Safari"], [CHROME, "This browser"]]) {
    const { title, text } = stickProblem(on(agent)); assert.ok(title.startsWith(name), title); assert.match(text, /Chrome or Edge/);
  }
  assert.match(stickProblem(on("Mozilla/5.0 (iPhone; CPU iPhone OS 26_0 like Mac OS X) Mobile/15E148 Safari/604.1")).text, /on a computer/);
  assert.match(stickProblem({ ...on(CHROME, { showDirectoryPicker() {} }), isSecureContext: false }).text, /https/);
});
