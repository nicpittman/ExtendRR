/* player.c -- ExtendRR Studio: the simulated XDJ-RR player ExtendRR' modules run on.
 *
 * rbp's fixed addresses (source/src/abi/rr108.h) are ordinary WebAssembly
 * memory below the program's own data (build-menu.sh links that above 32 MB).
 * sim_player_reset() writes the stock words and objects the modules check
 * before they change anything; sim_find() maps a player address to the C
 * function that stands in for it. The addresses and layouts all come from
 * rr108.h. No player code is here: what a stand-in does follows the manual,
 * the modules' own notes on rbp, or is a labelled estimate.
 *
 * Deck transport (position, loops, cues) is JavaScript (sim/deck.js), which
 * pushes each deck's state here and takes jumps back through imports.
 *
 * Copyright (C) 2026 Nic Pittman.
 * GPL-3.0-or-later.
 */
#include "player.h"
#include "../../source/src/platform/awake.h"
#include "../../source/src/platform/decks.h"
#include "../../source/src/platform/input.h"
#include "../../source/src/platform/media.h"
#include "../../source/src/mods/mixer/eq600.h"

/* JavaScript's deck model (sim/engine.js). */
IMPORT(beat_jump) int js_beat_jump(int deck, int beats);
IMPORT(beat_loop) void js_beat_loop(int deck, double beats);       /* 0 = out of the loop */
IMPORT(set_position) void js_set_position(int deck, double ms);
IMPORT(deck_play) void js_deck_play(int deck);
IMPORT(deck_pause) void js_deck_pause(int deck);
IMPORT(set_slider) void js_set_slider(int deck, double value);
IMPORT(get_slider) double js_get_slider(int deck);
IMPORT(set_master_tempo) void js_set_master_tempo(int deck, int on);
IMPORT(set_sync) void js_set_sync(int deck, int on);
static void stock_keys(void);
IMPORT(brw_loaded) void js_brw_loaded(int deck, int track_id, int kind);

sim_deck sim_decks[2];
int sim_master;
#define SAMPLES(ms) ((long)((double)(ms) * 44.1))

/* ----------------------------- player objects ------------------------------ */
#define AT(object, offset) ((object)[(offset) / 4])
#define ADDR(object) ((uint32_t)(uintptr_t)(object))
uint32_t sim_dj[8], sim_mi[80], sim_mx[128], sim_mic[16];
static uint32_t g_mm[4], g_manager[96], g_watcher[16], g_stat[2][160], g_stat_master[16];
static uint32_t g_ui_player[2][96], g_innards[2][40], g_players[2];
static uint32_t g_engine[8], g_eng_player[2][1024], g_eng_list[2], g_cell[2][4], g_pm[4], g_pm_vt[4];
static uint32_t g_grid[2][6], g_beats[2][2 * 4096];         /* common::BeatPosition and its beats (rr108.h BP_OFFSET, BP_BEATS) */
static uint8_t g_ls_records[LEDSTAT_MAX_RECS * 44];
static uint16_t g_ls_index[64 * 4];
static uint32_t g_ls[5];

#define CHECKED(address, w0, w1) do { POKE((address), (w0)); POKE((address) + 4, (w1)); } while (0)
#define GUARD(address, w2, w3) CHECKED((address) + 8, w2, w3)

#ifdef TR_STEP_TBL
static void stock_tempo(void);
#endif
#ifdef UI_NO_BPM
static void stock_numbers(void);
#endif
/* Stock tables of the channel EQ and isolator: synthetic, with the shapes the
 * mixer module checks for (as source/tests/harness_mixer.c makes them). */
static void stock_eq(void)
{
    static const uint32_t TAB[3] = { EQ_TAB_HI, EQ_TAB_MID, EQ_TAB_LOW };
    for (int b = 0; b < 3; b++)
        for (int r = 0; r < EQ_ROWS; r++)
            eq600_row(b, r < 128 ? -26.0 * (128 - r) / 128.0 : 6.0 * (r - 128) / 127.0, (float *)(uintptr_t)TAB[b] + 5 * r);
    POKE(EQ_LD_MID1, EQ_LD_MID1_W); POKE(EQ_ADD_LOW1, EQ_ADD_LOW_W); POKE(EQ_LD_HI1, EQ_LD_HI1_W);
    POKE(EQ_LD_MID2, EQ_LD_MID2_W); POKE(EQ_ADD_LOW2, EQ_ADD_LOW_W); POKE(EQ_LD_HI2, EQ_LD_HI2_W);
    POKE(EQ_LIT_MIDLOW, EQ_TAB_MID); POKE(EQ_LIT_HI, EQ_TAB_HI); POKE(EQ_VT_EXEC, EQ_FN_EXEC);
    float *iso = (float *)(uintptr_t)ISO_TAB_STOCK;
    for (int i = 0; i < ISO_ROWS; i++)             /* 0 at kill, 1.0 in the centre, +6 dB at the top */
        iso[i] = i < ISO_UNITY_FIRST ? (float)i / ISO_UNITY_FIRST : i <= ISO_UNITY_LAST ? 1.0f : 1.0f + 0.9952623f * (float)(i - ISO_UNITY_LAST) / 123.0f;
    POKE(ISO_TAB_STOCK + 4 * 254, ISO_TOP_W); POKE(ISO_TAB_STOCK + 4 * 255, ISO_TOP_W);
    POKE(ISO_SLOT_VOLCONV, ISO_FN_VOLCONV); POKE(ISO_VOLCONV_LD, ISO_VOLCONV_LD_W); POKE(ISO_CVG_LD, ISO_CVG_LD_W);
}

/* INV_TIME_TBL_: 1 / entry = ms for a full stop or start. Known (rr108.h,
 * slip.c): 0 for values 0-11, 330 ms at 128, 5.54 s at 255. The values in
 * between are Studio's ESTIMATE: an even rise between the known ones. */
static void stock_brake_table(void)
{
    uint32_t *t = (uint32_t *)(uintptr_t)VSA_INV_TIME_TBL;
    double ms = 330.0;
    const double step = 1.02246;                  /* (5540 / 330) ^ (1 / 127) */
    for (int v = 128; v < 256; v++, ms *= step) { float f = (float)(1.0 / ms); memcpy(&t[v], &f, 4); }
    ms = 330.0;
    for (int v = 128; v >= 12; v--, ms /= step) { float f = (float)(1.0 / ms); memcpy(&t[v], &f, 4); }
    for (int v = 0; v < 12; v++) t[v] = 0;
    t[128] = VSA_INV_128; t[255] = VSA_INV_255;
}

/* Glue files (glue/<file>.c) add stock words that only their module names. */
__attribute__((weak)) void sim_stock_screen(void) {}
__attribute__((weak)) void sim_stock_jump(void) {}
__attribute__((weak)) void sim_stock_bars(void) {}
__attribute__((weak)) void sim_stock_bfx(void) {}
__attribute__((weak)) void sim_stock_fxpage(void) {}
__attribute__((weak)) void sim_stock_fxeq(void) {}
__attribute__((weak)) void sim_stock_autoplay(void) {}
__attribute__((weak)) void sim_stock_rest(void) {}
#ifdef AP_NEXT_SITE
static void stock_settings(void);
#endif

