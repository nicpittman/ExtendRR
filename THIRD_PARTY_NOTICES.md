# Third-party notices for ExtendRR

ExtendRR by Nic Pittman, built on RRMODS (c) Johan Li and contributors, GPL-3.0-or-later (see LICENSE). It includes code from these projects. The source code is in `source/`; each project's licence file is also next to its code there (`source/third_party/`).

## XZ Mods (OpticMystic)

https://github.com/OpticMystic/XZ-Mods, commit 983a9cd. Used: the rekordbox export.pdb reader, the layered waveform and the 5x7 pixel font, with RR changes as patches. No MPL-licensed files are included.

```
MIT License

Copyright (c) 2026 VJ.Tools

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

## Doom (id Software) by way of doomgeneric

https://github.com/ozkl/doomgeneric, commit e257a09. Used: the engine for DOOMRR in RR Arcade, as a program of its own beside the player. Unchanged files in `source/third_party/doomgeneric/upstream/`; our part is in `source/src/doom/`.

- Copyright (C) 1993-1996 Id Software, Inc.
- Copyright (C) 2005-2014 Simon Howard (Chocolate Doom), and other contributors named in the files

GNU General Public License, version 2 or (at your option) any later version; ExtendRR uses it under version 3. The text of version 2: `source/third_party/doomgeneric/LICENSE`. No game file, picture or sound of Doom is part of ExtendRR. DOOM is a trademark of id Software LLC (ZeniMax Media); ExtendRR has no connection with them.

## Inter (The Inter Project Authors)

https://github.com/rsms/inter, version 4.001 as published in Google Fonts (https://github.com/google/fonts/tree/main/ofl/inter). Used: the letters of the Professional look, of CDJ View and VJ View, and of the word Extend in the start picture. `gen_ui_font.py`, `gen_cdj_inter.py`, `gen_vis_inter.py` and `gen_splash_mark.py` in `source/tools/` turn them into the pixels in `source/src/ui/ui_font.c`, `source/src/mods/cdjview/cdjview_inter.c`, `source/src/mods/visual/visual_inter.c` and `source/src/mods/splash/splash_mark.c`; those tables stay under the licence below. The font file itself is not included.

```
Copyright 2020 The Inter Project Authors (https://github.com/rsms/inter)

This Font Software is licensed under the SIL Open Font License, Version 1.1.
This license is copied below, and is also available with a FAQ at:
https://scripts.sil.org/OFL


-----------------------------------------------------------
SIL OPEN FONT LICENSE Version 1.1 - 26 February 2007
-----------------------------------------------------------

PREAMBLE
The goals of the Open Font License (OFL) are to stimulate worldwide
development of collaborative font projects, to support the font creation
efforts of academic and linguistic communities, and to provide a free and
open framework in which fonts may be shared and improved in partnership
with others.

The OFL allows the licensed fonts to be used, studied, modified and
redistributed freely as long as they are not sold by themselves. The
fonts, including any derivative works, can be bundled, embedded, 
redistributed and/or sold with any software provided that any reserved
names are not used by derivative works. The fonts and derivatives,
however, cannot be released under any other type of license. The
requirement for fonts to remain under this license does not apply
to any document created using the fonts or their derivatives.

DEFINITIONS
"Font Software" refers to the set of files released by the Copyright
Holder(s) under this license and clearly marked as such. This may
include source files, build scripts and documentation.

"Reserved Font Name" refers to any names specified as such after the
copyright statement(s).

"Original Version" refers to the collection of Font Software components as
distributed by the Copyright Holder(s).

"Modified Version" refers to any derivative made by adding to, deleting,
or substituting -- in part or in whole -- any of the components of the
Original Version, by changing formats or by porting the Font Software to a
new environment.

"Author" refers to any designer, engineer, programmer, technical
writer or other person who contributed to the Font Software.

PERMISSION & CONDITIONS
Permission is hereby granted, free of charge, to any person obtaining
a copy of the Font Software, to use, study, copy, merge, embed, modify,
redistribute, and sell modified and unmodified copies of the Font
Software, subject to the following conditions:

1) Neither the Font Software nor any of its individual components,
in Original or Modified Versions, may be sold by itself.

