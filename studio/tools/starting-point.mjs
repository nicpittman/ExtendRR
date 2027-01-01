/*
 * ExtendRR Studio: ExtendRR.txt of one of Configure's starting points, for a package. The same text Studio exports.
 *   node studio/tools/starting-point.mjs [essentials|dj|everything] > ExtendRR.txt      (no name: the public default)
 *   node studio/tools/starting-point.mjs --table      which feature is in which
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
import fs from "node:fs";
import { parseFeatures } from "../js/feature-table.js";
import { PUBLIC_DEFAULT, STARTING_POINTS, pointLeavesOut, pointText } from "../js/starting-points.js";

const read = (path) => fs.readFileSync(new URL(`../../source/${path}`, import.meta.url), "utf8");
const features = parseFeatures(read("src/core/features.c"));
const name = process.argv[2] ?? PUBLIC_DEFAULT;
if (name === "--table") {
  const out = STARTING_POINTS.map((point) => new Set(pointLeavesOut(point, features)));
  console.log(`| Feature | ${STARTING_POINTS.map(({ title }) => title).join(" | ")} |\n|---|${"---|".repeat(STARTING_POINTS.length)}`);
  for (const feature of features.filter((entry) => entry.name)) console.log(`| ${feature.label} | ${out.map((gone) => (gone.has(feature.name) ? "" : "yes")).join(" | ")} |`);
} else {
  const point = STARTING_POINTS.find(({ id }) => id === name);
  if (!point) throw new Error(`No starting point "${name}". There are: ${STARTING_POINTS.map(({ id }) => id).join(", ")}`);
  process.stdout.write(pointText(point, read("config/ExtendRR.txt"), features));
}
