/* logname.c -- ExtendRR: a log without the names of songs (setting log_names, off unless somebody wants them).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * People give their logs to others. What a song is called is nobody's business, but whether it is the same song as before helps to find
 * a fault. So a name becomes a short code made from it, ~a1b2c3: the same song has the same code in every log. Taken out are
 *   the path of a song's file, from the stick on: /media/usb1/~a1b2c3.mp3 (the kind of file stays)
 *   what stands in quotes in the lines that show a title, an artist, a playlist or what somebody searched for
 *   artist and title in the lines of a recording's set list: SETLIST 5:42 ~a1b2c3 [125.5 BPM, 9A]. The text file next to the recording keeps them
 * It works on the finished line in xrr_log, so no caller has to think of it. The line never gets longer. No lock, no allocation: any thread.
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include "logname.h"

static volatile int g_stay;
void xrr_log_names_stay(int yes) { g_stay = yes; }              /* the core reads the setting */

static char *code(char *a, char *z)              /* a .. z becomes its code; -> the end of that */
{
    char t[8]; uint32_t h = 0x811c9dc5; size_t n = (size_t)(z - a);
    if (z <= a || (*a == '~' && n == 7)) return z;            /* nothing, or it is one already */
    for (const char *p = a; p < z; p++) h = (h ^ (uint8_t)*p) * 0x01000193;
    snprintf(t, sizeof t, "~%06x", (unsigned)((h ^ h >> 24) & 0xffffff));
    if (n > 7) n = 7;
    memcpy(a, t, n); memmove(a + n, z, strlen(z) + 1);
    return a + n;
}
static char *stick_end(char *p)                  /* "/media/usb1/sda1/Contents/.." -> behind "sda1/"; p is at "/media/" */
{
    char *q = p + 7 + strcspn(p + 7, "/ ");
    if (*q != '/') return NULL;
    if (!strncmp(++q, "sd", 2)) { const size_t n = strcspn(q, "/ "); if (q[n] == '/') q += n + 1; }
    return q;
}
static int ends_file(const char *dot)            /* a song's or a film's ending, with nothing behind it that belongs to the name */
{
    static const char *const E[] = { "mp3", "flac", "wav", "wave", "aiff", "aif", "m4a", "aac", "rrclip", "rrmovie" };
    for (unsigned i = 0; i < sizeof E / sizeof *E; i++) {
        const size_t n = strlen(E[i]); const char c = strncasecmp(dot + 1, E[i], n) ? 'x' : dot[n + 1];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))) return 1;
    }
    return 0;
}
static void paths(char *m)
{
    for (char *p = m; (p = strstr(p, "/media/")); ) {
        char *a = stick_end(p), *z = NULL, *next;
        if (!a) { p += 7; continue; }
        next = strstr(a, "/media/");
        for (char *d = a; (d = strchr(d, '.')) && (!next || d < next); d++) if (ends_file(d)) { z = d; break; }
        if (!z && !strncmp(a, "Contents/", 9)) z = next ? next : a + strlen(a);        /* it was too long for the line, and its ending is not there */
        p = z ? code(a, z) : a;
    }
    for (char *p = m; (p = strstr(p, "/Contents/")); p++) {       /* a path as the library has it, without its stick */
        char *z = NULL;
        for (char *d = p + 10; (d = strchr(d, '.')); d++) if (ends_file(d)) { z = d; break; }
        code(p + 10, z ? z : p + strlen(p));
    }
}
static void quoted(char *a)                      /* from the first quote to the last: a name may have quotes in it */
{
    char *z = strrchr(a, '\''); a = strchr(a, '\'');
    if (a && z > a) code(a + 1, z); else if (a) code(a + 1, a + strlen(a));        /* the last one is missing: the line was too long */
}
static void set_line(char *a)                    /* a is at "5:42 Artist - Title [125.5 BPM, 9A]"; the last part is not always there, or was cut off */
{
    const size_t n = strspn(a, "0123456789:"); char *end, *z;
    if (!n || a[n] != ' ') return;                /* "recording ..", "end of ..", "wrote ..": no title in those */
    a += n + 1; end = a + strlen(a); z = strrchr(a, '[');
    code(a, z && z > a + 1 && z[-1] == ' ' && end[-1] == ']' && (strstr(z, " BPM") || end - z <= 9) ? z - 1 : end);
}
void xrr_log_without_names(char *m)
{
    /* the lines that show one, and from where in them */
    static const struct { const char *line, *from; } Q[] = { { "BROWSE_ID ", "(" }, { "BROWSE_DB   sample", "title=" }, { "BRW_VIEW ", "'" }, { "BRW_LOAD ", "'" }, { "BRW_GALAXY ", "'" },
        { "BRW_FIND ", "'" }, { "BRW_MIX ", "genre '" }, { "PLAYLISTS ", "'" } };
    if (g_stay) return;
    if (!strncmp(m, "SETLIST ", 8)) set_line(m + 8);
    if (*m == 'B' || *m == 'P') for (unsigned i = 0; i < sizeof Q / sizeof *Q; i++) {
        char *a;
        if (!strncmp(m, Q[i].line, strlen(Q[i].line)) && (a = strstr(m, Q[i].from))) { quoted(a); break; }
    }
    if (strchr(m, '/')) paths(m);
}
