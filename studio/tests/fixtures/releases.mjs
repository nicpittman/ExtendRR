/* Three made-up releases for the tests, as if this repository had them: GitHub's answer, the saved list, and the two ZIPs it knows. The texts are
 * those of RRMODS 1.0.0 and 1.1.0; the ZIPs are made here, so that no package has to lie in the repository. They have RRMODS.txt, as those did.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
import fs from "node:fs";
import { HOME, ORIGIN } from "../../js/project.js";
import { makeZip, releaseFiles, sha256 } from "./make-zip.js";

const settings = (version) => `# RRMODS v${version} settings for the Pioneer XDJ-RR (firmware 1.08).\nrrfx = on\n`;
export const ZIPS = new Map(["1.1.0", "1.0.0"].map((version) => [`RRMODS-v${version}.zip`, makeZip(releaseFiles({ "RRMODS.txt": settings(version) }))]));

/** A list with the addresses of this repository, and the size and checksum of the made-up ZIPs. */
function ours(name) {
  const list = JSON.parse(fs.readFileSync(new URL(`./${name}`, import.meta.url), "utf8").replaceAll(ORIGIN.url.replace("https://github.com/", ""), HOME));
  for (const release of Array.isArray(list) ? list : list.releases) {
    for (const asset of release.assets ?? [release.zip]) {
      const zip = ZIPS.get(asset.name);
      if (!zip) continue;
      if (release.assets) Object.assign(asset, { size: zip.length, digest: `sha256:${sha256(zip)}` });
      else Object.assign(asset, { bytes: zip.length, sha256: sha256(zip) });
    }
  }
  return list;
}
export const API = ours("github-releases.json");
export const SAVED = ours("saved-releases.json");
