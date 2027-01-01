/* automix_tell.h -- ExtendRR: AUTOMIX in words: what kind of change comes and why, for the window and the log, and three lines in the log for
 * every change of song, however it came about. Part of automix.c, which includes it: its thread only.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 *   AUTOMIX_PLAN  when it begins: what, why, how long, the tempos, the keys, which parts meet, and when each band changes places
 *   AUTOMIX mix:  when the new song is heard: the tempos as they are then, how far apart the beats, how long it waited for them, and SYNC
 *   AUTOMIX_DONE  when it is over: how long it took, how far the beats were apart, how long both basses were open, how the levels were,
 *                 the tempo it goes on with, and whether the hand took it over or it was given up
 * "by hand": the DJ changed over without us; both lines come afterwards then.
 * Numbers of songs, never their names. */
static const char *const KINDS[] = { "none", "blend", "cut", "end", "echo", "fade" };        /* MX_ */
static const char *const REASON[] = { "", "tempo", "no grid", "late", "short song", "range", "sync", "no lock" };        /* MXW_ */
static const char *const BRIEFLY[] = { "", "keys clash", "no intro", "short intro", "no outro", "kind of music", "little time", "tempo" };        /* MXB_ */
static const char *part_name(int k) { static const char *const T[] = { "?", "INTRO", "UP", "DOWN", "VERSE", "BRIDGE", "CHORUS", "OUTRO" }; return k > 0 && k < 8 ? T[k] : "?"; }
static int part_at(const struct mx_song *s, int64_t beat)
{
    int k = 0;
    for (int i = 0; s && s->known && i < s->lines && (int64_t)s->line[i] <= beat; i++) k = s->kind[i];
    return k;
}
/* what comes, in few plain words: "Mix 16 bars", "Short mix: keys clash", "Echo out: 93 to 123 BPM" */
static void kind_text(char *o, size_t n, const struct mx_plan *p, uint32_t from, uint32_t to)
{
    static const char *const SHORT[] = { "", "keys clash", "no intro", "short intro", "no outro", "fits the music", "little time", "tempos differ" };
    static const char *const WHY[] = { "", "", "no beat grid", "little time", "short song", "tempo is fixed", "SYNC is on", "no beat lock" };
    if (p->kind == MX_BLEND && p->bars <= 8 && p->brief) snprintf(o, n, "Short mix: %s", SHORT[p->brief]);
    else if (p->kind == MX_BLEND) snprintf(o, n, "Mix %d bars", p->bars);
    else if (p->kind == MX_CHANGE) snprintf(o, n, "Cut on the one");
    else if ((p->kind == MX_ECHO || p->kind == MX_FADE) && p->why == MXW_TEMPO) snprintf(o, n, "%s out: %u to %u BPM", p->kind == MX_ECHO ? "Echo" : "Fade", (unsigned)(from + 50) / 100, (unsigned)(to + 50) / 100);
    else if (p->kind == MX_ECHO || p->kind == MX_FADE) snprintf(o, n, "%s out%s%s", p->kind == MX_ECHO ? "Echo" : "Fade", p->why ? ": " : "", WHY[p->why]);
    else snprintf(o, n, "Next song at the end");
}

