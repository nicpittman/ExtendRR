/* The DJ's own profiles (setups_file.c writes them to a stick; Studio has none to write to): kept until the simulator starts again.
 * What each job answers is as on the player. */
static struct su_files g_kept; static int g_kept_st = SUF_NEVER, g_kept_did, g_kept_new; static const char *g_kept_why = "";
static int kept_done(int did, const char *why) { g_kept_did = did; g_kept_why = why; g_kept_st = SUF_HERE; g_kept_new = 1; return 0; }
static int kept_find(const char *file) { for (int i = 0; i < g_kept.n; i++) if (!strcasecmp(g_kept.f[i].file, file)) return i; return -1; }
static void kept_out(int i)
{
    for (g_kept.n--; i < g_kept.n; i++) { g_kept.f[i] = g_kept.f[i + 1]; memcpy(g_kept.text[i], g_kept.text[i + 1], SU_TEXT); }
}
static void kept_in(const char *file, const char *t, size_t n)      /* in the order of the names */
{
    int at = 0;
    while (at < g_kept.n && strcasecmp(g_kept.f[at].file, file) < 0) at++;
    for (int i = g_kept.n++; i > at; i--) { g_kept.f[i] = g_kept.f[i - 1]; memcpy(g_kept.text[i], g_kept.text[i - 1], SU_TEXT); }
    snprintf(g_kept.f[at].file, SU_FILE, "%s", file); g_kept.f[at].len = n; memcpy(g_kept.text[at], t, n);
}
int su_file_ask(void) { return kept_done(0, ""); }
int su_file_save(const char *file, int over, const char *t, size_t n)
{
    int at = kept_find(file);
    if (!n || n > SU_TEXT) return -1;
    if (at >= 0 && !over) return kept_done(-1, "another profile has that name");
    if (at < 0 && g_kept.n == SU_OWN_MOST) return kept_done(-1, "Studio has no room for more");
    if (at >= 0) kept_out(at);
    kept_in(file, t, n);
    xrr_log("PROFILE saved%s (Studio keeps it, there is no stick)", over ? " over the old one" : "");
    return kept_done(1, "");
}
int su_file_rename(const char *from, const char *to)
{
    static char t[SU_TEXT]; int at = kept_find(from); size_t n;
    if (at < 0) return kept_done(-1, "the profile is no longer on the stick");
    if (kept_find(to) >= 0) return kept_done(-1, "another profile has that name");
    n = g_kept.f[at].len; memcpy(t, g_kept.text[at], n);
    kept_out(at); kept_in(to, t, n);
    xrr_log("PROFILE renamed");
    return kept_done(1, "");
}
int su_file_delete(const char *file)
{
    int at = kept_find(file);
    if (at < 0) return kept_done(-1, "the profile is no longer on the stick");
    kept_out(at);
    xrr_log("PROFILE deleted");
    return kept_done(1, "");
}
int su_file_state(void) { return g_kept_st; }
int su_file_did(void) { return g_kept_did; }
const char *su_file_why(void) { return g_kept_why; }
struct su_files *su_file_take(void)
{
    struct su_files *f = g_kept_new ? malloc(sizeof *f) : 0;
    g_kept_new = 0;
    if (f) memcpy(f, &g_kept, sizeof *f);
    return f;
}
