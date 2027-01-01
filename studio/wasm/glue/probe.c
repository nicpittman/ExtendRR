/* A screenshot in Studio: the browser saves the picture (host.c), there is no stick. The sign says what the player's says.
 * (Included at the end of probe.c; shot_file.c is not built here.) */
int shot_waiting(void) { return 0; }
int shot_new(int n)
{
    char w[32], p[64];
    snprintf(w, sizeof w, "SCREENSHOT %d", n); snprintf(p, sizeof p, "Saved: ExtendRR_LOG/screenshots/shot-%d.png", n);
    return xrr_warn_say && xrr_warn_say(&(struct xrr_warn){ "shot", XRR_WARN_INFO, 0, w, p, 6000 }) ? 0 : -1;
}