2) Original or Modified Versions of the Font Software may be bundled,
redistributed and/or sold with any software, provided that each copy
contains the above copyright notice and this license. These can be
included either as stand-alone text files, human-readable headers or
in the appropriate machine-readable metadata fields within text or
binary files as long as those fields can be easily viewed by the user.

3) No Modified Version of the Font Software may use the Reserved Font
Name(s) unless explicit written permission is granted by the corresponding
Copyright Holder. This restriction only applies to the primary font name as
presented to the users.

4) The name(s) of the Copyright Holder(s) or the Author(s) of the Font
Software shall not be used to promote, endorse or advertise any
Modified Version, except to acknowledge the contribution(s) of the
Copyright Holder(s) and the Author(s) or with their explicit written
permission.

5) The Font Software, modified or unmodified, in part or in whole,
must be distributed entirely under this license, and must not be
distributed under any other license. The requirement for fonts to
remain under this license does not apply to any document created
using the Font Software.

TERMINATION
This license becomes null and void if any of the above conditions are
not met.

DISCLAIMER
THE FONT SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO ANY WARRANTIES OF
MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT
OF COPYRIGHT, PATENT, TRADEMARK, OR OTHER RIGHT. IN NO EVENT SHALL THE
COPYRIGHT HOLDER BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY,
INCLUDING ANY GENERAL, SPECIAL, INDIRECT, INCIDENTAL, OR CONSEQUENTIAL
DAMAGES, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
FROM, OUT OF THE USE OR INABILITY TO USE THE FONT SOFTWARE OR FROM
OTHER DEALINGS IN THE FONT SOFTWARE.
```

## JetBrains Mono (The JetBrains Mono Project Authors)

https://github.com/JetBrains/JetBrainsMono, the variable font as published in Google Fonts (https://github.com/google/fonts/tree/main/ofl/jetbrainsmono). Used: the letters of the terminal. `source/tools/gen_mono_font.py` turns them into the pixels in `source/src/mods/terminal/term_font.c`; that table stays under the licence below. The font file itself is not included.

```
Copyright 2020 The JetBrains Mono Project Authors (https://github.com/JetBrains/JetBrainsMono)

This Font Software is licensed under the SIL Open Font License, Version 1.1.
The licence is the one printed in full above, under Inter.
```

## dr_flac (David Reid)

https://github.com/mackron/dr_libs, commit dfe8377.

```
This software is available as a choice of the following licenses. Choose
whichever you prefer.

===============================================================================
ALTERNATIVE 1 - Public Domain (www.unlicense.org)
===============================================================================
This is free and unencumbered software released into the public domain.

Anyone is free to copy, modify, publish, use, compile, sell, or distribute this
software, either in source code form or as a compiled binary, for any purpose,
commercial or non-commercial, and by any means.

In jurisdictions that recognize copyright laws, the author or authors of this
software dedicate any and all copyright interest in the software to the public
domain. We make this dedication for the benefit of the public at large and to
the detriment of our heirs and successors. We intend this dedication to be an
overt act of relinquishment in perpetuity of all present and future rights to
this software under copyright law.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN
ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION
WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

For more information, please refer to <http://unlicense.org/>

===============================================================================
ALTERNATIVE 2 - MIT No Attribution
===============================================================================
Copyright 2020 David Reid

Permission is hereby granted, free of charge, to any person obtaining a copy of
this software and associated documentation files (the "Software"), to deal in
the Software without restriction, including without limitation the rights to
use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies
of the Software, and to permit persons to whom the Software is furnished to do
so.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

## TJpgDec (ChaN)

http://elm-chan.org/fsw/tjpgd/, R0.03. Used: the JPEG decoder, unmodified, for the covers in the MODS browser.

```
TJpgDec - Tiny JPEG Decompressor R0.03                      (C)ChaN, 2021

The TJpgDec is a generic JPEG decompressor module for tiny embedded systems.
This is a free software that opened for education, research and commercial
developments under license policy of following terms.

 Copyright (C) 2021, ChaN, all right reserved.

* The TJpgDec module is a free software and there is NO WARRANTY.
* No restriction on use. You can use, modify and redistribute it for
  personal, non-profit or commercial products UNDER YOUR RESPONSIBILITY.
* Redistributions of source code must retain the above copyright notice.
```

## In what is built: glibc and GCC's runtime

Two programs are linked statically, so parts of the C library and of the compiler's runtime are inside them. `rbp_inject`, the small program in `autoexec.bin` that loads the library, is the program of RRMODS by Johan Li, changed by Nic Pittman in December 2026. The Doom program of DOOMRR is packed inside the library, `extendrr_<build>.so`, in every build. The library's own code uses the C library of the player; small parts of libgcc and GCC's start files are in it too.

- The GNU C Library (glibc) 2.39 (Ubuntu 2.39-0ubuntu8, package libc6-dev-armel-cross 2.39-0ubuntu8cross1), Copyright (C) 1988-2024 Free Software Foundation, Inc. and others. GNU Lesser General Public License, version 2.1 or later: `source/src/loader/LGPL-2.1.txt`, in a release package `LGPL-2.1.txt`
- libgcc and the start files of GCC 13.3.0 (Ubuntu 13.3.0-6ubuntu2~24.04, package libgcc-13-dev-armel-cross 13.3.0-6ubuntu2~24.04cross1), Copyright (C) 1989-2023 Free Software Foundation, Inc. GNU General Public License, version 3 or later, with the GCC Runtime Library Exception, version 3.1: `source/src/loader/GCC-RUNTIME-EXCEPTION-3.1.txt`, in a release package `GCC-RUNTIME-EXCEPTION-3.1.txt`; https://www.gnu.org/licenses/gcc-exception-3.1.html

Their source, as Ubuntu 24.04 has it, which is what the program was built with:

- glibc: https://launchpad.net/ubuntu/+source/glibc/2.39-0ubuntu8 (glibc_2.39.orig.tar.xz, glibc_2.39-0ubuntu8.debian.tar.xz), built for ARM by https://launchpad.net/ubuntu/+source/cross-toolchain-base/68ubuntu5. The original: https://ftp.gnu.org/gnu/glibc/glibc-2.39.tar.xz. Notices of others within it are in its file LICENSES.
- GCC: https://launchpad.net/ubuntu/+source/gcc-13/13.3.0-6ubuntu2~24.04 (gcc-13_13.3.0.orig.tar.gz, gcc-13_13.3.0-6ubuntu2~24.04.debian.tar.xz), built for ARM by https://launchpad.net/ubuntu/+source/gcc-13-cross-ports/16ubuntu3.3. The original: https://ftp.gnu.org/gnu/gcc/gcc-13.3.0/.

To use another version of glibc in them, build them again, in `source/`. `rbp_inject`: `arm-linux-gnueabi-gcc -static -O2 -Wall -o rbp_inject src/loader/rbp_inject.c`. Its whole source is that file and the two it takes in, `inject_call.h` and `sha1.h` beside it; more in `source/src/loader/ORIGIN.md`. The Doom program: `sh tools/doom_build.sh <folder for the results>`; its source is `src/doom` and `third_party/doomgeneric`. `build.sh` does both and puts them into the package.

## Formats, without code or text of others

The stems are read in OverCue's open format (https://github.com/OverCue-gg/overcue-stems-format, MIT License, Copyright (c) 2026 OverCue). The reader is ExtendRR's own code. From its description come only the names and sizes that make up the format, no code and no text.

The phrases and the hot cues of a rekordbox export, and the small export.pdb that the tests write, follow what Deep Symmetry has found out about these formats (https://djl-analysis.deepsymmetry.org). Only facts about their layout, no code and no text.
