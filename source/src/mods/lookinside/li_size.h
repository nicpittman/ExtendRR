/* li_size.h -- ExtendRR: how much memory ExtendRR has for sure, measured and not guessed.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * We live inside the player's program, so the system counts us as a part of it. Two things can be told apart without a doubt:
 *   program  the library's own file, as much of it as lies in the memory
 *   fixed    the memory the library has from the start (.bss): only the pages that were ever used take any
 * NOT in it: what the mods ask for while they run (pictures, lists, sounds, songs). That lies among the player's own memory. So the
 * number is "at least", and every place that shows it says so.
 * The system is asked about our own addresses only (mincore), one question for each MB, about 20: not a look at all of the player's
 * memory, as /proc/self/smaps would be, which holds up everybody who asks for memory meanwhile.
 */
#ifndef LI_SIZE_H
#define LI_SIZE_H
struct li_own { unsigned program_kb, fixed_kb; };
int li_own(struct li_own *o) __attribute__((weak));      /* any thread but the sound's and the keys'. The sum in KB, 0 = it cannot be measured here */
#endif