static void stock_words(void)
{
    /* keys and power manager */
    POKE(KM_SLOT_ONKEY, KM_ORIG_ONKEY);
    CHECKED(A_PM_GET, PMG_W0, PMG_W1); CHECKED(A_PM_ONKEY, PMK_W0, PMK_W1);
    POKE(MX_SLOT_AEC, MX_ORIG_AEC); POKE(MX_SLOT_LED, MX_ORIG_LED);
    POKE(MX_SLOT_UPDMASTER, MX_ORIG_UPDMASTER); POKE(MX_SLOT_GETMASTER, MX_ORIG_GETMASTER); POKE(MX_SLOT_GETMTHUNK, MX_ORIG_GETMTHUNK);
    /* MasterInnards and MicInnards handlers */
    POKE(MSI_SLOT_TYPE, MSI_ORIG_TYPE); POKE(MSI_SLOT_ENABLE, MSI_ORIG_ENABLE); POKE(MSI_SLOT_BEAT, MSI_ORIG_BEAT);
    POKE(MSI_SLOT_BFXCH, MSI_ORIG_BFXCH); POKE(MSI_SLOT_AUXSW, MSI_ORIG_AUXSW); POKE(MSI_SLOT_AUXLVL, MSI_ORIG_AUXLVL);
    POKE(MIC_SLOT_ENABLE, MIC_ORIG_ENABLE); POKE(MIC_SLOT_EQHI, MIC_ORIG_EQHI); POKE(MIC_SLOT_EQLOW, MIC_ORIG_EQLOW);
    POKE(TBEQ_SLOT_EXEC, TBEQ_ORIG_EXEC);
    /* DjEngineIF */
    static const uint32_t FX_SET[] = { A_DJ_SETBFXTIME, A_DJ_SETPCT, A_DJ_SETQ, A_DJ_SETBFXSEL };
    static const uint32_t FX_GET[] = { A_DJ_GETBFXTIME, A_DJ_GETBFXMAXT, A_DJ_GETBFXMINT, A_DJ_GETBFXBTN, A_DJ_GETPCT,
                                       A_DJ_GETBFXMAXP, A_DJ_GETBFXMINP, A_DJ_ISBFXQ, A_DJ_GETBFXSEL };
    for (unsigned i = 0; i < sizeof FX_SET / sizeof *FX_SET; i++) GUARD(FX_SET[i], BFX_SET_W2, BFX_SET_W3);
    for (unsigned i = 0; i < sizeof FX_GET / sizeof *FX_GET; i++) GUARD(FX_GET[i], BFX_GET_W2, BFX_GET_W3);
    GUARD(A_DJ_SETBFXBTN, BFX_SETBTN_W2, BFX_SETBTN_W3); GUARD(MI_GRAYOUT2, MI_GRAYOUT2_W2, MI_GRAYOUT2_W3);
    static const uint32_t DECK_SET[] = { A_DJ_SETSLIPMODE, A_DJ_SETREVERSE, A_DJ_SETVSAVALUE };
    static const uint32_t DECK_GET[] = { A_DJ_ISSLIPMODEON, A_DJ_ISSLIPPING, A_DJ_GETREVERSE, A_DJ_GETVSAVALUE, A_DJ_GETVSATOUCH, A_DJ_GETVSARELEASE };
    for (unsigned i = 0; i < sizeof DECK_SET / sizeof *DECK_SET; i++) GUARD(DECK_SET[i], DJ_SET_W2, DJ_SET_W3);
    for (unsigned i = 0; i < sizeof DECK_GET / sizeof *DECK_GET; i++) GUARD(DECK_GET[i], DJ_GET_W2, DJ_GET_W3);
    GUARD(A_DJ_SETVSAMODE, DJ_SETVSAMODE_W2, DJ_SETVSAMODE_W3);
    CHECKED(A_DJ_BEATJUMP, DJBJ_W0, DJBJ_W1);
#ifdef DJ_LOOPEXIT
    CHECKED(DJ_BEATLOOP, DJ_BEATLOOP_W0, DJ_BEATLOOP_W1); CHECKED(DJ_LOOPEXIT, DJ_LOOPEXIT_W0, DJ_LOOPEXIT_W1);
#endif
    GUARD(FN_PE_QBPM, FN_PE_QBPM_W2, FN_PE_QBPM_W3);
    CHECKED(A_SW_MASTER, SW_MASTER_W0, SW_MASTER_W1); CHECKED(A_SW_HOTIN, SW_HOTIN_W0, SW_HOTIN_W1); CHECKED(A_SW_RANGE, SW_RANGE_W0, SW_RANGE_W1);
#ifdef TR_STEP_TBL
    stock_tempo();
#endif
#ifdef UI_NO_BPM
    stock_numbers();
#endif
#ifdef PS_TEMPO_CODE
    static const uint32_t TEMPO[][3] = { PS_TEMPO_CODE };
    for (unsigned i = 0; i < sizeof TEMPO / sizeof *TEMPO; i++) CHECKED(TEMPO[i][0], TEMPO[i][1], TEMPO[i][2]);
#endif
    static const uint32_t LOAD[4] = { LOAD_FN_W0, LOAD_FN_W1, LOAD_FN_W2, LOAD_FN_W3 };
    for (int i = 0; i < 4; i++) POKE(A_LOAD_BY_ID + 4 * i, LOAD[i]);
    /* screen: waveform, overview, key text */
    CHECKED(WV_SETUP, WV_W0, WV_W1);
    CHECKED(OV_FILL, OV_FILL_W0, OV_FILL_W1); CHECKED(OV_UNLOCK_SITE + 4, OV_SITE_NEXT0, OV_SITE_NEXT1);
    CHECKED(KEYS_DECK_UPDATE, KEYS_DU_W0, KEYS_DU_W1); CHECKED(KEYS_POL_SEM, KEYS_PS_W0, KEYS_PS_W1); CHECKED(KEYS_SIG_SEM, KEYS_SS_W0, KEYS_SS_W1);
    CHECKED(DKN_ADDR, DKN_W0, DKN_W1); CHECKED(OP_ADDR, OP_W0, OP_W1);
    POKE(KEYS_SEM_VAR, 1);
    for (int i = 0; i < 24; i++) CHECKED(KEYTAB_ADDR + 8 * i, KEYTAB_STOCK(i), KEYTAB_STOCK_CAM(i));
    POKE(UIP_SLOT_LED, UIP_ORIG_LED);
    static const uint32_t MODE_LAMPS[][2] = MODE_IND_CODE;
    CHECKED(A_MODE_IND, MODE_IND_W0, MODE_IND_W1); for (unsigned i = 0; i < sizeof MODE_LAMPS / sizeof *MODE_LAMPS; i++) POKE(MODE_LAMPS[i][0], MODE_LAMPS[i][1]);
}

static void write_record(int d);
static void show_screen(int s);
static void objects(void)
{
    POKE(A_MM_INSTANCE, ADDR(g_mm)); POKE(DJIF_CELL, ADDR(sim_dj)); POKE(PE_CELL, ADDR(g_engine));
    POKE(A_UIOBJMGR_HOLDER + 0x110, ADDR(g_manager)); POKE(UI_MANAGER_CELL, ADDR(g_manager));
    AT(g_manager, 0) = UI_MANAGER_VT; AT(g_manager, UIM_STAT_WATCHER) = ADDR(g_watcher); AT(g_manager, 0xe4) = ADDR(sim_mx);
    AT(g_manager, UIM_PLAYERS) = ADDR(g_players); AT(g_manager, UIM_NPLAYERS) = 2;
    AT(g_watcher, 28) = ADDR(g_stat_master);
    AT(sim_mx, 0xa0) = ADDR(sim_mi); AT(sim_mi, 0) = MSI_VPTR;
    AT(g_pm, 0) = ADDR(g_pm_vt); g_pm_vt[3] = A_PM_ONKEY;
    AT(g_engine, PE_PLAYERS) = ADDR(g_eng_list); AT(g_engine, PE_PLAYERS + 4) = ADDR(g_eng_list + 2);
    for (int d = 0; d < 2; d++) {
        g_players[d] = ADDR(g_ui_player[d]);
        AT(g_ui_player[d], 0) = UIP_VTBL; U8(g_ui_player[d], UIP_CH) = (uint8_t)(d + 1); AT(g_ui_player[d], UIP_INNARDS) = ADDR(g_innards[d]);
        AT(g_innards[d], 0) = PI_VTBL; U8(g_innards[d], PI_DECK_BYTE) = (uint8_t)(d + 1);
        AT(g_innards[d], PI_DJ) = ADDR(sim_dj); AT(g_innards[d], PI_PADLIST) = ADDR(g_innards[d]) + PI_PADLIST;
        AT(g_watcher, SW_STAT_DECK0 + 4 * d) = ADDR(g_stat[d]);
        g_eng_list[d] = ADDR(g_eng_player[d]);
        AT(g_eng_player[d], 0) = PLE_VTBL; AT(g_eng_player[d], PL_QCELL) = AT(g_eng_player[d], PL_E9C) = ADDR(g_cell[d]);
    }
}

void sim_player_reset(void)
{
    sim_master = 0;
    for (int d = 0; d < 2; d++) sim_decks[d] = (sim_deck){ .load_state = 1, .vsa_touch = 1, .vsa_release = 1, .cue_ms = -1 };
    stock_words(); objects(); stock_eq(); stock_brake_table(); show_screen(0);
#ifdef AP_NEXT_SITE
    stock_settings();
#endif
    sim_stock_screen(); sim_stock_bars(); sim_stock_jump(); sim_stock_bfx(); sim_stock_fxpage(); sim_stock_fxeq(); sim_stock_autoplay(); sim_stock_rest();
    sim_fx_reset(); stock_keys();
    for (int d = 0; d < 2; d++) write_record(d);
}

/* -------------------------------- engine calls ------------------------------ */
static void *f_instance(void) { return sim_dj; }
static int g_in_message;
void *xrr_call_on(void *(*fn)(void *), void *arg)
{
    int was = g_in_message;
    g_in_message = 1;
    void *r = fn(arg);
    g_in_message = was;
    return r;
}
/* platform/msgask.h: everything runs on one thread here, so it is done at once */
/* core/xrr_watch.c: nobody has to take over here, every step of the poll thread is one to go into */
int xrr_watch_go(unsigned *my, int step);
int xrr_watch_go(unsigned *my, int step) { (void)my; (void)step; return 1; }
int rrp_ask(const char *who, void *(*fn)(void *), void *arg, int wait_ms);
int rrp_ask(const char *who, void *(*fn)(void *), void *arg, int wait_ms) { (void)who; (void)wait_ms; xrr_call_on(fn, arg); return 0; }
int rrp_ask_with(const char *who, void *(*fn)(void *), void *data, size_t n, int wait_ms);
int rrp_ask_with(const char *who, void *(*fn)(void *), void *data, size_t n, int wait_ms) { (void)n; return rrp_ask(who, fn, data, wait_ms); }
static void *f_call_on_message(void *mm, void *(*fn)(void *), void *arg) { (void)mm; return xrr_call_on(fn, arg); }
static int f_is_message(void *mm) { (void)mm; return g_in_message; }
static void *f_pm_get(void) { return g_pm; }
static int f_pm_key(void *pm, const void *key) { (void)pm; (void)key; return 0; }

/* Player::playBeatJump: JavaScript moves the deck; 0 when there is no room. */
#ifdef DJ_LOOPEXIT
static int f_beat_loop(void *dj, int ch, const uint16_t *n, int quantize, int x) { (void)dj; (void)quantize; (void)x; js_beat_loop(ch, n[1] ? (double)n[0] / n[1] : n[0]); return 0; }
static int f_loop_exit(void *dj, int ch, int x) { (void)dj; (void)x; js_beat_loop(ch, 0); return 0; }
#endif
static int f_beat_jump(void *dj, int ch, int beats) { (void)dj; return js_beat_jump(ch, beats); }
int jf_bj_thunk(void *player, int beats);
int jf_bj_thunk(void *player, int beats) { return js_beat_jump(player == (void *)g_eng_player[1], beats); }

