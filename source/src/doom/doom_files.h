/* doom_files.h -- ExtendRR: put before every Doom source file by tools/doom_build.sh. No file of anybody's is opened, made or removed by them.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Doom would write its settings, saved games and screenshots into the folder it was started in: here that could be the player's own memory.
 * So its calls go to doom_main.c, which refuses all of them; the game file comes from memory (doom_wad.c).
 */
#ifndef XRR_DOOM_FILES_H
#define XRR_DOOM_FILES_H
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
FILE *doom_no_file(const char *path, const char *how);
int   doom_no(const char *path);
int   doom_no2(const char *from, const char *to);
int   doom_no_dir(const char *path, mode_t mode);
#define fopen  doom_no_file
#define remove doom_no
#define system doom_no
#define rename doom_no2
#define mkdir  doom_no_dir
#endif
