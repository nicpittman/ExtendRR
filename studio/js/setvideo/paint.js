/*
 * ExtendRR Studio, set video: draws one picture of the film. The same code makes the preview in the page and the pictures of the file, at
 * any size: everything is said in the measures of a full picture (looks.js). What is shown says plan.js.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { PER_SECOND } from "./bands.js";
import { PLACES, SHADES, SHAPES } from "./looks.js";
import { clock } from "./plan.js";
import { VJ_HEIGHT, VJ_WIDTH } from "./vj.js";

const FONT = 'Inter, system-ui, -apple-system, "Segoe UI", Roboto, "Helvetica Neue", sans-serif', WHITE = "#f4f8f8", SOFT = "rgba(228,236,240,.76)", FAINT = "rgba(228,236,240,.52)";

const font = (pen, size, weight = 400, spacing = 0) => { pen.font = `${weight} ${size}px ${FONT}`; pen.letterSpacing = `${spacing}px`; };
const wide = (pen, text) => pen.measureText(text).width;
/** Words side by side as one line: [[text, size, weight, spacing, colour, gap after]] at x, which is its left, right or middle. */
function line(pen, words, x, y, side) {
  const widths = words.map(([text, size, weight, spacing]) => { font(pen, size, weight, spacing); return wide(pen, text); }), whole = words.reduce((n, w, i) => n + widths[i] + (i + 1 < words.length ? w[5] ?? 0 : 0), 0);
  let at = side === "left" ? x : side === "right" ? x - whole : x - whole / 2;
  words.forEach(([text, size, weight, spacing, colour, gap = 0], i) => { font(pen, size, weight, spacing); pen.fillStyle = colour; pen.fillText(text, at, y); at += widths[i] + gap; });
}
/** A time whose digits all have the same width: nothing trembles while it runs. */
function digits(pen, text, x, y, right = false) {
  const each = (c) => wide(pen, c === ":" ? ":" : "0"); let at = right ? x - [...text].reduce((n, c) => n + each(c), 0) : x;
  pen.textAlign = "center"; for (const c of text) { pen.fillText(c, at + each(c) / 2, y); at += each(c); } pen.textAlign = "left";
}
/** A text cut to a width, with three dots. */
function cut(pen, text, width) {
  if (wide(pen, text) <= width) return text;
  let a = 0, b = text.length;
  while (a < b) { const m = (a + b + 1) >> 1; if (wide(pen, `${text.slice(0, m).trimEnd()}…`) <= width) a = m; else b = m - 1; }
  return `${text.slice(0, a).trimEnd()}…`;
}
/** One line in full size, a smaller one, or two lines -> { size, lines }. */
function fit(pen, text, size, width, weight, tight) {
  for (const by of [1, 0.88, 0.76]) { font(pen, size * by, weight, size * by * tight); if (wide(pen, text) <= width) return { size: size * by, lines: [text] }; }
  const small = size * 0.72, words = text.split(" "); font(pen, small, weight, small * tight);
  let first = words.shift() ?? "";
  while (words.length && wide(pen, `${first} ${words[0]}`) <= width) first += ` ${words.shift()}`;
  return { size: small, lines: words.length ? [cut(pen, first, width), cut(pen, words.join(" "), width)] : [cut(pen, first, width)] };
}
const shadow = (pen, blur, dark = 0.5) => { pen.shadowColor = `rgba(0,0,0,${dark})`; pen.shadowBlur = blur; };

