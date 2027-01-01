/* The manual as Studio reads it: README.md and FEATURES.md in one text. Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import fs from "node:fs";
import { joinManual } from "../../js/manual-text.js";
export const manualText = (root = new URL("../../../", import.meta.url)) => joinManual(...["README.md", "FEATURES.md"].map((name) => fs.readFileSync(new URL(name, root), "utf8")));
