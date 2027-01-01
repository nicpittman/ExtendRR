/* harness_asleep.c -- ExtendRR asleep: the real watcher (extendrr_asleep.so) and then the real library, in the played player. Modes:
 *   asleep        both SHIFT wake it: the slot is the player's again, the library takes it, and every key reaches the player as it came, all the time
 *   asleep_held   as a control: the library comes while the watcher still has the slot. It must refuse, or the first mode would prove nothing
 * Part of ExtendRR. Copyright (C) 2026 Nic Pittman. License: GPL-3.0-or-later (see LICENSE). */
static uint8_t as_got[512][40]; static volatile int as_n;
static void as_player(const uint8_t *k) { memcpy(as_got[as_n % 512], k, 40); as_n++; }      /* what the player is given */
static uint32_t as_slot(void) { return W32(0x4771d4); }
static int as_lost;
static void as_key(unsigned id, unsigned ch, unsigned op, int v)      /* one key: once to the player, the same 40 bytes, and its answer comes back */
{
    typedef int (*okf)(void *, void *); uint8_t k[40], was[40]; int n = as_n;
    for (int i = 0; i < 40; i++) k[i] = (uint8_t)(i * 5 + id);
    k[8] = id & 0xff; k[9] = id >> 8; k[10] = (uint8_t)ch; k[11] = (uint8_t)op; memcpy(k + 12, &v, 4); memcpy(was, k, 40);
    int r = ((okf)(uintptr_t)as_slot())((void *)0x1234, k);
    if (r != 7 || as_n != n + 1 || memcmp(as_got[n % 512], was, 40) || memcmp(k, was, 40)) as_lost++;
}
static void as_some(void) { for (int i = 0; i < 20; i++) { as_key(0x4101, 1 + (i & 1), 0, 0); as_key(0x4101, 1 + (i & 1), 2, 0); as_key(0x4305, 1, 4, i); as_key(0x501d, 2, 5, i * 11); } }
static void as_both(int ms) { as_key(0x4103, 1, 0, 0); usleep(30000); as_key(0x4103, 2, 0, 0); usleep(ms * 1000); as_key(0x4103, 1, 2, 0); as_key(0x4103, 2, 2, 0); }
static int as_byte(int fd) { char c = 0; return read(fd, &c, 1) == 1 ? c : 0; }
static int asleep_mode(const char *mode)
{
    const int held = !strcmp(mode, "asleep_held");
    pf_setup(); cv_setup(); cv_mixer(1); W32(0x39f8820) = CV_ENTRY(0); cv_screen(0, 0); cv_cfg("off", "splash = explode\n");
    g_onkey_extra = as_player; sh_computer(0);
    mkdir("/dev/shm/extendrr", 0700); unlink("/dev/shm/extendrr/asleep.fifo"); mkfifo("/dev/shm/extendrr/asleep.fifo", 0600);
    int fd = open("/dev/shm/extendrr/asleep.fifo", O_RDONLY | O_NONBLOCK);
    CV(as_slot() == 0x2ef118 && fd >= 0, "AS1 the player's own value is in the key slot");
    as_some(); int before = as_n; CV(!as_lost, "AS2 80 keys to the player alone");
    if (!dlopen("./extendrr_asleep.so", RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    CV(as_slot() != 0x2ef118 && as_byte(fd) == 'h' && !as_byte(fd), "AS3 the watcher has taken its place and said so, once");
    as_some(); CV(!as_lost && as_n == before + 80 && !as_byte(fd), "AS4 80 keys while it waits: each one once, the same 40 bytes, the player's answer comes back");
    if (!held) {
        as_both(300); CV(!as_byte(fd) && as_slot() != 0x2ef118, "AS5 both SHIFT for 0.3 s: too short");
        as_key(0x4103, 1, 0, 0); as_key(0x4103, 2, 0, 0); as_key(0x4101, 1, 0, 0); as_key(0x4101, 1, 2, 0); usleep(700000); as_key(0x4103, 1, 2, 0); as_key(0x4103, 2, 2, 0); CV(!as_byte(fd) && as_slot() != 0x2ef118, "AS6 PLAY pressed meanwhile: no");
        sh_computer(1); as_both(700); CV(!as_byte(fd) && as_slot() != 0x2ef118, "AS7 a computer has the player: no"); sh_computer(0);
        as_both(700); CV(as_byte(fd) == 'w' && as_slot() == 0x2ef118 && !as_byte(fd), "AS8 both SHIFT for 0.7 s: the player's value is back, and one byte was written");
        CV(!as_lost, "AS9 the keys of all that reached the player too");
    }
    close(open("/dev/shm/rrmods-asleep-applied", O_CREAT | O_WRONLY, 0600));      /* the script's mark: this power-on began asleep */
    if (!dlopen("./" XRR_LIB, RTLD_NOW)) { printf("DLOPEN FAIL %s\n", dlerror()); return 2; }
    cv_play(4000);
    if (held) { CV(sh_n("PATCH_GROUP_REFUSED KeyManager::onKey slot=0x4771d4") >= 1 && sh_n("PATCHED slot=0x4771d4") == 0, "AS20 the watcher still has the slot: the library refuses it"); goto out; }
    CV(sh_n("CORE_READY") == 1 && sh_n("PATCHED slot=0x4771d4 0x2ef118") == 1 && sh_n("PATCH_(GROUP_)?REFUSED .*0x4771d4") == 0 && sh_n("CRASH|SIGSEGV") == 0, "AS10 the real library: it found the player's value in the slot, took it, nothing was refused, CORE_READY");
    CV(as_slot() != 0x2ef118, "AS11 the slot is the library's");
    int n = as_n; as_lost = 0; as_some(); CV(!as_lost && as_n == n + 80, "AS12 80 keys through the library: the same");
    CV(sh_n("SPLASH_FILM begins") + sh_n("SPLASH shown") >= 1, "AS14 the start animation comes, as after a normal start");
    CV(sh_n("BOTH_SHIFT woke ExtendRR") == 1, "AS15 the library knows that both SHIFT have woken it");
    n = as_n; as_both(700); cv_play(300); CV(!as_byte(fd) && as_slot() != 0x2ef118 && sh_n("CORE_READY") == 1 && !sh_n("BOTH_SHIFT held"), "AS13 both SHIFT once more, out of impatience: the watcher does nothing more, and the mods stay on");
    cv_play(5000); as_both(700); cv_play(300); CV(sh_n("BOTH_SHIFT held .* all mods OFF") == 1, "AS16 five seconds after the start they switch all mods off"); as_both(700); cv_play(300); CV(sh_n("BOTH_SHIFT held .* all mods ON") == 1, "AS16b and on again");
out:
    unlink("/dev/shm/rrmods-asleep-applied");
    if (system("grep -E 'SPLASH|BOTH_SHIFT|loaded pid|CORE_READY|0x4771d4' /dev/shm/extendrr/extendrr.log | head -14 | cut -c1-200")) ;
    printf("\nRESULT %s (%d failures)\n", fails ? "FAIL" : "ALL_PASS", fails);
    return fails ? 1 : 0;
}
