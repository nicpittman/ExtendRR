/* Set Preflight in Studio: there are no song files behind the sample library, so what it finds is made up, about the songs that are
 * there: a word for each kind of result. A playlist is READY, the whole stick has WARNINGS.
 * The names stand in brackets: generate.mjs then makes no second stand-in of them. (Included at the end of pre_page.c.) */
#define EACH_MS 60
static struct { struct pre_state s; long from; struct pre_hit hit[3]; } ST;
static void st_hit(int rule, const struct lib *l, uint32_t nr, const char *why)
{
    if (nr >= l->n) return;
    const struct trk *t = &l->t[l->by_title[nr]]; struct pre_hit *h = &ST.hit[ST.s.hits++];
    memset(h, 0, sizeof *h); h->rule = (uint8_t)rule; h->nr = nr + 1; h->id = t->id; ST.s.by[rule]++;
    snprintf(h->title, sizeof h->title, "%s", l->pool + t->title); snprintf(h->artist, sizeof h->artist, "%s", l->pool + t->artist);
    snprintf(h->why, sizeof h->why, "%s", why); snprintf(h->file, sizeof h->file, "/Contents/made up by Studio");
}
int (pre_start)(int kind, uint32_t list, const char *name)
{
    memset(&ST, 0, sizeof ST);
    pthread_mutex_lock(&g_lib_mx);
    const struct lib *l = brw_lib_of(kind); uint32_t n = 0;
    if (l && list == PRE_STICK) { n = l->n; st_hit(PR_CUT, l, 1, "The file ends at about 2:10 of 5:04"); st_hit(PR_NO_GRID, l, 2, ""); st_hit(PR_NO_KEY, l, 0, ""); ST.s.dead = 1; }
    else for (uint32_t i = 0; l && i < l->np; i++) if (l->pl[i].id == list && !l->pl[i].folder) n = l->pl[i].cnt;
    pthread_mutex_unlock(&g_lib_mx);
    if (!n) return -1;
    ST.s.n = n; ST.s.kind = kind; ST.s.st = PS_RUNS; ST.from = xrr_now_ms(); ST.s.word = pre_verdict(ST.s.by);
    snprintf(ST.s.name, sizeof ST.s.name, "%s", name);
    return 0;
}
void (pre_stop)(void) { memset(&ST, 0, sizeof ST); }
void (pre_halt)(void) { if (ST.s.st == PS_RUNS) memset(&ST, 0, sizeof ST); }
int (pre_look)(struct pre_state *o)
{
    if (ST.s.st == PS_RUNS) {
        long ms = xrr_now_ms() - ST.from; uint32_t k = (uint32_t)(ms / EACH_MS);
        if (k != ST.s.looked) ST.s.news++;
        ST.s.ms = ms; ST.s.looked = k < ST.s.n ? k : ST.s.n; ST.s.mb10 = 214; ST.s.worst_ms = 9;
        if (k >= ST.s.n) ST.s.st = PS_DONE;
    }
    *o = ST.s;
    if (ST.s.st == PS_RUNS) { o->hits = 0; memset(o->by, 0, sizeof o->by); }
    return ST.s.st != PS_NONE;
}
int (pre_hit)(int i, struct pre_hit *o) { if (ST.s.st != PS_DONE || i < 0 || i >= ST.s.hits) return 0; *o = ST.hit[i]; return 1; }
