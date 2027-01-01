/* host_groove_synth.h -- ExtendRR, part of host_groove_test.c: the field SYNTH, what deck 2's pads sound like (gro_stab.c, gro_voices.h),
 * how each of them is played (gro_play.c), the setting groove_synth, and that the memory goes back (groove.c).
 *
 * Copyright (C) 2026 Nic Pittman.
 * License: GPL-3.0-or-later (see LICENSE).
 *
 * The loudness meter here is one of its own, after ITU-R BS.1770, not the one that the sounds were made with.
 */
#define LONG (44100 * 12)
static float y_took[2 * LONG]; static int y_n;                 /* what was heard, from y_from on */
static void hear(int blocks) { for (int b = 0; b < blocks && y_n + GRO_BLOCK <= LONG; b++, y_n += GRO_BLOCK) { run(1); memcpy(y_took + 2 * y_n, t_out, sizeof t_out); } }
static void from_here(void) { y_n = 0; }

/* ---- measuring ---- */
static double lufs(const float *x, int n)
{
    double sum = 0, K = tan(M_PI * 1681.974450955533 / 44100), Q = 0.7071752369554196, V = pow(10, 3.999843853973347 / 20), B = pow(V, 0.4996667741545416), a = 1 + K / Q + K * K;
    double b0 = (V + B * K / Q + K * K) / a, b1 = 2 * (K * K - V) / a, b2 = (V - B * K / Q + K * K) / a, a1 = 2 * (K * K - 1) / a, a2 = (1 - K / Q + K * K) / a;
    K = tan(M_PI * 38.13547087602444 / 44100); Q = 0.5003270373238773; a = 1 + K / Q + K * K; double c1 = 2 * (K * K - 1) / a, c2 = (1 - K / Q + K * K) / a;
    for (int c = 0; c < 2; c++) {
        double p = 0, q = 0, r = 0, s = 0;
        for (int i = 0; i < n; i++) {
            double w = x[2 * i + c], y = b0 * w + p; p = b1 * w - a1 * y + q; q = b2 * w - a2 * y;
            double z = y + r; r = -2 * y - c1 * z + s; s = y - c2 * z; sum += z * z;
        }
    }
    return -0.691 + 10 * log10(sum / n + 1e-12);
}
static double jump(const float *x, int from, int to) { double m = 0; for (int i = from < 1 ? 1 : from; i < to; i++) for (int c = 0; c < 2; c++) { double d = fabs(x[2 * i + c] - x[2 * i - 2 + c]); if (d > m) m = d; } return m; }
static double most(const float *x, int from, int to) { double m = 0; for (int i = 2 * from; i < 2 * to; i++) if (fabs(x[i]) > m) m = fabs(x[i]); return m; }
/* of a sound's own frames: how much there is at hz, both sides together, over n frames under a Hann window */
static double there_is(const struct gro_snd *s, int32_t rate, double hz, int from, int n)
{
    static double hann[24000]; static int is;    /* the same window for thousands of notes: made once for each length */
    double d = 2 * M_PI * hz * 65536 / rate / 44100, re = 0, im = 0, k = 2 * cos(d), u = 0, v = 0;
    if (is != n) { is = n; for (int i = 0; i < n; i++) hann[i] = 0.5 - 0.5 * cos(2 * M_PI * i / (n - 1)); }
    for (int i = 0; i < n; i++) { const int16_t *p = s->pcm + 2 * (from + i); double w = (p[0] + p[1]) * hann[i] + k * u - v; v = u; u = w; }
    re = u - v * cos(d); im = v * sin(d); return re * re + im * im;
}
/* how many cents the tone near hz is off: the strongest place from half a semitone below to half a one above */
static double off(const struct gro_snd *s, int32_t rate, double hz, int from, int n)
{
    double best = -1, at = 0; for (int c = -48; c <= 48; c += 4) { double e = there_is(s, rate, hz * pow(2, c / 1200.), from, n); if (e > best) { best = e; at = c; } }
    return at;
}
static double part(const float *x, int n, double hz)          /* how much of it is below hz: Butterworth, four poles */
{
    static const double Q[2] = { 0.5412, 1.3066 }; double z[4] = { 0 }, low = 0, all = 0, w = 2 * M_PI * hz / 44100, c = cos(w);
    for (int i = 0; i < n; i++) {
        double m = x[2 * i] + x[2 * i + 1], v = m; all += m * m;
        for (int k = 0; k < 2; k++) { double a = sin(w) / (2 * Q[k]), b = (1 - c) / 2 / (1 + a), y = b * v + z[2 * k]; z[2 * k] = 2 * b * v + 2 * c / (1 + a) * y + z[2 * k + 1]; z[2 * k + 1] = b * v - (1 - a) / (1 + a) * y; v = y; }
        low += v * v;
    }
    return low / (all + 1e-12);
}