static struct { int on, kind, from; long at, both, seen; double off; int offs, worst, hand; float low; } g_tell;       /* the change that is on its way; low: the least of both songs' levels together, as power; seen: the last look */
static uint32_t g_told, g_tell_id;               /* the song that plays, as the last line had it, and as it is */
static void tell_plan(int kind)                  /* it begins */
{
    const struct mx_run *m = &g_m; const struct mx_plan *p = &m->plan; int c = m->cur, f = !c, bars = p->kind == kind ? p->bars : 0, blend = kind == MX_BLEND;
    const struct mx_deck *a = &g_l.d[c], *b = &g_l.d[f]; const char *key = !g_now.keyn || !g_next.keyn ? "unknown" : mx_clash(g_now.keyn, g_next.keyn) ? "clash" : g_now.keyn == g_next.keyn ? "same" : "next to it";
    char band[64] = "";
    if (blend) {
        int64_t start, end;
        mx_bass_window(p, &start, &end);
        snprintf(band, sizeof band, ", bass beats %d to %d, first FULL %u",
                 (int)((start - p->from) >> 16), (int)((end - p->from) >> 16), (unsigned)p->first_full);
    }
    xrr_log("AUTOMIX_PLAN %s%s%s, deck %d to %d, %d bars, %u.%02u (own %u.%02u) to own %u.%02u BPM, %+d ppm, keys %s, %s into %s%s, id %u to %u", m->change == MXC_START && kind == MX_END ? "just start" : KINDS[kind],
        blend ? p->brief ? ": " : "" : p->why ? ": " : "", blend ? BRIEFLY[p->brief] : REASON[p->why], c + 1, f + 1, bars, (unsigned)a->bpm_x100 / 100, (unsigned)a->bpm_x100 % 100, (unsigned)a->own_x100 / 100, (unsigned)a->own_x100 % 100,
        (unsigned)(g_l.song[f] ? g_l.song[f]->bpm_x100 : b->own_x100) / 100, (unsigned)(g_l.song[f] ? g_l.song[f]->bpm_x100 : b->own_x100) % 100, blend ? (int)p->ppm : 0, key,
        part_name(part_at(g_l.song[c], kind == MX_END ? 65535 : p->from >> 16)), part_name(part_at(g_l.song[f], p->line)), band, (unsigned)g_d[c].id, (unsigned)g_d[f].id);
    memset(&g_tell, 0, sizeof g_tell); g_tell.on = 1; g_tell.kind = kind; g_tell.from = c; g_tell.at = g_tell.seen = xrr_now_ms(); g_tell.low = 9;
}
static void tell_heard(void)
{
    const struct mx_run *m = &g_m; int c = m->cur, f = !c, kind = m->plan.kind; const struct mx_deck *a = &g_l.d[c], *b = &g_l.d[f];
    xrr_log("AUTOMIX mix: deck %d to %d, %d bars, %+d ppm, half %d, %s, heard at %u.%02u and %u.%02u BPM, beats %d us apart, waited %d bars, SYNC %s and %s", c + 1, f + 1, m->plan.bars, (int)m->plan.ppm, m->plan.half, KINDS[kind],
        (unsigned)a->bpm_x100 / 100, (unsigned)a->bpm_x100 % 100, (unsigned)b->bpm_x100 / 100, (unsigned)b->bpm_x100 % 100, kind == MX_BLEND ? (int)m->lock.off : 0, m->waited,
        a->sync ? a->led ? "on" : "alone" : g_took & (1 << c) ? "taken off" : "off", b->sync ? b->led ? "on" : "alone" : g_took & (1 << f) ? "taken off" : "off");
}
static void tell_done(const char *how, const char *what)
{
    const struct mx_run *m = &g_m; int d = m->cur, mean = g_tell.offs ? (int)(g_tell.off / g_tell.offs) : 0; const struct mx_deck *k = &g_l.d[d]; long ms = xrr_now_ms() - g_tell.at; double db = 0; float x = g_tell.low;
    char beats[64] = "", hand[40] = "", echo[24] = "", level[32] = ""; int both = (int)((double)g_tell.both * k->bpm_x100 / 600000);          /* tenths of a beat */
    if (!g_tell.on) return;
    g_tell.on = 0; if (d != g_tell.from) g_told = g_d[d].id;
    if (g_tell.offs) snprintf(beats, sizeof beats, ", beats %d.%d ms apart, %d.%d at most", mean / 1000, mean / 100 % 10, g_tell.worst / 1000, g_tell.worst / 100 % 10);
    if (g_tell.hand) snprintf(hand, sizeof hand, ", by hand:%s%s%s%s", g_tell.hand & 3 ? " fader" : "", g_tell.hand & 12 ? " LOW" : "", g_tell.hand & 48 ? " beats" : "", g_tell.hand & 192 ? " HI or MID" : "");
    if (x < 9) { for (; x < .794f && db > -40; x *= 1.2589f) db--; }              /* 10 log10, to the next whole one */
    if (x < 9) snprintf(level, sizeof level, ", levels %d dB at least", (int)db);
    if (m->tail > g_l.now) snprintf(echo, sizeof echo, ", echo %d.%d s", (int)((m->tail - g_l.now) / 1000000), (int)((m->tail - g_l.now) / 100000 % 10));
    xrr_log("AUTOMIX_DONE %s, %s%s%s, %d.%d s%s, both basses %d.%d beats%s%s, goes on at %u.%02u BPM (own %u.%02u)%s", KINDS[g_tell.kind], how, *what ? ": " : "", what, (int)(ms / 1000), (int)(ms / 100 % 10), beats, both / 10, both % 10, level, echo,
        (unsigned)k->bpm_x100 / 100, (unsigned)k->bpm_x100 % 100, (unsigned)k->own_x100 / 100, (unsigned)k->own_x100 % 100, hand);
}
static void tell_say(const char *what) { if (g_tell.on && (!strcmp(what, "did not start") || !strcmp(what, "stopped in the mix") || !strcmp(what, "the old song jumped") || !strcmp(what, "no start") || strstr(what, "nobody would"))) tell_done("given up", what); }
static void tell(int was)                        /* after every step: was, the state before it */
{
    const struct mx_run *m = &g_m; long now = xrr_now_ms(), by = now - g_tell.seen; uint32_t id = g_d[m->cur].id;
    if (m->st == MXS_OFF) g_tell_id = 0;
    else if ((m->st == MXS_PICK || m->st == MXS_READY) && id && id != g_tell_id && !g_tell.on) {          /* another song, and it was not Automix who changed: the DJ's own change */
        if (g_tell_id && id != g_told) { xrr_log("AUTOMIX_PLAN by hand, deck %d to %d, 0 bars, id %u to %u", 2 - m->cur, m->cur + 1, (unsigned)g_tell_id, (unsigned)id); xrr_log("AUTOMIX_DONE by hand, done, 0.0 s, goes on at %u.%02u BPM (own %u.%02u)", (unsigned)g_l.d[m->cur].bpm_x100 / 100, (unsigned)g_l.d[m->cur].bpm_x100 % 100, (unsigned)g_l.d[m->cur].own_x100 / 100, (unsigned)g_l.d[m->cur].own_x100 % 100); }
        g_tell_id = id;
    }
    if (!g_tell.on && was < MXS_START && (m->st == MXS_START || m->st == MXS_MIX)) tell_plan(m->plan.kind);
    if (!g_tell.on) return;
    g_tell.seen = now;
    if (m->st >= MXS_START && m->st <= MXS_MIX) g_tell.kind = m->plan.kind;       /* the old song was over sooner; or the beats did not come together, and it is a fade */
    if (m->st >= MXS_START && m->st <= MXS_OUT) {
        float v[2] = { 1, 1 }, b[2] = { 1, 1 }, sum = 0; g_tell.hand |= m->mine;
        for (int d = 0; d < 2; d++) { xrr_fade_heard(d, &v[d], &b[d]); if (g_l.d[d].plays) sum += v[d] * v[d]; }
        if (m->st == MXS_MIX && sum < g_tell.low) g_tell.low = sum;
        if (g_l.d[0].plays && g_l.d[1].plays && v[0] > .3f && v[1] > .3f && b[0] > .5f && b[1] > .5f) g_tell.both += by > 200 ? 200 : by;
        if (m->st == MXS_MIX && m->plan.kind == MX_BLEND && m->locked && (m->swapped || v[!m->cur] > .35f)) { g_tell.off += m->lock.off < 0 ? -m->lock.off : m->lock.off; g_tell.offs++; g_tell.worst = (int)m->lock.worst; }
        return;
    }
    if (m->st == MXS_YOURS || m->st == MXS_LEAVE) tell_done(m->st == MXS_LEAVE ? "switched off" : "the hand took over", m->st == MXS_LEAVE ? "" : TOUCHED[m->touch]);
    else if (m->st == MXS_OFF) tell_done("switched off", "");
    else tell_done(m->cur != g_tell.from ? "done" : "given up", "");
}