static void f_dj_play(void *dj, int ch, int a, int b, int c, int e) { (void)dj; (void)a; (void)b; (void)c; (void)e; js_deck_play(ch); }
#ifdef A_DJ_PAUSE
static int f_dj_pause(void *dj, int ch, int brake, int sound, int c) { (void)dj; (void)brake; (void)sound; (void)c; js_deck_pause(ch); sim_decks[ch].playing = 0; return 0; }
#endif
static void f_set_slider(void *dj, int ch, float v) { (void)dj; js_set_slider(ch, (double)v); }
void sim_slider(int deck, float value) { js_set_slider(deck, (double)value); }
static float f_get_slider(void *dj, int ch) { (void)dj; return (float)js_get_slider(ch); }
static void stock_keys(void)                      /* the words the three modules check */
{
#define KNOWN(...) { static const uint32_t W[][2] = __VA_ARGS__; for (unsigned i = 0; i < sizeof W / sizeof *W; i++) POKE(W[i][0], W[i][1]); }
#ifdef LAUNCH_WORDS
    KNOWN(LAUNCH_WORDS)
#endif
#ifdef RADIO_WORDS
    KNOWN(RADIO_WORDS)
#endif
#ifdef A_DJ_PAUSE
    KNOWN({ HC_CODE, GATE_CODE, PROTECT_CODE })
#endif
#ifdef GUARD_CODE
    KNOWN({ GUARD_CODE })
#endif
#ifdef HPCH_CODE
    KNOWN({ HPCH_CODE }) POKE(HPCH_SLOT_UPDATE, A_HPCH_UPDATE);      /* the Groovebox's way into the headphones (mods/groove) */
    POKE(MIXCH_SLOT_UPDATE, A_MIXCH_UPDATE);                               /* and onto a deck's fader */
#endif
#ifdef PHONES_CODE
    KNOWN({ PHONES_CODE, MT_CODE, { A_PL_SETPOS, PL_SETPOS_W0 }, { A_PL_SETPOS + 4, PL_SETPOS_W1 } })      /* Deck 3 (mods/deckc) */
#endif
#ifdef LIS_VPTR
    sim_keep_begin();                              /* Songs play on without the stick (mods/keep) */
#endif
#ifdef GLIDE_WORDS
    KNOWN(GLIDE_WORDS)
#endif
#ifdef SYNC_WORDS
    KNOWN({ SYNC_WORDS })
#endif
#ifdef PADL_WORDS
    KNOWN(PADL_WORDS)
#endif
#ifdef WQ_WORDS
    KNOWN(WQ_WORDS) POKE(WQ_SITE, WQ_STOCK);                               /* Quick waveform (mods/wave/wave_quick.c) */
#endif
#ifdef SMP_WORDS
    KNOWN(SMP_WORDS) KNOWN(SMP_BEAT_WORDS) KNOWN({ { TALKOVER_CALL, TALKOVER_CALL_W }, { A_TALKOVER_ATT, TALKOVER_ATT_W0 }, { A_TALKOVER_ATT + 4, TALKOVER_ATT_W1 } })
    void sim_catch_reset(void); sim_catch_reset();
#endif
}
static void f_ui_master_tempo(unsigned d, int on) { if (d < 2) js_set_master_tempo((int)d, on != 0); }
static void f_set_slip(void *dj, int ch, int on) { (void)dj; sim_decks[ch].slip = !!on; if (!on) sim_decks[ch].slipping = sim_decks[ch].reverse = 0; }
static int f_slip(void *dj, int ch) { (void)dj; return sim_decks[ch].slip; }
static int f_slipping(void *dj, int ch) { (void)dj; return sim_decks[ch].slipping; }
static void f_set_reverse(void *dj, int ch, int on) { (void)dj; sim_decks[ch].reverse = !!on; }
static int f_reverse(void *dj, int ch) { (void)dj; return sim_decks[ch].reverse; }
static void f_set_vsa(void *dj, int ch, int v) { (void)dj; sim_decks[ch].vsa = v; }
static int f_vsa(void *dj, int ch) { (void)dj; return sim_decks[ch].vsa; }
static void f_set_vsa_mode(void *dj, int ch, int touch, int release) { (void)dj; sim_decks[ch].vsa_touch = touch; sim_decks[ch].vsa_release = release; }
static int f_vsa_touch(void *dj, int ch) { (void)dj; return sim_decks[ch].vsa_touch; }
static int f_vsa_release(void *dj, int ch) { (void)dj; return sim_decks[ch].vsa_release; }

static unsigned f_display_bpm(void *pe, int ch, int tempo)
{
    (void)pe;
    int bpm = tempo ? sim_decks[ch].bpm_x100 : sim_decks[ch].track_bpm_x100;
    return bpm ? (unsigned)bpm : PE_BPM_NONE;
}
extern int sim_sound_back;                       /* groove_host.c: the sound thread's block is so many frames before the clock */
static long f_position(void *pe, int ch)
{
    (void)pe; const sim_deck *d = &sim_decks[ch]; long back = d->playing && d->track_bpm_x100 ? (long)((long long)sim_sound_back * d->bpm_x100 / d->track_bpm_x100) : 0;
    return SAMPLES(d->ms) - back;
}
static long f_looping(void *pe, int ch) { (void)pe; return sim_decks[ch].loop; }
static long f_playing(void *pe, int ch) { (void)pe; return sim_decks[ch].playing; }
static long f_slip_on(void *pe, int ch) { (void)pe; return sim_decks[ch].slip; }
static int eng_deck(void *player) { return player == (void *)g_eng_player[1]; }
static void f_set_position(void *player, long samples, int flag) { (void)flag; js_set_position(eng_deck(player), samples / 44.1); }
static void *f_beat_grid(void *player) { uint32_t *g = g_grid[eng_deck(player)]; return g[0] ? g : NULL; }
/* The track's beats, { beat of the bar | BPM x 100 << 16, ms } each. */
const uint32_t *sim_beats(int d, uint32_t *n) { *n = g_grid[d][0] ? (AT(g_grid[d], BP_BEATS + 4) - AT(g_grid[d], BP_BEATS)) / 8 : 0; return g_beats[d]; }
static long f_bpm(void *player) { return sim_decks[eng_deck(player)].track_bpm_x100; }
static long f_length(void *player) { return SAMPLES(sim_decks[eng_deck(player)].total_ms); }
static int f_reserved(void *player, unsigned what) { (void)player; (void)what; return 0; }

/* ---- loading: decks.c reads the load record and asks by track id ---- */
#define LOAD_MS 250            /* the RR showed the new id within 0.13-0.31 s (decks.c) */
static void write_record(int d)
{
    uint32_t rec = TOTAL_WK + 0x1610u + (uint32_t)d * 0x5cu;       /* decks.h: the load record */
    POKE(rec, sim_decks[d].load_state);
    POKE(rec + 8, (uint32_t)sim_decks[d].kind << 8 | 1u << 16);
    POKE(rec + 12, sim_decks[d].id);
}
/* The deck's key text, in both places the screen reads it from (keys.c). */
static void write_key(int d)
{
    static uint16_t text[16];
    const char *key = sim_decks[d].load_state == 1 ? "" : sim_track_key(sim_decks[d].kind, sim_decks[d].id);
    unsigned n = 0;
    for (; key[n] && n < 15; n++) text[n] = (uint8_t)key[n];
    text[n] = 0;
    uint32_t out = ADDR(text);
    void *hook;                                     /* DsqlKey_GetName, or keys.c's hook on it */
    if (n && sim_hook_at(DKN_ADDR, &hook)) ((int (*)(int, uint32_t *))hook)((int)sim_decks[d].id, &out);
    const uint16_t *w = (const uint16_t *)(uintptr_t)out;
    for (n = 0; w[n] && n < 15; n++) {}
    static const uint32_t REC[2] = { KEYS_LINE_REC, KEYS_GUI_REC };
    for (int i = 0; i < 2; i++) {
        uint8_t *rec = (uint8_t *)(uintptr_t)(REC[i] + (uint32_t)d * KEYS_REC_N);
        memset(rec, 0, KEYS_REC_N);
        rec[8] = 15; rec[32] = (uint8_t)n;
        memcpy(rec + 34, w, n * 2);
    }
}
static int f_key_name(int id, uint32_t *out) { (void)id; (void)out; return 0; }   /* write_key made the text */

static void set_reader(int d);
void sim_load(int deck, uint32_t state, int kind, uint32_t id)
{
    sim_deck *s = &sim_decks[deck];
    s->load_state = state; s->kind = kind; s->id = id; s->load_at = xrr_now_ms();
    if (state != 18) s->slip = s->reverse = s->slipping = 0;       /* every load turns slip mode off (slip.c) */
    write_record(deck);
    write_key(deck);
    set_reader(deck);
}
/* The player takes the call; a playing deck keeps its track. */
static int f_load_by_id(int deck, const uint8_t *mid, int mode)
{
    (void)mode;
    uint32_t id = (uint32_t)mid[4] | (uint32_t)mid[5] << 8 | (uint32_t)mid[6] << 16 | (uint32_t)mid[7] << 24;
    if (sim_decks[deck].playing || rrp_media_state(mid[1]) == RRP_STICK_NONE) return 1;       /* its stick is out: nothing to load */
    sim_load(deck, 7, mid[1], id);
    js_brw_loaded(deck, (int)id, mid[1]);
    return 1;
}

/* ---- screen frames, semaphores, LEDs ---- */
static uint32_t f_messages(uint32_t a, uint32_t b, uint32_t c, uint32_t d) { (void)b; (void)c; (void)d; return a; }
static int f_semaphore(int id) { (void)id; return 0; }
static void f_deck_update(int deck) { (void)deck; }
static void f_draw(uint32_t a) { (void)a; }
static void f_player_led(void *player, void *ls);
static void f_led_update(void *to, void *ls) { (void)to; (void)ls; }
static void f_mode_ind(void);

