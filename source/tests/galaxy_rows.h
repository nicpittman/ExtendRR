/* galaxy_rows.h -- ExtendRR: part of host_galaxy_test.c: the song map as rows (src/mods/galaxy/gal_board.c, gal_page.c). No name over another,
 * each near its tempo, the best next songs always there, the knob goes as one reads, and PUSH reaches every song.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 */
static gal_board BD; static const int WAYS[] = { GAL_FOLDERS, GAL_HARMONIC, GAL_SETS, GAL_GENRE, GAL_SOUND };
struct rows_seen { long off; uint32_t offs; uint32_t over, out, far_, lost, twice, wrong, order, back, unnamed, maps; int most, least, side; };

static void one_board(gal *g, struct rows_seen *s)
{
    uint32_t in[GB_ROWS] = { 0 }; int rows = 0; s->maps++;
    for (uint32_t i = 0; i < g->n; i++) { const gal_song *q = &g->song[i]; if (q->y < 0 || q->y >= BD.lanes || q->x < 0 || q->x >= GB_W) { s->out++; return; } in[q->y]++; }
    for (int k = 0; k < BD.lanes; k++) { s->wrong += in[k] != BD.lane[k].n || !in[k] || BD.lane[k].row != rows; rows += BD.lane[k].rows; }
    s->wrong += rows != BD.rows || rows > GB_ROWS + 2 || gb_y(&BD, rows - 1) + BD.row_h > GB_H || BD.row_h < 17;
    for (int k = 0; k < BD.names; k++) {
        const gb_name *n = &BD.name[k]; const gal_song *q = &g->song[n->i]; const gb_lane *l = &BD.lane[n->lane];
        s->out += n->x < 0 || n->x + n->w > GB_W; s->wrong += n->lane != q->y || n->row < l->row || n->row >= l->row + l->rows;
        if (!BD.steps && (n->next || (int)n->i == g->me)) { const int o = n->x + n->w >= GB_W ? 0 : abs(n->x - q->x); if (o > s->side) s->side = o; s->off += o; s->offs++; }
        if (!BD.steps && !n->next && (int)n->i != g->me && n->x + n->w < GB_W) s->far_ += abs(n->x - q->x) > 104;       /* at the right edge a name ends where the map does */
        for (int j = 0; j < k; j++) { s->over += BD.name[j].row == n->row && n->x < BD.name[j].x + BD.name[j].w && BD.name[j].x < n->x + n->w; s->twice += BD.name[j].i == n->i; }
        if (k) s->order += n->row < BD.name[k - 1].row || (n->row == BD.name[k - 1].row && n->x < BD.name[k - 1].x) || (BD.steps && g->song[BD.name[k - 1].i].bpm > q->bpm);
    }
    if (g->me >= 0) s->lost += gb_name_of(&BD, g->me) < 0;
    for (uint32_t k = 0; g->has && k < GB_NEXT && k < g->orders; k++) if (g->song[g->order[k]].cost < GAL_OUT) { const int at = gb_name_of(&BD, (int)g->order[k]); s->lost += at < 0 || BD.name[at].next != k + 1; }
    s->unnamed += BD.steps && g->n <= GB_FULL && ((uint32_t)BD.names != g->n || !BD.all);
    if (BD.names > s->most) s->most = BD.names; if (g->n >= 600 && !BD.steps && BD.names < s->least) s->least = BD.names;
    /* the knob: from the first name to the last one, each once but what plays, and the same way back */
    int first = 0; while (first < BD.names && (int)BD.name[first].i == g->me) first++;
    if (first < BD.names) {
        int at = (int)BD.name[first].i, n = 1; for (int to; (to = gb_step(&BD, g, at, 1)) != at && n < 500; at = to) { s->back += gb_step(&BD, g, to, -1) != at; n++; }
        s->back += n != BD.names - (g->me >= 0) || gb_step(&BD, g, at, -500) != (int)BD.name[first].i;
    }
    for (uint32_t i = 0; i < g->n; i += g->n / 40 + 1) if ((int)i != g->me && gb_name_of(&BD, (int)i) < 0 && BD.names > 2) {        /* one without a name: the knob goes on from its row */
        const int a = gb_step(&BD, g, (int)i, 1), z = gb_step(&BD, g, (int)i, -1), x = gb_x(&BD, g, (int)i), d = gb_row(&BD, g, (int)i, 1, x), u = gb_row(&BD, g, (int)i, -1, x);
        s->back += (a != (int)i && gb_name_of(&BD, a) < 0) || (z != (int)i && gb_name_of(&BD, z) < 0) || (a == z && a != (int)i) || (d != (int)i && g->song[d].y < g->song[i].y) || (u != (int)i && g->song[u].y > g->song[i].y);
    }
}
/* PUSH on every row, as deep as it goes: how many songs have had their name in the end, and how many times PUSH */
static uint32_t closer_by(const gal *g, int by, int depth, int *most)
{
    if (depth > *most) *most = depth;
    if (BD.all) return (uint32_t)BD.names;
    uint32_t sum = 0; const int lanes = BD.lanes; if (depth > 8) return 0;
    for (int k = 0; k < lanes; k++) {
        uint32_t n = 0; gal h; for (uint32_t i = 0; i < g->n; i++) n += g->song[i].y == k;
        if (n == g->n || !gal_begin(&h, n, 0, 0, 0, n * 60 + 600)) return 0;
        for (uint32_t i = 0; i < g->n; i++) if (g->song[i].y == k) { const gal_song *q = &g->song[i]; gal_add(&h, q->id, "/x", gal_text(g, q->title), "", q->genre ? g->lib.genre[q->genre - 1] : "", q->bpm, q->key, 0); }
        gal_end(&h); gal_map(&h, by, GAL_ROWS); gal_centre(&h, 0, 0, 0, "", NULL); gb_make(&BD, &h, 0);
        sum += closer_by(&h, by, depth + 1, most); gal_free(&h);
    }
    return sum;
}
static void rows(void)
{
    static const uint32_t N[] = { 1, 2, 5, 13, 14, 52, 53, 200, 600, 900, 5000 }; struct rows_seen s = { .least = 999 }; uint32_t deep = 0; int most = 0, same = 0; char say[160] = "";
    for (unsigned k = 0; k < sizeof N / sizeof *N; k++) for (int w = 0; w < 5; w++) {
        gal g; if (!made_up(&g, N[k], 1, 7 + k)) { s.wrong++; continue; }
        gal_map(&g, WAYS[w], GAL_ROWS); s.wrong += g.isles > GB_ROWS || g.isles < 1;
        for (int j = 0; j < 4; j++) {
            const uint32_t me = mu(N[k]); if (j == 3) gal_centre(&g, 0, 0, 0, "", NULL); else if (j == 2) { const mix_ask a = { 14, 9900, 600, 0, 0 }; gal_centre(&g, 0, 0, 0, "", &a); } else play(&g, me);
            gb_make(&BD, &g, 0); one_board(&g, &s); gb_make(&BD, &g, 1); one_board(&g, &s);
        }
        gb_make(&BD, &g, 0); const uint32_t got = closer_by(&g, WAYS[w], 0, &most); deep += got != g.n;
        gal_free(&g);
    }
    CHECK(!s.over && !s.out && !s.twice, "R1 %u pages of rows, 1 to 5,000 songs: no name over another (%u), none outside (%u), none twice (%u); up to %d names, never fewer than %d of 600 songs or more", s.maps, s.over, s.out, s.twice, s.most, s.least);
    CHECK(!s.lost, "R2 what plays and its five best next songs always have their name (%u not)", s.lost);
    CHECK(!s.far_ && !s.wrong, "R3 each name in its own row and near its tempo (%u not), the rows hold all songs and fit on the page (%u wrong)", s.far_, s.wrong);
    CHECK(s.side <= 184, "R3 the best ones too, and never a whole name beside it: %ld pixels on average, %d at most", s.off / (long)(s.offs ? s.offs : 1), s.side);
    CHECK(!s.order && !s.back, "R4 the knob goes as one reads, over every name once and back the same way (%u, %u)", s.order, s.back);
    CHECK(!s.unnamed && !deep, "R5 a group of 52 songs or fewer: each has its name (%u not); PUSH on the rows leads to every song of 5,000 (%u not), %d times at most", s.unnamed, deep, most);
    gal g; made_up(&g, 900, 1, 7); uint32_t best[5][GB_NEXT] = { { 0 } };
    for (int w = 0; w < 4; w++) { gal_map(&g, WAYS[w], GAL_ROWS); play(&g, 40); for (int k = 0; k < GB_NEXT; k++) { best[w][k] = g.order[k]; same += best[w][k] != best[0][k]; } }
    CHECK(!same, "R6 folder, key, playlist, genre: the best next songs are the same five (%d others)", same);
    gal_map(&g, GAL_HARMONIC, GAL_ROWS); int up = 1; for (int k = 1; k < g.isles; k++) up &= g.isle[k].gap > g.isle[k - 1].gap; for (int k = 0; k < g.isles; k++) snprintf(say + strlen(say), sizeof say - strlen(say), " %s", g.isle[k].name);
    CHECK(up && g.isles == 13, "R7 KEY: from 1 to 12, then those without:%s", say);
    int slow = 1; for (int w = 0; w < 5; w++) if (WAYS[w] != GAL_HARMONIC) {
        gal_map(&g, WAYS[w], GAL_ROWS); uint32_t was = 0; int named = 1;
        for (int k = 0; k < g.isles; k++) {      /* the middle one of its tempos, counted out */
            uint32_t mid = 0; const int last = g.isle[k].kind == GI_UNKNOWN || !strncmp(g.isle[k].name, "OTHER", 5); if (last) { named = 0; continue; }
            for (uint32_t i = 0; i < g.n && !mid; i++) if (g.song[i].isle == k && g.song[i].bpm) { uint32_t less = 0, same_ = 0, all = 0; for (uint32_t j = 0; j < g.n; j++) if (g.song[j].isle == k && g.song[j].bpm) { all++; less += g.song[j].bpm < g.song[i].bpm; same_ += g.song[j].bpm == g.song[i].bpm; } if (less <= all / 2 && less + same_ > all / 2) mid = g.song[i].bpm; }
            slow &= named && mid >= was; was = mid;
        }
    }
    CHECK(slow, "R8 folders, playlists, genres and SOUND: the slow rows at the top, the fast ones below, the others and the unknown ones last");
    double t = ms(); gal h; made_up(&h, 9000, 1, 7); gal_map(&h, GAL_FOLDERS, GAL_ROWS); play(&h, 40); t = ms(); gb_make(&BD, &h, 0); t = ms() - t;
    CHECK(sizeof BD < sizeof(gal_space), "R9 9,000 songs: rows in %.1f ms on this computer; they take %u KB, less than space did (%u KB)", t, (unsigned)(sizeof BD >> 10), (unsigned)(sizeof(gal_space) >> 10));
    gal_free(&g); gal_free(&h);
}
