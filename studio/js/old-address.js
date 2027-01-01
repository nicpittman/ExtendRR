/*
 * ExtendRR Studio: clips.html, setvideo.html, stems.html and tips.html were pages of their own. They are sections now, and these files only
 * lead there. The link in the page says where; what stood behind ? and # goes along.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
const { hash } = document.querySelector("a");
location.replace(new URL(`./${location.search}${hash}${location.hash.length > 1 ? `/${location.hash.slice(1)}` : ""}`, location.href));
