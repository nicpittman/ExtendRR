/* keeper and reader, one look for each wake-up: generate.mjs starts these two in their place. */
void sim_decoded(int deck, int frames);          /* player.c */
void sim_keep_length(int deck, int frames);     /* keep_host.c */
enum { SIM_AHEAD = 770000 };                     /* as keep_host.c */
static void *studio_keeper(void *none)
{
    static long looked; (void)none;
    sim_decoded(0, SIM_AHEAD); sim_decoded(1, SIM_AHEAD);      /* the place each deck is at, that it plays, and how far its song is decoded */
    for (int d = 0; d < 2; d++) { struct rrp_transport t; uint32_t seen; int st = xrr_keep_state(d); sim_keep_length(d, (st == KEEP_ALL || st == KEEP_ALONE) && !rrp_deck_transport(d, &t, &seen) ? (int)((int64_t)t.total_ms * 441 / 10) : 0); }
    keeper_turn(&looked);
    sim_sleep(60000);
    return NULL;
}
static void *studio_reader(void *none)
{
    (void)none;
    reader_turn();                               /* it reads one piece of 64 KB at most */
    sim_sleep(20000);
    return NULL;
}
/* For Studio's tests: 0 nothing, 1 being copied, 2 whole, 3 its stick is gone */
EXPORT(studio_keep) int studio_keep(int deck) { return xrr_keep_state(deck); }
