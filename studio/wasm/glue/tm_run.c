/* Track Memory in Studio: there is no stick, so the "file" is kept in memory until the browser page is closed. Everything above it is the
 * mod's own. (Included at the end of tm_run.c.) */
static struct tm_set st_file;
int (savelog_stick)(char *where, size_t n) { snprintf(where, n, "Studio"); return 0; }
static int st_copy(struct tm_set *to, const struct tm_set *from, int changed) { int rc = 0; for (int i = 0; i < from->n && !rc; i++) if (!changed || from->r[i].changed) { struct tm_rec r = from->r[i]; r.changed = 0; rc = tm_set_put(to, &r); } return rc; }
int (tm_load)(int dir, struct tm_set *s) { (void)dir; memset(s, 0, sizeof *s); int rc = st_copy(s, &st_file, 0); return rc ? rc : s->n ? TM_OK : TM_NO_FILE; }
int (tm_save)(int dir, const struct tm_set *changes, struct tm_set *all) { (void)dir; memset(all, 0, sizeof *all); int rc = st_copy(&st_file, changes, 1); return rc ? rc : st_copy(all, &st_file, 0); }