export class Painter {
  /** pen: of a canvas that is `width` wide. shape: "wide" or "tall", look: a name of LOOKS. */
  constructor(pen, width, shape = "wide", look = "stage") {
    this.pen = pen; this.shape = shape; this.look = look; Object.assign(this, SHAPES[shape]); this.scale = width / this.w; this.at = PLACES[look][shape];
    this.layers = new Map(); this.small = new OffscreenCanvas(VJ_WIDTH, VJ_HEIGHT); this.smallPen = this.small.getContext("2d", { alpha: false });
    this.soft = new OffscreenCanvas(VJ_WIDTH, VJ_HEIGHT); this.softPen = this.soft.getContext("2d", { alpha: false }); this.softPen.filter = "blur(1.6px)";
  }
  forget() { this.layers.clear(); }
  /** A drawing that stays the same for a while, kept as a picture. draw(pen) in full measures. */
  layer(key, w, h, draw) {
    let got = this.layers.get(key);
    if (got) this.layers.delete(key);
    else {
      const canvas = new OffscreenCanvas(Math.max(1, Math.ceil(w * this.scale)), Math.max(1, Math.ceil(h * this.scale))), pen = canvas.getContext("2d");
      pen.scale(this.scale, this.scale); draw(pen); got = { canvas, w: canvas.width / this.scale, h: canvas.height / this.scale };
    }
    this.layers.set(key, got);
    if (this.layers.size > 24) this.layers.delete(this.layers.keys().next().value);
    return got;
  }
  put(layer, x, y, alpha = 1, sx = 0, sw = layer.w) {
    if (alpha <= 0.003 || sw <= 0) return;
    this.pen.globalAlpha = Math.min(1, alpha); this.pen.drawImage(layer.canvas, sx * this.scale, 0, sw * this.scale, layer.canvas.height, x + sx, y, sw, layer.h); this.pen.globalAlpha = 1;
  }
  /** Words in a layer as wide as the picture: draw(pen, x, side) puts them where the look has them, `base` pixels below its top. */
  words(key, place, height, base, y, alpha, draw) { if (alpha > 0.003) this.put(this.layer(key, this.w, height, (pen) => draw(pen, place.x, place.side)), 0, y - base, alpha); }