/* ---- tempo ranges ---- the step table the four Tempo functions read, through one of their address
 * words, and the range the screen has a picture for. deck.js works the tempo out from these. */
#ifdef TR_STEP_TBL
static int f_range(void *dj, int d) { (void)dj; int r = ((const uint8_t *)g_stat[d])[PS_RANGE]; return r == 6 ? 0 : r == 10 ? 1 : r == 16 ? 2 : 3; }
static void f_set_range(void *dj, int d, int row) { (void)dj; (void)d; (void)row; }     /* only ever the row it has: the tempo is worked out on every tick */
#ifdef JOG_KEY_WORDS
int sim_vinyl_off[2];      /* the VINYL key turns it (sim_stock_key) */
static int f_dj_vinyl(void *dj, int d) { (void)dj; return !sim_vinyl_off[d]; }
static int f_dj_not(void *dj, int d) { (void)dj; (void)d; return 0; }
#endif
#ifdef A_DJ_SETSYNC
static void f_set_sync(void *dj, int d, int on)      /* the player's screen hears of it with the next step: here at once, as the player's engine */
{
    uint8_t *p = (uint8_t *)g_stat[d & 1]; (void)dj;
    p[PS_FLAGS + 2] = (uint8_t)((p[PS_FLAGS + 2] & ~PS_SYNC_BIT) | (on ? PS_SYNC_BIT : 0)); js_set_sync(d & 1, on);
}
#endif
static int f_tempo_free(void *dj, int d) { (void)dj; return !(((const uint8_t *)g_stat[d])[PS_FLAGS + 2] & PS_SYNC_BIT); }
static int f_dj_playing(void *dj, int d) { (void)dj; return sim_decks[d].playing; }
static int f_ui_range(void *watcher, int d) { (void)watcher; return ((const uint8_t *)g_stat[d])[PS_RANGE]; }
static void stock_tempo(void)
{
    static const uint32_t W[][2] = { TR_TABLE_WORDS, TR_CODE_WORDS, TR_LIMIT_WORDS, TR_CMP_WORDS,
        { TR_LIT_SLIDER, TR_STEP_TBL }, { TR_LIT_RANGE, TR_STEP_TBL }, { TR_LIT_NEXT, TR_STEP_TBL }, { TR_LIT_CTRL, TR_STEP_TBL } };
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) POKE(W[i][0], W[i][1]);
    CHECKED(TR_UI_RANGE, TR_UI_RANGE_W0, TR_UI_RANGE_W1); CHECKED(TR_CMP_BPM, TR_CMP_BPM_W0, TR_CMP_BPM_W1);
    GUARD(A_DJ_GETRANGE, DJ_GET_W2, DJ_GET_W3); GUARD(A_DJ_SETRANGE, DJ_SET_W2, DJ_SET_W3);
    GUARD(A_DJ_TEMPOFREE, DJ_GET_W2, DJ_GET_W3); GUARD(A_DJ_ISPLAYING, DJ_GET_W2, DJ_GET_W3);
#ifdef JOG_KEY_WORDS
    static const uint32_t J[][2] = { JOG_KEY_WORDS };
    for (unsigned i = 0; i < sizeof J / sizeof *J; i++) POKE(J[i][0], J[i][1]);
    GUARD(A_DJ_ISVINYL, DJ_GET_W2, DJ_GET_W3); GUARD(A_DJ_ISSPINNING2, DJ_GET_W2, DJ_GET_W3); GUARD(A_DJ_ISSCANNING, DJ_GET_W2, DJ_GET_W3);
#endif
}
#else
#define TR_LIT_SLIDER 0
#define TR_UI_RANGE   0
#endif
EXPORT(studio_tempo_range) int studio_tempo_range(int row)
{
    static const int STOCK[4] = { 6, 10, 16, 100 };
    return TR_LIT_SLIDER ? ((const int *)(uintptr_t)*(const uint32_t *)(uintptr_t)TR_LIT_SLIDER)[4 * row] : STOCK[row & 3];
}
EXPORT(studio_tempo_shown) int studio_tempo_shown(int d)
{
    void *hook;
    if (TR_UI_RANGE && sim_hook_at(TR_UI_RANGE, &hook)) return ((int (*)(void *, int))hook)(g_watcher, d);
    return ((const uint8_t *)g_stat[d & 1])[PS_RANGE];
}

/* ---- the BPM and tempo numbers ---- the calls the player's screen makes for them, which practice hooks (rr108.h UI_BPMVALID_FN ..). */
static int f_is_sync(void *pe, int d) { (void)pe; return (((const uint8_t *)g_stat[d & 1])[PS_FLAGS + 2] & PS_SYNC_BIT) != 0; }
static int f_ui_none(int a, int b, int c, int d) { (void)a; (void)b; (void)c; (void)d; return -1; }
static int f_ui_bpm(int a, int b, int c, int d) { (void)b; (void)c; (void)d; return sim_decks[a & 1].bpm_x100; }
#ifdef UI_NO_BPM
static int ui_blank(uint32_t site, int d) { void *hook; return sim_hook_at(site, &hook) && ((int (*)(int, int, int, int))hook)(d, 0, 0, 0) == UI_NO_BPM; }
static void stock_numbers(void)
{
    static const uint32_t CALLS[][2] = { { UI_TEMPOBPM_SITE1, UI_TEMPOBPM_FN }, { UI_TEMPOBPM_SITE2, UI_TEMPOBPM_FN },
        { UI_BPMVALID_SITE1, UI_BPMVALID_FN }, { UI_BPMVALID_SITE2, UI_BPMVALID_FN }, { UI_BFXBPM_SITE, UI_BFXBPM_FN } };
    for (unsigned i = 0; i < sizeof CALLS / sizeof *CALLS; i++) POKE(CALLS[i][0], 0xeb000000u | (((CALLS[i][1] - CALLS[i][0] - 8) >> 2) & 0xffffffu));
    CHECKED(A_PE_GETPOS, PE_GET_W0, PE_GET_W1); CHECKED(A_PE_ISPLAY, PE_GET_W0, PE_GET_W1);
    CHECKED(A_PE_ISSYNC, PE_ISSYNC_W0, PE_ISSYNC_W1); CHECKED(A_PL_BEATPOS, PL_BEATPOS_W0, PL_BEATPOS_W1);
}
#endif
/* What is switched off: 1, 2 the decks' BPM; 4, 8 their tempo; 16 the Beat FX BPM. */
EXPORT(studio_numbers_off) int studio_numbers_off(void)
{
#ifdef UI_NO_BPM
    void *hook;
    int off = 0;
    for (int d = 0; d < 2; d++) off |= ui_blank(UI_BPMVALID_SITE2, d) << d | ui_blank(UI_BPMVALID_SITE1, d) << (2 + d);
    if (sim_hook_at(UI_BFXBPM_SITE, &hook) && ((int (*)(int, int, int, int))hook)(0, 0, 0, 0) == -1) off |= 16;
    return off;
#else
    (void)f_is_sync; (void)f_ui_none; (void)f_ui_bpm;
    return 0;
#endif
}

