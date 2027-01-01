/* mine_race.h -- ExtendRR host tests: a hand that makes, renames, deletes, moves and loads while the playlists are saved, and the stick is
 * pulled in the middle of it (mine_stick.c). Part of host_mine_test.c; with ThreadSanitizer it is race_mine.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
#include "mine_stick.h"
int brw_myt_count(void); const struct xrr_played *brw_myt_at(int i);     /* all entries of all playlists (mine_as_tags.h) */
static uint64_t sum_of(void)                     /* names, songs and their order; not the numbers a stick gives them */
{
    uint64_t h = 1469598103934665603u; brw_my_news();
    for (int i = 0; i < brw_myt_count(); i++) { const struct xrr_played *p = brw_myt_at(i); h = (h ^ p->file ^ (uint64_t)(p->bpm_x10 >> 16) << 32) * 1099511628211u; for (const char *c = p->title; *c; c++) h = (h ^ (uint8_t)*c) * 1099511628211u; }
    return h;
}
static void any(int most) { for (int i = (int)rnd((uint32_t)most); i > 0; i--) { T += 400; xrr_brw_turn(1); } }
static void some_list(void) { if (brw_lib_of(2) && rnd(4)) list(2, 1 + rnd(200)); else list(3, 2 + rnd(3)); if (brl_nit) on((int)rnd(brl_nit < 30 ? brl_nit : 30)); }
static int some_mine(void) { mine_page(); if (!brw_my_count()) return 0; enter(I_PLAYLIST, brw_my((int)rnd((uint32_t)brw_my_count()))->id); if (brl_nit) on((int)rnd(brl_nit < 30 ? brl_nit : 30)); return MY; }

static void race(int n)
{
    int did[7] = { 0 }, self = 0, was = 0; char in[300], away[300];
    g_again_too = 0; sh("rm -rf usb1 usb2 away"); steps(9000); CHECK(brw_my_state() == TAGS_OUT, "R0 the stick from before is out"); sh("mkdir -p usb1/sda && echo x > usb1/sda/ExtendRR.txt");
    snprintf(in, sizeof in, "%s/usb1/sda", w_dir); snprintf(away, sizeof away, "%s/away", w_dir);
    lib_swap(0, stick(2, big(2, 600, 0))); lib_swap(1, stick(3, lib_make(3, NTRACKS, 7, 0))); tick();
    struct mine_seen *z = mine_stick_start(in, away, t_file, t_x); uint64_t sum = sum_of();
    CHECK(z != NULL, "R0 a thread that saves"); if (!z) return;
    for (int i = 0; i < n; i++) {
        const int what = (int)rnd(8), out = __atomic_load_n(&z->out, __ATOMIC_ACQUIRE);
        if (out != was) { lib_swap(0, out ? NULL : stick(2, big(2, 600, rnd(5)))); was = out; tick(); }      /* the player sees it a moment later */
        self += sum_of() != sum;                 /* nobody has pressed anything since */
        switch (what) {
        case 0: some_list(); if (menu("Make a playlist of it")) { any(12); xrr_brw_push(); did[0]++; } break;
        case 1: some_list(); if (menu("Add to playlist")) { any(8); xrr_brw_push(); if (brw_pan()) xrr_brw_push(); did[1]++; } break;
        case 2: if (some_mine() && menu("Rename playlist")) { any(12); xrr_brw_push(); did[2]++; } break;
        case 3: if (some_mine() && brw_my_count() > 4 && menu("Delete playlist") && press_("Yes, delete it")) did[3]++; break;
        case 4: case 5: if (some_mine() && brl_nit > 1) { xrr_brw_sort(rnd(2) ? 1 + (int)rnd(3) : -1 - (int)rnd(3)); did[4]++; } break;
        case 6: if (some_mine() && menu("Remove from the playlist")) did[5]++; break;
        case 7: some_mine(); xrr_brw_load((int)rnd(2)); __atomic_store_n(&z->loads, 1, __ATOMIC_RELEASE); usleep(1000); __atomic_store_n(&z->loads, 0, __ATOMIC_RELEASE); did[6]++; usleep(rnd(3) ? 100 : 20000); break;       /* and sometimes a song's rest */
        }
        tick(); if (!rnd(6)) draw(NULL);
        sum = sum_of();
    }
    t_file = mine_stick_stop(); lib_swap(0, stick(2, big(2, 600, 0))); tick(); self += sum_of() != sum; steps(12000);
    printf("     made %d, added %d, renamed %d, deleted %d, moved %d, taken off %d, loaded %d; saved %d times; pulled %d times, the file cut off %d times, the copy %d\n", did[0], did[1], did[2], did[3], did[4], did[5], did[6], z->saves, z->pulls, z->cut_file, z->cut_copy);
    CHECK(did[0] && did[1] && did[2] && did[3] && did[4] && did[5] && did[6] && z->saves > 9 && z->pulls > 9 && z->cut_file > 2 && z->cut_copy > 2 && !z->odd, "R1 a hand that never rests, and a stick that is pulled in the middle of a save (%d odd)", z->odd);
    CHECK(!z->both, "R2 the file and its copy are never both broken: %d", z->both);
    CHECK(!z->older, "R3 what was said to be saved is there after every pull: %d", z->older);
    CHECK(!z->stray, "R4 no song without its playlist: %d", z->stray);
    CHECK(!self, "R5 no playlist changes by itself, and none that was deleted comes back with the stick: %d", self);
    CHECK(brw_my_state() == TAGS_SAVED && mine_stick_same(), "R6 at the end the stick has what the player has, twice");
    int songs = 0; for (int i = 0; i < brw_my_count(); i++) songs += (int)brw_my(i)->n;
    CHECK(sh("[ $(ls " LOGS "playlists | wc -l) -eq %d ] && [ $(cat " LOGS "playlists/*.m3u8 | grep -c '^#EXTINF:\\|^# on the other stick: ') -eq %d ]", brw_my_count(), songs), "R7 and the files for the computer: %d playlists, %d songs", brw_my_count(), songs);
}
