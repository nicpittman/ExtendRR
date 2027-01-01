/* Look inside and the terminal in Studio: there is no player to look into, so this one is made up. A few folders and short texts, the
 * threads with shares like those measured on a unit, and ExtendRR' own log, which is the real one of this simulation (host.c).
 * The names stand in brackets: generate.mjs then makes no second stand-in of them, which would not know the struct.
 * (Included at the end of li_page.c.) */
#include <fcntl.h>
#include <unistd.h>
#include "../../../source/src/mods/terminal/term.h"
#undef W
#undef H

#define STICK "/media/usb1/sample"
#define HOME  "/dev/shm/extendrr"
/* A small script of the kind that a system starts when a stick goes in. Made up, as all of this */
static const char SCRIPT[] = "#!/bin/sh\n#\n# Studio: this is made up. It is called with one word, the kind of thing that came or went.\n#\n\nLOG=/tmp/sticks.log\n\nsay() {\n\techo \"$1: $2\" >> $LOG\n}\n\nif [ $# -lt 1 ]; then\n\tsay \"nothing\" \"called without a word\"\n\texit 1\nfi\n\ncase \"$1\" in\nusb)\n\tif [ \"$ACTION\" = add ]; then\n\t\tsay usb \"a stick went in\"\n\telif [ \"$ACTION\" = remove ]; then\n\t\tsay usb \"a stick came out\"\n\tfi\n\t;;\nscsi)\n\tsay scsi \"a disk, at $DEVPATH\"\n\t;;\n*)\n\tsay \"$1\" \"nobody asked for this one, and the line about it is so long that it does not fit on the screen of the player and goes on in the next row\"\n\t;;\nesac\n\nfor I in /etc/hotplug.d/$1/*; do\n\tif [ -f $I ]; then\n\t\t$I $1\n\tfi\ndone\n\nexit 0\n";
static const struct { const char *path, *text; } MADE_UP[] = {      /* text NULL: a folder; "@": a link; "#": bytes; "$": a sound, "%": the library of rekordbox, "&": its analysis of a song, "^": a picture */
    { "/bin", 0 }, { "/dev", 0 }, { "/dev/fb1", "!" }, { "/dev/shm", 0 }, { HOME, 0 }, { "/etc", 0 }, { "/etc/hostname", "studio\n" }, { "/etc/hotplug.d", 0 }, { "/etc/hotplug.d/default", 0 }, { "/etc/hotplug.d/default/default.hotplug", SCRIPT }, { "/etc/init", "@hotplug.d/default" },
    { "/etc/readme.txt", "This player is made up: Studio shows it so that you can try\nLook inside and the terminal without one.\n" },
    { "/media", 0 }, { "/media/usb1", 0 }, { "/media/usb2", 0 }, { "/media/usb3", 0 }, { "/media/usb4", 0 }, { "/proc", 0 }, { "/proc/version", "Linux version 3.0.101 (made up by Studio)\n" }, { "/sys", 0 }, { "/tmp", "@/dev/shm" }, { "/usr", 0 },
    { HOME "/ExtendRR.txt", "# Studio: the settings are in the panel beside the player\nrrfx = on\n" }, { HOME "/extendrr.log", "" }, { HOME "/fb1.raw", "#" },
    { STICK, 0 }, { STICK "/Contents", 0 }, { STICK "/Contents/First sample.wav", "$" }, { STICK "/Contents/Second sample.wav", "$" }, { STICK "/Contents/Deeper", 0 }, { STICK "/Contents/Deeper/And deeper", 0 }, { STICK "/Contents/Deeper/And deeper/found.txt", "You found it: three folders down.\nPUSH in here brings grep, tail and cat.\n" }, { STICK "/PIONEER", 0 }, { STICK "/PIONEER/rekordbox", 0 }, { STICK "/PIONEER/USBANLZ", 0 }, { STICK "/PIONEER/USBANLZ/ANLZ0000.EXT", "&" }, { STICK "/PIONEER/rekordbox/export.pdb", "%" },
    { STICK "/ExtendRR_LOG", 0 }, { STICK "/ExtendRR_LOG/terminal-1.txt", "ExtendRR: a text that was saved before\n" }, { STICK "/ExtendRR_LOG/screenshots", 0 }, { STICK "/ExtendRR_LOG/screenshots/shot-1.png", "^" },
    { STICK "/ExtendRR.txt", "# The settings of ExtendRR, on the stick\nrrfx = on\nterminal = on\n" }, { STICK "/notes.txt", "Set list\n1. slow\n2. faster\n3. too fast\n" },
};
#define N_MADE ((int)(sizeof MADE_UP / sizeof *MADE_UP))
static const struct { int tid, core, share, prio; const char *name; } THREAD[] = {      /* share: of a thousand */
    { 612, 0, 0, 0, "rbp" }, { 655, 0, 520, 45, "gui_task" }, { 661, 1, 190, 90, "JuceALSA" }, { 648, 0, 12, 50, "UiMain" }, { 650, 0, 31, 40, "Ui_CycleTask" }, { 690, 1, 90, 60, "FGPR:1" }, { 691, 1, 0, 60, "FGPR:2" },
    { 670, 1, 22, 55, "PcmReader:0" }, { 671, 1, 0, 55, "PcmReader:1" }, { 640, 0, 2, 30, "DBSMain_Tsk" }, { 701, 0, 9, 0, "xrr-menu" }, { 702, 1, 4, 0, "xrr-brw" }, { 703, 1, 1, 0, "xrr-mem" } };