/* ---- UTILITY > AUTO PLAY MODE ---- the player's settings with one entry, and what it asks when a song ended (rr108.h "autoplay") */
#ifdef AP_NEXT_SITE
static uint32_t g_settings[AP_SET_COUNT / 4 + 1];
static const int SETTING[][2] = { { 96, 16 }, { 98, 51 }, { 99, 65 }, { 100, 80 }, { 101, 1 }, { 103, 113 }, { AP_SET_ID, AP_SET_OFF }, { 128, 160 }, { 129, 177 }, { 130, 0 }, { 132, 193 }, { 145, 3 }, { 146, 225 }, { 160, 241 }, { AC_SET_ID, 0 }, { AC_SET_ID + 1, 0 },
#ifdef VC_SET_TIME
    { VC_SET_TIME, VC_TIME_REMAIN }, { VC_SET_TIME + 1, VC_TIME_REMAIN },
#endif
};      /* sorted by id; a new player */
#define N_SETTING ((int)(sizeof SETTING / sizeof *SETTING))
static uint32_t g_setting[sizeof SETTING / sizeof *SETTING * AP_SET_STRIDE / 4];
static uint32_t *setting(int id) { int i = 0; while (i < N_SETTING - 1 && SETTING[i][0] != id) i++; return &AT(g_setting, i * AP_SET_STRIDE + AP_SET_VALUE); }
#define SET_AT(i) (*setting((i) ? AC_SET_ID + (i) - 1 : AP_SET_ID))      /* 0: AUTO PLAY MODE, 1 and 2: AUTO CUE of each deck */
static void f_set_acue(int d, int on) { SET_AT(1 + (d != 0)) = on != 0; }
static void f_set_autoplay(int on)
{
    if (on && SET_AT(0) != AP_SET_ON) SET_AT(1) = SET_AT(2) = 0;
    SET_AT(0) = on ? AP_SET_ON : AP_SET_OFF;
}
/* number -> value as the player's own setters have it (rr108.h "player's page") */
static void f_set_lock(int n)   { *setting(96) = n == 1 ? 17 : 16; }
static void f_set_quant(int n)  { *setting(98) = n >= 0 && n <= 3 ? 51 - n : 51; }
static void f_set_hot(int n)    { *setting(99) = n == 0 ? 64 : n == 1 ? 66 : 65; }
static void f_set_level(int n)  { *setting(101) = n >= 0 && n <= 7 ? (uint32_t)(6 * n - 78) : 1; }
__attribute__((weak)) void sim_eq_curve(int isolator) { (void)isolator; }      /* player_fx.c */
static void f_set_curve(int n)  { *setting(128) = n == 1 ? 161 : 160; sim_eq_curve(n == 1); }
static void f_set_phones(int n) { *setting(132) = n ? 193 : 192; }
static void f_set_bright(int n) { *setting(145) = n >= 1 && n <= 5 ? n : 3; }
static void f_set_cuecolor(int n)  { *setting(100) = n == 1 ? 81 : 80; }
static void f_set_onair(int n)     { *setting(103) = n ? 113 : 112; }
static void f_set_chfader(int n)   { *setting(129) = n >= 0 && n <= 2 ? 176 + n : 177; }
static void f_set_masteratt(int n) { *setting(130) = n == 0 ? (uint32_t)-12 : n == 1 ? (uint32_t)-6 : 0; }
static void f_set_saver(int n)     { *setting(146) = n ? 225 : 224; }
static void f_set_standby(int n)   { *setting(160) = n ? 241 : 240; }
static int f_next_none(void *db, int d) { (void)db; (void)d; return -1; }      /* Studio's own lists do not go on */
static void stock_settings(void)
{
    AT(g_settings, 0) = AP_SETTINGS_VPTR; AT(g_settings, AP_SET_ARRAY) = ADDR(g_setting); AT(g_settings, AP_SET_COUNT) = N_SETTING;
    for (int i = 0; i < N_SETTING; i++) if (!AT(g_setting, i * AP_SET_STRIDE)) { AT(g_setting, i * AP_SET_STRIDE) = SETTING[i][0]; *setting(SETTING[i][0]) = SETTING[i][1]; }      /* they stay over a restart, as on the player */
    POKE(AP_SETTINGS_CELL, ADDR(g_settings));
#ifdef VC_CODE
    KNOWN({ VC_CODE })
#endif
}
#endif
/* AUTO CUE: on 0 / 1 sets both decks, -1 only asks. 1 = on for a deck */
EXPORT(studio_auto_cue) int studio_auto_cue(int on)
{
#ifdef AP_NEXT_SITE
    if (on >= 0 && on != (SET_AT(1) || SET_AT(2))) { f_set_acue(0, on); f_set_acue(1, on); }      /* the menu may have set one deck only */
    return SET_AT(1) || SET_AT(2);
#else
    return on != 0;
#endif
}
/* A song played to its end. 1 = the setting is on, so the next song that is loaded there starts by itself. */
EXPORT(studio_song_end) int studio_song_end(int d)
{
#ifdef AP_NEXT_SITE
    void *hook;
    if (SET_AT(0) != AP_SET_ON) return 0;
    if (sim_hook_at(AP_NEXT_SITE, &hook)) ((int (*)(void *, int))hook)(sim_dj, d);
    return 1;
#else
    (void)d;
    return 0;
#endif
}

#ifdef A_TALKOVER_ATT
static void f_talkover(void *self, float *lr, int n) { (void)self; (void)lr; (void)n; }      /* the last step of the master's sound */
#endif

static const sim_entry CODE[] = {
#ifdef A_TALKOVER_ATT
    SIM_FN(A_TALKOVER_ATT, f_talkover),
#endif
#ifdef AP_NEXT_SITE
    SIM_FN(A_UI_SET_AUTOPLAY, f_set_autoplay), SIM_FN(A_UI_SET_ACUE, f_set_acue), SIM_FN(A_UI_SET_LOADLOCK, f_set_lock), SIM_FN(A_UI_SET_QUANTVAL, f_set_quant), SIM_FN(A_UI_SET_HOTLOAD, f_set_hot), SIM_FN(A_UI_SET_CUELEVEL, f_set_level),
    SIM_FN(A_UI_SET_EQCURVE, f_set_curve), SIM_FN(A_UI_SET_PHONES, f_set_phones), SIM_FN(A_SET_BRIGHTNESS, f_set_bright), SIM_FN(A_UI_SET_CUECOLOR, f_set_cuecolor), SIM_FN(A_UI_SET_ONAIR, f_set_onair), SIM_FN(A_UI_SET_CHFADER, f_set_chfader),
    SIM_FN(A_UI_SET_MASTERATT, f_set_masteratt), SIM_FN(A_UI_SET_SAVER, f_set_saver), SIM_FN(A_UI_SET_STANDBY, f_set_standby), SIM_FN(A_DB_NEXT, f_next_none),
#endif
#ifdef UI_NO_BPM
    SIM_FN(A_PE_ISSYNC, f_is_sync), SIM_FN(UI_TEMPOBPM_FN, f_ui_none), SIM_FN(UI_BPMVALID_FN, f_ui_bpm), SIM_FN(UI_BFXBPM_FN, f_ui_bpm),
#endif
#ifdef JOG_KEY_WORDS
    SIM_FN(A_DJ_ISVINYL, f_dj_vinyl), SIM_FN(A_DJ_ISSPINNING2, f_dj_not), SIM_FN(A_DJ_ISSCANNING, f_dj_not),
#endif
#ifdef TR_STEP_TBL
    SIM_FN(A_DJ_GETRANGE, f_range), SIM_FN(A_DJ_SETRANGE, f_set_range), SIM_FN(A_DJ_TEMPOFREE, f_tempo_free), SIM_FN(A_DJ_ISPLAYING, f_dj_playing), SIM_FN(TR_UI_RANGE, f_ui_range),
#endif
    SIM_FN(A_DJ_GETINSTANCE, f_instance), SIM_FN(A_MM_CALLONMSG, f_call_on_message), SIM_FN(A_MM_ISMSGTHREAD, f_is_message),
    SIM_FN(A_PM_GET, f_pm_get), SIM_FN(A_PM_ONKEY, f_pm_key), SIM_FN(KM_ORIG_ONKEY, sim_stock_key),
#ifdef A_DJ_PLAY
    SIM_FN(A_DJ_PLAY, f_dj_play),
#endif
#ifdef A_DJ_PAUSE
    SIM_FN(A_DJ_PAUSE, f_dj_pause),
#endif
#ifdef A_UI_SET_MT
    SIM_FN(A_UI_SET_MT, f_ui_master_tempo),
#endif
#ifdef A_DJ_SETSYNC
    SIM_FN(A_DJ_SETSYNC, f_set_sync),
#endif
#ifdef A_DJ_SETSLIDER
    SIM_FN(A_DJ_SETSLIDER, f_set_slider), SIM_FN(A_DJ_GETSLIDER, f_get_slider),
#endif
#ifdef DJ_LOOPEXIT
    SIM_FN(DJ_BEATLOOP, f_beat_loop), SIM_FN(DJ_LOOPEXIT, f_loop_exit),
#endif
    SIM_FN(A_DJ_BEATJUMP, f_beat_jump), SIM_FN(A_DJ_SETSLIPMODE, f_set_slip), SIM_FN(A_DJ_ISSLIPMODEON, f_slip), SIM_FN(A_DJ_ISSLIPPING, f_slipping),
    SIM_FN(A_DJ_SETREVERSE, f_set_reverse), SIM_FN(A_DJ_GETREVERSE, f_reverse), SIM_FN(A_DJ_SETVSAVALUE, f_set_vsa), SIM_FN(A_DJ_GETVSAVALUE, f_vsa),
    SIM_FN(A_DJ_SETVSAMODE, f_set_vsa_mode), SIM_FN(A_DJ_GETVSATOUCH, f_vsa_touch), SIM_FN(A_DJ_GETVSARELEASE, f_vsa_release),
    SIM_FN(FN_PE_QBPM, f_display_bpm), SIM_FN(A_PE_GETPOS, f_position), SIM_FN(A_PE_ISLOOP, f_looping), SIM_FN(A_PE_ISPLAY, f_playing), SIM_FN(A_PE_ISSLIPON, f_slip_on),
    SIM_FN(A_PL_SETPOS, f_set_position), SIM_FN(A_PL_BEATPOS, f_beat_grid), SIM_FN(A_PL_QBPM, f_bpm), SIM_FN(A_PL_TOTLEN, f_length), SIM_FN(A_PL_ISRESERVED, f_reserved),
    SIM_FN(A_LOAD_BY_ID, f_load_by_id), SIM_FN(DKN_ADDR, f_key_name),
    SIM_FN(KEYS_FRAME_FN, f_messages), SIM_FN(KEYS_POL_SEM, f_semaphore), SIM_FN(KEYS_SIG_SEM, f_semaphore), SIM_FN(KEYS_DECK_UPDATE, f_deck_update),
    SIM_FN(GT_DRAW_FN, f_draw), SIM_FN(DS_GR_UNLOCK, sim_unlock), SIM_FN(WV_SETUP, sim_stock_column), SIM_FN(LEDSTAT_UPDATE_FN, f_led_update), SIM_FN(UIP_ORIG_LED, f_player_led),
    SIM_FN(A_MODE_IND, f_mode_ind),
    { 0, NULL, NULL },
};

/* The deck's reader, whose first bytes are the playing file's path (decks.c, wave.c). */
#ifdef LIS_VPTR
static _Alignas(8) char g_reader[2][2][READER_FILE + 28];     /* and what of it leads to the open file (keep_host.c) */
#else
static char g_reader[2][2][512];
#endif
static uint32_t g_reader_owner[2][PCMR_CUE_POS / 4 + 1];
#ifdef CUE_START
static uint32_t g_cues[2][9][CUE_BYTES / 4];      /* 0 the CUE point, then the hot cues */
#endif
static void set_reader(int d)
{
    static int turn;
    char *impl = g_reader[d][turn ^= 1];           /* every load gives a new reader */
    if (sim_decks[d].load_state == 1 || sim_track_path(sim_decks[d].kind, sim_decks[d].id, impl, 512)) impl = NULL;
#ifdef LIS_VPTR
    sim_keep_song(d, turn, impl, sim_decks[d].kind);
#endif
    AT(g_reader_owner[d], 4) = ADDR(impl);
    AT(g_eng_player[d], 0xc8) = ADDR(g_reader_owner[d]);
#ifdef CUE_START
    AT(g_reader_owner[d], 0) = PCMR_VTBL; AT(g_reader_owner[d], PCMR_CUES) = ADDR(g_cues[d]);
#endif
}