/* ---- every one, in every key and all five sets ---- */
static void every(void)
{
    int whole = 1, clean = 1, tuned = 1, mono = 1; double worst[GRO_SYNTHS] = { 0 }; uint32_t room[GRO_SYNTHS]; struct gro_set s = { 0 };
    for (int y = 0; y < GRO_SYNTHS; y++) for (int key = 0; key < GRO_KEYS; key++) for (unsigned w = 0; w < GRO_CSETS; w++) {
        if (y < GRO_Y_PAD && (key % 5 || w % 2)) continue;     /* the kits' own have their test above; ORGAN is slow to make */
        if (gro_set_make(key, w, y, &s)) { whole = 0; continue; }
        const struct form *f = &FORM[y]; room[y] = s.room;
        for (int c = 0; c < f->sets * f->each; c++) {
            const struct gro_snd *x = &s.c[c]; int peak = 0, note[4]; long sum = 0; uint32_t last = 2 * (x->n - 1);
            if (!x->n || x->pcm < s.mem || x->pcm + 2 * x->n > s.mem + s.all) { whole = 0; printf("  %s key %d sound %d: %u frames, not in its memory\n", gro_synth_name(y), key, c, x->n); continue; }
            for (uint32_t i = 0; i < 2 * x->n; i++) { int a = abs(x->pcm[i]); if (a > peak) peak = a; sum += x->pcm[i]; if (y == GRO_Y_SUB && i % 2 && x->pcm[i] != x->pcm[i - 1]) mono = 0; }
            if (peak < 5000 || peak > 0.861 * 32767 || abs(x->pcm[0]) > 60 || abs(x->pcm[1]) > 60 || labs(sum / (long)(2 * x->n)) > 60) { clean = 0; printf("  %s key %d set %u sound %d: peak %d, begins at %d, off centre %ld\n", gro_synth_name(y), key, w, c, peak, x->pcm[0], sum / (long)(2 * x->n)); }
            if (!x->loop && (abs(x->pcm[last]) > 40 || abs(x->pcm[last + 1]) > 40)) { clean = 0; printf("  %s key %d sound %d ends at %d\n", gro_synth_name(y), key, c, x->pcm[last]); }
            if (y < GRO_Y_PAD || (y == GRO_Y_ACID && c % GRO_OPENS != 3) || (key % 3 && c % 3)) continue;
            gro_chord_notes(key, w, y == GRO_Y_ACID ? c / GRO_OPENS : c % GRO_CHORDS, y != GRO_Y_ACID && c >= GRO_CHORDS, note);
            for (int i = 0; i < (y == GRO_Y_SUB || y == GRO_Y_ACID ? 1 : 4); i++) {
                double hz = 440 * pow(2, (note[i] - 69 + (y == GRO_Y_SUB ? -24 : y == GRO_Y_ACID ? 12 : 0)) / 12.), d; int from = y == GRO_Y_PAD ? 20000 : y == GRO_Y_SUB ? 700 : 400, n = y == GRO_Y_SUB ? 5000 : y == GRO_Y_ACID ? 8000 : 16000;
                d = off(x, s.rate, hz, from, n); if (fabs(d) > worst[y]) worst[y] = fabs(d);
                if (fabs(d) > (y == GRO_Y_PLUCK ? 24 : 16)) { tuned = 0;       /* four notes that are gone in a tenth of a second cannot be told closer; one by itself: below */
                    printf("  %s key %d set %u sound %d: its note %d is %.0f cents off\n", gro_synth_name(y), key, w, c, note[i], d); }
            }
        }
    }
    gro_set_free(&s);
    float *w = malloc(2 * 24000 * sizeof *w); int16_t *p = malloc(2 * 24000 * sizeof *p); double alone = 0;
    for (int note = 52; note <= 93; note++) for (int nth = 0; nth < 4; nth++) {
        double hz = 440 * pow(2, (note - 69) / 12.), d; memset(w, 0, 2 * 24000 * sizeof *w); pluck(w, 24000, (float)hz, nth); for (int i = 0; i < 2 * 24000; i++) p[i] = (int16_t)(w[i] * 6000);
        d = off(&(struct gro_snd){ p, 24000, 0, 0 }, 65536, hz, 400, 16000); if (fabs(d) > alone) alone = fabs(d);
    }
    free(w); free(p); CHECK(alone <= 8, "PLUCK, one note by itself: within a twelfth of a semitone"); printf("  PLUCK, one note: most cents off %.0f\n", alone);
    printf("  a set in the memory, kB:"); for (int y = 0; y < GRO_SYNTHS; y++) printf(" %s %u", gro_synth_name(y), room[y] / 1000); printf("\n");
    printf("  most cents off: PAD %.0f, PLUCK %.0f, SUB %.0f, ACID %.0f\n", worst[GRO_Y_PAD], worst[GRO_Y_PLUCK], worst[GRO_Y_SUB], worst[GRO_Y_ACID]);
    CHECK(whole, "SYNTH: every sound of every key and set is made, and lies in its set's memory");
    CHECK(clean, "none clips, stands off centre, begins or ends with a step"); CHECK(tuned, "all are in tune with the key: every note within a sixth of a semitone"); CHECK(mono, "SUB is the same on both sides");
    uint32_t top = 0; for (int y = 0; y < GRO_SYNTHS; y++) if (room[y] > top) top = room[y];
    CHECK(3 * top < 3 * room[GRO_Y_STAB] + 6000000 && 3 * top < 7500000, "three sets, the most there can be at a time: under 7.5 MB, less than 6 MB above the kits' own");
}

