/* host_chipsum_test.c -- ExtendRR: the Tests page's side of the external OpenCL probe (src/mods/tests/chipsum.c).
 * No OpenCL here: files stand in for its helper. Discovery is not a GEMM pass; a wrong runtime, wrong arithmetic or an
 * underrun during the playback run must never produce an encouraging number.
 * Copyright (C) 2026 Nic Pittman. GPL-3.0-or-later.
 */
#include "../src/core/xrr.h"
#include <sys/stat.h>
#include "../src/platform/decks.h"
#include "../src/mods/tests/tests.h"
#include "../src/mods/tests/chipsum.h"

static int checks, fails, decks, logs;
#define CHECK(c, what) do { if (!(c)) { fails++; printf("FAIL %s\n", what); } checks++; } while (0)
static char folder[160], log[12000];
int rrp_deck_transport(int d, struct rrp_transport *t, uint32_t *seen) { (void)d; memset(t, 0, sizeof *t); t->playing = decks == 2; *seen = 0; return 0; }
void xrr_log(const char *f, ...) { va_list a; va_start(a, f); int n = vsnprintf(log + strlen(log), sizeof log - strlen(log), f, a); if (n > 0 && strlen(log) < sizeof log - 2) strcat(log, "\n"); va_end(a); logs++; }
static const char *path(const char *n) { static char p[220]; snprintf(p, sizeof p, "%s%s", CHIP_FOLDER, n); return p; }
static void put(const char *n, const char *text) { FILE *f = fopen(path(n), "wb"); if (!f) { fails++; return; } fputs(text, f); fclose(f); }
static int there(const char *n) { return access(path(n), F_OK) == 0; }
static void begin(int mode) { char t[72] = "wrong"; CHECK(!cs_start(1000, mode, t, sizeof t), "manual start"); }
int main(void)
{
    snprintf(folder, sizeof folder, "%s", CHIP_FOLDER);
    mkdir(folder, 0700);
    put("chip.here", "");
    char t[72];
    CHECK(cs_offered(), "C0 the helper is offered only when its RAM marker is there");
    CHECK(cs_start(1000, 0, t, sizeof t) == 0 && there("chip.run"), "C1 checked GEMM with both decks stopped asks the helper");
    put("chip.txt", "CHIP_SUM step library\nCHIP_SUM runtime=RR_1.08_known\nCHIP_SUM fact name=\"GC2000\"\nCHIP_SUM check kernel=one right=yes off_by_millionths=2\nCHIP_SUM check kernel=four right=yes off_by_millionths=2\nCHIP_SUM speed run=1 kernel=four wait_after=1 sums_s=4000 million_s=884 of_need=108%\nCHIP_SUM end code 0\n");
    CHECK(cs_done(1100, 0, t, sizeof t) == 1 + TG_OK && strstr(t, "884 million"), "C2 a complete reply may finish in one poll");
    CHECK(cs_done(1200, 0, t, sizeof t) == 1 + TG_OK && strstr(t, "884 million") && strstr(t, "108 %"), "C3 a checked GEMM: its speed, not a whole-model claim");
    CHECK(strstr(log, "GC2000") && !there("chip.txt"), "C4 every result line goes into the log and the reply is removed");

    unlink(path("chip.run")); unlink(path("chip.info")); unlink(path("chip.plays"));
    decks = 2;
    CHECK(cs_start(1000, 0, t, sizeof t) < 0 && strstr(t, "stop both") && !there("chip.run"), "C5 no GEMM beside a playing deck");
    decks = 0;
    CHECK(cs_start(1000, 1, t, sizeof t) < 0 && strstr(t, "start both") && !there("chip.plays"), "C6 no playback test until both decks play");
    decks = 0;
    CHECK(cs_start(1000, -1, t, sizeof t) == 0 && there("chip.info"), "C7 discovery has its own request");
    put("chip.txt", "CHIP_SUM runtime=RR_1.08_known\nCHIP_SUM fact name=\"GC2000\"\nCHIP_SUM info_only=yes no_kernel=yes\nCHIP_SUM end code 0\n");
    CHECK(cs_done(1200, 0, t, sizeof t) == 1 + TG_OK && strstr(t, "No kernel"), "C8 information alone is not called a GEMM pass");

    begin(-1);
    put("chip.txt", "CHIP_SUM step library\nCHIP_SUM refused runtime=\"clGetDeviceIDs is at offset 1, not 15820\"\nCHIP_SUM end code 1\n");
    CHECK(cs_done(1200, 0, t, sizeof t) == 1 + TG_LOOK && strstr(t, "not the known"), "C9 a changed runtime is refused before a device call");
    CHECK(strstr(log, "clGetDeviceIDs"), "C10 the log names the differing export");

    begin(0);
    put("chip.txt", "CHIP_SUM check kernel=one right=yes\nCHIP_SUM check kernel=four right=NO\nCHIP_SUM failed at=\"the results are wrong\"\nCHIP_SUM end code 1\n");
    CHECK(cs_done(1200, 0, t, sizeof t) == 1 + TG_LOOK && strstr(t, "wrong results"), "C11 either kernel wrong: no speed result");

    decks = 2; begin(1); decks = 0;
    put("chip.txt", "CHIP_SUM speed run=4 kernel=four wait_after=16 sums_s=5000 million_s=1105 of_need=135%\nCHIP_SUM end code 0\n");
    CHECK(cs_done(1200, 2, t, sizeof t) == 1 + TG_LOOK && strstr(t, "2 sound dropouts"), "C12 a fast number never hides playback dropouts");

    begin(0);
    CHECK(!cs_done(1200, 0, t, sizeof t), "C13 waiting for the helper");
    CHECK(cs_done(52000, 0, t, sizeof t) == 1 + TG_LOOK && strstr(t, "does not answer") && there("chip.stop"), "C14 its own timeout asks the external watchdog to stop");
    cs_stop(); CHECK(!there("chip.run") && !there("chip.info") && !there("chip.plays"), "C15 no stale request starts a later run");

    unlink(path("chip.here")); unlink(path("chip.stop")); CHECK(!there("chip.here") && !there("chip.stop"), "C16 no test files left");
    printf("RESULT %s (%d checks, %d failures)\n", fails ? "FAIL" : "ALL_PASS", checks, fails);
    return fails != 0;
}