#ifdef EMLOOP_BEATS
void sim_decoded(int d, int frames)                /* how far ahead of the place it plays a deck's song is decoded */
{
    AT(g_reader_owner[d], PCMR_POSITION) = AT(g_eng_player[d], PLAYER_AT) = (uint32_t)SAMPLES(sim_decks[d].ms);
    AT(g_reader_owner[d], PCMR_AHEAD) = (uint32_t)frames;
    U8(g_eng_player[d], PLAYER_PLAYS) = (uint8_t)sim_decks[d].playing;
}
#endif

sim_code sim_known(uint32_t address, int returns_nothing)
{
    if (address < 0x8000u) return (sim_code)(uintptr_t)address;       /* a module's own function (a table index) */
    const sim_entry *const TABLES[] = { CODE, SIM_FX_CODE,
#ifdef LIS_VPTR
                                        SIM_KEEP_CODE,
#endif
    };
    for (unsigned t = 0; t < sizeof TABLES / sizeof *TABLES; t++)
        for (const sim_entry *e = TABLES[t]; e->address; e++)
            if (e->address == address) return returns_nothing && e->call_void ? e->call_void : e->call;
    return NULL;
}
sim_code sim_find(uint32_t address, int returns_nothing)
{
    sim_code f = sim_known(address, returns_nothing);
    if (!f) xrr_log("STUDIO the simulated player has no function at 0x%x", address);
    return f;                                     /* NULL traps; JavaScript then blocks that module (studio_fault) */
}

/* ----------------------------------- LEDs ----------------------------------- */
/* A LedStat as the player fills it on every refresh (layout: xrr_leds.c, stemctl.c). */
static void led_on(unsigned id, unsigned channel)
{
    unsigned used = ((uint16_t *)g_ls)[2];
    if (used >= LEDSTAT_MAX_RECS) return;
    uint32_t *r = (uint32_t *)(g_ls_records + 44 * used);
    memset(r, 0, 44);
    r[0] = id; r[1] = channel; r[4] = 1;
    ((uint16_t *)g_ls)[2] = (uint16_t)(used + 1);
    g_ls_index[4 * id + (channel ? channel - 1 : 0)] = (uint16_t)(used + 1);
}
/* The pads' own lights, from JavaScript: 2 bits for each pad, 0 off, 1 on, 2 blinking. */
static int g_pads[2];
EXPORT(studio_pads) void studio_pads(int d, int lights) { if (d == 0 || d == 1) g_pads[d] = lights; }
static void f_player_led(void *player, void *ls)
{
    (void)ls;
    int d = U8(player, UIP_CH) - 1, mode = sim_decks[d].pad_mode;
    led_on(mode <= 1 ? LED_HOTCUE : mode == 2 ? LED_BEATLOOP : mode == 3 ? LED_SLIPLOOP : LED_BEATJUMP, (unsigned)d + 1);
    for (unsigned p = 0; p < 4; p++) {
        unsigned state = (unsigned)g_pads[d] >> (2 * p) & 3;
        if (!state) continue;
        led_on(LED_PAD1 + p, (unsigned)d + 1);
        uint32_t *r = (uint32_t *)(g_ls_records + 44 * (((uint16_t *)g_ls)[2] - 1));
        r[4] = state; r[7] = state == 2 ? 250 : 0; r[10] = 0xffffff;
    }
}
/* The lamps of the top row and of the sources, as the player's ModeIndicator has them (rr108.h, A_MODE_IND) */
#define MODE_WORD(i) (((volatile uint32_t *)(uintptr_t)MODE_LED)[i])
#define SCREEN_(offset) (*(volatile uint32_t *)(uintptr_t)(UI_BROWSE + (offset)))
static void f_mode_ind(void)
{
    const uint32_t at = SCREEN_(0), from = SCREEN_(UIB_DEVICE);
    for (int i = MODE_LED_REKORDBOX; i <= MODE_LED_MENU; i++) MODE_WORD(i) = 0;
    if (at == UIB_MODE_LIST) { MODE_WORD(MODE_LED_BROWSE) = 1; MODE_WORD(from == 2 ? MODE_LED_USB2 : MODE_LED_USB1) = 1; }
    if (at == UIB_MODE_TAGS) MODE_WORD(MODE_LED_TAGLIST) = 1;
    if (at == UIB_MODE_DETAILS) MODE_WORD(MODE_LED_INFO) = 1;
    if (at == UIB_MODE_UTILITY || SCREEN_(UIB_MENU)) MODE_WORD(MODE_LED_MENU) = 1;
}
static void mode_lamps(void)                      /* ui::BrowseUiIfDpl::onLedStatAsked 0x2af6f4, without the blinking */
{
    static const uint8_t LAMP[][2] = { { 32, 0 }, { 31, 0 }, { 30, 1 }, { 30, 2 }, { 33, 0 }, { 34, 0 }, { 35, 0 }, { 36, 0 } };
    void *hook;
    if (sim_hook_at(A_MODE_IND, &hook)) ((void (*)(void))hook)(); else f_mode_ind();
    for (int i = 0; i < 8; i++) if (MODE_WORD(MODE_LED_REKORDBOX + i)) led_on(LAMP[i][0], LAMP[i][1]);
}
typedef void (*led_fn)(void *object, void *ls);
static void leds(long now)
{
    memset(g_ls_index, 0, sizeof g_ls_index);
    g_ls[0] = (uint32_t)now; ((uint16_t *)g_ls)[2] = 0; g_ls[2] = ADDR(g_ls_records);
    ((uint16_t *)g_ls)[6] = 59; ((uint16_t *)g_ls)[7] = 4; g_ls[4] = ADDR(g_ls_index);
    SLOT(led_fn, MX_SLOT_LED)(sim_mx, g_ls);
    mode_lamps();
    for (int d = 0; d < 2; d++) SLOT(led_fn, UIP_SLOT_LED)(g_ui_player[d], g_ls);
    void *hook; if (sim_hook_at(LEDSTAT_UPDATE_SITE, &hook)) ((void (*)(void *, void *))hook)(g_ls, g_ls);
}
void sim_mixer_leds(int active);
void sim_mixer_leds(int active)                   /* stock: the running Color FX's button is lit */
{
    static const unsigned ID[5] = { 0, LED_CFX_FILTER, LED_CFX_NOISE, LED_CFX_DUBECHO, LED_CFX_PITCH };
    for (int t = 1; t < 5; t++) { led_on(ID[t], 0); if (t != active) ((uint32_t *)(g_ls_records + 44 * (((uint16_t *)g_ls)[2] - 1)))[4] = 0; }
}
/* An LED's state: -1 not set by anyone, 0 off, 1 on, 2 blinking, with the blink period in ms << 8. channel 0 = mixer. */
EXPORT(studio_led) int studio_led(unsigned id, unsigned channel)
{
    if (id >= 59 || channel > 2) return 0;
    unsigned at = g_ls_index[4 * id + (channel ? channel - 1 : 0)];
    if (!at) return -1;
    const uint32_t *r = (const uint32_t *)(g_ls_records + 44 * (at - 1));
    return (int)(r[4] | r[7] << 8);
}

/* The colour somebody gave it, 0xRRGGBB; 0 = none of its own. */
EXPORT(studio_led_rgb) int studio_led_rgb(unsigned id, unsigned channel)
{
    unsigned at = id < 59 && channel <= 2 ? g_ls_index[4 * id + (channel ? channel - 1 : 0)] : 0;
    if (!at) return 0;
    const uint8_t *c = (const uint8_t *)(g_ls_records + 44 * (at - 1)) + 40;
    return c[0] << 16 | c[1] << 8 | c[2];
}

/* ------------------------------- which screen -------------------------------- */
/* The stock screens Studio knows of but does not draw, and which key goes where: CODE, from the player's own handlers (UiKey_Browse
 * 0xed74c, _TagList 0xedcec, _Info 0xed548, _Menu 0xed1a0, _Back 0xedf8c, _Usb1 0xede24; numbers of the screens: rr108.h UIB_MODE_).
 * None of them asks whether SHIFT is held. BACK goes up a folder in the lists and does nothing at the top; on the PLAY screen it
 * OPENS the list. That a track loaded from the list brings the PLAY screen is an ESTIMATE.
 * studio_stock_slow: a screen comes that many ms after its key, as on the player, where another thread builds it. */
