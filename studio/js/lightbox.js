/*
 * ExtendRR Studio: the large view of a picture, the same on every page. Anything with data-lightbox opens it; data-title and
 * data-text are its words. Arrow keys go to the next picture of the page, Esc or a click closes it. Browser only but for largeSize().
 */
import { el } from "./dom.js";

const SCREEN = { width: 800, height: 480 };
const LEAST = 0.6;          // smaller than this share of its own size nothing on it can be read: then it is shown whole-size, to be dragged

/**
 * How large a picture is shown in a room, both in CSS pixels. A player screen takes whole multiples of the display's own
 * pixels (dots: how many of them make one CSS pixel), so it stays crisp; any other picture is never larger than it is.
 */
export function largeSize({ width, height }, room, dots = 1) {
  const fit = Math.min(room.width / width, room.height / height), screen = width === SCREEN.width && height === SCREEN.height;
  const scale = fit < LEAST ? 1 : fit < 1 ? fit : screen ? Math.floor(fit * dots) / dots : 1;
  return { width: Math.round(width * scale), height: Math.round(height * scale), drag: fit < LEAST, crisp: screen && scale >= 1 };
}

let view;                   // { dialog and its parts }
let list = [], at = 0, opener = null;

const seen = (node) => (node.checkVisibility ? node.checkVisibility() : node.offsetParent !== null);

function build() {
  const button = (text, run, name) => el("button", { type: "button", class: `button secondary ${name}`, text, on: { click: run } });
  const image = el("img", { class: "lightbox-image" }), room = el("div", { class: "lightbox-room" }, image);
  const title = el("h2", { id: "lightbox-title" }), text = el("p", { id: "lightbox-text" }), count = el("span", { class: "lightbox-count", role: "status" });
  const hint = el("p", { class: "lightbox-hint", text: "Drag the picture to see the other parts." });
  const back = button("Previous", () => show(at - 1), "lightbox-back"), on = button("Next", () => show(at + 1), "lightbox-next"), close = button("Close", () => dialog.close(), "lightbox-close");
  const ways = el("div", { class: "lightbox-ways" }, [back, count, on, close]);
  const bar = el("div", { class: "lightbox-bar" }, [el("div", { class: "lightbox-words" }, [title, text, hint]), ways]);
  const dialog = el("dialog", { class: "lightbox", "aria-labelledby": title.id, "aria-describedby": text.id }, [room, bar]);
  dialog.addEventListener("click", (event) => { if (!bar.contains(event.target)) dialog.close(); });
  dialog.addEventListener("keydown", (event) => {
    const by = { ArrowLeft: -1, ArrowRight: 1 }[event.key];
    if (!by || event.altKey || event.ctrlKey || event.metaKey) return;
    event.preventDefault();
    show(at + by);
  });
  dialog.addEventListener("close", () => { image.removeAttribute("src"); opener?.focus({ preventScroll: true }); });
  addEventListener("resize", () => { if (dialog.open) fit(); });
  document.body.append(dialog);
  view = { dialog, image, room, title, text, hint, count, back, on, close };
}

const sizeOf = (trigger) => { const small = trigger.querySelector("img") ?? trigger; return { width: Number(small.getAttribute("width")) || small.naturalWidth || SCREEN.width, height: Number(small.getAttribute("height")) || small.naturalHeight || SCREEN.height }; };

function fit() {
  const { image, room, hint } = view, size = largeSize(sizeOf(list[at]), { width: room.clientWidth, height: room.clientHeight }, devicePixelRatio || 1);
  image.style.width = `${size.width}px`;
  image.style.height = `${size.height}px`;
  image.classList.toggle("is-crisp", size.crisp);
  room.classList.toggle("is-dragged", size.drag);
  hint.hidden = !size.drag;
}

function show(index) {
  const trigger = list[index];
  if (!trigger) return;
  at = index;
  const { image, room, title, text, count, back, on, close } = view, held = document.activeElement;
  title.textContent = trigger.dataset.title || trigger.querySelector("img")?.alt || "Picture";
  text.textContent = trigger.dataset.text || "";
  text.hidden = !trigger.dataset.text;
  count.textContent = list.length > 1 ? `${index + 1} of ${list.length}` : "";
  back.hidden = on.hidden = list.length < 2;
  back.disabled = index === 0;
  on.disabled = index === list.length - 1;
  if (held?.disabled) close.focus();        // a button that goes grey under the hand gives up the focus
  image.alt = title.textContent;
  fit();                                    // before it loads: the frame does not jump
  image.src = trigger.dataset.lightbox || trigger.href;
  room.scrollTo(0, 0);
}

function open(trigger) {
  if (!view) build();
  list = [...(trigger.closest("[data-view], main") ?? document).querySelectorAll("[data-lightbox]")].filter(seen);
  opener = trigger;
  view.dialog.showModal();
  show(Math.max(0, list.indexOf(trigger)));
  view.close.focus();
}

/** A click with a modifier key keeps the browser's own way, so "open in new tab" still works on these links. */
export function installLightbox(root = document) {
  root.addEventListener("click", (event) => {
    const trigger = event.target.closest("[data-lightbox]");
    if (!trigger || event.metaKey || event.ctrlKey || event.shiftKey || event.altKey) return;
    event.preventDefault();
    open(trigger);
  });
}
