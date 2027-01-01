import { dj } from "./dj.mjs";
/* two songs, deck 1 playing, deck 2 loaded; the decks on the screen */
export async function two(o = {}) { const d = await dj({ tips: false, ...o }); d.k("BROWSE").push().push().t(1).k("LOAD", 1).w(2500).p("play", 1).t(1).k("LOAD", 2).w(2500).k("BROWSE"); return d; }