enum { PLAY, BROWSE, TAG_LIST, INFO, UTILITY };
static int g_screen, g_menu, g_folder, g_before, g_slow, g_next = -1; static long g_next_at;
EXPORT(studio_stock_slow) void studio_stock_slow(int ms) { g_slow = ms; }
static void show_now(int s)
{
    static const uint8_t MODE[] = { 1, 2, 3, 4, 6 };
    if (g_screen != s) { g_folder = s == BROWSE || s == TAG_LIST ? 3 : 0; if (s == UTILITY) g_before = g_screen; }
    g_screen = s; g_menu = 0; g_next = -1;
    if (s == BROWSE) sim_stock_list(8, 2, 0, 0);
    POKE(UI_BROWSE, MODE[s]); POKE(UI_BROWSE + 0x14, 0);
    POKE(UI_BROWSE + 0x24, s == INFO);                                        /* browse.c: track details shown */
    static const uint32_t C[][3] = { DBS_CODE };
    for (unsigned i = 0; i < sizeof C / sizeof *C; i++) CHECKED(C[i][0], C[i][1], C[i][2]);
}
static void show_screen(int s) { if (g_slow) { g_next = s; g_next_at = xrr_now_ms() + g_slow; } else show_now(s); }
static void stock_menu(int on) { g_menu = on; POKE(UI_BROWSE + 0x14, (uint32_t)on); }
static void screen_tick(void) { if (g_next >= 0 && xrr_now_ms() >= g_next_at) show_now(g_next); }
static int g_says[3], g_box;                      /* studio_says, below */
static int asks(void) { return g_box || (g_says[0] && (g_says[0] < 200 || g_says[0] > 211)); }      /* the box in the middle: BACK is its answer */
void sim_screen_key(unsigned id, unsigned op)
{
    static int held, done;
    if (id == RRP_KEY_BACK && asks()) { done = 1; return; }
    int at = g_screen, list = at == BROWSE || at == TAG_LIST;
    if (id == RRP_KEY_MENU) {
        if (op == RRP_OP_HOLD) { held = 1; show_screen(UTILITY); }
        if (op == RRP_OP_DOWN) { held = 0; if (at == UTILITY) { held = 1; show_screen(g_before); } }
        if (op == RRP_OP_UP && !held) stock_menu(!g_menu);
    }
    else if (id == RRP_KEY_BROWSE && op == RRP_OP_UP) show_screen(at == BROWSE ? PLAY : BROWSE);
    else if (id == RRP_KEY_TAGLIST && op == RRP_OP_DOWN) show_screen(at == TAG_LIST ? PLAY : TAG_LIST);
    else if (id == RRP_KEY_INFO && op == RRP_OP_DOWN) { if (!list) show_screen(at == INFO ? PLAY : INFO); }
    else if ((id == 0x0203u || id == 0x0204u) && op == RRP_OP_DOWN) show_screen(BROWSE);      /* USB1, USB2 */
    else if (id == RRP_KEY_BACK && op == RRP_OP_DOWN) { done = at == PLAY && !g_menu; if (done) show_screen(BROWSE); }      /* on the press: *seen* on a unit */
    else if (id == RRP_KEY_BACK && op == RRP_OP_UP && !done) {
        if (g_menu) stock_menu(0);
        else if (list && g_folder) g_folder--;
    }
    else if (id == RRP_KEY_LOAD && op == RRP_OP_DOWN && list) show_screen(PLAY);
}
EXPORT(studio_stock_screen) int studio_stock_screen(void) { return g_screen; }
EXPORT(studio_stock_menu) int studio_stock_menu(void) { return g_menu; }
int xrr_screen_keys(void) __attribute__((weak));
int xrr_key_alone(unsigned id) __attribute__((weak));
EXPORT(studio_key_alone) int studio_key_alone(int id) { return xrr_key_alone && xrr_key_alone((unsigned)id); }      /* 1 = this key alone is ours: Menu > Screens */
EXPORT(studio_screen_keys) int studio_screen_keys(void) { return xrr_screen_keys && xrr_screen_keys(); }       /* 1 = MENU alone is ours */
int xrr_cdjview_lent(void) __attribute__((weak));
EXPORT(studio_lent) int studio_lent(void) { return xrr_cdjview_lent && xrr_cdjview_lent(); }      /* a game or the demo has the screen */
/* platform/stockui.h: the simulated player has no warnings or errors of its own; studio_says puts one up (what: 0 over the
 * whole screen, in the bar along the top for 200 to 211 and else in the box in the middle; 1 / 2 over that deck; 3 the box and 4 the
 * bar, whatever the number; number: the player's, 0 = gone). As on the player the bar and the box can be there both. */
EXPORT(studio_says) void studio_says(int what, int number)
{
    if (what == 3) g_box = number;
    else if (what == 4) g_says[0] = number;
    else if (what) { if (what > 0 && what < 3) g_says[what] = number; }
    else if (!number) g_says[0] = g_box = 0;
    else if (number >= 200 && number <= 211) g_says[0] = number;
    else g_box = number;
}
/* For Auto screen off: the browser has no light to dim, the black picture is the real one */
const char *__wrap_xrr_saver_no(void);      /* mods/pmwatch asks the player's own classes, which are not here */
const char *__wrap_xrr_saver_no(void) { return sim_decks[0].playing || sim_decks[1].playing ? "a deck plays, loads or is held" : NULL; }
static int g_light;                         /* the screen saver's step; 0 = as the player has it */
int rrp_light(int step) { g_light = step; return 0; }
EXPORT(studio_light) int studio_light(void) { return g_light; }
int rrp_saver_look(struct rrp_saver *s) { s->runs = 0; s->may = !__wrap_xrr_saver_no(); return 0; }
int rrp_stock_message(void), rrp_stock_line(void), rrp_stock_box(void), rrp_stock_deck_message(int deck), rrp_stock_play_screen(void);
int rrp_stock_line(void) { return g_says[0]; }
int rrp_stock_box(void) { return g_box; }
int rrp_stock_message(void) { return g_says[0] ? g_says[0] : g_box; }
int rrp_stock_deck_message(int deck) { return deck == 0 || deck == 1 ? g_says[1 + deck] : -1; }
int rrp_stock_play_screen(void) { return g_screen == PLAY && !g_menu; }
static int sim_active;                     /* DECK 1/2, LOAD and a track search change it (sim/engine.js) */
EXPORT(studio_active_deck) void studio_active_deck(int d) { sim_active = d == 1; }
int rrp_stock_active_deck(void);
int rrp_stock_active_deck(void) { return sim_active; }
const char *rrp_stock_elsewhere(void), *rrp_stock_elsewhere_but(int (*told)(int box, int msg));
const char *rrp_stock_elsewhere_but(int (*told)(int box, int msg))
{
    if ((g_says[0] && !(told && told(0, g_says[0]))) || (g_box && !(told && told(1, g_box)))) return "the player shows a message";
    return g_screen == PLAY && !g_menu && !g_menu ? NULL : "another screen is up";
}
const char *rrp_stock_elsewhere(void) { return rrp_stock_elsewhere_but(NULL); }
int rrp_stock_screen(void), rrp_stock_menu(void), rrp_stock_home(void);
int rrp_stock_screen(void) { return (int)*(volatile uint32_t *)(uintptr_t)UI_BROWSE; }
int rrp_stock_menu(void) { return g_menu; }
int rrp_stock_home(void) { if (g_screen == PLAY) return 0; show_screen(PLAY); return 1; }
/* platform/stockkey.h: what the player's own key would do (UTILITY 0, its list 1, GRID ADJUST 2: a held knob on the PLAY screen) */
static int g_adjust;
int rrp_stock_can_open(int what), rrp_stock_open(int what), rrp_stock_grid(void);
int rrp_stock_grid(void) { return g_adjust; }
int rrp_stock_grid_ready(void), rrp_stock_grid_by(int deck, int ms);      /* the grid does not move in Studio: Grid check says what to press by hand */
int rrp_stock_grid_ready(void) { return 0; }
int rrp_stock_grid_by(int deck, int ms) { (void)deck; (void)ms; return -1; }
int rrp_stock_can_open(int what) { return what == 0 ? g_screen != UTILITY : what == 1 ? g_screen != BROWSE : g_screen == PLAY && !g_menu && !g_adjust && (sim_decks[0].load_state == 18 || sim_decks[1].load_state == 18); }
int rrp_stock_open(int what)
{
    if (!rrp_stock_can_open(what)) return -1;
    if (what == 2) g_adjust = 1; else show_screen(what ? BROWSE : UTILITY);
    return 0;
}
EXPORT(studio_stock_grid) int studio_stock_grid(void) { return g_adjust; }

/* ---------------------------------- frames ---------------------------------- */
static void deck_objects(int d)
{
    sim_deck *s = &sim_decks[d];
    if (s->load_state == 7 && xrr_now_ms() - s->load_at >= LOAD_MS) { s->load_state = 18; write_record(d); }
    AT(g_stat[d], PS_MODE) = s->playing ? 2 : 4;
    AT(g_stat[d], PS_MODE + 4) = (uint32_t)s->total_ms; AT(g_stat[d], PS_MODE + 8) = (uint32_t)s->ms;
}
void sim_frames(long now)
{
    static long last_frame;
    screen_tick();
    for (int d = 0; d < 2; d++) deck_objects(d);
    sim_fx_tick();
    leds(now);
    if (now - last_frame < 50) return;             /* the GUI draws 20 frames a second (rr108.h, gui_task) */
    last_frame = now;
    if (g_screen == PLAY) sim_play_frame();
    void *hook;
    if (sim_hook_at(GT_DRAW_SITE, &hook)) ((void (*)(uint32_t, uint32_t))hook)(0, 0); else f_draw(0);
    if (sim_hook_at(KEYS_FRAME_SITE, &hook)) ((uint32_t (*)(uint32_t, uint32_t, uint32_t, uint32_t))hook)(0, 0, 0, 0);
}

/* --------------------------------- exports ---------------------------------- */
/* JavaScript's deck state, before each key and each pass. pad_mode: 0 hot cue,
 * 2 beat loop, 3 slip loop, 4 beat jump (PlayerInnards); pages 0 or 1. */
