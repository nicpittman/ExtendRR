/* host_hotcue.h -- ExtendRR: the decks, pads and hot cue records that host_gate_test.c and host_protect_test.c share.
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * Before this: P_NAME, the setting that p_on switches, and P_CODE, the module's own list of the player's words.
 */
enum { ENG = 0x20000, LIST = 0x21000, PLA = 0x22000, RD = 0x24000, REC = 0x26000, INN = 0x28000, DJ = 0x2a000 };      /* one of each per deck, 0x1000 apart */
static struct { int play, slip, stems, mode, bank, n, pad[4], pauses, sets, deaf, wait; long pos, cue[9]; unsigned track; } p[2];
static int p_on = 1, p_mods = 1, p_keys, p_lost; static unsigned p_bad_word;
static xrr_onkey_fn p_key;
int xrr_mods_on(void) { return p_mods; }
int xrr_cfg_on(const char *key, int def) { return !strcmp(key, P_NAME) ? p_on : def; }
int xrr_onkey_install(void) { return p_keys; }
void xrr_onkey_subscribe(xrr_onkey_fn fn) { p_key = fn; }
void *xrr_dj(void) { return (void *)(uintptr_t)(p_lost ? 1 : DJ); }
void sct_state(int d, int *on, unsigned *muted, int *byp) { *on = p[d].stems; *muted = 0; *byp = 0; }
int rrp_deck_innards(int d, uint32_t *ui, uint32_t *inn) { *ui = 1; *inn = INN + 0x1000 * (unsigned)d; return 0; }
int rrp_deck_rec(int d, uint32_t *st, int *kind, uint32_t *id) { *st = p[d].track ? 18 : 1; *kind = 2; *id = p[d].track; return 0; }
static int word_at(uint32_t a, unsigned *out)
{
    static const uint32_t A[][2] = { HC_CODE }, B[][2] = { P_CODE };
    for (unsigned i = 0; i < sizeof A / sizeof *A; i++) if (A[i][0] == a) { *out = (unsigned)A[i][1] ^ (a == p_bad_word); return 0; }
    for (unsigned i = 0; i < sizeof B / sizeof *B; i++) if (B[i][0] == a) { *out = (unsigned)B[i][1] ^ (a == p_bad_word); return 0; }
    if (a == PE_CELL) { *out = ENG; return 0; }
    if (a == ENG + PE_PLAYERS) { *out = LIST; return 0; }
    if (a == ENG + PE_PLAYERS + 4) { *out = LIST + 8; return 0; }
    for (unsigned d = 0; d < 2; d++) {
        if (a == LIST + 4 * d) { *out = PLA + 0x1000 * d; return 0; }
        if (a == PLA + 0x1000 * d) { *out = PLE_VTBL; return 0; }
        if (a == PLA + 0x1000 * d + PLAYER_PCMREADER) { *out = RD + 0x1000 * d; return 0; }
        if (a == RD + 0x1000 * d) { *out = PCMR_VTBL; return 0; }
        if (a == RD + 0x1000 * d + PCMR_CUES) { *out = REC + 0x1000 * d; return 0; }
        if (a >= REC + 0x1000 * d && a < REC + 0x1000 * d + 9 * 64 && (a - REC) % 64 == CUE_START) { *out = (unsigned)p[d].cue[(a - REC - 0x1000 * d) / 64]; return 0; }
        if (a == INN + 0x1000 * d + PI_PADMODE) { *out = (unsigned)p[d].mode; return 0; }
        if (a == INN + 0x1000 * d + PI_DJ) { *out = DJ; return 0; }
    }
    return -1;
}
int rrp_peek(uint32_t a, void *out, size_t n)      /* a word is 4 bytes, as on the player; the rest of the wider type here is 0 */
{
    unsigned w = 0;
    if (n == 1) { for (int d = 0; d < 2; d++) if (a == INN + 0x1000 * (unsigned)d + PI_BANK_HOTCUE) { *(uint8_t *)out = (uint8_t)p[d].bank; return 0; } return -1; }
    if (n != 4 || word_at(a, &w)) return -1;
    memcpy(out, &w, 4); return 0;
}
/* each word of both lists wrong once, each in its own process, as the first list is checked only once. 1 = every time refused, with one line */
static int each_word_refused(int (*init)(void), const char *own)
{
    static const uint32_t A[][2] = { HC_CODE }, B[][2] = { P_CODE };
    int na = (int)(sizeof A / sizeof *A), nb = (int)(sizeof B / sizeof *B), ok = 1;
    for (int i = 0; i < na + nb; i++) {
        fflush(stdout); pid_t c = fork();
        if (!c) { p_bad_word = (unsigned)(i < na ? A[i][0] : B[i - na][0]); _exit(init() == -1 && log_has(i < na ? "HOTCUE_REFUSED" : own) == 1 ? 0 : 1); }
        int st = 1; waitpid(c, &st, 0); ok &= st == 0;
    }
    return ok;
}
#define PAD(i) (RRP_KEY_PAD1 + (i))
#define DN(id, d) ev(id, d, RRP_OP_DOWN)
#define UP(id, d) ev(id, d, RRP_OP_UP)
