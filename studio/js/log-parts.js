/*
 * ExtendRR Studio: a long log in parts. "Log to USB" writes ExtendRR_LOG/log-9.txt, and after 1 MB log-9-part2.txt and so on. Each part
 * begins with the first lines of the evening once more, then "0 tid=0 LOGUSB_PART 2", then it goes on (source/src/mods/menu/logusb.c).
 * Here they become one log again. Pure.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
const NAME = /^(.*?)log-(\d+)(?:-part(\d+))?\.txt$/i, GOES_ON = /^0 tid=0 LOGUSB_PART \d+\r?(?:\n|$)/m;
/** The first lines that a part repeats are at most 2 KB. */
const HEAD = 4096;

/** "ExtendRR_LOG/log-9-part2.txt" -> { of: "ExtendRR_LOG/log-9", nr: 9, part: 2 }; null for any other file. */
export function partOf(path) {
  const m = NAME.exec(path); if (!m || /[^/]$/.test(m[1])) return null;
  return { of: `${m[1]}log-${m[2]}`, nr: Number(m[2]), part: Number(m[3] ?? 1) };
}

/** Texts of the parts in their order -> one log. Also for one part that stands alone. */
export function joinParts(texts) {
  return texts.map((text, i) => {
    const m = GOES_ON.exec(text.slice(0, HEAD)), end = i < texts.length - 1 && text && !text.endsWith("\n") ? "\n" : "";
    return (!m ? text : (i ? "" : text.slice(0, m.index)) + text.slice(m.index + m[0].length)) + end;
  }).join("");
}

/** Any list of things with a path -> lists of things that belong together, in the order of the first of each. */
export function groupParts(list, pathOf) {
  const groups = new Map();
  for (const x of list) { const p = partOf(pathOf(x)), key = p ? p.of : x; if (!groups.has(key)) groups.set(key, []); groups.get(key).push({ x, part: p?.part ?? 1 }); }
  return [...groups.values()].map((g) => g.sort((a, b) => a.part - b.part).map(({ x }) => x));
}
