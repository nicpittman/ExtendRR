/* wave_stick.h -- ExtendRR: the waveform colour that rekordbox has written on a stick.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * PIONEER/DEVSETTING.DAT is rekordbox's file with the settings of the stick; the player writes it too, when somebody changes the colour in
 * its own menus. Four bytes with a length, the names of the program that wrote it, four bytes with a length, the settings: a mark, and at
 * +10 the colour. The player knows 1 = BLUE and 3 = RGB and draws those by itself (Waveform on STOCK). rekordbox has a third one since its
 * three-colour waveform, 4 = 3Band: this player takes that for BLUE, we can draw it. It is only read, never written.
 */
#ifndef XRR_WAVE_STICK_H
#define XRR_WAVE_STICK_H
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <unistd.h>

enum { WS_NOTHING, WS_BLUE = 1, WS_RGB = 3, WS_BANDS = 4 };       /* the numbers of the file */

static inline uint32_t ws_u32(const uint8_t *b) { return b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24; }
static inline int wave_stick_says(const uint8_t *b, size_t n)     /* the file's first n bytes -> WS_, WS_NOTHING = it says nothing that we know */
{
    if (n < 8) return WS_NOTHING;
    const uint32_t names = ws_u32(b);
    if (names > 1024 || n < 8 + names + 11) return WS_NOTHING;
    const uint8_t *set = b + 8 + names;
    if (ws_u32(b + 4 + names) < 11 || ws_u32(set) != 0x12345678) return WS_NOTHING;
    return set[10] == WS_BLUE || set[10] == WS_RGB || set[10] == WS_BANDS ? set[10] : WS_NOTHING;
}
static inline int wave_stick_colour(const char *root)             /* root: /media/usb1/sda1 */
{
    static const char *const AT[] = { "PIONEER", ".PIONEER" };
    for (int i = 0; i < 2; i++) {
        char path[600]; uint8_t b[256];
        if (snprintf(path, sizeof path, "%s/%s/DEVSETTING.DAT", root, AT[i]) >= (int)sizeof path) continue;
        int fd = open(path, O_RDONLY);
        if (fd < 0) continue;
        ssize_t n = read(fd, b, sizeof b);
        close(fd);
        return n > 0 ? wave_stick_says(b, (size_t)n) : WS_NOTHING;
    }
    return WS_NOTHING;
}
#endif