EXPORT(studio_deck) void studio_deck(int d, int playing, double ms, double total_ms, double bpm, int loop, int pad_mode, int jump_page, int loop_page, int slipping)
{
    if (d < 0 || d > 1) return;
    sim_deck *s = &sim_decks[d];
    s->playing = playing; s->ms = (long)ms; s->total_ms = (long)total_ms; s->bpm_x100 = (int)(bpm * 100 + 0.5);
    s->loop = loop; s->slipping = slipping;
    s->pad_mode = pad_mode; s->jump_page = jump_page; s->loop_page = loop_page;
    AT(g_innards[d], PI_PADMODE) = (uint32_t)pad_mode;
    U8(g_innards[d], PI_PAGE_BEATLOOP) = (uint8_t)loop_page; U8(g_innards[d], PI_PAGE_BEATJUMP) = (uint8_t)jump_page;
    deck_objects(d);
}
/* What the player's screen says about the deck (rr108.h PS_*, decks.c rrp_deck_status). flags: 1 master
 * tempo, 2 quantize, 4 sync, 8 tempo master. The loop that runs, in ms, or out <= in; hot cues in ms, -1 = not set. */
EXPORT(studio_deck_status) void studio_deck_status(int d, int range, int flags, double in_ms, double out_ms, int beats_num, int beats_den)
{
    if (d < 0 || d > 1) return;
    uint8_t *p = (uint8_t *)g_stat[d];
    int loop = out_ms > in_ms;
    p[PS_RANGE] = (uint8_t)range;
#ifdef PS_TEMPO_CODE
    AT(g_stat[d], PS_BPM) = sim_decks[d].bpm_x100 ? (uint32_t)sim_decks[d].bpm_x100 + PS_BPM_MORE : PE_BPM_NONE;
    AT(g_stat[d], PS_BPM_OWN) = sim_decks[d].track_bpm_x100 ? (uint32_t)sim_decks[d].track_bpm_x100 + PS_BPM_MORE : PE_BPM_NONE;
#endif
    p[PS_FLAGS] = (uint8_t)((p[PS_FLAGS] & ~PS_MT_BIT) | (flags & 1 ? PS_MT_BIT : 0));
    p[PS_FLAGS + 1] = loop ? PS_LOOP_BIT : 0;
    p[PS_FLAGS + 2] = (uint8_t)((flags & 2 ? PS_Q_BIT : 0) | (flags & 4 ? PS_SYNC_BIT : 0) | (flags & 8 ? PS_MASTER_BIT : 0));
    p[PS_BEATS] = (uint8_t)(loop ? beats_num : 0); p[PS_BEATS + 2] = (uint8_t)beats_den;
    AT(g_stat[d], PS_CUE_INOUT) = loop ? (uint32_t)in_ms : 0; AT(g_stat[d], PS_CUE_INOUT + 4) = loop ? (uint32_t)out_ms : 0;
}
#ifdef VC_CODE
/* TIME MODE (elapsed: 1 = the time counts up) and the memory cues of the player's screen (rr108.h "views"), the first at n = 0; ms < 0 = none */
EXPORT(studio_deck_time) void studio_deck_time(int d, int elapsed) { if (d == 0 || d == 1) *setting(VC_SET_TIME + d) = elapsed ? VC_TIME_REMAIN - 1 : VC_TIME_REMAIN; }
EXPORT(studio_deck_memory) void studio_deck_memory(int d, int n, double ms)
{
    if (d < 0 || d > 1 || n < 0 || n >= VC_CUES) return;
    uint32_t at = A_VC_TABLE + VC_DECK * (uint32_t)d + VC_MEMORY + 16u * (uint32_t)n;
    POKE(at + 4, ms < 0 ? 0 : VC_SET); POKE(at + 8, ms < 0 ? 0 : (uint32_t)ms); POKE(A_VC_LENGTH + 4u * (uint32_t)d, (uint32_t)sim_decks[d].total_ms);
}
#endif
/* Where the track would be while it slips, in ms; -1 = it does not. */
EXPORT(studio_deck_slip) void studio_deck_slip(int d, double ms)
{
    if (d < 0 || d > 1) return;
    uint8_t *p = (uint8_t *)g_stat[d];
    p[PS_SLIP_BYTE] = (uint8_t)((p[PS_SLIP_BYTE] & ~PS_SLIP_BIT) | (ms >= 0 ? PS_SLIP_BIT : 0));
    AT(g_stat[d], PS_SLIP_TIME) = ms >= 0 ? (uint32_t)ms : 0;
}
#ifdef PI_BANK_HOTCUE
EXPORT(studio_deck_bank) void studio_deck_bank(int d, int second) { if (d == 0 || d == 1) U8(g_innards[d], PI_BANK_HOTCUE) = (uint8_t)second; }      /* the pads are hot cues 5 to 8 */
#endif
EXPORT(studio_deck_hot) void studio_deck_hot(int d, int n, double ms)
{
    if (d < 0 || d > 1 || n < 0 || n > 7) return;
    uint8_t *h = (uint8_t *)g_stat[d] + PS_HOT + PS_HOT_N * n;
    AT(g_stat[d], PS_HOT + PS_HOT_N * n + 4) = ms < 0 ? PS_NO_TIME : (uint32_t)ms; AT(g_stat[d], PS_HOT + PS_HOT_N * n + 8) = PS_NO_TIME;
#ifdef CUE_START
    AT(g_cues[d][n + 1], CUE_START) = ms < 0 ? ~0u : (uint32_t)SAMPLES(ms);
#endif
    h[48] = 40; h[49] = 226; h[50] = 20;                         /* the player's green for a cue without a colour: an ESTIMATE */
}
/* The track on the deck: its BPM without the slider, its beat grid (a steady one: every sample track has
 * a fixed tempo) and the deck's CUE point in ms (-1 none), which the deck's reader has buffered. */
EXPORT(studio_deck_track) void studio_deck_track(int d, double bpm, double first_beat_ms, double cue_ms)
{
    if (d < 0 || d > 1) return;
    sim_deck *s = &sim_decks[d];
    int x100 = (int)(bpm * 100 + 0.5);
    s->cue_ms = (long)cue_ms;
    AT(g_reader_owner[d], PCMR_CUE_STATE) = cue_ms >= 0 ? PCMR_CUE_READY : 0;
    AT(g_reader_owner[d], PCMR_CUE_POS) = cue_ms >= 0 ? (uint32_t)SAMPLES(cue_ms) : 0;
    static struct { double bpm, first; long total; } built[2];
    if (built[d].bpm == bpm && built[d].first == first_beat_ms && built[d].total == s->total_ms) return;
    built[d].bpm = bpm; built[d].first = first_beat_ms; built[d].total = s->total_ms;
    s->track_bpm_x100 = x100;
    uint32_t n = 0, room = sizeof g_beats[0] / 8;
    for (double ms = first_beat_ms; bpm > 0 && n < room && ms < s->total_ms; n++, ms = first_beat_ms + n * 60000.0 / bpm) {
        g_beats[d][2 * n] = (uint32_t)x100 << 16 | (n & 3) + 1;     /* +0: beat of the bar, 1 = the red one; +2: BPM x 100 */
        g_beats[d][2 * n + 1] = (uint32_t)(ms + 0.5);
    }
    AT(g_grid[d], 0) = n > 1; AT(g_grid[d], BP_OFFSET) = 0;
    AT(g_grid[d], BP_BEATS) = ADDR(g_beats[d]); AT(g_grid[d], BP_BEATS + 4) = ADDR(g_beats[d]) + 8 * n;
}
EXPORT(studio_master_deck) void studio_master_deck(int d) { sim_master = d == 1; }
/* A track put on a deck without the browser: state 18 loaded, 1 empty. */
EXPORT(studio_deck_load) void studio_deck_load(int d, uint32_t state, int kind, uint32_t id) { if (d == 0 || d == 1) sim_load(d, state, kind, id); }
/* PlayerInnards as a module left it: stemctl puts the pad mode back after a long press. */
EXPORT(studio_deck_pad_mode) int studio_deck_pad_mode(int d) { return d == 0 || d == 1 ? (int)(AT(g_innards[d], PI_PADMODE) | (uint32_t)U8(g_innards[d], PI_PAGE_BEATLOOP) << 8) : 0; }
/* What the modules set on the deck: 0 slip mode, 1 reverse, 2 brake value, 3 brake on touch, 4 on release. */
EXPORT(studio_deck_state) int studio_deck_state(int d, int what)
{
    const sim_deck *s = &sim_decks[d == 1];
    const int v[5] = { s->slip, s->reverse, s->vsa, s->vsa_touch, s->vsa_release };
    return what >= 0 && what < 5 ? v[what] : 0;
}
/* Slip reverse ends by itself after 8 beats (slip.c). */
EXPORT(studio_deck_end_reverse) void studio_deck_end_reverse(int d) { sim_decks[d == 1].reverse = 0; }
/* The key text the play screen draws for a deck (keys.c may have changed it). */
EXPORT(studio_deck_key) const char *studio_deck_key(int d)
{
    static char out[16];
    const uint8_t *rec = (const uint8_t *)(uintptr_t)(KEYS_GUI_REC + (uint32_t)(d == 1) * KEYS_REC_N);
    const uint16_t *w = (const uint16_t *)(const void *)(rec + 34);
    int i = 0;
    for (; i < 15 && i < rec[32]; i++) out[i] = (char)w[i];
    out[i] = 0;
    return out;
}

/* prof.c counts the player's audio writes; Studio has none. Headroom then measures the rest (sample values, host.c).
 * Weak: glue/tests.c answers for the small tests of the Tests page */
struct xrr_prof_count;
int xrr_prof_start(void);
__attribute__((weak)) int xrr_prof_start(void) { return -1; }
void xrr_prof_count(struct xrr_prof_count *o);
__attribute__((weak)) void xrr_prof_count(struct xrr_prof_count *o) { (void)o; }
