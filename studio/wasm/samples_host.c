/* samples_host.c -- ExtendRR Studio: the sample pad's stick and its sound thread.
 * The keys, the voices, the sign, the lights and the page are ExtendRR' own
 * (source/src/mods/samples); this file stands in for smp_load.c with eight
 * made-up tones, and for the player's output, which takes the sound away in time.
 * Studio plays no audio. Copyright (C) 2026 Nic Pittman.
 * GPL-3.0-or-later.
 */
#include "player.h"
#include "../../source/src/mods/samples/smp_int.h"

struct smp_pad smp_pad[SMP_PADS];
char smp_left[SMP_MOST_LEFT][SMP_NAME];
int smp_n_left;
static int g_folder, g_case, g_runs;
enum { EIGHT, NO_STICK, NO_FOLDER, NO_FILE, SOME_BAD, ALL_BAD, FOUR };      /* studio_samples_stick */
static const struct { const char *name; int ms, period; } TONE[SMP_PADS] = {
    { "Air horn", 1400, 110 }, { "Siren", 2600, 64 }, { "Clap", 180, 21 }, { "Rewind", 900, 80 },
    { "Kick", 260, 700 }, { "Long riser with a long name", 7900, 47 }, { "Bell", 1900, 50 }, { "Drop", 3200, 400 },
};
void sim_catch_reset(void), sim_catch_block(double ago), sim_catch_after(void);      /* catch_host.c */
int smp_folder(void) { return g_folder; }
const char *smp_deck_loads(void) { return NULL; }

/* the player's output, as often as time passes. While the Groovebox plays, groove_host.c calls it for both */
static void *samples_sound(void *arg)
{
    static double was; double now = (double)xrr_now_ms(); void *hook;
    (void)arg;
    if (now - was > 1000) was = now;
    for (; was < now && xrr_master_runs(XRR_MASTER_SAMPLES) && !xrr_master_runs(XRR_MASTER_GROOVE) && sim_hook_at(A_TALKOVER_ATT, &hook); was += 64 / 44.1) {
        float b[2 * 64] = { 0 };                   /* the player's block */
        sim_catch_block(now - was);
        ((void (*)(void *, float *, int))hook)(NULL, b, 64);
        sim_catch_after();
    }
    if (was < now) was = now;
    sim_sleep(20000);
    return NULL;
}
enum { SIM_STEPS_samples_sound = 1 };

int smp_load_start(void)
{
    static const int IS[] = { [NO_STICK] = SMP_NO_STICK, [NO_FOLDER] = SMP_NO_FOLDER, [NO_FILE] = SMP_NO_FILE };
    static const char *const WHY[] = { "Cannot be played", "Not enough memory", "No sound in the file", "Cannot be read" };
    static int16_t *pcm[SMP_PADS]; pthread_t th; int good = 0;
    if (g_folder >= SMP_READING) return 0;
    if (!g_runs) { g_runs = 1; pthread_create(&th, NULL, samples_sound, NULL); }      /* CATCH needs no sounds */
    if (g_case >= NO_STICK && g_case <= NO_FILE) { g_folder = IS[g_case]; return 0; }
    for (int p = 0; p < (g_case == FOUR ? 4 : SMP_PADS); p++) {
        uint32_t frames = (uint32_t)TONE[p].ms * 441 / 10;
        const char *why = g_case == ALL_BAD ? WHY[0] : g_case == SOME_BAD && p >= 4 ? WHY[p - 4] : NULL;
        size_t n = strlen(TONE[p].name); if (n >= SMP_NAME) n = SMP_NAME - 1;
        memcpy(smp_pad[p].name, TONE[p].name, n); smp_pad[p].name[n] = 0;
        smp_pad[p].ms = (uint32_t)TONE[p].ms; smp_pad[p].why = why; smp_pad[p].st = why ? SMP_BAD : SMP_GOOD;
        if (why) continue;
        if (!pcm[p] && !(pcm[p] = malloc(2 * frames))) { smp_pad[p].st = SMP_BAD; smp_pad[p].why = WHY[1]; continue; }
        for (uint32_t i = 0; i < frames; i++) { int at = (int)(i % (uint32_t)TONE[p].period) * 4 - 2 * TONE[p].period; pcm[p][i] = (int16_t)((at < 0 ? -at : at) * 12000 / TONE[p].period - 12000); }
        smp_sound(p, pcm[p], frames, 1); good++;
    }
    if (g_case == SOME_BAD) { strcpy(smp_left[0], "Rain"); strcpy(smp_left[1], "Tape stop"); strcpy(smp_left[2], "Vinyl noise"); strcpy(smp_left[3], "Wow"); smp_n_left = 4; }
    g_folder = SMP_READ;
    xrr_log("SAMPLES %d of %d sounds are in (tones made up by Studio, no sound)", good, SMP_PADS);
    return 0;
}
/* For the tests, before the sample pad is switched on: what is on the stick, one of the cases above. */
EXPORT(studio_samples_stick) void studio_samples_stick(int what) { g_case = what; }
/* A bit for each pad that sounds, << 8 for one that waits for the beat; << 16 the decks whose pads are samples. */
EXPORT(studio_samples) int studio_samples(void) { return (int)smp_sounding() | xrr_samples_pads(0) << 16 | xrr_samples_pads(1) << 17; }
