/* cover_none.c -- ExtendRR: stands in for src/mods/browse/cover.c in host tests that show no cover.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "../src/mods/browse/cover.h"
#include "../src/mods/browse/preview.h"
unsigned cover_ask(int who, const char *dir, const char *path, const char *song) { (void)who; (void)dir; (void)path; (void)song; return 0; }
void cover_drop(int who) { (void)who; }
int cover_get(int who, unsigned nr, uint16_t *px) { (void)who; (void)nr; (void)px; return 0; }
unsigned preview_ask(int who, const char *dir, const char *path) { (void)who; (void)dir; (void)path; return 0; }
void preview_drop(int who) { (void)who; }
int preview_get(int who, unsigned nr, uint8_t *to) { (void)who; (void)nr; (void)to; return 0; }
int preview_rgb(int who, unsigned nr, uint8_t (*to)[3]) { (void)who; (void)nr; (void)to; return 0; }
