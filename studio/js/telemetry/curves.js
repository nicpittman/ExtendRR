/*
 * ExtendRR Studio, Telemetry: how much of a song the faders let through, 1 = all of it at TRIM 12 o'clock. Own
 * descriptions, measured against the player's curves (firmware 1.08): at most 0.05 off, near the top, where nothing is
 * decided; the place where 5 % comes through is right to 1/100 of the fader's way. No page here.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
const clamp = (x) => Math.min(1, Math.max(0, x));

/** The channel fader, for each position of the fader curve switch. */
const FADER = [
  (x) => (x < 0.2 ? 2.5 * x * x : clamp(1.125 * x - 0.125)),        // opens early
  (x) => x ** 1.68,
  (x) => x ** 2.7,                                                  // opens late
];
/** The cross fader on its way from the deck's own side (0) to the other one (1), for each setting of its curve. */
const CROSS = [
  (x) => (x > 0.9994 ? 0 : 1),                                      // a cut at the very end
  (x) => Math.cos((x * Math.PI) / 2),                               // equally loud all the way
  (x) => 1 - x,
  (x) => clamp(1 - (x - 0.222) / 0.278),                            // silent from the middle on
];
const TRIM = [[0, 0], [0.1, 0.06], [0.2, 0.26], [0.5, 1], [0.8, 1.76], [0.9, 2.29], [1, 2.75]];

function trim(x) {
  for (let i = 1; i < TRIM.length; i++) if (x <= TRIM[i][0]) { const [a, p] = TRIM[i - 1], [b, q] = TRIM[i]; return p + ((q - p) * (x - a)) / (b - a); }
  return 2.75;
}

/** fader, trimPosition, cross: 0..1. curves: the CURVES record. deck: 1 or 2. */
export function through(fader, trimPosition, cross, curves, deck) {
  const side = (curves >> (deck === 2 ? 12 : 8)) & 3, onWay = side === 1 ? cross : side === 2 ? 1 - cross : 0;
  return FADER[Math.min(curves & 15, 2)](clamp(fader)) * (side ? CROSS[Math.min((curves >> 4) & 15, 3)](clamp(onWay)) : 1) * trim(clamp(trimPosition));
}