/* ---- as the pads play them ---- */
static struct gro_set Y[GRO_SYNTHS];
static void ready_with(int y) { fresh(126, 0, 0.3); A.parts = 0; A.set = &Y[y]; A.even = 1; run(beats(4.6)); from_here(); }
static int sounding(int *held) { int n = 0; *held = 0; for (int k = 0; k < GRO_STABS; k++) if (G.s[k].at < G.s[k].n) { n++; *held += !G.s[k].fade; } return n; }
static void as_played(void)
{
    static const int KEY[] = { 14, 0, 9, 21, 5 }; double loud[GRO_SYNTHS] = { 0 }, tap[GRO_SYNTHS] = { 0 }, top[GRO_SYNTHS] = { 0 }, far = 0, low = 0, high = -99; int one = 1, held;
    for (int k = 0; k < 5; k++) for (int y = 0; y < GRO_SYNTHS; y++) {
        gro_set_make(KEY[k], (unsigned)k, y, &Y[y]);
        ready_with(y); while (fmod(T.at, 4) > 0.02) run(1);
        from_here(); for (int c = 0; c < 4; c++) { A.stabs = A.held = 1u << c; for (int i = 0; i < beats(4) / 8; i++) { hear(8); sounding(&held); if (y == GRO_Y_SUB && held > 1) one = 0; } }
        A.held = 0; double l = lufs(y_took, y_n), m = most(y_took, 0, y_n); loud[y] += l / 5; if (m > top[y]) top[y] = m; if (!k && y == GRO_Y_SUB) low = part(y_took, y_n, 120);
        ready_with(y); A.stabs = 2; hear(beats(4)); double t = -99; for (int i = 0; i + 17640 <= y_n; i += 4410) { double z = lufs(y_took + 2 * i, 17640); if (z > t) t = z; } tap[y] += t / 5;
        gro_set_free(&Y[y]);
    }
    printf("  held, LUFS:  "); for (int y = 0; y < GRO_SYNTHS; y++) printf(" %s %.1f", gro_synth_name(y), loud[y]); printf("\n  a tap, 0.4 s:"); for (int y = 0; y < GRO_SYNTHS; y++) printf(" %s %.1f", gro_synth_name(y), tap[y]); printf("\n  peaks:       "); for (int y = 0; y < GRO_SYNTHS; y++) printf(" %s %.2f", gro_synth_name(y), top[y]); printf("\n");
    double lo = 99; for (int y = 0; y < GRO_SYNTHS; y++) { if (loud[y] < lo) lo = loud[y]; if (loud[y] > high) high = loud[y]; if (top[y] > far) far = top[y]; }
    CHECK(high - lo <= 1, "chosen at SYNTH all eight are equally loud, within 1 dB (K-weighted, five keys and sets)"); CHECK(far < 0.86, "no peak above the kits' own"); CHECK(low > 0.9, "SUB: nine tenths of it and more below 120 Hz"); CHECK(one, "SUB: never two notes at a time");
}
/* they have to be told apart at once: how much lies above 3 kHz and below 150 Hz (dB, as an ear counts), how long a tap is, how fast it comes,
 * how wide it is. 1 = one of these alone is plain to hear: 10 dB, twice as long, a quarter of the sound at the sides */