static struct { int new_, what; uint32_t at; char path[LI_PATH]; } g_ask;

int (li_ask)(int what, const char *path, uint32_t at) { g_ask.new_ = 1; g_ask.what = what; g_ask.at = at; snprintf(g_ask.path, sizeof g_ask.path, "%s", path); return 0; }
long (li_waits)(int *deck) { *deck = 0; return g_ask.new_; }
void (li_forget)(void) { g_ask.new_ = 0; }
void (li_leave)(void) { g_ask.new_ = 0; }

#define ANLZ_SIZE 69206
#define SOUND_SIZE (44 + 44100 * 4 * 215)        /* a made-up song: 3:35 */
static int64_t made_size(const char *t) { return !t ? 0 : t[0] && t[1] ? (int64_t)strlen(t) : *t == '#' ? 48128 : *t == '%' ? 192512 : *t == '&' ? ANLZ_SIZE : *t == '^' ? 81976 : *t == '$' ? SOUND_SIZE : (int64_t)strlen(t); }
static void made_list(struct li_answer *a, int sizes, int sticks)
{
    size_t n = strlen(a->path), used = 0; int there = n == 1;
    if (sizes && !strncmp(a->path, STICK, sizeof STICK - 1)) { a->disk = 62100000000ll; a->room = 38400000000ll; }
    for (int pass = 0; pass < 2; pass++) for (int i = 0; i < N_MADE; i++) {      /* folders first */
        const char *p = MADE_UP[i].path, *t = MADE_UP[i].text;
        there |= !strcmp(p, a->path) && !t;
        if ((pass == 0) != (t == 0) || strncmp(p, a->path, n) || (n > 1 && p[n] != '/')) continue;
        p += n > 1 ? n + 1 : 1;
        if (!*p || strchr(p, '/')) continue;
        if (sticks && !strncmp(p, "usb", 3) && p[3] > '2') continue;      /* as li_read.c: two sockets */
        a->text[used] = (char)(!t ? LT_DIR : *t == '@' ? LT_LINK : *t == '!' ? LT_OTHER : LT_FILE);
        strcpy(a->text + used + 1, p); a->name[a->n] = (uint32_t)used + 1; used += strlen(p) + 2;
        if (sizes) { a->st[a->n].size = made_size(t); a->st[a->n].mtime = 1798106400u; a->nst++; }
        if (sticks) { a->st[a->n].size = !strcmp(p, "usb1"); a->nst++; }
        a->all = ++a->n;
    }
    for (int i = 0; sizes && i < a->n; i++) for (int k = 0; k < N_MADE; k++) {      /* where the links go, as li_read.c says it */
        const char *p = strrchr(MADE_UP[k].path, '/');
        if (li_type(a, i) != LT_LINK || !MADE_UP[k].text || MADE_UP[k].text[0] != '@' || strcmp(p + 1, li_name(a, i))) continue;
        strcpy(a->text + used, MADE_UP[k].text + 1); a->st[i].size = (int64_t)used; used += strlen(MADE_UP[k].text);
    }
    if (!there) a->word = LI_GONE;
}
/* One byte of a made-up file, wherever it is */
static uint8_t made_byte(char kind, uint32_t at)
{
    static const uint32_t PDB[] = { 0, 4096, 20 };
    static const uint32_t W32[] = { 0x46464952, SOUND_SIZE - 8, 0x45564157, 0x20746d66, 16, 0x20001, 44100, 176400, 0x100004, 0x61746164, SOUND_SIZE - 44 };      /* WAV, 44.1 kHz, 16 bit, stereo; the numbers least byte first */
    static const struct { const char *id; uint32_t len; } PART[] = { { "PMAI", 28 }, { "PPTH", 90 }, { "PQTZ", 3664 }, { "PWAV", 420 }, { "PCOB", 24 }, { "PCO2", 140 }, { "PSSI", 320 }, { "PWV5", 64520 } };
    if (kind == '%') return at < sizeof PDB ? ((const uint8_t *)PDB)[at] : at % 4096 < 40 ? (uint8_t)(at / 4096) : 0;
    if (kind == '$') return at < sizeof W32 ? ((const uint8_t *)W32)[at] : (uint8_t)(at * 2654435761u >> 24);
    static const char PNG[] = "\x89PNG\r\n\x1a\n\0\0\0\rIHDR\0\0\3\x20\0\0\1\xe0\x08\2";
    if (kind == '^') return at < sizeof PNG ? (uint8_t)PNG[at] : (uint8_t)(at * 2654435761u >> 24);
    if (kind == '#') return (uint8_t)(at * 7);
    for (uint32_t i = 0, from = 0; i < sizeof PART / sizeof *PART; from += PART[i++].len) if (at < from + PART[i].len) {      /* an analysis of rekordbox: a name, two lengths, then what it is */
        uint32_t k = at - from, n = k < 8 ? (i ? 12 : 28) : i ? PART[i].len : ANLZ_SIZE;
        return k < 4 ? (uint8_t)PART[i].id[k] : k < 12 ? (uint8_t)(n >> (24 - k % 4 * 8)) : k < 16 ? 0 : i == 1 ? (uint8_t)(k % 2 ? 'a' + k / 2 % 26 : 0) : (uint8_t)(k * 2654435761u >> 26);
    }
    return 0;
}
static int made_get(void *who, uint32_t at, void *to, int n) { for (int i = 0; i < n; i++) ((uint8_t *)to)[i] = made_byte(*(const char *)who, at + (uint32_t)i); return n; }
static void made_file(struct li_answer *a, uint32_t at, int most, int parts)
{
    int i = 0, fd;
    while (i < N_MADE && strcmp(MADE_UP[i].path, a->path)) i++;
    if (i == N_MADE) { a->word = !strncmp(a->path, "/proc/", 6) ? LI_SYSTEM : LI_GONE; return; }
    const char *t = MADE_UP[i].text; uint32_t n;
    if (!t || *t == '!') { a->word = LI_SPECIAL; return; }
    if (*t == '@') { a->word = LI_IS_LINK; strcpy(a->text, t + 1); return; }
    a->mtime = 1798106400u;
    if (*t && !t[1] && strchr("#%$&^", *t)) {     /* no text: its bytes, and the parts the real reader would find in them */
        a->size = made_size(t); a->at = at; a->binary = 1;
        a->got = at >= a->size ? 0 : a->size - at > most ? most : (int)(a->size - at); a->end = at + (int64_t)a->got >= a->size;
        for (int k = 0; k < a->got; k++) a->text[k] = (char)made_byte(*t, at + (uint32_t)k);
        if (parts) a->parts = li_parts(made_get, (void *)t, a->size, a->part, LI_PARTS);
        return;
    }
    fd = *t ? -1 : open(XRR_LOG, O_RDONLY);
    n = fd < 0 ? (uint32_t)strlen(t) : (uint32_t)lseek(fd, 0, SEEK_END);
    if (at == LI_END) at = n > (uint32_t)most ? n - (uint32_t)most : 0;
    a->size = n; a->at = at; a->got = at >= n ? 0 : n - at > (uint32_t)most ? most : (int)(n - at); a->end = at + (uint32_t)a->got >= n;
    if (fd < 0) memcpy(a->text, t + at, (size_t)a->got); else { a->got = (int)pread(fd, a->text, (size_t)a->got, at); close(fd); }
}
static int made_stat(char *to, size_t n)         /* /proc/stat, of the same shares */
{
    unsigned long ms = (unsigned long)xrr_now_ms(), t = ms / 10, busy[2] = { 0, 0 };
    for (unsigned i = 0; i < sizeof THREAD / sizeof *THREAD; i++) busy[THREAD[i].core] += (unsigned long)((unsigned long long)ms * (unsigned)THREAD[i].share / 10000);
    return snprintf(to, n, "cpu  %lu 0 0 %lu 0 0 0 0\ncpu0 %lu 0 0 %lu 0 0 0 0\ncpu1 %lu 0 0 %lu 0 0 0 0\n", busy[0] + busy[1], 2 * t - busy[0] - busy[1], busy[0], t - busy[0], busy[1], t - busy[1]);
}
static void made_live(struct li_answer *a)
{
    unsigned long s = (unsigned long)xrr_now_ms() / 1000;
    char *to = a->text;
    made_stat(to + LV_STAT * LI_LIVE_EACH, LI_LIVE_EACH);
    snprintf(to + LV_LOAD * LI_LIVE_EACH, LI_LIVE_EACH, "0.92 0.88 0.85 2/88 1\n");
    snprintf(to + LV_UPTIME * LI_LIVE_EACH, LI_LIVE_EACH, "%lu.00 0.00\n", s);
    snprintf(to + LV_MEMINFO * LI_LIVE_EACH, LI_LIVE_EACH, "MemTotal:        508000 kB\nMemFree:           6100 kB\nBuffers:          9000 kB\nCached:         171000 kB\nShmem:           14000 kB\n");
    snprintf(to + LV_STATUS * LI_LIVE_EACH, LI_LIVE_EACH, "Name:\trbp\nVmRSS:\t  214000 kB\n");
    snprintf(to + LV_OWN * LI_LIVE_EACH, LI_LIVE_EACH, "Program: 2200 kB\nFixed: 5100 kB\nSum: 7300 kB\n");
}
static void made_sys(struct li_answer *a, uint32_t which)
{
    char *t = a->text; size_t n = LI_TEXT; int k = 0;
    if (which == LS_THREADS) {
        k = snprintf(t, n, "now %ld\n", xrr_now_ms()); k += made_stat(t + k, n - (size_t)k);
        for (unsigned i = 0; i < sizeof THREAD / sizeof *THREAD; i++)
            k += snprintf(t + k, n - (size_t)k, "%d\t%d\t%lu\tS\t%d\t%s\n", THREAD[i].tid, THREAD[i].core, (unsigned long)((unsigned long long)xrr_now_ms() * (unsigned)THREAD[i].share / 10000), THREAD[i].prio, THREAD[i].name);
    } else if (which == LS_PROCS) k = snprintf(t, n, "1\tS\t130\t620\tinit\n2\tS\t0\t0\tkthreadd\n90\tS\t12\t900\tudevd\n612\tS\t90000\t214000\trbp\n");
    else if (which == LS_DISKS) k = snprintf(t, n, "/dev/root\t/\text3\t250000\t61000\ntmpfs\t/dev/shm\ttmpfs\t254000\t240000\n/dev/sda1\t" STICK "\tvfat\t61000000\t24400000\n");
    else if (which == LS_MOUNTS) k = snprintf(t, n, "/dev/root / ext3 ro 0 0\nproc /proc proc rw 0 0\ntmpfs /dev/shm tmpfs rw 0 0\n/dev/sda1 " STICK " vfat rw,noatime 0 0\n");
    else k = snprintf(t, n, "<5>[    0.000000] Linux version 3.0.101 (made up by Studio)\n<6>[    2.114000] usb 1-1: new high speed USB device\n<4>[    2.410000] FAT: this line is a warning\n");
    a->got = k; a->end = 1;
}
int (li_take)(struct li_answer *out)
{
    if (!g_ask.new_) return 0;
    g_ask.new_ = 0;
    memset(out, 0, sizeof *out);
    out->what = g_ask.what; memcpy(out->path, g_ask.path, sizeof out->path);
    if (g_ask.what == LI_LIST) made_list(out, (g_ask.at & LI_SIZES) != 0, (g_ask.at & LI_STICKS) != 0);
    else if (g_ask.what == LI_FILE || g_ask.what == LI_FIRST) { made_file(out, g_ask.at, LI_CHUNK, g_ask.what == LI_FIRST); out->what = LI_FILE; }
    else if (g_ask.what == LI_LONG) made_file(out, g_ask.at, LI_LONG_CHUNK, 0);
    else if (g_ask.what == LI_LIVE) made_live(out);
    else if (g_ask.what == LI_SYS) made_sys(out, g_ask.at);
    return 1;
}
