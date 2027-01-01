/* songlist_lib.h -- ExtendRR: a big made-up library for the host tests of the song list. Include after browser_fake.h.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * big(kind, n, turn): n songs with everything rekordbox can say about one, on 226 playlists in folders. The same n gives the same songs;
 * turn: read again, every song has another place in the table and every name another number.
 */
static uint32_t b_x;
static uint32_t brnd(uint32_t n) { b_x ^= b_x << 13; b_x ^= b_x >> 17; b_x ^= b_x << 5; return b_x % n; }
static const char *const B_A[] = { "Midnight", "Hollow", "Copper", "Silver", "Paper", "Velvet", "Slow", "Second", "Northern", "Open", "Quiet", "Golden", "Broken", "Electric", "Distant", "Warm", "Zero", "Under", "Jade", "Kinetic", "Ivory", "Lunar", "Echo", "Wild", "Yellow", "Faded", "99", "Xenon", "Quartz", "Rapid" };
static const char *const B_B[] = { "Sun", "Ferry", "Lanterns", "Harbour", "Machines", "Garden", "Signal", "Rain", "Tide", "Static", "District", "Horizon", "Mirror", "Engine", "River", "Skyline", "Drums", "Forest", "Motion", "Avenue", "Orchard", "Night", "Window", "Circuit" };
static const char *const B_C[] = { "", "", "", " (Original Mix)", " (Extended Mix)", " (Dub)", " VIP", " (Night Edit)", " Pt. 2" };
static const char *const B_N[] = { "Ilse", "Tomas", "Nadia", "Marlowe", "Orrin", "Juno", "Mira", "Theo", "Hana", "Caro", "Yuki", "Ada", "Ines", "Bram", "Lena", "Harlan", "Petra", "Goran", "Wren", "Zadie" };
static const char *const B_S[] = { "Morrow", "Areli", "Reyes", "Park", "Hale", "Castellan", "Solange", "Lindqvist", "Ito", "Wilde", "Brandt", "Moss", "Falk", "de Wit", "Kowalczyk", "Quill", "Vane", "Okafor", "Marano", "Sund" };
static const char *const B_G[] = { "Deep House", "Techno", "House", "Drum & Bass", "Breaks", "Ambient", "Disco", "Electro", "Garage", "Trance", "Dub Techno", "Downtempo", "", "Minimal", "Jungle" };
static const char *const B_L[] = { "Low Orbit", "Paper Boat", "Harbour Trax", "Night Shift", "", "Kestrel", "Plain Label", "Sund", "Office Hours" };
static const char *const B_K[] = { "8A", "8B", "9A", "7A", "10A", "3A", "2A", "5B", "11A", "1B", "4A", "12B", "6A", "", "Am", "F#m" };
static struct lib *b_l;
static int b_title(const void *a, const void *b) { uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b; int c = strcasecmp(b_l->pool + b_l->t[x].title, b_l->pool + b_l->t[y].title); return c ? c : b_l->t[x].id < b_l->t[y].id ? -1 : 1; }
static int b_artist(const void *a, const void *b) { int c = strcasecmp(b_l->pool + b_l->t[*(const uint32_t *)a].artist, b_l->pool + b_l->t[*(const uint32_t *)b].artist); return c ? c : b_title(a, b); }
static struct lib *big(int kind, uint32_t n, unsigned turn)
{
    struct lib *l = calloc(1, sizeof *l), *was = b_l; char p[120];
    b_x = 77 + n; turn = turn * 131 % n;
    l->kind = kind; l->n = n; l->t = calloc(n, sizeof *l->t); l->by_title = calloc(n, 4); l->art_trk = calloc(n, 4); l->nstems = turn;
    snprintf(l->dir, sizeof l->dir, "/media/usb%d/sda1", kind - 1); put_(l, "");
    for (uint32_t i = 0; i < n; i++) {
        const uint32_t a = brnd(30), b = brnd(24), nm = brnd(20), s = brnd(20), bpm = brnd(60) ? 11000 + brnd(3000) : brnd(3) ? 17400 : 0;
        struct trk *t = &l->t[(i + turn) % n];
        t->id = 100 + i; t->bpm_x100 = bpm; t->secs = (uint16_t)(180 + brnd(300)); t->rating = (uint8_t)brnd(6); t->color = (uint8_t)brnd(9); t->plays = (uint16_t)brnd(12);
        t->added = (uint16_t)((40 + brnd(7)) * 512 + (1 + brnd(12)) * 32 + 1 + brnd(28)); t->year = (uint16_t)(brnd(9) ? 1995 + brnd(32) : 0);
        snprintf(p, sizeof p, "%s %s%s", B_A[a], B_B[b], B_C[brnd(9)]); t->title = put_(l, p);
        snprintf(p, sizeof p, "%s %s", B_N[nm], B_S[s]); t->artist = put_(l, p);
        snprintf(p, sizeof p, "/Contents/%s/%s %u.mp3", B_S[s], B_A[a], (unsigned)i); t->path = put_(l, p);
        snprintf(p, sizeof p, "%s Sessions %u", B_B[brnd(24)], (unsigned)brnd(40)); t->album = put_(l, brnd(8) ? p : "");
        t->genre = put_(l, B_G[brnd(15)]); t->label = put_(l, B_L[brnd(9)]);
        const char *k = B_K[brnd(16)]; t->key = put_(l, k); t->keyn = (uint8_t)(xrr_keys_index(k) + 1);
        t->comment = more_(l, brnd(4) ? "" : "Vocal, long intro");
    }
    b_l = l;
    for (uint32_t i = 0; i < n; i++) l->by_title[i] = l->art_trk[i] = i;
    qsort(l->by_title, n, 4, b_title); qsort(l->art_trk, n, 4, b_artist);
    l->art = calloc(n, sizeof *l->art);
    for (uint32_t i = 0; i < n; i++) {
        const uint32_t a = l->t[l->art_trk[i]].artist;
        if (!i || strcmp(l->pool + a, l->pool + l->art[l->na - 1].name)) { l->art[l->na] = (struct grp){ l->na + 1, a, i, 0 }; l->na++; }
        l->art[l->na - 1].cnt++;
    }
    /* 26 folders with 200 playlists in them; ids 1 .. 226; number 3 is short */
    l->np = 226; l->pl = calloc(226, sizeof *l->pl); l->pl_trk = calloc(226 * 40, 4); uint32_t at = 0;
    for (uint32_t i = 0; i < 226; i++) {
        const int folder = i >= 200; const uint32_t c = folder ? 0 : i == 2 ? 11 : 5 + brnd(35);
        snprintf(p, sizeof p, folder ? "%s Nights" : "%s %s Set", B_A[folder ? i - 200 : brnd(30)], B_B[brnd(24)]);
        l->pl[i] = (struct pls){ .id = i + 1, .parent = folder || i < 6 ? 0 : 201 + i % 26, .folder = (uint8_t)folder, .name = put_(l, p), .first = at, .cnt = c, .order = i };
        for (uint32_t k = 0; k < c; k++) l->pl_trk[at++] = (brnd(n) + turn) % n;
    }
    b_l = was;
    brw_ranks(l); brw_counts(l);
    return l;
}
