/*
 * ExtendRR Studio, set video: the finished looks: where everything stands, in the measures of a full picture. paint.js draws by it. No page here.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 *
 * side: "left", "right" or "middle" of x. title.y and facts.y: the line the last words stand on. live: the sound around this moment, large.
 */
export const SHAPES = { wide: { w: 1920, h: 1080 }, tall: { w: 1080, h: 1920 } };
export const LOOKS = [["stage", "Stage: the song at the bottom left"], ["middle", "Centre: all text in the centre"], ["wave", "Wave: a waveform across the picture"]];

const WIDE = { wave: { x: 104, y: 900, w: 1712, h: 92, bar: 4, gap: 3 }, time: { y: 1036, size: 28 }, head: { x: 104, y: 112, side: "left", w: 1000 }, next: { x: 1816, y: 112, w: 760, size: 46, side: "right" } };
const TALL = { wave: { x: 76, y: 1500, w: 928, h: 84, bar: 4, gap: 3 }, time: { y: 1634, size: 30 }, head: { x: 76, y: 210, side: "left", w: 928 }, next: { x: 76, y: 330, w: 928, size: 46, side: "left" } };

export const PLACES = {
  stage: {
    wide: { ...WIDE, shade: "bottom", title: { x: 104, y: 842, size: 100, artist: 52, w: 1330, side: "left" }, facts: { x: 1816, y: 842, size: 46, side: "right" }, card: { x: 104, y: 560, size: 148, sub: 58, w: 1712, side: "left" } },
    tall: { ...TALL, shade: "bottom", title: { x: 76, y: 1340, size: 86, artist: 50, w: 928, side: "left" }, facts: { x: 76, y: 1430, size: 40, side: "left" }, card: { x: 76, y: 900, size: 116, sub: 52, w: 928, side: "left" } },
  },
  middle: {
    wide: { ...WIDE, shade: "even", head: { x: 960, y: 112, side: "middle", w: 1500 }, title: { x: 960, y: 500, size: 112, artist: 54, w: 1560, side: "middle" }, facts: { x: 960, y: 590, size: 40, side: "middle" }, next: { x: 960, y: 672, w: 900, size: 38, side: "middle" },
      wave: { x: 410, y: 932, w: 1100, h: 60, bar: 4, gap: 3 }, card: { x: 960, y: 540, size: 150, sub: 58, w: 1640, side: "middle" } },
    tall: { ...TALL, shade: "even", head: { x: 540, y: 210, side: "middle", w: 928 }, title: { x: 540, y: 940, size: 90, artist: 50, w: 928, side: "middle" }, facts: { x: 540, y: 1040, size: 40, side: "middle" }, next: { x: 540, y: 1180, w: 880, size: 42, side: "middle" }, card: { x: 540, y: 900, size: 116, sub: 52, w: 928, side: "middle" } },
  },
  wave: {
    wide: { ...WIDE, shade: "deep", live: { y: 470, h: 330, seconds: 9 }, title: { x: 104, y: 842, size: 84, artist: 46, w: 1330, side: "left" }, facts: { x: 1816, y: 842, size: 46, side: "right" }, wave: { x: 104, y: 916, w: 1712, h: 60, bar: 4, gap: 3 }, card: { x: 104, y: 560, size: 148, sub: 58, w: 1712, side: "left" } },
    tall: { ...TALL, shade: "deep", live: { y: 860, h: 420, seconds: 5 }, title: { x: 76, y: 1340, size: 80, artist: 48, w: 928, side: "left" }, facts: { x: 76, y: 1430, size: 40, side: "left" }, card: { x: 76, y: 900, size: 116, sub: 52, w: 928, side: "left" } },
  },
};
/** How dark the picture gets: [place from top to bottom, how much]. */
export const SHADES = {
  bottom: { all: 0.16, down: [[0, 0.72], [0.13, 0.32], [0.26, 0], [0.34, 0], [0.57, 0.32], [0.8, 0.74], [1, 0.92]] },
  even: { all: 0.34, down: [[0, 0.5], [0.24, 0.12], [0.5, 0.2], [0.78, 0.3], [1, 0.72]] },
  deep: { all: 0.42, down: [[0, 0.6], [0.26, 0.05], [0.56, 0.08], [0.8, 0.6], [1, 0.86]] },
};
