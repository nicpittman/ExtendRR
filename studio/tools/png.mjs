/* ExtendRR Studio: a picture of the player's screen as a PNG file, for tools/feature-pictures.mjs. With 256 colours or fewer it gets a
 * list of them, which is a third of the size; each row takes the filter that packs best. Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import zlib from "node:zlib";

/** The engine's overlay (RGB565, or 32 bits with red first) as red, green, blue. */
export function screenPixels({ pixels, w, h }) {
  const out = Buffer.alloc(w * h * 3), short = pixels instanceof Uint16Array;
  for (let i = 0; i < w * h; i += 1) {
    const v = pixels[i];
    if (short) { out[i * 3] = Math.round((v >> 11) * 255 / 31); out[i * 3 + 1] = Math.round((v >> 5 & 63) * 255 / 63); out[i * 3 + 2] = Math.round((v & 31) * 255 / 31); }
    else { out[i * 3] = v & 255; out[i * 3 + 1] = v >> 8 & 255; out[i * 3 + 2] = v >> 16 & 255; }
  }
  return out;
}
function crc32(bytes) {
  let c = ~0;
  for (const byte of bytes) { c ^= byte; for (let k = 0; k < 8; k += 1) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1; }
  return ~c >>> 0;
}
const chunk = (type, data) => {
  const body = Buffer.concat([Buffer.from(type), data]), out = Buffer.alloc(body.length + 8);
  out.writeUInt32BE(data.length); body.copy(out, 4); out.writeUInt32BE(crc32(body), body.length + 4);
  return out;
};
/** Each row as it is, as the difference to the left, or to the one above: the one with the smallest numbers. */
function filtered(data, width, h, step) {
  const raw = Buffer.alloc((width + 1) * h);
  for (let y = 0; y < h; y += 1) {
    let best = Infinity;
    for (const kind of [0, 1, 2]) {
      const row = Buffer.alloc(width); let sum = 0;
      for (let x = 0; x < width; x += 1) {
        const v = data[y * width + x], a = kind === 1 && x >= step ? data[y * width + x - step] : kind === 2 && y ? data[(y - 1) * width + x] : 0;
        row[x] = v - a & 255; sum += row[x] < 128 ? row[x] : 256 - row[x];
      }
      if (sum < best) { best = sum; raw[y * (width + 1)] = kind; row.copy(raw, y * (width + 1) + 1); }
    }
  }
  return raw;
}
export function png(rgb, w, h) {
  const colours = new Map();
  for (let i = 0; i < rgb.length && colours.size <= 256; i += 3) { const c = rgb.readUIntBE(i, 3); if (!colours.has(c)) colours.set(c, colours.size); }
  const few = colours.size <= 256, head = Buffer.alloc(13), parts = [];
  head.writeUInt32BE(w); head.writeUInt32BE(h, 4); head[8] = 8; head[9] = few ? 3 : 2;
  if (few) {
    const list = Buffer.alloc(colours.size * 3), index = Buffer.alloc(w * h), raw = Buffer.alloc((w + 1) * h);
    for (const [c, n] of colours) list.writeUIntBE(c, n * 3, 3);
    for (let i = 0; i < w * h; i += 1) index[i] = colours.get(rgb.readUIntBE(i * 3, 3));
    for (let y = 0; y < h; y += 1) index.copy(raw, y * (w + 1) + 1, y * w, (y + 1) * w);
    parts.push(chunk("PLTE", list), chunk("IDAT", zlib.deflateSync(raw, { level: 9 })));
  } else parts.push(chunk("IDAT", zlib.deflateSync(filtered(rgb, w * 3, h, 3), { level: 9 })));
  return Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk("IHDR", head), ...parts, chunk("IEND", Buffer.alloc(0))]);
}
