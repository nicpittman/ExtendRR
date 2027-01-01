/* ExtendRR Studio: the manual is two files of the repository: README.md (what it is, installing, safety) and FEATURES.md (every feature and
 * setting). Here they become one text again, for Learn, the manual, Configure and Diagnose. source/tools/join_manual.py does the same for
 * the package. Pure. Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later. */
export const FEATURES_FROM = "## The features in detail", FEATURES_BEFORE = "## Good to know";

/** README.md with the parts of FEATURES.md in their place. A README that has them itself (an older one) stays as it is. */
export function joinManual(readme, features) {
  const text = String(readme ?? ""), more = String(features ?? ""), from = more.indexOf(`${FEATURES_FROM}\n`), at = text.indexOf(`${FEATURES_BEFORE}\n`);
  if (from < 0 || at < 0 || text.includes(`${FEATURES_FROM}\n`)) return text;
  const link = (part) => part.replace(/\]\((?:README|FEATURES)\.md#/g, "](#").replaceAll("](FEATURES.md)", "](#the-features-in-detail)");
  return `${link(text.slice(0, at))}${link(more.slice(from)).trimEnd()}\n\n---\n\n${link(text.slice(at))}`;
}
