/*
 * ExtendRR Studio: how much of ExtendRR.txt the player reads. The loader copies so many setting lines and drops the
 * characters it does not allow, then the core reads so many bytes of that copy. The numbers changed between versions
 * (40, 80, 120 lines), so they are read from the C and shell source this site is served with, never kept here. A
 * published release carries its own in js/releases.json. Where neither says it, the first release's numbers count: the
 * smallest there have been, so Studio warns too early and never too late.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import { SOURCE_URL, fetchText } from "./repo-files.js";

/** v1.0.0 and v1.1.0. characters: what the loader keeps, as the inside of a RegExp class. */
export const FIRST_LIMITS = Object.freeze({ lines: 40, bytes: 2047, characters: "A-Za-z0-9_=,;. " });

/** Limits from the text of loader/autoexec.in.sh and core/xrr_core.c, or null when either no longer says it in a form known here. */
export function limitsFromSource(loader, core) {
  const copy = /tr -cd '([^']+)'[\s\\|]*grep '='\s*\|\s*head -n (\d+)/.exec(String(loader ?? ""));
  const size = /\bchar\s+(?:file|g_cfg)\[(\d+)\]/.exec(String(core ?? ""))?.[1];
  const most = /^SETTINGS_MAX_BYTES=(\d+)/m.exec(String(loader ?? ""))?.[1];
  // "\n" is the line end itself; a minus counts only as the last character, as tr takes it.
  const kept = copy?.[1].replace(/\\n/g, "");
  if (!kept || !/^[A-Za-z0-9_=,;. -]+$/.test(kept) || !(size > 1)) return null;
  return Object.freeze({ lines: Number(copy[2]), bytes: Number(size) - 1, characters: kept, ...(most > 0 ? { rawBytes: Number(most) } : {}), ...(/^#include "shipped\.h"/m.test(core) ? { defaults: true } : {}) });
}

/** Limits as js/releases.json holds them, or null. rawBytes: a longer file is refused by the loader; versions before that have none.
 * defaults: a setting without a line is what we ship (core/shipped.h); in versions before that most features are off then. */
export function validLimits(value) {
  if (value?.rawBytes !== undefined && !(Number.isInteger(value.rawBytes) && value.rawBytes > 0)) return null;
  return Number.isInteger(value?.lines) && value.lines > 0 && Number.isInteger(value?.bytes) && value.bytes > 0
    && /^[A-Za-z0-9_=,;. -]+$/.test(value?.characters ?? "") ? Object.freeze({ lines: value.lines, bytes: value.bytes, characters: value.characters, ...(value.rawBytes ? { rawBytes: value.rawBytes } : {}), ...(value.defaults === true ? { defaults: true } : {}) }) : null;
}

let current = FIRST_LIMITS;
/** The limits of the source this Studio belongs to. */
export const playerLimits = () => current;
export function setPlayerLimits(limits) { current = limits ?? FIRST_LIMITS; return current; }

let loading;
/** Read them once from the source next to this site. Without the source the first release's stay. */
export function loadPlayerLimits(fetchImpl) {
  const read = (path) => fetchText(new URL(`src/${path}`, SOURCE_URL), fetchImpl ? { fetchImpl } : {});
  loading ||= Promise.all([read("loader/autoexec.in.sh"), read("core/xrr_core.c")])
    .then(([loader, core]) => setPlayerLimits(limitsFromSource(loader, core)), () => { loading = null; return current; });
  return loading;
}