static void apart(void)
{
    double is[GRO_SYNTHS][5]; int ok = 1; double least = 99;
    for (int y = 0; y < GRO_SYNTHS; y++) {
        ready_with(y); while (fmod(T.at * 4, 1) > 0.02) run(1); A.stabs = 1; from_here(); hear(beats(4)); double e[200] = { 0 }, top = 0, all = 0, side = 0; int n = y_n / 441, at = 0, to; if (n > 200) n = 200;
        for (int i = 0; i < n * 441; i++) { double l = y_took[2 * i], r = y_took[2 * i + 1]; e[i / 441] += l * l + r * r; all += (l + r) * (l + r); side += (l - r) * (l - r); }
        for (int i = 0; i < n - 1; i++) { e[i] += e[i + 1]; if (e[i] > top) { top = e[i]; at = i; } } for (to = at; to < n - 1 && e[to] > 0.1 * top; to++) { }
        double high = 10 * log10(1 - part(y_took, 17640, 3000) + 1e-5), low = 10 * log10(part(y_took, 17640, 150) + 1e-3);
        is[y][0] = high / 10; is[y][1] = low / 10; is[y][2] = log2((to - at) * 10 + 10.); is[y][3] = at > 30 ? 1 : 0;       /* it waits for the next 16th first */ is[y][4] = side / all / 0.25;
        printf("  %-5s above 3 kHz %3.0f dB, below 150 Hz %3.0f dB, 10 dB down %3d ms after its loudest, which is at %3d ms, side %.2f\n", gro_synth_name(y), high, low, (to - at) * 10, at * 10, side / all);
    }
    for (int a = 0; a < GRO_SYNTHS; a++) for (int b = 0; b < a; b++) {
        double d = 0; for (int k = 0; k < 5; k++) d += fabs(is[a][k] - is[b][k]); if (d < least) least = d;
        if (d < 1) { ok = 0; printf("  %s and %s are too much alike: %.2f\n", gro_synth_name(a), gro_synth_name(b), d); }
    }
    printf("  the two that are most alike: %.2f\n", least); CHECK(ok, "no two of the eight are alike: how bright, how low, how long, how fast they come, how wide");
}
static void its_own_way(void)
{
    int held, n;
    ready_with(GRO_Y_PAD); A.stabs = A.held = 1; run(beats(2)); from_here(); hear(beats(20)); n = sounding(&held);
    double least = 99, top = -99, quick = jump(y_took, 1, y_n), first = jump(y_took, 1, 40000); for (int i = 0; i + 17640 <= y_n; i += 17640) { double l = lufs(y_took + 2 * i, 17640); if (l < least) least = l; if (l > top) top = l; }
    CHECK(n == 1 && held == 1 && top - least < 2 && quick < 1.3 * first, "PAD: held for five bars it stays, at one loudness, and its loop is not to be heard as a step"); printf("  five bars: %.1f to %.1f LUFS, fastest step %.3f, in its first second %.3f\n", least, top, quick, first);
    A.held = 0; from_here(); hear(beats(1.2)); sounding(&held); CHECK(sounding(&held) == 0 && most(y_took, 0, 8000) > 0.1 && jump(y_took, 1, y_n) < 1.1 * quick, "let go it fades within half a second, without a step");
    ready_with(GRO_Y_PAD); A.stabs = 1; hear(beats(1)); CHECK(most(y_took, 15000, 21000) > 0.1, "a tap on PAD can be heard: half a second"); run(beats(1.5)); CHECK(!sounding(&held), "then it goes");
    ready_with(GRO_Y_PAD); A.stabs = A.held = 1; run(beats(2)); A.stabs = 2; A.held = 3; run(beats(.4)); n = sounding(&held); CHECK(n == 2 && held == 1 && G.on == 1, "PAD: the next chord comes while the last one goes"); A.held = 1; run(beats(.4)); CHECK(G.on == 0, "that pad let go: back to the one still held");
    A.leave = 1; run(beats(2)); n = sounding(&held); run(beats(12)); CHECK(!n && G.over, "OUT: a pad held does not keep it"); T.plays = 0;
    ready_with(GRO_Y_PAD); A.stabs = A.held = 1; run(beats(2)); T.plays = 0; from_here(); hear(6); CHECK(!sounding(&held) && jump(y_took, 1, y_n) < 0.1, "the song stops: it is silent in a few blocks, without a step");
    /* SUB: the roots, low; as often as the chords */
    int ok = 1; for (int c = 0; c < 4; c++) { int note[4]; gro_chord_notes(14, 0, c, 0, note); double f = 440 * pow(2, (note[0] - 24 - 69) / 12.); if (f < 32 || f > 75) { ok = 0; printf("  SUB %d: %.1f Hz\n", c, f); } }
    CHECK(ok, "SUB: every root between 32 and 75 Hz");
    ready_with(GRO_Y_SUB); while (fmod(T.at, 4) > 0.02) run(1); A.held = 1; n = 0; for (int i = 0; i < beats(16); i++) { run(1); for (int k = 0; k < GRO_STABS; k++) n += G.s[k].at && G.s[k].at <= GRO_BLOCK / 4 + 1 && !G.s[k].fade && !G.s[k].wait && G.s[k].at * 4 <= GRO_BLOCK + 4; }
    printf("  SUB held for four bars: %d notes\n", n); CHECK(n >= 19 && n <= 21, "SUB held: a bass line in the dub rhythm, five notes a bar"); A.held = 0;
    /* ACID: a line out of the chord, and the filter opens */
    int in = 1; for (int c = 0; c < GRO_CHORDS; c++) { int note[4]; gro_chord_notes(14, 0, c, 0, note); for (int i = 0; i < 16; i++) if (Y[GRO_Y_ACID].line[c][i]) { int up = (int)lround(12 * log2(Y[GRO_Y_ACID].line[c][i] / 32768.)), is = 0; for (int k = 0; k < 4; k++) is |= (note[0] + up) % 12 == note[k] % 12; if (!is) in = 0; } }
    CHECK(in, "ACID: every note of its line is one of the chord");
    ready_with(GRO_Y_ACID); while (fmod(T.at, 4) > 0.02) run(1); A.stabs = A.held = 1; from_here(); hear(beats(16)); double b[16]; for (int i = 0; i < 16; i++) b[i] = 100 * (1 - part(y_took + 2 * (int)(i * FPB), (int)FPB, 1000));
    printf("  ACID, above 1 kHz, %%, beat by beat:"); for (int i = 0; i < 16; i++) printf(" %.0f", b[i]); printf("\n");
    int up = 1; for (int i = 1; i < 16; i++) if (i < 6 ? b[i] <= b[i - 1] : i > 7 && b[i] >= b[i - 1]) up = 0;
    CHECK(up && b[5] > 2 * b[0] && b[15] < 0.2 * b[5], "ACID held: the filter opens with every beat, then it closes again");
    A.held = 0; run(beats(4)); CHECK(!sounding(&held), "let go: the line ends"); t_top = 0; A.stabs = 2; n = 0; for (int i = 0; i < beats(4); i++) { run(1); for (int k = 0; k < GRO_STABS; k++) n += G.s[k].at && G.s[k].at <= 2 * GRO_BLOCK && G.s[k].at >= GRO_BLOCK && !G.s[k].fade; } CHECK(n >= 1 && n <= 2 && t_top > 0.1, "a tap is one note");
}
/* another one chosen while a chord sounds, every one after every one: the old one fades, the new one comes with the next hit, and nothing clicks */
static void in_between(void)
{
    double own[GRO_SYNTHS]; int ok = 1, went = 1, came = 1, held; double worst = 0;
    for (int y = 0; y < GRO_SYNTHS; y++) { ready_with(y); while (fmod(T.at, 4) > 0.02) run(1); A.stabs = A.held = 1; from_here(); hear(beats(8)); own[y] = jump(y_took, 1, y_n); }
    for (int a = 0; a < GRO_SYNTHS; a++) for (int b = 0; b < GRO_SYNTHS; b++) for (int at = 0; at < 2; at++) {
        if (a == b) continue;
        ready_with(a); while (fmod(T.at, 4) > 0.02) run(1); A.stabs = A.held = 1; from_here(); hear(beats(2.3 + 0.13 * at)); A.set = &Y[b]; int now = y_n; hear(beats(0.35));
        for (int k = 0; k < GRO_STABS; k++) if (G.s[k].at < G.s[k].n && G.s[k].pcm >= Y[a].mem && G.s[k].pcm < Y[a].mem + Y[a].all) { went = 0; printf("  %s goes on after %s was chosen\n", gro_synth_name(a), gro_synth_name(b)); }
        hear(beats(4)); double j = jump(y_took, now, y_n), may = (own[a] > own[b] ? own[a] : own[b]) + 0.6 * (own[a] < own[b] ? own[a] : own[b]); if (j / may > worst) worst = j / may;
        if (j > may) { ok = 0; printf("  %s to %s: a step of %.3f, by themselves %.3f and %.3f\n", gro_synth_name(a), gro_synth_name(b), j, own[a], own[b]); }
        A.held = 0; run(beats(3)); A.stabs = 2; run(beats(0.4)); int is = 0; for (int k = 0; k < GRO_STABS; k++) is |= G.s[k].at < G.s[k].n && G.s[k].pcm >= Y[b].mem && G.s[k].pcm < Y[b].mem + Y[b].all; if (!is) { came = 0; printf("  %s does not come after %s\n", gro_synth_name(b), gro_synth_name(a)); } sounding(&held);
    }
    printf("  the fastest step while changing: %.2f of what the two have by themselves\n", worst);
    CHECK(ok, "another SYNTH while a chord sounds, all 56 ways: no click"); CHECK(went, "the old one is gone with the next 16th"); CHECK(came, "and the next press has the new one");
}
/* ---- the setting and the memory: groove.c as it is ---- */
/* y_cfg, y_set, y_idle, y_freed: host_groove_step.h */
static void setting(void)
{
    gro_dj.synth = GRO_AUTO; y_cfg[0] = 0; synth_poll(); CHECK(gro_dj.synth == GRO_AUTO && !y_set, "groove_synth is not in the file: AUTO, and nothing is written");
    strcpy(y_cfg, "banana"); synth_poll(); CHECK(gro_dj.synth == GRO_AUTO, "a word that is none: AUTO"); strcpy(y_cfg, "a word that is far too long"  + 13); synth_poll(); CHECK(gro_dj.synth == GRO_AUTO, "a long one: AUTO");
    strcpy(y_cfg, "Acid"); synth_poll(); CHECK(gro_dj.synth == GRO_Y_ACID, "acid in the file or in the menu: the field has it"); gro_dj.synth = GRO_Y_PAD; synth_poll(); CHECK(!strcmp(y_cfg, "pad") && y_set == 1, "turned at the field: the setting has it"); synth_poll(); synth_poll(); CHECK(y_set == 1 && gro_dj.synth == GRO_Y_PAD, "then it stays");
    gro_dj.synth = GRO_AUTO; synth_poll(); CHECK(!strcmp(y_cfg, "auto") && gro_sound(GRO_AUTO, 2) == GRO_Y_ORGAN && gro_sound(GRO_Y_SUB, 2) == GRO_Y_SUB, "back at AUTO: the kit's own again"); for (int y = 0; y < GRO_SYNTHS; y++) { strcpy(y_cfg, gro_synth_name(y)); synth_poll(); if (gro_dj.synth != y) fails++; }
    strcpy(y_cfg, "auto"); synth_poll();
    for (int i = 0; i < SETS; i++) g_sets[i] = (struct gro_set){ .mem = malloc(1000), .key = 3 };
    g_ready = 1; y_idle = 0; y_freed = 0; forget(); CHECK(!y_freed && g_sets[0].mem && g_ready == 1, "switched off, but the sound thread is still in it: the memory stays");
    y_idle = 1; forget(); CHECK(y_freed == 1 && !g_sets[0].mem && !g_sets[1].mem && !g_sets[2].mem && g_ready == -1 && g_making == -1, "it is out: kits and sets are given back");
}
static void synths(void)
{
    every(); as_played();
    for (int y = 0; y < GRO_SYNTHS; y++) gro_set_make(14, 0, y, &Y[y]);
    apart(); its_own_way(); in_between(); setting();
    for (int y = 0; y < GRO_SYNTHS; y++) gro_set_free(&Y[y]);
}
