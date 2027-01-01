/* tests_save.c -- ExtendRR: result and log of a test to the stick with ExtendRR.txt (see tests.h).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * One after the other, so that the log says how the first went. The writing itself is menu/savelog.c's, on its own thread.
 * After USB STOP nothing touches a stick for LATER_MS: the player lets go of it, and somebody pulls it. Then it is written, if the
 * stick with ExtendRR.txt is still in: it was the other one that was stopped. If not, the loader copies the log when it is put in again.
 */
#include "../../core/xrr.h"
#include "../../ask/savelog.h"
#include "tests.h"

#define SAVE_MS 20000                            /* a stick that takes longer is said not to answer */
#define LATER_MS 6000
enum { NONE, LATER, FILE_, LOG_, BUSY };
static struct { int st, file, again, usb; long at; char said[72]; } V;

static void says(const char *t) { snprintf(V.said, sizeof V.said, "%s", t); V.st = NONE; xrr_log("TESTS_SAVED %s", t); }
static void ts_save_not(const char *why) { char t[72]; snprintf(t, sizeof t, "NOT SAVED: %s", why); says(t); }
void ts_save_later(void)
{
    V.st = LATER; V.at = xrr_now_ms(); V.file = V.again = 0; V.usb = 1;
    snprintf(V.said, sizeof V.said, "SAVING TO USB: leave the stick in");
}
void ts_save(const char *name, const char *text)
{
    if (V.st == LATER) return;                   /* that one has everything */
    if (!name && V.st == FILE_) return;          /* the log comes after that file anyway */
    if (!name && V.st == BUSY) { V.again = 1; return; }          /* it has more in it now than when that one began */
    V.again = V.usb = 0;
    V.file = name && text && !savelog_put(name, text);
    V.st = V.file ? FILE_ : LOG_; V.at = xrr_now_ms();
    snprintf(V.said, sizeof V.said, "SAVING TO USB");
}
const char *ts_save_says(void) { return V.said; }
int ts_save_tick(long now)
{
    int st = 0; char t[72];
    const char *file = V.st ? savelog_put_said(&st) : "", *log;
    if (V.st == NONE && V.again) { V.again = 0; ts_save(NULL, NULL); return 1; }
    if (V.st == NONE) return 0;
    if (V.st == LATER) { if (now - V.at < LATER_MS) return 1; V.st = LOG_; V.at = now; }
    if (V.st == FILE_ && st) V.st = LOG_;
    if (V.st == LOG_) {
        if (!savelog_start()) V.st = BUSY;
        else if (strcmp(savelog_text(), "SAVING")) ts_save_not("try again in the menu");        /* else one is still at work: wait for it */
    } else if (V.st == BUSY && strcmp(log = savelog_text(), "SAVING")) {
        snprintf(t, sizeof t, V.file && st == 1 ? "SAVED TO USB: the log and %s" : "SAVED TO USB%.0s", file);
        if (!strcmp(log, "SAVE") || !strcmp(log, "SAVED")) says(t);                /* SAVE: the menu was opened in this moment and has cleared the answer */
        else ts_save_not(strcmp(log, "NO STICK") ? "the stick is full or cannot be written" : V.usb ? "insert the stick again" : "no stick with ExtendRR.txt");
    }
    if (V.st != NONE && now - V.at > SAVE_MS) ts_save_not("the stick does not answer");
    return V.st != NONE;
}
