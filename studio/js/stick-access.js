/*
 * ExtendRR Studio: can this browser open a USB stick, and if not, what helps. Asked by Stems and Install before anybody presses the button.
 * Writing to a folder is the File System Access API: desktop Chrome, Edge and Opera have it, Firefox and Safari do not, Brave blocks it until it is switched on.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */

/** null = it can. Otherwise { title, text }: why not, and what to do. */
export function stickProblem(on = globalThis) {
  if (typeof on.showDirectoryPicker === "function" && on.isSecureContext !== false) return null;
  if (on.isSecureContext === false) return { title: "This address cannot open a USB stick.", text: "Open Studio over https, or on this computer at http://localhost." };
  const { userAgent = "", brave } = on.navigator ?? {};
  if (/Android|iPhone|iPad|Mobile/i.test(userAgent)) return { title: "A phone or tablet cannot do this.", text: "Open Studio in Chrome or Edge on a computer." };
  if (brave) return { title: "Brave blocks access to USB sticks.", text: "Open this page in Chrome or Edge. Or allow it in Brave: open brave://flags, search for File System Access, choose Enabled and restart Brave." };
  const name = /Firefox\//.test(userAgent) ? "Firefox" : /Safari\//.test(userAgent) && !/Chrom(e|ium)\//.test(userAgent) ? "Safari" : "This browser";
  return { title: `${name} cannot open a USB stick.`, text: "Open this page in Chrome or Edge on a computer." };
}
