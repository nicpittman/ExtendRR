/*
 * ExtendRR Studio: a picture in the text. Small enough to read past, and a click or Enter shows it large (js/lightbox.js).
 * Every picture a module draws comes from here; css/pictures.css says how wide it is, for all pages at once. Browser only.
 */
import { el } from "./dom.js";

const SCREENS = new URL("../assets/features/", import.meta.url);

/** src, title and one line of text for the large view. width and height are the file's own: with them nothing jumps while it loads. */
export function picture({ src, title, text = "", width, height }) {
  return el("a", { class: "picture", href: src, "aria-label": `${title}: show a larger picture`, "aria-haspopup": "dialog", dataset: { lightbox: "", title, text } },
    el("img", { loading: "lazy", decoding: "async", width, height, alt: "", src }));
}

/** The player's whole screen, 800 x 480. file: made by tools/feature-pictures.mjs. */
export const screenPicture = (file, title, text) => picture({ src: new URL(file, SCREENS).href, title, text, width: 800, height: 480 });