  /** film, planAt(film, t), and { vj: pixels of vj.js or null, image: a picture of one's own or null, wave: overview(), bands } */
  draw(film, plan, { vj = null, image = null, wave = null, bands = null } = {}) {
    const { pen } = this, card = Math.max(plan.first, plan.last), rest = 1 - card;
    pen.setTransform(this.scale, 0, 0, this.scale, 0, 0); pen.globalAlpha = 1; pen.imageSmoothingEnabled = true; pen.imageSmoothingQuality = "medium"; pen.textBaseline = "alphabetic"; pen.textAlign = "left";
    this.#ground(film, vj, image);
    this.put(this.layer("shade", this.w, this.h, (p) => this.#shade(p)), 0, 0);
    if (this.at.live && bands) this.#live(film, plan, bands, 1 - 0.75 * card);
    if (card > 0) { pen.globalAlpha = card * 0.45; pen.fillStyle = "#05090d"; pen.fillRect(0, 0, this.w, this.h); pen.globalAlpha = 1; }
    this.#head(film, rest);
    if (plan.gone) this.#title(film, plan.gone.song, rest * plan.gone.left, -14 * (1 - plan.gone.left));
    if (plan.song) this.#title(film, plan.song, rest * plan.come, 26 * (1 - plan.come));
    this.#next(film, plan, rest);
    this.#wave(film, plan, wave, Math.max(rest, plan.last * 0.9));
    if (plan.first > 0) this.#card(film, "first", plan.first);
    if (plan.last > 0) this.#card(film, "last", plan.last);
    if (plan.dark > 0) { pen.globalAlpha = plan.dark; pen.fillStyle = "#000"; pen.fillRect(0, 0, this.w, this.h); pen.globalAlpha = 1; }
  }

  #ground(film, vj, image) {
    const { pen, w, h } = this;
    const cover = (from, iw, ih) => { const by = Math.max(w / iw, h / ih), sw = w / by, sh = h / by; pen.drawImage(from, (iw - sw) / 2, (ih - sh) / 2, sw, sh, 0, 0, w, h); };
    if (film.ground === "image" && image) cover(image, image.width, image.height);
    else if (film.ground === "vj" && vj) {                                /* made for a small screen: a little softer, so that no steps show at this size */
      this.smallPen.putImageData(new ImageData(vj, VJ_WIDTH, VJ_HEIGHT), 0, 0); this.softPen.drawImage(this.small, 0, 0); cover(this.soft, VJ_WIDTH, VJ_HEIGHT);
    }
    else this.put(this.layer(`colour ${film.colour}`, w, h, (p) => {
      const g = p.createRadialGradient(w * 0.72, h * 0.2, 0, w * 0.72, h * 0.2, Math.hypot(w, h) * 0.9);
      g.addColorStop(0, `color-mix(in srgb, ${film.colour} 85%, #0b1118)`); g.addColorStop(1, `color-mix(in srgb, ${film.colour} 14%, #070b10)`); p.fillStyle = g; p.fillRect(0, 0, w, h);
    }), 0, 0);
  }
  /** Dark where words stand, so that they can be read on every picture. */
  #shade(p) {
    const { w, h } = this, { all, down } = SHADES[this.at.shade], g = p.createLinearGradient(0, 0, 0, h);
    p.fillStyle = `rgba(6,10,15,${all})`; p.fillRect(0, 0, w, h);
    for (const [place, dark] of down) g.addColorStop(place, `rgba(6,10,15,${dark})`);
    p.fillStyle = g; p.fillRect(0, 0, w, h);
  }
  #head(film, alpha) {
    const { head } = this.at; if (!film.dj && !film.name) return;
    this.words(`head ${film.dj}|${film.name}|${film.accent}`, head, 70, 44, head.y, alpha, (p, x, side) => {
      shadow(p, 14 * this.scale); font(p, 36, 400, -0.3);
      const name = film.name ? cut(p, film.name, head.w - (film.dj ? wide(p, film.dj) + 60 : 0)) : "";
      line(p, [film.dj && [film.dj, 36, 650, -0.3, WHITE, 18], film.dj && name && ["·", 36, 800, 0, film.accent, 18], name && [name, 36, 400, -0.3, SOFT]].filter(Boolean), x, 44, side);
    });
  }
  #title(film, song, alpha, dy) {
    const { title, facts } = this.at;
    this.words(`title ${song.title}|${song.artist}`, title, 400, 320, title.y + dy, alpha, (p, x, side) => {
      const { size, lines } = fit(p, song.title, title.size, title.w, 680, -0.026), low = song.artist ? 320 - title.artist * 1.42 : 320;
      shadow(p, 24 * this.scale);
      lines.forEach((words, i) => line(p, [[words, size, 680, -size * 0.026, WHITE]], x - (side === "left" ? size * 0.05 : 0), low - (lines.length - 1 - i) * size * 1.08, side));
      if (song.artist) { font(p, title.artist, 430, -0.6); line(p, [[cut(p, song.artist, title.w), title.artist, 430, -0.6, SOFT]], x, 320, side); }
    });
    const said = [song.bpm ? [String(Math.round(song.bpm * 10) / 10), "BPM"] : null, song.key ? [song.key, "KEY"] : null].filter(Boolean);
    if (said.length) this.words(`facts ${said}|${film.accent}`, facts, 90, 60, facts.y + dy, alpha, (p, x, side) => {
      shadow(p, 16 * this.scale); line(p, said.flatMap(([value, word]) => [[value, facts.size, 560, -0.5, WHITE, 10], [word, 22, 600, 1.6, FAINT, 40]]), x, 60, side);
    });
  }
  /** What comes next, and in a mix how much of each deck is in the sound. */
  #next(film, plan, rest) {
    const { next } = this.at, { pen } = this, left = next.side === "left" ? next.x : next.side === "right" ? next.x - next.w : next.x - next.w / 2;
    const shown = Math.max(plan.nextCome, plan.decks ? plan.decksCome : 0);
    if (shown > 0 && next.side !== "middle") {                            /* the picture behind can be white here */
      const rx = next.w * 1.05, ry = 330;
      this.put(this.layer(`behind ${this.look}`, 2 * rx, 2 * ry, (p) => { p.scale(rx, ry); const g = p.createRadialGradient(1, 1, 0, 1, 1, 1); for (const [a, dark] of [[0, 0.62], [0.45, 0.5], [0.8, 0.14], [1, 0]]) g.addColorStop(a, `rgba(6,10,15,${dark})`); p.fillStyle = g; p.fillRect(0, 0, 2, 2); }), left + next.w * 0.55 - rx, next.y + 76 - ry, rest * shown);
    }
    if (plan.next && plan.nextCome > 0) {
      const { title, artist } = plan.next;
      this.words(`next ${title}|${artist}|${film.accent}`, next, 200, 30, next.y, rest * plan.nextCome, (p, x, side) => {
        shadow(p, 18 * this.scale, 0.6); line(p, [["NEXT", 24, 700, 3, FAINT]], x, 30, side);
        font(p, next.size, 620, -1); line(p, [[cut(p, title, next.w), next.size, 620, -1, WHITE]], x, 34 + next.size * 1.2, side);
        if (artist) { font(p, next.size * 0.74, 420, -0.3); line(p, [[cut(p, artist, next.w), next.size * 0.74, 420, -0.3, SOFT]], x, 34 + next.size * 2.25, side); }
      });
    }
    if (!plan.decks || plan.decksCome <= 0) return;
    const y = next.y + next.size * 2.25 + 40, names = next.w * 0.5, bar = next.w - names;      /* decks have no colours of their own, as on the player: the louder one is lighter */
    plan.decks.forEach((d, i) => {
      const top = y + i * 38, alpha = rest * plan.decksCome * (0.45 + 0.55 * d.level);
      this.put(this.layer(`deck ${d.deck}|${d.title}`, names, 40, (p) => { shadow(p, 12 * this.scale, 0.6); font(p, 24, 500, -0.2); line(p, [[String(d.deck), 24, 700, 0, WHITE, 14], [cut(p, d.title, names - 60), 24, 500, -0.2, SOFT]], 2, 28, "left"); }), left - 2, top - 16, alpha);
      pen.globalAlpha = alpha;
      pen.fillStyle = "rgba(255,255,255,.2)"; pen.beginPath(); pen.roundRect(left + names, top, bar, 8, 4); pen.fill();
      if (d.level > 0.01) { pen.fillStyle = WHITE; pen.beginPath(); pen.roundRect(left + names, top, Math.max(8, bar * d.level), 8, 4); pen.fill(); }
    });
    pen.globalAlpha = 1;
  }
  /** The whole set, with the place in it. */
  #wave(film, plan, wave, alpha) {
    const { x, y, w, h, bar, gap } = this.at.wave, { time } = this.at, { pen } = this, n = Math.floor((w + gap) / (bar + gap)), long = film.length >= 3600;
    if (wave) {
      const draw = (colour) => (p) => {
        p.fillStyle = colour; p.beginPath();
        for (let i = 0; i < n; i++) {
          const a = Math.floor((i * wave.all.length) / n), b = Math.max(a + 1, Math.floor(((i + 1) * wave.all.length) / n)); let v = 0;
          for (let k = a; k < b; k++) v = Math.max(v, wave.all[k]);
          const tall = Math.max(4, Math.min(1, v) ** 1.25 * h); p.roundRect(i * (bar + gap), (h - tall) / 2, bar, tall, bar / 2);
        }
        p.fill();
      };
      const now = Math.min(w, Math.max(0, plan.part * w));
      this.put(this.layer(`to come ${wave.id}`, w, h, draw("rgba(236,244,246,.34)")), x, y, alpha, now, w - now);
      this.put(this.layer(`been ${wave.id} ${film.accent}`, w, h, draw(film.accent)), x, y, alpha, 0, now);
      pen.globalAlpha = alpha; pen.fillStyle = WHITE; pen.beginPath(); pen.roundRect(x + now - 2, y - 10, 4, h + 20, 2); pen.fill();
      pen.fillStyle = FAINT; pen.beginPath(); for (const s of film.songs) if (s.at > 1) pen.roundRect(x + (s.at / film.length) * w - 1.5, y + h + 12, 3, 12, 1.5); pen.fill();
    }
    pen.globalAlpha = alpha; font(pen, time.size, 560, 0); pen.fillStyle = WHITE; digits(pen, clock(plan.t, long), x, time.y);
    pen.fillStyle = FAINT; digits(pen, clock(film.length, long), x + w, time.y, true); pen.globalAlpha = 1;
  }
  /** The sound around this moment: highs in front of middles in front of lows, this moment in the middle. */
  #live(film, plan, bands, alpha) {
    const { y, h, seconds } = this.at.live, { pen, w } = this, bar = 6, gap = 4, n = Math.ceil(w / (bar + gap)) + 1, each = Math.max(1, Math.round((seconds * PER_SECOND) / n)), pixels = (bar + gap) / each, now = plan.t * PER_SECOND, first = Math.floor((now - (w / 2) / pixels) / each);
    [["rgba(228,236,240,.30)", 0, 1], ["rgba(228,236,240,.46)", 1, 0.8], ["rgba(244,248,248,.92)", 2, 0.42]].forEach(([colour, k, most]) => {
      pen.globalAlpha = alpha; pen.fillStyle = colour; pen.beginPath();
      for (let i = 0; i <= n; i++) {
        const e = (first + i) * each; let v = 0; if (e < 0) continue;
        for (let j = 0; j < each; j++) v = Math.max(v, bands[3 * (e + j) + k] ?? 0);
        const tall = Math.max(k ? 0 : 4, (v / 127) ** 1.1 * h * most); if (tall > 1) pen.roundRect(w / 2 + (e - now) * pixels, y - tall / 2, bar, tall, bar / 2);
      }
      pen.fill();
    });
    pen.fillStyle = WHITE; pen.beginPath(); pen.roundRect(w / 2 - 2, y - h / 2 - 16, 4, h + 32, 2); pen.fill(); pen.globalAlpha = 1;
  }
  #card(film, which, alpha) {
    const { card } = this.at, first = which === "first", n = film.songs.length, small = film.name ? film.dj : "";
    const big = (film.name || film.dj || "Set").trim(), more = first ? film.date ?? "" : [n ? `${n} ${n === 1 ? "song" : "songs"}` : "", clock(film.length, film.length >= 3600)].filter(Boolean).join(" · ");
    this.words(`card ${which} ${big}|${small}|${more}|${film.accent}`, card, 640, 380, card.y + 24 * (1 - alpha) * (first ? -1 : 1), alpha, (p, x, side) => {
      const { size, lines } = fit(p, big, card.size, card.w, 700, -0.032), top = 380 - (lines.length - 1) * size * 1.06;
      shadow(p, 30 * this.scale, 0.45);
      p.fillStyle = film.accent; p.beginPath(); p.roundRect(side === "middle" ? x - 44 : x, top - size * 1.24, 88, 8, 4); p.fill();
      lines.forEach((words, i) => line(p, [[words, size, 700, -size * 0.032, WHITE]], x - (side === "left" ? size * 0.05 : 0), top + i * size * 1.06, side));
      if (small) { font(p, card.sub, 430, -0.8); line(p, [[cut(p, small, card.w), card.sub, 430, -0.8, SOFT]], x, 380 + card.sub * 1.5, side); }
      if (more) { font(p, 34, 480, 0); line(p, [[cut(p, more, card.w), 34, 480, 0, FAINT]], x, 380 + (small ? card.sub * 1.5 : 0) + 70, side); }
    });
  }
}
