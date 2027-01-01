# TJpgDec (JPEG decoder)

`tjpgd.c` and `tjpgd.h` are the unmodified decoder of ChaN's
[TJpgDec](http://elm-chan.org/fsw/tjpgd/00index_e.html), R0.03. `tjpgdcnf.h` holds
our settings. License: free to use and redistribute with its copyright notice, see
`LICENSE`; `UPSTREAM.txt` names the source.

It reads baseline JPEG only, takes no memory of its own and refuses everything else.
Used by `src/mods/browse/cover.c` (the cover in the MODS browser's INFO).
