/* The Performance page in Studio (in place of mon_read.c): there is no player to measure, so every number is made up, and the log says so.
 * CDJ View and VJ View cost something, the rest stays. The names stand in brackets: generate.mjs then makes no second stand-in of them. */
long (mon_us)(void) { return 0; }
int  (mon_heat)(void) { return 43; }              /* what the sensor said on a player that played two songs */
void (mon_read_end)(void) { }
int xrr_keep_percent(int deck) __attribute__((weak));
const char *xrr_keep_bare(int deck) __attribute__((weak));
void (mon_read)(struct mon_raw *o, int fine)
{
    static struct mon_raw r; static long said; char v[16] = ""; long now = xrr_now_ms(); unsigned ms = r.ms && now > r.ms && now - r.ms < 5000 ? (unsigned)(now - r.ms) : 1000, k = (unsigned)(now / 1000 % 5);
    int view = xrr_cfg("view", v, sizeof v) && !strncmp(v, "cdj", 3) ? 12 : !strncmp(v, "vj", 2) ? 21 : 0;
    if (!said) { said = 1; xrr_log("MONITOR in Studio every number is made up"); }
    r.ms = now; r.left_mb = 58; r.all_mb = 496; r.own_kb = 7300; r.reads = 7; r.cost_us = 900; r.counted = 1; r.fine = fine; r.heat = mon_heat();
    /* hundredths of a second, in tenths of them, so that nothing is lost between two readings */
    static unsigned long t[7]; const unsigned part[7] = { 100, 48 + k + (unsigned)view, 31 + k / 2, 22, (unsigned)view, 2, 1 };
    for (int i = 0; i < 7; i++) t[i] += part[i] * ms;
    for (int c = 0; c < 2; c++) { r.all[c] = t[0] / 1000 + 1; r.busy[c] = t[1 + c] / 1000; }
    r.sound = 1; r.sound_t = t[3] / 1000; r.fx_us[MS_COLOR] = (uint32_t)(t[5] * 10);
    r.n = 3; r.th[0] = (struct mon_thread){ 1, t[4] / 1000, 0, 0, "xrr-cdjview" }; r.th[1] = (struct mon_thread){ 2, t[5] / 1000, 1, 0, "xrr-brw" }; r.th[2] = (struct mon_thread){ 3, t[6] / 1000, 0, 0, "xrr-menu" };
    for (int d = 0; d < 2; d++) r.rescue[d] = xrr_keep_percent ? xrr_keep_percent(d) : 0;      /* this one is what the simulated decks have */
    for (int d = 0; d < 2; d++) r.bare[d] = xrr_keep_bare && xrr_keep_bare(d);
    *o = r;
}
