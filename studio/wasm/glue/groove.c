/* groove_thread, one look for each wake-up: generate.mjs starts this one in its place. When it was switched off, why it went stays
 * to be read, as there. */
static void *studio_groove_thread(void *run)
{
    static int goes; static unsigned n; static struct gro_face f;
    if (!goes) { gro_demo_new(); goes = 1; n = 0; }
    if (goes == 1) {
        if (GRO_GET(g_loop) == (unsigned)(uintptr_t)run) { look(n++); sim_sleep(STEP_US); return NULL; }
        gro_out_run(0); goes = 2;
    }
    face(&f, xrr_now_ms()); gro_face_want(&f, xrr_now_ms());
    if (xrr_now_ms() < g_say.until && !GRO_GET(g_again)) { sim_sleep(50000); return NULL; }
    goes = 0; gro_show_off(); forget();
    __atomic_sub_fetch(&g_thread, 1, __ATOMIC_SEQ_CST);
    return NULL;
}
/* For Studio's hints and tests (menu-host.js GROOVE_FIELDS) */
EXPORT(studio_groove) int studio_groove(int what)
{
    struct gro_now o; gro_out_now(&o);
    if (!GRO_GET(gro_dj.runs)) return what ? 0 : g_up;
    const int IS[] = { 2, GRO_GET(gro_dj.panel), GRO_GET(gro_dj.pads[0]) | GRO_GET(gro_dj.pads[1]) << 1, o.step, o.live, GRO_GET(gro_dj.parts), GRO_GET(g_room.key), o.room, GRO_GET(gro_dj.field), o.chord,
        GRO_GET(gro_dj.room) < GRO_FADER ? 0 : GRO_GET(gro_dj.room) - GRO_FADER + 1, o.open, GRO_GET(gro_dj.synth) + 1, g_ready < 0 ? 0 : g_sets[g_ready].sound + 1 };
    return what >= 0 && what < (int)(sizeof IS / sizeof *IS) ? IS[what] : 0;
}
