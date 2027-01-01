/* The custom player controls stay operable without a pointer: the rotary
 * selector and jog are named composite controls with keyboard instructions,
 * and the jog top is a real pressed-state button. */
import test from "node:test";
import assert from "node:assert/strict";

class FakeElement {
  constructor(tag) {
    this.tagName = tag.toUpperCase();
    this.children = [];
    this.attributes = {};
    this.listeners = {};
    this.style = { setProperty: (name, value) => { this.style[name] = value; } };
    const classes = new Set();
    this.classList = {
      add: (...names) => names.forEach((name) => classes.add(name)),
      remove: (...names) => names.forEach((name) => classes.delete(name)),
      contains: (name) => classes.has(name),
    };
    this.dataset = {};
  }
  setAttribute(name, value) { this.attributes[name] = String(value); }
  getAttribute(name) { return this.attributes[name] ?? null; }
  hasAttribute(name) { return Object.hasOwn(this.attributes, name); }
  addEventListener(type, listener) { (this.listeners[type] ||= []).push(listener); }
  append(...children) { this.children.push(...children.flat()); }
  contains(node) { return node === this || this.children.some((child) => child?.contains?.(node)); }
  focus() { globalThis.document.activeElement = this; }
  setPointerCapture() {}
  /** A screen reader or element.click(): a click with no pointer or key events. */
  click() {
    const event = { type: "click", detail: 0, preventDefault() { this.defaultPrevented = true; } };
    for (const listener of this.listeners.click || []) listener(event);
    return event;
  }
}

globalThis.document = {
  activeElement: null,
  createElement: (tag) => new FakeElement(tag),
};

const { Controls } = await import("../sim/controls.js");
const { KEY, OP } = await import("../sim/input.js");

function find(node, predicate) {
  if (predicate(node)) return node;
  for (const child of node.children || []) {
    if (typeof child === "string") continue;
    const found = find(child, predicate);
    if (found) return found;
  }
  return null;
}

/** Dispatch one key event through the listeners the control itself registered. */
function key(node, type, name) {
  const event = { key: name, repeat: false, preventDefault() { this.defaultPrevented = true; } };
  for (const listener of node.listeners[type] || []) listener(event);
  return event;
}

/** Dispatch one pointer event through the listeners the control itself registered. */
function pointer(node, type, { button = 0, pointerId = 1 } = {}) {
  const event = { type, button, pointerId, preventDefault() { this.defaultPrevented = true; } };
  for (const listener of node.listeners[type] || []) listener(event);
  return event;
}

test("rotary selector is a described composite control, not a value-less slider", () => {
  const sent = [];
  const controls = new Controls((message) => sent.push(message));
  const selector = controls.selector({ key: KEY.KNOB, push: { label: "PUSH", control: "knob" } });

  assert.equal(selector.getAttribute("role"), "group");
  assert.equal(selector.getAttribute("aria-roledescription"), "browse knob");
  assert.equal(selector.getAttribute("aria-label"), "Browse knob");
  assert.equal(selector.getAttribute("aria-valuemin"), null);
  const help = find(selector, (node) => node.attributes.id === selector.getAttribute("aria-describedby"));
  assert.match(help.textContent, /Right or Up turns one step clockwise/);
  assert.match(help.textContent, /Left or Down one step anticlockwise/);
  assert.ok(find(selector, (node) => node.attributes.role === "button" || node.tagName === "BUTTON"), "PUSH stays reachable inside the group");

  key(selector, "keydown", "ArrowRight");
  assert.deepEqual(sent.at(-1), { kind: "key", id: KEY.KNOB, channel: 0, op: OP.TURN, value: 1 });
  key(selector, "keydown", "ArrowLeft");
  assert.deepEqual(sent.at(-1), { kind: "key", id: KEY.KNOB, channel: 0, op: OP.TURN, value: -1 });
});

test("jog dial describes its keys and its top is a keyboard pressed-state button", () => {
  const sent = [];
  const controls = new Controls((message) => sent.push(message));
  const keys = { turn: 0x51, touch: 0x52 };
  const jog = controls.jog({ channel: 1, keys });

  assert.equal(jog.getAttribute("role"), "group");
  assert.equal(jog.getAttribute("aria-roledescription"), "jog wheel");
  const help = find(jog, (node) => node.attributes.id === jog.getAttribute("aria-describedby"));
  assert.match(help.textContent, /Right or Up turns the jog wheel forward/);
  assert.match(help.textContent, /hold Enter or Space/);

  key(jog, "keydown", "ArrowRight");
  assert.deepEqual(sent.at(-1), { kind: "key", id: keys.turn, channel: 1, op: OP.TURN, value: 4 });
  key(jog, "keydown", "ArrowLeft");
  assert.deepEqual(sent.at(-1), { kind: "key", id: keys.turn, channel: 1, op: OP.TURN, value: -4 });

  const plate = find(jog, (node) => node.attributes["data-control"] === "jog-touch-1");
  assert.equal(plate.tagName, "BUTTON");
  assert.equal(plate.getAttribute("aria-pressed"), "false");
  assert.equal(plate.getAttribute("aria-label"), "Deck 1 jog top touch");
  assert.equal(plate.getAttribute("aria-describedby"), jog.getAttribute("aria-describedby"));

  const down = key(plate, "keydown", "Enter");
  assert.equal(down.defaultPrevented, true);
  assert.deepEqual(sent.at(-1), { kind: "key", id: keys.touch, channel: 1, op: OP.DOWN, value: 0 });
  assert.equal(plate.getAttribute("aria-pressed"), "true");
  key(plate, "keyup", "Enter");
  assert.deepEqual(sent.at(-1), { kind: "key", id: keys.touch, channel: 1, op: OP.UP, value: 0 });
  assert.equal(plate.getAttribute("aria-pressed"), "false");

  key(plate, "keydown", " ");
  assert.equal(plate.getAttribute("aria-pressed"), "true");
  controls.forget();
  assert.equal(plate.getAttribute("aria-pressed"), "false", "a reset leaves no pressed state behind");
});

test("jog top click/AT activation taps JOG TOUCH once, as pointer and keyboard do", () => {
  const sent = [];
  const controls = new Controls((message) => sent.push(message));
  const keys = { turn: 0x51, touch: 0x52 };
  const jog = controls.jog({ channel: 2, keys });
  const plate = find(jog, (node) => node.attributes["data-control"] === "jog-touch-2");
  const down = { kind: "key", id: keys.touch, channel: 2, op: OP.DOWN, value: 0 };
  const up = { kind: "key", id: keys.touch, channel: 2, op: OP.UP, value: 0 };

  // A screen reader or element.click() sends only a click: one touch down/up.
  plate.click();
  assert.deepEqual(sent, [down, up]);
  assert.equal(plate.getAttribute("aria-pressed"), "false");

  // A pointer press is followed by a click too; it must not touch twice.
  sent.length = 0;
  pointer(plate, "pointerdown");
  pointer(plate, "pointerup");
  plate.click();
  assert.deepEqual(sent, [down, up]);
  assert.equal(plate.getAttribute("aria-pressed"), "false");

  // Enter is the same: the key handlers already sent the touch.
  sent.length = 0;
  key(plate, "keydown", "Enter");
  key(plate, "keyup", "Enter");
  plate.click();
  assert.deepEqual(sent, [down, up]);
  assert.equal(plate.getAttribute("aria-pressed"), "false");
});
